/*
 * sh_scanner_ui_orig.h – 1:1 C99 Lift of HULKW95.EXE MiniScanner, Tactical Operations & HUD (R5).
 *
 * Covers:
 *   - Draw_Scanner (MiniScanner + Tactical Overlay) (0x00433E80 / 0x00433F70)
 *   - Draw_Mission_HUD                              (0x00430830)
 *   - UpdateFreezeTime                              (0x004166B0)
 *   - TacticalOperationsTick                        (0x00401000..0x004044FF)
 *   - Draw_Library_Mission_Scanner                  (0x0040F190, clean FRONT.LUC blend)
 */

#ifndef SH_SCANNER_UI_ORIG_H
#define SH_SCANNER_UI_ORIG_H

#include "recomp/sh_globals.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Freeze Time pool drain & recharge (0x004166B0) */
void sh_orig_update_freeze_time(void);

/* In-mission MiniScanner (bottom-left) & Bottom Visor HUD (0x00433F70 / 0x00430830) */
void sh_orig_draw_miniscanner(void);
void sh_orig_draw_mission_hud(void);

/* Tactical Operations input tick & full-screen overlay render */
void sh_orig_tactical_tick(const ShInputState *inp);
void sh_orig_draw_tactical_overlay(void);

/* Library / The Vigil mission preview scanner (clean FRONT.LUC blend, zero corruption) */
void sh_orig_draw_library_scanner(void);

#ifdef __cplusplus
}
#endif

#endif /* SH_SCANNER_UI_ORIG_H */
