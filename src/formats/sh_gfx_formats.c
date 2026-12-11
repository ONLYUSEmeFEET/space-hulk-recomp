/*
 * sh_gfx_formats.c – Decoders for HULKDATA graphics & video assets:
 *   - .LBM (EA IFF ILBM 8-plane PackBits RLE)
 *   - .CCB / .CEL (PC 3DO-style CCB + PLUT + PDAT multi-frame sprites)
 *   - .BLC / .LUC / .BRT / .WHT / .SCN (8-bit palette lighting/blend LUTs)
 *   - .TGV (EA kVGT/fVGT + 1SNh/1SNd video stream & keyframe/inter-frame decoder)
 */

#include "sh_gfx_formats.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t rd_be16(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t rd_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  | ((uint32_t)p[3]);
}

static uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t *read_entire_file(const char *path, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
    long sz = ftell(fp);
    if (sz < 0) { fclose(fp); return NULL; }
    rewind(fp);
    uint8_t *buf = (uint8_t *)malloc(sz > 0 ? (size_t)sz : 1u);
    if (!buf) { fclose(fp); return NULL; }
    if (sz > 0 && fread(buf, 1, (size_t)sz, fp) != (size_t)sz) {
        free(buf);
        fclose(fp);
        return NULL;
    }
    fclose(fp);
    *out_len = (size_t)sz;
    return buf;
}

/* =========================================================================
 * 1. EA IFF ILBM (.LBM) Decoder
 * ========================================================================= */

int sh_lbm_decode_mem(const uint8_t *buf, size_t len, ShIndexedImage *out_img) {
    if (!buf || !out_img || len < 12) return -1;
    memset(out_img, 0, sizeof(*out_img));

    if (memcmp(buf, "FORM", 4) != 0) return -2;
    int is_pbm = (memcmp(buf + 8, "PBM ", 4) == 0);
    int is_ilbm = (memcmp(buf + 8, "ILBM", 4) == 0);
    if (!is_pbm && !is_ilbm) return -3;

    uint32_t w = 0, h = 0;
    uint8_t nplanes = 0, masking = 0, compression = 0;
    const uint8_t *body = NULL;
    size_t body_len = 0;

    size_t pos = 12;
    while (pos + 8 <= len) {
        const uint8_t *tag = buf + pos;
        uint32_t csz = rd_be32(buf + pos + 4);
        size_t data_off = pos + 8;
        if (csz > len - data_off) break;

        if (memcmp(tag, "BMHD", 4) == 0 && csz >= 11) {
            w           = rd_be16(buf + data_off + 0);
            h           = rd_be16(buf + data_off + 2);
            nplanes     = buf[data_off + 8];
            masking     = buf[data_off + 9];
            compression = buf[data_off + 10];
        } else if (memcmp(tag, "CMAP", 4) == 0) {
            size_t ncolors = csz / 3;
            if (ncolors > 256) ncolors = 256;
            for (size_t i = 0; i < ncolors; ++i) {
                out_img->palette.rgb[i][0] = buf[data_off + i * 3 + 0];
                out_img->palette.rgb[i][1] = buf[data_off + i * 3 + 1];
                out_img->palette.rgb[i][2] = buf[data_off + i * 3 + 2];
            }
            out_img->has_palette = 1;
        } else if (memcmp(tag, "BODY", 4) == 0) {
            body = buf + data_off;
            body_len = csz;
        }
        pos = data_off + csz + (csz & 1u);
    }

    if (!body || w == 0 || h == 0 || nplanes == 0 || nplanes > 8) return -4;

    uint8_t *pixels = (uint8_t *)calloc((size_t)w * (size_t)h, 1);
    if (!pixels) return -5;

    size_t plane_stride = ((w + 15u) / 16u) * 2u; /* Even byte width per bitplane */
    size_t planes_in_body = (size_t)nplanes + (masking == 1 ? 1u : 0u);
    size_t row_raw_bytes = is_pbm ? ((size_t)w + (w & 1u)) : (plane_stride * planes_in_body);

    uint8_t *row_buf = (uint8_t *)malloc(row_raw_bytes);
    if (!row_buf) {
        free(pixels);
        return -6;
    }

    size_t src_pos = 0;
    for (uint32_t y = 0; y < h; ++y) {
        if (compression == 0) {
            if (src_pos + row_raw_bytes > body_len) {
                free(row_buf); free(pixels); return -7;
            }
            memcpy(row_buf, body + src_pos, row_raw_bytes);
            src_pos += row_raw_bytes;
        } else if (compression == 1) {
            /* PackBits (ByteRun1) */
            size_t dst_pos = 0;
            while (dst_pos < row_raw_bytes && src_pos < body_len) {
                int8_t n = (int8_t)body[src_pos++];
                if (n >= 0) {
                    size_t cnt = (size_t)n + 1u;
                    if (src_pos + cnt > body_len || dst_pos + cnt > row_raw_bytes) {
                        free(row_buf); free(pixels); return -8;
                    }
                    memcpy(row_buf + dst_pos, body + src_pos, cnt);
                    src_pos += cnt;
                    dst_pos += cnt;
                } else if (n != -128) {
                    size_t cnt = (size_t)(1 - (int)n);
                    if (src_pos >= body_len || dst_pos + cnt > row_raw_bytes) {
                        free(row_buf); free(pixels); return -9;
                    }
                    uint8_t val = body[src_pos++];
                    memset(row_buf + dst_pos, val, cnt);
                    dst_pos += cnt;
                }
            }
            if (dst_pos != row_raw_bytes) {
                free(row_buf); free(pixels); return -10;
            }
        } else {
            free(row_buf); free(pixels); return -11;
        }

        uint8_t *dst_row = pixels + (size_t)y * (size_t)w;
        if (is_pbm) {
            memcpy(dst_row, row_buf, w);
        } else {
            for (uint8_t p = 0; p < nplanes; ++p) {
                const uint8_t *plane = row_buf + (size_t)p * plane_stride;
                uint8_t bit_val = (uint8_t)(1u << p);
                for (uint32_t x = 0; x < w; ++x) {
                    if ((plane[x >> 3] >> (7u - (x & 7u))) & 1u) {
                        dst_row[x] |= bit_val;
                    }
                }
            }
        }
    }

    free(row_buf);
    out_img->width  = w;
    out_img->height = h;
    out_img->pixels = pixels;
    return 0;
}

int sh_lbm_load_file(const char *path, ShIndexedImage *out_img) {
    size_t len = 0;
    uint8_t *buf = read_entire_file(path, &len);
    if (!buf) return -1;
    int rc = sh_lbm_decode_mem(buf, len, out_img);
    free(buf);
    return rc;
}

void sh_indexed_image_free(ShIndexedImage *img) {
    if (!img) return;
    free(img->pixels);
    memset(img, 0, sizeof(*img));
}

/* =========================================================================
 * 2. PC .CCB / .CEL Multi-Frame Sprite Decoder (matches 0x00416FB0)
 * ========================================================================= */

int sh_ccb_decode_mem(const uint8_t *buf, size_t len, ShCcbSpriteBank *out_bank) {
    if (!out_bank) return -1;
    memset(out_bank, 0, sizeof(*out_bank));

    /* Retail HULKDATA/CCB/BOLTER.CCB is a 0-byte stub: treat cleanly as 0 frames */
    if (len == 0) {
        return 0;
    }
    if (!buf || len < 8) return -2;

    /* Retail HULKDATA/CA/CLOSEA.CCB is an EA TGV ('kVGT') stream */
    if (memcmp(buf, "kVGT", 4) == 0 || memcmp(buf, "1SNh", 4) == 0) {
        out_bank->is_tgv_stream = 1;
        return 0;
    }

    /* Count CCB frames first (each chunk has BE size excluding 8-byte header) */
    size_t pos = 0;
    size_t frame_cnt = 0;
    while (pos + 8 <= len) {
        const uint8_t *tag = buf + pos;
        uint32_t csz = rd_be32(buf + pos + 4);
        if (csz > len - (pos + 8u)) return -3;
        if (memcmp(tag, "CCB ", 4) == 0) {
            frame_cnt++;
        }
        pos += 8u + (size_t)csz;
    }

    if (frame_cnt == 0) return -4;

    ShCcbFrame *frames = (ShCcbFrame *)calloc(frame_cnt, sizeof(ShCcbFrame));
    if (!frames) return -5;

    pos = 0;
    int cur = -1;
    while (pos + 8 <= len) {
        const uint8_t *tag = buf + pos;
        uint32_t csz = rd_be32(buf + pos + 4);
        if (csz > len - (pos + 8u)) {
            out_bank->frames = frames;
            out_bank->frame_count = frame_cnt;
            sh_ccb_bank_free(out_bank);
            return -3;
        }
        const uint8_t *pay = buf + pos + 8;

        if (memcmp(tag, "CCB ", 4) == 0) {
            cur++;
            if (csz < 84) {
                out_bank->frames = frames;
                out_bank->frame_count = frame_cnt;
                sh_ccb_bank_free(out_bank);
                return -6;
            }
            /* Verified offsets inside 84-byte CCB payload (file offsets 0x40, 0x4C, 0x58 -> pay+0x38, +0x44, +0x50) */
            frames[cur].width  = rd_le32(pay + 0x38);
            frames[cur].height = rd_le32(pay + 0x44);
            frames[cur].flags  = rd_le32(pay + 0x50);
            for (int i = 0; i < 256; ++i) {
                frames[cur].plut[i] = (uint8_t)i;
            }
        } else if (memcmp(tag, "PLUT", 4) == 0 && cur >= 0) {
            size_t copy_n = csz < 256u ? csz : 256u;
            memcpy(frames[cur].plut, pay, copy_n);
        } else if (memcmp(tag, "PDAT", 4) == 0 && cur >= 0) {
            uint64_t expected64 = (uint64_t)frames[cur].width * (uint64_t)frames[cur].height;
            if (expected64 == 0 || expected64 > (uint64_t)csz) {
                out_bank->frames = frames;
                out_bank->frame_count = frame_cnt;
                sh_ccb_bank_free(out_bank);
                return -7;
            }
            size_t expected = (size_t)expected64;
            free(frames[cur].pixels);
            frames[cur].pixels = (uint8_t *)malloc(expected);
            if (!frames[cur].pixels) {
                out_bank->frames = frames;
                out_bank->frame_count = frame_cnt;
                sh_ccb_bank_free(out_bank);
                return -8;
            }
            memcpy(frames[cur].pixels, pay, expected);
        }

        pos += 8u + csz;
    }

    out_bank->frames = frames;
    out_bank->frame_count = frame_cnt;
    return 0;
}

int sh_ccb_load_file(const char *path, ShCcbSpriteBank *out_bank) {
    size_t len = 0;
    uint8_t *buf = read_entire_file(path, &len);
    if (!buf) return -1;
    int rc = sh_ccb_decode_mem(buf, len, out_bank);
    free(buf);
    return rc;
}

void sh_ccb_bank_free(ShCcbSpriteBank *bank) {
    if (!bank) return;
    if (bank->frames) {
        for (size_t i = 0; i < bank->frame_count; ++i) {
            free(bank->frames[i].pixels);
        }
        free(bank->frames);
    }
    memset(bank, 0, sizeof(*bank));
}

/* =========================================================================
 * 3. Palette / Lighting LUTs (.BLC, .LUC, .BRT, .WHT, .SCN)
 * ========================================================================= */

int sh_pal_lut_load_file(const char *path, size_t expected_size, ShPalLut *out_lut) {
    if (!path || !out_lut) return -1;
    memset(out_lut, 0, sizeof(*out_lut));
    size_t len = 0;
    uint8_t *buf = read_entire_file(path, &len);
    if (!buf) return -2;
    if (expected_size != 0 && len != expected_size) {
        free(buf);
        return -3;
    }
    out_lut->data = buf;
    out_lut->size = len;
    return 0;
}

void sh_pal_lut_free(ShPalLut *lut) {
    if (!lut) return;
    free(lut->data);
    memset(lut, 0, sizeof(*lut));
}

/* =========================================================================
 * 4. EA .TGV Video Stream Reader & Keyframe/Inter-Frame Decoder
 * ========================================================================= */

/* EA RefPack / LZSS decompression used inside kVGT keyframes */
static int tgv_unpack_refpack(const uint8_t *src, size_t src_len,
                              uint8_t *dst, size_t dst_cap, size_t *out_len) {
    if (src_len < 5) return -1;
    uint8_t flags = src[0];
    uint8_t magic = src[1];
    if (magic != 0xFBu) return -2;

    size_t pos = 2;
    size_t unpacked_size = 0;
    if (flags & 0x80u) {
        if (pos + 4 > src_len) return -3;
        unpacked_size = rd_be32(src + pos);
        pos += 4;
    } else {
        if (pos + 3 > src_len) return -3;
        unpacked_size = ((size_t)src[pos] << 16) | ((size_t)src[pos + 1] << 8) | src[pos + 2];
        pos += 3;
    }
    if (unpacked_size > dst_cap) return -4;

    size_t out_pos = 0;
    while (pos < src_len && out_pos < unpacked_size) {
        uint8_t b0 = src[pos++];
        size_t lit = 0, copy_len = 0, copy_off = 0;
        int stop = 0;

        if (!(b0 & 0x80u)) {
            if (pos >= src_len) return -5;
            uint8_t b1 = src[pos++];
            lit      = b0 & 3u;
            copy_len = ((b0 & 0x1Cu) >> 2) + 3u;
            copy_off = (((size_t)(b0 & 0x60u) << 3) | b1) + 1u;
        } else if (!(b0 & 0x40u)) {
            if (pos + 2 > src_len) return -5;
            uint8_t b1 = src[pos++];
            uint8_t b2 = src[pos++];
            lit      = (b1 >> 6) & 3u;
            copy_len = (b0 & 0x3Fu) + 4u;
            copy_off = (((size_t)(b1 & 0x3Fu) << 8) | b2) + 1u;
        } else if (!(b0 & 0x20u)) {
            if (pos + 3 > src_len) return -5;
            uint8_t b1 = src[pos++];
            uint8_t b2 = src[pos++];
            uint8_t b3 = src[pos++];
            lit      = b0 & 3u;
            copy_len = (((size_t)(b0 & 0x0Cu) << 6) | b3) + 5u;
            copy_off = (((size_t)(b0 & 0x10u) << 12) | ((size_t)b1 << 8) | b2) + 1u;
        } else {
            lit = ((b0 & 0x1Fu) + 1u) * 4u;
            if (lit > 112u) {
                lit = b0 & 3u;
                stop = 1;
            }
        }

        if (lit > 0) {
            if (pos + lit > src_len || out_pos + lit > unpacked_size) return -6;
            memcpy(dst + out_pos, src + pos, lit);
            pos += lit;
            out_pos += lit;
        }
        if (copy_len > 0) {
            if (copy_off == 0 || copy_off > out_pos || out_pos + copy_len > unpacked_size) return -7;
            for (size_t i = 0; i < copy_len; ++i) {
                dst[out_pos] = dst[out_pos - copy_off];
                out_pos++;
            }
        }
        if (stop) break;
    }

    if (out_len) *out_len = out_pos;
    return (out_pos == unpacked_size) ? 0 : -8;
}

/* LSB-first bit reader matching EA eatgv.c (#define BITSTREAM_READER_LE) */
typedef struct BitReaderLe {
    const uint8_t *buf;
    size_t         len;
    size_t         bit_pos;
} BitReaderLe;

static uint32_t br_le_read_bits(BitReaderLe *br, int nbits) {
    uint32_t val = 0;
    for (int i = 0; i < nbits; ++i) {
        size_t bp = br->bit_pos >> 3;
        uint32_t bi = (uint32_t)(br->bit_pos & 7u);
        if (bp < br->len && ((br->buf[bp] >> bi) & 1u)) {
            val |= (1u << i);
        }
        br->bit_pos++;
    }
    return val;
}

static int32_t br_le_read_sbits(BitReaderLe *br, int nbits) {
    uint32_t u = br_le_read_bits(br, nbits);
    uint32_t sign = 1u << (nbits - 1);
    if (u & sign) {
        return (int32_t)(u | (~((1u << nbits) - 1u)));
    }
    return (int32_t)u;
}

int sh_tgv_open_file(const char *path, ShTgvStream *out_tgv) {
    if (!path || !out_tgv) return -1;
    memset(out_tgv, 0, sizeof(*out_tgv));

    size_t len = 0;
    uint8_t *buf = read_entire_file(path, &len);
    if (!buf || len < 16) {
        free(buf);
        return -2;
    }

    /* Pass 1: count chunks */
    size_t pos = 0;
    size_t cnt = 0;
    while (pos + 8 <= len) {
        uint32_t csz = rd_le32(buf + pos + 4);
        if (csz < 8 || csz > len - pos) break;
        cnt++;
        pos += csz;
    }
    if (cnt == 0) {
        free(buf);
        return -3;
    }

    ShTgvChunkInfo *chunks = (ShTgvChunkInfo *)calloc(cnt, sizeof(ShTgvChunkInfo));
    if (!chunks) {
        free(buf);
        return -4;
    }

    pos = 0;
    size_t idx = 0;
    while (pos + 8 <= len && idx < cnt) {
        uint32_t tag = rd_le32(buf + pos);
        uint32_t csz = rd_le32(buf + pos + 4);
        if (csz < 8 || csz > len - pos) break;

        chunks[idx].tag    = tag;
        chunks[idx].offset = pos;
        chunks[idx].size   = csz;

        const uint8_t *pay = buf + pos + 8;
        if (memcmp(buf + pos, "1SNh", 4) == 0 && csz >= 24 && memcmp(pay, "EACS", 4) == 0) {
            out_tgv->has_audio           = 1;
            out_tgv->audio_rate          = rd_le32(pay + 4);
            out_tgv->audio_bits_bytes    = pay[8];
            out_tgv->audio_channels      = pay[9];
            out_tgv->audio_compression   = pay[10];
            out_tgv->audio_total_samples = rd_le32(pay + 12);
        } else if (memcmp(buf + pos, "kVGT", 4) == 0 && csz >= 16 && out_tgv->width == 0) {
            out_tgv->width  = rd_le16(pay + 0);
            out_tgv->height = rd_le16(pay + 2);
        }

        idx++;
        pos += csz;
    }

    if (out_tgv->width == 0 || out_tgv->height == 0) {
        free(chunks);
        free(buf);
        memset(out_tgv, 0, sizeof(*out_tgv));
        return -5;
    }

    size_t frame_bytes = (size_t)out_tgv->width * (size_t)out_tgv->height;
    out_tgv->frame_cur  = (uint8_t *)calloc(frame_bytes, 1);
    out_tgv->frame_prev = (uint8_t *)calloc(frame_bytes, 1);
    if (!out_tgv->frame_cur || !out_tgv->frame_prev) {
        free(out_tgv->frame_cur);
        free(out_tgv->frame_prev);
        free(chunks);
        free(buf);
        memset(out_tgv, 0, sizeof(*out_tgv));
        return -6;
    }

    out_tgv->raw_data    = buf;
    out_tgv->raw_size    = len;
    out_tgv->chunks      = chunks;
    out_tgv->chunk_count = idx;
    return 0;
}

int sh_tgv_decode_video_chunk(ShTgvStream *tgv, size_t chunk_index) {
    if (!tgv || chunk_index >= tgv->chunk_count) return -1;
    const ShTgvChunkInfo *ci = &tgv->chunks[chunk_index];
    const uint8_t *chunk = tgv->raw_data + ci->offset;
    const uint8_t *pay   = chunk + 8;
    size_t pay_len       = ci->size - 8;
    size_t frame_bytes   = (size_t)tgv->width * (size_t)tgv->height;

    if (memcmp(chunk, "kVGT", 4) == 0) {
        if (pay_len < 12) return -2;
        uint16_t w         = rd_le16(pay + 0);
        uint16_t h         = rd_le16(pay + 2);
        uint16_t pal_start = rd_le16(pay + 4);
        uint16_t pal_count = rd_le16(pay + 6);
        if (w != tgv->width || h != tgv->height) return -3;

        /* 4-byte reserved/flags field at pay+8..pay+11 */
        size_t pal_off = 12;
        size_t pal_bytes = (size_t)pal_count * 3u;
        if (pal_off + pal_bytes > pay_len) return -4;

        for (uint16_t i = 0; i < pal_count; ++i) {
            uint32_t idx = (uint32_t)pal_start + i;
            if (idx < 256u) {
                tgv->palette.rgb[idx][0] = pay[pal_off + i * 3 + 0];
                tgv->palette.rgb[idx][1] = pay[pal_off + i * 3 + 1];
                tgv->palette.rgb[idx][2] = pay[pal_off + i * 3 + 2];
            }
        }

        const uint8_t *pix_src = pay + pal_off + pal_bytes;
        size_t pix_len = pay_len - (pal_off + pal_bytes);

        memcpy(tgv->frame_prev, tgv->frame_cur, frame_bytes);
        if (pix_len >= 2 && pix_src[1] == 0xFBu) {
            size_t out_n = 0;
            int rc = tgv_unpack_refpack(pix_src, pix_len, tgv->frame_cur, frame_bytes, &out_n);
            if (rc != 0) return -10 + rc;
        } else if (pix_len >= frame_bytes) {
            memcpy(tgv->frame_cur, pix_src, frame_bytes);
        } else {
            /* Some EA kVGT frames omit RefPack when frame is all-zero / unchanged */
            memset(tgv->frame_cur, 0, frame_bytes);
        }
        return 0;
    }

    if (memcmp(chunk, "fVGT", 4) == 0) {
        if (pay_len < 12) return -2;
        uint16_t num_mvs    = rd_le16(pay + 0);
        uint16_t num_raw    = rd_le16(pay + 2);
        uint16_t num_packed = rd_le16(pay + 4);
        uint16_t pack_bits  = rd_le16(pay + 6);
        /* 4-byte reserved at pay+8..pay+11 */
        if (pack_bits == 0 || pack_bits > 16) return -3;

        size_t mv_bytes     = (((size_t)num_mvs * 20u + 7u) / 8u + 3u) & ~(size_t)3u;
        size_t raw_bytes    = (size_t)num_raw * 16u;
        size_t packed_bytes = (size_t)num_packed * 8u;
        if (12u + mv_bytes + raw_bytes + packed_bytes > pay_len) return -4;

        /* Swap buffers: previous = old cur, pre-copy prev into cur so non-multiple-of-4 edges stay clean */
        uint8_t *tmp = tgv->frame_prev;
        tgv->frame_prev = tgv->frame_cur;
        tgv->frame_cur = tmp;
        memcpy(tgv->frame_cur, tgv->frame_prev, frame_bytes);

        size_t total_blocks = (size_t)num_raw + (size_t)num_packed;
        int32_t *mv_x = (int32_t *)calloc((size_t)num_mvs + 1u, sizeof(int32_t));
        int32_t *mv_y = (int32_t *)calloc((size_t)num_mvs + 1u, sizeof(int32_t));
        uint8_t *block_cb = (uint8_t *)calloc(total_blocks + 1u, 16u);
        if (!mv_x || !mv_y || !block_cb) {
            free(mv_x); free(mv_y); free(block_cb);
            return -5;
        }

        /* 1. Motion vector codebook (10-bit signed LE pairs, section 4-byte aligned) */
        BitReaderLe br_mv;
        br_mv.buf = pay + 12u;
        br_mv.len = pay_len - 12u;
        br_mv.bit_pos = 0;
        for (uint16_t i = 0; i < num_mvs; ++i) {
            mv_x[i] = br_le_read_sbits(&br_mv, 10);
            mv_y[i] = br_le_read_sbits(&br_mv, 10);
        }

        size_t off = 12u + mv_bytes;

        /* 2. Raw 4x4 pixel blocks (16 bytes each) */
        if (raw_bytes > 0) {
            memcpy(block_cb, pay + off, raw_bytes);
            off += raw_bytes;
        }

        /* 3. Packed 4x4 VQ blocks (4 palette indices + 16 2-bit LE indices stored at 15-j) */
        for (uint16_t i = 0; i < num_packed; ++i) {
            const uint8_t *bp = pay + off + (size_t)i * 8u;
            uint8_t *dst_blk = block_cb + ((size_t)num_raw + (size_t)i) * 16u;
            BitReaderLe br_p;
            br_p.buf = bp + 4u;
            br_p.len = 4u;
            br_p.bit_pos = 0;
            for (int j = 0; j < 16; ++j) {
                dst_blk[15 - j] = bp[br_le_read_bits(&br_p, 2)];
            }
        }
        off += packed_bytes;

        /* 4. Frame 4x4 block index map (pack_bits LE per block) */
        BitReaderLe br_idx;
        br_idx.buf = pay + off;
        br_idx.len = pay_len - off;
        br_idx.bit_pos = 0;

        uint32_t bw = tgv->width / 4u;
        uint32_t bh = tgv->height / 4u;
        for (uint32_t by = 0; by < bh; ++by) {
            for (uint32_t bx = 0; bx < bw; ++bx) {
                uint32_t code = br_le_read_bits(&br_idx, (int)pack_bits);
                uint32_t px = bx * 4u;
                uint32_t py = by * 4u;
                if (code < num_mvs) {
                    int32_t sx = (int32_t)px + mv_x[code];
                    int32_t sy = (int32_t)py + mv_y[code];
                    for (uint32_t ry = 0; ry < 4u; ++ry) {
                        for (uint32_t rx = 0; rx < 4u; ++rx) {
                            int32_t fx = sx + (int32_t)rx;
                            int32_t fy = sy + (int32_t)ry;
                            uint8_t pix = 0;
                            if (fx >= 0 && fx < tgv->width && fy >= 0 && fy < tgv->height) {
                                pix = tgv->frame_prev[(size_t)fy * tgv->width + (size_t)fx];
                            }
                            tgv->frame_cur[(size_t)(py + ry) * tgv->width + (px + rx)] = pix;
                        }
                    }
                } else {
                    size_t bidx = (size_t)(code - num_mvs);
                    if (bidx < total_blocks) {
                        const uint8_t *blk = block_cb + bidx * 16u;
                        for (uint32_t ry = 0; ry < 4u; ++ry) {
                            memcpy(&tgv->frame_cur[(size_t)(py + ry) * tgv->width + px], blk + ry * 4u, 4u);
                        }
                    }
                }
            }
        }

        free(mv_x);
        free(mv_y);
        free(block_cb);
        return 0;
    }

    return 1; /* Non-video chunk (e.g., 1SNh / 1SNd) */
}

void sh_tgv_close(ShTgvStream *tgv) {
    if (!tgv) return;
    free(tgv->frame_cur);
    free(tgv->frame_prev);
    free(tgv->chunks);
    free(tgv->raw_data);
    memset(tgv, 0, sizeof(*tgv));
}

/* Standard IMA ADPCM tables for EA EACS 1SNd stereo audio chunks */
static const int8_t s_ima_index_tbl[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8
};

static const int16_t s_ima_step_tbl[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
    34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
    157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
    3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

static int16_t ima_decode_nibble(uint8_t nib, int32_t *pred, int32_t *step_idx) {
    int32_t step = s_ima_step_tbl[*step_idx];
    int32_t diff = step >> 3;
    if (nib & 1u) diff += step >> 2;
    if (nib & 2u) diff += step >> 1;
    if (nib & 4u) diff += step;
    if (nib & 8u) *pred -= diff;
    else          *pred += diff;
    if (*pred >  32767) *pred =  32767;
    if (*pred < -32768) *pred = -32768;
    *step_idx += s_ima_index_tbl[nib & 0x0Fu];
    if (*step_idx < 0)  *step_idx = 0;
    if (*step_idx > 88) *step_idx = 88;
    return (int16_t)*pred;
}

int sh_tgv_decode_all_audio(ShTgvStream *tgv, int16_t **out_pcm, uint32_t *out_frames, uint32_t *out_rate) {
    if (!tgv || !out_pcm || !out_frames || !out_rate) return -1;
    *out_pcm = NULL;
    *out_frames = 0;
    *out_rate = tgv->audio_rate;
    if (!tgv->has_audio || tgv->audio_rate == 0) return 1;

    /* Count total output sample frames across all 1SNd chunks */
    size_t total_payload = 0;
    for (size_t i = 0; i < tgv->chunk_count; ++i) {
        const uint8_t *ch = tgv->raw_data + tgv->chunks[i].offset;
        if (memcmp(ch, "1SNd", 4) == 0 && tgv->chunks[i].size > 8) {
            total_payload += (tgv->chunks[i].size - 8u);
        }
    }
    if (total_payload == 0) return 1;

    int ch_cnt = (tgv->audio_channels == 2) ? 2 : 1;
    size_t max_frames = (tgv->audio_compression == 2) ? (total_payload * 2u / (size_t)ch_cnt) : (total_payload / (size_t)(ch_cnt * 2));
    int16_t *pcm = (int16_t *)calloc((max_frames + 16u) * 2u, sizeof(int16_t));
    if (!pcm) return -2;

    tgv->adpcm_pred[0] = tgv->adpcm_pred[1] = 0;
    tgv->adpcm_step[0] = tgv->adpcm_step[1] = 0;

    size_t out_f = 0;
    for (size_t i = 0; i < tgv->chunk_count; ++i) {
        const uint8_t *ch = tgv->raw_data + tgv->chunks[i].offset;
        if (memcmp(ch, "1SNd", 4) != 0 || tgv->chunks[i].size <= 8) continue;
        const uint8_t *pay = ch + 8;
        size_t plen = tgv->chunks[i].size - 8u;

        if (tgv->audio_compression == 2) {
            if (ch_cnt == 2) {
                /* EACS stereo IMA: high nibble = left, low nibble = right */
                for (size_t k = 0; k < plen && out_f < max_frames; ++k) {
                    uint8_t b = pay[k];
                    pcm[out_f * 2u + 0u] = ima_decode_nibble((uint8_t)((b >> 4) & 0x0Fu), &tgv->adpcm_pred[0], &tgv->adpcm_step[0]);
                    pcm[out_f * 2u + 1u] = ima_decode_nibble((uint8_t)(b & 0x0Fu), &tgv->adpcm_pred[1], &tgv->adpcm_step[1]);
                    out_f++;
                }
            } else {
                for (size_t k = 0; k < plen && out_f + 1u < max_frames; ++k) {
                    uint8_t b = pay[k];
                    int16_t s0 = ima_decode_nibble((uint8_t)((b >> 4) & 0x0Fu), &tgv->adpcm_pred[0], &tgv->adpcm_step[0]);
                    int16_t s1 = ima_decode_nibble((uint8_t)(b & 0x0Fu), &tgv->adpcm_pred[0], &tgv->adpcm_step[0]);
                    pcm[out_f * 2u + 0u] = pcm[out_f * 2u + 1u] = s0; out_f++;
                    pcm[out_f * 2u + 0u] = pcm[out_f * 2u + 1u] = s1; out_f++;
                }
            }
        } else {
            /* Uncompressed S16 PCM fallback */
            size_t step = (size_t)ch_cnt * 2u;
            for (size_t k = 0; k + step <= plen && out_f < max_frames; k += step) {
                int16_t l = (int16_t)rd_le16(pay + k);
                int16_t r = (ch_cnt == 2) ? (int16_t)rd_le16(pay + k + 2) : l;
                pcm[out_f * 2u + 0u] = l;
                pcm[out_f * 2u + 1u] = r;
                out_f++;
            }
        }
    }

    *out_pcm = pcm;
    *out_frames = (uint32_t)out_f;
    *out_rate = tgv->audio_rate;
    return 0;
}
