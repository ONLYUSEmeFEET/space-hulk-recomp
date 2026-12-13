/*
 * enh_scene.h - Captured 3D world geometry & HUD alpha layer for OpenGL 3.3 rendering.
 *
 * Captures unclipped 3D camera-space quads and sprites directly from Renderer_RasterizeBuckets
 * and Construct_Object so OpenGL renders true Hor+ widescreen HD 3D with perspective-correct
 * texturing and zero 1996 320x240 clipping artifacts.
 */
#ifndef SH_ENH_SCENE_H
#define SH_ENH_SCENE_H

#include <stdint.h>

typedef enum EnhQuadKind {
    ENH_QUAD_WORLD_OPAQUE = 0,  /* walls, floors, ceilings, closed doors (writes depth) */
    ENH_QUAD_WORLD_OVERLAY,     /* coplanar wall/floor overlays & wall flames (polygon offset) */
    ENH_QUAD_SPRITE             /* sprites, flames, multi-part Terminators/Genestealers (depth test, no depth write) */
} EnhQuadKind;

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
    float          dist;        /* average camera-space Z (in 16.16 >> 16 units) for smooth lighting */
    float          light_boost; /* flame/muzzle brightness reduction in shade units (0..15) */
} EnhQuad;

typedef struct EnhScene {
    EnhQuad *quads;
    int      count;
    int      cap;

    int      has_3d_frame;       /* 1 if current gameplay frame populated 3D scene */
    int      in_3d_capture;      /* 1 while inside Draw_Hulk capture */
    int      hud_capture_active; /* 1 while gameplay HUD draws onto transparent backbuffer */
    uint8_t  clear_color_idx;    /* background clear palette index */
    float    dim_factor;         /* 1.0 in active play; shade/7.0 when tactical/pause dims world */
    int      is_tactical_or_ca;  /* 1 when Tactical Map, Pause, or Close Assault needs 4:3 HUD */

    /* Active sprite anchor for Construct_Object multi-part character capture */
    int      in_sprite_parts;
    float    sprite_cam_x;       /* 3D camera-space X of character base */
    float    sprite_cam_y0;      /* 3D camera-space bottom Y */
    float    sprite_cam_y1;      /* 3D camera-space top Y */
    float    sprite_cam_z;       /* 3D camera-space Z (> 0) */
    float    sprite_scr_x;       /* 320x240 projected X center */
    float    sprite_scr_y;       /* 320x240 projected Y bottom */
    int32_t  sprite_dist;        /* 16.16 distance for lighting */

    /* 320x240 HUD coverage alpha map (0=transparent, 1..254=translucent, 255=opaque) */
    uint8_t  hud_alpha[320 * 240];
} EnhScene;

extern EnhScene g_enh_scene;

/* Reset captured 3D quads at the start of Draw_Hulk. */
void enh_scene_begin_3d(void);

/* End Draw_Hulk capture (marks has_3d_frame = 1). */
void enh_scene_end_3d(void);

/* Mark current frame as pure 2D (menus, FMVs, briefings, death static). */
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

/* Free dynamic quad buffer. */
void enh_scene_shutdown(void);

/* Helper: extract exact cel dimensions (w, h, pitch, bpp) matching raster_asm.c. */
void enh_cel_get_dims(const uint32_t *cel, int *w, int *h, int *pitch, int *bpp);

#endif /* SH_ENH_SCENE_H */
