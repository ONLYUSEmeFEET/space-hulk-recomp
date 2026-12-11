/*
 * sh_vectorview_orig.h – 1:1 C99 Lift of HULKW95.EXE VectorView 3D Renderer,
 *                        Construct_Object & .BRT/.LUC/.BLC Blitters (R4).
 *
 * Covers:
 *   - Draw_Main_View                       (0x00428900)
 *   - Draw_Hulk / VectorView               (0x0042B430..0x00430740)
 *   - Construct_Object                     (0x0042F2C0)
 *   - Draw_FirstPerson_CloseCombat_Weapons (0x00424790)
 *   - ScreenShakeEffect                    (0x00415C90)
 *   - DeathDissolveTick                    (0x004158D0)
 *   - DrawCel (.BRT / .LUC / .BLC blits)   (0x004338E0)
 */

#ifndef SH_VECTORVIEW_ORIG_H
#define SH_VECTORVIEW_ORIG_H

#include "recomp/sh_globals.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Exact 8-bit software blitters (DrawCel 0x004338E0) */
void sh_blit_ccb_2d(const ShCcbFrame *fr, int dst_x, int dst_y,
                    int flip_x, int brt_row, const ShPalLut *brt,
                    const ShPalLut *luc, int use_luc);

void sh_blit_ccb_scaled(const ShCcbFrame *fr, int dst_x, int dst_y, int dst_w, int dst_h,
                        int flip_x, int brt_row, const ShPalLut *brt,
                        const ShPalLut *luc, int use_luc,
                        const float *zbuf, float depth);

void sh_blit_lbm_fullscreen(const ShIndexedImage *img);

/* 3D Corridor View + Multi-Part Articulated Sprites (0x00428900 / 0x0042B430) */
void sh_orig_draw_main_view(void);

/* 1st-Person Weapons & Close Assault Overlay (0x00424790) */
void sh_orig_draw_firstperson_weapons(void);

/* Screen Shake (0x00415C90) & Terminator Death Dissolve (0x004158D0) */
void sh_orig_apply_screen_shake(void);
void sh_orig_draw_death_dissolve(void);

/* Crisp 5x7 / 6x8 bitmap font renderer into fb_back (matching retail HUD green/gold/white) */
void sh_draw_text_8(int x, int y, const char *str, uint8_t color_idx, int shadow);
uint8_t sh_find_nearest_pal_color(const ShPalette256 *pal, uint8_t r, uint8_t g, uint8_t b);

#ifdef __cplusplus
}
#endif

#endif /* SH_VECTORVIEW_ORIG_H */
