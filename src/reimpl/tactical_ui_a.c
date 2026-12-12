/*
 * tactical_ui_a.c - Phase 2 Batch 9B (part A): TacticalUI subsystem (30/47 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"

#include <stdint.h>
#include <stddef.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I8(va)   (*(volatile int8_t   *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void      (__cdecl *fn_void_t)(void);
typedef uint32_t  (__cdecl *fn_u32_v_t)(void);
typedef void      (__cdecl *fn_v1_u32_t)(uint32_t a);
typedef void      (__cdecl *fn_v1_i32_t)(int32_t a);
typedef void      (__cdecl *fn_v1_ptr_t)(void *p);
typedef void      (__cdecl *fn_v2_u32_t)(uint32_t a, uint32_t b);
typedef void      (__cdecl *fn_v2_p_u_t)(void *p, uint32_t b);
typedef void      (__cdecl *fn_v3_u32_t)(uint32_t a, uint32_t b, uint32_t c);
typedef int32_t   (__cdecl *fn_draw_cel_t)(uint32_t *cel, int32_t mode, uint32_t flags);
typedef void      (__cdecl *fn_cel_setpos_t)(int32_t *cel, int32_t x, int32_t y);
typedef void      (__cdecl *fn_cel_setw_t)(uint32_t cel_va, int32_t w);
typedef void      (__cdecl *fn_cel_shade8_t)(uint32_t cel_va, int32_t lvl);
typedef void      (__cdecl *fn_cel_plut_t)(uint32_t cel_va, int32_t idx, uint8_t val);
typedef void      (__cdecl *fn_map_quad_t)(int32_t *cel, const int32_t *quad);
typedef uint32_t  (__cdecl *fn_grid_read_t)(const void *ptr, int32_t x, int32_t y);
typedef uint32_t *(__cdecl *fn_term_at_t)(uint32_t tile_va);
typedef uint32_t *(__cdecl *fn_term_next_t)(uint32_t tile_va, uint32_t prev_va);
typedef uint32_t  (__cdecl *fn_obj_any_t)(uint32_t mask);
typedef void      (__cdecl *fn_font_fmt_t)(uint32_t x, uint32_t y, const uint8_t *str, uint32_t arg, uint32_t *font);
typedef void      (__cdecl *fn_font_shade_t)(uint32_t *font, int32_t shade);
typedef void      (__cdecl *fn_voice8_t)(void *a, void *b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h);
typedef void      (__cdecl *fn_voice9_t)(void *a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, void *g, uint32_t h, uint32_t i);
typedef void     *(__cdecl *fn_term_voice_t)(void *unit);
typedef void      (__cdecl *fn_begin_ord_t)(uint32_t *unit, int32_t *ord, int8_t fl);
typedef void      (__cdecl *fn_announce_t)(uint32_t u_va, int32_t *ord, int32_t *base_ord, int8_t a, int8_t b, uint32_t *c, uint32_t d);
typedef uint32_t *(__cdecl *fn_hit_term_t)(uint32_t *excl);
typedef uint32_t *(__cdecl *fn_hit_obj_t)(void);
typedef void      (__cdecl *fn_scr2wld_t)(int32_t sx, int32_t sy);
typedef void      (__cdecl *fn_place_mk_t)(uint32_t *mk, void *pred);
typedef void      (__cdecl *fn_widget_cb_t)(int32_t *widget);

#define CALL_HAL_LOCK_SURF      ((fn_v2_u32_t)SH_FN(0x00404540u))
#define CALL_HAL_UNLOCK_SURF    ((fn_v2_u32_t)SH_FN(0x004045C0u))
#define CALL_CURSOR_SHOW        ((fn_void_t)SH_FN(0x00404B50u))
#define CALL_CURSOR_HIDE        ((fn_void_t)SH_FN(0x00404BA0u))
#define CALL_OBJ_ANY_WO_FLAGS   ((fn_obj_any_t)SH_FN(0x00409FD0u))
#define CALL_SFX_CLICK          ((fn_v1_i32_t)SH_FN(0x0040B1E0u))
#define CALL_HELP_OPEN          ((fn_v1_i32_t)SH_FN(0x00416830u))
#define CALL_HELP_IS_OPEN       ((fn_u32_v_t)SH_FN(0x00416850u))
#define CALL_HELP_CLOSE         ((fn_void_t)SH_FN(0x00416AC0u))
#define CALL_VOICE_QUEUE8       ((fn_voice8_t)SH_FN(0x0041ACE0u))
#define CALL_VOICE_QUEUE9       ((fn_voice9_t)SH_FN(0x0041ADE0u))
#define CALL_TERM_VOICE_BANK    ((fn_term_voice_t)SH_FN(0x0041B3F0u))
#define CALL_GRID_READ          ((fn_grid_read_t)SH_FN(0x0041C640u))
#define CALL_FONT_INIT_DEF      ((fn_void_t)SH_FN(0x0041F390u))
#define CALL_FONT_FMT           ((fn_font_fmt_t)SH_FN(0x0041F440u))
#define CALL_FONT_SHADE         ((fn_font_shade_t)SH_FN(0x0041F7A0u))
#define CALL_TERM_AT_TILE       ((fn_term_at_t)SH_FN(0x0041FCD0u))
#define CALL_TERM_NEXT_TILE     ((fn_term_next_t)SH_FN(0x0041FD10u))
#define CALL_ORDERS_BEGIN       ((fn_begin_ord_t)SH_FN(0x00422FB0u))
#define CALL_ORDERS_INIT_ALL    ((fn_void_t)SH_FN(0x00423170u))
#define CALL_SCRIPT_ANNOUNCE    ((fn_announce_t)SH_FN(0x00425890u))
#define CALL_TERM_SWITCH_VIEW   ((fn_v1_ptr_t)SH_FN(0x00426CD0u))
#define CALL_INPUT_CLEAR        ((fn_void_t)SH_FN(0x00427090u))
#define CALL_MAP_QUAD_INT       ((fn_map_quad_t)SH_FN(0x00428CB0u))
#define CALL_DRAW_CEL           ((fn_draw_cel_t)SH_FN(0x004338E0u))
#define CALL_CEL_SHADE8         ((fn_cel_shade8_t)SH_FN(0x004339C0u))
#define CALL_CEL_COPYSHADE      ((fn_cel_shade8_t)SH_FN(0x00433A20u))
#define CALL_CEL_SETPOS         ((fn_cel_setpos_t)SH_FN(0x00433A60u))
#define CALL_CEL_SETW           ((fn_cel_setw_t)SH_FN(0x00433AA0u))
#define CALL_CEL_SETPIX         ((fn_v3_u32_t)SH_FN(0x00433B30u))
#define CALL_CEL_PLUT           ((fn_cel_plut_t)SH_FN(0x00433BE0u))
#define CALL_CEL_BLEND_TRANS    ((fn_v1_u32_t)SH_FN(0x00433C60u))
#define CALL_SCANNER_FOCUS      ((fn_v1_ptr_t)SH_FN(0x00437AD0u))
#define CALL_PLACE_MARKER       ((fn_place_mk_t)SH_FN(0x00437B30u))
#define CALL_HIT_TERM           ((fn_hit_term_t)SH_FN(0x00437BA0u))
#define CALL_HIT_OBJ            ((fn_hit_obj_t)SH_FN(0x00437C60u))
#define CALL_SCR_TO_WORLD       ((fn_scr2wld_t)SH_FN(0x00437D20u))
#define CALL_RASTER_DESC        ((fn_v1_ptr_t)SH_FN(0x00438540u))

static void     __cdecl reimpl_Tact_InitIconCels(void);
static void     __cdecl reimpl_Tact_InitIconSheet(uint32_t *sheet);
static void     __cdecl reimpl_Tact_DrawIcon(int32_t x, int32_t y, int32_t idx, uint32_t *sheet, int32_t shade, int32_t *widget);
static void     __cdecl reimpl_Tact_DrawMeterBar(int32_t x, int32_t y, int32_t val, int32_t shade);
static void     __cdecl reimpl_Tact_SetIconPaletteColors(uint32_t *sheet, int8_t c0, int8_t c1, int8_t c2, int8_t c3);
static void     __cdecl reimpl_Tact_DrawHeaderText(void);
static void     __cdecl reimpl_Tact_RefreshUnitPanel(void);
static void     __cdecl reimpl_Tact_UpdateMeters(void);
static void     __cdecl reimpl_Tact_SetWeaponAmmoPips(uint32_t base_va, int32_t weap, int32_t ammo);
static void     __cdecl reimpl_Tact_ClearTerminatorHighlights(void);
static void     __cdecl reimpl_Tact_ClearObjectHighlights(void);
static void     __cdecl reimpl_Tact_RebuildOrderQueueUI(void);
static void     __cdecl reimpl_Tact_DrawBorderFrame(void);
static void     __cdecl reimpl_Tact_Update(void);
static void     __cdecl reimpl_Tact_ClearOrderSlot(uint32_t q_va, int32_t slot);
static void     __cdecl reimpl_Tact_ApplyPendingOrder(int32_t *pkt);
static void     __cdecl reimpl_Tact_BuildOrderPacket(int32_t mode);
static uint32_t __cdecl reimpl_Tact_GetOrderIconFlags(int32_t ord);
static uint32_t __cdecl reimpl_Tact_IsOrderAvailable(int32_t wid_idx, int32_t ord, int32_t q_idx);
static uint32_t __cdecl reimpl_Tact_WillUnitHoldObject(uint32_t unit_va, int32_t q_idx);
static uint32_t __cdecl reimpl_Tact_GetOrderIconId(int32_t ord);
static void     __cdecl reimpl_Tact_CycleSelectedUnit(int32_t delta);
static void     __cdecl reimpl_Tact_DrawWidgets(int32_t *widgets, int32_t count);

/* @va 0x00402470 @name Tact_Init @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Tact_Init(void) {
    CALL_FONT_INIT_DEF();
    reimpl_Tact_InitIconCels();
    G_U32(0x004A4F60u) = 0xFFFFFFFFu;
    G_U32(0x004A5020u) = 0xFFFFFFFFu;
    return 0;
}
AB_WRAP_R0(0x00402470u, Tact_Init, uint32_t)

/* @va 0x00402490 @name Tact_OpenScreen @status VERIFIED_AB */
static void __cdecl reimpl_Tact_OpenScreen(void) {
    G_I32(0x004A5058u) = G_I32(0x0047A98Cu);
    void *cur = G_PTR(0x0047A9A4u);
    G_SET_PTR(0x0045C9DCu, cur);
    G_SET_PTR(0x0045C9E0u, cur);
    reimpl_Tact_RefreshUnitPanel();
    if ((G_U8(0x00472929u) & 0x40u) != 0 && (((uint8_t *)cur)[0x2B] & 0x20u) == 0) {
        CALL_TERM_SWITCH_VIEW(NULL);
    }
    G_I32(0x004604D0u) = 0;
}
AB_WRAP_V0(0x00402490u, Tact_OpenScreen)

/* @va 0x004024E0 @name Tact_RenderOpenTransition @status VERIFIED_AB */
static void __cdecl reimpl_Tact_RenderOpenTransition(void) {
    CALL_HAL_LOCK_SURF(G_U32(0x0045F280u), 0x0049EAE0u);
    G_U32(0x0049CA20u) = G_U32(0x0049EB04u);
    CALL_RASTER_DESC((void *)0x0049CA20u);
    reimpl_Tact_DrawBorderFrame();
    G_I32(0x004A4F58u) = 0;
    G_I32(0x004A5050u) = 0;
    CALL_FONT_SHADE((uint32_t *)0x004604D8u, G_I32(0x004604D0u));
    reimpl_Tact_DrawHeaderText();
    if (G_I32(0x0045A318u) == 4) {
        reimpl_Tact_DrawWidgets((int32_t *)0x0045A428u, 0x1F);
        if (G_I32(0x004604D0u) == 7) {
            CALL_CURSOR_SHOW();
            G_I32(0x0045A31Cu) = 1;
        } else {
            G_I32(0x004604D0u) = G_I32(0x004604D0u) + 1;
        }
    } else {
        G_I32(0x0045A318u) = G_I32(0x0045A318u) + 1;
    }
    CALL_HAL_UNLOCK_SURF(G_U32(0x0045F280u), 0x0049EAE0u);
}
AB_WRAP_V0(0x004024E0u, Tact_RenderOpenTransition)

/* @va 0x00402590 @name Tact_RenderFrame @status VERIFIED_AB */
static void __cdecl reimpl_Tact_RenderFrame(void) {
    CALL_HAL_LOCK_SURF(G_U32(0x0045F280u), 0x0049EAE0u);
    G_U32(0x0049CA20u) = G_U32(0x0049EB04u);
    CALL_RASTER_DESC((void *)0x0049CA20u);
    reimpl_Tact_Update();
    reimpl_Tact_DrawBorderFrame();
    reimpl_Tact_DrawWidgets((int32_t *)0x0045A428u, 0x1F);
    reimpl_Tact_DrawHeaderText();
    CALL_HAL_UNLOCK_SURF(G_U32(0x0045F280u), 0x0049EAE0u);
}
AB_WRAP_V0(0x00402590u, Tact_RenderFrame)

/* @va 0x004025F0 @name Tact_RenderCloseTransition @status VERIFIED_AB */
static void __cdecl reimpl_Tact_RenderCloseTransition(void) {
    CALL_HAL_LOCK_SURF(G_U32(0x0045F280u), 0x0049EAE0u);
    G_U32(0x0049CA20u) = G_U32(0x0049EB04u);
    CALL_RASTER_DESC((void *)0x0049CA20u);
    if (G_I32(0x0045A31Cu) == 2) {
        CALL_HELP_CLOSE();
        G_I32(0x0045A31Cu) = 1;
    }
    CALL_CURSOR_HIDE();
    reimpl_Tact_DrawBorderFrame();
    if (G_I32(0x004604D0u) == 0) {
        if (G_I32(0x0045A318u) == 0) {
            if (G_U8(0x0045D4D4u) == 0) CALL_ORDERS_INIT_ALL();
            G_I32(0x0045A31Cu) = 0;
            int32_t idx = (G_I32(0x00472D44u) > 1) ? 0x67 : 1;
            CALL_VOICE_QUEUE8((void *)(uintptr_t)(0x00478128u + (uint32_t)idx * 0x20u), (void *)2u, 0, 0, 0, 0, 0, 0);
        } else {
            G_I32(0x0045A318u) = G_I32(0x0045A318u) - 1;
        }
    } else {
        G_I32(0x004604D0u) = G_I32(0x004604D0u) - 1;
        CALL_FONT_SHADE((uint32_t *)0x004604D8u, G_I32(0x004604D0u));
        reimpl_Tact_DrawWidgets((int32_t *)0x0045A428u, 0x1F);
        reimpl_Tact_DrawHeaderText();
    }
    CALL_HAL_UNLOCK_SURF(G_U32(0x0045F280u), 0x0049EAE0u);
}
AB_WRAP_V0(0x004025F0u, Tact_RenderCloseTransition)

/* @va 0x004026E0 @name Tact_DrawHeaderText @status VERIFIED_AB */
static void __cdecl reimpl_Tact_DrawHeaderText(void) {
    G_U32(0x0049D58Cu) = 0x0045A6B0u;
    uint32_t arg = ((const uint32_t *)0x004A2E08u)[G_I32(0x004A2DE4u)];
    CALL_FONT_FMT(0, 0, (const uint8_t *)0x0045A408u, arg, (uint32_t *)0x004604D8u);
}
AB_WRAP_V0(0x004026E0u, Tact_DrawHeaderText)

/* @va 0x00402710 @name Tact_RefreshUnitPanel @status VERIFIED_AB */
static void __cdecl reimpl_Tact_RefreshUnitPanel(void) {
    uint32_t unit_va = G_U32(0x0045C9DCu);
    int32_t r_weap = *(const int32_t *)(uintptr_t)(unit_va + 0x20u);
    int32_t l_weap = *(const int32_t *)(uintptr_t)(unit_va + 0x24u);
    G_U8(0x0045A430u) = G_U8(0x0045C7B5u + (uint32_t)r_weap * 0x18u);
    G_U8(0x0045A480u) = 0xFFu;
    G_U8(0x0045A431u) = 0x20u;
    G_U8(0x0045A444u) = 0xFFu;
    G_U8(0x0045A445u) = 0x20u;
    G_U8(0x0045A458u) = G_U8(0x0045C7B5u + (uint32_t)l_weap * 0x18u);
    G_U8(0x0045A459u) = 0x20u;
    G_U8(0x0045A46Cu) = 0xFFu;
    G_U8(0x0045A46Du) = 0x20u;
    int32_t carried = *(const int32_t *)(uintptr_t)(unit_va + 0x2Cu);
    if (carried != -1) {
        uint8_t otype = G_U8(0x00472761u + (uint32_t)carried * 0x28u);
        G_U8(0x0045A480u) = G_U8(0x0045B448u + (uint32_t)otype * 0x1Cu);
    }
    G_U8(0x0045A481u) = 0x20u;
    G_U8(0x0045A494u) = 0xFFu;
    G_U8(0x0045A495u) = ((*(const uint8_t *)(uintptr_t)(unit_va + 0x2Bu)) & 0x80u) ? 0xA9u : 0xA8u;
    if (G_U32(0x0045D6C8u) != 0) G_U8(0x0045A520u) = 0x0Fu;
    G_U8(0x0045A50Cu) = (uint8_t)(((*(const uint32_t *)(uintptr_t)(unit_va + 0x64u) * 0xDEF7u) >> 16) + 0x3Cu);
    G_U8(0x0045A5ACu) = 0xFFu;
    if ((G_U8(0x0045D4DCu) != 0 && (G_U8(0x0047292Au) & 0x20u) == 0) ||
        ((G_U8(0x00472928u) & 1u) != 0 && unit_va == G_U32(0x0045C9E0u))) {
        G_U8(0x0045A5ACu) = 0x0Bu;
    }
    G_U32(0x0045A6B0u) = 0x0047ACD0u + (uint32_t)(*(const uint8_t *)(uintptr_t)(unit_va + 0x32u)) * 10u;
    G_U8(0x0047AE4Cu)  = G_U8(0x0047AE08u + (uint32_t)r_weap);
    G_U8(0x0047AE4Du)  = G_U8(0x0047AE08u + (uint32_t)l_weap);
    G_U8(0x0047AE51u)  = G_U8(0x0047AE08u + (uint32_t)G_U8(0x0045C7BAu + (uint32_t)r_weap * 0x18u));
    G_U8(0x0047AE52u)  = G_U8(0x0047AE08u + (uint32_t)G_U8(0x0045C7BAu + (uint32_t)l_weap * 0x18u));
    G_U32(0x004A505Cu) = 0x0047A9B0u + (uint32_t)G_I32(0x004A5058u) * 0x50u;
    if ((G_U8(0x00472928u) & 1u) != 0) {
        int32_t sq = *(const int32_t *)(uintptr_t)(unit_va + 0x48u);
        G_U32(0x004A505Cu) = ((const uint32_t *)0x0047177Cu)[sq * 2];
    }
    reimpl_Tact_RebuildOrderQueueUI();
    reimpl_Tact_UpdateMeters();
    G_I32(0x004A5044u) = 2;
}
AB_WRAP_V0(0x00402710u, Tact_RefreshUnitPanel)

/* @va 0x004028F0 @name Tact_UpdateMeters @status VERIFIED_AB */
static void __cdecl reimpl_Tact_UpdateMeters(void) {
    uint32_t unit_va = G_U32(0x0045C9DCu);
    int32_t r_weap = *(const int32_t *)(uintptr_t)(unit_va + 0x20u);
    if (G_U8(0x0045C7BBu + (uint32_t)r_weap * 0x18u) == 0) {
        G_U8(0x0045A444u) = 0xFFu;
        for (uint32_t p = 0x0045A5D4u; p < 0x0045A638u; p += 0x14u) G_U8(p) = 0xFFu;
    } else {
        int32_t denom = (int32_t)G_U8(0x0045C7B6u + (uint32_t)r_weap * 0x18u);
        G_U8(0x0045A444u) = (uint8_t)(((*(const int32_t *)(uintptr_t)(unit_va + 0x38u) * 0x1B) / denom) + 0x3C);
        reimpl_Tact_SetWeaponAmmoPips(0x0045A5CCu, r_weap, *(const int32_t *)(uintptr_t)(unit_va + 0x6Cu));
    }

    int32_t l_weap = *(const int32_t *)(uintptr_t)(unit_va + 0x24u);
    if (G_U8(0x0045C7BBu + (uint32_t)l_weap * 0x18u) == 0) {
        G_U8(0x0045A46Cu) = 0xFFu;
        for (uint32_t p = 0x0045A638u; p < 0x0045A69Cu; p += 0x14u) G_U8(p) = 0xFFu;
    } else {
        int32_t denom = (int32_t)G_U8(0x0045C7B6u + (uint32_t)l_weap * 0x18u);
        G_U8(0x0045A46Cu) = (uint8_t)(((*(const int32_t *)(uintptr_t)(unit_va + 0x3Cu) * 0x1B) / denom) + 0x3C);
        reimpl_Tact_SetWeaponAmmoPips(0x0045A630u, l_weap, *(const int32_t *)(uintptr_t)(unit_va + 0x68u));
    }

    int32_t carried = *(const int32_t *)(uintptr_t)(unit_va + 0x2Cu);
    if (carried == -1) G_U8(0x0045A480u) = 0xFFu;
    else G_U8(0x0045A480u) = G_U8(0x0045B448u + (uint32_t)G_U8(0x00472761u + (uint32_t)carried * 0x28u) * 0x1Cu);

    G_U8(0x0045A4E4u) = (uint8_t)(((*(const int32_t *)(uintptr_t)(unit_va + 0x60u) * 0x1B) / 0x7F) + 0x3C);
    uint32_t haz_max = G_U32(0x0045D6C8u);
    if (haz_max != 0) {
        uint32_t haz_cur = G_U32(0x0045D6C4u);
        if (G_U8(0x004A5048u) != 0) G_U8(0x0045A534u) = (uint8_t)((((int32_t)(haz_max - haz_cur) * 0x1B) / (int32_t)haz_max) + 0x3C);
        else                        G_U8(0x0045A534u) = (uint8_t)(((haz_cur * 0x1Bu) / haz_max) + 0x3Cu);
    }
}
AB_WRAP_V0(0x004028F0u, Tact_UpdateMeters)

/* @va 0x00402A70 @name Tact_SetWeaponAmmoPips @status VERIFIED_AB */
static void __cdecl reimpl_Tact_SetWeaponAmmoPips(uint32_t base_va, int32_t weap, int32_t ammo) {
    int8_t icon = -1;
    if      (weap == 2) icon = 0x25;
    else if (weap == 8) icon = 0x26;
    else if (weap == 9) icon = 0x24;
    for (int i = 0; i < 5; ++i, base_va += 0x14u) {
        if (ammo == 0 || icon == -1) {
            G_U8(base_va + 9u) = 0;
            G_U8(base_va + 8u) = 0xFFu;
        } else {
            ammo--;
            G_U8(base_va + 9u) = 0x80u;
            G_U8(base_va + 8u) = (uint8_t)icon;
        }
    }
}
AB_WRAP_V3(0x00402A70u, Tact_SetWeaponAmmoPips, uint32_t, int32_t, int32_t)

/* @va 0x00402AE0 @name Tact_ClearTerminatorHighlights @status VERIFIED_AB */
static void __cdecl reimpl_Tact_ClearTerminatorHighlights(void) {
    for (uint32_t *p = (uint32_t *)0x00472008u; p < (uint32_t *)0x00472738u; p += 0x2E) {
        *p &= 0xFFBFFFFFu;
    }
}
AB_WRAP_V0(0x00402AE0u, Tact_ClearTerminatorHighlights)

/* @va 0x00402B00 @name Tact_ClearObjectHighlights @status VERIFIED_AB */
static void __cdecl reimpl_Tact_ClearObjectHighlights(void) {
    for (uint32_t *p = (uint32_t *)0x00472740u; p < (uint32_t *)0x004728D0u; p += 10) {
        *p &= 0xFFBFFFFFu;
    }
}
AB_WRAP_V0(0x00402B00u, Tact_ClearObjectHighlights)

/* @va 0x00402B20 @name Tact_RebuildOrderQueueUI @status VERIFIED_AB */
static void __cdecl reimpl_Tact_RebuildOrderQueueUI(void) {
    uint8_t slot_off = 0;
    reimpl_Tact_ClearObjectHighlights();
    reimpl_Tact_ClearTerminatorHighlights();
    uint32_t *unit = (uint32_t *)G_PTR(0x0045C9DCu);
    unit[0] |= 0x00400000u;
    for (uint32_t *mk = (uint32_t *)0x0045A328u; mk < (uint32_t *)0x0045A378u; mk += 4) {
        mk[0] &= 0xBFFFFFFFu;
    }
    G_I32(0x004A5040u) = 0x0E;
    for (uint32_t p = 0x0045A548u; p < 0x0045A5ACu; p += 0x14u) G_U8(p) = 0xFFu;
    G_U8(0x004A5055u) = 1u;

    if ((G_U8(0x0045D4DCu) == 0 || (G_U8(0x0047292Au) & 0x20u) != 0) &&
        (unit[10] & 0x20000000u) == 0 &&
        ((G_U8(0x0047292Au) & 0x20u) == 0 || (unit[10] & 0x01000000u) != 0))
    {
        G_U8(0x004A503Cu) = ((((uint8_t *)unit)[0x2B] & 4u) != 0) ? 1u : 0u;
        G_U8(0x0045A40Du) = 0x87u;
        G_U32(0x004A5034u) = unit[1];
        G_U32(0x004A5038u) = unit[2];
        uint32_t *mk  = (uint32_t *)0x0045A328u;
        uint32_t *ord = (uint32_t *)G_PTR(0x004A505Cu);
        G_I32(0x004A5060u) = 0;
        int32_t txt_i = 0x0B;
        uint8_t *wid = (uint8_t *)0x0045A548u;

        while (G_U8(0x004A5055u) != 0) {
            uint32_t oid = ord[0];
            if (oid == 0) break;
            if ((G_U8(0x0047AE18u + oid) & 1u) != 0) {
                G_U32(0x004A5034u) = ord[1];
                G_U32(0x004A5038u) = ord[2];
            }
            G_U8(0x0045A408u + (uint32_t)txt_i) = 0x3Au;
            G_U8(0x0045A409u + (uint32_t)txt_i) = 0x0Du;
            G_U8(0x0045A40Au + (uint32_t)txt_i) = 0x0Du;

            switch (G_U8(0x0047AE48u + oid)) {
            case 1: case 2: case 3: case 4:
                mk[0] |= 0xC0000000u; mk[1] = ord[1]; mk[2] = ord[2];
                break;
            case 5: {
                mk[0] |= 0xC0000000u;
                const uint32_t *tu = (const uint32_t *)(uintptr_t)(0x00471F50u + ord[1] * 0xB8u);
                mk[1] = tu[1]; mk[2] = tu[2];
                break;
            }
            case 6:
                if (ord[1] < 10u) {
                    mk[0] |= 0xC0000000u;
                    const uint32_t *ob = (const uint32_t *)(uintptr_t)(0x00472740u + ord[1] * 0x28u);
                    mk[1] = ob[1]; mk[2] = ob[2];
                }
                break;
            }

            if (oid == 0x0Fu) G_U8(0x004A503Cu) = (G_U8(0x004A503Cu) == 0) ? 1u : 0u;
            int32_t ic = (int8_t)G_U8(0x0047AE30u + oid);
            uint8_t fl = (G_U8(0x004A503Cu) == 0) ? 0x84u : 0x80u;
            if (ic == -2 || ic == -4) {
                uint32_t w = unit[8];
                if (ic == -4) { fl |= 8u; w = G_U8(0x0045C7BAu + w * 0x18u); }
                ic = G_U8(0x0045C7B5u + w * 0x18u);
            }
            if (ic == -3 || ic == -5) {
                uint32_t w = unit[9];
                if (ic == -5) { fl |= 8u; w = G_U8(0x0045C7BAu + w * 0x18u); }
                ic = G_U8(0x0045C7B5u + w * 0x18u);
            }
            wid[0] = (uint8_t)ic;
            wid[1] = fl;
            wid[2] = slot_off;
            ord += 4; mk += 4;
            int32_t next_txt = txt_i + 4;
            G_I32(0x004A5040u) = G_I32(0x004A5040u) + 1;
            slot_off = (uint8_t)(slot_off + 4u);
            G_I32(0x004A5060u) = G_I32(0x004A5060u) + 1;
            if (mk == (uint32_t *)0x0045A378u) G_U8(0x004A5055u) = 0;
            if (G_U8(0x004A5055u) == 0) { txt_i = next_txt; break; }
            if ((G_U8(0x0047AE18u + oid) & 2u) != 0) {
                G_U8(0x0045A40Au + (uint32_t)txt_i) = 0;
                G_U8(0x004A5055u) = 0;
            }
            txt_i = next_txt;
            wid += 0x14;
        }
        if ((G_U8(0x00472928u) & 1u) != 0 && G_U8(0x004A5055u) != 0) {
            G_U8(0x0045A406u + (uint32_t)txt_i) = 0;
            G_U8(0x004A5055u) = 0;
        }
        if (G_U8(0x004A5055u) != 0) {
            G_U8(0x0045A408u + (uint32_t)txt_i) = 0x3Eu;
            G_U8(0x0045A409u + (uint32_t)txt_i) = 0;
            G_U8(0x0045A431u + (uint32_t)G_I32(0x004A5040u) * 0x14u) = 3u;
        }
    } else {
        G_U8(0x004A5055u) = 0;
        G_U8(0x0045A40Du) = 0;
    }
}
AB_WRAP_V0(0x00402B20u, Tact_RebuildOrderQueueUI)

/* @va 0x00402E40 @name Tact_DrawBorderFrame @status VERIFIED_AB */
static void __cdecl reimpl_Tact_DrawBorderFrame(void) {
    static const int32_t quads[4][8] = {
        { 0x017, 0x012, 0x06E, 0x012, 0x06E, 0x064, 0x017, 0x064 },
        { 0x017, 0x0DE, 0x06E, 0x0DE, 0x06E, 0x08C, 0x017, 0x08C },
        { 0x129, 0x012, 0x0D2, 0x012, 0x0D2, 0x064, 0x129, 0x064 },
        { 0x129, 0x0DE, 0x0D2, 0x0DE, 0x0D2, 0x08C, 0x129, 0x08C }
    };
    uint32_t cel_va = G_U32(0x00483E80u);
    CALL_CEL_BLEND_TRANS(cel_va);
    CALL_CEL_SHADE8(cel_va, G_I32(0x0045A318u));
    for (int i = 0; i < 4; ++i) {
        CALL_MAP_QUAD_INT((int32_t *)(uintptr_t)cel_va, quads[i]);
        CALL_DRAW_CEL((uint32_t *)(uintptr_t)cel_va, 0, 0);
    }
}
AB_WRAP_V0(0x00402E40u, Tact_DrawBorderFrame)

/* @va 0x00402F70 @name Tact_Update @status VERIFIED_AB */
static void __cdecl reimpl_Tact_Update(void) {
    if (G_I32(0x0045A31Cu) == 2 && (uint8_t)CALL_HELP_IS_OPEN() == 0) G_I32(0x0045A31Cu) = 1;
    if (G_I32(0x0045D4C4u) == 0) reimpl_Tact_UpdateMeters();

    int32_t mx = G_I32(0x0045A8DCu) >> 16;
    int32_t my = G_I32(0x0045A8E0u) >> 16;
    int32_t *hovered = NULL;
    for (int32_t *w = (int32_t *)0x0045A428u; w < (int32_t *)0x0045A694u; w += 5) {
        if (((int8_t *)w)[8] != -1 && (((uint8_t *)w)[9] & 0x80u) != 0) {
            uint8_t fl = ((uint8_t *)w)[9] & 0xBFu;
            ((uint8_t *)w)[9] = fl;
            if (w[0] <= mx && mx <= w[0] + 0x20 && w[1] <= my && my <= w[1] + 0x0E) {
                ((uint8_t *)w)[9] = fl | 0x40u;
                hovered = w;
            }
        }
    }

    if (G_U8(0x004A5055u) != 0) {
        int32_t widx = G_I32(0x004A5040u);
        if (hovered == NULL) {
            G_U8(0x0045A431u + (uint32_t)widx * 0x14u) = (uint8_t)(reimpl_Tact_GetOrderIconFlags(G_I32(0x004A5044u)) | 0x40u);
            G_U8(0x0045A430u + (uint32_t)widx * 0x14u) = (uint8_t)reimpl_Tact_GetOrderIconId(G_I32(0x004A5044u));
        } else {
            G_U8(0x0045A430u + (uint32_t)widx * 0x14u) = 0xFFu;
        }
        if (G_U8(0x004A5055u) != 0) {
            while ((uint8_t)reimpl_Tact_IsOrderAvailable(G_I32(0x004A5040u), G_I32(0x004A5044u), G_I32(0x004A5060u)) == 0) {
                G_I32(0x004A5044u) = G_I32(0x004A5044u) + 1;
                if (G_I32(0x004A5044u) == 0x11) G_I32(0x004A5044u) = 1;
            }
        }
    }

    uint32_t inp = G_U32(0x004734B8u);
    int can_act = (G_U8(0x0045D4DCu) == 0 || (G_U8(0x0047292Au) & 0x20u) != 0);
    if ((inp & 2u) != 0 && can_act) {
        CALL_INPUT_CLEAR();
        if (G_I32(0x0045A31Cu) == 2) { CALL_HELP_CLOSE(); G_I32(0x0045A31Cu) = 1; }
        if (hovered == NULL) {
            if (G_U8(0x004A5055u) != 0) {
                if ((G_U32(0x004734B8u) & 0x100u) == 0) G_I32(0x004A5050u) = G_I32(0x004A5050u) + 1;
                else                                     G_I32(0x004A5050u) = G_I32(0x004A5050u) - 1;
            }
        } else if (hovered[4] != 0) {
            ((fn_widget_cb_t)SH_FN((uint32_t)hovered[4]))(hovered);
        }
    }

    while (G_I32(0x004A5050u) != 0) {
        ((uint32_t *)0x0045A328u)[G_I32(0x004A5060u) * 4] &= 0xBFFFFFFFu;
        if (G_I32(0x004A5050u) < 0) {
            do {
                G_I32(0x004A5044u) = G_I32(0x004A5044u) - 1;
                if (G_I32(0x004A5044u) == 0) G_I32(0x004A5044u) = 0x10;
            } while ((uint8_t)reimpl_Tact_IsOrderAvailable(G_I32(0x004A5040u), G_I32(0x004A5044u), G_I32(0x004A5060u)) == 0);
            G_I32(0x004A5050u) = G_I32(0x004A5050u) + 1;
        } else {
            do {
                G_I32(0x004A5044u) = G_I32(0x004A5044u) + 1;
                if (G_I32(0x004A5044u) == 0x11) G_I32(0x004A5044u) = 1;
            } while ((uint8_t)reimpl_Tact_IsOrderAvailable(G_I32(0x004A5040u), G_I32(0x004A5044u), G_I32(0x004A5060u)) == 0);
            G_I32(0x004A5050u) = G_I32(0x004A5050u) - 1;
        }
        CALL_SFX_CLICK(0x200);
    }

    int32_t cx = G_I32(0x0045A8DCu), cy = G_I32(0x0045A8E0u);
    if ((G_U32(0x004734B8u) & 1u) != 0 && can_act) { cx = G_I32(0x0049EC28u); cy = G_I32(0x0049EC2Cu); }
    CALL_SCR_TO_WORLD(cx, cy);

    if (G_U8(0x004A5055u) != 0) {
        uint32_t *mk = (uint32_t *)0x0045A328u + G_I32(0x004A5060u) * 4;
        switch (G_U8(0x0047AE48u + (uint32_t)G_I32(0x004A5044u))) {
        case 1: case 4: CALL_PLACE_MARKER(mk, (void *)SH_FN(0x00403C80u)); break;
        case 2:         CALL_PLACE_MARKER(mk, (void *)SH_FN(0x00403D20u)); break;
        case 3:         CALL_PLACE_MARKER(mk, (void *)SH_FN(0x00403D10u)); break;
        case 5: {
            reimpl_Tact_ClearTerminatorHighlights();
            uint32_t *tu = CALL_HIT_TERM((uint32_t *)G_PTR(0x0045C9DCu));
            if (!tu) tu = (uint32_t *)G_PTR(0x0045C9DCu);
            tu[0] |= 0x00400000u;
            break;
        }
        case 6: {
            reimpl_Tact_ClearObjectHighlights();
            uint32_t *ob = CALL_HIT_OBJ();
            if (ob) ob[0] |= 0x00400000u;
            break;
        }
        }
    }

    if ((G_U32(0x004734B8u) & 1u) != 0 && can_act) {
        G_U8(0x004A5054u)  = 0;
        G_I32(0x004A504Cu) = -0x1000;
        if (G_I32(0x0045A31Cu) == 2) { CALL_HELP_CLOSE(); G_I32(0x0045A31Cu) = 1; }
        CALL_INPUT_CLEAR();
        if (hovered == NULL) {
            if ((G_U32(0x004734B8u) & 0x180u) != 0) {
                reimpl_Tact_BuildOrderPacket(1);
                if (G_U8(0x0045D4D4u) == 0) reimpl_Tact_ApplyPendingOrder((int32_t *)0x004A4F60u);
            } else if (G_U8(0x004A5055u) != 0) {
                reimpl_Tact_BuildOrderPacket(2);
                if (G_U8(0x0045D4D4u) == 0) reimpl_Tact_ApplyPendingOrder((int32_t *)0x004A4F60u);
            }
        } else if (hovered[3] != 0) {
            ((fn_widget_cb_t)SH_FN((uint32_t)hovered[3]))(hovered);
            G_I32(0x004A504Cu) = 0;
        }
        CALL_SFX_CLICK(G_I32(0x004A504Cu));
    }

    if ((G_U32(0x004734B8u) & 4u) != 0 && can_act) {
        if (G_I32(0x0045A31Cu) == 2) { CALL_HELP_CLOSE(); G_I32(0x0045A31Cu) = 1; }
        CALL_INPUT_CLEAR();
        if ((G_U32(0x004734B8u) & 0x100u) == 0) {
            if ((G_U32(0x004734B8u) & 0x80u) == 0) G_I32(0x004A4F58u) = G_I32(0x004A4F58u) + 1;
            else                                    G_I32(0x004A4F58u) = G_I32(0x004A4F58u) - 1;
        } else {
            uint32_t *tu = CALL_HIT_TERM((uint32_t *)G_PTR(0x0045C9DCu));
            if (!tu) {
                CALL_SFX_CLICK(-0x1000);
                G_I32(0x004A4F58u) = 0;
            } else {
                CALL_SFX_CLICK(0x400);
                G_I32(0x004A4F58u) = 0;
                G_I32(0x004A5058u) = (int32_t)((uint8_t *)tu)[0x86];
                G_SET_PTR(0x0045C9DCu, tu);
                void *vb = CALL_TERM_VOICE_BANK(tu);
                CALL_VOICE_QUEUE9((void *)0x00478848u, 0, (uint32_t)(uintptr_t)tu, (uint32_t)(uintptr_t)tu, 0, 0, vb, 0, 0);
                reimpl_Tact_RefreshUnitPanel();
            }
        }
    } else if (G_I32(0x004A4F58u) == 0) {
        if ((*(uint32_t *)G_PTR(0x0045C9DCu) & 0x00800000u) != 0) G_I32(0x004A4F58u) = 1;
    }

    if (G_I32(0x004A4F58u) != 0) {
        if (G_I32(0x004A4F58u) < 0) {
            do { reimpl_Tact_CycleSelectedUnit(-1); G_I32(0x004A4F58u) = G_I32(0x004A4F58u) + 1; } while (G_I32(0x004A4F58u) != 0);
        } else {
            while (G_I32(0x004A4F58u) != 0) { reimpl_Tact_CycleSelectedUnit(1); G_I32(0x004A4F58u) = G_I32(0x004A4F58u) - 1; }
        }
        CALL_SCANNER_FOCUS(G_PTR(0x0045C9DCu));
        CALL_SFX_CLICK(0x400);
    }
}
AB_WRAP_V0(0x00402F70u, Tact_Update)

/* @va 0x00403530 @name Tact_ClearOrderSlot @status VERIFIED_AB */
static void __cdecl reimpl_Tact_ClearOrderSlot(uint32_t q_va, int32_t slot) {
    int32_t *o = (int32_t *)(uintptr_t)(q_va + (uint32_t)slot * 0x10u);
    if (o[0] == 0x0B && (slot == 0 || o[-4] != 0x0D)) {
        ((uint32_t *)0x00472740u)[o[1] * 10] &= 0xFFFFDFFFu;
    }
    o[0] = 0; o[1] = 0; o[2] = 0; o[3] = 0;
}
AB_WRAP_V2(0x00403530u, Tact_ClearOrderSlot, uint32_t, int32_t)

/* @va 0x00403570 @name Tact_ApplyPendingOrder @status VERIFIED_AB */
static void __cdecl reimpl_Tact_ApplyPendingOrder(int32_t *pkt) {
    int32_t tidx = pkt[0];
    if (tidx == -1) return;
    int added = 0;
    int32_t cnt = 5;
    uint32_t *unit = (uint32_t *)0x00472008u + tidx * 0x2E;
    int32_t  *q    = (int32_t  *)0x0047A9B0u + tidx * 0x14;
    int32_t  *p    = q + 0x10;
    do {
        if (p[0] != 0) break;
        p -= 4;
        cnt--;
    } while (cnt != 0);

    if (pkt[1] < 0) {
        if (cnt != 0) cnt--;
        reimpl_Tact_ClearOrderSlot((uint32_t)(uintptr_t)q, cnt);
    } else if (cnt < 5) {
        int32_t *dst = q + cnt * 4;
        dst[0] = pkt[1]; dst[1] = pkt[2]; dst[2] = pkt[3]; dst[3] = pkt[4];
        added = 1;
    }
    unit[0] |= 0x00060000u;
    if (G_I32(0x0045A31Cu) == 1 && G_PTR(0x0045C9DCu) == unit) {
        reimpl_Tact_RebuildOrderQueueUI();
        if (added) {
            uint32_t qv = G_U32(0x004A505Cu);
            CALL_SCRIPT_ANNOUNCE((uint32_t)(uintptr_t)unit, (int32_t *)(uintptr_t)(qv + (uint32_t)cnt * 0x10u), (int32_t *)(uintptr_t)qv, 0, 1, NULL, 0u);
        }
    }
    if (cnt == 0 && added) CALL_ORDERS_BEGIN(unit, q, 0);
}
AB_WRAP_V1(0x00403570u, Tact_ApplyPendingOrder, int32_t *)

/* @va 0x00403660 @name Tact_BuildOrderPacket @status VERIFIED_AB */
static void __cdecl reimpl_Tact_BuildOrderPacket(int32_t mode) {
    G_U8(0x004A5054u)  = 0;
    G_I32(0x004A504Cu) = -0x1000;
    if (mode == 1) {
        G_I32(0x004A4F64u) = -1;
        G_I32(0x004A504Cu) = -0x800;
        G_U8(0x004A5054u)  = 1u;
    } else if (mode == 2) {
        int32_t oid = G_I32(0x004A5044u);
        int32_t q   = G_I32(0x004A5060u);
        int ok = 0;
        switch ((int8_t)G_U8(0x0047AE48u + (uint32_t)oid)) {
        case 0:
            G_I32(0x004A504Cu) = 0;
            G_I32(0x004A4F64u) = oid;
            ok = 1;
            break;
        case 1: case 3: case 4:
            if ((G_U8(0x0045A32Bu + (uint32_t)q * 0x10u) & 0x40u) != 0) {
                G_U32(0x004A4F68u) = ((const uint32_t *)0x0045A32Cu)[q * 4];
                G_U32(0x004A4F6Cu) = ((const uint32_t *)0x0045A330u)[q * 4];
                G_I32(0x004A4F64u) = oid;
                G_U32(0x004A4F70u) = reimpl_Tact_GetOrderIconFlags(oid);
                G_I32(0x004A504Cu) = 0;
                ok = 1;
            }
            break;
        case 2:
            if ((((const uint32_t *)0x0045A328u)[q * 4] & 0x40000000u) != 0) {
                G_U32(0x004A4F68u) = ((const uint32_t *)0x0045A32Cu)[q * 4];
                G_U32(0x004A4F6Cu) = ((const uint32_t *)0x0045A330u)[q * 4];
                G_U32(0x004A4F70u) = ((const uint32_t *)0x0045A328u)[q * 4] & 0xC0u;
                G_I32(0x004A4F64u) = oid;
                G_I32(0x004A504Cu) = 0;
                ok = 1;
            }
            break;
        case 5: {
            uint32_t *tu = CALL_HIT_TERM((uint32_t *)G_PTR(0x0045C9DCu));
            if (tu != NULL) {
                G_I32(0x004A4F64u) = oid;
                G_U32(0x004A4F68u) = (uint32_t)((uint8_t *)tu)[0x86] + 1u;
                G_SET_PTR(0x004A4F6Cu, tu);
                G_U32(0x004A4F70u) = reimpl_Tact_GetOrderIconFlags(oid);
                G_I32(0x004A504Cu) = 0;
                ok = 1;
            }
            break;
        }
        case 6: {
            uint32_t *ob = CALL_HIT_OBJ();
            if (ob != NULL || (q != 0 && *(const int32_t *)(uintptr_t)(G_U32(0x004A505Cu) + (uint32_t)q * 0x10u - 0x10u) == 0x0D && oid == 0x0B)) {
                G_I32(0x004A4F64u) = oid;
                if (!ob) {
                    G_I32(0x004A4F68u) = 0x0B;
                } else {
                    G_I32(0x004A4F68u) = (int32_t)((uintptr_t)ob - 0x00472740u) / 0x28;
                    ob[0] |= 0x2000u;
                }
                G_U32(0x004A4F6Cu) = 0;
                G_U32(0x004A4F70u) = reimpl_Tact_GetOrderIconFlags(oid);
                G_I32(0x004A504Cu) = 0;
                ok = 1;
            }
            break;
        }
        }
        if (ok) G_U8(0x004A5054u) = 1u;
    }
    G_U32(0x004A4F60u) = (G_U8(0x004A5054u) == 0) ? 0xFFFFFFFFu : G_U32(0x004A5058u);
}
AB_WRAP_V1(0x00403660u, Tact_BuildOrderPacket, int32_t)

/* @va 0x004038A0 @name Tact_GetOrderIconFlags @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Tact_GetOrderIconFlags(int32_t ord) {
    uint32_t fl = (G_U8(0x004A503Cu) == 0) ? 4u : 0u;
    if (ord > 8) {
        if (ord < 0x0B) return fl | 8u;
        if (ord == 0x0F) fl ^= 4u;
    }
    return fl;
}
AB_WRAP_R1(0x004038A0u, Tact_GetOrderIconFlags, uint32_t, int32_t)

/* @va 0x004038D0 @name Tact_IsOrderAvailable @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Tact_IsOrderAvailable(int32_t wid_idx, int32_t ord, int32_t q_idx) {
    uint32_t unit_va = G_U32(0x0045C9DCu);
    switch (ord) {
    case 1: return 0;
    case 4: {
        uint32_t w = *(const uint32_t *)(uintptr_t)(unit_va + 0x20u);
        if ((G_U8(0x0045C7A8u + w * 0x18u) & 2u) == 0) return 0;
        break;
    }
    case 5: {
        uint32_t w = *(const uint32_t *)(uintptr_t)(unit_va + 0x24u);
        if ((G_U8(0x0045C7A8u + w * 0x18u) & 2u) == 0) return 0;
        break;
    }
    case 9: {
        uint32_t w = G_U8(0x0045C7BAu + *(const uint32_t *)(uintptr_t)(unit_va + 0x20u) * 0x18u);
        if ((G_U8(0x0045C7A8u + w * 0x18u) & 2u) == 0) return 0;
        break;
    }
    case 10: {
        uint32_t w = G_U8(0x0045C7BAu + *(const uint32_t *)(uintptr_t)(unit_va + 0x24u) * 0x18u);
        if ((G_U8(0x0045C7A8u + w * 0x18u) & 2u) == 0) return 0;
        break;
    }
    case 0x0B: {
        uint32_t lw = *(const uint32_t *)(uintptr_t)(unit_va + 0x24u);
        if (lw != 0 && lw != 9u) return 0;
        if ((uint8_t)CALL_OBJ_ANY_WO_FLAGS(0x00802100u) == 0) return 0;
        if (reimpl_Tact_WillUnitHoldObject(unit_va, q_idx) != 0) return 0;
        break;
    }
    case 0x0C: {
        uint32_t lw = *(const uint32_t *)(uintptr_t)(unit_va + 0x24u);
        if (lw != 0 && lw != 9u) return 0;
        if (reimpl_Tact_WillUnitHoldObject(unit_va, q_idx) == 0) return 0;
        break;
    }
    case 0x0D:
        if ((uint8_t)CALL_OBJ_ANY_WO_FLAGS(0x40802100u) == 0) return 0;
        break;
    case 0x0E:
        if (G_I32(0x00472D44u) < 2) return 0;
        break;
    case 0x10:
        return 0;
    }
    G_U8(0x0045A430u + (uint32_t)wid_idx * 0x14u) = (uint8_t)reimpl_Tact_GetOrderIconId(ord);
    return 1;
}
AB_WRAP_R3(0x004038D0u, Tact_IsOrderAvailable, uint32_t, int32_t, int32_t, int32_t)

/* @va 0x00403A30 @name Tact_WillUnitHoldObject @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Tact_WillUnitHoldObject(uint32_t unit_va, int32_t q_idx) {
    uint32_t hold = (*(const int32_t *)(uintptr_t)(G_U32(0x0045C9DCu) + 0x2Cu) != -1) ? 1u : 0u;
    if (q_idx > 0) {
        const int32_t *o = (const int32_t *)0x0047A9B0u + (uint32_t)(*(const uint8_t *)(uintptr_t)(unit_va + 0x86u)) * 0x14u;
        for (int32_t i = 0; i < q_idx; ++i, o += 4) {
            if (o[0] == 0x0B) hold ^= 1u;
            if (o[0] == 0x0C) hold ^= 1u;
        }
    }
    return hold;
}
AB_WRAP_R2(0x00403A30u, Tact_WillUnitHoldObject, uint32_t, uint32_t, int32_t)

/* @va 0x00403A80 @name Tact_GetOrderIconId @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Tact_GetOrderIconId(int32_t ord) {
    uint32_t unit_va = G_U32(0x0045C9DCu);
    int32_t ic = (int8_t)G_U8(0x0047AE30u + (uint32_t)ord);
    if (ic == -2) return G_U8(0x0045C7B5u + *(const uint32_t *)(uintptr_t)(unit_va + 0x20u) * 0x18u);
    if (ic == -4) return G_U8(0x0045C7B5u + (uint32_t)G_U8(0x0045C7BAu + *(const uint32_t *)(uintptr_t)(unit_va + 0x20u) * 0x18u) * 0x18u);
    if (ic == -3) return G_U8(0x0045C7B5u + *(const uint32_t *)(uintptr_t)(unit_va + 0x24u) * 0x18u);
    if (ic == -5) return G_U8(0x0045C7B5u + (uint32_t)G_U8(0x0045C7BAu + *(const uint32_t *)(uintptr_t)(unit_va + 0x24u) * 0x18u) * 0x18u);
    return (uint32_t)ic;
}
AB_WRAP_R1(0x00403A80u, Tact_GetOrderIconId, uint32_t, int32_t)

/* @va 0x00403B10 @name Tact_CycleSelectedUnit @status VERIFIED_AB */
static void __cdecl reimpl_Tact_CycleSelectedUnit(int32_t delta) {
    int32_t tries = 0;
    G_SET_PTR(0x0045C9DCu, (uint32_t *)0x00472008u + G_I32(0x004A5058u) * 0x2E);
    uint32_t cur = G_U32(0x004A5058u);
    do {
        cur = (uint32_t)((int32_t)cur + delta);
        if (cur > 9u) cur = (delta < 1) ? 9u : 0u;
    } while ((((const uint32_t *)0x00472008u)[cur * 0x2Eu] & 0xC0000000u) != 0xC0000000u && ++tries < 10);
    G_U32(0x004A5064u) = cur;
    if (cur != G_U32(0x004A5058u)) {
        uint32_t *u = (uint32_t *)0x00472008u + cur * 0x2Eu;
        G_SET_PTR(0x0045C9DCu, u);
        G_U32(0x004A5058u) = cur;
        void *vb = CALL_TERM_VOICE_BANK(u);
        CALL_VOICE_QUEUE9((void *)0x00478848u, 0, (uint32_t)(uintptr_t)u, (uint32_t)(uintptr_t)u, 0, 0, vb, 0, 0);
    }
    reimpl_Tact_RefreshUnitPanel();
}
AB_WRAP_V1(0x00403B10u, Tact_CycleSelectedUnit, int32_t)

/* @va 0x00403BC0 @name Tact_DrawWidgets @status VERIFIED_AB */
static void __cdecl reimpl_Tact_DrawWidgets(int32_t *widgets, int32_t count) {
    int32_t *end = widgets + count * 5;
    for (int32_t *w = widgets; w < end; w += 5) {
        uint8_t id = ((const uint8_t *)w)[8];
        if (id == 0xFFu) continue;
        int32_t shade = G_I32(0x004604D0u);
        if ((((const uint8_t *)w)[9] & 0x20u) == 0 && G_I32(0x004A4F58u) != 0) shade = 7;
        if (id < 0x3Cu) {
            uint32_t *sheet;
            int32_t  *wp;
            uint32_t  idx = id;
            if (id < 0x1Eu) {
                sheet = (uint32_t *)0x0045B048u;
                wp    = w;
                if ((((const uint8_t *)w)[9] & 0x40u) != 0) {
                    uint32_t t = G_U32(0x0047A994u) & 7u;
                    shade = (t < 4u) ? (int32_t)(7u - t) : (int32_t)t;
                }
            } else {
                idx   = id - 0x1Eu;
                sheet = (uint32_t *)0x0045B080u;
                wp    = NULL;
            }
            reimpl_Tact_DrawIcon(w[0], w[1], (int32_t)idx, sheet, shade, wp);
        } else {
            reimpl_Tact_DrawMeterBar(w[0], w[1], (int32_t)(id - 0x3Cu), shade);
        }
    }
}
AB_WRAP_V2(0x00403BC0u, Tact_DrawWidgets, int32_t *, int32_t)

/* @va 0x00403CB0 @name Tact_ValidateTileNoOtherUnit @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Tact_ValidateTileNoOtherUnit(const uint32_t *mk) {
    uint32_t tile = CALL_GRID_READ((const void *)(uintptr_t)mk[3], (int32_t)mk[1] >> 16, (int32_t)mk[2] >> 16);
    if ((tile & 0x00080000u) == 0) return 0;
    uint32_t *u = CALL_TERM_AT_TILE(mk[3]);
    if (u == (uint32_t *)G_PTR(0x0045C9DCu)) return 0;
    return (CALL_TERM_NEXT_TILE(mk[3], (uint32_t)(uintptr_t)u) == NULL) ? 1u : 0u;
}
AB_WRAP_R1(0x00403CB0u, Tact_ValidateTileNoOtherUnit, uint32_t, const uint32_t *)

/* @va 0x00403EB0 @name Tact_OpenHelpOverlay @status VERIFIED_AB */
static void __cdecl reimpl_Tact_OpenHelpOverlay(void) {
    if (G_I32(0x0045A31Cu) == 2) { CALL_HELP_CLOSE(); CALL_HELP_OPEN(6); return; }
    G_I32(0x0045A31Cu) = 2;
    CALL_HELP_OPEN(6);
}
AB_WRAP_V0(0x00403EB0u, Tact_OpenHelpOverlay)

/* @va 0x00405170 @name Tact_InitIconCels @status VERIFIED_AB */
static void __cdecl reimpl_Tact_InitIconCels(void) {
    reimpl_Tact_InitIconSheet((uint32_t *)0x0045B048u);
    reimpl_Tact_InitIconSheet((uint32_t *)0x0045B080u);
    CALL_CEL_BLEND_TRANS(G_U32(0x00483EA0u));
    CALL_CEL_BLEND_TRANS(G_U32(0x00483ECCu));
}
AB_WRAP_V0(0x00405170u, Tact_InitIconCels)

/* @va 0x004051B0 @name Tact_InitIconSheet @status VERIFIED_AB */
static void __cdecl reimpl_Tact_InitIconSheet(uint32_t *sheet) {
    sheet[1] = *(uint32_t *)(uintptr_t)(sheet[0] + 0x24u);
    CALL_CEL_SETW(sheet[0], (int32_t)sheet[3]);
    CALL_CEL_BLEND_TRANS(sheet[0]);
}
AB_WRAP_V1(0x004051B0u, Tact_InitIconSheet, uint32_t *)

/* @va 0x004051E0 @name Tact_DrawIcon @status VERIFIED_AB */
static void __cdecl reimpl_Tact_DrawIcon(int32_t x, int32_t y, int32_t idx, uint32_t *sheet, int32_t shade, int32_t *widget) {
    uint32_t cel_va = sheet[0];
    CALL_CEL_SETPIX(cel_va, sheet[2] * (uint32_t)idx + sheet[1], 0);
    if (widget == NULL) {
        CALL_CEL_SHADE8(cel_va, shade);
    } else {
        CALL_CEL_COPYSHADE(cel_va, shade);
        uint8_t fl = ((const uint8_t *)widget)[9];
        reimpl_Tact_SetIconPaletteColors((uint32_t *)0x0045B048u,
            (int8_t)(fl & 4u), (int8_t)(fl & 1u), (int8_t)(fl & 8u), (int8_t)(fl & 2u));
    }
    CALL_CEL_SETPOS((int32_t *)(uintptr_t)cel_va, x, y);
    CALL_DRAW_CEL((uint32_t *)(uintptr_t)cel_va, 2, 0);
}
AB_WRAP_V6(0x004051E0u, Tact_DrawIcon, int32_t, int32_t, int32_t, uint32_t *, int32_t, int32_t *)

/* @va 0x00405270 @name Tact_DrawMeterBar @status VERIFIED_AB */
static void __cdecl reimpl_Tact_DrawMeterBar(int32_t x, int32_t y, int32_t val, int32_t shade) {
    uint32_t bg = G_U32(0x00483EA0u);
    CALL_CEL_SHADE8(bg, shade);
    CALL_CEL_SETPOS((int32_t *)(uintptr_t)bg, x, y);
    CALL_DRAW_CEL((uint32_t *)(uintptr_t)bg, 2, 0);
    if (val > 0) {
        if (val > 0x1B) val = 0x1B;
        uint32_t fg = G_U32(0x00483ECCu);
        CALL_CEL_SHADE8(fg, shade);
        CALL_CEL_SETPOS((int32_t *)(uintptr_t)fg, x + (0x1B - val) + 3, y + 2);
        CALL_CEL_SETW(fg, val);
        CALL_DRAW_CEL((uint32_t *)(uintptr_t)fg, 2, 0);
    }
}
AB_WRAP_V4(0x00405270u, Tact_DrawMeterBar, int32_t, int32_t, int32_t, int32_t)

/* @va 0x00405330 @name Tact_SetIconPaletteColors @status VERIFIED_AB */
static void __cdecl reimpl_Tact_SetIconPaletteColors(uint32_t *sheet, int8_t c0, int8_t c1, int8_t c2, int8_t c3) {
    const uint8_t *b = (const uint8_t *)sheet;
    uint8_t v0 = b[0x1E], v1 = b[0x26];
    if (c0 != 0) {
        if (c1 == 0) { v0 = b[0x1D]; v1 = b[0x25]; }
        else         { v0 = b[0x1C]; v1 = b[0x24]; }
    }
    CALL_CEL_PLUT(sheet[0], (int32_t)sheet[6], v0);
    CALL_CEL_PLUT(sheet[0], (int32_t)sheet[8], v1);

    v0 = b[0x2E]; v1 = b[0x36];
    if (c2 != 0) {
        if (c3 == 0) { v0 = b[0x2D]; v1 = b[0x35]; }
        else         { v0 = b[0x2C]; v1 = b[0x34]; }
    }
    CALL_CEL_PLUT(sheet[0], (int32_t)sheet[10], v0);
    CALL_CEL_PLUT(sheet[0], (int32_t)sheet[12], v1);
}
AB_WRAP_V5(0x00405330u, Tact_SetIconPaletteColors, uint32_t *, int8_t, int8_t, int8_t, int8_t)

/* =========================================================================
 * @va 0x00403DC0 @name Tact_WidgetCb_ToggleGuard @status REIMPL
 * File offset 0x000031C0 (unlisted .data callback in 0x0045A428 widget table).
 * ========================================================================= */
static void __cdecl reimpl_Tact_WidgetCb_ToggleGuard(int32_t *widget) {
    ((uint8_t *)widget)[9] ^= 2u;
    uint32_t *term = (uint32_t *)G_PTR(0x0045C9DCu);
    term[10] ^= 0x80000000u;
}
AB_WRAP_V1(0x00403DC0u, Tact_WidgetCb_ToggleGuard, int32_t *)

/* =========================================================================
 * @va 0x00403DE0 @name Tact_WidgetCb_ToggleOrderBit0 @status REIMPL
 * File offset 0x000031E0 (unlisted .data callback for order slot left-click).
 * ========================================================================= */
static void __cdecl reimpl_Tact_WidgetCb_ToggleOrderBit0(int32_t *widget) {
    uint8_t *w = (uint8_t *)widget;
    uint8_t fl = w[9];
    if ((fl & 4u) != 0) {
        w[9] = (uint8_t)(fl ^ 1u);
        uint32_t idx = w[10];
        uint32_t *ord = (uint32_t *)G_PTR(0x004A505Cu);
        ord[3u + idx] ^= 1u;
    }
}
AB_WRAP_V1(0x00403DE0u, Tact_WidgetCb_ToggleOrderBit0, int32_t *)

/* =========================================================================
 * @va 0x00403E10 @name Tact_WidgetCb_ToggleOrderBit1 @status REIMPL
 * File offset 0x00003210 (unlisted .data callback for order slot right-click).
 * ========================================================================= */
static void __cdecl reimpl_Tact_WidgetCb_ToggleOrderBit1(int32_t *widget) {
    uint8_t *w = (uint8_t *)widget;
    if (w[8] == 5u) return;
    uint8_t fl = w[9];
    if ((fl & 8u) != 0) {
        w[9] = (uint8_t)(fl ^ 2u);
        uint32_t idx = w[10];
        uint32_t *ord = (uint32_t *)G_PTR(0x004A505Cu);
        ord[3u + idx] ^= 2u;
    }
}
AB_WRAP_V1(0x00403E10u, Tact_WidgetCb_ToggleOrderBit1, int32_t *)

/* =========================================================================
 * @va 0x00403E40 @name Tact_WidgetCb_AnnounceOrder @status REIMPL
 * File offset 0x00003240 (unlisted .data callback for widget 19 left-click).
 * ========================================================================= */
static void __cdecl reimpl_Tact_WidgetCb_AnnounceOrder(int32_t *widget) {
    (void)widget;
    uint32_t term_va = G_U32(0x0045C9E0u);
    uint8_t *term = (uint8_t *)(uintptr_t)term_va;
    if ((term[0x2B] & 0x20u) != 0) {
        uint32_t idx = *(const uint32_t *)(term + 0x48);
        int32_t *ord = (int32_t *)(uintptr_t)((const uint32_t *)(uintptr_t)0x0047177Cu)[idx * 2u];
        CALL_SCRIPT_ANNOUNCE(term_va, ord, ord, 1, 1, NULL, 0u);
    } else {
        uint32_t slot = term[0x86];
        int32_t *ord = (int32_t *)(uintptr_t)(0x0047A9B0u + slot * 0x50u);
        CALL_SCRIPT_ANNOUNCE(term_va, ord, ord, 1, 1, NULL, 0u);
    }
}
AB_WRAP_V1(0x00403E40u, Tact_WidgetCb_AnnounceOrder, int32_t *)

void reimpl_register_tactical_ui_a(void) {
    AB_REG(0x00402470u, Tact_Init, 0);
    AB_REG(0x00402490u, Tact_OpenScreen, 0);
    AB_REG(0x004024E0u, Tact_RenderOpenTransition, 2);
    AB_REG(0x00402590u, Tact_RenderFrame, 2);
    AB_REG(0x004025F0u, Tact_RenderCloseTransition, 2);
    AB_REG(0x004026E0u, Tact_DrawHeaderText, 2);
    AB_REG(0x00402710u, Tact_RefreshUnitPanel, 0);
    AB_REG(0x004028F0u, Tact_UpdateMeters, 0);
    AB_REG(0x00402A70u, Tact_SetWeaponAmmoPips, 0);
    AB_REG(0x00402AE0u, Tact_ClearTerminatorHighlights, 0);
    AB_REG(0x00402B00u, Tact_ClearObjectHighlights, 0);
    AB_REG(0x00402B20u, Tact_RebuildOrderQueueUI, 0);
    AB_REG(0x00402E40u, Tact_DrawBorderFrame, 2);
    AB_REG(0x00402F70u, Tact_Update, 2);
    AB_REG(0x00403530u, Tact_ClearOrderSlot, 0);
    AB_REG(0x00403570u, Tact_ApplyPendingOrder, 2);
    AB_REG(0x00403660u, Tact_BuildOrderPacket, 2);
    AB_REG(0x004038A0u, Tact_GetOrderIconFlags, 0);
    AB_REG(0x004038D0u, Tact_IsOrderAvailable, 0);
    AB_REG(0x00403A30u, Tact_WillUnitHoldObject, 0);
    AB_REG(0x00403A80u, Tact_GetOrderIconId, 0);
    AB_REG(0x00403B10u, Tact_CycleSelectedUnit, 2);
    AB_REG(0x00403BC0u, Tact_DrawWidgets, 2);
    AB_REG(0x00403CB0u, Tact_ValidateTileNoOtherUnit, 0);
    AB_REG(0x00403DC0u, Tact_WidgetCb_ToggleGuard, 0);
    AB_REG(0x00403DE0u, Tact_WidgetCb_ToggleOrderBit0, 0);
    AB_REG(0x00403E10u, Tact_WidgetCb_ToggleOrderBit1, 0);
    AB_REG(0x00403E40u, Tact_WidgetCb_AnnounceOrder, 0);
    AB_REG(0x00403EB0u, Tact_OpenHelpOverlay, 2);
    AB_REG(0x00405170u, Tact_InitIconCels, 2);
    AB_REG(0x004051B0u, Tact_InitIconSheet, 2);
    AB_REG(0x004051E0u, Tact_DrawIcon, 2);
    AB_REG(0x00405270u, Tact_DrawMeterBar, 2);
    AB_REG(0x00405330u, Tact_SetIconPaletteColors, 2);
}
