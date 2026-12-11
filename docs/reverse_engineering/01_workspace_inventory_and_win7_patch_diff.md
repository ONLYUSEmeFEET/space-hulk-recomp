# 01 – Workspace Inventory & Windows 7 Patch Binary Diff

All hashes, PE timestamps, virtual addresses, and file offsets in this document were verified directly against the binaries and disc images in `resources/`.

## 1. Workspace Asset Inventory

### 1.1 Space Hulk: Vengeance of the Blood Angels (1996 PC)

| Source Path | Artifact / Role | Size (bytes) | Format & PE Timestamp | SHA-256 (prefix) |
| :--- | :--- | ---: | :--- | :--- |
| `resources/games/Space_Hulk_2_ISO/Space Hulk - Vengeance of the blood angels.img` | Retail PC CD-ROM (`VolID='HULK'`, CloneCD 2352-byte Mode 1, 35 dirs, 580 files) | 668,443,104 | ISO9660 + `.ccd/.cue/.sub` | – |
| `CD:/HULK.EXE` | CD Autorun launcher dialog (MSVC Debug CRT, spawns `PlayHulk.exe`, `Config.exe`, `DXSetup.exe`; **not** MS-DOS) | 543,744 | PE32 x86, `1996-05-10 18:58:47 UTC` | `d9161760e4b6d659` |
| `CD:/HULKDATA/BIN/HULKW95.EXE` | Main Win95 game engine (`ProductName: Key Game HulkW95`, `1, 0, 0, 1`) | 591,360 | PE32 x86, `1996-05-13 09:41:49 UTC` | `0452557a32831006` |
| `CD:/HULKDATA/BIN/HULKSET.EXE` | Win32 PropertySheet settings & key-remap utility | 99,840 | PE32 x86, `1996-05-10 08:43:18 UTC` | `188f06e5b4d05d59` |
| `CD:/HULKDATA/BIN/PLAYHULK.EXE` | DirectX setup + registry check wrapper spawning `HulkW95.exe` (`C:\HULK_W95\HulkX.pdb`) | 79,360 | PE32 x86, `1996-05-10 08:44:16 UTC` | `dd2f36e2c2428565` |
| `CD:/HULKDATA/BIN/CONFIG.EXE` | DirectX setup + registry check wrapper spawning `HulkSet.exe` | 77,312 | PE32 x86, `1996-05-10 08:57:49 UTC` | `157ab99b63071914` |
| `CD:/DSETUP.DLL`, `DSETUP16.DLL` | DirectX 1/2 Setup redistributable DLLs (duplicated in `HULKDATA/REDIST/`) | 15,872 / 33,376 | PE32 / Win16 NE | `52bcee446f1d0951` / `981d389482128050` |
| `CD:/HULKDATA/REDIST/DIRECTX/DDRAW.DLL` | Microsoft DirectDraw `4.02.0095` (DirectX 1, 1995-09-27) | 113,664 | PE32 x86 | `2e31954be484b114` |
| `CD:/HULKDATA/REDIST/DIRECTX/DPLAY.DLL` | Microsoft DirectPlay `4.02.0095` (DirectX 1, 1995-09-24) | 30,208 | PE32 x86 | `a9fccf8a67e6e004` |
| `CD:/HULKDATA/REDIST/DIRECTX/DPSERIAL.DLL`, `DPWSOCK.DLL`, `DSOUND.DLL` | DirectPlay Serial/Winsock providers & DirectSound `4.02.0095` | 54,272 / 28,160 / 69,632 | PE32 x86 | `665c04198fcc4b12` / `add0c7ed39244b73` / `82f0a4f351d09d64` |
| `resources/games/Videogame_hgfffddddd/` | Portable Internet Archive bundle (`Space_Hulk_Vengeance_of_the_Blood_Angels.tar.001/.002` containing 538 MB `.7z`, plus `Fix_Space_Hulk_Modern_Win.7z`) | 538,722,304 + 412,691 | Split `.tar` + `.7z`/`.iso` | – |

> [!NOTE]
> **1996 MS-DOS binary status:** No 1996 MS-DOS `HULK.EXE` is present on the retail PC CD-ROM (`Space_Hulk_2_ISO`). The root `HULK.EXE` (543,744 bytes) is a 32-bit Windows PE autorun menu compiled with MSVC 4.x Debug CRT. The `HULK.EXE` DOS binary in `resources/games/spacehul/` is **Space Hulk (1993)** (16-bit DOS MZ, 95,407 bytes).

#### `HULKDATA` Directory Tree (1996 Retail CD)

- `HULKDATA/ART/` – 36 files: UI/weapon `.CEL` and `.LBM` graphics (`BANNER.LBM`, `CRED0PC..8PC.LBM`, `SB.CEL`, `AC.CEL`, etc.).
- `HULKDATA/BIN/` – 4 PE32 executables (`CONFIG.EXE`, `HULKSET.EXE`, `HULKW95.EXE`, `PLAYHULK.EXE`).
- `HULKDATA/CA/` – `CLOSEA.CCB` (1,318,968 bytes, close-assault animation bank).
- `HULKDATA/CCB/` – 117 `.CCB` and `.CEL` sprite/wall/enemy/tileset banks (`STEALERS.CCB`, `HYBRID.CCB`, `MAGUS.CCB`, `PATRIACH.CCB`, `TRAITORS.CCB`, `TERM.CCB`, `CARGOW.CCB`, `CHAPELW.CCB`, `ICEW.CCB`, `ROCKW.CCB`, `SCIFIW.CCB`, `SPSHIPW.CCB`, etc.).
- `HULKDATA/MISSIONS/` – **69 `.MIS` files** (every file exactly **74,796 bytes**), `MISSIONS.HUF` (130,764 bytes, 49 `'HUFF'` chunks), and `WS_FTP.LOG` (showing 1996-05-10 FTP pulls from `/BigRemote/3DO/3DO_OS/2p5/remote/SpaceHulk/PCMissions`).
- `HULKDATA/PAL/` – 63 palette & lighting-lookup files (`.BLC` 65 KB, `.LUC` 65 KB, `.BRT` 8 KB, `.SCN` 3.5 KB, `.WHT` 8 KB, `*PAL.LBM`) across 12 themes (`CARGO`, `CHAP`, `CHASP`, `CRED`, `CTHDR`, `FRONT`, `ICE`, `PIPE`, `RCHPP`, `ROCK`, `ROCKC`, `SCIFI`).
- `HULKDATA/SOUND/` – `EFFECTS/FRONTFX.FRM`, `HULKFX.FRM` (851 KB), `ENGLISH/CAMPAIGN/CAMPAIGN.FF` (21.9 MB), `VOICEA..VOICEE/*.FF` (143 MB total), `MUSIC/MUSIC.FF` (181.7 MB).
- `HULKDATA/TGV/` and `HULKDATA/ORIGTGV/` – 15 EA TGV full-motion video cutscenes + `.LBM` stills.
- `HULKDATA/REDIST/DIRECTX/` – DirectX 1.0/2.0 runtime + Win95 display/audio driver redistributables.

### 1.2 Space Hulk (1993 / 1994 / 1995–1996 CD-ROM Classics)

| Source Path | Variant & Executables | Key Hashes |
| :--- | :--- | :--- |
| `resources/games/spacehul/` | 1993 DOS 16-bit floppy installation (147 files): `HULK.EXE` (95,407 B, DOS MZ 16-bit), `SETUP.EXE` (24,756 B, DOS MZ 16-bit), `ANM_DIR/`, `CHP_DIR/`, `DAT_DIR/`, `DRV_DIR/`, `LBM_DIR/`, `MID_DIR/`, `MIS_DIR/`, `PCM_DIR/` | `HULK.EXE`: `ab8d85e3ab0b1d00`<br>`SETUP.EXE`: `2e7df3cb3e419735` |
| `resources/games/Space-Hulk_DOS_EN_RIP-Version/` | 1993 DOS floppy packed `.huf` distribution (24 `.huf` files + `install.exe` 11,736 B) | `install.exe`: `6b7d70aac8b7864c` |
| `resources/games/HulkFull/` | Extracted 1994/1995 DOS/4GW Enhanced CD-ROM (1,003 files): `HULK/HRD_DIR/MAIN.EXE` (189,399 B, DOS/4GW LE), `DOS4GW.EXE` (244,716 B), `INSTALL.EXE` (7,659 B), 17 Miles Sound System `A32*.DLL` (LX), `MIS_DIR/` (59 mission files: `.ATM/.BTM/.CMP/.HLK/.NEW/.OSM/.TSM`), `HULKMAN.PDF`, `HULKMISS.PDF` | `MAIN.EXE`: `cf32fc63c463de5d`<br>`DOS4GW.EXE`: `bcba1fc7ea48469f`<br>`INSTALL.EXE`: `32c6029b7c605054` |
| `resources/games/Space_Hulk_1993/` | DOSBox package (`SpcHulk/HULKCD/MAIN.EXE`, `DOS4GW.EXE`, `AIL3.DIG`, `SQUADINF.DAT`, `cd/Space Hulk.bin`) | Identical `MAIN.EXE` & `DOS4GW.EXE` to `HulkFull`; CD `.bin` matches `Space_Hulk_ISO` |
| `resources/games/Space Hulk (1995)(Electronic Arts).iso` & `Space Hulk (1996)(Electronic Arts)(M3)[budget CD-ROM Classics].iso` | Bit-for-bit identical 45,199,360 B ISO9660 (`VolID='SPACE'`, M3 EN/DE/FR PDF manuals + same `MAIN.EXE` / `HULK/`) | Both ISOs: `9ee7ef7b35393c1c` |
| `resources/games/Space Hulk 1 (M3) (1994) (DOS) (CD-Rom) (Build 23).ISO` | 28,815,360 B ISO (`VolID='BUILD_23'`, 996 files, no Acrobat/PDF bundle; **identical** `MAIN.EXE`, `DOS4GW.EXE`, and `A32*.DLL` to `HulkFull`) | `MAIN.EXE`: `cf32fc63c463de5d` |
| `resources/games/Space_Hulk_ISO/Space Hulk.bin` & `Space Hulk 1 (De) (1994) (CD-Classics)...img` | Bit-for-bit identical 51,908,640 B raw CD-ROM image (matches `Space_Hulk_1993/SpcHulk/cd/Space Hulk.bin`) | All three: `9238c5a9372e5467` |
| Other 1993 platforms | `Space Hulk (1993) (1440k) [Flux] [!]`, `Space-Hulk_Amiga_EN/` (8 `.zip` ADF disks), `Space Hulk (Starcraft) (1995-03-03) [PC98]` (`d88/hfe/mfi/scp`), `Shadows of Hell Space Hulk/` (Doom `.wad`) | – |

### 1.3 Console Versions of *Vengeance of the Blood Angels* (Cross-Reference Assets)

| Source Path | Platform & Notable Assets |
| :--- | :--- |
| `resources/games/Space Hulk sega - Vengeance of the Blood Angels (USA)/` | **Sega Saturn (USA)** (`VolID='SPACE_HULK'`, 197 files): `HULK.EXE` (725,444 B, LBA 60), `FRONT.EXE` (501,052 B), `AACONT.EXE` (62,084 B), and `MISSIONS/*.MIS` (64 files; 74,900 B each except `DEMO.MIS` at 74,796 B). **Verified:** Even this USA Saturn `HULK.EXE` contains debug symbol metadata at `0x74E20` (`TransParm`, `MTH_crvh`, ...) and embedded Hitachi SH GCC assembly/source strings starting at `0x78010` (`.file "Charactr.c"`, `Hitachi SH cc1 (cygnus-2.6-95q1-SOA-950616)`). |
| `resources/games/Space Hulk PSOne/` & `Space Hulk psx - Vengeance of the Blood Angels (USA)/` | **PlayStation 1** (`Track 1.bin` Mode 2/XA): `FRONT.EXE` (485,376 B), `HULK.EXE` (1,263,616 B), `MUSIC/`, `VOICEA..E/`. |
| `resources/games/Blood Angels (Japan)/`, `Space Hulk - Vengeance of the Blood Angels (USA) (Beta) (1995-08-01)/`, `3DO Interactive Sampler CD 4/` | **3DO (OperaFS)** – original Krisalis/EA target platform from which the PC port's `.CCB` / `HUFF` / 16.16 fixed-point formats descend. |

### 1.4 Manuals, Documentation & Community Tools

- `resources/docs/`: `Space Hulk 1st Edition Unofficial Bible.pdf` (8.7 MB), `Space Hulk - Amiga Reference Card (Mu3).pdf`, `Space Hulk 2 - Handbuch.pdf` (DE), `Space Hulk 2 - Referenzkarte.pdf` (DE), `Vengeance of the Blood Angel Patch for Windows.txt` (Kolya's 2014-01-04 release notes).
- `resources/manuals/`: `SHVOTBA-Manual.pdf`, `Space-Hulk-Vengeance-of-the-Blood-Angels_Manual_Win_EN.pdf`, `Space_Hulk_Vengeance_Of_The_Blood_Angels_1996_U.pdf`, `Space_Hulk_Vengeance_of_the_Blood_Angels_1995_Electronic_Arts_US.pdf`, `Space-Hulk_Manual_DOS_EN.pdf`, `Space_Hulk.pdf`, `Space_Hulk_Manual.pdf`, `18082024_001.pdf`.
- `resources/tools/`:
  - `SHVOTBA-win7-patch/` and `Space_Hulk_VotBA_Patch/` – **bit-for-bit identical** 4-file copies of Kolya's patch (`HULKW95.EXE`, `HULKSET.EXE`, `DPLAY.DLL`, `ddraw.dll`).
  - `ddwrapper/` – stock aqrit `ddwrapper` (`ddraw.dll` 27,136 B, `2013-10-23`, `aqrit.cfg`, `ddwrapper_readme.html`, `src.7z` full C++ source).
  - `ipxwrapper-0.8.1/` – Daniel Collins IPX-over-UDP wrapper (`ipxwrapper.dll`, `dpwsockx.dll`, `wsock32.dll`, `mswsock.dll`, `dplay-setup.exe`, `ipxconfig.exe`).
  - `HLK2TR/` – 1993 DOS trainer (`HULKTRN.COM`) and 16-bit DOS I/O hook patcher (`HLK-PAT.COM`, 980 B) for 1993 `HULK.EXE`.
  - `Space Hulk_ Vengeance of the Blood Angels.html` – saved PCGamingWiki compatibility page.

---

## 2. Binary Diff: Unpatched Retail CD vs. Kolya's `SHVOTBA-win7-patch`

### 2.1 Executable Diff Results (`HULKW95.EXE` & `HULKSET.EXE`)

| Comparison | File A (Retail CD) | File B (Patch) | Differing Bytes |
| :--- | :--- | :--- | ---: |
| `HULKW95.EXE` (CD vs. `SHVOTBA-win7-patch`) | `591,360 B`, `0452557a32831006...` | `591,360 B`, `0452557a32831006...` | **0 (bit-for-bit identical)** |
| `HULKSET.EXE` (CD vs. `SHVOTBA-win7-patch`) | `99,840 B`, `188f06e5b4d05d59...` | `99,840 B`, `188f06e5b4d05d59...` | **0 (bit-for-bit identical)** |
| `HULKW95.EXE` (CD vs. `Space_Hulk_VotBA_Patch`) | `591,360 B`, `0452557a32831006...` | `591,360 B`, `0452557a32831006...` | **0 (bit-for-bit identical)** |
| `HULKW95.EXE` (CD vs. `Fix_Space_Hulk_Modern_Win.iso`) | `591,360 B`, `0452557a32831006...` | `591,360 B`, `0452557a32831006...` | **0 (bit-for-bit identical)** |

**Key Ground-Truth Finding:** Contrary to the PCGamingWiki description (*"Patched executables that fixes compatibility issues..."*), **neither `HULKW95.EXE` nor `HULKSET.EXE` has a single patched byte** in Kolya's patch (nor in the 2023 `Fix_Space_Hulk_Modern_Win.iso` bundle). Kolya's own release notes (`Vengeance of the Blood Angel Patch for Windows.txt`) confirm this directly:
> *"The files DPLAY.DLL, HULKSET.EXE, HULKW95.EXE can all be found in your own HULKDATA folder. They're included here to keep this guide short and convenient."*

### 2.2 Why Kolya's Patch Works Without Modifying `HULKW95.EXE`

Every compatibility fix in `SHVOTBA-win7-patch` and `Fix_Space_Hulk_Modern_Win` comes from **directory layout flattening + DLL side-loading**, resolving four distinct failure modes on Windows Vista/7/10/11:

1. **Eliminating `HULK.EXE` / `PLAYHULK.EXE` / `CONFIG.EXE` (Portability & Legacy Setup Bypass):**
   - `HULKW95.EXE` has **no CD-ROM copy-protection check** and loads all game assets via relative paths from the current working directory (`HulkData\Missions\`, `HulkData\ccb\`, `HulkData\pal\`, `HulkData\Sound\English\`, `HulkData\Tgv\`, `HulkData\Art\`).
   - Only the launcher wrappers (`PLAYHULK.EXE` and `CONFIG.EXE`) invoke `DSETUP.dll!DirectXSetup` and fail on missing `HKLM/HKCU\Software\Electronic Arts\Key Game\Space Hulk - VOTBA` installation keys. Moving `HULKW95.EXE` and `HULKSET.EXE` one level up alongside `HULKDATA\` bypasses those wrappers completely.
   - Note: `HULKW95.EXE` still reads/writes user configuration under `Software\Electronic Arts\Key Game\Space Hulk - VOTBA\1.4` (`ADVAPI32.dll`), which our Goal 1 port will migrate to a local INI/JSON config file.

2. **Side-Loading `DPLAY.DLL` (`57,344 B`, `4.03.00.1096`, `1999-05-25 UTC`, SHA-256 `8194ca60e6eda8f5`):**
   - Retail CD shipped DirectX 1 `DPLAY.DLL` (`30,208 B`, `4.02.0095`, `1995-09-24 UTC`).
   - Windows Vista/7+ removed legacy `dplay.dll` (DirectPlay 1.0–3.0) from `System32` (retaining only `dplayx.dll` as an optional Legacy Component). Both `HULKW95.EXE` and `HULKSET.EXE` statically import `DPLAY.dll` **by ordinal (`Ordinal#1 = DirectPlayCreate`, `Ordinal#2 = DirectPlayEnumerate`)**, causing an immediate OS loader crash (`STATUS_DLL_NOT_FOUND`) on startup if `DPLAY.DLL` is absent from the executable directory.
   - Kolya bundled the later DirectX 3 `4.03.00.1096` `DPLAY.DLL` (with expanded registry/environment string handling via `ExpandEnvironmentStringsA` and `LoadStringA`) next to `HULKW95.EXE` and `HULKSET.EXE`.

3. **Side-Loading `ddraw.dll` in `SHVOTBA-win7-patch` (`23,552 B`, `2012-06-11 UTC`, SHA-256 `fc4ac6053cb8eaa0`):**
   - Compiled from an earlier revision of aqrit's `ddwrapper` (`D:\hacks\ddraw\ddraw_wrapper\Release\ddraw.pdb`) before `FakeVsyncInterval` and `ShowFPS` were added in the `2013-10-23` stock `tools/ddwrapper/ddraw.dll` (`27,136 B`).
   - Disassembly of `CONFIG::Init` (`VA 0x10001850`, raw `0x0C50`) verifies all 10 config flags (`0x100062B0..0x100062D4`: `SingleProcAffinity`, `BltMirror`, `BltNoTearing`, `ColorFix`, `DisableHighDpiScaling`, `ForceBltNoTearing`, `ForceDirectDrawEmulation`, `FakeVsync`, `NoVideoMemory`, `Wine_Diablo`) default to `0` and read overrides from `aqrit.cfg`.
   - When `ColorFix=1` is configured (`0x10003742`, raw `0x2B42`), it sets the undocumented internal DirectDraw flag `((DDRAWI_DIRECTDRAW_INT*)lpDD)->lpLcl->dwAppHackFlags |= 0x800` (`or ecx, 0x800` at `VA 0x10003756` / raw `0x2B56` and `VA 0x10001BBA` / raw `0x0FBA`) to work around Windows Vista/7 Explorer 8-bit palette corruption ("rainbow colors").

4. **Windows 10/11 Upgrade in `Fix_Space_Hulk_Modern_Win.iso` (`ddraw.dll`, `578,560 B`, `2022-09-27 UTC`, SHA-256 `87f5d5d82bf4dea2`):**
   - Replaces aqrit's `ddwrapper` (whose internal `DDRAWI_DIRECTDRAW_LCL` struct offsets broke on Windows 8/10/11) with **narzoul's `DDrawCompat v0.3.2`**, keeping the identical unpatched `HULKW95.EXE`, `HULKSET.EXE`, and `DPLAY.DLL`.
