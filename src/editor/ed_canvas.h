/*
 * ed_canvas.h - OpenGL 3.3 2D Tactical Blueprint canvas & shared 2D UI primitives.
 */
#ifndef SH_ED_CANVAS_H
#define SH_ED_CANVAS_H

#include "editor/ed_state.h"

/* Initialize / shutdown shared 2D OpenGL 3.3 geometry shader & enh_font */
int  ed_gfx_init(void);
void ed_gfx_shutdown(void);

/* Immediate-mode pixel-space drawing primitives (origin top-left) */
void ed_gfx_rect(int vw, int vh, float x, float y, float w, float h,
                 float r, float g, float b, float a);
void ed_gfx_outline(int vw, int vh, float x, float y, float w, float h, float t,
                    float r, float g, float b, float a);
void ed_gfx_line(int vw, int vh, float x0, float y0, float x1, float y1,
                 float r, float g, float b, float a);
void ed_gfx_scissor_push(int vw, int vh, int x, int y, int w, int h);
void ed_gfx_scissor_pop(void);

/* Pixel-snapped integer 2.0f text with width-aware "..." truncation (< 120 chars) */
void ed_gfx_text(int vw, int vh, float x, float y, float max_w,
                 float r, float g, float b, float a, const char *text);

/* Word-wrapped multi-line integer 2.0f text. Returns total pixel height used. */
float ed_gfx_text_wrap(int vw, int vh, float x, float y, float max_w, int max_lines,
                       float r, float g, float b, float a, const char *text);

/* Canvas viewport helpers */
void ed_canvas_bounds(const EdApp *app, int *cx, int *cy, int *cw, int *ch);
void ed_canvas_screen_to_tile(const EdApp *app, int sx, int sy, int *tx, int *ty);
void ed_canvas_tile_to_screen(const EdApp *app, float tx, float ty, float *sx, float *sy);

/* Render the full 2D Tactical Blueprint canvas */
void ed_canvas_render(const EdApp *app);

/* Handle mouse interactions inside the canvas */
void ed_canvas_on_lmb_down(EdApp *app, int tx, int ty);
void ed_canvas_on_lmb_drag(EdApp *app, int tx, int ty);
void ed_canvas_on_lmb_up(EdApp *app, int tx, int ty);
void ed_canvas_on_rclick(EdApp *app, int tx, int ty);
void ed_canvas_on_mclick(EdApp *app, int tx, int ty);
void ed_canvas_on_rotate(EdApp *app);

#endif /* SH_ED_CANVAS_H */
