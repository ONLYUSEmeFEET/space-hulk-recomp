/*
 * sh_fastfile_tgv_orig.h – Milestone L5: 1:1 C99 Lift of HULKW95.EXE
 * FastFile (.FF), CODEX/RefPack/LZHUF, IFF/CCB/ILBM & TGV Video/ADPCM Decoders.
 *
 * Lifted function families:
 *   - FastFile (.FF) header + binary search + member extraction (0x00401FE0..0x004022F0)
 *   - EA CODEX / RefPack / LZHUF adaptive Huffman + 4 KB LZSS (0x004054A0..0x004068C0, 0x004179B0)
 *   - IFF/CCB chunk loader & ILBM 320x240 8-plane planar decoder (0x00416D70, 0x004395EC)
 *   - EA TGV ('TGVk'/'TGVf') codebook video + ring-buffer parser (0x00401000..0x00401F80, 0x00413DD0)
 *   - Mono & Stereo 4-bit IMA ADPCM decoders (0x00438304, 0x004383B5)
 */

#ifndef SH_FASTFILE_TGV_ORIG_H
#define SH_FASTFILE_TGV_ORIG_H

#include "formats/sh_audio_formats.h"
#include "formats/sh_gfx_formats.h"
#include "formats/sh_huff.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Exact HULKW95.EXE FastFile (.FF) member descriptor (0x00401FE0) */
typedef struct ShOrigFastFileEntry {
    char     name[16];
    uint32_t offset;
    uint32_t size;
} ShOrigFastFileEntry;

typedef struct ShOrigFastFile {
    uint8_t             *raw;
    size_t               raw_size;
    ShOrigFastFileEntry *entries;
    uint32_t             count;
} ShOrigFastFile;

/* 1:1 FastFile (.FF) archive parser & case-insensitive lookup (0x00401FE0..0x004022F0) */
int  sh_orig_ff_open_mem(const uint8_t *buf, size_t size, ShOrigFastFile *out);
void sh_orig_ff_close(ShOrigFastFile *ff);
const ShOrigFastFileEntry *sh_orig_ff_find(const ShOrigFastFile *ff, const char *member_name);
int  sh_orig_ff_extract(const ShOrigFastFile *ff, const char *member_name,
                        const uint8_t **out_data, size_t *out_size);

/* 1:1 EA RefPack / CODEX decompressor (0x004054A0..0x004068C0) */
int  sh_orig_codex_is_refpack(const uint8_t *src, size_t src_size);
int  sh_orig_codex_decompress(const uint8_t *src, size_t src_size,
                              uint8_t **out_buf, size_t *out_size);

/* 1:1 LZHUF adaptive Huffman + 4 KB LZSS decompressor (0x004179B0..0x00417F20) */
int  sh_orig_lzhuf_decompress(const uint8_t *src, size_t src_size,
                              uint8_t *dst, size_t dst_cap, size_t *out_size);

/* 1:1 Sprites_DecodeIlbmPlanar320x240 (0x004395EC) */
void sh_orig_decode_ilbm_planar_320x240(const uint8_t *planar_rows,
                                        uint32_t width, uint32_t height,
                                        uint32_t nplanes, uint8_t *out_pixels);

/* 1:1 Mono & Stereo 4-bit IMA ADPCM decoders (0x00438304, 0x004383B5) */
void sh_orig_adpcm_decode_mono(uint32_t start_nibble, const uint8_t *src,
                               int16_t *dst, int sample_count,
                               int32_t *io_predictor, int32_t *io_step_idx);
void sh_orig_adpcm_decode_stereo(uint32_t start_nibble, const uint8_t *src,
                                 int16_t *dst_interleaved, int frame_count,
                                 int32_t io_pred[2], int32_t io_step[2]);

/* 1:1 TGV stream open/step/close wrappers (0x00401000..0x00401F80, 0x00413DD0) */
int  sh_orig_tgv_open_file(const char *path, ShTgvStream *out);
int  sh_orig_tgv_decode_chunk(ShTgvStream *s, size_t chunk_index);
void sh_orig_tgv_close(ShTgvStream *s);

#ifdef __cplusplus
}
#endif

#endif /* SH_FASTFILE_TGV_ORIG_H */
