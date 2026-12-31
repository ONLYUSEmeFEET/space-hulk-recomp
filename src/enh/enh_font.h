/*
 * enh_font.h - High-contrast outlined bitmap font atlas (OpenGL 3.3 Core).
 *
 * In SH_ENHANCED builds, extracts Space Hulk's native 1996 15px Gothic font
 * live from retail memory (0x004A4050) with an 8-neighbor black outline.
 * In SH_EDITOR builds, uses a bold 8x9 pixel font with black outline.
 */
#ifndef SH_ENH_FONT_H
#define SH_ENH_FONT_H

#include "enh/gl_loader.h"
#include <stdint.h>

int  enh_font_init(void);
void enh_font_shutdown(void);

/* Draw outlined bitmap text in viewport pixel coordinates (origin = top-left).
 * Every glyph renders with a crisp per-glyph solid black outline (RG8 atlas). */
void enh_font_draw(int vp_w, int vp_h, float x, float y, float scale,
                   float r, float g, float b, float a, int shadow, const char *text);

/* Measure text width in pixels at given scale. */
float enh_font_measure_w(const char *text, float scale);

#endif /* SH_ENH_FONT_H */
