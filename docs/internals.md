# Space Hulk: Vengeance of the Blood Angels Recomp: Technical Internals

This document covers the oracle-first binary lifting architecture, verification gates, netcode protocol, cross-port importer commands, and developer CLI flags for `space-hulk-recomp`.

## Oracle-First Architecture & Milestones

The project follows an oracle-first architecture (see [`docs/REIMPL_STATUS.md`](REIMPL_STATUS.md) and [`docs/reverse_engineering/`](reverse_engineering/)):

1. **Phase 1: Oracle Host (`hulkhost.exe`):** Maps unmodified 32-bit `HULKW95.EXE` at `0x00400000` over DirectDraw, DirectSound, WinMM, and virtual Registry shims with deterministic `.shrec` record/replay.
2. **Phase 2: Verified C11 Lifts (`src/reimpl/`):** 642 retail game functions plus 212 HAL/CRT/Audio/Netplay/Entry functions (854 total across 35 modules) replaced and A/B verified against the unmodified oracle.
3. **Phase 3: Standalone Native x64 (`hulk_x64.exe`, `v1.1.0-vanilla`):** Runs 100% native C11 x64 with zero guest `.text` execution (`PAGE_NOACCESS`, native DEP + ASLR). Retail `HULKW95.EXE` is loaded strictly as read-only data for `.rdata`/`.data`.
4. **Phase 4 & 5: Enhanced OpenGL 3.3 Remaster (`hulk_enhanced_x64.exe`, `v3.0.0-enhanced`):** Opt-in OpenGL 3.3 Core 3D world renderer, sub-frame interpolation over the deterministic 12.5 Hz simulation, Squad PIP Helmet-Cams, Gothic `F10` overlay, and `F8` live toggle to bit-exact Authentic 1996 mode.

*(Pre-audit prototype history is preserved on git tag `legacy-reimpl-2026-12-11`.)*

## Retail Verification & Parity

- **Retail Binary SHA-256 (`HULKDATA\BIN\HULKW95.EXE`):** `0452557a32831006feb616b2335df6bd2619b25e7ef42b8ad98ab7eb2cdd18f8`.
- **Bit-Exact Determinism:** Verified frame-for-frame identical on simulation state (`sim_hash`) and 8-bit framebuffer + palette (`fb_hash`) across 7 deterministic `.shrec` replays (12,200 frames including a 10,000-frame steady-state soak) and all 69/69 missions.
- **Audio Streaming Fix:** Resolves the retail `AudioStream_Poll` chunk-boundary spin-drain bug and adds sub-block DirectSound cursor interpolation.

## Netcode (`SHDP` v2) & Multi-Instance

- **WinSock2 UDP DirectPlay 1.0 Shim:** Backward-compatible UDP `SHDP` v2 ping and capability negotiation, wire-interoperable across `hulk_x64.exe`, `hulk_enhanced_x64.exe`, `hulk_standalone.exe`, and `hulkhost.exe --no-reimpl`.
- **Mission Streaming:** Custom 74,796-byte `.mis` files and imported 3DO cut maps stream from host to MPv2 clients with SHA-256 verification into `user\extras\missions\mp_cache\`.
- **Local Same-PC Tiled MP:**
  ```powershell
  powershell -ExecutionPolicy Bypass -File tools\launch_local_mp.ps1 -Players 2 -Mode enhanced
  ```
  Uses `--gamepad-index 0..3`, `--bg-gamepad`, `--window-pos`, and `--window-size`.

## Cross-Port 3DO Importer Commands

```powershell
# Import curated cut/alternate 3DO USA missions (cmp08a, cmp09a, cmp10a)
# Add --include-dev-maps for minor drafts and dev stubs
python tools\import_crossport.py --3do-maps "<path-to-3do-usa.bin>" --out user\extras

# Import all 2,361 Japanese voice clips from retail 3DO Japan disc
python tools\import_crossport.py --3do-jp-voice "<path-to-3do-japan.bin>" --out user\extras
```

## Developer, Oracle & Capture CLI Flags

| Flag | Purpose |
| :--- | :--- |
| `--script <file>` | Run frame-indexed input/capture script (`src/host/script.h`, `tests/scripts/`) |
| `--shot-every N` | Dump 320x240 guest buffer every `N` flips to `user\shots\` |
| `--gl-shot-every N` | Dump native OpenGL 3.3 framebuffer every `N` flips to `user\shots\` |
| `--exit-after N` | Terminate cleanly after `N` presented flips |
| `--setup` | Run `HULKSET.EXE` (`hulkhost.exe`) or seed `user\registry.ini` (`hulk_x64.exe`) |
| `--deterministic` / `--fast` / `--seed <N>` | Virtual clock, fixed RNG (`0x00125295`), zero wall-clock wait |
| `--record <file.shrec>` / `--replay <file.shrec>` / `--max-frames <N>` | Record or verify per-frame `sim_hash` and `fb_hash` |
| `--ab-verify` / `--no-reimpl` | Per-call oracle A/B compare or unmodified `HULKW95.EXE` (`hulkhost.exe`) |
| `--log <file>` | Custom log path (default `user\hulkhost.log`) |

## Build & Verification Gates

Requires MSYS2 `mingw-w64-ucrt-x86_64-{gcc,SDL2,make}` for x64 and `mingw-w64-i686-{gcc,SDL2}` for 32-bit `hulkhost.exe` / `hulk_standalone.exe`:

```powershell
python tools\retail_manifest.py verify data\HULKDATA manifests\retail_pc_hulkdata.sha256
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -VerifyOracle -VerifyAB -VerifyMissions
powershell -ExecutionPolicy Bypass -File tools\test_p3_multiplayer.ps1 -TestMode All
powershell -ExecutionPolicy Bypass -File tools\package_release.ps1 -Version v3.0.0-enhanced
```

## Repository Layout

```text
src/host/          Native host, PE loader, shims, config, gamepad, oracle/replay
src/reimpl/        854 native C11 reimplemented functions (35 modules)
tools/             build.ps1, package_release.ps1, verification & asset tools
manifests/         SHA-256 manifest of retail HULKDATA (hashes only)
tests/replays/     Deterministic .shrec oracle verification replays
tests/scripts/     Input/capture scripts for unattended runs
docs/              REIMPL_STATUS.md, audit report, screenshots, and internals.md
```
