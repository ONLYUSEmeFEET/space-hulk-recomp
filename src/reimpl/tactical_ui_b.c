/*
 * tactical_ui_b.c - Phase 2 Batch 9B (part B): TacticalUI subsystem (17/47 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"
#ifdef SH_ENHANCED
#include "enh/enh_config.h"
#endif

#include <stdint.h>
#include <stddef.h>
#include <math.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void    (__cdecl *fn_void_t)(void);
typedef void    (__cdecl *fn_v1_u32_t)(uint32_t a);
typedef void    (__cdecl *fn_v1_ptr_t)(void *p);
typedef void    (__cdecl *fn_v2_u32_t)(uint32_t a, uint32_t b);
typedef void    (__cdecl *fn_v2_p_i_t)(void *p, int32_t n);
typedef int32_t (__cdecl *fn_draw_cel_t)(uint32_t *cel, int32_t mode, uint32_t flags);
typedef void    (__cdecl *fn_cel_setpos_t)(int32_t *cel, int32_t x, int32_t y);
typedef void    (__cdecl *fn_cel_setw_t)(uint32_t cel_va, int32_t w);
typedef void    (__cdecl *fn_cel_shade_t)(uint32_t cel_va, int32_t lvl);
typedef int32_t (__cdecl *fn_mulsf16_t)(int32_t a, int32_t b);
typedef int32_t (__cdecl *fn_divsf16_t)(int32_t a, int32_t b);
typedef void    (__cdecl *fn_sfx5_t)(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f);
typedef void    (__cdecl *fn_font_fmt_t)(uint32_t x, uint32_t y, const uint8_t *str, uint32_t arg, uint32_t *font);
typedef void    (__cdecl *fn_font_shade_t)(uint32_t *font, int32_t shade);
typedef uint8_t (__cdecl *fn_pred_t)(uint32_t *mk);

#define CALL_TACT_OPEN          ((fn_void_t)SH_FN(0x00402490u))
#define CALL_TACT_RENDER_OPEN   ((fn_void_t)SH_FN(0x004024E0u))
#define CALL_TACT_RENDER_FRAME  ((fn_void_t)SH_FN(0x00402590u))
#define CALL_TACT_RENDER_CLOSE  ((fn_void_t)SH_FN(0x004025F0u))
#define CALL_TACT_DRAW_WIDGETS  ((fn_v2_p_i_t)SH_FN(0x00403BC0u))
#define CALL_HAL_FILL_SURF      ((fn_v2_u32_t)SH_FN(0x00404330u))
#define CALL_HAL_BLIT_SURF      ((fn_v2_u32_t)SH_FN(0x00404500u))
typedef void    (__cdecl *fn_v2_pp_t)(void *a, void *b);
#define CALL_HAL_LOCK_SURF      ((fn_v2_pp_t)SH_FN(0x00404540u))
#define CALL_HAL_UNLOCK_SURF    ((fn_v2_pp_t)SH_FN(0x004045C0u))
#define CALL_SFX_PLAY           ((fn_sfx5_t)SH_FN(0x0040AA50u))
#define CALL_MULSF16            ((fn_mulsf16_t)SH_FN(0x00417150u))
#define CALL_DIVSF16            ((fn_divsf16_t)SH_FN(0x00417170u))
#define CALL_GRID_SET_HULK      ((fn_v1_u32_t)SH_FN(0x0041C6E0u))
#define CALL_FONT_FMT           ((fn_font_fmt_t)SH_FN(0x0041F440u))
#define CALL_FONT_SHADE         ((fn_font_shade_t)SH_FN(0x0041F7A0u))
#define CALL_TERM_SWITCH_VIEW   ((fn_v1_ptr_t)SH_FN(0x00426CD0u))
#define CALL_INPUT_CLEAR        ((fn_void_t)SH_FN(0x00427090u))
#define CALL_DRAW_MAIN_VIEW     ((fn_v1_ptr_t)SH_FN(0x00428900u))
#define CALL_DRAW_CEL           ((fn_draw_cel_t)SH_FN(0x004338E0u))
#define CALL_CEL_SETPOS         ((fn_cel_setpos_t)SH_FN(0x00433A60u))
#define CALL_CEL_SETW           ((fn_cel_setw_t)SH_FN(0x00433AA0u))
#define CALL_CEL_SHADE8_BIAS    ((fn_cel_shade_t)SH_FN(0x00433B90u))
#define CALL_CEL_BLEND_TRANS    ((fn_v1_u32_t)SH_FN(0x00433C60u))
#define CALL_SCANNER_RENDER     ((fn_void_t)SH_FN(0x00434950u))
#define CALL_SCANNER_BRIEFING   ((fn_void_t)SH_FN(0x00434D20u))
#define CALL_SCANNER_GROW       ((fn_void_t)SH_FN(0x004377C0u))
#define CALL_SCANNER_SHRINK     ((fn_void_t)SH_FN(0x004377E0u))
#define CALL_SCANNER_ZOOM_UPD   ((fn_void_t)SH_FN(0x00437A50u))
#define CALL_SCANNER_FOCUS      ((fn_v1_ptr_t)SH_FN(0x00437AD0u))
#define CALL_SCANNER_OVERLAY    ((fn_void_t)SH_FN(0x004380D0u))
#define CALL_RASTER_DESC        ((fn_v1_ptr_t)SH_FN(0x00438540u))

static void __cdecl reimpl_FreezeTime_ResetMeter(void);
static void __cdecl reimpl_FreezeTime_SetBarWidth(int32_t w);
static void __cdecl reimpl_Tact_SwitchToRealTimeMode(void);
static void __cdecl reimpl_Tact_SwitchToFreezeTimeMode(void);
static void __cdecl reimpl_Tact_EnterFreezeTimeMode(void);
static void __cdecl reimpl_Tact_EnterRealTimeMode(void);
static void __cdecl reimpl_Tact_ExitToFirstPerson(void);

/* @va 0x004307C0 @name FreezeTime_InitBar @status VERIFIED_AB */
static uint32_t __cdecl reimpl_FreezeTime_InitBar(void) {
    CALL_CEL_SETPOS((int32_t *)G_PTR(0x00483EFCu), 0x73, 0xD8);
    reimpl_FreezeTime_ResetMeter();
    reimpl_FreezeTime_SetBarWidth(G_I32(0x004849A8u));
    CALL_CEL_BLEND_TRANS(G_U32(0x00483EFCu));
    CALL_CEL_BLEND_TRANS(G_U32(0x00483EE4u));
    return 1;
}
AB_WRAP_R0(0x004307C0u, FreezeTime_InitBar, uint32_t)

/* @va 0x00430810 @name FreezeTime_ResetMeter @status VERIFIED_AB */
static void __cdecl reimpl_FreezeTime_ResetMeter(void) {
    G_I32(0x004849A8u) = 0x54;
    G_I32(0x004849ACu) = G_I32(0x00460500u) << 2;
}
AB_WRAP_V0(0x00430810u, FreezeTime_ResetMeter)

/* @va 0x00430830 @name FreezeTime_UpdateAndDraw @status VERIFIED_AB */
static void __cdecl reimpl_FreezeTime_UpdateAndDraw(void) {
    uint32_t shade = 5u;
    if (G_I32(0x0045D4C4u) == 0) {
        G_I32(0x004849ACu) = G_I32(0x004849ACu) + G_I32(0x00460504u);
        if (G_I32(0x004849ACu) > G_I32(0x00460500u) * 4) {
            G_I32(0x004849ACu) = G_I32(0x00460500u) * 4;
            if (G_I32(0x004849A8u) != 0x54) {
                G_I32(0x004849ACu) = 0;
                G_I32(0x004849A8u) = G_I32(0x004849A8u) + 1;
                reimpl_FreezeTime_SetBarWidth(G_I32(0x004849A8u));
            }
        }
    }
    if (G_I32(0x0047B020u) == 4 && (G_U8(0x004A2848u) & 0x80u) == 0) {
        G_I32(0x004849ACu) = G_I32(0x004849ACu) - (G_I32(0x00460508u) >> 1);
        if (G_I32(0x004849ACu) < 0) {
            if (G_I32(0x004849A8u) == 0) {
                G_I32(0x004849ACu) = 0;
            } else {
                G_I32(0x004849ACu) = G_I32(0x00460500u) * 4;
                G_I32(0x004849A8u) = G_I32(0x004849A8u) - 1;
                reimpl_FreezeTime_SetBarWidth(G_I32(0x004849A8u));
            }
        }
        shade = G_U32(0x0047A994u) & 7u;
        if (shade < 4u) shade = 7u - shade;
    }
    CALL_DRAW_CEL((uint32_t *)G_PTR(0x00483EFCu), 2, 0);
    CALL_CEL_SHADE8_BIAS(G_U32(0x00483EE4u), (int32_t)shade);
    if (G_I32(0x004849A8u) != 0) {
        CALL_DRAW_CEL((uint32_t *)G_PTR(0x00483EE4u), 2, 0);
    }
}
AB_WRAP_V0(0x00430830u, FreezeTime_UpdateAndDraw)

/* @va 0x00430940 @name FreezeTime_SetBarWidth @status VERIFIED_AB */
static void __cdecl reimpl_FreezeTime_SetBarWidth(int32_t w) {
    if (w != 0) {
        CALL_CEL_SETW(G_U32(0x00483EE4u), w);
        CALL_CEL_SETPOS((int32_t *)G_PTR(0x00483EE4u), 0xC9 - w, 0xDA);
    }
}
AB_WRAP_V1(0x00430940u, FreezeTime_SetBarWidth, int32_t)

/* @va 0x00433CF0 @name Tact_UpdateAndDrawBriefingMap @status VERIFIED_AB */
static void __cdecl reimpl_Tact_UpdateAndDrawBriefingMap(void) {
    uint32_t inp = 0;
    if (G_U32(0x0045D8A0u) == 0) inp = G_U32(0x004734D0u) | G_U32(0x004734F0u) | G_U32(0x00460354u);
    if (G_U32(0x00483EF0u) != 0 && (inp & 0x180u) == 0x100u) {
        if ((inp & 0x20u) != 0) {
            int32_t z = CALL_MULSF16(G_I32(0x0047AF9Cu), G_I32(0x0047AFA0u));
            if (z > 0x180000) z = 0x180000;
            G_I32(0x0047AF9Cu) = z;
            CALL_SCANNER_ZOOM_UPD();
        }
        if ((inp & 0x40u) != 0) {
            int32_t z = CALL_DIVSF16(G_I32(0x0047AF9Cu), G_I32(0x0047AFA0u));
            if (z < G_I32(0x0047AF90u)) z = G_I32(0x0047AF90u);
            G_I32(0x0047AF9Cu) = z;
            CALL_SCANNER_ZOOM_UPD();
        }
    }
    CALL_SCANNER_BRIEFING();
    CALL_HAL_LOCK_SURF(G_PTR(0x0045F280u), (void *)(uintptr_t)0x0049EAE0u);
    G_U32(0x0049CA20u) = G_U32(0x0049EB04u);
    CALL_RASTER_DESC((void *)0x0049CA20u);
    CALL_DRAW_CEL((uint32_t *)G_PTR(0x004A2728u), 2, 0);
    CALL_SCANNER_OVERLAY();
    CALL_HAL_UNLOCK_SURF(G_PTR(0x0045F280u), (void *)(uintptr_t)0x0049EAE0u);
}
AB_WRAP_V0(0x00433CF0u, Tact_UpdateAndDrawBriefingMap)

/* @va 0x00433E00 @name Tact_InitBriefingMapState @status VERIFIED_AB */
static void __cdecl reimpl_Tact_InitBriefingMapState(void) {
    G_U32(0x0045DEB8u) = G_U32(0x0049CA50u);
    G_U32(0x0047AF74u) = 0;
    G_U32(0x0047AFA4u) = 0x00600000u;
    G_U32(0x0047AF84u) = 0;
    G_U32(0x0047B024u) = 0;
    G_U32(0x0047B020u) = 6u;
    G_U32(0x0047B028u) = 2u;
    G_U32(0x0047AF9Cu) = 0x00080000u;
    uint32_t mf = G_U32(0x00472928u);
    if ((mf & 0x2000u) != 0) G_U32(0x00483F88u) = 0x0045DF18u;
    if ((mf & 0x0400u) != 0) {
        G_U32(0x00483F88u) = ((mf & 0x0800u) != 0) ? 0x0045DF24u : 0x0045DF28u;
    }
}
AB_WRAP_V0(0x00433E00u, Tact_InitBriefingMapState)

/* @va 0x00433F70 @name Tact_UpdateStateAndDrawScanner @status VERIFIED_AB */
static void __cdecl reimpl_Tact_UpdateStateAndDrawScanner(void) {
    uint32_t inp = G_U32(0x004734B8u);
    switch (G_I32(0x0047B020u)) {
    case 0:
        if (G_U8(0x00483EACu) != 0 && (inp & 0x400u) != 0) {
            reimpl_Tact_EnterRealTimeMode();
        } else if ((inp & 0x40000000u) != 0) {
            reimpl_Tact_EnterFreezeTimeMode();
        } else if (G_U8(0x0045D4DCu) == 0) {
            if ((inp & 0x08000000u) != 0) {
                reimpl_Tact_EnterRealTimeMode();
            } else if ((inp & 0x400u) != 0 && G_U32(0x0047A9A0u) == 0 &&
                       ((((uint8_t *)G_PTR(0x0047A9A4u))[2]) & 0x10u) == 0) {
                if (G_U8(0x0045D4D4u) == 0) {
                    if ((inp & 0x180u) == 0) reimpl_Tact_EnterFreezeTimeMode();
                    else                     reimpl_Tact_EnterRealTimeMode();
                } else if ((inp & 0x580u) == 0x400u) {
                    G_U32(0x004734D8u) |= 0x08000000u;
                } else {
                    G_U32(0x004734D8u) |= 0x40000000u;
                }
            }
        }
        break;
    case 1:
        if (G_U32(0x0047AF88u) != G_U32(0x0047AF84u)) break;
        G_I32(0x0047B020u) = 2;
        CALL_TACT_OPEN();
        /* fallthrough */
    case 7:
        if (G_I32(0x00483EA8u) != 0) G_I32(0x00483EA8u) = G_I32(0x00483EA8u) - 1;
        if (G_U8(0x0047A99Cu) != 0) { G_I32(0x0047B020u) = 5; break; }
        /* fallthrough */
    case 2:
        if (G_U32(0x0047AFA4u) == 0x00600000u) {
            if (G_I32(0x0045A31Cu) != 0) {
                CALL_INPUT_CLEAR();
                G_I32(0x0047B020u) = (G_I32(0x0047B020u) == 2) ? 4 : 6;
            }
        } else {
            CALL_SCANNER_GROW();
        }
        if (G_U8(0x0045D4DCu) != 0 && (G_U32(0x004734B8u) & 0x20000000u) != 0) reimpl_Tact_ExitToFirstPerson();
        else CALL_TACT_RENDER_OPEN();
        break;
    case 3:
        if (G_I32(0x0045A31Cu) == 0) {
            CALL_TACT_RENDER_OPEN();
            break;
        }
        G_I32(0x0047B020u) = 4;
        /* fallthrough */
    case 4:
    case 6:
        CALL_TACT_RENDER_FRAME();
        if (G_I32(0x0047B020u) == 6) {
            if (G_I32(0x00483EA8u) != 0) G_I32(0x00483EA8u) = G_I32(0x00483EA8u) - 1;
            if ((G_U32(0x004734B8u) & 0x10000000u) != 0) { reimpl_Tact_SwitchToFreezeTimeMode(); break; }
        } else {
            if (G_I32(0x00483EA8u) < 7) G_I32(0x00483EA8u) = G_I32(0x00483EA8u) + 1;
            if ((G_U32(0x004734B8u) & 0x10000000u) != 0) {
                if (G_U8(0x0045D4DCu) == 0) reimpl_Tact_SwitchToRealTimeMode();
                else                        reimpl_Tact_ExitToFirstPerson();
                break;
            }
        }
        if ((G_U32(0x004734B8u) & 0x20000000u) != 0) {
            reimpl_Tact_ExitToFirstPerson();
            break;
        }
        inp = G_U32(0x004734B8u);
        if ((inp & 0x180u) == 0x100u) {
            if ((inp & 0x20u) != 0) {
                int32_t z = CALL_MULSF16(G_I32(0x0047AF9Cu), G_I32(0x0047AFA0u));
                if (z > 0x180000) z = 0x180000;
                G_I32(0x0047AF9Cu) = z;
                CALL_SCANNER_ZOOM_UPD();
            }
            if ((inp & 0x40u) != 0) {
                int32_t z = CALL_DIVSF16(G_I32(0x0047AF9Cu), G_I32(0x0047AFA0u));
                if (z < G_I32(0x0047AF90u)) z = G_I32(0x0047AF90u);
                G_I32(0x0047AF9Cu) = z;
                CALL_SCANNER_ZOOM_UPD();
            }
            if ((inp & 8u) != 0)    G_I32(0x0047AF74u) = 1;
            if ((inp & 0x10u) != 0) G_I32(0x0047AF74u) = 0;
        }
        if (G_U8(0x0045D4DCu) == 0 || G_U8(0x00483EACu) != 0) {
            int ft_out = (G_I32(0x0047B020u) == 4 && G_I32(0x004849A8u) == 0 && (G_U8(0x0047A994u) & 3u) == 0);
            int ca_int = (G_U8(0x0047A99Cu) != 0 && G_I32(0x0047B020u) == 6 && (G_U8(0x0047A994u) & 3u) == 0);
            if ((inp & 0x400u) != 0 || ft_out || ca_int) {
                if (G_U8(0x00483EACu) != 0) {
                    reimpl_Tact_ExitToFirstPerson();
                } else {
                    if ((inp & 0x400u) != 0) CALL_INPUT_CLEAR();
                    if (ca_int || (!ft_out && (inp & 0x180u) == 0)) {
                        if (G_U8(0x0045D4D4u) == 0) reimpl_Tact_ExitToFirstPerson();
                        else                        G_U32(0x004734D8u) |= 0x20000000u;
                    } else if (G_I32(0x0047B020u) == 6) {
                        if (G_U8(0x0045D4D4u) == 0) reimpl_Tact_SwitchToFreezeTimeMode();
                        else                        G_U32(0x004734D8u) |= 0x50000000u;
                    } else {
                        if (G_U8(0x0045D4D4u) == 0) reimpl_Tact_SwitchToRealTimeMode();
                        else                        G_U32(0x004734D8u) |= 0x30000000u;
                    }
                }
            }
        }
        break;
    case 5:
        if (G_U8(0x0045D4DCu) != 0 && (inp & 0x40000000u) != 0) { reimpl_Tact_EnterFreezeTimeMode(); break; }
        if (G_U8(0x0045D4D4u) != 0 && G_I32(0x00483EA8u) < 7) G_I32(0x00483EA8u) = G_I32(0x00483EA8u) + 1;
        if (G_I32(0x0047AF9Cu) == 0x80000) {
            if (G_I32(0x0047B020u) == 5 && (G_U32(0x0047AF80u) & 1u) != 0 &&
                G_I32(0x0045A31Cu) == 0 && G_U32(0x0047AFA4u) == 0x280000u) {
                CALL_INPUT_CLEAR();
                G_I32(0x0047AF78u) = 0;
                G_I32(0x0047B020u) = 0;
                G_I32(0x0045D4C0u) = 0;
                G_I32(0x0045D4C4u) = 0;
                G_I32(0x0045D4C8u) = 0;
                G_I32(0x0047A998u) = 0;
                G_I32(0x0047AF80u) = G_I32(0x0047AF80u) + 1;
            }
        } else {
            if (G_I32(0x0047AF9Cu) < 0x80000) {
                G_I32(0x0047AF9Cu) = G_I32(0x0047AF9Cu) + G_I32(0x0047AFA0u) * 4;
                if (G_I32(0x0047AF9Cu) > 0x80000) G_I32(0x0047AF9Cu) = 0x80000;
            } else {
                G_I32(0x0047AF9Cu) = G_I32(0x0047AF9Cu) - G_I32(0x0047AFA0u) * 8;
                if (G_I32(0x0047AF9Cu) < 0x80000) G_I32(0x0047AF9Cu) = 0x80000;
            }
            CALL_SCANNER_ZOOM_UPD();
        }
        if (G_I32(0x0045A31Cu) != 0) CALL_TACT_RENDER_CLOSE();
        if (G_U32(0x0047AFA4u) != 0x280000u) CALL_SCANNER_SHRINK();
        break;
    }

    CALL_SCANNER_RENDER();
    CALL_HAL_LOCK_SURF(G_PTR(0x0045F280u), (void *)(uintptr_t)0x0049EAE0u);
    G_U32(0x0049CA20u) = G_U32(0x0049EB04u);
    CALL_RASTER_DESC((void *)0x0049CA20u);
    CALL_DRAW_CEL((uint32_t *)G_PTR(0x004A2728u), (G_I32(0x0047AF84u) == 0) ? 2 : 0, 0);
    CALL_HAL_UNLOCK_SURF(G_PTR(0x0045F280u), (void *)(uintptr_t)0x0049EAE0u);
}
AB_WRAP_V0(0x00433F70u, Tact_UpdateStateAndDrawScanner)

/* @va 0x00434510 @name Tact_SwitchToRealTimeMode @status VERIFIED_AB */
static void __cdecl reimpl_Tact_SwitchToRealTimeMode(void) {
    G_I32(0x0047B020u) = 6;
    G_I32(0x0045D4C8u) = 4;
    G_I32(0x0045D4C4u) = 0;
}
AB_WRAP_V0(0x00434510u, Tact_SwitchToRealTimeMode)

/* @va 0x00434530 @name Tact_SwitchToFreezeTimeMode @status VERIFIED_AB */
static void __cdecl reimpl_Tact_SwitchToFreezeTimeMode(void) {
    uint32_t desc[27];
    G_I32(0x0047B020u) = 4;
    G_I32(0x0045D4C8u) = 2;
    G_I32(0x0045D4C4u) = 1;
    CALL_HAL_FILL_SURF(G_U32(0x0045F288u), 0);
    CALL_HAL_LOCK_SURF(G_PTR(0x0045F288u), desc);
    G_U32(0x0049C4C0u) = desc[9];
    CALL_RASTER_DESC((void *)0x0049C4C0u);
    CALL_DRAW_MAIN_VIEW((void *)0x0049C4C0u);
    CALL_HAL_UNLOCK_SURF(G_PTR(0x0045F288u), desc);
}
AB_WRAP_V0(0x00434530u, Tact_SwitchToFreezeTimeMode)

/* @va 0x004345B0 @name Tact_EnterFreezeTimeMode @status VERIFIED_AB */
static void __cdecl reimpl_Tact_EnterFreezeTimeMode(void) {
    G_I32(0x0047B020u) = 2;
    G_I32(0x0045D4C8u) = 2;
    G_I32(0x0045D4C4u) = 1;
    G_I32(0x0047A998u) = 1;
    G_I32(0x0045D4C0u) = 1;
    G_I32(0x0047AF88u) = 0;
    CALL_HAL_BLIT_SURF(G_U32(0x0045F280u), G_U32(0x0045F288u));
    CALL_TACT_OPEN();
    G_I32(0x00483EA8u) = 7;
}
AB_WRAP_V0(0x004345B0u, Tact_EnterFreezeTimeMode)

/* @va 0x00434610 @name Tact_EnterRealTimeMode @status VERIFIED_AB */
static void __cdecl reimpl_Tact_EnterRealTimeMode(void) {
    G_I32(0x0045D4C4u) = 0;
    G_I32(0x0047A998u) = 1;
    G_I32(0x0045D4C0u) = 1;
    G_I32(0x0047AF88u) = 0;
    G_I32(0x0047B020u) = 7;
    G_I32(0x0045D4C8u) = 4;
    CALL_HAL_BLIT_SURF(G_U32(0x0045F280u), G_U32(0x0045F288u));
    CALL_TACT_OPEN();
    G_I32(0x00483EA8u) = 7;
}
AB_WRAP_V0(0x00434610u, Tact_EnterRealTimeMode)

/* @va 0x00434670 @name Tact_ExitToFirstPerson @status VERIFIED_AB */
static void __cdecl reimpl_Tact_ExitToFirstPerson(void) {
    uint32_t desc[27];
    void *u = (G_U8(0x00472929u) & 0x40u) ? G_PTR(0x0045C9DCu) : G_PTR(0x0045C9E0u);
    CALL_TERM_SWITCH_VIEW(u);
    G_I32(0x0047B020u) = 5;
    if (G_U8(0x0045D4D4u) == 0) {
        G_I32(0x0045D4C4u) = 1;
    } else {
        G_I32(0x0045D4C4u) = 0;
        G_I32(0x0045D4C8u) = 0;
        G_I32(0x00483EA8u) = 0;
        if (G_U8(0x0045D4DCu) != 0) {
            G_U32(0x0045B8E0u) = G_U32(0x0045B8E4u);
            CALL_SFX_PLAY(0x22, 0x82, 0, 0, 0x7FFF, 0);
        }
    }
    if (G_I32(0x00483EA8u) < 7 || ((G_U8(0x00472929u) & 0x40u) != 0 && G_PTR(0x0045A320u) != G_PTR(0x0047A9A4u))) {
        CALL_HAL_FILL_SURF(G_U32(0x0045F288u), 0);
        CALL_HAL_LOCK_SURF(G_PTR(0x0045F288u), desc);
        G_U32(0x0049C4C0u) = desc[9];
        CALL_RASTER_DESC((void *)0x0049C4C0u);
        CALL_DRAW_MAIN_VIEW((void *)0x0049C4C0u);
        CALL_HAL_UNLOCK_SURF(G_PTR(0x0045F288u), desc);
    }
    CALL_SCANNER_FOCUS(G_PTR(0x0047A9A4u));
#ifdef SH_ENHANCED
    if (sh_enh_enabled() && g_enh.fixed_radar) {
        G_U32(0x0047AF88u) = 0u;
    } else {
        G_U32(0x0047AF88u) = (0x1Fu - *(const uint32_t *)G_PTR(0x0047B02Cu)) & 0xC0u;
    }
#else
    G_U32(0x0047AF88u) = (0x1Fu - *(const uint32_t *)G_PTR(0x0047B02Cu)) & 0xC0u;
#endif
}
AB_WRAP_V0(0x00434670u, Tact_ExitToFirstPerson)

/* @va 0x00437B30 @name Tact_PlaceMarkerAtCursor @status VERIFIED_AB */
static void __cdecl reimpl_Tact_PlaceMarkerAtCursor(uint32_t *mk, void *pred) {
    mk[0] &= 0x3FFFFFFFu;
    if (G_U32(0x00483F00u) != 0) {
        mk[1] = G_U32(0x00483F00u);
        mk[2] = G_U32(0x00483F04u);
        CALL_GRID_SET_HULK((uint32_t)(uintptr_t)mk);
        if (pred != NULL && ((fn_pred_t)pred)(mk) == 0) return;
        mk[0] |= 0xC0000000u;
        mk[1] = (mk[1] & 0xFFFF8000u) | 0x8000u;
        mk[2] = (mk[2] & 0xFFFF8000u) | 0x8000u;
    }
}
AB_WRAP_V2(0x00437B30u, Tact_PlaceMarkerAtCursor, uint32_t *, void *)

/* @va 0x00437BA0 @name Tact_HitTestTerminatorAtCursor @status VERIFIED_AB */
static uint32_t * __cdecl reimpl_Tact_HitTestTerminatorAtCursor(uint32_t *excl) {
    if (G_U32(0x00483F00u) == 0) return NULL;
    for (uint32_t *u = (uint32_t *)0x00472008u; u < (uint32_t *)0x00472738u; u += 0x2E) {
        if (u != excl && (u[0] & 0x80800000u) == 0x80000000u) {
            int32_t dx = G_I32(0x00483F00u) - (int32_t)u[1]; if (dx < 0) dx = -dx;
            if (dx < 0x8000) {
                int32_t dy = G_I32(0x00483F04u) - (int32_t)u[2]; if (dy < 0) dy = -dy;
                if (dy < 0x8000) {
                    int32_t sq = CALL_MULSF16(dy, dy) + CALL_MULSF16(dx, dx);
                    int32_t d  = (int32_t)(sqrt((double)sq * *(const double *)0x004590C0u) * *(const double *)0x004590C8u);
                    if (d < 0x8000) return u;
                }
            }
        }
    }
    return NULL;
}
AB_WRAP_R1(0x00437BA0u, Tact_HitTestTerminatorAtCursor, uint32_t *, uint32_t *)

/* @va 0x00437C60 @name Tact_HitTestObjectAtCursor @status VERIFIED_AB */
static uint32_t * __cdecl reimpl_Tact_HitTestObjectAtCursor(void) {
    if (G_U32(0x00483F00u) == 0) return NULL;
    int32_t best_d = 0x10000;
    uint32_t *best = NULL;
    for (uint32_t *o = (uint32_t *)0x00472740u; o < (uint32_t *)0x004728D0u; o += 10) {
        if ((o[0] & 0xC0802100u) == 0xC0000000u) {
            int32_t dx = G_I32(0x00483F00u) - (int32_t)o[1]; if (dx < 0) dx = -dx;
            if (dx < 0x8000) {
                int32_t dy = G_I32(0x00483F04u) - (int32_t)o[2]; if (dy < 0) dy = -dy;
                if (dy < 0x8000) {
                    int32_t sq = CALL_MULSF16(dy, dy) + CALL_MULSF16(dx, dx);
                    int32_t d  = (int32_t)(sqrt((double)sq * *(const double *)0x004590C0u) * *(const double *)0x004590C8u);
                    if (d < best_d) { best_d = d; best = o; }
                }
            }
        }
    }
    return best;
}
AB_WRAP_R0(0x00437C60u, Tact_HitTestObjectAtCursor, uint32_t *)

/* @va 0x00437D20 @name Tact_ScreenCursorToWorldPos @status VERIFIED_AB */
static void __cdecl reimpl_Tact_ScreenCursorToWorldPos(int32_t sx, int32_t sy) {
    G_U32(0x00483F00u) = 0;
    G_U32(0x00483F04u) = 0;
    int32_t rad = G_I32(0x0047AFA4u) >> 16;
    const int32_t *sc = (const int32_t *)G_PTR(0x004A2728u);
    int32_t lx = (sx >> 16) - (sc[0] >> 16);
    if (lx >= 0 && lx <= rad * 2) {
        int32_t ly = (sy >> 16) - (sc[1] >> 16);
        int32_t dx = lx - rad;
        int32_t max_dy = (int32_t)sqrt((double)(rad * rad - dx * dx));
        int32_t dy = ly - rad;
        if (dy < 0) dy = rad - ly;
        if (dy <= max_dy) {
            G_I32(0x00483F00u) = G_I32(0x00483E60u) + CALL_DIVSF16((lx << 16) - G_I32(0x00483EF4u), G_I32(0x0047AF9Cu));
            G_I32(0x00483F04u) = G_I32(0x00483E64u) + CALL_DIVSF16((ly << 16) - G_I32(0x00483EF8u), G_I32(0x0047AF9Cu));
        }
    }
}
AB_WRAP_V2(0x00437D20u, Tact_ScreenCursorToWorldPos, int32_t, int32_t)

/* @va 0x00437EC0 @name Hud_UpdateWeaponAndStatusBar @status VERIFIED_AB */
static void __cdecl reimpl_Hud_UpdateWeaponAndStatusBar(void) {
    if (G_I32(0x004604D0u) < 7) G_I32(0x004604D0u) = G_I32(0x004604D0u) + 1;
    uint32_t u = G_U32(0x0047A9A4u);
    int32_t rw = *(const int32_t *)(uintptr_t)(u + 0x20u);
    int32_t lw = *(const int32_t *)(uintptr_t)(u + 0x24u);
    G_U8(0x0047AE68u) = G_U8(0x0045C7B5u + (uint32_t)lw * 0x18u);
    G_U8(0x0047AE7Cu) = G_U8(0x0045C7B5u + (uint32_t)rw * 0x18u);
    G_U8(0x0047AE69u) = 0x80u;
    G_U8(0x0047AE7Du) = 0x80u;
    int32_t carried = *(const int32_t *)(uintptr_t)(u + 0x2Cu);
    if (carried < 0) G_U8(0x0047AE90u) = 0xFFu;
    else G_U8(0x0047AE90u) = G_U8(0x0045B448u + (uint32_t)G_U8(0x00472761u + (uint32_t)carried * 0x28u) * 0x1Cu);

    if ((*(const uint8_t *)(uintptr_t)(u + 0x2Au) & 2u) != 0) G_U8(0x0047AE7Du) = 0x84u;
    if (*(const int32_t *)(uintptr_t)(u + 0x38u) == 0 && G_U8(0x0045C7BBu + (uint32_t)rw * 0x18u) != 0) G_U8(0x0047AE7Du) |= 4u;
    if (*(const int32_t *)(uintptr_t)(u + 0x3Cu) == 0 && G_U8(0x0045C7BBu + (uint32_t)lw * 0x18u) != 0) G_U8(0x0047AE69u) = 0x84u;
    if ((G_U8(0x004734B8u) & 0x80u) != 0) {
        G_U8(0x0047AE69u) |= 0x8Au;
        G_U8(0x0047AE7Du) |= 0x8Au;
    }
    G_U8(0x0047AE91u) = 0;
    G_U8(0x0047AEB8u) = (uint8_t)(((*(const int32_t *)(uintptr_t)(u + 0x60u) * 0x1B) / 0x7F) + 0x3C);

    uint32_t hm = G_U32(0x0045D6C8u);
    if (hm == 0) {
        G_U8(0x0047AEE0u) = 0xFFu;
        G_U8(0x0047AECCu) = 0xFFu;
    } else {
        G_U8(0x0047AECCu) = 0x0Fu;
        uint32_t hc = G_U32(0x0045D6C4u);
        if (G_U8(0x004A5048u) == 0) G_U8(0x0047AEE0u) = (uint8_t)(((hc * 0x1Bu) / hm) + 0x3Cu);
        else                        G_U8(0x0047AEE0u) = (uint8_t)((((int32_t)(hm - hc) * 0x1B) / (int32_t)hm) + 0x3C);
    }

    CALL_TACT_DRAW_WIDGETS((void *)0x0047AE60u, 7);
    CALL_FONT_SHADE((uint32_t *)0x004604D8u, G_I32(0x004604D0u));
    int32_t nw = *(const int32_t *)(uintptr_t)(u + 0xACu);
    const uint8_t *name = (const uint8_t *)(uintptr_t)(0x0047ACD0u + (uint32_t)(*(const uint8_t *)(uintptr_t)(u + 0x32u)) * 10u);
    CALL_FONT_FMT((uint32_t)((0x140 - nw) >> 1), 0xD2u, name, G_U32(0x004A2E3Cu), (uint32_t *)0x004604D8u);
}
AB_WRAP_V0(0x00437EC0u, Hud_UpdateWeaponAndStatusBar)

void reimpl_register_tactical_ui_b(void) {
    AB_REG(0x004307C0u, FreezeTime_InitBar, 2);
    AB_REG(0x00430810u, FreezeTime_ResetMeter, 0);
    AB_REG(0x00430830u, FreezeTime_UpdateAndDraw, 2);
    AB_REG(0x00430940u, FreezeTime_SetBarWidth, 2);
    AB_REG(0x00433CF0u, Tact_UpdateAndDrawBriefingMap, 2);
    AB_REG(0x00433E00u, Tact_InitBriefingMapState, 0);
    AB_REG(0x00433F70u, Tact_UpdateStateAndDrawScanner, 2);
    AB_REG(0x00434510u, Tact_SwitchToRealTimeMode, 0);
    AB_REG(0x00434530u, Tact_SwitchToFreezeTimeMode, 2);
    AB_REG(0x004345B0u, Tact_EnterFreezeTimeMode, 2);
    AB_REG(0x00434610u, Tact_EnterRealTimeMode, 2);
    AB_REG(0x00434670u, Tact_ExitToFirstPerson, 2);
    AB_REG(0x00437B30u, Tact_PlaceMarkerAtCursor, 2);
    AB_REG(0x00437BA0u, Tact_HitTestTerminatorAtCursor, 0);
    AB_REG(0x00437C60u, Tact_HitTestObjectAtCursor, 0);
    AB_REG(0x00437D20u, Tact_ScreenCursorToWorldPos, 0);
    AB_REG(0x00437EC0u, Hud_UpdateWeaponAndStatusBar, 2);
}
