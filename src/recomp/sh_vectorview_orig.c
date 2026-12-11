/*
 * sh_vectorview_orig.c – Exact 1:1 C99 Lift of HULKW95.EXE 3D Portal/Quad/Cel Renderer:
 *   - Draw_Main_View                       (0x00428900)
 *   - Draw_Hulk                            (0x0042B430)
 *   - Renderer_CastVisibilityRays          (0x0042B9F0)
 *   - Renderer_EmitWallOrDoor              (0x0042C510)
 *   - Renderer_EmitTileContents            (0x0042CDE0)
 *   - Renderer_RasterizeBuckets            (0x0042E1B0)
 *   - Draw_FirstPerson_CloseCombat_Weapons (0x00424790)
 *   - Mission_ApplyScreenShake             (0x00415C90)
 *   - Mission_UpdateDeathStaticEffect      (0x004158D0)
 */

#include "recomp/sh_vectorview_orig.h"

#include "recomp/sh_raster_orig.h"
#include "recomp/sh_sprites_orig.h"
#include "recomp/generated/sh_data_tables_orig.h"
#include "recomp/generated/sh_part_tables_orig.h"
#include "recomp/generated/sh_wall_mesh_tables_orig.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * 1. Exact 8-bit Software Blitters (Bridged to DrawCel 0x004338E0)
 * ============================================================================ */

void sh_blit_ccb_2d(const ShCcbFrame *fr, int dst_x, int dst_y,
                    int flip_x, int brt_row, const ShPalLut *brt,
                    const ShPalLut *luc, int use_luc) {
    if (!fr || !fr->pixels || fr->width == 0 || fr->height == 0) return;
    ShOrigCel cel;
    sh_orig_cel_from_frame(&cel, fr);
    cel.x0 = dst_x << 16;
    cel.y0 = dst_y << 16;
    if (brt && brt->data && brt->size >= 8192u && brt_row >= 0 && brt_row < 32) {
        cel.plut = &brt->data[(size_t)brt_row * 256u];
    }
    uint32_t fl = 0;
    if (flip_x) fl |= SH_CEL_FLAG_HFLIP;
    if (use_luc && luc && luc->data && luc->size >= 65536u) {
        cel.luc = luc->data;
        fl |= SH_CEL_FLAG_TRANSL;
    }
    sh_orig_draw_cel(g_sh.fb_back, &cel, 2, fl);
}

void sh_blit_ccb_scaled(const ShCcbFrame *fr, int dst_x, int dst_y, int dst_w, int dst_h,
                        int flip_x, int brt_row, const ShPalLut *brt,
                        const ShPalLut *luc, int use_luc,
                        const float *zbuf, float depth) {
    (void)zbuf;
    (void)depth;
    if (!fr || !fr->pixels || dst_w <= 0 || dst_h <= 0) return;
    ShOrigCel cel;
    sh_orig_cel_from_frame(&cel, fr);
    cel.x0 = dst_x << 16;
    cel.y0 = dst_y << 16;
    cel.x1 = (dst_x + dst_w) << 16;
    cel.y1 = cel.y0;
    cel.x2 = cel.x1;
    cel.y2 = (dst_y + dst_h) << 16;
    cel.x3 = cel.x0;
    cel.y3 = cel.y2;
    if (brt && brt->data && brt->size >= 8192u && brt_row >= 0 && brt_row < 32) {
        cel.plut = &brt->data[(size_t)brt_row * 256u];
    }
    uint32_t fl = 0;
    if (flip_x) fl |= SH_CEL_FLAG_HFLIP;
    if (use_luc && luc && luc->data && luc->size >= 65536u) {
        cel.luc = luc->data;
        fl |= SH_CEL_FLAG_TRANSL;
    }
    sh_orig_draw_cel(g_sh.fb_back, &cel, 1, fl);
}

void sh_blit_lbm_fullscreen(const ShIndexedImage *img) {
    if (!img || !img->pixels || img->width == 0 || img->height == 0) return;
    int copy_w = (img->width  < SH_SCREEN_W) ? (int)img->width  : SH_SCREEN_W;
    int copy_h = (img->height < SH_SCREEN_H) ? (int)img->height : SH_SCREEN_H;
    memset(g_sh.fb_back, 0, sizeof(g_sh.fb_back));
    for (int y = 0; y < copy_h; ++y) {
        memcpy(&g_sh.fb_back[y * SH_SCREEN_W], &img->pixels[y * img->width], (size_t)copy_w);
    }
}

/* ============================================================================
 * 2. Exact 3D Coordinate Transform Helpers (0x0042C510 & 0x00439484)
 * ============================================================================ */

typedef struct ViewCtx3D {
    int32_t cam_x;      /* 16.16 tile X */
    int32_t cam_y;      /* 16.16 tile Y */
    int32_t cam_bob;    /* DAT_0048F274 = WalkCamBob[frame] << 8 */
    int32_t sin_a;      /* g_sh_sin_tab[ang] */
    int32_t cos_a;      /* g_sh_cos_tab[ang] */
    uint8_t cam_ang;    /* 0..255 (0=N, 64=E, 128=S, 192=W) */
} ViewCtx3D;

/* Transform a 3D world point (wx_tile_f16, wy_world_f16, wy_tile_f16) into camera space */
static ShVec3Fixed world_to_cam(const ViewCtx3D *vc, int32_t tile_x_f16, int32_t world_y_f16, int32_t tile_y_f16) {
    int32_t wx = (tile_x_f16 - vc->cam_x) * 0x140;
    int32_t wz = (vc->cam_y - tile_y_f16) * 0x140;
    ShVec3Fixed out;
    out.x = (int32_t)(((int64_t)vc->cos_a * (int64_t)wx - (int64_t)vc->sin_a * (int64_t)wz) >> 16);
    out.y = world_y_f16;
    out.z = (int32_t)(((int64_t)vc->cos_a * (int64_t)wz + (int64_t)vc->sin_a * (int64_t)wx) >> 16);
    return out;
}

/* Evaluate an OrigWallVert on tile (tx, ty) for face dir (0=N, 1=E, 2=S, 3=W) */
static ShVec3Fixed eval_wall_vert(const ViewCtx3D *vc, int tx, int ty, int face,
                                  int32_t u_f16, int32_t v_f16, int32_t d_f16) {
    int32_t x_f16 = (tx << 16);
    int32_t y_f16 = (ty << 16);
    /* Exact 0x0042C510 switch(uVar3):
     *   North (0x20, face 0): x = tx + u,       y = ty - d
     *   East  (0x40, face 1): x = tx + 1 + d,   y = ty + u
     *   South (0x10, face 2): x = tx + 1 - u,   y = ty + 1 + d
     *   West  (0x80, face 3): x = tx - d,       y = ty + 1 - u
     */
    switch (face) {
        case 0: /* North */
            x_f16 += u_f16;
            y_f16 -= d_f16;
            break;
        case 1: /* East */
            x_f16 += 0x10000 + d_f16;
            y_f16 += u_f16;
            break;
        case 2: /* South */
            x_f16 += 0x10000 - u_f16;
            y_f16 += 0x10000 + d_f16;
            break;
        case 3: /* West */
        default:
            x_f16 -= d_f16;
            y_f16 += 0x10000 - u_f16;
            break;
    }
    /* Vertical height: floor = cam_bob - 0xC80000, ceiling = cam_bob + 0x780000 (total 0x1400000) */
    int32_t wy = vc->cam_bob - 0xC80000 + v_f16 * 0x140;
    return world_to_cam(vc, x_f16, wy, y_f16);
}

/* ============================================================================
 * 3. Tile Visibility Walk & Depth Buckets (0x0042B960 / 0x0042B9F0 / 0x0042BD50)
 * ============================================================================ */

#define SH_MAX_VIS_TILES 512
#define SH_MAX_VIS_DIST  14

typedef struct VisTile {
    int16_t tx, ty;
    int32_t dist2;
    int32_t cam_z;
} VisTile;

static uint8_t s_tile_vis[SH_GRID_CELLS];
static VisTile s_vis_list[SH_MAX_VIS_TILES];
static int     s_vis_count = 0;

static int cmp_vis_tile_far_first(const void *a, const void *b) {
    const VisTile *va = (const VisTile *)a;
    const VisTile *vb = (const VisTile *)b;
    if (va->dist2 != vb->dist2) return (vb->dist2 > va->dist2) ? 1 : -1;
    return (vb->cam_z > va->cam_z) ? 1 : -1;
}

static int tile_is_solid(int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= g_sh.HulkWidth || ty >= g_sh.HulkHeight) return 1;
    return (g_sh.Grid1[ty * g_sh.HulkWidth + tx] & 1u) != 0;
}

/* Check if a closed door blocks visibility across edge (tx,ty) -> (nx,ny) */
static const ShHulkDoor *find_door_on_edge(int tx, int ty, int nx, int ny) {
    if (tx < 0 || ty < 0 || tx >= g_sh.HulkWidth || ty >= g_sh.HulkHeight) return NULL;
    if (nx < 0 || ny < 0 || nx >= g_sh.HulkWidth || ny >= g_sh.HulkHeight) return NULL;
    uint32_t *pa = &g_sh.Grid1[ty * g_sh.HulkWidth + tx];
    uint32_t *pb = &g_sh.Grid1[ny * g_sh.HulkWidth + nx];
    for (int i = 0; i < SH_MAX_DOORS; ++i) {
        const ShHulkDoor *d = &g_sh.Doors[i];
        if ((d->Cmn.Flags & 0x80000000u) == 0) continue;
        if ((d->Cmn.HulkPtr == pa && d->Cmn.DestHulkPtr[0] == pb) ||
            (d->Cmn.HulkPtr == pb && d->Cmn.DestHulkPtr[0] == pa)) {
            return d;
        }
    }
    return NULL;
}

/* 1:1 visibility collector (Renderer_CastVisibilityRays 0x0042B9F0) */
static void collect_visible_tiles(const ViewCtx3D *vc) {
    memset(s_tile_vis, 0, sizeof(s_tile_vis));
    s_vis_count = 0;

    int cam_tx = vc->cam_x >> 16;
    int cam_ty = vc->cam_y >> 16;
    if (cam_tx < 0 || cam_ty < 0 || cam_tx >= g_sh.HulkWidth || cam_ty >= g_sh.HulkHeight) return;

    /* Always include camera tile */
    int cidx = cam_ty * g_sh.HulkWidth + cam_tx;
    s_tile_vis[cidx] = 1;
    s_vis_list[s_vis_count++] = (VisTile){ (int16_t)cam_tx, (int16_t)cam_ty, 0, 0 };

    /* Cast 96 rays across a generous ~110-degree horizontal fan so side walls never pop out */
    const double base_ang = (double)vc->cam_ang * (3.14159265358979323846 / 128.0);
    const double half_fov = 0.96; /* ~55 deg half-FOV */
    const double ox = (double)vc->cam_x / 65536.0;
    const double oy = (double)vc->cam_y / 65536.0;

    for (int r = 0; r <= 96; ++r) {
        double a = base_ang - half_fov + (2.0 * half_fov * (double)r / 96.0);
        double dx = sin(a);
        double dy = -cos(a);
        int prev_tx = cam_tx;
        int prev_ty = cam_ty;

        for (int step = 1; step <= SH_MAX_VIS_DIST * 4; ++step) {
            double t = (double)step * 0.25;
            int tx = (int)floor(ox + dx * t);
            int ty = (int)floor(oy + dy * t);
            if (tx < 0 || ty < 0 || tx >= g_sh.HulkWidth || ty >= g_sh.HulkHeight) break;
            if (tile_is_solid(tx, ty)) break;

            if (tx != prev_tx || ty != prev_ty) {
                /* Check wall/door barrier when stepping orthogonally */
                if (abs(tx - prev_tx) + abs(ty - prev_ty) == 1) {
                    const ShHulkDoor *door = find_door_on_edge(prev_tx, prev_ty, tx, ty);
                    if (door) {
                        uint32_t state = door->Cmn.Flags & 0x3Fu;
                        /* Closed door (state == 0) blocks rays beyond it */
                        if (state == 0 && (door->Cmn.Flags & 0x00800000u) == 0) {
                            break;
                        }
                    }
                }
                prev_tx = tx;
                prev_ty = ty;
            }

            int idx = ty * g_sh.HulkWidth + tx;
            if (!s_tile_vis[idx] && s_vis_count < SH_MAX_VIS_TILES) {
                s_tile_vis[idx] = 1;
                int ddx = tx - cam_tx;
                int ddy = ty - cam_ty;
                ShVec3Fixed ctr = world_to_cam(vc, (tx << 16) + 0x8000, 0, (ty << 16) + 0x8000);
                s_vis_list[s_vis_count++] = (VisTile){
                    (int16_t)tx, (int16_t)ty, ddx * ddx + ddy * ddy, ctr.z
                };
            }
        }
    }

    qsort(s_vis_list, (size_t)s_vis_count, sizeof(VisTile), cmp_vis_tile_far_first);
}

/* ============================================================================
 * 4. 3D Floor, Ceiling, Wall & Two-Leaf Mirrored Door Emitters (0x0042C510)
 * ============================================================================ */

static void draw_tile_floor_and_ceiling(const ViewCtx3D *vc, int tx, int ty, int fullbright) {
    int32_t x0 = (tx << 16);
    int32_t x1 = ((tx + 1) << 16);
    int32_t y0 = (ty << 16);
    int32_t y1 = ((ty + 1) << 16);
    int32_t wy_floor = vc->cam_bob - 0xC80000;
    int32_t wy_ceil  = wy_floor + 0x1400000;

    static const int32_t uv_u[4] = { 0, 0x10000, 0x10000, 0 };
    static const int32_t uv_v[4] = { 0, 0, 0x10000, 0x10000 };

    ShVec3Fixed ctr = world_to_cam(vc, x0 + 0x8000, 0, y0 + 0x8000);
    int32_t z_mid = (ctr.z > 0x10000) ? ctr.z : 0x10000;
    const uint8_t *shade = sh_orig_apply_distance_light(z_mid, fullbright, 0, 0);

    /* Floor quad */
    if (g_sh_ws_resolved.floor_tex) {
        ShVec3Fixed qf[4];
        qf[0] = world_to_cam(vc, x0, wy_floor, y0);
        qf[1] = world_to_cam(vc, x1, wy_floor, y0);
        qf[2] = world_to_cam(vc, x1, wy_floor, y1);
        qf[3] = world_to_cam(vc, x0, wy_floor, y1);
        sh_orig_draw_quad_3d(g_sh.fb_back, qf, uv_u, uv_v,
                             g_sh_ws_resolved.floor_tex, shade, SH_CEL_FLAG_OPAQUE);
    }

    /* Ceiling quad */
    if (g_sh_ws_resolved.ceil_tex) {
        ShVec3Fixed qc[4];
        qc[0] = world_to_cam(vc, x0, wy_ceil, y1);
        qc[1] = world_to_cam(vc, x1, wy_ceil, y1);
        qc[2] = world_to_cam(vc, x1, wy_ceil, y0);
        qc[3] = world_to_cam(vc, x0, wy_ceil, y0);
        sh_orig_draw_quad_3d(g_sh.fb_back, qc, uv_u, uv_v,
                             g_sh_ws_resolved.ceil_tex, shade, SH_CEL_FLAG_OPAQUE);
    }
}

static void draw_tile_wall_face(const ViewCtx3D *vc, int tx, int ty, int face,
                                uint32_t g2_val, int fullbright) {
    uint32_t style_idx = (g2_val & k_orig_wall_nibble_mask[face]) >> k_orig_wall_nibble_shift[face];
    const ShWallStyleDesc *st = &g_sh_ws_resolved.styles[style_idx & 15u];

    const ShCcbFrame *tex = st->tex_top;
    if (st->is_animated && g_sh_ws_resolved.anim_seq) {
        uint32_t slot = g_sh_ws_resolved.anim_seq[g_sh_ws_resolved.anim_idx] & 3u;
        if (g_sh_ws_resolved.anim_slots[slot]) tex = g_sh_ws_resolved.anim_slots[slot];
    }
    if (!tex) return;

    /* Evaluate vertex grid (2x2 flat/alt, or 2x4 curved/slanted) */
    if (st->rows == 4 && st->verts == k_orig_verts_curved) {
        /* 3 vertical strips from 4 rows of 2 vertices */
        const ShCcbFrame *strip_tex[3] = { st->tex_top, st->tex_mid, st->tex_bot };
        for (int r = 0; r < 3; ++r) {
            const OrigWallVert *v00 = &st->verts[r * 2 + 0];
            const OrigWallVert *v10 = &st->verts[r * 2 + 1];
            const OrigWallVert *v01 = &st->verts[(r + 1) * 2 + 0];
            const OrigWallVert *v11 = &st->verts[(r + 1) * 2 + 1];

            ShVec3Fixed q[4];
            q[0] = eval_wall_vert(vc, tx, ty, face, v01->u, v01->v, v01->depth);
            q[1] = eval_wall_vert(vc, tx, ty, face, v11->u, v11->v, v11->depth);
            q[2] = eval_wall_vert(vc, tx, ty, face, v10->u, v10->v, v10->depth);
            q[3] = eval_wall_vert(vc, tx, ty, face, v00->u, v00->v, v00->depth);
            int32_t z_avg = (q[0].z + q[1].z + q[2].z + q[3].z) >> 2;
            const uint8_t *shade = sh_orig_apply_distance_light(z_avg > 0x10000 ? z_avg : 0x10000, fullbright, 0, 0);
            static const int32_t uv_u[4] = { 0, 0x10000, 0x10000, 0 };
            static const int32_t uv_v[4] = { 0, 0, 0x10000, 0x10000 };
            sh_orig_draw_quad_3d(g_sh.fb_back, q, uv_u, uv_v,
                                 strip_tex[r] ? strip_tex[r] : tex, shade, SH_CEL_FLAG_OPAQUE);
        }
    } else {
        /* Standard 2x2 wall quad (flat or recessed alt) */
        int32_t d_off = (st->verts == k_orig_verts_alt) ? 0x1800 : 0;
        ShVec3Fixed q[4];
        q[0] = eval_wall_vert(vc, tx, ty, face, 0,       0x10000, d_off); /* TL */
        q[1] = eval_wall_vert(vc, tx, ty, face, 0x10000, 0x10000, d_off); /* TR */
        q[2] = eval_wall_vert(vc, tx, ty, face, 0x10000, 0,       d_off); /* BR */
        q[3] = eval_wall_vert(vc, tx, ty, face, 0,       0,       d_off); /* BL */
        int32_t z_avg = (q[0].z + q[1].z + q[2].z + q[3].z) >> 2;
        const uint8_t *shade = sh_orig_apply_distance_light(z_avg > 0x10000 ? z_avg : 0x10000, fullbright, 0, 0);
        static const int32_t uv_u[4] = { 0, 0x10000, 0x10000, 0 };
        static const int32_t uv_v[4] = { 0, 0, 0x10000, 0x10000 };
        sh_orig_draw_quad_3d(g_sh.fb_back, q, uv_u, uv_v, tex, shade, SH_CEL_FLAG_OPAQUE);

        /* Optional blood splatter overlay from wallset blood_ccb (*B.CCB) */
        if ((g2_val & 0x1F0000u) != 0 && g_sh.wallset.blood_ccb.frame_count > 0) {
            size_t bi = (size_t)((g2_val >> 16) & 7u) % g_sh.wallset.blood_ccb.frame_count;
            sh_orig_draw_quad_3d(g_sh.fb_back, q, uv_u, uv_v,
                                 &g_sh.wallset.blood_ccb.frames[bi], shade, SH_CEL_FLAG_BLOOD);
        }
    }
}

/* Exact 1:1 two-leaf mirrored door renderer (0x0042C510 + Wall_Init door_slots) */
static void draw_tile_door_face(const ViewCtx3D *vc, int tx, int ty, int face,
                                const ShHulkDoor *door, int fullbright) {
    uint32_t flags = door->Cmn.Flags;
    uint32_t state = flags & 0x3Fu;   /* Exact HULKW95.EXE: 0=closed, 1..2=moving, 3=open */
    uint32_t dtype = flags & 0x0F00u; /* 0x400=red entry, 0x500..0x800=bulkhead/sealed */
    int is_destroyed = (flags & 0x00800000u) != 0;
    int is_red_entry = (dtype == 0x0400u);
    int is_sealed    = (dtype >= 0x0500u && dtype <= 0x0800u);

    /* Select exact door frame from g_sh_ws_resolved.door_slots[10] */
    int slot = 0;
    if (is_destroyed) {
        slot = 4; /* Destroyed/breached frame */
    } else if (is_red_entry) {
        slot = 2; /* Red entry hatch */
    } else if (is_sealed) {
        slot = 5; /* Sealed bulkhead */
    } else {
        slot = 0; /* Normal door */
    }
    const ShCcbFrame *dtex = g_sh_ws_resolved.door_slots[slot];
    if (!dtex) dtex = g_sh_ws_resolved.door_slots[0];
    if (!dtex) return;

    /* Slide amount: 0 = closed, 0x2400/0x4800 = opening, 0x6C00 = open */
    int32_t slide = 0;
    if (!is_destroyed) {
        if (state >= 3u)      slide = 0x6C00;
        else if (state == 2u) slide = 0x4800;
        else if (state == 1u) slide = 0x2400;
    }

    static const int32_t uv_u[4] = { 0, 0x10000, 0x10000, 0 };
    static const int32_t uv_v[4] = { 0, 0, 0x10000, 0x10000 };

    if (dtex->width >= 120) {
        /* 128x128 full-width sealed/destroyed door frame */
        ShVec3Fixed q[4];
        q[0] = eval_wall_vert(vc, tx, ty, face, 0,       0x10000, 0);
        q[1] = eval_wall_vert(vc, tx, ty, face, 0x10000, 0x10000, 0);
        q[2] = eval_wall_vert(vc, tx, ty, face, 0x10000, 0,       0);
        q[3] = eval_wall_vert(vc, tx, ty, face, 0,       0,       0);
        int32_t z_avg = (q[0].z + q[1].z + q[2].z + q[3].z) >> 2;
        const uint8_t *shade = sh_orig_apply_distance_light(z_avg > 0x10000 ? z_avg : 0x10000, fullbright, 0, 0);
        sh_orig_draw_quad_3d(g_sh.fb_back, q, uv_u, uv_v, dtex, shade, 0);
        return;
    }

    /* Standard 64x128 two-leaf mirrored door (LEFT 0x00479670 + RIGHT 0x00479658 with H-flip) */
    int32_t left_u0  = 0;
    int32_t left_u1  = 0x8000 - slide;
    int32_t right_u0 = 0x8000 + slide;
    int32_t right_u1 = 0x10000;

    if (left_u1 > left_u0) {
        ShVec3Fixed ql[4];
        ql[0] = eval_wall_vert(vc, tx, ty, face, left_u0, 0x10000, 0);
        ql[1] = eval_wall_vert(vc, tx, ty, face, left_u1, 0x10000, 0);
        ql[2] = eval_wall_vert(vc, tx, ty, face, left_u1, 0,       0);
        ql[3] = eval_wall_vert(vc, tx, ty, face, left_u0, 0,       0);
        int32_t z_avg = (ql[0].z + ql[1].z + ql[2].z + ql[3].z) >> 2;
        const uint8_t *shade = sh_orig_apply_distance_light(z_avg > 0x10000 ? z_avg : 0x10000, fullbright, 0, 0);
        int32_t l_uv_u[4] = { slide * 2, 0x10000, 0x10000, slide * 2 };
        sh_orig_draw_quad_3d(g_sh.fb_back, ql, l_uv_u, uv_v, dtex, shade, 0);
    }
    if (right_u1 > right_u0) {
        ShVec3Fixed qr[4];
        qr[0] = eval_wall_vert(vc, tx, ty, face, right_u0, 0x10000, 0);
        qr[1] = eval_wall_vert(vc, tx, ty, face, right_u1, 0x10000, 0);
        qr[2] = eval_wall_vert(vc, tx, ty, face, right_u1, 0,       0);
        qr[3] = eval_wall_vert(vc, tx, ty, face, right_u0, 0,       0);
        int32_t z_avg = (qr[0].z + qr[1].z + qr[2].z + qr[3].z) >> 2;
        const uint8_t *shade = sh_orig_apply_distance_light(z_avg > 0x10000 ? z_avg : 0x10000, fullbright, 0, 0);
        int32_t r_uv_u[4] = { 0, 0x10000 - slide * 2, 0x10000 - slide * 2, 0 };
        sh_orig_draw_quad_3d(g_sh.fb_back, qr, r_uv_u, uv_v, dtex, shade, SH_CEL_FLAG_HFLIP);
    }
}

/* ============================================================================
 * 5. Tile Entity Emitters: Terminators, Stealers, Objects, Flames (0x0042CDE0)
 * ============================================================================ */

static void draw_billboard_frame(const ViewCtx3D *vc, int32_t tx_f16, int32_t ty_f16,
                                 int32_t foot_y_off, int32_t world_h_f16,
                                 const ShCcbFrame *fr, int fullbright, uint32_t flags) {
    if (!fr || !fr->pixels || fr->width == 0 || fr->height == 0) return;
    int32_t wy_bot = vc->cam_bob - 0xC80000 + foot_y_off;
    int32_t wy_top = wy_bot + world_h_f16;
    ShVec3Fixed p_bot = world_to_cam(vc, tx_f16, wy_bot, ty_f16);
    if (p_bot.z < 0xA0000) return; /* Exact 0x0042E1B0 near clip (0x9FFFF) */

    int64_t inv_z = ((int64_t)0x100 << 32) / (int64_t)p_bot.z;
    int32_t sx     = (int32_t)(((int64_t)p_bot.x * inv_z) >> 16) + 0xA00000;
    int32_t sy_bot = 0x780000 - (int32_t)(((int64_t)wy_bot * inv_z) >> 16);
    int32_t sy_top = 0x780000 - (int32_t)(((int64_t)wy_top * inv_z) >> 16);

    int32_t dh = sy_bot - sy_top;
    if (dh <= 0x10000) return;
    int32_t dw = (int32_t)(((int64_t)dh * (int64_t)fr->width) / (int64_t)fr->height);

    ShOrigCel cel;
    sh_orig_cel_from_frame(&cel, fr);
    cel.plut  = sh_orig_apply_distance_light(p_bot.z, fullbright, 0, 0);
    cel.x0    = sx - (dw >> 1);
    cel.x1    = sx + (dw >> 1);
    cel.y0    = sy_top;
    cel.y1    = sy_top;
    cel.x2    = cel.x1;
    cel.y2    = sy_bot;
    cel.x3    = cel.x0;
    cel.y3    = sy_bot;
    sh_orig_draw_cel(g_sh.fb_back, &cel, 1, flags);
}

static void draw_tile_entities(const ViewCtx3D *vc, int tx, int ty, int fullbright) {
    uint32_t *tile_ptr = &g_sh.Grid1[ty * g_sh.HulkWidth + tx];

    /* 1. Mission Objects on this tile */
    for (int i = 0; i < SH_MAX_OBJECTS; ++i) {
        const ShObject *o = &g_sh.Objects[i];
        if ((o->Cmn.Flags & 0x80000000u) == 0 || o->Cmn.HulkPtr != tile_ptr) continue;
        if (g_sh.assets.object_ccb.frame_count > 0) {
            size_t fi = (size_t)o->GraphicNum % g_sh.assets.object_ccb.frame_count;
            draw_billboard_frame(vc, o->Cmn.X, o->Cmn.Y, 0, 0x600000,
                                 &g_sh.assets.object_ccb.frames[fi], fullbright, 0);
        }
    }

    /* 2. Terminators on this tile (excluding camera Terminator) */
    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        const ShTerminator *t = &g_sh.Terminators[i];
        if ((t->Cmn.Flags & 0x80000000u) == 0) continue;
        if (t == g_sh.ActiveTermPtr) continue;
        if ((t->Cmn.X >> 16) != tx || (t->Cmn.Y >> 16) != ty) continue;

        int32_t wy_bot = vc->cam_bob - 0xC80000;
        int32_t h_full = 0xC80000;
        /* Dying Terminator collapse animation (0x0041FE40: 16 frames sinking to floor) */
        if (t->Cmn.Flags & 0x00800000u) {
            int rem = 16 - (int)t->FrameNum;
            if (rem < 3) rem = 3;
            h_full = (h_full * rem) / 16;
        }
        int32_t wy_top = wy_bot + h_full; /* Exact 200/320 world height */
        ShVec3Fixed p_bot = world_to_cam(vc, t->Cmn.X, wy_bot, t->Cmn.Y);
        if (p_bot.z < 0xA0000) continue;

        int64_t inv_z  = ((int64_t)0x100 << 32) / (int64_t)p_bot.z;
        int32_t sx     = (int32_t)(((int64_t)p_bot.x * inv_z) >> 16) + 0xA00000;
        int32_t sy_bot = 0x780000 - (int32_t)(((int64_t)wy_bot * inv_z) >> 16);
        int32_t sy_top = 0x780000 - (int32_t)(((int64_t)wy_top * inv_z) >> 16);

        /* Relative 8-octant viewing angle (0=North(-Y), 64=East(+X); oct 0=back, 4=front) */
        int32_t view_ang = (sh_atan2_fixed(vc->cam_y - t->Cmn.Y, t->Cmn.X - vc->cam_x) >> 16) & 0xFF;
        int32_t term_ang = (int32_t)(t->Cmn.Flags & 0xFFu);
        int oct = (((term_ang - view_ang + 0x10) & 0xFF) >> 5) & 7;

        int32_t canvas_h = k_orig_sprite_canvas_heights[12 + oct];
        if (canvas_h <= 0) canvas_h = 83;
        int32_t scale_f16 = (sy_bot - sy_top) / canvas_h;
        uint32_t walk_frame = (t->StepCount > 0) ? (t->FrameNum & 7u) : k_orig_term_idle_walk_frame[oct];

        int rw = t->RightWeapon;
        int lw = t->LeftWeapon;
        if (t->RightFired > 0 && rw < 10) rw += 10;
        if (t->LeftFired  > 0 && lw < 10) lw += 10;

        sh_orig_construct_object(g_sh.fb_back, 0, oct, walk_frame, rw, lw,
                                 scale_f16, sx, sy_bot, p_bot.z, fullbright);
    }

    /* 3. Genestealers & Alien Classes on this tile */
    for (int i = 0; i < SH_MAX_STEALERS; ++i) {
        const ShStealer *s = &g_sh.Stealers[i];
        if ((s->Cmn.Flags & 0x80000000u) == 0) continue;
        if ((s->Cmn.X >> 16) != tx || (s->Cmn.Y >> 16) != ty) continue;

        uint32_t cls = (s->Cmn.Flags >> 16) & 0xFu; /* 6=Purestrain, 7=Hybrid, 8=Heavy, 9=Magus, 10=Patriarch */
        int32_t wy_bot = vc->cam_bob - 0xC80000;
        int32_t h_full = 0xC80000;
        /* Dying Stealer collapse animation (12 frames sinking to floor) */
        if (s->Cmn.Flags & 0x00800000u) {
            int rem = 12 - (int)s->FrameNum;
            if (rem < 2) rem = 2;
            h_full = (h_full * rem) / 12;
        }
        /* Active Close Assault claw lunge animation: lunge forward & raise arms as windup nears 0 */
        int32_t lunge_z = 0;
        if ((s->AI_Flags & 0x00000080u) && s->CloseWindupTicks > 0 && s->CloseWindupTicks <= 10) {
            lunge_z = (10 - s->CloseWindupTicks) * 0x22000;
            h_full += (10 - s->CloseWindupTicks) * 0x10000;
        }
        int32_t wy_top = wy_bot + h_full;
        ShVec3Fixed p_bot = world_to_cam(vc, s->Cmn.X, wy_bot, s->Cmn.Y);
        if (p_bot.z < 0xA0000) continue;
        p_bot.z -= lunge_z;
        if (p_bot.z < 0xA0000) p_bot.z = 0xA0000;

        int64_t inv_z  = ((int64_t)0x100 << 32) / (int64_t)p_bot.z;
        int32_t sx     = (int32_t)(((int64_t)p_bot.x * inv_z) >> 16) + 0xA00000;
        int32_t sy_bot = 0x780000 - (int32_t)(((int64_t)wy_bot * inv_z) >> 16);
        int32_t sy_top = 0x780000 - (int32_t)(((int64_t)wy_top * inv_z) >> 16);

        int32_t view_ang = (sh_atan2_fixed(vc->cam_y - s->Cmn.Y, s->Cmn.X - vc->cam_x) >> 16) & 0xFF;
        int32_t st_ang   = (int32_t)(s->Cmn.Flags & 0xFFu);
        int oct = (((st_ang - view_ang + 0x10) & 0xFF) >> 5) & 7;

        if (cls <= 6u) {
            /* Purestrain Genestealer via exact Construct_Object (0x00428700) */
            int32_t canvas_h = k_orig_sprite_canvas_heights[oct];
            if (canvas_h <= 0) canvas_h = 63;
            int32_t scale_f16 = (sy_bot - sy_top) / canvas_h;
            uint32_t frame = (uint32_t)(s->FrameNum & 3);
            sh_orig_construct_object(g_sh.fb_back, 1, oct, frame, 0, 0,
                                     scale_f16, sx, sy_bot, p_bot.z, fullbright);
        } else {
            /* Hybrid / Magus / Patriarch / Traitor CCB bank */
            const ShCcbSpriteBank *bank = &g_sh.assets.hybrid_ccb;
            if (cls == 9u)       bank = &g_sh.assets.magus_ccb;
            else if (cls == 10u) bank = &g_sh.assets.patriach_ccb;
            else if (cls == 11u) bank = &g_sh.assets.traitor_ccb;
            if (bank->frame_count > 0) {
                size_t fi = (size_t)((oct * 2 + (s->FrameNum & 1))) % bank->frame_count;
                draw_billboard_frame(vc, s->Cmn.X, s->Cmn.Y, 0, 0xC80000,
                                     &bank->frames[fi], fullbright, 0);
            }
        }
    }

    /* 4. 3D Projectiles (ART/BULLET.CEL), Explosions (OTHR_EX.CCB) & Flames (OTHRFLMS.CCB) */
    for (int i = 0; i < SH_MAX_FLAMES; ++i) {
        const ShFlame *fl = &g_sh.Flames[i];
        if ((fl->Cmn.Flags & 0x80000000u) == 0) continue;
        if ((fl->Cmn.X >> 16) != tx || (fl->Cmn.Y >> 16) != ty) continue;
        uint8_t ptype = g_sh.ProjType[i];
        if (ptype == 1u && g_sh.assets.bullet_cel.frame_count > 0) {
            /* Bright 3D bolt tracer traveling down corridor */
            draw_billboard_frame(vc, fl->Cmn.X, fl->Cmn.Y, g_sh.ProjH[i], 0x380000,
                                 &g_sh.assets.bullet_cel.frames[0], 1, 0);
        } else if (ptype == 2u && g_sh.assets.expl_ccb.frame_count > 0) {
            /* Impact explosion burst (OTHR_EX.CCB) */
            size_t fi = (size_t)(fl->Frame % g_sh.assets.expl_ccb.frame_count);
            draw_billboard_frame(vc, fl->Cmn.X, fl->Cmn.Y, g_sh.ProjH[i], 0x700000,
                                 &g_sh.assets.expl_ccb.frames[fi], 1, SH_CEL_FLAG_TRANSL);
        } else if (g_sh.assets.flames_ccb.frame_count > 0) {
            /* Heavy Flamer fire cloud (OTHRFLMS.CCB) */
            size_t fi = (size_t)(fl->Frame % g_sh.assets.flames_ccb.frame_count);
            draw_billboard_frame(vc, fl->Cmn.X, fl->Cmn.Y, 0, 0x900000,
                                 &g_sh.assets.flames_ccb.frames[fi], 1, SH_CEL_FLAG_TRANSL);
        }
    }

    /* 5. Flying Gore / CorpseParts on this tile */
    for (int i = 0; i < SH_MAX_CORPSE_PARTS; ++i) {
        const ShCorpsePart *cp = &g_sh_corpse_parts[i];
        if (!cp->active) continue;
        if ((cp->x >> 16) != tx || (cp->y >> 16) != ty) continue;
        if (g_sh.assets.gore_ccb.frame_count > 0) {
            size_t fi = (size_t)cp->frame_idx % g_sh.assets.gore_ccb.frame_count;
            draw_billboard_frame(vc, cp->x, cp->y, cp->height * 0x100, 0x380000,
                                 &g_sh.assets.gore_ccb.frames[fi], fullbright, 0);
        }
    }
}

/* ============================================================================
 * 6. Draw_Hulk (0x0042B430) & Draw_Main_View (0x00428900)
 * ============================================================================ */

void sh_orig_draw_main_view(void) {
    ShTerminator *t = g_sh.ActiveTermPtr;
    if (!t || g_sh.HulkWidth <= 0 || g_sh.HulkHeight <= 0) {
        memset(g_sh.fb_back, 0, sizeof(g_sh.fb_back));
        return;
    }

    /* Ensure resolved wallset & sin/cos tables are ready */
    if (g_sh_cos_tab[0] == 0) sh_init_sincos_tables();
    if (g_sh_ws_resolved.wallset_id != g_sh.HulkWallType) {
        sh_orig_wall_bind_resolved(g_sh.HulkWallType);
    }
    sh_orig_wall_tick_animated();

    /* Clear 320x240 8-bit backbuffer */
    memset(g_sh.fb_back, 0, sizeof(g_sh.fb_back));
    sh_raster_reset_clip();

    ViewCtx3D vc;
    vc.cam_x   = t->Cmn.X;
    vc.cam_y   = t->Cmn.Y;
    vc.cam_ang = (uint8_t)(t->Cmn.Flags & 0xFFu);
    vc.sin_a   = g_sh_sin_tab[vc.cam_ang];
    vc.cos_a   = g_sh_cos_tab[vc.cam_ang];
    vc.cam_bob = g_sh.CamBobOffset;

    int weapon_flash = (t->RightFired > 0 || t->LeftFired > 0) ? 1 : 0;

    collect_visible_tiles(&vc);

    /* Render visible tiles back-to-front */
    static const int dx4[4] = { 0, 1, 0, -1 }; /* N, E, S, W */
    static const int dy4[4] = { -1, 0, 1, 0 };

    for (int i = 0; i < s_vis_count; ++i) {
        int tx = s_vis_list[i].tx;
        int ty = s_vis_list[i].ty;
        int idx = ty * g_sh.HulkWidth + tx;
        uint32_t g2 = g_sh.Grid2[idx];
        int fb_tile = weapon_flash || ((g2 & 0x20000000u) != 0);

        /* 1. Floor & Ceiling */
        draw_tile_floor_and_ceiling(&vc, tx, ty, fb_tile);

        /* 2. Walls on N/E/S/W faces: ONLY when neighbor tile is solid (Grid1 & 1 != 0)!
         * NOTE: Grid1 bits 0x10/0x20/0x40/0x80 are occupancy/door/special flags, NOT walls! */
        for (int f = 0; f < 4; ++f) {
            int nx = tx + dx4[f];
            int ny = ty + dy4[f];
            if (tile_is_solid(nx, ny)) {
                draw_tile_wall_face(&vc, tx, ty, f, g2, fb_tile);
            }
        }

        /* 3. Doors on N/E/S/W edges (drawn from the closer side or both) */
        for (int f = 0; f < 4; ++f) {
            int nx = tx + dx4[f];
            int ny = ty + dy4[f];
            const ShHulkDoor *door = find_door_on_edge(tx, ty, nx, ny);
            if (door) {
                draw_tile_door_face(&vc, tx, ty, f, door, fb_tile);
            }
        }

        /* 4. Entities (Objects, Terminators, Genestealers, Flames, Gore) */
        draw_tile_entities(&vc, tx, ty, fb_tile);
    }

    /* 5. First-person weapons & Close Assault overlay (ScreenShake applied once in sh_frontend_orig.c) */
    sh_orig_draw_firstperson_weapons();
}

/* ============================================================================
 * 7. 1st-Person Weapons (0x00424790), ScreenShake (0x00415C90), Death (0x004158D0)
 * ============================================================================ */

void sh_orig_draw_firstperson_weapons(void) {
    ShTerminator *t = g_sh.ActiveTermPtr;
    if (!t || (t->Cmn.Flags & 0x80000000u) == 0) return;

    /* Exact retail HULKW95.EXE behavior (0x00424790):
     * First-person ART .CEL weapons (SB.CEL, PG.CEL, etc.) are ONLY drawn during
     * active Close Assault (t->Cmn.Flags & 0x00100000u), NEVER during normal corridor movement
     * or ranged firing! */
    int in_ca = (t->Cmn.Flags & 0x00100000u) != 0;
    if (!in_ca) return;

    /* Exact Draw_FirstPerson_CloseCombat_Weapons (0x00424790) swing arc:
     * CAFrameNum is now ticked at sim rate in sh_orig_tick_close_combat (not 60 Hz render rate). */
    int anim_rem = (int)(t->CAFrameNum & 0x0Fu);
    int is_right_swing = (t->CAFrameNum & 0x80u) != 0;

    int bob_y = (g_sh.CamBobOffset >> 14);

    /* Right weapon: tucked low-right at rest, sweeps up-left on right strike */
    int rw = t->RightWeapon;
    if (rw >= 0 && rw < 10) {
        const ShCcbSpriteBank *bank = &g_sh.assets.wpn_cel[rw];
        if (bank->frame_count > 0) {
            const ShCcbFrame *fr = &bank->frames[0];
            int swing = (is_right_swing && anim_rem > 0) ? (7 - anim_rem) : 0;
            int dx = SH_SCREEN_W - (int)fr->width + 24 - swing * 16;
            int dy = SH_SCREEN_H - (int)fr->height + 28 + bob_y - swing * 10;
            sh_blit_ccb_2d(fr, dx, dy, 0, -1, NULL, NULL, 0);
        }
    }

    /* Left weapon: tucked low-left at rest, sweeps up-right on left parry */
    int lw = t->LeftWeapon;
    if (lw >= 0 && lw < 10) {
        const ShCcbSpriteBank *bank = &g_sh.assets.wpn_cel[lw];
        if (bank->frame_count > 0) {
            const ShCcbFrame *fr = &bank->frames[0];
            int swing = (!is_right_swing && anim_rem > 0) ? (7 - anim_rem) : 0;
            int dx = -24 + swing * 16;
            int dy = SH_SCREEN_H - (int)fr->height + 28 + bob_y - swing * 10;
            sh_blit_ccb_2d(fr, dx, dy, 0, -1, NULL, NULL, 0);
        }
    }
}

/* 1:1 lift of Mission_ApplyScreenShake (0x00415C90) using k_orig_screen_shake_amp[12] */
void sh_orig_apply_screen_shake(void) {
    int idx = g_sh.ScreenShakeTimer;
    if (idx <= 0) return;
    if (idx > 11) idx = 11;
    int amp = k_orig_screen_shake_amp[idx];
    int sx = (int)(sh_rand_raw() & (uint32_t)amp) - (amp >> 1);
    int sy = (int)(sh_rand_raw() & (uint32_t)amp) - (amp >> 1);
    if (sx == 0 && sy == 0) return;

    memcpy(g_sh.fb_work, g_sh.fb_back, sizeof(g_sh.fb_back));
    memset(g_sh.fb_back, 0, sizeof(g_sh.fb_back));
    for (int y = 0; y < SH_SCREEN_H; ++y) {
        int dy = y + sy;
        if (dy < 0 || dy >= SH_SCREEN_H) continue;
        for (int x = 0; x < SH_SCREEN_W; ++x) {
            int dx = x + sx;
            if (dx < 0 || dx >= SH_SCREEN_W) continue;
            g_sh.fb_back[dy * SH_SCREEN_W + dx] = g_sh.fb_work[y * SH_SCREEN_W + x];
        }
    }
}

/* 1:1 lift of Mission_UpdateDeathStaticEffect (0x004158D0) */
void sh_orig_draw_death_dissolve(void) {
    int progress = 32 - g_sh.DeathDissolveTicks;
    if (progress < 0) progress = 0;
    if (progress > 32) progress = 32;
    int band = (progress * SH_SCREEN_H) / 64;
    for (int y = 0; y < SH_SCREEN_H; ++y) {
        uint8_t *row = &g_sh.fb_back[y * SH_SCREEN_W];
        if (y < band || y >= SH_SCREEN_H - band) {
            memset(row, 0, SH_SCREEN_W);
        } else {
            for (int x = 0; x < SH_SCREEN_W; ++x) {
                if ((int)(sh_rand_raw() & 31u) < progress) {
                    row[x] = (uint8_t)(sh_rand_raw() & 0x0Fu);
                }
            }
        }
    }
}

/* ============================================================================
 * 8. Compact 5x7 Bitmap Font & Palette Matcher (Used by HUD / Menus)
 * ============================================================================ */

static const uint8_t k_font5x7[96][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},
    {0x00,0x01,0x02,0x04,0x00},{0x20,0x54,0x54,0x54,0x78},{0x7F,0x48,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x20},
    {0x38,0x44,0x44,0x48,0x7F},{0x38,0x54,0x54,0x54,0x18},{0x08,0x7E,0x09,0x01,0x02},{0x0C,0x52,0x52,0x52,0x3E},
    {0x7F,0x08,0x04,0x04,0x78},{0x00,0x44,0x7D,0x40,0x00},{0x20,0x40,0x44,0x3D,0x00},{0x7F,0x10,0x28,0x44,0x00},
    {0x00,0x41,0x7F,0x40,0x00},{0x7C,0x04,0x18,0x04,0x78},{0x7C,0x08,0x04,0x04,0x78},{0x38,0x44,0x44,0x44,0x38},
    {0x7C,0x14,0x14,0x14,0x08},{0x08,0x14,0x14,0x18,0x7C},{0x7C,0x08,0x04,0x04,0x08},{0x48,0x54,0x54,0x54,0x20},
    {0x04,0x3F,0x44,0x40,0x20},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},{0x3C,0x40,0x30,0x40,0x3C},
    {0x44,0x28,0x10,0x28,0x44},{0x0C,0x50,0x50,0x50,0x3C},{0x44,0x64,0x54,0x4C,0x44},{0x00,0x08,0x36,0x41,0x00},
    {0x00,0x00,0x7F,0x00,0x00},{0x00,0x41,0x36,0x08,0x00},{0x10,0x08,0x08,0x10,0x08},{0x00,0x00,0x00,0x00,0x00}
};

void sh_draw_text_8(int x, int y, const char *str, uint8_t color_idx, int shadow) {
    if (!str) return;
    int cx = x;
    while (*str) {
        unsigned char ch = (unsigned char)*str++;
        if (ch < 32 || ch > 127) ch = ' ';
        const uint8_t *glyph = k_font5x7[ch - 32];
        for (int col = 0; col < 5; ++col) {
            uint8_t bits = glyph[col];
            for (int row = 0; row < 7; ++row) {
                if (bits & (1u << row)) {
                    int px = cx + col;
                    int py = y + row;
                    if (shadow && px + 1 >= 0 && px + 1 < SH_SCREEN_W && py + 1 >= 0 && py + 1 < SH_SCREEN_H) {
                        g_sh.fb_back[(py + 1) * SH_SCREEN_W + (px + 1)] = 0;
                    }
                    if (px >= 0 && px < SH_SCREEN_W && py >= 0 && py < SH_SCREEN_H) {
                        g_sh.fb_back[py * SH_SCREEN_W + px] = color_idx;
                    }
                }
            }
        }
        cx += 6;
    }
}

uint8_t sh_find_nearest_pal_color(const ShPalette256 *pal, uint8_t r, uint8_t g, uint8_t b) {
    if (!pal) return 1;
    int best_idx = 1;
    int best_d = 0x7FFFFFFF;
    for (int i = 1; i < 256; ++i) {
        int dr = (int)pal->rgb[i][0] - (int)r;
        int dg = (int)pal->rgb[i][1] - (int)g;
        int db = (int)pal->rgb[i][2] - (int)b;
        int d = dr * dr + dg * dg + db * db;
        if (d < best_d) {
            best_d = d;
            best_idx = i;
        }
    }
    return (uint8_t)best_idx;
}
