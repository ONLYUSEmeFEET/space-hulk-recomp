/*
 * gl_present.c - OpenGL 3.3 Core presenter attached directly to the guest HWND via WGL.
 */
#include "enh/gl_present.h"
#include "enh/enh_config.h"
#include "enh/enh_input.h"
#include "enh/enh_interp.h"
#include "enh/enh_overlay.h"
#include "enh/enh_scene.h"
#include "enh/gl_loader.h"
#include "enh/gl_world.h"
#include "host/hostlog.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static HWND   s_hwnd;
static HDC    s_hdc;
static HGLRC  s_hglrc;
static DWORD  s_owner_tid;
static int    s_init_attempted;
static int    s_ready;
static int    s_last_vsync = -1;

static GLuint s_vao;
static GLuint s_prog;
static GLuint s_tex_fb;
static GLuint s_tex_pal;
static int    s_tex_w;
static int    s_tex_h;
static int    s_tex_bpp;
static int    s_last_cw;
static int    s_last_ch;
static char   s_pending_shot[MAX_PATH];

static GLint  s_u_fb;
static GLint  s_u_pal;
static GLint  s_u_is_rgb;
static GLint  s_u_filter_mode;
static GLint  s_u_crt_scanlines;
static GLint  s_u_src_size;
static GLint  s_u_dst_size;

static const char *k_present_vs =
    "#version 330 core\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "    vec2 pos = vec2((gl_VertexID == 1) ? 3.0 : -1.0,\n"
    "                    (gl_VertexID == 2) ? 3.0 : -1.0);\n"
    "    v_uv = vec2((pos.x + 1.0) * 0.5, (1.0 - pos.y) * 0.5);\n"
    "    gl_Position = vec4(pos, 0.0, 1.0);\n"
    "}\n";

/* Palette-accurate filtering in GLSL:
 * - Filter 0 (nearest): exact texelFetch index -> exact palette lookup.
 * - Filter 1 (sharp-bilinear): pre-scaled sharp pixel edges, 4-tap RGB palette lookup.
 * - Filter 2 (linear): smooth 4-tap bilinear RGB palette lookup (never interpolates indices).
 */
static const char *k_present_fs =
    "#version 330 core\n"
    "in vec2 v_uv;\n"
    "out vec4 frag_color;\n"
    "uniform sampler2D u_fb;\n"
    "uniform sampler2D u_pal;\n"
    "uniform int   u_is_rgb;\n"
    "uniform int   u_filter_mode;\n"
    "uniform int   u_crt_scanlines;\n"
    "uniform vec2  u_src_size;\n"
    "uniform vec2  u_dst_size;\n"
    "\n"
    "vec3 sample_src(ivec2 tc) {\n"
    "    tc = clamp(tc, ivec2(0), ivec2(u_src_size) - ivec2(1));\n"
    "    if (u_is_rgb != 0) {\n"
    "        return texelFetch(u_fb, tc, 0).rgb;\n"
    "    }\n"
    "    int idx = int(texelFetch(u_fb, tc, 0).r * 255.0 + 0.5);\n"
    "    return texelFetch(u_pal, ivec2(idx, 0), 0).rgb;\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec3 col;\n"
    "    if (u_filter_mode == 0) {\n"
    "        ivec2 tc = ivec2(floor(v_uv * u_src_size));\n"
    "        col = sample_src(tc);\n"
    "    } else {\n"
    "        vec2 p = v_uv * u_src_size - vec2(0.5);\n"
    "        vec2 f = fract(p);\n"
    "        if (u_filter_mode == 1) {\n"
    "            vec2 scale = max(floor(u_dst_size / max(u_src_size, vec2(1.0))), vec2(1.0));\n"
    "            vec2 region = 0.5 - 0.5 / scale;\n"
    "            vec2 center = f - 0.5;\n"
    "            f = clamp((center - clamp(center, -region, region)) * scale + 0.5, 0.0, 1.0);\n"
    "        }\n"
    "        ivec2 t0 = ivec2(floor(p));\n"
    "        vec3 c00 = sample_src(t0 + ivec2(0, 0));\n"
    "        vec3 c10 = sample_src(t0 + ivec2(1, 0));\n"
    "        vec3 c01 = sample_src(t0 + ivec2(0, 1));\n"
    "        vec3 c11 = sample_src(t0 + ivec2(1, 1));\n"
    "        col = mix(mix(c00, c10, f.x), mix(c01, c11, f.x), f.y);\n"
    "    }\n"
    "    if (u_crt_scanlines != 0) {\n"
    "        float s = sin(v_uv.y * u_src_size.y * 3.14159265);\n"
    "        float mask = 0.86 + 0.14 * (s * s);\n"
    "        col *= mask;\n"
    "    }\n"
    "    frag_color = vec4(col, 1.0);\n"
    "}\n";

void gl_present_apply_vsync(void) {
    if (!s_ready || !g_gl.wglSwapIntervalEXT) return;
    if (GetCurrentThreadId() != s_owner_tid) return;
    int want = g_enh.vsync ? 1 : 0;
    if (want != s_last_vsync) {
        g_gl.wglSwapIntervalEXT(want);
        s_last_vsync = want;
    }
}

int gl_present_is_ready(void) {
    return s_ready && (GetCurrentThreadId() == s_owner_tid);
}

int gl_present_ensure_init(HWND hwnd) {
    if (!hwnd) return 0;
    if (s_ready) return (GetCurrentThreadId() == s_owner_tid) ? 1 : 0;
    if (s_init_attempted) return 0;
    if (!sh_enh_gl_present_active()) return 0;

    s_init_attempted = 1;
    s_hwnd = hwnd;
    s_owner_tid = GetCurrentThreadId();
    s_hdc = GetDC(hwnd);
    if (!s_hdc) {
        hl_log("gl_present: GetDC failed (%lu); falling back to GDI", (unsigned long)GetLastError());
        return 0;
    }

    PIXELFORMATDESCRIPTOR pfd;
    memset(&pfd, 0, sizeof(pfd));
    pfd.nSize        = sizeof(pfd);
    pfd.nVersion     = 1;
    pfd.dwFlags      = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType   = PFD_TYPE_RGBA;
    pfd.cColorBits   = 32;
    pfd.cDepthBits   = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType   = PFD_MAIN_PLANE;

    int pf = ChoosePixelFormat(s_hdc, &pfd);
    if (!pf || !SetPixelFormat(s_hdc, pf, &pfd)) {
        hl_log("gl_present: Choose/SetPixelFormat failed (%lu); falling back to GDI", (unsigned long)GetLastError());
        ReleaseDC(hwnd, s_hdc);
        s_hdc = NULL;
        return 0;
    }

    HGLRC legacy = wglCreateContext(s_hdc);
    if (!legacy || !wglMakeCurrent(s_hdc, legacy)) {
        hl_log("gl_present: bootstrap wglCreateContext failed (%lu); falling back to GDI", (unsigned long)GetLastError());
        if (legacy) wglDeleteContext(legacy);
        ReleaseDC(hwnd, s_hdc);
        s_hdc = NULL;
        return 0;
    }

    sh_gl_load_wgl_exts();
    s_hglrc = legacy;
    if (g_gl.wglCreateContextAttribsARB) {
        static const int k_attribs[] = {
            WGL_CONTEXT_MAJOR_VERSION_ARB, 3,
            WGL_CONTEXT_MINOR_VERSION_ARB, 3,
            WGL_CONTEXT_PROFILE_MASK_ARB,  WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
            0
        };
        HGLRC core = g_gl.wglCreateContextAttribsARB(s_hdc, NULL, k_attribs);
        if (core && wglMakeCurrent(s_hdc, core)) {
            wglDeleteContext(legacy);
            s_hglrc = core;
        }
    }

    if (sh_gl_load_core33() != 0) {
        hl_log("gl_present: OpenGL 3.3 Core unavailable; falling back to GDI");
        gl_present_shutdown();
        return 0;
    }

    s_prog = sh_gl_build_program(k_present_vs, k_present_fs, "present");
    if (!s_prog) {
        hl_log("gl_present: failed to compile presenter shader; falling back to GDI");
        gl_present_shutdown();
        return 0;
    }

    g_gl.GenVertexArrays(1, &s_vao);
    glGenTextures(1, &s_tex_fb);
    glGenTextures(1, &s_tex_pal);

    glBindTexture(GL_TEXTURE_2D, s_tex_pal);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 256, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

    glBindTexture(GL_TEXTURE_2D, s_tex_fb);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    s_u_fb            = g_gl.GetUniformLocation(s_prog, "u_fb");
    s_u_pal           = g_gl.GetUniformLocation(s_prog, "u_pal");
    s_u_is_rgb        = g_gl.GetUniformLocation(s_prog, "u_is_rgb");
    s_u_filter_mode   = g_gl.GetUniformLocation(s_prog, "u_filter_mode");
    s_u_crt_scanlines = g_gl.GetUniformLocation(s_prog, "u_crt_scanlines");
    s_u_src_size      = g_gl.GetUniformLocation(s_prog, "u_src_size");
    s_u_dst_size      = g_gl.GetUniformLocation(s_prog, "u_dst_size");

    s_ready = 1;
    s_last_vsync = -1;
    gl_present_apply_vsync();

    const char *vendor   = (const char *)glGetString(GL_VENDOR);
    const char *renderer = (const char *)glGetString(GL_RENDERER);
    const char *version  = (const char *)glGetString(GL_VERSION);
    hl_log("gl_present: OpenGL ready (%s | %s | %s, vsync=%d)",
           vendor ? vendor : "?", renderer ? renderer : "?",
           version ? version : "?", g_enh.vsync);
    return 1;
}

int gl_present_surface(HWND hwnd,
                       const uint8_t *pixels, int w, int h, int bpp, int pitch,
                       const PALETTEENTRY *pal256,
                       const RECT *dst_rect, int cw, int ch) {
    if (!pixels || w <= 0 || h <= 0 || cw <= 0 || ch <= 0) return 0;
    if (!gl_present_ensure_init(hwnd)) return 0;
    if (GetCurrentThreadId() != s_owner_tid) return 0;

    if (wglGetCurrentContext() != s_hglrc) {
        if (!wglMakeCurrent(s_hdc, s_hglrc)) return 0;
    }

    gl_present_apply_vsync();
    s_last_cw = cw;
    s_last_ch = ch;
    enh_input_sync_capture(s_hwnd);

    if (sh_enh_gpu_3d_active() && bpp == 8) {
        if (g_enh_scene.death_static_active) {
            if (gl_world_render_death_static(cw, ch, pixels, w, h, pitch, pal256)) {
                enh_overlay_render(cw, ch);
                if (s_pending_shot[0]) {
                    char shot_path[MAX_PATH];
                    snprintf(shot_path, sizeof(shot_path), "%s", s_pending_shot);
                    s_pending_shot[0] = '\0';
                    gl_present_save_bmp(shot_path);
                }
                SwapBuffers(s_hdc);
                enh_interp_note_present();
                return 1;
            }
        } else if (g_enh_scene.has_3d_frame) {
            const uint8_t *hud_src = g_enh_scene.fade_out_active ? NULL : pixels;
            if (gl_world_render_frame(cw, ch, hud_src, w, h, pitch, pal256)) {
                enh_overlay_render(cw, ch);
                if (s_pending_shot[0]) {
                    char shot_path[MAX_PATH];
                    snprintf(shot_path, sizeof(shot_path), "%s", s_pending_shot);
                    s_pending_shot[0] = '\0';
                    gl_present_save_bmp(shot_path);
                }
                SwapBuffers(s_hdc);
                enh_interp_note_present();
                return 1;
            }
        }
    }

    g_gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);

    /* Upload framebuffer surface */
    g_gl.ActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_tex_fb);
    if (bpp == 8) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, pitch);
        if (s_tex_w != w || s_tex_h != h || s_tex_bpp != bpp) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, pixels);
            s_tex_w = w; s_tex_h = h; s_tex_bpp = bpp;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RED, GL_UNSIGNED_BYTE, pixels);
        }
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

        /* Upload 256-entry RGBA palette LUT */
        uint8_t pal_rgba[256 * 4];
        if (pal256) {
            for (int i = 0; i < 256; ++i) {
                pal_rgba[i * 4 + 0] = pal256[i].peRed;
                pal_rgba[i * 4 + 1] = pal256[i].peGreen;
                pal_rgba[i * 4 + 2] = pal256[i].peBlue;
                pal_rgba[i * 4 + 3] = 255;
            }
        } else {
            memset(pal_rgba, 0, sizeof(pal_rgba));
        }
        g_gl.ActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, s_tex_pal);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGBA, GL_UNSIGNED_BYTE, pal_rgba);
    } else {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, pitch / 2);
        if (s_tex_w != w || s_tex_h != h || s_tex_bpp != bpp) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, pixels);
            s_tex_w = w; s_tex_h = h; s_tex_bpp = bpp;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, pixels);
        }
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    }

    /* Clear letterbox / pillarbox bars to black */
    glViewport(0, 0, cw, ch);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    /* Convert Win32 top-left dst_rect to OpenGL bottom-left viewport */
    int dw = dst_rect->right - dst_rect->left;
    int dh = dst_rect->bottom - dst_rect->top;
    int vx = dst_rect->left;
    int vy = ch - dst_rect->bottom;
    if (dw > 0 && dh > 0) {
        glViewport(vx, vy, dw, dh);
        g_gl.UseProgram(s_prog);
        g_gl.Uniform1i(s_u_fb, 0);
        g_gl.Uniform1i(s_u_pal, 1);
        g_gl.Uniform1i(s_u_is_rgb, (bpp == 8) ? 0 : 1);
        int filt = sh_enh_enabled() ? (int)g_enh.texture_filter : 0;
        int crt  = sh_enh_enabled() ? g_enh.crt_scanlines : 0;
        g_gl.Uniform1i(s_u_filter_mode, filt);
        g_gl.Uniform1i(s_u_crt_scanlines, crt);
        g_gl.Uniform2f(s_u_src_size, (GLfloat)w, (GLfloat)h);
        g_gl.Uniform2f(s_u_dst_size, (GLfloat)dw, (GLfloat)dh);
        g_gl.BindVertexArray(s_vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    enh_overlay_render(cw, ch);

    if (s_pending_shot[0]) {
        char shot_path[MAX_PATH];
        snprintf(shot_path, sizeof(shot_path), "%s", s_pending_shot);
        s_pending_shot[0] = '\0';
        gl_present_save_bmp(shot_path);
    }

    SwapBuffers(s_hdc);
    return 1;
}

void gl_present_request_shot(const char *path) {
    if (!path || !*path) {
        s_pending_shot[0] = '\0';
        return;
    }
    snprintf(s_pending_shot, sizeof(s_pending_shot), "%s", path);
}

int gl_present_save_bmp(const char *path) {
    if (!gl_present_is_ready() || s_last_cw <= 0 || s_last_ch <= 0 || !path) return -1;
    int w = s_last_cw;
    int h = s_last_ch;
    int row = (w * 3 + 3) & ~3;
    uint8_t *rgb = (uint8_t *)malloc((size_t)w * (size_t)h * 3u);
    uint8_t *line = (uint8_t *)calloc(1, (size_t)row);
    if (!rgb || !line) {
        free(rgb);
        free(line);
        return -1;
    }

    g_gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb);

    FILE *fp = fopen(path, "wb");
    if (!fp) {
        free(rgb);
        free(line);
        return -1;
    }
    BITMAPFILEHEADER fh;
    BITMAPINFOHEADER ih;
    memset(&fh, 0, sizeof(fh));
    memset(&ih, 0, sizeof(ih));
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof(fh) + sizeof(ih);
    fh.bfSize = fh.bfOffBits + (DWORD)(row * h);
    ih.biSize = sizeof(ih);
    ih.biWidth = w;
    ih.biHeight = h; /* bottom-up matches glReadPixels row order */
    ih.biPlanes = 1;
    ih.biBitCount = 24;
    fwrite(&fh, sizeof(fh), 1, fp);
    fwrite(&ih, sizeof(ih), 1, fp);
    for (int y = 0; y < h; ++y) {
        const uint8_t *src = rgb + (size_t)y * (size_t)w * 3u;
        for (int x = 0; x < w; ++x) {
            line[x * 3 + 0] = src[x * 3 + 2]; /* B */
            line[x * 3 + 1] = src[x * 3 + 1]; /* G */
            line[x * 3 + 2] = src[x * 3 + 0]; /* R */
        }
        fwrite(line, (size_t)row, 1, fp);
    }
    fclose(fp);
    free(rgb);
    free(line);
    return 0;
}

void gl_present_shutdown(void) {
    if (enh_interp_get_subframe_count() > 0) {
        hl_log("enh_interp: presented %llu interpolated sub-frames (last %.1f FPS)",
               (unsigned long long)enh_interp_get_subframe_count(),
               (double)enh_interp_get_fps());
    }
    if (s_hglrc && GetCurrentThreadId() == s_owner_tid) {
        wglMakeCurrent(s_hdc, s_hglrc);
        enh_overlay_shutdown();
        gl_world_shutdown();
        enh_scene_shutdown();
        if (s_tex_fb)  { glDeleteTextures(1, &s_tex_fb);  s_tex_fb = 0; }
        if (s_tex_pal) { glDeleteTextures(1, &s_tex_pal); s_tex_pal = 0; }
        if (s_vao && g_gl.DeleteVertexArrays) { g_gl.DeleteVertexArrays(1, &s_vao); s_vao = 0; }
        if (s_prog && g_gl.DeleteProgram)     { g_gl.DeleteProgram(s_prog); s_prog = 0; }
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(s_hglrc);
        s_hglrc = NULL;
    }
    if (s_hdc && s_hwnd) {
        ReleaseDC(s_hwnd, s_hdc);
        s_hdc = NULL;
    }
    s_ready = 0;
    s_tex_w = s_tex_h = s_tex_bpp = 0;
}
