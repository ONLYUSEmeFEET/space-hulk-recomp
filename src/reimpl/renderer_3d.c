/*
 * renderer_3d.c - Phase 2 Batch 8C: Renderer3D subsystem (21/21 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"
#ifdef SH_ENHANCED
#include "enh/enh_config.h"
#include "enh/enh_interp.h"
#include "enh/enh_pip.h"
#include "enh/enh_scene.h"
#include "enh/enh_texcache.h"
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I8(va)   (*(volatile int8_t   *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void      (__cdecl *fn_void_t)(void);
typedef void     *(__cdecl *fn_mem_alloc_t)(size_t sz, uint32_t flags);
typedef uint32_t  (__cdecl *fn_grid_read_t)(const void *ptr, int32_t x, int32_t y);
typedef void      (__cdecl *fn_raster_desc_t)(void *desc);
typedef int32_t   (__cdecl *fn_abs_t)(int32_t x);
typedef void      (__cdecl *fn_flames_light_t)(uint32_t tile_va);
typedef uint32_t  (__cdecl *fn_tile_hash_t)(int32_t a, int32_t b);
typedef uint32_t *(__cdecl *fn_obj_next_t)(uint32_t prev_va, uint32_t tile_va, uint32_t flags);
typedef int32_t   (__cdecl *fn_hulk_coord_t)(uint32_t tile_va);
typedef uint32_t  (__cdecl *fn_heading_t)(uint32_t src_va, uint32_t dst_va);
typedef void      (__cdecl *fn_flame_scale_t)(uint32_t tile_va);
typedef int32_t   (__cdecl *fn_atan2_t)(int32_t dx, int32_t dy);
typedef uint32_t  (__cdecl *fn_rand_fast_t)(void);
typedef void      (__cdecl *fn_cel_shade8_t)(uint8_t *cel, int32_t lvl);
typedef void      (__cdecl *fn_rot_y_t)(uint32_t *src, uint32_t *dst, int32_t s, int32_t c, int32_t cnt);
typedef void      (__cdecl *fn_rot_yx_t)(uint32_t *src, uint32_t *dst, int32_t sy, int32_t cy, int32_t sx, int32_t cx, int32_t cnt);
typedef void      (__cdecl *fn_construct_t)(int32_t *parts, uint32_t anim, int32_t dir, int32_t var,
                                            int32_t a5, int32_t a6, int32_t a7, int32_t sx, int32_t sy, int32_t a10, int32_t dist);
typedef void      (__cdecl *fn_map_quad_t)(uint32_t *cel, const int32_t *quad);
typedef void      (__cdecl *fn_subcel_t)(const uint32_t *src, uint32_t *dst, uint32_t x, int32_t y, int32_t w, int32_t h);
typedef int32_t   (__cdecl *fn_draw_cel_t)(uint32_t *cel, int32_t mode, uint32_t flags);
typedef int32_t   (__cdecl *fn_mulsf16_t)(int32_t a, int32_t b);
typedef int32_t   (__cdecl *fn_divsf16_t)(int32_t a, int32_t b);
typedef int32_t   (__cdecl *fn_open_t)(const char *p, int32_t flags, int32_t mode);
typedef int32_t   (__cdecl *fn_lseek_t)(int32_t fd, int32_t off, int32_t wh);
typedef int32_t   (__cdecl *fn_write_t)(int32_t fd, const void *buf, int32_t len);
typedef int32_t   (__cdecl *fn_close_t)(int32_t fd);
typedef void      (__cdecl *fn_exit_t)(int32_t code);

#define CALL_DEBUG_NOP_DMV      ((fn_void_t)SH_FN(0x00432B20u))
#define CALL_CEL_NOP1           ((fn_void_t)SH_FN(0x00433B80u))
#define CALL_RASTER_DESC        ((fn_raster_desc_t)SH_FN(0x00438540u))
#define CALL_MEM_ALLOC          ((fn_mem_alloc_t)SH_FN(0x004299E0u))
#define CALL_GRID_READ          ((fn_grid_read_t)SH_FN(0x0041C640u))
#define CALL_DEBUG_PRINTF       ((fn_void_t)SH_FN(0x00419D80u))
#define CALL_WALL_BIND_STYLE    ((fn_void_t)SH_FN(0x004305B0u))
#define CALL_ABS                ((fn_abs_t)SH_FN(0x004289D0u))
#define CALL_FLAMES_LIGHT       ((fn_flames_light_t)SH_FN(0x00430070u))
#define CALL_DEBUG_OVERFLOW     ((fn_void_t)SH_FN(0x00432B10u))
#define CALL_TILE_HASH          ((fn_tile_hash_t)SH_FN(0x00405150u))
#define CALL_OBJ_NEXT           ((fn_obj_next_t)SH_FN(0x00409F70u))
#define CALL_HULK_X             ((fn_hulk_coord_t)SH_FN(0x0041C730u))
#define CALL_HULK_Y             ((fn_hulk_coord_t)SH_FN(0x0041C750u))
#define CALL_HEADING            ((fn_heading_t)SH_FN(0x00420EB0u))
#define CALL_FLAME_SCALE        ((fn_flame_scale_t)SH_FN(0x00428960u))
#define CALL_ATAN2              ((fn_atan2_t)SH_FN(0x00429610u))
#define CALL_RAND_FAST          ((fn_rand_fast_t)SH_FN(0x00429C10u))
#define CALL_CEL_SHADE8         ((fn_cel_shade8_t)SH_FN(0x004339C0u))
#define CALL_ROT_Y              ((fn_rot_y_t)SH_FN(0x00439484u))
#define CALL_ROT_YX             ((fn_rot_yx_t)SH_FN(0x0043951Au))
#define CALL_CONSTRUCT_OBJ      ((fn_construct_t)SH_FN(0x00428700u))
#define CALL_MAP_QUAD           ((fn_map_quad_t)SH_FN(0x00428BB0u))
#define CALL_FAST_MAP_QUAD      ((fn_map_quad_t)SH_FN(0x00428BF0u))
#define CALL_MAP_QUAD_FLIPX     ((fn_map_quad_t)SH_FN(0x00428C70u))
#define CALL_SUBCEL             ((fn_subcel_t)SH_FN(0x00430540u))
#define CALL_DRAW_CEL           ((fn_draw_cel_t)SH_FN(0x004338E0u))
#define CALL_MULSF16            ((fn_mulsf16_t)SH_FN(0x00417150u))
#define CALL_DIVSF16            ((fn_divsf16_t)SH_FN(0x00417170u))
#define CALL_DEBUG_NOP_WALL     ((fn_void_t)SH_FN(0x00432AA0u))
#define CALL_CRT_OPEN           ((fn_open_t)SH_FN(0x00457080u))
#define CALL_CRT_LSEEK          ((fn_lseek_t)SH_FN(0x00451E40u))
#define CALL_CRT_WRITE          ((fn_write_t)SH_FN(0x00451A70u))
#define CALL_CRT_CLOSE          ((fn_close_t)SH_FN(0x00455F30u))
#define CALL_CRT_EXIT           ((fn_exit_t)SH_FN(0x00447260u))

static void     __cdecl reimpl_Renderer_RebuildDoubleHeightFlags(void);
static void     __cdecl reimpl_Draw_Hulk(uint32_t *cam_unit);
static void     __cdecl reimpl_Renderer_InitWallTemplates(void);
static void     __cdecl reimpl_Renderer_ResetLocalVisGrid(uint32_t cam_va);
static void     __cdecl reimpl_Renderer_CastVisibilityRays(uint32_t *cam_unit);
static void     __cdecl reimpl_Renderer_WalkRayTiles(int32_t tx, int32_t ty);
static void     __cdecl reimpl_Renderer_EmitWallOrDoor(uint32_t gx, uint32_t gy, uint32_t *meta, uint32_t dir_flags, uint32_t depth);
static void     __cdecl reimpl_Renderer_InsertSortedSprite(const void *ent, uint32_t cel_va, uint32_t aux, uint32_t z_off, uint32_t scale, uint32_t flags, uint32_t depth4);
static void     __cdecl reimpl_Renderer_EmitTileContents(uint32_t gx, uint32_t gy, uint32_t *meta, uint32_t dir_idx, uint32_t depth);
static void     __cdecl reimpl_Renderer_TransformVertices(void);
static void     __cdecl reimpl_Renderer_RasterizeBuckets(void *verts, void *polys, int32_t vcnt);
static void     __cdecl reimpl_Renderer_DrawClippedQuadCel(const uint32_t *src_cel, int32_t u_scale, int32_t v_scale, int32_t flip_x, const int32_t *quad, int32_t dist);
static uint32_t __cdecl reimpl_Renderer_ClipAndDrawQuad(int32_t *p0, int32_t *p1, int32_t *p2, int32_t *p3, int32_t clip_x, int32_t clip_y, const uint32_t *cel_lo, const uint32_t *cel_hi, uint8_t force_side, uint32_t pflags);
static int32_t  __cdecl reimpl_Renderer_ClipEdgeXZ(int32_t x0, int32_t z0, int32_t x1, int32_t z1, int32_t slope, int32_t *out);
static int32_t  __cdecl reimpl_Renderer_ClipEdgeYZ(int32_t y0, int32_t z0, int32_t y1, int32_t z1, int32_t slope, int32_t *out);
static uint32_t __cdecl reimpl_Renderer_ApplyDistanceLight(void *cel, int32_t dist);
static void     __cdecl reimpl_Renderer_TickAnimatedTextures(void);
static void     __cdecl reimpl_Renderer_SliceCurvedWallCels(void);

/* =========================================================================
 * @va 0x00428900 @name Draw_Main_View @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Draw_Main_View(void *desc) {
    CALL_DEBUG_NOP_DMV();
    int32_t tidx = G_I32(0x0047A98Cu);
    if (tidx == -1) tidx = G_I32(0x004A5058u);
    reimpl_Draw_Hulk((uint32_t *)0x00472008u + tidx * 0x2E);
    CALL_CEL_NOP1();
    CALL_RASTER_DESC(desc);
}
AB_WRAP_V1(0x00428900u, Draw_Main_View, void *)

/* =========================================================================
 * @va 0x00428FB0 @name Renderer_AllocLookupTables @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Renderer_AllocLookupTables(void) {
    G_SET_PTR(0x0049CA50u, CALL_MEM_ALLOC(0x10000u, 0xC0000000u));
    if (!G_PTR(0x0049CA50u)) return 0;
    G_SET_PTR(0x0049C600u, CALL_MEM_ALLOC(0x10000u, 0xC0000000u));
    if (!G_PTR(0x0049C600u)) return 0;
    if (G_U32(0x0045A6FCu) == 0) {
        G_SET_PTR(0x0049CA18u, NULL);
    } else {
        G_SET_PTR(0x0049CA18u, CALL_MEM_ALLOC(0x20000u, 0xC0000000u));
        if (!G_PTR(0x0049CA18u)) return 0;
    }
    G_SET_PTR(0x0049CA44u, CALL_MEM_ALLOC(0x0E00u, 0xC0000000u));
    if (!G_PTR(0x0049CA44u)) return 0;
    G_SET_PTR(0x0049CA4Cu, CALL_MEM_ALLOC(0x2000u, 0xC0000000u));
    if (!G_PTR(0x0049CA4Cu)) return 0;
    G_SET_PTR(0x0049C4F4u, CALL_MEM_ALLOC(0x2000u, 0x40000000u));
    if (!G_PTR(0x0049C4F4u)) return 0;
    G_U32(0x0045DEB4u) = 0xFFu;
    G_SET_PTR(0x0045DEB8u, G_PTR(0x0049CA50u));
    return 1;
}
AB_WRAP_R0(0x00428FB0u, Renderer_AllocLookupTables, uint32_t)

/* =========================================================================
 * @va 0x0042B330 @name Renderer_RebuildDoubleHeightFlags @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_RebuildDoubleHeightFlags(void) {
    uint32_t *g = (uint32_t *)0x00460518u;
    uint32_t *m = (uint32_t *)0x00467A48u;
    G_I32(0x0049DBB4u) = 0x1D4C;
    int32_t mw = G_I32(0x0046050Cu);
    int32_t mh = G_I32(0x00460510u);
    for (int32_t y = 0; y < mh; ++y) {
        for (int32_t x = 0; x < mw; ++x, ++g, ++m) {
            *g &= 0xFFF87FFFu;
            if ((((uint8_t *)m)[2] & 0x20u) != 0) {
                if ((CALL_GRID_READ(m - mw, x, y - 1) & 0x200000u) == 0) *g |= 0x40000u;
                if ((CALL_GRID_READ(m +  1, x + 1, y) & 0x200000u) == 0) *g |= 0x08000u;
                if ((CALL_GRID_READ(m + mw, x, y + 1) & 0x200000u) == 0) *g |= 0x20000u;
                if ((CALL_GRID_READ(m -  1, x - 1, y) & 0x200000u) == 0) *g |= 0x10000u;
            }
        }
    }
}
AB_WRAP_V0(0x0042B330u, Renderer_RebuildDoubleHeightFlags)

/* =========================================================================
 * @va 0x0042B430 @name Draw_Hulk @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Draw_Hulk(uint32_t *cam) {
    G_I32(0x004928A8u) = ((const int32_t *)0x00492850u)[((uint8_t *)cam)[0x86]];
    reimpl_Renderer_TickAnimatedTextures();

    if ((G_U8(0x004A2849u) & 0x20u) != 0) {
        uint32_t *meta = (uint32_t *)(uintptr_t)(G_U32(0x0049DBB4u) * 4u + cam[3]);
        uint8_t sh = 0;
        uint32_t mask = 0x0Fu;
        switch ((*cam + 0x20u) & 0xC0u) {
        case 0x00u: sh = 8;  mask = 0x0F00u; break;
        case 0x40u: sh = 4;  mask = 0x00F0u; break;
        case 0x80u: sh = 12; mask = 0xF000u; break;
        case 0xC0u: sh = 0;  mask = 0x000Fu; break;
        }
        uint32_t cur_style = (*meta & mask) >> sh;
        uint32_t ed = G_U32(0x00477EC8u);
        uint8_t shift_held = G_U8(0x004734B9u) & 1u;
        if (ed & 4u) { G_U32(0x00477EC8u) &= ~4u; if (!shift_held) *meta |= 0x400000u; else *meta &= ~0x400000u; }
        if (ed & 2u) { G_U32(0x00477EC8u) &= ~2u; if (!shift_held) *meta |= 0x800000u; else *meta &= ~0x800000u; }
        if (ed & 8u) {
            G_U32(0x00477EC8u) &= ~8u;
            if (!shift_held) {
                uint32_t tid = G_U32(0x00472920u);
                if (tid == 3u || tid == 8u || tid == 0x0Eu || tid == 0x0Du) *meta |= 0x200000u;
            } else {
                *meta &= ~0x200000u;
            }
            reimpl_Renderer_RebuildDoubleHeightFlags();
        }
        uint32_t next_style = cur_style;
        if (G_U32(0x00477EC8u) & 1u) {
            G_U32(0x00477EC8u) &= ~1u;
            next_style = shift_held ? (cur_style - 1u) : (cur_style + 1u);
        }
        uint32_t bits = (next_style & 0x0Fu) << sh;
        *meta = (*meta & (~mask | 0xFFFF0000u)) | bits;
        if (G_U32(0x00477EC8u) & 0x10u) {
            G_U32(0x00477EC8u) &= ~0x10u;
            char fname[40];
            snprintf(fname, sizeof(fname), "%s%s", (const char *)G_PTR(0x004A27FCu), (const char *)0x00479F9Cu);
            CALL_DEBUG_PRINTF();
            int32_t fd = CALL_CRT_OPEN(fname, 0x8302, 0x80);
            if (fd == -1) { CALL_DEBUG_PRINTF(); CALL_CRT_EXIT(1); }
            CALL_CRT_LSEEK(fd, 0, 0);
            CALL_CRT_WRITE(fd, (const void *)0x00467A48u, G_I32(0x00460510u) * G_I32(0x0046050Cu) * 4);
            CALL_CRT_CLOSE(fd);
            CALL_DEBUG_PRINTF();
        }
    }

    G_SET_PTR(0x0049CEE4u, cam);
    G_U32(0x0049CE00u) = *cam & 0xFFu;
    G_I32(0x0048F274u) = (int32_t)(cam[0x2C] << 8);
    G_U32(0x00479178u) = G_U32(0x00479178u) + 1u;

    reimpl_Renderer_ResetLocalVisGrid((uint32_t)(uintptr_t)cam);
#ifdef SH_ENHANCED
    if (sh_enh_gpu_3d_active()) {
        enh_scene_begin_3d();
        int cam_tidx = (int)(((uintptr_t)cam - (uintptr_t)0x00472008u) / (0x2Eu * sizeof(uint32_t)));
        enh_interp_record_scene_cam(cam, cam_tidx);
    }
#endif
    reimpl_Renderer_CastVisibilityRays(cam);
    if (G_I32(0x004927A4u) > 0x513) CALL_DEBUG_PRINTF();
    if (G_U32(0x00486850u) > 0x00497D1Fu) CALL_DEBUG_PRINTF();
    if (G_U32(0x0049BA24u) > 0x0048EFFFu) CALL_DEBUG_PRINTF();
    if (G_I32(0x004927A4u) != 0) {
        reimpl_Renderer_TransformVertices();
        reimpl_Renderer_RasterizeBuckets((void *)0x00497D30u, (void *)0x004965B0u, G_I32(0x004927A4u));
    }
#ifdef SH_ENHANCED
    if (g_enh_scene.in_3d_capture) {
        enh_scene_end_3d();
        if (sh_enh_pip_active()) {
            int cam_tidx = (int)(((uintptr_t)cam - (uintptr_t)0x00472008u) / (0x2Eu * sizeof(uint32_t)));
            enh_pip_capture_all(cam_tidx);
        }
    }
#endif
}
AB_WRAP_V1(0x0042B430u, Draw_Hulk, uint32_t *)

#ifdef SH_ENHANCED
void enh_renderer_capture_pip_view(uint32_t *cam) {
    if (!cam || cam[3] == 0u) return;
    /* Save renderer globals that Draw_Hulk writes so main viewport & sim stay 100% untouched. */
    int32_t  sv_pitch = G_I32(0x004928A8u);
    void    *sv_cam   = G_PTR(0x0049CEE4u);
    uint32_t sv_yaw   = G_U32(0x0049CE00u);
    int32_t  sv_bob   = G_I32(0x0048F274u);

    G_I32(0x004928A8u) = ((const int32_t *)0x00492850u)[((uint8_t *)cam)[0x86]];
    G_SET_PTR(0x0049CEE4u, cam);
    G_U32(0x0049CE00u) = *cam & 0xFFu;
    G_I32(0x0048F274u) = (int32_t)(cam[0x2C] << 8);

    reimpl_Renderer_ResetLocalVisGrid((uint32_t)(uintptr_t)cam);
    reimpl_Renderer_CastVisibilityRays(cam);
    if (G_I32(0x004927A4u) != 0) {
        reimpl_Renderer_TransformVertices();
        reimpl_Renderer_RasterizeBuckets((void *)0x00497D30u, (void *)0x004965B0u, G_I32(0x004927A4u));
    }

    G_I32(0x004928A8u) = sv_pitch;
    G_SET_PTR(0x0049CEE4u, sv_cam);
    G_U32(0x0049CE00u) = sv_yaw;
    G_I32(0x0048F274u) = sv_bob;
}
#endif

/* =========================================================================
 * @va 0x0042B850 @name Renderer_InitWallTemplates @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_InitWallTemplates(void) {
    uint32_t *tex = (uint32_t *)0x0049CE40u;
    for (const uint32_t *pp = (const uint32_t *)0x00479688u; pp < (const uint32_t *)0x004796A8u; ++pp, tex += 3) {
        uint32_t *t = (uint32_t *)(uintptr_t)(*pp);
        t[0] = 2u; t[1] = 2u; t[2] = (uint32_t)(uintptr_t)tex;
        t[3] = 0x00479230u; t[4] = 0; t[5] = 0;
    }
    tex = (uint32_t *)0x0049CE40u;
    for (const uint32_t *pp = (const uint32_t *)0x004796A8u; pp < (const uint32_t *)0x004796CCu; ++pp, tex += 3) {
        uint32_t *t = (uint32_t *)(uintptr_t)(*pp);
        t[0] = 2u; t[1] = 2u; t[2] = (uint32_t)(uintptr_t)tex;
        t[3] = 0x00479270u; t[4] = 0; t[5] = 0;
    }
}
AB_WRAP_V0(0x0042B850u, Renderer_InitWallTemplates)

/* =========================================================================
 * @va 0x0042B8D0 @name Renderer_InitSceneBuffers @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_InitSceneBuffers(void) {
#ifdef SH_ENHANCED
    enh_texcache_clear();
    enh_scene_clear_3d();
    enh_pip_reset();
#endif
    reimpl_Renderer_InitWallTemplates();
    G_I32(0x004928ACu) = 1;
    CALL_WALL_BIND_STYLE();
    reimpl_Renderer_SliceCurvedWallCels();
    G_I32(0x0047921Cu) = G_I32(0x0046050Cu);
    G_U32(0x004928A0u) = 0;
    G_U32(0x0048F134u) = 0xFFFFAB80u;
    G_U32(0x0049BA20u) = 0;
    G_I32(0x00479214u) = -G_I32(0x0046050Cu);

    uint8_t *p = (uint8_t *)0x0048F010u;
    for (int i = 0; i < 17; ++i, p += 17) {
        p[0] = 0xFFu;
        p[16] = 0xFFu;
        ((uint8_t *)0x0048F010u)[i] = 0xFFu;
        ((uint8_t *)0x0048F120u)[i] = 0xFFu;
    }
    for (uint32_t *q = (uint32_t *)0x00486880u; q < (uint32_t *)0x0048A334u; q += 0x0D) {
        *q = 0xFFFFFFFFu;
    }
}
AB_WRAP_V0(0x0042B8D0u, Renderer_InitSceneBuffers)

/* =========================================================================
 * @va 0x0042B960 @name Renderer_ResetLocalVisGrid @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_ResetLocalVisGrid(uint32_t cam_va) {
    memset((void *)0x0048F140u, 0, 0x1Cu * 4u);
    uint32_t *cell = (uint32_t *)0x00486C28u;
    uint8_t *vis = (uint8_t *)0x0048F022u;
    int32_t mw = G_I32(0x0046050Cu);
    const uint8_t *tile = (const uint8_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(cam_va + 0x0Cu) - (uint32_t)(mw * 0x1C + 0x1C));
    for (int y = 0; y < 15; ++y) {
        for (int x = 0; x < 15; ++x) {
            uint8_t solid = *tile & 1u;
            tile += 4;
            *vis++ = solid;
            if (solid == 0) { cell[0] = 0; cell[5] = 0; }
            else            { cell[0] = 0xFFFFFFFFu; cell[5] = (uint32_t)(uintptr_t)(cell + 1); }
            cell += 0x0D;
        }
        cell += 0x1A;
        vis += 2;
        tile += mw * 4 - 0x3C;
    }
}
AB_WRAP_V1(0x0042B960u, Renderer_ResetLocalVisGrid, uint32_t)

/* =========================================================================
 * @va 0x0042B9F0 @name Renderer_CastVisibilityRays @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_CastVisibilityRays(uint32_t *cam) {
    G_U32(0x00492898u) = 0;
    G_U32(0x0049BA34u) = 0;
    G_U32(0x004927CCu) = 0;
    G_SET_PTR(0x0049BA24u, (void *)0x0048A410u);
    G_U32(0x0049BA2Cu) = (*cam & 0xFFu) << 16;
    G_U32(0x00492890u) = *cam & 0xFFu;
    uint32_t ridx = ((*cam - 0x20u) & 0xFFu) * 2u;
    uint32_t fx = cam[1] & 0xFFFFu;
    uint32_t fy = cam[2] & 0xFFFFu;
    G_U32(0x0048F278u) = fx + 0x80000u;
    G_I32(0x0049289Cu) = (int32_t)(G_U32(0x0048F278u) >> 16);
    G_U32(0x0048F27Cu) = fy + 0x80000u;
    G_I32(0x004928A4u) = (int32_t)(G_U32(0x0048F27Cu) >> 16);
    G_SET_PTR(0x00491134u, (uint8_t *)0x0048F010u + G_I32(0x004928A4u) + G_I32(0x0049289Cu) * 17);
    G_U32(0x004927C4u) = cam[3];
    G_I32(0x004927A4u) = 0;
    G_SET_PTR(0x004927A8u, (void *)0x00497D30u);
    G_U32(0x00492840u) = 0;
    G_SET_PTR(0x0049BA28u, (void *)0x004928B0u);
    G_SET_PTR(0x00486850u, (void *)0x004965B0u);
    G_SET_PTR(0x0048F004u, (void *)0x00491140u);
    G_SET_PTR(0x00492798u, G_PTR(0x00491134u));

    switch ((G_U32(0x00492890u) + 0x20u) & 0xC0u) {
    case 0x00u:
        reimpl_Renderer_WalkRayTiles((int32_t)(fx + 0x7FFF0u), (int32_t)fy);
        reimpl_Renderer_WalkRayTiles(G_I32(0x0048F278u) + 0x10, G_I32(0x0048F27Cu) - 0x80000);
        break;
    case 0x40u:
        reimpl_Renderer_WalkRayTiles((int32_t)(fx + 0x100000u), (int32_t)(fy + 0x7FFF0u));
        reimpl_Renderer_WalkRayTiles(G_I32(0x0048F278u) + 0x80000, G_I32(0x0048F27Cu) + 0x10);
        break;
    case 0x80u:
        reimpl_Renderer_WalkRayTiles((int32_t)(fx + 0x7FFF0u), (int32_t)(fy + 0x100000u));
        reimpl_Renderer_WalkRayTiles(G_I32(0x0048F278u) + 0x10, G_I32(0x0048F27Cu) + 0x80000);
        break;
    case 0xC0u:
        reimpl_Renderer_WalkRayTiles((int32_t)fx, (int32_t)(fy + 0x80010u));
        reimpl_Renderer_WalkRayTiles(G_I32(0x0048F278u) - 0x80000, G_I32(0x0048F27Cu) - 0x10);
        break;
    }

    uint32_t lidx = ridx;
    const int32_t *rays = (const int32_t *)0x00479708u;
    int ray_steps = 10;
#ifdef SH_ENHANCED
    if (sh_enh_widescreen_active()) ray_steps = 14;
#endif
    for (int i = 0; i < ray_steps; ++i) {
#ifdef SH_ENHANCED
        /* Guard against overflowing the 1996 fixed 0x514-vertex BSS array in wide cathedrals */
        if (i >= 10 && (G_I32(0x004927A4u) > 0x440 || G_U32(0x00486850u) > 0x00497A00u)) break;
#endif
        int32_t rx = rays[ridx],     ry = rays[ridx + 1];
        int32_t lx = rays[lidx],     ly = rays[lidx + 1];
        if (i == 0) {
            reimpl_Renderer_WalkRayTiles(rx, ry);
            if (rx == 0 || rx == 0x100000) { ly -= 0x10; ry += 0x10; }
            else                           { lx -= 0x10; rx += 0x10; }
        }
        reimpl_Renderer_WalkRayTiles(rx, ry);
        ridx = (ridx + 8u) & 0x1FFu;
        lidx = (lidx - 8u) & 0x1FFu;
        reimpl_Renderer_WalkRayTiles(lx, ly);
    }
}
AB_WRAP_V1(0x0042B9F0u, Renderer_CastVisibilityRays, uint32_t *)

/* =========================================================================
 * @va 0x0042BD50 @name Renderer_WalkRayTiles @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_WalkRayTiles(int32_t tx, int32_t ty) {
    uint32_t cy = G_U32(0x0048F27Cu);
    uint32_t cx = G_U32(0x0048F278u);
    int32_t dx = (tx - (int32_t)cx) >> 3;
    int32_t dy = (ty - (int32_t)cy) >> 3;
    int y_major = (CALL_ABS(dx) < CALL_ABS(dy));
    (void)CALL_ABS(y_major ? dx : dy);

    int32_t sx = (dx > 0) ? 1 : -1;
    int32_t sy_vis = (dy > 0) ? 17 : -17;
    uint32_t x_flag = (dx > 0) ? 0x40u : 0x80u;
    uint32_t y_flag = (dy > 0) ? 0x10u : 0x20u;
    uint32_t x_dh   = (dx > 0) ? 0x8000u : 0x10000u;
    uint32_t y_dh   = (dy > 0) ? 0x20000u : 0x40000u;
    int32_t x_fp    = (dx > 0) ? 0x10000 : -0x10000;
    int32_t sy_map  = (dy > 0) ? G_I32(0x0046050Cu) : -G_I32(0x0046050Cu);
    int32_t y_fp    = (dy > 0) ? 0x10000 : -0x10000;

    uint32_t y_cross, dir_idx;
    int force_x;
    uint32_t *tile;
    uint8_t *vis;
    if (y_major) {
        y_cross = 0x10000u; force_x = 0;
        tile = (uint32_t *)G_PTR(0x004927C4u) - sy_map;
        vis  = (uint8_t *)G_PTR(0x00491134u) - sy_vis;
        dir_idx = (dx > 0) ? 1u : 3u;
    } else {
        cx -= (uint32_t)dx;
        y_cross = 0; force_x = 1;
        tile = (uint32_t *)G_PTR(0x004927C4u) - sx;
        vis  = (uint8_t *)G_PTR(0x00491134u) - sx;
        dir_idx = (dy > 0) ? 2u : 0u;
    }

    uint32_t all_m = y_flag | x_flag | 8u;
    int32_t meta_off = G_I32(0x0049DBB4u);

    for (int32_t step = 0; step <= 5; ++step) {
        if ((y_cross & 0x10000u) != 0) {
            vis += sy_vis;
            tile += sy_map;
            if (y_major) {
                if ((*tile & 1u) != 0) return;
                uint32_t cur_m = *vis & all_m;
                if (cur_m != all_m) {
                    if ((cur_m & 8u) == 0) {
                        reimpl_Renderer_EmitTileContents(cx, cy, tile + meta_off, dir_idx, (uint32_t)(step * 4 + 1));
                        *vis |= 8u;
                    }
                    if ((cur_m & y_flag) == 0) {
                        *vis |= (uint8_t)y_flag;
                        if ((tile[sy_map] & 1u) != 0)
                            reimpl_Renderer_EmitWallOrDoor(cx, cy, tile + meta_off, y_flag, (uint32_t)(step * 4 + 3));
                        else if ((*tile & y_dh) != 0)
                            reimpl_Renderer_EmitWallOrDoor(cx, cy, tile + meta_off, y_flag | 0x1000u, (uint32_t)(step * 4 + 3));
                    }
                    if ((cur_m & x_flag) == 0) {
                        *vis |= (uint8_t)x_flag;
                        if ((tile[sx] & 1u) != 0)
                            reimpl_Renderer_EmitWallOrDoor(cx, cy, tile + meta_off, x_flag, (uint32_t)(step * 4 + 3));
                        else if ((*tile & x_dh) != 0)
                            reimpl_Renderer_EmitWallOrDoor(cx, cy, tile + meta_off, x_flag | 0x1000u, (uint32_t)(step * 4 + 3));
                    }
                }
            }
            uint32_t *adj = tile + sx;
            if ((*adj & 1u) == 0) {
                uint8_t *avis = vis + sx;
                uint32_t cur_m = *avis & all_m;
                if (cur_m != all_m) {
                    uint32_t ax = cx + (uint32_t)x_fp;
                    int32_t d1 = G_I32(0x0049289Cu) - ((int32_t)ax >> 16); if (d1 < 0) d1 = -d1;
                    int32_t d2 = G_I32(0x004928A4u) - ((int32_t)cy >> 16); if (d2 < 0) d2 = -d2;
                    if (d1 < d2) d1 = d2;
                    if (d1 < step) d1 = step;
                    if ((cur_m & 8u) == 0) {
                        reimpl_Renderer_EmitTileContents(ax, cy, adj + meta_off, dir_idx, (uint32_t)(d1 * 4 + 1));
                        *avis |= 8u;
                    }
                    if ((cur_m & x_flag) == 0) {
                        *avis |= (uint8_t)x_flag;
                        if ((adj[sx] & 1u) != 0)
                            reimpl_Renderer_EmitWallOrDoor(ax, cy, adj + meta_off, x_flag, (uint32_t)(d1 * 4 + 3));
                        else if ((*adj & x_dh) != 0)
                            reimpl_Renderer_EmitWallOrDoor(ax, cy, adj + meta_off, x_flag | 0x1000u, (uint32_t)(d1 * 4 + 3));
                    }
                    if ((cur_m & y_flag) == 0) {
                        *avis |= (uint8_t)y_flag;
                        if ((adj[sy_map] & 1u) != 0)
                            reimpl_Renderer_EmitWallOrDoor(ax, cy, adj + meta_off, y_flag, (uint32_t)(d1 * 4 + 3));
                        else if ((*adj & y_dh) != 0)
                            reimpl_Renderer_EmitWallOrDoor(ax, cy, adj + meta_off, y_flag | 0x1000u, (uint32_t)(d1 * 4 + 3));
                    }
                }
            }
        }

        uint32_t nx = cx + (uint32_t)dx;
        if (((cx ^ nx) & 0x10000u) != 0 || force_x) {
            force_x = 0;
            vis += sx;
            tile += sx;
            if (!y_major) {
                if ((*tile & 1u) != 0) return;
                uint32_t cur_m = *vis & all_m;
                if (cur_m != all_m) {
                    if ((cur_m & 8u) == 0) {
                        reimpl_Renderer_EmitTileContents(nx, cy, tile + meta_off, dir_idx, (uint32_t)(step * 4 + 1));
                        *vis |= 8u;
                    }
                    if ((cur_m & y_flag) == 0) {
                        *vis |= (uint8_t)y_flag;
                        if ((tile[sy_map] & 1u) != 0)
                            reimpl_Renderer_EmitWallOrDoor(nx, cy, tile + meta_off, y_flag, (uint32_t)(step * 4 + 3));
                        else if ((*tile & y_dh) != 0)
                            reimpl_Renderer_EmitWallOrDoor(nx, cy, tile + meta_off, y_flag | 0x1000u, (uint32_t)(step * 4 + 3));
                    }
                    if ((cur_m & x_flag) == 0) {
                        *vis |= (uint8_t)x_flag;
                        if ((tile[sx] & 1u) != 0)
                            reimpl_Renderer_EmitWallOrDoor(nx, cy, tile + meta_off, x_flag, (uint32_t)(step * 4 + 3));
                        else if ((*tile & x_dh) != 0)
                            reimpl_Renderer_EmitWallOrDoor(nx, cy, tile + meta_off, x_flag | 0x1000u, (uint32_t)(step * 4 + 3));
                    }
                }
                uint32_t *adj = tile + sy_map;
                if ((*adj & 1u) == 0) {
                    uint8_t *avis = vis + sy_vis;
                    uint32_t cur_m2 = *avis & all_m;
                    if (cur_m2 != all_m) {
                        uint32_t ay = cy + (uint32_t)y_fp;
                        int32_t d1 = G_I32(0x0049289Cu) - ((int32_t)nx >> 16); if (d1 < 0) d1 = -d1;
                        int32_t d2 = G_I32(0x004928A4u) - ((int32_t)ay >> 16); if (d2 < 0) d2 = -d2;
                        if (d1 < d2) d1 = d2;
                        if (d1 < step) d1 = step;
                        if ((cur_m2 & 8u) == 0) {
                            reimpl_Renderer_EmitTileContents(nx, ay, adj + meta_off, dir_idx, (uint32_t)(d1 * 4 + 1));
                            *avis |= 8u;
                        }
                        if ((cur_m2 & y_flag) == 0) {
                            *avis |= (uint8_t)y_flag;
                            if ((adj[sy_map] & 1u) != 0)
                                reimpl_Renderer_EmitWallOrDoor(nx, ay, adj + meta_off, y_flag, (uint32_t)(d1 * 4 + 3));
                            else if ((*adj & y_dh) != 0)
                                reimpl_Renderer_EmitWallOrDoor(nx, ay, adj + meta_off, y_flag | 0x1000u, (uint32_t)(d1 * 4 + 3));
                        }
                        if ((cur_m2 & x_flag) == 0) {
                            *avis |= (uint8_t)x_flag;
                            if ((adj[sx] & 1u) != 0)
                                reimpl_Renderer_EmitWallOrDoor(nx, ay, adj + meta_off, x_flag, (uint32_t)(d1 * 4 + 3));
                            else if ((*adj & x_dh) != 0)
                                reimpl_Renderer_EmitWallOrDoor(nx, ay, adj + meta_off, x_flag | 0x1000u, (uint32_t)(d1 * 4 + 3));
                        }
                    }
                }
            }
        }
        y_cross = cy ^ (cy + (uint32_t)dy);
        cx = nx;
        cy += (uint32_t)dy;
    }
}
AB_WRAP_V2(0x0042BD50u, Renderer_WalkRayTiles, int32_t, int32_t)

/* =========================================================================
 * @va 0x0042C510 @name Renderer_EmitWallOrDoor @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_EmitWallOrDoor(
    uint32_t gx, uint32_t gy, uint32_t *meta, uint32_t dir_flags, uint32_t depth)
{
    if (depth >= 0x18u) return;
    int32_t meta_off = G_I32(0x0049DBB4u);
    uint32_t is_upper = dir_flags & 0x1000u;
    uint32_t dir = dir_flags & ~0x1000u;
    uint32_t dummy_meta = 0;
    uint32_t *mptr = meta;
    int32_t *tmpl = NULL;
    uint32_t pflags = 0;
    int record_wall = 1;

    if (meta == NULL) {
        pflags = 0x2000u;
        mptr = &dummy_meta;
        tmpl = (G_I32(0x0048F280u) == 0) ? (int32_t *)0x00479670u : (int32_t *)0x00479658u;
        record_wall = 0;
        tmpl[2] = (int32_t)(uintptr_t)((uint32_t *)0x0049CB00u + (G_U32(0x0049279Cu) & 0xFFu));
    }

    uint32_t gy_hi = gy & 0xFF0000u;
    int32_t cidx = ((int32_t)(gx & 0xFF0000u) >> 16) + ((int32_t)gy_hi >> 12) + ((int32_t)gy_hi >> 16);
    int32_t *cell = (int32_t *)0x00486880u + cidx * 0x0D;
    if (cell[5] - (int32_t)(uintptr_t)cell == 4 || cell[0] == -1) return;

    int32_t wx = (int32_t)((gx & 0xFF0000u) - G_U32(0x0048F278u)) * 0x140;
    int32_t wz = (int32_t)(G_U32(0x0048F27Cu) - gy_hi) * 0x140;

    uint32_t dir_bit, style_bits, style;
    int32_t side_idx;
    switch (dir) {
    case 0x10u: dir_bit = 0x4000000u; side_idx = 2; style_bits = *mptr & 0xF000u; style = style_bits >> 12; break;
    case 0x20u: dir_bit = 0x1000000u; side_idx = 0; style_bits = *mptr & 0x0F00u; style = style_bits >> 8;  break;
    case 0x40u: dir_bit = 0x2000000u; side_idx = 1; style_bits = *mptr & 0x00F0u; style = style_bits >> 4;  break;
    default:    CALL_DEBUG_PRINTF(); /* fall through */
    case 0x80u: dir_bit = 0x8000000u; side_idx = 3; style_bits = *mptr & 0x000Fu; style = style_bits;       break;
    }
    if (style > 0x0Fu) { CALL_DEBUG_PRINTF(); style = 0; }
    if (tmpl == NULL) {
        tmpl = (int32_t *)(uintptr_t)(((*mptr & 0x200000u) == 0) ? ((const uint32_t *)0x00479688u)[style] : ((const uint32_t *)0x004796C8u)[style]);
    }

    int32_t *cnts = (int32_t *)0x0048F140u;
    int32_t bpos = cnts[depth];
    cnts[depth] = bpos + 1;
    int32_t slot = bpos + (int32_t)depth * 0x46;
    ((uint32_t *)0x004849B0u)[slot] = G_U32(0x0049BA28u);
    ((uint32_t *)0x0048F290u)[slot] = G_U32(0x00486850u);
    if (bpos + 1 > 0x45) CALL_DEBUG_OVERFLOW();

    uint32_t mv = *mptr;
    if ((mv & 0xF0000u) > 0x20000u || ((mv & 0x100000u) != 0 && (mv & 0xF0000u) >= 0x20000u)) {
        pflags |= 0x800000u;
    } else if ((mv & 0x1F0000u) != 0) {
        pflags |= 0x80000u;
    }

    if ((((uint8_t *)tmpl)[0x12] & 0x40u) != 0) {
        int32_t step = ((const int32_t *)0x00479210u)[side_idx];
        uint32_t smask = ((const uint32_t *)0x00479220u)[side_idx];
        uint8_t sshift = ((const uint8_t *)0x00479000u)[side_idx * 4] & 0x1Fu;
        const uint32_t *wtbls = (const uint32_t *)0x00479688u;
        uint32_t nv1 = mptr[step] & smask;
        if ((meta[step - meta_off] & 1u) != 0 || (nv1 != style_bits && (((const uint8_t *)(uintptr_t)wtbls[nv1 >> sshift])[0x12] & 0x40u) == 0)) {
            pflags |= 0x500000u;
        } else {
            pflags |= 0x400000u;
        }
        uint32_t nv2 = mptr[-step] & smask;
        if ((meta[-meta_off - step] & 1u) != 0 || (nv2 != style_bits && (((const uint8_t *)(uintptr_t)wtbls[nv2 >> sshift])[0x12] & 0x40u) == 0)) {
            pflags |= 0x200000u;
        }
    }

    if ((mv & 0x200000u) != 0) pflags |= 0x20000000u;
    if (is_upper != 0)         pflags |= 0x30000000u;
    if ((mv & 0x20000000u) != 0) pflags |= 0x200u;

    uint32_t fire_bit = 0;
    if ((pflags & 0x2000u) == 0 && (mptr[-G_I32(0x0049DBB4u)] & 2u) != 0) {
        fire_bit = 0x4000u;
        CALL_FLAMES_LIGHT((uint32_t)(uintptr_t)(mptr - G_I32(0x0049DBB4u)));
    }

    uint32_t *poly = (uint32_t *)G_PTR(0x00486850u);
    poly[0] = (uint32_t)tmpl[2];
    poly[1] = fire_bit | dir_bit | G_U32(0x0047917Cu) | (depth * 4u) | pflags;
    ((uint8_t *)poly)[0x0E] = G_U8(0x00491130u);
    poly[2] = (uint32_t)(uintptr_t)cell;
    ((uint8_t *)(poly + 3))[0] = (uint8_t)tmpl[0];
    ((uint8_t *)poly)[0x0D]    = (uint8_t)tmpl[1];
    poly[4] = (tmpl[5] == 0) ? 0u : ((const uint32_t *)0x00492880u)[*(const uint32_t *)G_PTR(0x0049BA30u)];
    G_SET_PTR(0x00486850u, poly + 5);

    if ((pflags & 0x2000u) != 0) cell[9 + side_idx] = (int32_t)(uintptr_t)G_PTR(0x0048F004u);
    if (record_wall != 0)        cell[5 + side_idx] = (int32_t)(uintptr_t)G_PTR(0x0048F004u);

    const uint32_t *vd = (const uint32_t *)(uintptr_t)tmpl[3];
    uint32_t *vidx_out = (uint32_t *)G_PTR(0x0048F004u);
    int32_t  *v_out    = (int32_t *)G_PTR(0x004927A8u);
    int32_t   y_base   = G_I32(0x0048F274u) - 0xC80000;
    for (int32_t row = 0; row < tmpl[1]; ++row) {
        for (int32_t col = 0; col < tmpl[0]; ++col, vd += 4) {
            uint32_t vf = vd[0];
            if ((vf & 0x100u) == 0) {
                *vidx_out++ = (uint32_t)(uintptr_t)v_out + G_U32(0x0048F134u);
                int32_t ux = (int32_t)vd[1] * 0x140;
                int32_t uy = y_base + (int32_t)vd[2] * 0x140;
                int32_t uz = (int32_t)vd[3] * 0x140;
                G_U32(0x0049BA28u) += 0x0Cu;
                G_I32(0x004927A4u) += 1;
                switch (dir) {
                case 0x10u: *v_out++ = wx - ux + 0x1400000; *v_out++ = uy; *v_out++ = wz - uz - 0x1400000; break;
                case 0x20u: *v_out++ = wx + ux;             *v_out++ = uy; *v_out++ = wz + uz;             break;
                case 0x40u: *v_out++ = wx + uz + 0x1400000; *v_out++ = uy; *v_out++ = wz - ux;             break;
                case 0x80u: *v_out++ = wx - uz;             *v_out++ = uy; *v_out++ = wz + ux - 0x1400000; break;
                }
            } else {
                uint32_t ci;
                switch (dir) {
                case 0x10u: ci = 3u - (vf & 1u); break;
                case 0x20u: ci = vf & 1u; break;
                case 0x40u: ci = (vf & 1u) * 2u + 1u; break;
                default:    ci = 2u - (vf & 1u) * 2u; break;
                }
                *vidx_out++ = (uint32_t)cell[1 + ci] + (vf & 6u) * 2u;
            }
        }
    }
    G_SET_PTR(0x0048F004u, vidx_out);
    G_SET_PTR(0x004927A8u, v_out);
}
AB_WRAP_V5(0x0042C510u, Renderer_EmitWallOrDoor, uint32_t, uint32_t, uint32_t *, uint32_t, uint32_t)

#ifdef SH_ENHANCED
/* Parallel entity-VA table matching the sorted sprite buffer at 0x0048A410 (stride 36 bytes). */
#define ENH_MAX_SORTED_SPRITES 512
static uintptr_t s_enh_sprite_ents[ENH_MAX_SORTED_SPRITES];

static uintptr_t enh_classify_moving_ent(const void *ent_p) {
    uintptr_t va = (uintptr_t)ent_p;
    if ((va >= 0x0045C190u && va < 0x0045C7A8u) || /* projectiles */
        (va >= 0x004717E0u && va < 0x00472008u) || /* genestealers / aliens */
        (va >= 0x00472008u && va < 0x00472738u)) { /* terminators */
        return va;
    }
    return 0u;
}
#endif

/* =========================================================================
 * @va 0x0042CCE0 @name Renderer_InsertSortedSprite @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_InsertSortedSprite(
    const void *ent_p, uint32_t cel_va, uint32_t aux, uint32_t z_off,
    uint32_t scale, uint32_t flags, uint32_t depth4)
{
    const uint8_t *ent = (const uint8_t *)ent_p;
    uint32_t *cam = (uint32_t *)G_PTR(0x0049CEE4u);
    int32_t ex = *(const int32_t *)(ent + 4u);
    int32_t ey = *(const int32_t *)(ent + 8u);
    int32_t dist = CALL_ABS(ex - (int32_t)cam[1]) + CALL_ABS(ey - (int32_t)cam[2]);

    uint32_t *ins = (uint32_t *)G_PTR(0x00492894u);
    int32_t cnt = G_I32(0x0049BA38u);
    for (int32_t i = 0; i < cnt; ++i, ins += 9) {
        if ((int32_t)ins[4] < dist) {
            uint32_t *dst = (uint32_t *)G_PTR(0x0049BA24u);
            for (int32_t m = cnt - i; m > 0; --m, dst -= 9) {
                memcpy(dst, dst - 9, 9u * 4u);
#ifdef SH_ENHANCED
                if (g_enh_scene.in_3d_capture) {
                    uintptr_t idx = ((uintptr_t)dst - (uintptr_t)0x0048A410u) / 36u;
                    if (idx > 0 && idx < ENH_MAX_SORTED_SPRITES) {
                        s_enh_sprite_ents[idx] = s_enh_sprite_ents[idx - 1u];
                    }
                }
#endif
            }
            break;
        }
    }
#ifdef SH_ENHANCED
    if (g_enh_scene.in_3d_capture) {
        uintptr_t idx = ((uintptr_t)ins - (uintptr_t)0x0048A410u) / 36u;
        if (idx < ENH_MAX_SORTED_SPRITES) {
            s_enh_sprite_ents[idx] = enh_classify_moving_ent(ent_p);
        }
    }
#endif
    ins[0] = (uint32_t)ex;
    ins[1] = (uint32_t)ey;
    ins[4] = (uint32_t)dist;
    ins[5] = depth4;
    ins[2] = cel_va;
    if (cel_va == 0) CALL_DEBUG_PRINTF();
    ins[3] = aux;
    ins[6] = z_off;
    ins[8] = flags;
    ins[7] = scale;
    G_I32(0x0049BA38u) = cnt + 1;
    G_SET_PTR(0x0049BA24u, (uint32_t *)G_PTR(0x0049BA24u) + 9);
}
static AbSlot *s_ab_Renderer_InsertSortedSprite;
static void __cdecl ab_Renderer_InsertSortedSprite(
    const void *ent_p, uint32_t cel_va, uint32_t aux, uint32_t z_off,
    uint32_t scale, uint32_t flags, uint32_t depth4)
{
    int full = 0;
    if (!ab_enter(s_ab_Renderer_InsertSortedSprite, &full)) {
        reimpl_Renderer_InsertSortedSprite(ent_p, cel_va, aux, z_off, scale, flags, depth4);
        return;
    }
    reimpl_Renderer_InsertSortedSprite(ent_p, cel_va, aux, z_off, scale, flags, depth4);
}

/* =========================================================================
 * @va 0x0042CDE0 @name Renderer_EmitTileContents @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_EmitTileContents(
    uint32_t gx, uint32_t gy, uint32_t *meta, uint32_t dir_idx, uint32_t depth)
{
    (void)dir_idx;
    static const uint32_t k_door_dir[4] = { 0x20u, 0x40u, 0x10u, 0x80u };
    if (depth >= 0x18u) return;

    G_U32(0x004927CCu) += 1u;
    uint32_t cx_mid = (gx & 0xFFFF8000u) | 0x8000u;
    uint32_t cy_mid = (gy & 0xFFFF8000u) | 0x8000u;
    uint32_t *tile = meta - G_I32(0x0049DBB4u);
    int32_t tx = CALL_HULK_X((uint32_t)(uintptr_t)tile);
    int32_t ty = CALL_HULK_Y((uint32_t)(uintptr_t)tile);
    int32_t tx_fp = tx << 16;
    int32_t ty_fp = ty << 16;
    uint32_t thash = CALL_TILE_HASH(ty_fp, tx_fp);

    uint32_t fire_bit = 0;
    if ((*tile & 2u) != 0) {
        CALL_FLAME_SCALE((uint32_t)(uintptr_t)tile);
        fire_bit = 0x4000u;
    }

    uint32_t fbucket = (depth >> 4) + 0x18u;
    if (fbucket > 0x19u) fbucket = 0x19u;
    uint32_t gy_hi = gy & 0xFF0000u;
    int32_t cidx = ((int32_t)gy_hi >> 16) + ((int32_t)(gx & 0xFF0000u) >> 16) + ((int32_t)gy_hi >> 12);
    uint32_t *cell = (uint32_t *)0x00486880u + cidx * 0x0D;
    if (*cell == 0xFFFFFFFFu) return;

    int32_t rx = (int32_t)((gx & 0xFF0000u) - G_U32(0x0048F278u)) * 0x140;
    int32_t rz = (int32_t)(G_U32(0x0048F27Cu) - gy_hi) * 0x140;
    int32_t y_lo = G_I32(0x0048F274u) - 0xC80000;
    int32_t y_hi = G_I32(0x0048F274u) + 0x780000;
    int32_t *v_out = (int32_t *)G_PTR(0x004927A8u);
    for (int i = 0; i < 4; ++i) {
        if ((*cell & (1u << i)) == 0) {
            cell[1 + i] = G_U32(0x0049BA28u);
            int32_t vx = ((const int32_t *)0x00479078u)[i] + rx;
            int32_t vz = rz - ((const int32_t *)0x00479088u)[i];
            v_out[0] = vx; v_out[1] = y_lo; v_out[2] = vz;
            v_out[3] = vx; v_out[4] = y_hi; v_out[5] = vz;
            v_out += 6;
            G_I32(0x004927A4u) += 2;
            G_U32(0x0049BA28u) += 0x18u;
        } else {
            G_U32(0x00492840u) += 2u;
        }
    }
    G_SET_PTR(0x004927A8u, v_out);

    *cell |= 0x3FFu;
    for (int i = 0; i < 4; ++i) {
        int32_t nc = ((const int32_t *)0x00479018u)[i] + cidx;
        if (nc >= 0 && nc < 0x121) {
            uint32_t *ncell = (uint32_t *)0x00486880u + nc * 0x0D;
            uint32_t nmask = ((const uint32_t *)0x00479038u)[i];
            if ((*ncell & nmask) != nmask) {
                uint32_t *src = cell + 1 + ((const int32_t *)0x00479048u)[i];
                uint32_t *dst = ncell + 1 + ((const int32_t *)0x00479058u)[i];
                int32_t st = ((const int32_t *)0x00479068u)[i];
                dst[0] = src[0];
                dst[st] = src[st];
                *ncell |= nmask;
            }
        }
    }

    int32_t *cnts = (int32_t *)0x0048F140u;
    int32_t bpos = cnts[fbucket];
    cnts[fbucket] = bpos + 1;
    int32_t bslot = bpos + (int32_t)fbucket * 0x46;
    ((uint32_t *)0x004849B0u)[bslot] = G_U32(0x0049BA28u) - 0x18u;
    ((uint32_t *)0x0048F290u)[bslot] = G_U32(0x00486850u);
    if (bpos + 1 > 0x45) CALL_DEBUG_PRINTF();

    uint32_t mv = *meta;
    uint32_t fflags = 0;
    if ((mv & 0x200000u) != 0)   { G_U32(0x00492898u) = 1; fflags |= 0x20000000u; }
    if ((mv & 0x1F0000u) != 0)   fflags |= 0x880000u;
    if ((mv & 0x400000u) != 0)   fflags |= 0x1000u;
    if ((mv & 0x800000u) != 0)   fflags |= 0x0800u;
    if ((mv & 0x20000000u) != 0) fflags |= 0x0200u;

    uint32_t *poly = (uint32_t *)G_PTR(0x00486850u);
    poly[0] = 0x0049D360u;
    poly[1] = fflags + 0x80000000u + depth * 4u + fire_bit;
    poly[2] = (uint32_t)(uintptr_t)cell;
    ((uint8_t *)(poly + 3))[0] = 2u;
    ((uint8_t *)poly)[0x0D]    = 2u;
    G_SET_PTR(0x00486850u, poly + 5);

    if ((mv & 0x2000000u) != 0) {
        uint32_t ang = (uint32_t)CALL_ATAN2(
            (int32_t)((G_U32(0x0048F27Cu) & 0xFFFF8000u) | 0x8000u) - (int32_t)cy_mid,
            (int32_t)cx_mid - (int32_t)((G_U32(0x0048F278u) & 0xFFFF8000u) | 0x8000u));
        uint32_t ang8 = (ang >> 16) & 0xFFu;
        for (uint32_t *dr = (uint32_t *)0x0046EF78u; dr < (uint32_t *)0x0046F53Cu && (((uint8_t *)dr)[3] & 0x80u) != 0; dr += 9) {
            if ((uint32_t *)(uintptr_t)dr[3] == tile) {
                uint32_t d0 = *dr;
                uint32_t rel = (d0 & 0xC0u) - ang8;
                uint32_t rel8 = rel & 0xFFu;
                uint32_t quad = ((rel + 0x1Fu) & 0xC0u) >> 6;
                uint32_t doff = 0;
                if (rel8 < 0x41u || rel8 > 0xBFu) {
                    if (rel8 < 0x21u || rel8 > 0xDFu) doff = 0xFFFFFFFEu;
                } else if (rel8 > 0x60u && rel8 < 0xA0u) {
                    doff = (depth > 1u) ? 2u : depth;
                }
                uint32_t d_hi = doff, d_lo = doff;
                if ((d0 & 0x820000u) != 0 && doff != 0xFFFFFFFEu && (d0 & 0x800u) == 0) {
                    if (rel8 > 0x8Fu) d_hi = 0xFFFFFFFFu;
                    if (rel8 < 0x71u) d_lo = 0xFFFFFFFFu;
                }
                uint32_t ddir = k_door_dir[(d0 & 0xC0u) >> 6];
                uint8_t dtype = (uint8_t)(d0 >> 8);
                if ((d0 & 0x800u) == 0) {
                    if ((d0 & 0x800000u) == 0) {
                        uint32_t st = d0 & 3u;
                        if (st == 0) {
                            if ((dtype & 0x0Fu) == 5u) st = 7u;
                            if ((d0 & 0x20000u) != 0)  st = 3u;
                        }
                        G_U32(0x0049279Cu) = st;
                    } else {
                        G_U32(0x0049279Cu) = ((dtype & 0x0Fu) == 5u) ? 8u : 4u;
                    }
                } else {
                    G_U32(0x0049279Cu) = ((d0 & 0x800000u) == 0) ? 5u : 6u;
                }

                if ((*(uint8_t *)(uintptr_t)(dr[3] + 2u + G_U32(0x0049DBB4u) * 4u) & 0x20u) != 0 &&
                    (*(uint8_t *)(uintptr_t)(dr[4] + 2u + G_U32(0x0049DBB4u) * 4u) & 0x20u) != 0) {
                    uint32_t uoff = doff;
                    if (quad == 0)      uoff = 0;
                    else if (quad == 2) uoff = 1;
                    reimpl_Renderer_EmitWallOrDoor(gx, gy, meta, ddir | 0x1000u, depth - uoff);
                }
                G_I32(0x0048F280u) = 0;
                G_U32(0x0047917Cu) = 0;
                reimpl_Renderer_EmitWallOrDoor(gx, gy, NULL, ddir, depth - d_lo);
                G_I32(0x0048F280u) = 1;
                G_U32(0x0047917Cu) ^= 0x40000u;
                reimpl_Renderer_EmitWallOrDoor(gx, gy, NULL, ddir, depth - d_hi);
                G_U32(0x0047917Cu) = 0;
            }
        }
    }

    int32_t s_adj = -1;
    int check_doors = 0;
    if ((mv & 0x2000000u) != 0 ||
        ((mv & 0x1000000u) != 0 && ((mv & 0xC1F0000u) != 0 || (*tile & 0x200034u) != 0 || fire_bit != 0))) {
        check_doors = 1;
    }
    if (check_doors) {
        uint32_t ang = (uint32_t)CALL_ATAN2(
            (int32_t)((G_U32(0x0048F27Cu) & 0xFFFF8000u) | 0x8000u) - (int32_t)cy_mid,
            (int32_t)cx_mid - (int32_t)((G_U32(0x0048F278u) & 0xFFFF8000u) | 0x8000u));
        uint32_t ang8 = (ang >> 16) & 0xFFu;
        for (uint32_t *dr = (uint32_t *)0x0046EF78u; dr < (uint32_t *)0x0046F53Cu && (((uint8_t *)dr)[3] & 0x80u) != 0; dr += 9) {
            if ((uint32_t *)(uintptr_t)dr[3] == tile) {
                uint32_t r = ((*dr & 0xFFFFFFC0u) - ang8) & 0xFFu;
                if (r > 0x40u && r < 0xC0u && (r < 0x61u || r > 0x9Fu)) s_adj = 1;
            }
            if ((uint32_t *)(uintptr_t)dr[4] == tile) {
                uint32_t r = (((*dr + 0x80u) & 0xFFFFFFC0u) - ang8) & 0xFFu;
                if (r > 0x40u && r < 0xC0u && (r < 0x61u || r > 0x9Fu)) s_adj = 1;
            }
        }
    }

    int32_t sdepth = (int32_t)depth + s_adj;
    G_I32(0x0049BA38u) = 0;
    G_SET_PTR(0x00492894u, G_PTR(0x0049BA24u));

    int32_t tmp_ent[3];
    if (fire_bit != 0) {
        tmp_ent[1] = tx_fp + 0x8000;
        tmp_ent[2] = ty_fp + 0x8000;
        uint32_t fidx = (G_U32(0x0047A994u) + (uint32_t)ty + (uint32_t)tx + (uint32_t)(uintptr_t)tile) & 3u;
        reimpl_Renderer_InsertSortedSprite(tmp_ent,
            ((const uint32_t *)0x0049D390u)[fidx], 0, 0, G_U32(0x0049D3A0u), 0x24000u, (uint32_t)(sdepth * 4));
    }

    uint32_t gib_cnt = (mv & 0xF0000u) >> 16;
    if (gib_cnt > 1u) {
        uint32_t gh = CALL_TILE_HASH(tx_fp, ty_fp);
        for (uint32_t k = 2u; k <= gib_cnt; ++k) {
            uint32_t gi = k + gh;
            uint32_t oi = (thash + k) & 7u;
            tmp_ent[1] = ((const int32_t *)0x0045AEB0u)[oi] + tx_fp;
            tmp_ent[2] = ((const int32_t *)0x0045AF30u)[oi] + ty_fp;
            reimpl_Renderer_InsertSortedSprite(tmp_ent,
                ((const uint32_t *)0x0049CBC0u)[gi], 0, 0, ((const uint32_t *)0x0045AFB0u)[gi] << 16, 0, (uint32_t)(sdepth * 4));
        }
    }

    if ((mv & 0x4000000u) != 0) {
        uint32_t gh = CALL_TILE_HASH(tx_fp, ty_fp);
        tmp_ent[1] = ((const int32_t *)0x0045AEB0u)[thash & 0x0Fu] + tx_fp;
        tmp_ent[2] = ((const int32_t *)0x0045AF30u)[(-thash - 1u) & 0x0Fu] + ty_fp;
        uint32_t cel = ((const uint32_t *)0x0049CC00u)[gh];
        if (cel != 0) {
            reimpl_Renderer_InsertSortedSprite(tmp_ent,
                cel, 0, 0, ((const uint32_t *)0x0045AFF0u)[gh] << 16, 0, (uint32_t)(sdepth * 4));
        }
    }

    if ((mv & 0x100000u) != 0) {
        for (uint32_t *cp = (uint32_t *)0x0045A910u; cp < (uint32_t *)0x0045AEB0u; cp += 0x12) {
            if ((((uint8_t *)cp)[3] & 0xC0u) != 0 && (uint32_t *)(uintptr_t)cp[3] == tile) {
                reimpl_Renderer_InsertSortedSprite(cp,
                    ((const uint32_t *)0x0049CBC0u)[cp[8]], 0, cp[7],
                    ((const uint32_t *)0x0045AFB0u)[cp[8]] << 16, 0, (uint32_t)(sdepth * 4));
            }
        }
    }

    if ((*tile & 0x200000u) != 0) {
        for (uint32_t *pr = (uint32_t *)0x0045C190u; pr < (uint32_t *)0x0045C7A8u; pr += 0x0D) {
            if ((*pr & 0x80000000u) != 0 && (uint32_t *)(uintptr_t)pr[3] == tile) {
                uint32_t cel, sc;
                if ((*pr & 0x800000u) == 0) { cel = G_U32(0x0049CAD8u); sc = 0x140000u; }
                else { cel = ((const uint32_t *)0x0049CAA0u)[((uint8_t *)pr)[0x32]]; sc = 0x320000u; }
                reimpl_Renderer_InsertSortedSprite(pr, cel, 0, pr[7], sc, 0x20000u, (uint32_t)(sdepth * 4));
            }
        }
    }

    if ((*tile & 0x20u) != 0) {
        uint32_t *o = (uint32_t *)0x00472718u;
        while ((o = CALL_OBJ_NEXT((uint32_t)(uintptr_t)o, (uint32_t)(uintptr_t)tile, 0)) != NULL) {
            if ((*o & 0x800000u) == 0) {
                uint8_t ot = ((uint8_t *)o)[0x21];
                uint32_t cel;
                if (ot == 6u)      cel = G_U32(0x0049CD20u);
                else if (ot == 2u) cel = ((const uint32_t *)0x0049CCC0u)[(((*o & 0x200u) == 0) ? 9u : 8u)];
                else               cel = ((const uint32_t *)0x0049CCC0u)[(uint32_t)(uint8_t)o[8] + (uint32_t)ot * 4u];
                reimpl_Renderer_InsertSortedSprite(o, cel, 0, o[7],
                    ((const uint32_t *)0x004790D4u)[ot], 0, (uint32_t)(sdepth * 4));
                if (ot == 6u && (uint8_t)o[8] != 0) {
                    reimpl_Renderer_InsertSortedSprite(o,
                        ((const uint32_t *)0x0049CD20u)[(uint8_t)o[8]], 0, 0x3800u, 0x1000000u, 0, (uint32_t)(sdepth * 4));
                }
            } else {
                reimpl_Renderer_InsertSortedSprite(o,
                    ((const uint32_t *)0x0049CAA0u)[(uint8_t)o[8]], 0, o[7], 0x320000u, 0x20000u, (uint32_t)(sdepth * 4));
            }
        }
    }

    uint32_t *cam = (uint32_t *)G_PTR(0x0049CEE4u);
    if ((*tile & 0x10u) != 0) {
        for (uint32_t *t = (uint32_t *)0x00472008u; t < (uint32_t *)0x00472738u; t += 0x2E) {
            if (t != cam && (uint32_t *)(uintptr_t)t[3] == tile) {
                uint32_t h = CALL_HEADING((uint32_t)(uintptr_t)cam, (uint32_t)(uintptr_t)t);
                uint32_t t0 = *t;
                uint32_t oct = (((t0 - h) + 0x10u) & 0xE0u) >> 5;
                if ((t0 & 0x80800000u) == 0x80000000u) {
                    uint32_t ca_l = 0, ca_r = 0;
                    if ((t0 & 0x100000u) != 0) {
#ifdef SH_ENHANCED
                        if (g_enh_pip.in_pip_capture) {
                            uint32_t ph = G_U32(0x0047A994u) ^ (uint32_t)(uintptr_t)t;
                            if ((ph & 1u) != 0) ca_l = 10u;
                            if ((ph & 2u) != 0) ca_r = 10u;
                        } else
#endif
                        {
                            if ((CALL_RAND_FAST() & 1u) != 0) ca_l = 10u;
                            if ((CALL_RAND_FAST() & 2u) != 0) ca_r = 10u;
                        }
                    }
                    uint32_t af = ((*t & 0x10000u) == 0)
                                  ? (uint32_t)(int32_t)((const int8_t *)0x004790B0u)[oct]
                                  : (uint32_t)((uint8_t)t[0x0C] & 7u);
                    reimpl_Renderer_InsertSortedSprite(t,
                        0x00476290u + oct * 0x30u, 0x00473570u + oct * 4u, 0,
                        (t[9] + ca_l + 0xC800u) * 0x100u + t[8] + ca_r, af | 0x10000u, (uint32_t)(sdepth * 4));
                }
            }
        }
    }

    if ((mv & 0x8000000u) != 0) {
        for (uint32_t *t = (uint32_t *)0x00472008u; t < (uint32_t *)0x00472738u; t += 0x2E) {
            if (t != cam && (uint32_t *)(uintptr_t)t[3] == tile && (*t & 0x800000u) != 0) {
                uint32_t h = CALL_HEADING((uint32_t)(uintptr_t)cam, (uint32_t)(uintptr_t)t);
                uint32_t oct = (((*t - h) + 0x10u) & 0xE0u) >> 5;
                uint8_t df = (uint8_t)t[0x0C] >> 1;
                if (df < 3u) {
                    reimpl_Renderer_InsertSortedSprite(t,
                        0x00476290u + oct * 0x30u, 0x00473570u + oct * 4u, 0,
                        (t[9] + 0xC800u) * 0x100u + t[8], ((uint32_t)(df + 1u) & 7u) | 0x18000u, (uint32_t)(sdepth * 4));
                } else {
                    int32_t di = (int32_t)df - 3;
                    if (di > 3) di = 3;
                    reimpl_Renderer_InsertSortedSprite(t,
                        ((const uint32_t *)0x0049CA60u)[di], 0, 0, ((const uint32_t *)0x00479120u)[di], 0, (uint32_t)(sdepth * 4));
                }
            }
        }
    }

    if ((*tile & 4u) != 0) {
        uint32_t shield_sc = 0;
        for (uint32_t *st = (uint32_t *)0x004717E0u; st < (uint32_t *)0x00472000u; st += 0x1A) {
            uint32_t s0 = *st;
            if ((s0 & 0x80800000u) == 0 || (uint32_t *)(uintptr_t)st[3] != tile) continue;
            uint32_t sf = st[0x0B];
            if ((sf & 0x1800u) != 0) {
                uint32_t cel, sc;
                if ((s0 & 0x800000u) == 0) {
                    sc = ((sf & 0x1000u) != 0) ? 0x1180000u : 0xC80000u;
                    uint32_t oct = (((s0 - G_U32(0x0049CE00u)) + 0x10u) & 0xE0u) >> 5;
                    int32_t si = ((sf & 0x200u) == 0)
                                 ? (((const int32_t *)0x004790B8u)[oct] * 6 + (int32_t)st[0x0C])
                                 : ((int32_t)((oct + 3u) & 7u) + 0x30);
                    cel = ((sf & 0x800u) == 0) ? ((const uint32_t *)0x0049D270u)[si] : ((const uint32_t *)0x0049D130u)[si];
                } else {
                    sc = 0xAA0000u;
                    cel = ((const uint32_t *)0x0049CA80u)[(int32_t)st[9] / 2];
                }
                reimpl_Renderer_InsertSortedSprite(st, cel, 0, 0, sc, 0, (uint32_t)(sdepth * 4));
            }

            sf = st[0x0B];
            if ((sf & 0x100000u) != 0) {
                if ((*st & 0x800000u) == 0) {
                    uint32_t pfl = 0;
                    int32_t pf = (int32_t)st[9] >> 1;
                    if ((sf & 0x10000u) != 0) {
                        if (pf > 2) pf = (pf & 1) + 3;
                    } else if ((sf & 0x8000u) != 0) {
                        if (pf < 0x1E) { if (pf > 2) pf = (pf & 1) + 3; }
                        else pf -= 0x19;
                    } else {
                        uint32_t ti = (G_U32(0x0047A994u) & 0x0Eu) >> 1;
                        if ((G_U32(0x0047A994u) & 0x40u) != 0) ti += 8u;
                        if ((G_U32(0x0047A994u) & 0x30u) != 0) ti |= 7u;
                        uint32_t tv = ((const uint32_t *)0x00479138u)[ti];
                        pf = (int32_t)(tv & 3u);
                        pfl = tv & 0x400u;
                    }
                    if (pf > 6) pf = 6;
                    reimpl_Renderer_InsertSortedSprite(st,
                        ((const uint32_t *)0x0049CDE0u)[pf], 0, 0, 0x12C0000u, pfl, (uint32_t)(sdepth * 4));
                } else {
                    uint32_t pfl = 0, cel;
                    if ((int32_t)st[9] < 0x14) {
                        cel = G_U32(0x0049CDFCu);
                    } else {
                        uint32_t ti = (G_U32(0x0047A994u) & 0x0Eu) >> 1;
                        if ((G_U32(0x0047A994u) & 0x20u) != 0) ti += 8u;
                        if ((G_U32(0x0047A994u) & 0x18u) != 0) ti |= 7u;
                        uint32_t tv = ((const uint32_t *)0x00479138u)[ti];
                        pfl = tv & 0x400u;
                        cel = ((const uint32_t *)0x0049CDE0u)[tv & 3u];
                    }
                    reimpl_Renderer_InsertSortedSprite(st, cel, 0, 0, 0x12C0000u, pfl, (uint32_t)(sdepth * 4));
                    if ((int32_t)st[9] >= 1 && (int32_t)st[9] <= 6) {
                        reimpl_Renderer_InsertSortedSprite(st,
                            ((const uint32_t *)0x0049CA80u)[(int32_t)st[9] / 2], 0, 0, 0xC80000u, 0, (uint32_t)(sdepth * 4));
                    }
                }
            }

            sf = st[0x0B];
            if ((sf & 0x80000u) != 0) {
                uint32_t s9 = st[9];
                if ((*st & 0x800000u) == 0) {
                    int32_t mf = (int32_t)s9 >> 1;
                    if ((sf & 0x48000u) != 0) mf &= 0x0F;
                    if ((sf & 0x78000u) == 0) mf = 0;
                    if (mf < 7) { if (mf > 3) mf = 3; } else mf = 4;
                    if ((sf & 0x20000u) != 0) {
                        if (mf > 3) mf = 3;
                        int32_t shl = ((sf & 0x4000000u) == 0) ? 1 : (int32_t)(((s9 & 4u) >> 2) + 3u);
                        CALL_CEL_SHADE8((uint8_t *)G_PTR(0x0049D114u), shl);
                        shield_sc = (st[0x0E] + 900u) * 0x4000u;
                        if ((int32_t)shield_sc > 0x1450000) shield_sc = 0x1450000u;
                        reimpl_Renderer_InsertSortedSprite(st, G_U32(0x0049D114u), 0, 0, shield_sc, 0, (uint32_t)(sdepth * 4));
                    }
#ifdef SH_ENHANCED
                    if (!g_enh_pip.in_pip_capture && (st[9] & 3u) == 0) st[0x0B] &= 0xFBFFFFFFu;
#else
                    if ((st[9] & 3u) == 0) st[0x0B] &= 0xFBFFFFFFu;
#endif
                    reimpl_Renderer_InsertSortedSprite(st,
                        ((const uint32_t *)0x0049D100u)[mf], 0, 0, 0xE10000u, 0, (uint32_t)(sdepth * 4));
                    if ((((uint8_t *)st)[0x2E] & 2u) != 0) {
                        reimpl_Renderer_InsertSortedSprite(st,
                            G_U32(0x0049D118u), 0, 0, shield_sc, 0, (uint32_t)(sdepth * 4));
                    }
                } else if ((int32_t)s9 < 8) {
                    reimpl_Renderer_InsertSortedSprite(st,
                        ((const uint32_t *)0x0049CA80u)[(int32_t)s9 / 2], 0, 0, 0xAA0000u, 0, (uint32_t)(sdepth * 4));
                } else {
                    reimpl_Renderer_InsertSortedSprite(st,
                        G_U32(0x0049D100u), 0, 0, 0xE10000u, 0, (uint32_t)(sdepth * 4));
                }
            }

            if ((st[0x0B] & 0x400u) != 0 &&
                (
#ifdef SH_ENHANCED
                 g_enh_pip.in_pip_capture ||
#endif
                 (uint32_t *)0x00472008u + G_I32(0x0047A98Cu) * 0x2E != (uint32_t *)(uintptr_t)st[7] || (st[0x0B] & 0x100u) == 0)) {
                uint32_t cel, aux, zoff, sc, fl;
                if ((st[0x0C] & 0x40u) == 0 && (*st & 0x800000u) == 0) {
                    uint32_t h = CALL_HEADING((uint32_t)(uintptr_t)cam, (uint32_t)(uintptr_t)st);
                    uint32_t oct = (((*st - h) + 0x10u) & 0xE0u) >> 5;
                    if ((st[0x0B] & 0x40u) == 0 || (oct != 2u && oct != 6u)) {
                        aux = 0x00473540u + oct * 4u;
                        fl  = (st[0x0C] & 7u) | 0x10000u;
                        cel = 0x00476410u + oct * 0x18u;
                    } else {
                        uint32_t idx = ((oct == 2u) ? 1u : 0u) + 10u;
                        fl  = ((G_U32(0x0047A994u) & 0x10u) >> 4) | 0x10000u;
                        aux = 0x00473540u + idx * 4u;
                        cel = 0x00476410u + idx * 0x18u;
                    }
                    sc = 0xC80000u; zoff = 0;
                } else if ((st[0x0C] & 0x40u) != 0 && (*st & 0x800000u) == 0) {
                    uint32_t odd = st[0x0C] & 1u;
                    cel = odd ? G_U32(0x004740E8u) : G_U32(0x004740D0u);
                    sc  = odd ? 0x1000000u : 0xF00000u;
                    int32_t top = (int32_t)sc / 0x140 + (int32_t)st[0x15];
                    if (top > 0x10000) aux = (uint32_t)(((top * 5 - 0x50000) * 0x40) / ((int32_t)sc >> 16));
                    else if ((int32_t)st[0x15] < 0 && top > 0) aux = (uint32_t)((top * -0x140) / ((int32_t)sc >> 16));
                    else aux = 0;
                    zoff = st[0x15]; fl = 0;
                } else {
                    zoff = st[0x15]; fl = 0; sc = 0xAA0000u; aux = 0;
                    cel = ((const uint32_t *)0x0049CA80u)[(int32_t)st[9] / 2];
                }
                reimpl_Renderer_InsertSortedSprite(st, cel, aux, zoff, sc, fl, (uint32_t)(sdepth * 4));
            }
        }
    }

    int32_t scnt = G_I32(0x0049BA38u);
    if (scnt != 0) {
        int32_t sb = cnts[sdepth];
        cnts[sdepth] = sb + 1;
        int32_t sslot = sb + sdepth * 0x46;
        ((uint32_t *)0x004849B0u)[sslot] = G_U32(0x0049BA28u);
        ((uint32_t *)0x0048F290u)[sslot] = G_U32(0x00486850u);

        int32_t *sp = (int32_t *)G_PTR(0x00492894u);
        int32_t *vo = (int32_t *)G_PTR(0x004927A8u);
        for (int32_t i = 0; i < scnt; ++i, sp += 9) {
            int32_t vx = (sp[0] - (int32_t)cam[1]) * 0x140;
            int32_t vz = ((int32_t)cam[2] - sp[1]) * 0x140;
            int32_t vy = (sp[6] == 0) ? (G_I32(0x0048F274u) - 0xC80000) : ((sp[6] * 5 - 0x32000) * 0x40 + G_I32(0x0048F274u));
            *vo++ = vx;
            *vo++ = (vy < -0xC80000 && sp[3] != 0) ? -0xC80000 : vy;
            *vo++ = vz;
            *vo++ = vx;
            int32_t vy2 = vy + (int32_t)((uint32_t)sp[7] & 0xFFFF0000u);
            if (sp[3] != 0) {
                if (vy2 < -0xC80000) vy2 = -0xC70000;
                if (vy2 >  0x780000) vy2 =  0x780000;
            }
            *vo++ = vy2;
            *vo++ = vz;
            G_U32(0x0049BA28u) += 0x18u;
            G_I32(0x004927A4u) += 2;
        }
        G_SET_PTR(0x004927A8u, vo);
        uint32_t *spoly = (uint32_t *)G_PTR(0x00486850u);
        spoly[0] = G_U32(0x00492894u);
        spoly[1] = (uint32_t)scnt | 0x40000000u;
        G_SET_PTR(0x00486850u, spoly + 5);
    }
}
AB_WRAP_V5(0x0042CDE0u, Renderer_EmitTileContents, uint32_t, uint32_t, uint32_t *, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x0042E120 @name Renderer_TransformVertices @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_TransformVertices(void) {
    uint32_t pitch = (((0x780000u - G_U32(0x004928A8u)) >> 5) & 0xFF0000u) >> 16;
    uint32_t yaw   = (G_U32(0x0049BA2Cu) & 0xFF0000u) >> 16;
    const int32_t *sin_t = (const int32_t *)0x0049C610u;
    const int32_t *cos_t = (const int32_t *)0x0049C0C0u;
    if (G_U32(0x004928A8u) == 0x780000u) {
        CALL_ROT_Y((uint32_t *)0x00497D30u, (uint32_t *)0x004928B0u, sin_t[yaw], cos_t[yaw], G_I32(0x004927A4u));
    } else {
        CALL_ROT_YX((uint32_t *)0x00497D30u, (uint32_t *)0x004928B0u,
                    sin_t[yaw], cos_t[yaw], sin_t[pitch], cos_t[pitch], G_I32(0x004927A4u));
    }
}
AB_WRAP_V0(0x0042E120u, Renderer_TransformVertices)

/* =========================================================================
 * @va 0x0042E1B0 @name Renderer_RasterizeBuckets @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_RasterizeBuckets(void *verts, void *polys, int32_t vcnt) {
    (void)verts; (void)polys;
    if (vcnt == 0) return;
    if (vcnt > 0x514) CALL_DEBUG_PRINTF();
    G_U32(0x0048F000u) = 0;
    G_I32(0x00497D20u) = (G_U32(0x00492898u) != 0) ? 1 : 0;

    uint32_t tmp_cel[21];
    int32_t qv[4];
    int32_t upper_quad[8];

    for (int32_t pass = G_I32(0x00497D20u); pass >= 0; --pass) {
        G_I32(0x00497D20u) = pass;
        for (int32_t b = 25; b >= 0; --b) {
            int32_t bcnt = ((const int32_t *)0x0048F140u)[b];
            if (bcnt == 0) continue;
            for (int32_t sub = 1; sub >= 0; --sub) {
                for (int32_t bi = bcnt - 1; bi >= 0; --bi) {
                    int32_t slot = b * 0x46 + bi;
                    int32_t *pe = (int32_t *)(uintptr_t)((const uint32_t *)0x0048F290u)[slot];
                    G_SET_PTR(0x00486850u, pe);
                    uint32_t f1 = (uint32_t)pe[1];
                    if (sub != 0) { if ((f1 & 0x402000u) == 0) continue; }
                    else          { if ((f1 & 0x402000u) != 0) continue; }

                    uint32_t is_dh = (f1 & 0x20000000u) >> 29;
                    if (pass != 0 && is_dh == 0) continue;

                    G_SET_PTR(0x0049113Cu, NULL);
                    int32_t *vptr = (int32_t *)(uintptr_t)((const uint32_t *)0x004849B0u)[slot];
                    uint32_t u14 = f1 & 0xFFC87800u;
                    G_I32(0x004965A0u) = (int32_t)((int8_t *)pe)[0x0E];
                    G_U32(0x00492794u) = f1 & 0x4000u;
                    G_U32(0x0048F138u) = f1 & 0x200u;
                    uint32_t cell_va = (uint32_t)pe[2];
                    uint32_t *ov_cel = (uint32_t *)(uintptr_t)pe[4];

                    if ((f1 & 0x40000000u) != 0 && pass == 0) {
                        uint8_t *sp = (uint8_t *)(uintptr_t)pe[0];
                        for (uint32_t sc = f1 & 0xFFu; sc != 0; --sc, vptr += 6, sp += 0x24) {
                            uint32_t sfl = *(uint32_t *)(sp + 0x20);
#ifdef SH_ENHANCED
                            if (g_enh_scene.in_3d_capture) {
                                uintptr_t sp_idx = ((uintptr_t)sp - (uintptr_t)0x0048A410u) / 36u;
                                uintptr_t sp_ent = (sp_idx < ENH_MAX_SORTED_SPRITES) ? s_enh_sprite_ents[sp_idx] : 0u;
                                enh_scene_set_active_entity(sp_ent);
                                const int32_t *vcam = (const int32_t *)((uintptr_t)vptr + 0x5480u);
                                if (vcam[2] <= 0x40000) { enh_scene_set_active_entity(0u); continue; }
                                float cx = (float)vcam[0] * (1.0f / 65536.0f);
                                float y0 = (float)vcam[1] * (1.0f / 65536.0f);
                                float y1 = (float)vcam[4] * (1.0f / 65536.0f);
                                float cz = (float)vcam[2] * (1.0f / 65536.0f);
                                if ((sfl & 0x10000u) != 0) {
                                    int32_t denom = *(int32_t *)(uintptr_t)(*(uint32_t *)(sp + 0x0C));
                                    if (denom != 0) {
                                        float proj_h = ((y1 - y0) * 256.0f / cz) * 65536.0f;
                                        G_I32(0x0049CEA0u) = (int32_t)proj_h / denom;
                                        g_enh_scene.in_sprite_parts = 1;
                                        g_enh_scene.sprite_cam_x  = cx;
                                        g_enh_scene.sprite_cam_y0 = y0;
                                        g_enh_scene.sprite_cam_y1 = y1;
                                        g_enh_scene.sprite_cam_z  = cz;
                                        g_enh_scene.sprite_scr_x  = 160.0f + (cx * 256.0f) / cz;
                                        g_enh_scene.sprite_scr_y  = 120.0f - (y0 * 256.0f) / cz;
                                        g_enh_scene.sprite_dist   = vcam[2];
                                        uint32_t winfo = *(uint32_t *)(sp + 0x1C);
                                        CALL_CONSTRUCT_OBJ((int32_t *)(uintptr_t)(*(uint32_t *)(sp + 8)), sfl,
                                            (int32_t)((winfo >> 8) & 0xFFu), (int32_t)(winfo & 0xFFu),
                                            0, 0, *(int32_t *)(sp + 0x14),
                                            (int32_t)(g_enh_scene.sprite_scr_x * 65536.0f),
                                            (int32_t)(g_enh_scene.sprite_scr_y * 65536.0f),
                                            (int32_t)((120.0f - (y1 * 256.0f) / cz) * 65536.0f),
                                            vcam[2]);
                                        g_enh_scene.in_sprite_parts = 0;
                                    }
                                } else {
                                    uint32_t *cel = (uint32_t *)(uintptr_t)(*(uint32_t *)(sp + 8));
                                    int32_t crop = *(int32_t *)(sp + 0x0C);
                                    float w_cam;
                                    if ((sfl & 0x4000u) == 0) {
                                        float cel_w = (float)cel[0x0E];
                                        float cel_h = (cel[0x11] != 0) ? (float)cel[0x11] : 1.0f;
                                        w_cam = (y1 - y0) * (cel_w / cel_h);
                                        if (crop > 0) w_cam = w_cam / (1.0f - (float)crop * (1.0f / 65536.0f));
                                        else if (crop < 0) w_cam = w_cam / (-(float)crop * (1.0f / 65536.0f));
                                    } else {
                                        w_cam = 320.0f;
                                    }
                                    if (crop != 0) {
                                        uint32_t cy, ch;
                                        if (crop < 1) { cy = 0; ch = (uint32_t)(-((int32_t)cel[0x11] * crop) >> 16); }
                                        else { cy = (uint32_t)(((int32_t)cel[0x11] * crop) >> 16); ch = cel[0x11] - cy; }
                                        G_U32(0x00479010u) = 1;
                                        CALL_SUBCEL(cel, tmp_cel, 0, (int32_t)cy, (int32_t)cel[0x0E], (int32_t)ch);
                                        cel = tmp_cel;
                                        G_U32(0x00479010u) = 0;
                                    }
                                    uint32_t saved_plut = 0;
                                    if ((sfl & 0x24000u) == 0) saved_plut = reimpl_Renderer_ApplyDistanceLight(cel, vcam[2]);
                                    float hw = w_cam * 0.5f;
                                    float pos[4][3] = {
                                        { cx - hw, y1, cz },
                                        { cx + hw, y1, cz },
                                        { cx + hw, y0, cz },
                                        { cx - hw, y0, cz }
                                    };
                                    int fx = ((sfl & 0x400u) != 0) ? 1 : 0;
                                    float u0 = fx ? 1.0f : 0.0f, u1 = fx ? 0.0f : 1.0f;
                                    float uv[4][2] = { { u0, 0.0f }, { u1, 0.0f }, { u1, 1.0f }, { u0, 1.0f } };
                                    float lboost = ((sfl & 0x24000u) != 0) ? 31.0f : 0.0f;
                                    enh_scene_push_quad_f(pos, uv, cel, ENH_QUAD_SPRITE, vcam[2], lboost);
                                    if ((*(uint8_t *)(sp + 0x22) & 2u) == 0) cel[8] = saved_plut;
                                }
                                enh_scene_set_active_entity(0u);
                                continue;
                            }
#endif
                            if ((sfl & 0x10000u) != 0) {
                                if (vptr[2] > 0x9FFFF) {
                                    G_I32(0x0049CEA0u) = (vptr[4] - vptr[1]) / *(int32_t *)(uintptr_t)(*(uint32_t *)(sp + 0x0C));
                                    uint32_t winfo = *(uint32_t *)(sp + 0x1C);
                                    CALL_CONSTRUCT_OBJ((int32_t *)(uintptr_t)(*(uint32_t *)(sp + 8)), sfl,
                                        (int32_t)((winfo >> 8) & 0xFFu), (int32_t)(winfo & 0xFFu),
                                        0, 0, *(int32_t *)(sp + 0x14),
                                        vptr[0] + 0xA00000, 0x780000 - vptr[1], 0x780000 - vptr[4], vptr[2]);
                                }
                            } else if (vptr[2] > 0x9FFFF) {
                                uint32_t *cel = (uint32_t *)(uintptr_t)(*(uint32_t *)(sp + 8));
                                int32_t w_fp;
                                if ((sfl & 0x4000u) == 0) {
                                    int32_t crop = *(int32_t *)(sp + 0x0C);
                                    w_fp = (((vptr[4] - vptr[1]) >> 8) * (int32_t)cel[0x0E]) / (int32_t)cel[0x11] << 8;
                                    if (crop > 0) w_fp = (w_fp / (0x10000 - crop)) << 16;
                                    if (crop < 0) w_fp = (w_fp / crop) * -0x10000;
                                } else {
                                    w_fp = (int32_t)(0x14000 / (vptr[2] >> 16)) << 16;
                                }
                                int32_t *qd = (int32_t *)0x00492800u;
                                if ((sfl & 0x400u) == 0) {
                                    cel[0x0D] &= 0xFFFFFFBFu;
                                    int32_t x0 = vptr[0] - (w_fp >> 1) + 0xA00000;
                                    qd[0] = x0; qd[2] = x0 + w_fp;
                                } else {
                                    cel[0x0D] |= 0x40u;
                                    int32_t x0 = vptr[0] + (w_fp >> 1) + 0xA00000;
                                    qd[0] = x0; qd[2] = x0 - w_fp;
                                }
                                qd[1] = 0x780000 - vptr[4];
                                qd[3] = qd[1];
                                qd[5] = 0x780000 - vptr[1];
                                qd[7] = qd[5];
                                qd[4] = qd[2];
                                qd[6] = qd[0];
                                if (vptr[2] >= 0xA0001) {
                                    int32_t crop = *(int32_t *)(sp + 0x0C);
                                    if (crop != 0) {
                                        uint32_t cy, ch;
                                        if (crop < 1) { cy = 0; ch = (uint32_t)(-((int32_t)cel[0x11] * crop) >> 16); }
                                        else { cy = (uint32_t)(((int32_t)cel[0x11] * crop) >> 16); ch = cel[0x11] - cy; }
                                        G_U32(0x00479010u) = 1;
                                        CALL_SUBCEL(cel, tmp_cel, 0, (int32_t)cy, (int32_t)cel[0x0E], (int32_t)ch);
                                        cel = tmp_cel;
                                        G_U32(0x00479010u) = 0;
                                    }
                                    uint32_t saved_plut = 0;
                                    if ((sfl & 0x24000u) == 0) saved_plut = reimpl_Renderer_ApplyDistanceLight(cel, vptr[2]);
                                    CALL_MAP_QUAD(cel, qd);
                                    CALL_DRAW_CEL(cel, 1, 0);
                                    if ((*(uint8_t *)(sp + 0x22) & 2u) == 0) cel[8] = saved_plut;
                                }
                            }
                        }
                        continue;
                    }

                    int32_t n_layers = ((f1 & 0x80000000u) != 0) ? 4 : 1;
                    uint32_t side_bits = f1 & 0xF000000u;
                    int32_t side_idx = 0;
                    uint32_t cap_flags = 0;
                    int32_t *row_vidx = NULL;
                    int32_t cols = (int32_t)((int8_t *)(pe + 3))[0];
                    int32_t rows = (int32_t)((int8_t *)pe)[0x0D];

                    if (side_bits != 0) {
                        if (side_bits == 0x1000000u)      side_idx = 0;
                        else if (side_bits == 0x2000000u) side_idx = 1;
                        else if (side_bits == 0x4000000u) side_idx = 2;
                        else if (side_bits == 0x8000000u) side_idx = 3;
                        else CALL_DEBUG_PRINTF();

                        if (rows > 2 && (f1 & 0x300000u) != 0) {
                            cap_flags = f1 & 0x300000u;
                            n_layers = (rows > 4) ? 7 : 4;
                        }
                        if ((f1 & 0x2000u) == 0) {
                            row_vidx = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(cell_va + 0x14u + (uint32_t)side_idx * 4u)) - cols;
                        } else {
                            row_vidx = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(cell_va + 0x24u + (uint32_t)side_idx * 4u)) - cols;
                            if ((f1 & 0x40000u) != 0 && pass == 0) row_vidx -= 4;
                        }
                    }

                    for (int32_t layer = 0; layer < n_layers; layer += 3) {
                        G_I32(0x004927C8u) = 0;
                        uint32_t cur_cap = cap_flags;
                        for (int32_t r = 0; r < rows - 1; ++r) {
                            if ((u14 & 0xF000000u) != 0) {
                                G_SET_PTR(0x0049113Cu, ov_cel);
                                if ((u14 & 0x4000u) == 0 || pass != 0) {
                                    G_SET_PTR(0x004927A0u, NULL);
                                } else {
                                    G_SET_PTR(0x004927A0u, (void *)(uintptr_t)((const uint32_t *)0x0049D390u)[(cell_va + G_U32(0x0047A994u)) & 3u]);
                                }
                                G_U32(0x0048F000u) = u14 & 0x880000u;
                                if (G_U32(0x0048F000u) != 0 && pass == 0 && layer == 0) {
                                    if ((u14 & 0x400000u) == 0) G_U32(0x0049113Cu) = *(uint32_t *)(uintptr_t)(pe[0] + 8);
                                    else G_U32(0x0049113Cu) = *(uint32_t *)(uintptr_t)(pe[0] + 0x0C + G_I32(0x004927C8u) * 4);
                                }
                            }
                            row_vidx += cols;
                            int32_t *col_vidx = row_vidx;
                            for (int32_t c = 0; c < cols - 1; ++c) {
                                if ((u14 & 0xF000000u) == 0) {
                                    int32_t loff = layer * 4;
                                    qv[0] = *(int32_t *)(uintptr_t)(cell_va + 4u)  + loff;
                                    qv[1] = *(int32_t *)(uintptr_t)(cell_va + 8u)  + loff;
                                    qv[3] = *(int32_t *)(uintptr_t)(cell_va + 12u) + loff;
                                    qv[2] = *(int32_t *)(uintptr_t)(cell_va + 16u) + loff;
                                    G_U32(0x00491138u) = 0;
                                    G_SET_PTR(0x004927A0u, ((u14 & 0x4000u) == 0)
                                        ? NULL : (void *)(uintptr_t)((const uint32_t *)0x0049CB40u)[((cell_va + G_U32(0x0047A994u)) & 3u) * 2u]);
                                    G_SET_PTR(0x0049113Cu, NULL);
                                    if (layer == 0) {
                                        pe[0] = ((u14 & 0x1000u) != 0) ? 0x0049CB74 : 0x0049CB70;
                                        if ((u14 & 0x880000u) != 0) G_SET_PTR(0x0049113Cu, G_PTR(0x0049CB38u));
                                    } else {
                                        pe[0] = ((u14 & 0x800u) != 0) ? (0x0049D360 + G_I32(0x004928ACu) * 4) : 0x0049D360;
                                    }
                                } else if (layer == 0) {
                                    qv[0] = col_vidx[0];
                                    col_vidx++;
                                    qv[1] = col_vidx[0];
                                    qv[2] = col_vidx[cols];
                                    qv[3] = col_vidx[cols - 1];
                                } else {
                                    G_I32(0x004927C8u) = 0;
                                    int32_t *base = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(cell_va + 0x14u + (uint32_t)side_idx * 4u));
                                    int32_t *p13, *p11;
                                    if (cur_cap == 0x200000u) {
                                        p13 = base + cols - 1;
                                        p11 = p13 + (rows - 1) * cols;
                                        c = 100; r = 100;
                                    } else {
                                        p13 = base;
                                        cur_cap &= 0x200000u;
                                        p11 = p13 + (rows - 1) * cols;
                                        if (cur_cap == 0) { c = 100; r = 100; }
                                    }
                                    qv[0] = p13[0];
                                    qv[1] = p13[cols];
                                    qv[3] = p11[0];
                                    qv[2] = p11[-cols];
                                    pe[0] = 0x0049CB9C;
                                    if ((u14 & 0x880000u) != 0) G_SET_PTR(0x0049113Cu, G_PTR(0x0049CBA0u));
                                    u14 &= ~0x400000u;
                                }

#ifdef SH_ENHANCED
                                if (g_enh_scene.in_3d_capture) {
                                    static int32_t s_dh_floor_cam[4][3];
                                    int32_t cam_p[4][3];
                                    int32_t z_cam_sum = 0;
                                    for (int k = 0; k < 4; ++k) {
                                        const int32_t *cp = (const int32_t *)(uintptr_t)(qv[k] + 0x5480u);
                                        cam_p[k][0] = cp[0];
                                        cam_p[k][1] = cp[1];
                                        cam_p[k][2] = cp[2];
                                        z_cam_sum += cp[2];
                                    }
                                    uint32_t is_fc_e = u14 & 0x80000000u;
                                    int skip_e = 0;
                                    if (is_fc_e != 0) {
                                        if (layer != 0 && is_dh != 0) {
                                            uint32_t tid = G_U32(0x00472920u);
                                            if (tid == 8u || tid == 0x0Eu || tid == 0x0Du) skip_e = 1;
                                            else pe[0] = 0x0049D364;
                                        }
                                        if (((uint32_t)pass & is_dh) == 0 && (pass != 0 || (is_dh != 0 && layer != 0))) {
                                            skip_e = 1;
                                        }
                                    }
                                    if (!skip_e && (cam_p[0][2] > 0 || cam_p[1][2] > 0 || cam_p[2][2] > 0 || cam_p[3][2] > 0)) {
                                        uint32_t *cel = (uint32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(pe[0] + G_I32(0x004927C8u) * 4));
                                        if (pass != 0 && (u14 & 0xA0000000u) == 0xA0000000u) {
                                            if (layer == 0) {
                                                memcpy(s_dh_floor_cam, cam_p, sizeof(s_dh_floor_cam));
                                            } else {
                                                for (int k = 0; k < 4; ++k) {
                                                    for (int m = 0; m < 3; ++m) {
                                                        cam_p[k][m] = cam_p[k][m] * 2 - s_dh_floor_cam[k][m];
                                                    }
                                                }
                                            }
                                        }
                                        int32_t dist_e = z_cam_sum >> 2;
                                        if (dist_e < 0) dist_e = 0;
                                        float lboost = (G_U32(0x00492794u) != 0) ? (float)G_I32(0x004965A0u) * 0.6f : 0.0f;

                                        int draw_base = (((pass != 0 && is_fc_e != 0) || (is_fc_e != 0 && is_dh == 0) ||
                                                          ((u14 & 0xF000000u) != 0 && pass == 0)) &&
                                                         ((u14 & 0xF000000u) == 0 || (u14 & 0x10000000u) == 0));
                                        if (draw_base && cel != NULL) {
                                            int skip_base = (G_PTR(0x0049113Cu) != NULL && (u14 & 0x10000000u) == 0);
                                            uint32_t sp = reimpl_Renderer_ApplyDistanceLight(cel, dist_e);
                                            if (!skip_base) {
                                                enh_scene_push_quad_fp(cam_p[0], cam_p[1], cam_p[2], cam_p[3],
                                                                       cel, 0, ENH_QUAD_WORLD_OPAQUE, dist_e, lboost);
                                            }
                                            cel[8] = sp;
                                        }

                                        uint32_t sb2 = u14 & 0xF000000u;
                                        int do_overlays = 1;
                                        if (sb2 != 0 && (u14 & 0x20000000u) != 0 && pass != 0) {
                                            uint32_t *hi_cel = (uint32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(pe[0] + 4 + G_I32(0x004927C8u) * 4));
                                            if (hi_cel != NULL) {
                                                int32_t hi_p[4][3];
                                                for (int m = 0; m < 3; ++m) {
                                                    hi_p[0][m] = cam_p[0][m] * 2 - cam_p[3][m];
                                                    hi_p[1][m] = cam_p[1][m] * 2 - cam_p[2][m];
                                                    hi_p[2][m] = cam_p[1][m];
                                                    hi_p[3][m] = cam_p[0][m];
                                                }
                                                if (G_U32(0x00492794u) != 0) G_U32(0x00492794u) |= 0x100u;
                                                uint32_t sp = reimpl_Renderer_ApplyDistanceLight(hi_cel, dist_e);
                                                enh_scene_push_quad_fp(hi_p[0], hi_p[1], hi_p[2], hi_p[3],
                                                                       hi_cel, 0, ENH_QUAD_WORLD_OPAQUE, dist_e, lboost * 0.5f);
                                                hi_cel[8] = sp;
                                            }
                                            if (is_fc_e == 0) do_overlays = 0;
                                        } else if (pass != 0 && is_fc_e != 0) {
                                            do_overlays = 1;
                                        } else if ((is_fc_e == 0 || is_dh != 0) && (sb2 == 0 || pass != 0)) {
                                            do_overlays = 0;
                                        }

                                        if (do_overlays) {
                                            uint32_t *ov = (uint32_t *)G_PTR(0x0049113Cu);
                                            if (ov != NULL && (u14 & 0x10000000u) == 0) {
                                                uint32_t sp = reimpl_Renderer_ApplyDistanceLight(ov, dist_e);
                                                /* Overlay replaces base if opaque (mode 0), else overlay pass */
                                                EnhQuadKind okind = ((ov[0x0D] & 0x38u) == 0u)
                                                    ? ENH_QUAD_WORLD_OPAQUE : ENH_QUAD_WORLD_OVERLAY;
                                                enh_scene_push_quad_fp(cam_p[0], cam_p[1], cam_p[2], cam_p[3],
                                                                       ov, 0, okind, dist_e, lboost);
                                                ov[8] = sp;
                                            }
                                            uint32_t *fl = (uint32_t *)G_PTR(0x004927A0u);
                                            if (fl != NULL && ((u14 & 0x10000000u) == 0 || is_fc_e != 0)) {
                                                int32_t fl_p[4][3];
                                                memcpy(fl_p, cam_p, sizeof(fl_p));
                                                if (sb2 != 0 && G_I32(0x004965A0u) != 0x0F) {
                                                    int32_t inv = 0x0F - G_I32(0x004965A0u);
                                                    G_I32(0x004965A0u) = inv;
                                                    for (int m = 0; m < 3; ++m) {
                                                        fl_p[0][m] += ((fl_p[3][m] - fl_p[0][m]) * inv) >> 4;
                                                        fl_p[1][m] += ((fl_p[2][m] - fl_p[1][m]) * inv) >> 4;
                                                    }
                                                }
                                                enh_scene_push_quad_fp(fl_p[0], fl_p[1], fl_p[2], fl_p[3],
                                                                       fl, 0, ENH_QUAD_WORLD_OVERLAY, 0, 31.0f);
                                            }
                                        }
                                    }
                                    G_I32(0x004927C8u) += 1;
                                    continue;
                                }
#endif

                                int32_t *qd = (int32_t *)0x00492800u;
                                uint8_t clip_m = 0;
                                int32_t z_sum = 0;
                                for (int k = 0; k < 4; ++k) {
                                    const int32_t *pt = (const int32_t *)(uintptr_t)qv[k];
                                    int32_t sx = pt[0] + 0xA00000;
                                    qd[k * 2] = sx;
                                    uint8_t cm = (sx < 0) ? 0x40u : ((sx < 0x1400000) ? 4u : 0x80u);
                                    int32_t sy = 0x780000 - pt[1];
                                    qd[k * 2 + 1] = sy;
                                    if (sy < 0)             cm |= 0x10u;
                                    else if (sy < 0xF00000) cm |= 8u;
                                    else                    cm |= 0x20u;
                                    z_sum += pt[2];
                                    if (pt[2] < 0xA0001) cm = 1u;
                                    if (cm == 0x0Cu)     cm = 2u;
                                    clip_m |= cm;
                                }

                                int32_t draw_unclipped = -1;
                                uint32_t is_fc = u14 & 0x80000000u;
                                if (is_fc != 0) {
                                    if (layer != 0 && is_dh != 0) {
                                        uint32_t tid = G_U32(0x00472920u);
                                        if (tid == 8u || tid == 0x0Eu || tid == 0x0Du) { draw_unclipped = 0; clip_m = 1; }
                                        else pe[0] = 0x0049D364;
                                    }
                                    if (((uint32_t)pass & is_dh) == 0 && (pass != 0 || (is_dh != 0 && layer != 0))) {
                                        draw_unclipped = 0; clip_m = 1;
                                    }
                                }

                                if ((clip_m & 2u) == 0 && (clip_m & 0x34u) != 0x34u &&
                                    (clip_m & 0xC8u) != 0xC8u && clip_m != 0xF0u && (clip_m & 0x0Cu) != 0x0Cu) {
                                    if (is_dh != 0) layer = 3;
                                    G_I32(0x004927C8u) += 1;
                                    continue;
                                }

                                if (clip_m != 2u) {
                                    if (is_fc == 0) {
                                        if ((u14 & 0xF000000u) != 0 && (clip_m & 0xC1u) != 0) {
                                            uint8_t fs = (clip_m == 0xF0u || (clip_m & 0xC9u) == 0xC8u) ? 1u : 0u;
                                            const uint32_t *ct = (const uint32_t *)(uintptr_t)(pe[0] + G_I32(0x004927C8u) * 4);
                                            draw_unclipped = (int32_t)reimpl_Renderer_ClipAndDrawQuad(
                                                (int32_t *)(uintptr_t)(qv[0] + 0x5480), (int32_t *)(uintptr_t)(qv[1] + 0x5480),
                                                (int32_t *)(uintptr_t)(qv[2] + 0x5480), (int32_t *)(uintptr_t)(qv[3] + 0x5480),
                                                0x10000, 0, (uint32_t *)(uintptr_t)ct[0], (uint32_t *)(uintptr_t)ct[1], fs, u14);
                                        }
                                    } else if ((clip_m & 0x31u) != 0) {
                                        if (((uint32_t)pass & is_dh) == 0 && (pass != 0 || is_dh != 0)) {
                                            draw_unclipped = 0;
                                        } else if (layer != 0) {
                                            uint32_t *ct0 = (uint32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)pe[0]);
                                            draw_unclipped = (int32_t)reimpl_Renderer_ClipAndDrawQuad(
                                                (int32_t *)(uintptr_t)(qv[0] + 0x5480), (int32_t *)(uintptr_t)(qv[1] + 0x5480),
                                                (int32_t *)(uintptr_t)(qv[2] + 0x5480), (int32_t *)(uintptr_t)(qv[3] + 0x5480),
                                                0, 0x20000, ct0, ct0, 0, u14);
                                        } else {
                                            G_U32(0x0048F008u) = 0;
                                            uint32_t *ct0 = (uint32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)pe[0]);
                                            draw_unclipped = (int32_t)reimpl_Renderer_ClipAndDrawQuad(
                                                (int32_t *)(uintptr_t)(qv[0] + 0x5480), (int32_t *)(uintptr_t)(qv[1] + 0x5480),
                                                (int32_t *)(uintptr_t)(qv[2] + 0x5480), (int32_t *)(uintptr_t)(qv[3] + 0x5480),
                                                0, -0x20000, ct0, ct0, 0, u14);
                                            if (G_U32(0x0048F008u) != 0 && is_dh != 0) layer = 3;
                                        }
                                    }
                                }

                                if (draw_unclipped != 0) {
                                    uint32_t *cel = (uint32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(pe[0] + G_I32(0x004927C8u) * 4));
                                    if (pass != 0 && (u14 & 0xA0000000u) == 0xA0000000u) {
                                        int32_t *saved = (int32_t *)0x00486860u;
                                        if (layer == 0) {
                                            for (int k = 0; k < 8; ++k) saved[k] = qd[k];
                                        } else {
                                            for (int k = 0; k < 8; ++k) qd[k] = qd[k] * 2 - saved[k];
                                        }
                                    }
                                    if (z_sum < 0x2800000) {
                                        (void)CALL_ABS(qd[0] - qd[2]); (void)CALL_ABS(qd[4] - qd[6]);
                                        (void)CALL_ABS(qd[1] - qd[7]); (void)CALL_ABS(qd[5] - qd[3]);
                                    }
                                    int draw_base = (((pass != 0 && is_fc != 0) || (is_fc != 0 && is_dh == 0) ||
                                                      ((u14 & 0xF000000u) != 0 && pass == 0)) &&
                                                     ((u14 & 0xF000000u) == 0 || (u14 & 0x10000000u) == 0));
                                    if (draw_base) {
                                        if ((u14 & 0x400000u) != 0) { qd[5] += 0x10000; qd[7] += 0x10000; }
                                        int skip_base = (G_PTR(0x0049113Cu) != NULL && (u14 & 0x10000000u) == 0);
                                        CALL_FAST_MAP_QUAD(cel, qd);
                                        uint32_t sp = reimpl_Renderer_ApplyDistanceLight(cel, z_sum >> 2);
                                        if (!skip_base) CALL_DRAW_CEL(cel, 3, 0);
                                        cel[8] = sp;
                                    }

                                    uint32_t sb2 = u14 & 0xF000000u;
                                    int do_overlays = 1;
                                    if (sb2 != 0 && (u14 & 0x20000000u) != 0 && pass != 0) {
                                        uint32_t *hi_cel = (uint32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(pe[0] + 4 + G_I32(0x004927C8u) * 4));
                                        upper_quad[0] = qd[0] * 2 - qd[6]; upper_quad[1] = qd[1] * 2 - qd[7];
                                        upper_quad[2] = qd[2] * 2 - qd[4]; upper_quad[3] = qd[3] * 2 - qd[5];
                                        upper_quad[4] = qd[2];             upper_quad[5] = qd[3];
                                        upper_quad[6] = qd[0];             upper_quad[7] = qd[1];
                                        if (qd[3] > 0 || qd[1] > 0) {
                                            CALL_FAST_MAP_QUAD(hi_cel, upper_quad);
                                            if (G_U32(0x00492794u) != 0) G_U32(0x00492794u) |= 0x100u;
                                            uint32_t sp = reimpl_Renderer_ApplyDistanceLight(hi_cel, z_sum >> 2);
                                            CALL_DRAW_CEL(hi_cel, 3, 0);
                                            hi_cel[8] = sp;
                                        }
                                        if (is_fc == 0) do_overlays = 0;
                                    } else if (pass != 0 && is_fc != 0) {
                                        do_overlays = 1;
                                    } else if ((is_fc == 0 || is_dh != 0) && (sb2 == 0 || pass != 0)) {
                                        do_overlays = 0;
                                    }

                                    if (do_overlays) {
                                        uint32_t *ov = (uint32_t *)G_PTR(0x0049113Cu);
                                        if (ov != NULL && (u14 & 0x10000000u) == 0) {
                                            CALL_FAST_MAP_QUAD(ov, qd);
                                            uint32_t sp = reimpl_Renderer_ApplyDistanceLight(ov, z_sum >> 2);
                                            CALL_DRAW_CEL(ov, 3, 0);
                                            ov[8] = sp;
                                        }
                                        uint32_t *fl = (uint32_t *)G_PTR(0x004927A0u);
                                        if (fl != NULL && ((u14 & 0x10000000u) == 0 || is_fc != 0)) {
                                            if (sb2 != 0 && G_I32(0x004965A0u) != 0x0F) {
                                                int32_t inv = 0x0F - G_I32(0x004965A0u);
                                                G_I32(0x004965A0u) = inv;
                                                qd[0] += ((qd[6] - qd[0]) * inv) >> 4;
                                                qd[1] += ((qd[7] - qd[1]) * inv) >> 4;
                                                qd[2] += ((qd[4] - qd[2]) * inv) >> 4;
                                                qd[3] += ((qd[5] - qd[3]) * inv) >> 4;
                                            }
                                            CALL_MAP_QUAD(fl, qd);
                                            CALL_DRAW_CEL(fl, 3, 0);
                                        }
                                    }
                                }
                                G_I32(0x004927C8u) += 1;
                            }
                        }
                    }
                }
            }
        }
    }
}
AB_WRAP_V3(0x0042E1B0u, Renderer_RasterizeBuckets, void *, void *, int32_t)

/* =========================================================================
 * @va 0x0042F1F0 @name Renderer_DrawClippedQuadCel @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_DrawClippedQuadCel(
    const uint32_t *src_cel, int32_t u_scale, int32_t v_scale, int32_t flip_x, const int32_t *quad, int32_t dist)
{
    uint32_t cel[21];
    memcpy(cel, src_cel, sizeof(cel));
    int32_t nw = ((int32_t)cel[0x0E] * u_scale) >> 16;
    int32_t dw = (int32_t)cel[0x0E] - nw;
    if (flip_x == 0) { cel[10] -= (uint32_t)dw; cel[0x0B] -= (uint32_t)dw; }
    else             { cel[9]  += (uint32_t)dw; cel[0x0C] += (uint32_t)dw; }
    if (v_scale != 0x10000) {
        int32_t dy = ((int32_t)src_cel[0x11] - (int32_t)cel[0x11]) * (int32_t)cel[0x10];
        cel[0x0C] -= (uint32_t)dy;
        cel[0x0B] -= (uint32_t)dy;
    }
    cel[0x0F] = (uint32_t)((int32_t)cel[0x0E] * u_scale - 1);
    cel[0x12] = (uint32_t)((int32_t)cel[0x11] * v_scale - 1);
    cel[0x11] = (uint32_t)(((int32_t)cel[0x11] * v_scale) >> 16);
    cel[0x0E] = (uint32_t)nw;

    if (flip_x == 0) CALL_MAP_QUAD(cel, quad);
    else             CALL_MAP_QUAD_FLIPX(cel, quad);
    reimpl_Renderer_ApplyDistanceLight(cel, dist);
    CALL_DRAW_CEL(cel, 3, 0);
}
AB_WRAP_V6(0x0042F1F0u, Renderer_DrawClippedQuadCel, const uint32_t *, int32_t, int32_t, int32_t, const int32_t *, int32_t)

/* =========================================================================
 * @va 0x0042F2C0 @name Renderer_ClipAndDrawQuad @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Renderer_ClipAndDrawQuad(
    int32_t *p0, int32_t *p1, int32_t *p2, int32_t *p3,
    int32_t clip_x, int32_t clip_y, const uint32_t *cel_lo, const uint32_t *cel_hi,
    uint8_t force_side, uint32_t pflags)
{
    int32_t u_sc = 0x10000, v_sc = 0x10000;
    uint8_t cm = 0, flip_x = 0;
    G_U32(0x0048F008u) = 0;

    if (clip_x != 0) {
        if (p0[2] < CALL_ABS(p0[0])) cm |= 1u;
        if (p1[2] < CALL_ABS(p1[0])) cm |= 2u;
        if (p2[2] < CALL_ABS(p2[0])) cm |= 4u;
        if (p3[2] < CALL_ABS(p3[0])) cm |= 8u;
        if (cm == 0x0Fu && (force_side & 1u) == 0) { G_U32(0x0048F008u) = 1; return 0; }
        if (cm == 0) return 1;
    }

    int32_t scr[8], hi_scr[8];
    if (clip_y == 0) {
        int32_t cv[4][3];
        if (clip_x != 0) {
            if (cm == 0x0Fu) {
                int32_t t0 = reimpl_Renderer_ClipEdgeXZ(p0[0], p0[2], p1[0], p1[2], clip_x, cv[1]);
                int32_t t1 = reimpl_Renderer_ClipEdgeXZ(p3[0], p3[2], p2[0], p2[2], clip_x, cv[2]);
                cm = (t1 < t0) ? 6u : 9u;
            } else {
                if ((cm & 6u) == 6u) cm = 6u;
                flip_x = 0;
                if ((cm & 9u) == 9u) {
                    cm = 6u; flip_x = 1;
                    int32_t *tp = p2; p2 = p3; p3 = tp;
                    tp = p0; p0 = p1; p1 = tp;
                }
            }
        }
        if (cm == 9u) {
            cv[1][0] = p1[0]; cv[1][1] = p1[1]; cv[1][2] = p1[2];
            cv[2][0] = p2[0]; cv[2][1] = p2[1]; cv[2][2] = p2[2];
            if (clip_x != 0) {
                if (p0[0] < 0) clip_x = -0x10000;
                if (p3[2] < p0[2]) {
                    u_sc = reimpl_Renderer_ClipEdgeXZ(p1[0], p1[2], p0[0], p0[2], clip_x, cv[0]);
                    cv[0][1] = p1[1] - ((p1[1] - p0[1]) >> 16) * u_sc;
                    cv[3][0] = p2[0] - ((p2[0] - p3[0]) >> 16) * u_sc;
                    cv[3][1] = p2[1] - ((p2[1] - p3[1]) >> 16) * u_sc;
                    cv[3][2] = p2[2] - ((p2[2] - p3[2]) >> 16) * u_sc;
                } else {
                    u_sc = reimpl_Renderer_ClipEdgeXZ(p2[0], p2[2], p3[0], p2[2], clip_x, cv[3]);
                    cv[3][1] = p2[1] - ((p2[1] - p3[1]) >> 16) * u_sc;
                    cv[0][0] = p1[0] - ((p1[0] - p0[0]) >> 16) * u_sc;
                    cv[0][1] = p1[1] - ((p1[1] - p0[1]) >> 16) * u_sc;
                    cv[0][2] = p1[2] - ((p1[2] - p0[2]) >> 16) * u_sc;
                }
            }
        }
        if (cm == 6u) {
            cv[0][0] = p0[0]; cv[0][1] = p0[1]; cv[0][2] = p0[2];
            cv[3][0] = p3[0]; cv[3][1] = p3[1]; cv[3][2] = p3[2];
            if (clip_x != 0) {
                if (p1[0] < 0) clip_x = -0x10000;
                if (p2[2] < p1[2]) {
                    u_sc = reimpl_Renderer_ClipEdgeXZ(p0[0], p0[2], p1[0], p1[2], clip_x, cv[1]);
                    cv[1][1] = p0[1] - ((p0[1] - p1[1]) >> 16) * u_sc;
                    cv[2][0] = p3[0] - ((p3[0] - p2[0]) >> 16) * u_sc;
                    cv[2][1] = p3[1] - ((p3[1] - p2[1]) >> 16) * u_sc;
                    cv[2][2] = p3[2] - ((p3[2] - p2[2]) >> 16) * u_sc;
                } else {
                    u_sc = reimpl_Renderer_ClipEdgeXZ(p3[0], p3[2], p2[0], p2[2], clip_x, cv[2]);
                    cv[2][1] = p3[1] - ((p3[1] - p2[1]) >> 16) * u_sc;
                    cv[1][0] = p0[0] - ((p0[0] - p1[0]) >> 16) * u_sc;
                    cv[1][1] = p0[1] - ((p0[1] - p1[1]) >> 16) * u_sc;
                    cv[1][2] = p0[2] - ((p0[2] - p1[2]) >> 16) * u_sc;
                }
            }
        } else if (cm == 0x0Cu) {
            if (clip_x != 0) return 0;
        } else {
            if ((cm & 10u) != 10u) return 1;
            cv[0][0] = p0[0]; cv[0][1] = p0[1]; cv[0][2] = p0[2];
            if (clip_x != 0) {
                if (p1[0] < 0) clip_x = -1;
                u_sc = reimpl_Renderer_ClipEdgeXZ(p0[0], p0[2], p1[0], p1[2], clip_x, cv[1]);
                cv[1][1] = p0[1] - ((p0[1] - p1[1]) >> 16) * u_sc;
                v_sc = reimpl_Renderer_ClipEdgeXZ(p0[0], p0[2], p3[0], p3[2], clip_x, cv[3]);
                cv[3][1] = p0[1] - ((p0[1] - p3[1]) >> 16) * v_sc;
                cv[2][0] += ((cv[3][0] - p3[0]) - p1[0]) + cv[1][0];
                cv[2][1] += ((cv[3][1] - p3[1]) - p1[1]) + cv[1][1];
                cv[2][2] += ((cv[1][2] - p3[2]) - p1[2]) + cv[3][2];
            }
        }

        int32_t z_sum = 0;
        for (int k = 0; k < 4; ++k) {
            if (cv[k][2] < 0xA0000) return 0;
            z_sum += cv[k][2];
            int32_t inv_z = CALL_DIVSF16(0x1000000, cv[k][2]);
            scr[k * 2]     = CALL_MULSF16(cv[k][0], inv_z) + 0xA00000;
            scr[k * 2 + 1] = 0x780000 - CALL_MULSF16(cv[k][1], inv_z);
        }
        int32_t dist = z_sum >> 2;
        int32_t pass = G_I32(0x00497D20u);
        if ((pflags & 0x10000000u) == 0 && pass == 0) {
            if ((pflags & 0x400000u) != 0) { scr[5] += 0x10000; scr[7] += 0x10000; }
            if (G_PTR(0x0049113Cu) == NULL) reimpl_Renderer_DrawClippedQuadCel(cel_lo, u_sc, v_sc, flip_x, scr, dist);
        }
        if (G_PTR(0x0049113Cu) != NULL && (pflags & 0x10000000u) == 0 && pass == 0) {
            reimpl_Renderer_DrawClippedQuadCel((const uint32_t *)G_PTR(0x0049113Cu), u_sc, v_sc, flip_x, scr, dist);
        }
        if (G_PTR(0x004927A0u) != NULL && (pflags & 0x10000000u) == 0 && pass == 0) {
            reimpl_Renderer_DrawClippedQuadCel((const uint32_t *)G_PTR(0x004927A0u), u_sc, v_sc, flip_x, scr, 0);
        }
        if ((pflags & 0x20000000u) != 0 && pass != 0) {
            hi_scr[0] = scr[0] * 2 - scr[6]; hi_scr[1] = scr[1] * 2 - scr[7];
            hi_scr[2] = scr[2] * 2 - scr[4]; hi_scr[3] = scr[3] * 2 - scr[5];
            hi_scr[4] = scr[2];              hi_scr[5] = scr[3];
            hi_scr[6] = scr[0];              hi_scr[7] = scr[1];
            if (scr[3] > 0 || scr[1] > 0) {
                reimpl_Renderer_DrawClippedQuadCel(cel_hi, u_sc, v_sc, flip_x, hi_scr, dist);
            }
        }
        return 0;
    }

    if (p0[2] < CALL_MULSF16(p0[1], clip_y)) cm |= 1u;
    if (p1[2] < CALL_MULSF16(p1[1], clip_y)) cm |= 2u;
    if (p2[2] < CALL_MULSF16(p2[1], clip_y)) cm |= 4u;
    if (p3[2] < CALL_MULSF16(p3[1], clip_y)) cm |= 8u;
    if (cm == 0x0Fu) { G_U32(0x0048F008u) = 1; return 0; }
    if (cm == 0) return 1;

    int32_t *pts[4] = { p0, p1, p2, p3 };
    int32_t z_sum = 0;
    for (int k = 0; k < 4; ++k) {
        int32_t z = pts[k][2];
        z_sum += z;
        int32_t ez = z;
        if (z < 0xA00000) {
            int32_t t = (z + 0x1600000) >> 16;
            ez = (t * t + 0x10000) * 0x20;
        }
        if (ez < 0xA0000) { CALL_DEBUG_PRINTF(); return 0; }
        int32_t inv_z = CALL_DIVSF16(0x1000000, ez);
        scr[k * 2]     = CALL_MULSF16(pts[k][0], inv_z) + 0xA00000;
        scr[k * 2 + 1] = 0x780000 - CALL_MULSF16(pts[k][1], inv_z);
    }

    if ((pflags & 0xA0000000u) == 0xA0000000u) {
        if (clip_y > 0) return 0;
        memcpy((void *)0x00486860u, scr, 32);
    }
    int32_t dist = z_sum >> 2;
    reimpl_Renderer_DrawClippedQuadCel(cel_lo, 0x10000, 0x10000, 0, scr, dist);
    if (G_PTR(0x0049113Cu) != NULL) reimpl_Renderer_DrawClippedQuadCel((const uint32_t *)G_PTR(0x0049113Cu), 0x10000, 0x10000, 0, scr, dist);
    if (G_PTR(0x004927A0u) != NULL) reimpl_Renderer_DrawClippedQuadCel((const uint32_t *)G_PTR(0x004927A0u), 0x10000, 0x10000, 0, scr, 0);
    return 0;
}
static AbSlot *s_ab_Renderer_ClipAndDrawQuad;
static uint32_t __cdecl ab_Renderer_ClipAndDrawQuad(
    int32_t *p0, int32_t *p1, int32_t *p2, int32_t *p3,
    int32_t clip_x, int32_t clip_y, const uint32_t *cel_lo, const uint32_t *cel_hi,
    uint8_t force_side, uint32_t pflags)
{
    int full = 0;
    if (!ab_enter(s_ab_Renderer_ClipAndDrawQuad, &full)) {
        return reimpl_Renderer_ClipAndDrawQuad(p0, p1, p2, p3, clip_x, clip_y, cel_lo, cel_hi, force_side, pflags);
    }
    return reimpl_Renderer_ClipAndDrawQuad(p0, p1, p2, p3, clip_x, clip_y, cel_lo, cel_hi, force_side, pflags);
}

/* =========================================================================
 * @va 0x004300C0 @name Renderer_ClipEdgeXZ @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Renderer_ClipEdgeXZ(int32_t x0, int32_t z0, int32_t x1, int32_t z1, int32_t slope, int32_t *out) {
    int32_t x0s = x0 >> 4, z0s = z0 >> 4;
    int32_t m = CALL_MULSF16(slope, x0s - (x1 >> 4));
    int32_t dz = (z1 >> 4) - z0s;
    int32_t xi = CALL_DIVSF16((z1 >> 12) * (x0 >> 12) - (x1 >> 12) * (z0 >> 12), (m - z0s) + (z1 >> 4));
    int32_t dx = (x1 >> 4) - x0s;
    int32_t num, den;
    if (CALL_ABS(dz) < CALL_ABS(dx)) { num = xi - x0s; den = dx; }
    else                             { num = CALL_ABS(xi) - z0s; den = dz; }
    int32_t t = CALL_DIVSF16(num, den);
    out[0] = xi << 4;
    out[2] = ((xi << 4) >> 16) * slope;
    return t;
}
AB_WRAP_R6(0x004300C0u, Renderer_ClipEdgeXZ, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t *)

/* =========================================================================
 * @va 0x00430180 @name Renderer_ClipEdgeYZ @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Renderer_ClipEdgeYZ(int32_t y0, int32_t z0, int32_t y1, int32_t z1, int32_t slope, int32_t *out) {
    int32_t y0s = y0 >> 4, z0s = z0 >> 4;
    int32_t m = CALL_MULSF16(slope, y0s - (y1 >> 4));
    int32_t dz = (z1 >> 4) - z0s;
    int32_t yi = CALL_DIVSF16((y0 >> 12) * (z1 >> 12) - (z0 >> 12) * (y1 >> 12), (m - z0s) + (z1 >> 4));
    int32_t dy = (y1 >> 4) - y0s;
    int32_t num, den;
    if (CALL_ABS(dz) < CALL_ABS(dy)) { num = yi - y0s; den = dy; }
    else                             { num = CALL_MULSF16(slope, yi) - z0s; den = dz; }
    int32_t t = CALL_DIVSF16(num, den);
    out[1] = yi << 4;
    out[2] = ((yi << 4) >> 16) * slope;
    return t;
}
AB_WRAP_R6(0x00430180u, Renderer_ClipEdgeYZ, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t *)

/* =========================================================================
 * @va 0x00430260 @name Renderer_ApplyDistanceLight @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Renderer_ApplyDistanceLight(void *cel_p, int32_t dist) {
    uint8_t *cel = (uint8_t *)cel_p;
    uint32_t old = *(uint32_t *)(cel + 0x20u);
    if (G_U32(0x0048F138u) != 0) {
        if (G_U8(0x00477CD4u) != 0) *(uint32_t *)(cel + 0x20u) = G_U32(0x0049BCA4u) + 0x1F00u;
        return old;
    }
    int32_t d = dist >> 16;
    if (d > 0x44C) d = d * 2 - 0x44C;
    if (d > 0x640) d = d * 2 - 0x640;
    d >>= 6;
    if (G_U32(0x00492794u) != 0) {
        uint32_t fl;
        if ((G_U32(0x00492794u) & 0x100u) == 0) {
            fl = CALL_RAND_FAST() & 0x0Fu;
            if ((int32_t)fl > G_I32(0x004965A0u)) fl = G_U32(0x004965A0u);
        } else {
            fl = CALL_RAND_FAST() & 7u;
            if ((int32_t)fl > G_I32(0x004965A0u) / 2) fl = G_U32(0x004965A0u);
        }
        d -= (int32_t)fl;
    }
    if (d < 0)    d = 0;
    if (d > 0x1F) d = 0x1F;
    *(uint32_t *)(cel + 0x20u) = (uint32_t)(d * 0x100) + G_U32(0x0049BCA4u);
    return old;
}
AB_WRAP_R2(0x00430260u, Renderer_ApplyDistanceLight, uint32_t, void *, int32_t)

/* =========================================================================
 * @va 0x00430330 @name Renderer_TickAnimatedTextures @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_TickAnimatedTextures(void) {
    int32_t *anim = (int32_t *)G_PTR(0x0049BA30u);
    if (G_U32(0x00472920u) == 4u) {
        G_I32(0x004928ACu) = G_I32(0x004928ACu) + 1;
        if (G_I32(0x004928ACu) > 3) G_I32(0x004928ACu) = 1;
    }
    anim[3]++;
    if (anim[3] > anim[2]) {
        anim[3] = 0;
        if (anim[4] != 0) {
            anim[0] = (int32_t)(CALL_RAND_FAST() & (uint32_t)anim[4]) + anim[5];
        } else {
            anim[0]++;
            if (anim[0] > anim[1]) anim[0] = anim[5];
        }
    }
}
AB_WRAP_V0(0x00430330u, Renderer_TickAnimatedTextures)

/* =========================================================================
 * @va 0x004303A0 @name Renderer_SliceCurvedWallCels @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Renderer_SliceCurvedWallCels(void) {
    uint32_t *ptr_tbl = (uint32_t *)0x0048A340u;
    uint8_t  *cel_mem = (uint8_t *)0x00491780u;
    for (int i = 0; i < 48; ++i, cel_mem += 0x54) ptr_tbl[i] = (uint32_t)(uintptr_t)cel_mem;

    uint32_t *out_ptrs = (uint32_t *)0x0048A340u;
    uint32_t *out_cel  = (uint32_t *)0x00491780u;
    for (const uint32_t *pp = (const uint32_t *)0x00479688u; pp < (const uint32_t *)0x004796C8u; ++pp) {
        uint8_t *t = (uint8_t *)(uintptr_t)(*pp);
        if ((t[0x12] & 0x40u) != 0) {
            const uint32_t *src_list = (const uint32_t *)(uintptr_t)(*(const uint32_t *)(t + 8));
            if (src_list[0] != 0) {
                G_U32(0x0048F000u) = 0;
                CALL_SUBCEL((void *)(uintptr_t)src_list[0], out_cel + 0x00, 0, 0x00, 0x80, 0x20); CALL_DEBUG_NOP_WALL();
                CALL_SUBCEL((void *)(uintptr_t)src_list[0], out_cel + 0x15, 0, 0x20, 0x80, 0x40); CALL_DEBUG_NOP_WALL();
                CALL_SUBCEL((void *)(uintptr_t)src_list[0], out_cel + 0x2A, 0, 0x60, 0x80, 0x20); CALL_DEBUG_NOP_WALL();
                CALL_SUBCEL((void *)(uintptr_t)src_list[2], out_cel + 0x3F, 0, 0x00, 0x80, 0x20); CALL_DEBUG_NOP_WALL();
                CALL_SUBCEL((void *)(uintptr_t)src_list[2], out_cel + 0x54, 0, 0x20, 0x80, 0x40); CALL_DEBUG_NOP_WALL();
                CALL_SUBCEL((void *)(uintptr_t)src_list[2], out_cel + 0x69, 0, 0x60, 0x80, 0x20); CALL_DEBUG_NOP_WALL();
                out_cel += 0x7E;
                *(uint32_t *)(t + 8) = (uint32_t)(uintptr_t)out_ptrs;
                out_ptrs += 6;
                if (out_cel > (uint32_t *)0x0049273Fu) { CALL_DEBUG_PRINTF(); return; }
            }
        }
    }
}
AB_WRAP_V0(0x004303A0u, Renderer_SliceCurvedWallCels)

void reimpl_register_renderer_3d(void) {
    AB_REG(0x00428900u, Draw_Main_View, 2);
    AB_REG(0x00428FB0u, Renderer_AllocLookupTables, 2);
    AB_REG(0x0042B330u, Renderer_RebuildDoubleHeightFlags, 0);
    AB_REG(0x0042B430u, Draw_Hulk, 2);
    AB_REG(0x0042B850u, Renderer_InitWallTemplates, 0);
    AB_REG(0x0042B8D0u, Renderer_InitSceneBuffers, 0);
    AB_REG(0x0042B960u, Renderer_ResetLocalVisGrid, 0);
    AB_REG(0x0042B9F0u, Renderer_CastVisibilityRays, 0);
    AB_REG(0x0042BD50u, Renderer_WalkRayTiles, 2);
    AB_REG(0x0042C510u, Renderer_EmitWallOrDoor, 2);
    AB_REG(0x0042CCE0u, Renderer_InsertSortedSprite, 2);
    AB_REG(0x0042CDE0u, Renderer_EmitTileContents, 2);
    AB_REG(0x0042E120u, Renderer_TransformVertices, 0);
    AB_REG(0x0042E1B0u, Renderer_RasterizeBuckets, 2);
    AB_REG(0x0042F1F0u, Renderer_DrawClippedQuadCel, 2);
    AB_REG(0x0042F2C0u, Renderer_ClipAndDrawQuad, 2);
    AB_REG(0x004300C0u, Renderer_ClipEdgeXZ, 0);
    AB_REG(0x00430180u, Renderer_ClipEdgeYZ, 0);
    AB_REG(0x00430260u, Renderer_ApplyDistanceLight, 2);
    AB_REG(0x00430330u, Renderer_TickAnimatedTextures, 0);
    AB_REG(0x004303A0u, Renderer_SliceCurvedWallCels, 0);
}
