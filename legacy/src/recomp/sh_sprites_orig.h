/*
 * sh_sprites_orig.h – Exact 1:1 Lift of HULKW95.EXE Sprites_LoadPartCCBs (0x004270D0),
 *                     Construct_Object (0x00428700), Wall_BindTilesetStyleTable (0x004305B0),
 *                     and CorpsePart Particle Pool (0x00404EB0..0x00405060).
 */

#ifndef SH_SPRITES_ORIG_H
#define SH_SPRITES_ORIG_H

#include "formats/sh_gfx_formats.h"
#include "recomp/sh_globals.h"
#include "recomp/generated/sh_wall_mesh_tables_orig.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Resolved 3D wall style descriptor populated by Wall_BindTilesetStyleTable (0x004305B0) */
typedef struct ShWallStyleDesc {
    const ShCcbFrame   *tex_top;
    const ShCcbFrame   *tex_mid;
    const ShCcbFrame   *tex_bot;
    const OrigWallVert *verts;
    int                 cols;
    int                 rows;
    uint32_t            flags; /* 0x400000 for curved/slanted walls */
    int                 is_animated;
} ShWallStyleDesc;

/* Resolved active wallset texture slots populated by Wall_Init (0x00427800) */
typedef struct ShResolvedWallset {
    uint32_t          wallset_id;
    const ShCcbFrame *wall_slots[24];
    const ShCcbFrame *door_slots[10];
    const ShCcbFrame *blood_a[8];
    const ShCcbFrame *blood_b[8];
    const ShCcbFrame *anim_slots[4];
    const ShCcbFrame *floor_tex;
    const ShCcbFrame *ceil_tex;
    ShWallStyleDesc   styles[16];
    const uint32_t   *anim_seq;
    int               anim_idx;
} ShResolvedWallset;

extern ShResolvedWallset g_sh_ws_resolved;

/* CorpsePart flying gore/debris pool (0x0045A910, 20 slots) */
#define SH_MAX_CORPSE_PARTS 20
typedef struct ShCorpsePart {
    int32_t  active;
    int32_t  x;      /* 16.16 tile X */
    int32_t  y;      /* 16.16 tile Y */
    int32_t  height; /* 16.16 vertical height */
    int32_t  vx, vy, vz;
    int32_t  frame_idx;
    int32_t  timer;
} ShCorpsePart;

extern ShCorpsePart g_sh_corpse_parts[SH_MAX_CORPSE_PARTS];

/* 1:1 lift of Sprites_LoadPartCCBs (0x004270D0) */
void sh_orig_sprites_bind_banks(void);

/* Resolve a single part's ShCcbFrame from (bank_id 0..20, frame_idx) */
const ShCcbFrame *sh_orig_get_part_frame(int bank_id, int frame_idx);

/* 1:1 lift of Construct_Object (0x00428700):
 *   is_stealer:  0 = Terminator (octant 0..7), 1 = Stealer/Alien (octant 0..11)
 *   octant:      0..7 (Term) or 0..11 (Stealer)
 *   anim_frame:  walk/attack frame (bit 0x8000 = alt anim)
 *   right_wpn:   0..19 (9 and 19 remapped -= 9 per 0x00428700)
 *   left_wpn:    0..19
 *   scale_f16:   DAT_0049CEA0 = (sy_top - sy_bot) / canvas_h in 16.16
 *   anchor_x_f16, anchor_y_f16: projected feet anchor in 16.16 screen pixels
 *   z_fixed:     camera-space Z in 16.16 for Renderer_ApplyDistanceLight
 */
void sh_orig_construct_object(uint8_t *dst_fb,
                              int      is_stealer,
                              int      octant,
                              uint32_t anim_frame,
                              int      right_wpn,
                              int      left_wpn,
                              int32_t  scale_f16,
                              int32_t  anchor_x_f16,
                              int32_t  anchor_y_f16,
                              int32_t  z_fixed,
                              int      fullbright);

/* 1:1 lift of Wall_Init slot resolution (0x00427800) + Wall_BindTilesetStyleTable (0x004305B0) */
void sh_orig_wall_bind_resolved(uint32_t wallset_id);
void sh_orig_wall_tick_animated(void); /* 0x00430330 */

/* 1:1 lift of CorpsePart pool (0x00404EB0..0x00405060) */
void sh_orig_corpse_part_clear_pool(void);
void sh_orig_corpse_part_spawn(int32_t x, int32_t y, int is_stealer);
void sh_orig_corpse_part_tick_all(void);

#ifdef __cplusplus
}
#endif

#endif /* SH_SPRITES_ORIG_H */
