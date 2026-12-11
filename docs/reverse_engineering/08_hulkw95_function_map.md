# HULKW95.EXE Exhaustive Reverse-Engineering & Architecture Map

This document summarizes the **100% exhaustive Ghidra audit** of `HULKW95.EXE` (*Space Hulk: Vengeance of the Blood Angels*, 1996 Win95 x86 PE). Every single one of the **1,123 functions** in `.text` (`0x00401000`–`0x004581A6`), **18 unlisted indirect callback/thread entrypoints**, **24 static `.data` tables**, and **1,018 `.rdata`/`.data`/`.bss` globals** has been decompiled/disassembled and verified directly against `HULKW95.EXE` with zero guesswork.

Companion files:
- **Full 1,123-Function Atlas:** [09_hulkw95_complete_function_atlas.md](09_hulkw95_complete_function_atlas.md)
- **Complete `.data` & `.bss` Globals Atlas:** [10_hulkw95_data_and_globals_atlas.md](10_hulkw95_data_and_globals_atlas.md)
- **Machine-Readable JSON Index:** [hulkw95_atlas.json](hulkw95_atlas.json)

## 1. Exact PE Section & Coverage Summary

| Section | Virtual Address | Virtual Size | PE Raw Offset | Raw Size | Role |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `.text` | `0x00401000` | `0x571A6` | `0x00400` | `0x57200` | 827 Game/HAL/Asm functions (`0x00401000`–`0x004470AA`) + 296 DPlay/MSVC 4.x CRT (`0x004470B8`–`0x004581A6`) |
| `.rdata` | `0x00459000` | `0x001B5` | `0x57600` | `0x00200` | Floating-point constants (e.g. `65536.0` at `0x004590A8`) |
| `.data` (init) | `0x0045A000` | `0x29800` | `0x57800` | `0x29800` | Static tables, MissionImage buffer (`0x00460500`), sprite/wall/order/weapon tables |
| `.data` (`.bss`) | `0x00483800` | `0x22A54` | *(uninit)* | `0` | Runtime renderer buffers, nav-graph pool, LUTs, DPlay state, DirectDraw/DirectSound handles |

### Lift Classification Across All 1,123 Functions

| Bucket | Count | Meaning |
| :--- | ---: | :--- |
| `LIFT_1TO1` | **642** | Game logic, 3D portal/quad engine, rasterizers, AI, orders, training scripts, Tactical UI, Scanner, combat, frontend – lift 1:1 to C99 |
| `HAL_REPLACED` | **135** | DirectDraw, DirectSound, WinMM timers/joystick, Win32 window/registry/threads – provided by `src/platform/` |
| `SKIP_CRT` | **295** | Standard MSVC 4.x C runtime (`0x004470B8`–`0x004581A6`; all 24 game-called CRT helpers verified) |
| `SKIP_NETPLAY` | **42** | DirectPlay lobby and lockstep multiplayer (`0x00406C20`–`0x00407560`, `0x00413A30`–`0x00413A90`, `0x00416110`–`0x00416150`, `0x00430980`–`0x004325F0`) |
| `DEBUG_CHEAT` | **9** | Hidden `INEEDHELP` cheat menu (`0x0040FD40`/`0x004101E0`), cheat HUD overlay (`0x004153E0`), and compiled-out release `RET` stubs |
| **Total** | **1123** | **100.0% mapped (0 missing, 0 uncategorized)** |

## 2. Subsystem Census

| Subsystem | Total Funcs | `LIFT_1TO1` | Primary Address Band(s) |
| :--- | ---: | ---: | :--- |
| `HalSystem` | 316 | 1 | `0x004053D0`–`0x00458170` |
| `Scanner` | 56 | 56 | `0x0041CC50`–`0x004382B0` |
| `StealerAI` | 53 | 53 | `0x004103E0`–`0x004327E0` |
| `Frontend` | 51 | 50 | `0x00408020`–`0x0041A980` |
| `TacticalUI` | 47 | 47 | `0x00402470`–`0x00437EC0` |
| `TGVVideo` | 45 | 27 | `0x00401000`–`0x00417490` |
| `MathGrid` | 45 | 45 | `0x00417130`–`0x0043951A` |
| `NetplayDPlay` | 42 | 0 | `0x00406C20`–`0x004470B8` |
| `VoiceSpeech` | 38 | 22 | `0x00407B30`–`0x0042B090` |
| `FastFile` | 36 | 36 | `0x00401FE0`–`0x004328B0` |
| `SpritesParts` | 34 | 34 | `0x00404EB0`–`0x004395EC` |
| `AudioSFX` | 28 | 6 | `0x0040A3D0`–`0x004383B5` |
| `HalDDraw` | 26 | 1 | `0x00403EE0`–`0x004382F8` |
| `Objectives` | 26 | 26 | `0x0040B210`–`0x00416B70` |
| `HalInput` | 25 | 3 | `0x00404750`–`0x004270A0` |
| `Terminator` | 25 | 25 | `0x0041F7C0`–`0x00426CD0` |
| `Mission` | 24 | 22 | `0x0040BF90`–`0x0042A830` |
| `CombatWeapons` | 23 | 23 | `0x0040C5A0`–`0x0041E330` |
| `FontText` | 22 | 22 | `0x00408D50`–`0x0041F7A0` |
| `Objects` | 22 | 22 | `0x004097B0`–`0x00426BF0` |
| `OrdersAI` | 21 | 21 | `0x0041D2C0`–`0x00426E40` |
| `CloseAssault` | 21 | 21 | `0x0041E9D0`–`0x004252E0` |
| `Renderer3D` | 21 | 21 | `0x00428900`–`0x004303A0` |
| `RasterAsm` | 21 | 19 | `0x004338D0`–`0x004470AA` |
| `Doors` | 14 | 14 | `0x00432DB0`–`0x00433830` |
| `FlamesFX` | 11 | 11 | `0x0040C0D0`–`0x00430070` |
| `TrainingScript` | 10 | 10 | `0x004252F0`–`0x004265B0` |
| `DebugCheat` | 9 | 0 | `0x0040FD40`–`0x00432D80` |
| `Music` | 7 | 0 | `0x00408F60`–`0x004093E0` |
| `WallInit` | 4 | 4 | `0x00427800`–`0x004305B0` |

## 3. Critical Ground-Truth Findings Verified in Ghidra

Every major gameplay and rendering discrepancy discovered during earlier playtesting is now explained with exact verified code addresses:

1. **Exact Simulation Cadence & Close-Assault Slowdown (`0x00414E20`, `0x004166B0`):**
   - `CoreSimAndRender` (`0x00414E20`) advances `MissionClockMs` (`DAT_0045D6C4`) by `0x53` (**83 ms**) per simulation tick and paces every frame via `Hal_WaitFramePacing(DAT_0045D6D0)` (`0x004166B0`), waiting **`DAT_0045D6D0 * 18` ms** per tick.
   - During normal gameplay (`DAT_0049D4F0 == 0`), `DAT_0045D6D0` settles at **`4`** -> **`72 ms` (~13.89 Hz)**. During Close Assault (`DAT_0049D4F0 != 0` and not paused/Tactical), `DAT_0045D6D0` ramps up to **`8`** -> **`144 ms` (~6.94 Hz)**, creating authentic Close Assault slow-motion parry windows.
2. **True 3D Perspective Portal/Quad/Cel Renderer (NOT a 2D Wolfenstein Raycaster):**
   - `Draw_Hulk` (`0x0042B430`) -> `FUN_0042B960`/`0x0042B9F0` (tile walk) -> `FUN_0042CDE0` (scene builder) -> `FUN_0042C510` (3D wall/door quad emitter using `0x00479688`/`0x004796C8` descriptors) -> `FUN_0042CCE0` (3D sprite/object/corpse/flame emitter) -> `FUN_0042E120` (calls asm 3D transform+project `0x00439484`/`0x0043951A`) -> `FUN_0042E1B0` (depth-sorted bucket rasterizer) -> `DrawCel` (`0x004338E0`).
   - `DrawCel` (`0x004338E0`, plain `__cdecl(cel, mode, flags)`) dispatches to 4 assembly rasterizers: mode `0` (`0x00438592` rotated/arbitrary affine quad), mode `1` (`0x0044672F` scaled 1..8bpp bit-packed cel), mode `2` (`0x004460AC` unscaled 1:1 cel), and mode `3` (`0x0043971B` vertical wall columns + subdivided floor/ceiling scanline quads).
3. **Articulated Multi-Part Sprites (`Construct_Object` `0x00428700`, `0x004270D0`):**
   - 11-argument `__cdecl` assembler reading exact `.data` tables (`0x00473540`–`0x00476550`), 80×110 canvas anchor, per-octant `canvas_h` (`83` Terminators, `63`/`115` Stealers), walk-bob `y_bob_ref`, H-flip `160 - x`, and world height `0xC80000` (`200/320 = 0.625` of wall height). **468/468** active part CCB slots verified against `data/HULKDATA/CCB/`.
4. **Two-Leaf Mirrored Doors & Strict Edge Collision (`0x0042C510`, `0x00432F80`, `0x004337B0`):**
   - Standard `*D.CCB` doors are `64x128` half-doors drawn as two mirrored leaves (`LEFT 0x00479670 u=1.0->0.5`, `RIGHT 0x00479658 u=0.0->0.5` with H-flip `^ 0x40000`), while `cathd.ccb` starts doors at frame `3` (frames `0..2` are `128x128` wall extras) and `iced`/`scifid` use `128x128` sealed frames.
   - `FindDoorBetween` (`0x004337B0`/`0x004337F0`) matches ONLY the exact directed edge `(HulkPtr, DestHulkPtr[0])` in either direction. `Door_HandleAll` (`0x00432F80`) crushes straddling Stealers on close (`0x100000` damage), re-opens on straddling Terminators, and runs red entry doors (`0x400`) as `1 -> 2 -> 2 -> 1 -> 0` spawn hatches.
5. **EntryPoint Spawning (`0x00410740`):**
   - Spawns Genestealers on `StepHulkPtr(ep->HulkPtr, ep->Angle)` (the corridor tile **in front of** the red entry door), never inside the wall recess.
6. **Shared Movement, Collision, Waypoint Nav-Graph & All 21 Command/Script Opcodes (`0x0041BEF0`, `0x0041DC00`, `0x00420A70`, `0x00421020`, `0x00421E40`, `0x00425C50`):**
   - Heavy Terminator stomp uses `WalkStepSpeeds[8]` (`0x00472D70`: `[0x1400, 0x1400, 0x400, 0x1400, ...]`) and `WalkCamBob[8]` (`0x00472D90`).
   - `Move_StepWithCollision` (`0x00421020`) is shared by Terminators, Stealers (`0x200000`), and Objects (`0x100000`).
   - `Grid_BuildMapAndNavGraph` (`0x0041BEF0`) builds the waypoint graph (`0x0049DBA0`, stride `0x2C`), and `Nav_FindPath` (`0x0041DC00`) runs bidirectional wave pathfinding.
   - `Orders_ExecuteCurrentOrder` (`0x00421E40`) executes all 14 player Tactical orders (`2..15`) plus mission/training script opcodes (`1`, `16..20`), and `Script_UpdatePlayerGuidedOrders` (`0x00425C50`) drives Training missions (`TUT1`–`TUT8`).
7. **Tactical Operations UI & 8-State Scanner FSM (`0x00402710`–`0x00403EB0`, `0x00433F70`, `0x00434510`–`0x004382FF`):**
   - Driven by `Tact_Widgets[31]` (`0x0045A428`) and `OrderQueues[10][5]` (`0x0047A9B0`), with 52 dedicated Scanner renderer functions (`0x00434000`–`0x004382FF`) drawing walls, view cone, blips, waypoints, and hit-testing.
8. **Interactive Close Assault FSM (`0x00424460`–`0x004252E0`):**
   - Table-driven 16-byte-node state machine at `PTR_DAT_00472D38+0x38` with per-weapon timing windows (`0x00424AD0`) and 12-byte first-person weapon cel sequences (`0x00424790`, `0x004249A0`).

## 4. Unlisted Indirect Callbacks & Thread Entrypoints (18 Verified)

Ghidra's auto-analysis did not create separate function entries for these 18 jump-table/callback/thread targets; all 18 were manually verified from raw bytes/disassembly and must be included during the 1:1 lift:

| VA | Name | Subsystem | Bucket | Referenced By | Role |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `0x004010D0` | `TgvAudio_FileReaderThread` | `TGVVideo` | `HAL_REPLACED` | `0x00401070` | Win32 background file-reader thread proc streaming TGV chunks into the ring buffer. |
| `0x004016D0` | `TgvAudio_WinMMTimerProc` | `TGVVideo` | `HAL_REPLACED` | `0x004016B0` | WinMM 66 ms (~15 fps) multimedia timer callback triggering TGV frame/audio step. |
| `0x00401FC0` | `FastFile_CompareDirEntry` | `FastFile` | `LIFT_1TO1` | `0x00402190` | Case-insensitive comparator passed to _bsearch (0x004474F0) over 17-byte FastFile directory entries. |
| `0x00403C80` | `Tact_TileFilter_Walkable` | `TacticalUI` | `LIFT_1TO1` | `0x00402F70` | Scanner tile-filter callback passed to 0x00437B30 for Move/Back-Up/Drop/Search/Fire target modes (cases 1 & 4). |
| `0x00403D10` | `Tact_TileFilter_GuardAngle` | `TacticalUI` | `LIFT_1TO1` | `0x00402F70` | Scanner tile-filter callback passed to 0x00437B30 for Guard/Face target mode (case 3). |
| `0x00403D20` | `Tact_TileFilter_Door` | `TacticalUI` | `LIFT_1TO1` | `0x00402F70` | Scanner tile-filter callback passed to 0x00437B30 for Open/Close Door target mode (case 2). |
| `0x00403DC0` | `Tact_WidgetCallbacks_00403DC0_to_00403EAF` | `TacticalUI` | `LIFT_1TO1` | `0x0045A428 (Tact_Widgets[31])` | Click/right-click handlers stored in Tact_Widgets[31] (0x00403DC0 Freeze/Unfreeze toggle, 0x00403DE0/0x00403E10 order slot click/remove, 0x00403E40 clear/cycle order). |
| `0x00404810` | `HalInput_WinMMTimerProc` | `HalInput` | `HAL_REPLACED` | `0x00404800` | WinMM 20 ms input polling timer callback. |
| `0x00407280` | `NetLobby_MenuCallback` | `NetplayDPlay` | `SKIP_NETPLAY` | `0x00406DD0` | Per-frame menu callback passed to Frontend menu driver 0x00408020 during DirectPlay session setup. |
| `0x00407590` | `NetLobby_EnumSessionsThread` | `NetplayDPlay` | `SKIP_NETPLAY` | `0x00407560` | Background Win32 thread enumerating active DirectPlay sessions. |
| `0x00407730` | `Tgv_PreloadWorkerThread` | `TGVVideo` | `HAL_REPLACED` | `0x00407650` | Background Win32 worker thread pre-rolling TGV video frames. |
| `0x00409A30` | `Obj_TickCallback_Types4_5_8` | `Objects` | `LIFT_1TO1` | `0x0045B430 (ObjectTypeTable)` | Indirect per-tick object handler invoked by Handle_Objects (0x004099E0) for object types 4, 5, and 8. |
| `0x00409A60` | `Obj_TickCallback_Type1` | `Objects` | `LIFT_1TO1` | `0x0045B430 (ObjectTypeTable)` | Indirect per-tick object handler invoked by Handle_Objects (0x004099E0) for object type 1. |
| `0x0040C010` | `Mission_PreloadWorkerThread` | `Mission` | `HAL_REPLACED` | `0x0040BF90` | Lowest-priority Win32 thread that waits on DAT_004a3e0c, decompresses Missions.huf entry DAT_004a3e08 into 0x00460500, initializes squads, and clears DAT_004a3e14. |
| `0x00413370` | `Frontend_MissionSelectCallback` | `Frontend` | `LIFT_1TO1` | `0x00413310` | Per-frame menu callback passed to 0x00408020 on the mission selection screen. |
| `0x00413C50` | `Frontend_BriefingCallback` | `Frontend` | `LIFT_1TO1` | `0x00413BB0` | Per-frame menu callback passed to 0x00408020 on the pre-mission briefing screen. |
| `0x0041A3E0` | `Frontend_DebriefTgvCallback` | `Frontend` | `LIFT_1TO1` | `0x00417FB0, 0x0041A1E0` | 50-byte per-frame callback stepping TGV player (0x00417450) and blitting active TGV surface to backbuffer (0x00404500). |
| `0x0042B260` | `Audio_HeartbeatBopTimerProc` | `AudioSFX` | `HAL_REPLACED` | `0x0042B1D0` | Companion __stdcall WinMM timer callback ('Do Bop', SFX 0x1C) alternating with 0x0042B1D0 ('Do Bip', SFX 0x1B). |

## 5. Recommended Vertical-Slice 1:1 Lift Order

Now that 100% of `HULKW95.EXE` is mapped, the clean 1:1 C99 recompilation proceeds in 5 zero-guesswork stages:
1. **Stage 1 – Timing & Extracted `.data` Tables:** Exact `target_ticks * 18` ms pacing (`0x004166B0`), `MissionClockMs += 0x53`, and Python-generated C headers for all 24 verified `.data` tables.
2. **Stage 2 – Real 3D Engine & Rasterizer:** Lift `Draw_Hulk` (`0x0042B430`–`0x00430830`), `Construct_Object` (`0x00428700`), `Wall_Init` (`0x00427800`), `DrawCel` (`0x004338E0`), and the 4 rasterizer modes (`0x00438592`, `0x0044672F`, `0x004460AC`, `0x0043971B`) + 3D projector (`0x00439484`/`0x0043951A`).
3. **Stage 3 – Terminators, Collision, Doors, Nav-Graph, Orders & Training Scripts:** Lift `0x0041BEF0`–`0x0041E200`, `0x0041F7C0`–`0x00426940`, and `0x00432DB0`–`0x00433830`.
4. **Stage 4 – Tactical Operations UI & Scanner:** Lift `0x00402470`–`0x00403EB0`, `0x00433CF0`–`0x004382FF`, and Freeze Time (`0x00430830`).
5. **Stage 5 – Stealer AI, Weapons/Flames/Objects, Close Assault & Objectives:** Lift `0x004097B0`–`0x0040E950`, `0x004103E0`–`0x00412EF0`, and `0x00424460`–`0x004252E0`.
