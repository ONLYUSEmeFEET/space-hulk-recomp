#!/usr/bin/env python3
"""Inspect a .shrec oracle recording file."""
import struct
import sys
from pathlib import Path

HDR_FMT = "<IIBB2sII12s65s3s"
FRM_FMT = "<IIIIIIIIIIIIQQ"

def inspect(path: Path) -> int:
    data = path.read_bytes()
    hsz = struct.calcsize(HDR_FMT)
    fsz = struct.calcsize(FRM_FMT)
    magic, ver, midx, pterm, _, seed, fcnt, mname, sha, _ = struct.unpack_from(HDR_FMT, data, 0)
    assert magic == 0x43455248, f"bad magic 0x{magic:08x}"
    mname = mname.split(b"\0", 1)[0].decode("ascii", "replace")
    sha = sha.split(b"\0", 1)[0].decode("ascii", "replace")
    frames = [struct.unpack_from(FRM_FMT, data, hsz + i * fsz) for i in range(fcnt)]
    inp_frames = sum(1 for f in frames if f[1] != 0 or f[2] != 0 or f[4] != 0)
    uniq_sim = len({f[12] for f in frames})
    uniq_fb = len({f[13] for f in frames})
    v0 = frames[0][10] if frames else 0
    v1 = frames[-1][10] if frames else 0
    print(f"{path.name}: v{ver} mission={mname} (idx={midx}) seed=0x{seed:08X} frames={fcnt}")
    print(f"  exe_sha256={sha}")
    print(f"  input_frames={inp_frames} unique_sim={uniq_sim} unique_fb={uniq_fb} vclock={v0}..{v1} ms")
    if frames:
        print(f"  frame[0]   sim={frames[0][12]:016X} fb={frames[0][13]:016X}")
        print(f"  frame[-1]  sim={frames[-1][12]:016X} fb={frames[-1][13]:016X}")
    return 0

if __name__ == "__main__":
    for p in sys.argv[1:]:
        inspect(Path(p))
