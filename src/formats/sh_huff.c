/*
 * sh_huff.c – Exact C99 port of HULKW95.EXE HUFF / LZHUF decompressor
 *             (0x00416F30 chunk indexer, 0x004179B0..0x00417F5F LZHUF decoder).
 */

#include "sh_huff.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LZHUF_N         4096
#define LZHUF_F         60
#define LZHUF_THRESHOLD 2
#define LZHUF_N_CHAR    (256 - LZHUF_THRESHOLD + LZHUF_F) /* 314 = 0x13A */
#define LZHUF_T         (LZHUF_N_CHAR * 2 - 1)             /* 627 = 0x273 */
#define LZHUF_R         (LZHUF_T - 1)                      /* 626 = 0x272 */
#define LZHUF_MAX_FREQ  0x8000u

/* Exact tables from HULKW95.EXE VA 0x0045DF58 (d_code) & 0x0045E058 (d_len) */
static const uint8_t s_d_code[256] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02,
    0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
    0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05,
    0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07,
    0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09,
    0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0B, 0x0B, 0x0B, 0x0B, 0x0B, 0x0B, 0x0B, 0x0B,
    0x0C, 0x0C, 0x0C, 0x0C, 0x0D, 0x0D, 0x0D, 0x0D, 0x0E, 0x0E, 0x0E, 0x0E, 0x0F, 0x0F, 0x0F, 0x0F,
    0x10, 0x10, 0x10, 0x10, 0x11, 0x11, 0x11, 0x11, 0x12, 0x12, 0x12, 0x12, 0x13, 0x13, 0x13, 0x13,
    0x14, 0x14, 0x14, 0x14, 0x15, 0x15, 0x15, 0x15, 0x16, 0x16, 0x16, 0x16, 0x17, 0x17, 0x17, 0x17,
    0x18, 0x18, 0x19, 0x19, 0x1A, 0x1A, 0x1B, 0x1B, 0x1C, 0x1C, 0x1D, 0x1D, 0x1E, 0x1E, 0x1F, 0x1F,
    0x20, 0x20, 0x21, 0x21, 0x22, 0x22, 0x23, 0x23, 0x24, 0x24, 0x25, 0x25, 0x26, 0x26, 0x27, 0x27,
    0x28, 0x28, 0x29, 0x29, 0x2A, 0x2A, 0x2B, 0x2B, 0x2C, 0x2C, 0x2D, 0x2D, 0x2E, 0x2E, 0x2F, 0x2F,
    0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F
};

static const uint8_t s_d_len[256] = {
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8
};

typedef struct LzhufState {
    const uint8_t *src;
    size_t         src_len;
    size_t         src_pos;
    uint32_t       getbuf;
    uint8_t        getlen;
    uint32_t       freq[LZHUF_T + 1];
    int32_t        prnt[LZHUF_T + LZHUF_N_CHAR];
    int32_t        son[LZHUF_T];
    uint8_t        text_buf[LZHUF_N + LZHUF_F - 1];
} LzhufState;

static inline uint32_t lzhuf_read_u8(LzhufState *st) {
    if (st->src_pos >= st->src_len) {
        return 0;
    }
    return st->src[st->src_pos++];
}

/* 0x00417C40 */
static uint32_t lzhuf_get_bit(LzhufState *st) {
    while (st->getlen <= 8) {
        uint32_t b = lzhuf_read_u8(st);
        st->getbuf |= b << (8 - st->getlen);
        st->getlen = (uint8_t)(st->getlen + 8);
    }
    uint32_t bit = (st->getbuf & 0x8000u) >> 15;
    st->getbuf = (st->getbuf << 1) & 0xFFFFu;
    st->getlen--;
    return bit;
}

/* 0x00417CB0 */
static uint32_t lzhuf_get_byte(LzhufState *st) {
    while (st->getlen <= 8) {
        uint32_t b = lzhuf_read_u8(st);
        st->getbuf |= b << (8 - st->getlen);
        st->getlen = (uint8_t)(st->getlen + 8);
    }
    uint32_t byte_val = (st->getbuf >> 8) & 0xFFu;
    st->getbuf = (st->getbuf << 8) & 0xFFFFu;
    st->getlen = (uint8_t)(st->getlen - 8);
    return byte_val;
}

/* 0x004179B0 */
static void lzhuf_start_huff(LzhufState *st) {
    for (int i = 0; i < LZHUF_N_CHAR; ++i) {
        st->freq[i] = 1;
        st->son[i]  = i + LZHUF_T;
        st->prnt[i + LZHUF_T] = i;
    }
    int i = 0;
    int j = LZHUF_N_CHAR;
    while (j <= LZHUF_R) {
        st->freq[j] = st->freq[i] + st->freq[i + 1];
        st->son[j]  = i;
        st->prnt[i] = st->prnt[i + 1] = j;
        i += 2;
        j++;
    }
    st->freq[LZHUF_T] = 0xFFFFFFFFu;
    st->prnt[LZHUF_R] = 0;
}

/* 0x00417A40 */
static void lzhuf_reconst(LzhufState *st) {
    int j = 0;
    for (int i = 0; i < LZHUF_T; ++i) {
        if (st->son[i] >= LZHUF_T) {
            st->freq[j] = (st->freq[i] + 1) >> 1;
            st->son[j]  = st->son[i];
            j++;
        }
    }
    for (int i = 0, jj = LZHUF_N_CHAR; jj < LZHUF_T; i += 2, jj++) {
        int k = i + 1;
        uint32_t f = st->freq[jj] = st->freq[i] + st->freq[k];
        for (k = jj - 1; f < st->freq[k]; k--) {
        }
        k++;
        size_t move_cnt = (size_t)(jj - k);
        memmove(&st->freq[k + 1], &st->freq[k], move_cnt * sizeof(st->freq[0]));
        st->freq[k] = f;
        memmove(&st->son[k + 1], &st->son[k], move_cnt * sizeof(st->son[0]));
        st->son[k] = i;
    }
    for (int i = 0; i < LZHUF_T; ++i) {
        int k = st->son[i];
        if (k >= LZHUF_T) {
            st->prnt[k] = i;
        } else {
            st->prnt[k] = st->prnt[k + 1] = i;
        }
    }
}

/* 0x00417B70 */
static void lzhuf_update(LzhufState *st, int c) {
    if (st->freq[LZHUF_R] == LZHUF_MAX_FREQ) {
        lzhuf_reconst(st);
    }
    c = st->prnt[c + LZHUF_T];
    do {
        uint32_t k = ++st->freq[c];
        int l = c + 1;
        if (k > st->freq[l]) {
            while (k > st->freq[++l]) {
            }
            l--;
            st->freq[c] = st->freq[l];
            st->freq[l] = k;

            int i = st->son[c];
            st->prnt[i] = l;
            if (i < LZHUF_T) {
                st->prnt[i + 1] = l;
            }
            int j = st->son[l];
            st->son[l] = i;

            st->prnt[j] = c;
            if (j < LZHUF_T) {
                st->prnt[j + 1] = c;
            }
            st->son[c] = j;
            c = l;
        }
        c = st->prnt[c];
    } while (c != 0);
}

/* 0x00417D20 */
static int lzhuf_decode_char(LzhufState *st) {
    int c = st->son[LZHUF_R];
    while (c < LZHUF_T) {
        c += (int)lzhuf_get_bit(st);
        c = st->son[c];
    }
    c -= LZHUF_T;
    lzhuf_update(st, c);
    return c;
}

/* 0x00417D60 */
static uint32_t lzhuf_decode_position(LzhufState *st) {
    uint32_t i = lzhuf_get_byte(st);
    uint32_t c = (uint32_t)s_d_code[i] << 6;
    uint32_t j = (uint32_t)s_d_len[i] - 2u;
    while (j--) {
        i = (i << 1) | lzhuf_get_bit(st);
    }
    return c | (i & 0x3Fu);
}

/* 0x00417F20 / 0x00417DB0 */
int sh_huff_decompress(const uint8_t *src, size_t src_len,
                       uint8_t *dst, size_t dst_cap, size_t *out_size) {
    if (!src || !dst || src_len < 4) {
        return -1;
    }

    /* 0x00417EB0 reads 4-byte Big-Endian unpacked size */
    uint32_t textsize = ((uint32_t)src[0] << 24) |
                        ((uint32_t)src[1] << 16) |
                        ((uint32_t)src[2] << 8)  |
                        ((uint32_t)src[3]);
    if (textsize > dst_cap) {
        return -2;
    }
    if (textsize == 0) {
        if (out_size) *out_size = 0;
        return 0;
    }

    LzhufState *st = (LzhufState *)calloc(1, sizeof(LzhufState));
    if (!st) {
        return -3;
    }
    st->src     = src;
    st->src_len = src_len;
    st->src_pos = 4;

    lzhuf_start_huff(st);
    memset(st->text_buf, ' ', LZHUF_N - LZHUF_F);

    uint32_t r     = LZHUF_N - LZHUF_F; /* 0xFC4 */
    uint32_t count = 0;

    while (count < textsize) {
        int c = lzhuf_decode_char(st);
        if (c < 256) {
            dst[count++] = (uint8_t)c;
            st->text_buf[r++] = (uint8_t)c;
            r &= (LZHUF_N - 1);
        } else {
            uint32_t i = (r - lzhuf_decode_position(st) - 1u) & (LZHUF_N - 1u);
            int j = c - 255 + LZHUF_THRESHOLD;
            for (int k = 0; k < j && count < textsize; ++k) {
                uint8_t b = st->text_buf[(i + (uint32_t)k) & (LZHUF_N - 1u)];
                dst[count++] = b;
                st->text_buf[r++] = b;
                r &= (LZHUF_N - 1u);
            }
        }
    }

    free(st);
    if (out_size) {
        *out_size = textsize;
    }
    return 0;
}

static uint32_t read_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  | ((uint32_t)p[3]);
}

/* 0x00416F30 */
int sh_huff_archive_load_file(const char *path, ShHuffArchive *out_arch) {
    if (!path || !out_arch) {
        return -1;
    }
    memset(out_arch, 0, sizeof(*out_arch));

    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return -2;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return -3;
    }
    long sz = ftell(fp);
    if (sz <= 0) {
        fclose(fp);
        return -4;
    }
    rewind(fp);

    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) {
        fclose(fp);
        return -5;
    }
    if (fread(buf, 1, (size_t)sz, fp) != (size_t)sz) {
        free(buf);
        fclose(fp);
        return -6;
    }
    fclose(fp);

    /* First pass: count valid "HUFF" chunks */
    size_t pos = 0;
    size_t cnt = 0;
    while (pos + 12 <= (size_t)sz) {
        uint32_t tag = read_be32(buf + pos);
        uint32_t csz = read_be32(buf + pos + 4);
        if (csz < 12 || csz > (size_t)sz - pos) {
            break;
        }
        if (tag == 0x48554646u) { /* 'HUFF' */
            cnt++;
        }
        pos += csz;
    }

    ShHuffChunk *chunks = (ShHuffChunk *)calloc(cnt ? cnt : 1, sizeof(ShHuffChunk));
    if (!chunks) {
        free(buf);
        return -7;
    }

    pos = 0;
    size_t idx = 0;
    while (pos + 12 <= (size_t)sz && idx < cnt) {
        uint32_t tag = read_be32(buf + pos);
        uint32_t csz = read_be32(buf + pos + 4);
        if (csz < 12 || csz > (size_t)sz - pos) {
            break;
        }
        if (tag == 0x48554646u) {
            chunks[idx].compressed      = buf + pos + 8;
            chunks[idx].compressed_size = csz - 8;
            chunks[idx].unpacked_size   = read_be32(buf + pos + 8);
            idx++;
        }
        pos += csz;
    }

    out_arch->raw_data    = buf;
    out_arch->raw_size    = (size_t)sz;
    out_arch->chunks      = chunks;
    out_arch->chunk_count = idx;
    return 0;
}

void sh_huff_archive_free(ShHuffArchive *arch) {
    if (!arch) {
        return;
    }
    free(arch->chunks);
    free(arch->raw_data);
    memset(arch, 0, sizeof(*arch));
}
