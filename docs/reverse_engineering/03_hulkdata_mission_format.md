# 03 – `HULKDATA` Mission, Map, and Archive Formats

All struct boundaries, array strides, and field encodings below were verified directly against `HULKW95.EXE`'s mission loader (`0x004154C0..0x004156D2`) and all 69 `.MIS` files in `HULKDATA/MISSIONS/`.

## 1. Mission Loader Architecture (`HULKW95.EXE`)

- **Uncompressed `.MIS` Loader (`VA 0x004154C0`, `raw 0x148C0`):**
  1. Formats `HulkData\Missions\<name>.mis` and reads the entire file via `0x00429780`.
  2. Verifies exact file size at `0x00415590..0x0041559F`: `0x0047292C - file_size == 0x00460500`, enforcing **exactly `74,796` bytes (`0x1242C`)**.
  3. Performs a flat `memcpy()` straight into static global memory at **`VA 0x00460500..0x0047292C`**.
  4. Checks if the mission filename starts with `"CMP"` (`0x004155CF..0x004155EC`): clears bit `0x4000` of `mission_flags` (`+0x12428`) for campaign missions, sets bit `0x4000` otherwise.
  5. Calls `0x00415610(difficulty)` to apply 16.16 fixed-point difficulty scaling (`(0x280 - diff) << 7` and `(0x180 + diff) << 7`) to `+0x00004`, `+0x00008`, and `+0x112D0..+0x112DF`.
- **Compressed Archive `HULKDATA/MISSIONS/MISSIONS.HUF` (`VA 0x0040F640` -> `0x00416F30`):**
  - `130,764` bytes containing **49 contiguous big-endian `'HUFF'` chunks** (`[4B FOURCC 'HUFF'][4B BE chunk_size][4B BE uncompressed_size = 0x0001242C (74,796)][Huffman stream]`).
  - Every chunk decompresses to a standard **74,796-byte `.MIS` struct** – `MISSIONS.HUF` is the packed archive of the core 49 missions (inheriting the 3DO big-endian chunk header; `0x00417070` performs `bswap32`).
- **Sega Saturn Cross-Reference:** Saturn `MISSIONS/*.MIS` files are `74,900` bytes (`+104` bytes = one extra `0x68` entity slot, except `DEMO.MIS` which is `74,796` bytes identical in size to PC).

---

## 2. Complete Byte-Exact `.MIS` Struct Map (`74,796` Bytes / `0x1242C`)

Every coordinate in entity, door, zone, and order records uses **16.16 signed/unsigned fixed-point tile units**, where tile centers lie at `(x + 0.5, y + 0.5)` – e.g., `0x00068000 = 6.5`, `0x000D8000 = 13.5`. Cardinal facings use an 8-bit angle in the low byte (`0x00` = North, `0x40` = East, `0x80` = South, `0xC0` = West).

| File Offset | Runtime VA | Size (Bytes) | Layout / Count | Verified Role & Consumer Code |
| :---: | :---: | ---: | :--- | :--- |
| `+0x00000` | `0x00460500` | 24 | `uint32[6]` | **Header:** `[0]` ambient/base constant (`128`), `[1]` Marine combat/timer scale (`128`, scaled in `0x0041567B`), `[2]` Stealer combat/timer scale (`128`, scaled in `0x00415690`), `[3]` **`map_width`** (`W`, 92 refs), `[4]` **`map_height`** (`H`), `[5]` reserved (`0`). |
| `+0x00018` | `0x00460518` | 30,000 | `uint32[7500]` | **Grid 1 – Primary Tile & Passability Map:** Row-major `grid1[y * W + x]` (`0x0040B24B`). Max `W * H <= 7500`. See Section 3.1 for bitmasks. |
| `+0x07548` | `0x00467A48` | 30,000 | `uint32[7500]` | **Grid 2 – Wall Face Texture & Lighting Map:** Row-major `grid2[y * W + x]` (`0x0040BF34`). Low 16 bits encode 4x4-bit wall texture IDs (N/E/S/W faces); upper 16 bits encode floor/ceiling/decal/visibility flags. See Section 3.2. |
| `+0x0EA78` | `0x0046EF78` | 1,480 | `41 x 36 B` (+4B pad) | **Door Records (`0x24` stride):** Loop `0x0041E81A` (`add ebp, 0x24; cmp ebp, 0x46f53c`). Fields: `[0]` flags/type/orientation (e.g. `0xC00044C0`, `0xC0004400`, `0xC000A1C0`), `[1]` `x` (16.16), `[2]` `y` (16.16), state/HP fields. |
| `+0x0F040` | `0x0046F540` | 424 | `15 x 28 B` (+4B pad) | **Genestealer Entry / Spawn Portals (`0x1C` stride):** Loop `0x0041053C..0x0041059B` (`edi = 15`, `add esi, 0x1c`). Fields: `[0]` active flags (`0xC0000000`) \| facing byte (`0x00/0x40/0x80/0xC0`), `[1]` `x` (16.16), `[2]` `y` (16.16), `[3]` runtime tile pointer patched on load (`&grid1[y*W+x]`), `[4..6]` cooldown/state. |
| `+0x0F1E8` | `0x0046F6E8` | 336 | `12 x 28 B` | **Rooms, Trigger & Objective Zones (`0x1C` stride):** Loop `0x0040B875..0x0040B88F`. Fields: `[0]` zone type/flags (`0xC0000003` room, `0xC0000004` waypoint/corridor, `0xC0000001` exit/objective, `0x80800009` mission win/loss rule), `[1..2]` objective params, `[3]` `x` (16.16), `[4]` `y` (16.16), `[5]` `width` (16.16), `[6]` `height` (16.16). |
| `+0x0F338` | `0x0046F838` | 8,000 | `10 x 800 B` (`0x320`) | **Pre-Scripted Order / Waypoint Queues:** 10 buffers of `50 x 16`-byte commands (`opcode, x_16_16, y_16_16, param`) – e.g. `CMP01` defines initial standing orders for its 5 Terminators. |
| `+0x11278` | `0x00471778` | 80 | `10 x 8 B` | **Order-Queue Headers:** `[0]` queue flags/count/step bytes, `[1]` stale 3DO/editor base pointer (`0x00414340 + i * 0x320`) rebased at runtime. |
| `+0x112C8` | `0x004717C8` | 24 | `uint32[6]` | **Spawn & Wave Timing Parameters:** `[0]` wave mode, `[1]` initial delay, `[2]` blip rate/pool, `[3]` reserve, `[4]` max active/wave cap, `[5]` multiplier (`[2..5]` scaled by difficulty in `0x00415610`). |
| `+0x112E0` | `0x004717E0` | 2,080 | `20 x 104 B` (`0x68`) | **Initial Alien / Genestealer Spawn Records:** Loop `0x0040B841..0x0040B863`. Fields: `[0]` active flags (`0xC0000000`) \| facing, `[1]` `x` (16.16), `[2]` `y` (16.16), `[10..11]` alien class/AI state (e.g. `1, 0x0401`). |
| `+0x11B00` | `0x00472000` | 8 | `uint8[8]` | **Squad / Marine Table Header Flags** (checked at `0x004109F9`, `0x00414D9C`). |
| `+0x11B08` | `0x00472008` | 1,840 | `10 x 184 B` (`0xB8`) | **Terminator (Space Marine) Spawn Records:** Loop `0x00402AE0..0x00402AF5` (`add eax, 0xb8; cmp eax, 0x472738`). Two squads of up to 5 Terminators: `[0]` active flags (`0xC0000000`) \| facing (`0x40` = East), `[1]` `x` (16.16), `[2]` `y` (16.16), `[7]` marine slot bitmask (`0x80000000 >> slot`), `[8]` weapon/loadout ID, `[10..15]` squad/ammo/status fields. |
| `+0x12238` | `0x00472738` | 8 | `uint32[2]` | **Interactive Object Table Header.** |
| `+0x12240` | `0x00472740` | 400 | `10 x 40 B` (`0x28`) | **Interactive Objects / Artifacts / C.A.T. / Pickups:** Loop `0x00402B01..0x00402B0F`. Fields: `[0]` active/type flags (`0x80001000`, `0x80000100`, `0xC0000000`), `[1]` `x` (16.16), `[2]` `y` (16.16), `[8]` object subtype (e.g. `0x0300`, `0x0600`, `0x0700`). |
| `+0x123D0` | `0x004728D0` | 8 | `uint32[2]` | **Reinforcement / Misc Flags.** |
| `+0x123D8` | `0x004728D8` | 64 | `8 x (x, y)` or `2 x uint32[8]` | **Blip / Reinforcement Coordinates (`0x00409808`):** Tile-center 16.16 fixed-point coordinates; active entries pruned dynamically by difficulty/player ratio in `0x00409822`. |
| `+0x12418` | `0x00472918` | 20 | `uint32[5]` | **Mission Tail Metadata:** `[0]` freeze-time cap (`0` or `127`/`43`), `[1]` reserved, `[2]` **`theme_id`** (`1..16`, selects `.CCB`/`.PAL` tileset), `[3]` lighting/scale (`64`), `[4]` **`mission_flags`** bitmask (e.g. `0x00004000` non-campaign, `0x00020000`/`0x00120000`/`0x002A0000` multiplayer deathmatch/co-op flags). |

---

## 3. Tile Grid Bit-Level Encodings

### 3.1 Grid 1 (`+0x00018`, Primary Tile & Occupancy Map)

Across all 69 retail `.MIS` files (`152,000+` tiles scanned), **only 4 bits** are ever set on disk:

| Bit | Mask | Observed Count | Meaning |
| :---: | :---: | ---: | :--- |
| `0` | `0x00000001` | 128,166 | **Solid Wall / Void** (impassable; `0` = walkable floor) |
| `20` | `0x00100000` | 294 | **Special / Hazard / Barrier Tile** (can combine with wall `0x00100001` or doorway `0x00900000`) |
| `22` | `0x00400000` | 39 | **Special Trigger / Objective Tile** (can combine with `0x00800000` -> `0x00C00000`) |
| `23` | `0x00800000` | 6,151 | **Doorway / Portal / Junction Marker** (placed on every doorway tile connecting rooms and corridors) |

### 3.2 Grid 2 (`+0x07548`, Wall Face & Decoration Map)

For every walkable tile `(x, y)` (where `grid1` bit 0 is clear), `grid2[y * W + x]` packs 8 nibbles:
- **Nibbles 0–3 (bits `0..15`):** Four 4-bit wall-face texture indices (`1..15`, `0` = open / no wall) corresponding to the four cardinal sides of the tile (verified directly against `TUT1.MIS`: single-wall edges set 1 nibble, 2-wall corridors set 2 nibbles such as `0x0099`, 3-wall dead ends set 3 nibbles such as `0x0DDD`).
- **Nibbles 4–7 (bits `16..31`):** Floor/ceiling/decal/lighting variants (`nibble 4`: `1..2`; `nibble 5`: even values `2..14`; `nibble 6`: `1..3`; `nibble 7`: `8, 12, 13` – bit 31 `0x80000000` tested at `0x0040BF52` for zone/LOS/visibility checks).

### 3.3 Contrast: Space Hulk (1993) Mission Format (`HULK/MIS_DIR/`)

The 1993 MS-DOS version uses a completely separate, compact variable-length binary format (`508` to `2,909` bytes per file, extensions `.BTM`, `.ATM`, `.HLK`, `.CMP`, `.NEW`, `.OSM`, `.TSM`). Each file begins with a Pascal-style header (`0x08` + 11-byte mission filename tag such as `MISSION1HLK`), followed by embedded briefing/failure text blocks delimited by `0xFC`/`0xFF` control codes, followed by compact tile-section descriptors and squad/blip records.

---

## 4. Target Custom Mission Compiler Schema (Goal 4 Preview)

Once Goals 1–3 are complete, custom missions will author cleanly in JSON/TOML and compile deterministically into a valid 74,796-byte `.MIS` binary (plus optional direct JSON loader hook in the recompiled engine):

```json
{
  "format_version": 1,
  "id": "CUSTOM01",
  "title": "Purge Sector Seven",
  "theme_id": 6,
  "mission_flags": "0x00004000",
  "difficulty_scale": { "ambient": 128, "marine": 128, "stealer": 128 },
  "freeze_time_cap": 127,
  "grid": { "width": 33, "height": 19, "rows": ["..."], "wall_themes": ["..."] },
  "doors": [{ "x": 20, "y": 7, "facing": "W", "kind": "standard" }],
  "zones": [{ "kind": "room", "x": 8, "y": 6, "w": 3, "h": 3 }],
  "terminators": [{ "slot": 0, "x": 3.5, "y": 10.5, "facing": "E", "weapon": "storm_bolter" }],
  "spawn_portals": [{ "x": 22, "y": 2, "facing": "W" }],
  "initial_aliens": [{ "x": 15.5, "y": 18.5, "facing": "W", "type": "genestealer" }],
  "objects": [{ "x": 17.5, "y": 3.5, "subtype": "artifact" }],
  "order_queues": []
}
```
