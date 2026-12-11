# 06 – `HULKDATA` Binary Asset Formats (`.HUF`, `.CCB`/`.CEL`, `.LBM`, `.PAL`, `.TGV`, `.FF`, `.FRM`)

All format specifications below were verified directly against `HULKW95.EXE` disassembly and all 331 extracted retail files in `data/HULKDATA/`.

---

## 1. `MISSIONS.HUF` & `HUFF` Compression (`0x00416F30`, `0x004179B0..0x00417F5F`)

- **Container (`MISSIONS.HUF`, 130,764 B):** Sequence of 49 `'HUFF'` chunks indexed by `0x00416F30` (called from `0x0040F654` into global pointer table `0x0049E7E4`).
  - `+0x00`: `char magic[4]` = `"HUFF"` (`0x48554646`)
  - `+0x04`: `uint32_t chunk_size_be` (Big-Endian total chunk size, **including** the 8-byte header; `0x00416FA2: add ebx, eax`)
  - `+0x08`: Compressed payload passed to `0x00417F20(src, dst)` (`0x0040C053: add eax, 8`)
- **Compression Algorithm (`0x004179B0..0x00417F5F`):** Haruhiko Okumura's 1989 adaptive Huffman + LZSS (`LZHUF`) with a **Big-Endian 32-bit unpacked size header** read by `0x00417EB0`:
  - Ring buffer `N = 4096` (`0x1000`, mask `0xFFF`), lookahead `F = 60`, initial write cursor `r = N - F = 0xFC4`, pre-filled with ASCII space (`0x20`).
  - Alphabet `N_CHAR = 314` (`0x13A`), tree size `T = 627` (`0x273`), `MAX_FREQ = 0x8000` (`0x00417B70`).
  - Exact lookup tables in `HULKW95.EXE` `.data`: `d_code[256]` at VA `0x0045DF58` and `d_len[256]` at VA `0x0045E058`.
  - Unpacked size of every chunk in `MISSIONS.HUF` is `74,796` bytes (`0x0001242C`), decompressing bit-for-bit identically to the corresponding loose `.MIS` file.

---

## 2. `.CCB` & `.CEL` Sprite Containers (`HULKDATA/CCB/`, `HULKDATA/ART/`)

Indexed by `0x00416FB0` (chunk size **excludes** the 8-byte `tag + size` header: `0x00417061: lea esi, [eax + esi + 8]`).

> [!NOTE]
> `HULKDATA/CCB/BOLTER.CCB` is a 0-byte stub on the retail PC CD, and `HULKDATA/CA/CLOSEA.CCB` is actually a silent Electronic Arts `.TGV` (`kVGT`/`fVGT`, `288x216`) video stream rather than a `CCB ` sprite bank. Loaders must dispatch on the first 4 magic bytes.

Each sprite frame in a standard `.CCB`/`.CEL` file consists of 3 sequential chunks (Big-Endian 32-bit payload lengths, Little-Endian payload fields):

1. **`"CCB "` (`size_be = 84` / `0x54`, 92 B total):**
   - `+0x40` (`u32 LE`): `width` (pixels)
   - `+0x44` (`u32 LE`): `(width - 1) << 16 | 0xFFFF` (or `width - 1` clipping field)
   - `+0x4C` (`u32 LE`): `height` (pixels)
   - `+0x58` (`u32 LE`): flags (e.g., `0x8000`, `0x1400000`)
2. **`"PLUT"` (`size_be = 256` / `0x100`, 264 B total):**
   - 256-byte 8-bit palette index remap table (`plut[256]`).
3. **`"PDAT"` (`size_be = width * height`):**
   - Raw uncompressed 8-bit indexed pixel buffer (`width * height` bytes; index `0` is transparent for sprites).

Multi-frame `.CCB` files (e.g., `BOLTR.CCB` = 16 frames, `FLAMER.CCB` = 16 frames) repeat the `CCB ` -> `PLUT` -> `PDAT` sequence back-to-back until EOF.

---

## 3. `.LBM` Full-Screen Images (`HULKDATA/ART/`, 32 Files)

Standard Electronic Arts **IFF ILBM** (`FORM` + Big-Endian size + `"ILBM"`):
- **`BMHD` (20 B):** Big-Endian `width` (typically `320`), `height` (`240`), `x`, `y`, `nPlanes` (`8`), `masking` (`0`), `compression` (`1` = PackBits ByteRun1).
- **`CMAP` (768 B):** 256 x 3-byte 8-bit RGB palette triplets.
- **`BODY`:** Row-major, bitplane-interleaved (8 bitplanes per scanline, each scanline plane padded to even byte count) PackBits RLE pixel data -> decoded to an 8-bit indexed `width x height` image + 256-color RGB palette.

---

## 4. Palette & Lighting Lookup Tables (`HULKDATA/PAL/`)

Every wall set (`CARGO`, `CATH`, `CHAPEL`, `ICE`, `ROCK`, `SCIFI`, `SPSHIP`, etc.) ships fixed-size 8-bit LUTs preserving the authentic software lighting/shading mood:
- **`.BLC` (12 files, `65,536 B`):** `256 x 256` 8-bit palette blend / translucency LUT (`lut[a * 256 + b]`).
- **`.LUC` (12 files, `65,536 B`):** `256 x 256` 8-bit secondary color/lighting LUT.
- **`.BRT` (12 files, `8,192 B`):** `32 x 256` 8-bit brightness/distance-attenuation shade table (`32` light levels x `256` palette indices).
- **`.WHT` (1 file, `ICE.WHT`, `8,192 B`):** `32 x 256` white-flash / ice highlight shade table.
- **`.SCN` (12 files, `3,584 B`):** `14 x 256` scanner / HUD shade table.

---

## 5. `.TGV` Full-Motion Video (`HULKDATA/TGV/`, `HULKDATA/CA/CLOSEA.CCB`, Saturn `CREDITS.TGV`)

Standard Electronic Arts **TGV** chunk stream (Little-Endian `u32 chunk_size` including the 8-byte header):
- **`1SNh` (40 B):** Audio header (`"EACS"`, `u32 sample_rate = 22050`, `u8 bytes_per_sample = 2`, `u8 channels = 2`, `u8 compression = 2` [EA IMA ADPCM], `u32 total_samples`).
- **`1SNd`:** Audio frame payload (EA IMA ADPCM stereo blocks).
- **`kVGT` (Intra / Keyframe):**
  - `+0x08`: `u16 width`, `u16 height`, `u16 pal_start`, `u16 pal_count` (`255` or `256`), `u32 reserved` (12-byte payload header)
  - Followed at `+0x14` by `pal_count * 3` bytes RGB palette, followed by EA **RefPack / LZSS** compressed 8-bit indexed pixels (`width * height`).
- **`fVGT` (Inter / Delta Frame):**
  - `+0x08`: `u16 num_mvs`, `u16 num_raw_blocks`, `u16 num_packed_blocks`, `u16 pack_bits`, `u32 reserved` (12-byte payload header).
  - Section 1 (`+0x14`): `num_mvs` signed 10-bit `(dx, dy)` motion vectors packed LSB-first, zero-padded to a 4-byte boundary (`((num_mvs * 20 + 7) / 8 + 3) & ~3`).
  - Section 2: `num_raw_blocks` literal 16-byte `4x4` indexed pixel blocks.
  - Section 3: `num_packed_blocks` 8-byte 4-color VQ blocks (4 palette indices + 4 bytes of 16 2-bit LSB-first indices decoded in reverse order `block[15 - j]`).
  - Section 4: `(width / 4) * (height / 4)` `pack_bits`-wide LSB-first tile indices (`< num_mvs` copies a `4x4` block from `frame_prev` at `(bx + dx, by + dy)`; `>= num_mvs` copies codebook entry `code - num_mvs` from `raw_blocks` followed by `packed_blocks`).

---

## 6. `.FF` Audio Archives (`CAMPAIGN.FF`, `VOICEA..E.FF`, `MUSIC.FF`)

Simple flat indexed archive holding uncompressed PCM `.WAV` files:
- `+0x00`: `uint32_t count` (Little-Endian number of entries)
- `+0x04`: `count` packed 17-byte directory records:
  - `+0x00`: `uint32_t offset` (Little-Endian byte offset from start of `.FF` file)
  - `+0x04`: `char name[13]` (NUL-terminated 8.3 filename, e.g., `"CMP01B.WAV"`)
- Data begins immediately at `4 + count * 17` (`0x1AD` in `CAMPAIGN.FF`, `0x24DF` in `VOICEA.FF`, `0x9D` in `MUSIC.FF`).
- Entry `i` byte length = `(i + 1 < count ? entry[i + 1].offset : file_size) - entry[i].offset`.
- *Retail quirk:* `MUSIC.FF` entry `0` is an accidentally archived `FFCREATE.EXE` (`MZ...`); music tracks start at `"TRACK01.WAV"` (entries `1..8`). Loaders should filter by `.WAV` suffix or `"RIFF"` magic.

---

## 7. `.FRM` Sound Effect Banks (`FRONTFX.FRM`, `HULKFX.FRM`)

Zero-header concatenation of standard **RIFF WAVE** (`"RIFF" + u32 size + "WAVE"...`) uncompressed PCM sound effects:
- `FRONTFX.FRM` (`1,206 B`): 1 WAV clip.
- `HULKFX.FRM` (`851,912 B`): 44 WAV clips stored directly back-to-back (`next_offset = cur_offset + 8 + riff_size`).
