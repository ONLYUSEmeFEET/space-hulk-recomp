# 07 – Core Engine Subsystems, Exact `.MIS` Entity Map & Renderer Architecture

This specification synthesizes our verified binary findings across `HULKW95.EXE` (`0x00460500..0x0047292C`), the 55 Saturn COFF structs ([05_saturn_symbols_and_structs.md](05_saturn_symbols_and_structs.md)), and the 39.7 KB of recovered Saturn renderer C source (`Draw_Main_View`, `Draw_Hulk`, `sort_out_door`, `PositionHulkObject`, `AdjustBrightness`, `Calculate_3D`).

---

## 1. Complete 74,796-Byte (`0x1242C`) PC `.MIS` Layout (`VA 0x00460500..0x0047292C`)

Every field below was corroborated across `TUT1.MIS`, `CMP01.MIS`, `M1.MIS`, and `BAPTISM.MIS` against the exact compiler-emitted Saturn structs:

| File Offset | VA (`0x460500+`) | Size (B) | Count x Stride | Verified Engine Structure |
|---|---:|---:|---|---|
| `0x00000..0x00017` | `0x00460500` | 24 | 6 x `u32` | Header: `[0..2]=0x80`, **`+0x0C` = `width`**, **`+0x10` = `height`**, `+0x14` = `pad/flags` |
| `0x00018..0x07547` | `0x00460518` | 30,000 | `7,500 x u32` | **`Grid1` (`HulkGrid1`)**: row-major `y * width + x`. `0` = open corridor, `1` = solid void, `0x00800000` = door/junction/special tile |
| `0x07548..0x0EA77` | `0x00467A48` | 30,000 | `7,500 x u32` | **`Grid2` (`HulkGrid2`)**: wall-face texture nibbles (`bits 0..15` N/E/S/W wall variants) + high-bit tile attributes (light/flame/door markers) |
| `0x0EA78..0x0F03F` | `0x0046EF78` | 1,480 | `40 x 36 B` (+40) | **`HulkDoor Doors[40]`** (`struct HulkDoor`, `36 B = 0x24`): `Common Cmn (28 B)`, `Requestor`, `DeathCount`. Coordinates in `frac16` (`0x10000 = 1.0 tile`) |
| `0x0F040..0x0F1E7` | `0x0046F540` | 424 | `15 x 28 B` (+4) | **`EntryPoint EntryPoints[15]`** (`struct EntryPoint`, `28 B = 0x1C`): `HulkStd (16 B)`, `obj_weight`, `term_weight`, `overall_weight` |
| `0x0F1E8..0x0F337` | `0x0046F6E8` | 336 | `12 x 28 B` | **`Objective Objectives[12]`** (`struct Objective`, `28 B = 0x1C`): `Flags` (`0xC0000003`=Flame room, `0xC0000001`=Reach exit, `0xC0000004`=Clear/Hold, etc.), `ObjFlags`, `SoundFile`, `HulkArea (X, Y, W, H in frac16)` |
| `0x0F338..0x11277` | `0x0046F838` | 8,000 | `10 x 800 B` | **Terminator AI Order Script Buffers** (`0x320 B` per Terminator slot) |
| `0x11278..0x112C7` | `0x00471778` | 80 | `10 x 8 B` | **`TerminatorScript Scripts[10]`** (`8 B` each): `Group`, `Priority`, `Flags`, `ObjectRequired`, `OrderPtr` |
| `0x112C8..0x11B07` | `0x004717C8` | 2,112 | – | Mission timers, spawn rates, stealer limits, and runtime counters |
| `0x11B08..0x12237` | `0x00472008` | 1,840 | `10 x 184 B` | **`Terminator Terminators[10]`** (`struct Terminator`, `184 B = 0xB8`): `Cmn.Flags` (bits `6..7` = facing `0x00` N / `0x40` E / `0x80` S / `0xC0` W; bit `30..31` active), `Cmn.X/Y` (`frac16`, tile center = `+0x8000`), `RightWeapon` (`1`=Storm Bolter, `8`=Heavy Flamer, `2`=Assault Cannon, etc.), `LeftWeapon`, `RightAmmo`, `LeftAmmo`, `Attrition`, `Combat`, `Name`, `Voice` |
| `0x12240..0x123CF` | `0x00472740` | 400 | `10 x 40 B` | **`Object Objects[10]`** (`struct Object`, `40 B = 0x28`): `Cmn`, `Height`, `GraphicNum`, `Type` (`3`=Relic, `6`/`7`=Ammo/CAT/PFG/Explosives/Switch), `EffectSerialNum` |
| `0x123D0..0x1242B` | `0x004728D0` | 92 | – | Spawn/blip coordinates, difficulty flags (`+0x12418 = 0x7F`), **`+0x12420` = `wallset_id` (`1..16`)**, `+0x12424 = 0x40` |

---

## 2. Exact 16-Entry Wallset Table (`HULKW95.EXE` Jump Table `0x0042867C`) & `Grid1`/`Grid2` Texture Mapping

Verified directly from `HULKW95.EXE` (`0x004278C3..0x004286BC`, `0x0042B850`, `0x0042EA2B..0x0042EA68`) and corroborated against `TUT3.MIS` (*Escape*), `CMP01.MIS` (*Incision*), and `TUT1.MIS` (*Purge and Retrieve*):

| `wallset_id` | Theme Name | Palette `.LBM` | LUTs (`.BRT` / `.BLC` / `.LUC`) | Wall / Door / Blood `.CCB` | `floor[0..1]` / `wall[0..7]` / `roof[0..1]` Frames |
|---:|---|---|---|---|---|
| `1` | Spaceship Pipe | `PAL/PIPEPAL.LBM` | `PIPE.BRT` / `.BLC` / `.LUC` | `SPSHIPW`, `SPSHIPD`, `SPSHIPB` | `0,0` / `1..8` / `10,10` |
| `2` | Derelict / Rock | `PAL/ROCKPAL.LBM` | `ROCK.BRT` / `.BLC` / `.LUC` | `ROCKW`, `ROCKD`, `ROCKB` | `0,1` / `2..9` / `10,11` |
| `3` | Cathedral | `PAL/CTHDRPAL.LBM` | `CTHDR.BRT` / `.BLC` / `.LUC` | `CATHW`, `CATHD`, `CATHB` | `0,0` / `1..6,6,6` / `15,16` |
| `4` | Ice | `PAL/ICEPAL.LBM` | `ICE.BRT` / `.BLC` / `.LUC` | `ICEW`, `ICED`, `ICEB` | `0,1` / `2..9` / `11,12` |
| `5` | Rock Chapel | `PAL/ROCKCPAL.LBM` | `ROCKC.BRT` / `.BLC` / `.LUC` | `ROCKCHW`, `ROCKCHD`, `ROCKCHB` | `0,0` / `1..8` / `9,9` |
| `6` | Chapel | `PAL/CHAPPAL.LBM` | `CHAP.BRT` / `.BLC` / `.LUC` | `CHAPELW`, `CHAPELD`, `CHAPB` | `0,1` / `2..9` / `11,12` |
| `7` | Sci-Fi | `PAL/SCIFIPAL.LBM` | `SCIFI.BRT` / `.BLC` / `.LUC` | `SCIFIW`, `SCIFID`, `SCIFIB` | `0,1` / `2..9` / `11,12` |
| `8` | Cargo | `PAL/CARGOPAL.LBM` | `CARGO.BRT` / `.BLC` / `.LUC` | `CARGOW`, `CARGOD`, `CARGOB` | `0,0` / `1..7,7` / `12,13` |
| `9` | Pipe/Rock Link | `PAL/ROCKPAL.LBM` | `ROCK.BRT` / `.BLC` / `.LUC` | `LRPSRKW`, `ROCKD`, `LRPSRKB` | `0,11` / `1..7,12` / `8,13` |
| `10` | Ship/Rock Link | `PAL/PIPEPAL.LBM` | `PIPE.BRT` / `.BLC` / `.LUC` | `LSPSRKW`, `SPSHIPD`, `LSPSRKB` | `0,10` / `1..7,11` / `9,12` |
| `11` | Ship/Chapel Link | `PAL/PIPEPAL.LBM` | `PIPE.BRT` / `.BLC` / `.LUC` | `LSPSCPW`, `SPSHIPD`, `LSPSCPB` | `0,10` / `1..7,11` / `9,12` |
| `12` | Chapel/Rock Link | `PAL/CHAPPAL.LBM` | `CHAP.BRT` / `.BLC` / `.LUC` | `LCPSRKW`, `CHAPELD`, `LCPSRKB` | `0,10` / `1..7,11` / `9,12` |
| `13` | Cargo/Rock Link | `PAL/CARGOPAL.LBM` | `CARGO.BRT` / `.BLC` / `.LUC` | `LCGSRKW`, `CARGOD`, `LCGSRKB` | `0,12` / `1..6,6,13` / `11,14` |
| `14` | Cargo/SciFi Link | `PAL/CARGOPAL.LBM` | `CARGO.BRT` / `.BLC` / `.LUC` | `LCGSCDW`, `CARGOD`, `LCGSCDB` | `0,12` / `1..6,6,13` / `11,14` |
| `15` | RockCh/Pipe Link | `PAL/RCHPPPAL.LBM` | `RCHPP.BRT` / `.BLC` / `.LUC` | `LRKSRPW`, `ROCKCHD`, `LRKSRPB` | `0,9` / `1..7,10` / `8,11` |
| `16` | Chapel/Ship Link | `PAL/CHASPPAL.LBM` | `CHASP.BRT` / `.BLC` / `.LUC` | `LCPSSPW`, `CHAPELD`, `LCPSSPB` | `0,10` / `1..7,11` / `9,12` |

### Exact `Grid1` & `Grid2` Surface Selection Rules (`HULKW95.EXE`)
- **Floor & Ceiling (`0x0042EA2B`..`0x0042EA68`):** Sampled on open corridor tile `Grid1[y * w + x]`:
  - `Grid1 & 0x0800` selects `roof[1]` instead of `roof[0]`.
  - `Grid1 & 0x1000` selects `floor[1]` instead of `floor[0]`.
- **Corridor Wall Faces (`0x0042B850` + `TUT3.MIS` proof):** `Grid2` is stored on the **open corridor tile (`prev_x, prev_y`)** adjacent to the solid wall (solid tiles always have `Grid2 == 0`):
  - `bits 0..3` = **West** wall (`step_x == -1`)
  - `bits 4..7` = **East** wall (`step_x == +1`)
  - `bits 8..11` = **North** wall (`step_y == -1`)
  - `bits 12..15` = **South** wall (`step_y == +1`)
  - Lower 3 bits (`nib & 7`) index `wall[0..7]`; bit 3 (`nib & 8`) horizontally mirrors the texture (`u = 1.0 - u`).

---

## 3. Coordinate System, Facing & Fixed-Tick Simulation

- **World Space:** `frac16` (16.16 signed fixed-point). `1` grid tile = `65,536` (`0x10000`). Tile `(tx, ty)` center = `(tx * 0x10000 + 0x8000, ty * 0x10000 + 0x8000)`.
- **Angle Convention:** `0..255` (or 16-bit `0..65535` continuous angle for smooth turning), where `0x00` = North (`-Y`), `0x40` = East (`+X`), `0x80` = South (`+Y`), `0xC0` = West (`-X`).
- **Deterministic Fixed-Step Tick:** Core simulation advances at a fixed **30 Hz** (`dt = 1/30 s`) using pure integer/fixed-point arithmetic (`sh_sin16`, `sh_cos16`, `sh_vec_to_angle`, `sh_isqrt64`) and a deterministic PRNG (`xorshift32` seeded from mission/difficulty state) so headless regression runs (`tests/test_sim_determinism.c`) produce bit-exact `ShSimState` 64-bit FNV-1a digests and Goal 4 lockstep drops in cleanly.

---

## 4. Software 3D Corridor Renderer & Palette Lighting

- **Authentic Base Resolution:** `320x240` 8-bit indexed software framebuffer (with optional `640x480` / `960x540` Hi-Res Widescreen mode toggling internal render width/height while using the exact same wall `.CCB` textures and `.BRT` lighting LUT!).
- **Rendering Pipeline:**
  1. Textured perspective-correct raycast / DDA corridor walls + doors (closed, opening, open, destroyed bulkhead) + floor & ceiling casting sampled directly from the loaded wallset's `*W.CCB` (`64x64` clean floor/ceiling frames + `128x128` wall variants) and `*D.CCB` doors (while `*B.CCB` provides blood-splattered overlays, `CCB*BloodPtrPtrs`), shaded by distance + tile flame glow through the wallset's exact `32 x 256` **`.BRT` brightness lookup table** (`brt[shade_level * 256 + pixel_idx]`).
  2. Depth-buffered (1D Z-buffer per column) billboarded `.CCB` sprites for fellow Terminators (`TERM.CCB`), Purestrain Genestealers (`STEALERS.CCB`), Hybrids (`HYBRID.CCB`), Magus (`MAGUS.CCB`), Patriarch (`PATRIACH.CCB`), Chaos Space Marines (`TRAITORS.CCB`), Flames (`OTHRFLMS.CCB`), Explosions (`OTHR_EX.CCB`), and Objects (`OBJECT.CCB`) – matching `PositionHulkObject` / `AdjustBrightness` lighting semantics.
  3. First-person weapon viewmodel (`ART/SB.CEL`, `HF.CEL`, `AC.CEL`, `PG.CEL`, `CF.CEL`, `PS.CEL`, `TH.CEL`, `SS.CEL`, `LC.CEL`), muzzle flash, visor frame, MiniScanner (bottom-left), Attrition & Experience bars (top-left, matching 1996 PC/Saturn layout), weapon icons & Freeze Time bar (bottom-center).

---

## 5. EA TGV Audio (`1SNh` / `1SNd` EACS IMA ADPCM)

- `1SNh` sets `compression = 2` (Electronic Arts IMA ADPCM) at `22,050 Hz`, 2 channels, 16-bit.
- Each `1SNd` chunk begins with a 4-byte sample count (or raw interleaved stereo IMA nibbles for EACS `comp=2`) decoded with standard IMA step-index tables (`step_table[89]`, `index_table[16]`) into 16-bit stereo PCM for `audio_sdl.c`.
