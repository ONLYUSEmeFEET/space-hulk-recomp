/*
 * combat_weapons.c - Phase 2 Batch 7A: CombatWeapons subsystem (23/23 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"

#include <stdint.h>
#include <stddef.h>
#include <math.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I8(va)   (*(volatile int8_t   *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void      (__cdecl *fn_obj_dmg_tile_t)(uint32_t tile_va, uint32_t dmg_idx);
typedef void      (__cdecl *fn_flame_ignite_t)(uint32_t *tile);
typedef uint32_t  (__cdecl *fn_voice_evt_t)(void *evt, void *a2, uint32_t a3, uint32_t a4,
                                            uint32_t a5, uint32_t a6, uint32_t a7, uint32_t a8);
typedef void      (__cdecl *fn_set_hulk_t)(uint32_t ent_va);
typedef uint32_t  (__cdecl *fn_heading_t)(uint32_t src_va, uint32_t dst_va);
typedef int32_t   (__cdecl *fn_mulsf16_t)(int32_t a, int32_t b);
typedef int32_t   (__cdecl *fn_divsf16_t)(int32_t a, int32_t b);
typedef uint32_t *(__cdecl *fn_door_between_t)(uint32_t t1, uint32_t t2);
typedef uint32_t  (__cdecl *fn_burn_vis_t)(void);
typedef int32_t   (__cdecl *fn_sfx_play_t)(int32_t id, int32_t prio, int32_t x, int32_t y, int32_t vol, int32_t group_id);
typedef uint32_t  (__cdecl *fn_term_kill_t)(uint32_t *term, uint32_t killer_mask);
typedef uint32_t  (__cdecl *fn_rand_tracked_t)(int32_t tag);
typedef uint32_t  (__cdecl *fn_voice_kill_t)(uint32_t *term, uint32_t wpn);
typedef uint32_t  (__cdecl *fn_voice_down_t)(uint32_t *term);
typedef int32_t   (__cdecl *fn_atan2_t)(int32_t dx, int32_t dy);
typedef uint32_t  (__cdecl *fn_obj_dmg_t)(uint32_t *obj, uint32_t dmg);
typedef uint8_t   (__cdecl *fn_st_kill_t)(uint32_t *st, uint32_t killer_mask, int32_t cause);
typedef void      (__cdecl *fn_st_dmg_boss_t)(uint32_t *st, uint32_t dmg, uint32_t killer_mask);
typedef uint32_t  (__cdecl *fn_term_hp_t)(uint32_t *term, uint32_t dmg, uint32_t killer_mask);
typedef uint32_t  (__cdecl *fn_door_dmg_t)(uint32_t door_va, uint32_t dmg);
typedef uint32_t  (__cdecl *fn_door_destroy_t)(uint32_t *door, uint32_t killer_mask);
typedef void      (__cdecl *fn_obj_burned_t)(uint32_t killer_mask);
typedef void      (__cdecl *fn_fx_flash_t)(uint32_t tile_va);
typedef void      (__cdecl *fn_flame_add_t)(uint32_t *tile, int32_t arg2);
typedef uint32_t *(__cdecl *fn_find_on_tile_t)(uint32_t tile_va);
typedef uint32_t  (__cdecl *fn_check_los_t)(uint32_t *tile, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t mask, int32_t arg7);
typedef int32_t   (__cdecl *fn_bounded_dist_t)(int32_t x, int32_t y, uint32_t ent_va, int32_t max_dist);

#define CALL_OBJ_DMG_TILE       ((fn_obj_dmg_tile_t)SH_FN(0x00409D10u))
#define CALL_FLAME_IGNITE       ((fn_flame_ignite_t)SH_FN(0x0040C3B0u))
#define CALL_VOICE_EVT          ((fn_voice_evt_t)SH_FN(0x0041ACE0u))
#define CALL_SET_HULK           ((fn_set_hulk_t)SH_FN(0x0041C6E0u))
#define CALL_HEADING            ((fn_heading_t)SH_FN(0x00420EB0u))
#define CALL_MULSF16            ((fn_mulsf16_t)SH_FN(0x00417150u))
#define CALL_DIVSF16            ((fn_divsf16_t)SH_FN(0x00417170u))
#define CALL_DOOR_BETWEEN       ((fn_door_between_t)SH_FN(0x004337B0u))
#define CALL_BURN_VIS           ((fn_burn_vis_t)SH_FN(0x0040BF10u))
#define CALL_SFX_PLAY           ((fn_sfx_play_t)SH_FN(0x0040AA50u))
#define CALL_TERM_KILL          ((fn_term_kill_t)SH_FN(0x0041FE40u))
#define CALL_RAND_TRACKED       ((fn_rand_tracked_t)SH_FN(0x00429BD0u))
#define CALL_VOICE_KILL         ((fn_voice_kill_t)SH_FN(0x0042B000u))
#define CALL_VOICE_DOWN         ((fn_voice_down_t)SH_FN(0x0042B090u))
#define CALL_ATAN2              ((fn_atan2_t)SH_FN(0x00429610u))
#define CALL_OBJ_DMG            ((fn_obj_dmg_t)SH_FN(0x00409C30u))
#define CALL_ST_KILL            ((fn_st_kill_t)SH_FN(0x00410BE0u))
#define CALL_ST_DMG_BOSS        ((fn_st_dmg_boss_t)SH_FN(0x00412AE0u))
#define CALL_TERM_HP            ((fn_term_hp_t)SH_FN(0x0041FE00u))
#define CALL_DOOR_DMG           ((fn_door_dmg_t)SH_FN(0x00433610u))
#define CALL_DOOR_DESTROY       ((fn_door_destroy_t)SH_FN(0x00433830u))
#define CALL_OBJ_BURNED         ((fn_obj_burned_t)SH_FN(0x0040B600u))
#define CALL_FX_FLASH           ((fn_fx_flash_t)SH_FN(0x0040C420u))
#define CALL_FLAME_ADD          ((fn_flame_add_t)SH_FN(0x0040C440u))
#define CALL_TERM_FIND_TILE     ((fn_find_on_tile_t)SH_FN(0x0041FCD0u))
#define CALL_ST_FIND_TILE       ((fn_find_on_tile_t)SH_FN(0x00432640u))
#define CALL_CHECK_LOS          ((fn_check_los_t)SH_FN(0x0041D980u))
#define CALL_BOUNDED_DIST       ((fn_bounded_dist_t)SH_FN(0x0041E930u))

static int32_t   __cdecl reimpl_Proj_CheckEntityHits(uint32_t *proj);
static void      __cdecl reimpl_Proj_TestCylinderHit(uint32_t *proj, int32_t hdg, uint32_t hit_type, uint32_t *ent, int32_t rad, int32_t rad_sq, int32_t z_off, int32_t height);
static int32_t   __cdecl reimpl_Proj_RaycastGrid(void);
static uint32_t  __cdecl reimpl_Proj_TestDoorBlocks(uint32_t *door, uint32_t x, uint32_t y, int32_t z);
static int32_t   __cdecl reimpl_Proj_ClipZBounds(void);
static void      __cdecl reimpl_Proj_ScaleStepToDeltaZ(int32_t dz);
static int32_t   __cdecl reimpl_Proj_ScaleFixedRatio(int32_t val, int32_t den, int32_t num);
static void      __cdecl reimpl_Weapon_ComputeAimTarget(uint32_t *term);
static uint32_t  __cdecl reimpl_Weapon_Fire(uint32_t *term, int8_t hand, int8_t primary, int8_t is_ai, int8_t has_target);
static uint32_t  __cdecl reimpl_Proj_Spawn(uint32_t x, uint32_t y, uint32_t z, uint32_t hdg, uint8_t wpn, uint8_t dmg_idx, int32_t spread, int8_t fast, uint32_t owner_mask);
static uint32_t *__cdecl reimpl_Proj_AllocSlot(void);
static uint32_t  __cdecl reimpl_Combat_ResolveImpact(int32_t wpn, int32_t dmg_idx, int32_t x, int32_t y, uint32_t hit_mask, uint32_t *target, uint32_t owner_mask);
static uint8_t   __cdecl reimpl_Combat_ApplyDirectDamage(int32_t dmg_idx, uint32_t hit_mask, uint32_t *target, uint32_t owner_mask);
static void      __cdecl reimpl_Combat_ApplySplashDamage(int32_t dmg_idx, int32_t x, int32_t y, int8_t is_flame, uint32_t owner_mask);
static void      __cdecl reimpl_Combat_PropagateSplashDir(int32_t dmg_idx, uint32_t *tile, int32_t step, int32_t s1, int32_t m1, int32_t s2, int32_t m2, int8_t is_flame, uint32_t owner_mask, int8_t recurse_fwd);
static void      __cdecl reimpl_Combat_DamageTileContents(int32_t dmg_idx, uint32_t *tile, int8_t is_flame, uint32_t owner_mask);
static uint8_t   __cdecl reimpl_Combat_RollChance128(int32_t chance);
static uint32_t  __cdecl reimpl_Weapon_TryReload(uint8_t *term, int8_t hand);
static uint32_t  __cdecl reimpl_Combat_FindClosestTarget(uint32_t *term, int32_t max_dist, uint8_t type_mask, uint32_t los_mask, int8_t wide_st, int8_t wide_door, int8_t wide_obj);

static inline int32_t fsqrt_sf16(int32_t sq) {
    return (int32_t)(sqrt((double)sq * *(const double *)(uintptr_t)0x00459058u) *
                     *(const double *)(uintptr_t)0x00459060u);
}

/* =========================================================================
 * @va 0x0040C5A0 @name Proj_StepSingle @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Proj_StepSingle(uint32_t *proj) {
    G_SET_PTR(0x004A3D88u, NULL);
    G_U32(0x004A3DD8u) = proj[1];
    G_U32(0x004A3DDCu) = proj[2];
    G_U32(0x004A3DE0u) = proj[7];
    G_U32(0x004A3DB0u) = proj[8];
    G_U32(0x004A3DB4u) = proj[9];
    G_U32(0x004A3DB8u) = proj[10];
    G_U32(0x004A3DE4u) = proj[3];

    int32_t hit = reimpl_Proj_ClipZBounds();
    int32_t rhit = reimpl_Proj_RaycastGrid();
    G_U32(0x004A3D90u) = G_U32(0x004A3D90u) + G_U32(0x004A3D80u);
    G_U32(0x004A3D94u) = G_U32(0x004A3D94u) + G_U32(0x004A3D84u);
    G_U32(0x004A3DB0u) = G_U32(0x004A3D90u) - G_U32(0x004A3DD8u);
    G_U32(0x004A3DB4u) = G_U32(0x004A3D94u) - G_U32(0x004A3DDCu);
    if (rhit != 0) {
        int32_t den, num;
        if ((*proj & 0x40u) == 0) { den = (int32_t)proj[9]; num = G_I32(0x004A3DB4u); }
        else                      { den = (int32_t)proj[8]; num = G_I32(0x004A3DB0u); }
        G_I32(0x004A3DB8u) = reimpl_Proj_ScaleFixedRatio((int32_t)proj[10], den, num);
        G_I32(0x004A3D98u) = G_I32(0x004A3DB8u) + G_I32(0x004A3DE0u);
        hit = rhit;
    }

    if ((G_U32(0x004A3DF4u) & 0x34u) != 0) {
        int32_t ehit = reimpl_Proj_CheckEntityHits(proj);
        if (ehit != 0) hit = ehit;
    }

    int moved = 0;
    if (hit != 0) {
        uint32_t mask = 0;
        if (hit == 3) mask = 8u;
        if (hit == 5) mask = 4u;
        if (hit == 6) mask = 0x10u;
        if (hit == 7) mask = 0x20u;
        uint8_t wpn = (uint8_t)proj[0x0C];
        if (wpn > 7u && wpn < 10u) {
            proj[1] = G_U32(0x004A3D90u);
            proj[2] = G_U32(0x004A3D94u);
            proj[7] = G_U32(0x004A3D98u);
            CALL_SET_HULK((uint32_t)(uintptr_t)proj);
            moved = 1;
        }
        uint32_t res = reimpl_Combat_ResolveImpact(
            (int32_t)wpn, (int32_t)((uint8_t *)proj)[0x33],
            (int32_t)proj[1], (int32_t)proj[2], mask, (uint32_t *)G_PTR(0x004A3D88u), proj[0x0B]);
        if ((res & 0xFFu) == 0 || (*proj & 0x20000000u) == 0) {
            ((uint8_t *)proj)[0x31] = (uint8_t)hit;
            *proj |= 0x800000u;
            ((uint8_t *)proj)[0x32] = 6u;
            if (mask == 0) {
                if ((G_U32(0x00472928u) & 0x20u) != 0) {
                    CALL_FLAME_IGNITE((uint32_t *)(uintptr_t)proj[3]);
                    if ((G_U32(0x0045C9C4u) & 4u) == 0) {
                        CALL_VOICE_EVT((void *)0x00478F08u, (void *)2u, 0, 0, 0, 0, 0x0045C9C4u, 4u);
                    }
                }
                if ((G_U32(0x0045B428u) & 4u) != 0) {
                    G_U32(0x00472928u) |= 0x80000000u;
                }
            }
        }
    }
    if (!moved) {
        proj[1] = G_U32(0x004A3D90u);
        proj[2] = G_U32(0x004A3D94u);
        proj[7] = G_U32(0x004A3D98u);
        CALL_SET_HULK((uint32_t)(uintptr_t)proj);
    }
    if (hit == 1) {
        CALL_OBJ_DMG_TILE(proj[3], (uint32_t)((uint8_t *)proj)[0x33]);
    }
}
AB_WRAP_V1(0x0040C5A0u, Proj_StepSingle, uint32_t *)

/* =========================================================================
 * @va 0x0040C7F0 @name Proj_CheckEntityHits @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Proj_CheckEntityHits(uint32_t *proj) {
    int32_t step_lim = ((*proj & 0x20000000u) != 0) ? 0x20000 : 0x10000;
    G_I32(0x004A3DC8u) = 0x30000;
    G_I32(0x004A3DF0u) = 0;

    if ((G_U32(0x004A3DF4u) & 4u) != 0) {
        uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
        while (st < (uint32_t *)(uintptr_t)0x00472000u) {
            if ((*st & 0x80800000u) == 0x80000000u) {
                G_U32(0x004A3DA4u) = st[1];
                int32_t dx = G_I32(0x004A3DD8u) - (int32_t)st[1];
                G_I32(0x004A3DA0u) = dx;
                int32_t adx = (dx < 0) ? -dx : dx;
                G_I32(0x004A3D7Cu) = adx;
                if (adx < step_lim + 0x7000) {
                    G_U32(0x004A3DA8u) = st[2];
                    int32_t dy = G_I32(0x004A3DDCu) - (int32_t)st[2];
                    G_I32(0x004A3DCCu) = dy;
                    int32_t ady = (dy < 0) ? -dy : dy;
                    G_I32(0x004A3D9Cu) = ady;
                    if (ady < step_lim + 0x7000) {
                        uint32_t h = CALL_HEADING((uint32_t)(uintptr_t)proj, (uint32_t)(uintptr_t)st);
                        reimpl_Proj_TestCylinderHit(proj, (int32_t)(h & 0xFFu), 5u, st, 0x7000, 0x3100, (int32_t)st[0x15], 0xC000);
                    }
                }
            }
            st += 0x1A;
        }
    }

    if ((G_U32(0x004A3DF4u) & 0x10u) != 0) {
        uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
        while (t < (uint32_t *)(uintptr_t)0x00472738u) {
            if ((*t & 0x80800000u) == 0x80000000u) {
                G_U32(0x004A3DA4u) = t[1];
                int32_t dx = G_I32(0x004A3DD8u) - (int32_t)t[1];
                G_I32(0x004A3DA0u) = dx;
                int32_t adx = (dx < 0) ? -dx : dx;
                G_I32(0x004A3D7Cu) = adx;
                if (adx < step_lim + 0x6000) {
                    G_U32(0x004A3DA8u) = t[2];
                    int32_t dy = G_I32(0x004A3DDCu) - (int32_t)t[2];
                    G_I32(0x004A3DCCu) = dy;
                    int32_t ady = (dy < 0) ? -dy : dy;
                    G_I32(0x004A3D9Cu) = ady;
                    if (ady < step_lim + 0x6000) {
                        uint32_t h = CALL_HEADING((uint32_t)(uintptr_t)proj, (uint32_t)(uintptr_t)t);
                        reimpl_Proj_TestCylinderHit(proj, (int32_t)(h & 0xFFu), 6u, t, 0x6000, 0x2400, 0, 0xC000);
                    }
                }
            }
            t += 0x2E;
        }
    }

    if ((G_U32(0x004A3DF4u) & 0x20u) != 0) {
        uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
        while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
            if ((*o & 0x80800900u) == 0x80000800u) {
                uint32_t otype = ((uint8_t *)o)[0x21];
                int32_t orad = *(int32_t *)(uintptr_t)(0x0045B438u + otype * 0x1Cu);
                int32_t lim = step_lim + orad;
                G_U32(0x004A3DA4u) = o[1];
                int32_t dx = G_I32(0x004A3DD8u) - (int32_t)o[1];
                G_I32(0x004A3DA0u) = dx;
                int32_t adx = (dx < 0) ? -dx : dx;
                G_I32(0x004A3D7Cu) = adx;
                if (adx < lim) {
                    G_U32(0x004A3DA8u) = o[2];
                    int32_t dy = G_I32(0x004A3DDCu) - (int32_t)o[2];
                    G_I32(0x004A3DCCu) = dy;
                    int32_t ady = (dy < 0) ? -dy : dy;
                    G_I32(0x004A3D9Cu) = ady;
                    if (ady < lim) {
                        uint32_t h = CALL_HEADING((uint32_t)(uintptr_t)proj, (uint32_t)(uintptr_t)o);
                        reimpl_Proj_TestCylinderHit(
                            proj, (int32_t)(h & 0xFFu), 7u, o,
                            *(int32_t *)(uintptr_t)(0x0045B438u + otype * 0x1Cu),
                            *(int32_t *)(uintptr_t)(0x0045B43Cu + otype * 0x1Cu),
                            (int32_t)o[7],
                            *(int32_t *)(uintptr_t)(0x0045B444u + otype * 0x1Cu));
                    }
                }
            }
            o += 10;
        }
    }

    if (G_I32(0x004A3DF0u) != 0) {
        G_U32(0x004A3DB8u) = 0;
        G_U32(0x004A3DB4u) = 0;
        G_U32(0x004A3DB0u) = 0;
        G_U32(0x004A3D94u) = G_U32(0x004A3DDCu);
        G_U32(0x004A3D98u) = G_U32(0x004A3DE0u);
        G_U32(0x004A3D90u) = G_U32(0x004A3DD8u);
    }
    return G_I32(0x004A3DF0u);
}
AB_WRAP_R1(0x0040C7F0u, Proj_CheckEntityHits, int32_t, uint32_t *)

/* =========================================================================
 * @va 0x0040CB00 @name Proj_TestCylinderHit @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Proj_TestCylinderHit(
    uint32_t *proj, int32_t hdg, uint32_t hit_type, uint32_t *ent,
    int32_t rad, int32_t rad_sq, int32_t z_off, int32_t height)
{
    int32_t da = (int32_t)(*proj & 0xFFu) - hdg;
    if (da < 0) da = -da;
    if (da > 0x80) da = 0x100 - da;
    if (da > 0x40) return;

    int32_t sq = CALL_MULSF16(G_I32(0x004A3DCCu), G_I32(0x004A3DCCu)) +
                 CALL_MULSF16(G_I32(0x004A3DA0u), G_I32(0x004A3DA0u));
    int32_t dist = fsqrt_sf16(sq);
    int32_t max_d = ((*proj & 0x20000000u) == 0) ? (rad + 0x10000) : (rad + 0x20000);
    if (dist > max_d) return;

    const int32_t *sin_tbl = (const int32_t *)G_PTR(0x0049D5A0u);
    int32_t perp = CALL_MULSF16(dist, sin_tbl[da & 0xFF]);
    if (perp > rad) return;

    int32_t hit_d = fsqrt_sf16(sq + rad_sq);
    if (hit_d > G_I32(0x004A3DC8u)) return;

    int32_t z_hit = (CALL_MULSF16(G_I32(0x004A3DB8u), hit_d) - z_off) + G_I32(0x004A3DE0u);
    if (z_hit >= 0 && z_hit < height) {
        G_U32(0x004A3DF0u) = hit_type;
        G_SET_PTR(0x004A3D88u, ent);
        G_I32(0x004A3DC8u) = hit_d;
    }
}
static AbSlot *s_ab_Proj_TestCylinderHit;
static void __cdecl ab_Proj_TestCylinderHit(
    uint32_t *proj, int32_t hdg, uint32_t hit_type, uint32_t *ent,
    int32_t rad, int32_t rad_sq, int32_t z_off, int32_t height)
{
    int full = 0;
    if (!ab_enter(s_ab_Proj_TestCylinderHit, &full)) {
        reimpl_Proj_TestCylinderHit(proj, hdg, hit_type, ent, rad, rad_sq, z_off, height);
        return;
    }
    ab_before_orig(s_ab_Proj_TestCylinderHit, full);
    ((void (__cdecl *)(uint32_t *, int32_t, uint32_t, uint32_t *, int32_t, int32_t, int32_t, int32_t))0x0040CB00u)(
        proj, hdg, hit_type, ent, rad, rad_sq, z_off, height);
    ab_after_orig(s_ab_Proj_TestCylinderHit, full);
    reimpl_Proj_TestCylinderHit(proj, hdg, hit_type, ent, rad, rad_sq, z_off, height);
    ab_after_reimpl(s_ab_Proj_TestCylinderHit, full, 0, 0);
}

/* =========================================================================
 * @va 0x0040CC30 @name Proj_RaycastGrid @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Proj_RaycastGrid(void) {
    if (G_I32(0x004A3DB4u) == 0) G_I32(0x004A3DF8u) = 0;
    else G_I32(0x004A3DF8u) = CALL_DIVSF16(G_I32(0x004A3DB0u), G_I32(0x004A3DB4u));

    int32_t abs_slope = G_I32(0x004A3DF8u);
    if (abs_slope < 0) abs_slope = -abs_slope;
    G_I32(0x004A3DE8u) = abs_slope;

    G_U32(0x004A3D90u) = G_U32(0x004A3DD8u);
    int32_t sx = (G_I32(0x004A3DB0u) > 0)
                 ? (int32_t)(0x10000u - (G_U32(0x004A3DD8u) & 0xFFFFu))
                 : (int32_t)(-(int32_t)(G_U32(0x004A3DD8u) & 0xFFFFu) - 1);
    G_U32(0x004A3D94u) = G_U32(0x004A3DDCu);
    int32_t sy = (G_I32(0x004A3DB4u) > 0)
                 ? (int32_t)(0x10000u - (G_U32(0x004A3DDCu) & 0xFFFFu))
                 : (int32_t)(-(int32_t)(G_U32(0x004A3DDCu) & 0xFFFFu) - 1);

    uint32_t *cur_tile = (uint32_t *)G_PTR(0x004A3DE4u);
    G_U32(0x004A3DF4u) = *cur_tile;

    while (G_I32(0x004A3DB4u) != 0 || G_I32(0x004A3DB0u) != 0) {
        if (G_I32(0x004A3DB4u) < 1) { if (sy < G_I32(0x004A3DB4u)) sy = G_I32(0x004A3DB4u); }
        else                        { if (G_I32(0x004A3DB4u) < sy) sy = G_I32(0x004A3DB4u); }
        if (G_I32(0x004A3DB0u) < 1) { if (sx < G_I32(0x004A3DB0u)) sx = G_I32(0x004A3DB0u); }
        else                        { if (G_I32(0x004A3DB0u) < sx) sx = G_I32(0x004A3DB0u); }

        int32_t ratio = 0;
        if (sy != 0) {
            ratio = CALL_DIVSF16(sx, sy);
            if (ratio < 0) ratio = -ratio;
        }
        if (G_I32(0x004A3DE8u) < ratio || sx == 0) {
            G_I32(0x004A3D94u) += sy;
            G_I32(0x004A3D80u) = 0;
            G_I32(0x004A3D84u) = (sy < 0) ? 1 : -1;
            G_I32(0x004A3DB4u) -= sy;
            int32_t dx_step = (G_I32(0x004A3DB0u) == 0) ? 0 : CALL_MULSF16(sy, G_I32(0x004A3DF8u));
            G_I32(0x004A3D90u) += dx_step;
            G_I32(0x004A3DB0u) -= dx_step;
            sy = (G_I32(0x004A3DB4u) > 0) ? 0x10000 : -0x10000;
            sx = (G_I32(0x004A3DB0u) > 0)
                 ? (int32_t)(0x10000u - (G_U32(0x004A3D90u) & 0xFFFFu))
                 : (int32_t)(-(int32_t)(G_U32(0x004A3D90u) & 0xFFFFu) - 1);
            if (sx == 0) sx = 0x10000;
        } else {
            G_I32(0x004A3D90u) += sx;
            G_I32(0x004A3D84u) = 0;
            G_I32(0x004A3D80u) = (sx < 0) ? 1 : -1;
            G_I32(0x004A3DB0u) -= sx;
            int32_t dy_step = (G_I32(0x004A3DE8u) == 0 || G_I32(0x004A3DB4u) == 0)
                              ? 0 : CALL_DIVSF16(sx, G_I32(0x004A3DF8u));
            G_I32(0x004A3D94u) += dy_step;
            G_I32(0x004A3DB4u) -= dy_step;
            sx = (G_I32(0x004A3DB0u) > 0) ? 0x10000 : -0x10000;
            sy = (G_I32(0x004A3DB4u) > 0)
                 ? (int32_t)(0x10000u - (G_U32(0x004A3D94u) & 0xFFFFu))
                 : (int32_t)(-(int32_t)(G_U32(0x004A3D94u) & 0xFFFFu) - 1);
            if (sy == 0) sy = 0x10000;
        }

        uint32_t *nt = (uint32_t *)(uintptr_t)0x00460518u +
                       (G_I32(0x004A3D94u) >> 16) * G_I32(0x0046050Cu) +
                       (G_I32(0x004A3D90u) >> 16);
        if (nt != cur_tile) {
            uint32_t tv = *nt;
            if ((tv & 1u) != 0) return 4;
            uint32_t *door = CALL_DOOR_BETWEEN((uint32_t)(uintptr_t)cur_tile, (uint32_t)(uintptr_t)nt);
            if (door != NULL &&
                (reimpl_Proj_TestDoorBlocks(door, G_U32(0x004A3D90u), G_U32(0x004A3D94u), G_I32(0x004A3D98u)) & 0xFFu) != 0) {
                G_SET_PTR(0x004A3D88u, door);
                return 3;
            }
            G_U32(0x004A3DF4u) |= tv;
            cur_tile = nt;
        }
    }
    G_I32(0x004A3D84u) = 0;
    G_I32(0x004A3D80u) = 0;
    return 0;
}
AB_WRAP_R0(0x0040CC30u, Proj_RaycastGrid, int32_t)

/* =========================================================================
 * @va 0x0040CF40 @name Proj_TestDoorBlocks @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Proj_TestDoorBlocks(uint32_t *door, uint32_t x, uint32_t y, int32_t z) {
    uint32_t d = *door;
    if ((d & 0x40000u) != 0) return 0;
    const int32_t *bounds;
    if ((d & 0x3Fu) == 0) {
        if ((d & 0xF00u) != 0x800u || (d & 0x800000u) == 0) return 1;
        bounds = (const int32_t *)(uintptr_t)0x0045BBE0u;
    } else {
        bounds = (const int32_t *)(uintptr_t)0x0045BBC0u;
    }
    if (bounds[0] <= z && z <= bounds[1]) {
        uint32_t coord = ((d & 0x40u) == 0) ? x : y;
        int32_t frac = (int32_t)(coord & 0xFFFFu);
        if (bounds[2] <= frac && frac <= bounds[3]) return 0;
        return 1;
    }
    return 1;
}
AB_WRAP_R4(0x0040CF40u, Proj_TestDoorBlocks, uint32_t, uint32_t *, uint32_t, uint32_t, int32_t)

/* =========================================================================
 * @va 0x0040D0E0 @name Proj_ClipZBounds @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Proj_ClipZBounds(void) {
    int32_t nz = G_I32(0x004A3DB8u) + G_I32(0x004A3DE0u);
    G_I32(0x004A3D98u) = nz;
    if (nz > 0xFFFF) {
        reimpl_Proj_ScaleStepToDeltaZ(0xFFFF - G_I32(0x004A3DE0u));
        return 2;
    }
    if (nz < 1) {
        reimpl_Proj_ScaleStepToDeltaZ(-G_I32(0x004A3DE0u));
        return 1;
    }
    return 0;
}
AB_WRAP_R0(0x0040D0E0u, Proj_ClipZBounds, int32_t)

/* =========================================================================
 * @va 0x0040D130 @name Proj_ScaleStepToDeltaZ @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Proj_ScaleStepToDeltaZ(int32_t dz) {
    int32_t ratio = CALL_DIVSF16(dz, G_I32(0x004A3DB8u));
    G_I32(0x004A3D98u) = G_I32(0x004A3DE0u) + dz;
    G_I32(0x004A3DB8u) = dz;
    G_I32(0x004A3DB0u) = CALL_MULSF16(ratio, G_I32(0x004A3DB0u));
    G_I32(0x004A3DB4u) = CALL_MULSF16(ratio, G_I32(0x004A3DB4u));
}
AB_WRAP_V1(0x0040D130u, Proj_ScaleStepToDeltaZ, int32_t)

/* =========================================================================
 * @va 0x0040D190 @name Proj_ScaleFixedRatio @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Proj_ScaleFixedRatio(int32_t val, int32_t den, int32_t num) {
    int32_t r = CALL_DIVSF16(num, den);
    return CALL_MULSF16(r, val);
}
AB_WRAP_R3(0x0040D190u, Proj_ScaleFixedRatio, int32_t, int32_t, int32_t, int32_t)

/* =========================================================================
 * @va 0x0040D1C0 @name Weapon_ComputeAimTarget @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Weapon_ComputeAimTarget(uint32_t *term) {
    const int32_t *sin_tbl = (const int32_t *)G_PTR(0x0049D5A0u);
    uint32_t ang = *term & 0xFFu;
    G_I32(0x0049CE38u) = 0x8000;
    G_I32(0x0049CE30u) = sin_tbl[ang] * 0x10 + (int32_t)term[1];
    G_I32(0x0049CE34u) = (int32_t)term[2] + sin_tbl[(ang + 0x40u) & 0xFFu] * -0x10;
    if ((term[10] & 0x20u) != 0) {
        uint8_t pitch_idx = ((uint8_t *)term)[0x86];
        int32_t pval = ((const int32_t *)(uintptr_t)0x00492850u)[pitch_idx];
        uint32_t sidx = ((uint32_t)(0x780000 - pval) & 0xFF00000u) >> 20;
        G_I32(0x0049CE38u) = (0x400 - sin_tbl[sidx]) * 0x20;
    }
}
AB_WRAP_V1(0x0040D1C0u, Weapon_ComputeAimTarget, uint32_t *)

/* =========================================================================
 * @va 0x0040D260 @name Weapon_PlayerFire @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Weapon_PlayerFire(int8_t hand, int8_t primary) {
    uint32_t *player = (uint32_t *)G_PTR(0x0045A320u);
    uint32_t found = reimpl_Combat_FindClosestTarget(player, 0xC0000, 0x2Cu, 9u, 0, 0, 0);
    reimpl_Weapon_ComputeAimTarget(player);
    if ((found & 4u) != 0) {
        reimpl_Weapon_Fire(player, hand, primary, 0, 1);
        return;
    }
    if ((reimpl_Weapon_Fire(player, hand, primary, 0, 0) & 0xFFu) != 0) {
        uint32_t wpn = (hand == 0) ? player[9] : player[8];
        if (primary == 0) wpn = ((const uint8_t *)(uintptr_t)0x0045C7BAu)[wpn * 0x18u];
        if (found == 0) {
            if (wpn == 8u && (CALL_BURN_VIS() & 0xFFu) != 0) return;
            if (((const int8_t *)(uintptr_t)0x0045C7B6u)[wpn * 0x18u] != -1 && G_I32(0x00472D44u) > 1) {
                CALL_VOICE_EVT((void *)0x00478748u, (void *)2u, 0, 0, 0, 0, 0, 0);
            }
        }
    }
}
AB_WRAP_V2(0x0040D260u, Weapon_PlayerFire, int8_t, int8_t)

/* =========================================================================
 * @va 0x0040D350 @name Weapon_Fire @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Weapon_Fire(uint32_t *term, int8_t hand, int8_t primary, int8_t is_ai, int8_t has_target) {
    if (term[0x1C] != 0) return 0;
    uint32_t t10 = term[10];
    int32_t max_heat, jam_heat, cool_heat;
    if ((t10 & 0x20u) == 0) {
        max_heat = 0x19; jam_heat = 0x14; cool_heat = 10;
    } else {
        max_heat = G_I32(0x004A3DFCu); jam_heat = G_I32(0x004A3DACu); cool_heat = G_I32(0x004A3DECu);
    }

    uint32_t hdg_word = *term;
    uint32_t wpn, ammo, shots_fired, mags;
    if (hand == 0) {
        wpn = term[9]; ammo = term[0x0F]; shots_fired = term[0x16]; mags = term[0x1A];
    } else {
        wpn = term[8]; ammo = term[0x0E]; shots_fired = term[0x17]; mags = term[0x1B];
    }
    if (primary == 0 && ((const uint8_t *)(uintptr_t)0x0045C7BAu)[wpn * 0x18u] != 0) {
        wpn = ((const uint8_t *)(uintptr_t)0x0045C7BAu)[wpn * 0x18u];
    }

    uint32_t off = wpn * 0x18u;
    uint32_t wflags = *(const uint32_t *)(uintptr_t)(0x0045C7A8u + off);
    ((uint8_t *)term)[0x89] = *(const uint8_t *)(uintptr_t)(0x0045C7BFu + off);
    uint32_t ammo_cost = *(const uint8_t *)(uintptr_t)(0x0045C7BBu + off);
    if ((wflags & 2u) == 0) return 0;
    if (is_ai != 0 && (wflags & 4u) == 0) return 0;

    if (ammo_cost != 0 && (int32_t)ammo < 1) {
        if (is_ai == 0 && term == (uint32_t *)G_PTR(0x0047A9A4u)) {
            CALL_SFX_PLAY(0x1A, 0x6E, (int32_t)term[1], (int32_t)term[2], 0x7700, (int32_t)(uintptr_t)term);
        }
        return 0;
    }

    uint8_t heat_inc = *(const uint8_t *)(uintptr_t)(0x0045C7B9u + off);
    if (heat_inc != 0) {
        if ((t10 & 0x20000u) != 0) {
            if ((int32_t)term[0x10] < max_heat) term[0x10] += heat_inc;
            if ((int32_t)term[0x10] > cool_heat && (G_U8(0x004A2849u) & 1u) == 0) {
                if ((wflags & 0x80u) == 0) {
                    if (is_ai == 0 && term == (uint32_t *)G_PTR(0x0047A9A4u)) {
                        CALL_SFX_PLAY(0x1A, 0x6E, (int32_t)term[1], (int32_t)term[2], 0x7700, (int32_t)(uintptr_t)term);
                    }
                    return 0;
                }
                if (reimpl_Combat_RollChance128(7) != 0) {
                    reimpl_Combat_ResolveImpact(0x0B, G_U8(0x0045C8C0u), (int32_t)term[1], (int32_t)term[2], 0x10u, term, term[7]);
                    CALL_TERM_KILL(term, term[7]);
                    return 0;
                }
            } else {
                term[10] = t10 & 0xFFFDFFFFu;
            }
        }
        if ((int32_t)term[0x10] < max_heat) term[0x10] += heat_inc;
        if ((int32_t)term[0x10] > jam_heat) {
            term[10] |= 0x20000u;
            if ((wflags & 0x80u) == 0) {
                CALL_VOICE_DOWN(term);
                if ((G_U8(0x004A2849u) & 1u) == 0) return 0;
            }
        }
    }

    if ((G_U8(0x004A2848u) & 0x40u) == 0) {
        if ((int32_t)ammo < (int32_t)ammo_cost) ammo_cost = ammo;
        ammo -= ammo_cost;
    }
    if (hand == 0) term[0x0F] = ammo;
    else           term[0x0E] = ammo;
    term[0x17] = shots_fired + ammo_cost;

    if (ammo == 0 && *(const uint8_t *)(uintptr_t)(0x0045C7BBu + off) != 0 &&
        (reimpl_Weapon_TryReload((uint8_t *)term, hand) & 0xFFu) == 0) {
        if (wpn == 2u) CALL_VOICE_EVT((void *)0x00478D48u, term, (uint32_t)(uintptr_t)term, 0, 0, 0, 0, 0);
        else           CALL_VOICE_EVT((void *)0x00478528u, term, 0, 0, 0, 0, 0, 0);
        if (hand != 0) term[10] |= 0x40000000u;
    }
    if (wpn == 8u && G_U8(0x0045C87Bu) == ammo && mags == 0) {
        CALL_VOICE_EVT((void *)0x00478548u, term, (uint32_t)(uintptr_t)term, 0, 0, 0, 0, 0);
    }

    uint32_t dmg_idx = *(const uint8_t *)(uintptr_t)(0x0045C7B8u + off);
    if ((wflags & 0x10u) != 0) dmg_idx += (uint32_t)((int32_t)term[0x11] >> 3);

    if ((wflags & 0x20u) == 0) {
        reimpl_Combat_ResolveImpact((int32_t)wpn, (int32_t)dmg_idx, (int32_t)term[1], (int32_t)term[2], 0x10u, term, term[7]);
        return 0;
    }

    ((uint8_t *)(term + 0x2D))[0] = 8u;
    uint8_t z_off = *(const uint8_t *)(uintptr_t)(0x0045C7B4u + off);
    uint32_t muzzle_ang = (*(const uint8_t *)(uintptr_t)(0x0045C7B2u + off) + hdg_word) & 0xFFu;
    int32_t muzzle_r = (int32_t)((uint32_t)(*(const uint8_t *)(uintptr_t)(0x0045C7B3u + off)) << 8);
    const int32_t *sin_tbl = (const int32_t *)G_PTR(0x0049D5A0u);
    uint32_t mx = (uint32_t)CALL_MULSF16(muzzle_r, sin_tbl[muzzle_ang]) + term[1];
    uint32_t my = term[2] - (uint32_t)CALL_MULSF16(muzzle_r, sin_tbl[(muzzle_ang + 0x40u) & 0xFFu]);
    uint32_t mz = (uint32_t)z_off * 0x100u + term[0x2C];
    int8_t fast = ((wflags & 0x40u) != 0) ? 1 : 0;

    int32_t base_spread = 0;
    if ((((uint8_t *)term)[0x2B] & 8u) != 0) {
        base_spread = (int32_t)(CALL_RAND_TRACKED(0x25) & 0x3Fu) - 0x20;
        G_I32(0x0049CE38u) += (int32_t)(CALL_RAND_TRACKED(0x26) & 0x1FFFFu) - 0x10000;
    }

    if ((wflags & 8u) == 0) {
        if ((reimpl_Proj_Spawn(mx, my, mz, hdg_word & 0xFFu, (uint8_t)wpn, (uint8_t)dmg_idx,
                               base_spread, fast, term[7]) & 0xFFu) != 0) {
            int32_t prio = (term == (uint32_t *)G_PTR(0x0047A9A4u)) ? 0x82 : 0x6E;
            CALL_SFX_PLAY(*(const uint8_t *)(uintptr_t)(0x0045C7BCu + off), prio, (int32_t)mx, (int32_t)my, 0x7200, (int32_t)(uintptr_t)term);
            if (has_target != 0) CALL_VOICE_KILL(term, wpn);
            return 1;
        }
        return 0;
    }

    uint32_t tv = *(uint32_t *)(uintptr_t)term[3];
    int tight = 0;
    switch (hdg_word & 0xC0u) {
    case 0x00u: tight = ((tv & 0x09000000u) == 0x09000000u); break;
    case 0x40u: tight = ((tv & 0x0C000000u) == 0x0C000000u); break;
    case 0x80u: tight = ((tv & 0x06000000u) == 0x06000000u); break;
    case 0xC0u: tight = ((tv & 0x03000000u) == 0x03000000u); break;
    }

    uint32_t h8 = hdg_word & 0xFFu;
    reimpl_Proj_Spawn(mx, my, mz, h8, (uint8_t)wpn, (uint8_t)dmg_idx, base_spread, fast, term[7]);
    if (!tight) {
        if ((int32_t)ammo_cost > 1) {
            uint32_t r = CALL_RAND_TRACKED(0x2B);
            reimpl_Proj_Spawn(mx, my, mz, h8, (uint8_t)wpn, (uint8_t)dmg_idx, (base_spread - (int32_t)(r & 6u)) + 0x10, fast, term[7]);
        }
        if ((int32_t)ammo_cost > 2) {
            uint32_t r = CALL_RAND_TRACKED(0x2C);
            reimpl_Proj_Spawn(mx, my, mz, h8, (uint8_t)wpn, (uint8_t)dmg_idx, (int32_t)(r & 6u) + base_spread - 0x10, fast, term[7]);
        }
        if ((int32_t)ammo_cost > 3) {
            uint32_t r = CALL_RAND_TRACKED(0x2D);
            reimpl_Proj_Spawn(mx, my, mz, h8, (uint8_t)wpn, (uint8_t)dmg_idx, (base_spread - (int32_t)(r & 0x0Eu)) + 0x20, fast, term[7]);
        }
        if ((int32_t)ammo_cost > 4) {
            uint32_t r = CALL_RAND_TRACKED(0x2E);
            reimpl_Proj_Spawn(mx, my, mz, h8, (uint8_t)wpn, (uint8_t)dmg_idx, (int32_t)(r & 0x0Eu) + base_spread - 0x20, fast, term[7]);
        }
    } else {
        if ((int32_t)ammo_cost > 1) {
            uint32_t r = CALL_RAND_TRACKED(0x27);
            reimpl_Proj_Spawn(mx, my, mz, h8, (uint8_t)wpn, (uint8_t)dmg_idx, (base_spread - (int32_t)(r & 2u)) + 3, fast, term[7]);
        }
        if ((int32_t)ammo_cost > 2) {
            uint32_t r = CALL_RAND_TRACKED(0x28);
            reimpl_Proj_Spawn(mx, my, mz, h8, (uint8_t)wpn, (uint8_t)dmg_idx, (int32_t)(r & 2u) + base_spread - 3, fast, term[7]);
        }
        if ((int32_t)ammo_cost > 3) {
            uint32_t r = CALL_RAND_TRACKED(0x29);
            reimpl_Proj_Spawn(mx, my, mz, h8, (uint8_t)wpn, (uint8_t)dmg_idx, (base_spread - (int32_t)(r & 6u)) + 7, fast, term[7]);
        }
        if ((int32_t)ammo_cost > 4) {
            uint32_t r = CALL_RAND_TRACKED(0x2A);
            reimpl_Proj_Spawn(mx, my, mz, h8, (uint8_t)wpn, (uint8_t)dmg_idx, (int32_t)(r & 6u) + base_spread - 7, fast, term[7]);
        }
    }

    int32_t vol = (term == (uint32_t *)G_PTR(0x0047A9A4u)) ? 0x7700 : 0x7200;
    int32_t prio = (term == (uint32_t *)G_PTR(0x0047A9A4u)) ? 0x82 : 0x6E;
    CALL_SFX_PLAY(*(const uint8_t *)(uintptr_t)(0x0045C7BCu + off), prio, (int32_t)mx, (int32_t)my, vol, (int32_t)(uintptr_t)term);
    if (has_target != 0) CALL_VOICE_KILL(term, wpn);
    return 0;
}
AB_WRAP_R5(0x0040D350u, Weapon_Fire, uint32_t, uint32_t *, int8_t, int8_t, int8_t, int8_t)

/* =========================================================================
 * @va 0x0040DBF0 @name Weapon_HybridFire @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Weapon_HybridFire(uint32_t *st, uint32_t tgt_va, int32_t wpn) {
    if (wpn != 0x0D && wpn != 0x0E) return 0;
    G_I32(0x0049CE30u) = (int32_t)(CALL_RAND_TRACKED(0x2F) & 0x1FFFu) + *(int32_t *)(uintptr_t)(tgt_va + 4u) - 0x1000;
    G_I32(0x0049CE34u) = (int32_t)(CALL_RAND_TRACKED(0x30) & 0x1FFFu) + *(int32_t *)(uintptr_t)(tgt_va + 8u) - 0x1000;
    G_I32(0x0049CE38u) = (int32_t)(CALL_RAND_TRACKED(0x31) & 0x1FFFu) + 0x7000;

    uint32_t off = (uint32_t)wpn * 0x18u;
    uint32_t wflags = *(const uint32_t *)(uintptr_t)(0x0045C7A8u + off);
    if ((wflags & 2u) == 0) return 0;
    uint8_t dmg_idx = *(const uint8_t *)(uintptr_t)(0x0045C7B8u + off);
    if ((wflags & 0x20u) == 0) {
        reimpl_Combat_ResolveImpact(wpn, dmg_idx, (int32_t)st[1], (int32_t)st[2], 4u, st, 0x200000u);
        return 0;
    }

    uint32_t hdg = *st;
    uint32_t mang = (*(const uint8_t *)(uintptr_t)(0x0045C7B2u + off) + hdg) & 0xFFu;
    int32_t mr = (int32_t)((uint32_t)(*(const uint8_t *)(uintptr_t)(0x0045C7B3u + off)) << 8);
    const int32_t *sin_tbl = (const int32_t *)G_PTR(0x0049D5A0u);
    uint32_t mx = (uint32_t)CALL_MULSF16(mr, sin_tbl[mang]) + st[1];
    uint32_t my = st[2] - (uint32_t)CALL_MULSF16(mr, sin_tbl[(mang + 0x40u) & 0xFFu]);
    if ((reimpl_Proj_Spawn(mx, my, 0x6000u, hdg & 0xFFu, (uint8_t)wpn, dmg_idx, 0, 0, 0x200000u) & 0xFFu) != 0) {
        CALL_SFX_PLAY(*(const uint8_t *)(uintptr_t)(0x0045C7BCu + off), 0x6E, (int32_t)mx, (int32_t)my, 0x7200, (int32_t)(uintptr_t)st);
        return 1;
    }
    return 0;
}
AB_WRAP_R3(0x0040DBF0u, Weapon_HybridFire, uint32_t, uint32_t *, uint32_t, int32_t)

/* =========================================================================
 * @va 0x0040DD90 @name Proj_Spawn @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Proj_Spawn(
    uint32_t x, uint32_t y, uint32_t z, uint32_t hdg,
    uint8_t wpn, uint8_t dmg_idx, int32_t spread, int8_t fast, uint32_t owner_mask)
{
    uint32_t *p = reimpl_Proj_AllocSlot();
    if (p == NULL) return 0;

    G_U32(0x004A3DD8u) = x; p[1] = x;
    G_U32(0x004A3DDCu) = y; p[2] = y;
    CALL_SET_HULK((uint32_t)(uintptr_t)p);
    G_U32(0x004A3DE0u) = z; p[7] = z;

    int32_t dx = G_I32(0x0049CE30u) - (int32_t)x;
    int32_t dy = G_I32(0x0049CE34u) - (int32_t)y;
    int32_t dz = G_I32(0x0049CE38u) - (int32_t)z;
    G_I32(0x004A3DB0u) = dx;
    G_I32(0x004A3DB4u) = dy;
    G_I32(0x004A3DB8u) = dz;

    int32_t sq = CALL_MULSF16(dz, dz) + CALL_MULSF16(dy, dy) + CALL_MULSF16(dx, dx);
    int32_t len = fsqrt_sf16(sq);
    if (spread == 0) {
        p[8] = (uint32_t)CALL_DIVSF16(dx, len);
        p[9] = (uint32_t)CALL_DIVSF16(dy, len);
    } else {
        hdg = (hdg + (uint32_t)spread) & 0xFFu;
        int32_t a = CALL_ATAN2(dx, dy) + (spread << 16);
        const int32_t *sin_tbl = (const int32_t *)G_PTR(0x0049D5A0u);
        p[8] = (uint32_t)sin_tbl[((a >> 16) + 0x40) & 0xFF];
        p[9] = (uint32_t)sin_tbl[(a >> 16) & 0xFF];
    }
    p[10] = (uint32_t)CALL_DIVSF16(dz, len);
    if (fast != 0) {
        p[8] <<= 1;
        p[9] <<= 1;
        p[10] <<= 1;
    }
    *p = hdg | ((fast != 0) ? 0xA0000000u : 0x80000000u);
    ((uint8_t *)(p + 0x0C))[0] = wpn;
    ((uint8_t *)p)[0x33] = dmg_idx;
    int32_t sh = (int32_t)((CALL_RAND_TRACKED(0x32) & 3u) + 3u);
    p[1] += (uint32_t)((int32_t)p[8] >> sh);
    p[2] += (uint32_t)((int32_t)p[9] >> sh);
    p[7] += (uint32_t)((int32_t)p[10] >> sh);
    p[0x0B] = owner_mask;
    return 1;
}
static AbSlot *s_ab_Proj_Spawn;
static uint32_t __cdecl ab_Proj_Spawn(
    uint32_t x, uint32_t y, uint32_t z, uint32_t hdg,
    uint8_t wpn, uint8_t dmg_idx, int32_t spread, int8_t fast, uint32_t owner_mask)
{
    int full = 0;
    if (!ab_enter(s_ab_Proj_Spawn, &full)) {
        return reimpl_Proj_Spawn(x, y, z, hdg, wpn, dmg_idx, spread, fast, owner_mask);
    }
    ab_before_orig(s_ab_Proj_Spawn, full);
    uint32_t orig_r = ((uint32_t (__cdecl *)(uint32_t, uint32_t, uint32_t, uint32_t, uint8_t, uint8_t, int32_t, int8_t, uint32_t))0x0040DD90u)(
        x, y, z, hdg, wpn, dmg_idx, spread, fast, owner_mask);
    ab_after_orig(s_ab_Proj_Spawn, full);
    uint32_t reimpl_r = reimpl_Proj_Spawn(x, y, z, hdg, wpn, dmg_idx, spread, fast, owner_mask);
    ab_after_reimpl(s_ab_Proj_Spawn, full, orig_r & 0xFFu, reimpl_r & 0xFFu);
    return reimpl_r;
}

/* =========================================================================
 * @va 0x0040DF70 @name Proj_AllocSlot @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Proj_AllocSlot(void) {
    uint32_t *p = (uint32_t *)(uintptr_t)0x0045C190u;
    while (p < (uint32_t *)(uintptr_t)0x0045C7A8u) {
        if ((((uint8_t *)p)[3] & 0x80u) == 0) return p;
        p += 0x0D;
    }
    return NULL;
}
AB_WRAP_R0(0x0040DF70u, Proj_AllocSlot, uint32_t *)

/* =========================================================================
 * @va 0x0040DF90 @name Combat_ResolveImpact @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Combat_ResolveImpact(
    int32_t wpn, int32_t dmg_idx, int32_t x, int32_t y,
    uint32_t hit_mask, uint32_t *target, uint32_t owner_mask)
{
    CALL_SFX_PLAY(*(const uint8_t *)(uintptr_t)(0x0045C7BDu + (uint32_t)wpn * 0x18u), 100, x, y, 0x7FFF, 0);
    switch (wpn) {
    case 1:
    case 2:
    case 10:
        return reimpl_Combat_ApplyDirectDamage(dmg_idx, hit_mask, target, owner_mask);
    case 9:
    case 0x0F:
        reimpl_Combat_ApplySplashDamage(dmg_idx, x, y, 0, owner_mask);
        return 1;
    case 0x0B:
        if (hit_mask == 0x10u) CALL_TERM_KILL(target, owner_mask);
        reimpl_Combat_ApplySplashDamage(dmg_idx, x, y, 0, owner_mask);
        return 1;
    case 0x0D:
        if (target == (uint32_t *)G_PTR(0x0047A9A4u)) G_I32(0x0045D6D8u) = 0x0C;
        return reimpl_Combat_ApplyDirectDamage(dmg_idx, hit_mask, target, owner_mask);
    case 0x0E:
        if (target == (uint32_t *)G_PTR(0x0047A9A4u)) G_I32(0x0045D6D8u) = 0x0C;
        /* fall through */
    case 8:
    case 0x0C:
        reimpl_Combat_ApplySplashDamage(dmg_idx, x, y, 1, owner_mask);
        return 1;
    default:
        return 0;
    }
}
static AbSlot *s_ab_Combat_ResolveImpact;
static uint32_t __cdecl ab_Combat_ResolveImpact(
    int32_t wpn, int32_t dmg_idx, int32_t x, int32_t y,
    uint32_t hit_mask, uint32_t *target, uint32_t owner_mask)
{
    int full = 0;
    if (!ab_enter(s_ab_Combat_ResolveImpact, &full)) {
        return reimpl_Combat_ResolveImpact(wpn, dmg_idx, x, y, hit_mask, target, owner_mask);
    }
    ab_before_orig(s_ab_Combat_ResolveImpact, full);
    uint32_t orig_r = ((uint32_t (__cdecl *)(int32_t, int32_t, int32_t, int32_t, uint32_t, uint32_t *, uint32_t))0x0040DF90u)(
        wpn, dmg_idx, x, y, hit_mask, target, owner_mask);
    ab_after_orig(s_ab_Combat_ResolveImpact, full);
    uint32_t reimpl_r = reimpl_Combat_ResolveImpact(wpn, dmg_idx, x, y, hit_mask, target, owner_mask);
    ab_after_reimpl(s_ab_Combat_ResolveImpact, full, orig_r & 0xFFu, reimpl_r & 0xFFu);
    return reimpl_r;
}

/* =========================================================================
 * @va 0x0040E0D0 @name Combat_ApplyDirectDamage @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Combat_ApplyDirectDamage(int32_t dmg_idx, uint32_t hit_mask, uint32_t *target, uint32_t owner_mask) {
    if (hit_mask == 0 || target == NULL) return 0;
    uint32_t row = (uint32_t)dmg_idx * 7u;
    switch (hit_mask) {
    case 4u: {
        uint32_t et = target[0x0B] & 0x181C00u;
        if (et == 0x400u || et == 0x800u) {
            if (reimpl_Combat_RollChance128(*(const uint8_t *)(uintptr_t)(0x0045C928u + row)) != 0) {
                return CALL_ST_KILL(target, owner_mask, 0);
            }
        } else if (et == 0x1000u) {
            if (reimpl_Combat_RollChance128(*(const uint8_t *)(uintptr_t)(0x0045C928u + row) >> 3) != 0) {
                return CALL_ST_KILL(target, owner_mask, 0);
            }
        } else if (et == 0x80000u || et == 0x100000u) {
            CALL_ST_DMG_BOSS(target, *(const uint8_t *)(uintptr_t)(0x0045C928u + row), owner_mask);
            return 0;
        }
        return 0;
    }
    case 8u: {
        uint32_t d = *target;
        if ((d & 0x8000u) == 0 || (d & 0x3Fu) == 3u) return 0;
        uint32_t dt = d & 0xF00u;
        uint32_t dd;
        if (dt == 0x500u)                  dd = *(const uint8_t *)(uintptr_t)(0x0045C92Du + row);
        else if (dt == 0x200u)             dd = *(const uint8_t *)(uintptr_t)(0x0045C92Cu + row);
        else if (dt == 0x600u || dt == 0x700u) dd = *(const uint8_t *)(uintptr_t)(0x0045C92Bu + row);
        else                               dd = *(const uint8_t *)(uintptr_t)(0x0045C92Au + row);
        if ((CALL_DOOR_DMG((uint32_t)(uintptr_t)target, dd) & 0xFFu) != 0) {
            return (uint8_t)CALL_DOOR_DESTROY(target, owner_mask);
        }
        return 0;
    }
    case 0x10u:
        CALL_TERM_HP(target, *(const uint8_t *)(uintptr_t)(0x0045C929u + row), owner_mask);
        return 0;
    case 0x20u:
        return (uint8_t)CALL_OBJ_DMG(target, *(const uint8_t *)(uintptr_t)(0x0045C92Eu + row));
    }
    return 0;
}
AB_WRAP_R4(0x0040E0D0u, Combat_ApplyDirectDamage, uint8_t, int32_t, uint32_t, uint32_t *, uint32_t)

/* =========================================================================
 * @va 0x0040E310 @name Combat_ApplySplashDamage @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Combat_ApplySplashDamage(int32_t dmg_idx, int32_t x, int32_t y, int8_t is_flame, uint32_t owner_mask) {
    G_U8(0x004A3DC0u) = 0; G_U8(0x004A3DC1u) = 0; G_U8(0x004A3DC2u) = 0; G_U8(0x004A3DC3u) = 0;
    int32_t mw = G_I32(0x0046050Cu);
    uint32_t *tile = (uint32_t *)(uintptr_t)0x00460518u + (y >> 16) * mw + (x >> 16);
    reimpl_Combat_DamageTileContents(dmg_idx, tile, is_flame, owner_mask);
    int8_t rec = (is_flame == 0) ? 1 : 0;
    reimpl_Combat_PropagateSplashDir(dmg_idx, tile, -mw, -1, 0,  1, 1, is_flame, owner_mask, rec);
    reimpl_Combat_PropagateSplashDir(dmg_idx, tile,   1, -mw, 1, mw, 2, is_flame, owner_mask, rec);
    reimpl_Combat_PropagateSplashDir(dmg_idx, tile,  mw,  1, 2, -1, 3, is_flame, owner_mask, rec);
    reimpl_Combat_PropagateSplashDir(dmg_idx, tile,  -1, mw, 3, -mw, 0, is_flame, owner_mask, rec);
    if (is_flame != 0) CALL_OBJ_BURNED(owner_mask);
}
AB_WRAP_V5(0x0040E310u, Combat_ApplySplashDamage, int32_t, int32_t, int32_t, int8_t, uint32_t)

/* =========================================================================
 * @va 0x0040E410 @name Combat_PropagateSplashDir @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Combat_PropagateSplashDir(
    int32_t dmg_idx, uint32_t *tile, int32_t step,
    int32_t s1, int32_t m1, int32_t s2, int32_t m2,
    int8_t is_flame, uint32_t owner_mask, int8_t recurse_fwd)
{
    for (;;) {
        int blocked = 0;
        uint32_t *nt = tile + step;
        if ((*tile & *nt & 8u) != 0) {
            uint32_t *door = CALL_DOOR_BETWEEN((uint32_t)(uintptr_t)tile, (uint32_t)(uintptr_t)nt);
            if (door != NULL && (*door & 0x800000u) == 0) {
                blocked = 1;
                if (reimpl_Combat_RollChance128(*(const uint8_t *)(uintptr_t)(0x0045C92Au + (uint32_t)dmg_idx * 7u)) != 0 &&
                    (CALL_DOOR_DESTROY(door, owner_mask) & 0xFFu) != 0) {
                    blocked = 0;
                }
            }
        }
        if (blocked || (*nt & 1u) != 0) return;
        reimpl_Combat_DamageTileContents(dmg_idx, nt, is_flame, owner_mask);
        if (s1 != 0 && ((uint8_t *)(uintptr_t)0x004A3DC0u)[m1] == 0) {
            reimpl_Combat_PropagateSplashDir(dmg_idx, nt, s1, 0, 0, 0, 0, is_flame, owner_mask, 0);
            ((uint8_t *)(uintptr_t)0x004A3DC0u)[m1] = 1;
        }
        if (s2 != 0 && ((uint8_t *)(uintptr_t)0x004A3DC0u)[m2] == 0) {
            reimpl_Combat_PropagateSplashDir(dmg_idx, nt, s2, 0, 0, 0, 0, is_flame, owner_mask, 0);
            ((uint8_t *)(uintptr_t)0x004A3DC0u)[m2] = 1;
        }
        if (recurse_fwd == 0) return;
        G_U8(0x004A3DC5u) = 0;
        G_U8(0x004A3DC4u) = 0;
        recurse_fwd = 0;
        m2 = 5; m1 = 4;
        tile = nt;
    }
}
static AbSlot *s_ab_Combat_PropagateSplashDir;
static void __cdecl ab_Combat_PropagateSplashDir(
    int32_t dmg_idx, uint32_t *tile, int32_t step,
    int32_t s1, int32_t m1, int32_t s2, int32_t m2,
    int8_t is_flame, uint32_t owner_mask, int8_t recurse_fwd)
{
    int full = 0;
    if (!ab_enter(s_ab_Combat_PropagateSplashDir, &full)) {
        reimpl_Combat_PropagateSplashDir(dmg_idx, tile, step, s1, m1, s2, m2, is_flame, owner_mask, recurse_fwd);
        return;
    }
    ab_before_orig(s_ab_Combat_PropagateSplashDir, full);
    ((void (__cdecl *)(int32_t, uint32_t *, int32_t, int32_t, int32_t, int32_t, int32_t, int8_t, uint32_t, int8_t))0x0040E410u)(
        dmg_idx, tile, step, s1, m1, s2, m2, is_flame, owner_mask, recurse_fwd);
    ab_after_orig(s_ab_Combat_PropagateSplashDir, full);
    reimpl_Combat_PropagateSplashDir(dmg_idx, tile, step, s1, m1, s2, m2, is_flame, owner_mask, recurse_fwd);
    ab_after_reimpl(s_ab_Combat_PropagateSplashDir, full, 0, 0);
}

/* =========================================================================
 * @va 0x0040E560 @name Combat_DamageTileContents @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Combat_DamageTileContents(int32_t dmg_idx, uint32_t *tile, int8_t is_flame, uint32_t owner_mask) {
    if (is_flame == 0) CALL_FX_FLASH((uint32_t)(uintptr_t)tile);
    else               CALL_FLAME_ADD(tile, 0);
    uint32_t tv = *tile;
    if ((tv & 4u) != 0)     reimpl_Combat_ApplyDirectDamage(dmg_idx, 4u, CALL_ST_FIND_TILE((uint32_t)(uintptr_t)tile), owner_mask);
    if ((tv & 0x80000u) != 0) reimpl_Combat_ApplyDirectDamage(dmg_idx, 0x10u, CALL_TERM_FIND_TILE((uint32_t)(uintptr_t)tile), owner_mask);
    if ((tv & 0x20u) != 0)  CALL_OBJ_DMG_TILE((uint32_t)(uintptr_t)tile, (uint32_t)dmg_idx);
}
AB_WRAP_V4(0x0040E560u, Combat_DamageTileContents, int32_t, uint32_t *, int8_t, uint32_t)

/* =========================================================================
 * @va 0x0040E5F0 @name Combat_RollChance128 @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Combat_RollChance128(int32_t chance) {
    return ((int32_t)(CALL_RAND_TRACKED(0x33) & 0x7Fu) < chance) ? 1u : 0u;
}
AB_WRAP_R1(0x0040E5F0u, Combat_RollChance128, uint8_t, int32_t)

/* =========================================================================
 * @va 0x0040E610 @name Weapon_AIFireAtTarget @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Weapon_AIFireAtTarget(uint32_t tmask, uint32_t *tgt, uint32_t *term) {
    if (tgt == NULL) return;
    if ((tmask & 4u) != 0) {
        G_I32(0x0049CE30u) = (int32_t)(CALL_RAND_TRACKED(0x34) & 0x1FFFu) + (int32_t)tgt[1] - 0x1000;
        G_I32(0x0049CE34u) = (int32_t)(CALL_RAND_TRACKED(0x35) & 0x1FFFu) + (int32_t)tgt[2] - 0x1000;
        int32_t z = (int32_t)(CALL_RAND_TRACKED(0x36) & 0x1FFFu) + (int32_t)tgt[0x15] + 0x7000;
        if (z < 0) z = 0;
        if (z > 0x10000) z = 0x10000;
        G_I32(0x0049CE38u) = z;
        reimpl_Weapon_Fire(term, 1, 1, 1, 1);
        return;
    }
    if ((tmask & 0x20u) != 0) {
        G_I32(0x0049CE30u) = (int32_t)(CALL_RAND_TRACKED(0x37) & 0x1FFFu) + (int32_t)tgt[1] - 0x1000;
        G_I32(0x0049CE34u) = (int32_t)(CALL_RAND_TRACKED(0x38) & 0x1FFFu) + (int32_t)tgt[2] - 0x1000;
        int32_t oh = *(const int32_t *)(uintptr_t)(0x0045B444u + (uint32_t)((uint8_t *)tgt)[0x21] * 0x1Cu);
        int32_t z = oh + (int32_t)(CALL_RAND_TRACKED(0x39) & 0x1FFFu) + (int32_t)tgt[7] - 0x1000;
        if (z < 0) z = 0;
        if (z > 0x10000) z = 0x10000;
        G_I32(0x0049CE38u) = z;
        reimpl_Weapon_Fire(term, 1, 1, 1, 0);
        return;
    }
    if ((tmask & 8u) == 0) return;

    G_U32(0x0049CE30u) = tgt[1];
    G_U32(0x0049CE34u) = tgt[2];
    G_I32(0x0049CE38u) = (int32_t)(CALL_RAND_TRACKED(0x3A) & 0x3FFFu) + 0x6000;
    switch (*tgt & 0xC0u) {
    case 0x00u:
        G_U32(0x0049CE34u) &= 0xFFFF0000u;
        G_U32(0x0049CE30u) = (G_U32(0x0049CE30u) & 0xFFFF0000u) | (CALL_RAND_TRACKED(0x3B) & 0xFFFFu);
        break;
    case 0x40u:
        G_U32(0x0049CE30u) |= 0xFFFFu;
        G_U32(0x0049CE34u) = (G_U32(0x0049CE34u) & 0xFFFF0000u) | (CALL_RAND_TRACKED(0x3C) & 0xFFFFu);
        break;
    case 0x80u:
        G_U32(0x0049CE34u) |= 0xFFFFu;
        G_U32(0x0049CE30u) = (G_U32(0x0049CE30u) & 0xFFFF0000u) | (CALL_RAND_TRACKED(0x3D) & 0xFFFFu);
        break;
    case 0xC0u:
        G_U32(0x0049CE30u) &= 0xFFFF0000u;
        G_U32(0x0049CE34u) = (G_U32(0x0049CE34u) & 0xFFFF0000u) | (CALL_RAND_TRACKED(0x3E) & 0xFFFFu);
        break;
    }
    reimpl_Weapon_Fire(term, 1, 1, 1, 0);
}
AB_WRAP_V3(0x0040E610u, Weapon_AIFireAtTarget, uint32_t, uint32_t *, uint32_t *)

/* =========================================================================
 * @va 0x0040E950 @name Weapon_TryReload @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Weapon_TryReload(uint8_t *term, int8_t hand) {
    if (*(int32_t *)(term + 0x70) != 0) return 0;
    if (hand == 0) {
        if (*(int32_t *)(term + 0x3C) != 0 || *(int32_t *)(term + 0x68) == 0) return 0;
        *(int32_t *)(term + 0x68) -= 1;
        *(uint32_t *)(term + 0x70) = 5u;
        *(uint32_t *)(term + 0x3C) = *(const uint8_t *)(uintptr_t)(0x0045C7B6u + (uint32_t)(*(int32_t *)(term + 0x24)) * 0x18u);
    } else {
        if (*(int32_t *)(term + 0x38) != 0 || *(int32_t *)(term + 0x6C) == 0) return 0;
        *(int32_t *)(term + 0x6C) -= 1;
        uint32_t w = *(uint32_t *)(term + 0x20);
        *(uint32_t *)(term + 0x70) = 5u;
        *(uint32_t *)(term + 0x38) = *(const uint8_t *)(uintptr_t)(0x0045C7B6u + w * 0x18u);
        if ((*(const uint32_t *)(uintptr_t)(0x0045C7A8u + w * 0x18u) & 4u) != 0) {
            *(uint32_t *)(term + 0x28) &= 0xBFFFFFFFu;
        }
    }
    *(uint32_t *)(term + 0x28) |= 0x800u;
    CALL_VOICE_EVT((void *)0x00478B68u, term, 0, 0, 0, 0, 0, 0);
    return 1;
}
AB_WRAP_R2(0x0040E950u, Weapon_TryReload, uint32_t, uint8_t *, int8_t)

/* =========================================================================
 * @va 0x0041E330 @name Combat_FindClosestTarget @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Combat_FindClosestTarget(
    uint32_t *term, int32_t max_dist, uint8_t type_mask, uint32_t los_mask,
    int8_t wide_st, int8_t wide_door, int8_t wide_obj)
{
    uint32_t hdg = *term & 0xFFu;
    uint32_t *tptr = (uint32_t *)(uintptr_t)term[3];
    int32_t tx = (int32_t)term[1];
    int32_t ty = (int32_t)term[2];
    int32_t gx = tx >> 16;
    int32_t gy = ty >> 16;

    if ((type_mask & 4u) != 0) {
        int32_t best = max_dist;
        uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
        while (st < (uint32_t *)(uintptr_t)0x00472000u) {
            if ((*st & 0x80800000u) == 0x80000000u && (((uint8_t *)st)[0x2E] & 0x80u) == 0) {
                int32_t d = CALL_BOUNDED_DIST(tx, ty, (uint32_t)(uintptr_t)st, best);
                if (d < best) {
                    int ok = 1;
                    uint32_t th = 0;
                    int32_t da = 0;
                    if (wide_st == 0) {
                        th = CALL_HEADING((uint32_t)(uintptr_t)term, (uint32_t)(uintptr_t)st);
                        da = (int32_t)th - (int32_t)hdg;
                        if (da < 0) da = -da;
                        if (da > 0x80) da = 0x100 - da;
                        if (da > 0x10) ok = 0;
                    }
                    if (ok && (CALL_CHECK_LOS(tptr, gx, gy, (int32_t)st[1] >> 16, (int32_t)st[2] >> 16, los_mask, 1) & 0xFFu) != 0) {
                        if (wide_st != 0) {
                            th = CALL_HEADING((uint32_t)(uintptr_t)term, (uint32_t)(uintptr_t)st);
                            da = (int32_t)th - (int32_t)hdg;
                            if (da < 0) da = -da;
                            if (da > 0x80) da = 0x100 - da;
                        }
                        if (d < best) {
                            G_U32(0x0049DB98u) = th;
                            best = d;
                            G_SET_PTR(0x0049DB54u, st);
                            G_I32(0x0049E3A8u) = da;
                        }
                    }
                }
            }
            st += 0x1A;
        }
        if (best < max_dist) return 4u;
    }

    if ((type_mask & 0x20u) != 0) {
        int32_t best = max_dist >> 1;
        uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
        while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
            if ((*o & 0x80800100u) == 0x80000000u &&
                ((*(const uint8_t *)(uintptr_t)(0x0045B430u + (uint32_t)((uint8_t *)o)[0x21] * 0x1Cu)) & 0x80u) != 0) {
                int32_t d = CALL_BOUNDED_DIST(tx, ty, (uint32_t)(uintptr_t)o, best);
                if (d < best) {
                    int ok = 1;
                    uint32_t th = 0;
                    int32_t da = 0;
                    if (wide_obj == 0) {
                        th = CALL_HEADING((uint32_t)(uintptr_t)term, (uint32_t)(uintptr_t)o);
                        da = (int32_t)th - (int32_t)hdg;
                        if (da < 0) da = -da;
                        if (da > 0x80) da = 0x100 - da;
                        if (da > 0x10) ok = 0;
                    }
                    if (ok && (CALL_CHECK_LOS(tptr, gx, gy, (int32_t)o[1] >> 16, (int32_t)o[2] >> 16, los_mask, 1) & 0xFFu) != 0) {
                        if (wide_obj != 0) {
                            th = CALL_HEADING((uint32_t)(uintptr_t)term, (uint32_t)(uintptr_t)o);
                            da = (int32_t)th - (int32_t)hdg;
                            if (da < 0) da = -da;
                            if (da > 0x80) da = 0x100 - da;
                        }
                        if (d < best) {
                            G_U32(0x0049DB98u) = th;
                            best = d;
                            G_SET_PTR(0x0049DB54u, o);
                            G_I32(0x0049E3A8u) = da;
                        }
                    }
                }
            }
            o += 10;
        }
        if (best < (max_dist >> 1)) return 0x20u;
    }

    if ((type_mask & 8u) != 0) {
        int32_t best = max_dist;
        uint32_t *dr = (uint32_t *)(uintptr_t)0x0046EF78u;
        while (dr < (uint32_t *)(uintptr_t)0x0046F53Cu) {
            if ((*dr & 0x8000A03Fu) == 0x8000A000u) {
                int32_t d = CALL_BOUNDED_DIST(tx, ty, (uint32_t)(uintptr_t)dr, best);
                if (d < best) {
                    int ok = 1;
                    uint32_t th = 0;
                    int32_t da = 0;
                    if (wide_door == 0) {
                        th = CALL_HEADING((uint32_t)(uintptr_t)term, (uint32_t)(uintptr_t)dr);
                        da = (int32_t)th - (int32_t)hdg;
                        if (da < 0) da = -da;
                        if (da > 0x80) da = 0x100 - da;
                        if (da > 0x10) ok = 0;
                    }
                    if (ok) {
                        int32_t dx = (int32_t)dr[1] >> 16;
                        int32_t dy = (int32_t)dr[2] >> 16;
                        int side = 0;
                        if ((CALL_CHECK_LOS(tptr, gx, gy, dx, dy, los_mask, 1) & 0xFFu) != 0) side = 1;
                        else if ((CALL_CHECK_LOS(tptr, gx, gy, dx, dy, los_mask & ~8u, 1) & 0xFFu) != 0) side = 2;
                        if (side != 0) {
                            switch (*dr & 0xC0u) {
                            case 0x00u: dy--; break;
                            case 0x40u: dx++; break;
                            case 0x80u: dy++; break;
                            case 0xC0u: dx--; break;
                            }
                            uint32_t m2 = (side == 1) ? (los_mask & ~8u) : los_mask;
                            if ((CALL_CHECK_LOS(tptr, gx, gy, dx, dy, m2, 1) & 0xFFu) != 0) {
                                if (wide_door != 0) {
                                    th = CALL_HEADING((uint32_t)(uintptr_t)term, (uint32_t)(uintptr_t)dr);
                                    da = (int32_t)th - (int32_t)hdg;
                                    if (da < 0) da = -da;
                                    if (da > 0x80) da = 0x100 - da;
                                }
                                G_U32(0x0049DB98u) = th;
                                G_SET_PTR(0x0049DB54u, dr);
                                G_I32(0x0049E3A8u) = da;
                                best = d;
                            }
                        }
                    }
                }
            }
            dr += 9;
        }
        if (best < max_dist) return 8u;
    }
    return 0;
}
static AbSlot *s_ab_Combat_FindClosestTarget;
static uint32_t __cdecl ab_Combat_FindClosestTarget(
    uint32_t *term, int32_t max_dist, uint8_t type_mask, uint32_t los_mask,
    int8_t wide_st, int8_t wide_door, int8_t wide_obj)
{
    int full = 0;
    if (!ab_enter(s_ab_Combat_FindClosestTarget, &full)) {
        return reimpl_Combat_FindClosestTarget(term, max_dist, type_mask, los_mask, wide_st, wide_door, wide_obj);
    }
    ab_before_orig(s_ab_Combat_FindClosestTarget, full);
    uint32_t orig_r = ((uint32_t (__cdecl *)(uint32_t *, int32_t, uint8_t, uint32_t, int8_t, int8_t, int8_t))0x0041E330u)(
        term, max_dist, type_mask, los_mask, wide_st, wide_door, wide_obj);
    ab_after_orig(s_ab_Combat_FindClosestTarget, full);
    uint32_t reimpl_r = reimpl_Combat_FindClosestTarget(term, max_dist, type_mask, los_mask, wide_st, wide_door, wide_obj);
    ab_after_reimpl(s_ab_Combat_FindClosestTarget, full, orig_r, reimpl_r);
    return reimpl_r;
}

void reimpl_register_combat_weapons(void) {
    AB_REG(0x0040C5A0u, Proj_StepSingle, 0);
    AB_REG(0x0040C7F0u, Proj_CheckEntityHits, 0);
    AB_REG(0x0040CB00u, Proj_TestCylinderHit, 0);
    AB_REG(0x0040CC30u, Proj_RaycastGrid, 0);
    AB_REG(0x0040CF40u, Proj_TestDoorBlocks, 1);
    AB_REG(0x0040D0E0u, Proj_ClipZBounds, 0);
    AB_REG(0x0040D130u, Proj_ScaleStepToDeltaZ, 0);
    AB_REG(0x0040D190u, Proj_ScaleFixedRatio, 1);
    AB_REG(0x0040D1C0u, Weapon_ComputeAimTarget, 0);
    AB_REG(0x0040D260u, Weapon_PlayerFire, 0);
    AB_REG(0x0040D350u, Weapon_Fire, 0);
    AB_REG(0x0040DBF0u, Weapon_HybridFire, 0);
    AB_REG(0x0040DD90u, Proj_Spawn, 0);
    AB_REG(0x0040DF70u, Proj_AllocSlot, 1);
    AB_REG(0x0040DF90u, Combat_ResolveImpact, 0);
    AB_REG(0x0040E0D0u, Combat_ApplyDirectDamage, 0);
    AB_REG(0x0040E310u, Combat_ApplySplashDamage, 0);
    AB_REG(0x0040E410u, Combat_PropagateSplashDir, 0);
    AB_REG(0x0040E560u, Combat_DamageTileContents, 0);
    AB_REG(0x0040E5F0u, Combat_RollChance128, 0);
    AB_REG(0x0040E610u, Weapon_AIFireAtTarget, 0);
    AB_REG(0x0040E950u, Weapon_TryReload, 0);
    AB_REG(0x0041E330u, Combat_FindClosestTarget, 0);
}
