/*
 * enh_texcache.c - OpenGL 3.3 Core cel texture cache & per-frame PLUT atlas.
 */
#include "enh/enh_texcache.h"
#include "host/hostlog.h"

#include <stdlib.h>
#include <string.h>

#define TEX_CACHE_CAP 1024
#define PLUT_MAX_ROWS 256

typedef struct TexEntry {
    uintptr_t pdat;
    int       w;
    int       h;
    int       pitch;
    int       bpp;
    uint32_t  content_hash;
    GLuint    tex;
    uint32_t  last_frame;
} TexEntry;

static TexEntry s_entries[TEX_CACHE_CAP];
static int      s_count;
static uint32_t s_frame_gen;

static GLuint         s_plut_tex;
static const uint8_t *s_plut_ptrs[PLUT_MAX_ROWS];
static uint8_t        s_plut_data[PLUT_MAX_ROWS * 256];
static int            s_plut_count;

/* Fast sample hash so in-place animated or reused cel buffers auto-refresh if modified. */
static uint32_t quick_cel_hash(const uint8_t *p, int w, int h, int pitch, int bpp) {
    uint32_t hv = 2166136261u;
    int bytes_per_row = (bpp >= 8) ? w : ((w * bpp + 7) >> 3);
    if (bytes_per_row <= 0 || h <= 0) return hv;
    int step_y = (h > 8) ? (h >> 3) : 1;
    int step_x = (bytes_per_row > 8) ? (bytes_per_row >> 3) : 1;
    for (int y = 0; y < h; y += step_y) {
        const uint8_t *row = p + (size_t)y * (size_t)pitch;
        for (int x = 0; x < bytes_per_row; x += step_x) {
            hv ^= row[x];
            hv *= 16777619u;
        }
    }
    /* Always include last pixel too. */
    hv ^= p[(size_t)(h - 1) * (size_t)pitch + (size_t)(bytes_per_row - 1)];
    hv *= 16777619u;
    return hv;
}

static void unpack_cel_to_r8(const uint8_t *src, int w, int h, int pitch, int bpp, uint8_t *dst) {
    if (bpp >= 8) {
        for (int y = 0; y < h; ++y) {
            memcpy(dst + (size_t)y * (size_t)w, src + (size_t)y * (size_t)pitch, (size_t)w);
        }
        return;
    }
    uint32_t mask = (1u << bpp) - 1u;
    for (int y = 0; y < h; ++y) {
        const uint8_t *row = src + (size_t)y * (size_t)pitch;
        uint8_t *out = dst + (size_t)y * (size_t)w;
        uint32_t bit_pos = 0;
        for (int x = 0; x < w; ++x) {
            uint32_t byte_off = bit_pos >> 3;
            uint32_t bit_off  = bit_pos & 7u;
            uint32_t word = (uint32_t)row[byte_off] | ((uint32_t)row[byte_off + 1] << 8);
            out[x] = (uint8_t)((word >> bit_off) & mask);
            bit_pos += (uint32_t)bpp;
        }
    }
}

void enh_texcache_init(void) {
    if (!s_plut_tex) {
        glGenTextures(1, &s_plut_tex);
        glBindTexture(GL_TEXTURE_2D, s_plut_tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 256, PLUT_MAX_ROWS, 0, GL_RED, GL_UNSIGNED_BYTE, NULL);
    }
}

void enh_texcache_clear(void) {
    for (int i = 0; i < s_count; ++i) {
        if (s_entries[i].tex) {
            glDeleteTextures(1, &s_entries[i].tex);
        }
    }
    s_count = 0;
    s_frame_gen = 0;
}

void enh_texcache_shutdown(void) {
    enh_texcache_clear();
    if (s_plut_tex) {
        glDeleteTextures(1, &s_plut_tex);
        s_plut_tex = 0;
    }
}

GLuint enh_texcache_get(const uint8_t *pdat, int w, int h, int pitch, int bpp) {
    return enh_texcache_get_ex(pdat, w, h, pitch, bpp, 0);
}

GLuint enh_texcache_get_ex(const uint8_t *pdat, int w, int h, int pitch, int bpp, int force_upload) {
    if (!pdat || w <= 0 || h <= 0 || w > 1024 || h > 1024 || pitch <= 0) return 0;
    uintptr_t key = (uintptr_t)pdat;
    uint32_t chash = force_upload ? 0u : quick_cel_hash(pdat, w, h, pitch, bpp);

    for (int i = 0; i < s_count; ++i) {
        TexEntry *e = &s_entries[i];
        if (e->pdat == key && e->w == w && e->h == h && e->pitch == pitch && e->bpp == bpp) {
            e->last_frame = s_frame_gen;
            if (force_upload || e->content_hash != chash) {
                uint8_t *tmp = (uint8_t *)malloc((size_t)w * (size_t)h);
                if (tmp) {
                    unpack_cel_to_r8(pdat, w, h, pitch, bpp, tmp);
                    g_gl.ActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, e->tex);
                    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
                    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RED, GL_UNSIGNED_BYTE, tmp);
                    free(tmp);
                    e->content_hash = chash;
                }
            }
            return e->tex;
        }
    }

    int slot = s_count;
    if (slot >= TEX_CACHE_CAP) {
        /* Evict oldest entry */
        int oldest = 0;
        for (int i = 1; i < s_count; ++i) {
            if (s_entries[i].last_frame < s_entries[oldest].last_frame) oldest = i;
        }
        if (s_entries[oldest].tex) glDeleteTextures(1, &s_entries[oldest].tex);
        slot = oldest;
    } else {
        s_count++;
    }

    uint8_t *tmp = (uint8_t *)malloc((size_t)w * (size_t)h);
    if (!tmp) return 0;
    unpack_cel_to_r8(pdat, w, h, pitch, bpp, tmp);

    GLuint tex = 0;
    glGenTextures(1, &tex);
    g_gl.ActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, tmp);
    free(tmp);

    TexEntry *e = &s_entries[slot];
    e->pdat = key;
    e->w = w;
    e->h = h;
    e->pitch = pitch;
    e->bpp = bpp;
    e->content_hash = chash;
    e->tex = tex;
    e->last_frame = s_frame_gen;
    return tex;
}

void enh_plut_begin_frame(void) {
    s_frame_gen++;
    s_plut_count = 0;
}

int enh_plut_intern(const uint8_t *plut) {
    if (!plut) {
        /* Identity PLUT at slot 0 if needed */
        for (int i = 0; i < s_plut_count; ++i) {
            if (s_plut_ptrs[i] == NULL) return i;
        }
        if (s_plut_count >= PLUT_MAX_ROWS) return 0;
        int row = s_plut_count++;
        s_plut_ptrs[row] = NULL;
        uint8_t *dst = s_plut_data + row * 256;
        for (int j = 0; j < 256; ++j) dst[j] = (uint8_t)j;
        return row;
    }
    for (int i = 0; i < s_plut_count; ++i) {
        if (s_plut_ptrs[i] == plut) return i;
    }
    if (s_plut_count >= PLUT_MAX_ROWS) return PLUT_MAX_ROWS - 1;
    int row = s_plut_count++;
    s_plut_ptrs[row] = plut;
    memcpy(s_plut_data + row * 256, plut, 256);
    return row;
}

GLuint enh_plut_upload_and_get(int *out_rows) {
    enh_texcache_init();
    if (s_plut_count == 0) {
        enh_plut_intern(NULL);
    }
    glBindTexture(GL_TEXTURE_2D, s_plut_tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, s_plut_count, GL_RED, GL_UNSIGNED_BYTE, s_plut_data);
    if (out_rows) *out_rows = s_plut_count;
    return s_plut_tex;
}
