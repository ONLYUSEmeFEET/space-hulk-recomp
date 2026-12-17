# Space Hulk: Vengeance of the Blood Angels Native Recomp (Vanilla)

A bit-exact 64-bit Windows 10 and 11 port of the 1996 PC release of *Space Hulk: Vengeance of the Blood Angels*. This `vanilla` branch preserves the pure 1996 retail experience (`v1.1.0-vanilla`) with modern Windows support, gamepad controls, portable saves, and LAN or Internet UDP multiplayer.

*AI Disclosure: Developed with AI assistance from Gemini 4 (Gemini 4 Neon) in Google Antigravity.*

*Looking for the OpenGL 3.3 HD widescreen remaster with 60/165+ FPS motion, Squad PIP Helmet-Cams, and the in-game `F10` overlay? Switch to the default [`main`](https://github.com/ONLYUSEmeFEET/space-hulk-recomp/tree/main) branch.*

<p align="center">
  <a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
</p>

<p align="center">
  <img src="docs/screenshots/hero_vanilla.png" alt="Space Hulk Vengeance of the Blood Angels Authentic 1996 Corridor">
</p>

## Screenshots

| Chapel Mission Briefing | Freeze-Time Tactical Overlay |
| :---: | :---: |
| ![Chapel Briefing](docs/screenshots/chapel_briefing.png) | ![Tactical Overlay](docs/screenshots/tactical_overlay.png) |

| Genestealer Close Assault | Corridor Combat (Genestealers and Hybrids) |
| :---: | :---: |
| ![Close Assault](docs/screenshots/close_assault.png) | ![Combat Stealers](docs/screenshots/combat_stealers.png) |

## What's New Over the Original Game

- **Native 64-Bit Windows Port:** Runs the full 1996 campaign and all 69 missions natively on Windows 10 and 11 with bit-exact 1996 gameplay and visuals.
- **LAN and Internet UDP Multiplayer:** Play 2-5 player Co-op and Deathmatch over LAN or direct-IP Internet without legacy DirectPlay. Supports automatic LAN discovery and direct IP connections.
- **Modern Display and Scaling:** Press `Alt + Enter` anytime to switch between borderless fullscreen and a resizable window. Optional integer scaling keeps crisp 4:3 pixels.
- **Remappable Keyboard and Gamepad Controls:** Includes authentic 1996 defaults, a one-line `wasd` preset, full 11-action keybind customization, and plug-and-play Xbox, PlayStation, and Switch Pro controllers with a right-stick tactical cursor.
- **Fixed Audio Cutoffs and Portable Saves:** Fixes the 1996 bug that cut off opening music and mission briefings early. Includes separate volume controls and portable saves in `user\` with zero Windows Registry writes.

## How to Play

*Note: No copyrighted game files are included here. You must supply your own legally owned 1996 PC Windows 95 CD or ISO of Space Hulk: Vengeance of the Blood Angels.*

1. Download and extract the latest `v1.1.0-vanilla` Windows release archive (or install through **RecompLauncher**).
2. Copy the `HULKDATA\` folder from your 1996 PC disc next to `hulk_x64.exe` (or inside a `data\` subfolder).
3. Launch `hulk_x64.exe` (or `hulk_x64.exe --windowed 3`).
4. On first launch, portable settings are created automatically in `user\registry.ini` and `user\hulk.ini`.

## Controls & Hotkeys

Press `Alt + Enter` anytime to toggle fullscreen. Set `preset = wasd` under `[Keyboard]` in `user\hulk.ini` for WASD movement, or customize individual keys and controller bindings in `user\hulk.ini`.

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

## Command-Line Options

| Flag | Description |
| :--- | :--- |
| `--windowed [N]` | Launch in a resizable window scaled to `N`x base size |
| `--fullscreen` | Launch in borderless fullscreen |
| `--config <file>` | Use a custom `.ini` config file (default `user\hulk.ini`) |
| `--difficulty <val>` | Set retail difficulty (`easy`, `normal`, `hard`, or `0..255`) |
| `--netplay` | Enable the Network Mission menu for LAN or Internet play |
| `--connect <host[:port]>` | Enable netplay and connect directly to a Host IP |
| `--port <N>` | Override UDP multiplayer port (default `23456`) |
| `--name <callsign>` | Set multiplayer callsign (up to 19 characters) |
| `--root <dir>` | Point to a specific directory containing `HULKDATA\` |
| `--mission <NAME>` | Skip menus and jump straight into a mission (such as `CMP01`) |

## Building from Source

Requires Windows 10/11 (x64), MSYS2 (`mingw-w64-ucrt-x86_64-gcc`, `mingw-w64-ucrt-x86_64-SDL2`, `mingw-w64-ucrt-x86_64-make`), and Python 3.10+.

```powershell
python tools\extract_assets.py --pc-iso "<path-to-retail-pc-iso>" --out data --verify
powershell -ExecutionPolicy Bypass -File tools\build.ps1
.\build\x64\hulk_x64.exe --windowed 3
```

## Good to Know

- Hosting an Internet multiplayer game requires forwarding UDP port `23456` (or your custom `--port`) on your router.
- Delete `user\hulk.ini` anytime to reset host settings back to 1996 defaults.

## Technical Details

For the oracle-first recompilation architecture, C11 function lifting counts, UDP netcode interoperability, developer replay flags, and verification gates, read [`docs/internals.md`](docs/internals.md).

---

Created by [ONLYUSEmeFEET](https://github.com/ONLYUSEmeFEET) with AI assistance from Gemini 4 (Gemini 4 Neon) in Google Antigravity. Licensed under [LICENSE](LICENSE); see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for third-party library notices and asset disclaimers.
