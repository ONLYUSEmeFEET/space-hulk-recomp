# 05 – Sega Saturn `HULK.EXE` Debug Symbols, Engine Structs & Embedded C Source

Auto-generated from `SATURN_HULK.EXE` (`725,444 B` / `0xB11C4`, extracted from *Space Hulk: Vengeance of the Blood Angels* USA Sega Saturn Track 1) via [`tools/dump_saturn_symbols.py`](../../tools/dump_saturn_symbols.py).

The unstripped tail of `SATURN_HULK.EXE` preserves **complete SN Systems binary COFF (`'R'`/`'T'`) struct and enum definitions** (`0x74000..0x78000` and `0xA8000..0xB11C4`) plus **106 KB of original C source code** (`0x8C000..0xA8016`, covering the entire 3D corridor renderer, lighting, flames, and scanner). These structs directly corroborate `HULKW95.EXE` globals and `.MIS` layouts.

## 1. File Map of Embedded Debug & Source Regions

- **Binary size:** `725,444` bytes (`0xB11C4`)
- **SN Systems binary COFF records (`0x74000..0x78000`):** `0` records
- **SN Systems binary COFF records (`0xA8000..0xB11C4`):** `1,377` records
- **Recovered Space Hulk engine structs/unions:** `55` (plus `47` Saturn SDK structs)
- **Recovered Space Hulk engine enums:** `3` (plus `20` SDK enums)
- **Embedded C function signatures (`0x8C000..0xA8016`):** `44`
- **Referenced `.c`/`.h` source files:** `68`

| Raw Offset Range | Size (B) | Classification | Preview |
|---|---:|---|---|
| `0x74000..0x78000` | 16,384 | `sn_binary_coff_rt` | `0 SN Systems R/T debug records` |
| `0x78000..0x8A000` | 73,728 | `gcc_asm_with_coff_defs` | `.file	"Charactr.c"` |
| `0x8C000..0x90000` | 16,384 | `c_source_fragment` | `;Buffer` |
| `0x92000..0xA8016` | 90,134 | `c_source_fragment` | `/* Copyright (C) Electronic Arts Canada Inc. 1992-1995.  All rights rese` |
| `0xA8000..0xB11C4` | 37,316 | `sn_binary_coff_rt` | `1377 SN Systems R/T debug records (Space Hulk engine structs!)` |

## 2. Space Hulk Engine Structs & Unions (Exact Compiler-Emitted Offsets)

### `struct AllocRem` – Size: 12 B (`0xC`) *(raw `0xAD1A2`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `AllocPtr` | `uint8_t *` | `` |
| 4 | `0x4` | `AllocSize` | `uint32_t` | `` |
| 8 | `0x8` | `AllocNext` | `void *` | `` |

### `struct Area` – Size: 4 B (`0x4`) *(raw `0xAF050`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `XPos` | `uint8_t` | `` |
| 1 | `0x1` | `YPos` | `uint8_t` | `` |
| 2 | `0x2` | `XSize` | `uint8_t` | `` |
| 3 | `0x3` | `YSize` | `uint8_t` | `` |

### `struct BestMission` – Size: 36 B (`0x24`) *(raw `0xB0AB5`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Time` | `uint32_t` | `` |
| 4 | `0x4` | `StealerDeaths` | `uint32_t` | `` |
| 8 | `0x8` | `HybridDeaths` | `uint32_t` | `` |
| 12 | `0xC` | `ChaosDeaths` | `uint32_t` | `` |
| 16 | `0x10` | `MagusDeaths` | `uint32_t` | `` |
| 20 | `0x14` | `PatriarchDeaths` | `uint32_t` | `` |
| 24 | `0x18` | `TerminatorDeaths` | `uint32_t` | `` |
| 28 | `0x1C` | `Objects` | `int32_t` | `` |
| 32 | `0x20` | `Rating` | `uint32_t` | `` |

### `struct Bitmap` – Size: 64 B (`0x40`) *(raw `0xAE4A3`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `bm_Buffer` | `uint8_t *` | `` |
| 4 | `0x4` | `bm_Width` | `int32_t` | `` |
| 8 | `0x8` | `bm_Height` | `int32_t` | `` |
| 12 | `0xC` | `bm_VerticalOffset` | `int32_t` | `` |
| 16 | `0x10` | `bm_Flags` | `int32_t` | `` |
| 20 | `0x14` | `bm_ClipWidth` | `int32_t` | `` |
| 24 | `0x18` | `bm_ClipHeight` | `int32_t` | `` |
| 28 | `0x1C` | `bm_ClipX` | `int32_t` | `` |
| 32 | `0x20` | `bm_ClipY` | `int32_t` | `` |
| 36 | `0x24` | `bm_WatchDogCtr` | `int32_t` | `` |
| 40 | `0x28` | `bm_SysMalloc` | `int32_t` | `` |
| 44 | `0x2C` | `bm_CEControl` | `int32_t` | `` |
| 48 | `0x30` | `bm_REGCTL0` | `int32_t` | `` |
| 52 | `0x34` | `bm_REGCTL1` | `int32_t` | `` |
| 56 | `0x38` | `bm_REGCTL2` | `int32_t` | `` |
| 60 | `0x3C` | `bm_REGCTL3` | `int32_t` | `` |

### `struct CCB` – Size: 68 B (`0x44`) *(raw `0xADCFD`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `ccb_Flags` | `uint32_t` | `` |
| 4 | `0x4` | `ccb_NextPtr` | `struct CCB *` | `` |
| 8 | `0x8` | `ccb_SourcePtr` | `uint32_t *[]` | `[0]` |
| 12 | `0xC` | `ccb_PLUTPtr` | `void *` | `` |
| 16 | `0x10` | `ccb_XPos` | `int32_t` | `` |
| 20 | `0x14` | `ccb_YPos` | `int32_t` | `` |
| 24 | `0x18` | `ccb_HDX` | `int32_t` | `` |
| 28 | `0x1C` | `ccb_HDY` | `int32_t` | `` |
| 32 | `0x20` | `ccb_VDX` | `int32_t` | `` |
| 36 | `0x24` | `ccb_VDY` | `int32_t` | `` |
| 40 | `0x28` | `ccb_HDDX` | `int32_t` | `` |
| 44 | `0x2C` | `ccb_HDDY` | `int32_t` | `` |
| 48 | `0x30` | `ccb_PIXC` | `uint32_t` | `` |
| 52 | `0x34` | `ccb_PRE0` | `uint32_t` | `` |
| 56 | `0x38` | `ccb_PRE1` | `uint32_t` | `` |
| 60 | `0x3C` | `ccb_Width` | `int32_t` | `` |
| 64 | `0x40` | `ccb_Height` | `int32_t` | `` |

### `struct CharTbl` – Size: 8 B (`0x8`) *(raw `0xAC3BE`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `addr` | `uint16_t` | `` |
| 2 | `0x2` | `xySize` | `uint16_t` | `` |
| 4 | `0x4` | `mode` | `uint16_t` | `` |
| 6 | `0x6` | `size` | `uint16_t` | `` |

### `struct CloseAnim` – Size: 12 B (`0xC`) *(raw `0xAF3FB`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `X` | `int32_t` | `` |
| 4 | `0x4` | `Y` | `int32_t` | `` |
| 8 | `0x8` | `Flags` | `uint32_t` | `` |

### `struct Common` – Size: 28 B (`0x1C`) *(raw `0xAEEE2`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Flags` | `uint32_t` | `` |
| 4 | `0x4` | `X` | `int32_t` | `` |
| 8 | `0x8` | `Y` | `int32_t` | `` |
| 12 | `0xC` | `HulkPtr` | `uint32_t *` | `` |
| 16 | `0x10` | `DestHulkPtr` | `uint32_t *[]` | `[3]` |

### `struct ControlPadEventData` – Size: 4 B (`0x4`) *(raw `0xAE372`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `cped_ButtonBits` | `uint32_t` | `` |

### `struct DataTransfer` – Size: 512 B (`0x200`) *(raw `0xB08E0`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Save` | `struct NVRAMData` | `` |
| 316 | `0x13C` | `Objectives` | `struct ShortObjective[]` | `[12]` |
| 412 | `0x19C` | `StealerDeaths` | `uint32_t` | `` |
| 416 | `0x1A0` | `HybridDeaths` | `uint32_t` | `` |
| 420 | `0x1A4` | `ChaosDeaths` | `uint32_t` | `` |
| 424 | `0x1A8` | `MagusDeaths` | `uint32_t` | `` |
| 428 | `0x1AC` | `PatriarchDeaths` | `uint32_t` | `` |
| 432 | `0x1B0` | `TerminatorDeaths` | `uint32_t` | `` |
| 436 | `0x1B4` | `GameEndType` | `uint32_t` | `` |
| 440 | `0x1B8` | `GameEndTime` | `uint32_t` | `` |
| 444 | `0x1BC` | `Command` | `char[]` | `[64]` |
| 508 | `0x1FC` | `CheatFlags` | `uint32_t` | `` |

### `struct DosTime` – Size: 4 B (`0x4`) *(raw `0xAD223`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Hour` | `uint8_t` | `` |
| 1 | `0x1` | `Minute` | `uint8_t` | `` |
| 2 | `0x2` | `Second` | `uint8_t` | `` |
| 3 | `0x3` | `HSecond` | `uint8_t` | `` |

### `struct Element` – Size: 10 B (`0xA`) *(raw `0xACDA3`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `ToSprite` | `uint16_t` | `` |
| 2 | `0x2` | `X` | `int16_t` | `` |
| 4 | `0x4` | `Y` | `int16_t` | `` |
| 6 | `0x6` | `Flags` | `uint16_t` | `` |
| 8 | `0x8` | `Next` | `uint16_t` | `` |

### `struct EntryPoint` – Size: 28 B (`0x1C`) *(raw `0xAFF58`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `HulkStd` | `struct HulkStd` | `` |
| 16 | `0x10` | `obj_weight` | `int32_t` | `` |
| 20 | `0x14` | `term_weight` | `int32_t` | `` |
| 24 | `0x18` | `overall_weight` | `int32_t` | `` |

### `struct FontDescriptor` – Size: 72 B (`0x48`) *(raw `0xADEF3`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `fd_fontFlags` | `uint32_t` | `` |
| 4 | `0x4` | `fd_charHeight` | `uint32_t` | `` |
| 8 | `0x8` | `fd_charWidth` | `uint32_t` | `` |
| 12 | `0xC` | `fd_bitsPerPixel` | `uint32_t` | `` |
| 16 | `0x10` | `fd_firstChar` | `uint32_t` | `` |
| 20 | `0x14` | `fd_lastChar` | `uint32_t` | `` |
| 24 | `0x18` | `fd_charExtra` | `uint32_t` | `` |
| 28 | `0x1C` | `fd_ascent` | `uint32_t` | `` |
| 32 | `0x20` | `fd_descent` | `uint32_t` | `` |
| 36 | `0x24` | `fd_leading` | `uint32_t` | `` |
| 40 | `0x28` | `fd_reserved` | `uint32_t[]` | `[4]` |
| 56 | `0x38` | `fd_userData` | `void *` | `` |
| 60 | `0x3C` | `fd_fontHeader` | `void *` | `` |
| 64 | `0x40` | `fd_charInfo` | `void *` | `` |
| 68 | `0x44` | `fd_charData` | `void *` | `` |

### `struct Frame` – Size: 8 B (`0x8`) *(raw `0xACE3B`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `FirstElement` | `uint16_t` | `` |
| 2 | `0x2` | `SWidth` | `uint8_t` | `` |
| 3 | `0x3` | `SHeight` | `uint8_t` | `` |
| 4 | `0x4` | `FX` | `uint8_t` | `` |
| 5 | `0x5` | `Flags` | `uint8_t` | `` |
| 6 | `0x6` | `Next` | `uint16_t` | `` |

### `struct GrafCon` – Size: 12 B (`0xC`) *(raw `0xAE417`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `rgb0` | `uint16_t` | `` |
| 4 | `0x4` | `x` | `uint32_t` | `` |
| 8 | `0x8` | `y` | `uint32_t` | `` |

### `struct HL` – Size: 2 B (`0x2`) *(raw `0xAC9A5`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `HByte` | `uint8_t` | `` |
| 1 | `0x1` | `LByte` | `uint8_t` | `` |

### `struct HulkArea` – Size: 16 B (`0x10`) *(raw `0xAEFA4`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `XPos` | `int32_t` | `` |
| 4 | `0x4` | `YPos` | `int32_t` | `` |
| 8 | `0x8` | `XSize` | `int32_t` | `` |
| 12 | `0xC` | `YSize` | `int32_t` | `` |

### `struct HulkDoor` – Size: 36 B (`0x24`) *(raw `0xAFEAF`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Cmn` | `struct Common` | `` |
| 28 | `0x1C` | `Requestor` | `uint32_t` | `` |
| 32 | `0x20` | `DeathCount` | `int32_t` | `` |

### `struct HulkNode` – Size: 44 B (`0x2C`) *(raw `0xB0D31`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `HulkPtr` | `uint32_t *` | `` |
| 4 | `0x4` | `Danger` | `int32_t` | `` |
| 8 | `0x8` | `LocalDanger` | `int32_t` | `` |
| 12 | `0xC` | `LocalDistOnly` | `int32_t` | `` |
| 16 | `0x10` | `NumPaths` | `uint8_t[]` | `[4]` |
| 20 | `0x14` | `TotalPaths` | `uint8_t` | `` |
| 21 | `0x15` | `ExtraPaths` | `uint8_t` | `` |
| 22 | `0x16` | `X` | `uint8_t` | `` |
| 23 | `0x17` | `Y` | `uint8_t` | `` |
| 24 | `0x18` | `Flags` | `uint8_t` | `` |
| 25 | `0x19` | `EntryDir` | `uint8_t` | `` |
| 28 | `0x1C` | `FastPathFlags` | `uint32_t` | `` |
| 32 | `0x20` | `From` | `struct HulkNode *` | `` |
| 36 | `0x24` | `PathPtr` | `struct *` | `` |
| 40 | `0x28` | `PathToFollow` | `struct *` | `` |

### `struct HulkPath` – Size: 28 B (`0x1C`) *(raw `0xB0F01`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `NodePtr` | `struct HulkNode *` | `` |
| 4 | `0x4` | `Distance` | `int32_t` | `` |
| 8 | `0x8` | `DistOnly` | `int32_t` | `` |
| 12 | `0xC` | `Danger` | `int32_t` | `` |
| 16 | `0x10` | `EntryDir` | `int32_t` | `` |
| 20 | `0x14` | `XDist` | `int32_t` | `` |
| 24 | `0x18` | `YDist` | `int32_t` | `` |

### `struct HulkStd` – Size: 16 B (`0x10`) *(raw `0xAEE3E`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Flags` | `uint32_t` | `` |
| 4 | `0x4` | `X` | `int32_t` | `` |
| 8 | `0x8` | `Y` | `int32_t` | `` |
| 12 | `0xC` | `HulkPtr` | `uint32_t *` | `` |

### `struct IOBuf` – Size: 8 B (`0x8`) *(raw `0xAE893`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `iob_Buffer` | `void *` | `` |
| 4 | `0x4` | `iob_Len` | `int32_t` | `` |

### `struct IOInfo` – Size: 32 B (`0x20`) *(raw `0xAE912`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `ioi_Command` | `uint8_t` | `` |
| 1 | `0x1` | `ioi_Flags` | `uint8_t` | `` |
| 2 | `0x2` | `ioi_Unit` | `uint8_t` | `` |
| 3 | `0x3` | `ioi_Flags2` | `uint8_t` | `` |
| 4 | `0x4` | `ioi_CmdOptions` | `uint32_t` | `` |
| 8 | `0x8` | `ioi_User` | `uint32_t` | `` |
| 12 | `0xC` | `ioi_Offset` | `int32_t` | `` |
| 16 | `0x10` | `ioi_Send` | `struct IOBuf` | `` |
| 24 | `0x18` | `ioi_Recv` | `struct IOBuf` | `` |

### `struct LoadFiles` – Size: 44 B (`0x2C`) *(raw `0xAC9FA`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `FName` | `uint8_t[]` | `[28]` |
| 28 | `0x1C` | `Start` | `uint32_t *` | `` |
| 32 | `0x20` | `SEnd` | `uint32_t *` | `` |
| 36 | `0x24` | `SLength` | `uint32_t` | `` |
| 40 | `0x28` | `Flags` | `uint16_t` | `` |
| 42 | `0x2A` | `Spare` | `uint16_t` | `` |

### `struct mmv3m33d` – Size: 20 B (`0x14`) *(raw `0xAECBB`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `dest` | `int32_t *[]` | `[3]` |
| 4 | `0x4` | `src` | `int32_t *[]` | `[3]` |
| 8 | `0x8` | `mat` | `int32_t *[][]` | `[3][3]` |
| 12 | `0xC` | `n` | `int32_t` | `` |
| 16 | `0x10` | `count` | `uint32_t` | `` |

### `struct MouseBuffer` – Size: 16 B (`0x10`) *(raw `0xAD37F`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `MouseX` | `int16_t` | `` |
| 2 | `0x2` | `MouseY` | `int16_t` | `` |
| 4 | `0x4` | `MouseWidth` | `int16_t` | `` |
| 6 | `0x6` | `MouseHeight` | `int16_t` | `` |
| 8 | `0x8` | `Buffer` | `uint8_t *` | `` |
| 12 | `0xC` | `MemOffset` | `uint32_t` | `` |

### `struct MouseData` – Size: 16 B (`0x10`) *(raw `0xAD2AF`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `MouseX` | `int16_t` | `` |
| 2 | `0x2` | `MouseY` | `int16_t` | `` |
| 4 | `0x4` | `MouseWidth` | `int16_t` | `` |
| 6 | `0x6` | `MouseHeight` | `int16_t` | `` |
| 8 | `0x8` | `Buffer` | `uint8_t *` | `` |
| 12 | `0xC` | `MouseBufferWidth` | `int16_t` | `` |

### `union MultiPtr` – Size: 4 B (`0x4`) *(raw `0xAD0AD`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `AsByte` | `uint8_t *` | `` |
| 0 | `0x0` | `AsWord` | `uint16_t *` | `` |
| 0 | `0x0` | `AsLong` | `uint32_t *` | `` |

### `struct Music` – Size: 36 B (`0x24`) *(raw `0xACAE1`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Name` | `uint8_t[]` | `[14]` |
| 16 | `0x10` | `Segs` | `uint32_t` | `` |
| 20 | `0x14` | `Data` | `uint32_t` | `` |
| 24 | `0x18` | `DOffset` | `uint32_t` | `` |
| 28 | `0x1C` | `DLength` | `uint32_t` | `` |
| 32 | `0x20` | `Pri` | `uint8_t` | `` |
| 33 | `0x21` | `Flags` | `uint8_t` | `` |

### `struct NVRAMData` – Size: 316 B (`0x13C`) *(raw `0xB0720`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Terminators` | `struct ShortTerm[]` | `[10]` |
| 280 | `0x118` | `DeadNames` | `uint32_t` | `` |
| 284 | `0x11C` | `MissionNum` | `uint8_t` | `` |
| 285 | `0x11D` | `PlayerNum` | `uint8_t` | `` |
| 286 | `0x11E` | `PlayerName` | `uint8_t` | `` |
| 287 | `0x11F` | `Sergeant` | `uint8_t` | `` |
| 288 | `0x120` | `CheatFlags` | `uint32_t` | `` |
| 292 | `0x124` | `XVolume_SFX` | `uint32_t` | `` |
| 296 | `0x128` | `XVolume_MUS` | `uint32_t` | `` |
| 300 | `0x12C` | `XVolume_SPC` | `uint32_t` | `` |
| 304 | `0x130` | `XVolume_STE` | `uint32_t` | `` |
| 308 | `0x134` | `XDifficulty` | `uint32_t` | `` |
| 312 | `0x138` | `CheckSum` | `uint32_t` | `` |

### `struct Object` – Size: 40 B (`0x28`) *(raw `0xAFDDE`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Cmn` | `struct Common` | `` |
| 28 | `0x1C` | `Height` | `int32_t` | `` |
| 32 | `0x20` | `GraphicNum` | `uint8_t` | `` |
| 33 | `0x21` | `Type` | `uint8_t` | `` |
| 36 | `0x24` | `EffectSerialNum` | `uint32_t` | `` |

### `struct Objective` – Size: 28 B (`0x1C`) *(raw `0xB05BA`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Flags` | `uint32_t` | `` |
| 4 | `0x4` | `ObjFlags` | `uint32_t` | `` |
| 8 | `0x8` | `SoundFile` | `char *` | `` |
| 12 | `0xC` | `HulkArea` | `struct HulkArea` | `` |

### `struct pd_set` – Size: 4 B (`0x4`) *(raw `0xADC16`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `pds_bits` | `uint32_t[]` | `[1]` |

### `struct PolyPoint` – Size: 52 B (`0x34`) *(raw `0xAD51F`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `AX` | `int32_t` | `` |
| 4 | `0x4` | `AY` | `int32_t` | `` |
| 8 | `0x8` | `BX` | `int32_t` | `` |
| 12 | `0xC` | `BY` | `int32_t` | `` |
| 16 | `0x10` | `CX` | `int32_t` | `` |
| 20 | `0x14` | `CY` | `int32_t` | `` |
| 24 | `0x18` | `DX` | `int32_t` | `` |
| 28 | `0x1C` | `DY` | `int32_t` | `` |
| 32 | `0x20` | `Reori` | `uint16_t` | `` |
| 34 | `0x22` | `Block` | `uint16_t` | `` |
| 36 | `0x24` | `AShade` | `int32_t` | `` |
| 40 | `0x28` | `BShade` | `int32_t` | `` |
| 44 | `0x2C` | `CShade` | `int32_t` | `` |
| 48 | `0x30` | `DShade` | `int32_t` | `` |

### `struct Rectangle` – Size: 8 B (`0x8`) *(raw `0xB0C96`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `LinkPtr` | `struct RectLink *` | `` |
| 4 | `0x4` | `Area` | `struct Area` | `` |

### `struct RectLink` – Size: 8 B (`0x8`) *(raw `0xB0C0A`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `RectPtr` | `struct *` | `` |
| 4 | `0x4` | `Area` | `struct Area` | `` |

### `struct SampleInfo` – Size: 4 B (`0x4`) *(raw `0xACBAB`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `PeepNo` | `int16_t` | `` |
| 2 | `0x2` | `SampleNo` | `int16_t` | `` |

### `struct ScaleSprite` – Size: 12 B (`0xC`) *(raw `0xAC668`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `DataPtr` | `uint8_t *` | `` |
| 4 | `0x4` | `Width` | `uint8_t` | `` |
| 5 | `0x5` | `Height` | `uint8_t` | `` |
| 6 | `0x6` | `ColorInfo` | `uint8_t` | `` |
| 7 | `0x7` | `AnimCount` | `uint8_t` | `` |
| 8 | `0x8` | `AnimDelay` | `uint8_t` | `` |
| 9 | `0x9` | `Class` | `uint8_t` | `` |
| 10 | `0xA` | `CacheElem` | `uint16_t` | `` |

### `struct ScreenContext` – Size: 108 B (`0x6C`) *(raw `0xAE69F`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `sc_ScreenGroup` | `int32_t` | `` |
| 4 | `0x4` | `sc_DisplayType` | `uint32_t` | `` |
| 8 | `0x8` | `sc_NumScreens` | `uint32_t` | `` |
| 12 | `0xC` | `sc_CurrentScreen` | `uint32_t` | `` |
| 16 | `0x10` | `sc_ScreenItems` | `int32_t[]` | `[6]` |
| 40 | `0x28` | `sc_BitmapItems` | `int32_t[]` | `[6]` |
| 64 | `0x40` | `sc_Bitmaps` | `struct Bitmap *[]` | `[6]` |
| 88 | `0x58` | `sc_NumBitmapPages` | `uint32_t` | `` |
| 92 | `0x5C` | `sc_NumBitmapBytes` | `uint32_t` | `` |
| 96 | `0x60` | `sc_BitmapBank` | `uint32_t` | `` |
| 100 | `0x64` | `sc_BitmapWidth` | `uint32_t` | `` |
| 104 | `0x68` | `sc_BitmapHeight` | `uint32_t` | `` |

### `struct ShortObjective` – Size: 8 B (`0x8`) *(raw `0xB0681`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Flags` | `uint32_t` | `` |
| 4 | `0x4` | `ObjFlags` | `uint32_t` | `` |

### `struct ShortTerm` – Size: 28 B (`0x1C`) *(raw `0xAF9A9`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `X` | `int32_t` | `` |
| 4 | `0x4` | `Y` | `int32_t` | `` |
| 8 | `0x8` | `Flags` | `uint8_t` | `` |
| 9 | `0x9` | `RightAmmo` | `uint8_t` | `` |
| 10 | `0xA` | `RightReLoads` | `uint8_t` | `` |
| 11 | `0xB` | `LeftAmmo` | `uint8_t` | `` |
| 12 | `0xC` | `LeftReLoads` | `uint8_t` | `` |
| 13 | `0xD` | `HeldType` | `uint8_t` | `` |
| 14 | `0xE` | `HeldFlags` | `uint8_t` | `` |
| 15 | `0xF` | `Name` | `uint8_t` | `` |
| 16 | `0x10` | `Kills` | `int32_t` | `` |
| 20 | `0x14` | `Attrition` | `int32_t` | `` |
| 24 | `0x18` | `Combat` | `int32_t` | `` |

### `struct SillyMenu` – Size: 52 B (`0x34`) *(raw `0xAF14C`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `num` | `uint32_t` | `` |
| 4 | `0x4` | `curselect` | `uint32_t` | `` |
| 8 | `0x8` | `onplut` | `uint16_t *` | `` |
| 12 | `0xC` | `offplut` | `uint16_t *` | `` |
| 16 | `0x10` | `row` | `uint16_t *` | `` |
| 20 | `0x14` | `txt` | `struct SillyText[]` | `[4]` |

### `struct SillyText` – Size: 8 B (`0x8`) *(raw `0xAF0EC`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `xpos` | `int32_t` | `` |
| 4 | `0x4` | `str` | `char *` | `` |

### `struct SlotData` – Size: 10 B (`0xA`) *(raw `0xAF214`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `MYfree` | `uint8_t` | `` |
| 1 | `0x1` | `num` | `uint8_t` | `` |
| 2 | `0x2` | `name` | `char[]` | `[8]` |

### `struct Sound` – Size: 36 B (`0x24`) *(raw `0xACC14`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Name` | `uint8_t[]` | `[14]` |
| 16 | `0x10` | `Segs` | `uint32_t` | `` |
| 20 | `0x14` | `Data` | `uint32_t` | `` |
| 24 | `0x18` | `DOffset` | `uint32_t` | `` |
| 28 | `0x1C` | `DLength` | `uint32_t` | `` |
| 32 | `0x20` | `Pri` | `uint8_t` | `` |
| 33 | `0x21` | `Flags` | `uint8_t` | `` |

### `struct Stealer` – Size: 104 B (`0x68`) *(raw `0xAFB2F`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Cmn` | `struct Common` | `` |
| 28 | `0x1C` | `AI_Terminator` | `struct Terminator *` | `` |
| 32 | `0x20` | `FrameNum` | `int32_t` | `` |
| 36 | `0x24` | `AI_Count` | `int32_t` | `` |
| 40 | `0x28` | `BlipSize` | `int32_t` | `` |
| 44 | `0x2C` | `AI_Flags` | `uint32_t` | `` |
| 48 | `0x30` | `GraphicNum` | `int32_t` | `` |
| 52 | `0x34` | `AI_TargPtr` | `uint32_t *` | `` |
| 56 | `0x38` | `AI_Energy` | `int32_t` | `` |
| 60 | `0x3C` | `Aggression` | `int32_t` | `` |
| 64 | `0x40` | `PathCount` | `uint8_t` | `` |
| 65 | `0x41` | `LastCommand` | `uint8_t` | `` |
| 66 | `0x42` | `StepCount` | `uint8_t` | `` |
| 67 | `0x43` | `StepsRetry` | `uint8_t` | `` |
| 68 | `0x44` | `Target` | `struct HulkStd` | `` |
| 84 | `0x54` | `Height` | `int32_t` | `` |
| 88 | `0x58` | `JumpPtr` | `struct *` | `` |
| 92 | `0x5C` | `LastMoveHit` | `int32_t` | `` |
| 96 | `0x60` | `WaitHulkPtr` | `uint32_t *` | `` |
| 100 | `0x64` | `WaitCount` | `uint8_t` | `` |
| 101 | `0x65` | `TargetNum` | `char` | `` |
| 102 | `0x66` | `WaitReason` | `uint8_t` | `` |
| 103 | `0x67` | `Spare2` | `uint8_t` | `` |

### `struct stmobj` – Size: 48 B (`0x30`) *(raw `0xA9640`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `grp` | `void *` | `` |
| 4 | `0x4` | `alias` | `struct stmobj *` | `` |
| 8 | `0x8` | `sfadlst` | `struct stmobj *` | `` |
| 12 | `0xC` | `fltlst` | `struct stmobj *` | `` |
| 16 | `0x10` | `gfs` | `struct .43fake *` | `` |
| 20 | `0x14` | `flow` | `struct .40fake *` | `` |
| 24 | `0x18` | `trfunc` | `int32_t *()` | `` |
| 28 | `0x1C` | `obj` | `void *` | `` |
| 32 | `0x20` | `trsrc` | `uint32_t *` | `` |
| 36 | `0x24` | `adlt` | `int32_t` | `` |
| 40 | `0x28` | `trfad` | `int32_t` | `` |
| 44 | `0x2C` | `atr` | `uint8_t` | `` |
| 45 | `0x2D` | `svrstat` | `uint8_t` | `` |

### `struct TagArg` – Size: 8 B (`0x8`) *(raw `0xADB61`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `ta_Tag` | `uint32_t` | `` |
| 4 | `0x4` | `ta_Arg` | `void *` | `` |

### `struct Terminator` – Size: 184 B (`0xB8`) *(raw `0xAF490`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Cmn` | `struct Common` | `` |
| 28 | `0x1C` | `LOSMask` | `uint32_t` | `` |
| 32 | `0x20` | `RightWeapon` | `int32_t` | `` |
| 36 | `0x24` | `LeftWeapon` | `int32_t` | `` |
| 40 | `0x28` | `ExtraFlags` | `uint32_t` | `` |
| 44 | `0x2C` | `HeldIcon` | `int32_t` | `` |
| 48 | `0x30` | `FrameNum` | `uint8_t` | `` |
| 49 | `0x31` | `GraphicNum` | `uint8_t` | `` |
| 50 | `0x32` | `Name` | `uint8_t` | `` |
| 51 | `0x33` | `CAFrameNum` | `uint8_t` | `` |
| 52 | `0x34` | `PreferedDir` | `int32_t` | `` |
| 56 | `0x38` | `RightAmmo` | `int32_t` | `` |
| 60 | `0x3C` | `LeftAmmo` | `int32_t` | `` |
| 64 | `0x40` | `JamCount` | `int32_t` | `` |
| 68 | `0x44` | `SustainFire` | `int32_t` | `` |
| 72 | `0x48` | `ScriptNum` | `int32_t` | `` |
| 76 | `0x4C` | `StealerPtr` | `struct *` | `` |
| 80 | `0x50` | `Kills` | `int32_t` | `` |
| 84 | `0x54` | `CloseArrayPtr` | `struct CloseAnim **` | `` |
| 88 | `0x58` | `LeftFired` | `int32_t` | `` |
| 92 | `0x5C` | `RightFired` | `int32_t` | `` |
| 96 | `0x60` | `Attrition` | `int32_t` | `` |
| 100 | `0x64` | `Combat` | `int32_t` | `` |
| 104 | `0x68` | `LeftReLoads` | `int32_t` | `` |
| 108 | `0x6C` | `RightReLoads` | `int32_t` | `` |
| 112 | `0x70` | `Reloading` | `int32_t` | `` |
| 116 | `0x74` | `ImMovingToX` | `int32_t` | `` |
| 120 | `0x78` | `ImMovingToY` | `int32_t` | `` |
| 124 | `0x7C` | `ImMovingFromX` | `int32_t` | `` |
| 128 | `0x80` | `ImMovingFromY` | `int32_t` | `` |
| 132 | `0x84` | `ImMovingPriority` | `uint8_t` | `` |
| 133 | `0x85` | `ImMovingRetries` | `uint8_t` | `` |
| 134 | `0x86` | `Num` | `uint8_t` | `` |
| 135 | `0x87` | `StepCount` | `uint8_t` | `` |
| 136 | `0x88` | `StepsRetry` | `uint8_t` | `` |
| 137 | `0x89` | `FireWait` | `uint8_t` | `` |
| 140 | `0x8C` | `MoveDir` | `int32_t` | `` |
| 144 | `0x90` | `Target` | `struct HulkStd` | `` |
| 160 | `0xA0` | `HitTerm` | `uint32_t` | `` |
| 164 | `0xA4` | `NamePosX` | `int32_t` | `` |
| 168 | `0xA8` | `NamePosY` | `int32_t` | `` |
| 172 | `0xAC` | `NamePixLen` | `int32_t` | `` |
| 176 | `0xB0` | `Height` | `int32_t` | `` |
| 180 | `0xB4` | `FiredCount` | `uint8_t` | `` |
| 181 | `0xB5` | `Voice` | `uint8_t` | `` |
| 182 | `0xB6` | `LastMoveHit` | `uint8_t` | `` |
| 183 | `0xB7` | `Spare3` | `uint8_t` | `` |

### `struct TerminatorScript` – Size: 8 B (`0x8`) *(raw `0xAF309`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `Group` | `uint8_t` | `` |
| 1 | `0x1` | `Priority` | `uint8_t` | `` |
| 2 | `0x2` | `Flags` | `uint8_t` | `` |
| 3 | `0x3` | `ObjectRequired` | `uint8_t` | `` |
| 4 | `0x4` | `OrderPtr` | `uint32_t *` | `` |

### `struct TextCel` – Size: 140 B (`0x8C`) *(raw `0xAE109`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `tc_CCB` | `struct CCB *` | `` |
| 4 | `0x4` | `tc_userData` | `void *` | `` |
| 8 | `0x8` | `tc_fontDesc` | `struct FontDescriptor *` | `` |
| 12 | `0xC` | `tc_fontAdjustSpacing` | `int32_t` | `` |
| 16 | `0x10` | `tc_fontAdjustLeading` | `int32_t` | `` |
| 20 | `0x14` | `tc_formatFlags` | `uint32_t` | `` |
| 24 | `0x18` | `tc_formatBuffer` | `char *` | `` |
| 28 | `0x1C` | `tc_formatBufferSize` | `uint32_t` | `` |
| 32 | `0x20` | `tc_XPosInCel` | `int32_t` | `` |
| 36 | `0x24` | `tc_YPosInCel` | `int32_t` | `` |
| 40 | `0x28` | `tc_leftMargin` | `int32_t` | `` |
| 44 | `0x2C` | `tc_topMargin` | `int32_t` | `` |
| 48 | `0x30` | `tc_penNumber` | `int32_t` | `` |
| 52 | `0x34` | `tc_celRowBytes` | `int32_t` | `` |
| 56 | `0x38` | `tc_bgColor` | `uint32_t` | `` |
| 60 | `0x3C` | `tc_fgColor` | `uint32_t[]` | `[4]` |
| 76 | `0x4C` | `tc_tabStops` | `uint32_t[]` | `[16]` |

### `struct timeval` – Size: 8 B (`0x8`) *(raw `0xAEA5A`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `tv_sec` | `int32_t` | `` |
| 4 | `0x4` | `tv_usec` | `int32_t` | `` |

### `struct TMapCoords` – Size: 16 B (`0x10`) *(raw `0xAD44C`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `TlX` | `int16_t` | `` |
| 2 | `0x2` | `TlY` | `int16_t` | `` |
| 4 | `0x4` | `TrX` | `int16_t` | `` |
| 6 | `0x6` | `TrY` | `int16_t` | `` |
| 8 | `0x8` | `BrX` | `int16_t` | `` |
| 10 | `0xA` | `BrY` | `int16_t` | `` |
| 12 | `0xC` | `BlX` | `int16_t` | `` |
| 14 | `0xE` | `BlY` | `int16_t` | `` |

### `struct XAFile` – Size: 20 B (`0x14`) *(raw `0xAF28F`)*

| Offset (Dec) | Offset (Hex) | Field | Type | Array Dims |
|---:|---:|---|---|---|
| 0 | `0x0` | `startpos` | `uint32_t` | `` |
| 4 | `0x4` | `size` | `uint32_t` | `` |
| 8 | `0x8` | `name` | `char[]` | `[12]` |

## 3. Space Hulk Engine Enums

### `enum FrameRate` *(raw `0xB1005`)*

- `FR_Normal` = `0`
- `Double` = `1`
- `Streamer` = `2`

### `enum GameAction` *(raw `0xB1085`)*

- `GA_Normal` = `0`
- `Stop` = `1`
- `GA_Quit` = `2`

### `enum GameMode` *(raw `0xB1104`)*

- `GM_Normal` = `0`
- `Turning` = `1`
- `Froze` = `2`
- `Streaming` = `3`
- `NoView` = `4`

## 4. Embedded C Source Functions (`0x8C000..0xA8016`)

| Raw Offset | Function | Signature |
|---:|---|---|
| `0x8DC5F` | `SetSquarePoints` | `void SetSquarePoints(Point* Pix,frac16 XPos,frac16 YPos)` |
| `0x8DDB5` | `TurnPoints270` | `void TurnPoints270(Point* Points)` |
| `0x8DE7A` | `TurnPoints180` | `void TurnPoints180(Point* Points)` |
| `0x8DF58` | `TurnPoints90` | `void TurnPoints90(Point* Points)` |
| `0x92534` | `initsound` | `int initsound()` |
| `0x92623` | `initsounddrivera` | `int initsounddrivera(char *driverfile, int abortflag)` |
| `0x92B1F` | `closesound` | `int closesound()` |
| `0x92BD2` | `startpcmsoundplay` | `int startpcmsoundplay(int channel, void *buf, int bufsize, int hz, int stereo, int bits)` |
| `0x93789` | `stoppcmsoundplay` | `int stoppcmsoundplay(int channel)` |
| `0x93A25` | `pcmsoundplayposition` | `int pcmsoundplayposition(int channel)` |
| `0x93E8F` | `_int_sound` | `void _int_sound(void)` |
| `0x9E540` | `Wall_Init` | `int32 Wall_Init(void)` |
| `0xA2700` | `Construct_Object` | `void Construct_Object(Part_Layout * parts,int32 walking_frame,int32 l_weapon,int32 r_weapon,int32 special1,int32 special2,int32 dist,frac16 xp,frac16 ybp,frac16 ytp,frac16 zed)` |
| `0xA35AC` | `Old_Construct_Object` | `void Old_Construct_Object(Part_Layout * parts,int32 walking_frame,int32 l_weapon,int32 r_weapon,int32 special1,int32 special2,int32 z_coord,int32 width)` |
| `0xA4071` | `Draw_Main_View` | `void Draw_Main_View(int32 buffer_num)` |
| `0xA43B6` | `Wall_Test` | `int32 Wall_Test()` |
| `0xA43EA` | `Transfer_Monitors` | `void Transfer_Monitors(int32 sc_num)` |
| `0xA4476` | `Copy_This_View` | `void Copy_This_View(int32 view_number,int32 y_offset)` |
| `0xA44FC` | `Draw_Monitors` | `void Draw_Monitors(int32 sc_num,int32 y_offset)` |
| `0xA45A3` | `find_flame_data` | `void find_flame_data(uint32 * HulkAddr)` |
| `0xA47B3` | `SetupMonitorView` | `void SetupMonitorView(int32 view_number,int32 y_offset)` |
| `0xA4898` | `Draw_Hulk` | `void Draw_Hulk(struct Terminator *term)` |
| `0xA49D3` | `sort_out_door` | `void sort_out_door(uint32 * cur_square)` |
| `0xA4F1D` | `draw_front_wall` | `void draw_front_wall(int32 width,int32 z_coord,int32 this_sq,int32 is_a_door)` |
| `0xA4F81` | `draw_side_wall` | `void draw_side_wall(int32 width,int32 z_coord,int32 this_sq,int32 is_a_door)` |
| `0xA5048` | `find_grid_ptr` | `int32 * find_grid_ptr(int32 wt_type,uint32 this_sq,int32 si_width,int32 wall_angle)` |
| `0xA520F` | `fill_grid_face_on` | `void fill_grid_face_on(int32 * grid,int32 ab_width,int32 sign,int32 this_sq)` |
| `0xA5265` | `fill_grid_side_on` | `void fill_grid_side_on(int32 * grid,int32 ab_width,int32 sign,int32 this_sq)` |
| `0xA52BF` | `draw_ceiling_and_floor_tile` | `void draw_ceiling_and_floor_tile(int32 width,int32 z_coord,int32 this_sq,uint32 * hulk_addr)` |
| `0xA5332` | `draw_objects` | `void draw_objects(uint32 *hulk_addr,int32 width, int32 z_coord,int32 this_sq,Terminator *term)` |
| `0xA54B9` | `DisplayHulkPart` | `void DisplayHulkPart(CCB *cells[],int32 z_coord,int32 this_sq,int32 pixel_width,int32 width,int32 unmapped_cel)` |
| `0xA5D15` | `Draw_Flames` | `void Draw_Flames(int32 width,int32 this_sq)` |
| `0xA5DA5` | `PositionHulkObject` | `void PositionHulkObject(Common * position, int32 width,int32 z_coord,frac16 size_factor,int32 * orig_size_height,CCB * cel,frac16 levitation)` |
| `0xA6A5D` | `AdjustBrightness` | `void AdjustBrightness(cel,dist,extra)` |
| `0xA6E3E` | `nick_abs` | `int32 nick_abs(int32 num)` |
| `0xA7021` | `Calculate_3D` | `void Calculate_3D(frac16 zed_c)` |
| `0xA7097` | `Calculate_Generic_3D` | `void Calculate_Generic_3D(frac16 zed_c)` |
| `0xA70D8` | `Setup_3D_Tables` | `void Setup_3D_Tables()` |
| `0xA70FC` | `SquashZ` | `frac16 SquashZ(frac16 z)` |
| `0xA7243` | `NickMapCel` | `void NickMapCel(CCB* cel)` |
| `0xA7596` | `Target_Point` | `void Target_Point(int32 sc_x,int32 sc_y)` |
| `0xA7C16` | `SetScannerTrack` | `void SetScannerTrack(Terminator* TermPtr)` |
| `0xA7CA9` | `ResetTracking` | `void ResetTracking(void)` |
| `0xA7DC7` | `GetScannerSquare` | `void GetScannerSquare(HulkStd* Data,bool (*ExtraCheck)(HulkStd* Data))` |

## 5. Source & Header Filenames Preserved in Binary

`Charactr.c`, `Debrief.c`, `Hulk3DO.h`, `bolteccb.h`, `cannoccb.h`, `cargob.h`, `cargoblg.h`, `cargod.h`, `cargow.h`, `cargowlg.h`, `cathb.h`, `cathb_sm.h`, `cathd.h`, `cathw.h`, `cathw_sm.h`, `ccbload1.h`, `cfistccb.h`, `chapb.h`, `chapb_lg.h`, `chapb_sm.h`, `chapeld.h`, `chapelw.h`, `chapw_lg.h`, `chapw_sm.h`, `clawsccb.h`, `eac.h`, `eacx.h`, `flameccb.h`, `hammrccb.h`, `iceb.h`, `iced.h`, `icew.h`, `objctccb.h`, `otherccb.h`, `patriach.h`, `pglveccb.h`, `pswrdccb.h`, `rochb_lg.h`, `rochb_sm.h`, `rochw_lg.h`, `rochw_sm.h`, `rockb.h`, `rockb_lg.h`, `rockb_sm.h`, `rockchb.h`, `rockchd.h`, `rockchw.h`, `rockd.h`, `rockw.h`, `rockw_lg.h`, `rockw_sm.h`, `saturn.h`, `scifib.h`, `scifid.h`, `scifiw.h`, `sega_int.h`, `sega_snd.h`, `sheldccb.h`, `spshb_lg.h`, `spshb_sm.h`, `spshipb.h`, `spshipd.h`, `spshipw.h`, `spshw_lg.h`, `spshw_sm.h`, `stdlib.h`, `tdeathcb.h`, `traitors.h`
