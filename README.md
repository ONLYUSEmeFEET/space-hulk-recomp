# Space Hulk: Vengeance of the Blood Angels – Windows 11 Port

An accurate port of the 1996 PC release of *Space Hulk: Vengeance of the Blood Angels* to modern Windows.

> [!IMPORTANT]
> This repository contains **no game data**. You need your own retail PC CD/ISO.

## Approach

The work follows an **oracle-first** plan (see [docs/audit/2026-12-11_audit.md](docs/audit/2026-12-11_audit.md)):

1. **Phase 1 – `hulkhost` (current):** a 32-bit host maps the **unmodified** retail `HULKW95.EXE` at its original base address `0x00400000` and binds its Windows imports to host shims:
   - DirectDraw → system-memory surfaces, GDI presentation
   - DirectSound → SDL2 software mixer
   - DirectPlay → stub
   - Registry → `user\registry.ini`
   
   All game logic that runs is the original 1996 code. This is both a playable Windows 11 build and the ground truth for everything that follows.
2. **Phase 2:** original functions are replaced one at a time by C reimplementations. Each one is A/B-verified against the original on identical game state; byte-exact results are required to merge.
3. **Phase 3:** once every game function is replaced, a standalone native x86 build and then an x64 build. Both must reproduce the recorded replay corpus exactly.
4. **Phase 4+:** opt-in modernizations (widescreen, interpolation, modern controls). Later: cut content, editor, multiplayer.

The earlier hand-written reimplementation lives in [`legacy/`](legacy/) for reference only. It is **not** a base for new work (git tag `legacy-reimpl-2026-12-11`).

## Requirements

- Windows 10/11 (x64; the host runs as a 32-bit process under WoW64)
- MSYS2 with `mingw-w64-i686-gcc` and `mingw-w64-i686-SDL2` (`C:\msys64`), plus `mingw32-make` from UCRT64
- Python 3.10+ (asset tools)
- Your retail PC disc image

## Quick start

```powershell
# 1. Extract HULKDATA from your retail ISO and verify it against the manifest
python tools\extract_assets.py --pc-iso "<path-to-retail-pc-iso>" --out data --verify
python tools\retail_manifest.py verify data\HULKDATA manifests\retail_pc_hulkdata.sha256

# 2. Build the host (pinned toolchain)
powershell -ExecutionPolicy Bypass -File tools\build.ps1

# 3. Run the original game
.\build\hulkhost.exe --windowed 3
```

The first time you run it, the original `HULKSET.EXE` configuration dialog opens, just as it did in 1996. It runs inside the same host, and its settings go to `build\user\registry.ini` instead of the Windows registry.

### Host options

| Option | Meaning |
|---|---|
| `--windowed [N]` | Resizable window, initial client size N×(320×240) (default: borderless full-screen window) |
| `--root <dir>` | Directory containing `HULKDATA\` (auto-detected: `data\` next to or above the host) |
| `--script <file>` | Frame-indexed input/capture script (see `src/host/script.h`, examples in `tests/scripts/`) |
| `--shot-every N` | Save the front buffer every N presented frames to `user\shots\` |
| `--exit-after N` | Terminate after N presented frames |
| `--setup` | Run the original `HULKSET.EXE` configuration program |
| `--mission <NAME>` | Skip intro movies and menus; jump straight to a mission (e.g. `TUT1`, `TUT3`, `CMP01`) |
| `--deterministic` | Virtual clock, fixed RNG seed, and serialized mission timers |
| `--fast` | Skip wall-clock waits in deterministic mode (for fast headless recording/replay) |
| `--seed <N>` | Override deterministic RNG seed (default `0x00125295`, original `0x00432880`) |
| `--record <file.shrec>` | Record per-frame inputs plus `sim_hash` and `fb_hash` (implies `--deterministic`) |
| `--replay <file.shrec>` | Replay a `.shrec` and verify every frame's `sim_hash` and `fb_hash` bit-for-bit |
| `--max-frames <N>` | Stop recording after `N` mission frames |
| `--log <file>` | Log path (default `user\hulkhost.log`) |

### Phase 1 Determinism Gate

```powershell
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -VerifyOracle
# Or record fresh 500-frame traces and replay each twice:
powershell -ExecutionPolicy Bypass -File tools\test_p1_determinism.ps1 -Frames 500
```

The host only accepts the retail binaries listed in [manifests/retail_pc_hulkdata.sha256](manifests/retail_pc_hulkdata.sha256), and refuses any other version.

## Repository layout

```text
src/host/        Phase 1 host: PE loader, import shims, script runner
tools/           build.ps1, retail_manifest.py, extract_assets.py, dev helpers
manifests/       SHA-256 manifest of the retail HULKDATA tree (hashes only)
tests/scripts/   Input/capture scripts for unattended runs
docs/audit/      Engineering audit and re-baseline plan
docs/reverse_engineering/  RE notes (evidence, not ground truth; verify against the binary)
legacy/          Pre-audit hand reimplementation (reference only)
```
