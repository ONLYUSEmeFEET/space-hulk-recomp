/*
 * sh_raster_orig.c – Exact 1:1 Lift of HULKW95.EXE DrawCel (0x004338E0),
 *                    4-Mode Software Rasterizer, 3D Projection & Distance Lighting.
 */

#include "recomp/sh_raster_orig.h"

#include <math.h>
#include <string.h>

static int s_clip_x0 = 0;
static int s_clip_y0 = 0;
static int s_clip_x1 = SH_SCREEN_W;
static int s_clip_y1 = SH_SCREEN_H;

void sh_raster_set_clip(int x0, int y0, int x1, int y1) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > SH_SCREEN_W) x1 = SH_SCREEN_W;
    if (y1 > SH_SCREEN_H) y1 = SH_SCREEN_H;
    s_clip_x0 = x0;
    s_clip_y0 = y0;
    s_clip_x1 = x1;
    s_clip_y1 = y1;
}

void sh_raster_reset_clip(void) {
    s_clip_x0 = 0;
    s_clip_y0 = 0;
    s_clip_x1 = SH_SCREEN_W;
    s_clip_y1 = SH_SCREEN_H;
}

void sh_orig_cel_from_frame(ShOrigCel *out, const ShCcbFrame *frame) {
    memset(out, 0, sizeof(*out));
    if (!frame) return;
    out->pdat   = frame->pixels;
    out->width  = (int32_t)frame->width;
    out->height = (int32_t)frame->height;
    out->plut   = NULL;
    out->flags  = 0;
}

static inline uint8_t shade_and_blend_pixel(uint8_t dst_px, uint8_t src_px,
                                            const uint8_t *plut, const uint8_t *luc, uint32_t flags) {
    uint8_t c = plut ? plut[src_px] : src_px;
    if (flags & SH_CEL_FLAG_TRANSL) {
        const uint8_t *l = luc ? luc : ((g_sh.wallset.luc.data && g_sh.wallset.luc.size >= 65536u) ? g_sh.wallset.luc.data : NULL);
        if (l) return l[((size_t)dst_px << 8) | (size_t)c];
    }
    if ((flags & SH_CEL_FLAG_BLOOD) && g_sh.wallset.blc.data && g_sh.wallset.blc.size >= 65536u) {
        return g_sh.wallset.blc.data[((size_t)dst_px << 8) | (size_t)c];
    }
    return c;
}

/* 1:1 lift of Math_RotateYAndProjectPoints (0x00439484) */
void sh_orig_rotate_y_and_project(ShVec3Fixed *src_world,
                                  ShVec3Fixed *dst_screen,
                                  int32_t sin_a,
                                  int32_t cos_a,
                                  int count) {
    for (int i = 0; i < count; ++i) {
        int32_t wx = src_world[i].x;
        int32_t wy = src_world[i].y;
        int32_t wz = src_world[i].z;

        int32_t z_rot = (int32_t)(((int64_t)cos_a * (int64_t)wz + (int64_t)sin_a * (int64_t)wx) >> 16);
        int32_t x_rot = (int32_t)(((int64_t)cos_a * (int64_t)wx - (int64_t)sin_a * (int64_t)wz) >> 16);

        src_world[i].x = x_rot;
        src_world[i].z = z_rot;

        if (z_rot >= 0x10000) {
            /* Exact IDIV: (0x100 << 32) / z_rot = focal_256 / (z_rot / 65536) in 16.16 */
            int64_t inv_z = ((int64_t)0x100 << 32) / (int64_t)z_rot;
            dst_screen[i].x = (int32_t)(((int64_t)x_rot * inv_z) >> 16);
            dst_screen[i].y = (int32_t)(((int64_t)wy    * inv_z) >> 16);
            dst_screen[i].z = z_rot;
        } else {
            dst_screen[i].x = x_rot;
            dst_screen[i].y = wy;
            dst_screen[i].z = z_rot;
        }
    }
}

/* 1:1 lift of Renderer_ApplyDistanceLight (0x00430260) */
const uint8_t *sh_orig_apply_distance_light(int32_t z_fixed,
                                            int     fullbright,
                                            int     flicker_mask,
                                            int     flicker_amp) {
    if (!g_sh.wallset.brt.data || g_sh.wallset.brt.size < 8192u) {
        return NULL;
    }
    if (fullbright) {
        return &g_sh.wallset.brt.data[0]; /* Row 0 = brightest */
    }
    int32_t d = z_fixed >> 16;
    if (d > 0x44C) d = d * 2 - 0x44C;
    if (d > 0x640) d = d * 2 - 0x640;
    int32_t row = d >> 6;
    if (flicker_mask != 0 && flicker_amp > 0) {
        int32_t boost = (int32_t)(sh_rand_raw() & 0xFu);
        if (boost > flicker_amp) boost = flicker_amp;
        row -= boost;
    }
    if (row < 0)  row = 0;
    if (row > 31) row = 31;
    return &g_sh.wallset.brt.data[(size_t)row * 256u];
}

/* Mode 2 (0x004460AC): Unscaled 1:1 cel blitter */
static void draw_cel_mode2(uint8_t *dst_fb, const ShOrigCel *cel, uint32_t flags) {
    int dx0 = cel->x0 >> 16;
    int dy0 = cel->y0 >> 16;
    int w = cel->width;
    int h = cel->height;
    int hflip = (flags & SH_CEL_FLAG_HFLIP) != 0;
    int opaque = (flags & SH_CEL_FLAG_OPAQUE) != 0;

    int y_start = (dy0 < s_clip_y0) ? (s_clip_y0 - dy0) : 0;
    int y_end   = (dy0 + h > s_clip_y1) ? (s_clip_y1 - dy0) : h;
    int x_start = (dx0 < s_clip_x0) ? (s_clip_x0 - dx0) : 0;
    int x_end   = (dx0 + w > s_clip_x1) ? (s_clip_x1 - dx0) : w;

    for (int sy = y_start; sy < y_end; ++sy) {
        uint8_t *drow = &dst_fb[(dy0 + sy) * SH_SCREEN_W];
        const uint8_t *srow = &cel->pdat[sy * w];
        for (int sx = x_start; sx < x_end; ++sx) {
            int tx = hflip ? (w - 1 - sx) : sx;
            uint8_t px = srow[tx];
            if (px == 0 && !opaque) continue;
            drow[dx0 + sx] = shade_and_blend_pixel(drow[dx0 + sx], px, cel->plut, cel->luc, flags);
        }
    }
}

/* Mode 1 (0x0044672F): Scaled bit-packed/8-bit cel blitter with H-flip & PLUT */
static void draw_cel_mode1(uint8_t *dst_fb, const ShOrigCel *cel, uint32_t flags) {
    int x_left  = cel->x0 >> 16;
    int x_right = cel->x1 >> 16;
    int y_top   = cel->y0 >> 16;
    int y_bot   = cel->y3 >> 16;
    int hflip   = (flags & SH_CEL_FLAG_HFLIP) != 0;
    int opaque  = (flags & SH_CEL_FLAG_OPAQUE) != 0;

    if (x_right < x_left) {
        int tmp = x_left; x_left = x_right; x_right = tmp;
        hflip = !hflip;
    }
    int dw = x_right - x_left;
    int dh = y_bot - y_top;
    if (dw <= 0 || dh <= 0 || cel->width <= 0 || cel->height <= 0) return;

    int cx0 = (x_left < s_clip_x0) ? s_clip_x0 : x_left;
    int cx1 = (x_right > s_clip_x1) ? s_clip_x1 : x_right;
    int cy0 = (y_top < s_clip_y0) ? s_clip_y0 : y_top;
    int cy1 = (y_bot > s_clip_y1) ? s_clip_y1 : y_bot;
    if (cx0 >= cx1 || cy0 >= cy1) return;

    int64_t du = ((int64_t)cel->width  << 16) / dw;
    int64_t dv = ((int64_t)cel->height << 16) / dh;

    for (int py = cy0; py < cy1; ++py) {
        int ty = (int)(((int64_t)(py - y_top) * dv) >> 16);
        if (ty < 0) ty = 0;
        if (ty >= cel->height) ty = cel->height - 1;
        const uint8_t *srow = &cel->pdat[ty * cel->width];
        uint8_t *drow = &dst_fb[py * SH_SCREEN_W];
        int64_t u_acc = (int64_t)(cx0 - x_left) * du;
        for (int px = cx0; px < cx1; ++px) {
            int tx = (int)(u_acc >> 16);
            u_acc += du;
            if (tx < 0) tx = 0;
            if (tx >= cel->width) tx = cel->width - 1;
            if (hflip) tx = cel->width - 1 - tx;
            uint8_t spx = srow[tx];
            if (spx == 0 && !opaque) continue;
            drow[px] = shade_and_blend_pixel(drow[px], spx, cel->plut, cel->luc, flags);
        }
    }
}

/* Mode 0 (0x00438592): Arbitrary/rotated affine quad rasterizer (splits into 2 triangles) */
static void draw_affine_tri(uint8_t *dst_fb, const ShOrigCel *cel, uint32_t flags,
                            float x0, float y0, float u0, float v0,
                            float x1, float y1, float u1, float v1,
                            float x2, float y2, float u2, float v2) {
    float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (fabsf(area) < 0.25f) return;
    float inv_area = 1.0f / area;

    int min_x = (int)floorf(fminf(x0, fminf(x1, x2)));
    int max_x = (int)ceilf (fmaxf(x0, fmaxf(x1, x2)));
    int min_y = (int)floorf(fminf(y0, fminf(y1, y2)));
    int max_y = (int)ceilf (fmaxf(y0, fmaxf(y1, y2)));
    if (min_x < s_clip_x0) min_x = s_clip_x0;
    if (min_y < s_clip_y0) min_y = s_clip_y0;
    if (max_x > s_clip_x1 - 1) max_x = s_clip_x1 - 1;
    if (max_y > s_clip_y1 - 1) max_y = s_clip_y1 - 1;

    int w = cel->width, h = cel->height;
    int hflip  = (flags & SH_CEL_FLAG_HFLIP) != 0;
    int opaque = (flags & SH_CEL_FLAG_OPAQUE) != 0;

    for (int py = min_y; py <= max_y; ++py) {
        float fy = (float)py + 0.5f;
        uint8_t *drow = &dst_fb[py * SH_SCREEN_W];
        for (int px = min_x; px <= max_x; ++px) {
            float fx = (float)px + 0.5f;
            float w0 = ((x1 - fx) * (y2 - fy) - (y1 - fy) * (x2 - fx)) * inv_area;
            float w1 = ((x2 - fx) * (y0 - fy) - (y2 - fy) * (x0 - fx)) * inv_area;
            float w2 = 1.0f - w0 - w1;
            if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;

            float fu = w0 * u0 + w1 * u1 + w2 * u2;
            float fv = w0 * v0 + w1 * v1 + w2 * v2;
            int tx = (int)(fu * (float)w);
            int ty = (int)(fv * (float)h);
            if (tx < 0) tx = 0; else if (tx >= w) tx = w - 1;
            if (ty < 0) ty = 0; else if (ty >= h) ty = h - 1;
            if (hflip) tx = w - 1 - tx;
            uint8_t spx = cel->pdat[ty * w + tx];
            if (spx == 0 && !opaque) continue;
            drow[px] = shade_and_blend_pixel(drow[px], spx, cel->plut, cel->luc, flags);
        }
    }
}

void sh_orig_draw_cel(uint8_t *dst_fb, const ShOrigCel *cel, int mode, uint32_t flags) {
    if (!dst_fb || !cel || !cel->pdat || cel->width <= 0 || cel->height <= 0) return;
    uint32_t eff_flags = cel->flags | flags;

    switch (mode) {
        case 2:
            draw_cel_mode2(dst_fb, cel, eff_flags);
            break;
        case 1:
            draw_cel_mode1(dst_fb, cel, eff_flags);
            break;
        case 0:
        case 3:
        default: {
            float x0 = (float)cel->x0 / 65536.0f, y0 = (float)cel->y0 / 65536.0f;
            float x1 = (float)cel->x1 / 65536.0f, y1 = (float)cel->y1 / 65536.0f;
            float x2 = (float)cel->x2 / 65536.0f, y2 = (float)cel->y2 / 65536.0f;
            float x3 = (float)cel->x3 / 65536.0f, y3 = (float)cel->y3 / 65536.0f;
            draw_affine_tri(dst_fb, cel, eff_flags, x0, y0, 0.0f, 0.0f, x1, y1, 1.0f, 0.0f, x2, y2, 1.0f, 1.0f);
            draw_affine_tri(dst_fb, cel, eff_flags, x0, y0, 0.0f, 0.0f, x2, y2, 1.0f, 1.0f, x3, y3, 0.0f, 1.0f);
            break;
        }
    }
}

/* ============================================================================
 * Perspective-Clipped 3D Textured Quad Rasterizer (Renderer_ClipAndDrawQuad 0x0042F2C0)
 * ============================================================================ */

typedef struct ClipVert3D {
    float x, y, z;
    float u, v;
} ClipVert3D;

typedef struct ScreenVert3D {
    float sx, sy;
    float inv_z;
    float u_z, v_z;
} ScreenVert3D;

static void raster_persp_tri(uint8_t *dst_fb, const ShCcbFrame *tex,
                             const uint8_t *shade_row, uint32_t flags,
                             const ScreenVert3D *a, const ScreenVert3D *b, const ScreenVert3D *c) {
    float area = (b->sx - a->sx) * (c->sy - a->sy) - (b->sy - a->sy) * (c->sx - a->sx);
    if (fabsf(area) < 0.25f) return;
    float inv_area = 1.0f / area;

    int min_x = (int)floorf(fminf(a->sx, fminf(b->sx, c->sx)));
    int max_x = (int)ceilf (fmaxf(a->sx, fmaxf(b->sx, c->sx)));
    int min_y = (int)floorf(fminf(a->sy, fminf(b->sy, c->sy)));
    int max_y = (int)ceilf (fmaxf(a->sy, fmaxf(b->sy, c->sy)));

    if (min_x < s_clip_x0) min_x = s_clip_x0;
    if (min_y < s_clip_y0) min_y = s_clip_y0;
    if (max_x > s_clip_x1 - 1) max_x = s_clip_x1 - 1;
    if (max_y > s_clip_y1 - 1) max_y = s_clip_y1 - 1;
    if (min_x > max_x || min_y > max_y) return;

    int w = (int)tex->width;
    int h = (int)tex->height;
    int hflip  = (flags & SH_CEL_FLAG_HFLIP) != 0;
    int opaque = (flags & SH_CEL_FLAG_OPAQUE) != 0;

    for (int py = min_y; py <= max_y; ++py) {
        float fy = (float)py + 0.5f;
        uint8_t *drow = &dst_fb[py * SH_SCREEN_W];
        for (int px = min_x; px <= max_x; ++px) {
            float fx = (float)px + 0.5f;
            float w0 = ((b->sx - fx) * (c->sy - fy) - (b->sy - fy) * (c->sx - fx)) * inv_area;
            float w1 = ((c->sx - fx) * (a->sy - fy) - (c->sy - fy) * (a->sx - fx)) * inv_area;
            float w2 = 1.0f - w0 - w1;
            if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;

            float iz = w0 * a->inv_z + w1 * b->inv_z + w2 * c->inv_z;
            if (iz <= 1e-8f) continue;
            float z  = 1.0f / iz;
            float fu = (w0 * a->u_z + w1 * b->u_z + w2 * c->u_z) * z;
            float fv = (w0 * a->v_z + w1 * b->v_z + w2 * c->v_z) * z;

            int tx = (int)(fu * (float)w);
            int ty = (int)(fv * (float)h);
            if (tx < 0) tx = 0; else if (tx >= w) tx = w - 1;
            if (ty < 0) ty = 0; else if (ty >= h) ty = h - 1;
            if (hflip) tx = w - 1 - tx;

            uint8_t spx = tex->pixels[ty * w + tx];
            if (spx == 0 && !opaque) continue;
            drow[px] = shade_and_blend_pixel(drow[px], spx, shade_row, NULL, flags);
        }
    }
}

void sh_orig_draw_quad_3d(uint8_t          *dst_fb,
                          const ShVec3Fixed cam_pts[4],
                          const int32_t     uv_u[4],
                          const int32_t     uv_v[4],
                          const ShCcbFrame *tex,
                          const uint8_t    *shade_row,
                          uint32_t          cel_flags) {
    if (!dst_fb || !tex || !tex->pixels || tex->width == 0 || tex->height == 0) return;

    const float near_z = 24.0f; /* 24/320 = 0.075 tile near plane */
    ClipVert3D in_v[4];
    for (int i = 0; i < 4; ++i) {
        in_v[i].x = (float)cam_pts[i].x / 65536.0f;
        in_v[i].y = (float)cam_pts[i].y / 65536.0f;
        in_v[i].z = (float)cam_pts[i].z / 65536.0f;
        in_v[i].u = (float)uv_u[i] / 65536.0f;
        in_v[i].v = (float)uv_v[i] / 65536.0f;
    }

    /* Sutherland-Hodgman clip against z >= near_z (Renderer_ClipEdgeXZ 0x004300C0) */
    ClipVert3D clipped[8];
    int n_out = 0;
    for (int i = 0; i < 4; ++i) {
        const ClipVert3D *curr = &in_v[i];
        const ClipVert3D *next = &in_v[(i + 1) & 3];
        int curr_in = (curr->z >= near_z);
        int next_in = (next->z >= near_z);
        if (curr_in) {
            clipped[n_out++] = *curr;
        }
        if (curr_in != next_in) {
            float t = (near_z - curr->z) / (next->z - curr->z);
            ClipVert3D iv;
            iv.x = curr->x + t * (next->x - curr->x);
            iv.y = curr->y + t * (next->y - curr->y);
            iv.z = near_z;
            iv.u = curr->u + t * (next->u - curr->u);
            iv.v = curr->v + t * (next->v - curr->v);
            clipped[n_out++] = iv;
        }
    }
    if (n_out < 3) return;

    /* Project using exact HULKW95.EXE focal length 256.0 & center (160, 120) */
    ScreenVert3D sv[8];
    for (int i = 0; i < n_out; ++i) {
        float iz = 1.0f / clipped[i].z;
        sv[i].sx    = 160.0f + clipped[i].x * 256.0f * iz;
        sv[i].sy    = 120.0f - clipped[i].y * 256.0f * iz;
        sv[i].inv_z = iz;
        sv[i].u_z   = clipped[i].u * iz;
        sv[i].v_z   = clipped[i].v * iz;
    }

    /* Fan triangulate clipped polygon */
    for (int i = 1; i + 1 < n_out; ++i) {
        raster_persp_tri(dst_fb, tex, shade_row, cel_flags, &sv[0], &sv[i], &sv[i + 1]);
    }
}
