/*
 * enh_font.c - High-contrast outlined bitmap font (OpenGL 3.3 Core RG8 atlas).
 *
 * Channel R = glyph fill mask, Channel G = 8-neighbor solid black outline mask.
 * Under SH_ENHANCED, extracts Space Hulk's real 1996 proportional 15px Gothic
 * font live from retail memory (verified in src/reimpl/font_text.c):
 *   0x004A4050: font_cel_va (pixels=+0x24, pitch=+0x38)
 *   0x0045B398: char_map[128]
 *   0x0045B418: char_w[128]
 */
#include "enh/enh_font.h"
#ifdef SH_ENHANCED
#include "host/hostlog.h"
#endif

#include <ctype.h>
#include <string.h>

/* Bold 8x9 fallback glyphs (row-major, bit 7 = left) */
static void get_bold_8x9(unsigned char ch, uint8_t rows[9]) {
    memset(rows, 0, 9);
    ch = (unsigned char)toupper(ch);
    switch (ch) {
        case 'A': { static const uint8_t g[9]={0x18,0x3C,0x66,0x66,0x7E,0x7E,0x66,0x66,0x00}; memcpy(rows,g,9); break; }
        case 'B': { static const uint8_t g[9]={0x7C,0x66,0x66,0x7C,0x7E,0x66,0x66,0x7C,0x00}; memcpy(rows,g,9); break; }
        case 'C': { static const uint8_t g[9]={0x3C,0x66,0x60,0x60,0x60,0x60,0x66,0x3C,0x00}; memcpy(rows,g,9); break; }
        case 'D': { static const uint8_t g[9]={0x78,0x6C,0x66,0x66,0x66,0x66,0x6C,0x78,0x00}; memcpy(rows,g,9); break; }
        case 'E': { static const uint8_t g[9]={0x7E,0x60,0x60,0x7C,0x7C,0x60,0x60,0x7E,0x00}; memcpy(rows,g,9); break; }
        case 'F': { static const uint8_t g[9]={0x7E,0x60,0x60,0x7C,0x7C,0x60,0x60,0x60,0x00}; memcpy(rows,g,9); break; }
        case 'G': { static const uint8_t g[9]={0x3C,0x66,0x60,0x60,0x6E,0x66,0x66,0x3E,0x00}; memcpy(rows,g,9); break; }
        case 'H': { static const uint8_t g[9]={0x66,0x66,0x66,0x7E,0x7E,0x66,0x66,0x66,0x00}; memcpy(rows,g,9); break; }
        case 'I': { static const uint8_t g[9]={0x3C,0x18,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}; memcpy(rows,g,9); break; }
        case 'J': { static const uint8_t g[9]={0x1E,0x0C,0x0C,0x0C,0x0C,0x6C,0x6C,0x38,0x00}; memcpy(rows,g,9); break; }
        case 'K': { static const uint8_t g[9]={0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x66,0x00}; memcpy(rows,g,9); break; }
        case 'L': { static const uint8_t g[9]={0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x7E,0x00}; memcpy(rows,g,9); break; }
        case 'M': { static const uint8_t g[9]={0xC6,0xEE,0xFE,0xD6,0xC6,0xC6,0xC6,0xC6,0x00}; memcpy(rows,g,9); break; }
        case 'N': { static const uint8_t g[9]={0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x66,0x00}; memcpy(rows,g,9); break; }
        case 'O': { static const uint8_t g[9]={0x3C,0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}; memcpy(rows,g,9); break; }
        case 'P': { static const uint8_t g[9]={0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x60,0x00}; memcpy(rows,g,9); break; }
        case 'Q': { static const uint8_t g[9]={0x3C,0x66,0x66,0x66,0x66,0x6E,0x3C,0x0E,0x00}; memcpy(rows,g,9); break; }
        case 'R': { static const uint8_t g[9]={0x7C,0x66,0x66,0x7C,0x78,0x6C,0x66,0x66,0x00}; memcpy(rows,g,9); break; }
        case 'S': { static const uint8_t g[9]={0x3E,0x60,0x60,0x3C,0x06,0x06,0x06,0x7C,0x00}; memcpy(rows,g,9); break; }
        case 'T': { static const uint8_t g[9]={0x7E,0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00}; memcpy(rows,g,9); break; }
        case 'U': { static const uint8_t g[9]={0x66,0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}; memcpy(rows,g,9); break; }
        case 'V': { static const uint8_t g[9]={0x66,0x66,0x66,0x66,0x66,0x3C,0x3C,0x18,0x00}; memcpy(rows,g,9); break; }
        case 'W': { static const uint8_t g[9]={0xC6,0xC6,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0x00}; memcpy(rows,g,9); break; }
        case 'X': { static const uint8_t g[9]={0x66,0x66,0x3C,0x18,0x3C,0x66,0x66,0x66,0x00}; memcpy(rows,g,9); break; }
        case 'Y': { static const uint8_t g[9]={0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x18,0x00}; memcpy(rows,g,9); break; }
        case 'Z': { static const uint8_t g[9]={0x7E,0x7E,0x0C,0x18,0x30,0x60,0x7E,0x7E,0x00}; memcpy(rows,g,9); break; }
        case '0': { static const uint8_t g[9]={0x3C,0x66,0x6E,0x76,0x66,0x66,0x66,0x3C,0x00}; memcpy(rows,g,9); break; }
        case '1': { static const uint8_t g[9]={0x18,0x38,0x78,0x18,0x18,0x18,0x18,0x7E,0x00}; memcpy(rows,g,9); break; }
        case '2': { static const uint8_t g[9]={0x3C,0x66,0x06,0x0C,0x18,0x30,0x60,0x7E,0x00}; memcpy(rows,g,9); break; }
        case '3': { static const uint8_t g[9]={0x3C,0x66,0x06,0x1C,0x06,0x06,0x66,0x3C,0x00}; memcpy(rows,g,9); break; }
        case '4': { static const uint8_t g[9]={0x0C,0x1C,0x3C,0x6C,0x7E,0x7E,0x0C,0x0C,0x00}; memcpy(rows,g,9); break; }
        case '5': { static const uint8_t g[9]={0x7E,0x60,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00}; memcpy(rows,g,9); break; }
        case '6': { static const uint8_t g[9]={0x3C,0x60,0x60,0x7C,0x66,0x66,0x66,0x3C,0x00}; memcpy(rows,g,9); break; }
        case '7': { static const uint8_t g[9]={0x7E,0x7E,0x06,0x0C,0x18,0x18,0x18,0x18,0x00}; memcpy(rows,g,9); break; }
        case '8': { static const uint8_t g[9]={0x3C,0x66,0x66,0x3C,0x66,0x66,0x66,0x3C,0x00}; memcpy(rows,g,9); break; }
        case '9': { static const uint8_t g[9]={0x3C,0x66,0x66,0x3E,0x06,0x06,0x0C,0x38,0x00}; memcpy(rows,g,9); break; }
        case '!': { static const uint8_t g[9]={0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x18,0x00}; memcpy(rows,g,9); break; }
        case '"': { static const uint8_t g[9]={0x66,0x66,0x24,0x00,0x00,0x00,0x00,0x00,0x00}; memcpy(rows,g,9); break; }
        case '#': { static const uint8_t g[9]={0x36,0x36,0x7F,0x36,0x7F,0x36,0x36,0x00,0x00}; memcpy(rows,g,9); break; }
        case '$': { static const uint8_t g[9]={0x18,0x3E,0x60,0x3C,0x06,0x7C,0x18,0x00,0x00}; memcpy(rows,g,9); break; }
        case '%': { static const uint8_t g[9]={0x62,0x66,0x0C,0x18,0x30,0x66,0x46,0x00,0x00}; memcpy(rows,g,9); break; }
        case '&': { static const uint8_t g[9]={0x38,0x6C,0x38,0x76,0xCC,0xCC,0x7E,0x00,0x00}; memcpy(rows,g,9); break; }
        case '\'':{ static const uint8_t g[9]={0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00,0x00}; memcpy(rows,g,9); break; }
        case '(': { static const uint8_t g[9]={0x0C,0x18,0x30,0x30,0x30,0x30,0x18,0x0C,0x00}; memcpy(rows,g,9); break; }
        case ')': { static const uint8_t g[9]={0x30,0x18,0x0C,0x0C,0x0C,0x0C,0x18,0x30,0x00}; memcpy(rows,g,9); break; }
        case '*': { static const uint8_t g[9]={0x00,0x66,0x3C,0x7E,0x3C,0x66,0x00,0x00,0x00}; memcpy(rows,g,9); break; }
        case '+': { static const uint8_t g[9]={0x00,0x18,0x18,0x7E,0x7E,0x18,0x18,0x00,0x00}; memcpy(rows,g,9); break; }
        case ',': { static const uint8_t g[9]={0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30,0x00}; memcpy(rows,g,9); break; }
        case '-': { static const uint8_t g[9]={0x00,0x00,0x00,0x7E,0x7E,0x00,0x00,0x00,0x00}; memcpy(rows,g,9); break; }
        case '.': { static const uint8_t g[9]={0x00,0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}; memcpy(rows,g,9); break; }
        case '/': { static const uint8_t g[9]={0x06,0x06,0x0C,0x18,0x18,0x30,0x60,0x60,0x00}; memcpy(rows,g,9); break; }
        case ':': { static const uint8_t g[9]={0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00,0x00}; memcpy(rows,g,9); break; }
        case ';': { static const uint8_t g[9]={0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30,0x00}; memcpy(rows,g,9); break; }
        case '<': { static const uint8_t g[9]={0x0C,0x1C,0x38,0x70,0x38,0x1C,0x0C,0x00,0x00}; memcpy(rows,g,9); break; }
        case '=': { static const uint8_t g[9]={0x00,0x00,0x7E,0x00,0x00,0x7E,0x00,0x00,0x00}; memcpy(rows,g,9); break; }
        case '>': { static const uint8_t g[9]={0x30,0x38,0x1C,0x0E,0x1C,0x38,0x30,0x00,0x00}; memcpy(rows,g,9); break; }
        case '?': { static const uint8_t g[9]={0x3C,0x66,0x06,0x0C,0x18,0x00,0x18,0x18,0x00}; memcpy(rows,g,9); break; }
        case '@': { static const uint8_t g[9]={0x3C,0x66,0x6E,0x6A,0x6E,0x60,0x3C,0x00,0x00}; memcpy(rows,g,9); break; }
        case '[': { static const uint8_t g[9]={0x3C,0x30,0x30,0x30,0x30,0x30,0x30,0x3C,0x00}; memcpy(rows,g,9); break; }
        case '\\':{ static const uint8_t g[9]={0x60,0x60,0x30,0x18,0x18,0x0C,0x06,0x06,0x00}; memcpy(rows,g,9); break; }
        case ']': { static const uint8_t g[9]={0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00}; memcpy(rows,g,9); break; }
        case '^': { static const uint8_t g[9]={0x18,0x3C,0x66,0x00,0x00,0x00,0x00,0x00,0x00}; memcpy(rows,g,9); break; }
        case '_': { static const uint8_t g[9]={0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x7E,0x00}; memcpy(rows,g,9); break; }
        default: break;
    }
}

#define SH_ATLAS_COLS 16
#define SH_ATLAS_ROWS 6

#define SH_CELL_W   12
#define SH_CELL_H   13
#define SH_PAD      2
#define SH_GLYPH_H  9
#define SH_PX_SCALE 0.65f

#define SH_ATLAS_W (SH_ATLAS_COLS * SH_CELL_W)
#define SH_ATLAS_H (SH_ATLAS_ROWS * SH_CELL_H)

static int     s_ready = 0;
static int     s_native_loaded = 0;
static GLuint  s_prog  = 0;
static GLuint  s_vao   = 0;
static GLuint  s_vbo   = 0;
static GLuint  s_tex   = 0;
static GLint   s_u_tex = -1;
static GLint   s_u_col = -1;
static uint8_t s_adv[96];

static const char *k_font_vs =
    "#version 330 core\n"
    "layout(location = 0) in vec2 a_pos;\n"
    "layout(location = 1) in vec2 a_uv;\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "    v_uv = a_uv;\n"
    "    gl_Position = vec4(a_pos, 0.0, 1.0);\n"
    "}\n";

static const char *k_font_fs =
    "#version 330 core\n"
    "in vec2 v_uv;\n"
    "out vec4 frag_color;\n"
    "uniform sampler2D u_tex;\n"
    "uniform vec4 u_col;\n"
    "void main() {\n"
    "    vec2 rg = texture(u_tex, v_uv).rg;\n"
    "    if (rg.r > 0.5) {\n"
    "        frag_color = u_col;\n"
    "    } else if (rg.g > 0.5) {\n"
    "        frag_color = vec4(0.0, 0.0, 0.0, u_col.a);\n"
    "    } else {\n"
    "        discard;\n"
    "    }\n"
    "}\n";

static GLuint compile_sh(GLenum type, const char *src) {
    GLuint sh = g_gl.CreateShader(type);
    g_gl.ShaderSource(sh, 1, &src, NULL);
    g_gl.CompileShader(sh);
    GLint ok = 0;
    g_gl.GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) { g_gl.DeleteShader(sh); return 0; }
    return sh;
}

static void build_outline_and_upload(const uint8_t fill_mask[96][SH_CELL_H][SH_CELL_W]) {
    uint8_t atlas[SH_ATLAS_W * SH_ATLAS_H * 2];
    memset(atlas, 0, sizeof(atlas));

    for (int g = 0; g < 96; ++g) {
        int col = g % SH_ATLAS_COLS;
        int row = g / SH_ATLAS_COLS;
        int bx = col * SH_CELL_W;
        int by = row * SH_CELL_H;

        for (int cy = 0; cy < SH_CELL_H; ++cy) {
            for (int cx = 0; cx < SH_CELL_W; ++cx) {
                int hit_fill = fill_mask[g][cy][cx];
                int hit_out = 0;
                if (hit_fill) {
                    hit_out = 1;
                } else {
                    for (int dy = -1; dy <= 1 && !hit_out; ++dy) {
                        int ny = cy + dy;
                        if (ny < 0 || ny >= SH_CELL_H) continue;
                        for (int dx = -1; dx <= 1; ++dx) {
                            int nx = cx + dx;
                            if (nx < 0 || nx >= SH_CELL_W) continue;
                            if (fill_mask[g][ny][nx]) { hit_out = 1; break; }
                        }
                    }
                }
                int off = ((by + cy) * SH_ATLAS_W + (bx + cx)) * 2;
                atlas[off + 0] = hit_fill ? 255u : 0u;
                atlas[off + 1] = hit_out  ? 255u : 0u;
            }
        }
    }

    g_gl.ActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG8, SH_ATLAS_W, SH_ATLAS_H, 0, GL_RG, GL_UNSIGNED_BYTE, atlas);
}

static void fill_fallback_cell(uint8_t cell[SH_CELL_H][SH_CELL_W], unsigned char ch, uint8_t *out_adv) {
    memset(cell, 0, SH_CELL_H * SH_CELL_W);
#ifdef SH_ENHANCED
    /* Match Space Hulk's native 5x6 glyph box & baseline (y = SH_PAD + 1 .. SH_PAD + 6) */
    static const uint8_t g_dot[6]   = {0x00,0x00,0x00,0x00,0x00,0x10};
    static const uint8_t g_dash[6]  = {0x00,0x00,0x1F,0x00,0x00,0x00};
    static const uint8_t g_plus[6]  = {0x00,0x04,0x0E,0x04,0x00,0x00};
    static const uint8_t g_slash[6] = {0x01,0x02,0x04,0x08,0x10,0x00};
    static const uint8_t g_amp[6]   = {0x0C,0x12,0x0C,0x15,0x12,0x0D};
    static const uint8_t g_eq[6]    = {0x00,0x1F,0x00,0x1F,0x00,0x00};
    const uint8_t *g5 = NULL;
    switch (ch) {
        case '.': g5 = g_dot;   *out_adv = 4; break;
        case '-': g5 = g_dash;  *out_adv = 7; break;
        case '+': g5 = g_plus;  *out_adv = 7; break;
        case '/': g5 = g_slash; *out_adv = 7; break;
        case '&': g5 = g_amp;   *out_adv = 7; break;
        case '=': g5 = g_eq;    *out_adv = 7; break;
        default: break;
    }
    if (g5) {
        for (int r = 0; r < 6; ++r) {
            uint8_t bits = g5[r];
            for (int c = 0; c < 5; ++c) {
                if ((bits >> (4 - c)) & 1u) {
                    cell[SH_PAD + 1 + r][SH_PAD + c] = 1;
                }
            }
        }
        return;
    }
    uint8_t rows[9];
    get_bold_8x9(ch, rows);
    int any = 0;
    for (int r = 0; r < 6; ++r) {
        int sr = (r * 8) / 6;
        uint8_t bits = rows[sr];
        for (int c = 0; c < 5; ++c) {
            int sc = (c * 8) / 5;
            if ((bits >> (7 - sc)) & 1u) {
                cell[SH_PAD + 1 + r][SH_PAD + c] = 1;
                any = 1;
            }
        }
    }
    *out_adv = any ? 7 : 6;
#else
    uint8_t rows[9];
    get_bold_8x9(ch, rows);
    int any = 0;
    for (int r = 0; r < 9; ++r) {
        uint8_t bits = rows[r];
        for (int c = 0; c < 8; ++c) {
            if ((bits >> (7 - c)) & 1u) {
                cell[SH_PAD + r][SH_PAD + c] = 1;
                any = 1;
            }
        }
    }
    *out_adv = any ? 9 : 6;
#endif
}

static void rebuild_atlas(void) {
    static uint8_t fill_mask[96][SH_CELL_H][SH_CELL_W];
    memset(fill_mask, 0, sizeof(fill_mask));
    s_adv[0] = 6; /* space */

#ifdef SH_ENHANCED
    /* Extract Space Hulk's real default ASCII font (0x004604D8, table 0x00460470):
     *   A-Z = 1..26, 1-9 = 27..35, 0 = 36, % = 37, > = 38, : = 39 (5x6 glyphs, 8px slot).
     * Never use 0x004A4050, which is the 14-glyph HUD numeric timer font. */
    const uint32_t *font = (const uint32_t *)(uintptr_t)0x004604D8u;
    uint32_t cel_va = font[0];
    uint32_t pix_va = font[1];
    const uint8_t *tbl = (const uint8_t *)(uintptr_t)0x00460470u;
    int extracted = 0;
    if (cel_va != 0u && pix_va != 0u) {
        int32_t src_pitch = *(const volatile int32_t *)(uintptr_t)(cel_va + 0x40u);
        uint32_t gw = font[3];
        uint32_t gh = font[4];
        if (src_pitch > 0 && src_pitch < 4096 && gw >= 3u && gw <= 8u && gh >= 4u && gh <= 9u) {
            const uint8_t *base = (const uint8_t *)(uintptr_t)pix_va;
            for (int c = 0x21; c < 0x7F; ++c) {
                int idx = c - 0x20;
                uint8_t g = tbl[idx];
                if (g == 0u || g > 39u) continue;
                const uint8_t *s = base + (uint32_t)(g - 1u) * 8u;
                int lit = 0;
                for (uint32_t r = 0; r < gh; ++r) {
                    for (uint32_t x = 0; x < gw; ++x) {
                        if (s[x] != 0u) {
                            fill_mask[idx][SH_PAD + 1 + r][SH_PAD + x] = 1;
                            lit++;
                        }
                    }
                    s += src_pitch;
                }
                if (lit > 0) {
                    s_adv[idx] = (uint8_t)(gw + 2u);
                    extracted++;
                }
            }
            if (extracted >= 26) {
                s_native_loaded = 1;
                hl_log("enh_font: extracted %d native Space Hulk ASCII glyphs (cel=0x%08X %ux%u)",
                       extracted, (unsigned)cel_va, (unsigned)gw, (unsigned)gh);
            }
        }
    }
#endif

    for (int i = 1; i < 95; ++i) {
        int any = 0;
        for (int cy = 0; cy < SH_CELL_H && !any; ++cy) {
            for (int cx = 0; cx < SH_CELL_W; ++cx) {
                if (fill_mask[i][cy][cx]) { any = 1; break; }
            }
        }
        if (!any) {
            unsigned char ch = (unsigned char)(0x20 + i);
            if (ch >= 'a' && ch <= 'z') {
                int uidx = (ch - 32) - 0x20;
                int uany = 0;
                for (int cy = 0; cy < SH_CELL_H && !uany; ++cy) {
                    for (int cx = 0; cx < SH_CELL_W; ++cx) {
                        if (fill_mask[uidx][cy][cx]) { uany = 1; break; }
                    }
                }
                if (uany) {
                    memcpy(fill_mask[i], fill_mask[uidx], sizeof(fill_mask[i]));
                    s_adv[i] = s_adv[uidx];
                    continue;
                }
            }
            fill_fallback_cell(fill_mask[i], ch, &s_adv[i]);
        }
    }

    build_outline_and_upload(fill_mask);
}

int enh_font_init(void) {
    if (s_ready) return 1;
    GLuint vs = compile_sh(GL_VERTEX_SHADER, k_font_vs);
    GLuint fs = compile_sh(GL_FRAGMENT_SHADER, k_font_fs);
    if (!vs || !fs) return 0;
    s_prog = g_gl.CreateProgram();
    g_gl.AttachShader(s_prog, vs);
    g_gl.AttachShader(s_prog, fs);
    g_gl.LinkProgram(s_prog);
    g_gl.DeleteShader(vs);
    g_gl.DeleteShader(fs);
    GLint ok = 0;
    g_gl.GetProgramiv(s_prog, GL_LINK_STATUS, &ok);
    if (!ok) { g_gl.DeleteProgram(s_prog); s_prog = 0; return 0; }

    s_u_tex = g_gl.GetUniformLocation(s_prog, "u_tex");
    s_u_col = g_gl.GetUniformLocation(s_prog, "u_col");

    glGenTextures(1, &s_tex);
    rebuild_atlas();

    g_gl.GenVertexArrays(1, &s_vao);
    g_gl.GenBuffers(1, &s_vbo);
    g_gl.BindVertexArray(s_vao);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo);
    g_gl.BufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(256 * 6 * 4 * sizeof(float)), NULL, GL_STREAM_DRAW);
    g_gl.EnableVertexAttribArray(0);
    g_gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (const void *)0);
    g_gl.EnableVertexAttribArray(1);
    g_gl.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (const void *)(2 * sizeof(float)));
    g_gl.BindVertexArray(0);

    s_ready = 1;
    return 1;
}

void enh_font_shutdown(void) {
    if (!s_ready) return;
    if (s_tex)  glDeleteTextures(1, &s_tex);
    if (s_vbo)  g_gl.DeleteBuffers(1, &s_vbo);
    if (s_vao)  g_gl.DeleteVertexArrays(1, &s_vao);
    if (s_prog) g_gl.DeleteProgram(s_prog);
    s_tex = s_vbo = s_vao = s_prog = 0;
    s_ready = 0;
    s_native_loaded = 0;
}

float enh_font_measure_w(const char *text, float scale) {
    if (!text || !*text) return 0.0f;
#ifdef SH_ENHANCED
    float px = SH_PX_SCALE * scale;
    float w = 0.0f;
    for (const char *p = text; *p; ++p) {
        unsigned char ch = (unsigned char)*p;
        if (ch < 0x20 || ch >= 0x7F) ch = '?';
        int idx = (int)ch - 0x20;
        float a = s_adv[idx] ? (float)s_adv[idx] : 6.0f;
        w += a * px;
    }
    return w;
#else
    return (float)strlen(text) * 6.0f * scale;
#endif
}

void enh_font_draw(int vp_w, int vp_h, float x, float y, float scale,
                   float r, float g, float b, float a, int shadow, const char *text) {
    (void)shadow;
    if (!s_ready || !text || !*text || vp_w <= 0 || vp_h <= 0) return;

#ifdef SH_ENHANCED
    if (!s_native_loaded && *(const volatile uint32_t *)(uintptr_t)0x004604D8u != 0u &&
        *(const volatile uint32_t *)(uintptr_t)0x004604DCu != 0u) {
        rebuild_atlas();
    }
    float px = SH_PX_SCALE * scale;
    float gw = (float)SH_CELL_W * px;
    float gh = (float)SH_CELL_H * px;
    float oy = y - (float)SH_PAD * px;
    float cx = x - (float)SH_PAD * px;
#else
    float px = SH_PX_SCALE * scale;
    float gw = (float)SH_CELL_W * px;
    float gh = (float)SH_CELL_H * px;
    float oy = y - (float)SH_PAD * px;
    float cx = x - (float)SH_PAD * px;
#endif

    float verts[256 * 6 * 4];
    int vcount = 0;

    for (const char *p = text; *p && vcount < 256 * 6; ++p) {
        unsigned char ch = (unsigned char)*p;
        if (ch < 0x20 || ch >= 0x7F) ch = '?';
        int gi = (int)ch - 0x20;
        if (gi != 0) {
            int col = gi % SH_ATLAS_COLS;
            int row = gi / SH_ATLAS_COLS;
            float x0 = (cx / (float)vp_w) * 2.0f - 1.0f;
            float x1 = ((cx + gw) / (float)vp_w) * 2.0f - 1.0f;
            float y0 = 1.0f - (oy / (float)vp_h) * 2.0f;
            float y1 = 1.0f - ((oy + gh) / (float)vp_h) * 2.0f;
            float u0 = (float)(col * SH_CELL_W) / (float)SH_ATLAS_W;
            float u1 = (float)((col + 1) * SH_CELL_W) / (float)SH_ATLAS_W;
            float v0 = (float)(row * SH_CELL_H) / (float)SH_ATLAS_H;
            float v1 = (float)((row + 1) * SH_CELL_H) / (float)SH_ATLAS_H;

            float *q = &verts[vcount * 4];
            q[0]  = x0; q[1]  = y0; q[2]  = u0; q[3]  = v0;
            q[4]  = x1; q[5]  = y0; q[6]  = u1; q[7]  = v0;
            q[8]  = x1; q[9]  = y1; q[10] = u1; q[11] = v1;
            q[12] = x0; q[13] = y0; q[14] = u0; q[15] = v0;
            q[16] = x1; q[17] = y1; q[18] = u1; q[19] = v1;
            q[20] = x0; q[21] = y1; q[22] = u0; q[23] = v1;
            vcount += 6;
        }
#ifdef SH_ENHANCED
        cx += (float)(s_adv[gi] ? s_adv[gi] : 6) * px;
#else
        cx += 6.0f * scale;
#endif
    }
    if (vcount == 0) return;

    g_gl.UseProgram(s_prog);
    g_gl.ActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_tex);
    g_gl.Uniform1i(s_u_tex, 0);
    g_gl.Uniform4f(s_u_col, r, g, b, a);
    g_gl.BindVertexArray(s_vao);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo);
    g_gl.BufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(vcount * 4 * sizeof(float)), verts);
    glDrawArrays(GL_TRIANGLES, 0, vcount);
    g_gl.BindVertexArray(0);
}
