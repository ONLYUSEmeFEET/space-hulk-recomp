#!/usr/bin/env python3
"""Retail asset manifest: generate or verify SHA-256 hashes of a HULKDATA tree.

The manifest only contains file names, sizes and hashes (no game data), so it is
safe to commit. Every tool and test that consumes retail data should call
`verify` first and refuse to run against unknown inputs.

Usage:
  python tools/retail_manifest.py generate data/HULKDATA manifests/retail_pc_hulkdata.sha256
  python tools/retail_manifest.py verify   data/HULKDATA manifests/retail_pc_hulkdata.sha256
"""

import hashlib
import sys
from pathlib import Path


def hash_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as fp:
        for chunk in iter(lambda: fp.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def scan(root: Path) -> dict:
    out = {}
    for p in sorted(root.rglob("*")):
        if p.is_file():
            rel = p.relative_to(root).as_posix().upper()
            out[rel] = (p.stat().st_size, hash_file(p))
    return out


def generate(root: Path, manifest: Path) -> int:
    entries = scan(root)
    manifest.parent.mkdir(parents=True, exist_ok=True)
    with open(manifest, "w", newline="\n") as fp:
        fp.write("# sha256  size  path (relative to HULKDATA, upper-case)\n")
        for rel, (size, digest) in entries.items():
            fp.write(f"{digest}  {size}  {rel}\n")
    print(f"[manifest] wrote {len(entries)} entries to {manifest}")
    return 0


def verify(root: Path, manifest: Path) -> int:
    expected = {}
    for line in manifest.read_text().splitlines():
        if not line or line.startswith("#"):
            continue
        digest, size, rel = line.split(None, 2)
        expected[rel] = (int(size), digest)
    actual = scan(root)
    missing = sorted(set(expected) - set(actual))
    extra = sorted(set(actual) - set(expected))
    mismatched = sorted(r for r in expected if r in actual and actual[r] != expected[r])
    for r in missing:
        print(f"[manifest] MISSING   {r}")
    for r in mismatched:
        print(f"[manifest] MISMATCH  {r}")
    for r in extra:
        print(f"[manifest] EXTRA     {r} (ignored)")
    ok = not missing and not mismatched
    print(f"[manifest] {'OK' if ok else 'FAILED'}: {len(expected)} expected, "
          f"{len(missing)} missing, {len(mismatched)} mismatched, {len(extra)} extra")
    return 0 if ok else 1


def main(argv) -> int:
    if len(argv) != 4 or argv[1] not in ("generate", "verify"):
        print(__doc__)
        return 2
    root, manifest = Path(argv[2]), Path(argv[3])
    return generate(root, manifest) if argv[1] == "generate" else verify(root, manifest)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
