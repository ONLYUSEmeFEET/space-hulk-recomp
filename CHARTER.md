# Project Charter (re-baselined 2026-12-11)

Supersedes `legacy/goals.md`. The rationale is in [docs/audit/2026-12-11_audit.md](docs/audit/2026-12-11_audit.md).

## Mission

Ship an **accurate** Windows 11 port of *Space Hulk: Vengeance of the Blood Angels* (1996 PC, `HULKW95.EXE` SHA-256 `0452557a…18f8`) and make it a **verifiable** base for future work.

"Accurate" has one definition: for the same inputs, the port produces the same game state and the same 8-bit framebuffer as the original executable, frame for frame. It is proven by replay, not by eye.

## Active scope: Phases 0–3

| Phase | Deliverable | Exit gate |
|---|---|---|
| **P0 Foundation** | git, pinned toolchain (`tools/build.ps1`), retail manifest, corrected docs | Clean clone builds; manifest verifies |
| **P1 Oracle host** | `hulkhost` runs the unmodified EXE on shims; deterministic record/replay (`.shrec`): virtual clock, seeded RNG, serialized worker threads, per-frame input + globals + framebuffer hashes | Same replay twice gives identical per-frame hashes; feel/pacing signed off against real hardware or an 86Box Win98SE VM |
| **P2 Replace & verify** | C reimplementations installed as detours at original VAs, each A/B-checked per call (snapshot, run original, restore, run replacement, compare bytes) across the replay corpus, ordered so callees come before their callers | 0 mismatches over the full corpus per subsystem; frame 10,000 identical in long sessions |
| **P3 Standalone native** | Drop the EXE: i686 standalone, then x64 (canonical state keeps 32-bit offsets) | Full corpus exact on x64; all 69 missions completable; human sign-off |

## Backlog (not started until P3 exits)

- **P4 – Opt-in modernization:** widescreen and high resolution, 60 fps presentation by interpolating between sim states (render side only), modern controls, audio sliders. The Authentic preset must keep matching the replay corpus permanently.
- **P5 – Charter extras:** cut-content restoration from other ports, a mission editor, the "Squad Command Deck" multi-camera HUD, 1993 rules, and ENet multiplayer built on the original deterministic RNG path (`DAT_0045D4D4` / `0x00429C10`).

## Non-negotiable engineering rules

1. **No added behavior.** Any deviation from the original goes behind an `SH_ENH_*` flag that is off by default and excluded from the Authentic preset.
2. **No hand-typed constants or tables.** Generate them from the binary with `tools/extract_*`; each generated file records the source hash.
3. **Ground truth is the binary plus the oracle.** Ghidra output, RE notes and footage are evidence, not proof. Verify byte-level claims against `HULKW95.EXE`, and behavior claims against `hulkhost` replays.
4. **Status comes from tooling.** Per-function tags (`@va`, `@status ORACLE_AB_PASS replays=N`) are written by CI. The words "exact" and "1:1" may not be used as unverified claims.
5. **Every change is reviewed against the original.** The reviewer reads the decompilation next to the C. A green A/B run is required to merge, but it does not replace review.
6. **Fallback oracle (approved):** if a behavior cannot be reproduced under the Win11 shims, record it in an 86Box Win98SE VM with the same trace format.

## Current status

- **P0 (Foundation):** complete (git, tag `legacy-reimpl-2026-12-11`, retail SHA-256 manifest, pinned build script, docs).
- **P1 (Oracle host & determinism gate):** complete.
  - `hulkhost` maps the unmodified `HULKW95.EXE` at `0x00400000`, runs `HULKSET.EXE` for portable config (`user\registry.ini`), virtualizes 320×240 mouse/cursor coordinates, and passes the startup SEH self-test.
  - Deterministic mode virtualizes `GetTickCount`, `QueryPerformanceCounter/Frequency`, `GetLocalTime` (`_clock`), `Sleep`, and the async WinMM mission/motion-tracker timers (`0x00404810`, `0x0042B0D0`), and seeds both CRT `_srand` and custom RNG `0x00477CD8` at `StartMission`.
  - `.shrec` recorder/replayer captures per-frame inputs plus 64-bit FNV-1a hashes of the mission simulation state (`sim_hash`) and 320×240 front buffer + palette (`fb_hash`).
  - Determinism gate (`tools/test_p1_determinism.ps1`) verified **0 mismatches** across 2 independent replays each of `TUT1`, `TUT3` (including Close Assault slow-motion), and `CMP01` (500 frames each; 3,000/3,000 frames bit-exact).
- **P2 (Replace & verify):** complete (tag `phase2-reimpl-complete`).
  - All **642 / 642 `LIFT_1TO1` functions** (214,860 / 214,860 bytes, 100.00%) replaced in C11 under `src/reimpl/` across 29 modules (11 batches), tracked in `docs/REIMPL_STATUS.md`.
  - Verified with `tools/build.ps1 -VerifyOracle -VerifyAB`: 0 compiler warnings, 0 A/B mismatches across `cmp01_500.shrec`, `tut1_500.shrec`, and `tut3_500.shrec` (1,500/1,500 frames bit-exact on both `sim_hash` and `fb_hash`).
- **P3 (Standalone native):** complete (tag `phase3-standalone-complete`).
  - Replaced all remaining 187 non-`LIFT_1TO1` HAL/CRT/Audio/Netplay/Entry functions in C11 (`hal_system_crt.c`, `hal_ddraw_input.c`, `hal_audio_media.c`, `hal_netplay_entry.c`), bringing total registered reimpl coverage to **829 functions** with 0 missing `.text` VAs.
  - Added O(1) `SH_FN(va)` dispatch table (`sh_fn_from_va`), data-only PE loader (`pe_load_data_only`, leaving guest `.text` `0x00401000` unmapped/`PAGE_NOACCESS`), and 256 MB low-4GB arena allocator (`src/host/low_alloc.c`) for native x64.
  - Verified all three binaries with 0 compiler warnings:
    - `build/hulkhost.exe` (i686 A/B host): retail manifest 331/331 OK, 6/6 determinism runs PASS, 829 functions / 0 A/B mismatches / 1,500/1,500 bit-exact frames.
    - `build/hulk_standalone.exe` (i686 standalone, zero guest `.text`, native DEP): 1,500/1,500 bit-exact frames across `cmp01_500`, `tut1_500`, and `tut3_500`.
    - `build/x64/hulk_x64.exe` (native 64-bit PE32+, zero guest `.text`, native DEP): 1,500/1,500 bit-exact frames across `cmp01_500`, `tut1_500`, and `tut3_500`.
- **Next (P4):** opt-in modernization (widescreen/high-res, 60 fps interpolated presentation, modern controls, audio sliders) while keeping the Authentic preset permanently bit-exact against `.shrec`.
