# Space Hulk: Vengeance of the Blood Angels – Native Windows 11 Recompilation

An accurate, native 64-bit Windows port of the 1996 PC release of *Space Hulk: Vengeance of the Blood Angels* (`HULKW95.EXE`).

> [!IMPORTANT]
> This repository and its releases contain **no copyrighted game data**. You must supply your own retail 1996 PC Win95 CD/ISO.

## Highlights (`v3.0.0-enhanced` & `v1.1.0-vanilla`)

Two native 64-bit Windows executables are built side-by-side (zero extra DLLs beyond `SDL2.dll`):
- **`hulk_x64.exe` (Vanilla `v1.1.0-vanilla`):** 100% pure 1996 retail port (`user\hulk.ini`).
- **`hulk_enhanced_x64.exe` (Phase 4 & 5 Enhanced `v3.0.0-enhanced`):** Opt-in OpenGL 3.3 Core remaster (`user\hulk_enhanced.ini`) with instant **`F8`** switching to 100% bit-exact Authentic 1996 mode and full vanilla multiplayer lockstep compatibility:
  - **Native HD & Hor+ Widescreen 3D Renderer:** OpenGL 3.3 Core 3D world rendering at full native resolution (1080p/1440p/4K), true Hor+ 16:9 FOV, 5-rect edge-anchored HUD (or 4:3-safe), aspect-preserving 16:9 Close Assault & First-Person weapons, full-16:9 Death Visor-Static, authentic stage clear colors (including icy white-out fog on ice missions), and selectable texture filtering (`nearest` / `sharp` / `linear`), lighting (`classic` / `smooth`), and optional CRT scanlines.
  - **60 / 120 / 165+ FPS Full-World Interpolation:** Zero-latency sub-frame interpolation for camera pose, 3D moving entities (Genestealers, Terminators, projectiles), first-person weapon swings (dropping to authentic 12.5 Hz during Genestealer Close Assault), screen shake, Death Static, and Tactical Map cursor while keeping the deterministic 12.5 Hz simulation untouched.
  - **Atmospheric Squad PIP Helmet-Cams (`F9` / `Shift+F9`) & Direct Switching (`F1`–`F5` / Click):** Live read-only helmet-cam feeds across 3 layouts (`2x2 grid`, `top row`, `sides`) with pulsing crimson attack borders, optional KIA static for fallen marines, Co-op MP player names with automatic Deathmatch anti-peek, and instant **`F1`–`F5`** or **Click-a-PIP-cam** Terminator switching in unlocked single-player missions.
  - **Cross-Port Extras & 3DO Japan Voice-Over Pack (`tools\import_crossport.py`):** Play the hidden retail PC `DEMO.MIS`, drop custom 74,796-byte `.mis` files into `user\extras\missions\`, import curated cut 3DO maps (`cmp08a`, `cmp09a`, `cmp10a`; `--include-dev-maps` for dev stubs) from your own 3DO USA disc, or import all **2,361** Japanese voice clips from your own 3DO Japan disc (`--3do-jp-voice`) with live EN/JP switching in `F10`.
  - **Multiplayer v2 & Local Multi-Instance Same-PC MP (`tools\launch_local_mp.ps1`):** Backward-compatible UDP `SHDP` v2 ping/capability negotiation, live MP Ping / Sync HUD pill, in-overlay `F10` Quick-Connect IP, automatic SHA-256 UDP custom/cut mission sync (`mp_cache\`), and tiled 2–4 player local same-PC multiplayer (`--gamepad-index`, `--bg-gamepad`, `--window-pos`, `--window-size`).
  - **Modern Input Ergonomics, Full In-Game Rebinding & Redesigned `F10` Options Overlay:** `WM_INPUT` raw relative mouse turning/pitching, 1st-person twin-stick gamepad look, optional Fixed North-Up Mini-Radar & Wall Auto-Turn toggle, full live in-game rebinding for all **11 gameplay keys**, **9 Enhanced hotkeys (including `Ctrl`/`Shift`/`Alt` combinations and right-side/numpad keys)**, and **9 gamepad buttons** with human-readable key names, and a streamlined 5-tab Blood Angels Gothic `F10` overlay (`1:VIDEO`, `2:HUD/CAMS`, `3:CONTROLS`, `4:EXTRAS`, `5:CHEATS`) with slider bars, toggle pills, live descriptions, and all 9 retail single-player cheats (locked OFF in MP/Authentic).

### Core Engine (`hulk_x64.exe` & `hulk_enhanced_x64.exe`)

- **100% Native C11 x64 Binary (`hulk_x64.exe`):** All 642 retail game functions plus 212 HAL/CRT/Audio/Netplay/Entry functions (854 total) reimplemented in native C11. Zero guest x86 `.text` is mapped or executed (`PAGE_NOACCESS`, native DEP + ASLR enabled); retail `HULKW95.EXE` is used strictly as a data-only asset for `.rdata`/`.data`.
- **Bit-Exact Vanilla Parity:** Proven frame-for-frame identical to the unmodified 1996 executable on both simulation state (`sim_hash`) and 8-bit framebuffer + palette (`fb_hash`) across 7 deterministic `.shrec` replays (12,200 frames, including a 10,000-frame steady-state soak) and all **69 / 69** missions.
- **Vanilla 1996 Network Multiplayer (LAN & Internet UDP):** Full 2–5 player Co-op and Deathmatch via a native WinSock2 UDP DirectPlay 1.0 shim (zero extra DLLs). Opt-in via `[Network] enabled = 1` in `user\hulk.ini` or `--netplay` / `--connect <ip>` on the command line, with automatic LAN/localhost discovery, direct-IP WAN connect, heartbeat disconnect detection, and wire-level interoperability across `hulk_x64.exe`, `hulk_standalone.exe`, and unmodified `HULKW95.EXE` (`hulkhost.exe --no-reimpl`).
- **Vanilla-Preserving Host QoL (`user\hulk.ini`, auto-generated on first run):**
  - Retail difficulty selector (`[Gameplay] difficulty = easy | normal | hard | 0..255`, matching `HULKSET.EXE`, also overridable via `--difficulty`).
  - Live `Alt+Enter` borderless fullscreen / resizable window toggle with persistent settings.
  - Optional exact `integer_scale` for crisp 320×240 multiples with 4:3 letterboxing.
  - Remappable keyboard controls (1996 retail defaults out of the box, one-line `preset = wasd` option, or individual key bindings for all 11 actions).
  - Modern **SDL2 GameController** support (Xbox / PlayStation / Switch Pro, hot-plug, configurable deadzone, remappable buttons, plus optional Right Stick virtual mouse cursor for menus and the tactical map).
  - Host-side mixer volume controls (`master_volume`, `music_volume`, `voice_volume`, `sfx_volume`).
  - Portable saves and settings under `user\` (zero Windows Registry writes).
- **Fixed Streaming Audio Cutoffs:** Resolves the retail `AudioStream_Poll` chunk-boundary spin-drain bug and adds sub-block DirectSound cursor interpolation so opening menu music, full campaign mission briefings, and in-game audio streams play to completion without cutting off.

## Playing a Release Build

1. Download and extract the latest `space-hulk-votba-recomp-*-win64.zip` release archive.
2. Copy the `HULKDATA\` folder from your retail 1996 PC Win95 CD/ISO (or extract it with `tools\extract_assets.py`) next to `hulk_x64.exe` (or inside a `data\` subfolder):
   ```text
   hulk_x64.exe
   SDL2.dll
   HULKDATA\
     BIN\HULKW95.EXE
     ...
   ```
3. Run `hulk_x64.exe` (or `hulk_x64.exe --windowed 3`).
4. On first launch, default portable settings are automatically created in `user\registry.ini` and `user\hulk.ini`.

> [!NOTE]
> The port validates `HULKDATA\BIN\HULKW95.EXE` against the retail 1996 PC SHA-256 (`0452557a32831006feb616b2335df6bd2619b25e7ef42b8ad98ab7eb2cdd18f8`).

## Controls & Configuration (`user\hulk.ini`)

Press **`Alt+Enter`** at any time to toggle between borderless fullscreen and windowed mode. All other host options live in `user\hulk.ini` (auto-generated on first run; delete it to restore defaults).

### Default Keyboard Controls (1996 Retail)

Set `preset = wasd` under `[Keyboard]` in `user\hulk.ini` for WASD movement (`W`/`S`/`A`/`D`, `Space` Primary, `Q` Secondary, `E` Use/Door), or override any action individually:

| Action (`hulk.ini` key) | Retail Default | WASD Preset | Function |
|---|---|---|---|
| `move_forward` | `Up` | `W` | Move forward / Look up (with Look Modifier) |
| `move_backward` | `Down` | `S` | Move backward / Look down (with Look Modifier) |
| `turn_left` | `Left` | `A` | Turn left / Fine turn left (with Look Modifier) |
| `turn_right` | `Right` | `D` | Turn right / Fine turn right (with Look Modifier) |
| `fire_primary` | `Space` | `Space` | Primary weapon (left hand) / Melee / Place order |
| `fire_secondary` | `Tab` | `Q` | Secondary weapon (right hand) / Melee / Cycle order |
| `use_door` | `Backspace` | `E` | Open/close door / Pick up object / Cycle Terminator |
| `tactical_confirm` | `Enter` | `Enter` | Tactical Map (Freeze-Time) / Confirm |
| `pause_back` | `Escape` | `Escape` | Pause menu / Exit Tactical Map / Back |
| `look_modifier` | `Shift` | `Shift` | Hold to pitch camera, fine-turn, or zoom map |
| `aim_modifier` | `Ctrl` | `Ctrl` | Hold position / Manual cursor aim |

### Default Gamepad Controls (SDL2 GameController)

Xbox, PlayStation, and Switch Pro controllers are detected automatically (including hot-plug). All button mappings, `deadzone`, `right_stick_cursor`, and `cursor_speed` can be customized under `[Gamepad]` in `user\hulk.ini`:

| Input | Default Action |
|---|---|
| Left Stick / D-Pad | Move / Turn / Menu Navigation |
| Right Stick | Virtual Mouse Cursor (menus, tactical map, manual aim) |
| `RT` (`R2`) | Primary Fire / Left Weapon |
| `LT` (`L2`) | Secondary Fire / Right Weapon |
| `X` (`Square`) | Use / Open-Close Door / Pick Up |
| `Y` (`Triangle`) | Tactical Map / Freeze-Time |
| `Start` (`Options`) | Pause / Back |
| `LB` (`L1`) | Look Pitch / Fine Turn / Tactical Zoom Modifier |
| `RB` (`R1`) | Hold Position / Manual Aim Modifier |
| `A` (`Cross`) | Virtual Left Mouse Click (confirm / widgets / orders) |
| `B` (`Circle`) | Virtual Right Mouse Click (secondary widget / cycle) |

### Difficulty & Network Multiplayer (`user\hulk.ini`)

Both `[Gameplay]` difficulty and `[Network]` multiplayer are configured in `user\hulk.ini` (and can be overridden on the command line). Single-player deterministic/replay modes automatically bypass these overrides to preserve bit-exact parity.

```ini
[Gameplay]
# Retail HULKSET.EXE difficulty: easy (0), normal (128), hard (255), or 0..255
difficulty = normal

[Network]
# Set enabled = 1 (or pass --netplay / --connect) to show the Network Mission menu
enabled = 0
port = 23456
# Leave empty for automatic LAN/localhost discovery, or set Host IP/hostname for Internet play
connect_host =
# Optional default multiplayer callsign (up to 19 characters)
player_name =
```

- **LAN Play:** Enable multiplayer (`--netplay` or `enabled = 1`). One player chooses **Start network mission** (Co-op or Deathmatch); other players on the same LAN choose **Join network mission** and select the auto-discovered session.
- **Internet (WAN) Play:** The Host forwards UDP port `23456` (or their custom `--port`) on their router and launches with `--netplay`. Clients launch with `--connect <host-ip>` (or set `connect_host = <host-ip>` in `user\hulk.ini`) and choose **Join network mission**.
- **Same-PC 2-Window Test:**
  ```powershell
  # Window 1 (Host):
  .\build\x64\hulk_x64.exe --windowed 2 --netplay --name Host1
  # Window 2 (Client):
  .\build\x64\hulk_x64.exe --windowed 2 --connect 127.0.0.1 --name Client2
  ```

## Enhanced Edition Guide (`hulk_enhanced_x64.exe` – `v3.0.0-enhanced`)

### In-Game Options & Full Control Rebinding (`F10`)

Press **`F10`** at any time to open the 5-tab Blood Angels Options overlay (`1:VIDEO`, `2:HUD/CAMS`, `3:CONTROLS`, `4:EXTRAS`, `5:CHEATS`):
- **`3:CONTROLS → REBIND KEYBOARD`:** Live-rebind all 11 gameplay keys (including Numpad and right-side keyboard keys) or switch between `RETAIL 1996` and `WASD` presets. Changes apply immediately without restarting.
- **`3:CONTROLS → REBIND HOTKEYS`:** Live-rebind `OPTIONS MENU` (`F10`), `PRESET TOGGLE` (`F8`), `HELMET CAMS` (`F9`), `CAM LAYOUT` (`Shift+F9`), and `SQUAD SLOT 1`–`5` (`F1`–`F5`) to any key or **`Ctrl`/`Shift`/`Alt` combination**.
- **`3:CONTROLS → REBIND GAMEPAD`:** Press any button or trigger on your connected Xbox/PlayStation/Switch controller (or cycle with Left/Right) to rebind all 9 gamepad actions live.

### Optional Cross-Port Importer (`tools\import_crossport.py`)

Supply your own legally owned retail 3DO disc images (`.bin`/`.iso` or extracted folders) to unlock optional extras under `user\extras\` (never bundled in releases):

```powershell
# Import the 3 curated cut/alternate 3DO USA missions (cmp08a, cmp09a, cmp10a)
# Add --include-dev-maps to also include minor drafts & dev test stubs
python tools\import_crossport.py --3do-maps "<path-to-3do-usa.bin>" --out user\extras

# Import all 2,361 Japanese voice clips from the retail 3DO Japan disc (live EN/JP toggle in F10 -> 4:EXTRAS)
python tools\import_crossport.py --3do-jp-voice "<path-to-3do-japan.bin>" --out user\extras
```

- Hidden retail PC **`DEMO.MIS`** and any 74,796-byte custom `.mis` dropped into `user\extras\missions\` appear automatically in **`F10 → 4:EXTRAS`** (or launch via `--extra-mission <name_or_path>`).
- In Enhanced UDP Multiplayer, custom/cut missions launched by the host are automatically streamed and SHA-256 verified to MPv2 clients (`user\extras\missions\mp_cache\`).

### Local Multi-Instance Same-PC Multiplayer (`tools\launch_local_mp.ps1`)

Spawn 2–4 tiled windows over `127.0.0.1`, each bound to its own controller (`--gamepad-index 0..3`) with background gamepad input enabled (`--bg-gamepad`):

```powershell
powershell -ExecutionPolicy Bypass -File tools\launch_local_mp.ps1 -Players 2 -Mode enhanced
```

## Building from Source

### Requirements

- Windows 10/11 (x64)
- MSYS2 (`C:\msys64`) with:
  - `mingw-w64-ucrt-x86_64-gcc`, `mingw-w64-ucrt-x86_64-SDL2`, `mingw-w64-ucrt-x86_64-make` (for native `hulk_x64.exe`)
  - `mingw-w64-i686-gcc`, `mingw-w64-i686-SDL2` (for 32-bit `hulkhost.exe` A/B oracle and `hulk_standalone.exe`)
- Python 3.10+ (asset extraction and manifest verification)
- Your retail 1996 PC disc image

### Quick Start (Dev)

```powershell
# 1. Extract HULKDATA from your retail ISO and verify it against the manifest
python tools\extract_assets.py --pc-iso "<path-to-retail-pc-iso>" --out data --verify
python tools\retail_manifest.py verify data\HULKDATA manifests\retail_pc_hulkdata.sha256

# 2. Build all three targets (hulkhost, hulk_standalone, hulk_x64)
powershell -ExecutionPolicy Bypass -File tools\build.ps1

# 3. Run the native x64 build
.\build\x64\hulk_x64.exe --windowed 3

# 4. Package a clean Windows x64 release ZIP into dist\
powershell -ExecutionPolicy Bypass -File tools\package_release.ps1 -Version v1.1.0-vanilla
```

### Verification Gates

```powershell
# Full build + retail manifest + P1 determinism + P2/P3 A/B & x64 replay + all 69 missions:
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -VerifyOracle -VerifyAB -VerifyMissions

# Automated 2-instance multiplayer gate (Co-op, Deathmatch, Difficulty, x64 vs. Retail, Disconnect):
powershell -ExecutionPolicy Bypass -File tools\test_p3_multiplayer.ps1 -TestMode All
```

## Command-Line Options

| Option | Meaning |
|---|---|
| `--windowed [N]` | Resizable window, initial client size N×(320×240) (overrides `hulk.ini`) |
| `--fullscreen` | Borderless fullscreen window (overrides `hulk.ini`) |
| `--config <file>` | Custom host config `.ini` path (default `user\hulk.ini`) |
| `--difficulty <val>` | Override retail difficulty (`easy`, `normal`, `hard`, or `0..255`) |
| `--netplay` | Enable the retail Network Mission menu and UDP DirectPlay 1.0 shim |
| `--connect <host[:port]>` | Enable netplay and query/join a specific Host IP or hostname (implies `--netplay`) |
| `--port <N>` | Override UDP port for hosting or direct-IP discovery (default `23456`) |
| `--name <callsign>` | Override default multiplayer callsign (up to 19 characters) |
| `--root <dir>` | Directory containing `HULKDATA\` (auto-detected next to or above the host) |
| `--mission <NAME>` | Skip intro movies and menus; jump straight to a mission (e.g. `TUT1`, `TUT3`, `CMP01`) |
| `--script <file>` | Frame-indexed input/capture script (see `src/host/script.h`, examples in `tests/scripts/`) |
| `--shot-every N` | Save the front buffer every N presented frames to `user\shots\` |
| `--exit-after N` | Terminate after N presented frames |
| `--setup` | Run `HULKSET.EXE` (`hulkhost.exe`) or seed default `user\registry.ini` (`hulk_x64.exe`) |
| `--deterministic` | Virtual clock, fixed RNG seed, serialized timers, and bypassed host config overrides |
| `--fast` | Skip wall-clock waits in deterministic mode (for fast headless recording/replay) |
| `--seed <N>` | Override deterministic RNG seed (default `0x00125295`) |
| `--record <file.shrec>` | Record per-frame inputs plus `sim_hash` and `fb_hash` (implies `--deterministic`) |
| `--replay <file.shrec>` | Replay a `.shrec` and verify every frame's `sim_hash` and `fb_hash` bit-for-bit |
| `--max-frames <N>` | Stop recording after `N` mission frames |
| `--ab-verify` | Enable per-call A/B snapshot/compare against unmodified `HULKW95.EXE` (`hulkhost.exe`) |
| `--no-reimpl` | Disable all C replacements and run the unmodified 1996 executable (`hulkhost.exe`) |
| `--log <file>` | Log path (default `user\hulkhost.log`) |

## Architecture & Roadmap

The project follows an **oracle-first** architecture (see [CHARTER.md](CHARTER.md) and [docs/audit/2026-12-11_audit.md](docs/audit/2026-12-11_audit.md)):

1. **Phase 1 – Oracle Host (`hulkhost.exe`):** Maps unmodified `HULKW95.EXE` at `0x00400000` on DirectDraw/DirectSound/WinMM/Registry shims with deterministic `.shrec` record/replay.
2. **Phase 2 – Verified C11 Lifts (`src/reimpl/`):** 642/642 `LIFT_1TO1` functions replaced and A/B verified against the unmodified oracle.
3. **Phase 3 – Standalone Native x64 (`v1.0.0-vanilla`, current `main`):** `hulk_standalone.exe` (i686) and `hulk_x64.exe` (native x64) run 100% native C11 with zero guest `.text` execution, plus vanilla-preserving host QoL (`user\hulk.ini`, remappable keys, SDL2 gamepad, `Alt+Enter`, integer scaling, mixer volume controls).
4. **Phase 4+ (upcoming on `phase4` branch):** Opt-in modernization (widescreen/high-res rendering, 60 fps interpolated presentation, extended controls/UI), while preserving the Authentic preset bit-for-bit.

*(The pre-audit hand-written prototype is preserved in git history under tag `legacy-reimpl-2026-12-11`.)*

## Repository Layout

```text
src/host/                  Native host, PE loader, shims, config, gamepad, oracle/replay
src/reimpl/                854 native C11 reimplemented functions (35 modules)
tools/                     build.ps1, package_release.ps1, verification & asset tools
manifests/                 SHA-256 manifest of retail HULKDATA (hashes only)
tests/replays/             Deterministic .shrec oracle verification replays
tests/scripts/             Input/capture scripts for unattended runs
docs/                      REIMPL_STATUS.md, audit report, and RE notes
```

## License

Source code in this repository is licensed under the [MIT License](LICENSE). Bundled third-party library notices and the game-assets disclaimer are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
