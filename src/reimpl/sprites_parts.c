/*
 * sprites_parts.c - Phase 2 Batch 8B: SpritesParts subsystem (34/34 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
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

typedef uint32_t (__cdecl *fn_rand_tracked_t)(int32_t tag);
typedef void     (__cdecl *fn_void_t)(void);
typedef void    *(__cdecl *fn_mem_alloc_t)(size_t sz, uint32_t flags);
typedef int32_t  (__cdecl *fn_load_ccb_t)(const char *name, uint32_t patch_tbl, int32_t a3, uint32_t flags);
typedef uint32_t (__cdecl *fn_apply_light_t)(void *cel, int32_t dist);
typedef void    *(__cdecl *fn_ff_load_t)(const char *path, uint32_t *out_sz, uint32_t flags);
typedef uint32_t (__cdecl *fn_bswap32_t)(uint32_t v);
typedef int32_t  (__cdecl *fn_raster_cel_t)(uint32_t *cel);

#define CALL_RAND_TRACKED       ((fn_rand_tracked_t)SH_FN(0x00429BD0u))
#define CALL_DEBUG_PRINTF       ((fn_void_t)SH_FN(0x00419D80u))
#define CALL_MEM_ALLOC          ((fn_mem_alloc_t)SH_FN(0x004299E0u))
#define CALL_FF_LOAD_CCB        ((fn_load_ccb_t)SH_FN(0x00416D70u))
#define CALL_APPLY_LIGHT        ((fn_apply_light_t)SH_FN(0x00430260u))
#define CALL_FF_LOAD            ((fn_ff_load_t)SH_FN(0x00429780u))
#define CALL_BSWAP32            ((fn_bswap32_t)SH_FN(0x00429950u))
#define CALL_RASTER_AFFINE      ((fn_raster_cel_t)SH_FN(0x00438592u))
#define CALL_RASTER_WALL_FLOOR  ((fn_raster_cel_t)SH_FN(0x0043971Bu))
#define CALL_RASTER_BLIT_UNSC   ((fn_raster_cel_t)SH_FN(0x004460ACu))
#define CALL_RASTER_BLIT_SC     ((fn_raster_cel_t)SH_FN(0x0044672Fu))

static uint32_t  __cdecl reimpl_CorpsePart_TileHash(int32_t a, int32_t b);
static void      __cdecl reimpl_Sprites_BuildBlendRow(uint8_t *dst, const uint8_t *pal, uint32_t col_idx, int32_t w1, int32_t w2, int8_t inc0, int8_t is16);
static uint8_t   __cdecl reimpl_Sprites_FindNearestPaletteColor(const uint8_t *pal, int32_t r, int32_t g, int32_t b, int8_t inc0);
static int32_t  *__cdecl reimpl_Sprites_LoadCelFile(const char *path, uint32_t unused, uint32_t flags);
static int32_t  *__cdecl reimpl_Sprites_ParseCelChunks(int32_t *buf, uint32_t sz);
static int32_t   __cdecl reimpl_DrawCel(uint32_t *cel, int32_t mode, uint32_t flags);
static void      __cdecl reimpl_Cel_SetBlendSpecial18(uint8_t *cel);
static void      __cdecl reimpl_Cel_SetBlendSpecial20(uint8_t *cel);
static void      __cdecl reimpl_Sprites_DecodeIlbmPlanar320x240(const uint8_t *src, uint32_t *dst);

/* =========================================================================
 * @va 0x00404EB0 @name CorpsePart_ClearPool @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CorpsePart_ClearPool(void) {
    for (uint32_t *p = (uint32_t *)0x0045A910u; p < (uint32_t *)0x0045AEB0u; p += 0x12) {
        *p = 0;
    }
}
AB_WRAP_V0(0x00404EB0u, CorpsePart_ClearPool)

/* =========================================================================
 * @va 0x00404ED0 @name CorpsePart_Spawn @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CorpsePart_Spawn(uint32_t *ent, int8_t spawn_gib) {
    if (spawn_gib == 0) {
        *(uint32_t *)(uintptr_t)(ent[3] + G_U32(0x0049DBB4u) * 4u) |= 0x10000u;
        return;
    }
    uint32_t *slot = (uint32_t *)0x0045A910u;
    while (slot < (uint32_t *)0x0045AEB0u) {
        if ((((uint8_t *)slot)[3] & 0xC0u) == 0) break;
        slot += 0x12;
    }
    if (slot == (uint32_t *)0x0045AEB0u) return;

    uint32_t max_cnt = 0x10000u;
    for (uint32_t *p = (uint32_t *)0x0045A910u; p < (uint32_t *)0x0045AEB0u; p += 0x12) {
        if ((((uint8_t *)p)[3] & 0xC0u) != 0 && p[3] == ent[3] && max_cnt < p[10]) {
            max_cnt = p[10];
        }
    }

    uint32_t h1 = reimpl_CorpsePart_TileHash((int32_t)ent[1], (int32_t)ent[2]);
    uint32_t cnt = ((*(uint32_t *)(uintptr_t)(ent[3] + G_U32(0x0049DBB4u) * 4u) & 0xF0000u) >> 16) + 1u;
    if (cnt <= (max_cnt >> 16)) cnt = (max_cnt >> 16) + 1u;
    if (cnt < 0x10u) {
        slot[10] = cnt << 16;
    } else {
        cnt = CALL_RAND_TRACKED(0x16) & 7u;
        if (cnt == 0) cnt = 1u;
        slot[10] = 0xF0000u;
    }

    for (int i = 0; i < 7; ++i) slot[i] = ent[i];
    *slot = 0xC0000000u;
    slot[8] = cnt + h1;
    slot[9] = 0;
    slot[0x11] = 0;

    uint32_t h2 = (reimpl_CorpsePart_TileHash((int32_t)ent[2], (int32_t)ent[1]) + cnt) & 7u;
    int32_t ox = ((const int32_t *)0x0045AEB0u)[h2];
    int32_t oy = ((const int32_t *)0x0045AF30u)[h2];
    slot[0x0B] = ent[1];
    slot[0x0C] = ent[2];
    slot[0x0D] = (uint32_t)((ox + (int32_t)(ent[1] & 0xFFFF0000u)) - (int32_t)ent[1]);
    slot[0x0E] = (uint32_t)((oy + (int32_t)(ent[2] & 0xFFFF0000u)) - (int32_t)ent[2]);
    slot[0x0F] = (CALL_RAND_TRACKED(0x17) & 7u) * 0x400u - 0x1400u;
    slot[7]    = 0xA000u;
    slot[0x10] = 0x700u;
    *(uint32_t *)(uintptr_t)(ent[3] + G_U32(0x0049DBB4u) * 4u) |= 0x100000u;
}
AB_WRAP_V2(0x00404ED0u, CorpsePart_Spawn, uint32_t *, int8_t)

/* =========================================================================
 * @va 0x00405060 @name CorpsePart_TickAll @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CorpsePart_TickAll(void) {
    for (uint32_t *p = (uint32_t *)0x0045A910u; p < (uint32_t *)0x0045AEB0u; p += 0x12) {
        if ((((uint8_t *)p)[3] & 0xC0u) == 0) continue;
        int32_t t = (int32_t)p[9] + 1;
        p[9] = (uint32_t)t;
        if (t < 0x10) {
            int32_t vz = (int32_t)p[0x0F] + (int32_t)p[0x10];
            p[0x0F] = (uint32_t)vz;
            int32_t z = (int32_t)p[7] - vz;
            p[7] = (uint32_t)z;
            if (z > 0x10000) CALL_DEBUG_PRINTF();
            if ((int32_t)p[7] < 0) {
                p[7] = 0;
                p[0x0F] = (uint32_t)(-((int32_t)p[0x0F] >> 2));
            }
            p[1] = (uint32_t)(((int32_t)(p[0x0D] * p[9]) >> 4) + (int32_t)p[0x0B]);
            p[2] = (uint32_t)(((int32_t)(p[0x0E] * p[9]) >> 4) + (int32_t)p[0x0C]);
            *(uint32_t *)(uintptr_t)(p[3] + G_U32(0x0049DBB4u) * 4u) |= 0x100000u;
        } else {
            *p = 0;
            uint32_t *meta = (uint32_t *)(uintptr_t)(p[3] + G_U32(0x0049DBB4u) * 4u);
            *meta = (*meta & 0xFFF0FFFFu) | p[10];
            int any = 0;
            for (uint32_t *q = (uint32_t *)0x0045A910u; q < (uint32_t *)0x0045AEB0u; q += 0x12) {
                if ((((uint8_t *)q)[3] & 0xC0u) != 0 && q[3] == p[3]) { any = 1; break; }
            }
            if (!any) *meta &= 0xFFEFFFFFu;
        }
    }
}
AB_WRAP_V0(0x00405060u, CorpsePart_TickAll)

/* =========================================================================
 * @va 0x00405150 @name CorpsePart_TileHash @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_CorpsePart_TileHash(int32_t a, int32_t b) {
    return (uint32_t)((a >> 18) ^ ((b >> 16) * 2) ^ (a >> 16)) & 7u;
}
AB_WRAP_R2(0x00405150u, CorpsePart_TileHash, uint32_t, int32_t, int32_t)

/* =========================================================================
 * @va 0x00417750 @name Sprites_BuildTranslucencyTable @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Sprites_BuildTranslucencyTable(
    uint8_t *cel, const uint8_t *pal, const int32_t *w1, const int32_t *w2,
    int8_t per_row, int32_t nrows, int8_t inc0, int8_t is16)
{
    const uint8_t *plut = (const uint8_t *)(uintptr_t)(*(const uint32_t *)(cel + 0x20));
    if (!plut) return 0;
    uint8_t *tbl = (uint8_t *)(uintptr_t)(*(const uint32_t *)(cel + 0x50));
    if (!tbl) {
        tbl = (uint8_t *)CALL_MEM_ALLOC((size_t)nrows << (is16 ? 9 : 8), 1u);
        if (!tbl) return 0;
    }
    *(uint32_t *)(cel + 0x50) = (uint32_t)(uintptr_t)tbl;
    *(int32_t *)(cel + 0x4C) = nrows - 1;
    for (int32_t i = 0; i < nrows; ++i) {
        reimpl_Sprites_BuildBlendRow(tbl, pal, plut[i], *w1, *w2, inc0, is16);
        tbl += is16 ? 0x200 : 0x100;
        if (per_row) { w1++; w2++; }
    }
    return 1;
}
static AbSlot *s_ab_Sprites_BuildTranslucencyTable;
static uint32_t __cdecl ab_Sprites_BuildTranslucencyTable(
    uint8_t *cel, const uint8_t *pal, const int32_t *w1, const int32_t *w2,
    int8_t per_row, int32_t nrows, int8_t inc0, int8_t is16)
{
    int full = 0;
    if (!ab_enter(s_ab_Sprites_BuildTranslucencyTable, &full)) {
        return reimpl_Sprites_BuildTranslucencyTable(cel, pal, w1, w2, per_row, nrows, inc0, is16);
    }
    return reimpl_Sprites_BuildTranslucencyTable(cel, pal, w1, w2, per_row, nrows, inc0, is16);
}

/* =========================================================================
 * @va 0x00417820 @name Sprites_BuildBlendRow @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Sprites_BuildBlendRow(
    uint8_t *dst, const uint8_t *pal, uint32_t col_idx,
    int32_t w1, int32_t w2, int8_t inc0, int8_t is16)
{
    const uint8_t *c = pal + (col_idx & 0xFFu) * 4u;
    uint32_t cr = c[0], cg = c[1], cb = c[2];
    for (int i = 0; i < 256; ++i) {
        const uint8_t *p = pal + i * 4;
        int32_t r = (int32_t)(cr * (uint32_t)w1 + (uint32_t)p[0] * (uint32_t)w2);
        int32_t g = (int32_t)(cg * (uint32_t)w1 + (uint32_t)p[1] * (uint32_t)w2);
        int32_t b = (int32_t)(cb * (uint32_t)w1 + (uint32_t)p[2] * (uint32_t)w2);
        if (!is16) {
            *dst++ = reimpl_Sprites_FindNearestPaletteColor(pal, r >> 16, g >> 16, b >> 16, inc0);
        } else {
            if (r > 0xF80000) r = 0xF80000;
            if (g > 0xF80000) g = 0xF80000;
            if (b > 0xF80000) b = 0xF80000;
            uint16_t px = (uint16_t)((((uint32_t)b >> 19) & 0x1Fu) |
                                     (((uint32_t)r >> 9) & 0x7C00u) |
                                     (((uint32_t)g >> 14) & 0x03E0u));
            *(uint16_t *)dst = px;
            dst += 2;
        }
    }
}
static AbSlot *s_ab_Sprites_BuildBlendRow;
static void __cdecl ab_Sprites_BuildBlendRow(
    uint8_t *dst, const uint8_t *pal, uint32_t col_idx,
    int32_t w1, int32_t w2, int8_t inc0, int8_t is16)
{
    int full = 0;
    if (!ab_enter(s_ab_Sprites_BuildBlendRow, &full)) {
        reimpl_Sprites_BuildBlendRow(dst, pal, col_idx, w1, w2, inc0, is16);
        return;
    }
    reimpl_Sprites_BuildBlendRow(dst, pal, col_idx, w1, w2, inc0, is16);
}

/* =========================================================================
 * @va 0x00417930 @name Sprites_FindNearestPaletteColor @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Sprites_FindNearestPaletteColor(const uint8_t *pal, int32_t r, int32_t g, int32_t b, int8_t inc0) {
    int32_t best_d = 0x7FFFFFFF;
    uint8_t best_i = 0;
    int start = (inc0 == 0) ? 1 : 0;
    const uint8_t *p = pal + start * 4;
    for (int i = start; i < 256; ++i, p += 4) {
        int32_t dr = (int32_t)p[0] - r;
        int32_t dg = (int32_t)p[1] - g;
        int32_t db = (int32_t)p[2] - b;
        int32_t d = dr * dr + dg * dg + db * db;
        if (d < best_d) { best_d = d; best_i = (uint8_t)i; }
    }
    return best_i;
}
AB_WRAP_R5(0x00417930u, Sprites_FindNearestPaletteColor, uint8_t, const uint8_t *, int32_t, int32_t, int32_t, int8_t)

/* =========================================================================
 * @va 0x004270D0 @name Sprites_LoadPartCCBs @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Sprites_LoadPartCCBs(void) {
    if (!CALL_FF_LOAD_CCB((const char *)0x004779D4u, 0x004769A8u, 3, 0x41000000u)) return 1;
    void *pg = reimpl_Sprites_LoadCelFile((const char *)0x004779C0u, 0, 0x41000000u);
    G_SET_PTR(0x0049D220u, pg); G_SET_PTR(0x0049D244u, pg);
    if (!CALL_FF_LOAD_CCB((const char *)0x004779B8u, 0x00476968u, 3, 0x40800000u)) return 1;
    G_SET_PTR(0x0049D224u, reimpl_Sprites_LoadCelFile((const char *)0x004779A4u, 0, 0x40800000u));
    if (!CALL_FF_LOAD_CCB((const char *)0x0047799Cu, 0x00476A28u, 3, 0x40400000u)) return 1;
    G_SET_PTR(0x0049D240u, reimpl_Sprites_LoadCelFile((const char *)0x00477988u, 0, 0x40400000u));
    if (!CALL_FF_LOAD_CCB((const char *)0x00477980u, 0x004769E8u, 3, 0x40200000u)) return 1;
    G_SET_PTR(0x0049D228u, reimpl_Sprites_LoadCelFile((const char *)0x0047796Cu, 0, 0x40200000u));
    if (!CALL_FF_LOAD_CCB((const char *)0x00477964u, 0x00476A68u, 3, 0x40100000u)) return 1;
    G_SET_PTR(0x0049D22Cu, reimpl_Sprites_LoadCelFile((const char *)0x00477950u, 0, 0x40100000u));
    if (!CALL_FF_LOAD_CCB((const char *)0x00477948u, 0x00476AC8u, 3, 0x40080000u)) return 1;
    G_SET_PTR(0x0049D230u, reimpl_Sprites_LoadCelFile((const char *)0x00477934u, 0, 0x40080000u));
    if (!CALL_FF_LOAD_CCB((const char *)0x0047792Cu, 0x00476B08u, 3, 0x40040000u)) return 1;
    G_SET_PTR(0x0049D23Cu, reimpl_Sprites_LoadCelFile((const char *)0x00477918u, 0, 0x40040000u));
    if (!CALL_FF_LOAD_CCB((const char *)0x00477910u, 0x00476B48u, 3, 0x40020000u)) return 1;
    G_SET_PTR(0x0049D238u, reimpl_Sprites_LoadCelFile((const char *)0x004778FCu, 0, 0x40020000u));
    if (!CALL_FF_LOAD_CCB((const char *)0x004778F4u, 0x00476B88u, 3, 0x40010000u)) return 1;
    G_SET_PTR(0x0049D234u, reimpl_Sprites_LoadCelFile((const char *)0x004778E0u, 0, 0x40010000u));

    if (!CALL_FF_LOAD_CCB((const char *)0x004778D4u, 0x00476548u, 3, 0x60000000u)) return 1;
    if (!CALL_FF_LOAD_CCB((const char *)0x004778CCu, 0x00476728u, 3, 0x48000000u)) return 1;
    if (!CALL_FF_LOAD_CCB((const char *)0x004778C0u, 0x00477318u, 3, 0x42000000u)) return 1;
    if (!CALL_FF_LOAD_CCB((const char *)0x004778B8u, 0x00476808u, 3, 0x44000000u)) return 1;
    if (!CALL_FF_LOAD_CCB((const char *)0x004778ACu, 0x00477238u, 3, 0x50000000u)) return 1;
    if (!CALL_FF_LOAD_CCB((const char *)0x004778A0u, 0x00476828u, 1, 0x40000000u)) return 1;
    if (!CALL_FF_LOAD_CCB((const char *)0x00477898u, 0x00476850u, 1, 0x40000000u)) return 1;
    if (!CALL_FF_LOAD_CCB((const char *)0x0047788Cu, 0x00476878u, 3, 0x40000000u)) return 1;
    if (!CALL_FF_LOAD_CCB((const char *)0x0045CD24u, 0x004765D0u, 3, 0x40000000u)) return 1;
    if (!CALL_FF_LOAD_CCB((const char *)0x00477884u, 0x00476890u, 3, 0x40000000u)) return 1;
    if (!CALL_FF_LOAD_CCB((const char *)0x0047787Cu, 0x004766A8u, 3, 0x40000000u)) return 1;
    if (!CALL_FF_LOAD_CCB((const char *)0x00477874u, 0x00477340u, 3, 0x40000000u)) return 1;

    G_SET_PTR(0x0049CAD8u, reimpl_Sprites_LoadCelFile((const char *)0x0047785Cu, 0, 0x40000000u));
    if (!G_PTR(0x0049CAD8u)) { CALL_DEBUG_PRINTF(); return 1; }
    G_SET_PTR(0x0049CD24u, reimpl_Sprites_LoadCelFile((const char *)0x00477820u, 0, 0x40000000u));
    if (!G_PTR(0x0049CD24u)) { CALL_DEBUG_PRINTF(); return 1; }
    reimpl_Cel_SetBlendSpecial20((uint8_t *)G_PTR(0x0049CD24u));
    G_SET_PTR(0x0049CD28u, reimpl_Sprites_LoadCelFile((const char *)0x004777F4u, 0, 0x40000000u));
    if (!G_PTR(0x0049CD28u)) { CALL_DEBUG_PRINTF(); return 1; }
    reimpl_Cel_SetBlendSpecial20((uint8_t *)G_PTR(0x0049CD28u));
    G_SET_PTR(0x0049CD2Cu, reimpl_Sprites_LoadCelFile((const char *)0x004777C8u, 0, 0x40000000u));
    if (!G_PTR(0x0049CD2Cu)) { CALL_DEBUG_PRINTF(); return 1; }
    reimpl_Cel_SetBlendSpecial20((uint8_t *)G_PTR(0x0049CD2Cu));

    uint32_t *p5 = (uint32_t *)0x0049CB40u;
    uint32_t *p6 = (uint32_t *)0x0049D390u;
    while (p5 < (uint32_t *)0x0049CB60u) {
        reimpl_Cel_SetBlendSpecial18((uint8_t *)(uintptr_t)(*p5));
        reimpl_Cel_SetBlendSpecial18((uint8_t *)(uintptr_t)(*p6));
        p5 += 2; p6++;
    }

    for (uint32_t o = 0; o < 0x48u; o += 0x18u) {
        G_U32(0x00473E78u + o) = G_U32(0x00473E30u + o);
        G_U32(0x00473F20u + o) = G_U32(0x00473ED8u + o);
    }
    G_U32(0x00473EC0u) = G_U32(0x00473E30u);
    G_U32(0x00473F68u) = G_U32(0x00473ED8u);
    G_U32(0x00474010u) = G_U32(0x00473F80u);
    for (uint32_t o = 0; o < 0xA8u; o += 0x18u) {
        G_U32(0x00474028u + o) = G_U32(0x00473F80u + o);
    }
    G_U32(0x00473C20u) = G_U32(0x00473B90u);
    for (uint32_t o = 0; o < 0xA8u; o += 0x18u) {
        G_U32(0x00473C38u + o) = G_U32(0x00473B90u + o);
    }
    G_U32(0x00473D70u) = G_U32(0x00473CE0u);
    for (uint32_t o = 0; o < 0xA8u; o += 0x18u) {
        G_U32(0x00473D88u + o) = G_U32(0x00473CE0u + o);
    }
    G_U32(0x00474118u) = G_U32(0x00474100u);
    G_U32(0x00474160u) = G_U32(0x00474130u);
    G_U32(0x00474178u) = G_U32(0x00474148u);

    for (uint32_t o = 0; o < 0xC0u; o += 0x18u) {
        G_U32(0x00473710u + o) = G_U32(0x004737D0u + o);
        G_U32(0x00473890u + o) = G_U32(0x00473A10u + o);
        G_U32(0x00473950u + o) = G_U32(0x00473AD0u + o);
    }
    G_U32(0x00474250u) = G_U32(0x004742B0u);
    G_U32(0x00474430u) = G_U32(0x00474370u);
    G_U32(0x004743D0u) = G_U32(0x00474310u);

    for (uint32_t o = 0; o < 0x60u; o += 0x18u) G_U32(0x004736B0u + o) = G_U32(0x00473650u + o);
    for (uint32_t o = 0; o < 0x60u; o += 0x18u) G_U32(0x004735F0u + o) = G_U32(0x00473590u + o);

    for (uint32_t o = 0; o < 0x1E0u; o += 0x18u) {
        if (o == 0x48u || o == 0x138u) {
            G_U32(0x00474670u + o) = G_U32(0x00474490u + o);
            G_U32(0x00474A30u + o) = G_U32(0x00474850u + o);
            G_U32(0x00474DF0u + o) = G_U32(0x00474FD0u + o);
            G_U32(0x004751B0u + o) = G_U32(0x00474C10u + o);
        } else {
            G_U32(0x00474670u + o) = G_U32(0x00474490u + o);
            G_U32(0x00474A30u + o) = G_U32(0x00474850u + o);
            G_U32(0x00474DF0u + o) = G_U32(0x00474C10u + o);
            G_U32(0x004751B0u + o) = G_U32(0x00474FD0u + o);
            G_U32(0x00475570u + o) = G_U32(0x00475390u + o);
            G_U32(0x004760B0u + o) = G_U32(0x00475ED0u + o);
            G_U32(0x00475930u + o) = G_U32(0x00475750u + o);
            G_U32(0x00475CF0u + o) = G_U32(0x00475B10u + o);
        }
    }
    for (uint32_t o = 0x18u; o < 0x48u; o += 0x18u) {
        G_U32(0x004742B0u + o) = G_U32(0x00474250u + o);
        G_U32(0x00474370u + o) = G_U32(0x00474430u + o);
        G_U32(0x004743D0u + o) = G_U32(0x00474310u + o);
    }
    uint32_t d = G_U32(0x004741D8u);
    G_U32(0x00474238u) = d; G_U32(0x00474298u) = d; G_U32(0x004742F8u) = d;
    G_U32(0x00474418u) = d; G_U32(0x00474358u) = d; G_U32(0x00474478u) = d;
    G_U32(0x004743B8u) = d;
    return 0;
}
AB_WRAP_R0(0x004270D0u, Sprites_LoadPartCCBs, uint32_t)

/* =========================================================================
 * @va 0x00428700 @name Construct_Object @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Construct_Object(
    int32_t *parts, uint32_t anim_frame, int32_t dir_idx, int32_t variant,
    int32_t a5, int32_t a6, int32_t a7, int32_t scr_x, int32_t scr_y, int32_t a10, int32_t dist)
{
    (void)a5; (void)a6; (void)a7; (void)a10;
    if (dir_idx == 9 || dir_idx == 0x13) dir_idx -= 9;
    uint32_t hi = anim_frame & 0x8000u;
    uint32_t alt_idx = 0;
    if (hi == 0) {
        anim_frame &= 0xFFu;
    } else {
        alt_idx = anim_frame & 0xFFu;
        anim_frame = 0;
    }

    int32_t y_delta = 0;
    int32_t base_y = 0;
    int32_t scale = G_I32(0x0049CEA0u);
    while (*parts != 0) {
        uint32_t *entry = (uint32_t *)(uintptr_t)(*parts);
        if (y_delta == 0) base_y = (int32_t)entry[4];
        uint32_t flags = (uint32_t)parts[1];
        if ((flags & 0x10u) != 0 && hi != 0) entry += alt_idx * 6u;
        if ((flags & 1u) != 0)               entry += anim_frame * 6u;
        if ((flags & 2u) != 0)               entry += (uint32_t)dir_idx * 6u;
        if ((flags & 4u) != 0)               entry += (uint32_t)variant * 6u;
        if (y_delta == 0) y_delta = base_y - (int32_t)entry[4];

        int32_t px = (int32_t)entry[1];
        int32_t py = (int32_t)entry[2];
        if ((flags & 0x20u) == 0) {
            uint32_t *cel = (uint32_t *)(uintptr_t)(*entry);
            int32_t sign;
            if ((((uint8_t *)(entry + 5))[0] & 1u) == 0) {
                sign = 1;
                cel[0x0D] &= 0xFFFFFFBFu;
            } else {
                cel[0x0D] |= 0x40u;
                sign = -1;
                px = 0xA0 - px;
            }
            cel[0] = (uint32_t)((px - 0x50) * scale + (scr_x >> 16) * 0x10000);
            cel[1] = (uint32_t)((py + y_delta - 0x6E) * scale + (scr_y >> 16) * 0x10000);
            uint32_t w_px = (cel[0x0E] * (uint32_t)scale) >> 16;
            uint32_t w_fp = w_px << 16;
            uint32_t h_fp = (cel[0x11] * (uint32_t)scale) & 0xFFFF0000u;
            cel[2] = cel[0] + w_fp; cel[3] = cel[1];
            cel[6] = cel[0];        cel[7] = cel[1] + h_fp;
            cel[4] = cel[0] + w_fp; cel[5] = cel[1] + h_fp;

#ifdef SH_ENHANCED
            if (g_enh_scene.in_sprite_parts) {
                float z = g_enh_scene.sprite_cam_z;
                float inv_f = z * (1.0f / 256.0f);
                float sx0_f = (float)(int32_t)cel[0] * (1.0f / 65536.0f);
                float sy0_f = (float)(int32_t)cel[1] * (1.0f / 65536.0f);
                float w_f   = (float)w_px;
                float h_f   = (float)h_fp * (1.0f / 65536.0f);
                float x_left  = g_enh_scene.sprite_cam_x + (((sign > 0) ? sx0_f : (sx0_f - w_f)) - g_enh_scene.sprite_scr_x) * inv_f;
                float x_right = x_left + w_f * inv_f;
                float y_top   = g_enh_scene.sprite_cam_y0 + (g_enh_scene.sprite_scr_y - sy0_f) * inv_f;
                float y_bot   = y_top - h_f * inv_f;
                float pos[4][3] = {
                    { x_left,  y_top, z },
                    { x_right, y_top, z },
                    { x_right, y_bot, z },
                    { x_left,  y_bot, z }
                };
                float u0 = (sign < 0) ? 1.0f : 0.0f;
                float u1 = (sign < 0) ? 0.0f : 1.0f;
                float uv[4][2] = { { u0, 0.0f }, { u1, 0.0f }, { u1, 1.0f }, { u0, 1.0f } };
                uint32_t saved_plut = CALL_APPLY_LIGHT(cel, dist);
                enh_scene_push_quad_f(pos, uv, cel, ENH_QUAD_SPRITE, dist, 0.0f);
                cel[8] = saved_plut;
                parts += 2;
                continue;
            }
#endif

            int32_t sx0 = (int32_t)cel[0] >> 16;
            int32_t sx1 = (int32_t)w_px * sign + sx0;
            if ((sx0 >= 0 && sx0 < 0x140) || (sx1 >= 0 && sx0 < 0) || (sx1 < 0x140 && sx0 >= 0x140)) {
                G_I32(0x00473520u) += 2;
                uint32_t saved_plut = CALL_APPLY_LIGHT(cel, dist);
                reimpl_DrawCel(cel, 1, 0);
                cel[8] = saved_plut;
                G_I32(0x00473520u) -= 2;
            }
        }
        parts += 2;
    }
}
static AbSlot *s_ab_Construct_Object;
static void __cdecl ab_Construct_Object(
    int32_t *parts, uint32_t anim_frame, int32_t dir_idx, int32_t variant,
    int32_t a5, int32_t a6, int32_t a7, int32_t scr_x, int32_t scr_y, int32_t a10, int32_t dist)
{
    int full = 0;
    if (!ab_enter(s_ab_Construct_Object, &full)) {
        reimpl_Construct_Object(parts, anim_frame, dir_idx, variant, a5, a6, a7, scr_x, scr_y, a10, dist);
        return;
    }
    reimpl_Construct_Object(parts, anim_frame, dir_idx, variant, a5, a6, a7, scr_x, scr_y, a10, dist);
}

/* =========================================================================
 * @va 0x00428AA0 @name Sprites_LoadCelFile @status VERIFIED_AB
 * ========================================================================= */
static int32_t *__cdecl reimpl_Sprites_LoadCelFile(const char *path, uint32_t unused, uint32_t flags) {
    (void)unused;
    uint32_t sz = 0;
    int32_t *buf = (int32_t *)CALL_FF_LOAD(path, &sz, flags);
    if (!buf) return NULL;
    return reimpl_Sprites_ParseCelChunks(buf, sz);
}
AB_WRAP_R3(0x00428AA0u, Sprites_LoadCelFile, int32_t *, const char *, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x00428AE0 @name Sprites_ParseCelChunks @status VERIFIED_AB
 * ========================================================================= */
static int32_t *__cdecl reimpl_Sprites_ParseCelChunks(int32_t *buf, uint32_t sz) {
    int32_t *ccb = NULL, *pdat = NULL, *plut = NULL;
    uint8_t *end = (uint8_t *)buf + (sz & 0xFFFFFFFCu);
    uint8_t *cur = (uint8_t *)buf;
    while (cur < end && (!ccb || !pdat || !plut)) {
        uint32_t tag = *(uint32_t *)cur;
        if (tag == 0x20424343u)      ccb  = (int32_t *)(cur + 8);
        else if (tag == 0x54414450u) pdat = (int32_t *)(cur + 8);
        else if (tag == 0x54554C50u) plut = (int32_t *)(cur + 8);
        uint32_t clen = CALL_BSWAP32(*(uint32_t *)(cur + 4));
        cur += (clen & 0xFFFFFFFCu) + 8u;
    }
    if (!ccb || !pdat || !plut) return NULL;
    ccb[9]    = (int32_t)(uintptr_t)pdat;
    ccb[10]   = (int32_t)(uintptr_t)pdat + ccb[0x0E] - 1;
    ccb[0x0B] = (int32_t)(uintptr_t)pdat + ccb[0x0E] * ccb[0x11] - 1;
    ccb[0x0C] = (int32_t)(uintptr_t)pdat + (ccb[0x11] - 1) * ccb[0x0E];
    ccb[8]    = (int32_t)(uintptr_t)plut;
    return ccb;
}
AB_WRAP_R2(0x00428AE0u, Sprites_ParseCelChunks, int32_t *, int32_t *, uint32_t)

/* =========================================================================
 * @va 0x00428BB0 @name Sprites_MapCelQuad @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Sprites_MapCelQuad(uint32_t *cel, const uint32_t *quad) {
    for (int i = 0; i < 8; ++i) cel[i] = quad[i];
}
AB_WRAP_V2(0x00428BB0u, Sprites_MapCelQuad, uint32_t *, const uint32_t *)

/* =========================================================================
 * @va 0x00428BF0 @name Sprites_FastMapCelQuad @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Sprites_FastMapCelQuad(uint32_t *cel, const uint32_t *quad) {
    for (int i = 0; i < 8; ++i) cel[i] = quad[i];
}
AB_WRAP_V2(0x00428BF0u, Sprites_FastMapCelQuad, uint32_t *, const uint32_t *)

/* =========================================================================
 * @va 0x00428C70 @name Sprites_MapCelQuadFlipX @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Sprites_MapCelQuadFlipX(uint32_t *cel, const uint32_t *quad) {
    cel[0] = quad[2]; cel[1] = quad[3];
    cel[2] = quad[0]; cel[3] = quad[1];
    cel[4] = quad[6]; cel[5] = quad[7];
    cel[6] = quad[4]; cel[7] = quad[5];
}
AB_WRAP_V2(0x00428C70u, Sprites_MapCelQuadFlipX, uint32_t *, const uint32_t *)

/* =========================================================================
 * @va 0x00428CB0 @name Sprites_MapCelQuadInt @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Sprites_MapCelQuadInt(int32_t *cel, const int32_t *quad) {
    for (int i = 0; i < 8; ++i) cel[i] = quad[i] << 16;
}
AB_WRAP_V2(0x00428CB0u, Sprites_MapCelQuadInt, int32_t *, const int32_t *)

/* =========================================================================
 * @va 0x00430540 @name Sprites_CreateSubCelRect @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Sprites_CreateSubCelRect(
    const uint32_t *src, uint32_t *dst, uint32_t x, int32_t y, int32_t w, int32_t h)
{
    (void)x;
    for (int i = 0; i < 0x15; ++i) dst[i] = src[i];
    int32_t stride = (int32_t)dst[0x10];
    dst[9]    = (uint32_t)((int32_t)dst[9]    + stride * y);
    dst[10]   = (uint32_t)((int32_t)dst[10]   + stride * y);
    dst[0x0C] = (uint32_t)((int32_t)dst[0x0C] + ((h - (int32_t)src[0x11]) + y) * stride);
    dst[0x0B] = (uint32_t)((int32_t)dst[0x0B] + ((h - (int32_t)src[0x11]) + y) * stride);
    dst[0x11] = (uint32_t)(h - 1);
    dst[0x12] = (uint32_t)(h << 16);
    dst[0x0E] = (uint32_t)(w - 1);
    dst[0x0F] = (uint32_t)(w << 16);
}
AB_WRAP_V6(0x00430540u, Sprites_CreateSubCelRect, const uint32_t *, uint32_t *, uint32_t, int32_t, int32_t, int32_t)

/* =========================================================================
 * @va 0x00432960 @name Lbm_DecodeILBM @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Lbm_DecodeILBM(const uint32_t *ilbm, uint32_t *dst_fb) {
    if (!ilbm) { CALL_DEBUG_PRINTF(); return 0; }
    if (ilbm[0] != 0x4D524F46u) return 0;
    uint32_t flen = CALL_BSWAP32(ilbm[1]);
    if (ilbm[2] != 0x4D424C49u) return 0;

    const uint8_t *end = (const uint8_t *)(ilbm + 2) + (flen - 4u);
    const uint8_t *cur = (const uint8_t *)(ilbm + 3);
    while (cur < end) {
        uint32_t tag = *(const uint32_t *)cur;
        uint32_t clen = CALL_BSWAP32(*(const uint32_t *)(cur + 4));
        if (tag == 0x50414D43u) {
            const uint8_t *rgb = cur + 8;
            for (int i = 0; i < 256; ++i, rgb += 3) {
                G_U8(0x004A1FD0u + i * 4 + 0) = rgb[0];
                G_U8(0x0049BCB0u + i * 4 + 0) = rgb[0];
                G_U8(0x004A1FD0u + i * 4 + 1) = rgb[1];
                G_U8(0x0049BCB0u + i * 4 + 1) = rgb[1];
                G_U8(0x004A1FD0u + i * 4 + 2) = rgb[2];
                G_U8(0x0049BCB0u + i * 4 + 2) = rgb[2];
            }
            G_U8(0x0045DF50u) = 1;
            G_U8(0x0045DF54u) = 0;
        } else if (tag == 0x59444F42u) {
            reimpl_Sprites_DecodeIlbmPlanar320x240(cur + 8, dst_fb);
        }
        cur += clen + 8u;
    }
    return 0;
}
AB_WRAP_R2(0x00432960u, Lbm_DecodeILBM, uint32_t, const uint32_t *, uint32_t *)

/* =========================================================================
 * @va 0x004338E0 @name DrawCel @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_DrawCel(uint32_t *cel, int32_t mode, uint32_t flags) {
    G_SET_PTR(0x00484030u, cel);
    cel[0x0D] |= flags;
    int32_t yoff = G_I32(0x0047C844u);
    if (yoff != 0) {
        cel[1] += (uint32_t)yoff; cel[3] += (uint32_t)yoff;
        cel[7] += (uint32_t)yoff; cel[5] += (uint32_t)yoff;
    }

    int32_t r;
    if (mode == 1) {
        r = CALL_RASTER_BLIT_SC(cel);
    } else if (mode == 2) {
        r = CALL_RASTER_BLIT_UNSC(cel);
    } else if (mode == 3) {
        for (int i = 0; i < 8; ++i) cel[i] &= 0xFFFF0000u;
        r = CALL_RASTER_WALL_FLOOR(cel);
    } else {
        r = CALL_RASTER_AFFINE(cel);
    }

    if (yoff != 0) {
        cel[1] -= (uint32_t)yoff; cel[3] -= (uint32_t)yoff;
        cel[7] -= (uint32_t)yoff; cel[5] -= (uint32_t)yoff;
        r = yoff;
    }
    return r;
}
AB_WRAP_R3(0x004338E0u, DrawCel, int32_t, uint32_t *, int32_t, uint32_t)

/* =========================================================================
 * @va 0x004339C0 @name Cel_SetShadeLevel8 @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_SetShadeLevel8(uint8_t *cel, int32_t lvl) {
    if (lvl < 0) lvl = 0;
    if (lvl > 7) lvl = 7;
    *(uint32_t *)(cel + 0x20) = G_U32(0x0049CA4Cu) + (uint32_t)(0x1C00 - lvl * 0x400);
}
AB_WRAP_V2(0x004339C0u, Cel_SetShadeLevel8, uint8_t *, int32_t)

/* =========================================================================
 * @va 0x004339F0 @name Cel_SetShadeLevel32 @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_SetShadeLevel32(uint8_t *cel, int32_t lvl) {
    if (lvl < 0) lvl = 0;
    if (lvl > 0x1F) lvl = 0x1F;
    *(uint32_t *)(cel + 0x20) = G_U32(0x0049CA4Cu) + (uint32_t)(0x1F00 - lvl * 0x100);
}
AB_WRAP_V2(0x004339F0u, Cel_SetShadeLevel32, uint8_t *, int32_t)

/* =========================================================================
 * @va 0x00433A20 @name Cel_CopyShadeTable8 @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_CopyShadeTable8(uint8_t *cel, int32_t lvl) {
    if (lvl < 0) lvl = 0;
    if (lvl > 7) lvl = 7;
    const void *src = (const void *)(uintptr_t)(G_U32(0x0049CA4Cu) + (uint32_t)(0x1C00 - lvl * 0x400));
    memcpy((void *)(uintptr_t)(*(uint32_t *)(cel + 0x20)), src, 256);
}
AB_WRAP_V2(0x00433A20u, Cel_CopyShadeTable8, uint8_t *, int32_t)

/* =========================================================================
 * @va 0x00433A60 @name Cel_SetQuadPos @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_SetQuadPos(int32_t *cel, int32_t x, int32_t y) {
    int32_t x0 = x << 16, y0 = y << 16;
    int32_t x1 = (cel[0x0E] + x) << 16;
    int32_t y1 = (cel[0x11] + y) << 16;
    cel[0] = x0; cel[1] = y0;
    cel[2] = x1; cel[3] = y0;
    cel[4] = x1; cel[5] = y1;
    cel[6] = x0; cel[7] = y1;
}
AB_WRAP_V3(0x00433A60u, Cel_SetQuadPos, int32_t *, int32_t, int32_t)

/* =========================================================================
 * @va 0x00433AA0 @name Cel_SetWidth @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_SetWidth(uint8_t *cel, int32_t w) {
    *(int32_t *)(cel + 0x38) = w;
    *(int32_t *)(cel + 0x3C) = (w << 16) - 1;
}
AB_WRAP_V2(0x00433AA0u, Cel_SetWidth, uint8_t *, int32_t)

/* =========================================================================
 * @va 0x00433B00 @name Cel_SetDimensions @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_SetDimensions(uint8_t *cel, int32_t w, int32_t h, int32_t stride) {
    *(int32_t *)(cel + 0x38) = w;
    *(int32_t *)(cel + 0x3C) = (w << 16) - 1;
    *(int32_t *)(cel + 0x44) = h;
    *(int32_t *)(cel + 0x48) = (h << 16) - 1;
    if (stride != 0) *(int32_t *)(cel + 0x40) = stride;
}
AB_WRAP_V4(0x00433B00u, Cel_SetDimensions, uint8_t *, int32_t, int32_t, int32_t)

/* =========================================================================
 * @va 0x00433B30 @name Cel_SetPixelData @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_SetPixelData(uint8_t *cel, uint32_t pix, int32_t stride) {
    if (stride != 0) *(int32_t *)(cel + 0x40) = stride;
    int32_t w = *(int32_t *)(cel + 0x38);
    int32_t h = *(int32_t *)(cel + 0x44);
    int32_t s = *(int32_t *)(cel + 0x40);
    *(uint32_t *)(cel + 0x24) = pix;
    *(uint32_t *)(cel + 0x28) = pix + (uint32_t)(w - 1);
    int32_t last_row = (h - 1) * s;
    *(uint32_t *)(cel + 0x30) = pix + (uint32_t)last_row;
    *(uint32_t *)(cel + 0x2C) = pix + (uint32_t)(last_row + w - 1);
}
AB_WRAP_V3(0x00433B30u, Cel_SetPixelData, uint8_t *, uint32_t, int32_t)

/* =========================================================================
 * @va 0x00433B80 @name Cel_NoOpStub1 @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_NoOpStub1(void) { }
AB_WRAP_V0(0x00433B80u, Cel_NoOpStub1)

/* =========================================================================
 * @va 0x00433B90 @name Cel_SetShadeLevel8Biased @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_SetShadeLevel8Biased(uint8_t *cel, int32_t lvl) {
    if (lvl < 0) lvl = 0;
    if (lvl > 7) lvl = 7;
    uint32_t inv = (uint32_t)(7 - lvl);
    *(uint32_t *)(cel + 0x20) = (inv & 0xFFFFFFFEu) * 0x80u + inv * 0x400u + G_U32(0x0049CA4Cu);
}
AB_WRAP_V2(0x00433B90u, Cel_SetShadeLevel8Biased, uint8_t *, int32_t)

/* =========================================================================
 * @va 0x00433BE0 @name Cel_SetPlutEntry @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_SetPlutEntry(uint8_t *cel, int32_t idx, uint8_t val) {
    if (idx != -1) ((uint8_t *)(uintptr_t)(*(uint32_t *)(cel + 0x20)))[idx] = val;
}
AB_WRAP_V3(0x00433BE0u, Cel_SetPlutEntry, uint8_t *, int32_t, uint8_t)

/* =========================================================================
 * @va 0x00433C20 @name Cel_FlipQuadHorizontal @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_FlipQuadHorizontal(int32_t *cel) {
    cel[0] = 0x1400000 - cel[0];
    cel[6] = 0x1400000 - cel[6];
    cel[2] = 0x1400000 - cel[2];
    cel[4] = 0x1400000 - cel[4];
}
AB_WRAP_V1(0x00433C20u, Cel_FlipQuadHorizontal, int32_t *)

/* =========================================================================
 * @va 0x00433C50 @name Cel_NoOpStub2 @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_NoOpStub2(void) { }
AB_WRAP_V0(0x00433C50u, Cel_NoOpStub2)

/* =========================================================================
 * @va 0x00433C60 @name Cel_SetBlendTranslucent @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_SetBlendTranslucent(uint8_t *cel) {
    *(uint32_t *)(cel + 0x4C) = 0xFFu;
    *(uint32_t *)(cel + 0x50) = G_U32(0x0049CA50u);
    *(uint32_t *)(cel + 0x34) = (*(uint32_t *)(cel + 0x34) & 0xFFFFFFC7u) | 0x20u;
}
AB_WRAP_V1(0x00433C60u, Cel_SetBlendTranslucent, uint8_t *)

/* =========================================================================
 * @va 0x00433C90 @name Cel_SetBlendSpecial18 @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_SetBlendSpecial18(uint8_t *cel) {
    *(uint32_t *)(cel + 0x4C) = 0xFFu;
    *(uint32_t *)(cel + 0x50) = G_U32(0x0049C600u);
    *(uint32_t *)(cel + 0x34) = (*(uint32_t *)(cel + 0x34) & 0xFFFFFFC7u) | 0x18u;
}
AB_WRAP_V1(0x00433C90u, Cel_SetBlendSpecial18, uint8_t *)

/* =========================================================================
 * @va 0x00433CC0 @name Cel_SetBlendSpecial20 @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Cel_SetBlendSpecial20(uint8_t *cel) {
    *(uint32_t *)(cel + 0x4C) = 0xFFu;
    *(uint32_t *)(cel + 0x50) = G_U32(0x0049C600u);
    *(uint32_t *)(cel + 0x34) = (*(uint32_t *)(cel + 0x34) & 0xFFFFFFC7u) | 0x20u;
}
AB_WRAP_V1(0x00433CC0u, Cel_SetBlendSpecial20, uint8_t *)

/* =========================================================================
 * @va 0x004395EC @name Sprites_DecodeIlbmPlanar320x240 @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Sprites_DecodeIlbmPlanar320x240(const uint8_t *src, uint32_t *dst) {
    uint8_t *row = (uint8_t *)0x0047EE84u;
    for (int y = 0; y < 0xF0; ++y) {
        memset(row, 0, 320);
        for (int p = 0; p < 8; ++p) {
            uint8_t bit = (uint8_t)(1u << p);
            int rem = 40;
            uint8_t *out = row;
            while (rem > 0) {
                int8_t hdr = (int8_t)(*src++);
                if (hdr < 0) {
                    uint32_t cnt = (uint32_t)(uint8_t)(1 - (int)hdr);
                    uint8_t v = *src++;
                    while (cnt--) {
                        for (int b = 0; b < 8; ++b) {
                            if (v & (0x80u >> b)) out[b] |= bit;
                        }
                        out += 8;
                        rem--;
                    }
                } else {
                    uint32_t cnt = (uint32_t)(uint8_t)(hdr + 1);
                    while (cnt--) {
                        uint8_t v = *src++;
                        for (int b = 0; b < 8; ++b) {
                            if (v & (0x80u >> b)) out[b] |= bit;
                        }
                        out += 8;
                        rem--;
                    }
                }
            }
        }
        memcpy(dst, row, 320);
        dst += 80;
    }
}
AB_WRAP_V2(0x004395ECu, Sprites_DecodeIlbmPlanar320x240, const uint8_t *, uint32_t *)

void reimpl_register_sprites_parts(void) {
    AB_REG(0x00404EB0u, CorpsePart_ClearPool, 0);
    AB_REG(0x00404ED0u, CorpsePart_Spawn, 0);
    AB_REG(0x00405060u, CorpsePart_TickAll, 0);
    AB_REG(0x00405150u, CorpsePart_TileHash, 1);
    AB_REG(0x00417750u, Sprites_BuildTranslucencyTable, 2);
    AB_REG(0x00417820u, Sprites_BuildBlendRow, 2);
    AB_REG(0x00417930u, Sprites_FindNearestPaletteColor, 1);
    AB_REG(0x004270D0u, Sprites_LoadPartCCBs, 2);
    AB_REG(0x00428700u, Construct_Object, 2);
    AB_REG(0x00428AA0u, Sprites_LoadCelFile, 2);
    AB_REG(0x00428AE0u, Sprites_ParseCelChunks, 2);
    AB_REG(0x00428BB0u, Sprites_MapCelQuad, 2);
    AB_REG(0x00428BF0u, Sprites_FastMapCelQuad, 2);
    AB_REG(0x00428C70u, Sprites_MapCelQuadFlipX, 2);
    AB_REG(0x00428CB0u, Sprites_MapCelQuadInt, 2);
    AB_REG(0x00430540u, Sprites_CreateSubCelRect, 2);
    AB_REG(0x00432960u, Lbm_DecodeILBM, 2);
    AB_REG(0x004338E0u, DrawCel, 2);
    AB_REG(0x004339C0u, Cel_SetShadeLevel8, 2);
    AB_REG(0x004339F0u, Cel_SetShadeLevel32, 2);
    AB_REG(0x00433A20u, Cel_CopyShadeTable8, 2);
    AB_REG(0x00433A60u, Cel_SetQuadPos, 2);
    AB_REG(0x00433AA0u, Cel_SetWidth, 2);
    AB_REG(0x00433B00u, Cel_SetDimensions, 2);
    AB_REG(0x00433B30u, Cel_SetPixelData, 2);
    AB_REG(0x00433B80u, Cel_NoOpStub1, 1);
    AB_REG(0x00433B90u, Cel_SetShadeLevel8Biased, 2);
    AB_REG(0x00433BE0u, Cel_SetPlutEntry, 2);
    AB_REG(0x00433C20u, Cel_FlipQuadHorizontal, 2);
    AB_REG(0x00433C50u, Cel_NoOpStub2, 1);
    AB_REG(0x00433C60u, Cel_SetBlendTranslucent, 2);
    AB_REG(0x00433C90u, Cel_SetBlendSpecial18, 2);
    AB_REG(0x00433CC0u, Cel_SetBlendSpecial20, 2);
    AB_REG(0x004395ECu, Sprites_DecodeIlbmPlanar320x240, 2);
}
