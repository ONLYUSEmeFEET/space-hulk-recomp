/*
 * wall_init.c - Phase 2 Batch 8A: WallInit subsystem (4/4 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"

#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void     (__cdecl *fn_void_t)(void);
typedef void     (__cdecl *fn_free_buf_t)(void *buf);
typedef int32_t  (__cdecl *fn_load_ccb_t)(const char *name, uint32_t patch_tbl, int32_t a3, uint32_t flags);
typedef int32_t  (__cdecl *fn_load_cmap_t)(const char *path);
typedef void     (__cdecl *fn_set_pal_t)(void *surf, void *pal);
typedef void     (__cdecl *fn_build_16lut_t)(void *lut, void *pal);
typedef uint32_t (__cdecl *fn_load_into_t)(const char *path, uint32_t *out_sz, void *dst, uint32_t max_sz);

#define CALL_CORPSE_CLEAR       ((fn_void_t)SH_FN(0x00404EB0u))
#define CALL_STEALER_INIT_MS    ((fn_void_t)SH_FN(0x004103E0u))
#define CALL_FF_FREE            ((fn_free_buf_t)SH_FN(0x00416D60u))
#define CALL_FF_LOAD_CCB        ((fn_load_ccb_t)SH_FN(0x00416D70u))
#define CALL_RENDER_INIT_BUF    ((fn_void_t)SH_FN(0x0042B8D0u))
#define CALL_DEBUG_NOP_WALL     ((fn_void_t)SH_FN(0x00432AA0u))
#define CALL_DD_LOAD_CMAP       ((fn_load_cmap_t)SH_FN(0x004043C0u))
#define CALL_DD_SET_PAL         ((fn_set_pal_t)SH_FN(0x004044E0u))
#define CALL_BUILD_16LUT        ((fn_build_16lut_t)SH_FN(0x00417690u))
#define CALL_FF_LOAD_INTO       ((fn_load_into_t)SH_FN(0x00429820u))

static uint32_t __cdecl reimpl_Wall_LoadTilesetPaletteAndTables(const char *pal_base);
static void     __cdecl reimpl_Wall_PrepareCelNopStub(void);

typedef struct {
    uint32_t ccb1_str, ccb1_tbl;
    uint32_t ccb2_str, ccb2_tbl;
    uint32_t ccb3_str, ccb3_tbl;
    uint32_t pal_str;
    uint8_t  set_bright_flag;
} TilesetSpec;

static const TilesetSpec k_tilesets[17] = {
    /* 0 (default = rock) */
    { 0x004779E4u, 0x00477380u, 0x00477A84u, 0x004773F0u, 0x004779DCu, 0x00477460u, 0x00477A6Cu, 0 },
    /* 1: spship */
    { 0x00477B60u, 0x004768F8u, 0x00477B58u, 0x004768D0u, 0x00477B50u, 0x00477208u, 0x00477B48u, 0 },
    /* 2 (default = rock) */
    { 0x004779E4u, 0x00477380u, 0x00477A84u, 0x004773F0u, 0x004779DCu, 0x00477460u, 0x00477A6Cu, 0 },
    /* 3: cath */
    { 0x00477B40u, 0x00476BC8u, 0x00477B38u, 0x00476C38u, 0x00477B30u, 0x00477160u, 0x00477B28u, 0 },
    /* 4: white/bright */
    { 0x00477B20u, 0x00476CA8u, 0x00477B18u, 0x00476D18u, 0x00477B10u, 0x00477180u, 0x00477B0Cu, 1 },
    /* 5: rockch */
    { 0x00477B04u, 0x00476D88u, 0x00477AFCu, 0x00476DF8u, 0x00477AF4u, 0x004771B0u, 0x00477AECu, 0 },
    /* 6: chapel */
    { 0x00477AE4u, 0x00476E68u, 0x00477ADCu, 0x00476ED8u, 0x00477AD4u, 0x004771D8u, 0x00477ACCu, 0 },
    /* 7: scifi */
    { 0x00477AC4u, 0x00476F48u, 0x00477ABCu, 0x00476FB8u, 0x00477AB4u, 0x00477130u, 0x00477AACu, 0 },
    /* 8: cargo */
    { 0x00477AA4u, 0x00477028u, 0x00477A9Cu, 0x00477098u, 0x00477A94u, 0x00477108u, 0x00477A8Cu, 0 },
    /* 9: rockd + LRPSRK */
    { 0x00477A84u, 0x004773F0u, 0x00477A7Cu, 0x00477488u, 0x00477A74u, 0x004774C0u, 0x00477A6Cu, 0 },
    /* 10: spshipd + LSPSRK */
    { 0x00477B58u, 0x004768D0u, 0x00477A64u, 0x00477750u, 0x00477A5Cu, 0x00477788u, 0x00477B48u, 0 },
    /* 11: spshipd + LSPSCP */
    { 0x00477B58u, 0x004768D0u, 0x00477A54u, 0x004776E8u, 0x00477A4Cu, 0x00477720u, 0x00477B48u, 0 },
    /* 12: chapeld + LCPSRK */
    { 0x00477ADCu, 0x00476ED8u, 0x00477A44u, 0x004775B8u, 0x00477A3Cu, 0x004775F0u, 0x00477ACCu, 0 },
    /* 13: cargod + LCGSRK */
    { 0x00477A9Cu, 0x00477098u, 0x00477A34u, 0x00477550u, 0x00477A2Cu, 0x00477590u, 0x00477A8Cu, 0 },
    /* 14: cargod + LCGSCD */
    { 0x00477A9Cu, 0x00477098u, 0x00477A24u, 0x004774E8u, 0x00477A1Cu, 0x00477528u, 0x00477A8Cu, 0 },
    /* 15: rockchd + LRKSRP */
    { 0x00477AFCu, 0x00476DF8u, 0x00477A14u, 0x00477688u, 0x00477A0Cu, 0x004776B8u, 0x00477A04u, 0 },
    /* 16: chapeld + LCPSSP */
    { 0x00477ADCu, 0x00476ED8u, 0x004779FCu, 0x00477620u, 0x004779F4u, 0x00477658u, 0x004779ECu, 0 },
};

/* =========================================================================
 * @va 0x00427800 @name Wall_Init @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Wall_Init(void) {
    uint32_t tid = G_U32(0x00472920u);
    const TilesetSpec *sp = (tid <= 16u) ? &k_tilesets[tid] : &k_tilesets[0];

    if (tid == G_U32(0x00473530u)) {
        if (sp->set_bright_flag) G_U8(0x00477CD4u) = 1;
        if (reimpl_Wall_LoadTilesetPaletteAndTables((const char *)(uintptr_t)sp->pal_str) == 0) {
            return 0xFFFFFFFFu;
        }
    } else {
        if (G_PTR(0x00473534u) != NULL) CALL_FF_FREE(G_PTR(0x00473534u));
        if (G_PTR(0x00473538u) != NULL) CALL_FF_FREE(G_PTR(0x00473538u));
        if (G_PTR(0x0047353Cu) != NULL) CALL_FF_FREE(G_PTR(0x0047353Cu));

        for (uint32_t *p = (uint32_t *)0x00492880u; p < (uint32_t *)0x00492890u; ++p) *p = 0;
        for (int i = 0; i < 0x18; ++i) ((uint32_t *)0x0049CE40u)[i] = 0;
        for (int i = 0; i < 10; ++i) ((uint32_t *)0x0049CB00u)[i] = 0;
        for (int i = 0; i < 8; ++i)  ((uint32_t *)0x0049CE10u)[i] = 0;
        G_U32(0x0049CB9Cu) = 0;
        G_U8(0x00477CD4u) = sp->set_bright_flag;

        if (CALL_FF_LOAD_CCB((const char *)(uintptr_t)sp->ccb1_str, sp->ccb1_tbl, 3, 0x40000000u) == 0) return 0xFFFFFFFFu;
        G_SET_PTR(0x00473534u, G_PTR(0x004A272Cu));
        if (CALL_FF_LOAD_CCB((const char *)(uintptr_t)sp->ccb2_str, sp->ccb2_tbl, 3, 0x40000000u) == 0) return 0xFFFFFFFFu;
        G_SET_PTR(0x00473538u, G_PTR(0x004A272Cu));
        if (CALL_FF_LOAD_CCB((const char *)(uintptr_t)sp->ccb3_str, sp->ccb3_tbl, 3, 0x40000000u) == 0) return 0xFFFFFFFFu;
        G_SET_PTR(0x0047353Cu, G_PTR(0x004A272Cu));
        if (reimpl_Wall_LoadTilesetPaletteAndTables((const char *)(uintptr_t)sp->pal_str) == 0) return 0xFFFFFFFFu;

        reimpl_Wall_PrepareCelNopStub();
        CALL_DEBUG_NOP_WALL();
        for (int i = 0; i < 4; ++i) {
            if (((uint32_t *)0x00492880u)[i] != 0) {
                reimpl_Wall_PrepareCelNopStub();
                CALL_DEBUG_NOP_WALL();
            }
        }
        for (uint32_t *p = (uint32_t *)0x0049CE40u; p < (uint32_t *)0x0049CEA0u; ++p) {
            if (*p != 0) {
                reimpl_Wall_PrepareCelNopStub();
                CALL_DEBUG_NOP_WALL();
            }
        }
        if (G_U32(0x0049CB9Cu) == 0) G_U32(0x0049CB9Cu) = G_U32(0x0049CE40u);
        else { reimpl_Wall_PrepareCelNopStub(); CALL_DEBUG_NOP_WALL(); }

        if (G_U32(0x0049CBA0u) == 0) G_U32(0x0049CBA0u) = G_U32(0x0049CB38u);
        else { reimpl_Wall_PrepareCelNopStub(); CALL_DEBUG_NOP_WALL(); }

        uint32_t *w = (uint32_t *)0x0049CE40u;
        for (int i = 0; i < 24; ++i) {
            if (w[i] == 0) {
                if (i <= 2) { if (i > 0) w[i] = w[i - 1]; }
                else        { w[i] = w[i - 3]; }
            }
        }
        for (int i = 0; i < 8; ++i) {
            uint32_t *a = (uint32_t *)0x0049CB70u + i;
            if (*a == 0) *a = a[-1];
            else { reimpl_Wall_PrepareCelNopStub(); CALL_DEBUG_NOP_WALL(); }

            uint32_t *b = (uint32_t *)0x0049D360u + i;
            if (*b == 0) *b = b[-1];
            else { reimpl_Wall_PrepareCelNopStub(); CALL_DEBUG_NOP_WALL(); }
        }

        G_U32(0x0049CB44u) = 0;
        G_U32(0x0049CB4Cu) = 0;
        G_U32(0x0049CB54u) = 0;
        G_U32(0x0049CB5Cu) = 0;
        uint32_t base_plut = *(uint32_t *)(uintptr_t)(G_U32(0x0049CB00u) + 0x20u);
        for (uint32_t *p = (uint32_t *)0x0049CB14u; p < (uint32_t *)0x0049CB20u; ++p) {
            if (*p != 0) {
                CALL_DEBUG_NOP_WALL();
                *(uint32_t *)(uintptr_t)(*p + 0x20u) = base_plut;
            }
        }
        for (uint32_t *p = (uint32_t *)0x0049CB00u; p < (uint32_t *)0x0049CB14u; ++p) {
            if (*p == 0) *p = p[-1];
            else {
                CALL_DEBUG_NOP_WALL();
                *(uint32_t *)(uintptr_t)(*p + 0x20u) = *(uint32_t *)(uintptr_t)(G_U32(0x0049CB00u) + 0x20u);
            }
        }
        if ((tid == 2u || tid == 0u) && G_U32(0x0049CB18u) == 0) G_U32(0x0049CB18u) = G_U32(0x0049CB00u);
        if (G_U32(0x0049CB14u) == 0) G_U32(0x0049CB14u) = G_U32(0x0049CB00u);
        if (G_U32(0x0049CB18u) == 0) G_U32(0x0049CB18u) = G_U32(0x0049CB10u);
        if (G_U32(0x0049CB1Cu) == 0) G_U32(0x0049CB1Cu) = G_U32(0x0049CB00u);
        G_U32(0x0049CB20u) = (tid == 8u || tid == 0x0Du || tid == 0x0Eu) ? G_U32(0x0049CB18u) : G_U32(0x0049CB10u);
        G_U32(0x00473530u) = tid;
    }

    CALL_STEALER_INIT_MS();
    CALL_RENDER_INIT_BUF();
    CALL_CORPSE_CLEAR();
    return 0;
}
AB_WRAP_R0(0x00427800u, Wall_Init, uint32_t)

/* =========================================================================
 * @va 0x00429090 @name Wall_LoadTilesetPaletteAndTables @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Wall_LoadTilesetPaletteAndTables(const char *pal_base) {
    char path[84];
    uint32_t sz = 0;
    const char *dir = (const char *)(uintptr_t)0x00477D60u;

    snprintf(path, sizeof(path), "%s%s%s", dir, pal_base, (const char *)(uintptr_t)0x00477D58u);
    if (CALL_DD_LOAD_CMAP(path) == 0) return 0;

    if (G_PTR(0x0045F290u) == NULL) {
        void *dd = G_PTR(0x0045F28Cu);
        typedef HRESULT (__stdcall *fn_cpal_t)(void *, DWORD, void *, void **, void *);
        fn_cpal_t cpal = (fn_cpal_t)(*(void ** const *)dd)[0x14 / 4];
        void *new_pal = NULL;
        if (cpal(dd, 0x44, (void *)0x0049BCB0u, &new_pal, NULL) != 0) return 0;
        G_SET_PTR(0x0045F290u, new_pal);
    } else if (G_U32(0x0045A6FCu) == 0) {
        void *pal = G_PTR(0x0045F290u);
        typedef HRESULT (__stdcall *fn_se_t)(void *, DWORD, DWORD, DWORD, void *);
        fn_se_t se = (fn_se_t)(*(void ** const *)pal)[0x18 / 4];
        if (se(pal, 0, 0, 0x100, (void *)0x0049BCB0u) != 0) return 0;
    }
    CALL_DD_SET_PAL(G_PTR(0x0045F278u), G_PTR(0x0045F290u));
    if (G_U32(0x0045A6FCu) != 0) CALL_BUILD_16LUT(G_PTR(0x0049CA18u), (void *)0x0049BCB0u);

    snprintf(path, sizeof(path), "%s%s%s", dir, pal_base, (const char *)(uintptr_t)0x00477D50u);
    G_SET_PTR(0x0045DE88u, (void *)0x0049C500u);
    G_SET_PTR(0x0045DEB8u, G_PTR(0x0049CA50u));
    if (CALL_FF_LOAD_INTO(path, &sz, G_PTR(0x0049CA50u), 0x10000u) == 0 || sz != 0x10000u) return 0;

    snprintf(path, sizeof(path), "%s%s%s", dir, pal_base, (const char *)(uintptr_t)0x00477D48u);
    G_SET_PTR(0x0045DE88u, (void *)0x0049C500u);
    G_SET_PTR(0x0045DEB8u, G_PTR(0x0049C600u));
    if (CALL_FF_LOAD_INTO(path, &sz, G_PTR(0x0049C600u), 0x10000u) == 0 || sz != 0x10000u) return 0;
    G_U8(0x0045DF54u) = 1;

    snprintf(path, sizeof(path), "%s%s%s", dir, pal_base, (const char *)(uintptr_t)0x00477D40u);
    if (CALL_FF_LOAD_INTO(path, &sz, G_PTR(0x0049CA4Cu), 0x2000u) == 0 || sz != 0x2000u) return 0;
    void *light_tbl = G_PTR(0x0049CA4Cu);

    if (G_U8(0x00477CD4u) != 0) {
        snprintf(path, sizeof(path), "%s%s%s", dir, pal_base, (const char *)(uintptr_t)0x00477D38u);
        if (CALL_FF_LOAD_INTO(path, &sz, G_PTR(0x0049C4F4u), 0x2000u) == 0 || sz != 0x2000u) return 0;
        light_tbl = G_PTR(0x0049C4F4u);
    }

    snprintf(path, sizeof(path), "%s%s%s", dir, pal_base, (const char *)(uintptr_t)0x00477D30u);
    G_SET_PTR(0x0049BCA4u, light_tbl);
    if (CALL_FF_LOAD_INTO(path, &sz, G_PTR(0x0049CA44u), 0x0E00u) == 0) return 0;

    uint8_t *scn_cel = (uint8_t *)G_PTR(0x00483EBCu);
    *(uint32_t *)(scn_cel + 0x50) = G_U32(0x0049CA44u);
    if (*(uint32_t *)(scn_cel + 0x50) == 0 || sz != 0x0E00u) return 0;
    *(uint32_t *)(scn_cel + 0x4C) = 0x0Du;
    return 1;
}
AB_WRAP_R1(0x00429090u, Wall_LoadTilesetPaletteAndTables, uint32_t, const char *)

/* =========================================================================
 * @va 0x00430250 @name Wall_PrepareCelNopStub @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Wall_PrepareCelNopStub(void) { }
AB_WRAP_V0(0x00430250u, Wall_PrepareCelNopStub)

/* =========================================================================
 * @va 0x004305B0 @name Wall_BindTilesetStyleTable @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Wall_BindTilesetStyleTable(void) {
    const uint8_t *t4 = NULL, *t5 = NULL;
    G_SET_PTR(0x0049BA30u, (void *)0x00479628u);
    switch (G_U32(0x00472920u)) {
    case 3:  t4 = (const uint8_t *)0x004795C0u; t5 = (const uint8_t *)0x004795D0u; break;
    case 8:  t4 = (const uint8_t *)0x004795F0u; t5 = (const uint8_t *)0x004795E0u; break;
    case 4:  t4 = (const uint8_t *)0x004795F0u; t5 = (const uint8_t *)0x00479560u; break;
    case 5:  t4 = (const uint8_t *)0x004795F0u; t5 = (const uint8_t *)0x00479540u; break;
    case 6:  t4 = (const uint8_t *)0x004795F0u; t5 = (const uint8_t *)0x00479570u; break;
    case 7:  t4 = (const uint8_t *)0x004795F0u; t5 = (const uint8_t *)0x00479590u; break;
    case 1: case 10: case 11:
             t4 = (const uint8_t *)0x004795F0u; t5 = (const uint8_t *)0x00479530u; break;
    case 13: case 14:
             t4 = (const uint8_t *)0x004795F0u; t5 = (const uint8_t *)0x00479600u; break;
    case 9:  t4 = (const uint8_t *)0x004795F0u; t5 = (const uint8_t *)0x004795B0u;
             G_SET_PTR(0x0049BA30u, (void *)0x00479610u); break;
    case 12: case 16:
             t4 = (const uint8_t *)0x004795F0u; t5 = (const uint8_t *)0x00479580u; break;
    case 15: t4 = (const uint8_t *)0x004795F0u; t5 = (const uint8_t *)0x00479550u; break;
    case 0: case 2:
             t4 = (const uint8_t *)0x004795F0u; t5 = (const uint8_t *)0x004795A0u;
             G_SET_PTR(0x0049BA30u, (void *)0x00479610u); break;
    }

    if (t4 != NULL || t5 != NULL) {
        const uint32_t *tmpl = (const uint32_t *)0x00479688u;
        uint32_t *dst = (uint32_t *)0x0048F1B0u;
        for (int i = 0; i < 16; ++i, dst += 3) {
            uint8_t v5 = t5[i], v4 = t4[i];
            dst[0] = ((const uint32_t *)0x0049CE40u)[(v5 & 7u) * 3u];
            dst[1] = ((const uint32_t *)0x0049CE44u)[(v4 & 7u) * 3u];
            dst[2] = ((const uint32_t *)0x0049CE48u)[(v5 & 7u) * 3u];
            uint8_t *t = (uint8_t *)(uintptr_t)tmpl[i];
            *(uint32_t *)(t + 8) = (uint32_t)(uintptr_t)dst;
            *(uint32_t *)(t + 12) = (((v5 & 8u) == 0) && ((v4 & 8u) == 0)) ? 0x00479230u : 0x00479270u;
            *(uint32_t *)(t + 20) = (((v5 & 0x10u) == 0) && ((v4 & 0x10u) == 0)) ? 0u : 1u;
            if ((v5 & 0x20u) != 0 || (v4 & 0x20u) != 0) {
                *(uint32_t *)(t + 4) = 4u;
                *(uint32_t *)(t + 12) = 0x004792B0u;
                *(uint32_t *)(t + 16) = 0x400000u;
            }
        }
    }
}
AB_WRAP_V0(0x004305B0u, Wall_BindTilesetStyleTable)

void reimpl_register_wall_init(void) {
    AB_REG(0x00427800u, Wall_Init, 2);
    AB_REG(0x00429090u, Wall_LoadTilesetPaletteAndTables, 2);
    AB_REG(0x00430250u, Wall_PrepareCelNopStub, 1);
    AB_REG(0x004305B0u, Wall_BindTilesetStyleTable, 0);
}
