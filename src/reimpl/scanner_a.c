/*
 * scanner_a.c - Phase 2 Batch 9C (part A): Scanner subsystem (21/56 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"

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
typedef int32_t   (__cdecl *fn_lock_t)(uint32_t surf, uint32_t desc);
typedef void      (__cdecl *fn_unlock_t)(uint32_t surf, uint32_t desc);
typedef void      (__cdecl *fn_v2_u32_t)(uint32_t a, uint32_t b);
typedef void      (__cdecl *fn_v1_i32_t)(int32_t a);
typedef void      (__cdecl *fn_v1_u32_t)(uint32_t a);
typedef void      (__cdecl *fn_v1_ptr_t)(void *p);
typedef void     *(__cdecl *fn_mem_alloc_t)(size_t sz, uint32_t flags);
typedef int32_t   (__cdecl *fn_load_ccb_t)(const char *name, uint32_t tbl, uint32_t a3, uint32_t flags);
typedef uint32_t  (__cdecl *fn_voice8_t)(void *a, void *b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h);
typedef uint32_t  (__cdecl *fn_muluf16_t)(uint32_t a, uint32_t b);
typedef int32_t   (__cdecl *fn_mulsf16_t)(int32_t a, int32_t b);
typedef uint32_t  (__cdecl *fn_divuf16_t)(uint32_t a, uint32_t b);
typedef void      (__cdecl *fn_step_pos_t)(uint32_t *ent, int32_t dist);
typedef void      (__cdecl *fn_map_quad_t)(int32_t *cel, const int32_t *quad);
typedef uint32_t  (__cdecl *fn_rand_t)(void);
typedef uint32_t *(__cdecl *fn_door_btw_t)(uint32_t a, uint32_t b);
typedef int32_t   (__cdecl *fn_draw_cel_t)(uint32_t *cel, int32_t mode, uint32_t flags);
typedef void      (__cdecl *fn_cel_setpos_t)(int32_t *cel, int32_t x, int32_t y);
typedef void      (__cdecl *fn_cel_setdim_t)(uint32_t cel_va, int32_t w, int32_t h, int32_t pitch);
typedef void      (__cdecl *fn_cel_setpix_t)(uint32_t cel_va, uint32_t pix, int32_t pitch);
typedef void      (__cdecl *fn_cel_shade_t)(uint32_t cel_va, int32_t lvl);
typedef void      (__cdecl *fn_cam_upd_t)(uint32_t inp, int32_t *px, int32_t *py);
typedef void      (__cdecl *fn_gen_tiles_t)(int32_t sz, uint32_t *buf);
typedef void      (__cdecl *fn_sweep_t)(int32_t *quad, int32_t ang);

#define CALL_HAL_LOCK           ((fn_lock_t)SH_FN(0x00404540u))
#define CALL_HAL_UNLOCK         ((fn_unlock_t)SH_FN(0x004045C0u))
#define CALL_BRIEF_OVERLAY      ((fn_v2_u32_t)SH_FN(0x004134C0u))
#define CALL_LOAD_CCB_PATCH     ((fn_load_ccb_t)SH_FN(0x00416D70u))
#define CALL_MULUF16            ((fn_muluf16_t)SH_FN(0x00417130u))
#define CALL_MULSF16            ((fn_mulsf16_t)SH_FN(0x00417150u))
#define CALL_DIVUF16            ((fn_divuf16_t)SH_FN(0x004171D0u))
#define CALL_DEBUG_PRINTF       ((fn_void_t)SH_FN(0x00419D80u))
#define CALL_VOICE_QUEUE8       ((fn_voice8_t)SH_FN(0x0041ACE0u))
#define CALL_STEP_POS           ((fn_step_pos_t)SH_FN(0x00420EE0u))
#define CALL_MAP_QUAD_INT       ((fn_map_quad_t)SH_FN(0x00428CB0u))
#define CALL_MEM_ALLOC          ((fn_mem_alloc_t)SH_FN(0x004299E0u))
#define CALL_RAND_FAST          ((fn_rand_t)SH_FN(0x00429C10u))
#define CALL_DOOR_BETWEEN       ((fn_door_btw_t)SH_FN(0x004337B0u))
#define CALL_DRAW_CEL           ((fn_draw_cel_t)SH_FN(0x004338E0u))
#define CALL_CEL_SETPOS         ((fn_cel_setpos_t)SH_FN(0x00433A60u))
#define CALL_CEL_SETDIM         ((fn_cel_setdim_t)SH_FN(0x00433B00u))
#define CALL_CEL_SETPIX         ((fn_cel_setpix_t)SH_FN(0x00433B30u))
#define CALL_CEL_SHADE8_BIAS    ((fn_cel_shade_t)SH_FN(0x00433B90u))
#define CALL_CEL_BLEND_TRANS    ((fn_v1_u32_t)SH_FN(0x00433C60u))
#define CALL_DRAW_DOORS         ((fn_void_t)SH_FN(0x00436190u))
#define CALL_DRAW_OBSTACLES     ((fn_void_t)SH_FN(0x004362D0u))
#define CALL_DRAW_OBJECTS       ((fn_void_t)SH_FN(0x00436390u))
#define CALL_DRAW_ZONES         ((fn_void_t)SH_FN(0x004364E0u))
#define CALL_DRAW_TERMS         ((fn_void_t)SH_FN(0x00436650u))
#define CALL_DRAW_WAYPOINTS     ((fn_void_t)SH_FN(0x00436970u))
#define CALL_DRAW_ORD_TARGET    ((fn_void_t)SH_FN(0x00436AA0u))
#define CALL_DRAW_STEALERS      ((fn_void_t)SH_FN(0x00436E80u))
#define CALL_CAM_UPDATE         ((fn_cam_upd_t)SH_FN(0x00437030u))
#define CALL_GEN_TILES          ((fn_gen_tiles_t)SH_FN(0x004374D0u))
#define CALL_UPD_VP_QUADS       ((fn_void_t)SH_FN(0x00437800u))
#define CALL_BUILD_SWEEP        ((fn_sweep_t)SH_FN(0x00437900u))
#define CALL_REBUILD_ZOOM       ((fn_void_t)SH_FN(0x00437A50u))
#define CALL_HUD_UPDATE         ((fn_void_t)SH_FN(0x00437EC0u))
#define CALL_BUILD_TILE_PTRS    ((fn_void_t)SH_FN(0x004380A0u))
#define CALL_SET_PAL_BRIGHT     ((fn_v1_i32_t)SH_FN(0x00438240u))
#define CALL_RASTER_DESC        ((fn_v1_ptr_t)SH_FN(0x00438540u))

static void __cdecl reimpl_Scanner_CastVisionFan(uint32_t *unit, uint32_t mask);
static void __cdecl reimpl_Scanner_CastVisionRay(uint32_t *tile, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t mask);
static void __cdecl reimpl_Scanner_StepMiniSweepQuad(int32_t *quad, int32_t dir);
static void __cdecl reimpl_Scanner_BuildRotatedSquareQuad(int32_t *out, int32_t ang, int32_t cx, int32_t cy, int32_t rad);
static void __cdecl reimpl_Scanner_MapCelExpandedQuad(int32_t *cel, const int32_t *quad);
static void __cdecl reimpl_Scanner_ExpandQuadMaxEdges(int32_t *q);
static void __cdecl reimpl_Scanner_DrawMapTilesAndOverlays(uint32_t cam_x, uint32_t cam_y, uint32_t zoom);
static void __cdecl reimpl_Scanner_DrawBriefingTilesAndOverlays(uint32_t cam_x, uint32_t cam_y, uint32_t zoom);
static void __cdecl reimpl_Scanner_BuildTileRectQuad(int32_t *q, int32_t x, int32_t y);
static void __cdecl reimpl_Scanner_RotateQuad270(uint32_t *q);
static void __cdecl reimpl_Scanner_RotateQuad180(uint32_t *q);
static void __cdecl reimpl_Scanner_RotateQuad90(uint32_t *q);
static void __cdecl reimpl_Scanner_DrawGasGaugeOverlay(void);
static void __cdecl reimpl_Scanner_DrawStaticInterference(void);

/* @va 0x0041CC50 @name Scanner_UpdateTerminatorVision @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_UpdateTerminatorVision(void) {
    G_U32(0x0049E3A0u) = 0xFFFFFFFFu;
    G_U32(0x0049DB84u) = 0;
    for (uint32_t *u = (uint32_t *)0x00472008u; u < (uint32_t *)0x00472738u; u += 0x2E) {
        if ((u[0] & 0x80800000u) == 0x80000000u) {
            uint32_t m = ((u[10] & 0x48428800u) == 0) ? 0xC0000000u : 0x80000000u;
            if (((uint8_t *)u)[0xB4] != 0) m |= 0x10000000u;
            reimpl_Scanner_CastVisionFan(u, m);
        }
    }
    if (G_U8(0x00460170u) != 0 && (G_U32(0x0049DB84u) & 0x00100000u) != 0) {
        if ((uint8_t)CALL_VOICE_QUEUE8((void *)0x00478F48u, (void *)2u, 0, 0, 0, 0, 0, 0) != 0) G_U8(0x00460170u) = 0;
    }
    if (G_U8(0x00460168u) != 0 && (G_U32(0x0049E3A0u) & 0x00100000u) == 0) {
        if ((uint8_t)CALL_VOICE_QUEUE8((void *)0x00478E88u, (void *)2u, 0, 0, 0, 0, 0, 0) != 0) G_U8(0x00460168u) = 0;
    }
}
AB_WRAP_V0(0x0041CC50u, Scanner_UpdateTerminatorVision)

/* @va 0x0041CD30 @name Scanner_CastVisionFan @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_CastVisionFan(uint32_t *u, uint32_t mask) {
    uint32_t e_l[4] = { (u[0] - 0x20u) & 0xFFu, u[1], u[2], u[3] };
    CALL_STEP_POS(e_l, 0x80000);
    uint32_t e_r[4] = { (u[0] + 0x20u) & 0xFFu, u[1], u[2], u[3] };
    CALL_STEP_POS(e_r, 0x80000);

    uint32_t fan_mask = (mask & 0xEFFFFFFFu) | 0x00400000u;
    int32_t dx = (int32_t)(e_r[1] - e_l[1]);
    int32_t dy = (int32_t)(e_r[2] - e_l[2]);
    int32_t adx = (dx < 0) ? -dx : dx;
    int32_t ady = (dy < 0) ? -dy : dy;
    int32_t mx  = (ady < adx) ? adx : ady;
    int32_t steps = (mx + 0xFFFF) >> 16;
    dx /= steps;
    dy /= steps;

    int32_t sx = (int32_t)u[1] >> 16;
    int32_t sy = (int32_t)u[2] >> 16;
    uint32_t px = e_l[1], py = e_l[2];
    for (int32_t i = steps; i != 0; --i) {
        reimpl_Scanner_CastVisionRay((uint32_t *)(uintptr_t)u[3], sx, sy, (int32_t)px >> 16, (int32_t)py >> 16, fan_mask);
        px += (uint32_t)dx;
        py += (uint32_t)dy;
    }

    uint32_t e_c[4] = { u[0] & 0xF7FFFFFFu, u[1], u[2], u[3] };
    CALL_STEP_POS(e_c, 0x400000);
    reimpl_Scanner_CastVisionRay((uint32_t *)(uintptr_t)u[3], sx, sy, (int32_t)e_c[1] >> 16, (int32_t)e_c[2] >> 16, mask);
}
AB_WRAP_V2(0x0041CD30u, Scanner_CastVisionFan, uint32_t *, uint32_t)

/* @va 0x0041CEB0 @name Scanner_CastVisionRay @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_CastVisionRay(uint32_t *tile, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t mask) {
    uint32_t clear_fow = (mask & 0x00400000u) ? 0xFFBFFFFFu : 0u;
    uint32_t *meta = tile + G_I32(0x0049DBB4u);
    int32_t sx = (x1 < x0) ? -1 : 1;
    int32_t dx = (x1 < x0) ? (x0 - x1) : (x1 - x0);
    int32_t sy = (y1 < y0) ? -G_I32(0x0046050Cu) : G_I32(0x0046050Cu);
    int32_t dy = (y1 < y0) ? (y0 - y1) : (y1 - y0);
    if (dx < dy) {
        int32_t t = dx; dx = dy; dy = t;
        t = sx; sx = sy; sy = t;
    }
    int32_t err = dx >> 1;
    for (int32_t rem = dx; rem > 0; --rem) {
        err += dy;
        uint32_t *nt = tile + sx;
        meta += sx;
        uint32_t *cur = nt;
        if (err >= dx) {
            if ((*nt & 8u) != 0) {
                uint32_t *d = CALL_DOOR_BETWEEN((uint32_t)(uintptr_t)nt, (uint32_t)(uintptr_t)tile);
                if (d != NULL && (*d & 0x00801000u) == 0) return;
            }
            if ((*nt & 1u) == 0) *meta |= (mask & 0xFFBFFFFFu);
            err -= dx;
            cur  = nt + sy;
            meta += sy;
            tile = nt;
        }
        if ((*cur & 0x00080003u) != 0) return;
        if ((*cur & 8u) != 0) {
            uint32_t *d = CALL_DOOR_BETWEEN((uint32_t)(uintptr_t)cur, (uint32_t)(uintptr_t)tile);
            if (d != NULL && (*d & 0x00801000u) == 0) return;
        }
        *meta |= (mask & 0xFFBFFFFFu);
        if (clear_fow != 0) *cur &= clear_fow;
        G_U32(0x0049DB84u) |= *cur;
        G_U32(0x0049E3A0u) &= *cur;
        tile = cur;
    }
}
AB_WRAP_V6(0x0041CEB0u, Scanner_CastVisionRay, uint32_t *, int32_t, int32_t, int32_t, int32_t, uint32_t)

/* @va 0x00433E80 @name Scanner_InitMissionState @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_InitMissionState(void) {
    G_U32(0x0045DEB8u) = G_U32(0x0049CA50u);
    G_U32(0x0047AFA4u) = 0x00280000u;
    G_U32(0x0047AF74u) = 1u;
    G_U32(0x0047B028u) = 1u;
    G_U32(0x0047AF9Cu) = 0x00080000u;
    G_U32(0x0047B020u) = 0;
    CALL_UPD_VP_QUADS();
    G_U32(0x0047AF84u) = 0;
    CALL_SET_PAL_BRIGHT(7);
    G_I32(0x0047B000u) = -2; G_I32(0x0047B004u) = -2;
    G_I32(0x0047B008u) = 0x51; G_I32(0x0047B00Cu) = -2;
    G_I32(0x0047B010u) = 0x51; G_I32(0x0047B014u) = 0x51;
    G_I32(0x0047B018u) = -2; G_I32(0x0047B01Cu) = 0x51;
    G_U32(0x0047AF80u) = 0;
    G_U32(0x0047AF8Cu) = 0xFFFFFFFFu;
    CALL_REBUILD_ZOOM();
    G_U32(0x0047B024u) = 0;
    uint32_t mf = G_U32(0x00472928u);
    G_U8(0x00483EACu) = ((mf & 0x00200000u) != 0) ? 1u : 0u;
    if ((mf & 0x2000u) != 0) G_U32(0x00483F88u) = 0x0045DF18u;
    if ((mf & 0x0400u) != 0) G_U32(0x00483F88u) = ((mf & 0x0800u) != 0) ? 0x0045DF24u : 0x0045DF28u;
}
AB_WRAP_V0(0x00433E80u, Scanner_InitMissionState)

/* @va 0x00434790 @name Scanner_InitAssets @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Scanner_InitAssets(void) {
    uint32_t *buf = (uint32_t *)CALL_MEM_ALLOC(0xA80u, 0xC0000000u);
    G_SET_PTR(0x00483E68u, buf);
    if (!buf) { CALL_DEBUG_PRINTF(); return 0xFFFFFFFFu; }
    CALL_GEN_TILES(G_I32(0x0047AF7Cu), buf);
    CALL_BUILD_TILE_PTRS();
    *(uint32_t *)(uintptr_t)(G_U32(0x00483EECu) + 0x24u) = G_U32(0x00483F14u);
    if (CALL_LOAD_CCB_PATCH((const char *)0x0047B0F0u, 0x0047B038u, 0, 0xC0000000u) == 0) return 0xFFFFFFFFu;

    G_U32(0x00483EBCu) = G_U32(0x00483EC0u);
    G_U32(0x00483E50u) = *(uint32_t *)(uintptr_t)(G_U32(0x00483EE8u) + 0x20u);
    CALL_CEL_SETPOS((int32_t *)G_PTR(0x00483EB8u), 0x75, 0x61);
    CALL_CEL_BLEND_TRANS(G_U32(0x00483EB8u));
    uint32_t *c_f8c = (uint32_t *)G_PTR(0x00483F8Cu);
    CALL_CEL_SETPOS((int32_t *)c_f8c, (int32_t)((0x140u - c_f8c[0x0E]) >> 1), (int32_t)((0xF0u - c_f8c[0x11]) >> 1));
    CALL_CEL_BLEND_TRANS((uint32_t)(uintptr_t)c_f8c);
    G_U32(0x00483EC8u) = *(uint32_t *)(uintptr_t)(G_U32(0x00483E98u) + 0x24u);
    CALL_CEL_SETDIM(G_U32(0x00483E98u), 0x18, 0x18, 0);
    G_U32(0x00483E94u) = *(uint32_t *)(uintptr_t)(G_U32(0x00483E5Cu) + 0x24u);
    CALL_CEL_SETDIM(G_U32(0x00483E5Cu), 8, 8, 0);
    G_U32(0x00483EA4u) = *(uint32_t *)(uintptr_t)(G_U32(0x00483EDCu) + 0x24u);
    CALL_CEL_SETDIM(G_U32(0x00483EDCu), 0x18, 0x18, 0);
    G_U32(0x00483F80u) = ((uint32_t *)G_PTR(0x00483ED8u))[9];
    G_U32(0x00483EC4u) = ((uint32_t *)G_PTR(0x00483ED4u))[9];
    CALL_CEL_SETPOS((int32_t *)G_PTR(0x00483ED4u), 0x8C, 0x32);
    CALL_CEL_SETPOS((int32_t *)G_PTR(0x00483ED8u), 0xA0, 0x32);
    G_U32(0x00483E90u) = G_U32(0x0045B048u);
    CALL_CEL_SETPOS((int32_t *)G_PTR(0x00483EB4u), 5, 0x2D);
    CALL_CEL_BLEND_TRANS(G_U32(0x00483EB4u));
    return 0;
}
AB_WRAP_R0(0x00434790u, Scanner_InitAssets, uint32_t)

/* @va 0x00434950 @name Scanner_RenderSurface @status VERIFIED_AB */
static void * __cdecl reimpl_Scanner_RenderSurface(void) {
    if (G_I32(0x0047B020u) == 0) {
        CALL_HUD_UPDATE();
        if (G_U8(0x0047AF78u) != 0 && (G_U8(0x0047A994u) & 1u) != 0) {
            G_U8(0x0047AF78u) = 0;
            return G_PTR(0x004A2728u);
        }
    }
    if (CALL_HAL_LOCK(G_U32(0x0045F284u), 0x0049EBA0u) == 0) return G_PTR(0x004A2728u);

    G_U32(0x0049BC80u) = G_U32(0x0049EBC4u);
    CALL_RASTER_DESC((void *)0x0049BC80u);
    CALL_CEL_SETPIX(G_U32(0x004A2728u), G_U32(0x0049EBC4u), 0x140);

    if (G_I32(0x0047B020u) == 0) {
        CALL_CAM_UPDATE(G_U32(0x004734B8u), (int32_t *)0x0047AF94u, (int32_t *)0x0047AF98u);
        uint32_t *bg = (uint32_t *)G_PTR(0x00483E84u);
        bg[0] = 0; bg[1] = 0; bg[2] = 0x500000u; bg[3] = 0;
        bg[4] = 0x500000u; bg[5] = 0x500000u; bg[6] = 0; bg[7] = 0x500000u;
        bg[0x0D] = 7u;
        CALL_DRAW_CEL(bg, 2, 0);
        reimpl_Scanner_DrawMapTilesAndOverlays(G_U32(0x0047AF94u), G_U32(0x0047AF98u), G_U32(0x0047AF9Cu));
        if ((G_U8(0x00472928u) & 0x80u) != 0) reimpl_Scanner_DrawStaticInterference();
        if (G_I32(0x0045D4C0u) != 1 || (G_U8(0x0047A994u) & 3u) == 0) {
            reimpl_Scanner_StepMiniSweepQuad((int32_t *)0x0047B000u, 1);
            G_I32(0x0047AF80u) = G_I32(0x0047AF80u) + 2;
        }
        reimpl_Scanner_MapCelExpandedQuad((int32_t *)G_PTR(0x00483EBCu), (const int32_t *)0x0047B000u);
        CALL_DRAW_CEL((uint32_t *)G_PTR(0x00483EBCu), 0, 0);
        bg[0x0D] = 0x17u;
        CALL_DRAW_CEL(bg, 2, 0);
        if ((G_U8(0x00472929u) & 1u) != 0) reimpl_Scanner_DrawGasGaugeOverlay();
        if (G_U32(0x0047AF8Cu) != G_U32(0x0047AF84u)) {
            int32_t q[8];
            reimpl_Scanner_BuildRotatedSquareQuad(q, G_I32(0x0047AF84u), 0x418000, 0xB48000, G_I32(0x0047AFA4u));
            reimpl_Scanner_MapCelExpandedQuad((int32_t *)G_PTR(0x004A2728u), q);
            G_U32(0x0047AF8Cu) = G_U32(0x0047AF84u);
        }
        G_U8(0x0047AF78u) = 1u;
    } else {
        CALL_UPD_VP_QUADS();
        CALL_CAM_UPDATE(G_U32(0x004734B8u), (int32_t *)0x0047AF94u, (int32_t *)0x0047AF98u);
        uint32_t *bg = (uint32_t *)G_PTR(0x00483FA4u);
        bg[0x0D] = 7u;
        reimpl_Scanner_MapCelExpandedQuad((int32_t *)bg, (const int32_t *)0x0047AFE0u);
        CALL_DRAW_CEL(bg, 1, 0);
        reimpl_Scanner_DrawMapTilesAndOverlays(G_U32(0x0047AF94u), G_U32(0x0047AF98u), G_U32(0x0047AF9Cu));
        CALL_BUILD_SWEEP((int32_t *)0x0047B000u, G_I32(0x0047AF80u));
        reimpl_Scanner_MapCelExpandedQuad((int32_t *)G_PTR(0x00483EC0u), (const int32_t *)0x0047B000u);
        CALL_DRAW_CEL((uint32_t *)G_PTR(0x00483EC0u), 0, 0);
        bg[0x0D] = 0x17u;
        CALL_DRAW_CEL(bg, 1, 0);
        if (G_U32(0x0047AF8Cu) == G_U32(0x0047AF84u)) {
            uint32_t ang = G_U32(0x0047AF84u);
            if (ang == 0x40u) reimpl_Scanner_RotateQuad90((uint32_t *)0x0047AFC0u);
            if (ang == 0x80u) reimpl_Scanner_RotateQuad180((uint32_t *)0x0047AFC0u);
            if (ang == 0xC0u) reimpl_Scanner_RotateQuad270((uint32_t *)0x0047AFC0u);
            CALL_MAP_QUAD_INT((int32_t *)G_PTR(0x004A2728u), (const int32_t *)0x0047AFC0u);
        } else {
            reimpl_Scanner_BuildRotatedSquareQuad((int32_t *)0x0047AFC0u, G_I32(0x0047AF84u),
                G_I32(0x0047AFC0u) * 0x10000 + G_I32(0x0047AFA4u),
                G_I32(0x0047AFC4u) * 0x10000 + G_I32(0x0047AFA4u),
                G_I32(0x0047AFA4u));
            reimpl_Scanner_MapCelExpandedQuad((int32_t *)G_PTR(0x004A2728u), (const int32_t *)0x0047AFC0u);
            G_U32(0x0047AF8Cu) = G_U32(0x0047AF84u);
        }
        G_U8(0x0047AF78u) = 0;
        G_I32(0x0047AF80u) = G_I32(0x0047AF80u) + 1;
    }
    CALL_HAL_UNLOCK(G_U32(0x0045F284u), 0x0049EBA0u);
    return G_PTR(0x004A2728u);
}
AB_WRAP_R0(0x00434950u, Scanner_RenderSurface, void *)

/* @va 0x00434D20 @name Scanner_RenderBriefingMap @status VERIFIED_AB */
static void * __cdecl reimpl_Scanner_RenderBriefingMap(void) {
    CALL_CEL_BLEND_TRANS(0x0045DE68u);
    CALL_CEL_SHADE8_BIAS(0x0045DE68u, G_I32(0x00483F0Cu));
    CALL_UPD_VP_QUADS();
    CALL_HAL_LOCK(G_U32(0x0045F284u), 0x0049EBA0u);
    G_U32(0x0049BC80u) = G_U32(0x0049EBC4u);
    CALL_RASTER_DESC((void *)0x0049BC80u);
    CALL_CEL_SETPIX(G_U32(0x004A2728u), G_U32(0x0049EBC4u), 0x140);
    uint32_t *bg = (uint32_t *)G_PTR(0x00483FA4u);
    bg[0x0D] = 7u;
    reimpl_Scanner_MapCelExpandedQuad((int32_t *)bg, (const int32_t *)0x0047AFE0u);
    CALL_DRAW_CEL(bg, 1, 0);
    if (G_U32(0x00483EF0u) != 0) {
        uint32_t inp = (G_U32(0x0045D8A0u) == 0) ? (G_U32(0x004734D0u) | G_U32(0x004734F0u) | G_U32(0x00460354u)) : 0u;
        CALL_CAM_UPDATE(inp, (int32_t *)0x0047AF94u, (int32_t *)0x0047AF98u);
        reimpl_Scanner_DrawBriefingTilesAndOverlays(G_U32(0x0047AF94u), G_U32(0x0047AF98u), G_U32(0x0047AF9Cu));
    }
    if (G_U8(0x0047AF70u) != 0) CALL_BRIEF_OVERLAY(G_U32(0x004A30C0u), 0);
    CALL_BUILD_SWEEP((int32_t *)0x0047B000u, G_I32(0x0047AF80u));
    reimpl_Scanner_MapCelExpandedQuad((int32_t *)G_PTR(0x00483EC0u), (const int32_t *)0x0047B000u);
    CALL_DRAW_CEL((uint32_t *)G_PTR(0x00483EC0u), 0, 0);
    bg[0x0D] = 0x17u;
    CALL_DRAW_CEL(bg, 1, 0);
    if (G_U32(0x0047B0ACu) == G_U32(0x0047AF84u)) {
        uint32_t ang = G_U32(0x0047AF84u);
        if (ang == 0x40u) reimpl_Scanner_RotateQuad90((uint32_t *)0x0047AFC0u);
        if (ang == 0x80u) reimpl_Scanner_RotateQuad180((uint32_t *)0x0047AFC0u);
        if (ang == 0xC0u) reimpl_Scanner_RotateQuad270((uint32_t *)0x0047AFC0u);
        reimpl_Scanner_MapCelExpandedQuad((int32_t *)0x0045DE68u, (const int32_t *)0x0047AFC0u);
    } else {
        reimpl_Scanner_MapCelExpandedQuad((int32_t *)0x0045DE68u, (const int32_t *)0x0047AFC0u);
        G_U32(0x0047B0ACu) = G_U32(0x0047AF84u);
    }
    G_I32(0x0047AF80u) = G_I32(0x0047AF80u) + 1;
    G_U8(0x0047AF78u)  = 0;
    CALL_HAL_UNLOCK(G_U32(0x0045F284u), 0x0049EBA0u);
    CALL_RASTER_DESC((void *)0x0049CA20u);
    return (void *)0x0045DE68u;
}
AB_WRAP_R0(0x00434D20u, Scanner_RenderBriefingMap, void *)

/* @va 0x00434F50 @name Scanner_StepMiniSweepQuad @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_StepMiniSweepQuad(int32_t *q, int32_t dir) {
    const int32_t *tbl = (const int32_t *)0x0047AEF0u;
    int32_t base = G_I32(0x0047AF80u) >> 1;
    for (int i = 0; i < 4; ++i, q += 2) {
        uint32_t idx = (uint32_t)(base + i * 8) & 0x1Fu;
        int32_t dx = tbl[idx];
        int32_t dy = tbl[(idx - 8u) & 0x1Fu];
        if (dir < 0) { q[0] -= dx; q[1] -= dy; }
        else         { q[0] += dx; q[1] += dy; }
    }
}
AB_WRAP_V2(0x00434F50u, Scanner_StepMiniSweepQuad, int32_t *, int32_t)

/* @va 0x00434FD0 @name Scanner_BuildRotatedSquareQuad @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_BuildRotatedSquareQuad(int32_t *out, int32_t ang, int32_t cx, int32_t cy, int32_t rad) {
    uint32_t r  = (uint32_t)(rad - 0x8000);
    uint32_t sq = CALL_MULUF16(r, r) * 2u;
    int32_t diag = (int32_t)(sqrt((double)(uint64_t)sq * *(const double *)0x004590C0u) * *(const double *)0x004590C8u);
    const int32_t *sintab = (const int32_t *)G_PTR(0x0049D5A0u);
    uint32_t a = ((uint32_t)(ang - 0x20) & 0xFFu) << 16;
    for (int i = 0; i < 4; ++i, out += 2) {
        int32_t ai = (int32_t)a >> 16;
        int32_t s  = CALL_MULSF16(sintab[(a >> 16) & 0xFFu], diag);
        out[0] = (cx + s + 0x8000) >> 16;
        a = (a + 0x400000u) & 0x00FF0000u;
        int32_t c  = CALL_MULSF16(sintab[(uint32_t)(ai + 0x40) & 0xFFu], diag);
        out[1] = (cy - c - 0x8000) >> 16;
    }
}
AB_WRAP_V5(0x00434FD0u, Scanner_BuildRotatedSquareQuad, int32_t *, int32_t, int32_t, int32_t, int32_t)

/* @va 0x004350B0 @name Scanner_TransformQuadVertices @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_TransformQuadVertices(int32_t *q, uint32_t ang, int32_t cx, int32_t cy) {
    const int32_t *sintab = (const int32_t *)G_PTR(0x0049D5A0u);
    int32_t cs = sintab[(uint32_t)(((int32_t)ang >> 16) + 0x40) & 0xFFu];
    int32_t sn = sintab[(ang & 0x00FF0000u) >> 16];
    for (int i = 0; i < 4; ++i, q += 2) {
        int32_t x = q[0], y = q[1];
        q[0] = (CALL_MULSF16(sn, y) + CALL_MULSF16(cs, x) + cx + 0x8000) >> 16;
        q[1] = (CALL_MULSF16(cs, y) - CALL_MULSF16(sn, x) + cy + 0x8000) >> 16;
    }
}
AB_WRAP_V4(0x004350B0u, Scanner_TransformQuadVertices, int32_t *, uint32_t, int32_t, int32_t)

/* @va 0x00435160 @name Scanner_MapCelExpandedQuad @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_MapCelExpandedQuad(int32_t *cel, const int32_t *quad) {
    int32_t q[8];
    memcpy(q, quad, sizeof(q));
    reimpl_Scanner_ExpandQuadMaxEdges(q);
    CALL_MAP_QUAD_INT(cel, q);
}
AB_WRAP_V2(0x00435160u, Scanner_MapCelExpandedQuad, int32_t *, const int32_t *)

/* @va 0x004351A0 @name Scanner_ExpandQuadMaxEdges @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_ExpandQuadMaxEdges(int32_t *q) {
    uint32_t a = (q[0] < q[2]) ? 1u : 0u;
    if (q[a * 2] < q[4]) a = 2u;
    if (q[a * 2] < q[6]) a = 3u;
    uint32_t b = (a == 0) ? 1u : 0u;
    if (a != 1u && q[b * 2] < q[2]) b = 1u;
    if (a != 2u && q[b * 2] < q[4]) b = 2u;
    if (a != 3u && q[b * 2] < q[6]) b = 3u;
    q[a * 2]++; q[b * 2]++;

    a = (q[1] < q[3]) ? 1u : 0u;
    if (q[a * 2 + 1] < q[5]) a = 2u;
    if (q[a * 2 + 1] < q[7]) a = 3u;
    b = (a == 0) ? 1u : 0u;
    if (a != 1u && q[b * 2 + 1] < q[3]) b = 1u;
    if (a != 2u && q[b * 2 + 1] < q[5]) b = 2u;
    if (a != 3u && q[b * 2 + 1] < q[7]) b = 3u;
    q[a * 2 + 1]++; q[b * 2 + 1]++;
}
AB_WRAP_V1(0x004351A0u, Scanner_ExpandQuadMaxEdges, int32_t *)

/* @va 0x00435280 @name Scanner_DrawMapTilesAndOverlays @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawMapTilesAndOverlays(uint32_t cam_x, uint32_t cam_y, uint32_t zoom) {
    uint32_t mask = G_U32(0x00460174u);
    uint8_t  show_fow = G_U8(0x00472929u) & 0x20u;
    uint32_t fx_mask  = (G_U8(0x00472928u) & 0x40u) ? 0x00100002u : 2u;

    uint32_t half_tiles = (CALL_DIVUF16(G_U32(0x0047AFA4u), zoom) + 0xFFFFu) & 0xFFFF0000u;
    int32_t  vis_tiles  = (G_I32(0x0047AFB0u) + 0x10000) >> 16;
    uint32_t sx0 = G_U32(0x0047AFA4u) - CALL_MULUF16((cam_x & 0xFFFFu) | half_tiles, zoom);
    uint32_t sy0 = G_U32(0x0047AFA4u) - CALL_MULUF16((cam_y & 0xFFFFu) | half_tiles, zoom);
    G_U32(0x00483EF4u) = sx0;
    G_U32(0x00483EF8u) = sy0;
    G_U32(0x00483E60u) = (cam_x - half_tiles) & 0xFFFF0000u;
    G_U32(0x00483E64u) = (cam_y - half_tiles) & 0xFFFF0000u;

    int32_t tx0 = (int32_t)(cam_x - half_tiles) >> 16;
    int32_t cnt_x = vis_tiles;
    if (tx0 < 0) {
        sx0 += CALL_MULUF16((uint32_t)(-G_I32(0x00483E60u)), zoom);
        cnt_x = tx0 + vis_tiles;
        tx0 = 0;
    }
    int32_t mw = G_I32(0x0046050Cu);
    int32_t mh = G_I32(0x00460510u);
    if (mw - tx0 < cnt_x) cnt_x = mw - tx0;

    int32_t ty0 = (int32_t)(cam_y - half_tiles) >> 16;
    int32_t cnt_y = vis_tiles;
    if (ty0 < 0) {
        sy0 += CALL_MULUF16((uint32_t)(-G_I32(0x00483E64u)), zoom);
        cnt_y += ty0;
        ty0 = 0;
    }
    if (mh - ty0 < cnt_y) cnt_y = mh - ty0;
    int32_t ty_end = ty0 + cnt_y;

    uint32_t *row_p = (uint32_t *)0x00460518u + mw * ty0 + tx0;
    uint32_t *cel   = (uint32_t *)G_PTR(0x00483EECu);
    cel[8] = 0x0045DF18u;

    uint32_t sy = sy0;
    for (int32_t ty = ty0; ty < ty_end; ++ty, sy += zoom, row_p += mw) {
        int y_carry = (((sy & 0xFFFFu) + (G_U32(0x0047AF9Cu) & 0xFFFFu)) & 0x10000u) != 0;
        cel[1] = sy;
        uint32_t *tp = row_p;
        uint32_t sx = sx0;
        for (int32_t tx = tx0; tx < tx0 + cnt_x; ++tx, ++tp, sx += zoom) {
            uint32_t tv  = *tp;
            uint32_t fow = tv & 0x00400000u;
            if ((fow == 0 || show_fow != 0) && (mask & tv) != mask) {
                uint32_t diff = (mask & tv) ^ mask;
                if (diff == 1u) {
                    if (fow == 0) {
                        cel[8] = 0x0045DF14u; cel[0x0D] = 0;
                        cel[9] = *(const uint32_t *)(uintptr_t)(0x00483F10u + ((tv & 0xF3FFFFFFu) >> 26));
                        cel[0] = sx;
                        int mode = 2;
                        if (y_carry || (((sx & 0xFFFFu) + (G_U32(0x0047AF9Cu) & 0xFFFFu)) & 0x10000u) != 0) {
                            mode = 1;
                            cel[2] = (sx + zoom) & 0xFFFF0000u;
                            cel[7] = (sy + zoom) & 0xFFFF0000u;
                        }
                        CALL_DRAW_CEL(cel, mode, 0);
                    }
                } else if (diff > 0xFFFFFu && diff < 0x100002u) {
                    if (((mask & tv) & 1u) == 0 && fow == 0) {
                        cel[8] = 0x0045DF14u; cel[0x0D] = 0;
                        cel[9] = *(const uint32_t *)(uintptr_t)(0x00483F10u + ((tv & 0xF3FFFFFFu) >> 26));
                        cel[0] = sx;
                        int mode = 2;
                        if (y_carry || (((sx & 0xFFFFu) + (G_U32(0x0047AF9Cu) & 0xFFFFu)) & 0x10000u) != 0) {
                            mode = 1;
                            cel[2] = (sx + zoom) & 0xFFFF0000u;
                            cel[7] = (sy + zoom) & 0xFFFF0000u;
                        }
                        CALL_DRAW_CEL(cel, mode, 0);
                    }
                    uint32_t mv = tp[0xEA6];
                    if ((mv & 0xF0000000u) != 0) {
                        cel[8] = G_U32(0x00483F88u); cel[0x0D] = 8u;
                        cel[9] = *(const uint32_t *)(uintptr_t)(0x00483F10u + ((mv & 0xF3FFFFFFu) >> 26));
                        cel[0] = sx;
                        int mode = 2;
                        if (y_carry || (((sx & 0xFFFFu) + (G_U32(0x0047AF9Cu) & 0xFFFFu)) & 0x10000u) != 0) {
                            mode = 1;
                            cel[2] = (sx + zoom) & 0xFFFF0000u;
                            cel[7] = (sy + zoom) & 0xFFFF0000u;
                        }
                        CALL_DRAW_CEL(cel, mode, 0);
                    }
                }
            }
            if ((fx_mask & tv) != 0) {
                int32_t q[8];
                q[0] = (int32_t)sx >> 16;          q[1] = (int32_t)sy >> 16;
                q[2] = (int32_t)(sx + zoom) >> 16; q[3] = q[1];
                q[4] = q[2];                       q[5] = (int32_t)(sy + zoom) >> 16;
                q[6] = q[0];                       q[7] = q[5];
                if ((fx_mask & tv & 0x00100000u) != 0) {
                    int32_t rot = 0;
                    switch (tv >> 28) {
                    case 1: case 10: case 11:         rot = 0x40; break;
                    case 4: case 6: case 12: case 14: rot = 0xC0; break;
                    case 5: case 8: case 9:  case 13: rot = 0x80; break;
                    }
                    if      (rot == 0x40) reimpl_Scanner_RotateQuad90((uint32_t *)q);
                    else if (rot == 0x80) reimpl_Scanner_RotateQuad180((uint32_t *)q);
                    else if (rot == 0xC0) reimpl_Scanner_RotateQuad270((uint32_t *)q);
                    uint32_t ic;
                    if (G_I32(0x0047B020u) == 0) { ic = G_U32(0x00483E5Cu); CALL_CEL_SETPIX(ic, G_U32(0x00483E94u), 0); }
                    else                         { ic = G_U32(0x00483EDCu); CALL_CEL_SETPIX(ic, G_U32(0x00483EA4u), 0); }
                    CALL_MAP_QUAD_INT((int32_t *)(uintptr_t)ic, q);
                    CALL_DRAW_CEL((uint32_t *)(uintptr_t)ic, 0, 0);
                }
                if ((tv & 2u) != 0) {
                    uint32_t fc = ((const uint32_t *)0x00483E70u)[((G_U32(0x0047A994u) >> 1) + (uint32_t)ty + (uint32_t)tx) & 3u];
                    CALL_MAP_QUAD_INT((int32_t *)(uintptr_t)fc, q);
                    CALL_DRAW_CEL((uint32_t *)(uintptr_t)fc, 1, 0);
                }
            }
        }
    }

    cel[0x0D] = 8u;
    CALL_DRAW_DOORS();
    CALL_DRAW_OBSTACLES();
    CALL_DRAW_OBJECTS();
    if (G_U8(0x0045D4DCu) != 0 || (G_U8(0x00472928u) & 1u) != 0) CALL_DRAW_ORD_TARGET();
    if (G_I32(0x0047B020u) != 0) CALL_DRAW_WAYPOINTS();
    CALL_DRAW_ZONES();
    CALL_DRAW_TERMS();
    if ((G_U8(0x00472929u) & 0x80u) == 0) CALL_DRAW_STEALERS();
}
AB_WRAP_V3(0x00435280u, Scanner_DrawMapTilesAndOverlays, uint32_t, uint32_t, uint32_t)

/* @va 0x00435930 @name Scanner_DrawBriefingTilesAndOverlays @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawBriefingTilesAndOverlays(uint32_t cam_x, uint32_t cam_y, uint32_t zoom) {
    CALL_SET_PAL_BRIGHT(G_I32(0x00483EF0u));
    CALL_CEL_BLEND_TRANS(G_U32(0x00483EECu));
    uint32_t mask     = G_U32(0x00460174u);
    uint8_t  show_fow = G_U8(0x00472929u) & 0x20u;
    uint32_t fx_mask  = (G_U8(0x00472928u) & 0x40u) ? 0x00100002u : 2u;

    uint32_t half_tiles = (CALL_DIVUF16(G_U32(0x0047AFA4u), zoom) + 0xFFFFu) & 0xFFFF0000u;
    int32_t  vis_tiles  = (G_I32(0x0047AFB0u) + 0x10000) >> 16;
    uint32_t sx0 = G_U32(0x0047AFA4u) - CALL_MULUF16((cam_x & 0xFFFFu) | half_tiles, zoom);
    uint32_t sy0 = G_U32(0x0047AFA4u) - CALL_MULUF16((cam_y & 0xFFFFu) | half_tiles, zoom);
    G_U32(0x00483EF4u) = sx0;
    G_U32(0x00483EF8u) = sy0;
    G_U32(0x00483E60u) = (cam_x - half_tiles) & 0xFFFF0000u;
    G_U32(0x00483E64u) = (cam_y - half_tiles) & 0xFFFF0000u;

    int32_t tx0 = (int32_t)(cam_x - half_tiles) >> 16;
    int32_t cnt_x = vis_tiles;
    if (tx0 < 0) {
        sx0 += CALL_MULUF16((uint32_t)(-G_I32(0x00483E60u)), zoom);
        cnt_x += tx0;
        tx0 = 0;
    }
    int32_t mw = G_I32(0x0046050Cu);
    int32_t mh = G_I32(0x00460510u);
    if (mw - tx0 < cnt_x) cnt_x = mw - tx0;

    int32_t ty0 = (int32_t)(cam_y - half_tiles) >> 16;
    int32_t cnt_y = vis_tiles;
    if (ty0 < 0) {
        sy0 += CALL_MULUF16((uint32_t)(-G_I32(0x00483E64u)), zoom);
        cnt_y += ty0;
        ty0 = 0;
    }
    if (mh - ty0 < cnt_y) cnt_y = mh - ty0;
    int32_t ty_end = ty0 + cnt_y;

    uint32_t *row_p = (uint32_t *)0x00460518u + mw * ty0 + tx0;
    uint32_t *cel   = (uint32_t *)G_PTR(0x00483EECu);
    cel[8] = 0x0045DF14u;

    uint32_t sy = sy0;
    for (int32_t ty = ty0; ty < ty_end; ++ty, sy += zoom, row_p += mw) {
        int y_carry = (((sy & 0xFFFFu) + (G_U32(0x0047AF9Cu) & 0xFFFFu)) & 0x10000u) != 0;
        cel[1] = sy;
        uint32_t *tp = row_p;
        uint32_t sx = sx0;
        for (int32_t tx = tx0; tx < tx0 + cnt_x; ++tx, ++tp, sx += zoom) {
            uint32_t tv  = *tp;
            uint32_t fow = tv & 0x00400000u;
            if ((fow == 0 || show_fow != 0) && (mask & tv) != mask) {
                uint32_t diff = (mask & tv) ^ mask;
                if (diff == 1u) {
                    if (fow == 0) {
                        cel[8] = 0x0045DF14u; cel[0x0D] = 0;
                        cel[9] = *(const uint32_t *)(uintptr_t)(0x00483F10u + ((tv & 0xF3FFFFFFu) >> 26));
                        cel[0] = sx;
                        int mode = 2;
                        if (y_carry || (((sx & 0xFFFFu) + (G_U32(0x0047AF9Cu) & 0xFFFFu)) & 0x10000u) != 0) {
                            mode = 1;
                            cel[2] = (sx + zoom) & 0xFFFF0000u;
                            cel[7] = (sy + zoom) & 0xFFFF0000u;
                        }
                        CALL_DRAW_CEL(cel, mode, 0);
                    }
                } else if (diff > 0xFFFFFu && diff < 0x100002u) {
                    uint32_t mv = tp[0xEA6];
                    if ((mv & 0xF0000000u) != 0) {
                        cel[8] = G_U32(0x00483F88u); cel[0x0D] = 8u;
                        cel[9] = *(const uint32_t *)(uintptr_t)(0x00483F10u + ((mv & 0xF3FFFFFFu) >> 26));
                        cel[0] = sx;
                        int mode = 2;
                        if (y_carry || (((sx & 0xFFFFu) + (G_U32(0x0047AF9Cu) & 0xFFFFu)) & 0x10000u) != 0) {
                            mode = 1;
                            cel[2] = (sx + zoom) & 0xFFFF0000u;
                            cel[7] = (sy + zoom) & 0xFFFF0000u;
                        }
                        CALL_DRAW_CEL(cel, mode, 0);
                    }
                    if (((mask & tv) & 1u) == 0 && fow == 0) {
                        cel[8] = 0x0045DF14u; cel[0x0D] = 0;
                        cel[9] = *(const uint32_t *)(uintptr_t)(0x00483F10u + ((tv & 0xF3FFFFFFu) >> 26));
                        cel[0] = sx;
                        int mode = 2;
                        if (y_carry || (((sx & 0xFFFFu) + (G_U32(0x0047AF9Cu) & 0xFFFFu)) & 0x10000u) != 0) {
                            mode = 1;
                            cel[2] = (sx + zoom) & 0xFFFF0000u;
                            cel[7] = (sy + zoom) & 0xFFFF0000u;
                        }
                        CALL_DRAW_CEL(cel, mode, 0);
                    }
                }
            }
            if ((fx_mask & tv) != 0 && (tv & 2u) != 0) {
                int32_t q[8];
                q[0] = (int32_t)sx >> 16;          q[1] = (int32_t)sy >> 16;
                q[2] = (int32_t)(sx + zoom) >> 16; q[3] = q[1];
                q[4] = q[2];                       q[5] = (int32_t)(sy + zoom) >> 16;
                q[6] = q[0];                       q[7] = q[5];
                uint32_t fc = ((const uint32_t *)0x00483E70u)[((G_U32(0x0047A994u) >> 1) + (uint32_t)ty + (uint32_t)tx) & 3u];
                CALL_MAP_QUAD_INT((int32_t *)(uintptr_t)fc, q);
                CALL_DRAW_CEL((uint32_t *)(uintptr_t)fc, 1, 0);
            }
        }
    }

    cel[0x0D] = 8u;
    CALL_DRAW_DOORS();
    CALL_DRAW_OBSTACLES();
    CALL_DRAW_OBJECTS();
    CALL_DRAW_ZONES();
    CALL_DRAW_TERMS();
}
AB_WRAP_V3(0x00435930u, Scanner_DrawBriefingTilesAndOverlays, uint32_t, uint32_t, uint32_t)

/* @va 0x00435E10 @name Scanner_WorldToScreenQuad @status VERIFIED_AB */
static void * __cdecl reimpl_Scanner_WorldToScreenQuad(int32_t wx, int32_t wy, int32_t ww, int32_t wh, uint32_t rot, uint32_t *out_flags) {
    int32_t dx = wx - G_I32(0x00483E60u);
    if (ww + dx < 0 || dx > G_I32(0x0047AFB0u)) return NULL;
    int32_t dy = wy - G_I32(0x00483E64u);
    if (wh + dy < 0 || dy > G_I32(0x0047AFB0u)) return NULL;

    int32_t sx = G_I32(0x00483EF4u) + CALL_MULSF16(dx, G_I32(0x0047AF9Cu));
    int32_t sy = G_I32(0x00483EF8u) + CALL_MULSF16(dy, G_I32(0x0047AF9Cu));
    G_I32(0x00483E88u) = sx;
    G_I32(0x00483E8Cu) = sy;
    reimpl_Scanner_BuildTileRectQuad((int32_t *)0x00483CA8u, sx, sy);

    if (rot == 0) {
        if (out_flags) *out_flags = 0;
    } else if ((rot & 0x3Fu) != 0) {
        int32_t half = (G_I32(0x0047AF9Cu) + 0x10000) >> 1;
        reimpl_Scanner_BuildRotatedSquareQuad((int32_t *)0x00483CA8u, (int32_t)rot, sx + half, sy + half, half);
    } else {
        if (out_flags) *out_flags = 0;
        if (rot == 0x40u) {
            reimpl_Scanner_RotateQuad90((uint32_t *)0x00483CA8u);
            if (out_flags) *out_flags = 0x180u;
        }
        if (rot == 0x80u) {
            if (!out_flags) reimpl_Scanner_RotateQuad180((uint32_t *)0x00483CA8u);
            else { *out_flags = 0x80u; G_U32(0x00483CACu) = G_U32(0x00483CC4u); }
        }
        if (rot == 0xC0u) {
            reimpl_Scanner_RotateQuad270((uint32_t *)0x00483CA8u);
            if (out_flags) *out_flags = 0x140u;
        }
    }
    return (void *)0x00483CA8u;
}
AB_WRAP_R6(0x00435E10u, Scanner_WorldToScreenQuad, void *, int32_t, int32_t, int32_t, int32_t, uint32_t, uint32_t *)

/* @va 0x00435F90 @name Scanner_BuildTileRectQuad @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_BuildTileRectQuad(int32_t *q, int32_t x, int32_t y) {
    int32_t z = G_I32(0x0047AF9Cu);
    q[0] = x >> 16;       q[1] = y >> 16;
    q[2] = (x + z) >> 16; q[3] = y >> 16;
    q[4] = q[2];          q[5] = (y + z) >> 16;
    q[6] = x >> 16;       q[7] = q[5];
}
AB_WRAP_V3(0x00435F90u, Scanner_BuildTileRectQuad, int32_t *, int32_t, int32_t)

/* @va 0x00435FE0 @name Scanner_RotateQuad270 @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_RotateQuad270(uint32_t *q) {
    uint32_t x3 = q[6], y3 = q[7];
    q[6] = q[4]; q[7] = q[5];
    q[4] = q[2]; q[5] = q[3];
    q[2] = q[0]; q[3] = q[1];
    q[0] = x3;   q[1] = y3;
}
AB_WRAP_V1(0x00435FE0u, Scanner_RotateQuad270, uint32_t *)

/* @va 0x00436030 @name Scanner_RotateQuad180 @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_RotateQuad180(uint32_t *q) {
    uint32_t t0 = q[6], t1 = q[7]; q[6] = q[2]; q[7] = q[3]; q[2] = t0; q[3] = t1;
    t0 = q[4]; t1 = q[5]; q[4] = q[0]; q[5] = q[1]; q[0] = t0; q[1] = t1;
}
AB_WRAP_V1(0x00436030u, Scanner_RotateQuad180, uint32_t *)

/* @va 0x00436090 @name Scanner_RotateQuad90 @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_RotateQuad90(uint32_t *q) {
    uint32_t x3 = q[6], y3 = q[7];
    q[6] = q[0]; q[7] = q[1];
    q[0] = q[2]; q[1] = q[3];
    q[2] = q[4]; q[3] = q[5];
    q[4] = x3;   q[5] = y3;
}
AB_WRAP_V1(0x00436090u, Scanner_RotateQuad90, uint32_t *)

/* @va 0x004360E0 @name Scanner_DrawGasGaugeOverlay @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawGasGaugeOverlay(void) {
    CALL_DRAW_CEL((uint32_t *)G_PTR(0x00483EB4u), 0, 0);
}
AB_WRAP_V0(0x004360E0u, Scanner_DrawGasGaugeOverlay)

/* @va 0x00436100 @name Scanner_DrawStaticInterference @status VERIFIED_AB */
static void __cdecl reimpl_Scanner_DrawStaticInterference(void) {
    int32_t cnt = (int32_t)(CALL_RAND_FAST() & 7u) + 2;
    for (int32_t i = 0; i < cnt; ++i) {
        int32_t r1 = (int32_t)(CALL_RAND_FAST() & 0x3Fu);
        int32_t r2 = (int32_t)(CALL_RAND_FAST() & 0x3Fu);
        int32_t q[8] = { r1 - 0x0C, r2 - 0x0C, r1 + 0x1C, r2 - 0x0C, r1 + 0x1C, r2 + 0x1C, r1 - 0x0C, r2 + 0x1C };
        CALL_MAP_QUAD_INT((int32_t *)G_PTR(0x00483F84u), q);
        CALL_DRAW_CEL((uint32_t *)G_PTR(0x00483F84u), 0, 0);
    }
}
AB_WRAP_V0(0x00436100u, Scanner_DrawStaticInterference)

void reimpl_register_scanner_a(void) {
    AB_REG(0x0041CC50u, Scanner_UpdateTerminatorVision, 0);
    AB_REG(0x0041CD30u, Scanner_CastVisionFan, 0);
    AB_REG(0x0041CEB0u, Scanner_CastVisionRay, 0);
    AB_REG(0x00433E80u, Scanner_InitMissionState, 0);
    AB_REG(0x00434790u, Scanner_InitAssets, 2);
    AB_REG(0x00434950u, Scanner_RenderSurface, 2);
    AB_REG(0x00434D20u, Scanner_RenderBriefingMap, 2);
    AB_REG(0x00434F50u, Scanner_StepMiniSweepQuad, 0);
    AB_REG(0x00434FD0u, Scanner_BuildRotatedSquareQuad, 2);
    AB_REG(0x004350B0u, Scanner_TransformQuadVertices, 2);
    AB_REG(0x00435160u, Scanner_MapCelExpandedQuad, 2);
    AB_REG(0x004351A0u, Scanner_ExpandQuadMaxEdges, 2);
    AB_REG(0x00435280u, Scanner_DrawMapTilesAndOverlays, 2);
    AB_REG(0x00435930u, Scanner_DrawBriefingTilesAndOverlays, 2);
    AB_REG(0x00435E10u, Scanner_WorldToScreenQuad, 2);
    AB_REG(0x00435F90u, Scanner_BuildTileRectQuad, 2);
    AB_REG(0x00435FE0u, Scanner_RotateQuad270, 2);
    AB_REG(0x00436030u, Scanner_RotateQuad180, 2);
    AB_REG(0x00436090u, Scanner_RotateQuad90, 2);
    AB_REG(0x004360E0u, Scanner_DrawGasGaugeOverlay, 2);
    AB_REG(0x00436100u, Scanner_DrawStaticInterference, 2);
}
