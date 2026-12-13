#!/usr/bin/env python3
"""
Cross-Port Asset Importer for Space Hulk: Vengeance of the Blood Angels (Enhanced).

Clean-room Python 3 (stdlib-only) utility that extracts optional cross-port assets
from the user's own legally owned retail 3DO disc images (or extracted folders)
and converts them into PC-native formats under `user/extras/`.

Supported workflows:
  --3do-maps <disc_or_dir>  Extract & convert the 3 genuinely distinct cut/alternate
                            3DO retail missions (`cmp08a`, `cmp09a`, `cmp10a`) to
                            74,796-byte PC LE `.mis` files in `<out>/missions/`.
                            Add `--include-dev-maps` for the 5 minor drafts & dev test
                            stubs (`cmp02a`, `cmp04a`, `CMP04good`, `nicktest`, `OBJTEST`).
                            Add `--all-maps` to convert all 71 3DO maps.

Format verification:
  The 3DO-to-PC `.mis` converter was verified bit-exact (63 / 63 retail PC missions,
  0 byte differences across 4,712,148 bytes) against the retail PC CD `HULKDATA/Missions/*.mis`.
"""

import argparse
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

    if not args.tdo_maps:
        parser.print_help()
        return 1

    if args.tdo_maps:
        return import_3do_maps(
            args.tdo_maps,
            args.out,
            include_dev=args.include_dev_maps,
            include_all=args.all_maps,
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
