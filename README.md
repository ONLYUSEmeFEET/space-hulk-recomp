# Space Hulk: Vengeance of the Blood Angels Native Recomp

A native 64-bit Windows 10 and 11 PC port of the 1996 *Space Hulk: Vengeance of the Blood Angels*. Play in authentic 1996 mode or switch live to an HD widescreen OpenGL remaster with high-FPS motion, squad helmet cameras, modern controls, and UDP multiplayer.

*AI Disclosure: Developed with AI assistance from Gemini 4 (Gemini 4 Neon) in Google Antigravity.*

<p align="center">
  <a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>

<p align="center">
  <img src="docs/screenshots/hero_widescreen.png" alt="Space Hulk Vengeance of the Blood Angels 16:9 HD Corridor">
</p>

## Screenshots

| Squad PIP Helmet-Cams (`F9`) | Freeze-Time Tactical Overlay (16:9 HD) |
| :---: | :---: |
| ![Squad PIP Helmet-Cams](docs/screenshots/pip_helmet_cams.png) | ![Freeze-Time Tactical Map](docs/screenshots/tactical_map.png) |

| Blood Angels `F10` Options Overlay | Native Mission Editor (Testing) |
| :---: | :---: |
| ![F10 Options Overlay](docs/screenshots/f10_options.png) | ![Mission Editor](docs/screenshots/mission_editor.png) |

## What's New Over the Original Game

- **Instant Authentic and Enhanced Toggle (`F8`):** Press `F8` anytime to switch between the 1996 software look and the OpenGL 3.3 HD remaster. Both modes stay compatible in network multiplayer.
- **Native HD and True 16:9 Widescreen:** Render 3D corridors, weapons, and HUD at 1080p, 1440p, or 4K in full 16:9 widescreen. Choose crisp or filtered textures, classic or smooth lighting, and optional CRT scanlines.
- **Smooth High-FPS Motion:** Enjoy 60, 120, or 165+ FPS camera, entity, and weapon movement while keeping the original 1996 game timing identical. Close Assault drops back to original pacing for authentic melee feel.
- **Squad PIP Helmet-Cams (`F9`):** Watch live helmet-cam feeds from your squadmates in 3 layouts (`2x2 grid`, `top row`, or `sides`) with red attack warning borders. Press `F1`-`F5` or click a camera feed to jump straight to that Terminator in unlocked single-player missions.
- **In-Game `F10` Options and Full Rebinding:** Press `F10` for a 6-tab Gothic options menu (`VIDEO`, `AUDIO/GAME`, `HUD/CAMS`, `CONTROLS`, `EXTRAS`, `CHEATS`) with live draggable audio volume and difficulty sliders, a Skip FMV toggle, and live rebinding for all 11 gameplay keys (including distinct Left/Right Ctrl, Shift, and Alt), 9 hotkeys, and 9 gamepad buttons.
- **Modern Mouse and Gamepad Controls:** Includes raw mouse turning and pitching, a WASD preset, and plug-and-play Xbox, PlayStation, and Switch Pro controllers with twin-stick look or a right-stick tactical cursor.
- **LAN, Internet, and Same-PC Multiplayer:** Play 2-10 player Co-op and Deathmatch over LAN or direct-IP Internet without legacy DirectPlay. Use `tools\launch_local_mp.ps1` to run 2-4 tiled windows on one PC with separate controllers.
- **Cross-Port Missions and Japanese Voice Pack:** Play the hidden retail PC `DEMO.MIS` or drop custom `.mis` files into `user\extras\missions\`. Open `F10 -> 5:EXTRAS` in-game to import cut 3DO USA missions or the 3DO Japan voice pack directly from your own 3DO disc images (`.iso`, `.bin`, `.img`, `.cue`) and toggle English or Japanese voices live.
- **Mission Editor and Random Mission Generator (Testing):** Launch `hulk_editor_x64.exe` (or open it from `F10 -> 5:EXTRAS`) to create custom `.mis` maps, edit squads and objectives, and playtest with `F5`. You can also roll completable random missions across 8 archetypes and 3 map sizes in the editor or directly inside `F10 -> 5:EXTRAS`. Both features are in testing while edge cases are ironed out.
- **Fixed Audio Cutoffs and Portable Saves:** Fixes the 1996 bug that cut off mission briefings and opening music early. All settings and saves live in `user\` with zero Windows Registry writes.

## How to Play

*Note: No copyrighted game files are included here. You must supply your own legally owned 1996 PC Windows 95 disc image (`.iso`, `.bin`, `.img`, `.cue`) or extracted `HULKDATA\` folder from Space Hulk: Vengeance of the Blood Angels.*

1. Download and extract the latest Windows release archive (or install through **RecompLauncher**).
2. Launch `hulk_enhanced_x64.exe`.
3. On first launch, a Windows file picker opens automatically. Select your 1996 PC disc image (`.iso`, `.bin`, `.img`, `.cue`) to extract the game files automatically, or select `HULKW95.EXE` inside an already-extracted `HULKDATA\BIN\` folder.
4. Your selection and portable settings save automatically under `user\` (`user\game_root.txt` and `user\hulk_enhanced.ini`), so future launches boot straight into the game. Press `F8` anytime to switch between Enhanced HD and bit-exact 1996 Authentic mode.

## Controls & Hotkeys

Press `Alt + Enter` anytime to toggle fullscreen. Rebind any key or controller button inside the `F10` menu (Enhanced) or `user\hulk.ini` (Vanilla).

| Action | 1996 Default | WASD Preset | Gamepad |
| :--- | :--- | :--- | :--- |
| Move Forward / Back | `Up` / `Down` | `W` / `S` | `Left Stick` / `D-Pad` |
| Turn Left / Right | `Left` / `Right` | `A` / `D` | `Left Stick` / `D-Pad` |
| Primary Weapon / Order | `Space` | `Space` | `RT` (`R2`) |
| Secondary Weapon / Cycle | `Tab` | `Q` | `LT` (`L2`) |
| Use / Open Door / Cycle Marine | `Backspace` | `E` | `X` (`Square`) |
| Tactical Map / Confirm | `Enter` | `Enter` | `Y` (`Triangle`) |
| Pause / Back | `Esc` | `Esc` | `Start` |
| Look / Zoom Modifier | `Shift` | `Shift` | `LB` (`L1`) |
| Hold Position / Aim Modifier | `Ctrl` | `Ctrl` | `RB` (`R1`) |

| Enhanced Hotkey | Function |
| :--- | :--- |
| `F10` | Open 6-tab Options Overlay |
| `F8` | Toggle Enhanced HD and Authentic 1996 mode |
| `F9` / `Shift + F9` | Toggle Squad PIP Helmet-Cams / Cycle layout |
| `F1`-`F5` | Jump directly to Squad Terminator 1-5 (single-player) |

## Command-Line Options

| Flag | Description |
| :--- | :--- |
| `--windowed [N]` | Launch in a resizable window scaled to `N`x base size |
| `--fullscreen` | Launch in borderless fullscreen |
| `--config <file>` | Use a custom `.ini` config file |
| `--difficulty <val>` | Set difficulty (`easy`, `normal`, `hard`, or `0..255`) |
| `--skip-fmv` | Skip startup logos and transition FMV movies straight to menus |
| `--no-audio` / `--mute` | Start muted (`master_volume = 0`) for the session |
| `--volume <0..100>` | Override master audio volume (`--music-volume`, `--voice-volume`, `--sfx-volume` also supported) |
| `--netplay` | Enable the Network Mission menu for LAN or Internet play |
| `--connect <host[:port]>` | Enable netplay and connect directly to a Host IP |
| `--port <N>` | Override UDP multiplayer port (default `23456`) |
| `--name <callsign>` | Set multiplayer callsign (up to 19 characters) |
| `--root <dir>` | Point to a specific directory containing `HULKDATA\` |
| `--mission <NAME>` | Skip menus and jump straight into a mission (such as `CMP01`) |
| `--extra-mission <name>` | Launch a custom or imported `.mis` mission directly |
| `--authentic` / `--vanilla` / `--enhanced` | Force Authentic 1996 (Vanilla) or Enhanced HD visual mode on startup |
| `--no-pip` / `--pip-layout <right_grid\|sides\|top>` | Disable Squad PIP Helmet-Cams or select their layout |
| `--voice-lang <en\|jp>` | Choose English or imported Japanese 3DO voice audio |

## Building from Source

Requires Windows 10/11 (x64), MSYS2 (`mingw-w64-ucrt-x86_64-gcc`, `mingw-w64-ucrt-x86_64-SDL2`, `mingw-w64-ucrt-x86_64-make`), and Python 3.10+.

```powershell
python tools\extract_assets.py --pc-iso "<path-to-retail-pc-iso>" --out data --verify
powershell -ExecutionPolicy Bypass -File tools\build.ps1
.\build\x64\hulk_enhanced_x64.exe --windowed 3
```

## Good to Know

- Hosting an Internet multiplayer game requires forwarding UDP port `23456` (or your custom `--port`) on your router.
- Custom and cut missions hosted in Enhanced multiplayer stream automatically to connected clients with verification.
- Single-player cheats in `F10` are automatically locked off in Multiplayer and Authentic modes.
- To import optional 3DO cut missions or Japanese voices from your own 3DO discs, use the built-in browser under `F10 -> 5:EXTRAS` (no Python required). Command-line `tools\import_crossport.py` instructions are in `docs/internals.md`.

## Technical Details

For the oracle-first recompilation architecture, C11 function lifting counts, UDP `SHDP` v2 netcode, developer/replay flags, and verification gates, read [`docs/internals.md`](docs/internals.md).

---

Created by [ONLYUSEmeFEET](https://github.com/ONLYUSEmeFEET) with AI assistance from Gemini 4 (Gemini 4 Neon) in Google Antigravity. Licensed under [LICENSE](LICENSE); see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for third-party library notices and asset disclaimers.
