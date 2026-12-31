/*
 * enh_overlay.h - Pure-C11 Blood Angels Gothic Settings Overlay (F10) & 9 Retail Cheats.
 *
 * Zero external GUI libraries; renders via OpenGL 3.3 Core solid rects + enh_font 5x7 atlas.
 * All changes preview live and persist atomically to user/hulk_enhanced.ini.
 * Retail cheats are strictly locked OFF in Multiplayer and Authentic modes.
 */
#ifndef SH_ENH_OVERLAY_H
#define SH_ENH_OVERLAY_H

#include <windows.h>

int  enh_overlay_init(void);
void enh_overlay_shutdown(void);

int  enh_overlay_is_open(void);
int  enh_overlay_is_listening_gamepad(void);
void enh_overlay_toggle(void);
void enh_overlay_open_tab(int tab);
void enh_overlay_close(void);

/* Handle keyboard/mouse messages while open. Returns 1 if consumed. */
int  enh_overlay_handle_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

/* Render overlay on top of the current OpenGL frame (called right before SwapBuffers). */
void enh_overlay_render(int cw, int ch);

#endif /* SH_ENH_OVERLAY_H */
