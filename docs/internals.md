# Space Hulk: Vengeance of the Blood Angels Recomp (Vanilla): Technical Internals

This document covers the oracle-first binary lifting architecture, verification gates, UDP netcode shim, and developer CLI flags for the `v1.1.0-vanilla` (`vanilla`) branch of `space-hulk-recomp`.

## Oracle-First Architecture

The project follows an oracle-first architecture (see [`docs/REIMPL_STATUS.md`](REIMPL_STATUS.md) and [`docs/reverse_engineering/`](reverse_engineering/)):

1. **Phase 1: Oracle Host (`hulkhost.exe`):** Maps unmodified 32-bit `HULKW95.EXE` at `0x00400000` over DirectDraw, DirectSound, WinMM, and virtual Registry shims with deterministic `.shrec` record/replay.
2. **Phase 2: Verified C11 Lifts (`src/reimpl/`):** 642 retail game functions plus 212 HAL/CRT/Audio/Netplay/Entry functions (854 total across 35 modules) replaced and A/B verified against the unmodified oracle.
3. **Phase 3: Standalone Native x64 (`hulk_x64.exe`, `v1.1.0-vanilla`):** Runs 100% native C11 x64 with zero guest `.text` execution (`PAGE_NOACCESS`, native DEP + ASLR). Retail `HULKW95.EXE` is loaded strictly as data-only for `.rdata`/`.data`.

*(Pre-audit prototype history is preserved on git tag `legacy-reimpl-2026-12-11`.)*

## Retail Verification & Parity

- **Retail Binary SHA-256 (`HULKDATA\BIN\HULKW95.EXE`):** `0452557a32831006feb616b2335df6bd2619b25e7ef42b8ad98ab7eb2cdd18f8`.
- **Bit-Exact Determinism:** Verified frame-for-frame identical on simulation state (`sim_hash`) and 8-bit framebuffer + palette (`fb_hash`) across 7 deterministic `.shrec` replays (12,200 frames including a 10,000-frame steady-state soak) and all 69/69 missions.
- **Audio Streaming Fix:** Resolves the retail `AudioStream_Poll` chunk-boundary spin-drain bug and adds sub-block DirectSound cursor interpolation.
- **UDP DirectPlay 1.0 Shim:** Native WinSock2 UDP shim interoperable across `hulk_x64.exe`, `hulk_standalone.exe`, and unmodified `HULKW95.EXE` (`hulkhost.exe --no-reimpl`).

## Developer, Oracle & Replay CLI Flags

| Flag | Purpose |
| :--- | :--- |
| `--script <file>` | Run frame-indexed input/capture script (`src/host/script.h`, `tests/scripts/`) |
| `--shot-every N` | Dump front buffer every `N` flips to `user\shots\` |
| `--exit-after N` | Terminate cleanly after `N` presented flips |
| `--setup` | Run `HULKSET.EXE` (`hulkhost.exe`) or seed `user\registry.ini` (`hulk_x64.exe`) |
| `--deterministic` / `--fast` / `--seed <N>` | Virtual clock, fixed RNG (`0x00125295`), zero wall-clock wait |
| `--record <file.shrec>` / `--replay <file.shrec>` / `--max-frames <N>` | Record or verify per-frame `sim_hash` and `fb_hash` |
| `--ab-verify` / `--no-reimpl` | Per-call oracle A/B compare or unmodified `HULKW95.EXE` (`hulkhost.exe`) |
| `--log <file>` | Custom log path (default `user\hulkhost.log`) |

## Build & Verification Gates

```powershell
python tools\retail_manifest.py verify data\HULKDATA manifests\retail_pc_hulkdata.sha256
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -VerifyOracle -VerifyAB -VerifyMissions
powershell -ExecutionPolicy Bypass -File tools\test_p3_multiplayer.ps1 -TestMode All
powershell -ExecutionPolicy Bypass -File tools\package_release.ps1 -Version v1.1.0-vanilla
```
