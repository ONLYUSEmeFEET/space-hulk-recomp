/*
 * raster_asm.c - Phase 2 Batch 8D: RasterAsm subsystem (19/19 functions).
 *
 * Hand-written x86 software rasterizers from HULKW95.EXE translated 1:1 to C11
 * integer arithmetic (zero floats). All addresses, quirks, and edge cases
 * verified against HULKW95.EXE disassembly via Ghidra MCP.
 */
#include "host/ab_verify.h"
#ifdef SH_ENHANCED
#include "enh/enh_scene.h"
#endif

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

/* =========================================================================
 * Fixed-point 16.16 helpers (0x00447020 .. 0x004470AA)
 * ========================================================================= */

/* @va 0x00447020 @name Raster_FixDivU16 @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Raster_FixDivU16(uint32_t a, uint32_t b) {
    if (b == 0) return a;
    if ((b & 0xFFFF0000u) != 0) {
        return (uint32_t)(((uint64_t)a << 16) / (uint64_t)b);
    }
    uint32_t q = a / b;
    uint32_t r = a % b;
    return (q << 16) + (uint32_t)(((uint64_t)r << 16) / (uint64_t)b);
}
AB_WRAP_R2(0x00447020u, Raster_FixDivU16, uint32_t, uint32_t, uint32_t)

/* @va 0x00447056 @name Raster_FixDivS16 @status VERIFIED_AB */
static int32_t __cdecl reimpl_Raster_FixDivS16(int32_t a, int32_t b) {
    if (b == 0) return a;
    uint32_t ub = (uint32_t)b;
    int small_div = (b >= 0) ? ((ub & 0xFFFF0000u) == 0) : (((ub ^ 0xFFFF0000u) & 0xFFFF0000u) == 0);
    if (!small_div) {
        return (int32_t)(((int64_t)a << 16) / (int64_t)b);
    }
    int32_t q = a / b;
    int32_t r = a % b;
    return (int32_t)((uint32_t)q << 16) + (int32_t)(((int64_t)r << 16) / (int64_t)b);
}
AB_WRAP_R2(0x00447056u, Raster_FixDivS16, int32_t, int32_t, int32_t)

/* @va 0x004470A3 @name Raster_FixMulS16 @status VERIFIED_AB */
static int32_t __cdecl reimpl_Raster_FixMulS16(int32_t a, int32_t b) {
    return (int32_t)(((int64_t)a * (int64_t)b) >> 16);
}
AB_WRAP_R2(0x004470A3u, Raster_FixMulS16, int32_t, int32_t, int32_t)

/* @va 0x004470AA @name Raster_FixMulU16 @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Raster_FixMulU16(uint32_t a, uint32_t b) {
    return (uint32_t)(((uint64_t)a * (uint64_t)b) >> 16);
}
AB_WRAP_R2(0x004470AAu, Raster_FixMulU16, uint32_t, uint32_t, uint32_t)

/* =========================================================================
 * Setup & screen descriptor (0x004396D8, 0x004338D0, 0x00438540)
 * ========================================================================= */

/* @va 0x004396D8 @name Raster_InitWallQuadEdgeLinks @status VERIFIED_AB */
static void __cdecl reimpl_Raster_InitWallQuadEdgeLinks(void) {
    G_U32(0x0047F07Cu) = 0x0047F164u;
    G_U32(0x0047F078u) = 0x0047F0CCu;
    G_U32(0x0047F0C8u) = 0x0047F188u;
    G_U32(0x0047F0C4u) = 0x0047F118u;
    G_U32(0x0047F114u) = 0x0047F164u;
    G_U32(0x0047F110u) = 0x0047F034u;
    G_U32(0x0047F160u) = 0x0047F188u;
    G_U32(0x0047F15Cu) = 0x0047F080u;
}
AB_WRAP_V0(0x004396D8u, Raster_InitWallQuadEdgeLinks)

/* @va 0x004338D0 @name Raster_InitClipTableThunk @status VERIFIED_AB */
static void __cdecl reimpl_Raster_InitClipTableThunk(void) {
    reimpl_Raster_InitWallQuadEdgeLinks();
}
AB_WRAP_V0(0x004338D0u, Raster_InitClipTableThunk)

/* @va 0x00438540 @name Raster_SetScreenDesc @status VERIFIED_AB */
static void __cdecl reimpl_Raster_SetScreenDesc(const void *desc) {
    memcpy((void *)0x0047C824u, desc, 0x24u);
    uint32_t *ptrs   = (uint32_t *)0x0047C848u;
    uint8_t  *rows   = (uint8_t  *)0x0047CC08u;
    uint32_t  fb_ptr = G_U32(0x0047C824u);
    uint32_t  height = G_U32(0x0047C828u);
    uint32_t  stride = G_U32(0x0047C83Cu);
    for (uint32_t y = 0; y < height; ++y) {
        ptrs[y] = (uint32_t)(uintptr_t)rows;
        *(uint32_t *)(rows + 0x20) = fb_ptr;
        fb_ptr += stride;
        rows += 0x24;
    }
}
AB_WRAP_V1(0x00438540u, Raster_SetScreenDesc, const void *)

/* =========================================================================
 * Affine quad rasterizer (0x004386FF, 0x0043899D, 0x00438592)
 * ========================================================================= */

/* @va 0x004386FF @name Raster_ScanConvertQuadEdge @status VERIFIED_AB */
static void __cdecl reimpl_Raster_ScanConvertQuadEdge(
    const int32_t *v0, const int32_t *v1, uint32_t tex_ptr,
    int32_t tex_delta, int32_t tex_stride, uint32_t tex_start)
{
    G_I32(0x0047C7B4u) = tex_delta;
    G_U32(0x0047C7D8u) = tex_ptr;
    G_I32(0x0047C7DCu) = tex_stride;
    G_U32(0x0047C7D0u) = tex_start;

    int32_t y0 = v0[1];
    int32_t y1 = v1[1];
    int32_t max_y = G_I32(0x0047C834u);
    int32_t y_clip, y_cur;
    if (y0 < 0) {
        if (y1 < 0) return;
        y_clip = -y0;
        y_cur  = 0;
    } else if (y0 < max_y) {
        y_clip = 0;
        y_cur  = y0;
    } else {
        if (y1 >= max_y) return;
        y_clip = y0 - (max_y - 1);
        y_cur  = max_y - 1;
    }
    G_I32(0x0047C7BCu) = y_clip;
    G_I32(0x0047C7B8u) = y_cur;

    int32_t dy = y1 - y0;
    int32_t row_step;
    uint32_t count;
    if (dy < 0) {
        if (G_I32(0x0047C794u) < y_cur) G_I32(0x0047C794u) = y_cur;
        dy = -dy;
        row_step = -0x24;
        if (y1 < 0) count = (uint32_t)y_cur >> 16;
        else        count = ((uint32_t)y_cur >> 16) - ((uint32_t)y1 >> 16);
    } else {
        if (y_cur < G_I32(0x0047C790u)) G_I32(0x0047C790u) = y_cur;
        row_step = 0x24;
        int32_t y1c = (y1 >= max_y) ? (max_y - 1) : y1;
        count = ((uint32_t)y1c >> 16) - ((uint32_t)y_cur >> 16);
    }
    G_I32(0x0047C7B0u) = dy;
    G_I32(0x0047C7C4u) = row_step;
    count += 1u;
    G_U32(0x0047C7C0u) = count;

    int32_t x_cur = v0[0];
    int32_t dx    = v1[0] - x_cur;
    G_I32(0x0047C7C8u) = x_cur;
    G_I32(0x0047C7A4u) = dx;
    int32_t x_step   = reimpl_Raster_FixDivS16(dx, dy + 0x10000);
    int32_t tex_step = reimpl_Raster_FixDivS16(tex_delta, dy + 0x10000);
    G_I32(0x0047C7CCu) = x_step;
    G_I32(0x0047C7D4u) = tex_step;

    uint32_t t_pos = tex_start;
    uint32_t t_ptr = tex_ptr;
    if (y_clip != 0) {
        x_cur += reimpl_Raster_FixMulS16(y_clip, x_step);
        int32_t dt = reimpl_Raster_FixMulS16(y_clip, tex_step);
        t_pos += (uint32_t)dt;
        uint32_t adt = (uint32_t)(dt < 0 ? -dt : dt) >> 16;
        if (tex_stride == 1)        t_ptr += adt;
        else if (tex_stride == -1)  t_ptr -= adt;
        else                        t_ptr += adt * (uint32_t)tex_stride;
        G_I32(0x0047C7C8u) = x_cur;
        G_U32(0x0047C7D0u) = t_pos;
        G_U32(0x0047C7D8u) = t_ptr;
    }

    int32_t fixed_uv = G_I32(0x0047C7E0u);
    if ((row_step ^ G_I32(0x0047C798u)) < 0) {
        G_I32(0x0047C798u) = row_step;
        G_U32(0x0047C79Cu) = (G_U32(0x0047C79Cu) == 0) ? 0x10u : 0u;
    }

    uint32_t row_base = ((const uint32_t *)0x0047C848u)[(uint32_t)y_cur >> 16];
    uint32_t *out = (uint32_t *)(uintptr_t)(row_base + G_U32(0x0047C79Cu));
    int is_u = (G_U32(0x0047C7A0u) & 1u) != 0;

    if (is_u) {
        out[0] = t_ptr; out[1] = t_pos; out[2] = (uint32_t)fixed_uv; out[3] = (uint32_t)x_cur;
        while (--count != 0) {
            x_cur += x_step;
            uint32_t next_t = t_pos + (uint32_t)tex_step;
            if (tex_stride >= 0) {
                t_ptr += (uint32_t)((int32_t)(next_t - (t_pos & 0xFFFF0000u)) >> 16);
            } else {
                int32_t diff = (int32_t)((t_pos | 0xFFFFu) - next_t);
                if (diff != 0) t_ptr -= (uint32_t)(diff >> 16);
            }
            out = (uint32_t *)((uint8_t *)out + row_step);
            out[0] = t_ptr; out[1] = next_t; out[2] = (uint32_t)fixed_uv; out[3] = (uint32_t)x_cur;
            t_pos = next_t;
        }
    } else {
        out[0] = t_ptr; out[1] = (uint32_t)fixed_uv; out[2] = t_pos; out[3] = (uint32_t)x_cur;
        while (--count != 0) {
            x_cur += x_step;
            uint32_t next_t = t_pos + (uint32_t)tex_step;
            int32_t steps = 0;
            if (tex_stride >= 0) {
                steps = (int32_t)(next_t - (t_pos & 0xFFFF0000u)) >> 16;
            } else {
                int32_t diff = (int32_t)((t_pos | 0xFFFFu) - next_t);
                if (diff != 0) steps = diff >> 16;
            }
            if (steps != 0) t_ptr += (uint32_t)(steps * tex_stride);
            out = (uint32_t *)((uint8_t *)out + row_step);
            out[0] = t_ptr; out[1] = (uint32_t)fixed_uv; out[2] = next_t; out[3] = (uint32_t)x_cur;
            t_pos = next_t;
        }
    }
}
AB_WRAP_V6(0x004386FFu, Raster_ScanConvertQuadEdge, const int32_t *, const int32_t *, uint32_t, int32_t, int32_t, uint32_t)

/* @va 0x0043899D @name Raster_DrawAffineSpan @status VERIFIED_AB */
static void __cdecl reimpl_Raster_DrawAffineSpan(const uint32_t *row) {
    G_SET_PTR(0x0047EDC8u, (void *)row);
    uint32_t fb_row = row[8];
    const uint32_t *left, *right;
    int32_t x0, x1;
    if ((int32_t)row[7] < (int32_t)row[3]) {
        left = row + 4; right = row;
        x0 = (int32_t)row[7]; x1 = (int32_t)row[3];
    } else {
        left = row; right = row + 4;
        x0 = (int32_t)row[3]; x1 = (int32_t)row[7];
    }

    int32_t max_x = G_I32(0x0047C838u);
    if (x0 >= max_x || x1 < 0) return;

    int32_t clip_x = 0;
    int32_t sx = x0;
    if (x0 < 0) { clip_x = -x0; sx = 0; }
    int32_t span_dx = x1 - x0;
    if (x1 >= max_x) x1 = max_x - 1;

    uint32_t count = (((uint32_t)x1 >> 16) - ((uint32_t)sx >> 16)) + 1u;
    G_I32(0x0047C7ACu) = clip_x;
    G_I32(0x0047C7A8u) = sx;
    G_I32(0x0047C7A4u) = span_dx;
    G_U32(0x0047C7F8u) = count;

    int32_t du = reimpl_Raster_FixDivS16((int32_t)(right[1] - left[1]), span_dx + 0x10000);
    int32_t dv = reimpl_Raster_FixDivS16((int32_t)(right[2] - left[2]), span_dx + 0x10000);
    G_I32(0x0047C7FCu) = du;
    G_U32(0x0047C800u) = (uint32_t)du << 16;
    G_I32(0x0047C808u) = dv;
    uint16_t dv_frac = (uint16_t)(dv & 0xFFFF);
    uint16_t du_frac = (uint16_t)(du & 0xFFFF);
    G_U32(0x0047C80Cu) = dv_frac;

    int32_t du_int = du >> 16;
    int32_t pitch  = G_I32(0x0047C7F4u);
    int32_t dv_row = (dv >> 16) * pitch;
    int32_t step[4];
    step[0] = dv_row + du_int;
    step[1] = dv_row + du_int + 1;
    step[2] = dv_row + pitch + du_int;
    step[3] = dv_row + pitch + du_int + 1;

    uint16_t u_frac = (uint16_t)(left[1] & 0xFFFFu);
    uint16_t v_frac = (uint16_t)(left[2] & 0xFFFFu);
    const uint8_t *tex = (const uint8_t *)(uintptr_t)left[0];
    if (clip_x != 0) {
        int32_t cdv = reimpl_Raster_FixMulS16(dv, clip_x);
        v_frac = (uint16_t)(v_frac + (uint16_t)cdv);
        int32_t vi = (int32_t)((uint32_t)cdv + (left[2] & 0xFFFFu)) >> 16;
        if (vi < 0) vi++;
        tex += vi * pitch;

        int32_t cdu = reimpl_Raster_FixMulS16(du, clip_x);
        u_frac = (uint16_t)(u_frac + (uint16_t)cdu);
        int32_t ui = (int32_t)((uint32_t)cdu + (left[1] & 0xFFFFu)) >> 16;
        if (ui < 0) ui++;
        tex += ui;
    }

    uint8_t *dst = (uint8_t *)(uintptr_t)(fb_row + ((uint32_t)sx >> 16));
    const uint8_t *plut = (const uint8_t *)(uintptr_t)G_U32(0x0047C7F0u);
    uint32_t mode = G_U32(0x0047C7E4u) & 0x38u;
    uint8_t  thresh = (uint8_t)G_U32(0x0047C7E8u);
    const uint8_t *blend = (const uint8_t *)(uintptr_t)G_U32(0x0047C7ECu);
#ifdef SH_ENHANCED
    int hud_cap = g_enh_scene.hud_capture_active &&
                  (G_U32(0x0047C82Cu) == 320u) && (G_U32(0x0047C828u) == 240u) &&
                  (G_U32(0x0049EB04u) != 0u) && (G_U32(0x0047C824u) == G_U32(0x0049EB04u));
    uint32_t fb_base = G_U32(0x0047C824u);
#endif

    if (mode == 8u) {
        for (uint32_t i = 0; i < count; ++i) {
            uint8_t px = *tex;
            if (px != 0) {
                dst[i] = plut[px];
#ifdef SH_ENHANCED
                if (hud_cap) {
                    uintptr_t off = (uintptr_t)(dst + i) - (uintptr_t)fb_base;
                    if (off < 320u * 240u) g_enh_scene.hud_alpha[off] = 255u;
                }
#endif
            }
            uint32_t vs = (uint32_t)v_frac + dv_frac; v_frac = (uint16_t)vs;
            uint32_t us = (uint32_t)u_frac + du_frac; u_frac = (uint16_t)us;
            tex += step[((vs >> 15) & 2u) | (us >> 16)];
        }
    } else if (mode == 0x18u) {
        for (uint32_t i = 0; i < count; ++i) {
            uint8_t px = *tex;
            if (px > thresh) {
                dst[i] = plut[px];
#ifdef SH_ENHANCED
                if (hud_cap) {
                    uintptr_t off = (uintptr_t)(dst + i) - (uintptr_t)fb_base;
                    if (off < 320u * 240u) g_enh_scene.hud_alpha[off] = 255u;
                }
#endif
            } else if (px != 0) {
#ifdef SH_ENHANCED
                if (hud_cap) {
                    uintptr_t off = (uintptr_t)(dst + i) - (uintptr_t)fb_base;
                    if (off < 320u * 240u) {
                        if (g_enh_scene.hud_alpha[off] == 0u) {
                            dst[i] = plut[px];
                            g_enh_scene.hud_alpha[off] = 150u;
                        } else {
                            dst[i] = blend[((uint32_t)px << 8) | dst[i]];
                            if (g_enh_scene.hud_alpha[off] < 220u) g_enh_scene.hud_alpha[off] = 220u;
                        }
                        goto enh_aff18_next;
                    }
                }
#endif
                dst[i] = blend[((uint32_t)px << 8) | dst[i]];
            }
#ifdef SH_ENHANCED
        enh_aff18_next:;
#endif
            uint32_t vs = (uint32_t)v_frac + dv_frac; v_frac = (uint16_t)vs;
            uint32_t us = (uint32_t)u_frac + du_frac; u_frac = (uint16_t)us;
            tex += step[((vs >> 15) & 2u) | (us >> 16)];
        }
    } else if (mode == 0x20u) {
        for (uint32_t i = 0; i < count; ++i) {
            uint8_t px = *tex;
            if (px != 0) {
                uint8_t p = plut[px];
                if (p > thresh) {
                    dst[i] = p;
#ifdef SH_ENHANCED
                    if (hud_cap) {
                        uintptr_t off = (uintptr_t)(dst + i) - (uintptr_t)fb_base;
                        if (off < 320u * 240u) g_enh_scene.hud_alpha[off] = 255u;
                    }
#endif
                } else {
#ifdef SH_ENHANCED
                    if (hud_cap) {
                        uintptr_t off = (uintptr_t)(dst + i) - (uintptr_t)fb_base;
                        if (off < 320u * 240u) {
                            if (g_enh_scene.hud_alpha[off] == 0u) {
                                dst[i] = p;
                                g_enh_scene.hud_alpha[off] = 160u;
                            } else {
                                dst[i] = blend[((uint32_t)p << 8) | dst[i]];
                                if (g_enh_scene.hud_alpha[off] < 220u) g_enh_scene.hud_alpha[off] = 220u;
                            }
                            goto enh_aff20_next;
                        }
                    }
#endif
                    dst[i] = blend[((uint32_t)p << 8) | dst[i]];
                }
            }
#ifdef SH_ENHANCED
        enh_aff20_next:;
#endif
            uint32_t vs = (uint32_t)v_frac + dv_frac; v_frac = (uint16_t)vs;
            uint32_t us = (uint32_t)u_frac + du_frac; u_frac = (uint16_t)us;
            tex += step[((vs >> 15) & 2u) | (us >> 16)];
        }
    } else {
        for (uint32_t i = 0; i < count; ++i) {
            dst[i] = plut[*tex];
#ifdef SH_ENHANCED
            if (hud_cap) {
                uintptr_t off = (uintptr_t)(dst + i) - (uintptr_t)fb_base;
                if (off < 320u * 240u) g_enh_scene.hud_alpha[off] = 255u;
            }
#endif
            uint32_t vs = (uint32_t)v_frac + dv_frac; v_frac = (uint16_t)vs;
            uint32_t us = (uint32_t)u_frac + du_frac; u_frac = (uint16_t)us;
            tex += step[((vs >> 15) & 2u) | (us >> 16)];
        }
    }
}
AB_WRAP_V1(0x0043899Du, Raster_DrawAffineSpan, const uint32_t *)

/* @va 0x00438592 @name Raster_DrawAffineQuadCel @status VERIFIED_AB */
static void __cdecl reimpl_Raster_DrawAffineQuadCel(const uint32_t *cel) {
    G_SET_PTR(0x0047C788u, (void *)(cel + 8));
    G_SET_PTR(0x0047C78Cu, (void *)cel);
    int32_t pitch = (int32_t)cel[0x10];
    G_I32(0x0047C7F4u) = pitch;
    G_U32(0x0047C7E4u) = cel[0x0D];
    G_U32(0x0047C7E8u) = cel[0x13];
    G_U32(0x0047C7ECu) = cel[0x14];
    G_U32(0x0047C7F0u) = cel[8];
    G_I32(0x0047C794u) = -1;
    G_I32(0x0047C790u) = 0x7FFFFFFF;
    G_U32(0x0047C79Cu) = 0;

    const int32_t *v = (const int32_t *)cel;
    G_I32(0x0047C7E0u) = 0;
    G_U32(0x0047C7A0u) = 1u;
    reimpl_Raster_ScanConvertQuadEdge(v + 0, v + 2, cel[9],  (int32_t)cel[0x0F], 1, 0);

    G_I32(0x0047C7E0u) = (int32_t)cel[0x0F];
    G_U32(0x0047C7A0u) = 0u;
    reimpl_Raster_ScanConvertQuadEdge(v + 2, v + 4, cel[10], (int32_t)cel[0x12], pitch, 0);

    G_I32(0x0047C7E0u) = (int32_t)cel[0x12];
    G_U32(0x0047C7A0u) = 1u;
    reimpl_Raster_ScanConvertQuadEdge(v + 4, v + 6, cel[11], -(int32_t)cel[0x0F], -1, cel[0x0F]);

    G_I32(0x0047C7E0u) = 0;
    G_U32(0x0047C7A0u) = 0u;
    reimpl_Raster_ScanConvertQuadEdge(v + 6, v + 0, cel[12], -(int32_t)cel[0x12], -pitch, cel[0x12]);

    int32_t y_min = G_I32(0x0047C790u);
    int32_t y_max = G_I32(0x0047C794u);
    if (y_max - y_min >= 0) {
        uint32_t rows = ((uint32_t)(y_max - y_min) >> 16) + 1u;
        const uint8_t *row_p = (const uint8_t *)(uintptr_t)((const uint32_t *)0x0047C848u)[(uint32_t)y_min >> 16];
        for (uint32_t r = 0; r < rows; ++r, row_p += 0x24) {
            reimpl_Raster_DrawAffineSpan((const uint32_t *)row_p);
        }
    }
}
AB_WRAP_V1(0x00438592u, Raster_DrawAffineQuadCel, const uint32_t *)

/* =========================================================================
 * Wall/Floor quad rasterizer helpers (0x00445D23 .. 0x0044605D)
 * ========================================================================= */

/* @va 0x0044605D @name Raster_ComputeSubdivShift @status VERIFIED_AB */
static void __cdecl reimpl_Raster_ComputeSubdivShift(
    uint32_t tex_dim, const int32_t *va, const int32_t *vb, const int32_t *vc, const int32_t *vd, uint32_t *grid)
{
    int32_t d0 = va[0] - vb[0]; if (d0 < 0) d0 = -d0;
    int32_t d1 = vb[1] - va[1]; if (d1 < 0) d1 = -d1;
    int32_t mx = (d1 < d0) ? d0 : d1;
    int32_t d2 = vc[0] - vd[0]; if (d2 < 0) d2 = -d2;
    if (mx < d2) mx = d2;
    int32_t d3 = vc[1] - vd[1]; if (d3 < 0) d3 = -d3;
    if (mx < d3) mx = d3;

    int32_t shift = 0;
    uint32_t t = tex_dim;
    while (1) {
        uint32_t lsb = t & 1u;
        t >>= 1;
        if (lsb != 0 || ((uint32_t)mx >> 17) > t) break;
        shift++;
    }
    grid[8] = (uint32_t)shift;
}
AB_WRAP_V6(0x0044605Du, Raster_ComputeSubdivShift, uint32_t, const int32_t *, const int32_t *, const int32_t *, const int32_t *, uint32_t *)

/* @va 0x00445D23 @name Raster_InitWallQuadEdge @status VERIFIED_AB */
static void __cdecl reimpl_Raster_InitWallQuadEdge(
    int32_t *edge, const int32_t *v0, const int32_t *v1, int32_t steps)
{
    edge[10] = steps;
    int32_t x0 = v0[0], x1 = v1[0];
    int32_t dy = v0[1] - v1[1];
    int32_t dx;
    if (v0[1] < v1[1] || (dy == 0 && x0 <= x1)) {
        edge[11] = 4;
        edge[3]  = x0; edge[12] = x0;
        dx       = x1 - x0;
        edge[4]  = v0[1]; edge[6] = v0[1]; edge[13] = v0[1];
        edge[7]  = v1[1];
        edge[8]  = G_I32(0x0047F00Cu);
        edge[9]  = G_I32(0x0047F008u);
        dy = -dy;
    } else {
        edge[11] = 0;
        edge[3]  = x1; edge[12] = x1;
        dx       = x0 - x1;
        edge[4]  = v1[1]; edge[6] = v1[1]; edge[13] = v1[1];
        edge[7]  = v0[1];
        edge[8]  = G_I32(0x0047F010u);
        edge[9]  = -G_I32(0x0047F008u);
    }

    if (dy != 0) {
        edge[0] = reimpl_Raster_FixDivS16(dx, dy);
        int32_t y_step = dy / edge[10] + 1;
        edge[2] = y_step;
        int32_t y_start = edge[4];
        edge[1] = y_step + y_start;
        if (y_start < 0) edge[5] = 0x8000 - y_start;
        else             edge[5] = (int32_t)(((uint32_t)(y_start + 0x8000) & 0xFFFF0000u) + 0x8000u) - y_start;
    } else {
        edge[0] = 0x7FFFFFFF;
        edge[2] = 1;
        int32_t y_start = edge[4];
        edge[1] = (y_start - edge[10]) + 1;
        if (((uint32_t)y_start & 0x08000000u) != 0) edge[5] = 0x8000 - y_start;
        else                                         edge[5] = 0;
    }
}
AB_WRAP_V4(0x00445D23u, Raster_InitWallQuadEdge, int32_t *, const int32_t *, const int32_t *, int32_t)

/* @va 0x00445E27 @name Raster_ComputeWallEdgeGridDeltas @status VERIFIED_AB */
static void __cdecl reimpl_Raster_ComputeWallEdgeGridDeltas(int32_t *edge, const int32_t *va, const int32_t *vb) {
    uint32_t flags = (uint32_t)edge[11];
    if ((flags & 2u) == 0) {
        const int32_t *opp = (const int32_t *)(uintptr_t)edge[17];
        flags = (uint32_t)opp[11] ^ 4u;
    }
    const int32_t *p1 = va, *p2 = vb;
    if ((flags & 4u) == 0) { p1 = vb; p2 = va; }
    int32_t denom = edge[10];
    edge[14] = (p1[0] - p2[0]) / denom;
    edge[15] = (p1[1] - p2[1]) / denom;
    edge[13] = edge[15] + p2[1];
    edge[12] = edge[14] + p2[0];
}
AB_WRAP_V3(0x00445E27u, Raster_ComputeWallEdgeGridDeltas, int32_t *, const int32_t *, const int32_t *)

/* @va 0x00445F70 @name Raster_EnqueueTexGridLine @status VERIFIED_AB */
static int32_t __cdecl reimpl_Raster_EnqueueTexGridLine(int32_t *edge) {
    uint32_t *grid = (uint32_t *)(uintptr_t)edge[18];
    int32_t  *g0   = (int32_t *)(uintptr_t)grid[0];
    int32_t  *g1   = (int32_t *)(uintptr_t)grid[1];
    int32_t   dy   = g1[1] - g0[1];
    if (dy < 0) return 0;

    G_I32(0x0047F030u) = dy;
    grid[3]++;
    grid[4]++;

    int32_t *slot;
    if ((edge[11] & 1) == 0) {
        slot = (int32_t *)(uintptr_t)(grid[6] - 0x10u);
        grid[6] = (uint32_t)(uintptr_t)slot;
        slot[0] = g0[0];
        slot[2] = -edge[9];
    } else {
        slot = (int32_t *)(uintptr_t)grid[7];
        grid[7] = (uint32_t)(uintptr_t)(slot + 4);
        slot[4] = 0x1410000;
        slot[5] = 0;
        slot[0] = g0[0];
        slot[2] = edge[9];
    }

    if (dy == 0) {
        slot[1] = 0x7FFFFFFF;
    } else {
        slot[1] = reimpl_Raster_FixDivS16(g1[0] - g0[0], dy);
        uint32_t dy_lines = (uint32_t)(edge[4] - g0[1]) >> 16;
        if (dy_lines != 0) slot[0] += (int32_t)(dy_lines * (uint32_t)slot[1]);
    }
    g0[0] += g0[2]; g0[1] += g0[3];
    g1[0] += g1[2]; g1[1] += g1[3];
    return 1;
}
AB_WRAP_R1(0x00445F70u, Raster_EnqueueTexGridLine, int32_t, int32_t *)

/* @va 0x00446023 @name Raster_DequeueTexGridLine @status VERIFIED_AB */
static int32_t __cdecl reimpl_Raster_DequeueTexGridLine(int32_t *edge) {
    uint32_t *grid = (uint32_t *)(uintptr_t)edge[18];
    if ((int32_t)grid[5] >= (int32_t)grid[4]) return 0;
    grid[3]--;
    grid[5]++;
    if ((edge[11] & 1) == 0) {
        grid[6] += 0x10u;
    } else {
        int32_t *slot = (int32_t *)(uintptr_t)(grid[7] - 0x10u);
        grid[7] = (uint32_t)(uintptr_t)slot;
        slot[0] = 0x1410000;
        slot[1] = 0;
    }
    return 1;
}
AB_WRAP_R1(0x00446023u, Raster_DequeueTexGridLine, int32_t, int32_t *)

/* @va 0x00445E6E @name Raster_AdvanceWallQuadEdge @status VERIFIED_AB */
static int32_t __cdecl reimpl_Raster_AdvanceWallQuadEdge(int32_t **out_edge, int32_t *edge, int32_t step) {
    if (step != 0) {
        if (step == 0x10000) edge[3] += edge[0];
        else                 edge[3] += reimpl_Raster_FixMulS16(step, edge[0]);
        edge[4] += step;
    }
    int32_t y_lim = edge[4];
    if (edge[7] < y_lim) y_lim = edge[7];
    int32_t max_x = G_I32(0x0047C838u);
    if (y_lim >= max_x) y_lim = max_x - 1;
    G_I32(0x0047F02Cu) = y_lim;

    while (edge[1] < y_lim) {
        if ((edge[11] & 2) != 0) {
            if (!reimpl_Raster_EnqueueTexGridLine(edge)) {
                *out_edge = edge;
                return 0;
            }
        } else {
            if (!reimpl_Raster_DequeueTexGridLine(edge)) {
                edge[11] |= 2;
                int32_t *opp = (int32_t *)(uintptr_t)edge[17];
                opp[11] &= ~2;
                uint32_t *grid = (uint32_t *)(uintptr_t)edge[18];
                uint32_t tmp = grid[0]; grid[0] = grid[1]; grid[1] = tmp;
                reimpl_Raster_EnqueueTexGridLine(edge);
            }
        }
        edge[1] += edge[2];
        edge[8] += edge[9];
    }

    if (edge[7] < edge[4]) {
        int32_t old_flags = edge[11];
        int32_t *next = (int32_t *)(uintptr_t)edge[16];
        if (next == NULL) { *out_edge = NULL; return 1; }
        if (((old_flags ^ next[11]) & 2) == 0) {
            *out_edge = next;
            return reimpl_Raster_AdvanceWallQuadEdge(out_edge, next, next[5]);
        }
        next[4] += next[5];
        next[3] += reimpl_Raster_FixMulS16(next[5], next[0]);
        *out_edge = next;
        return 0;
    }
    if (edge[4] >= G_I32(0x0047C834u)) {
        *out_edge = NULL;
        return 1;
    }
    if (edge[0] == 0x7FFFFFFF) {
        int32_t *next = (int32_t *)(uintptr_t)edge[16];
        if (next == NULL) { *out_edge = NULL; return 1; }
        *out_edge = next;
        return reimpl_Raster_AdvanceWallQuadEdge(out_edge, next, next[5]);
    }
    *out_edge = edge;
    return 1;
}
AB_WRAP_R3(0x00445E6Eu, Raster_AdvanceWallQuadEdge, int32_t, int32_t **, int32_t *, int32_t)

/* Helper for the paired left/right edge advance in Raster_DrawWallAndFloorQuadCel */
static int advance_edge_pair(int32_t **p_left, int32_t **p_right, int32_t step_left, int32_t step_right) {
    if (((*p_left)[11] & 2) != 0) {
        if (reimpl_Raster_AdvanceWallQuadEdge(p_left, *p_left, step_left)) {
            reimpl_Raster_AdvanceWallQuadEdge(p_right, *p_right, step_right);
            return 1;
        }
        reimpl_Raster_AdvanceWallQuadEdge(p_right, *p_right, step_right);
        if (*p_right != NULL && (((*p_left)[11] & 2) != 0)) {
            (*p_left)[11]  &= ~2;
            (*p_right)[11] |=  2;
            uint32_t *grid = (uint32_t *)(uintptr_t)(*p_left)[18];
            uint32_t tmp = grid[0]; grid[0] = grid[1]; grid[1] = tmp;
        }
        reimpl_Raster_AdvanceWallQuadEdge(p_left, *p_left, 0);
        return 0;
    } else {
        if (reimpl_Raster_AdvanceWallQuadEdge(p_right, *p_right, step_right)) {
            reimpl_Raster_AdvanceWallQuadEdge(p_left, *p_left, step_left);
            return 1;
        }
        reimpl_Raster_AdvanceWallQuadEdge(p_left, *p_left, step_left);
        if (*p_left != NULL && (((*p_right)[11] & 2) != 0)) {
            (*p_right)[11] &= ~2;
            (*p_left)[11]  |=  2;
            uint32_t *grid = (uint32_t *)(uintptr_t)(*p_right)[18];
            uint32_t tmp = grid[0]; grid[0] = grid[1]; grid[1] = tmp;
        }
        reimpl_Raster_AdvanceWallQuadEdge(p_right, *p_right, 0);
        return 1;
    }
}

/* =========================================================================
 * @va 0x0043971B @name Raster_DrawWallAndFloorQuadCel @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Raster_DrawWallAndFloorQuadCel(const uint32_t *cel) {
    if ((int32_t)cel[0x0E] < 1 || (int32_t)cel[0x11] < 1) return;

    /* Vertical wall column fast-path: x0 == x3, x1 == x2, y3 > y0 */
    if (cel[0] == cel[6] && cel[2] == cel[4] && (int32_t)cel[7] > (int32_t)cel[1]) {
        uint32_t tex_ptr;
        int32_t  y_top, y_bot, dy_top, dy_bot, x_start, x_end;
        uint32_t flip_u;
        if ((int32_t)cel[2] < (int32_t)cel[0]) {
            tex_ptr = cel[10];
            y_top   = (int32_t)cel[3]; dy_top = (int32_t)cel[1] - y_top;
            y_bot   = (int32_t)cel[5]; dy_bot = (int32_t)cel[7] - y_bot;
            x_start = (int32_t)cel[2]; x_end  = (int32_t)cel[0];
            flip_u  = 0xFFu;
        } else {
            tex_ptr = cel[9];
            y_top   = (int32_t)cel[1]; dy_top = (int32_t)cel[3] - y_top;
            y_bot   = (int32_t)cel[7]; dy_bot = (int32_t)cel[5] - y_bot;
            x_start = (int32_t)cel[0]; x_end  = (int32_t)cel[2];
            flip_u  = 0u;
        }
        int32_t dx = (x_end + 1) - x_start;
        int32_t step_top = reimpl_Raster_FixDivS16(dy_top, dx);
        int32_t step_bot = reimpl_Raster_FixDivS16(dy_bot, dx);
        int32_t du       = reimpl_Raster_FixDivS16((int32_t)(cel[0x0E] << 16), dx);
        uint32_t u_frac  = 0;

        int32_t max_x = G_I32(0x0047C838u);
        if (x_start < 0) {
            if (x_end < 0) return;
            do {
                x_start += 0x10000;
                y_top   += step_top;
                y_bot   += step_bot;
                u_frac  += (uint32_t)du;
                uint32_t ui = u_frac >> 16;
                if (flip_u & 1u) tex_ptr -= ui; else tex_ptr += ui;
                u_frac &= 0xFFFFu;
            } while (x_start < 0);
        } else if (x_start >= max_x) {
            return;
        }
        if (x_end >= max_x) x_end = max_x - 1;

        const uint8_t *plut = (const uint8_t *)(uintptr_t)cel[8];
        int trans = (cel[0x0D] & 8u) != 0;
        int32_t max_y   = G_I32(0x0047C834u);
        int32_t scr_h   = G_I32(0x0047C828u);
        int32_t fb_str  = G_I32(0x0047C83Cu);
        uint32_t pitch  = cel[0x10];
        const uint32_t *row_tbl = (const uint32_t *)0x0047C848u;

        do {
            int32_t dv = reimpl_Raster_FixDivS16((int32_t)(cel[0x11] << 16), (y_bot - y_top) + 0x1FFFF);
            uint32_t dv_frac    = (uint32_t)dv << 16;
            uint32_t v_int_step = ((uint32_t)dv >> 16) * pitch;
            const uint8_t *src  = (const uint8_t *)(uintptr_t)tex_ptr;
            uint32_t v_frac     = 0;
            int32_t yc          = y_top;
            int32_t count       = 0;

            if (yc < 0) {
                if (y_bot >= 0) {
                    /* Exact match of 0x0043A18B..0x0043A1A2: ADC index into [eff8, effc] */
                    do {
                        uint32_t old = v_frac;
                        v_frac += dv_frac;
                        src += (v_frac < old) ? pitch : v_int_step;
                        yc += 0x10000;
                    } while (yc < 0);
                    count = (y_bot >= max_y) ? scr_h : ((int32_t)((uint32_t)y_bot >> 16) + 1);
                }
            } else if (yc < max_y) {
                if (y_bot >= max_y) count = scr_h - (int32_t)((uint32_t)yc >> 16);
                else                count = (int32_t)((uint32_t)y_bot >> 16) - (int32_t)((uint32_t)yc >> 16) + 1;
            }

            if (count > 0) {
                uint32_t row_fb = *(const uint32_t *)(uintptr_t)(row_tbl[(uint32_t)yc >> 16] + 0x20u);
                uint8_t *dst = (uint8_t *)(uintptr_t)(row_fb + ((uint32_t)x_start >> 16));
                if (!trans) {
                    if (v_int_step == 0) {
                        for (int32_t k = 0; k < count; ++k) {
                            *dst = plut[*src];
                            dst += fb_str;
                            uint32_t old = v_frac;
                            v_frac += dv_frac;
                            if (v_frac < old) src += pitch;
                        }
                    } else {
                        for (int32_t k = 0; k < count; ++k) {
                            *dst = plut[*src];
                            src += v_int_step;
                            dst += fb_str;
                            uint32_t old = v_frac;
                            v_frac += dv_frac;
                            if (v_frac < old) src += pitch;
                        }
                    }
                } else {
                    if (v_int_step == 0) {
                        for (int32_t k = 0; k < count; ++k) {
                            uint8_t px = *src;
                            if (px != 0) *dst = plut[px];
                            dst += fb_str;
                            uint32_t old = v_frac;
                            v_frac += dv_frac;
                            if (v_frac < old) src += pitch;
                        }
                    } else {
                        for (int32_t k = 0; k < count; ++k) {
                            uint8_t px = *src;
                            if (px != 0) *dst = plut[px];
                            src += v_int_step;
                            dst += fb_str;
                            uint32_t old = v_frac;
                            v_frac += dv_frac;
                            if (v_frac < old) src += pitch;
                        }
                    }
                }
            }

            x_start += 0x10000;
            y_top   += step_top;
            y_bot   += step_bot;
            u_frac  += (uint32_t)du;
            uint32_t ui = u_frac >> 16;
            u_frac &= 0xFFFFu;
            if (flip_u & 1u) tex_ptr -= ui; else tex_ptr += ui;
        } while (x_start <= x_end);
        return;
    }

    /* General floor/ceiling/tilted quad rasterizer */
    const int32_t *v = (const int32_t *)cel;
    reimpl_Raster_ComputeSubdivShift(cel[0x0E], v + 0, v + 2, v + 6, v + 4, (uint32_t *)0x0047F164u);
    reimpl_Raster_ComputeSubdivShift(cel[0x11], v + 0, v + 6, v + 2, v + 4, (uint32_t *)0x0047F188u);

    uint32_t sh_u = G_U32(0x0047F184u) & 0x1Fu;
    uint32_t sh_v = G_U32(0x0047F1A8u) & 0x1Fu;

    G_I32(0x0047F008u) = 1 << sh_u;
    G_U32(0x0047F00Cu) = cel[9];
    G_U32(0x0047F010u) = cel[10];
    reimpl_Raster_InitWallQuadEdge((int32_t *)0x0047F034u, v + 0, v + 2, (int32_t)(cel[0x0E] >> sh_u));

    G_I32(0x0047F008u) = (int32_t)(cel[0x10] << sh_v);
    G_U32(0x0047F00Cu) = cel[10];
    G_U32(0x0047F010u) = cel[11];
    reimpl_Raster_InitWallQuadEdge((int32_t *)0x0047F080u, v + 2, v + 4, (int32_t)(cel[0x11] >> sh_v));

    G_I32(0x0047F008u) = -(int32_t)(1u << sh_u);
    G_U32(0x0047F00Cu) = cel[11];
    G_U32(0x0047F010u) = cel[12];
    reimpl_Raster_InitWallQuadEdge((int32_t *)0x0047F0CCu, v + 4, v + 6, (int32_t)(cel[0x0E] >> sh_u));

    G_I32(0x0047F008u) = -(int32_t)(cel[0x10] << sh_v);
    G_U32(0x0047F00Cu) = cel[12];
    G_U32(0x0047F010u) = cel[9];
    reimpl_Raster_InitWallQuadEdge((int32_t *)0x0047F118u, v + 6, v + 0, (int32_t)(cel[0x11] >> sh_v));

    int32_t  min_y = v[1], min_x = v[0];
    int32_t *top_e = (int32_t *)0x0047F034u;
    if (v[3] < min_y || (v[3] == min_y && v[2] < min_x)) { top_e = (int32_t *)0x0047F080u; min_x = v[2]; min_y = v[3]; }
    if (v[5] < min_y || (v[5] == min_y && v[4] < min_x)) { top_e = (int32_t *)0x0047F0CCu; min_x = v[4]; min_y = v[5]; }
    if (v[7] < min_y || (v[7] == min_y && v[6] < min_x)) { top_e = (int32_t *)0x0047F118u; min_y = v[7]; }
    if (min_y >= G_I32(0x0047C834u)) return;

    int32_t  dir_bytes = 0x4C;
    int32_t *other = (int32_t *)((uint8_t *)top_e - 0x4C);
    if ((uintptr_t)other < 0x0047F034u) other = (int32_t *)0x0047F118u;
    int32_t *e_left  = top_e;
    int32_t *e_right = other;
    if (other[0] < top_e[0]) {
        dir_bytes = -0x4C;
        e_left  = other;
        e_right = top_e;
    }

    e_left[11] |= 2;
    {
        int32_t *cur = e_left;
        int32_t *nxt = (int32_t *)((uint8_t *)cur + dir_bytes);
        if ((uintptr_t)nxt < 0x0047F034u) nxt = (int32_t *)0x0047F118u;
        if ((uintptr_t)nxt > 0x0047F118u) nxt = (int32_t *)0x0047F034u;
        while (cur[7] == nxt[6]) {
            cur[16] = (int32_t)(uintptr_t)nxt;
            cur = nxt;
            nxt = (int32_t *)((uint8_t *)cur + dir_bytes);
            if ((uintptr_t)nxt < 0x0047F034u) nxt = (int32_t *)0x0047F118u;
            if ((uintptr_t)nxt > 0x0047F118u) nxt = (int32_t *)0x0047F034u;
            if (nxt[0] == 0x7FFFFFFF) break;
        }
        cur[16] = 0;
    }

    e_right[11] |= 2;
    {
        int32_t *cur = e_right;
        int32_t *nxt = (int32_t *)((uint8_t *)cur - dir_bytes);
        if ((uintptr_t)nxt < 0x0047F034u) nxt = (int32_t *)0x0047F118u;
        if ((uintptr_t)nxt > 0x0047F118u) nxt = (int32_t *)0x0047F034u;
        while (cur[7] == nxt[6]) {
            cur[16] = (int32_t)(uintptr_t)nxt;
            cur[11] |= 1;
            cur = nxt;
            nxt = (int32_t *)((uint8_t *)cur - dir_bytes);
            if ((uintptr_t)nxt < 0x0047F034u) nxt = (int32_t *)0x0047F118u;
            if ((uintptr_t)nxt > 0x0047F118u) nxt = (int32_t *)0x0047F034u;
            if (nxt[0] == 0x7FFFFFFF) break;
        }
        cur[16] = 0;
        cur[11] |= 1;
    }

    if ((G_U32(0x0047F060u) & 2u) != 0) { G_U32(0x0047F164u) = 0x0047F064u; G_U32(0x0047F168u) = 0x0047F0FCu; }
    else                                 { G_U32(0x0047F164u) = 0x0047F0FCu; G_U32(0x0047F168u) = 0x0047F064u; }
    if ((G_U32(0x0047F0ACu) & 2u) != 0) { G_U32(0x0047F188u) = 0x0047F0B0u; G_U32(0x0047F18Cu) = 0x0047F148u; }
    else                                 { G_U32(0x0047F188u) = 0x0047F148u; G_U32(0x0047F18Cu) = 0x0047F0B0u; }

    G_U32(0x0047F170u) = 0; G_U32(0x0047F174u) = 0; G_U32(0x0047F178u) = 0;
    G_U32(0x0047F17Cu) = 0x004809BCu; G_U32(0x0047F180u) = 0x004809BCu;
    G_U32(0x004809BCu) = 0x01410000u; G_U32(0x004809C0u) = 0;

    G_U32(0x0047F194u) = 0; G_U32(0x0047F198u) = 0; G_U32(0x0047F19Cu) = 0;
    G_U32(0x0047F1A0u) = 0x0047F9ACu; G_U32(0x0047F1A4u) = 0x0047F9ACu;
    G_U32(0x0047F9ACu) = 0x01410000u; G_U32(0x0047F9B0u) = 0;

    reimpl_Raster_ComputeWallEdgeGridDeltas((int32_t *)0x0047F034u, v + 2, v + 0);
    reimpl_Raster_ComputeWallEdgeGridDeltas((int32_t *)0x0047F080u, v + 4, v + 2);
    reimpl_Raster_ComputeWallEdgeGridDeltas((int32_t *)0x0047F0CCu, v + 6, v + 4);
    reimpl_Raster_ComputeWallEdgeGridDeltas((int32_t *)0x0047F118u, v + 0, v + 6);

    advance_edge_pair(&e_left, &e_right, e_left[5], e_right[5]);
    G_SET_PTR(0x0047F014u, e_left);
    G_SET_PTR(0x0047F018u, e_right);

    const uint8_t *plut = (const uint8_t *)(uintptr_t)cel[8];
    int trans = (cel[0x0D] & 8u) != 0;
    int32_t max_x  = G_I32(0x0047C838u);
    int32_t fb_str = G_I32(0x0047C83Cu);
    const uint32_t *row_tbl = (const uint32_t *)0x0047C848u;

    int reload_fb = 1;
    uint32_t fb_row = 0;
    while (e_left != NULL && e_right != NULL) {
        if (reload_fb) {
            fb_row = *(const uint32_t *)(uintptr_t)(row_tbl[(uint32_t)e_left[4] >> 16] + 0x20u);
            reload_fb = 0;
        }
        int32_t *g_u = (int32_t *)(uintptr_t)G_U32(0x0047F17Cu);
        int32_t *g_v = (int32_t *)(uintptr_t)G_U32(0x0047F1A0u);
        g_u[0] += g_u[1];
        g_v[0] += g_v[1];

        int32_t *end_a = (int32_t *)(uintptr_t)G_U32(0x0047F180u);
        int32_t *end_b = (int32_t *)(uintptr_t)G_U32(0x0047F1A4u);
        int32_t *pa = g_u, *pb = g_v;
        if (G_I32(0x0047F170u) < G_I32(0x0047F194u)) {
            int32_t *t = end_a; end_a = end_b; end_b = t;
            pa = g_v; pb = g_u;
        }

        int32_t x_cur = e_left[3];
        const uint8_t *tex = (const uint8_t *)(uintptr_t)e_left[8];
        int draw = 0;
        if (x_cur >= 0) {
            if (x_cur < max_x) draw = 1;
        } else if (e_right[3] >= 0) {
            x_cur = 0x7FFF;
            while (pa[0] < 0) { tex += pa[2]; pa += 4; pa[0] += pa[1]; }
            while (pb[0] < 0) { tex += pb[2]; pb += 4; pb[0] += pb[1]; }
            draw = 1;
        }

        if (draw) {
            uint8_t *dst     = (uint8_t *)(uintptr_t)(fb_row + ((uint32_t)x_cur >> 16));
            int32_t  xr      = (e_right[3] >= max_x) ? max_x : e_right[3];
            uint8_t *dst_end = (uint8_t *)(uintptr_t)(fb_row + ((uint32_t)xr >> 16));
            if (!trans) {
                for (;;) {
                    while (pa[0] < pb[0]) {
                        if (x_cur < pa[0]) {
                            uint8_t c = plut[*tex];
                            do {
                                *dst++ = c;
                                if (dst >= dst_end) goto span_done;
                                x_cur += 0x10000;
                            } while (x_cur <= pa[0]);
                        }
                        tex += pa[2]; pa += 4; pa[0] += pa[1];
                    }
                    if (x_cur <= pb[0]) {
                        uint8_t c = plut[*tex];
                        do {
                            *dst++ = c;
                            if (dst >= dst_end) goto span_done;
                            x_cur += 0x10000;
                        } while (x_cur <= pb[0]);
                    }
                    tex += pb[2]; pb += 4; pb[0] += pb[1];
                }
            } else {
                for (;;) {
                    while (pa[0] < pb[0]) {
                        if (x_cur < pa[0]) {
                            if (*tex == 0) {
                                do { dst++; x_cur += 0x10000; } while (x_cur <= pa[0]);
                                if (dst >= dst_end) goto span_done;
                            } else {
                                uint8_t c = plut[*tex];
                                do {
                                    *dst++ = c;
                                    if (dst >= dst_end) goto span_done;
                                    x_cur += 0x10000;
                                } while (x_cur <= pa[0]);
                            }
                        }
                        tex += pa[2]; pa += 4; pa[0] += pa[1];
                    }
                    if (x_cur <= pb[0]) {
                        if (*tex == 0) {
                            do { dst++; x_cur += 0x10000; } while (x_cur <= pb[0]);
                            if (dst >= dst_end) goto span_done;
                        } else {
                            uint8_t c = plut[*tex];
                            do {
                                *dst++ = c;
                                if (dst >= dst_end) goto span_done;
                                x_cur += 0x10000;
                            } while (x_cur <= pb[0]);
                        }
                    }
                    tex += pb[2]; pb += 4; pb[0] += pb[1];
                }
            }
        }
    span_done:
        for (pa += 4; pa < end_a; pa += 4) pa[0] += pa[1];
        for (;        pb < end_b; pb += 4) pb[0] += pb[1];

        int keep_inc = advance_edge_pair(&e_left, &e_right, 0x10000, 0x10000);
        G_SET_PTR(0x0047F014u, e_left);
        G_SET_PTR(0x0047F018u, e_right);
        if (keep_inc) fb_row += (uint32_t)fb_str;
        else          reload_fb = 1;
    }
}
AB_WRAP_V1(0x0043971Bu, Raster_DrawWallAndFloorQuadCel, const uint32_t *)

/* =========================================================================
 * @va 0x004460AC @name Raster_BlitCelUnscaled @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Raster_BlitCelUnscaled(const int32_t *cel) {
    int32_t  src_pitch = cel[0x10];
    uint32_t thresh    = (uint32_t)cel[0x13];
    uint32_t blend_va  = (uint32_t)cel[0x14];
    uint32_t flags     = (uint32_t)cel[0x0D];
    uint32_t bit_mask  = ((const uint8_t *)0x004811CCu)[flags & 7u];
    uint32_t bpp       = (flags & 7u) + 1u;
    uint32_t bit_off   = 0;
    const uint8_t *plut = (const uint8_t *)(uintptr_t)cel[8];
    const uint8_t *src  = (const uint8_t *)(uintptr_t)cel[9];
    int32_t  w         = cel[0x0E];
    int32_t  h         = cel[0x11];

    int32_t x, y, max_x, max_y, dx_step, dy_step;
    if ((flags & 0x100u) == 0) {
        x = cel[0] >> 16; y = cel[1] >> 16;
        max_x = G_I32(0x0047C82Cu); max_y = G_I32(0x0047C828u);
        dx_step = 1; dy_step = G_I32(0x0047C83Cu);
    } else {
        y = cel[0] >> 16; x = cel[1] >> 16;
        max_y = G_I32(0x0047C82Cu); max_x = G_I32(0x0047C828u);
        dy_step = 1; dx_step = G_I32(0x0047C82Cu);
    }

    if ((flags & 0x40u) == 0) {
        if (x >= max_x) return;
        int32_t xr = x + w - 1;
        if (xr < 0) return;
        if (xr >= max_x) w -= (xr - max_x) + 1;
        if (x < 0) {
            w += x;
            uint32_t skip_bits = (uint32_t)(-x) * bpp;
            src += skip_bits >> 3;
            bit_off = skip_bits & 7u;
            x = 0;
        }
    } else {
        if (x < 0) return;
        int32_t xl = (x - w) + 1;
        if (xl >= max_x) return;
        if (xl < 0) { w += xl; xl = 0; }
        int32_t ov = (xl + w) - max_x;
        if (ov > 0) {
            w -= ov;
            x = max_x - 1;
            uint32_t skip_bits = (uint32_t)ov * bpp;
            src += skip_bits >> 3;
            bit_off = skip_bits & 7u;
        }
        dx_step = -dx_step;
    }

    if ((flags & 0x80u) == 0) {
        if (y >= max_y) return;
        int32_t yb = y + h - 1;
        if (yb < 0) return;
        if (yb >= max_y) h -= (yb - max_y) + 1;
        if (y < 0) { h += y; src += (-y) * src_pitch; y = 0; }
    } else {
        if (y < 0) return;
        int32_t yt = (y - h) + 1;
        if (yt >= max_y) return;
        if (yt < 0) { h += yt; yt = 0; }
        int32_t ov = (yt + h) - max_y;
        if (ov > 0) { h -= ov; src += ov * src_pitch; y = max_y - 1; }
        dy_step = -dy_step;
    }

    int32_t fb_y = (flags & 0x100u) ? x : y;
    int32_t fb_x = (flags & 0x100u) ? y : x;
    uint32_t row_fb = *(const uint32_t *)(uintptr_t)(((const uint32_t *)0x0047C848u)[fb_y] + 0x20u);
    uint8_t *dst_row = (uint8_t *)(uintptr_t)(row_fb + (uint32_t)fb_x);
    uint32_t mode = flags & 0x38u;
    const uint8_t *blend = (const uint8_t *)(uintptr_t)blend_va;

    if (bpp == 8u) {
#ifdef SH_ENHANCED
        int hud_cap = g_enh_scene.hud_capture_active &&
                      (G_U32(0x0047C82Cu) == 320u) && (G_U32(0x0047C828u) == 240u) &&
                      (G_U32(0x0049EB04u) != 0u) && (G_U32(0x0047C824u) == G_U32(0x0049EB04u));
        uint32_t fb_base = G_U32(0x0047C824u);
#endif
        for (int32_t r = 0; r < h; ++r, src += src_pitch, dst_row += dy_step) {
            const uint8_t *s = src;
            uint8_t *d = dst_row;
            if (mode == 8u) {
                for (int32_t c = 0; c < w; ++c, ++s, d += dx_step) {
                    if (*s != 0) {
                        *d = plut[*s];
#ifdef SH_ENHANCED
                        if (hud_cap) {
                            uintptr_t off = (uintptr_t)d - (uintptr_t)fb_base;
                            if (off < 320u * 240u) g_enh_scene.hud_alpha[off] = 255u;
                        }
#endif
                    }
                }
            } else if (mode == 0x20u) {
                for (int32_t c = 0; c < w; ++c, ++s, d += dx_step) {
                    if (*s != 0) {
#ifdef SH_ENHANCED
                        if (hud_cap) {
                            uintptr_t off = (uintptr_t)d - (uintptr_t)fb_base;
                            if (off < 320u * 240u) {
                                if (g_enh_scene.hud_alpha[off] == 0u) {
                                    *d = plut[*s];
                                    g_enh_scene.hud_alpha[off] = 160u;
                                } else {
                                    *d = blend[((uint32_t)plut[*s] << 8) | *d];
                                    if (g_enh_scene.hud_alpha[off] < 220u) g_enh_scene.hud_alpha[off] = 220u;
                                }
                                continue;
                            }
                        }
#endif
                        *d = blend[((uint32_t)plut[*s] << 8) | *d];
                    }
                }
            } else if (mode == 0x18u) {
                for (int32_t c = 0; c < w; ++c, ++s, d += dx_step) {
                    uint8_t px = *s;
                    if (px != 0) {
#ifdef SH_ENHANCED
                        if (hud_cap) {
                            uintptr_t off = (uintptr_t)d - (uintptr_t)fb_base;
                            if (off < 320u * 240u) {
                                if (px > thresh) {
                                    *d = plut[px];
                                    g_enh_scene.hud_alpha[off] = 255u;
                                } else if (g_enh_scene.hud_alpha[off] == 0u) {
                                    *d = plut[px];
                                    g_enh_scene.hud_alpha[off] = 150u;
                                } else {
                                    *d = blend[((uint32_t)px << 8) | *d];
                                    if (g_enh_scene.hud_alpha[off] < 220u) g_enh_scene.hud_alpha[off] = 220u;
                                }
                                continue;
                            }
                        }
#endif
                        *d = (px > thresh) ? plut[px] : blend[((uint32_t)px << 8) | *d];
                    }
                }
            } else if (mode == 0x10u) {
                for (int32_t c = 0; c < w; ++c, ++s, d += dx_step) {
                    if (*s == 0) {
                        *d = plut[0];
#ifdef SH_ENHANCED
                        if (hud_cap) {
                            uintptr_t off = (uintptr_t)d - (uintptr_t)fb_base;
                            if (off < 320u * 240u) g_enh_scene.hud_alpha[off] = 255u;
                        }
#endif
                    }
                }
            } else {
                for (int32_t c = 0; c < w; ++c, ++s, d += dx_step) {
                    *d = plut[*s];
#ifdef SH_ENHANCED
                    if (hud_cap) {
                        uintptr_t off = (uintptr_t)d - (uintptr_t)fb_base;
                        if (off < 320u * 240u) g_enh_scene.hud_alpha[off] = 255u;
                    }
#endif
                }
            }
        }
    } else {
        for (int32_t r = 0; r < h; ++r, src += src_pitch, dst_row += dy_step) {
            const uint8_t *s = src;
            uint8_t *d = dst_row;
            uint32_t bits = *(const uint32_t *)s;
            uint32_t bo = bit_off;
            int32_t  rem = w & 0xFF; /* original uses CH (8-bit counter) */
            for (;;) {
                uint32_t px = (bits >> (bo & 31u)) & bit_mask;
                if (mode == 8u) {
                    if (px != 0) *d = plut[px];
                } else if (mode == 0x20u) {
                    if (px != 0) *d = blend[((uint32_t)plut[px] << 8) | *d];
                } else if (mode == 0x18u) {
                    if (px != 0) *d = (px > thresh) ? plut[px] : blend[((px & 0xFFu) << 8) | *d];
                } else if (mode == 0x10u) {
                    if (px == 0) *d = plut[0];
                } else {
                    *d = plut[px];
                }
                d += dx_step;
                rem = (rem - 1) & 0xFF;
                if (rem == 0) break;
                bo += bpp;
                if (bo > 15u) { s += 2; bits = *(const uint32_t *)s; bo -= 16u; }
            }
        }
    }
}
AB_WRAP_V1(0x004460ACu, Raster_BlitCelUnscaled, const int32_t *)

/* =========================================================================
 * @va 0x0044672F @name Raster_BlitCelScaled @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Raster_BlitCelScaled(uint32_t *cel) {
    int32_t  src_pitch = (int32_t)cel[0x10];
    uint32_t thresh    = cel[0x13];
    uint32_t blend_va  = cel[0x14];
    uint32_t bit_mask  = ((const uint8_t *)0x004811CCu)[cel[0x0D] & 7u];
    uint32_t bpp       = (cel[0x0D] & 7u) + 1u;
    uint32_t bit_off   = 0;
    uint32_t u_frac    = 0;
    uint32_t v_frac    = 0;
    const uint8_t *plut = (const uint8_t *)(uintptr_t)cel[8];
    const uint8_t *src  = (const uint8_t *)(uintptr_t)cel[9];

    int32_t x, y, w, h, max_x, max_y, dx_step, dy_step;
    uint32_t du, dv;
    if (cel[0] == cel[2]) {
        cel[0x0D] |= 0x100u;
        max_y = G_I32(0x0047C838u); max_x = G_I32(0x0047C834u);
        dy_step = 1; dx_step = G_I32(0x0047C82Cu);
        h = (int32_t)(cel[6] - cel[0]);
        x = (int32_t)cel[1]; y = (int32_t)cel[0];
        if (h < 0) { cel[0x0D] |= 0x80u; h = -h; }
        dv = reimpl_Raster_FixDivU16(cel[0x12] + 1u, (uint32_t)h);
        w = (int32_t)(cel[3] - cel[1]);
        if (w < 0) { cel[0x0D] |= 0x40u; w = -w; }
        du = reimpl_Raster_FixDivU16(cel[0x0F] + 1u, (uint32_t)w);
    } else {
        max_x = G_I32(0x0047C838u); max_y = G_I32(0x0047C834u);
        dx_step = 1; dy_step = G_I32(0x0047C83Cu);
        w = (int32_t)(cel[2] - cel[0]);
        x = (int32_t)cel[0]; y = (int32_t)cel[1];
        if (w < 0) { cel[0x0D] |= 0x40u; w = -w; }
        du = reimpl_Raster_FixDivU16(cel[0x0F] + 1u, (uint32_t)w);
        h = (int32_t)(cel[7] - cel[1]);
        if (h < 0) { cel[0x0D] |= 0x80u; h = -h; }
        dv = reimpl_Raster_FixDivU16(cel[0x12] + 1u, (uint32_t)h);
    }

    uint32_t flags = cel[0x0D];
    if ((flags & 0x40u) == 0) {
        if (x >= max_x) return;
        int32_t xr = x + w - 1;
        if (xr < 0) return;
        if (xr >= max_x) w -= (xr - max_x) + 1;
        if (x < 0) {
            w += x;
            uint32_t su = reimpl_Raster_FixMulU16((uint32_t)(-x), du);
            u_frac = su & 0xFFFFu;
            uint32_t skip_bits = (su >> 16) * bpp;
            src += skip_bits >> 3;
            bit_off = skip_bits & 7u;
            x = 0;
        }
    } else {
        if (x < 0) return;
        int32_t xl = (x - w) + 1;
        if (xl >= max_x) return;
        if (xl < 0) { w += xl; xl = 0; }
        int32_t ov = (xl + w) - max_x;
        if (ov > 0) {
            w -= ov;
            x = max_x - 1;
            uint32_t su = reimpl_Raster_FixMulU16((uint32_t)ov, du);
            u_frac = su & 0xFFFFu;
            uint32_t skip_bits = (su >> 16) * bpp;
            src += skip_bits >> 3;
            bit_off = skip_bits & 7u;
        }
        dx_step = -dx_step;
    }

    if ((flags & 0x80u) == 0) {
        if (y >= max_y) return;
        int32_t yb = y + h - 1;
        if (yb < 0) return;
        if (yb >= max_y) h -= (yb - max_y) + 1;
        if (y < 0) {
            h += y;
            uint32_t sv = reimpl_Raster_FixMulU16((uint32_t)(-y), dv);
            v_frac = sv & 0xFFFFu;
            src += (int32_t)(sv >> 16) * src_pitch;
            y = 0;
        }
    } else {
        if (y < 0) return;
        int32_t yt = (y - h) + 1;
        if (yt >= max_y) return;
        if (yt < 0) { h += yt; yt = 0; }
        int32_t ov = (yt + h) - max_y;
        if (ov > 0) {
            h -= ov;
            uint32_t sv = reimpl_Raster_FixMulU16((uint32_t)ov, dv);
            v_frac = sv & 0xFFFFu;
            src += (int32_t)(sv >> 16) * src_pitch;
            y = max_y - 1;
        }
        dy_step = -dy_step;
    }

    uint32_t out_w = ((uint32_t)w + 0xFFFFu) >> 16;
    uint32_t out_h = ((uint32_t)h + 0xFFFFu) >> 16;
    if (out_w == 0 || out_h == 0) return;

    uint32_t *step_tbl = (uint32_t *)0x004811D4u;
    uint32_t acc = u_frac;
    for (uint32_t i = 0; i < out_w; ++i) {
        acc = (acc & 0xFFFFu) + du;
        step_tbl[i] = acc >> 16;
    }

    uint32_t fb_y = (flags & 0x100u) ? (uint32_t)x : (uint32_t)y;
    uint32_t fb_x = (flags & 0x100u) ? (uint32_t)y : (uint32_t)x;
    uint32_t row_fb = *(const uint32_t *)(uintptr_t)(((const uint32_t *)0x0047C848u)[fb_y >> 16] + 0x20u);
    uint8_t *dst_row = (uint8_t *)(uintptr_t)(row_fb + (fb_x >> 16));
    uint32_t mode = flags & 0x38u;
    const uint8_t *blend = (const uint8_t *)(uintptr_t)blend_va;

    if (bpp == 8u) {
#ifdef SH_ENHANCED
        int hud_cap = g_enh_scene.hud_capture_active &&
                      (G_U32(0x0047C82Cu) == 320u) && (G_U32(0x0047C828u) == 240u) &&
                      (G_U32(0x0049EB04u) != 0u) && (G_U32(0x0047C824u) == G_U32(0x0049EB04u));
        uint32_t fb_base = G_U32(0x0047C824u);
#endif
        for (uint32_t r = 0; r < out_h; ++r) {
            const uint8_t *s = src;
            uint8_t *d = dst_row;
            if (mode == 8u) {
                for (uint32_t c = 0; c < out_w; ++c) {
                    if (*s != 0) {
                        *d = plut[*s];
#ifdef SH_ENHANCED
                        if (hud_cap) {
                            uintptr_t off = (uintptr_t)d - (uintptr_t)fb_base;
                            if (off < 320u * 240u) g_enh_scene.hud_alpha[off] = 255u;
                        }
#endif
                    }
                    s += step_tbl[c]; d += dx_step;
                }
            } else if (mode == 0x20u) {
                for (uint32_t c = 0; c < out_w; ++c) {
                    if (*s != 0) {
#ifdef SH_ENHANCED
                        if (hud_cap) {
                            uintptr_t off = (uintptr_t)d - (uintptr_t)fb_base;
                            if (off < 320u * 240u) {
                                if (g_enh_scene.hud_alpha[off] == 0u) {
                                    *d = plut[*s];
                                    g_enh_scene.hud_alpha[off] = 160u;
                                } else {
                                    *d = blend[((uint32_t)plut[*s] << 8) | *d];
                                    if (g_enh_scene.hud_alpha[off] < 220u) g_enh_scene.hud_alpha[off] = 220u;
                                }
                                s += step_tbl[c]; d += dx_step;
                                continue;
                            }
                        }
#endif
                        *d = blend[((uint32_t)plut[*s] << 8) | *d];
                    }
                    s += step_tbl[c]; d += dx_step;
                }
            } else if (mode == 0x18u) {
                for (uint32_t c = 0; c < out_w; ++c) {
                    uint8_t px = *s;
                    if (px != 0) {
#ifdef SH_ENHANCED
                        if (hud_cap) {
                            uintptr_t off = (uintptr_t)d - (uintptr_t)fb_base;
                            if (off < 320u * 240u) {
                                if (px > thresh) {
                                    *d = plut[px];
                                    g_enh_scene.hud_alpha[off] = 255u;
                                } else if (g_enh_scene.hud_alpha[off] == 0u) {
                                    *d = plut[px];
                                    g_enh_scene.hud_alpha[off] = 150u;
                                } else {
                                    *d = blend[((uint32_t)px << 8) | *d];
                                    if (g_enh_scene.hud_alpha[off] < 220u) g_enh_scene.hud_alpha[off] = 220u;
                                }
                                s += step_tbl[c]; d += dx_step;
                                continue;
                            }
                        }
#endif
                        *d = (px > thresh) ? plut[px] : blend[((uint32_t)px << 8) | *d];
                    }
                    s += step_tbl[c]; d += dx_step;
                }
            } else if (mode == 0x10u) {
                for (uint32_t c = 0; c < out_w; ++c) {
                    if (*s == 0) {
                        *d = plut[0];
#ifdef SH_ENHANCED
                        if (hud_cap) {
                            uintptr_t off = (uintptr_t)d - (uintptr_t)fb_base;
                            if (off < 320u * 240u) g_enh_scene.hud_alpha[off] = 255u;
                        }
#endif
                    }
                    s += step_tbl[c]; d += dx_step;
                }
            } else {
                for (uint32_t c = 0; c < out_w; ++c) {
                    *d = plut[*s];
#ifdef SH_ENHANCED
                    if (hud_cap) {
                        uintptr_t off = (uintptr_t)d - (uintptr_t)fb_base;
                        if (off < 320u * 240u) g_enh_scene.hud_alpha[off] = 255u;
                    }
#endif
                    s += step_tbl[c]; d += dx_step;
                }
            }
            v_frac = (v_frac & 0xFFFFu) + dv;
            src += (int32_t)(v_frac >> 16) * src_pitch;
            dst_row += dy_step;
        }
    } else {
        for (uint32_t r = 0; r < out_h; ++r) {
            const uint8_t *s = src;
            uint8_t *d = dst_row;
            uint32_t bo = bit_off;
            for (uint32_t c = 0; c < out_w; ++c) {
                uint32_t px = (*(const uint32_t *)s >> (bo & 31u)) & bit_mask;
                if (mode == 8u) {
                    if (plut[px] != 0) *d = plut[px];
                } else if (mode == 0x18u) {
                    if (px != 0) {
                        if (px > thresh) *d = plut[px];
                        else             *d = (uint8_t)(*d + (uint8_t)blend_va);
                    }
                } else if (mode == 0x10u) {
                    if (plut[px] == 0) *d = 0;
                } else {
                    *d = plut[px];
                }
                d += dx_step;
                if (c + 1u == out_w) break;
                uint32_t adv = step_tbl[c];
                if (adv != 0) {
                    bo += adv * bpp;
                    while (bo > 23u) { s += 3; bo -= 24u; }
                }
            }
            v_frac = (v_frac & 0xFFFFu) + dv;
            src += (int32_t)(v_frac >> 16) * src_pitch;
            dst_row += dy_step;
        }
    }
}
AB_WRAP_V1(0x0044672Fu, Raster_BlitCelScaled, uint32_t *)

void reimpl_register_raster_asm(void) {
    AB_REG(0x004338D0u, Raster_InitClipTableThunk, 0);
    AB_REG(0x00438540u, Raster_SetScreenDesc, 0);
    AB_REG(0x00438592u, Raster_DrawAffineQuadCel, 2);
    AB_REG(0x004386FFu, Raster_ScanConvertQuadEdge, 2);
    AB_REG(0x0043899Du, Raster_DrawAffineSpan, 2);
    AB_REG(0x004396D8u, Raster_InitWallQuadEdgeLinks, 0);
    AB_REG(0x0043971Bu, Raster_DrawWallAndFloorQuadCel, 2);
    AB_REG(0x00445D23u, Raster_InitWallQuadEdge, 2);
    AB_REG(0x00445E27u, Raster_ComputeWallEdgeGridDeltas, 2);
    AB_REG(0x00445E6Eu, Raster_AdvanceWallQuadEdge, 2);
    AB_REG(0x00445F70u, Raster_EnqueueTexGridLine, 2);
    AB_REG(0x00446023u, Raster_DequeueTexGridLine, 2);
    AB_REG(0x0044605Du, Raster_ComputeSubdivShift, 2);
    AB_REG(0x004460ACu, Raster_BlitCelUnscaled, 2);
    AB_REG(0x0044672Fu, Raster_BlitCelScaled, 2);
    AB_REG(0x00447020u, Raster_FixDivU16, 2);
    AB_REG(0x00447056u, Raster_FixDivS16, 2);
    AB_REG(0x004470A3u, Raster_FixMulS16, 2);
    AB_REG(0x004470AAu, Raster_FixMulU16, 2);
}
