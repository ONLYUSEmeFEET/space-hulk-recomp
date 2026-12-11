# 04 – Cross-Port *Vengeance of the Blood Angels* & *Space Hulk* (1993) Content Audit

This document compares every build, demo, beta, and console/PC port of *Space Hulk: Vengeance of the Blood Angels* (1995–1996) present in `resources/games/`, alongside EA's original *Space Hulk* (1993 MS-DOS), to identify all content, media, and gameplay mechanics lost across ports or between the 1993 and 1996 games.

All findings below were verified directly against the disc images (OperaFS and ISO9660), extracted executables (`HULKW95.EXE`, Saturn `HULK.EXE`, PS1 `HULK.EXE` / `FRONT.EXE`), binary `.MIS` / `HULK.RES` / `.FF` archives, and the official 1993 DOS, 1995 3DO, 1996 Saturn, and 1996 Win95 manuals.

---

## 1. Verified Disc Inventory (Important Folder Correction)

Seven *Vengeance of the Blood Angels* disc images and one 1993 *Space Hulk* DOS installation were inspected in `resources/games/`:

| Workspace Folder | Actual Platform & Build | Filesystem | Verified Mission Count | Key Binary / Media Notes |
|---|---|---|---|---|
| `Space Hulk - Vengeance of the Blood Angels (USA) (Beta) (1995-08-01)` | **3DO USA Beta** (Aug 1, 1995) | OperaFS (290 MB, 1,575 files) | 71 raw missions (`97,968 B` BE pre-release struct) | Has full `credits.cpak` (27.8 MB), extended `Terminator.cpak` (+640 KB), 6 unique prototype/draft maps, `others.ccb` (pre-split), only `track04.aiff` and `VoiceA` + `Campaign`. |
| `3DO Interactive Sampler CD 4, The (USA)` | **3DO Playable Demo** | OperaFS (723 MB; `SpaceHulk/` subdir) | 2 missions (`CMP01` + `demo`, `74,900 B` BE) | Ships `CloseAssault.Stream` (12.3 MB), `demo.ccb` (245 KB demo UI), `ea.cpak`/`ea1.cpak`/`smash.cpak`, 2,478 sound clips. |
| `Space Hulk psx - Vengeance of the Blood Angels (USA)` | **3DO USA Retail (1995)** *(folder mislabeled `psx`)* | OperaFS (482 MB, 2,961 files) | 71 raw missions (`74,900 B` BE) + `Missions.huff` (43) | Original Key Game / EA release. Ships `CloseAssault.Stream` (12.3 MB), 6 cut/alternate campaign maps + 2 dev test maps, 7 AIFF music tracks, 2,497 English voice clips. Cut FMV credits. |
| `Blood Angels (Japan)` | **3DO Japan Retail (1995)** | OperaFS (542 MB, 2,832 files) | 71 raw missions (`74,900 B` BE) + `Missions.huff` (43) | Same 71-mission set as 3DO USA, plus a **complete 2,361-clip Japanese voice-over** (`JapaneseSpeech/A..E` + `Campaign`) and Japanese UI/scanner art (`japscanner.ccb`, `japtext.ccb`, `credits_english.ccb`). |
| `Space Hulk sega - Vengeance of the Blood Angels (USA)` | **Sega Saturn USA Retail (1996)** | ISO9660 Mode 1 (`SPACE_HULK`, 197 files) | 65 `.MIS` on disc (`74,900 B` LE; `DEMO.MIS` `74,796 B`), **only 56 wired in `HULK.EXE`** | Restores **full-motion `CREDITS.TGV` (26.3 MB)**, adds Options menu (Difficulty slider), Assault Cannon 5-burst strafe, Map-without-Freeze-Time, and leaves GCC debug symbols (`0x74E20`) + `Charactr.c` source (`0x78010`) in `HULK.EXE`. **Silently dropped 8 solo missions** from menus and dropped Close Assault FMV. |
| `Space Hulk PSOne` | **PlayStation 1 USA Retail (1996)** (`SLUS_002.05`) | ISO9660 Mode 2/XA | 65 missions packed in `HULK.RES` entries 128–192 (`74,900 B` LE) | Only console port keeping **both** `CREDITS.STR` (43.2 MB) **and** `CLOSE.STR` (4.9 MB Close Assault FMV), plus separate Chapel/Library transition FMVs (`CHAP.STR`, `LIB.STR`, etc.) and all 64 solo/campaign missions + `DEMO.MIS` + `CMP04A.MIS`. |
| `Space_Hulk_2_ISO` | **PC Win95 / DOS Retail (1996)** | ISO9660 (`HULK`) | **70 `.MIS` files** (`74,796 B` LE) + `MISSIONS.HUF` (49 chunks) | **Only version with Multiplayer** (Co-op on all Vigil missions + 6 PC-exclusive Network maps: `SFICE`, `BAPTISM`, `HUNT`, `MAYHEM`, `CHAOS`, `PUNISH`). Retains all 63 solo/campaign missions + hidden `DEMO.MIS`. Cut FMV credits (static `CRED0PC..8PC.LBM`), downgraded Close Assault to a 1.3 MB `CLOSEA.CCB` sprite bank, dropped 3DO alternate campaign maps. |
| `HulkFull` | **EA *Space Hulk* (1993 MS-DOS)** | Loose DOS directory (`HULK/`) | **60 missions** in `MIS_DIR/` (`.CMP`, `.ATM`, `.BTM`, `.HLK`, `.NEW`, `.OSM`, `.TSM`) | Original Dark Angels Deathwing game (21-mission Deathwing campaign + 39 tutorials/one-squad/two-squad/original/extra missions). |

---

## 2. Port-by-Port Differences Across *Vengeance of the Blood Angels*

### 2.1 Feature & Mechanics Matrix

| Feature / Subsystem | 3DO (1995) | Saturn (1996) | PS1 (1996) | PC Win95 (1996) |
|---|---|---|---|---|
| **Multiplayer (LAN / Co-op / Deathmatch)** | None | None | None | **Yes (DirectPlay / IPX / TCP-IP)** – Vigil Co-op + 6 dedicated Network maps |
| **Playable Solo + Campaign Missions** | 63 (+8 cut/dev on disc) | **56** (8 solo missions orphaned on disc) | 63 (+`CMP04A`, `DEMO`) | **63 solo/campaign + 6 Network** (+hidden `DEMO.MIS`) |
| **Antechamber Options Menu (Difficulty slider, Audio toggles)** | Absent | Yes (Easy–Hard slider) | Yes | Yes (`HULKSET.EXE` + in-game Setup) |
| **Assault Cannon 5-Burst Strafe Mode** | Absent | Yes (`RShift+A`) | Yes | Yes (`Ctrl+Space`) |
| **Tactical Map Without Freeze Time** | Absent | Yes (`RShift+X`) | Yes | Yes (`Ctrl+Enter`) |
| **HUD Attrition / Experience Placement** | Bottom-right | Top-left | Top-left | Top-left |
| **Full-Motion Video Credits** | **Beta only** (`credits.cpak`, 27.8 MB; cut in 3DO retail) | **Yes** (`CREDITS.TGV`, 26.3 MB – native EA TGV format) | **Yes** (`CREDITS.STR`, 43.2 MB) | **Cut** (static `CRED0PC..8PC.LBM` slides) |
| **Close Assault Full-Motion Video** | **Yes** (`CloseAssault.Stream`, 12.3 MB) | **Cut** (sprite/anim) | **Yes** (`CLOSE.STR`, 4.9 MB) | **Downgraded** (`HULKDATA/CA/CLOSEA.CCB`, 1.3 MB sprite bank) |
| **Chapel / Library Transition FMVs** | Single clips | Single `.TGV` clips | Separate intro + loop `.STR` clips (`CHAP`/`CHAPEL`/`CHAPELB`, `LIB`/`LIBRARY`) | `.TGV` clips (CD accidentally ships both `TGV/` and `ORIGTGV/` copies) |
| **Built-in Cheat Flags in Binary** | Yes (shared engine) | Yes (`CF_Campaign` etc.) | Yes (`FRONT.EXE` strings) | Yes (`HULKW95.EXE` retains all 8 cheat strings: `Invincible player`, `Invincible terminators`, `Easy close assault`, `Player always wins`, `No new stealers`, `Infinite freeze time`, `Infinite ammo`, `No jams or malfunctions`) |
| **Voice-Over Languages** | English (2,497 clips) / **Japanese on JPN disc (2,361 clips)** | English | English (`.XA` banks) | English (`VOICEA..E.FF` + `CAMPAIGN.FF`, 2,515 WAVs) |
| **Music Soundtrack** | 7 AIFF tracks (`01,02,03,04,10,14,16`) | Redbook/stream | `MUSIC.XA` (71.3 MB) | 7 uncompressed WAVs in `MUSIC.FF` (181.7 MB, tracks `01,02,03,04,10,14,16`) |
| **Mission Binary Format** | `74,900 B` Big-Endian (Beta: `97,968 B` BE) | `74,900 B` Little-Endian (`DEMO.MIS`: `74,796 B`) | `74,900 B` Little-Endian (inside `HULK.RES`) | `74,796 B` Little-Endian (`0x68` = 104 bytes shorter than console `74,900 B`) |

### 2.2 Detailed Inventory of Lost / Cut VOTBA Content Worth Restoring

#### Tier 1 – Native-Compatible Lost VOTBA Missions (3DO Retail -> PC)
Every 3DO Retail mission uses the exact same tile-grid, entity, door, and objective schema as PC (`74,900 B` Big-Endian vs. PC's `74,796 B` Little-Endian – trivially convertible via byte-swap + stripping the 104-byte platform trailer):

1. **`cmp08a`** (`54x70`, flags `0x0C02`, on 3DO Beta/USA/JPN): Completely different corridor layout and scale from retail `CMP08` (*Initiative*, `46x56`).
2. **`cmp09a`** (`85x37`, on 3DO Beta/USA/JPN): Completely different wide-layout map from retail `CMP09` (*Killing Ground*, `62x61`).
3. **`cmp10a`** (`66x101`, on 3DO Beta/USA/JPN): Massive alternate map – completely different from retail `CMP10` (*Barren*, `66x81`).
4. **`CMP04good`** (`66x69`, on 3DO USA/JPN): Distinct Grid 1 wall/corridor hash (`06bb67f63481` vs. retail `CMP04` `8e5958248ffe`) – an alternate architectural revision of *Locate*.
5. **`cmp02a`** (`49x54`, on 3DO Beta/USA/JPN): Same Grid 1 geometry as `CMP02` (*Decipher*), but different mission flags (`0x1003` vs. `0x1407`), entity placement, and scripts.
6. **`cmp04a`** (`66x69`, on 3DO USA/JPN): Same Grid 1 geometry as `CMP04`, but distinct flags (`0x1001` vs. `0x1005`) and entity data. *(Note: Saturn also ships `CMP04A.MIS`, but on Saturn `CMP04A.MIS` is a byte-for-byte duplicate of Saturn `CMP04.MIS`, `sha=808454973a`; the real alternate `cmp04a` is on the 3DO discs.)*
7. **Hidden / Developer Maps:**
   - **`DEMO.MIS`** (`25x36`): Already present on the PC CD (index 0 in `HULKW95.EXE` before `M1`) and 3DO Sampler CD 4 (`demo`), but omitted from the PC Vigil mission menu (no display title string). Easily exposed as a playable bonus/demo mission.
   - **`nicktest`** (`19x17`, Nick Wilson's test map) and **`OBJTEST`** (`16x13`, object/interaction test room) from the 3DO discs – useful both as historical bonus rooms and as automated QA test harnesses for our recompilation!

#### Tier 2 – 3DO Beta (1995-08-01) Prototype Missions & Extended Media
The August 1, 1995 3DO Beta uses an earlier `97,968 B` (`0x17EB0`) Big-Endian mission structure (~23 KB larger than retail). Once a small offline struct-converter maps its fields to our native/JSON mission format, it unlocks **6 additional pre-release maps**:
- **`CMP01.old`** (`31x33`) and **`cmp01oldy`** (`31x33`): Early prototypes of Campaign Mission 1 (*Incision*).
- **`m5.orig`** (`37x35`): Alternate corridor layout of Original Mission 5 (*Decoy*).
- **`orig1.orig`** (`40x17`) and **`orig2.orig`** (`46x28`): Alternate layouts of Classic Missions 1–2 (*Purify*, *Swarm*).
- **`ttest`** (`65x68`): Large beta test hulk not present on any retail disc.
- **Extended Terminator Intro (`Terminator.cpak`):** `19,456 KB` in 3DO Beta vs. `18,816 KB` in 3DO Retail (+640 KB of extra intro footage).

#### Tier 3 – Restorable Cross-Port Cinematics & Audio
1. **Full-Motion Credits Video (`CREDITS.TGV` from Sega Saturn, 26.3 MB):** Already encoded in Electronic Arts' exact `.TGV` format used by PC Win95! Restoring it in our PC recompilation replaces the downgraded static `CRED0PC..8PC.LBM` slides with the full-motion credits sequence at virtually zero format-conversion cost. (PS1 `CREDITS.STR` 43.2 MB and 3DO Beta `credits.cpak` 27.8 MB also provide higher-bitrate masters if desired.)
2. **Close Assault FMV (`CloseAssault.Stream` from 3DO, 12.3 MB / `CLOSE.STR` from PS1, 4.9 MB):** Restores the full-motion close-combat presentation cut down to a 1.3 MB sprite bank (`CLOSEA.CCB`) on PC.
3. **Full Japanese Voice-Over Pack (`Blood Angels (Japan)`, 2,361 clips):** Complete Japanese Marine callouts (`Voices A–E`) and Japanese Campaign briefings, selectable as an optional audio language toggle alongside the English PC `VOICEA..E.FF` banks.
4. **Standalone 3DO Intro Logos (`ea.cpak`, `ea1.cpak`, `smash.cpak`) & PS1 Chapel/Library Transition Clips (`CHAP.STR`, `LIB.STR`):** Optional "Console Presentation" toggle.

---

## 3. EA's *Space Hulk* (1993 MS-DOS) vs. *Vengeance of the Blood Angels* (1996)

Verified directly from [Space-Hulk_Manual_DOS_EN.pdf](file:///c:/Users/onlyu/.gemini/antigravity/scratch/space-hulk-recomp/resources/manuals/Space-Hulk_Manual_DOS_EN.pdf), [SHVOTBA-Manual.pdf](file:///c:/Users/onlyu/.gemini/antigravity/scratch/space-hulk-recomp/resources/manuals/SHVOTBA-Manual.pdf), and `resources/games/HulkFull/HULK/MIS_DIR/` (60 mission files).

### 3.1 High-Level Comparison

| Dimension | EA *Space Hulk* (1993 MS-DOS) | *Vengeance of the Blood Angels* (1996 PC) |
|---|---|---|
| **Chapter & Lore** | **Dark Angels (Deathwing)** – Battle for Ma'Caellia, Inquisitor Sabathius, Exterminatus, and boarding the *Sin of Damnation* under Captain Lithonius. | **Blood Angels** – Initiate Vigil & 20-mission Blood Angels Terminator Campaign culminating in the Genestealer Patriarch. |
| **Core Perspective & Movement** | **5-Monitor Tactical Command Deck** viewed from an orbiting strike cruiser (1 Primary Monitor + 4 live smaller helmet-cams). 90-degree grid-snapped movement with pre-rendered ray-traced corridors (`Real-3D`). | **Full-screen 3D FPS / Tactical Hybrid** with smooth continuous turning, **Look Up / Look Down** (`Shift+Up/Down`), **fine aiming** (`Shift+Left/Right`), and a single viewport + corner MiniScanner. |
| **Squad Control & Switching** | Command **1 or 2 full 5-man squads (up to 10 Terminators)** with instant `Switch Squads` (`Spacebar`, flashes when off-screen squad is attacked) and direct F1–F5 / click-to-fire on all 4 secondary monitors. | Single squad (up to 5 Terminators), linear cycling (`Backspace`). In **Campaign**, you are **locked into your own Terminator suit** (no body-hopping; your death = mission failure; you start as a junior subordinate obeying verbal Squad Leader orders until promoted). |
| **Pre-Mission Armory & Roster** | **Persistent 5-Sergeant Roster** (earn feather experience markers; squad permadeath if wiped out or aborted) + **Interactive Tech-Priest Armory** to freely customize every Terminator's weapons before deployment. | Fixed loadouts per mission (no Armory screen). Surviving Terminators carry over with an Experience bar, and teleporter objectives reinforce depleted squads. |
| **Tactical / Planning Screen** | Full-screen **Dual-Map Planning Screen** (full Strategic Map + zoomed Planning Map), **Shift-click Group Order Duplication**, **Range-of-Fire red tile overlay**, explicit **Shot Count orders (I–V)**, **1–6 hidden Blip count mystery**, and **Unmapped / Fog-of-War Hulks**. | Single circular **Tactical Scanner** with zoom/pan, **new orders** (`Cover Direction`, `Follow`, `Retreat`, `Search Area`, `Pick Up`/`Drop`, `Self-Destruct`), and live enemy icons (no hidden 1–6 blip mystery or Fog-of-War). |
| **Close Combat** | **Fully automated** probabilistic melee resolution. | **Interactive timing-based Close Combat** (`Tab` to parry claws, `Space` to strike back). |
| **Enemies** | Purestrain Genestealers only (plus environmental hazards: flammable gas corridors, reactor heat vents). | **5 enemy classes:** Purestrain Genestealers, **Hybrids** (Bolters), **Magus** (Aura, Hellfire, Jinx, Teleport), **Patriarch** (Jinx, Hellfire, summon), and **Chaos Space Marines**. |
| **Weapons & Gadgets** | Storm Bolter, Heavy Flamer, Assault Cannon (hold LMB to **unload all 10 bursts continuously**), Power Glove, Chain Fist, Power Sword, Thunder Hammer & Storm Shield, Lightning Claws. | All 1993 weapons **plus** Power-Glove **Grenade Launcher** (6 frags, bounce/aim via Look Up/Down), **Power Field Generator** (deployable corridor barrier), **Mines** (friend/foe), **Switches**, **Sequentor Modules**, **Attrition** regenerating armor bar. Assault Cannon changed to 5-burst strafe (`Ctrl+Space`). |
| **Mission Content** | **60 missions:** 21-mission Deathwing Campaign (`.CMP`), 5 Basic Tutorials (`.BTM`), 9 Advanced Tutorials (`.ATM`), 6 Originals (`.HLK`), 6 One-Squad (`.OSM`), 4 Two-Squad (`.TSM`), 9 extra `.NEW` missions. | **69 playable missions** (+`DEMO.MIS`): 20 Campaign, 4 Tutorials, 6 Originals, 6 Classics (subset of 1993), 16 Famous/Historical, 11 Classic/Extra Solo, **6 PC Multiplayer Network maps**. |

### 3.2 What Was Lost Between 1993 and 1996 (Worth Restoring)

1. **Pre-Mission Armory & Persistent Sergeant Roster:** In 1993, tailoring squad loadouts in the Tech-Priest Armory (deciding who takes Heavy Flamer vs. Assault Cannon vs. Thunder Hammer/Lightning Claws) and managing 5 persistent Sergeants across a campaign added huge strategic replayability. Completely absent in 1996.
2. **Two-Squad Operations (Up to 10 Terminators & `Switch Squads`):** 1993's 4 Two-Squad missions and multi-squad Deathwing missions let players run pincer operations across large hulks. Cut in 1996.
3. **Multi-Monitor Helmet-Cam Wall (Optional HUD Mode):** Watching all 4 squadmates live in picture-in-picture feeds (and firing from secondary monitors or jumping straight into an ambushed marine) was 1993's signature atmosphere.
4. **Deeper Planning Tools:**
   - **Group Order Duplication** (`Shift`-click to issue the same route/orders to multiple Terminators at once).
   - **Range-of-Fire Overlay** (visualizing corridor firing lanes on the tactical map).
   - **Fog-of-War / Unmapped Hulks & Hidden 1–6 Blips** (restoring tabletop tension where blips don't reveal exact enemy counts until line-of-sight).
5. **The Entire 1993 Dark Angels Deathwing Mission Library (60 Missions):** Only 6 1993 missions survived into 1996's "Classic Missions" (`ORIG1..ORIG6`). The entire **21-mission Deathwing Campaign** (Ma'Caellia & *Sin of Damnation*), all **9 Advanced Tutorials**, **6 One-Squad**, **4 Two-Squad**, and **9 `.NEW`** missions were left behind in 1993's `MIS_DIR/` format – which our Goal 4 mission compiler/loader can convert directly into playable 1996-engine missions!

---

## 4. Strategic Recommendation for `goals.md`

Adding **Lost Cross-Port & 1993 Content Restoration** fits naturally alongside Native Windows 11 Parity and Modernized Multiplayer, **and** pairs cleanly with the Goal 4 Mission Compiler. Rather than expanding scope uncontrollably during Phase 1, the cleanest prioritization is:

1. **Goal 1 – Native Windows 11 Baseline** *(Stability, SDL2/OpenGL, Audio, Engine Reconstruction using Saturn `0x74E20` symbols).*
2. **Goal 2 – Modernized Functional Multiplayer** *(ENet/Winsock2 UDP, decoupled simulation tick vs. render FPS, non-host Tactical Display, shared/voted Freeze Time).*
3. **Goal 3 – Cross-Port & Cut VOTBA Content Restoration (Co-Equal Primary Feature Goal):**
   - **3A (Native Asset / Media Restoration):** Restore Saturn `CREDITS.TGV` FMV, 3DO/PS1 Close Assault FMV (`CloseAssault.Stream` / `CLOSE.STR`), optional Japanese voice pack (`Blood Angels (Japan)`), and the built-in cheat/debug options menu (`Easy close assault`, etc.).
   - **3B (Cut & Beta Mission Pack):** Convert and expose the 6 cut 3DO alternate campaign maps (`cmp08a`, `cmp09a`, `cmp10a`, `CMP04good`, `cmp02a`, `cmp04a`), hidden `DEMO.MIS`, dev maps (`nicktest`, `OBJTEST`), and (via beta struct converter) the 6 3DO Beta prototype maps (`CMP01.old`, `cmp01oldy`, `m5.orig`, `orig1.orig`, `orig2.orig`, `ttest`).
4. **Goal 4 – *Space Hulk* (1993) Feature & Campaign Restoration + Custom Mission Editor:**
   - **4A (Mission Format & Editor):** JSON/TOML mission compiler + 2D/3D editor supporting both SP and MP.
   - **4B (1993 Classic Tactical Mode & Deathwing Pack):** Optional "1993 Classic Rules" toggle (Armory loadout customization, 2-squad switching, group order duplication, range-of-fire overlay, fog-of-war / hidden blips, optional PIP helmet-cams) + automated converter importing EA's 1993 `MIS_DIR/` Deathwing campaign (21 missions) and remaining 1993 missions.
