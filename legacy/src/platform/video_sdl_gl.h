#ifndef SH_VIDEO_SDL_GL_H
#define SH_VIDEO_SDL_GL_H

#include "config_ini.h"
#include "formats/sh_gfx_formats.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int  sh_video_init(const ShConfig *cfg, const char *window_title);
void sh_video_shutdown(void);
void sh_video_on_resize(int width, int height);

/* Set active 256-entry 8-bit RGB palette (replaces IDirectDrawPalette::SetEntries 0x00429187 / 0x00429090). */
void sh_video_set_palette(const ShPalette256 *pal);

/* Present an 8-bit paletted framebuffer (e.g., 320x240) via GPU RGBA texture upload. */
void sh_video_present_indexed(const uint8_t *pixels, uint32_t width, uint32_t height);

/* Present a 32-bit RGBA8888 framebuffer directly (for 16/32-bit modes, Hi-Res, or 5-Cam HUD). */
void sh_video_present_rgba(const uint32_t *rgba, uint32_t width, uint32_t height);

/* Map logical window mouse coordinates into framebuffer pixel coordinates (HiDPI + letterbox safe). */
int  sh_video_window_to_fb(int win_x, int win_y, uint32_t fb_w, uint32_t fb_h, int *out_fb_x, int *out_fb_y);

/* Save the last presented RGBA framebuffer to a 24-bit BMP file for visual verification. */
int  sh_video_save_bmp(const char *path);

#ifdef __cplusplus
}
#endif

#endif /* SH_VIDEO_SDL_GL_H */
