#!/usr/bin/env python3
"""
Cross-Port Asset Importer for Space Hulk: Vengeance of the Blood Angels (Enhanced).

Clean-room Python 3 (stdlib-only) utility that extracts optional cross-port assets
from the user's own legally owned retail 3DO disc images (or extracted folders)
and converts them into PC-native formats under `user/extras/`.

Supported workflows:
  --3do-maps <disc_or_dir>      Extract & convert the 3 genuinely distinct cut/alternate
                                3DO retail missions (`cmp08a`, `cmp09a`, `cmp10a`) to
                                74,796-byte PC LE `.mis` files in `<out>/missions/`.
                                Add `--include-dev-maps` for the 5 minor drafts & dev test
                                stubs (`cmp02a`, `cmp04a`, `CMP04good`, `nicktest`, `OBJTEST`).
                                Add `--all-maps` to convert all 71 3DO maps.
  --3do-jp-voice <disc_or_dir>  Extract & decode all 2,361 3DO Japan SDX2 voice clips
                                (`SpaceHulk/Sound/JapaneseSpeech/A..E` + `Campaign`) to
                                22,050 Hz 16-bit mono PCM WAV and pack PC-native FastFiles
                                (`VOICEA.FF`..`VOICEE.FF`, `CAMPAIGN.FF`) in `<out>/voice_jp/`.

Format verification:
  The 3DO-to-PC `.mis` converter was verified bit-exact (63 / 63 retail PC missions,
  0 byte differences across 4,712,148 bytes) against the retail PC CD `HULKDATA/Missions/*.mis`.
"""

import argparse
import array
import hashlib
import os
import struct
import sys
from typing import Dict, List, Optional, Tuple

PC_MIS_SIZE = 74796
TDO_MIS_SIZE = 74900

# The 3 genuinely distinct cut/alternate maps on the retail 3DO disc (curated default).
CURATED_3DO_MAPS = {
    "cmp08a":    ("cmp08a.mis",    "3DO Cut: Campaign 08 Alt"),
    "cmp09a":    ("cmp09a.mis",    "3DO Cut: Campaign 09 Alt"),
    "cmp10a":    ("cmp10a.mis",    "3DO Cut: Campaign 10 Alt"),
}

# Minor drafts, near-duplicates, and dev test rooms (opt-in via --include-dev-maps).
DEV_3DO_MAPS = {
    "cmp02a":    ("cmp02a.mis",    "3DO Draft: Campaign 02 Alt"),
    "cmp04a":    ("cmp04a.mis",    "3DO Draft: Campaign 04 Alt"),
    "cmp04good": ("CMP04good.mis", "3DO Draft: Campaign 04 Good"),
    "nicktest":  ("nicktest.mis",  "3DO Dev: Nick's Test Map"),
    "objtest":   ("OBJTEST.mis",   "3DO Dev: Objective Test Map"),
}

CUT_3DO_MAPS = {**CURATED_3DO_MAPS, **DEV_3DO_MAPS}


class OperaFSReader:
    """Minimal read-only 3DO OperaFS reader supporting raw 2352-byte .bin and 2048-byte .iso."""

    def __init__(self, image_path: str):
        self.path = image_path
        self.fp = open(image_path, "rb")
        self.sector_stride, self.data_offset = self._detect_geometry()
        vol = self.read_sector(0)
        if vol[0:7] != b"\x01\x5a\x5a\x5a\x5a\x5a\x01":
            raise ValueError(f"Not a valid 3DO OperaFS disc image: {image_path}")
        self.root_lba = struct.unpack(">I", vol[0x64:0x68])[0]

    def close(self) -> None:
        self.fp.close()

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        self.close()

    def _detect_geometry(self) -> Tuple[int, int]:
        # Check raw 2352-byte Mode1 (sync 00 FF..FF 00 at offset 0, user data at +16)
        self.fp.seek(0)
        head = self.fp.read(32)
        if head[0:12] == b"\x00" + b"\xff" * 10 + b"\x00":
            # Mode 1 user data starts at +16; Mode 2 Form 1 starts at +24
            if head[16:23] == b"\x01\x5a\x5a\x5a\x5a\x5a\x01":
                return (2352, 16)
            self.fp.seek(24)
            if self.fp.read(7) == b"\x01\x5a\x5a\x5a\x5a\x5a\x01":
                return (2352, 24)
        # Check 2048-byte cooked ISO
        if head[0:7] == b"\x01\x5a\x5a\x5a\x5a\x5a\x01":
            return (2048, 0)
        raise ValueError(
            f"Unrecognized 3DO disc sector format in {self.path} "
            "(expected 2352-byte raw .bin or 2048-byte .iso with OperaFS header)"
        )

    def read_sector(self, lba: int) -> bytes:
        self.fp.seek(lba * self.sector_stride + self.data_offset)
        data = self.fp.read(2048)
        if len(data) != 2048:
            raise EOFError(f"Short read at LBA {lba}")
        return data

    def read_file(self, start_lba: int, byte_count: int) -> bytes:
        out = bytearray()
        rem = byte_count
        cur = start_lba
        while rem > 0:
            sec = self.read_sector(cur)
            take = min(2048, rem)
            out.extend(sec[:take])
            rem -= take
            cur += 1
        return bytes(out)

    def list_files(self) -> List[Tuple[str, int, int]]:
        """Walk the entire OperaFS tree and return [(path, lba, byte_count), ...]."""
        results: List[Tuple[str, int, int]] = []

        def walk(dir_lba: int, prefix: str) -> None:
            cur = dir_lba
            seen = set()
            while cur != 0xFFFFFFFF and cur not in seen:
                seen.add(cur)
                sec = self.read_sector(cur)
                next_blk, _prev_blk, _flags, first_free, first_entry = struct.unpack(
                    ">IIIII", sec[0:20]
                )
                pos = first_entry
                while pos < first_free:
                    eflags, _eid, etype, _ebsize, ebytecnt, _ebcount, _eburst, _egap = (
                        struct.unpack(">IIIIIIII", sec[pos : pos + 32])
                    )
                    name = (
                        sec[pos + 32 : pos + 64]
                        .split(b"\x00", 1)[0]
                        .decode("ascii", "replace")
                    )
                    last_copy = struct.unpack(">I", sec[pos + 64 : pos + 68])[0]
                    first_lba = struct.unpack(">I", sec[pos + 68 : pos + 72])[0]
                    pos += 68 + (last_copy + 1) * 4

                    is_dir = (etype == 0x2A646972) or ((eflags & 0xFF) == 7)
                    full_path = f"{prefix}/{name}" if prefix else name
                    if is_dir:
                        walk(first_lba, full_path)
                    else:
                        results.append((full_path, first_lba, ebytecnt))

                if next_blk == 0xFFFFFFFF or next_blk == 0:
                    break
                cur = dir_lba + next_blk

        walk(self.root_lba, "")
        return results


def convert_3do_mis_to_pc(d3do: bytes) -> bytes:
    """
    Convert a 74,900-byte Big-Endian 3DO retail `.mis` blob to a 74,796-byte
    Little-Endian PC `.mis` blob.

    Verified bit-exact across 63 / 63 shared retail maps (0 byte differences):
      - 5 PC-only 4-byte zero dwords inserted at PC offsets:
        0x00014, 0x0F03C, 0x0F1E4, 0x11B04, 0x123D4
      - 124-byte 3DO-only zero block omitted between 3DO offsets 0x12410..0x1248C
      - 10 squad/weapon descriptors at PC 0x11278 + i*8:
        first 4 bytes are raw uint8[4] (no byte swap);
        second 4 bytes are a pointer (remapped to 0x00414340 + i*0x320 if non-zero)
      - 10 objective/trigger byte records at PC 0x12260 + j*0x28:
        first 4 bytes are raw uint8[4] (no byte swap)
    """
    if len(d3do) != TDO_MIS_SIZE:
        raise ValueError(f"Expected {TDO_MIS_SIZE}-byte 3DO mission, got {len(d3do)} bytes")

    swapped = bytearray(TDO_MIS_SIZE)
    for i in range(0, TDO_MIS_SIZE, 4):
        swapped[i : i + 4] = d3do[i : i + 4][::-1]

    out = bytearray()
    out.extend(swapped[0x00000:0x00014])
    out.extend(b"\x00\x00\x00\x00")
    out.extend(swapped[0x00014:0x0F038])
    out.extend(b"\x00\x00\x00\x00")
    out.extend(swapped[0x0F038:0x0F1DC])
    out.extend(b"\x00\x00\x00\x00")
    out.extend(swapped[0x0F1DC:0x11AF8])
    out.extend(b"\x00\x00\x00\x00")
    out.extend(swapped[0x11AF8:0x123C4])
    out.extend(b"\x00\x00\x00\x00")
    out.extend(swapped[0x123C4:0x12410])
    out.extend(swapped[0x1248C:0x12494])

    if len(out) != PC_MIS_SIZE:
        raise AssertionError(f"Internal error: converted size {len(out)} != {PC_MIS_SIZE}")

    # Squad / weapon descriptors at PC 0x11278 + i*8 (shift -12 from 3DO)
    for i in range(10):
        pc_off = 0x11278 + i * 8
        tdo_off = pc_off - 12
        out[pc_off : pc_off + 4] = d3do[tdo_off : tdo_off + 4]
        ptr3do = struct.unpack(">I", d3do[tdo_off + 4 : tdo_off + 8])[0]
        if ptr3do != 0:
            struct.pack_into("<I", out, pc_off + 4, 0x00414340 + i * 0x320)

    # Objective / trigger byte fields at PC 0x12260 + j*0x28 (shift -16 from 3DO)
    for j in range(10):
        pc_off = 0x12260 + j * 0x28
        tdo_off = pc_off - 16
        out[pc_off : pc_off + 4] = d3do[tdo_off : tdo_off + 4]

    return bytes(out)


def load_3do_missions(source_path: str) -> Dict[str, Tuple[str, bytes]]:
    """Return {lowercase_stem: (original_name, raw_74900_bytes)} from a 3DO image or directory."""
    found: Dict[str, Tuple[str, bytes]] = {}
    if os.path.isdir(source_path):
        for root, _dirs, files in os.walk(source_path):
            for fn in files:
                full = os.path.join(root, fn)
                if os.path.getsize(full) == TDO_MIS_SIZE:
                    stem = os.path.splitext(fn)[0].lower()
                    with open(full, "rb") as fp:
                        found[stem] = (fn, fp.read())
    elif os.path.isfile(source_path):
        with OperaFSReader(source_path) as reader:
            for path, lba, size in reader.list_files():
                if size == TDO_MIS_SIZE:
                    base = os.path.basename(path)
                    stem = os.path.splitext(base)[0].lower()
                    found[stem] = (base, reader.read_file(lba, size))
    else:
        raise FileNotFoundError(f"Source path not found: {source_path}")
    return found


def import_3do_maps(
    source_path: str,
    out_root: str,
    include_dev: bool = False,
    include_all: bool = False,
) -> int:
    missions = load_3do_missions(source_path)
    if not missions:
        print(f"ERROR: No 74,900-byte 3DO mission files found in {source_path}", file=sys.stderr)
        return 1

    out_dir = os.path.join(out_root, "missions")
    os.makedirs(out_dir, exist_ok=True)

    allowed = CUT_3DO_MAPS if include_dev else CURATED_3DO_MAPS
    written = 0
    for stem, (orig_name, raw_bytes) in sorted(missions.items()):
        if not include_all and stem not in allowed:
            continue
        if stem in CUT_3DO_MAPS:
            out_name, label = CUT_3DO_MAPS[stem]
        else:
            out_name = f"{orig_name}.mis" if not orig_name.lower().endswith(".mis") else orig_name
            label = f"3DO Map: {orig_name}"

        pc_bytes = convert_3do_mis_to_pc(raw_bytes)
        out_path = os.path.join(out_dir, out_name)
        with open(out_path, "wb") as fp:
            fp.write(pc_bytes)
        sha = hashlib.sha256(pc_bytes).hexdigest()[:12]
        print(f"  [OK] {out_name:16s} ({len(pc_bytes)} B, sha256:{sha}...)  -- {label}")
        written += 1

    print(f"\nImported {written} 3DO mission(s) into {out_dir}")
    if not include_all and written < len(allowed):
        missing = sorted(set(allowed.keys()) - set(missions.keys()))
        print(f"WARNING: Missing expected maps: {', '.join(missing)}", file=sys.stderr)
    return 0 if written > 0 else 1


# ---------------------------------------------------------------------------
# 3DO Japan SDX2 AIFC -> PC 22,050 Hz 16-bit mono PCM WAV + FastFile packer
# ---------------------------------------------------------------------------

_SDX2_DELTA = [
    ((u - 256) * abs(u - 256) * 2) if u >= 128 else (u * u * 2)
    for u in range(256)
]


def decode_aifc_sdx2_to_wav(raw: bytes) -> bytes:
    """Decode a 3DO mono SDX2 AIFC file to a standard 22,050 Hz 16-bit LE PCM RIFF WAVE."""
    ssnd_idx = raw.find(b"SSND")
    if ssnd_idx < 0 or ssnd_idx + 16 > len(raw):
        raise ValueError("Missing SSND chunk in AIFC voice clip")
    ssnd_sz = struct.unpack(">I", raw[ssnd_idx + 4 : ssnd_idx + 8])[0]
    sdx_data = raw[ssnd_idx + 16 : ssnd_idx + 8 + ssnd_sz]

    samples = array.array("h")
    delta_lut = _SDX2_DELTA
    s = 0
    for u in sdx_data:
        d = delta_lut[u]
        if u & 1:
            s += d
            if s > 32767:
                s = 32767
            elif s < -32768:
                s = -32768
        else:
            s = d
            if s > 32767:
                s = 32767
            elif s < -32768:
                s = -32768
        samples.append(s)

    if sys.byteorder != "little":
        samples.byteswap()
    pcm = samples.tobytes()
    data_sz = len(pcm)
    # Standard 44-byte RIFF WAVE header (PCM, 1 ch, 22050 Hz, 16-bit, 44100 B/s, align 2)
    hdr = struct.pack(
        "<4sI4s4sIHHIIHH4sI",
        b"RIFF",
        36 + data_sz,
        b"WAVE",
        b"fmt ",
        16,
        1,
        1,
        22050,
        44100,
        2,
        16,
        b"data",
        data_sz,
    )
    return hdr + pcm


def read_fastfile_entries(ff_path: str) -> Dict[str, bytes]:
    """Read all entries from an existing PC FastFile (.FF) into {UPPER_NAME: bytes}."""
    out: Dict[str, bytes] = {}
    if not os.path.isfile(ff_path):
        return out
    with open(ff_path, "rb") as fp:
        data = fp.read()
    if len(data) < 4:
        return out
    count = struct.unpack("<I", data[0:4])[0]
    entries = []
    for i in range(count):
        off = 4 + i * 17
        if off + 17 > len(data):
            break
        foff = struct.unpack("<I", data[off : off + 4])[0]
        name = data[off + 4 : off + 17].split(b"\x00", 1)[0].decode("ascii", "replace")
        entries.append((foff, name))
    for i in range(len(entries) - 1):
        foff, name = entries[i]
        next_off = entries[i + 1][0]
        if name:
            out[name.upper()] = data[foff:next_off]
    return out


def write_fastfile(out_path: str, entries: Dict[str, bytes]) -> None:
    """Pack {UPPER_NAME: wav_bytes} into a retail-compatible PC FastFile (.FF)."""
    # FastFile_Open uses case-insensitive/ASCII bsearch, so sort keys by uppercase ASCII.
    sorted_keys = sorted(entries.keys(), key=lambda s: s.upper())
    count = len(sorted_keys) + 1  # +1 trailing sentinel entry
    header_size = 4 + count * 17
    offsets: List[int] = []
    cur = header_size
    for k in sorted_keys:
        offsets.append(cur)
        cur += len(entries[k])
    total_size = cur

    with open(out_path, "wb") as fp:
        fp.write(struct.pack("<I", count))
        for k, off in zip(sorted_keys, offsets):
            name_bytes = k.upper().encode("ascii", "replace")[:12]
            name_padded = name_bytes + b"\x00" * (13 - len(name_bytes))
            fp.write(struct.pack("<I", off) + name_padded)
        # Sentinel entry: offset = total_size, empty name
        fp.write(struct.pack("<I", total_size) + b"\x00" * 13)
        for k in sorted_keys:
            fp.write(entries[k])


JP_BANK_MAP = {
    "a":        ("VOICEA.FF",   "VOICEA\\VOICEA.FF"),
    "b":        ("VOICEB.FF",   "VOICEB\\VOICEB.FF"),
    "c":        ("VOICEC.FF",   "VOICEC\\VOICEC.FF"),
    "d":        ("VOICED.FF",   "VOICED\\VOICED.FF"),
    "e":        ("VOICEE.FF",   "VOICEE\\VOICEE.FF"),
    "campaign": ("CAMPAIGN.FF", "CAMPAIGN\\CAMPAIGN.FF"),
}


def import_3do_jp_voice(source_path: str, out_root: str, pc_data_dir: Optional[str] = None) -> int:
    banks: Dict[str, Dict[str, bytes]] = {k: {} for k in JP_BANK_MAP}

    def add_clip(bank_key: str, raw_name: str, raw_bytes: bytes) -> None:
        stem = os.path.splitext(raw_name)[0].upper()
        wav_name = f"{stem}.WAV"
        banks[bank_key][wav_name] = decode_aifc_sdx2_to_wav(raw_bytes)

    total_clips = 0
    if os.path.isdir(source_path):
        for root, _dirs, files in os.walk(source_path):
            sub = os.path.basename(root).lower()
            if sub not in JP_BANK_MAP:
                continue
            for fn in sorted(files):
                if fn.lower() == "silence.aifc":
                    continue
                with open(os.path.join(root, fn), "rb") as fp:
                    add_clip(sub, fn, fp.read())
                    total_clips += 1
    elif os.path.isfile(source_path):
        with OperaFSReader(source_path) as reader:
            for path, lba, size in reader.list_files():
                parts = path.split("/")
                # Expected: SpaceHulk/Sound/JapaneseSpeech/<Bank>/<Clip>
                if len(parts) >= 5 and parts[2].lower() == "japanesespeech":
                    bank_key = parts[3].lower()
                    if bank_key in JP_BANK_MAP:
                        add_clip(bank_key, parts[4], reader.read_file(lba, size))
                        total_clips += 1
    else:
        raise FileNotFoundError(f"Source path not found: {source_path}")

    if total_clips == 0:
        print(f"ERROR: No JapaneseSpeech clips found in {source_path}", file=sys.stderr)
        return 1

    out_dir = os.path.join(out_root, "voice_jp")
    os.makedirs(out_dir, exist_ok=True)

    # Auto-detect PC English voice dir for filling PC-only lines if --pc-data not explicitly passed
    en_root = None
    if pc_data_dir:
        cand = os.path.join(pc_data_dir, "HULKDATA", "SOUND", "ENGLISH")
        if os.path.isdir(cand):
            en_root = cand
    else:
        for cand in [
            os.path.join("data", "HULKDATA", "SOUND", "ENGLISH"),
            os.path.join("HULKDATA", "SOUND", "ENGLISH"),
        ]:
            if os.path.isdir(cand):
                en_root = cand
                break

    for bank_key, (ff_name, en_rel) in JP_BANK_MAP.items():
        entries = banks[bank_key]
        jp_count = len(entries)
        filled = 0
        if en_root:
            en_entries = read_fastfile_entries(os.path.join(en_root, en_rel))
            for k, v in en_entries.items():
                if k not in entries:
                    entries[k] = v
                    filled += 1
        out_ff = os.path.join(out_dir, ff_name)
        write_fastfile(out_ff, entries)
        mb = os.path.getsize(out_ff) / (1024.0 * 1024.0)
        fill_note = f" (+{filled} EN fallback)" if filled else ""
        print(f"  [OK] {ff_name:12s} ({mb:5.1f} MB, {jp_count:3d} JP clips{fill_note})")

    print(f"\nImported {total_clips} 3DO Japan voice clips into {out_dir}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Import optional cross-port assets from user-owned 3DO retail discs into user/extras/."
    )
    parser.add_argument(
        "--3do-maps",
        dest="tdo_maps",
        metavar="DISC_OR_DIR",
        help="Path to retail 3DO USA disc image (.bin/.iso) or extracted SpaceHulk/Missions directory.",
    )
    parser.add_argument(
        "--3do-jp-voice",
        dest="tdo_jp_voice",
        metavar="DISC_OR_DIR",
        help="Path to retail 3DO Japan disc image (.bin/.iso) or extracted JapaneseSpeech directory.",
    )
    parser.add_argument(
        "--pc-data",
        dest="pc_data",
        metavar="DIR",
        help="Optional PC game root containing HULKDATA/ to fill PC-only voice lines with EN fallback.",
    )
    parser.add_argument(
        "--include-dev-maps",
        action="store_true",
        help="With --3do-maps, also import the 5 minor drafts & dev test rooms (cmp02a, cmp04a, CMP04good, nicktest, OBJTEST).",
    )
    parser.add_argument(
        "--all-maps",
        action="store_true",
        help="With --3do-maps, convert all 71 3DO maps instead of only the curated cut maps.",
    )
    parser.add_argument(
        "--out",
        default="user/extras",
        metavar="DIR",
        help="Output root directory (default: user/extras).",
    )
    args = parser.parse_args()

    if not args.tdo_maps and not args.tdo_jp_voice:
        parser.print_help()
        return 1

    rc = 0
    if args.tdo_maps:
        rc |= import_3do_maps(
            args.tdo_maps,
            args.out,
            include_dev=args.include_dev_maps,
            include_all=args.all_maps,
        )
    if args.tdo_jp_voice:
        rc |= import_3do_jp_voice(args.tdo_jp_voice, args.out, pc_data_dir=args.pc_data)
    return rc


if __name__ == "__main__":
    sys.exit(main())
