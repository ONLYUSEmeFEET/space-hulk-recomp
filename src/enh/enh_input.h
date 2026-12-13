/*
 * enh_input.h - Phase 4 M4: Modern Input Ergonomics (WM_INPUT relative mouse turning/pitching
 *               and 1st-person twin-stick gamepad support).
 *
 * Maps smoothly onto standard retail input bits (0x0049D400 / 0x00460354) so authentic
 * Terminator tank feel and multiplayer lockstep compatibility are 100% preserved.
 */
#ifndef SH_ENH_INPUT_H
#define SH_ENH_INPUT_H

#include <windows.h>
#include <stdint.h>

/* Register raw mouse WM_INPUT on the game window (called once on window creation). */
void enh_input_register_raw_mouse(HWND hwnd);

/* Returns 1 when Enhanced 1st-person gameplay is actively focused (not menus/tactical/pause/death). */
int  enh_input_is_fp_active(void);

/* Sync mouse capture/clipping state with current game mode (auto-releases on tactical/pause/Alt-Tab). */
void enh_input_sync_capture(HWND hwnd);

/* Immediately release cursor capture/clipping (e.g., on focus loss or shutdown). */
void enh_input_release_capture(void);

/* Process Win32 window messages (WM_INPUT, mouse buttons while captured, focus loss).
 * Returns 1 if the message was consumed and should not be forwarded to the guest WndProc. */
int  enh_input_handle_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

/* Poll accumulated raw mouse deltas & buttons as retail input bits (12.5 Hz sim tick). */
uint32_t enh_input_poll_mouse_bits(uint32_t existing_held_bits);

/* Set/get M5 overlay-open state (forces cursor release while Settings Overlay is open). */
void enh_input_set_overlay_open(int open);
int  enh_input_is_captured(void);

#endif /* SH_ENH_INPUT_H */
