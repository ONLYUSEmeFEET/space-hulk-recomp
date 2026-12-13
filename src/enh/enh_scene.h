/*
 * enh_scene.h - Captured 3D world geometry, 16:9 screen-space overlays (Close Assault,
 *               first-person weapons, self-destruct blast), camera shake, death static,
 *               and HUD alpha layer for OpenGL 3.3 rendering.
 */
#ifndef SH_ENH_SCENE_H
#define SH_ENH_SCENE_H

#include <stdint.h>

typedef enum EnhQuadKind {
    ENH_QUAD_WORLD_OPAQUE = 0,  /* walls, floors, ceilings, closed doors (writes depth) */
    ENH_QUAD_WORLD_OVERLAY,     /* coplanar wall/floor overlays & wall flames (polygon offset) */
    ENH_QUAD_SPRITE             /* sprites, flames, multi-part Terminators/Genestealers */
} EnhQuadKind;

typedef enum EnhOverlayAnchor {
    ENH_OV_FULL_STRETCH = 0,    /* maps [0..320]x[0..240] directly to full viewport (explosions) */
    ENH_OV_FULL_COVER,          /* full-width widescreen cover anchored bottom-center (Close Assault) */
    ENH_OV_LEFT_WEAPON,         /* left-hand FP weapon anchored to left widescreen edge */
    ENH_OV_RIGHT_WEAPON         /* right-hand FP weapon mirrored & anchored to right widescreen edge */
} EnhOverlayAnchor;

typedef struct EnhQuad {
    float          pos[4][3];   /* 4 corners in 3D camera space (x=right, y=up, z=forward) */
    float          uv[4][2];    /* 4 texture coordinates in [0..1] */
    const uint8_t *pdat;        /* cel pixel buffer */
    int            w;           /* cel width in pixels */
    int            h;           /* cel height in pixels */
    int            pitch;       /* cel row stride in bytes */
    int            bpp;         /* 1..8 bits per pixel */
    const uint8_t *plut;        /* exact 256-byte distance-shaded PLUT */
    const uint8_t *base_plut;   /* unshaded PLUT (shade level 0) for smooth lighting mode */
    uint8_t        blend_mode;  /* cel[0x0D] & 0x38: 0x00, 0x08, 0x10, 0x18, 0x20 */
    uint8_t        thresh;      /* cel[0x13] threshold for 0x18 flame mode */
    uint8_t        kind;        /* EnhQuadKind */
    uint8_t        pad;
    float          dist;        /* average camera-space Z for smooth lighting */
    float          light_boost; /* flame/muzzle brightness reduction in shade units */
    uintptr_t      ent_va;      /* live entity VA for 60/165+ FPS spatial interp (0 = static) */
    int32_t        ent_x0;      /* entity pos_x at scene capture tick */
    int32_t        ent_y0;      /* entity pos_y at scene capture tick */
    int32_t        ent_z0;      /* projectile z_off at scene capture tick */
} EnhQuad;

#define ENH_MAX_OVERLAYS 32

typedef struct EnhOverlayQuad {
    float            x0, y0, x1, y1; /* virtual 320x240 rect (or left-hand unflipped for RIGHT_WEAPON) */
    const uint8_t   *pdat;
    int              w, h, pitch, bpp;
    const uint8_t   *plut;
    uint8_t          blend_mode;
    uint8_t          thresh;
    uint8_t          flip_x;
    uint8_t          anchor;         /* EnhOverlayAnchor */
    uint8_t          force_refresh;  /* 1 for TGV-decoded dynamic buffers (Close Assault) */
    uint8_t          has_interp;     /* 1 if target_x0..y1 valid for 60/165+ FPS weapon swing */
    float            target_x0, target_y0, target_x1, target_y1;
} EnhOverlayQuad;

#define ENH_MAX_DEATH_BANDS 8

typedef struct EnhDeathBand {
    int32_t y_start;
    int32_t y_end;
    int32_t center_y;
    int32_t step;
} EnhDeathBand;

typedef struct EnhScene {
    EnhQuad       *quads;
    int            count;
    int            cap;

    EnhOverlayQuad overlays[ENH_MAX_OVERLAYS];
    int            overlay_count;

    int            has_3d_frame;       /* 1 if current gameplay frame populated 3D scene */
    int            in_3d_capture;      /* 1 while inside Draw_Hulk capture */
    int            hud_capture_active; /* 1 while gameplay HUD draws onto transparent backbuffer */
    uint8_t        clear_color_idx;    /* background clear palette index */
    float          dim_factor;         /* 1.0 in active play; shade/7.0 when tactical/pause dims world */
    float          hud_dim;            /* 1.0 normally; 0..1 during full-screen mission fade-out */
    int            is_tactical_or_ca;  /* 1 when Tactical Map / Pause requires centered 4:3 HUD */
    int            fade_out_active;    /* 1 during Mission_UpdateFadeOut (reuses last clean HUD tex) */

    /* Native 16:9 camera screen shake (in NDC units, reset every frame) */
    float          shake_x;
    float          shake_y;

    /* Native 16:9 Terminator death visor-static state */
    int            death_static_active;
    int            death_static_need_snap;
    int            death_band_count;
    int            death_band_height;
    uint32_t       death_static_tick;
    EnhDeathBand   death_bands[ENH_MAX_DEATH_BANDS];

    /* Active moving entity tagged onto subsequently pushed sprite quads */
    uintptr_t      active_ent_va;
    int32_t        active_ent_x0;
    int32_t        active_ent_y0;
    int32_t        active_ent_z0;

    /* Active sprite anchor for Construct_Object multi-part character capture */
    int            in_sprite_parts;
    float          sprite_cam_x;
    float          sprite_cam_y0;
    float          sprite_cam_y1;
    float          sprite_cam_z;
    float          sprite_scr_x;
    float          sprite_scr_y;
    int32_t        sprite_dist;

    /* 320x240 HUD coverage alpha map (0=transparent, 1..254=translucent, 255=opaque) */
    uint8_t        hud_alpha[320 * 240];
} EnhScene;

extern EnhScene g_enh_scene;

/* Reset captured 3D quads & per-frame overlays at the start of Draw_Hulk. */
void enh_scene_begin_3d(void);

/* End Draw_Hulk capture (marks has_3d_frame = 1). */
void enh_scene_end_3d(void);

/* Mark current frame as pure 2D (menus, FMVs, briefings, debrief). */
void enh_scene_clear_3d(void);

/* Begin HUD alpha tracking on the 320x240 backbuffer (clears hud_alpha to 0). */
void enh_scene_begin_hud(void);

/* Push a 3D quad from cel metadata + 4 camera-space 16.16 fixed-point vertices. */
void enh_scene_push_quad_fp(const int32_t p0[3], const int32_t p1[3],
                            const int32_t p2[3], const int32_t p3[3],
                            const uint32_t *cel, int flip_x,
                            EnhQuadKind kind, int32_t dist_fp, float light_boost);

/* Push a 3D quad with explicit float camera-space corners and UVs. */
void enh_scene_push_quad_f(const float pos[4][3], const float uv[4][2],
                           const uint32_t *cel, EnhQuadKind kind,
                           int32_t dist_fp, float light_boost);

/* Push a native 16:9 screen-space cel overlay (Close Assault, FP weapons, blast). */
void enh_scene_push_overlay(const uint32_t *cel, float x0, float y0, float x1, float y1,
                            int flip_x, EnhOverlayAnchor anchor, int force_refresh);

/* Attach next-tick target rect to the most recently pushed overlay (for 60+ FPS weapon swings). */
void enh_scene_set_last_overlay_target(float x0, float y0, float x1, float y1);

/* Tag subsequently pushed 3D sprite quads with a live entity VA for 60+ FPS interpolation. */
void enh_scene_set_active_entity(uintptr_t ent_va);

/* Free dynamic quad buffer. */
void enh_scene_shutdown(void);

/* Helper: extract exact cel dimensions (w, h, pitch, bpp) matching raster_asm.c. */
void enh_cel_get_dims(const uint32_t *cel, int *w, int *h, int *pitch, int *bpp);

#endif /* SH_ENH_SCENE_H */
