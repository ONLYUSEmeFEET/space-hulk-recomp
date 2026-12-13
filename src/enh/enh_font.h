/*
 * enh_font.h - Compact 5x7 ASCII bitmap font atlas for Enhanced PIP labels and F10 overlay.
 */
#ifndef SH_ENH_FONT_H
#define SH_ENH_FONT_H

#include "enh/gl_loader.h"
#include <stdint.h>

/* Initialize the 5x7 font texture atlas and shader (called once after OpenGL 3.3 init). */
int  enh_font_init(void);
void enh_font_shutdown(void);

/* Draw uppercase-normalized crisp bitmap text in viewport pixel coordinates (origin = top-left).
 * scale: integer pixel multiplier (e.g., 1, 2, 3).
 * shadow: if non-zero, draws a 1-pixel black drop shadow behind glyphs for readability. */
void enh_font_draw(int vp_w, int vp_h, float x, float y, float scale,
                   float r, float g, float b, float a, int shadow, const char *text);

/* Measure text width in pixels at given scale. */
float enh_font_measure_w(const char *text, float scale);

#endif /* SH_ENH_FONT_H */
