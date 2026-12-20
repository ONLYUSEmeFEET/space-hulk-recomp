/*
 * ed_canvas.c - OpenGL 3.3 2D Tactical Blueprint canvas & interactive map tools.
 */
#include "editor/ed_canvas.h"
#include "enh/enh_font.h"
#include "enh/gl_loader.h"
#include "mission/mis_autowall.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static GLuint s_prog = 0;
static GLuint s_vao  = 0;
static GLuint s_vbo  = 0;
static GLint  s_u_col = -1;

static const char *k_vs =
    "#version 330 core\n"
    "layout(location = 0) in vec2 a_pos;\n"
    "void main() { gl_Position = vec4(a_pos, 0.0, 1.0); }\n";

static const char *k_fs =
    "#version 330 core\n"
    "out vec4 frag_color;\n"
    "uniform vec4 u_col;\n"
    "void main() { frag_color = u_col; }\n";

int ed_gfx_init(void) {
    s_prog = sh_gl_build_program(k_vs, k_fs, "ed_2d");
    if (!s_prog) return -1;
    s_u_col = g_gl.GetUniformLocation(s_prog, "u_col");
    g_gl.GenVertexArrays(1, &s_vao);
    g_gl.GenBuffers(1, &s_vbo);
    g_gl.BindVertexArray(s_vao);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo);
    g_gl.BufferData(GL_ARRAY_BUFFER, 12 * sizeof(float), NULL, GL_DYNAMIC_DRAW);
    g_gl.EnableVertexAttribArray(0);
    g_gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (const void *)0);
    g_gl.BindVertexArray(0);
    if (!enh_font_init()) return -1;
    return 0;
}

void ed_gfx_shutdown(void) {
    enh_font_shutdown();
    if (s_vbo)  { g_gl.DeleteBuffers(1, &s_vbo); s_vbo = 0; }
    if (s_vao)  { g_gl.DeleteVertexArrays(1, &s_vao); s_vao = 0; }
    if (s_prog) { g_gl.DeleteProgram(s_prog); s_prog = 0; }
}

void ed_gfx_rect(int vw, int vh, float x, float y, float w, float h,
                 float r, float g, float b, float a) {
    if (vw <= 0 || vh <= 0 || w <= 0.0f || h <= 0.0f || !s_prog) return;
    float x0 = (x / (float)vw) * 2.0f - 1.0f;
    float x1 = ((x + w) / (float)vw) * 2.0f - 1.0f;
    float y0 = 1.0f - (y / (float)vh) * 2.0f;
    float y1 = 1.0f - ((y + h) / (float)vh) * 2.0f;
    float verts[12] = { x0, y0, x1, y0, x0, y1, x1, y0, x1, y1, x0, y1 };
    g_gl.UseProgram(s_prog);
    g_gl.Uniform4f(s_u_col, r, g, b, a);
    g_gl.BindVertexArray(s_vao);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo);
    g_gl.BufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    g_gl.BindVertexArray(0);
}

void ed_gfx_outline(int vw, int vh, float x, float y, float w, float h, float t,
                    float r, float g, float b, float a) {
    ed_gfx_rect(vw, vh, x, y, w, t, r, g, b, a);
    ed_gfx_rect(vw, vh, x, y + h - t, w, t, r, g, b, a);
    ed_gfx_rect(vw, vh, x, y + t, t, h - 2.0f * t, r, g, b, a);
    ed_gfx_rect(vw, vh, x + w - t, y + t, t, h - 2.0f * t, r, g, b, a);
}

void ed_gfx_line(int vw, int vh, float x0, float y0, float x1, float y1,
                 float r, float g, float b, float a) {
    if (vw <= 0 || vh <= 0 || !s_prog) return;
    float nx0 = (x0 / (float)vw) * 2.0f - 1.0f;
    float ny0 = 1.0f - (y0 / (float)vh) * 2.0f;
    float nx1 = (x1 / (float)vw) * 2.0f - 1.0f;
    float ny1 = 1.0f - (y1 / (float)vh) * 2.0f;
    float verts[4] = { nx0, ny0, nx1, ny1 };
    g_gl.UseProgram(s_prog);
    g_gl.Uniform4f(s_u_col, r, g, b, a);
    g_gl.BindVertexArray(s_vao);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo);
    g_gl.BufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
    glDrawArrays(GL_LINES, 0, 2);
    g_gl.BindVertexArray(0);
}

void ed_gfx_scissor_push(int vw, int vh, int x, int y, int w, int h) {
    (void)vw;
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    glEnable(GL_SCISSOR_TEST);
    glScissor(x, vh - (y + h), w, h);
}

void ed_gfx_scissor_pop(void) {
    glDisable(GL_SCISSOR_TEST);
}

void ed_gfx_text(int vw, int vh, float x, float y, float max_w,
                 float r, float g, float b, float a, const char *text) {
    if (!text || !text[0]) return;
    /* Crisp pixel-snapped integer scale 2.0f (12px advance, 14px tall) */
    const float scale = 2.0f;
    char buf[120];
    size_t len = strlen(text);
    if (len >= sizeof(buf)) len = sizeof(buf) - 1;
    memcpy(buf, text, len);
    buf[len] = '\0';

    if (max_w > 0.0f) {
        int max_chars = (int)(max_w / (6.0f * scale));
        if (max_chars < 1) return;
        if ((int)len > max_chars) {
            if (max_chars >= 4) {
                buf[max_chars - 3] = '.';
                buf[max_chars - 2] = '.';
                buf[max_chars - 1] = '.';
                buf[max_chars] = '\0';
            } else {
                buf[max_chars] = '\0';
            }
        }
    }
    enh_font_draw(vw, vh, floorf(x), floorf(y), scale, r, g, b, a, 1, buf);
}

float ed_gfx_text_wrap(int vw, int vh, float x, float y, float max_w, int max_lines,
                       float r, float g, float b, float a, const char *text) {
    if (!text || !text[0] || max_w < 12.0f || max_lines < 1) return 0.0f;
    const float scale = 2.0f;
    const float line_h = 18.0f;
    int max_chars = (int)(max_w / (6.0f * scale));
    if (max_chars < 4) max_chars = 4;
    if (max_chars > 110) max_chars = 110;

    const char *p = text;
    int line = 0;
    while (*p && line < max_lines) {
        while (*p == ' ') p++;
        if (!*p) break;
        int len = (int)strlen(p);
        int take = len;
        if (take > max_chars) {
            take = max_chars;
            int sp = take;
            while (sp > 0 && p[sp] != ' ') sp--;
            if (sp > 0) take = sp;
        }
        char buf[120];
        if (take >= (int)sizeof(buf)) take = (int)sizeof(buf) - 1;
        memcpy(buf, p, (size_t)take);
        buf[take] = '\0';
        enh_font_draw(vw, vh, floorf(x), floorf(y + (float)line * line_h), scale, r, g, b, a, 1, buf);
        p += take;
        line++;
    }
    return (float)line * line_h;
}

void ed_canvas_bounds(const EdApp *app, int *cx, int *cy, int *cw, int *ch) {
    if (cx) *cx = ED_LEFT_W;
    if (cy) *cy = ED_TOPBAR_H;
    if (cw) *cw = app->win_w - ED_LEFT_W - ED_RIGHT_W;
    if (ch) *ch = app->win_h - ED_TOPBAR_H - ED_STATUS_H;
}

void ed_canvas_tile_to_screen(const EdApp *app, float tx, float ty, float *sx, float *sy) {
    int cx, cy, cw, ch;
    ed_canvas_bounds(app, &cx, &cy, &cw, &ch);
    float mid_x = (float)cx + (float)cw * 0.5f;
    float mid_y = (float)cy + (float)ch * 0.5f;
    if (sx) *sx = mid_x + (tx - app->cam_x) * app->tile_px;
    if (sy) *sy = mid_y + (ty - app->cam_y) * app->tile_px;
}

void ed_canvas_screen_to_tile(const EdApp *app, int sx, int sy, int *tx, int *ty) {
    int cx, cy, cw, ch;
    ed_canvas_bounds(app, &cx, &cy, &cw, &ch);
    float mid_x = (float)cx + (float)cw * 0.5f;
    float mid_y = (float)cy + (float)ch * 0.5f;
    float fx = app->cam_x + ((float)sx - mid_x) / app->tile_px;
    float fy = app->cam_y + ((float)sy - mid_y) / app->tile_px;
    if (tx) *tx = (int)floorf(fx);
    if (ty) *ty = (int)floorf(fy);
}

static void draw_dir_arrow(int vw, int vh, float cx, float cy, float rad, uint32_t dir,
                           float r, float g, float b, float a) {
    float dx = 0.0f, dy = 0.0f;
    switch (dir & 0xC0u) {
    case MIS_DIR_N: dy = -rad; break;
    case MIS_DIR_E: dx =  rad; break;
    case MIS_DIR_S: dy =  rad; break;
    case MIS_DIR_W: dx = -rad; break;
    }
    ed_gfx_line(vw, vh, cx, cy, cx + dx, cy + dy, r, g, b, a);
    ed_gfx_rect(vw, vh, cx + dx - 2.0f, cy + dy - 2.0f, 4.0f, 4.0f, r, g, b, a);
}

void ed_canvas_render(const EdApp *app) {
    int cx, cy, cw, ch;
    ed_canvas_bounds(app, &cx, &cy, &cw, &ch);
    if (cw <= 0 || ch <= 0) return;

    int vw = app->win_w, vh = app->win_h;
    ed_gfx_scissor_push(vw, vh, cx, cy, cw, ch);

    /* Deep auspex background */
    ed_gfx_rect(vw, vh, (float)cx, (float)cy, (float)cw, (float)ch, 0.05f, 0.055f, 0.07f, 1.0f);

    const ShMisDoc *doc = &app->doc;
    const MisThemeInfo *ti = mis_theme_info(doc->theme_id);
    float fr = ti->floor_rgb[0] / 255.0f;
    float fg = ti->floor_rgb[1] / 255.0f;
    float fb = ti->floor_rgb[2] / 255.0f;
    float wr = ti->wall_rgb[0] / 255.0f;
    float wg = ti->wall_rgb[1] / 255.0f;
    float wb = ti->wall_rgb[2] / 255.0f;
    float tp = app->tile_px;

    int x_min, y_min, x_max, y_max;
    ed_canvas_screen_to_tile(app, cx, cy, &x_min, &y_min);
    ed_canvas_screen_to_tile(app, cx + cw, cy + ch, &x_max, &y_max);
    if (x_min < 0) x_min = 0;
    if (y_min < 0) y_min = 0;
    if (x_max >= doc->map_w) x_max = doc->map_w - 1;
    if (y_max >= doc->map_h) y_max = doc->map_h - 1;

    /* 1. Tiles (void, 2-tile safety margin, walkable floor, lamps, double-height, REACH tint) */
    int reach_on = app->show_reach || (app->right_tab == 3);
    for (int32_t y = y_min; y <= y_max; ++y) {
        for (int32_t x = x_min; x <= x_max; ++x) {
            float sx, sy;
            ed_canvas_tile_to_screen(app, (float)x, (float)y, &sx, &sy);
            uint32_t g1 = doc->grid1[y * doc->map_w + x];
            uint32_t g2 = doc->grid2[y * doc->map_w + x];
            int is_outer = (x < 2 || y < 2 || x >= doc->map_w - 2 || y >= doc->map_h - 2);

            if (g1 & MIS_G1_WALL) {
                if (is_outer) {
                    /* Subtle amber hatched outer 2-tile safety border */
                    float h_tint = (((x + y) & 1) == 0) ? 0.14f : 0.08f;
                    ed_gfx_rect(vw, vh, sx, sy, tp, tp, h_tint + 0.06f, h_tint * 0.7f, 0.04f, 1.0f);
                } else {
                    ed_gfx_rect(vw, vh, sx, sy, tp, tp, 0.085f, 0.09f, 0.11f, 1.0f);
                }
            } else {
                float r = fr, g = fg, b = fb;
                if (g2 & MIS_G2_DOUBLE_HEIGHT) { r += 0.08f; g += 0.06f; b += 0.12f; }
                if (g1 & MIS_G1_HAZARD)        { r += 0.18f; g -= 0.04f; b -= 0.04f; }
                ed_gfx_rect(vw, vh, sx, sy, tp, tp, r, g, b, 1.0f);

                if (reach_on) {
                    int16_t d = app->val.bfs_dist[y * doc->map_w + x];
                    if (d >= 0) ed_gfx_rect(vw, vh, sx, sy, tp, tp, 0.10f, 0.72f, 0.32f, 0.22f);
                    else        ed_gfx_rect(vw, vh, sx, sy, tp, tp, 0.85f, 0.15f, 0.15f, 0.35f);
                }
                if (app->show_lamps && (g2 & MIS_G2_CEILING_LAMP)) {
                    /* Subtle warm ceiling-light halo (distinct from cyan pickups) */
                    float sz = tp * 0.42f;
                    ed_gfx_rect(vw, vh, sx + (tp - sz) * 0.5f, sy + (tp - sz) * 0.5f,
                                sz, sz, 1.0f, 0.88f, 0.45f, 0.22f);
                    ed_gfx_outline(vw, vh, sx + (tp - sz) * 0.5f, sy + (tp - sz) * 0.5f,
                                   sz, sz, 1.0f, 1.0f, 0.88f, 0.45f, 0.45f);
                }
                if (app->show_walls) {
                    float wt = (tp >= 20.0f) ? 3.0f : 2.0f;
                    if (g2 & MIS_G2_WALL_N_MASK) ed_gfx_rect(vw, vh, sx, sy, tp, wt, wr, wg, wb, 1.0f);
                    if (g2 & MIS_G2_WALL_S_MASK) ed_gfx_rect(vw, vh, sx, sy + tp - wt, tp, wt, wr, wg, wb, 1.0f);
                    if (g2 & MIS_G2_WALL_W_MASK) ed_gfx_rect(vw, vh, sx, sy, wt, tp, wr, wg, wb, 1.0f);
                    if (g2 & MIS_G2_WALL_E_MASK) ed_gfx_rect(vw, vh, sx + tp - wt, sy, wt, tp, wr, wg, wb, 1.0f);
                }
            }
            if (app->show_grid && tp >= 12.0f) {
                ed_gfx_outline(vw, vh, sx, sy, tp, tp, 1.0f, 1.0f, 1.0f, 1.0f, 0.07f);
            }
        }
    }

    /* Map outer frame */
    {
        float x0, y0, x1, y1;
        ed_canvas_tile_to_screen(app, 0.0f, 0.0f, &x0, &y0);
        ed_canvas_tile_to_screen(app, (float)doc->map_w, (float)doc->map_h, &x1, &y1);
        ed_gfx_outline(vw, vh, x0, y0, x1 - x0, y1 - y0, 2.0f, 0.72f, 0.56f, 0.22f, 0.85f);
    }

    /* 2. Objective Zones */
    if (app->show_zones) {
        for (int i = 0; i < MIS_MAX_OBJECTIVES; ++i) {
            const MisObjective *o = &doc->objectives[i];
            if ((o->flags & 0x80000000u) == 0u || o->w <= 0 || o->h <= 0) continue;
            float sx, sy;
            ed_canvas_tile_to_screen(app, (float)o->x, (float)o->y, &sx, &sy);
            float rw = (float)o->w * tp, rh = (float)o->h * tp;
            uint32_t ot = o->flags & 0x0Fu;
            float cr = 0.25f, cg = 0.85f, cb = 0.40f; /* Exit = green */
            const char *tag = "OBJ";
            if (ot == 1u)      { cr = 0.20f; cg = 0.85f; cb = 0.45f; tag = "EXIT"; }
            else if (ot == 2u) { cr = 0.25f; cg = 0.75f; cb = 0.95f; tag = "DROP"; }
            else if (ot == 3u) { cr = 0.95f; cg = 0.45f; cb = 0.15f; tag = "BURN"; }
            else if (ot == 4u) { cr = 0.95f; cg = 0.82f; cb = 0.20f; tag = "SEAL"; }
            else if (ot == 7u) { cr = 0.75f; cg = 0.40f; cb = 0.95f; tag = "SWCH"; }
            else if (ot == 8u) { cr = 0.95f; cg = 0.25f; cb = 0.25f; tag = "DEF";  }

            int is_sel = (app->sel_kind == ED_SEL_OBJ && app->sel_idx == i);
            ed_gfx_rect(vw, vh, sx, sy, rw, rh, cr, cg, cb, is_sel ? 0.34f : 0.20f);
            ed_gfx_outline(vw, vh, sx, sy, rw, rh, is_sel ? 3.0f : 2.0f, cr, cg, cb, 0.95f);
            if (tp >= 14.0f) {
                ed_gfx_text(vw, vh, sx + 4.0f, sy + 4.0f, rw - 6.0f, 1.0f, 1.0f, 1.0f, 0.95f, tag);
            }
        }
    }

    /* 3. Doors */
    for (int i = 0; i < MIS_MAX_DOORS; ++i) {
        const MisDoor *d = &doc->doors[i];
        if ((d->flags & 0x80000000u) == 0u) continue;
        int32_t nx, ny;
        mis_step_dir(d->x, d->y, d->flags & 0xC0u, &nx, &ny);
        float sx1, sy1, sx2, sy2;
        ed_canvas_tile_to_screen(app, (float)d->x + 0.5f, (float)d->y + 0.5f, &sx1, &sy1);
        ed_canvas_tile_to_screen(app, (float)nx + 0.5f, (float)ny + 0.5f, &sx2, &sy2);
        float mx = (sx1 + sx2) * 0.5f, my = (sy1 + sy2) * 0.5f;
        int is_open = ((d->flags & 0x03u) != 0u);
        int is_sel  = (app->sel_kind == ED_SEL_DOOR && app->sel_idx == i);
        float r = is_sel ? 1.0f : (is_open ? 0.35f : 0.95f);
        float g = is_sel ? 1.0f : (is_open ? 0.85f : 0.75f);
        float b = is_sel ? 0.4f : (is_open ? 0.95f : 0.18f);
        if (d->x != nx) {
            ed_gfx_rect(vw, vh, mx - 3.0f, my - tp * 0.45f, 6.0f, tp * 0.90f, r, g, b, 0.95f);
        } else {
            ed_gfx_rect(vw, vh, mx - tp * 0.45f, my - 3.0f, tp * 0.90f, 6.0f, r, g, b, 0.95f);
        }
    }

    /* 4. Entry Portals */
    for (int i = 0; i < MIS_MAX_PORTALS; ++i) {
        const MisPortal *p = &doc->portals[i];
        if ((p->flags & 0x80000000u) == 0u) continue;
        float sx, sy;
        ed_canvas_tile_to_screen(app, (float)p->x, (float)p->y, &sx, &sy);
        int is_sel = (app->sel_kind == ED_SEL_PORTAL && app->sel_idx == i);
        ed_gfx_rect(vw, vh, sx + 2.0f, sy + 2.0f, tp - 4.0f, tp - 4.0f,
                    0.80f, 0.12f, 0.45f, is_sel ? 0.95f : 0.72f);
        draw_dir_arrow(vw, vh, sx + tp * 0.5f, sy + tp * 0.5f, tp * 0.48f, p->flags,
                       1.0f, 0.45f, 0.75f, 1.0f);
    }

    /* 5. Items */
    for (int i = 0; i < MIS_MAX_ITEMS; ++i) {
        const MisItem *it = &doc->items[i];
        if ((it->flags & 0x80000000u) == 0u) continue;
        float sx, sy;
        ed_canvas_tile_to_screen(app, (float)it->x, (float)it->y, &sx, &sy);
        int is_sel = (app->sel_kind == ED_SEL_ITEM && app->sel_idx == i);
        float m = tp * 0.22f;
        ed_gfx_rect(vw, vh, sx + m, sy + m, tp - 2.0f * m, tp - 2.0f * m,
                    0.20f, 0.85f, 0.92f, is_sel ? 1.0f : 0.85f);
        if (is_sel) ed_gfx_outline(vw, vh, sx + m - 2.0f, sy + m - 2.0f, tp - 2.0f * m + 4.0f, tp - 2.0f * m + 4.0f, 2.0f, 1.0f, 1.0f, 1.0f, 1.0f);
    }

    /* 6. Initial Aliens */
    for (int i = 0; i < MIS_MAX_ALIENS; ++i) {
        const MisAlien *al = &doc->aliens[i];
        if ((al->flags & 0x80000000u) == 0u) continue;
        float sx, sy;
        ed_canvas_tile_to_screen(app, (float)al->x, (float)al->y, &sx, &sy);
        int is_sel = (app->sel_kind == ED_SEL_ALIEN && app->sel_idx == i);
        int boss = ((al->class_id & 0x180000u) != 0u);
        float m = tp * 0.16f;
        ed_gfx_rect(vw, vh, sx + m, sy + m, tp - 2.0f * m, tp - 2.0f * m,
                    boss ? 0.95f : 0.78f, boss ? 0.18f : 0.22f, boss ? 0.95f : 0.25f, 0.92f);
        if (is_sel) ed_gfx_outline(vw, vh, sx + m - 2.0f, sy + m - 2.0f, tp - 2.0f * m + 4.0f, tp - 2.0f * m + 4.0f, 2.0f, 1.0f, 1.0f, 1.0f, 1.0f);
    }

    /* 7. Standing-Order Waypoint Paths (100% active Terminator, 30% dimmed inactive) */
    if (app->show_orders) {
        for (int t = 0; t < MIS_MAX_ORDER_TRACKS; ++t) {
            const MisOrderTrack *tr = &doc->orders[t];
            if (tr->step_count <= 0 || (tr->hdr[2] & 0x40u) != 0u) continue;
            if ((doc->terms[t].flags & 0x80000000u) == 0u) continue;
            int is_active_t = (app->order_term_slot == t);
            float alpha = is_active_t ? 0.95f : 0.30f;
            float px, py;
            ed_canvas_tile_to_screen(app, (float)doc->terms[t].x + 0.5f, (float)doc->terms[t].y + 0.5f, &px, &py);
            for (int k = 0; k < tr->step_count; ++k) {
                uint32_t op = tr->steps[k].opcode;
                if (op == 0x00u || op == 0x0Bu || op == 0x0Eu || op == 0x11u || op == 0x14u) continue;
                int32_t wx = (int32_t)tr->steps[k].x_fp >> 16;
                int32_t wy = (int32_t)tr->steps[k].y_fp >> 16;
                float sx, sy;
                ed_canvas_tile_to_screen(app, (float)wx + 0.5f, (float)wy + 0.5f, &sx, &sy);
                ed_gfx_line(vw, vh, px, py, sx, sy, 0.98f, 0.80f, 0.25f, alpha);
                float rsz = is_active_t ? 10.0f : 6.0f;
                ed_gfx_rect(vw, vh, sx - rsz * 0.5f, sy - rsz * 0.5f, rsz, rsz,
                            (is_active_t && app->sel_order_step == k) ? 1.0f : 0.98f,
                            (is_active_t && app->sel_order_step == k) ? 1.0f : 0.78f,
                            0.20f, alpha);
                px = sx; py = sy;
            }
        }
    }

    /* 8. Terminators (1..10) */
    for (int i = 0; i < MIS_MAX_TERMINATORS; ++i) {
        const MisTerminator *tm = &doc->terms[i];
        if ((tm->flags & 0x80000000u) == 0u) continue;
        float sx, sy;
        ed_canvas_tile_to_screen(app, (float)tm->x, (float)tm->y, &sx, &sy);
        int is_sel = (app->sel_kind == ED_SEL_TERM && app->sel_idx == i);
        float m = tp * 0.12f;
        /* Blood Angels crimson armor with gold border */
        ed_gfx_rect(vw, vh, sx + m, sy + m, tp - 2.0f * m, tp - 2.0f * m,
                    0.82f, 0.12f, 0.12f, 0.96f);
        ed_gfx_outline(vw, vh, sx + m, sy + m, tp - 2.0f * m, tp - 2.0f * m,
                       is_sel ? 3.0f : 1.5f, is_sel ? 1.0f : 0.95f, is_sel ? 1.0f : 0.80f,
                       is_sel ? 1.0f : 0.25f, 1.0f);
        draw_dir_arrow(vw, vh, sx + tp * 0.5f, sy + tp * 0.5f, tp * 0.46f, tm->flags,
                       1.0f, 0.92f, 0.45f, 1.0f);
        if (tp >= 18.0f) {
            char nb[8];
            snprintf(nb, sizeof(nb), "%d", i + 1);
            ed_gfx_text(vw, vh, sx + m + 3.0f, sy + m + 2.0f, tp, 1.0f, 1.0f, 1.0f, 1.0f, nb);
        }
    }

    /* 9. Hover Ghost & Room/Zone Drag Preview */
    if (app->hover_in_canvas && app->modal == ED_MODAL_NONE) {
        int tx = app->hover_tx, ty = app->hover_ty;
        if (tx >= 0 && ty >= 0 && tx < doc->map_w && ty < doc->map_h) {
            float sx, sy;
            ed_canvas_tile_to_screen(app, (float)tx, (float)ty, &sx, &sy);
            if (app->lmb_down && (app->tool == ED_TOOL_ROOM || app->tool == ED_TOOL_OBJZONE)) {
                int x0 = (app->lmb_drag_x0 < tx) ? app->lmb_drag_x0 : tx;
                int y0 = (app->lmb_drag_y0 < ty) ? app->lmb_drag_y0 : ty;
                int x1 = (app->lmb_drag_x0 > tx) ? app->lmb_drag_x0 : tx;
                int y1 = (app->lmb_drag_y0 > ty) ? app->lmb_drag_y0 : ty;
                float rx, ry;
                ed_canvas_tile_to_screen(app, (float)x0, (float)y0, &rx, &ry);
                ed_gfx_rect(vw, vh, rx, ry, (float)(x1 - x0 + 1) * tp, (float)(y1 - y0 + 1) * tp,
                            0.95f, 0.80f, 0.25f, 0.25f);
                ed_gfx_outline(vw, vh, rx, ry, (float)(x1 - x0 + 1) * tp, (float)(y1 - y0 + 1) * tp,
                               2.0f, 1.0f, 0.88f, 0.35f, 0.95f);
            } else if (app->tool == ED_TOOL_DOOR) {
                uint32_t ddir = app->place_dir;
                int valid = mis_detect_door_dir(doc, tx, ty, &ddir);
                ed_gfx_rect(vw, vh, sx, sy, tp, tp,
                            valid ? 0.20f : 0.90f, valid ? 0.85f : 0.20f, 0.25f, 0.38f);
                draw_dir_arrow(vw, vh, sx + tp * 0.5f, sy + tp * 0.5f, tp * 0.45f, ddir,
                               1.0f, 1.0f, 1.0f, 0.95f);
            } else if (app->tool == ED_TOOL_PORTAL) {
                uint32_t pdir = app->place_dir;
                int valid = (!mis_tile_walkable(doc, tx, ty)) && mis_detect_portal_dir(doc, tx, ty, &pdir);
                ed_gfx_rect(vw, vh, sx, sy, tp, tp,
                            valid ? 0.20f : 0.90f, valid ? 0.85f : 0.20f, 0.45f, 0.38f);
                draw_dir_arrow(vw, vh, sx + tp * 0.5f, sy + tp * 0.5f, tp * 0.45f, pdir,
                               1.0f, 1.0f, 1.0f, 0.95f);
            } else {
                ed_gfx_outline(vw, vh, sx, sy, tp, tp, 2.0f,
                               app->pick_obj_idx >= 0 ? 0.30f : 1.0f,
                               app->pick_obj_idx >= 0 ? 1.0f  : 0.85f,
                               0.35f, 0.90f);
            }
        }
    }

    /* 10. Pulsing Validator Focus Ring */
    if (app->pulse_timer > 0.0f && app->pulse_tx >= 0 && app->pulse_ty >= 0) {
        float sx, sy;
        ed_canvas_tile_to_screen(app, (float)app->pulse_tx, (float)app->pulse_ty, &sx, &sy);
        float a = 0.45f + 0.55f * fabsf(sinf(app->pulse_timer * 8.0f));
        ed_gfx_outline(vw, vh, sx - 4.0f, sy - 4.0f, tp + 8.0f, tp + 8.0f, 3.0f, 1.0f, 0.20f, 0.20f, a);
    }

    ed_gfx_scissor_pop();
}

/* --- Interactive Canvas Editing Actions --- */

static void mark_geom_edit(EdApp *app) {
    app->doc.modified = 1;
    app->doc.geometry_dirty = 1;
    app->dirty = 1;
    mis_autowall_apply(&app->doc, app->paint_wall_style);
    ed_revalidate(app);
}

static void mark_entity_edit(EdApp *app) {
    app->doc.modified = 1;
    app->dirty = 1;
    ed_revalidate(app);
}

static void apply_tile_paint(EdApp *app, int tx, int ty, int erase) {
    ShMisDoc *doc = &app->doc;
    if (tx < 2 || ty < 2 || tx >= doc->map_w - 2 || ty >= doc->map_h - 2) return;
    int32_t idx = ty * doc->map_w + tx;
    if (erase) {
        doc->grid1[idx] = MIS_G1_WALL;
        doc->grid2[idx] = 0u;
        doc->custom_wall_mask[idx] = 0u;
    } else {
        doc->grid1[idx] &= ~MIS_G1_WALL;
        if (app->flag_hazard)     doc->grid1[idx] |= MIS_G1_HAZARD;
        else                      doc->grid1[idx] &= ~MIS_G1_HAZARD;
        if (app->flag_lamp)       doc->grid2[idx] |= MIS_G2_CEILING_LAMP;
        if (app->flag_dbl_height && mis_theme_info(doc->theme_id)->double_height) {
            doc->grid2[idx] |= MIS_G2_DOUBLE_HEIGHT;
        }
    }
    mark_geom_edit(app);
}

static void select_at(EdApp *app, int tx, int ty) {
    const ShMisDoc *doc = &app->doc;
    for (int i = 0; i < MIS_MAX_TERMINATORS; ++i) {
        if ((doc->terms[i].flags & 0x80000000u) && doc->terms[i].x == tx && doc->terms[i].y == ty) {
            app->sel_kind = ED_SEL_TERM; app->sel_idx = i; app->order_term_slot = i;
            app->right_tab = 0; return;
        }
    }
    for (int i = 0; i < MIS_MAX_DOORS; ++i) {
        if ((doc->doors[i].flags & 0x80000000u) && doc->doors[i].x == tx && doc->doors[i].y == ty) {
            app->sel_kind = ED_SEL_DOOR; app->sel_idx = i; app->right_tab = 0; return;
        }
    }
    for (int i = 0; i < MIS_MAX_PORTALS; ++i) {
        if ((doc->portals[i].flags & 0x80000000u) && doc->portals[i].x == tx && doc->portals[i].y == ty) {
            app->sel_kind = ED_SEL_PORTAL; app->sel_idx = i; app->right_tab = 0; return;
        }
    }
    for (int i = 0; i < MIS_MAX_ALIENS; ++i) {
        if ((doc->aliens[i].flags & 0x80000000u) && doc->aliens[i].x == tx && doc->aliens[i].y == ty) {
            app->sel_kind = ED_SEL_ALIEN; app->sel_idx = i; app->right_tab = 0; return;
        }
    }
    for (int i = 0; i < MIS_MAX_ITEMS; ++i) {
        if ((doc->items[i].flags & 0x80000000u) && doc->items[i].x == tx && doc->items[i].y == ty) {
            app->sel_kind = ED_SEL_ITEM; app->sel_idx = i; app->right_tab = 0; return;
        }
    }
    for (int i = 0; i < MIS_MAX_OBJECTIVES; ++i) {
        const MisObjective *o = &doc->objectives[i];
        if ((o->flags & 0x80000000u) && o->w > 0 && o->h > 0 &&
            tx >= o->x && tx < o->x + o->w && ty >= o->y && ty < o->y + o->h) {
            app->sel_kind = ED_SEL_OBJ; app->sel_idx = i; app->right_tab = 2; return;
        }
    }
    app->sel_kind = ED_SEL_NONE;
    app->sel_idx = -1;
}

static void handle_pick_on_map(EdApp *app, int tx, int ty) {
    int oi = app->pick_obj_idx;
    app->pick_obj_idx = -1;
    if (oi < 0 || oi >= MIS_MAX_OBJECTIVES) return;
    MisObjective *o = &app->doc.objectives[oi];
    uint32_t ot = o->flags & 0x0Fu;

    if (ot == 4u) {
        /* Seal Door: find door at (tx,ty) and emit exact 2x1 or 1x2 rect */
        for (int i = 0; i < MIS_MAX_DOORS; ++i) {
            if ((app->doc.doors[i].flags & 0x80000000u) == 0u) continue;
            int32_t x1 = app->doc.doors[i].x, y1 = app->doc.doors[i].y, x2, y2;
            mis_step_dir(x1, y1, app->doc.doors[i].flags & 0xC0u, &x2, &y2);
            if ((tx == x1 && ty == y1) || (tx == x2 && ty == y2)) {
                o->x = (x1 < x2) ? x1 : x2;
                o->y = (y1 < y2) ? y1 : y2;
                o->w = (x1 != x2) ? 2 : 1;
                o->h = (y1 != y2) ? 2 : 1;
                ed_history_push(&app->hist, &app->doc);
                mark_entity_edit(app);
                ed_set_toast(app, "LINKED SEAL OBJECTIVE TO DOOR");
                return;
            }
        }
        ed_set_toast(app, "NO DOOR FOUND ON CLICKED TILE");
    } else if (ot == 7u) {
        o->x = tx; o->y = ty; o->w = 1; o->h = 1;
        ed_history_push(&app->hist, &app->doc);
        mark_entity_edit(app);
        ed_set_toast(app, "LINKED SWITCH OBJECTIVE TO TILE");
    } else if (ot == 2u || ot == 9u) {
        for (int i = 0; i < MIS_MAX_ITEMS; ++i) {
            if ((app->doc.items[i].flags & 0x80000000u) && app->doc.items[i].x == tx && app->doc.items[i].y == ty) {
                if (ot == 2u) o->param1 = app->doc.items[i].subtype;
                else          o->param1 = ((uint32_t)app->doc.items[i].subtype << 16) | (o->param1 & 0xFFFFu ? (o->param1 & 0xFFFFu) : 1u);
                ed_history_push(&app->hist, &app->doc);
                mark_entity_edit(app);
                ed_set_toast(app, "LINKED OBJECTIVE TO ITEM TYPE");
                return;
            }
        }
        ed_set_toast(app, "NO ITEM FOUND ON CLICKED TILE");
    }
}

void ed_canvas_on_lmb_down(EdApp *app, int tx, int ty) {
    ShMisDoc *doc = &app->doc;
    if (tx < 0 || ty < 0 || tx >= doc->map_w || ty >= doc->map_h) return;
    if (app->show_quickstart) app->show_quickstart = 0;

    if (app->pick_obj_idx >= 0) {
        handle_pick_on_map(app, tx, ty);
        return;
    }

    app->lmb_down = 1;
    app->lmb_drag_x0 = tx;
    app->lmb_drag_y0 = ty;
    app->lmb_axis_lock = 0;
    app->dragging_wp_step = -1;

    switch (app->tool) {
    case ED_TOOL_SELECT:
        select_at(app, tx, ty);
        break;
    case ED_TOOL_CARVE:
        ed_history_push(&app->hist, doc);
        apply_tile_paint(app, tx, ty, 0);
        break;
    case ED_TOOL_ERASE:
        ed_history_push(&app->hist, doc);
        apply_tile_paint(app, tx, ty, 1);
        break;
    case ED_TOOL_WALLFACE:
        if (mis_tile_walkable(doc, tx, ty)) {
            ed_history_push(&app->hist, doc);
            int32_t idx = ty * doc->map_w + tx;
            uint32_t st = app->paint_wall_style;
            uint32_t g2 = doc->grid2[idx];
            if (g2 & MIS_G2_WALL_W_MASK) { g2 = (g2 & ~MIS_G2_WALL_W_MASK) | st; doc->custom_wall_mask[idx] |= 1u; }
            if (g2 & MIS_G2_WALL_E_MASK) { g2 = (g2 & ~MIS_G2_WALL_E_MASK) | (st << 4); doc->custom_wall_mask[idx] |= 2u; }
            if (g2 & MIS_G2_WALL_N_MASK) { g2 = (g2 & ~MIS_G2_WALL_N_MASK) | (st << 8); doc->custom_wall_mask[idx] |= 4u; }
            if (g2 & MIS_G2_WALL_S_MASK) { g2 = (g2 & ~MIS_G2_WALL_S_MASK) | (st << 12); doc->custom_wall_mask[idx] |= 8u; }
            doc->grid2[idx] = g2;
            mark_entity_edit(app);
        }
        break;
    case ED_TOOL_DOOR: {
        uint32_t ddir = app->place_dir;
        if (!mis_detect_door_dir(doc, tx, ty, &ddir)) {
            ed_set_toast(app, "PLACE DOORS ON 1-TILE CORRIDOR CHOKEPOINTS");
            break;
        }
        int dup_door = 0;
        for (int i = 0; i < MIS_SAFE_MAX_DOORS; ++i) {
            if ((doc->doors[i].flags & 0x80000000u) == 0u) continue;
            int32_t dnx, dny;
            mis_step_dir(doc->doors[i].x, doc->doors[i].y, doc->doors[i].flags & 0xC0u, &dnx, &dny);
            if ((doc->doors[i].x == tx && doc->doors[i].y == ty) || (dnx == tx && dny == ty)) {
                dup_door = 1; break;
            }
        }
        if (dup_door) { ed_set_toast(app, "DOOR ALREADY EXISTS ON THIS TILE"); break; }
        int slot = -1;
        for (int i = 0; i < MIS_SAFE_MAX_DOORS; ++i) {
            if ((doc->doors[i].flags & 0x80000000u) == 0u) { slot = i; break; }
        }
        if (slot < 0) { ed_set_toast(app, "MAX 40 DOORS REACHED"); break; }
        ed_history_push(&app->hist, doc);
        doc->doors[slot].flags = mis_door_flags_for_kind(app->place_door_kind, ddir, 0);
        doc->doors[slot].x = tx;
        doc->doors[slot].y = ty;
        app->sel_kind = ED_SEL_DOOR; app->sel_idx = slot;
        doc->geometry_dirty = 1;
        mark_entity_edit(app);
        break;
    }
    case ED_TOOL_TERM: {
        if (!mis_tile_walkable(doc, tx, ty)) { ed_set_toast(app, "PLACE TERMINATORS ON FLOOR"); break; }
        int slot = -1;
        for (int i = 0; i < MIS_MAX_TERMINATORS; ++i) {
            if ((doc->terms[i].flags & 0x80000000u) == 0u) { slot = i; break; }
        }
        if (slot < 0) { ed_set_toast(app, "MAX 10 TERMINATORS REACHED"); break; }
        ed_history_push(&app->hist, doc);
        uint32_t tdir = mis_dir_toward_nearest_door(doc, tx, ty, app->place_dir);
        doc->terms[slot].flags = 0xC0000000u | tdir;
        doc->terms[slot].x = tx;
        doc->terms[slot].y = ty;
        doc->terms[slot].wpn1 = (slot == 1) ? 8u : (slot == 2 ? 2u : 1u);
        doc->terms[slot].wpn2 = 0u;
        mis_term_apply_default_ammo(&doc->terms[slot]);
        app->sel_kind = ED_SEL_TERM; app->sel_idx = slot; app->order_term_slot = slot;
        mark_entity_edit(app);
        break;
    }
    case ED_TOOL_ORDER: {
        int slot = app->order_term_slot;
        if (slot < 0 || slot >= MIS_MAX_ORDER_TRACKS) slot = 0;
        MisOrderTrack *tr = &doc->orders[slot];
        /* Check if clicking an existing waypoint to drag it */
        for (int k = 0; k < tr->step_count; ++k) {
            int32_t wx = (int32_t)tr->steps[k].x_fp >> 16;
            int32_t wy = (int32_t)tr->steps[k].y_fp >> 16;
            if (wx == tx && wy == ty) {
                app->dragging_wp_step = k;
                app->sel_order_step = k;
                ed_history_push(&app->hist, doc);
                return;
            }
        }
        if (tr->step_count >= MIS_SAFE_ORDER_STEPS) { ed_set_toast(app, "MAX 49 ORDER STEPS"); break; }
        ed_history_push(&app->hist, doc);
        /* Smart default opcode without disruptive modal popups */
        uint32_t op = 0x02u; /* Move */
        uint32_t x_fp = ((uint32_t)tx << 16) | 0x8000u;
        uint32_t y_fp = ((uint32_t)ty << 16) | 0x8000u;
        uint32_t param = 0u;
        for (int d = 0; d < MIS_MAX_DOORS; ++d) {
            if ((doc->doors[d].flags & 0x80000000u) == 0u) continue;
            if (doc->doors[d].x == tx && doc->doors[d].y == ty) {
                op = ((doc->doors[d].flags & 0x03u) != 0u) ? 0x07u : 0x06u;
                param = doc->doors[d].flags & 0xC0u;
                break;
            }
        }
        if (op == 0x02u) {
            for (int k = 0; k < MIS_MAX_ITEMS; ++k) {
                if ((doc->items[k].flags & 0x80000000u) && doc->items[k].x == tx && doc->items[k].y == ty) {
                    op = 0x0Bu; x_fp = (uint32_t)k; y_fp = 0u; break;
                }
            }
        }
        int idx = tr->step_count++;
        tr->hdr[2] &= (uint8_t)~0x40u; /* activate track */
        tr->steps[idx].opcode = op;
        tr->steps[idx].x_fp   = x_fp;
        tr->steps[idx].y_fp   = y_fp;
        tr->steps[idx].param  = param;
        app->sel_order_step = idx;
        app->sel_kind = ED_SEL_TERM;
        app->sel_idx = slot;
        mark_entity_edit(app);
        break;
    }
    case ED_TOOL_PORTAL: {
        uint32_t pdir = app->place_dir;
        if (mis_tile_walkable(doc, tx, ty) || !mis_detect_portal_dir(doc, tx, ty, &pdir)) {
            ed_set_toast(app, "PLACE PORTALS IN SOLID WALL FACING FLOOR");
            break;
        }
        int slot = -1;
        for (int i = 0; i < MIS_MAX_PORTALS; ++i) {
            if ((doc->portals[i].flags & 0x80000000u) == 0u) { slot = i; break; }
        }
        if (slot < 0) { ed_set_toast(app, "MAX 15 PORTALS REACHED"); break; }
        ed_history_push(&app->hist, doc);
        doc->portals[slot].flags = 0xC0000000u | pdir;
        doc->portals[slot].x = tx;
        doc->portals[slot].y = ty;

        /* Auto-pair a 0x400 Stealer Vent door when placed at the back of a 1-wide dead-end stub */
        int32_t ex, ey, ex2, ey2;
        mis_step_dir(tx, ty, pdir, &ex, &ey);
        mis_step_dir(ex, ey, pdir, &ex2, &ey2);
        int deg = mis_tile_walkable(doc, ex, ey - 1) + mis_tile_walkable(doc, ex, ey + 1) +
                  mis_tile_walkable(doc, ex + 1, ey) + mis_tile_walkable(doc, ex - 1, ey);
        int paired = 0;
        if (deg == 1 && mis_tile_walkable(doc, ex2, ey2)) {
            int has_d = 0, dslot = -1;
            for (int i = 0; i < MIS_SAFE_MAX_DOORS; ++i) {
                if ((doc->doors[i].flags & 0x80000000u) == 0u) {
                    if (dslot < 0) dslot = i;
                } else if (doc->doors[i].x == ex && doc->doors[i].y == ey) {
                    has_d = 1;
                }
            }
            if (!has_d && dslot >= 0) {
                doc->doors[dslot].flags = mis_door_flags_for_kind(5, pdir, 0);
                doc->doors[dslot].x = ex;
                doc->doors[dslot].y = ey;
                doc->geometry_dirty = 1;
                paired = 1;
            }
        }
        if (paired) {
            ed_set_toast(app, "PORTAL + 0x400 STEALER VENT DOOR PLACED");
        } else if (deg != 1) {
            ed_set_toast(app, "TIP: OFFICIAL PORTALS SIT IN 1-WIDE DEAD-END STUBS");
        }
        app->sel_kind = ED_SEL_PORTAL; app->sel_idx = slot;
        mark_entity_edit(app);
        break;
    }
    case ED_TOOL_ALIEN: {
        if (!mis_tile_walkable(doc, tx, ty)) { ed_set_toast(app, "PLACE ALIENS ON FLOOR"); break; }
        int slot = -1;
        for (int i = 0; i < MIS_MAX_ALIENS; ++i) {
            if ((doc->aliens[i].flags & 0x80000000u) == 0u) { slot = i; break; }
        }
        if (slot < 0) { ed_set_toast(app, "MAX 20 INITIAL ALIENS REACHED"); break; }
        ed_history_push(&app->hist, doc);
        doc->aliens[slot].flags = 0xC0000000u | app->place_dir;
        doc->aliens[slot].x = tx;
        doc->aliens[slot].y = ty;
        doc->aliens[slot].class_id = app->place_alien_cls ? app->place_alien_cls : 0x401u;
        app->sel_kind = ED_SEL_ALIEN; app->sel_idx = slot;
        mark_entity_edit(app);
        break;
    }
    case ED_TOOL_ITEM: {
        if (!mis_tile_walkable(doc, tx, ty)) { ed_set_toast(app, "PLACE ITEMS ON FLOOR"); break; }
        int slot = -1;
        for (int i = 0; i < MIS_MAX_ITEMS; ++i) {
            if ((doc->items[i].flags & 0x80000000u) == 0u) { slot = i; break; }
        }
        if (slot < 0) { ed_set_toast(app, "MAX 10 ITEMS REACHED"); break; }
        ed_history_push(&app->hist, doc);
        doc->items[slot].flags = 0xC0000000u;
        doc->items[slot].x = tx;
        doc->items[slot].y = ty;
        doc->items[slot].subtype = app->place_item_sub ? app->place_item_sub : 6u;
        app->sel_kind = ED_SEL_ITEM; app->sel_idx = slot;
        mark_entity_edit(app);
        break;
    }
    case ED_TOOL_ROOM:
    case ED_TOOL_OBJZONE:
        break;
    default:
        break;
    }
}

void ed_canvas_on_lmb_drag(EdApp *app, int tx, int ty) {
    if (!app->lmb_down) return;
    if (app->tool == ED_TOOL_CARVE || app->tool == ED_TOOL_ERASE) {
        if (app->shift_held) {
            if (app->lmb_axis_lock == 0) {
                if (abs(tx - app->lmb_drag_x0) > abs(ty - app->lmb_drag_y0)) app->lmb_axis_lock = 1;
                else if (abs(ty - app->lmb_drag_y0) > 0) app->lmb_axis_lock = 2;
            }
            if (app->lmb_axis_lock == 1) ty = app->lmb_drag_y0;
            else if (app->lmb_axis_lock == 2) tx = app->lmb_drag_x0;
        }
        apply_tile_paint(app, tx, ty, app->tool == ED_TOOL_ERASE);
    } else if (app->tool == ED_TOOL_ORDER && app->dragging_wp_step >= 0) {
        MisOrderTrack *tr = &app->doc.orders[app->order_term_slot];
        if (app->dragging_wp_step < tr->step_count && mis_tile_walkable(&app->doc, tx, ty)) {
            tr->steps[app->dragging_wp_step].x_fp = ((uint32_t)tx << 16) | 0x8000u;
            tr->steps[app->dragging_wp_step].y_fp = ((uint32_t)ty << 16) | 0x8000u;
            mark_entity_edit(app);
        }
    }
}

void ed_canvas_on_lmb_up(EdApp *app, int tx, int ty) {
    if (!app->lmb_down) return;
    app->lmb_down = 0;
    app->dragging_wp_step = -1;

    ShMisDoc *doc = &app->doc;
    int x0 = (app->lmb_drag_x0 < tx) ? app->lmb_drag_x0 : tx;
    int y0 = (app->lmb_drag_y0 < ty) ? app->lmb_drag_y0 : ty;
    int x1 = (app->lmb_drag_x0 > tx) ? app->lmb_drag_x0 : tx;
    int y1 = (app->lmb_drag_y0 > ty) ? app->lmb_drag_y0 : ty;

    if (app->tool == ED_TOOL_ROOM) {
        ed_history_push(&app->hist, doc);
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                if (x >= 2 && y >= 2 && x < doc->map_w - 2 && y < doc->map_h - 2) {
                    doc->grid1[y * doc->map_w + x] &= ~MIS_G1_WALL;
                    if (app->flag_dbl_height && mis_theme_info(doc->theme_id)->double_height) {
                        doc->grid2[y * doc->map_w + x] |= MIS_G2_DOUBLE_HEIGHT;
                    }
                }
            }
        }
        mark_geom_edit(app);
    } else if (app->tool == ED_TOOL_OBJZONE) {
        int slot = -1;
        for (int i = 0; i < MIS_MAX_OBJECTIVES; ++i) {
            if ((doc->objectives[i].flags & 0x80000000u) == 0u) { slot = i; break; }
        }
        if (slot < 0) { ed_set_toast(app, "MAX 12 OBJECTIVES REACHED"); return; }
        ed_history_push(&app->hist, doc);
        doc->objectives[slot].flags  = 0xC0000003u; /* Default Cleanse Room; changeable in OBJ tab */
        doc->objectives[slot].param1 = 0u;
        doc->objectives[slot].param2 = 0u;
        doc->objectives[slot].x = x0;
        doc->objectives[slot].y = y0;
        doc->objectives[slot].w = x1 - x0 + 1;
        doc->objectives[slot].h = y1 - y0 + 1;
        app->sel_kind = ED_SEL_OBJ; app->sel_idx = slot; app->right_tab = 2;
        mark_entity_edit(app);
    }
}

static int delete_entity_at(EdApp *app, int tx, int ty) {
    ShMisDoc *doc = &app->doc;
    for (int i = 0; i < MIS_MAX_TERMINATORS; ++i) {
        if ((doc->terms[i].flags & 0x80000000u) && doc->terms[i].x == tx && doc->terms[i].y == ty) {
            ed_history_push(&app->hist, doc);
            doc->terms[i].flags = 0u;
            if (app->sel_kind == ED_SEL_TERM && app->sel_idx == i) app->sel_kind = ED_SEL_NONE;
            mark_entity_edit(app);
            ed_set_toast(app, "DELETED TERMINATOR");
            return 1;
        }
    }
    for (int i = 0; i < MIS_MAX_DOORS; ++i) {
        if ((doc->doors[i].flags & 0x80000000u) == 0u) continue;
        int32_t nx, ny;
        mis_step_dir(doc->doors[i].x, doc->doors[i].y, doc->doors[i].flags & 0xC0u, &nx, &ny);
        if ((doc->doors[i].x == tx && doc->doors[i].y == ty) || (nx == tx && ny == ty)) {
            ed_history_push(&app->hist, doc);
            doc->doors[i].flags = 0u;
            mis_compact_doors(doc);
            if (app->sel_kind == ED_SEL_DOOR) app->sel_kind = ED_SEL_NONE;
            doc->geometry_dirty = 1;
            mark_entity_edit(app);
            ed_set_toast(app, "DELETED DOOR");
            return 1;
        }
    }
    for (int i = 0; i < MIS_MAX_PORTALS; ++i) {
        if ((doc->portals[i].flags & 0x80000000u) && doc->portals[i].x == tx && doc->portals[i].y == ty) {
            ed_history_push(&app->hist, doc);
            doc->portals[i].flags = 0u;
            if (app->sel_kind == ED_SEL_PORTAL && app->sel_idx == i) app->sel_kind = ED_SEL_NONE;
            mark_entity_edit(app);
            ed_set_toast(app, "DELETED PORTAL");
            return 1;
        }
    }
    for (int i = 0; i < MIS_MAX_ALIENS; ++i) {
        if ((doc->aliens[i].flags & 0x80000000u) && doc->aliens[i].x == tx && doc->aliens[i].y == ty) {
            ed_history_push(&app->hist, doc);
            doc->aliens[i].flags = 0u;
            if (app->sel_kind == ED_SEL_ALIEN && app->sel_idx == i) app->sel_kind = ED_SEL_NONE;
            mark_entity_edit(app);
            ed_set_toast(app, "DELETED ALIEN");
            return 1;
        }
    }
    for (int i = 0; i < MIS_MAX_ITEMS; ++i) {
        if ((doc->items[i].flags & 0x80000000u) && doc->items[i].x == tx && doc->items[i].y == ty) {
            ed_history_push(&app->hist, doc);
            doc->items[i].flags = 0u;
            if (app->sel_kind == ED_SEL_ITEM && app->sel_idx == i) app->sel_kind = ED_SEL_NONE;
            mark_entity_edit(app);
            ed_set_toast(app, "DELETED ITEM");
            return 1;
        }
    }
    for (int i = 0; i < MIS_MAX_OBJECTIVES; ++i) {
        const MisObjective *o = &doc->objectives[i];
        if ((o->flags & 0x80000000u) && o->w > 0 && o->h > 0 &&
            tx >= o->x && tx < o->x + o->w && ty >= o->y && ty < o->y + o->h) {
            ed_history_push(&app->hist, doc);
            doc->objectives[i].flags = 0u;
            if (app->sel_kind == ED_SEL_OBJ && app->sel_idx == i) app->sel_kind = ED_SEL_NONE;
            mark_entity_edit(app);
            ed_set_toast(app, "DELETED OBJECTIVE ZONE");
            return 1;
        }
    }
    return 0;
}

void ed_canvas_on_rclick(EdApp *app, int tx, int ty) {
    if (app->pick_obj_idx >= 0) { app->pick_obj_idx = -1; ed_set_toast(app, "CANCELLED PICK"); return; }
    if (app->tool == ED_TOOL_ORDER) {
        MisOrderTrack *tr = &app->doc.orders[app->order_term_slot];
        if (tr->step_count > 0) {
            ed_history_push(&app->hist, &app->doc);
            tr->step_count--;
            if (tr->step_count == 0) tr->hdr[2] |= 0x40u;
            mark_entity_edit(app);
            ed_set_toast(app, "REMOVED LAST WAYPOINT");
        }
        return;
    }
    if (app->tool == ED_TOOL_CARVE || app->tool == ED_TOOL_ROOM ||
        app->tool == ED_TOOL_ERASE || app->tool == ED_TOOL_WALLFACE) {
        ed_history_push(&app->hist, &app->doc);
        apply_tile_paint(app, tx, ty, 1);
        return;
    }
    /* In Select or any Entity placement tool: Right-Click deletes entity under cursor */
    if (!delete_entity_at(app, tx, ty)) {
        if (app->tool != ED_TOOL_SELECT) {
            app->tool = ED_TOOL_SELECT;
            ed_set_toast(app, "RETURNED TO SELECT");
        }
    }
}

void ed_canvas_on_mclick(EdApp *app, int tx, int ty) {
    /* Middle-Click eyedropper: pick entity & switch to its tool, or fit map if empty */
    select_at(app, tx, ty);
    if (app->sel_kind == ED_SEL_DOOR)        { app->tool = ED_TOOL_DOOR;    ed_set_toast(app, "PICKED DOOR TOOL"); }
    else if (app->sel_kind == ED_SEL_TERM)   { app->tool = ED_TOOL_TERM;    ed_set_toast(app, "PICKED MARINE TOOL"); }
    else if (app->sel_kind == ED_SEL_PORTAL) { app->tool = ED_TOOL_PORTAL;  ed_set_toast(app, "PICKED PORTAL TOOL"); }
    else if (app->sel_kind == ED_SEL_ALIEN)  { app->tool = ED_TOOL_ALIEN;   ed_set_toast(app, "PICKED ALIEN TOOL"); }
    else if (app->sel_kind == ED_SEL_ITEM)   { app->tool = ED_TOOL_ITEM;    ed_set_toast(app, "PICKED ITEM TOOL"); }
    else if (app->sel_kind == ED_SEL_OBJ)    { app->tool = ED_TOOL_OBJZONE; ed_set_toast(app, "PICKED ZONE TOOL"); }
    else                                     { ed_fit_camera(app);          ed_set_toast(app, "FIT MAP TO VIEW"); }
}

void ed_canvas_on_rotate(EdApp *app) {
    app->place_dir = (app->place_dir + 0x40u) & 0xC0u;
    if (app->sel_kind == ED_SEL_TERM && app->sel_idx >= 0) {
        ed_history_push(&app->hist, &app->doc);
        uint32_t d = (app->doc.terms[app->sel_idx].flags + 0x40u) & 0xC0u;
        app->doc.terms[app->sel_idx].flags = (app->doc.terms[app->sel_idx].flags & ~0xC0u) | d;
        mark_entity_edit(app);
    } else if (app->sel_kind == ED_SEL_PORTAL && app->sel_idx >= 0) {
        ed_history_push(&app->hist, &app->doc);
        uint32_t d = (app->doc.portals[app->sel_idx].flags + 0x40u) & 0xC0u;
        app->doc.portals[app->sel_idx].flags = (app->doc.portals[app->sel_idx].flags & ~0xC0u) | d;
        mark_entity_edit(app);
    } else if (app->sel_kind == ED_SEL_DOOR && app->sel_idx >= 0) {
        ed_history_push(&app->hist, &app->doc);
        uint32_t d = (app->doc.doors[app->sel_idx].flags + 0x40u) & 0xC0u;
        app->doc.doors[app->sel_idx].flags = (app->doc.doors[app->sel_idx].flags & ~0xC0u) | d;
        mark_entity_edit(app);
    }
}
