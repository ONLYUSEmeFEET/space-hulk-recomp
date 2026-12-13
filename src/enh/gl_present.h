/*
 * gl_present.h - OpenGL 3.3 Core presenter attached to the Win32 guest HWND via WGL.
 *
 * Renders the 8-bit palettized (320x240) or 16-bit RGB565 (640x480) surface via
 * GLSL palette-LUT lookup with VSync, crisp nearest/sharp-bilinear/linear filtering,
 * and optional subtle CRT scanlines. Automatically falls back to GDI StretchDIBits
 * if OpenGL 3.3 initialization fails or --fast headless mode is active.
 */
#ifndef SH_GL_PRESENT_H
#define SH_GL_PRESENT_H

#include <windows.h>
#include <stdint.h>

/* Initialize WGL OpenGL 3.3 Core context on hwnd. Safe to call multiple times.
 * Returns 1 if active, 0 if unavailable (caller falls back to GDI). */
int gl_present_ensure_init(HWND hwnd);

/* Returns 1 if the OpenGL 3.3 context is initialized and usable on the current thread. */
int gl_present_is_ready(void);

/* Apply g_enh.vsync to the active WGL swap interval. */
void gl_present_apply_vsync(void);

/* Present the 8-bit palettized or 16-bit RGB565 software surface inside dst_rect
 * (in top-left Win32 client pixel coordinates) within a client area of (cw, ch).
 * Returns 1 if presented via OpenGL, 0 if caller should use GDI fallback. */
int gl_present_surface(HWND hwnd,
                       const uint8_t *pixels, int w, int h, int bpp, int pitch,
                       const PALETTEENTRY *pal256,
                       const RECT *dst_rect, int cw, int ch);

/* Request saving the next presented OpenGL backbuffer (before SwapBuffers) to a 24-bit BMP. */
void gl_present_request_shot(const char *path);

/* Save the current OpenGL framebuffer to a 24-bit BMP (GL_BACK). Returns 0 on success. */
int gl_present_save_bmp(const char *path);

/* Tear down OpenGL resources and WGL context. */
void gl_present_shutdown(void);

#endif /* SH_GL_PRESENT_H */
