# Space Hulk: Vengeance of the Blood Angels – Windows 11 Recompilation

Native `x86_64` Windows 11 C99 static recompilation of *Space Hulk: Vengeance of the Blood Angels* (1996 PC), replacing legacy DirectDraw 2.0, DirectSound, WinMM timers, CD-ROM checks, and Windows Registry persistence with portable SDL2 + OpenGL + deterministic 30 Hz pure-integer simulation.

> **Zero-Copyright Policy:** This repository and portable distribution contain **zero** copyrighted game assets. You must provide your own legally owned retail PC Win95 disc/ISO of *Space Hulk: Vengeance of the Blood Angels*.

## Quick Start

1. **Extract your retail PC `HULKDATA/` assets:**
   ```powershell
   python tools/extract_assets.py --pc-iso "<path-to-retail-pc-iso>" --out data --verify
   ```
2. **Build native Windows 11 x64 binaries (MSYS2 UCRT64):**
   ```powershell
   $env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
   mingw32-make all
   ```
3. **Run verification suites:**
   ```powershell
   .\build\test_formats.exe --data-dir data\HULKDATA
   .\build\test_sim_determinism.exe --data-dir data\HULKDATA
   .\build\space_hulk.exe --hal-test
   ```
4. **Launch the game:**
   ```powershell
   .\build\space_hulk.exe
   # Or jump directly into a mission:
   .\build\space_hulk.exe --mission TUT1.MIS
   ```
5. **Create a clean portable Windows 11 folder (`dist/space-hulk-win11-x64/`):**
   ```powershell
   mingw32-make dist
   ```

## Controls (Modern & Classic 1996)

| Action | Modern Preset (Default) | Classic 1996 Preset |
|---|---|---|
| Move / Turn | `W`/`S`/`A`/`D` + Bounded Mouse-Look | Arrow Keys |
| Look Up / Down | Mouse Y / `Shift` + Down/Up | `Shift` + Down/Up |
| Fire / Close Assault Strike | `Left Click` / `Space` | `Space` |
| Grenade / Close Assault Parry | `Right Click` / `Tab` | `Tab` |
| Strafe 5-Burst / Self-Destruct | `Ctrl` + Fire | `Ctrl` + `Space` |
| Open Door / Chain Fist / Use | `E` / `C` / `Alt` | `Alt` / `C` |
| Tactical Operations (Freeze / Live) | `Enter` / `M` (`Ctrl+Enter` Live) | `Enter` (`Ctrl+Enter` Live) |
| Tactical Map Orders | Click Tile (`Left`: Issue, `Right`: Cycle) | Arrow + `Space` / `Tab` |
| Cycle Terminator | `Q` / `Backspace` | `Backspace` |
| Squad Command Deck (5-Cam HUD) | `F5` | `F5` |

All Modern bindings, audio sliders (Music / SFX / Voice), display scaling, and HUD preferences are saved to portable `config.ini` in the working directory (and Campaign progress to `saves/campaign.ini`).

## Roadmap Status
- **Goal 1 (Phase 1A–1D – Native Windows 11 Baseline):** Complete & Verified.
- **Goal 2 (Cross-Port & Cut Content Restoration):** Planned (see `goals.md`).
- **Goal 3 (Mission Editor, Squad Command Deck 5-Cam HUD & 1993 Tactical Rules):** Planned.
- **Goal 4 (ENet/UDP 2–4 Player Lockstep Multiplayer):** Planned.
