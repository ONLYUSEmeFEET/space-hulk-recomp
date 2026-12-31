/*
 * gl_world.c - Native-resolution Hor+ Widescreen OpenGL 3.3 3D renderer,
 *              16:9 Close Assault / FP-weapon / blast overlays, full-16:9 death static,
 *              and aspect-correct HUD compositor.
 */
#include "enh/gl_world.h"
#include "enh/enh_config.h"
#include "enh/enh_font.h"
#include "enh/enh_interp.h"
#include "enh/enh_pip.h"
#include "enh/enh_scene.h"
#include "enh/enh_texcache.h"
#include "enh/gl_loader.h"
#include "host/dplay_shim.h"
#include "host/hostlog.h"

#include <math.h>
#include <stdio.h>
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

static GLuint s_prog_ov;
static GLuint s_vao_ov;
static GLuint s_vbo_ov;

static GLuint s_prog_hud;
static GLuint s_vao_hud;
static GLuint s_vbo_hud;
static GLuint s_tex_hud_idx;
static GLuint s_tex_hud_alpha;
static GLuint s_tex_pal;
static int    s_hud_w;
static int    s_hud_h;

static GLuint s_prog_death;
static GLuint s_vao_death;
static GLuint s_tex_death_snap;
static int    s_death_snap_w;
static int    s_death_snap_h;

/* Squad PIP Helmet-Cam FBOs & compositor shader */
#define ENH_PIP_FBO_W 256
#define ENH_PIP_FBO_H 192
static GLuint   s_pip_fbo[ENH_PIP_MAX_SLOTS];
static GLuint   s_pip_col[ENH_PIP_MAX_SLOTS];
static GLuint   s_pip_rbo[ENH_PIP_MAX_SLOTS];
static uint32_t s_pip_rendered_gen;
static GLuint   s_prog_pip;
static GLint    s_upip_tex;
static GLint    s_upip_box_px;
static GLint    s_upip_border_col;
static GLint    s_upip_mode;
static GLint    s_upip_visor_fx;
static GLint    s_upip_time;

/* 3D shader uniforms */
static GLint s_u3d_proj;
static GLint s_u3d_zrange;
static GLint s_u3d_shake;
static GLint s_u3d_cam_xform;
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

/* Overlay shader uniforms */
static GLint s_uov_tex;
static GLint s_uov_pluts;
static GLint s_uov_pal;
static GLint s_uov_tex_size;
static GLint s_uov_plut_row;
static GLint s_uov_blend_mode;
static GLint s_uov_thresh;
static GLint s_uov_filter;
static GLint s_uov_dim;

/* HUD shader uniforms */
static GLint s_uhud_idx;
static GLint s_uhud_alpha;
static GLint s_uhud_pal;
static GLint s_uhud_crt;
static GLint s_uhud_src_size;
static GLint s_uhud_dim;

/* Death static shader uniforms */
static GLint s_ud_snap;
static GLint s_ud_band_count;
static GLint s_ud_band_h;
static GLint s_ud_tick;
static GLint s_ud_shake;
static GLint s_ud_static_col;
static GLint s_ud_bands[ENH_MAX_DEATH_BANDS];

static const char *k_world_vs =
    "#version 330 core\n"
    "layout(location = 0) in vec3 a_pos;\n"
    "layout(location = 1) in vec2 a_uv;\n"
    "out vec2 v_uv;\n"
    "out float v_z;\n"
    "uniform vec2 u_proj;\n"
    "uniform vec2 u_zrange;\n"
    "uniform vec2 u_shake;\n"
    "uniform mat4 u_cam_xform;\n"
    "void main() {\n"
    "    v_uv = a_uv;\n"
    "    vec3 p = (u_cam_xform * vec4(a_pos, 1.0)).xyz;\n"
    "    v_z = p.z;\n"
    "    gl_Position = vec4(p.x * u_proj.x + u_shake.x * p.z,\n"
    "                       p.y * u_proj.y + u_shake.y * p.z,\n"
    "                       p.z * u_zrange.x + u_zrange.y,\n"
    "                       p.z);\n"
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
    "    vec3 rgb = (pal_idx == 0) ? vec3(0.0) : texelFetch(u_pal, ivec2(pal_idx, 0), 0).rgb;\n"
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

static const char *k_ov_vs =
    "#version 330 core\n"
    "layout(location = 0) in vec2 a_pos;\n"
    "layout(location = 1) in vec2 a_uv;\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "    v_uv = a_uv;\n"
    "    gl_Position = vec4(a_pos, 0.0, 1.0);\n"
    "}\n";

static const char *k_ov_fs =
    "#version 330 core\n"
    "in vec2 v_uv;\n"
    "out vec4 frag_color;\n"
    "uniform sampler2D u_tex;\n"
    "uniform sampler2D u_pluts;\n"
    "uniform sampler2D u_pal;\n"
    "uniform vec2  u_tex_size;\n"
    "uniform int   u_plut_row;\n"
    "uniform int   u_blend_mode;\n"
    "uniform int   u_thresh;\n"
    "uniform int   u_filter;\n"
    "uniform float u_dim;\n"
    "\n"
    "vec4 eval_ov(ivec2 tc) {\n"
    "    tc = clamp(tc, ivec2(0), ivec2(u_tex_size) - ivec2(1));\n"
    "    int px = int(texelFetch(u_tex, tc, 0).r * 255.0 + 0.5);\n"
    "    float a = 1.0;\n"
    "    if (u_blend_mode == 8) {\n"
    "        if (px == 0) return vec4(0.0);\n"
    "    } else if (u_blend_mode == 16) {\n"
    "        if (px != 0) return vec4(0.0);\n"
    "    } else if (u_blend_mode == 24) {\n"
    "        if (px == 0) return vec4(0.0);\n"
    "        a = (px > u_thresh) ? 1.0 : 0.62;\n"
    "    } else if (u_blend_mode == 32) {\n"
    "        if (px == 0) return vec4(0.0);\n"
    "        a = 0.60;\n"
    "    }\n"
    "    int pal_idx = int(texelFetch(u_pluts, ivec2(px, u_plut_row), 0).r * 255.0 + 0.5);\n"
    "    vec3 rgb = (pal_idx == 0) ? vec3(0.0) : texelFetch(u_pal, ivec2(pal_idx, 0), 0).rgb;\n"
    "    return vec4(rgb, a);\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    vec4 c;\n"
    "    if (u_filter == 0) {\n"
    "        ivec2 tc = ivec2(floor(clamp(v_uv, 0.0, 0.99999) * u_tex_size));\n"
    "        c = eval_ov(tc);\n"
    "        if (c.a <= 0.001) discard;\n"
    "    } else {\n"
    "        vec2 p = clamp(v_uv, 0.0, 1.0) * u_tex_size - vec2(0.5);\n"
    "        vec2 f = fract(p);\n"
    "        ivec2 t0 = ivec2(floor(p));\n"
    "        vec4 c00 = eval_ov(t0 + ivec2(0, 0));\n"
    "        vec4 c10 = eval_ov(t0 + ivec2(1, 0));\n"
    "        vec4 c01 = eval_ov(t0 + ivec2(0, 1));\n"
    "        vec4 c11 = eval_ov(t0 + ivec2(1, 1));\n"
    "        vec4 p00 = vec4(c00.rgb * c00.a, c00.a);\n"
    "        vec4 p10 = vec4(c10.rgb * c10.a, c10.a);\n"
    "        vec4 p01 = vec4(c01.rgb * c01.a, c01.a);\n"
    "        vec4 p11 = vec4(c11.rgb * c11.a, c11.a);\n"
    "        vec4 pm = mix(mix(p00, p10, f.x), mix(p01, p11, f.x), f.y);\n"
    "        if (pm.a < 0.25) discard;\n"
    "        c = vec4(pm.rgb / max(pm.a, 0.001), (u_blend_mode == 8 || u_blend_mode == 16) ? 1.0 : pm.a);\n"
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
    "uniform float u_dim;\n"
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
    "    rgb *= u_dim;\n"
    "    frag_color = vec4(rgb, a);\n"
    "}\n";

/* Full-16:9 Terminator death visor-static shader driven by the retail band table 0x004A2760 */
static const char *k_death_vs =
    "#version 330 core\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "    vec2 pos = vec2((gl_VertexID == 1) ? 3.0 : -1.0,\n"
    "                    (gl_VertexID == 2) ? 3.0 : -1.0);\n"
    "    v_uv = vec2((pos.x + 1.0) * 0.5, (1.0 - pos.y) * 0.5);\n"
    "    gl_Position = vec4(pos, 0.0, 1.0);\n"
    "}\n";

static const char *k_death_fs =
    "#version 330 core\n"
    "in vec2 v_uv;\n"
    "out vec4 frag_color;\n"
    "uniform sampler2D u_snap;\n"
    "uniform int   u_band_count;\n"
    "uniform float u_band_h;\n"
    "uniform float u_tick;\n"
    "uniform vec2  u_shake;\n"
    "uniform vec4  u_static_col;\n"
    "uniform vec4  u_bands[8];\n" /* (y_start, y_end, center_y, step) in [0..240] units */
    "\n"
    "float hash12(vec2 p) {\n"
    "    vec3 p3 = fract(vec3(p.xyx) * 0.1031);\n"
    "    p3 += dot(p3, p3.yzx + 33.33);\n"
    "    return fract((p3.x + p3.y) * p3.z);\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    float py = v_uv.y * 240.0;\n"
    "    float row_id = floor(py);\n"
    "    float seg_id = floor(v_uv.x * 24.0);\n"
    "    float noise = hash12(vec2(seg_id + u_tick * 13.7, row_id + u_tick * 7.3));\n"
    "    float fine  = hash12(vec2(floor(v_uv.x * 320.0), row_id + u_tick * 19.1));\n"
    "\n"
    "    for (int i = 0; i < 8; ++i) {\n"
    "        if (i >= u_band_count) break;\n"
    "        vec4 b = u_bands[i];\n"
    "        float st = b.w;\n"
    "        if (st <= 0.5 || st >= u_band_h) continue;\n"
    "        float half_h = max((u_band_h / st) * 0.5, 1.0);\n"
    "        float dy0 = b.z - half_h;\n"
    "        float dy1 = b.z + half_h;\n"
    "        if (py >= dy0 && py <= dy1) {\n"
    "            float t = clamp((py - dy0) / max(dy1 - dy0, 1.0), 0.0, 1.0);\n"
    "            float sy = mix(b.x, b.y, t);\n"
    "            float gap_prob = clamp((st * 0.25) / 14.0, 0.0, 0.72);\n"
    "            if (noise < gap_prob) {\n"
    "                vec3 sc = u_static_col.rgb * (0.7 + 0.3 * fine);\n"
    "                frag_color = vec4(sc, 1.0);\n"
    "                return;\n"
    "            }\n"
    "            float jitter_x = (hash12(vec2(row_id, u_tick * 3.1 + float(i))) - 0.5) * 0.03 * (st / max(u_band_h, 1.0));\n"
    "            vec2 suv = clamp(vec2(v_uv.x + jitter_x + u_shake.x * 0.5, 1.0 - (sy / 240.0) - u_shake.y * 0.5), 0.0, 1.0);\n"
    "            vec3 col = texture(u_snap, suv).rgb;\n"
    "            frag_color = vec4(col, 1.0);\n"
    "            return;\n"
    "        }\n"
    "    }\n"
    "    /* Collapsed visor areas fill with dark signal-lost snow */\n"
    "    float snow = (fine > 0.88) ? 0.32 : (fine * 0.08);\n"
    "    frag_color = vec4(vec3(snow), 1.0);\n"
    "}\n";

static const char *k_pip_fs =
    "#version 330 core\n"
    "in vec2 v_uv;\n"
    "out vec4 frag_color;\n"
    "uniform sampler2D u_tex;\n"
    "uniform vec2  u_box_px;\n"
    "uniform vec4  u_border_col;\n"
    "uniform int   u_mode;\n"
    "uniform int   u_visor_fx;\n"
    "uniform float u_time;\n"
    "float pip_hash(vec2 p) {\n"
    "    vec3 p3 = fract(vec3(p.xyx) * 0.1031);\n"
    "    p3 += dot(p3, p3.yzx + 33.33);\n"
    "    return fract((p3.x + p3.y) * p3.z);\n"
    "}\n"
    "void main() {\n"
    "    vec2 px = v_uv * u_box_px;\n"
    "    float bw = 2.0;\n"
    "    if (px.x < bw || px.x > u_box_px.x - bw || px.y < bw || px.y > u_box_px.y - bw) {\n"
    "        frag_color = u_border_col;\n"
    "        return;\n"
    "    }\n"
    "    vec3 col;\n"
    "    if (u_mode == 1) {\n"
    "        /* KIA signal-lost animated snow static */\n"
    "        vec2 cell = floor(vec2(v_uv.x * 160.0, v_uv.y * 120.0));\n"
    "        float tstep = floor(u_time * 30.0);\n"
    "        float n = pip_hash(cell + vec2(tstep * 17.3, tstep * 31.7));\n"
    "        float band = pip_hash(vec2(floor(v_uv.y * 40.0), tstep * 7.1));\n"
    "        float snow = (n > 0.72) ? (0.45 + 0.40 * n) : (0.06 + 0.18 * n);\n"
    "        if (band > 0.90) snow *= 1.35;\n"
    "        col = vec3(snow * 0.92, snow * 0.88, snow * 0.90);\n"
    "    } else {\n"
    "        /* FBO color texture is bottom-up, v_uv is top-down */\n"
    "        vec2 tuv = vec2(v_uv.x, 1.0 - v_uv.y);\n"
    "        col = texture(u_tex, tuv).rgb;\n"
    "        if (u_visor_fx != 0) {\n"
    "            float sl = 0.88 + 0.12 * sin(px.y * 3.14159);\n"
    "            col *= sl;\n"
    "        }\n"
    "    }\n"
    "    frag_color = vec4(col, 0.96);\n"
    "}\n";

int gl_world_ensure_init(void) {
    if (s_ready) return 1;

    s_prog_3d = sh_gl_build_program(k_world_vs, k_world_fs, "world3d");
    if (!s_prog_3d) return 0;

    s_prog_ov = sh_gl_build_program(k_ov_vs, k_ov_fs, "overlay2d");
    if (!s_prog_ov) {
        g_gl.DeleteProgram(s_prog_3d); s_prog_3d = 0;
        return 0;
    }

    s_prog_hud = sh_gl_build_program(k_hud_vs, k_hud_fs, "hud2d");
    if (!s_prog_hud) {
        g_gl.DeleteProgram(s_prog_3d); s_prog_3d = 0;
        g_gl.DeleteProgram(s_prog_ov); s_prog_ov = 0;
        return 0;
    }

    s_prog_death = sh_gl_build_program(k_death_vs, k_death_fs, "deathstatic");
    if (!s_prog_death) {
        g_gl.DeleteProgram(s_prog_3d); s_prog_3d = 0;
        g_gl.DeleteProgram(s_prog_ov); s_prog_ov = 0;
        g_gl.DeleteProgram(s_prog_hud); s_prog_hud = 0;
        return 0;
    }

    s_prog_pip = sh_gl_build_program(k_ov_vs, k_pip_fs, "pipcam");
    if (s_prog_pip) {
        s_upip_tex        = g_gl.GetUniformLocation(s_prog_pip, "u_tex");
        s_upip_box_px     = g_gl.GetUniformLocation(s_prog_pip, "u_box_px");
        s_upip_border_col = g_gl.GetUniformLocation(s_prog_pip, "u_border_col");
        s_upip_mode       = g_gl.GetUniformLocation(s_prog_pip, "u_mode");
        s_upip_visor_fx   = g_gl.GetUniformLocation(s_prog_pip, "u_visor_fx");
        s_upip_time       = g_gl.GetUniformLocation(s_prog_pip, "u_time");
    }

    s_u3d_proj          = g_gl.GetUniformLocation(s_prog_3d, "u_proj");
    s_u3d_zrange        = g_gl.GetUniformLocation(s_prog_3d, "u_zrange");
    s_u3d_shake         = g_gl.GetUniformLocation(s_prog_3d, "u_shake");
    s_u3d_cam_xform     = g_gl.GetUniformLocation(s_prog_3d, "u_cam_xform");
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

    s_uov_tex           = g_gl.GetUniformLocation(s_prog_ov, "u_tex");
    s_uov_pluts         = g_gl.GetUniformLocation(s_prog_ov, "u_pluts");
    s_uov_pal           = g_gl.GetUniformLocation(s_prog_ov, "u_pal");
    s_uov_tex_size      = g_gl.GetUniformLocation(s_prog_ov, "u_tex_size");
    s_uov_plut_row      = g_gl.GetUniformLocation(s_prog_ov, "u_plut_row");
    s_uov_blend_mode    = g_gl.GetUniformLocation(s_prog_ov, "u_blend_mode");
    s_uov_thresh        = g_gl.GetUniformLocation(s_prog_ov, "u_thresh");
    s_uov_filter        = g_gl.GetUniformLocation(s_prog_ov, "u_filter");
    s_uov_dim           = g_gl.GetUniformLocation(s_prog_ov, "u_dim");

    s_uhud_idx          = g_gl.GetUniformLocation(s_prog_hud, "u_hud_idx");
    s_uhud_alpha        = g_gl.GetUniformLocation(s_prog_hud, "u_hud_alpha");
    s_uhud_pal          = g_gl.GetUniformLocation(s_prog_hud, "u_pal");
    s_uhud_crt          = g_gl.GetUniformLocation(s_prog_hud, "u_crt");
    s_uhud_src_size     = g_gl.GetUniformLocation(s_prog_hud, "u_src_size");
    s_uhud_dim          = g_gl.GetUniformLocation(s_prog_hud, "u_dim");

    s_ud_snap           = g_gl.GetUniformLocation(s_prog_death, "u_snap");
    s_ud_band_count     = g_gl.GetUniformLocation(s_prog_death, "u_band_count");
    s_ud_band_h         = g_gl.GetUniformLocation(s_prog_death, "u_band_h");
    s_ud_tick           = g_gl.GetUniformLocation(s_prog_death, "u_tick");
    s_ud_shake          = g_gl.GetUniformLocation(s_prog_death, "u_shake");
    s_ud_static_col     = g_gl.GetUniformLocation(s_prog_death, "u_static_col");
    for (int i = 0; i < ENH_MAX_DEATH_BANDS; ++i) {
        char uname[32];
        snprintf(uname, sizeof(uname), "u_bands[%d]", i);
        s_ud_bands[i] = g_gl.GetUniformLocation(s_prog_death, uname);
    }

    /* 3D quad VAO / VBO */
    g_gl.GenVertexArrays(1, &s_vao_3d);
    g_gl.GenBuffers(1, &s_vbo_3d);
    g_gl.BindVertexArray(s_vao_3d);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo_3d);
    g_gl.BufferData(GL_ARRAY_BUFFER, sizeof(WorldVert) * 6, NULL, GL_STREAM_DRAW);
    g_gl.EnableVertexAttribArray(0);
    g_gl.VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(WorldVert), (const void *)0);
    g_gl.EnableVertexAttribArray(1);
    g_gl.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(WorldVert), (const void *)(3 * sizeof(float)));

    /* Overlay quad VAO / VBO (6 verts, 4 floats/vert: x, y, u, v) */
    g_gl.GenVertexArrays(1, &s_vao_ov);
    g_gl.GenBuffers(1, &s_vbo_ov);
    g_gl.BindVertexArray(s_vao_ov);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo_ov);
    g_gl.BufferData(GL_ARRAY_BUFFER, sizeof(float) * 4 * 6, NULL, GL_STREAM_DRAW);
    g_gl.EnableVertexAttribArray(0);
    g_gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (const void *)0);
    g_gl.EnableVertexAttribArray(1);
    g_gl.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (const void *)(2 * sizeof(float)));

    /* HUD quad VAO / VBO (up to 5 strips * 6 verts = 30 verts) */
    g_gl.GenVertexArrays(1, &s_vao_hud);
    g_gl.GenBuffers(1, &s_vbo_hud);
    g_gl.BindVertexArray(s_vao_hud);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo_hud);
    g_gl.BufferData(GL_ARRAY_BUFFER, sizeof(float) * 4 * 30, NULL, GL_STREAM_DRAW);
    g_gl.EnableVertexAttribArray(0);
    g_gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (const void *)0);
    g_gl.EnableVertexAttribArray(1);
    g_gl.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (const void *)(2 * sizeof(float)));

    /* Death static VAO + snapshot texture */
    g_gl.GenVertexArrays(1, &s_vao_death);
    glGenTextures(1, &s_tex_death_snap);
    glBindTexture(GL_TEXTURE_2D, s_tex_death_snap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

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

    /* Allocate 4 offscreen FBOs (256x192 4:3) for squadmate PIP helmet-cams */
    if (g_gl.GenFramebuffers && g_gl.GenRenderbuffers) {
        g_gl.GenFramebuffers(ENH_PIP_MAX_SLOTS, s_pip_fbo);
        glGenTextures(ENH_PIP_MAX_SLOTS, s_pip_col);
        g_gl.GenRenderbuffers(ENH_PIP_MAX_SLOTS, s_pip_rbo);
        for (int i = 0; i < ENH_PIP_MAX_SLOTS; ++i) {
            glBindTexture(GL_TEXTURE_2D, s_pip_col[i]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, ENH_PIP_FBO_W, ENH_PIP_FBO_H,
                         0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

            g_gl.BindRenderbuffer(GL_RENDERBUFFER, s_pip_rbo[i]);
            g_gl.RenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, ENH_PIP_FBO_W, ENH_PIP_FBO_H);

            g_gl.BindFramebuffer(GL_FRAMEBUFFER, s_pip_fbo[i]);
            g_gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_pip_col[i], 0);
            g_gl.FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, s_pip_rbo[i]);
        }
        g_gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
        g_gl.BindRenderbuffer(GL_RENDERBUFFER, 0);
    }
    s_pip_rendered_gen = 0;

    enh_texcache_init();
    enh_font_init();
    s_ready = 1;
    hl_log("gl_world: OpenGL 3.3 3D renderer, 16:9 overlays, death static & HUD initialized");
    return 1;
}

static void push_2d_quad(float *out, int *nv,
                         float x0_px, float y0_px, float x1_px, float y1_px,
                         int cw, int ch,
                         float u0, float v0, float u1, float v1) {
    float nx0 = (x0_px / (float)cw) * 2.0f - 1.0f;
    float nx1 = (x1_px / (float)cw) * 2.0f - 1.0f;
    float ny0 = 1.0f - (y0_px / (float)ch) * 2.0f;
    float ny1 = 1.0f - (y1_px / (float)ch) * 2.0f;

    float *p = out + (*nv) * 4;
    p[0] = nx0; p[1] = ny0; p[2] = u0; p[3] = v0; p += 4;
    p[0] = nx1; p[1] = ny0; p[2] = u1; p[3] = v0; p += 4;
    p[0] = nx1; p[1] = ny1; p[2] = u1; p[3] = v1; p += 4;
    p[0] = nx0; p[1] = ny0; p[2] = u0; p[3] = v0; p += 4;
    p[0] = nx1; p[1] = ny1; p[2] = u1; p[3] = v1; p += 4;
    p[0] = nx0; p[1] = ny1; p[2] = u0; p[3] = v1; p += 4;
    *nv += 6;
}

static void compute_overlay_rect(const EnhOverlayQuad *ov, int vp_w, int vp_h,
                                 float shake_x, float shake_y,
                                 float *ox0, float *oy0, float *ox1, float *oy1) {
    float fvw = (float)vp_w;
    float fvh = (float)vp_h;
    float scale_y = fvh / 240.0f;
    float aspect = (fvh > 0.0f) ? (fvw / fvh) : (4.0f / 3.0f);
    float aspect_ratio = aspect / (4.0f / 3.0f);
    if (aspect_ratio < 1.0f) aspect_ratio = 1.0f;

    float sx_px = shake_x * (fvw * 0.5f);
    float sy_px = -shake_y * (fvh * 0.5f);

    if (ov->anchor == ENH_OV_FULL_COVER) {
        /* Close Assault Genestealer: strict 1:1 aspect-preserving cover zoom (zero horizontal
         * stretch). Fills full widescreen width so claws/shoulders never hit a 4:3 cutoff,
         * anchored near the top so the head/eyes/jaws stay framed while extra height extends
         * naturally off the bottom edge behind the HUD. */
        float scale  = (fvw / 320.0f > fvh / 240.0f) ? (fvw / 320.0f) : (fvh / 240.0f);
        float w_draw = 320.0f * scale;
        float h_draw = 240.0f * scale;
        float x_pad  = (fvw - w_draw) * 0.5f;
        float y_pad  = (fvh - h_draw) * 0.08f;
        *ox0 = x_pad + (ov->x0 / 320.0f) * w_draw + sx_px;
        *ox1 = x_pad + (ov->x1 / 320.0f) * w_draw + sx_px;
        *oy0 = y_pad + (ov->y0 / 240.0f) * h_draw + sy_px;
        *oy1 = y_pad + (ov->y1 / 240.0f) * h_draw + sy_px;
    } else if (ov->anchor == ENH_OV_LEFT_WEAPON) {
        /* Left-hand weapon: strict 1:1 aspect ratio (zero stretch), anchored off left
         * widescreen edge whenever x0 <= 0 while scaling uniformly to reach center. */
        float u_scale = scale_y * ((aspect_ratio > 1.15f) ? 1.15f : aspect_ratio);
        float w_draw  = (ov->x1 - ov->x0) * u_scale;
        float h_draw  = (ov->y1 - ov->y0) * u_scale;
        float tip_x   = (ov->x1 / 320.0f) * fvw;
        float left_x  = tip_x - w_draw;
        if (ov->x0 <= 0.0f && left_x > 0.0f) {
            left_x = 0.0f;
        }
        float bot_y = ov->y1 * scale_y;
        *ox0 = left_x + sx_px;
        *ox1 = left_x + w_draw + sx_px;
        *oy0 = bot_y - h_draw + sy_px;
        *oy1 = bot_y + sy_px;
    } else if (ov->anchor == ENH_OV_RIGHT_WEAPON) {
        /* Right-hand weapon (mirrored across 320): strict 1:1 aspect ratio (zero stretch),
         * anchored off right widescreen edge whenever x0 <= 0. */
        float u_scale = scale_y * ((aspect_ratio > 1.15f) ? 1.15f : aspect_ratio);
        float w_draw  = (ov->x1 - ov->x0) * u_scale;
        float h_draw  = (ov->y1 - ov->y0) * u_scale;
        float tip_x   = ((320.0f - ov->x1) / 320.0f) * fvw;
        float right_x = tip_x + w_draw;
        if (ov->x0 <= 0.0f && right_x < fvw) {
            right_x = fvw;
        }
        float bot_y = ov->y1 * scale_y;
        *ox0 = right_x - w_draw + sx_px;
        *ox1 = right_x + sx_px;
        *oy0 = bot_y - h_draw + sy_px;
        *oy1 = bot_y + sy_px;
    } else {
        /* ENH_OV_FULL_STRETCH (self-destruct explosion flame quads) */
        *ox0 = (ov->x0 / 320.0f) * fvw + sx_px;
        *ox1 = (ov->x1 / 320.0f) * fvw + sx_px;
        *oy0 = (ov->y0 / 240.0f) * fvh + sy_px;
        *oy1 = (ov->y1 / 240.0f) * fvh + sy_px;
    }
}

static void gl_pip_update_fbos(float clear_r, float clear_g, float clear_b) {
    if (!sh_enh_pip_active() || !s_prog_pip || !s_pip_fbo[0]) return;
    if (g_enh_pip.capture_gen == s_pip_rendered_gen) return;
    s_pip_rendered_gen = g_enh_pip.capture_gen;

    static const float k_ident[16] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
    float proj_y = 256.0f / 120.0f;
    float proj_x = proj_y / (4.0f / 3.0f);
    float z_near = 4.0f, z_far = 8192.0f;
    float zr_x = (z_far + z_near) / (z_far - z_near);
    float zr_y = (-2.0f * z_far * z_near) / (z_far - z_near);

    for (int s = 0; s < g_enh_pip.slot_count && s < ENH_PIP_MAX_SLOTS; ++s) {
        const EnhPipSlot *slot = &g_enh_pip.slots[s];
        if (!slot->active || !slot->alive) continue;

        enh_plut_begin_frame();
        int nq = slot->count;
        int *prows = NULL, *brows = NULL;
        if (nq > 0) {
            prows = (int *)malloc((size_t)nq * sizeof(int));
            brows = (int *)malloc((size_t)nq * sizeof(int));
            if (prows && brows) {
                for (int i = 0; i < nq; ++i) {
                    prows[i] = enh_plut_intern(slot->quads[i].plut);
                    brows[i] = enh_plut_intern(slot->quads[i].base_plut);
                }
            }
        }
        int total_rows = 0;
        GLuint plut_tex = enh_plut_upload_and_get(&total_rows);
        (void)total_rows;

        g_gl.BindFramebuffer(GL_FRAMEBUFFER, s_pip_fbo[s]);
        glDisable(GL_SCISSOR_TEST);
        glViewport(0, 0, ENH_PIP_FBO_W, ENH_PIP_FBO_H);
        glClearColor(clear_r, clear_g, clear_b, 1.0f);
        glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDisable(GL_CULL_FACE);

        g_gl.UseProgram(s_prog_3d);
        g_gl.Uniform2f(s_u3d_proj, proj_x, proj_y);
        g_gl.Uniform2f(s_u3d_zrange, zr_x, zr_y);
        g_gl.Uniform2f(s_u3d_shake, 0.0f, 0.0f);
        g_gl.UniformMatrix4fv(s_u3d_cam_xform, 1, GL_FALSE, k_ident);
        g_gl.Uniform1i(s_u3d_tex, 0);
        g_gl.Uniform1i(s_u3d_pluts, 1);
        g_gl.Uniform1i(s_u3d_pal, 2);
        g_gl.Uniform1i(s_u3d_filter, (g_enh.texture_filter == ENH_FILTER_LINEAR) ? 1 : 0);
        g_gl.Uniform1i(s_u3d_light_mode, (g_enh.lighting_mode == ENH_LIGHT_SMOOTH) ? 1 : 0);
        g_gl.Uniform1f(s_u3d_dim, 1.0f);

        g_gl.ActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, plut_tex);
        g_gl.ActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, s_tex_pal);
        g_gl.ActiveTexture(GL_TEXTURE0);

        g_gl.BindVertexArray(s_vao_3d);
        g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo_3d);

        if (prows && brows) {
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

                for (int i = 0; i < nq; ++i) {
                    const EnhQuad *q = &slot->quads[i];
                    if ((int)q->kind != pass) continue;
                    GLuint tex = enh_texcache_get(q->pdat, q->w, q->h, q->pitch, q->bpp);
                    if (!tex) continue;

                    g_gl.ActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, tex);
                    g_gl.Uniform2f(s_u3d_tex_size, (GLfloat)q->w, (GLfloat)q->h);
                    g_gl.Uniform1i(s_u3d_plut_row, prows[i]);
                    g_gl.Uniform1i(s_u3d_base_plut_row, brows[i]);
                    g_gl.Uniform1i(s_u3d_blend_mode, (int)q->blend_mode);
                    g_gl.Uniform1i(s_u3d_thresh, (int)q->thresh);
                    g_gl.Uniform1f(s_u3d_dist, q->dist);
                    g_gl.Uniform1f(s_u3d_light_boost, q->light_boost);

                    WorldVert verts[6];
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
        glDepthMask(GL_TRUE);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDisable(GL_BLEND);
        free(prows);
        free(brows);
    }
    g_gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
}

static void gl_pip_clear_rects(void) {
    for (int i = 0; i < ENH_PIP_MAX_SLOTS; ++i) {
        g_enh_pip.slots[i].screen_w = 0.0f;
        g_enh_pip.slots[i].screen_h = 0.0f;
    }
}

static void gl_pip_composite(int cw, int ch) {
    if (!sh_enh_pip_active() || !s_prog_pip || !s_pip_fbo[0]) { gl_pip_clear_rects(); return; }
    if (g_enh_pip.slot_count <= 0) { gl_pip_clear_rects(); return; }
    /* Keep visible in 1st-person & Close Assault; auto-hide on Tactical Map, Pause, Death, Fade. */
    if (g_enh_scene.death_static_active || g_enh_scene.fade_out_active) { gl_pip_clear_rects(); return; }
    if (g_enh_scene.dim_factor < 0.95f) { gl_pip_clear_rects(); return; }
    if (*(volatile uint32_t *)(uintptr_t)0x004A4F34u != 0u) { gl_pip_clear_rects(); return; }

    float size_frac = 0.180f;
    if (g_enh.pip_size == ENH_PIP_SMALL)      size_frac = 0.145f;
    else if (g_enh.pip_size == ENH_PIP_LARGE) size_frac = 0.215f;

    float box_h = (float)ch * size_frac;
    float box_w = box_h * (4.0f / 3.0f);
    float pad   = (float)ch * 0.012f;
    if (pad < 8.0f) pad = 8.0f;

    int count = g_enh_pip.slot_count;
    if (count > ENH_PIP_MAX_SLOTS) count = ENH_PIP_MAX_SLOTS;

    if (g_enh.pip_layout == ENH_PIP_TOP) {
        float total_w = (float)count * box_w + (float)(count - 1) * pad;
        float max_w   = (float)cw - 2.0f * pad;
        if (total_w > max_w && total_w > 1.0f) {
            float s = max_w / total_w;
            box_w *= s;
            box_h *= s;
            pad   *= s;
        }
    }

    double now = enh_pip_now_sec();
    float pulse = 0.5f + 0.5f * sinf((float)(now * 9.0));
    float font_scale = box_h * 0.025f;
    if (font_scale < 2.2f) font_scale = 2.2f;
    if (font_scale > 4.2f) font_scale = 4.2f;

    glViewport(0, 0, cw, ch);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    for (int i = 0; i < count; ++i) {
        EnhPipSlot *slot = &g_enh_pip.slots[i];
        if (!slot->active) { slot->screen_w = 0.0f; slot->screen_h = 0.0f; continue; }

        float x0 = 0.0f, y0 = 0.0f;
        if (g_enh.pip_layout == ENH_PIP_TOP) {
            float total_w = (float)count * box_w + (float)(count - 1) * pad;
            float start_x = ((float)cw - total_w) * 0.5f;
            x0 = start_x + (float)i * (box_w + pad);
            y0 = pad;
        } else if (g_enh.pip_layout == ENH_PIP_SIDES) {
            if (i < 2) {
                x0 = pad;
                y0 = pad + (float)i * (box_h + pad);
            } else {
                x0 = (float)cw - pad - box_w;
                y0 = pad + (float)(i - 2) * (box_h + pad);
            }
        } else {
            /* ENH_PIP_RIGHT_GRID: 2x2 grid in top-right corner */
            int cols = (count <= 1) ? 1 : 2;
            int col  = i % 2;
            int row  = i / 2;
            float grid_x0 = (float)cw - pad - (float)cols * box_w - (float)(cols - 1) * pad;
            x0 = grid_x0 + (float)col * (box_w + pad);
            y0 = pad + (float)row * (box_h + pad);
        }

        slot->screen_x = x0;
        slot->screen_y = y0;
        slot->screen_w = box_w;
        slot->screen_h = box_h;

        float br = 0.36f, bg = 0.40f, bb = 0.44f, ba = 0.92f;
        int alert = slot->alive && (slot->in_ca || now < slot->dmg_alert_until);
        if (!slot->alive) {
            br = 0.62f; bg = 0.12f; bb = 0.12f; ba = 0.95f;
        } else if (alert) {
            br = 0.72f + 0.28f * pulse;
            bg = 0.08f + 0.10f * pulse;
            bb = 0.06f;
            ba = 1.0f;
        }

        float verts[6 * 4];
        int nv = 0;
        push_2d_quad(verts, &nv, x0, y0, x0 + box_w, y0 + box_h, cw, ch, 0.0f, 0.0f, 1.0f, 1.0f);

        g_gl.UseProgram(s_prog_pip);
        g_gl.ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, s_pip_col[i]);
        g_gl.Uniform1i(s_upip_tex, 0);
        g_gl.Uniform2f(s_upip_box_px, box_w, box_h);
        g_gl.Uniform4f(s_upip_border_col, br, bg, bb, ba);
        g_gl.Uniform1i(s_upip_mode, slot->alive ? 0 : 1);
        g_gl.Uniform1i(s_upip_visor_fx, g_enh.pip_visor_fx ? 1 : 0);
        g_gl.Uniform1f(s_upip_time, (GLfloat)now);

        g_gl.BindVertexArray(s_vao_ov);
        g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo_ov);
        g_gl.BufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        /* Crisp marine name tag (top-left inside box) */
        if (slot->name[0]) {
            float name_scale = font_scale;
            float max_tw = box_w - 12.0f;
            float tw = enh_font_measure_w(slot->name, name_scale);
            if (tw > max_tw && tw > 1.0f) {
                name_scale *= (max_tw / tw);
            }
            float nr = slot->alive ? (alert ? 1.0f : 1.0f) : 0.95f;
            float ng = slot->alive ? (alert ? 0.35f : 1.0f) : 0.28f;
            float nb = slot->alive ? (alert ? 0.28f : 1.0f) : 0.24f;
            enh_font_draw(cw, ch, x0 + 6.0f, y0 + 6.0f, name_scale, nr, ng, nb, 1.0f, 1, slot->name);
        }
    }
    glDisable(GL_BLEND);
}

static void gl_mp_hud_pill(int cw, int ch) {
    if (!sh_enh_enabled() || cw <= 0 || ch <= 0) return;
    ShdpNetSnapshot ns;
    dplay_get_net_snapshot(&ns);
    if (!ns.active) return;

    char txt[80];
    float tr = 0.35f, tg = 0.95f, tb = 0.45f; /* green = low ping / sync OK */
    if (ns.session_lost) {
        snprintf(txt, sizeof(txt), "MP: LINK LOST");
        tr = 1.0f; tg = 0.25f; tb = 0.22f;
    } else if (ns.is_host) {
        uint32_t max_rtt = 0;
        int remote = 0;
        for (int i = 0; i < ns.peer_count; ++i) {
            if (!ns.peers[i].is_local) {
                ++remote;
                if (ns.peers[i].rtt_ms > max_rtt) max_rtt = ns.peers[i].rtt_ms;
            }
        }
        if (remote > 0 && max_rtt > 0) {
            snprintf(txt, sizeof(txt), "MP HOST  %dP  %uMS", ns.peer_count, (unsigned)max_rtt);
            if (max_rtt > 120u)      { tr = 1.0f; tg = 0.30f; tb = 0.25f; }
            else if (max_rtt > 60u)  { tr = 0.98f; tg = 0.78f; tb = 0.24f; }
        } else {
            snprintf(txt, sizeof(txt), "MP HOST  %dP", ns.peer_count > 0 ? ns.peer_count : 1);
        }
    } else {
        if (ns.host_rtt_ms > 0) {
            snprintf(txt, sizeof(txt), "MP CLIENT  %uMS", (unsigned)ns.host_rtt_ms);
            if (ns.host_rtt_ms > 120u)     { tr = 1.0f; tg = 0.30f; tb = 0.25f; }
            else if (ns.host_rtt_ms > 60u) { tr = 0.98f; tg = 0.78f; tb = 0.24f; }
        } else {
            snprintf(txt, sizeof(txt), "MP CLIENT");
        }
    }

    float fscale = (ch >= 720) ? 1.5f : 1.0f;
    float tw = enh_font_measure_w(txt, fscale);
    float px = ((float)cw - tw) * 0.5f;
    /* Place at top-center unless Top-Row PIPs are active, in which case sit neatly below them. */
    float py = 10.0f;
    if (sh_enh_pip_active() && g_enh_pip.slot_count > 0 && g_enh.pip_layout == ENH_PIP_TOP) {
        py = g_enh_pip.slots[0].screen_y + g_enh_pip.slots[0].screen_h + 8.0f;
    }

    glViewport(0, 0, cw, ch);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    enh_font_draw(cw, ch, px, py, fscale, tr, tg, tb, 0.95f, 1, txt);
    glDisable(GL_BLEND);
}

int gl_world_render_frame(int cw, int ch,
                          const uint8_t *hud_pixels, int hud_w, int hud_h, int hud_pitch,
                          const PALETTEENTRY *pal256) {
    if (!gl_world_ensure_init()) return 0;
    if (cw <= 0 || ch <= 0) return 0;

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

    /* Resolve stage clear color (e.g., white fog on ice tilesets via 0x004A2808). */
    float clr_r = 0.0f, clr_g = 0.0f, clr_b = 0.0f;
    if (pal256 && g_enh_scene.clear_color_idx != 0u) {
        const PALETTEENTRY *pe = &pal256[g_enh_scene.clear_color_idx];
        clr_r = (float)pe->peRed   / 255.0f;
        clr_g = (float)pe->peGreen / 255.0f;
        clr_b = (float)pe->peBlue  / 255.0f;
    }

    /* Update squadmate PIP FBOs once per 12.5 Hz sim tick before building main-scene PLUTs. */
    gl_pip_update_fbos(clr_r, clr_g, clr_b);

    g_gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, cw, ch);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (clr_r > 0.0f || clr_g > 0.0f || clr_b > 0.0f) {
        float dm = g_enh_scene.dim_factor;
        glEnable(GL_SCISSOR_TEST);
        glScissor(vp_x, vp_y, vp_w, vp_h);
        glClearColor(clr_r * dm, clr_g * dm, clr_b * dm, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);
    }

    /* Build per-frame PLUT atlas for both 3D quads and 16:9 overlays */
    enh_plut_begin_frame();
    int n_quads = g_enh_scene.count;
    int n_ov    = g_enh_scene.overlay_count;
    int *plut_rows = NULL;
    int *base_rows = NULL;
    int  ov_plut_rows[ENH_MAX_OVERLAYS];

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
    for (int i = 0; i < n_ov; ++i) {
        ov_plut_rows[i] = enh_plut_intern(g_enh_scene.overlays[i].plut);
    }
    int total_plut_rows = 0;
    GLuint plut_tex = enh_plut_upload_and_get(&total_plut_rows);
    (void)total_plut_rows;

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

    float interp_alpha = enh_interp_get_alpha();
    float shake_scale = 1.0f - 0.5f * interp_alpha;
    g_gl.UseProgram(s_prog_3d);
    g_gl.Uniform2f(s_u3d_proj, proj_x, proj_y);
    g_gl.Uniform2f(s_u3d_zrange, zr_x, zr_y);
    g_gl.Uniform2f(s_u3d_shake, g_enh_scene.shake_x * shake_scale, g_enh_scene.shake_y * shake_scale);
    {
        float cam_m[16];
        enh_interp_get_mat4(cam_m);
        g_gl.UniformMatrix4fv(s_u3d_cam_xform, 1, GL_FALSE, cam_m);
    }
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
    g_gl.ActiveTexture(GL_TEXTURE0);

    g_gl.BindVertexArray(s_vao_3d);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo_3d);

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

                WorldVert verts[6];
                static const int k_idx[6] = { 0, 1, 2, 0, 2, 3 };
                float z_bias = (pass == 2) ? 0.992f : 1.0f;
                float ent_off[3] = { 0.0f, 0.0f, 0.0f };
                if (pass == 2 && interp_alpha > 0.0005f && q->ent_va != 0u) {
                    const uint32_t *e = (const uint32_t *)q->ent_va;
                    if ((*e & 0x80000000u) != 0u) {
                        int32_t dx_fp = (int32_t)e[1] - q->ent_x0;
                        int32_t dy_fp = (int32_t)e[2] - q->ent_y0;
                        if (dx_fp >= -0x10000 && dx_fp <= 0x10000 &&
                            dy_fp >= -0x10000 && dy_fp <= 0x10000 &&
                            (dx_fp != 0 || dy_fp != 0)) {
                            float d_world[3];
                            d_world[0] =  interp_alpha * (float)dx_fp * (320.0f / 65536.0f);
                            d_world[1] =  0.0f;
                            d_world[2] = -interp_alpha * (float)dy_fp * (320.0f / 65536.0f);
                            if (q->ent_va >= 0x0045C190u && q->ent_va < 0x0045C7A8u) {
                                int32_t dz_fp = (int32_t)e[7] - q->ent_z0;
                                if (dz_fp >= -0x10000 && dz_fp <= 0x10000) {
                                    d_world[1] = interp_alpha * (float)dz_fp * (320.0f / 65536.0f);
                                }
                            }
                            enh_interp_world_delta_to_scene(d_world, ent_off);
                        }
                    }
                }
                for (int k = 0; k < 6; ++k) {
                    int vi = k_idx[k];
                    verts[k].x = q->pos[vi][0] + ent_off[0];
                    verts[k].y = q->pos[vi][1] + ent_off[1];
                    verts[k].z = (q->pos[vi][2] + ent_off[2]) * z_bias;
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

    /* Render native 16:9 screen-space overlays (Close Assault Genestealer, FP weapons, blast) */
    if (n_ov > 0) {
        glViewport(vp_x, vp_y, vp_w, vp_h);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        g_gl.UseProgram(s_prog_ov);
        g_gl.Uniform1i(s_uov_tex, 0);
        g_gl.Uniform1i(s_uov_pluts, 1);
        g_gl.Uniform1i(s_uov_pal, 2);
        g_gl.Uniform1i(s_uov_filter, (g_enh.texture_filter == ENH_FILTER_LINEAR) ? 1 : 0);
        g_gl.Uniform1f(s_uov_dim, g_enh_scene.dim_factor);

        g_gl.ActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, plut_tex);
        g_gl.ActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, s_tex_pal);
        g_gl.ActiveTexture(GL_TEXTURE0);

        g_gl.BindVertexArray(s_vao_ov);
        g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo_ov);

        for (int i = 0; i < n_ov; ++i) {
            const EnhOverlayQuad *ov = &g_enh_scene.overlays[i];
            GLuint tex = enh_texcache_get_ex(ov->pdat, ov->w, ov->h, ov->pitch, ov->bpp, ov->force_refresh);
            if (!tex) continue;

            /* Interpolate FP weapon swings at 60/165+ FPS while roaming/bashing doors,
             * and drop to 12.5 Hz during active Genestealer Close Assault (0x0049D4F0 != 0)
             * so weapon cadence matches the Genestealer Close Assault cels. */
            int in_ca = (*(volatile int32_t *)(uintptr_t)0x0049D4F0u != 0);
            EnhOverlayQuad ov_eval = *ov;
            if (!in_ca && interp_alpha > 0.0005f && ov->has_interp) {
                ov_eval.x0 = ov->x0 + (ov->target_x0 - ov->x0) * interp_alpha;
                ov_eval.y0 = ov->y0 + (ov->target_y0 - ov->y0) * interp_alpha;
                ov_eval.x1 = ov->x1 + (ov->target_x1 - ov->x1) * interp_alpha;
                ov_eval.y1 = ov->y1 + (ov->target_y1 - ov->y1) * interp_alpha;
            }
            float ox0, oy0, ox1, oy1;
            compute_overlay_rect(&ov_eval, vp_w, vp_h,
                                 g_enh_scene.shake_x * shake_scale,
                                 g_enh_scene.shake_y * shake_scale,
                                 &ox0, &oy0, &ox1, &oy1);
            float u0 = ov->flip_x ? 1.0f : 0.0f;
            float u1 = ov->flip_x ? 0.0f : 1.0f;
            float ov_verts[6 * 4];
            int nv = 0;
            push_2d_quad(ov_verts, &nv, ox0, oy0, ox1, oy1, vp_w, vp_h, u0, 0.0f, u1, 1.0f);

            g_gl.ActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, tex);
            g_gl.Uniform2f(s_uov_tex_size, (GLfloat)ov->w, (GLfloat)ov->h);
            g_gl.Uniform1i(s_uov_plut_row, ov_plut_rows[i]);
            g_gl.Uniform1i(s_uov_blend_mode, (int)ov->blend_mode);
            g_gl.Uniform1i(s_uov_thresh, (int)ov->thresh);

            g_gl.BufferSubData(GL_ARRAY_BUFFER, 0, sizeof(ov_verts), ov_verts);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
        glDisable(GL_BLEND);
    }

    /* Composite 320x240 HUD / MiniScanner / Tactical Map layer.
     * If hud_pixels == NULL (death-static snapshot or fade-out), reuse the last uploaded clean HUD. */
    int reuse_hud = (hud_pixels == NULL && s_hud_w == 320 && s_hud_h == 240);
    int draw_hud_w = reuse_hud ? s_hud_w : hud_w;
    int draw_hud_h = reuse_hud ? s_hud_h : hud_h;
    if ((hud_pixels && hud_w > 0 && hud_h > 0) || reuse_hud) {
        g_gl.ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, s_tex_hud_idx);
        if (!reuse_hud) {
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
        }

        g_gl.ActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, s_tex_hud_alpha);
        if (!reuse_hud) {
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            if (hud_w == 320 && hud_h == 240) {
                glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 320, 240, 0, GL_RED, GL_UNSIGNED_BYTE, g_enh_scene.hud_alpha);
            } else {
                uint8_t zero = 0;
                glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 1, 1, 0, GL_RED, GL_UNSIGNED_BYTE, &zero);
            }
        }

        g_gl.ActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, s_tex_pal);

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
                              draw_hud_w == 320 && draw_hud_h == 240 &&
                              ((float)cw > w_43 + 4.0f);

        if (!use_edge_anchor) {
            push_2d_quad(hud_verts, &nv,
                         cx0, cy0, cx0 + w_43, cy0 + h_43, cw, ch,
                         0.0f, 0.0f, 1.0f, 1.0f);
        } else {
            const float xLU = 112.0f;
            const float xLL = 84.0f;
            const float xR  = 234.0f;
            const float yS  = 214.0f;
            float y_split_px = cy0 + yS * scale_43;
            float margin = 8.0f * (scale_43 / 3.0f);
            float max_margin = cx0;
            if (margin < 0.0f) margin = 0.0f;
            if (margin > max_margin) margin = max_margin;

            push_2d_quad(hud_verts, &nv,
                         margin, cy0, margin + xLU * scale_43, y_split_px, cw, ch,
                         0.0f, 0.0f, xLU / 320.0f, yS / 240.0f);
            push_2d_quad(hud_verts, &nv,
                         margin, y_split_px, margin + xLL * scale_43, cy0 + h_43, cw, ch,
                         0.0f, yS / 240.0f, xLL / 320.0f, 1.0f);
            push_2d_quad(hud_verts, &nv,
                         cx0 + xLU * scale_43, cy0, cx0 + xR * scale_43, y_split_px, cw, ch,
                         xLU / 320.0f, 0.0f, xR / 320.0f, yS / 240.0f);
            push_2d_quad(hud_verts, &nv,
                         cx0 + xLL * scale_43, y_split_px, cx0 + xR * scale_43, cy0 + h_43, cw, ch,
                         xLL / 320.0f, yS / 240.0f, xR / 320.0f, 1.0f);
            float rw = (320.0f - xR) * scale_43;
            push_2d_quad(hud_verts, &nv,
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
        g_gl.Uniform2f(s_uhud_src_size, (GLfloat)draw_hud_w, (GLfloat)draw_hud_h);
        g_gl.Uniform1f(s_uhud_dim, g_enh_scene.hud_dim);
        g_gl.BindVertexArray(s_vao_hud);
        g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo_hud);
        g_gl.BufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)((size_t)nv * 4u * sizeof(float)), hud_verts);
        glDrawArrays(GL_TRIANGLES, 0, nv);
        glDisable(GL_BLEND);
    }

    /* Composite squadmate PIP helmet-cam feeds on top of gameplay HUD. */
    gl_pip_composite(cw, ch);

    /* Live MP Ping / Sync Status HUD pill (active only during UDP multiplayer). */
    gl_mp_hud_pill(cw, ch);

    return 1;
}

int gl_world_render_death_static(int cw, int ch,
                                 const uint8_t *hud_pixels, int hud_w, int hud_h, int hud_pitch,
                                 const PALETTEENTRY *pal256) {
    if (!gl_world_ensure_init() || cw <= 0 || ch <= 0) return 0;

    /* On first death-static frame, render the frozen 16:9 HD frame once (unshaken, reusing
     * the clean pre-death HUD texture) and snapshot it from the backbuffer. */
    (void)hud_pixels; (void)hud_w; (void)hud_h; (void)hud_pitch;
    if (g_enh_scene.death_static_need_snap || s_death_snap_w != cw || s_death_snap_h != ch) {
        float saved_sx = g_enh_scene.shake_x;
        float saved_sy = g_enh_scene.shake_y;
        g_enh_scene.shake_x = 0.0f;
        g_enh_scene.shake_y = 0.0f;
        gl_world_render_frame(cw, ch, NULL, 0, 0, 0, pal256);
        g_enh_scene.shake_x = saved_sx;
        g_enh_scene.shake_y = saved_sy;
        glBindTexture(GL_TEXTURE_2D, s_tex_death_snap);
        glReadBuffer(GL_BACK);
        glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 0, 0, cw, ch, 0);
        s_death_snap_w = cw;
        s_death_snap_h = ch;
        g_enh_scene.death_static_need_snap = 0;
    }

    g_gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, cw, ch);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    g_gl.UseProgram(s_prog_death);
    g_gl.ActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_tex_death_snap);
    g_gl.Uniform1i(s_ud_snap, 0);

    int bc = g_enh_scene.death_band_count;
    if (bc > ENH_MAX_DEATH_BANDS) bc = ENH_MAX_DEATH_BANDS;
    float death_alpha = enh_interp_get_alpha();
    g_gl.Uniform1i(s_ud_band_count, bc);
    g_gl.Uniform1f(s_ud_band_h, (GLfloat)(g_enh_scene.death_band_height > 0 ? g_enh_scene.death_band_height : 48));
    g_gl.Uniform1f(s_ud_tick, (GLfloat)g_enh_scene.death_static_tick + death_alpha);
    g_gl.Uniform2f(s_ud_shake, g_enh_scene.shake_x * (1.0f - 0.5f * death_alpha),
                               g_enh_scene.shake_y * (1.0f - 0.5f * death_alpha));

    float sr = 0.85f, sg = 0.85f, sb = 0.88f;
    if (pal256) {
        sr = pal256[1].peRed / 255.0f;
        sg = pal256[1].peGreen / 255.0f;
        sb = pal256[1].peBlue / 255.0f;
        if (sr + sg + sb < 0.25f) { sr = 0.80f; sg = 0.82f; sb = 0.85f; }
    }
    g_gl.Uniform4f(s_ud_static_col, sr, sg, sb, 1.0f);

    for (int i = 0; i < bc; ++i) {
        const EnhDeathBand *b = &g_enh_scene.death_bands[i];
        g_gl.Uniform4f(s_ud_bands[i], (GLfloat)b->y_start, (GLfloat)b->y_end,
                       (GLfloat)b->center_y, (GLfloat)b->step);
    }

    g_gl.BindVertexArray(s_vao_death);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    return 1;
}

void gl_world_shutdown(void) {
    enh_font_shutdown();
    enh_texcache_shutdown();
    if (s_pip_fbo[0] && g_gl.DeleteFramebuffers) {
        g_gl.DeleteFramebuffers(ENH_PIP_MAX_SLOTS, s_pip_fbo);
        memset(s_pip_fbo, 0, sizeof(s_pip_fbo));
    }
    if (s_pip_col[0]) {
        glDeleteTextures(ENH_PIP_MAX_SLOTS, s_pip_col);
        memset(s_pip_col, 0, sizeof(s_pip_col));
    }
    if (s_pip_rbo[0] && g_gl.DeleteRenderbuffers) {
        g_gl.DeleteRenderbuffers(ENH_PIP_MAX_SLOTS, s_pip_rbo);
        memset(s_pip_rbo, 0, sizeof(s_pip_rbo));
    }
    if (s_prog_pip && g_gl.DeleteProgram) { g_gl.DeleteProgram(s_prog_pip); s_prog_pip = 0; }
    s_pip_rendered_gen = 0;
    if (s_tex_death_snap) { glDeleteTextures(1, &s_tex_death_snap); s_tex_death_snap = 0; }
    if (s_tex_hud_idx)    { glDeleteTextures(1, &s_tex_hud_idx);    s_tex_hud_idx = 0; }
    if (s_tex_hud_alpha)  { glDeleteTextures(1, &s_tex_hud_alpha);  s_tex_hud_alpha = 0; }
    if (s_tex_pal)        { glDeleteTextures(1, &s_tex_pal);        s_tex_pal = 0; }
    if (s_vbo_3d && g_gl.DeleteBuffers)       { g_gl.DeleteBuffers(1, &s_vbo_3d);       s_vbo_3d = 0; }
    if (s_vao_3d && g_gl.DeleteVertexArrays)  { g_gl.DeleteVertexArrays(1, &s_vao_3d);  s_vao_3d = 0; }
    if (s_vbo_ov && g_gl.DeleteBuffers)       { g_gl.DeleteBuffers(1, &s_vbo_ov);       s_vbo_ov = 0; }
    if (s_vao_ov && g_gl.DeleteVertexArrays)  { g_gl.DeleteVertexArrays(1, &s_vao_ov);  s_vao_ov = 0; }
    if (s_vbo_hud && g_gl.DeleteBuffers)      { g_gl.DeleteBuffers(1, &s_vbo_hud);      s_vbo_hud = 0; }
    if (s_vao_hud && g_gl.DeleteVertexArrays) { g_gl.DeleteVertexArrays(1, &s_vao_hud); s_vao_hud = 0; }
    if (s_vao_death && g_gl.DeleteVertexArrays) { g_gl.DeleteVertexArrays(1, &s_vao_death); s_vao_death = 0; }
    if (s_prog_3d && g_gl.DeleteProgram)      { g_gl.DeleteProgram(s_prog_3d);          s_prog_3d = 0; }
    if (s_prog_ov && g_gl.DeleteProgram)      { g_gl.DeleteProgram(s_prog_ov);          s_prog_ov = 0; }
    if (s_prog_hud && g_gl.DeleteProgram)     { g_gl.DeleteProgram(s_prog_hud);         s_prog_hud = 0; }
    if (s_prog_death && g_gl.DeleteProgram)   { g_gl.DeleteProgram(s_prog_death);       s_prog_death = 0; }
    s_hud_w = s_hud_h = 0;
    s_death_snap_w = s_death_snap_h = 0;
    s_ready = 0;
}
