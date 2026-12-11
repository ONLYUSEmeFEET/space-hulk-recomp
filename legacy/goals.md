# Project Charter: Space Hulk (1993 & 1996) Windows 11 Recompilation

Static recompilation and modernization of *Space Hulk: Vengeance of the Blood Angels* (1996 PC) for native `x86_64` Windows 11, restoring cut cross-port content across all *Vengeance of the Blood Angels* builds, adding a native desktop mission editor alongside *Space Hulk* (1993) tactical rules and a 5-Terminator **Squad Command Deck (5-Cam HUD)**, and concluding with modernized ENet/UDP multiplayer.

---

## Locked Architectural Decisions (From `/grill-me` Alignment)

| Area | Locked Decision |
|---|---|
| **Recompilation Strategy** | Direct native C99/C++20 static recompilation (`x86_64` Windows 11), lifted subsystem-by-subsystem using Ghidra + Saturn `0x74E20` symbols / `0x78010` `Charactr.c` source, verified against retail assets and steady-state runtime behavior. |
| **Video & Rendering** | Authentic lifted software renderer first (exact `.BLC`/`.LUC`/`.BRT` palette lighting at `320x240` / `640x480` via SDL2+OpenGL), then optional native high-res / widescreen & 60 FPS camera smoothing (which makes the 5-Cam HUD razor-sharp). |
| **Controls & Tactical UI** | Preserve authentic 1996 keyboard/controller bindings as **Classic**, plus add a **Modern** preset: WASD + bounded mouse-look (respecting Terminator torso turn/pitch speed limits), mouse-driven Tactical Map issuing, and full SDL2 Xbox/PlayStation gamepad support with key remapping. |
| **HUD & 1993 Rules Integration** | Modular toggles + presets (never calling the 5-Cam HUD "Classic"): independent viewport toggle between **Single Visor (1996)** and **Squad Command Deck (5-Cam HUD)** – works in any 1996 Vigil or Campaign mission (as live squad-watch monitors without breaking Campaign body-lock unless unlocked) and requires **only the retail PC Win95 disc**. Separate **Tactical 1993 Rules** preset + per-rule toggles (Armory, 2-squad switching, Fog-of-War / hidden blips, Group Order Duplication, Range-of-Fire overlay, Campaign squad-jumping), defaulted on for the 1993 Deathwing Campaign. |
| **Assets, Ownership & Distribution** | **Zero-copyright public repo & release:** PC Win95 CD/ISO is the only hard requirement (unlocks 69 PC missions + hidden `DEMO.MIS` + unlocked modifiers + Squad Command Deck 5-Cam HUD + Mission Editor). Unified Auto-Importer (`tools/extract_assets.py`) optionally detects Saturn, 3DO USA/Beta/Japan, PS1, and 1993 DOS discs into local `packs/` with seamless fallback to PC assets when absent. Optional clean-room original mission packs may be bundled for PC-only players. |
| **Custom Mission Editor** | Native **SDL2 + Dear ImGui** standalone desktop editor sharing our exact C/C++ `src/formats/` and renderer (2D tile/door/spawn grid + live 3D corridor preview), reading/writing human-readable **JSON** and importing/exporting vanilla 74,796-byte `.MIS` and 1993 `MIS_DIR/` maps. |
| **Multiplayer Scope (Goal 4 – Final)** | Tight **vanilla-parity 2–4 player** scope: ENet/UDP (LAN broadcast discovery + Direct IP), decoupled fixed-tick lockstep (zero FPS drag from RTT), supporting Vigil missions, all 6 PC Network maps, and Custom JSON maps, with host lobby toggles for **Non-Host Tactical Display** and **Shared/Voted Freeze Time** (no Campaign Co-op or 5–10 player expansion). |
| **Audio, Saves & Packaging** | Portable Windows 11 `x64` folder (no installer, no registry): CMake (MinGW-w64 / MSVC), SDL2/miniaudio faithful stereo mixer with independent Music/SFX/Voice sliders, and local `config.ini` + human-readable save/stats files next to the EXE (with optional retail save import). |

---

## Workspace Reference Assets (Verified Ground Truth)

Primary technical references under `resources/` (full inventories & hashes in [`docs/reverse_engineering/01_workspace_inventory_and_win7_patch_diff.md`](docs/reverse_engineering/01_workspace_inventory_and_win7_patch_diff.md) and [`docs/reverse_engineering/04_cross_port_and_1993_content_audit.md`](docs/reverse_engineering/04_cross_port_and_1993_content_audit.md)):

- **1996 PC Win95 Binaries (Required Baseline):** Extracted from `resources/games/Space_Hulk_2_ISO/Space Hulk - Vengeance of the blood angels.img` (`HULKDATA/BIN/HULKW95.EXE` – 591,360 B, `HULKSET.EXE` – 99,840 B, `PLAYHULK.EXE`, `CONFIG.EXE`, root autorun launcher `HULK.EXE` – 543,744 B PE32), plus 70 `.MIS` files (`74,796 B` LE) and `MISSIONS.HUF` (49 chunks).
- **Compatibility Patches & Wrappers:** Kolya's `resources/tools/SHVOTBA-win7-patch/` (bit-for-bit identical `HULKW95.EXE`/`HULKSET.EXE` + DirectX 3 `DPLAY.DLL` `4.03.00.1096` + aqrit/Slayer_X64 `ddraw.dll`), `resources/tools/ddwrapper/` (`src.7z`), `resources/tools/ipxwrapper-0.8.1/`, and `Fix_Space_Hulk_Modern_Win.7z` (`DDrawCompat v0.3.2`).
- **1993 *Space Hulk* (MS-DOS – Optional Pack Source):** 16-bit floppy `resources/games/spacehul/HULK.EXE` (95,407 B), 32-bit DOS/4GW CD-ROM `resources/games/HulkFull/HULK/HRD_DIR/MAIN.EXE` (189,399 B) + 60 `MIS_DIR/` missions (21-mission Deathwing Campaign + 39 tutorials/one-squad/two-squad/originals/extras).
- **Console Cross-Reference & Optional Restoration Discs:**
  - **Sega Saturn USA (1996)** (`Space Hulk sega - Vengeance of the Blood Angels (USA)/`): `HULK.EXE` (725,444 B) with **debug symbols (`0x74E20`) and embedded GCC `Charactr.c` source/assembly (`0x78010`)**, plus native-format `CREDITS.TGV` (26.3 MB) and 65 `.MIS` files.
  - **PlayStation 1 USA (1996)** (`Space Hulk PSOne/`, `SLUS_002.05`): `HULK.EXE`, `FRONT.EXE`, `HULK.RES` (65 packed missions), `CREDITS.STR` (43.2 MB), `CLOSE.STR` (4.9 MB Close Assault FMV), and split Chapel/Library `.STR` transitions.
  - **3DO USA Retail (1995)** *(folder `Space Hulk psx - Vengeance of the Blood Angels (USA)/` – OperaFS)*: 71 raw missions (`74,900 B` BE, including 6 cut/alternate campaign maps + `nicktest`/`OBJTEST`) and `CloseAssault.Stream` (12.3 MB).
  - **3DO Japan Retail (1995)** (`Blood Angels (Japan)/` – OperaFS): Full 2,361-clip Japanese voice-over (`JapaneseSpeech/A..E` + `Campaign`) and Japanese scanner/UI assets.
  - **3DO USA Beta (1995-08-01)** (`Space Hulk - Vengeance of the Blood Angels (USA) (Beta) (1995-08-01)/` – OperaFS): 71 missions in earlier `97,968 B` BE format (including 6 prototype/alternate maps), `credits.cpak` (27.8 MB), and extended `Terminator.cpak` (+640 KB).
  - **3DO Playable Demo** (`3DO Interactive Sampler CD 4, The (USA)/` – OperaFS): `CMP01`, `demo`, `demo.ccb`, and `CloseAssault.Stream`.
- **Documentation & Manuals:** 1993 PC/Amiga manuals & reference cards, 1995 3DO manual, 1996 Saturn manual, 1996 Win95 English & German manuals (`resources/manuals/`, `resources/docs/`), and *Space Hulk 1st Edition Unofficial Bible*.

---

## Prioritized Engineering Goals (Reordered: Single-Player & Content First, Multiplayer Last)

### Goal 1: Native Windows 11 Baseline (Stability, Core Engine & Modernization)
- Lift `HULKW95.EXE` into a clean, portable `x86_64` C99/C++20 Windows 11 build with zero CD-ROM checks, zero registry writes (`config.ini` + local JSON/save files next to the EXE), and full multi-core stability.
- Replace legacy DirectX 1.0/2.0 (`DDRAW.DLL`, `DSOUND.DLL`, `WINMM.DLL` `timeSetEvent`/`joyGetPosEx`) with SDL2 + OpenGL 3.3 + SDL2/miniaudio faithful stereo mixer (independent Music/SFX/Voice sliders), preserving exact 8-bit palette & `.BLC`/`.LUC`/`.BRT` lighting behavior before adding optional native high-res / widescreen & 60 FPS camera smoothing.
- Cross-reference Krisalis's shared functions using Saturn `HULK.EXE` (`0x74E20` symbols / `0x78010` `Charactr.c`) and Ghidra analysis of `HULKW95.EXE` to reconstruct game state structs, deterministic fixed-tick simulation, AI logic, and weapon/enemy tables (Purestrain Genestealers, Hybrids, Magus, Patriarch, Chaos Space Marines).
- Implement both **Classic** (1996 keyboard/joystick) and **Modern** (WASD, bounded mouse-look, mouse-driven Tactical Map, SDL2 Xbox/PlayStation gamepad, full key remapping) control presets.

### Goal 2: Cross-Port & Cut *Vengeance of the Blood Angels* Content Restoration
- **2A – PC-Only Unlocked Content & Unified Auto-Importer (`tools/extract_assets.py`):**
  - Unlock PC's unlisted **`DEMO.MIS`** (`25x36`) and expose the 8 built-in developer/accessibility modifiers already embedded in `HULKW95.EXE` (`Easy close assault`, `No jams or malfunctions`, `Infinite freeze time`, etc.) behind an optional Extras/Modifiers menu – requiring **only the retail PC disc**.
  - Build a clean optional Disc Importer that detects user-supplied console discs and extracts packs into `packs/` with graceful fallback to PC assets when absent.
- **2B – Optional Console Media & Cut/Beta Mission Packs:**
  - **Cinematics & Audio:** Restore Saturn `CREDITS.TGV` (26.3 MB native EA `.TGV`), 3DO/PS1 Close Assault FMV (`CloseAssault.Stream` / `CLOSE.STR`), optional 3DO Beta extended `Terminator.cpak` (+640 KB), PS1 Chapel/Library transition clips, and the **3DO Japan 2,361-clip Japanese Voice-Over Pack**.
  - **Cut & Prototype Maps:** Convert and expose the **6 cut/alternate 3DO Retail campaign maps** (`cmp08a`, `cmp09a`, `cmp10a`, `CMP04good`, `cmp02a`, `cmp04a`), 3DO developer rooms (`nicktest`, `OBJTEST` – also usable as automated engine QA harnesses), and the **6 unique 3DO Beta (`1995-08-01`) prototype maps** (`CMP01.old`, `cmp01oldy`, `m5.orig`, `orig1.orig`, `orig2.orig`, `ttest`).

### Goal 3: Custom Mission Editor, Squad Command Deck (5-Cam HUD) & 1993 *Space Hulk* Restoration
- **3A – Native Desktop Mission Editor & JSON Toolchain:**
  - Finalize field-level `.MIS` documentation and build a human-readable **JSON** mission schema + direct engine loader hook.
  - Build a standalone **SDL2 + Dear ImGui desktop editor** sharing our exact C/C++ `src/formats/` and 3D corridor renderer (2D tile/wall/door/spawn grid + live 3D first-person preview), with lossless import/export for vanilla 74,796-byte `.MIS` and 1993 `MIS_DIR/` maps.
  - Optionally bundle a clean-room original custom mission pack so PC-only players have extra content immediately.
- **3B – Squad Command Deck (5-Cam HUD) & Tactical 1993 Rules:**
  - Implement the toggleable **Squad Command Deck (5-Cam HUD)** rendering 1 primary viewport + 4 live squadmate helmet-cams simultaneously (with ambush-alert borders and click-to-jump/command) – usable across all 1996 Vigil & Campaign missions using **only the retail PC disc**.
  - Implement modular **Tactical 1993 Rules** toggles + one-click preset: Pre-Mission Tech-Priest Armory loadout customization, persistent 5-Sergeant roster, Two-Squad Switching (up to 10 Terminators), `Shift`-click Group Order Duplication, Range-of-Fire tile overlay, Unmapped/Fog-of-War Hulks, and hidden 1–6 Blip mystery.
  - Import EA's 1993 `MIS_DIR/` mission library (when supplied by the user) – including the **21-mission Dark Angels Deathwing Campaign** (Ma'Caellia & *Sin of Damnation*) and remaining 33 non-ported missions.

### Goal 4: Modernized Functional Multiplayer (Final Milestone)
- Built cleanly on top of the finalized, deterministic single-player simulation (avoiding early lockstep churn).
- **Vanilla-Parity 2–4 Player Scope:** Replace legacy DirectPlay 1.0/2.0 (`DPLAY.DLL` `Ordinal#1`/`#2` & `IDirectPlay` module at `0x00430980..0x004325B0`) and IPX/Winsock with **ENet/UDP** supporting LAN broadcast discovery and direct-IP internet play (no `IPXWrapper` or external shims).
- **Decoupled Fixed-Tick Lockstep:** Eliminate the per-frame DirectPlay polling bottleneck (`0x00430980`/`0x00430DC0`) so network RTT never throttles local render FPS, using deterministic command ring buffering.
- **Supported Modes & Host Lobby Toggles:** Full Co-op on Vigil missions, Co-op/Deathmatch on all 6 PC Network maps (`SFICE`, `BAPTISM`, `HUNT`, `MAYHEM`, `CHAOS`, `PUNISH`), and Custom JSON missions – plus host toggles for:
  1. Allowing non-host players to open the Tactical Display.
  2. Enabling shared/voted Freeze Time in cooperative sessions.

---

## Operating Rules

1. **Documentation First:** Maintain `docs/reverse_engineering/` documenting every discovered struct, memory offset (both virtual address and raw file offset), file format, and API hook before writing replacement C/C++ code.
2. **Strict Sequential Milestones:** Tackle goals strictly in order (**Goal 1 -> Goal 2 -> Goal 3 -> Goal 4**), verifying each milestone with a compilable, testable Windows 11 build before starting the next.
3. **Ground-Truth Verification:** Never infer struct offsets, bitflags, or vtable slots by guess – verify against `HULKW95.EXE`, Saturn `HULK.EXE` symbols/source, console disc images, and live runtime tests (including steady-state frame/transition checks).

---

## Proposed Repository Folder Structure

```text
space-hulk-recomp/
├── goals.md                           # Locked project charter, decisions, and roadmap
├── CMakeLists.txt                     # Native x64 C99/C++20 Windows 11 build (MinGW-w64 / MSVC)
├── docs/
│   ├── reverse_engineering/           # Verified RE specs written before code
│   │   ├── 01_workspace_inventory_and_win7_patch_diff.md
│   │   ├── 02_pe_imports_and_shim_boundaries.md
│   │   ├── 03_hulkdata_mission_format.md
│   │   ├── 04_cross_port_and_1993_content_audit.md
│   │   ├── 05_saturn_symbols_and_structs.md
│   │   ├── 06_audio_tgv_ccb_pal_formats.md
│   │   └── 07_net_protocol_and_lockstep.md
│   └── designs/                       # EGM-reviewed phase design docs (Goal 1..4)
├── src/
│   ├── main.c                         # Portable Win11 entry point, CLI & config.ini loader
│   ├── platform/                      # Goal 1: Subsystem shims (SDL2/GL, Audio, Config, Input, FS)
│   │   ├── video_sdl_gl.c             # Replaces DDRAW.DLL (8-bit paletted + 16-bit LUT + Hi-Res GL)
│   │   ├── audio_sdl.c                # Replaces DSOUND.DLL + WINMM timeSetEvent mixer
│   │   ├── input_sdl.c                # Classic + Modern WASD/mouse-look + SDL2 GameController
│   │   ├── config_ini.c               # Local config.ini & JSON/retail saves (no registry)
│   │   └── fs_hulkdata.c              # Case-insensitive HULKDATA & optional packs/ overlay loader
│   ├── engine/                        # Lifted 1996 game logic (annotated with /* 0x004xxxxx */)
│   │   ├── game_state.h               # Reconstructed structs cross-referenced with Saturn symbols
│   │   ├── renderer_sw.c              # Lifted corridor rasterizer, CCB sprites, .BLC/.LUC/.BRT LUTs
│   │   ├── hud_multicam.c             # Goal 3B: Squad Command Deck (5-Cam HUD) compositor
│   │   ├── mission_loader.c           # 74,796-byte .MIS, HUFF & Goal 3A JSON mission loader
│   │   ├── ai_stealers.c              # Genestealer, Hybrid, Magus, Patriarch, Chaos Marine AI
│   │   ├── weapons_combat.c           # Weapon tables, jamming, close assault, flamer
│   │   ├── tactical_map.c             # Tactical display, mouse-click orders, Freeze Time
│   │   ├── extras_restored.c          # Goal 2: Restored FMVs, JP VO toggle, cut/beta maps, modifiers
│   │   └── tactical_1993.c            # Goal 3B: Optional Armory, 2-squad, Fog-of-War & planning rules
│   ├── formats/                       # Shared decoders (.CCB/.CEL, .LBM, .PAL/.BLC, .TGV, .FF/.FRM, HUFF, JSON)
│   ├── editor/                        # Goal 3A: Native SDL2 + Dear ImGui 2D/3D desktop mission editor
│   └── net/                           # Goal 4: ENet/UDP 2-4p transport & fixed-tick lockstep
│       ├── net_transport_enet.c       # LAN broadcast + direct-IP peer transport
│       ├── net_lockstep.c             # Decoupled fixed-tick command ring buffer
│       └── net_lobby.c                # 2-4p Co-op/DM lobby + non-host Tactical Display / Freeze Time vote
├── tools/
│   ├── extract_assets.py              # Unified PC + optional Saturn/3DO/PS1/1993 disc auto-importer
│   ├── dump_saturn_symbols.py         # Extracts COFF/STABS & Charactr.c symbols from Saturn HULK.EXE
│   └── convert_missions.py            # CLI batch converter (3DO/Beta .MIS & 1993 MIS_DIR <-> JSON)
├── tests/                             # Unit & parity tests (HUFF, .MIS/JSON round-trip, fixed-point, net tick)
├── third_party/                       # Vendored SDL2, Dear ImGui, ENet, miniaudio, cJSON
└── resources/                         # Local reference CDs, manuals, patches (never redistributed)
```

---

## Phase 1 (Goal 1) Task List

1. **Ghidra Project & Saturn Symbol Extraction (RE Foundation):**
   - Extract `HULKW95.EXE`, `HULKSET.EXE`, and Saturn `HULK.EXE` into `C:\Users\onlyu\tools\ghidra-projects\space-hulk\bin\` and run headless Ghidra x86 analysis + update `ghidra-re` `target.json`.
   - Write `tools/dump_saturn_symbols.py` to parse the Saturn `HULK.EXE` symbol table (`0x74E20+`) and embedded GCC source/assembly blocks (`0x78010+`, `Charactr.c`, etc.), producing `docs/reverse_engineering/05_saturn_symbols_and_structs.md`.
   - Match core function boundaries and global structs between Saturn symbols and `HULKW95.EXE` (`0x00401000..0x004581A6`).
2. **Asset Format Verification (`06_audio_tgv_ccb_pal_formats.md`):**
   - Document `.CCB`/`.CEL` sprite containers, `.LBM` images, `.BLC`/`.LUC`/`.BRT`/`.SCN` palette lighting tables, `HUFF` decompression (`0x00416F30`), `.TGV` video frames, and `.FRM`/`.FF` audio banks (`HULKFX.FRM`, `VOICE*.FF`, `MUSIC.FF`).
   - Implement standalone decoders + unit tests in `src/formats/` and `tests/` verified against retail `HULKDATA/`.
3. **Build System & Platform HAL Skeleton (`src/platform/`):**
   - Create `CMakeLists.txt` targeting native `x64` Windows 11 (MinGW-w64 / MSVC) with SDL2 + OpenGL 3.3 + miniaudio.
   - Implement `video_sdl_gl.c` matching the verified `HULKW95.EXE` video HAL boundary (`0x00403EE0..0x00404740`, `0x0041BD70..0x0041BE80`), handling `320x240x8` paletted and `640x480x16` software-LUT presentation via GPU texture upload (zero palette corruption), structured cleanly to support optional high-res / widescreen & 60 FPS camera smoothing.
   - Implement `audio_sdl.c` (faithful stereo mixer with independent Music/SFX/Voice sliders, replacing `DirectSoundCreate` at `0x004298B9` and `WINMM.dll!timeSetEvent`), `input_sdl.c` (Classic + Modern WASD/bounded mouse-look/mouse Tactical Map/SDL2 GameController), `config_ini.c` (local portable `config.ini` + saves), and `fs_hulkdata.c`.
4. **Core Engine Lifting & Parity Verification:**
   - Lift the main loop, frontend menu / mission loader (`0x004154C0`), software 3D corridor renderer, lighting tables, weapon/combat state machine, and AI controllers function-by-function with `/* 0x004xxxxx */` traceability comments and deterministic fixed-tick stepping (preparing cleanly for Goal 4).
   - Verify clean compilation (`-Wall -Wextra`) and steady-state Windows 11 runtime tests (title -> briefing -> `TUT1.MIS` -> `CMP01.MIS` -> palette lighting, audio playback, save/load, multi-core stability) before advancing to Goal 2.

---

## Current Agents Ranked by Usefulness for This Project

| Rank | Agent | Role & Best Use in Space Hulk Recomp |
| :---: | :--- | :--- |
| **1** | `self` | Primary implementation worker (full shell, write, MinGW/MSVC build, Python RE scripts, and `ghidra-re` MCP access) for parallel subsystem lifting and format tooling. |
| **2** | `egm-codebase-details` | High-value read-only auditor verifying `docs/reverse_engineering/` offsets, struct layouts, and lifted C99 code match actual disassembly and binary bytes without drift. |
| **3** | `egm-design` | Critical for reviewing architecture before each Goal – especially **Goal 1** (deterministic fixed-tick loop & audio thread safety), **Goal 3** (5-Cam HUD & editor shared renderer), and **Goal 4** (ENet lockstep). |
| **4** | `egm-implementation-readiness` | Ensures every Phase 1–4 design spec has exact types, offsets, and test criteria before writing C/C++ code. |
| **5** | `research` | Read-only worker for parallel manual comparison (Goal 3B: 1993 vs. 1996 rules & 1st Ed. tabletop rules) and large-codebase searches without bloating main context. |
| **6** | `egm-inventive-catalyst` | Valuable on tough design contradictions: integrating 1993 multi-squad/planning mechanics alongside vanilla 1996 rules (Goal 3B) and decoupling render FPS from lockstep RTT (Goal 4). |
| **7** | `egm-zoom-out` | Guards against over-engineering and scope creep so Goal 1 ships cleanly before Goals 2–4 begin. |
| **8** | `egm-synthesizer` | Compiles multi-agent Goldfish design reviews into prioritized Blocker/Major/Nit reports at phase gates. |
| **9** | `egm-bootstrap-orchestrator` | Useful mid-project once `src/` splits into multiple modules (`platform/`, `engine/`, `editor/`, `net/`, `formats/`) to keep directory READMEs synchronized. |
| **10** | `egm-comprehension` | Helpful for auditing `docs/reverse_engineering/` and Goal 3A mission-editor authoring docs for clarity. |
| **11** | `egm-structural` | Low-moderate – formatting and heading consistency across `docs/`. |
| **12** | `egm-style` | Low – polish for public release notes and final user READMEs. |
| **13** | `browser` | Low – only useful if checking external web references interactively. |
| **14** | `image-generator` | Minimal – not needed for core recompilation (optional only for launcher icons or editor mockups). |

*Companion Installed Tools:* `ghidra-re` MCP (`Ghidra 12.1.4` + `GhidraMCP-2.0` + `BinDiff 8` in `C:\Users\onlyu\tools\`) and `context7` MCP (SDL2, OpenGL, Dear ImGui, ENet docs) are Tier-1 force multipliers alongside `self`.
