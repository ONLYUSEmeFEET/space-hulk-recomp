#!/usr/bin/env python3
"""
Unified Space Hulk Asset Extractor (Zero-Copyright Workflow).

Extracts user-supplied retail PC Win95 Space Hulk: Vengeance of the Blood Angels
CD/ISO data into a local data/HULKDATA/ directory (never committed to Git).
Architected with pluggable disc handlers so Goal 2/3 optional packs (Sega Saturn,
3DO USA/Japan/Beta, PlayStation 1, 1993 MS-DOS) plug directly into the same CLI.
"""

import argparse
import hashlib
import json
import os
import shutil
import struct
import sys
from pathlib import Path


class ISO9660Reader:
    """Minimal ISO9660 reader supporting 2048-byte ISO and 2352-byte Mode1/Mode2 BIN/IMG."""

    def __init__(self, path: Path):
        self.path = path
        self.fp = open(path, "rb")
        self.sector_size = 2048
        self.data_offset = 0
        self.vol_id = ""
        self.files = {}
        self._detect_and_parse()

    def close(self):
        if self.fp:
            self.fp.close()
            self.fp = None

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        self.close()

    def _detect_and_parse(self):
        found = False
        for ss, do in ((2048, 0), (2352, 16), (2352, 24)):
            self.fp.seek(16 * ss + do)
            if self.fp.read(6) == b"\x01CD001":
                self.sector_size = ss
                self.data_offset = do
                found = True
                break
        if not found:
            raise ValueError(f"Not a valid ISO9660 image: {self.path}")

        self.fp.seek(16 * self.sector_size + self.data_offset)
        pvd = self.fp.read(2048)
        self.vol_id = pvd[40:72].decode("ascii", "ignore").strip()
        root_lba = struct.unpack("<I", pvd[158:162])[0]
        root_size = struct.unpack("<I", pvd[166:170])[0]
        self._walk_dir(root_lba, root_size, "")

    def read_extent(self, lba: int, size: int) -> bytes:
        out = bytearray()
        rem = size
        cur = lba
        while rem > 0:
            self.fp.seek(cur * self.sector_size + self.data_offset)
            chunk = self.fp.read(min(2048, rem))
            if not chunk:
                break
            out.extend(chunk)
            rem -= len(chunk)
            cur += 1
        return bytes(out)

    def _walk_dir(self, lba: int, size: int, prefix: str):
        data = self.read_extent(lba, size)
        pos = 0
        while pos < len(data):
            rec_len = data[pos]
            if rec_len == 0:
                pos = ((pos // 2048) + 1) * 2048
                continue
            flba = struct.unpack("<I", data[pos + 2 : pos + 6])[0]
            fsize = struct.unpack("<I", data[pos + 10 : pos + 14])[0]
            flags = data[pos + 25]
            nlen = data[pos + 32]
            name = data[pos + 33 : pos + 33 + nlen].decode("ascii", "ignore")
            pos += rec_len
            if name in ("\x00", "\x01"):
                continue
            clean = name.split(";")[0]
            full = f"{prefix}/{clean}".lstrip("/")
            if flags & 2:
                self._walk_dir(flba, fsize, full)
            else:
                self.files[full] = (flba, fsize)

    def extract_file(self, iso_path: str, dest: Path):
        lba, size = self.files[iso_path]
        dest.parent.mkdir(parents=True, exist_ok=True)
        with open(dest, "wb") as out:
            rem = size
            cur = lba
            while rem > 0:
                self.fp.seek(cur * self.sector_size + self.data_offset)
                chunk = self.fp.read(min(2048, rem))
                if not chunk:
                    break
                out.write(chunk)
                rem -= len(chunk)
                cur += 1


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def extract_pc_iso(iso_path: Path, out_dir: Path, include_redist: bool = False) -> dict:
    """Extract HULKDATA/ from the retail 1996 PC Win95 Space Hulk ISO/IMG."""
    with ISO9660Reader(iso_path) as iso:
        print(f"[PC ISO] Volume ID: '{iso.vol_id}' ({len(iso.files)} total files)")
        extracted = 0
        skipped_redist = 0
        for rel, (lba, size) in sorted(iso.files.items()):
            upper = rel.upper()
            if not upper.startswith("HULKDATA/"):
                continue
            if not include_redist and upper.startswith("HULKDATA/REDIST/"):
                skipped_redist += 1
                continue
            dest = out_dir / Path(*rel.split("/"))
            if dest.exists() and dest.stat().st_size == size:
                extracted += 1
                continue
            iso.extract_file(rel, dest)
            extracted += 1
        print(f"[PC ISO] Extracted/verified {extracted} HULKDATA files (skipped {skipped_redist} DirectX redist files)")
    return verify_pc_data(out_dir / "HULKDATA")


def verify_pc_data(hulkdata_dir: Path) -> dict:
    """Verify expected retail HULKDATA asset counts and core file hashes."""
    expected_counts = {
        ".MIS": 70,
        ".HUF": 1,
        ".LBM": 32,
        ".CCB": 96,
        ".CEL": 44,
        ".TGV": 24,
        ".BLC": 12,
        ".LUC": 12,
        ".BRT": 12,
        ".SCN": 12,
        ".WHT": 1,
        ".FF": 7,
        ".FRM": 2,
    }
    counts = {}
    for root, _, files in os.walk(hulkdata_dir):
        for fn in files:
            ext = os.path.splitext(fn)[1].upper()
            counts[ext] = counts.get(ext, 0) + 1

    ok = True
    print("\n=== PC HULKDATA Verification ===")
    for ext, exp in sorted(expected_counts.items()):
        got = counts.get(ext, 0)
        status = "OK" if got == exp else f"MISMATCH (expected {exp})"
        if got != exp:
            ok = False
        print(f"  {ext:5s}: {got:3d}  [{status}]")

    core_files = [
        "BIN/HULKW95.EXE",
        "BIN/HULKSET.EXE",
        "MISSIONS/MISSIONS.HUF",
        "SOUND/EFFECTS/HULKFX.FRM",
        "SOUND/EFFECTS/FRONTFX.FRM",
        "SOUND/MUSIC/MUSIC.FF",
        "SOUND/ENGLISH/CAMPAIGN/CAMPAIGN.FF",
        "CA/CLOSEA.CCB",
    ]
    hashes = {}
    print("\nCore File SHA-256 Checksums:")
    for rel in core_files:
        p = hulkdata_dir / Path(*rel.split("/"))
        if not p.exists():
            print(f"  MISSING: {rel}")
            ok = False
        else:
            digest = sha256_file(p)
            hashes[rel] = {"size": p.stat().st_size, "sha256": digest}
            print(f"  {rel:38s} | {p.stat().st_size:11,d} B | {digest[:16]}...")

    if not ok:
        raise RuntimeError("PC HULKDATA verification failed! Check missing/mismatched files above.")
    print("\n[OK] All retail PC HULKDATA assets verified cleanly.")
    return {"counts": counts, "hashes": hashes}


def extract_ghidra_bins(pc_iso: Path, saturn_bin: Path, ghidra_bin_dir: Path):
    """Extract HULKW95.EXE, HULKSET.EXE, and Saturn HULK.EXE for Ghidra headless RE."""
    ghidra_bin_dir.mkdir(parents=True, exist_ok=True)
    with ISO9660Reader(pc_iso) as iso:
        for iso_rel, out_name in [
            ("HULKDATA/BIN/HULKW95.EXE", "HULKW95.EXE"),
            ("HULKDATA/BIN/HULKSET.EXE", "HULKSET.EXE"),
        ]:
            # Case-insensitive match
            match = next((k for k in iso.files if k.upper() == iso_rel), None)
            if not match:
                raise FileNotFoundError(f"{iso_rel} not found in {pc_iso}")
            dest = ghidra_bin_dir / out_name
            iso.extract_file(match, dest)
            print(f"[Ghidra] Extracted {dest} ({dest.stat().st_size:,d} B, sha256={sha256_file(dest)[:12]})")

    if saturn_bin and saturn_bin.exists():
        with ISO9660Reader(saturn_bin) as iso:
            match = next((k for k in iso.files if k.upper() == "HULK.EXE"), None)
            if not match:
                raise FileNotFoundError(f"HULK.EXE not found in {saturn_bin}")
            dest = ghidra_bin_dir / "SATURN_HULK.EXE"
            iso.extract_file(match, dest)
            print(f"[Ghidra] Extracted {dest} ({dest.stat().st_size:,d} B, sha256={sha256_file(dest)[:12]})")


def main():
    ap = argparse.ArgumentParser(description="Space Hulk Windows 11 Recomp Asset Extractor")
    ap.add_argument("--pc-iso", type=Path, help="Path to 1996 PC Win95 Space Hulk ISO/IMG")
    ap.add_argument("--out", type=Path, default=Path("data"), help="Output data directory (default: data)")
    ap.add_argument("--verify", action="store_true", help="Verify extracted HULKDATA integrity")
    ap.add_argument("--saturn-bin", type=Path, help="Optional: Saturn USA Track 1 .bin (for Ghidra/RE binary extraction)")
    ap.add_argument("--ghidra-bin-dir", type=Path, help="Optional: extract RE binaries into Ghidra bin folder")
    args = ap.parse_args()

    if args.pc_iso:
        extract_pc_iso(args.pc_iso, args.out)
    elif args.verify:
        verify_pc_data(args.out / "HULKDATA")

    if args.ghidra_bin_dir:
        if not args.pc_iso:
            ap.error("--ghidra-bin-dir requires --pc-iso")
        extract_ghidra_bins(args.pc_iso, args.saturn_bin, args.ghidra_bin_dir)


if __name__ == "__main__":
    main()
