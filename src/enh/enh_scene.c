/*
 * enh_scene.c - 3D scene quad capture queue, 16:9 overlay queue, and HUD alpha layer.
 */
#include "enh/enh_scene.h"
#include "enh/enh_interp.h"

#include <stdlib.h>
#include <string.h>

EnhScene g_enh_scene;

#define FP16_TO_F(v) ((float)(v) * (1.0f / 65536.0f))

void enh_cel_get_dims(const uint32_t *cel, int *w, int *h, int *pitch, int *bpp) {
    int cw = (cel[0x0F] != 0u) ? (int)((cel[0x0F] + 1u) >> 16) : (int)cel[0x0E];
    int ch = (cel[0x12] != 0u) ? (int)((cel[0x12] + 1u) >> 16) : (int)cel[0x11];
    if (cw <= 0) cw = (int)cel[0x0E];
    if (ch <= 0) ch = (int)cel[0x11];
    int cp = (int)cel[0x10];
    int cb = (int)((cel[0x0D] & 7u) + 1u);
    if (cp <= 0) cp = (cb >= 8) ? cw : ((cw * cb + 7) >> 3);
    if (w) *w = cw;
    if (h) *h = ch;
    if (pitch) *pitch = cp;
    if (bpp) *bpp = cb;
}

void enh_scene_begin_3d(void) {
    g_enh_scene.count = 0;
    g_enh_scene.overlay_count = 0;
    g_enh_scene.in_3d_capture = 1;
    g_enh_scene.has_3d_frame = 0;
    g_enh_scene.in_sprite_parts = 0;
    g_enh_scene.active_ent_va = 0;
    g_enh_scene.dim_factor = 1.0f;
    g_enh_scene.hud_dim = 1.0f;
    g_enh_scene.fade_out_active = 0;
    g_enh_scene.shake_x = 0.0f;
    g_enh_scene.shake_y = 0.0f;
    g_enh_scene.death_static_active = 0;
    g_enh_scene.death_static_need_snap = 0;
    enh_interp_reset();
}

void enh_scene_end_3d(void) {
    g_enh_scene.in_3d_capture = 0;
    g_enh_scene.in_sprite_parts = 0;
    g_enh_scene.has_3d_frame = (g_enh_scene.count > 0) ? 1 : 0;
}

void enh_scene_clear_3d(void) {
    g_enh_scene.count = 0;
    g_enh_scene.overlay_count = 0;
    g_enh_scene.has_3d_frame = 0;
    g_enh_scene.in_3d_capture = 0;
    g_enh_scene.hud_capture_active = 0;
    g_enh_scene.in_sprite_parts = 0;
    g_enh_scene.dim_factor = 1.0f;
    g_enh_scene.hud_dim = 1.0f;
    g_enh_scene.fade_out_active = 0;
    g_enh_scene.shake_x = 0.0f;
    g_enh_scene.shake_y = 0.0f;
    g_enh_scene.death_static_active = 0;
    g_enh_scene.death_static_need_snap = 0;
    enh_interp_reset();
}

void enh_scene_begin_hud(void) {
    memset(g_enh_scene.hud_alpha, 0, sizeof(g_enh_scene.hud_alpha));
    g_enh_scene.hud_capture_active = 1;
}

static EnhQuad *alloc_quad(void) {
    if (g_enh_scene.count >= g_enh_scene.cap) {
        int new_cap = (g_enh_scene.cap == 0) ? 2048 : g_enh_scene.cap * 2;
        EnhQuad *nq = (EnhQuad *)realloc(g_enh_scene.quads, (size_t)new_cap * sizeof(EnhQuad));
        if (!nq) return NULL;
        g_enh_scene.quads = nq;
        g_enh_scene.cap = new_cap;
    }
    return &g_enh_scene.quads[g_enh_scene.count++];
}

void enh_scene_push_quad_f(const float pos[4][3], const float uv[4][2],
                           const uint32_t *cel, EnhQuadKind kind,
                           int32_t dist_fp, float light_boost) {
    if (!cel) return;
    const uint8_t *pdat = (const uint8_t *)(uintptr_t)cel[9];
    if (!pdat) return;

    int w = 0, h = 0, pitch = 0, bpp = 8;
    enh_cel_get_dims(cel, &w, &h, &pitch, &bpp);
    if (w <= 0 || h <= 0) return;

    EnhQuad *q = alloc_quad();
    if (!q) return;

    memcpy(q->pos, pos, sizeof(q->pos));
    memcpy(q->uv, uv, sizeof(q->uv));
    q->pdat = pdat;
    q->w = w;
    q->h = h;
    q->pitch = pitch;
    q->bpp = bpp;
    q->plut = (const uint8_t *)(uintptr_t)cel[8];
    uintptr_t lut_base = (uintptr_t)(*(volatile uint32_t *)(uintptr_t)0x0049BCA4u);
    uintptr_t plut_va = (uintptr_t)q->plut;
    if (lut_base && plut_va >= lut_base && plut_va < lut_base + 0x2000u) {
        q->base_plut = (const uint8_t *)lut_base;
    } else {
        q->base_plut = q->plut;
    }
    q->blend_mode = (uint8_t)(cel[0x0D] & 0x38u);
    q->thresh = (uint8_t)cel[0x13];
    q->kind = (uint8_t)kind;
    q->pad = 0;
    q->dist = FP16_TO_F(dist_fp);
    q->light_boost = light_boost;
    if (kind == ENH_QUAD_SPRITE && g_enh_scene.active_ent_va != 0u) {
        q->ent_va = g_enh_scene.active_ent_va;
        q->ent_x0 = g_enh_scene.active_ent_x0;
        q->ent_y0 = g_enh_scene.active_ent_y0;
        q->ent_z0 = g_enh_scene.active_ent_z0;
    } else {
        q->ent_va = 0u;
        q->ent_x0 = 0;
        q->ent_y0 = 0;
        q->ent_z0 = 0;
    }
}

void enh_scene_push_quad_fp(const int32_t p0[3], const int32_t p1[3],
                            const int32_t p2[3], const int32_t p3[3],
                            const uint32_t *cel, int flip_x,
                            EnhQuadKind kind, int32_t dist_fp, float light_boost) {
    if (p0[2] <= 0 && p1[2] <= 0 && p2[2] <= 0 && p3[2] <= 0) return;

    float pos[4][3] = {
        { FP16_TO_F(p0[0]), FP16_TO_F(p0[1]), FP16_TO_F(p0[2]) },
        { FP16_TO_F(p1[0]), FP16_TO_F(p1[1]), FP16_TO_F(p1[2]) },
        { FP16_TO_F(p2[0]), FP16_TO_F(p2[1]), FP16_TO_F(p2[2]) },
        { FP16_TO_F(p3[0]), FP16_TO_F(p3[1]), FP16_TO_F(p3[2]) },
    };
    float u0 = flip_x ? 1.0f : 0.0f;
    float u1 = flip_x ? 0.0f : 1.0f;
    float uv[4][2] = {
        { u0, 0.0f },
        { u1, 0.0f },
        { u1, 1.0f },
        { u0, 1.0f },
    };
    enh_scene_push_quad_f(pos, uv, cel, kind, dist_fp, light_boost);
}

void enh_scene_push_overlay(const uint32_t *cel, float x0, float y0, float x1, float y1,
                            int flip_x, EnhOverlayAnchor anchor, int force_refresh) {
    if (!cel || g_enh_scene.overlay_count >= ENH_MAX_OVERLAYS) return;
    const uint8_t *pdat = (const uint8_t *)(uintptr_t)cel[9];
    if (!pdat) return;

    int w = 0, h = 0, pitch = 0, bpp = 8;
    enh_cel_get_dims(cel, &w, &h, &pitch, &bpp);
    if (w <= 0 || h <= 0) return;

    EnhOverlayQuad *ov = &g_enh_scene.overlays[g_enh_scene.overlay_count++];
    ov->x0 = x0;
    ov->y0 = y0;
    ov->x1 = x1;
    ov->y1 = y1;
    ov->pdat = pdat;
    ov->w = w;
    ov->h = h;
    ov->pitch = pitch;
    ov->bpp = bpp;
    ov->plut = (const uint8_t *)(uintptr_t)cel[8];
    ov->blend_mode = (uint8_t)(cel[0x0D] & 0x38u);
    ov->thresh = (uint8_t)cel[0x13];
    ov->flip_x = flip_x ? 1u : 0u;
    ov->anchor = (uint8_t)anchor;
    ov->force_refresh = force_refresh ? 1u : 0u;
    ov->has_interp = 0u;
    ov->target_x0 = x0;
    ov->target_y0 = y0;
    ov->target_x1 = x1;
    ov->target_y1 = y1;
}

void enh_scene_set_last_overlay_target(float x0, float y0, float x1, float y1) {
    if (g_enh_scene.overlay_count <= 0) return;
    EnhOverlayQuad *ov = &g_enh_scene.overlays[g_enh_scene.overlay_count - 1];
    ov->target_x0 = x0;
    ov->target_y0 = y0;
    ov->target_x1 = x1;
    ov->target_y1 = y1;
    ov->has_interp = 1u;
}

void enh_scene_set_active_entity(uintptr_t ent_va) {
    g_enh_scene.active_ent_va = ent_va;
    if (ent_va != 0u) {
        const int32_t *e = (const int32_t *)ent_va;
        g_enh_scene.active_ent_x0 = e[1];
        g_enh_scene.active_ent_y0 = e[2];
        g_enh_scene.active_ent_z0 = (ent_va >= 0x0045C190u && ent_va < 0x0045C7A8u) ? e[7] : 0;
    } else {
        g_enh_scene.active_ent_x0 = 0;
        g_enh_scene.active_ent_y0 = 0;
        g_enh_scene.active_ent_z0 = 0;
    }
}

void enh_scene_shutdown(void) {
    free(g_enh_scene.quads);
    memset(&g_enh_scene, 0, sizeof(g_enh_scene));
}
