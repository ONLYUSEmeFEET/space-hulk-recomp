/*
 * enh_scene.c - 3D scene quad capture queue and HUD alpha layer.
 */
#include "enh/enh_scene.h"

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
    g_enh_scene.in_3d_capture = 1;
    g_enh_scene.has_3d_frame = 0;
    g_enh_scene.in_sprite_parts = 0;
    g_enh_scene.dim_factor = 1.0f;
}

void enh_scene_end_3d(void) {
    g_enh_scene.in_3d_capture = 0;
    g_enh_scene.in_sprite_parts = 0;
    g_enh_scene.has_3d_frame = (g_enh_scene.count > 0) ? 1 : 0;
}

void enh_scene_clear_3d(void) {
    g_enh_scene.count = 0;
    g_enh_scene.has_3d_frame = 0;
    g_enh_scene.in_3d_capture = 0;
    g_enh_scene.hud_capture_active = 0;
    g_enh_scene.in_sprite_parts = 0;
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
    /* Base shade-0 PLUT lives at G_PTR(0x0049BCA4u) when cel[8] came from ApplyDistanceLight */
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
}

void enh_scene_push_quad_fp(const int32_t p0[3], const int32_t p1[3],
                            const int32_t p2[3], const int32_t p3[3],
                            const uint32_t *cel, int flip_x,
                            EnhQuadKind kind, int32_t dist_fp, float light_boost) {
    /* Reject quads completely behind camera near plane */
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

void enh_scene_shutdown(void) {
    free(g_enh_scene.quads);
    memset(&g_enh_scene, 0, sizeof(g_enh_scene));
}
