/*
 * gl_world.c - Native-resolution Hor+ Widescreen OpenGL 3.3 3D renderer & HUD compositor.
 */
#include "enh/gl_world.h"
#include "enh/enh_config.h"
#include "enh/enh_scene.h"
#include "enh/enh_texcache.h"
#include "enh/gl_loader.h"
#include "host/hostlog.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct WorldVert {
    float x, y, z;
    float u, v;
} WorldVert;

static int    s_ready;
static GLuint s_prog_3d;
static GLuint s_vao_3d;
static GLuint s_vbo_3d;

static GLuint s_prog_hud;
static GLuint s_vao_hud;
static GLuint s_vbo_hud;
static GLuint s_tex_hud_idx;
static GLuint s_tex_hud_alpha;
static GLuint s_tex_pal;
static int    s_hud_w;
static int    s_hud_h;

/* 3D shader uniforms */
static GLint s_u3d_proj;
static GLint s_u3d_zrange;
static GLint s_u3d_tex;
static GLint s_u3d_pluts;
static GLint s_u3d_pal;
static GLint s_u3d_tex_size;
static GLint s_u3d_plut_row;
static GLint s_u3d_base_plut_row;
static GLint s_u3d_blend_mode;
static GLint s_u3d_thresh;
static GLint s_u3d_filter;
static GLint s_u3d_light_mode;
static GLint s_u3d_dist;
static GLint s_u3d_light_boost;
static GLint s_u3d_dim;

/* HUD shader uniforms */
static GLint s_uhud_idx;
static GLint s_uhud_alpha;
static GLint s_uhud_pal;
static GLint s_uhud_crt;
static GLint s_uhud_src_size;

static const char *k_world_vs =
    "#version 330 core\n"
    "layout(location = 0) in vec3 a_pos;\n"
    "layout(location = 1) in vec2 a_uv;\n"
    "out vec2 v_uv;\n"
    "out float v_z;\n"
    "uniform vec2 u_proj;\n"
    "uniform vec2 u_zrange;\n"
    "void main() {\n"
    "    v_uv = a_uv;\n"
    "    v_z = a_pos.z;\n"
    "    gl_Position = vec4(a_pos.x * u_proj.x,\n"
    "                       a_pos.y * u_proj.y,\n"
    "                       a_pos.z * u_zrange.x + u_zrange.y,\n"
    "                       a_pos.z);\n"
    "}\n";

static const char *k_world_fs =
    "#version 330 core\n"
    "in vec2 v_uv;\n"
    "in float v_z;\n"
    "out vec4 frag_color;\n"
    "uniform sampler2D u_tex;\n"
    "uniform sampler2D u_pluts;\n"
    "uniform sampler2D u_pal;\n"
    "uniform vec2  u_tex_size;\n"
    "uniform int   u_plut_row;\n"
    "uniform int   u_base_plut_row;\n"
    "uniform int   u_blend_mode;\n"
    "uniform int   u_thresh;\n"
    "uniform int   u_filter;\n"
    "uniform int   u_light_mode;\n"
    "uniform float u_dist;\n"
    "uniform float u_light_boost;\n"
    "uniform float u_dim;\n"
    "\n"
    "vec4 eval_texel(ivec2 tc, int row) {\n"
    "    tc = clamp(tc, ivec2(0), ivec2(u_tex_size) - ivec2(1));\n"
    "    int px = int(texelFetch(u_tex, tc, 0).r * 255.0 + 0.5);\n"
    "    float a = 1.0;\n"
    "    if (u_blend_mode == 8) {\n"
    "        if (px == 0) return vec4(0.0);\n"
    "    } else if (u_blend_mode == 16) {\n"
    "        if (px != 0) return vec4(0.0);\n"
    "    } else if (u_blend_mode == 24) {\n"
    "        if (px == 0) return vec4(0.0);\n"
    "        a = (px > u_thresh) ? 1.0 : 0.52;\n"
    "    } else if (u_blend_mode == 32) {\n"
    "        if (px == 0) return vec4(0.0);\n"
    "        a = 0.55;\n"
    "    }\n"
    "    int pal_idx = int(texelFetch(u_pluts, ivec2(px, row), 0).r * 255.0 + 0.5);\n"
    "    vec3 rgb = texelFetch(u_pal, ivec2(pal_idx, 0), 0).rgb;\n"
    "    return vec4(rgb, a);\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    int row = (u_light_mode == 1) ? u_base_plut_row : u_plut_row;\n"
    "    vec4 c;\n"
    "    if (u_filter == 0) {\n"
    "        ivec2 tc = ivec2(floor(clamp(v_uv, 0.0, 0.99999) * u_tex_size));\n"
    "        c = eval_texel(tc, row);\n"
    "        if (c.a <= 0.001) discard;\n"
    "    } else {\n"
    "        vec2 p = clamp(v_uv, 0.0, 1.0) * u_tex_size - vec2(0.5);\n"
    "        vec2 f = fract(p);\n"
    "        ivec2 t0 = ivec2(floor(p));\n"
    "        vec4 c00 = eval_texel(t0 + ivec2(0, 0), row);\n"
    "        vec4 c10 = eval_texel(t0 + ivec2(1, 0), row);\n"
    "        vec4 c01 = eval_texel(t0 + ivec2(0, 1), row);\n"
    "        vec4 c11 = eval_texel(t0 + ivec2(1, 1), row);\n"
    "        /* Premultiplied alpha bilinear prevents dark fringes around cutouts */\n"
    "        vec4 p00 = vec4(c00.rgb * c00.a, c00.a);\n"
    "        vec4 p10 = vec4(c10.rgb * c10.a, c10.a);\n"
    "        vec4 p01 = vec4(c01.rgb * c01.a, c01.a);\n"
    "        vec4 p11 = vec4(c11.rgb * c11.a, c11.a);\n"
    "        vec4 pm = mix(mix(p00, p10, f.x), mix(p01, p11, f.x), f.y);\n"
    "        if (pm.a < 0.25) discard;\n"
    "        c = vec4(pm.rgb / max(pm.a, 0.001), (u_blend_mode == 8 || u_blend_mode == 16) ? 1.0 : pm.a);\n"
    "    }\n"
    "    if (u_light_mode == 1 && u_blend_mode != 24) {\n"
    "        float d = max(v_z, 0.0);\n"
    "        if (d > 1100.0) d = d * 2.0 - 1100.0;\n"
    "        if (d > 1600.0) d = d * 2.0 - 1600.0;\n"
    "        float lvl = clamp(d / 64.0 - u_light_boost, 0.0, 31.0);\n"
    "        float shade = clamp(1.0 - (lvl / 32.5), 0.05, 1.0);\n"
    "        c.rgb *= shade;\n"
    "    }\n"
    "    c.rgb *= u_dim;\n"
    "    frag_color = c;\n"
    "}\n";

static const char *k_hud_vs =
    "#version 330 core\n"
    "layout(location = 0) in vec2 a_pos;\n"
    "layout(location = 1) in vec2 a_uv;\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "    v_uv = a_uv;\n"
    "    gl_Position = vec4(a_pos, 0.0, 1.0);\n"
    "}\n";

static const char *k_hud_fs =
    "#version 330 core\n"
    "in vec2 v_uv;\n"
    "out vec4 frag_color;\n"
    "uniform sampler2D u_hud_idx;\n"
    "uniform sampler2D u_hud_alpha;\n"
    "uniform sampler2D u_pal;\n"
    "uniform int  u_crt;\n"
    "uniform vec2 u_src_size;\n"
    "void main() {\n"
    "    ivec2 tc = clamp(ivec2(floor(v_uv * u_src_size)), ivec2(0), ivec2(u_src_size) - ivec2(1));\n"
    "    int idx = int(texelFetch(u_hud_idx, tc, 0).r * 255.0 + 0.5);\n"
    "    float a = texelFetch(u_hud_alpha, tc, 0).r;\n"
    "    if (a <= 0.001) {\n"
    "        if (idx == 0) discard;\n"
    "        a = 1.0;\n"
    "    }\n"
    "    vec3 rgb = texelFetch(u_pal, ivec2(idx, 0), 0).rgb;\n"
    "    if (u_crt != 0) {\n"
    "        float s = sin(v_uv.y * u_src_size.y * 3.14159265);\n"
    "        rgb *= (0.88 + 0.12 * (s * s));\n"
    "    }\n"
    "    frag_color = vec4(rgb, a);\n"
    "}\n";

int gl_world_ensure_init(void) {
    if (s_ready) return 1;

    s_prog_3d = sh_gl_build_program(k_world_vs, k_world_fs, "world3d");
    if (!s_prog_3d) return 0;

    s_prog_hud = sh_gl_build_program(k_hud_vs, k_hud_fs, "hud2d");
    if (!s_prog_hud) {
        g_gl.DeleteProgram(s_prog_3d);
        s_prog_3d = 0;
        return 0;
    }

    s_u3d_proj          = g_gl.GetUniformLocation(s_prog_3d, "u_proj");
    s_u3d_zrange        = g_gl.GetUniformLocation(s_prog_3d, "u_zrange");
    s_u3d_tex           = g_gl.GetUniformLocation(s_prog_3d, "u_tex");
    s_u3d_pluts         = g_gl.GetUniformLocation(s_prog_3d, "u_pluts");
    s_u3d_pal           = g_gl.GetUniformLocation(s_prog_3d, "u_pal");
    s_u3d_tex_size      = g_gl.GetUniformLocation(s_prog_3d, "u_tex_size");
    s_u3d_plut_row      = g_gl.GetUniformLocation(s_prog_3d, "u_plut_row");
    s_u3d_base_plut_row = g_gl.GetUniformLocation(s_prog_3d, "u_base_plut_row");
    s_u3d_blend_mode    = g_gl.GetUniformLocation(s_prog_3d, "u_blend_mode");
    s_u3d_thresh        = g_gl.GetUniformLocation(s_prog_3d, "u_thresh");
    s_u3d_filter        = g_gl.GetUniformLocation(s_prog_3d, "u_filter");
    s_u3d_light_mode    = g_gl.GetUniformLocation(s_prog_3d, "u_light_mode");
    s_u3d_dist          = g_gl.GetUniformLocation(s_prog_3d, "u_dist");
    s_u3d_light_boost   = g_gl.GetUniformLocation(s_prog_3d, "u_light_boost");
    s_u3d_dim           = g_gl.GetUniformLocation(s_prog_3d, "u_dim");

    s_uhud_idx          = g_gl.GetUniformLocation(s_prog_hud, "u_hud_idx");
    s_uhud_alpha        = g_gl.GetUniformLocation(s_prog_hud, "u_hud_alpha");
    s_uhud_pal          = g_gl.GetUniformLocation(s_prog_hud, "u_pal");
    s_uhud_crt          = g_gl.GetUniformLocation(s_prog_hud, "u_crt");
    s_uhud_src_size     = g_gl.GetUniformLocation(s_prog_hud, "u_src_size");

    /* 3D quad VAO / VBO (6 vertices per quad) */
    g_gl.GenVertexArrays(1, &s_vao_3d);
    g_gl.GenBuffers(1, &s_vbo_3d);
    g_gl.BindVertexArray(s_vao_3d);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo_3d);
    g_gl.BufferData(GL_ARRAY_BUFFER, sizeof(WorldVert) * 6, NULL, GL_STREAM_DRAW);
    g_gl.EnableVertexAttribArray(0);
    g_gl.VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(WorldVert), (const void *)0);
    g_gl.EnableVertexAttribArray(1);
    g_gl.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(WorldVert), (const void *)(3 * sizeof(float)));

    /* HUD quad VAO / VBO (up to 5 strips * 6 verts = 30 verts, 4 floats/vert: x, y, u, v) */
    g_gl.GenVertexArrays(1, &s_vao_hud);
    g_gl.GenBuffers(1, &s_vbo_hud);
    g_gl.BindVertexArray(s_vao_hud);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo_hud);
    g_gl.BufferData(GL_ARRAY_BUFFER, sizeof(float) * 4 * 30, NULL, GL_STREAM_DRAW);
    g_gl.EnableVertexAttribArray(0);
    g_gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (const void *)0);
    g_gl.EnableVertexAttribArray(1);
    g_gl.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (const void *)(2 * sizeof(float)));

    glGenTextures(1, &s_tex_hud_idx);
    glBindTexture(GL_TEXTURE_2D, s_tex_hud_idx);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenTextures(1, &s_tex_hud_alpha);
    glBindTexture(GL_TEXTURE_2D, s_tex_hud_alpha);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenTextures(1, &s_tex_pal);
    glBindTexture(GL_TEXTURE_2D, s_tex_pal);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 256, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

    enh_texcache_init();
    s_ready = 1;
    hl_log("gl_world: OpenGL 3.3 3D renderer & HUD compositor initialized");
    return 1;
}

static void push_hud_strip(float *out, int *nv,
                           float x0_px, float y0_px, float x1_px, float y1_px,
                           int cw, int ch,
                           float u0, float v0, float u1, float v1) {
    /* Convert top-left client pixel coords to NDC [-1..+1] */
    float nx0 = (x0_px / (float)cw) * 2.0f - 1.0f;
    float nx1 = (x1_px / (float)cw) * 2.0f - 1.0f;
    float ny0 = 1.0f - (y0_px / (float)ch) * 2.0f;
    float ny1 = 1.0f - (y1_px / (float)ch) * 2.0f;

    float *p = out + (*nv) * 4;
    /* Tri 1: TL, TR, BR */
    p[0] = nx0; p[1] = ny0; p[2] = u0; p[3] = v0; p += 4;
    p[0] = nx1; p[1] = ny0; p[2] = u1; p[3] = v0; p += 4;
    p[0] = nx1; p[1] = ny1; p[2] = u1; p[3] = v1; p += 4;
    /* Tri 2: TL, BR, BL */
    p[0] = nx0; p[1] = ny0; p[2] = u0; p[3] = v0; p += 4;
    p[0] = nx1; p[1] = ny1; p[2] = u1; p[3] = v1; p += 4;
    p[0] = nx0; p[1] = ny1; p[2] = u0; p[3] = v1; p += 4;
    *nv += 6;
}

int gl_world_render_frame(int cw, int ch,
                          const uint8_t *hud_pixels, int hud_w, int hud_h, int hud_pitch,
                          const PALETTEENTRY *pal256) {
    if (!gl_world_ensure_init()) return 0;
    if (cw <= 0 || ch <= 0) return 0;

    /* Determine 3D viewport: full client area in Hor+ widescreen, or 4:3 pillarboxed if widescreen=0 */
    int vp_x = 0, vp_y = 0, vp_w = cw, vp_h = ch;
    if (!sh_enh_widescreen_active()) {
        vp_w = cw;
        vp_h = cw * 3 / 4;
        if (vp_h > ch) {
            vp_h = ch;
            vp_w = ch * 4 / 3;
        }
        vp_x = (cw - vp_w) / 2;
        vp_y = (ch - vp_h) / 2;
    }

    /* Upload live 256-entry RGB palette */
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
    g_gl.ActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, s_tex_pal);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGBA, GL_UNSIGNED_BYTE, pal_rgba);

    /* Clear full window + depth buffer */
    g_gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, cw, ch);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    /* Build per-frame PLUT atlas for all quads */
    enh_plut_begin_frame();
    int n_quads = g_enh_scene.count;
    int *plut_rows = NULL;
    int *base_rows = NULL;
    if (n_quads > 0) {
        plut_rows = (int *)malloc((size_t)n_quads * sizeof(int));
        base_rows = (int *)malloc((size_t)n_quads * sizeof(int));
        if (plut_rows && base_rows) {
            for (int i = 0; i < n_quads; ++i) {
                plut_rows[i] = enh_plut_intern(g_enh_scene.quads[i].plut);
                base_rows[i] = enh_plut_intern(g_enh_scene.quads[i].base_plut);
            }
        }
    }
    int total_plut_rows = 0;
    GLuint plut_tex = enh_plut_upload_and_get(&total_plut_rows);
    (void)total_plut_rows;

    /* Set up Hor+ widescreen perspective matching 1996 vertical FOV (256/120) */
    float aspect = (vp_h > 0) ? ((float)vp_w / (float)vp_h) : (4.0f / 3.0f);
    float fov_s = g_enh.fov_scale;
    if (fov_s < 0.75f) fov_s = 0.75f;
    if (fov_s > 1.35f) fov_s = 1.35f;
    float proj_y = (256.0f / 120.0f) / fov_s;
    float proj_x = proj_y / aspect;
    float z_near = 4.0f;
    float z_far  = 8192.0f;
    float zr_x   = (z_far + z_near) / (z_far - z_near);
    float zr_y   = (-2.0f * z_far * z_near) / (z_far - z_near);

    glViewport(vp_x, vp_y, vp_w, vp_h);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);

    g_gl.UseProgram(s_prog_3d);
    g_gl.Uniform2f(s_u3d_proj, proj_x, proj_y);
    g_gl.Uniform2f(s_u3d_zrange, zr_x, zr_y);
    g_gl.Uniform1i(s_u3d_tex, 0);
    g_gl.Uniform1i(s_u3d_pluts, 1);
    g_gl.Uniform1i(s_u3d_pal, 2);
    g_gl.Uniform1i(s_u3d_filter, (g_enh.texture_filter == ENH_FILTER_LINEAR) ? 1 : 0);
    g_gl.Uniform1i(s_u3d_light_mode, (g_enh.lighting_mode == ENH_LIGHT_SMOOTH) ? 1 : 0);
    g_gl.Uniform1f(s_u3d_dim, g_enh_scene.dim_factor);

    g_gl.ActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, plut_tex);
    g_gl.ActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, s_tex_pal);

    g_gl.BindVertexArray(s_vao_3d);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo_3d);

    /* Render in 3 clean passes so coplanar overlays & multi-part sprites never Z-fight:
     *   Pass 0: Opaque world walls/floors/ceilings/doors (depth write ON)
     *   Pass 1: World overlays & wall flames (polygon offset, depth write OFF, alpha blend ON)
     *   Pass 2: Sprites & multi-part Terminators/Genestealers in back-to-front painter order (depth test ON, write OFF)
     */
    if (plut_rows && base_rows) {
        for (int pass = 0; pass < 3; ++pass) {
            if (pass == 0) {
                glDepthMask(GL_TRUE);
                glDisable(GL_BLEND);
                glDisable(GL_POLYGON_OFFSET_FILL);
            } else if (pass == 1) {
                glDepthMask(GL_FALSE);
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glEnable(GL_POLYGON_OFFSET_FILL);
                glPolygonOffset(-1.0f, -2.0f);
            } else {
                glDepthMask(GL_FALSE);
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glDisable(GL_POLYGON_OFFSET_FILL);
            }

            for (int i = 0; i < n_quads; ++i) {
                const EnhQuad *q = &g_enh_scene.quads[i];
                if ((int)q->kind != pass) continue;

                GLuint tex = enh_texcache_get(q->pdat, q->w, q->h, q->pitch, q->bpp);
                if (!tex) continue;

                g_gl.ActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, tex);
                g_gl.Uniform2f(s_u3d_tex_size, (GLfloat)q->w, (GLfloat)q->h);
                g_gl.Uniform1i(s_u3d_plut_row, plut_rows[i]);
                g_gl.Uniform1i(s_u3d_base_plut_row, base_rows[i]);
                g_gl.Uniform1i(s_u3d_blend_mode, (int)q->blend_mode);
                g_gl.Uniform1i(s_u3d_thresh, (int)q->thresh);
                g_gl.Uniform1f(s_u3d_dist, q->dist);
                g_gl.Uniform1f(s_u3d_light_boost, q->light_boost);

                /* Flame/glow mode 0x18 gets warm additive-like boost on translucent pixels */
                if (pass > 0) {
                    if (q->blend_mode == 0x18u) {
                        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                    }
                }

                WorldVert verts[6];
                /* Tri 1: 0, 1, 2; Tri 2: 0, 2, 3 */
                static const int k_idx[6] = { 0, 1, 2, 0, 2, 3 };
                float z_bias = (pass == 2) ? 0.992f : 1.0f;
                for (int k = 0; k < 6; ++k) {
                    int vi = k_idx[k];
                    verts[k].x = q->pos[vi][0];
                    verts[k].y = q->pos[vi][1];
                    verts[k].z = q->pos[vi][2] * z_bias;
                    verts[k].u = q->uv[vi][0];
                    verts[k].v = q->uv[vi][1];
                }
                g_gl.BufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
                glDrawArrays(GL_TRIANGLES, 0, 6);
            }
        }
    }
    free(plut_rows);
    free(base_rows);

    glDisable(GL_POLYGON_OFFSET_FILL);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);

    /* Composite 320x240 HUD / FP Weapons / MiniScanner / Tactical Map layer */
    if (hud_pixels && hud_w > 0 && hud_h > 0) {
        g_gl.ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, s_tex_hud_idx);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, hud_pitch);
        if (s_hud_w != hud_w || s_hud_h != hud_h) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, hud_w, hud_h, 0, GL_RED, GL_UNSIGNED_BYTE, hud_pixels);
            s_hud_w = hud_w;
            s_hud_h = hud_h;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, hud_w, hud_h, GL_RED, GL_UNSIGNED_BYTE, hud_pixels);
        }
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

        g_gl.ActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, s_tex_hud_alpha);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        if (hud_w == 320 && hud_h == 240) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 320, 240, 0, GL_RED, GL_UNSIGNED_BYTE, g_enh_scene.hud_alpha);
        } else {
            uint8_t zero = 0;
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 1, 1, 0, GL_RED, GL_UNSIGNED_BYTE, &zero);
        }

        g_gl.ActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, s_tex_pal);

        /* Compute HUD strip quads in client pixel coordinates */
        float hud_verts[30 * 4];
        int nv = 0;
        float scale_43 = (float)ch / 240.0f;
        float w_43 = 320.0f * scale_43;
        if (w_43 > (float)cw) {
            scale_43 = (float)cw / 320.0f;
            w_43 = (float)cw;
        }
        float h_43 = 240.0f * scale_43;
        float cx0 = ((float)cw - w_43) * 0.5f;
        float cy0 = ((float)ch - h_43) * 0.5f;

        int use_edge_anchor = sh_enh_widescreen_active() &&
                              !g_enh.hud_4_3_safe &&
                              !g_enh_scene.is_tactical_or_ca &&
                              hud_w == 320 && hud_h == 240 &&
                              ((float)cw > w_43 + 4.0f);

        if (!use_edge_anchor) {
            push_hud_strip(hud_verts, &nv,
                           cx0, cy0, cx0 + w_43, cy0 + h_43, cw, ch,
                           0.0f, 0.0f, 1.0f, 1.0f);
        } else {
            /* Split 320x240 HUD using verified retail widget coordinates (0x0047AE60):
             *   Left-Upper  [0..112)   x [0..214)   : MiniScanner -> left edge
             *   Left-Lower  [0..84)    x [214..240) : Carried Object + scanner bottom -> left edge
             *   Center-Up   [112..234) x [0..214)   : Crosshair + Name -> centered
             *   Center-Low  [84..234)  x [214..240) : Left Weapon (84) + Freeze-Time (115..205) + Right Weapon (204..232) -> centered
             *   Right-Full  [234..320) x [0..240)   : Timer (234) + Attrition/Health (268) -> right edge
             */
            const float xLU = 112.0f;
            const float xLL = 84.0f;
            const float xR  = 234.0f;
            const float yS  = 214.0f;
            float y_split_px = cy0 + yS * scale_43;
            float margin = 8.0f * (scale_43 / 3.0f);
            float max_margin = cx0 + xLL * scale_43 - xLL * scale_43;
            if (margin < 0.0f) margin = 0.0f;
            if (margin > max_margin) margin = max_margin;

            /* Left-Upper */
            push_hud_strip(hud_verts, &nv,
                           margin, cy0, margin + xLU * scale_43, y_split_px, cw, ch,
                           0.0f, 0.0f, xLU / 320.0f, yS / 240.0f);
            /* Left-Lower */
            push_hud_strip(hud_verts, &nv,
                           margin, y_split_px, margin + xLL * scale_43, cy0 + h_43, cw, ch,
                           0.0f, yS / 240.0f, xLL / 320.0f, 1.0f);
            /* Center-Upper */
            push_hud_strip(hud_verts, &nv,
                           cx0 + xLU * scale_43, cy0, cx0 + xR * scale_43, y_split_px, cw, ch,
                           xLU / 320.0f, 0.0f, xR / 320.0f, yS / 240.0f);
            /* Center-Lower */
            push_hud_strip(hud_verts, &nv,
                           cx0 + xLL * scale_43, y_split_px, cx0 + xR * scale_43, cy0 + h_43, cw, ch,
                           xLL / 320.0f, yS / 240.0f, xR / 320.0f, 1.0f);
            /* Right-Full */
            float rw = (320.0f - xR) * scale_43;
            push_hud_strip(hud_verts, &nv,
                           (float)cw - margin - rw, cy0, (float)cw - margin, cy0 + h_43, cw, ch,
                           xR / 320.0f, 0.0f, 1.0f, 1.0f);
        }

        glViewport(0, 0, cw, ch);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        g_gl.UseProgram(s_prog_hud);
        g_gl.Uniform1i(s_uhud_idx, 0);
        g_gl.Uniform1i(s_uhud_alpha, 1);
        g_gl.Uniform1i(s_uhud_pal, 2);
        g_gl.Uniform1i(s_uhud_crt, g_enh.crt_scanlines ? 1 : 0);
        g_gl.Uniform2f(s_uhud_src_size, (GLfloat)hud_w, (GLfloat)hud_h);
        g_gl.BindVertexArray(s_vao_hud);
        g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo_hud);
        g_gl.BufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)((size_t)nv * 4u * sizeof(float)), hud_verts);
        glDrawArrays(GL_TRIANGLES, 0, nv);
        glDisable(GL_BLEND);
    }

    return 1;
}

void gl_world_shutdown(void) {
    enh_texcache_shutdown();
    if (s_tex_hud_idx)   { glDeleteTextures(1, &s_tex_hud_idx);   s_tex_hud_idx = 0; }
    if (s_tex_hud_alpha) { glDeleteTextures(1, &s_tex_hud_alpha); s_tex_hud_alpha = 0; }
    if (s_tex_pal)       { glDeleteTextures(1, &s_tex_pal);       s_tex_pal = 0; }
    if (s_vbo_3d && g_gl.DeleteBuffers)       { g_gl.DeleteBuffers(1, &s_vbo_3d);       s_vbo_3d = 0; }
    if (s_vao_3d && g_gl.DeleteVertexArrays)  { g_gl.DeleteVertexArrays(1, &s_vao_3d);  s_vao_3d = 0; }
    if (s_vbo_hud && g_gl.DeleteBuffers)      { g_gl.DeleteBuffers(1, &s_vbo_hud);      s_vbo_hud = 0; }
    if (s_vao_hud && g_gl.DeleteVertexArrays) { g_gl.DeleteVertexArrays(1, &s_vao_hud); s_vao_hud = 0; }
    if (s_prog_3d && g_gl.DeleteProgram)      { g_gl.DeleteProgram(s_prog_3d);          s_prog_3d = 0; }
    if (s_prog_hud && g_gl.DeleteProgram)     { g_gl.DeleteProgram(s_prog_hud);         s_prog_hud = 0; }
    s_hud_w = s_hud_h = 0;
    s_ready = 0;
}
