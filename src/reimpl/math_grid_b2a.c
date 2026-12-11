/*
 * math_grid_b2a.c - Phase 2 Batch 2A: MathGrid leaf, occupancy, step, and nav-cost helpers.
 */
#include "host/ab_verify.h"

#include <math.h>
#include <stdint.h>

static int32_t call_mul_sf16(int32_t a, int32_t b) {
    return ((int32_t (__cdecl *)(int32_t, int32_t))SH_FN(0x00417150u))(a, b);
}

/* @va 0x00417130 @name Math_MulUF16 @status REIMPL */
static uint32_t __cdecl reimpl_Math_MulUF16(uint32_t a, uint32_t b) {
    return (uint32_t)(((uint64_t)a * (uint64_t)b) >> 16);
}
AB_WRAP_R2(0x00417130u, Math_MulUF16, uint32_t, uint32_t, uint32_t)

/* @va 0x004171D0 @name Math_DivUF16 @status REIMPL */
static uint32_t __cdecl reimpl_Math_DivUF16(uint32_t a, uint32_t b) {
    if (b == 0) return a;
    if (b >= 0x10000u) return (uint32_t)(((uint64_t)a << 16) / (uint64_t)b);
    uint32_t q = a / b;
    uint32_t r = a % b;
    return (q << 16) + (uint32_t)(((uint64_t)r << 16) / (uint64_t)b);
}
AB_WRAP_R2(0x004171D0u, Math_DivUF16, uint32_t, uint32_t, uint32_t)

/* @va 0x0041C580 @name UpdateGridOccupancy @status REIMPL */
static void __cdecl reimpl_UpdateGridOccupancy(void) {
    uint32_t mask = (*(const uint8_t *)0x004A284Cu == 0) ? 0x00287F3Cu : 0x0028003Cu;
    ((void (__cdecl *)(uint32_t *, uint32_t))SH_FN(0x0041C770u))((uint32_t *)0x00460518u, mask);
    ((void (__cdecl *)(void))SH_FN(0x004200B0u))();
    ((void (__cdecl *)(void))SH_FN(0x00432790u))();
    ((void (__cdecl *)(void))SH_FN(0x00432EE0u))(); /* Door_MarkTileFlags */
    ((void (__cdecl *)(void))SH_FN(0x00409970u))();
    ((void (__cdecl *)(void))SH_FN(0x0040C530u))();
    uint32_t *special = (uint32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)0x0045D198u);
    if (special) *special |= 0xC0u;
    if (*(const uint8_t *)0x004A284Cu == 0) {
        uint32_t g2mask = (*(const uint8_t *)0x0045BBB8u == 0) ? 0xF0000000u : 0xD0000000u;
        *(uint8_t *)0x0045BBB8u = 0;
        ((void (__cdecl *)(uint32_t *, uint32_t))SH_FN(0x0041C770u))((uint32_t *)0x00467A48u, g2mask);
        ((void (__cdecl *)(void))SH_FN(0x0041CC50u))();
    }
}
AB_WRAP_V0(0x0041C580u, UpdateGridOccupancy)

/* @va 0x0041C640 @name Grid_ReadCellSafe @status REIMPL */
static uint32_t __cdecl reimpl_Grid_ReadCellSafe(const uint32_t *cell, int32_t x, int32_t y) {
    int32_t w = *(const int32_t *)0x0046050Cu;
    int32_t h = *(const int32_t *)0x00460510u;
    if (x >= 0 && x < w && y >= 0 && y < h) return *cell;
    return 0xF0100001u;
}
AB_WRAP_R3(0x0041C640u, Grid_ReadCellSafe, uint32_t, const uint32_t *, int32_t, int32_t)

/* @va 0x0041C710 @name Grid_PosToHulkPtr @status REIMPL */
static uint32_t *__cdecl reimpl_Grid_PosToHulkPtr(int32_t x, int32_t y) {
    int32_t w = *(const int32_t *)0x0046050Cu;
    return (uint32_t *)0x00460518u + (y >> 16) * w + (x >> 16);
}
AB_WRAP_R2(0x0041C710u, Grid_PosToHulkPtr, uint32_t *, int32_t, int32_t)

/* @va 0x0041C730 @name Grid_HulkPtrToX @status REIMPL */
static int32_t __cdecl reimpl_Grid_HulkPtrToX(uint32_t ptr) {
    int32_t w = *(const int32_t *)0x0046050Cu;
    return ((int32_t)(ptr - 0x00460518u) >> 2) % w;
}
AB_WRAP_R1(0x0041C730u, Grid_HulkPtrToX, int32_t, uint32_t)

/* @va 0x0041C750 @name Grid_HulkPtrToY @status REIMPL */
static int32_t __cdecl reimpl_Grid_HulkPtrToY(uint32_t ptr) {
    int32_t w = *(const int32_t *)0x0046050Cu;
    return ((int32_t)(ptr - 0x00460518u) >> 2) / w;
}
AB_WRAP_R1(0x0041C750u, Grid_HulkPtrToY, int32_t, uint32_t)

/* @va 0x0041C770 @name Grid_ClearBitsActiveTiles @status REIMPL */
static void __cdecl reimpl_Grid_ClearBitsActiveTiles(uint32_t *grid, uint32_t mask) {
    const uint32_t *rle = (const uint32_t *)0x0049DBC0u;
    uint32_t entry;
    while ((entry = *rle++) != 0) {
        grid += (entry & 0xFFFFu);
        uint32_t cnt = entry >> 16;
        while (cnt--) *grid++ &= ~mask;
    }
}
AB_WRAP_V2(0x0041C770u, Grid_ClearBitsActiveTiles, uint32_t *, uint32_t)

/* @va 0x0041C7C0 @name Grid_SetBitsActiveTiles @status REIMPL */
static void __cdecl reimpl_Grid_SetBitsActiveTiles(uint32_t *grid, uint32_t mask) {
    const uint32_t *rle = (const uint32_t *)0x0049DBC0u;
    uint32_t entry;
    while ((entry = *rle++) != 0) {
        grid += (entry & 0xFFFFu);
        uint32_t cnt = entry >> 16;
        while (cnt--) *grid++ |= mask;
    }
}
AB_WRAP_V2(0x0041C7C0u, Grid_SetBitsActiveTiles, uint32_t *, uint32_t)

/* @va 0x0041CB50 @name Nav_FindNodeByHulkPtr @status REIMPL */
static uint32_t *__cdecl reimpl_Nav_FindNodeByHulkPtr(uint32_t hulk_ptr) {
    uint32_t *node = (uint32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)0x0049DBA0u);
    while (*node != 0) {
        if (*node == hulk_ptr) return node;
        node += 11;
    }
    return NULL;
}
AB_WRAP_R1(0x0041CB50u, Nav_FindNodeByHulkPtr, uint32_t *, uint32_t)

/* @va 0x0041D370 @name Nav_AddFlameGridCosts @status REIMPL */
static void __cdecl reimpl_Nav_AddFlameGridCosts(uint8_t shift) {
    const int32_t *f = (const int32_t *)0x0045BBF0u;
    for (int i = 0; i < 60; ++i, f += 6) {
        uint32_t *cell = (uint32_t *)(uintptr_t)f[0];
        if (!cell) continue;
        uint32_t cur = *cell;
        int32_t cost = (f[3] >> (shift & 0x1F)) + 1 + (int32_t)((cur & 0x7F00u) >> 8);
        if (cost > 0x7F) cost = 0x7F;
        *cell = (cur & ~0x7F00u) | ((uint32_t)cost << 8);
    }
}
AB_WRAP_V1(0x0041D370u, Nav_AddFlameGridCosts, uint8_t)

/* @va 0x0041D3D0 @name Nav_AddDoorGridCosts @status REIMPL */
static void __cdecl reimpl_Nav_AddDoorGridCosts(uint32_t mask, int32_t penalty) {
    const uint32_t *d = (const uint32_t *)0x0046EF78u;
    for (int i = 0; i < 41; ++i, d += 9) {
        if ((d[0] & 0x80800F3Fu) == (mask | 0x80000000u)) {
            uint32_t *cell = (uint32_t *)(uintptr_t)d[3];
            uint32_t cur = *cell;
            uint32_t cost = ((cur & 0x7F00u) >> 8) + (uint32_t)penalty;
            if (cost > 0x7Fu) cost = 0x7Fu;
            *cell = (cur & ~0x7F00u) | (cost << 8);
        }
    }
}
AB_WRAP_V2(0x0041D3D0u, Nav_AddDoorGridCosts, uint32_t, int32_t)

/* @va 0x0041DF70 @name Nav_CheckFirstEdgeIsVent @status REIMPL */
static void __cdecl reimpl_Nav_CheckFirstEdgeIsVent(const uint8_t *start_node, const uint8_t *edge) {
    int32_t idx = (int32_t)(edge - (const uint8_t *)(uintptr_t)(*(const uint32_t *)(start_node + 0x24))) / 0x1C;
    *(uint8_t *)0x0049E390u = (idx >= (int32_t)start_node[0x14]) ? 1 : 0;
}
AB_WRAP_V2(0x0041DF70u, Nav_CheckFirstEdgeIsVent, const uint8_t *, const uint8_t *)

/* @va 0x0041E200 @name Grid_StepHulkPtr @status REIMPL */
static uint32_t __cdecl reimpl_Grid_StepHulkPtr(uint32_t ptr, int32_t angle) {
    int32_t w = *(const int32_t *)0x0046050Cu;
    switch ((uint32_t)(angle + 0x20) & 0xC0u) {
    case 0x00: return ptr - (uint32_t)(w * 4);
    case 0x40: return ptr + 4u;
    case 0x80: return ptr + (uint32_t)(w * 4);
    case 0xC0: return ptr - 4u;
    }
    return ptr;
}
AB_WRAP_R2(0x0041E200u, Grid_StepHulkPtr, uint32_t, uint32_t, int32_t)

/* @va 0x0041E930 @name Math_BoundedDistToEntity @status REIMPL */
static int32_t __cdecl reimpl_Math_BoundedDistToEntity(int32_t x, int32_t y, const int32_t *ent, int32_t max_dist) {
    int32_t dx = x - ent[1];
    if (dx < 0) dx = -dx;
    if (dx >= max_dist) return max_dist;
    int32_t dy = y - ent[2];
    if (dy < 0) dy = -dy;
    if (dy >= max_dist) return max_dist;
    if (dy < 0x4000) return dx;
    if (dx < 0x4000) return dy;
    int32_t s = call_mul_sf16(dy, dy) + call_mul_sf16(dx, dx);
    int32_t d = (int32_t)(sqrt((double)s * (1.0 / 65536.0)) * 65536.0);
    return (d < max_dist) ? d : max_dist;
}
AB_WRAP_R4(0x0041E930u, Math_BoundedDistToEntity, int32_t, int32_t, int32_t, const int32_t *, int32_t)

/* @va 0x00420EE0 @name Move_ProjectForwardStep @status REIMPL */
static void __cdecl reimpl_Move_ProjectForwardStep(uint32_t *ent, int32_t dist) {
    uint32_t flags = ent[0];
    if (flags & 0x08000000u) dist = -dist;
    const int32_t *sin_tbl = (const int32_t *)(uintptr_t)(*(const uint32_t *)(uintptr_t)0x0049D5A0u);
    *(int32_t *)0x0049D4E4u = call_mul_sf16(dist, sin_tbl[flags & 0xFFu]);
    *(int32_t *)0x0049D3D4u = -call_mul_sf16(dist, sin_tbl[(flags + 0x40u) & 0xFFu]);
    ((void (__cdecl *)(uint32_t *))SH_FN(0x00420F50u))(ent);
}
static AbSlot *s_ab_Move_ProjectForwardStep;
static void __cdecl ab_Move_ProjectForwardStep(uint32_t *ent, int32_t dist) {
    int full = 0;
    if (!ab_enter(s_ab_Move_ProjectForwardStep, &full)) { reimpl_Move_ProjectForwardStep(ent, dist); return; }
    ab_track_ptr(ent, 16);
    ab_before_orig(s_ab_Move_ProjectForwardStep, full);
    ((void (__cdecl *)(uint32_t *, int32_t))0x00420EE0u)(ent, dist);
    ab_after_orig(s_ab_Move_ProjectForwardStep, full);
    reimpl_Move_ProjectForwardStep(ent, dist);
    ab_after_reimpl(s_ab_Move_ProjectForwardStep, full, 0, 0);
}

/* @va 0x00420F50 @name Move_ApplyDeltaAndUpdateTile @status REIMPL */
static void __cdecl reimpl_Move_ApplyDeltaAndUpdateTile(int32_t *ent) {
    uint32_t nx = (uint32_t)ent[1] + *(const uint32_t *)0x0049D4E4u;
    int32_t  ny = ent[2] + *(const int32_t *)0x0049D3D4u;
    if (((uint32_t)ent[1] & 0xFFFF0000u) != nx) {
        int32_t w = *(const int32_t *)0x0046050Cu;
        ent[3] = (int32_t)(0x00460518u + (uint32_t)(((ny >> 16) * w + ((int32_t)nx >> 16)) * 4));
    }
    ent[1] = (int32_t)nx;
    ent[2] = ny;
}
static AbSlot *s_ab_Move_ApplyDeltaAndUpdateTile;
static void __cdecl ab_Move_ApplyDeltaAndUpdateTile(int32_t *ent) {
    int full = 0;
    if (!ab_enter(s_ab_Move_ApplyDeltaAndUpdateTile, &full)) { reimpl_Move_ApplyDeltaAndUpdateTile(ent); return; }
    ab_track_ptr(ent, 16);
    ab_before_orig(s_ab_Move_ApplyDeltaAndUpdateTile, full);
    ((void (__cdecl *)(int32_t *))0x00420F50u)(ent);
    ab_after_orig(s_ab_Move_ApplyDeltaAndUpdateTile, full);
    reimpl_Move_ApplyDeltaAndUpdateTile(ent);
    ab_after_reimpl(s_ab_Move_ApplyDeltaAndUpdateTile, full, 0, 0);
}

/* @va 0x00420FA0 @name Move_ClampDeltaXToTileMargin @status REIMPL */
static void __cdecl reimpl_Move_ClampDeltaXToTileMargin(uint32_t xpos, int32_t radius) {
    if (*(const int32_t *)0x0049D4C8u < 0) {
        *(int32_t *)0x0049D4E4u = (radius - (int32_t)(xpos & 0xFFFFu)) + 1;
    } else {
        *(int32_t *)0x0049D4E4u = (0xFFFF - (int32_t)(xpos & 0xFFFFu)) - radius;
    }
}
AB_WRAP_V2(0x00420FA0u, Move_ClampDeltaXToTileMargin, uint32_t, int32_t)

/* @va 0x00420FE0 @name Move_ClampDeltaYToTileMargin @status REIMPL */
static void __cdecl reimpl_Move_ClampDeltaYToTileMargin(uint32_t ypos, int32_t radius) {
    if (*(const int32_t *)0x0049D3C8u < 0) {
        *(int32_t *)0x0049D3D4u = (radius - (int32_t)(ypos & 0xFFFFu)) + 1;
    } else {
        *(int32_t *)0x0049D3D4u = (0xFFFF - (int32_t)(ypos & 0xFFFFu)) - radius;
    }
}
AB_WRAP_V2(0x00420FE0u, Move_ClampDeltaYToTileMargin, uint32_t, int32_t)

/* @va 0x004289D0 @name Math_AbsInt @status REIMPL */
static int32_t __cdecl reimpl_Math_AbsInt(int32_t v) {
    return (v < 0) ? -v : v;
}
AB_WRAP_R1(0x004289D0u, Math_AbsInt, int32_t, int32_t)

/* @va 0x00429950 @name Math_ByteSwap32 @status REIMPL */
static uint32_t __cdecl reimpl_Math_ByteSwap32(uint32_t v) {
    return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
           ((v & 0x00FF0000u) >> 8)  | ((v & 0xFF000000u) >> 24);
}
AB_WRAP_R1(0x00429950u, Math_ByteSwap32, uint32_t, uint32_t)

void reimpl_register_math_grid_b2a(void) {
    AB_REG(0x00417130u, Math_MulUF16,                 1);
    AB_REG(0x004171D0u, Math_DivUF16,                 1);
    AB_REG(0x0041C580u, UpdateGridOccupancy,          0);
    AB_REG(0x0041C640u, Grid_ReadCellSafe,            1);
    AB_REG(0x0041C710u, Grid_PosToHulkPtr,            1);
    AB_REG(0x0041C730u, Grid_HulkPtrToX,              1);
    AB_REG(0x0041C750u, Grid_HulkPtrToY,              1);
    AB_REG(0x0041C770u, Grid_ClearBitsActiveTiles,    0);
    AB_REG(0x0041C7C0u, Grid_SetBitsActiveTiles,      0);
    AB_REG(0x0041CB50u, Nav_FindNodeByHulkPtr,        1);
    AB_REG(0x0041D370u, Nav_AddFlameGridCosts,        0);
    AB_REG(0x0041D3D0u, Nav_AddDoorGridCosts,         0);
    AB_REG(0x0041DF70u, Nav_CheckFirstEdgeIsVent,     0);
    AB_REG(0x0041E200u, Grid_StepHulkPtr,             1);
    AB_REG(0x0041E930u, Math_BoundedDistToEntity,     1);
    AB_REG(0x00420EE0u, Move_ProjectForwardStep,      0);
    AB_REG(0x00420F50u, Move_ApplyDeltaAndUpdateTile, 0);
    AB_REG(0x00420FA0u, Move_ClampDeltaXToTileMargin, 0);
    AB_REG(0x00420FE0u, Move_ClampDeltaYToTileMargin, 0);
    AB_REG(0x004289D0u, Math_AbsInt,                  1);
    AB_REG(0x00429950u, Math_ByteSwap32,              1);
}
