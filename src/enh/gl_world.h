/*
 * gl_world.h - Native-resolution Hor+ Widescreen OpenGL 3.3 3D world renderer,
 *              16:9 screen-space overlay renderer (Close Assault, FP weapons, blast),
 *              full-16:9 Terminator death static, and aspect-correct HUD compositor.
 */
#ifndef SH_GL_WORLD_H
#define SH_GL_WORLD_H

#include <windows.h>
#include <stdint.h>

/* Initialize shaders/VAOs/VBOs for 3D world, overlays, death static & HUD rendering. */
int gl_world_ensure_init(void);

/* Render the captured EnhScene (3D corridors, doors, sprites, flames), 16:9 screen-space
 * overlays (Close Assault Genestealer, FP weapons, self-destruct blast), and the 320x240
 * HUD overlay at full client resolution (cw x ch). Returns 1 if rendered, 0 on error. */
int gl_world_render_frame(int cw, int ch,
                          const uint8_t *hud_pixels, int hud_w, int hud_h, int hud_pitch,
                          const PALETTEENTRY *pal256);

/* Render the native 16:9 Terminator death visor-static tearing effect across the full
 * viewport using the snapshotted last 16:9 HD frame and live retail band table. */
int gl_world_render_death_static(int cw, int ch,
                                 const uint8_t *hud_pixels, int hud_w, int hud_h, int hud_pitch,
                                 const PALETTEENTRY *pal256);

/* Tear down OpenGL resources owned by gl_world. */
void gl_world_shutdown(void);

#endif /* SH_GL_WORLD_H */
