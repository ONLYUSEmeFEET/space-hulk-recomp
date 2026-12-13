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
| **P3 Standalone native** | Native i686 (`hulk_standalone.exe`) and x64 (`hulk_x64.exe`) binaries executing 100% native C11 (zero guest `.text` mapped or executed; retail `HULKW95.EXE` used strictly as a data-only asset for `.rdata`/`.data` via `pe_load_data_only` under a Job-Object-managed reservation launcher). Legacy DirectPlay/serial/modem netplay (`SKIP_NETPLAY`) remains stubbed until P5 ENet. Full `.rdata`/`.data` extraction into a relocated C struct is deferred unless porting to non-Windows/ARM64 targets. | Full corpus + 10,000-frame steady-state exact on x64; all 69 missions boot & run cleanly on x64; bare-`PATH` first-run verified; human sign-off |

## Backlog / Completed Extensions

- **P4 – Opt-in modernization (complete, `v2.0.0-enhanced`):** widescreen and high resolution, 60/165+ fps presentation by interpolating between sim states (render side only), Squad PIP Helmet-Cams, modern controls, and `F10` Blood Angels overlay. The Authentic preset keeps matching the replay corpus permanently.
- **P5 – Cross-port content & Multiplayer v2 (complete, `v3.0.0-enhanced`):** hidden PC `DEMO.MIS` & curated 3DO cut/alternate mission loader (`tools/import_crossport.py`), 3DO Japan voice-over pack (2,361 SDX2 clips with live EN/JP toggle), local multi-instance same-PC multiplayer (`tools/launch_local_mp.ps1`), backward-compatible `SHDP` v2 ping/cap/custom-mission UDP sync, Co-op MP PIP anti-peek & player names, `F1`–`F5`/Click-PIP direct Terminator switching, and the redesigned `F10` UX.
- **Deferred (Post-v3.0 Community Wishlist):** Visual Mission Editor (the generic `user\extras\missions\*.mis` loader and `docs/reverse_engineering/03_hulkdata_mission_format.md` remain ready for community tooling).
- **Permanently Out of Scope:** 1993 Deathwing DOS converter / 1993 Classic Rules Mode, ENet migration (WinSock2 UDP `SHDP` v2 already delivers zero-DLL LAN/WAN/local MP with vanilla parity), Pre-Mission Armory & 1993 Tactical Overlays, Saturn `CREDITS.TGV`, 3DO/PS1 Close Assault FMV, 3DO Beta (1995) prototype maps, and Non-Host Tactical Map / Shared Freeze-Time.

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
  - Deterministic mode virtualizes `GetTickCount`, `QueryPerformanceCounter/Frequency`, `GetLocalTime` (`_clock`), `Sleep`, the async WinMM mission/motion-tracker/heartbeat timers (`0x00404810`, `0x0042B0D0`, `0x0042B1D0`, `0x0042B260`), and `VoiceSpeech` clip/fade completion (`0x00407BE0`), and seeds both CRT `_srand` and custom RNG `0x00477CD8` at `StartMission`.
  - `.shrec` recorder/replayer captures per-frame inputs plus 64-bit FNV-1a hashes of the mission simulation state (`sim_hash`) and 320×240 front buffer + palette (`fb_hash`).
  - Determinism gate (`tools/test_p1_determinism.ps1`) verified **0 mismatches** across 2 independent replays each of `TUT1`, `TUT3` (including Close Assault slow-motion), and `CMP01` (500 frames each; 3,000/3,000 frames bit-exact).
- **P2 (Replace & verify):** complete (tag `phase2-reimpl-complete` + pre-P4 audit remediation).
  - All **642 / 642 `LIFT_1TO1` functions** (214,860 / 214,860 bytes, 100.00%) replaced in C11 under `src/reimpl/` across 29 modules (11 batches), tracked in `docs/REIMPL_STATUS.md`.
  - Verified with `tools/build.ps1 -VerifyOracle -VerifyAB`: 0 compiler warnings, 0 A/B mismatches across all 7 `.shrec` replays (`cmp01_500`, `tut1_500`, `tut3_500`, `orig3_200`, `hist1_1_200`, `tact_ui_300`, `tut1_10000` – 12,200 total frames bit-exact on both `sim_hash` and `fb_hash`, 68 distinct A/B-compared functions / 2,308,917 per-call comparisons + 135 replay-only `pure=2` functions / 3,910,354 calls).
- **P3 (Standalone native):** code-complete (pending human playtest feel/pacing sign-off).
  - Replaced all remaining HAL/CRT/Audio/Netplay/Entry functions plus 7 unlisted `.data` callback functions (`Object_TickGeneric/Hovering/BobHeight` and `Tact_WidgetCb_*`) in C11, bringing total unique registered reimpl coverage to **831 functions** with 0 duplicate VAs and 0 missing `.text` VAs.
  - Added O(1) `SH_FN(va)` dispatch table (`sh_fn_from_va`), data-only PE loader (`pe_load_data_only`, leaving guest `.text` `0x00401000` unmapped/`PAGE_NOACCESS`), Job-Object-managed reservation launcher (`JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`), coalescing 256 MB low-4GB arena allocator (`src/host/low_alloc.c`), and 1 MB worker-thread stack reservations (`STACK_SIZE_PARAM_IS_A_RESERVATION`) for native x64.
  - Verified all three binaries with 0 compiler warnings via `tools/build.ps1 -VerifyOracle -VerifyAB -VerifyMissions`:
    - `build/hulkhost.exe` (i686 A/B host): retail manifest 331/331 OK, 6/6 determinism runs PASS, 831 registered functions / 0 A/B mismatches / 12,200/12,200 bit-exact frames (including 10,000-frame `tut1_10000.shrec` steady-state soak).
    - `build/hulk_standalone.exe` (i686 standalone, zero guest `.text`, native DEP): 12,200/12,200 bit-exact frames across all 7 replays; 69/69 missions PASS.
    - `build/x64/hulk_x64.exe` (native 64-bit PE32+, zero guest `.text`, native DEP): 12,200/12,200 bit-exact frames across all 7 replays (including 2× consecutive 10,000-frame `tut1_10000` runs); 69/69 missions PASS (30 flips each, 0 crashes); bare-`PATH` first-run auto-seeds virtual registry defaults.
- **P4 (Opt-in modernization – branch `enhanced`, `v2.0.0-enhanced`):** complete.
  - Ships `build/x64/hulk_enhanced_x64.exe` alongside untouched vanilla `build/x64/hulk_x64.exe`, using `user\hulk_enhanced.ini` and `user\hulk_enhanced.log` with zero extra DLLs beyond `SDL2.dll` (links only Windows System32 `opengl32.dll`).
  - Delivers OpenGL 3.3 Core native HD Hor+ widescreen 3D rendering, aspect-preserving 16:9 Close Assault & FP weapons, full-16:9 Death Static, stage-accurate clear colors (ice white-out fog), zero-latency 60/120/165+ FPS full-world interpolation, optional fixed North-up mini-radar & SP-only `no_auto_turn`, read-only 4-feed Squad PIP Helmet-Cams (`right_grid` / `top` / `sides`, `F9` / `Shift+F9`), `WM_INPUT` raw mouse turning/pitching + twin-stick gamepad look, and a pure-C11 Blood Angels Gothic `F10` Settings Overlay with all 9 retail cheats locked off in MP/Authentic.
  - Preserves 100% bit-exact Authentic parity (`12,200/12,200` `.shrec` frames under `--authentic`) and 100% vanilla multiplayer lockstep compatibility.
- **P5 (Cross-port content & Multiplayer v2 – branch `enhanced`, `v3.0.0-enhanced`):** complete.
  - Added clean-room `tools/import_crossport.py` (63/63 bit-exact verified 3DO→PC `.mis` converter for curated cut maps `cmp08a`/`cmp09a`/`cmp10a` + opt-in `--include-dev-maps`/`--all-maps`, plus 2,361-clip 3DO Japan `SDX2` AIFC → FastFile voice packer).
  - Added `user\extras\missions\*.mis` & hidden PC `DEMO.MIS` loader (`--extra-mission`, live `F10` launch), live EN/JP voice bank hot-reload (`--voice-lang`), and local multi-instance same-PC multiplayer (`--gamepad-index`, `--bg-gamepad`, `--window-pos`, `--window-size`, `tools/launch_local_mp.ps1`).
  - Added backward-compatible `SHDP` v2 UDP extensions (`PING`/`PONG`/`CAP`/`MIS_OFFER`/`MIS_CHUNK`/`MIS_ACK` with SHA-256 `mp_cache\`), live MP Ping HUD pill, `F10` Quick-Connect IP, Co-op MP PIP player names & Deathmatch anti-peek, `F1`–`F5` & Click-PIP direct Terminator switching, and the overhauled 5-tab `F10` UX.
