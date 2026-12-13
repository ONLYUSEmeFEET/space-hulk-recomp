/*
 * scanner_b.c - Phase 2 Batch 9C (part B): Scanner subsystem (35/56 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"
#include "host/low_alloc.h"
#ifdef SH_ENHANCED
#include "enh/enh_config.h"
#endif

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void      (__cdecl *fn_void_t)(void);
typedef void      (__cdecl *fn_v1_u32_t)(uint32_t a);
typedef uint32_t  (__cdecl *fn_muluf16_t)(uint32_t a, uint32_t b);
typedef int32_t   (__cdecl *fn_mulsf16_t)(int32_t a, int32_t b);
typedef int32_t   (__cdecl *fn_divsf16_t)(int32_t a, int32_t b);
typedef uint32_t  (__cdecl *fn_divuf16_t)(uint32_t a, uint32_t b);
typedef void      (__cdecl *fn_font_glyph_t)(int32_t x, int32_t y, uint32_t ch, uint32_t *font);
typedef void      (__cdecl *fn_font_fmt_t)(uint32_t x, uint32_t y, const uint8_t *str, uint32_t arg, uint32_t *font);
typedef void      (__cdecl *fn_font_shade_t)(uint32_t *font, int32_t shade);
typedef int32_t   (__cdecl *fn_dist2d_t)(uint32_t a, uint32_t b);
typedef uint32_t *(__cdecl *fn_find_ldr_t)(uint32_t *u, uint32_t fl);
typedef void      (__cdecl *fn_map_quad_t)(int32_t *cel, const int32_t *quad);
typedef uint32_t  (__cdecl *fn_atan2_t)(int32_t dy, int32_t dx);
typedef int32_t   (__cdecl *fn_draw_cel_t)(uint32_t *cel, int32_t mode, uint32_t flags);
typedef void      (__cdecl *fn_cel_shade_t)(uint32_t cel_va, int32_t lvl);
typedef void      (__cdecl *fn_cel_setdim_t)(uint32_t cel_va, int32_t w, int32_t h, int32_t pitch);
typedef void      (__cdecl *fn_cel_setpix_t)(uint32_t cel_va, uint32_t pix, int32_t pitch);
typedef void      (__cdecl *fn_step_swp_t)(int32_t *q, int32_t dir);
typedef void      (__cdecl *fn_xform_q_t)(int32_t *q, uint32_t ang, int32_t cx, int32_t cy);
typedef int32_t  *(__cdecl *fn_w2s_quad_t)(int32_t wx, int32_t wy, int32_t ww, int32_t wh, uint32_t rot, uint32_t *out_fl);

#define CALL_CLR_OBJ_HI         ((fn_void_t)SH_FN(0x00402B00u))
#define CALL_MULUF16            ((fn_muluf16_t)SH_FN(0x00417130u))
#define CALL_MULSF16            ((fn_mulsf16_t)SH_FN(0x00417150u))
#define CALL_DIVSF16            ((fn_divsf16_t)SH_FN(0x00417170u))
#define CALL_DIVUF16            ((fn_divuf16_t)SH_FN(0x004171D0u))
#define CALL_FONT_GLYPH         ((fn_font_glyph_t)SH_FN(0x0041F3E0u))
#define CALL_FONT_FMT           ((fn_font_fmt_t)SH_FN(0x0041F440u))
#define CALL_FONT_SHADE         ((fn_font_shade_t)SH_FN(0x0041F7A0u))
#define CALL_DIST2D             ((fn_dist2d_t)SH_FN(0x00420E50u))
#define CALL_FIND_LEADER        ((fn_find_ldr_t)SH_FN(0x00422E70u))
#define CALL_MAP_QUAD_INT       ((fn_map_quad_t)SH_FN(0x00428CB0u))
#define CALL_ATAN2              ((fn_atan2_t)SH_FN(0x00429610u))
#define CALL_DRAW_CEL           ((fn_draw_cel_t)SH_FN(0x004338E0u))
#define CALL_CEL_SHADE8         ((fn_cel_shade_t)SH_FN(0x004339C0u))
#define CALL_CEL_SETDIM         ((fn_cel_setdim_t)SH_FN(0x00433B00u))
#define CALL_CEL_SETPIX         ((fn_cel_setpix_t)SH_FN(0x00433B30u))
#define CALL_CEL_BLEND_TRANS    ((fn_v1_u32_t)SH_FN(0x00433C60u))
#define CALL_STEP_SWEEP         ((fn_step_swp_t)SH_FN(0x00434F50u))
#define CALL_XFORM_QUAD         ((fn_xform_q_t)SH_FN(0x004350B0u))
#define CALL_W2S_QUAD           ((fn_w2s_quad_t)SH_FN(0x00435E10u))

static void    __cdecl reimpl_Scanner_DrawTerminatorLabels(void);
static int32_t __cdecl reimpl_Scanner_ClipLabelWidth(const int32_t *rects, const int32_t *end, uint32_t u_va);
static void    __cdecl reimpl_Scanner_DrawDirectionArrow(void *src, uint32_t dst_va);
static void    __cdecl reimpl_Scanner_RecenterOnViewedUnit(void);
static void    __cdecl reimpl_Scanner_GenerateTileBitmaps(int32_t sz, uint32_t *buf);
static void    __cdecl reimpl_Scanner_GenWallTileBitmap(uint32_t mask, uint32_t *dst, int32_t sz, uint32_t full, uint32_t hi);
static void    __cdecl reimpl_Scanner_GenClosedDoorBitmap(int32_t dir, uint32_t *dst, int32_t sz, uint32_t full, uint32_t hi);
static void    __cdecl reimpl_Scanner_GenOpenDoorBitmap(int32_t dir, uint32_t *dst, int32_t sz, uint32_t hi);
static void    __cdecl reimpl_Scanner_GenZoneHatchBitmap(uint32_t *dst, int32_t sz, uint32_t hi);
static void    __cdecl reimpl_Scanner_GenObstacleBitmap(uint32_t *dst, int32_t sz, uint32_t full);
static void    __cdecl reimpl_Scanner_GenSolidTileBitmap(uint32_t *dst, int32_t sz, uint32_t full);
static void    __cdecl reimpl_Scanner_RebuildTileCacheForZoom(void);
static void    __cdecl reimpl_Scanner_LockFollowEntity(void *ent);
static void    __cdecl reimpl_Scanner_UnlockFollow(void);
static void    __cdecl reimpl_Scanner_BuildTileBitmapPointers(void);

/* @va 0x00436190 @name Scanner_DrawDoors @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawDoors(void) {
    uint32_t *cel = (uint32_t *)G_PTR(0x00483EECu);
    uint32_t pal  = 0x0045DF18u;
    for (uint32_t *d = (uint32_t *)0x0046EF78u; d <= (uint32_t *)0x0046F53Bu; d += 9) {
        uint32_t f = d[0];
        if ((f & 0xC0000000u) == 0xC0000000u && ((*(const uint8_t *)(uintptr_t)(d[3] + 2u)) & 0x40u) == 0) {
            int32_t *q = CALL_W2S_QUAD((int32_t)d[1], (int32_t)d[2], 0x10000, 0x10000, 0, NULL);
            if (q != NULL) {
                uint32_t doff = (f & 0xC0u) >> 4;
                cel[9] = *(const uint32_t *)(uintptr_t)(0x00483F50u + doff);
                switch (f & 0xF00u) {
                case 0x100u: case 0x700u: pal = 0x0045DF20u; break;
                case 0x200u: case 0x300u: pal = 0x0045DF1Cu; break;
                case 0x400u:              pal = 0x0045DF24u; break;
                case 0x500u: case 0x600u: case 0x800u: pal = 0x0045DF18u; break;
                }
                cel[8] = pal;
                if ((f & 0x3Fu) != 0) cel[9] = *(const uint32_t *)(uintptr_t)(0x00483F60u + doff);
                CALL_MAP_QUAD_INT((int32_t *)cel, q);
                CALL_DRAW_CEL(cel, 1, 0);
            }
        }
    }
}
AB_WRAP_V0(0x00436190u, Scanner_DrawDoors)

/* @va 0x004362D0 @name Scanner_DrawObstacles @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawObstacles(void) {
    uint32_t *cel = (uint32_t *)G_PTR(0x00483EECu);
    for (uint32_t *o = (uint32_t *)0x0046F540u; o < (uint32_t *)0x0046F6E4u; o += 7) {
        if ((o[0] & 0xC0000000u) == 0xC0000000u) {
            uint32_t fl = 0;
            int32_t *q = CALL_W2S_QUAD((int32_t)o[1], (int32_t)o[2], 0x10000, 0x10000, o[0] & 0xC0u, &fl);
            if (q != NULL) {
                cel[9]    = G_U32(0x00483F70u);
                cel[8]    = 0x0045DF24u;
                cel[0x0D] = fl | 8u;
                CALL_MAP_QUAD_INT((int32_t *)cel, q);
                CALL_DRAW_CEL(cel, 2, 0);
            }
        }
    }
    cel[0x0D] = 8u;
}
AB_WRAP_V0(0x004362D0u, Scanner_DrawObstacles)

/* @va 0x00436390 @name Scanner_DrawMissionObjects @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawMissionObjects(void) {
    for (uint32_t *o = (uint32_t *)0x00472740u; o < (uint32_t *)0x004728D0u; o += 10) {
        if ((o[0] & 0xC0000000u) == 0xC0000000u) {
            int32_t *q = CALL_W2S_QUAD((int32_t)(o[1] - 0x8000u), (int32_t)(o[2] - 0x8000u), 0x10000, 0x10000, 0, NULL);
            if (q != NULL) {
                uint32_t shade = 7u;
                if ((o[0] & 0x00400000u) != 0) {
                    shade = (G_U32(0x0047A994u) & 7u) * 2u;
                    if (shade > 7u) shade = 15u - shade;
                }
                if (G_I32(0x0047B020u) == 0) {
                    uint32_t *c = (uint32_t *)G_PTR(0x00483EE0u);
                    CALL_MAP_QUAD_INT((int32_t *)c, q);
                    CALL_CEL_SHADE8((uint32_t)(uintptr_t)c, (int32_t)shade);
                    CALL_DRAW_CEL(c, 2, 0);
                } else {
                    uint32_t *c = (uint32_t *)G_PTR(0x00483EE0u);
                    if (G_I32(0x0047AF9Cu) > 0x9FFFF) {
                        uint32_t ic = G_U8(0x0045B449u + (uint32_t)((uint8_t *)o)[0x21] * 0x1Cu);
                        if (ic == 0x0Cu && (o[0] & 0x200u) != 0) ic = 4u;
                        c = (uint32_t *)G_PTR(0x00483E98u);
                        CALL_CEL_SETPIX((uint32_t)(uintptr_t)c, ic * 0x18u + G_U32(0x00483EC8u), 0);
                    }
                    CALL_MAP_QUAD_INT((int32_t *)c, q);
                    CALL_CEL_SHADE8((uint32_t)(uintptr_t)c, (int32_t)shade);
                    CALL_DRAW_CEL(c, 1, 0);
                }
            }
        }
    }
}
AB_WRAP_V0(0x00436390u, Scanner_DrawMissionObjects)

/* @va 0x004364E0 @name Scanner_DrawZones @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawZones(void) {
    uint32_t *cel = (uint32_t *)G_PTR(0x00483EECu);
    int32_t mw = G_I32(0x0046050Cu);
    for (uint32_t *z = (uint32_t *)0x0046F6E8u; z < (uint32_t *)0x0046F838u; z += 7) {
        uint32_t f = z[0];
        if ((f & 0xC0000010u) == 0xC0000000u) {
            if (CALL_W2S_QUAD((int32_t)z[3], (int32_t)z[4], (int32_t)z[5], (int32_t)z[6], 0, NULL) != NULL) {
                cel[9] = G_U32(0x00483F78u);
                if      ((f & 0x00400000u) != 0) cel[8] = 0x0045DF1Cu;
                else if ((f & 0x00200000u) != 0) cel[8] = 0x0045DF2Cu;
                else                             cel[8] = 0x0045DF24u;
                int32_t sx0 = G_I32(0x00483E88u);
                const uint32_t *row_p = (const uint32_t *)0x00460518u + ((int32_t)z[4] >> 16) * mw + ((int32_t)z[3] >> 16);
                int32_t zh = (int32_t)z[6] >> 16;
                int32_t zw = (int32_t)z[5] >> 16;
                for (int32_t r = 0; r < zh; ++r, row_p += mw) {
                    cel[1] = G_U32(0x00483E8Cu);
                    G_I32(0x00483E88u) = sx0;
                    const uint32_t *tp = row_p;
                    for (int32_t c = 0; c < zw; ++c, ++tp) {
                        if ((*tp & 1u) == 0) {
                            cel[0] = G_U32(0x00483E88u);
                            CALL_DRAW_CEL(cel, 2, 0);
                        }
                        G_I32(0x00483E88u) = G_I32(0x00483E88u) + G_I32(0x0047AF9Cu);
                    }
                    G_I32(0x00483E8Cu) = G_I32(0x00483E8Cu) + G_I32(0x0047AF9Cu);
                }
            }
        }
    }
}
AB_WRAP_V0(0x004364E0u, Scanner_DrawZones)

/* @va 0x00436650 @name Scanner_DrawTerminators @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawTerminators(void) {
    for (uint32_t *u = (uint32_t *)0x00472008u; u < (uint32_t *)0x00472738u; u += 0x2E) {
        u[0x29] = 32000u;
        if ((u[0] & 0xC0000000u) == 0xC0000000u) {
            int32_t *q = CALL_W2S_QUAD((int32_t)(u[1] - 0x8000u), (int32_t)(u[2] - 0x8000u), 0x10000, 0x10000, u[0] & 0xFFu, NULL);
            if (q != NULL) {
                uint32_t *c;
                if (G_I32(0x0047B020u) == 0) {
                    c = (uint32_t *)G_PTR(0x00483ED0u);
                    CALL_MAP_QUAD_INT((int32_t *)c, q);
                } else {
                    if (G_I32(0x0047AF9Cu) > 0x60000) {
                        u[0x29] = (uint32_t)((((G_I32(0x0047AF9Cu) >> 1) + G_I32(0x00483E88u)) >> 16) - ((int32_t)u[0x2B] >> 1));
                        u[0x2A] = (uint32_t)((G_I32(0x00483E8Cu) + G_I32(0x0047AF9Cu) + 2) >> 16);
                    }
                    uint32_t shade = 7u;
                    if ((u[0] & 0x00400000u) != 0) {
                        shade = (G_U32(0x0047A994u) & 7u) * 2u;
                        if (shade > 7u) shade = 15u - shade;
                    }
                    c = (uint32_t *)G_PTR(0x00483EE8u);
                    CALL_CEL_SHADE8((uint32_t)(uintptr_t)c, (int32_t)shade);
                    CALL_MAP_QUAD_INT((int32_t *)c, q);
                }
                CALL_DRAW_CEL(c, 0, 0);
            }
        }
    }
    if (G_U8(0x0047AF74u) != 0) reimpl_Scanner_DrawTerminatorLabels();
}
AB_WRAP_V0(0x00436650u, Scanner_DrawTerminators)

/* @va 0x00436790 @name Scanner_DrawTerminatorLabels @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawTerminatorLabels(void) {
    if (G_I32(0x0047B020u) == 0 || G_I32(0x0047AF9Cu) <= 0x60000) return;
    CALL_FONT_SHADE((uint32_t *)0x004604D8u, G_I32(0x004604D0u));

    int32_t rects[40];
    int32_t *rp = rects;
    uint32_t *sel = (uint32_t *)G_PTR(0x0045C9DCu);
    if (sel[0x29] != 32000u) {
        rp[0] = (int32_t)sel[0x29]; rp[1] = (int32_t)sel[0x2A];
        rp[2] = (int32_t)(sel[0x29] + sel[0x2B]); rp[3] = (int32_t)sel[0x2A] + 7;
        rp += 4;
        CALL_FONT_FMT(sel[0x29], sel[0x2A],
            (const uint8_t *)(uintptr_t)(0x0047ACD0u + (uint32_t)((uint8_t *)sel)[0x32] * 10u),
            G_U32(0x004A30C0u), (uint32_t *)0x004604D8u);
    }
    for (uint32_t *u = (uint32_t *)0x00472008u; u < (uint32_t *)0x00472738u; u += 0x2E) {
        if (u != sel && u[0x29] != 32000u) {
            int32_t chars = reimpl_Scanner_ClipLabelWidth(rects, rp, (uint32_t)(uintptr_t)u) / 6 - 1;
            if (chars > 2) {
                rp[0] = (int32_t)u[0x29]; rp[1] = (int32_t)u[0x2A];
                rp[2] = (int32_t)(u[0x29] + u[0x2B]); rp[3] = (int32_t)u[0x2A] + 7;
                rp += 4;
                uint8_t *name = (uint8_t *)(uintptr_t)(0x0047ACD0u + (uint32_t)((uint8_t *)u)[0x32] * 10u);
                uint8_t saved = name[chars];
                name[chars] = 0;
                CALL_FONT_FMT(u[0x29], u[0x2A], name, G_U32(0x004A30C0u), (uint32_t *)0x004604D8u);
                name[chars] = saved;
            }
        }
    }
}
AB_WRAP_V0(0x00436790u, Scanner_DrawTerminatorLabels)

/* @va 0x00436910 @name Scanner_ClipLabelWidth @status VERIFIED_AB */
static int32_t __cdecl reimpl_Scanner_ClipLabelWidth(const int32_t *rects, const int32_t *end, uint32_t u_va) {
    int32_t w  = *(const int32_t *)(uintptr_t)(u_va + 0xACu) + 6;
    int32_t ux = *(const int32_t *)(uintptr_t)(u_va + 0xA4u);
    int32_t uy = *(const int32_t *)(uintptr_t)(u_va + 0xA8u);
    for (const int32_t *r = rects; r < end; r += 4) {
        if (uy < r[3] && r[1] < uy + 7 && ux < r[2] && r[0] < ux + w) {
            w = r[0] - ux;
            if (w < 0) w = 0;
        }
    }
    return w;
}
AB_WRAP_R3(0x00436910u, Scanner_ClipLabelWidth, int32_t, const int32_t *, const int32_t *, uint32_t)

/* @va 0x00436970 @name Scanner_DrawWaypoints @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawWaypoints(void) {
    uint32_t *cel = (uint32_t *)G_PTR(0x00483EECu);
    int32_t idx = 0;
    for (uint32_t *mk = (uint32_t *)0x0045A328u; mk < (uint32_t *)0x0045A378u; mk += 4, ++idx) {
        if ((mk[0] & 0xC0000000u) == 0xC0000000u) {
            int32_t *q = CALL_W2S_QUAD((int32_t)(mk[1] & 0xFFFF0000u), (int32_t)(mk[2] & 0xFFFF0000u), 0x10000, 0x10000, 0, NULL);
            if (q != NULL) {
                static uint8_t *s_wp_pal = NULL;
                if (!s_wp_pal) s_wp_pal = (uint8_t *)sh_low_malloc(4);
                uint8_t *pal = s_wp_pal;
                pal[0] = 0;
                if (idx == G_I32(0x004A5060u)) {
                    uint32_t t = G_U32(0x0047A994u) & 7u;
                    if (t < 4u) t = 7u - t;
                    pal[1] = *(const uint8_t *)(uintptr_t)(G_U32(0x0049CA4Cu) + (uint32_t)((int32_t)t * -0x400 + 0x1C04));
                } else {
                    pal[1] = 4u;
                }
                cel[9] = G_U32(0x00483F74u);
                cel[8] = (uint32_t)(uintptr_t)pal;
                CALL_MAP_QUAD_INT((int32_t *)cel, q);
                CALL_DRAW_CEL(cel, 1, 0);
                if (G_I32(0x0047AF9Cu) > 0x60000) {
                    CALL_FONT_GLYPH((G_I32(0x00483E88u) + 0x10000) >> 16, (G_I32(0x00483E8Cu) + 0x10000) >> 16,
                                    (uint32_t)(idx + 0x31), (uint32_t *)0x004604D8u);
                }
            }
        }
    }
}
AB_WRAP_V0(0x00436970u, Scanner_DrawWaypoints)

/* @va 0x00436AA0 @name Scanner_DrawOrderTargetMarker @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawOrderTargetMarker(void) {
    uint32_t *u = (uint32_t *)G_PTR(0x0047A9A4u);
    if (!u) u = (uint32_t *)G_PTR(0x0045C9E0u);
    int32_t *ord;
    if ((((uint8_t *)u)[0x2B] & 0x20u) == 0) ord = (int32_t *)0x0047A9B0u + (uint32_t)((uint8_t *)u)[0x86] * 0x14u;
    else                                     ord = (int32_t *)(uintptr_t)((const uint32_t *)(uintptr_t)0x0047177Cu)[u[0x12] * 2];

    CALL_CLR_OBJ_HI();
    if ((G_U32(0x0045A378u) & 0xC0000000u) == 0xC0000000u) {
        reimpl_Scanner_DrawDirectionArrow(u, 0x0045A378u);
        int32_t ox = 0, oy = 0;
        if (ord != NULL && (ord[0] == 6 || ord[0] == 7)) {
            switch (ord[3] & 0xC0) {
            case 0x00: case 0xC0: oy = -0x640; break;
            case 0x40:            ox =  0x640; break;
            case 0x80:            oy =  0x640; break;
            }
        }
        int32_t *q = CALL_W2S_QUAD((int32_t)(G_U32(0x0045A37Cu) & 0xFFFF0000u) + ox,
                                   (int32_t)(G_U32(0x0045A380u) & 0xFFFF0000u) + oy, 0x10000, 0x10000, 0, NULL);
        if (q != NULL) {
            static uint8_t *s_ord_pal = NULL;
            if (!s_ord_pal) s_ord_pal = (uint8_t *)sh_low_malloc(4);
            uint8_t *pal = s_ord_pal;
            pal[0] = 0;
            uint32_t t = G_U32(0x0047A994u) & 7u;
            if (t > 4u) t = 7u - t;
            pal[1] = *(const uint8_t *)(uintptr_t)(G_U32(0x0049CA4Cu) + (uint32_t)((int32_t)t * -0x400 + 0x1C02));
            uint32_t *cel = (uint32_t *)G_PTR(0x00483EECu);
            cel[9] = G_U32(0x00483F74u);
            cel[8] = (uint32_t)(uintptr_t)pal;
            CALL_MAP_QUAD_INT((int32_t *)cel, q);
            CALL_DRAW_CEL(cel, 2, 0);
        }
    } else if (u != NULL && ord != NULL) {
        uint8_t ot = G_U8(0x0047AE48u + (uint32_t)ord[0]);
        if (ot == 5u) {
            uint32_t *tgt;
            if (ord[1] == 0) {
                tgt = CALL_FIND_LEADER(u, (uint32_t)ord[3] & 0x10000000u);
            } else {
                uint32_t off = (uint32_t)ord[1] * 0xB8u;
                tgt = (G_U8(0x00471F53u + off) & 0x80u) ? (uint32_t *)(uintptr_t)(0x00471F50u + off) : NULL;
            }
            if (tgt != NULL) reimpl_Scanner_DrawDirectionArrow(u, (uint32_t)(uintptr_t)tgt);
        } else if (ot == 6u) {
            uint32_t *ob = (uint32_t *)0x00472740u + ord[1] * 10;
            ob[0] |= 0x00400000u;
            reimpl_Scanner_DrawDirectionArrow(u, (uint32_t)(uintptr_t)ob);
        }
    }
}
AB_WRAP_V0(0x00436AA0u, Scanner_DrawOrderTargetMarker)

/* @va 0x00436D70 @name Scanner_DrawDirectionArrow @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawDirectionArrow(void *src, uint32_t dst_va) {
    int32_t q[8] = { -0x60000, 0x140000, 0x60000, 0x140000, 0x60000, 0x60000, -0x60000, 0x60000 };
    if (src == NULL || G_PTR(0x0047B02Cu) != src || G_I32(0x0047B028u) != 1) return;
    int32_t dist = (CALL_DIST2D((uint32_t)(uintptr_t)src, dst_va) >> 15) - 4;
    if (dist < 0) return;
    if (dist > 6) dist = 6;
    uint32_t cel_va = G_U32(0x00483E4Cu);
    CALL_CEL_SHADE8(cel_va, dist);
    CALL_CEL_BLEND_TRANS(cel_va);
    int32_t sx = *(const int32_t *)((const uint8_t *)src + 4);
    int32_t sy = *(const int32_t *)((const uint8_t *)src + 8);
    int32_t dx = *(const int32_t *)(uintptr_t)(dst_va + 4u);
    int32_t dy = *(const int32_t *)(uintptr_t)(dst_va + 8u);
    uint32_t ang = CALL_ATAN2(dy - sy, dx - sx);
    CALL_XFORM_QUAD(q, ang, G_I32(0x0047AFA4u), G_I32(0x0047AFA4u));
    CALL_MAP_QUAD_INT((int32_t *)(uintptr_t)cel_va, q);
    CALL_DRAW_CEL((uint32_t *)(uintptr_t)cel_va, 0, 0);
}
AB_WRAP_V2(0x00436D70u, Scanner_DrawDirectionArrow, void *, uint32_t)

/* @va 0x00436E80 @name Scanner_DrawGenestealers @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawGenestealers(void) {
    for (uint32_t *s = (uint32_t *)0x004717E0u; s < (uint32_t *)0x00472000u; s += 0x1A) {
        if ((s[0] & 0xC0000000u) == 0xC0000000u) {
            int32_t *q = CALL_W2S_QUAD((int32_t)(s[1] - 0x8000u), (int32_t)(s[2] - 0x8000u), 0x10000, 0x10000, s[0] & 0xFFu, NULL);
            if (q != NULL) {
                uint32_t fl = s[0x0B] & 0x00181800u;
                int32_t idx = 0;
                if      (fl == 0x00001000u) idx = 4;
                else if (fl == 0x00000800u) idx = 1;
                else if (fl == 0x00080000u) idx = 3;
                else if (fl == 0x00100000u) idx = 2;
                uint32_t ic;
                if (G_I32(0x0047B020u) == 0) { ic = G_U32(0x00483E5Cu); CALL_CEL_SETPIX(ic, (uint32_t)idx * 8u + G_U32(0x00483E94u), 0); }
                else                         { ic = G_U32(0x00483EDCu); CALL_CEL_SETPIX(ic, (uint32_t)idx * 0x18u + G_U32(0x00483EA4u), 0); }
                CALL_MAP_QUAD_INT((int32_t *)(uintptr_t)ic, q);
                CALL_DRAW_CEL((uint32_t *)(uintptr_t)ic, 0, 0);
            }
        }
    }
}
AB_WRAP_V0(0x00436E80u, Scanner_DrawGenestealers)

/* @va 0x00437030 @name Scanner_UpdateCamera @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_UpdateCamera(uint32_t inp, int32_t *px, int32_t *py) {
    uint32_t target_ang = 0;
    if (G_I32(0x0047B020u) == 0) {
#ifdef SH_ENHANCED
        if (!(sh_enh_enabled() && g_enh.fixed_radar))
#endif
        target_ang = (uint32_t)(-(*(const int32_t *)G_PTR(0x0047A9A4u))) & 0xFFu;
    }
    if (target_ang != G_U32(0x0047AF84u)) {
        int32_t diff = G_I32(0x0047AF84u) - (int32_t)target_ang;
        if (diff < 0) diff += 0x100;
        if (diff < 0x80) {
            G_U32(0x0047AF84u) = (diff - 0x10 < 0) ? target_ang : (G_U32(0x0047AF84u) - 0x10u);
            CALL_STEP_SWEEP((int32_t *)0x0047B000u, 1);
            G_I32(0x0047AF80u) = G_I32(0x0047AF80u) + 2;
        } else {
            G_U32(0x0047AF84u) = (diff + 0x10 > 0xFF) ? target_ang : (G_U32(0x0047AF84u) + 0x10u);
            G_I32(0x0047AF80u) = G_I32(0x0047AF80u) - 2;
            CALL_STEP_SWEEP((int32_t *)0x0047B000u, -1);
        }
        G_U32(0x0047AF84u) &= 0xFFu;
    }

    if (inp == 0x180u) reimpl_Scanner_RecenterOnViewedUnit();
    if (G_I32(0x0047B028u) == 1) {
        const int32_t *f = (const int32_t *)G_PTR(0x0047B02Cu);
        G_I32(0x00483E54u) = f[1]; G_I32(0x00483E58u) = f[2];
        *px = f[1]; *py = f[2];
    }
    if (G_I32(0x0047B028u) == 2) {
        int32_t tx = G_I32(0x00483E54u), ty = G_I32(0x00483E58u);
        if (*px == tx && *py == ty) {
            if (G_I32(0x00483EB0u) != 0) {
                G_I32(0x00483EB0u) = G_I32(0x00483EB0u) - 1;
                if (G_I32(0x00483EB0u) == 0) G_I32(0x0047B028u) = (G_PTR(0x0047B02Cu) == NULL) ? 0 : 1;
            }
        } else {
            int32_t sx = G_I32(0x0047B030u), sy = G_I32(0x0047B034u);
            if (*px < tx) { *px += sx; if (*px > tx) *px = tx; }
            if (*px > tx) { *px -= sx; if (*px < tx) *px = tx; }
            if (*py < ty) { *py += sy; if (*py > ty) *py = ty; }
            if (*py > ty) { *py -= sy; if (*py < ty) *py = ty; }
        }
    }
    if ((inp & 0x180u) == 0x80u && (inp & 0x78u) != 0) {
        if (G_I32(0x0047B028u) != 0) reimpl_Scanner_UnlockFollow();
        int32_t spd = (G_I32(0x0047B020u) != 0) ? CALL_DIVSF16(0xC0000, G_I32(0x0047AF9Cu)) : 0x18000;
        uint32_t ang = G_U32(0x0047AF84u) ^ 0x80u;
        switch (inp & 0x78u) {
        case 0x08u: ang += 0xC0u; break;
        case 0x10u: ang += 0x40u; break;
        case 0x28u: ang += 0xE0u; break;
        case 0x30u: ang += 0x20u; break;
        case 0x40u: ang += 0x80u; break;
        case 0x48u: ang += 0xA0u; break;
        case 0x50u: ang += 0x60u; break;
        }
        const int32_t *sintab = (const int32_t *)G_PTR(0x0049D5A0u);
        *px += CALL_MULSF16(sintab[ang & 0xFFu], spd);
        *py += CALL_MULSF16(sintab[(ang + 0x40u) & 0xFFu], spd);
    }
}
AB_WRAP_V3(0x00437030u, Scanner_UpdateCamera, uint32_t, int32_t *, int32_t *)

/* @va 0x00437370 @name Scanner_PanByScreenDelta @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_PanByScreenDelta(int32_t dx, int32_t dy) {
    reimpl_Scanner_UnlockFollow();
    uint32_t ang = G_U32(0x0047AF84u) ^ 0x80u;
    int32_t wx = CALL_DIVSF16(dx << 16, G_I32(0x0047AF9Cu));
    int32_t wy = CALL_DIVSF16(dy << 16, G_I32(0x0047AF9Cu));
    const int32_t *sintab = (const int32_t *)G_PTR(0x0049D5A0u);
    int32_t sn = sintab[ang & 0xFFu];
    int32_t cs = sintab[(ang + 0x40u) & 0xFFu];
    G_I32(0x0047AF98u) = G_I32(0x0047AF98u) + CALL_MULSF16(cs, wy) + CALL_MULSF16(sn, wx);
    G_I32(0x0047AF94u) = G_I32(0x0047AF94u) + CALL_MULSF16(sn, wy) + CALL_MULSF16(cs, wx);
}
AB_WRAP_V2(0x00437370u, Scanner_PanByScreenDelta, int32_t, int32_t)

/* @va 0x00437440 @name Scanner_RecenterOnViewedUnit @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_RecenterOnViewedUnit(void) {
    uint32_t *u = (uint32_t *)G_PTR(0x0047A9A4u);
    if (u != NULL && ((u[10] & 0x20000000u) != 0 || G_U8(0x0045D4DCu) != 0)) {
        u[10] &= 0xFFFFFBFFu;
    }
    if (G_I32(0x0047B028u) != 1) {
        reimpl_Scanner_LockFollowEntity(u ? u : G_PTR(0x0045C9E0u));
    }
}
AB_WRAP_V0(0x00437440u, Scanner_RecenterOnViewedUnit)

/* @va 0x004374A0 @name Scanner_IsPanComplete @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Scanner_IsPanComplete(void) {
    if (G_I32(0x00483E54u) != G_I32(0x0047AF94u)) return 0;
    if (G_I32(0x00483E58u) != G_I32(0x0047AF98u)) return 0;
    return (G_I32(0x00483EB0u) == 0) ? 1u : 0u;
}
AB_WRAP_R0(0x004374A0u, Scanner_IsPanComplete, uint32_t)

/* @va 0x004374D0 @name Scanner_GenerateTileBitmaps @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_GenerateTileBitmaps(int32_t sz, uint32_t *buf) {
    uint32_t hi = 1u, full = 1u;
    for (int32_t i = sz - 1; i > 0; --i) { hi <<= 1; full |= hi; }
    uint32_t *p = buf;
    for (uint32_t m = 0; m < 16u; ++m) {
        reimpl_Scanner_GenWallTileBitmap(m, p, sz, full, hi);
        p += (m & 1u) ? (sz * 2 - 1) : 1;
    }
    for (uint32_t d = 0; d < 4u; ++d) {
        reimpl_Scanner_GenClosedDoorBitmap((int32_t)d, p, sz, full, hi);
        p += (d & 1u) ? (sz * 2 - 1) : 1;
    }
    for (uint32_t d = 0; d < 4u; ++d) {
        reimpl_Scanner_GenOpenDoorBitmap((int32_t)d, p, sz, hi);
        p += (d & 1u) ? (sz * 2 - 1) : 1;
    }
    reimpl_Scanner_GenObstacleBitmap(p, sz, full);
    reimpl_Scanner_GenSolidTileBitmap(p + 1, sz, full);
    reimpl_Scanner_GenZoneHatchBitmap(p + sz * 2, sz, hi);
}
AB_WRAP_V2(0x004374D0u, Scanner_GenerateTileBitmaps, int32_t, uint32_t *)

/* @va 0x004375C0 @name Scanner_GenWallTileBitmap @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_GenWallTileBitmap(uint32_t mask, uint32_t *dst, int32_t sz, uint32_t full, uint32_t hi) {
    uint32_t mid = 0;
    if (mask & 4u) mid = hi;
    if (mask & 1u) mid |= 1u;
    uint32_t bot = (mask & 2u) ? full : mid;
    uint32_t top = (mask & 8u) ? full : mid;
    dst[0] = top;
    uint32_t *p = dst + 2;
    for (int32_t i = sz - 2; i > 0; --i, p += 2) *p = mid;
    *p = bot;
}
AB_WRAP_V5(0x004375C0u, Scanner_GenWallTileBitmap, uint32_t, uint32_t *, int32_t, uint32_t, uint32_t)

/* @va 0x00437620 @name Scanner_GenClosedDoorBitmap @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_GenClosedDoorBitmap(int32_t dir, uint32_t *dst, int32_t sz, uint32_t full, uint32_t hi) {
    uint32_t row = 0;
    if (dir == 1) row = (hi >> 1) | hi;
    if (dir == 3) row = 3u;
    uint32_t *p = dst;
    for (int32_t i = 0; i < sz; ++i, p += 2) *p = row;
    if (row == 0) {
        if (dir == 0) { dst[0] = full; dst[2] = full; }
        else          { p[-2]  = full; p[-4]  = full; }
    }
}
AB_WRAP_V5(0x00437620u, Scanner_GenClosedDoorBitmap, int32_t, uint32_t *, int32_t, uint32_t, uint32_t)

/* @va 0x00437680 @name Scanner_GenOpenDoorBitmap @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_GenOpenDoorBitmap(int32_t dir, uint32_t *dst, int32_t sz, uint32_t hi) {
    uint32_t top = 0, bot = 0;
    if (dir == 0) top = ((hi | 6u) >> 1) | hi;
    if (dir == 1) { top = (hi >> 1) | hi; bot = top; }
    if (dir == 2) bot = ((hi | 6u) >> 1) | hi;
    if (dir == 3) { top = 3u; bot = 3u; }
    dst[0] = top; dst[2] = top;
    uint32_t *p = dst + 4;
    for (int32_t i = sz - 4; i > 0; --i, p += 2) *p = 0;
    p[0] = bot; p[2] = bot;
}
AB_WRAP_V4(0x00437680u, Scanner_GenOpenDoorBitmap, int32_t, uint32_t *, int32_t, uint32_t)

/* @va 0x00437700 @name Scanner_GenZoneHatchBitmap @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_GenZoneHatchBitmap(uint32_t *dst, int32_t sz, uint32_t hi) {
    uint32_t a = 1u;
    uint32_t b = 1u << ((uint32_t)(sz >> 1) & 31u);
    for (int32_t i = 0; i < sz; ++i, dst += 2) {
        uint32_t nb = b >> 1;
        *dst = b | a;
        a <<= 1;
        b = (nb == 0) ? hi : nb;
    }
}
AB_WRAP_V3(0x00437700u, Scanner_GenZoneHatchBitmap, uint32_t *, int32_t, uint32_t)

/* @va 0x00437740 @name Scanner_GenObstacleBitmap @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_GenObstacleBitmap(uint32_t *dst, int32_t sz, uint32_t full) {
    uint32_t *p = dst + sz * 2;
    for (int32_t i = 1; i <= sz; ++i) {
        p -= 2;
        if (i < (sz >> 2) || i > (sz >> 1) + (sz >> 2)) {
            *p = 0;
        } else {
            *p = full;
            full = full & (full << 1) & (full >> 1);
        }
    }
}
AB_WRAP_V3(0x00437740u, Scanner_GenObstacleBitmap, uint32_t *, int32_t, uint32_t)

/* @va 0x004377A0 @name Scanner_GenSolidTileBitmap @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_GenSolidTileBitmap(uint32_t *dst, int32_t sz, uint32_t full) {
    for (int32_t i = 0; i < sz; ++i, dst += 2) *dst = full;
}
AB_WRAP_V3(0x004377A0u, Scanner_GenSolidTileBitmap, uint32_t *, int32_t, uint32_t)

/* @va 0x004377C0 @name Scanner_StepViewportExpand @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_StepViewportExpand(void) {
    if (G_I32(0x0047AFA4u) < 0x600000) G_I32(0x0047AFA4u) = G_I32(0x0047AFA4u) + G_I32(0x0047AFA8u);
}
AB_WRAP_V0(0x004377C0u, Scanner_StepViewportExpand)

/* @va 0x004377E0 @name Scanner_StepViewportShrink @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_StepViewportShrink(void) {
    if (G_I32(0x0047AFA4u) > 0x280000) G_I32(0x0047AFA4u) = G_I32(0x0047AFA4u) - G_I32(0x0047AFACu);
}
AB_WRAP_V0(0x004377E0u, Scanner_StepViewportShrink)

/* @va 0x00437800 @name Scanner_UpdateViewportQuads @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_UpdateViewportQuads(void) {
    uint32_t u = CALL_DIVUF16(G_U32(0x0047AFA4u), G_U32(0x0047AF9Cu));
    int32_t  d = G_I32(0x0047AFA4u) >> 15;
    G_U32(0x0047AFB0u) = ((u + 0xFFFFu) & 0xFFFF0000u) * 2u;
    uint32_t sc = G_U32(0x004A2728u);
    CALL_CEL_SETDIM(sc, d, d, 0x140);
    CALL_CEL_SETPIX(sc, *(uint32_t *)(uintptr_t)(sc + 0x24u), 0x140);
    uint32_t t = CALL_DIVUF16(G_U32(0x0047AFA4u) - 0x280000u, 0x380000u);
    int32_t x0 = ((int32_t)(t * 0x27u) >> 16) + 0x19;
    int32_t y0 = 0x8C - ((int32_t)(t * 0x74u) >> 16);
    G_I32(0x0047AFC0u) = x0;     G_I32(0x0047AFC4u) = y0;
    G_I32(0x0047AFC8u) = x0 + d; G_I32(0x0047AFCCu) = y0;
    G_I32(0x0047AFD0u) = x0 + d; G_I32(0x0047AFD4u) = y0 + d;
    G_I32(0x0047AFD8u) = x0;     G_I32(0x0047AFDCu) = y0 + d;
    G_I32(0x0047AFE8u) = d - 1;  G_I32(0x0047AFF0u) = d - 1;
    G_I32(0x0047AFF4u) = d - 1;  G_I32(0x0047AFFCu) = d - 1;
}
AB_WRAP_V0(0x00437800u, Scanner_UpdateViewportQuads)

/* @va 0x00437900 @name Scanner_BuildTacticalSweepQuad @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_BuildTacticalSweepQuad(int32_t *q, int32_t ang) {
    uint32_t rad   = G_U32(0x0047AFA4u);
    uint32_t ratio = CALL_DIVUF16(0xCA0000u, 0xC00000u);
    uint32_t r     = CALL_MULUF16(rad, ratio) - 0x8000u;
    uint32_t sq    = CALL_MULUF16(r, r) * 2u;
    int32_t  diag  = (int32_t)(sqrt((double)(uint64_t)sq * *(const double *)0x004590C0u) * *(const double *)0x004590C8u);
    memset(q, 0, 32);
    const int32_t *sintab = (const int32_t *)G_PTR(0x0049D5A0u);
    uint32_t a = ((uint32_t)(ang - 6) & 0x3Fu) << 18;
    for (int i = 0; i < 4; ++i, q += 2) {
        int32_t ai = (int32_t)a >> 16;
        int32_t s  = CALL_MULSF16(sintab[(a >> 16) & 0xFFu], diag);
        a = (a + 0x400000u) & 0x00FF0000u;
        q[0] = ((int32_t)rad + s + 0x8000) >> 16;
        int32_t c  = CALL_MULSF16(sintab[(uint32_t)(ai + 0x40) & 0xFFu], diag);
        q[1] += ((int32_t)rad - c - 0x8000) >> 16;
    }
}
AB_WRAP_V2(0x00437900u, Scanner_BuildTacticalSweepQuad, int32_t *, int32_t)

/* @va 0x00437A50 @name Scanner_RebuildTileCacheForZoom @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_RebuildTileCacheForZoom(void) {
    uint32_t u = CALL_DIVUF16(G_U32(0x0047AFA4u), G_U32(0x0047AF9Cu));
    int32_t sz = G_I32(0x0047AF9Cu) >> 16;
    G_U32(0x0047AFB0u) = ((u + 0xFFFFu) & 0xFFFF0000u) * 2u;
    if (sz != G_I32(0x0047AF7Cu)) {
        G_I32(0x00483FA0u) = (int32_t)(0x100000 / sz) + 0x100000;
        G_I32(0x0047AF7Cu) = sz;
        reimpl_Scanner_GenerateTileBitmaps(sz, (uint32_t *)G_PTR(0x00483E68u));
        reimpl_Scanner_BuildTileBitmapPointers();
        CALL_CEL_SETDIM(G_U32(0x00483EECu), sz, sz, 8);
    }
}
AB_WRAP_V0(0x00437A50u, Scanner_RebuildTileCacheForZoom)

/* @va 0x00437AD0 @name Scanner_LockFollowEntity @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_LockFollowEntity(void *ent) {
    if (ent != NULL) {
        G_I32(0x0047B028u) = 1;
        G_SET_PTR(0x0047B02Cu, ent);
    }
}
AB_WRAP_V1(0x00437AD0u, Scanner_LockFollowEntity, void *)

/* @va 0x00437AF0 @name Scanner_UnlockFollow @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_UnlockFollow(void) {
    if (G_I32(0x0047B028u) != 0) {
        G_I32(0x0047B028u) = 0;
#ifdef SH_ENHANCED
        if (G_I32(0x0047B020u) == 0 && !(sh_enh_enabled() && g_enh.fixed_radar))
            G_U32(0x0047AF88u) = (0x1Fu - *(const uint32_t *)G_PTR(0x0047B02Cu)) & 0xC0u;
        else
            G_U32(0x0047AF88u) = 0;
#else
        if (G_I32(0x0047B020u) == 0) G_U32(0x0047AF88u) = (0x1Fu - *(const uint32_t *)G_PTR(0x0047B02Cu)) & 0xC0u;
        else                         G_U32(0x0047AF88u) = 0;
#endif
    }
}
AB_WRAP_V0(0x00437AF0u, Scanner_UnlockFollow)

/* @va 0x00437E00 @name Scanner_UpdateGasGaugePalette @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_UpdateGasGaugePalette(uint32_t level, uint8_t *pal) {
    uint32_t sub = level & 7u;
    int32_t  row = -((int32_t)level >> 3);
    if (row + 9 > 1) pal[row + 9] = G_U8(0x0045DF38u + sub);
    if (row + 10 < 10) {
        if (row + 10 > 1) pal[row + 10] = G_U8(0x0045DF40u + sub);
        if (row + 11 < 10 && row + 11 > 1) pal[row + 11] = G_U8(0x0045DF48u + sub);
    }
}
AB_WRAP_V2(0x00437E00u, Scanner_UpdateGasGaugePalette, uint32_t, uint8_t *)

/* @va 0x00437E60 @name Scanner_StartTimedPan @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_StartTimedPan(int32_t tx, int32_t ty, int32_t frames, uint32_t hold) {
    int32_t dx = G_I32(0x0047AF94u) - tx; if (dx < 0) dx = -dx;
    int32_t dy = G_I32(0x0047AF98u) - ty; if (dy < 0) dy = -dy;
    G_I32(0x00483E54u) = tx;
    G_I32(0x00483E58u) = ty;
    G_I32(0x0047B028u) = 2;
    G_I32(0x0047B030u) = dx / frames;
    G_I32(0x0047B034u) = dy / frames;
    G_U32(0x00483EB0u) = hold;
}
AB_WRAP_V4(0x00437E60u, Scanner_StartTimedPan, int32_t, int32_t, int32_t, uint32_t)

/* @va 0x004380A0 @name Scanner_BuildTileBitmapPointers @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_BuildTileBitmapPointers(void) {
    uint32_t step = (uint32_t)G_I32(0x0047AF7Cu) * 8u;
    uint32_t cur  = G_U32(0x00483E68u);
    uint32_t *ptrs = (uint32_t *)0x00483F10u;
    for (int i = 0; i < 0x1B; i += 2, cur += step) {
        ptrs[i]     = cur;
        ptrs[i + 1] = cur + 4u;
    }
}
AB_WRAP_V0(0x004380A0u, Scanner_BuildTileBitmapPointers)

/* @va 0x004380D0 @name Scanner_DrawBriefingFrame @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawBriefingFrame(void) {
    static const int32_t quads[4][8] = {
        { 0x017, 0x012, 0x06E, 0x012, 0x06E, 0x064, 0x017, 0x064 },
        { 0x017, 0x0DE, 0x06E, 0x0DE, 0x06E, 0x08C, 0x017, 0x08C },
        { 0x129, 0x012, 0x0D2, 0x012, 0x0D2, 0x064, 0x129, 0x064 },
        { 0x129, 0x0DE, 0x0D2, 0x0DE, 0x0D2, 0x08C, 0x129, 0x08C }
    };
    uint32_t *cel = (uint32_t *)G_PTR(0x00483F08u);
    CALL_CEL_BLEND_TRANS((uint32_t)(uintptr_t)cel);
    CALL_CEL_SHADE8((uint32_t)(uintptr_t)cel, G_I32(0x00483E9Cu));
    for (int i = 0; i < 4; ++i) {
        CALL_MAP_QUAD_INT((int32_t *)cel, quads[i]);
        cel[0x0D] &= 0xFFFFFF3Fu;
        if      (i == 1) cel[0x0D] |= 0x80u;
        else if (i == 2) cel[0x0D] |= 0x40u;
        else if (i == 3) cel[0x0D] |= 0xC0u;
        CALL_DRAW_CEL(cel, 2, 0);
    }
}
AB_WRAP_V0(0x004380D0u, Scanner_DrawBriefingFrame)

/* @va 0x00438240 @name Scanner_SetPaletteBrightness @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_SetPaletteBrightness(int32_t lvl) {
    uint32_t base = G_U32(0x0049CA4Cu) + (uint32_t)(lvl * -0x400);
    G_U8(0x0045DF14u) = *(const uint8_t *)(uintptr_t)(base + 0x1C95u);
    G_U8(0x0045DF15u) = *(const uint8_t *)(uintptr_t)(base + 0x1C03u);
    G_U8(0x0045DF19u) = *(const uint8_t *)(uintptr_t)(base + 0x1C03u);
    G_U8(0x0045DF1Du) = *(const uint8_t *)(uintptr_t)(base + 0x1C01u);
    G_U8(0x0045DF21u) = *(const uint8_t *)(uintptr_t)(base + 0x1C06u);
    G_U8(0x0045DF25u) = *(const uint8_t *)(uintptr_t)(base + 0x1C02u);
    G_U8(0x0045DF29u) = *(const uint8_t *)(uintptr_t)(base + 0x1C04u);
    G_U8(0x0045DF2Du) = *(const uint8_t *)(uintptr_t)(base + 0x1C05u);
}
AB_WRAP_V1(0x00438240u, Scanner_SetPaletteBrightness, int32_t)

/* @va 0x004382B0 @name Scanner_ResetBriefingView @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_ResetBriefingView(void) {
    G_U32(0x0047AF94u) = G_U32(0x00483F90u);
    G_U32(0x00483E54u) = G_U32(0x00483F90u);
    G_U32(0x0047AF9Cu) = G_U32(0x0047AF90u);
    G_U32(0x0047AF98u) = G_U32(0x00483F94u);
    G_U32(0x00483E58u) = G_U32(0x00483F94u);
    reimpl_Scanner_RebuildTileCacheForZoom();
}
AB_WRAP_V0(0x004382B0u, Scanner_ResetBriefingView)

void reimpl_register_scanner_b(void) {
    AB_REG(0x00436190u, Scanner_DrawDoors, 2);
    AB_REG(0x004362D0u, Scanner_DrawObstacles, 2);
    AB_REG(0x00436390u, Scanner_DrawMissionObjects, 2);
    AB_REG(0x004364E0u, Scanner_DrawZones, 2);
    AB_REG(0x00436650u, Scanner_DrawTerminators, 2);
    AB_REG(0x00436790u, Scanner_DrawTerminatorLabels, 2);
    AB_REG(0x00436910u, Scanner_ClipLabelWidth, 0);
    AB_REG(0x00436970u, Scanner_DrawWaypoints, 2);
    AB_REG(0x00436AA0u, Scanner_DrawOrderTargetMarker, 2);
    AB_REG(0x00436D70u, Scanner_DrawDirectionArrow, 2);
    AB_REG(0x00436E80u, Scanner_DrawGenestealers, 2);
    AB_REG(0x00437030u, Scanner_UpdateCamera, 0);
    AB_REG(0x00437370u, Scanner_PanByScreenDelta, 0);
    AB_REG(0x00437440u, Scanner_RecenterOnViewedUnit, 0);
    AB_REG(0x004374A0u, Scanner_IsPanComplete, 0);
    AB_REG(0x004374D0u, Scanner_GenerateTileBitmaps, 2);
    AB_REG(0x004375C0u, Scanner_GenWallTileBitmap, 2);
    AB_REG(0x00437620u, Scanner_GenClosedDoorBitmap, 2);
    AB_REG(0x00437680u, Scanner_GenOpenDoorBitmap, 2);
    AB_REG(0x00437700u, Scanner_GenZoneHatchBitmap, 2);
    AB_REG(0x00437740u, Scanner_GenObstacleBitmap, 2);
    AB_REG(0x004377A0u, Scanner_GenSolidTileBitmap, 2);
    AB_REG(0x004377C0u, Scanner_StepViewportExpand, 0);
    AB_REG(0x004377E0u, Scanner_StepViewportShrink, 0);
    AB_REG(0x00437800u, Scanner_UpdateViewportQuads, 2);
    AB_REG(0x00437900u, Scanner_BuildTacticalSweepQuad, 2);
    AB_REG(0x00437A50u, Scanner_RebuildTileCacheForZoom, 2);
    AB_REG(0x00437AD0u, Scanner_LockFollowEntity, 0);
    AB_REG(0x00437AF0u, Scanner_UnlockFollow, 0);
    AB_REG(0x00437E00u, Scanner_UpdateGasGaugePalette, 2);
    AB_REG(0x00437E60u, Scanner_StartTimedPan, 0);
    AB_REG(0x004380A0u, Scanner_BuildTileBitmapPointers, 0);
    AB_REG(0x004380D0u, Scanner_DrawBriefingFrame, 2);
    AB_REG(0x00438240u, Scanner_SetPaletteBrightness, 0);
    AB_REG(0x004382B0u, Scanner_ResetBriefingView, 2);
}
