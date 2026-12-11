/*
 * video_sdl_gl.c – Native Windows 11 SDL2 + OpenGL presentation backend.
 *                  Replaces legacy DDRAW.DLL (0x00403EE0..0x00404740 & 0x0041BD70..0x0041BE80)
 *                  without Windows Vista/7/11 8-bit DirectDraw palette corruption.
 */

#include "video_sdl_gl.h"

#include <SDL.h>
#include <SDL_opengl.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SDL_Window   *s_window = NULL;
static SDL_GLContext s_gl_ctx = NULL;
static GLuint        s_tex_id = 0;

static int           s_win_w = 1280;
static int           s_win_h = 960;
static int           s_integer_scale = 0;
static int           s_last_vx = 0;
static int           s_last_vy = 0;
static int           s_last_dst_w = 1280;
static int           s_last_dst_h = 960;

static uint32_t      s_pal_rgba[256]; /* Packed little-endian ABGR (R=byte0, G=byte1, B=byte2, A=byte3) */
static uint32_t     *s_fb_rgba = NULL;
static uint32_t      s_fb_w = 0;
static uint32_t      s_fb_h = 0;

static int ensure_fb(uint32_t w, uint32_t h) {
    if (w == s_fb_w && h == s_fb_h && s_fb_rgba) {
        return 0;
    }
    uint32_t *nb = (uint32_t *)realloc(s_fb_rgba, (size_t)w * (size_t)h * sizeof(uint32_t));
    if (!nb) return -1;
    s_fb_rgba = nb;
    s_fb_w = w;
    s_fb_h = h;

    glBindTexture(GL_TEXTURE_2D, s_tex_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)w, (GLsizei)h, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    return 0;
}

int sh_video_init(const ShConfig *cfg, const char *window_title) {
    if (s_window || s_gl_ctx) sh_video_shutdown();
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "[video] SDL_InitSubSystem failed: %s\n", SDL_GetError());
        return -1;
    }

    s_win_w = cfg ? cfg->window_width : 1280;
    s_win_h = cfg ? cfg->window_height : 960;
    s_integer_scale = cfg ? cfg->integer_scale : 0;

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);

    uint32_t flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_SHOWN;
    if (cfg && cfg->fullscreen) {
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }

    s_window = SDL_CreateWindow(
        window_title ? window_title : "Space Hulk: Vengeance of the Blood Angels",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        s_win_w, s_win_h, flags);
    if (!s_window) {
        fprintf(stderr, "[video] SDL_CreateWindow failed: %s\n", SDL_GetError());
        return -2;
    }

    s_gl_ctx = SDL_GL_CreateContext(s_window);
    if (!s_gl_ctx) {
        fprintf(stderr, "[video] SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(s_window);
        s_window = NULL;
        return -3;
    }

    SDL_GL_SetSwapInterval((cfg && cfg->vsync) ? 1 : 0);
    SDL_GL_GetDrawableSize(s_window, &s_win_w, &s_win_h);
    s_last_vx = 0;
    s_last_vy = 0;
    s_last_dst_w = s_win_w > 0 ? s_win_w : 1;
    s_last_dst_h = s_win_h > 0 ? s_win_h : 1;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);

    glGenTextures(1, &s_tex_id);
    glBindTexture(GL_TEXTURE_2D, s_tex_id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);

    /* Default grayscale palette until game sets one */
    for (uint32_t i = 0; i < 256; ++i) {
        s_pal_rgba[i] = 0xFF000000u | (i << 16) | (i << 8) | i;
    }
    return 0;
}

void sh_video_shutdown(void) {
    free(s_fb_rgba);
    s_fb_rgba = NULL;
    s_fb_w = s_fb_h = 0;

    if (s_tex_id) {
        glDeleteTextures(1, &s_tex_id);
        s_tex_id = 0;
    }
    if (s_gl_ctx) {
        SDL_GL_DeleteContext(s_gl_ctx);
        s_gl_ctx = NULL;
    }
    if (s_window) {
        SDL_DestroyWindow(s_window);
        s_window = NULL;
    }
    s_last_vx = 0;
    s_last_vy = 0;
    s_last_dst_w = 0;
    s_last_dst_h = 0;
}

void sh_video_on_resize(int width, int height) {
    (void)width;
    (void)height;
    if (s_window) {
        SDL_GL_GetDrawableSize(s_window, &s_win_w, &s_win_h);
    }
}

void sh_video_set_palette(const ShPalette256 *pal) {
    if (!pal) return;
    for (int i = 0; i < 256; ++i) {
        uint32_t r = pal->rgb[i][0];
        uint32_t g = pal->rgb[i][1];
        uint32_t b = pal->rgb[i][2];
        s_pal_rgba[i] = 0xFF000000u | (b << 16) | (g << 8) | r;
    }
}

static void upload_and_swap(void) {
    if (!s_window || !s_fb_rgba || s_fb_w == 0 || s_fb_h == 0 || s_win_w <= 0 || s_win_h <= 0) return;

    glBindTexture(GL_TEXTURE_2D, s_tex_id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)s_fb_w, (GLsizei)s_fb_h,
                    GL_RGBA, GL_UNSIGNED_BYTE, s_fb_rgba);

    glViewport(0, 0, s_win_w, s_win_h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    /* Compute aspect-preserving destination rect */
    int dst_w = s_win_w;
    int dst_h = s_win_h;
    if (s_integer_scale && s_win_w >= (int)s_fb_w && s_win_h >= (int)s_fb_h) {
        int sx = s_win_w / (int)s_fb_w;
        int sy = s_win_h / (int)s_fb_h;
        int scale = sx < sy ? sx : sy;
        if (scale < 1) scale = 1;
        dst_w = (int)s_fb_w * scale;
        dst_h = (int)s_fb_h * scale;
    } else {
        double src_aspect = (double)s_fb_w / (double)s_fb_h;
        double win_aspect = (double)s_win_w / (double)s_win_h;
        if (win_aspect > src_aspect) {
            dst_h = s_win_h;
            dst_w = (int)(dst_h * src_aspect + 0.5);
        } else {
            dst_w = s_win_w;
            dst_h = (int)(dst_w / src_aspect + 0.5);
        }
    }
    int vx = (s_win_w - dst_w) / 2;
    int vy = (s_win_h - dst_h) / 2;
    s_last_vx = vx;
    s_last_vy = vy;
    s_last_dst_w = dst_w > 0 ? dst_w : 1;
    s_last_dst_h = dst_h > 0 ? dst_h : 1;
    glViewport(vx, vy, dst_w, dst_h);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, 1.0, 1.0, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
        glTexCoord2f(1.0f, 0.0f); glVertex2f(1.0f, 0.0f);
        glTexCoord2f(1.0f, 1.0f); glVertex2f(1.0f, 1.0f);
        glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, 1.0f);
    glEnd();

    SDL_GL_SwapWindow(s_window);
}

void sh_video_present_indexed(const uint8_t *pixels, uint32_t width, uint32_t height) {
    if (!s_window || !s_gl_ctx || !pixels || width == 0 || height == 0) return;
    if (ensure_fb(width, height) != 0) return;

    size_t count = (size_t)width * (size_t)height;
    for (size_t i = 0; i < count; ++i) {
        s_fb_rgba[i] = s_pal_rgba[pixels[i]];
    }
    upload_and_swap();
}

void sh_video_present_rgba(const uint32_t *rgba, uint32_t width, uint32_t height) {
    if (!s_window || !s_gl_ctx || !rgba || width == 0 || height == 0) return;
    if (ensure_fb(width, height) != 0) return;

    memcpy(s_fb_rgba, rgba, (size_t)width * (size_t)height * sizeof(uint32_t));
    upload_and_swap();
}

int sh_video_window_to_fb(int win_x, int win_y, uint32_t fb_w, uint32_t fb_h,
                          int *out_fb_x, int *out_fb_y) {
    if (!s_window || !out_fb_x || !out_fb_y || fb_w == 0 || fb_h == 0 ||
        s_win_w <= 0 || s_win_h <= 0) {
        return 0;
    }
    int log_w = 0, log_h = 0;
    SDL_GetWindowSize(s_window, &log_w, &log_h);
    if (log_w <= 0 || log_h <= 0 || s_last_dst_w <= 0 || s_last_dst_h <= 0) return 0;
    /* Scale logical window coordinates into HiDPI drawable pixel coordinates */
    int dx = (int)(((int64_t)win_x * (int64_t)s_win_w) / (int64_t)log_w);
    int dy = (int)(((int64_t)win_y * (int64_t)s_win_h) / (int64_t)log_h);
    /* Window Y=0 is top; OpenGL s_last_vy is bottom margin, so top margin = s_win_h - (s_last_vy + s_last_dst_h) */
    int top_vy = s_win_h - (s_last_vy + s_last_dst_h);
    int rx = dx - s_last_vx;
    int ry = dy - top_vy;
    if (rx < 0 || ry < 0 || rx >= s_last_dst_w || ry >= s_last_dst_h) return 0;
    *out_fb_x = (int)(((int64_t)rx * (int64_t)fb_w) / (int64_t)s_last_dst_w);
    *out_fb_y = (int)(((int64_t)ry * (int64_t)fb_h) / (int64_t)s_last_dst_h);
    return 1;
}

int sh_video_save_bmp(const char *path) {
    if (!path || !s_fb_rgba || s_fb_w == 0 || s_fb_h == 0) return -1;
    uint64_t row_bytes64 = ((uint64_t)s_fb_w * 3u + 3u) & ~3ull;
    uint64_t img_bytes64 = row_bytes64 * (uint64_t)s_fb_h;
    if (img_bytes64 + 54u > 0xFFFFFFFFull) return -1;

    uint32_t row_bytes = (uint32_t)row_bytes64;
    uint32_t file_size = 54u + (uint32_t)img_bytes64;

    uint8_t *row = (uint8_t *)calloc(row_bytes, 1);
    if (!row) return -3;

    FILE *fp = fopen(path, "wb");
    if (!fp) { free(row); return -2; }

    uint8_t hdr[54];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B'; hdr[1] = 'M';
    hdr[2] = (uint8_t)(file_size);       hdr[3] = (uint8_t)(file_size >> 8);
    hdr[4] = (uint8_t)(file_size >> 16); hdr[5] = (uint8_t)(file_size >> 24);
    hdr[10] = 54;
    hdr[14] = 40;
    hdr[18] = (uint8_t)(s_fb_w);       hdr[19] = (uint8_t)(s_fb_w >> 8);
    hdr[20] = (uint8_t)(s_fb_w >> 16); hdr[21] = (uint8_t)(s_fb_w >> 24);
    hdr[22] = (uint8_t)(s_fb_h);       hdr[23] = (uint8_t)(s_fb_h >> 8);
    hdr[24] = (uint8_t)(s_fb_h >> 16); hdr[25] = (uint8_t)(s_fb_h >> 24);
    hdr[26] = 1;
    hdr[28] = 24;
    int ok = (fwrite(hdr, 1, 54, fp) == 54);

    for (int y = (int)s_fb_h - 1; ok && y >= 0; --y) {
        const uint32_t *src = s_fb_rgba + (size_t)y * s_fb_w;
        for (uint32_t x = 0; x < s_fb_w; ++x) {
            uint32_t px = src[x];
            row[x * 3 + 0] = (uint8_t)((px >> 16) & 0xFFu); /* B */
            row[x * 3 + 1] = (uint8_t)((px >> 8)  & 0xFFu); /* G */
            row[x * 3 + 2] = (uint8_t)(px         & 0xFFu); /* R */
        }
        if (fwrite(row, 1, row_bytes, fp) != row_bytes) ok = 0;
    }
    free(row);
    if (fclose(fp) != 0) ok = 0;
    return ok ? 0 : -4;
}
