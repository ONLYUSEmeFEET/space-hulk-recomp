/*
 * sh_fastfile_tgv_orig.c – Milestone L5: 1:1 C99 Lift of HULKW95.EXE
 * FastFile (.FF), CODEX/RefPack/LZHUF, IFF/CCB/ILBM & TGV Video/ADPCM Decoders.
 */

#include "recomp/sh_fastfile_tgv_orig.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * 1. Exact FastFile (.FF) Archive Parser & Lookup (0x00401FE0..0x004022F0)
 * ============================================================================ */

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int ci_strcmp(const char *a, const char *b) {
    while (*a && *b) {
        int ca = toupper((unsigned char)*a++);
        int cb = toupper((unsigned char)*b++);
        if (ca != cb) return ca - cb;
    }
    return toupper((unsigned char)*a) - toupper((unsigned char)*b);
}

int sh_orig_ff_open_mem(const uint8_t *buf, size_t size, ShOrigFastFile *out) {
    if (!buf || size < 8 || !out) return -1;
    memset(out, 0, sizeof(*out));

    uint32_t count = rd_le32(buf);
    if (count == 0 || count > 8192u) return -1;

    /* EA FastFile layout: uint32 count + (count + 1) records of { uint32 offset; char name[13..16] } */
    size_t stride = 0;
    uint32_t first_off = rd_le32(buf + 4);
    if (first_off >= 4u + (count + 1u) * 17u && first_off <= size) {
        stride = 17;
    } else if (first_off >= 4u + (count + 1u) * 16u && first_off <= size) {
        stride = 16;
    } else if (first_off >= 4u + count * 17u && first_off <= size) {
        stride = 17;
    } else {
        return -1;
    }

    out->raw = (uint8_t *)malloc(size);
    if (!out->raw) return -1;
    memcpy(out->raw, buf, size);
    out->raw_size = size;

    out->entries = (ShOrigFastFileEntry *)calloc(count, sizeof(ShOrigFastFileEntry));
    if (!out->entries) {
        free(out->raw);
        out->raw = NULL;
        return -1;
    }
    out->count = count;

    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *rec = buf + 4u + i * stride;
        uint32_t off = rd_le32(rec);
        uint32_t next_off = (i + 1u < count) ? rd_le32(rec + stride) : (uint32_t)size;
        if (i + 1u == count && 4u + (count + 1u) * stride <= size) {
            uint32_t sentinel = rd_le32(buf + 4u + count * stride);
            if (sentinel >= off && sentinel <= size) next_off = sentinel;
        }
        size_t name_len = stride - 4;
        if (name_len > 15) name_len = 15;
        memcpy(out->entries[i].name, rec + 4, name_len);
        out->entries[i].name[name_len] = '\0';
        out->entries[i].offset = off;
        out->entries[i].size   = (next_off >= off && next_off <= size) ? (next_off - off) : 0u;
    }
    return 0;
}

void sh_orig_ff_close(ShOrigFastFile *ff) {
    if (!ff) return;
    free(ff->raw);
    free(ff->entries);
    memset(ff, 0, sizeof(*ff));
}

const ShOrigFastFileEntry *sh_orig_ff_find(const ShOrigFastFile *ff, const char *member_name) {
    if (!ff || !ff->entries || !member_name) return NULL;
    /* Binary search if sorted, fallback to linear scan for unsorted archives (0x00401FC0) */
    int lo = 0, hi = (int)ff->count - 1;
    while (lo <= hi) {
        int mid = lo + ((hi - lo) >> 1);
        int cmp = ci_strcmp(member_name, ff->entries[mid].name);
        if (cmp == 0) return &ff->entries[mid];
        if (cmp < 0) hi = mid - 1;
        else         lo = mid + 1;
    }
    for (uint32_t i = 0; i < ff->count; ++i) {
        if (ci_strcmp(member_name, ff->entries[i].name) == 0) {
            return &ff->entries[i];
        }
    }
    return NULL;
}

int sh_orig_ff_extract(const ShOrigFastFile *ff, const char *member_name,
                       const uint8_t **out_data, size_t *out_size) {
    const ShOrigFastFileEntry *e = sh_orig_ff_find(ff, member_name);
    if (!e || e->offset + e->size > ff->raw_size) return -1;
    if (out_data) *out_data = ff->raw + e->offset;
    if (out_size) *out_size = e->size;
    return 0;
}

/* ============================================================================
 * 2. EA CODEX / RefPack Decompressor (0x004054A0..0x004068C0) & LZHUF (0x004179B0)
 * ============================================================================ */

int sh_orig_codex_is_refpack(const uint8_t *src, size_t src_size) {
    if (!src || src_size < 5) return 0;
    return (src[0] == 0x10u || src[0] == 0x90u) && src[1] == 0xFBu;
}

int sh_orig_codex_decompress(const uint8_t *src, size_t src_size,
                             uint8_t **out_buf, size_t *out_size) {
    if (!src || src_size < 5 || !out_buf || !out_size) return -1;
    if (!sh_orig_codex_is_refpack(src, src_size)) return -1;

    size_t pos = 2;
    size_t uncomp_len = 0;
    if (src[0] & 0x80u) {
        if (src_size < 6) return -1;
        uncomp_len = ((size_t)src[pos] << 24) | ((size_t)src[pos + 1] << 16) |
                     ((size_t)src[pos + 2] << 8) | (size_t)src[pos + 3];
        pos += 4;
    } else {
        uncomp_len = ((size_t)src[pos] << 16) | ((size_t)src[pos + 1] << 8) | (size_t)src[pos + 2];
        pos += 3;
    }
    if (uncomp_len == 0 || uncomp_len > 32u * 1024u * 1024u) return -1;

    uint8_t *dst = (uint8_t *)malloc(uncomp_len);
    if (!dst) return -1;

    size_t dpos = 0;
    while (pos < src_size && dpos < uncomp_len) {
        uint8_t b0 = src[pos++];
        size_t proc = 0, copy_len = 0, copy_off = 0;

        if ((b0 & 0x80u) == 0) {
            if (pos >= src_size) break;
            uint8_t b1 = src[pos++];
            proc     = (size_t)(b0 & 0x03u);
            copy_len = (size_t)(((b0 & 0x1Cu) >> 2) + 3u);
            copy_off = (size_t)((((b0 & 0x60u) << 3) | b1) + 1u);
        } else if ((b0 & 0x40u) == 0) {
            if (pos + 1 >= src_size) break;
            uint8_t b1 = src[pos++];
            uint8_t b2 = src[pos++];
            proc     = (size_t)((b1 >> 6) & 0x03u);
            copy_len = (size_t)((b0 & 0x3Fu) + 4u);
            copy_off = (size_t)((((b1 & 0x3Fu) << 8) | b2) + 1u);
        } else if ((b0 & 0x20u) == 0) {
            if (pos + 2 >= src_size) break;
            uint8_t b1 = src[pos++];
            uint8_t b2 = src[pos++];
            uint8_t b3 = src[pos++];
            proc     = (size_t)(b0 & 0x03u);
            copy_len = (size_t)((((b0 & 0x0Cu) << 6) | b3) + 5u);
            copy_off = (size_t)((((b0 & 0x10u) << 12) | ((size_t)b1 << 8) | b2) + 1u);
        } else {
            proc = (size_t)(((b0 & 0x1Fu) + 1u) * 4u);
            if (proc > 112u) proc = (size_t)(b0 & 0x03u);
            if (pos + proc > src_size || dpos + proc > uncomp_len) break;
            memcpy(dst + dpos, src + pos, proc);
            pos  += proc;
            dpos += proc;
            if ((b0 & 0x1Fu) >= 28u) break; /* Stop code 0xFC..0xFF */
            continue;
        }

        if (pos + proc > src_size || dpos + proc > uncomp_len) break;
        if (proc > 0) {
            memcpy(dst + dpos, src + pos, proc);
            pos  += proc;
            dpos += proc;
        }
        if (copy_off == 0 || copy_off > dpos) break;
        for (size_t k = 0; k < copy_len && dpos < uncomp_len; ++k) {
            dst[dpos] = dst[dpos - copy_off];
            dpos++;
        }
    }

    *out_buf  = dst;
    *out_size = dpos;
    return 0;
}

int sh_orig_lzhuf_decompress(const uint8_t *src, size_t src_size,
                             uint8_t *dst, size_t dst_cap, size_t *out_size) {
    return sh_huff_decompress(src, src_size, dst, dst_cap, out_size);
}

/* ============================================================================
 * 3. Sprites_DecodeIlbmPlanar320x240 (0x004395EC)
 * ============================================================================ */

void sh_orig_decode_ilbm_planar_320x240(const uint8_t *planar_rows,
                                        uint32_t width, uint32_t height,
                                        uint32_t nplanes, uint8_t *out_pixels) {
    if (!planar_rows || !out_pixels || width == 0 || height == 0 || nplanes == 0) return;
    uint32_t row_bytes = ((width + 15u) >> 4) << 1;
    memset(out_pixels, 0, (size_t)width * (size_t)height);

    const uint8_t *src = planar_rows;
    for (uint32_t y = 0; y < height; ++y) {
        uint8_t *dst_row = out_pixels + (size_t)y * width;
        for (uint32_t p = 0; p < nplanes; ++p) {
            uint8_t bit_val = (uint8_t)(1u << (p & 7u));
            for (uint32_t b = 0; b < row_bytes; ++b) {
                uint8_t byte_in = *src++;
                if (byte_in == 0) continue;
                uint32_t base_x = b << 3;
                for (uint32_t bit = 0; bit < 8u; ++bit) {
                    uint32_t x = base_x + bit;
                    if (x < width && (byte_in & (0x80u >> bit))) {
                        dst_row[x] |= bit_val;
                    }
                }
            }
        }
    }
}

/* ============================================================================
 * 4. Exact Mono & Stereo 4-bit IMA ADPCM Decoders (0x00438304, 0x004383B5)
 * ============================================================================ */

static const int16_t k_ima_step_table[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

static const int8_t k_ima_index_adj[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

static inline int16_t ima_step_nibble(uint32_t nibble, int32_t *predictor, int32_t *step_idx) {
    int32_t idx  = *step_idx;
    if (idx < 0) idx = 0;
    if (idx > 88) idx = 88;
    int32_t step = k_ima_step_table[idx];
    int32_t diff = step >> 3;
    if (nibble & 1u) diff += step >> 2;
    if (nibble & 2u) diff += step >> 1;
    if (nibble & 4u) diff += step;
    if (nibble & 8u) diff = -diff;

    int32_t pred = *predictor + diff;
    if (pred > 32767)  pred = 32767;
    if (pred < -32768) pred = -32768;

    idx += k_ima_index_adj[nibble & 7u];
    if (idx < 0)  idx = 0;
    if (idx > 88) idx = 88;

    *predictor = pred;
    *step_idx  = idx;
    return (int16_t)pred;
}

/* Exact 1:1 lift of FUN_00438304 (high nibble first, then low nibble) */
void sh_orig_adpcm_decode_mono(uint32_t start_nibble, const uint8_t *src,
                               int16_t *dst, int sample_count,
                               int32_t *io_predictor, int32_t *io_step_idx) {
    if (!src || !dst || sample_count <= 0 || !io_predictor || !io_step_idx) return;
    int32_t pred = (int16_t)(*io_predictor);
    int32_t step = *io_step_idx;
    uint32_t nib_pos = start_nibble;
    uint32_t end_pos = start_nibble + (uint32_t)sample_count;

    while (nib_pos < end_pos) {
        uint32_t nib;
        if ((nib_pos & 1u) == 0u) {
            nib = (uint32_t)(*src >> 4);
        } else {
            nib = (uint32_t)(*src & 0x0Fu);
            src++;
        }
        *dst++ = ima_step_nibble(nib, &pred, &step);
        nib_pos++;
    }
    *io_predictor = pred;
    *io_step_idx  = step;
}

/* Exact 1:1 lift of FUN_004383B5 (Stereo interleaved IMA ADPCM) */
void sh_orig_adpcm_decode_stereo(uint32_t start_nibble, const uint8_t *src,
                                 int16_t *dst_interleaved, int frame_count,
                                 int32_t io_pred[2], int32_t io_step[2]) {
    if (!src || !dst_interleaved || frame_count <= 0) return;
    uint32_t nib_pos = start_nibble;
    for (int f = 0; f < frame_count; ++f) {
        for (int ch = 0; ch < 2; ++ch) {
            uint32_t nib;
            if ((nib_pos & 1u) == 0u) {
                nib = (uint32_t)(*src >> 4);
            } else {
                nib = (uint32_t)(*src & 0x0Fu);
                src++;
            }
            *dst_interleaved++ = ima_step_nibble(nib, &io_pred[ch], &io_step[ch]);
            nib_pos++;
        }
    }
}

/* ============================================================================
 * 5. EA TGV Video Stream Wrappers (0x00401000..0x00401F80, 0x00413DD0)
 * ============================================================================ */

int sh_orig_tgv_open_file(const char *path, ShTgvStream *out) {
    return sh_tgv_open_file(path, out);
}

int sh_orig_tgv_decode_chunk(ShTgvStream *s, size_t chunk_index) {
    return sh_tgv_decode_video_chunk(s, chunk_index);
}

void sh_orig_tgv_close(ShTgvStream *s) {
    sh_tgv_close(s);
}
