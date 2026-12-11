/*
 * sh_raster_orig.h – Exact 1:1 Lift of HULKW95.EXE DrawCel (0x004338E0),
 *                    4-Mode Software Rasterizer (0x00438592..0x0044672F),
 *                    3D Projection (0x00439484) & Distance Lighting (0x00430260).
 */

#ifndef SH_RASTER_ORIG_H
#define SH_RASTER_ORIG_H

#include "formats/sh_gfx_formats.h"
#include "recomp/sh_globals.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* DrawCel flags (Orig_PC_CCB.flags +0x34) */
#define SH_CEL_FLAG_HFLIP   0x00000040u
#define SH_CEL_FLAG_TRANSL  0x00002000u /* .LUC 256x256 translucency blend */
#define SH_CEL_FLAG_BLOOD   0x00004000u /* .BLC 256x256 blood/overlay blend */
#define SH_CEL_FLAG_OPAQUE  0x00008000u /* Do not skip color 0 */

/* 64-bit-safe runtime Cel matching Orig_PC_CCB (0x004338E0) */
typedef struct ShOrigCel {
    int32_t        x0, y0; /* Top-left     (16.16 fixed) */
    int32_t        x1, y1; /* Top-right    (16.16 fixed) */
    int32_t        x2, y2; /* Bottom-right (16.16 fixed) */
    int32_t        x3, y3; /* Bottom-left  (16.16 fixed) */
    const uint8_t *plut;   /* Active 256-byte shade row (.BRT[row*256]) or NULL for identity */
    const uint8_t *luc;    /* Active 65536-byte .LUC translucency LUT (NULL = fallback to wallset.luc) */
    const uint8_t *pdat;   /* 8-bit indexed pixels (width * height) */
    uint32_t       flags;
    int32_t        width;
    int32_t        height;
} ShOrigCel;

typedef struct ShVec3Fixed {
    int32_t x; /* 16.16 fixed (1 tile = 0x1400000) */
    int32_t y;
    int32_t z;
} ShVec3Fixed;

/* Viewport clip rectangle for DrawCel (default 0,0,320,240) */
void sh_raster_set_clip(int x0, int y0, int x1, int y1);
void sh_raster_reset_clip(void);

/* 1:1 lift of Math_RotateYAndProjectPoints (0x00439484) */
void sh_orig_rotate_y_and_project(ShVec3Fixed *src_world,
                                  ShVec3Fixed *dst_screen,
                                  int32_t sin_a,
                                  int32_t cos_a,
                                  int count);

/* 1:1 lift of Renderer_ApplyDistanceLight (0x00430260) */
const uint8_t *sh_orig_apply_distance_light(int32_t z_fixed,
                                            int     fullbright,
                                            int     flicker_mask,
                                            int     flicker_amp);

/* 1:1 lift of DrawCel (0x004338E0) dispatching all 4 rasterizer modes:
 *   mode 0 (0x00438592): Arbitrary/rotated affine quad (ScreenShake, angled floor/ceil)
 *   mode 1 (0x0044672F): Scaled cel with H-flip & PLUT (Construct_Object, 1st-person weapons)
 *   mode 2 (0x004460AC): Unscaled 1:1 cel (HUD, Tactical UI, Scanner, Menus)
 *   mode 3 (0x0043971B): 3D wall column & perspective quad rasterizer
 */
void sh_orig_draw_cel(uint8_t *dst_fb, const ShOrigCel *cel, int mode, uint32_t flags);

/* Perspective-clipped 3D textured quad rasterizer (Renderer_ClipAndDrawQuad 0x0042F2C0)
 * Takes 4 camera-space 3D vertices (TL, TR, BR, BL) + UVs (0..1 in 16.16) + cel texture + shade row.
 * Clips against near Z plane (Z >= 0x140000 = 20 units) and renders perspective-correct textured pixels. */
void sh_orig_draw_quad_3d(uint8_t       *dst_fb,
                          const ShVec3Fixed cam_pts[4],
                          const int32_t  uv_u[4],
                          const int32_t  uv_v[4],
                          const ShCcbFrame *tex,
                          const uint8_t *shade_row,
                          uint32_t       cel_flags);

/* Convenience helper: fill ShOrigCel from a loaded ShCcbFrame */
void sh_orig_cel_from_frame(ShOrigCel *out, const ShCcbFrame *frame);

#ifdef __cplusplus
}
#endif

#endif /* SH_RASTER_ORIG_H */
