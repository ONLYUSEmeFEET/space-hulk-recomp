/*
 * stealer_ai_b.c - Phase 2 Batch 6B: StealerAI subsystem part B (27/53 functions).
 *
 * Covers 0x004121E0 .. 0x004327E0.
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"

#include <stdint.h>
#include <stddef.h>
#include <math.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void     (__cdecl *fn_st_ptr_t)(uint32_t *st);
typedef void     (__cdecl *fn_corpse_spawn_t)(uint32_t *ent, int8_t kind);
typedef int32_t  (__cdecl *fn_mulsf16_t)(int32_t a, int32_t b);
typedef int32_t  (__cdecl *fn_abs_t)(int32_t x);
typedef void     (__cdecl *fn_hybrid_fire_t)(uint32_t *st, uint32_t tgt_va, int32_t wpn);
typedef uint32_t (__cdecl *fn_voice_evt_t)(void *evt, void *a2, uint32_t a3, uint32_t a4,
                                           uint32_t a5, uint32_t a6, uint32_t a7, uint32_t a8);
typedef uint32_t (__cdecl *fn_pos_to_hulk_t)(uint32_t x, uint32_t y);
typedef uint32_t (__cdecl *fn_check_ent_los_t)(uint32_t *ent, int32_t tx, int32_t ty, uint32_t flags, int32_t arg5);
typedef uint32_t (__cdecl *fn_check_los_t)(uint32_t *tile, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t mask, int32_t arg7);
typedef uint32_t (__cdecl *fn_heading_t)(uint32_t src_va, uint32_t dst_va);
typedef uint32_t (__cdecl *fn_rand_tracked_t)(int32_t tag);
typedef int32_t  (__cdecl *fn_st_kill_t)(uint32_t *st, uint32_t killer_mask, int32_t cause);
typedef int32_t  (__cdecl *fn_sfx_play_t)(int32_t id, int32_t prio, int32_t x, int32_t y, int32_t vol, int32_t group_id);
typedef void    *(__cdecl *fn_sfx_find_t)(int32_t handle);
typedef void     (__cdecl *fn_sfx_stop_t)(int32_t handle);
typedef int64_t  (__cdecl *fn_dist2d_t)(uint32_t a_va, uint32_t b_va);
typedef uint8_t  (__cdecl *fn_roll128_t)(int32_t chance);
typedef void     (__cdecl *fn_grid_clear_t)(void *grid, uint32_t bits);
typedef void     (__cdecl *fn_nav_flame_t)(int32_t arg);
typedef void     (__cdecl *fn_nav_door_t)(int32_t a1, int32_t a2);
typedef void     (__cdecl *fn_nav_wp_t)(void *buf, int32_t a2);
typedef void     (__cdecl *fn_proj_step_t)(uint32_t *ent, int32_t dist);
typedef void     (__cdecl *fn_set_hulk_t)(uint32_t ent_va);

#define CALL_ACQUIRE_TARGET     ((fn_st_ptr_t)SH_FN(0x00411FA0u))
#define CALL_CORPSE_SPAWN       ((fn_corpse_spawn_t)SH_FN(0x00404ED0u))
#define CALL_MULSF16            ((fn_mulsf16_t)SH_FN(0x00417150u))
#define CALL_ABS                ((fn_abs_t)SH_FN(0x004289D0u))
#define CALL_HYBRID_FIRE        ((fn_hybrid_fire_t)SH_FN(0x0040DBF0u))
#define CALL_VOICE_EVT          ((fn_voice_evt_t)SH_FN(0x0041ACE0u))
#define CALL_POS_TO_HULK        ((fn_pos_to_hulk_t)SH_FN(0x0041C710u))
#define CALL_CHECK_ENT_LOS      ((fn_check_ent_los_t)SH_FN(0x0041D740u))
#define CALL_CHECK_LOS          ((fn_check_los_t)SH_FN(0x0041D980u))
#define CALL_HEADING            ((fn_heading_t)SH_FN(0x00420EB0u))
#define CALL_RAND_TRACKED       ((fn_rand_tracked_t)SH_FN(0x00429BD0u))
#define CALL_ST_KILL            ((fn_st_kill_t)SH_FN(0x00410BE0u))
#define CALL_SFX_PLAY           ((fn_sfx_play_t)SH_FN(0x0040AA50u))
#define CALL_SFX_FIND           ((fn_sfx_find_t)SH_FN(0x0040AE80u))
#define CALL_SFX_STOP           ((fn_sfx_stop_t)SH_FN(0x0040ADE0u))
#define CALL_DIST2D             ((fn_dist2d_t)SH_FN(0x00420E50u))
#define CALL_ROLL128            ((fn_roll128_t)SH_FN(0x0040E5F0u))
#define CALL_GRID_CLEAR         ((fn_grid_clear_t)SH_FN(0x0041C770u))
#define CALL_NAV_FLAME          ((fn_nav_flame_t)SH_FN(0x0041D370u))
#define CALL_NAV_DOOR           ((fn_nav_door_t)SH_FN(0x0041D3D0u))
#define CALL_NAV_WP             ((fn_nav_wp_t)SH_FN(0x0041D430u))
#define CALL_PROJ_STEP          ((fn_proj_step_t)SH_FN(0x00420EE0u))
#define CALL_SET_HULK           ((fn_set_hulk_t)SH_FN(0x0041C6E0u))

static void __cdecl reimpl_Stealer_EndPsychicFreeze(uint32_t st_va);
static void __cdecl reimpl_Stealer_StartPsychicLoopSFX(uint32_t st_va, int32_t sfx_id);
static void __cdecl reimpl_Stealer_MaintainPsychicLoopSFX(uint32_t st_va);
static void __cdecl reimpl_Stealer_StopPsychicLoopSFX(void);
static void __cdecl reimpl_Nav_UpdateStealerDangerMap(void);
static void __cdecl reimpl_Nav_ProjectThreatFan(uint32_t *term, int32_t range);
static void __cdecl reimpl_Nav_AddThreatRay(uint32_t *tile, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t range);
static void __cdecl reimpl_Stealer_MarkOccupiedTiles(void);

/* =========================================================================
 * @va 0x004121E0 @name Stealer_SetTarget @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_SetTarget(uint32_t *st, uint32_t unit_va, uint32_t tile_va) {
    if ((st[0x0B] & 0x180u) != 0) return;
    if (unit_va == 0) {
        if (tile_va == 0) {
            int8_t tidx = ((int8_t *)st)[0x65];
            if (tidx >= 0) {
                ((int32_t *)(uintptr_t)0x0045D128u)[tidx]--;
                ((uint8_t *)st)[0x65] = 0xFFu;
            }
            st[7] = 0;
            st[0x0D] = 0;
            *st |= 0x60000u;
            st[0x0B] = (st[0x0B] & ~8u) | 1u;
        } else if (st[0x0D] != tile_va) {
            int8_t tidx = ((int8_t *)st)[0x65];
            if (tidx >= 0) {
                ((int32_t *)(uintptr_t)0x0045D128u)[tidx]--;
                ((uint8_t *)st)[0x65] = 0xFFu;
            }
            *st |= 0x40000u;
            st[0x0D] = tile_va;
            st[7] = 0;
            st[0x0B] &= 0xFFFFFFF6u;
        }
    } else if (st[7] != unit_va) {
        int8_t tidx = ((int8_t *)st)[0x65];
        if (tidx >= 0) ((int32_t *)(uintptr_t)0x0045D128u)[tidx]--;
        int8_t nidx = (int8_t)(((int32_t)(unit_va - 0x00472008u) / 0xB8) + 0x0C);
        ((int8_t *)st)[0x65] = nidx;
        ((int32_t *)(uintptr_t)0x0045D128u)[nidx]++;
        *st |= 0x40000u;
        st[7] = unit_va;
        st[0x0D] = 0;
        st[0x0B] = (st[0x0B] & ~1u) | 8u;
    }
}
AB_WRAP_V3(0x004121E0u, Stealer_SetTarget, uint32_t *, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x004122D0 @name Stealer_RefreshTargetIfNeeded @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_RefreshTargetIfNeeded(uint32_t *st) {
    if (st[7] == 0) {
        if (st[3] != st[0x0D]) return;
    } else if ((*(uint32_t *)(uintptr_t)st[7] & 0x80800000u) == 0x80000000u && G_I32(0x004A2D68u) > 0x40000) {
        return;
    }
    CALL_ACQUIRE_TARGET(st);
}
AB_WRAP_V1(0x004122D0u, Stealer_RefreshTargetIfNeeded, uint32_t *)

/* =========================================================================
 * @va 0x00412310 @name Stealer_TickDeathSequence @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_TickDeathSequence(uint32_t *st) {
    if (st[9] == 0) {
        if ((((uint8_t *)st)[0x2E] & 0x10u) == 0) {
            st[0] = 0;
            st[3] = 0;
            st[4] = 0;
            st[5] = 0;
            st[6] = 0;
            G_I32(0x0045D18Cu) = G_I32(0x0045D18Cu) - 1;
        }
    } else {
        uint32_t rem = st[9] - 1u;
        st[9] = rem;
        if (rem == 0x14u && (((uint8_t *)st)[0x2E] & 0x10u) != 0) CALL_CORPSE_SPAWN(st, 0);
        if (st[9] == 7u && (((uint8_t *)st)[0x2E] & 8u) != 0)     CALL_CORPSE_SPAWN(st, 0);
    }
}
AB_WRAP_V1(0x00412310u, Stealer_TickDeathSequence, uint32_t *)

/* =========================================================================
 * @va 0x00412370 @name Stealer_FindNearestTerminator @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_FindNearestTerminator(uint32_t st_va) {
    G_I32(0x004A2D68u) = 0x27100000;
    G_SET_PTR(0x004A2D64u, NULL);
    int32_t sx = *(int32_t *)(uintptr_t)(st_va + 4u);
    int32_t sy = *(int32_t *)(uintptr_t)(st_va + 8u);
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((*t & 0x80800000u) == 0x80000000u && (t[10] & 0x80u) == 0) {
            int32_t dx = CALL_ABS(sx - (int32_t)t[1]);
            int32_t dy = CALL_ABS(sy - (int32_t)t[2]);
            int32_t dist, cmp_dist;
            if (dx == 0 || dy == 0 || dx >= 0x20000 || dy >= 0x20000) {
                dist = dy + dx;
                cmp_dist = dist;
                if ((((uint8_t *)t)[0x2B] & 0x40u) != 0 && dist > 0x20000) {
                    cmp_dist = dist + 0x40000;
                }
            } else {
                int32_t sq = CALL_MULSF16(dy, dy) + CALL_MULSF16(dx, dx);
                double d = sqrt((double)sq * *(const double *)(uintptr_t)0x00459068u) *
                           *(const double *)(uintptr_t)0x00459070u;
                dist = (int32_t)d;
                cmp_dist = dist;
            }
            if (cmp_dist < G_I32(0x004A2D68u)) {
                G_SET_PTR(0x004A2D64u, t);
                G_I32(0x004A2D68u) = dist;
            }
        }
        t += 0x2E;
    }
}
AB_WRAP_V1(0x00412370u, Stealer_FindNearestTerminator, uint32_t)

/* =========================================================================
 * @va 0x00412470 @name Stealer_FindNearestWaypoint @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Stealer_FindNearestWaypoint(uint32_t st_va) {
    int32_t sx = *(int32_t *)(uintptr_t)(st_va + 4u);
    int32_t sy = *(int32_t *)(uintptr_t)(st_va + 8u);
    int32_t best_d = 0x27100000;
    int32_t best_i = -1;
    for (int32_t i = 0; i < 8; ++i) {
        int32_t wx = ((int32_t *)(uintptr_t)0x004728D8u)[i];
        if (wx != 0) {
            int32_t d = CALL_ABS(sy - ((int32_t *)(uintptr_t)0x004728F8u)[i]) + CALL_ABS(sx - wx);
            if (d < best_d) {
                best_d = d;
                best_i = i;
            }
        }
    }
    return best_i;
}
AB_WRAP_R1(0x00412470u, Stealer_FindNearestWaypoint, int32_t, uint32_t)

/* =========================================================================
 * @va 0x004124F0 @name Stealer_FindNearestEntryPoint @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Stealer_FindNearestEntryPoint(uint32_t st_va, int8_t ceiling_ok) {
    uint32_t *best = NULL;
    int32_t best_d = 0x27100000;
    int32_t sx = *(int32_t *)(uintptr_t)(st_va + 4u);
    int32_t sy = *(int32_t *)(uintptr_t)(st_va + 8u);
    uint32_t mask = (ceiling_ok == 0) ? 0x88000000u : 0x80000000u;
    uint32_t *ep = (uint32_t *)(uintptr_t)0x0046F540u;
    while (ep < (uint32_t *)(uintptr_t)0x0046F6E4u) {
        if ((*ep & mask) == 0x80000000u) {
            int32_t d = CALL_ABS(sx - (int32_t)ep[1]) + CALL_ABS(sy - (int32_t)ep[2]);
            if (d < best_d) {
                best_d = d;
                best = ep;
            }
        }
        ep += 7;
    }
    return best;
}
AB_WRAP_R2(0x004124F0u, Stealer_FindNearestEntryPoint, uint32_t *, uint32_t, int8_t)

/* =========================================================================
 * @va 0x004125C0 @name Stealer_UpdatePsykerBossAI @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_UpdatePsykerBossAI(uint32_t *st) {
    uint32_t *pf = st + 0x0B;
    st[9] = st[9] + 1u;

    if ((*pf & 0x78000u) != 0) {
        reimpl_Stealer_MaintainPsychicLoopSFX((uint32_t)(uintptr_t)st);
        st[0x0E] = st[0x0E] + 1u;
        if ((int32_t)st[9] > 0x0B) {
            if ((((uint8_t *)st)[0x2E] & 4u) != 0 && (int32_t)st[9] > 0x40) {
                int32_t tries = -1;
                uint32_t r = CALL_RAND_TRACKED(10);
                uint8_t *tile = NULL;
                do {
                    uint32_t idx = ((r & 7u) + 1u + (uint32_t)tries) & 7u;
                    tries++;
                    tile = (uint8_t *)(uintptr_t)CALL_POS_TO_HULK(((uint32_t *)(uintptr_t)0x004728D8u)[idx],
                                                                  ((uint32_t *)(uintptr_t)0x004728F8u)[idx]);
                    if (tries > 7) break;
                } while ((*tile & 0x37u) != 0);
                if (tries != 8) {
                    uint32_t idx = ((r & 7u) + (uint32_t)tries) & 7u;
                    st[1] = ((uint32_t *)(uintptr_t)0x004728D8u)[idx];
                    st[2] = ((uint32_t *)(uintptr_t)0x004728F8u)[idx];
                    st[3] = (uint32_t)(uintptr_t)tile;
                    st[9] = 0;
                    *pf &= 0xFFF87FFFu;
                    reimpl_Stealer_StopPsychicLoopSFX();
                }
            }
            if ((((uint8_t *)st)[0x2D] & 0x80u) != 0 && (int32_t)st[9] > 0x40) {
                uint32_t nearest = G_U32(0x004A2D64u);
                if ((CALL_CHECK_ENT_LOS(st, *(int32_t *)(uintptr_t)(nearest + 4u),
                                        *(int32_t *)(uintptr_t)(nearest + 8u), 0x8000Du, 1) & 0xFFu) != 0) {
                    uint32_t hdg = CALL_HEADING((uint32_t)(uintptr_t)st, nearest);
                    *st = (*st & 0xFFFFFF00u) | hdg;
                    CALL_HYBRID_FIRE(st, nearest, 0x0E);
                    st[0x0E] = st[0x0E] - 100u;
                }
                st[9] = 0;
                *pf &= 0xFFF87FFFu;
                reimpl_Stealer_StopPsychicLoopSFX();
            }
            if ((((uint8_t *)st)[0x2E] & 1u) != 0) {
                if (st[9] == 0x0Cu && st[7] != 0) {
                    *(uint32_t *)(uintptr_t)(st[7] + 0x28u) |= 0x8000000u;
                }
                uint32_t los = 0;
                uint32_t nearest = G_U32(0x004A2D64u);
                if (nearest != 0) {
                    los = CALL_CHECK_LOS((uint32_t *)(uintptr_t)st[3], (int32_t)st[1] >> 16, (int32_t)st[2] >> 16,
                                         *(int32_t *)(uintptr_t)(nearest + 4u) >> 16,
                                         *(int32_t *)(uintptr_t)(nearest + 8u) >> 16, 9u, 0) & 0xFFu;
                }
                if (los == 0 || st[7] != nearest || (int32_t)st[9] > 0x100 || (int32_t)st[0x0E] < 100 ||
                    ((((uint8_t *)st)[0x2F] & 2u) != 0 && (CALL_RAND_TRACKED(0x0B) & 7u) == 0)) {
                    reimpl_Stealer_EndPsychicFreeze((uint32_t)(uintptr_t)st);
                }
            }
            if ((*pf & 0x20000u) != 0 &&
                ((*pf & 0x2000000u) != 0 || (CALL_RAND_TRACKED(0x0C) & 0x0Fu) == 0) &&
                (int32_t)st[0x0E] > 100 && (CALL_RAND_TRACKED(0x0D) & 3u) == 0) {
                st[9] = 0;
                *pf &= 0xFFF87FFFu;
                reimpl_Stealer_StopPsychicLoopSFX();
            }
            if ((((uint8_t *)st)[0x2E] & 3u) != 0) st[0x0E] = st[0x0E] - 1u;
        }
        if ((*pf & 0x2000000u) != 0) *pf = (*pf & 0xFDFFFFFFu) | 0x4000000u;
        return;
    }

    if ((*pf & 0x80000u) == 0) {
        if ((int32_t)st[0x0E] < 2000) st[0x0E] += 2u;
    } else {
        if ((int32_t)st[0x0E] < 1000) st[0x0E] += 1u;
    }

    uint32_t los = 0;
    uint32_t nearest = G_U32(0x004A2D64u);
    if (nearest != 0) {
        los = CALL_CHECK_LOS((uint32_t *)(uintptr_t)st[3], (int32_t)st[1] >> 16, (int32_t)st[2] >> 16,
                             *(int32_t *)(uintptr_t)(nearest + 4u) >> 16,
                             *(int32_t *)(uintptr_t)(nearest + 8u) >> 16, 9u, 0) & 0xFFu;
    }
    if (los == 0 || G_I32(0x004A2D68u) > 0x70000) {
        if (G_I32(0x004A2D68u) < 0x90000 && (G_U8(0x0047A994u) & 0x43u) == 0 &&
            (CALL_RAND_TRACKED(0x0E) & 0x4500u) == 0) {
            if ((*pf & 0x10000000u) == 0) {
                CALL_VOICE_EVT((void *)0x00478D08u, (void *)(uintptr_t)nearest, 0, 0, 0, 0,
                               (uint32_t)(uintptr_t)pf, 0x10000000u);
            } else if ((*pf & 0x80000u) == 0) {
                CALL_VOICE_EVT((void *)0x0045D0E8u, (void *)5u, 0, 0, 0, 0, 0, 0);
            } else {
                CALL_VOICE_EVT((void *)0x0045D088u, (void *)4u, 0, 0, 0, 0, 0, 0);
            }
        }
        if ((((uint8_t *)st)[0x2F] & 2u) == 0) return;
    } else {
        *pf &= 0xFDFFFFFFu;
    }

    if ((int32_t)st[0x0E] > 400 && (CALL_RAND_TRACKED(0x0F) & 0x0Fu) == 0 && (*pf & 0x2000000u) == 0) {
        if ((*pf & 0x80000u) != 0) CALL_VOICE_EVT((void *)0x0045D048u, (void *)4u, 0, 0, 0, 0, 0, 0);
        *pf |= 0x8000u;
        st[9] = 0;
        reimpl_Stealer_StartPsychicLoopSFX((uint32_t)(uintptr_t)st, 0x32);
        *pf &= 0xFDFFFFFFu;
        return;
    }
    if ((int32_t)st[0x0E] > 100 && (CALL_RAND_TRACKED(0x10) & 0x1Fu) == 0 &&
        (*pf & 0x80000u) != 0 && G_U32(0x004728D8u) != 0 && (*pf & 0x2000000u) == 0) {
        CALL_VOICE_EVT((void *)0x0045D028u, (void *)4u, 0, 0, 0, 0, 0, 0);
        *pf |= 0x40000u;
        st[9] = 0;
        reimpl_Stealer_StartPsychicLoopSFX((uint32_t)(uintptr_t)st, 0x31);
        *pf &= 0xFDFFFFFFu;
        return;
    }
    if ((int32_t)st[0x0E] > 200 && (CALL_RAND_TRACKED(0x11) & 0x0Fu) == 0 && (*pf & 0x2000000u) == 0) {
        if ((*pf & 0x80000u) != 0) CALL_VOICE_EVT((void *)0x0045D008u, (void *)4u, 0, 0, 0, 0, 0, 0);
        *pf |= 0x10000u;
        st[9] = 0;
        st[7] = G_U32(0x004A2D64u);
        reimpl_Stealer_StartPsychicLoopSFX((uint32_t)(uintptr_t)st, 0x2F);
        *pf &= 0xFDFFFFFFu;
        return;
    }

    int cast_shield = 0;
    if ((*pf & 0x80000u) != 0 && (int32_t)st[0x0E] <= 99 && (st[9] & 0x0Fu) == 0) {
        cast_shield = 1;
    } else if (((int32_t)st[0x0E] >= 0x65 && (st[9] & 0x1Fu) == 0) ||
               (((*pf & 0x2000000u) | 0x80000u) == 0x2080000u && CALL_RAND_TRACKED(0x12) == 0)) {
        cast_shield = 1;
    }
    if (cast_shield) {
        CALL_VOICE_EVT((void *)0x0045CFE8u, (void *)4u, 0, 0, 0, 0, 0, 0);
        *pf |= 0x20000u;
        st[9] = 0;
        reimpl_Stealer_StartPsychicLoopSFX((uint32_t)(uintptr_t)st, 0x30);
    }
    *pf &= 0xFDFFFFFFu;
}
AB_WRAP_V1(0x004125C0u, Stealer_UpdatePsykerBossAI, uint32_t *)

/* =========================================================================
 * @va 0x00412AB0 @name Stealer_EndPsychicFreeze @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_EndPsychicFreeze(uint32_t st_va) {
    if ((*(uint8_t *)(uintptr_t)(st_va + 0x2Eu) & 1u) != 0) {
        uint32_t tgt = *(uint32_t *)(uintptr_t)(st_va + 0x1Cu);
        if (tgt != 0) *(uint32_t *)(uintptr_t)(tgt + 0x28u) &= 0xF7FFFFFFu;
        *(uint32_t *)(uintptr_t)(st_va + 0x2Cu) &= 0xFFF87FFFu;
        *(uint32_t *)(uintptr_t)(st_va + 0x24u) = 0;
        reimpl_Stealer_StopPsychicLoopSFX();
    }
}
AB_WRAP_V1(0x00412AB0u, Stealer_EndPsychicFreeze, uint32_t)

/* =========================================================================
 * @va 0x00412AE0 @name Stealer_DamagePsykerBoss @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_DamagePsykerBoss(uint32_t *st, uint32_t dmg, uint32_t killer_mask) {
    uint32_t f = st[0x0B];
    uint32_t p = f & 0x78000u;
    if (p == 0x10000u) {
        st[0x0E] -= (dmg >> 1);
        st[0x0B] = f | 0x2000000u;
    } else if (p == 0x8000u || p == 0x40000u) {
        st[0x0E] -= (dmg >> 1);
    } else if (p == 0x20000u) {
        st[0x0B] = f | 0x2000000u;
        st[0x0E] -= (dmg >> 4);
    } else {
        st[0x0E] -= (dmg >> 2);
        if ((f & 0x80000u) != 0) st[0x0B] = f | 0x2000000u;
    }
    if ((int32_t)st[0x0E] < 1) {
        if ((((uint8_t *)st)[0x2E] & 1u) != 0 && st[7] != 0) {
            *(uint32_t *)(uintptr_t)(st[7] + 0x28u) &= 0xF7FFFFFFu;
        }
        reimpl_Stealer_StopPsychicLoopSFX();
        CALL_ST_KILL(st, killer_mask, 0);
    }
}
AB_WRAP_V3(0x00412AE0u, Stealer_DamagePsykerBoss, uint32_t *, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x00412BA0 @name Stealer_StartPsychicLoopSFX @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_StartPsychicLoopSFX(uint32_t st_va, int32_t sfx_id) {
    G_I32(0x004A2D54u) = sfx_id;
    G_I32(0x0045D180u) = CALL_SFX_PLAY(sfx_id, 0x55,
                                       *(int32_t *)(uintptr_t)(st_va + 4u),
                                       *(int32_t *)(uintptr_t)(st_va + 8u), 0x7200, (int32_t)st_va);
}
AB_WRAP_V2(0x00412BA0u, Stealer_StartPsychicLoopSFX, uint32_t, int32_t)

/* =========================================================================
 * @va 0x00412BD0 @name Stealer_MaintainPsychicLoopSFX @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_MaintainPsychicLoopSFX(uint32_t st_va) {
    if (CALL_SFX_FIND(G_I32(0x0045D180u)) == NULL) {
        G_I32(0x0045D180u) = CALL_SFX_PLAY(G_I32(0x004A2D54u), 0x55,
                                           *(int32_t *)(uintptr_t)(st_va + 4u),
                                           *(int32_t *)(uintptr_t)(st_va + 8u), 0x7200, (int32_t)st_va);
    }
}
AB_WRAP_V1(0x00412BD0u, Stealer_MaintainPsychicLoopSFX, uint32_t)

/* =========================================================================
 * @va 0x00412C10 @name Stealer_StopPsychicLoopSFX @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_StopPsychicLoopSFX(void) {
    CALL_SFX_STOP(G_I32(0x0045D180u));
}
AB_WRAP_V0(0x00412C10u, Stealer_StopPsychicLoopSFX)

/* =========================================================================
 * @va 0x00412C20 @name Stealer_TrackClosestToPlayer @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_TrackClosestToPlayer(uint32_t st_va) {
    if ((*(uint8_t *)(uintptr_t)(st_va + 0x2Eu) & 0x80u) != 0) return;
    uint32_t player_va = G_U32(0x0047A9A4u);
    int32_t dx = *(int32_t *)(uintptr_t)(player_va + 4u) - *(int32_t *)(uintptr_t)(st_va + 4u);
    if (dx < 0) dx = -dx;
    if (dx > 0xA0000) return;
    int32_t dy = *(int32_t *)(uintptr_t)(player_va + 8u) - *(int32_t *)(uintptr_t)(st_va + 8u);
    if (dy < 0) dy = -dy;
    if (dy > 0xA0000) return;
    int32_t dist = (int32_t)CALL_DIST2D(st_va, player_va);
    if (dist <= G_I32(0x004A2D74u)) {
        G_U32(0x004A2D5Cu) = st_va;
        G_I32(0x004A2D74u) = dist;
    }
}
AB_WRAP_V1(0x00412C20u, Stealer_TrackClosestToPlayer, uint32_t)

/* =========================================================================
 * @va 0x00412C80 @name Stealer_UpdateScannerAndProximityVoice @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_UpdateScannerAndProximityVoice(void) {
    if (G_I32(0x004A2D74u) >= 0xA0000) {
        G_I32(0x0049BA40u) = 0;
        return;
    }
    G_I32(0x0049BA40u) = G_I32(0x004A2D74u);
    uint32_t closest = G_U32(0x004A2D5Cu);
    if (G_I32(0x004A2D74u) < 0x80000 && G_I32(0x00472D44u) > 1 &&
        (*(uint8_t *)(uintptr_t)(closest + 0x2Eu) & 0x18u) == 0) {
        uint32_t evt_idx = 0;
        uint32_t player = G_U32(0x0047A9A4u);
        uint32_t los = CALL_CHECK_LOS((uint32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(player + 0x0Cu)),
                                      *(int32_t *)(uintptr_t)(player + 4u) >> 16,
                                      *(int32_t *)(uintptr_t)(player + 8u) >> 16,
                                      *(int32_t *)(uintptr_t)(closest + 4u) >> 16,
                                      *(int32_t *)(uintptr_t)(closest + 8u) >> 16, 0x8000Du, 0);
        if ((los & 0xFFu) != 0) {
            if ((*(uint8_t *)(uintptr_t)(closest + 0x2Eu) & 0x80u) == 0) {
                uint32_t h = CALL_HEADING(player, closest);
                uint32_t rel = ((h - (*(uint32_t *)(uintptr_t)player & 0xFFu)) + 0x20u) & 0xC0u;
                if (rel == 0x40u)      evt_idx = 0x0Cu;
                else if (rel == 0x80u) evt_idx = 0x0Du;
                else if (rel == 0xC0u) evt_idx = 0x0Bu;
            } else {
                evt_idx = ((G_U8(0x00472929u) & 8u) != 0) ? 0x6Eu : 0x6Du;
            }
        }
        if (evt_idx != 0) {
            CALL_VOICE_EVT((void *)(uintptr_t)(0x00478128u + evt_idx * 0x20u), (void *)3u, player, 0, 0, 0, 0, 0);
        }
    }
}
AB_WRAP_V0(0x00412C80u, Stealer_UpdateScannerAndProximityVoice)

/* =========================================================================
 * @va 0x00412DC0 @name Stealer_RollSpawnEnemyType @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Stealer_RollSpawnEnemyType(void) {
    uint32_t mask = G_U32(0x00472000u) & 0x1C00u;
    switch (mask) {
    case 0:
    case 0x400u:
        return 0x400u;
    case 0x800u:
    case 0x1000u:
        return mask;
    case 0xC00u:
    case 0x1400u:
        return (CALL_ROLL128(G_I32(0x0047291Cu)) != 0) ? (G_U32(0x00472000u) & 0x1800u) : 0x400u;
    case 0x1800u:
        return (CALL_ROLL128(G_I32(0x0047291Cu)) != 0) ? 0x1000u : 0x800u;
    case 0x1C00u:
        if (CALL_ROLL128(G_I32(0x0047291Cu)) == 0) return 0x400u;
        return (CALL_ROLL128(G_I32(0x0047291Cu)) != 0) ? 0x1000u : 0x800u;
    default:
        return mask;
    }
}
AB_WRAP_R0(0x00412DC0u, Stealer_RollSpawnEnemyType, uint32_t)

/* =========================================================================
 * @va 0x00412EA0 @name Stealer_AccumulateThreatCounters @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_AccumulateThreatCounters(uint32_t *st) {
    if ((*st & 0x90800000u) == 0x90000000u) {
        G_U32(0x004A2DD8u) = G_U32(0x004A2DD8u) + 1u;
        if (G_I32(0x004A2D68u) < 0x80000) G_U32(0x004A2D4Cu) = G_U32(0x004A2D4Cu) + 1u;
        if ((*(uint8_t *)(uintptr_t)(st[3] + 3u + G_U32(0x0049DBB4u) * 4u) & 0x80u) != 0) {
            G_U32(0x004A2D50u) = G_U32(0x004A2D50u) + 1u;
        }
    }
}
AB_WRAP_V1(0x00412EA0u, Stealer_AccumulateThreatCounters, uint32_t *)

/* =========================================================================
 * @va 0x00412EF0 @name Stealer_TrySwapPathsOnCollision @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Stealer_TrySwapPathsOnCollision(uint32_t *a, uint32_t *b) {
    uint32_t fa = a[0x0B];
    if ((fa & 0x1180380u) != 0) return 0;
    uint32_t fb = b[0x0B];
    if ((fb & 0x1180380u) != 0) return 0;
    if (((fa ^ fb) & 0x800000u) != 0) return 0;
    uint32_t ha = *a;
    if ((ha & 0x800000u) != 0) return 0;
    if ((*b & 0x800000u) != 0) return 0;
    if (b[0x0D] == a[0x0D] && a[7] == b[7]) {
        *b |= 0x60000u;
        return 0;
    }

    uint32_t tmp[0x1A];
    for (int i = 0; i < 0x1A; ++i) tmp[i] = a[i];

    a[0x11] = b[0x11]; a[0x12] = b[0x12]; a[0x13] = b[0x13]; a[0x14] = b[0x14];
    ((uint8_t *)a)[0x65] = ((uint8_t *)b)[0x65];
    a[0x0D] = b[0x0D];
    a[7]    = b[7];
    *a      = ((ha ^ ((*b ^ ha) & 0xFFu)) | 0x10000000u);
    a[0x17] = 0;
    a[0x0B] = (fb & 0x401Cu) | (fa & 0xFFFFBFA3u);

    b[0x11] = tmp[0x11]; b[0x12] = tmp[0x12]; b[0x13] = tmp[0x13]; b[0x14] = tmp[0x14];
    ((uint8_t *)b)[0x65] = ((uint8_t *)tmp)[0x65];
    b[0x0D] = tmp[0x0D];
    b[7]    = tmp[7];
    *b      = ((*b ^ ((*b ^ tmp[0]) & 0xFFu)) | 0x10000000u);
    b[0x0B] = (b[0x0B] & 0xFFFFBFA3u) | (tmp[0x0B] & 0x401Cu);
    b[0x17] = 0;
    return 1;
}
AB_WRAP_R2(0x00412EF0u, Stealer_TrySwapPathsOnCollision, uint32_t, uint32_t *, uint32_t *)

/* =========================================================================
 * @va 0x0041CB70 @name Nav_UpdateStealerDangerMap @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Nav_UpdateStealerDangerMap(void) {
    CALL_GRID_CLEAR((void *)0x00460518u, 0x7F00u);
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((*t & 0x80800000u) == 0x80000000u) {
            *(uint32_t *)(uintptr_t)t[3] |= 0x7F00u;
            reimpl_Nav_ProjectThreatFan(t, ((t[10] & 0x40000000u) == 0) ? 10 : 4);
        }
        t += 0x2E;
    }
    uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
    while (st < (uint32_t *)(uintptr_t)0x00472000u) {
        if ((*st & 0x80800000u) == 0x80000000u) {
            uint32_t add = ((st[0x0B] & 0x1000u) != 0) ? 0x7F00u
                         : (((st[0x0B] & 0x40u) == 0) ? 0x200u : 0x1000u);
            uint32_t cur = *(uint32_t *)(uintptr_t)st[3];
            *(uint32_t *)(uintptr_t)st[3] = (((add + cur) ^ cur) & 0x7F00u) ^ cur;
        }
        st += 0x1A;
    }
    CALL_NAV_FLAME(1);
    CALL_NAV_DOOR(0x300, 0x14);
    CALL_NAV_WP(G_PTR(0x0049DBA0u), 0x40);
}
AB_WRAP_V0(0x0041CB70u, Nav_UpdateStealerDangerMap)

/* =========================================================================
 * @va 0x0041D030 @name Nav_ProjectThreatFan @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Nav_ProjectThreatFan(uint32_t *term, int32_t range) {
    uint32_t probe[4];
    int32_t x0 = (int32_t)term[1] >> 16;
    int32_t y0 = (int32_t)term[2] >> 16;
    probe[0] = term[0]; probe[1] = term[1]; probe[2] = term[2]; probe[3] = term[3];
    int32_t dist_fp = range << 16;
    CALL_PROJ_STEP(probe, dist_fp);
    reimpl_Nav_AddThreatRay((uint32_t *)(uintptr_t)term[3], x0, y0, (int32_t)probe[1] >> 16, (int32_t)probe[2] >> 16, range);

    int32_t ang = 7;
    if (range > 2) {
        do {
            probe[0] = (term[0] + (uint32_t)ang) & 0xFFu;
            probe[1] = term[1]; probe[2] = term[2]; probe[3] = term[3];
            CALL_PROJ_STEP(probe, dist_fp);
            reimpl_Nav_AddThreatRay((uint32_t *)(uintptr_t)term[3], x0, y0, (int32_t)probe[1] >> 16, (int32_t)probe[2] >> 16, range);

            probe[0] = (term[0] - (uint32_t)ang) & 0xFFu;
            probe[1] = term[1]; probe[2] = term[2]; probe[3] = term[3];
            CALL_PROJ_STEP(probe, dist_fp);
            reimpl_Nav_AddThreatRay((uint32_t *)(uintptr_t)term[3], x0, y0, (int32_t)probe[1] >> 16, (int32_t)probe[2] >> 16, range);

            ang += 0x0F;
            dist_fp -= 0x30000;
            range -= 3;
        } while (dist_fp > 0x20000);
    }
}
AB_WRAP_V2(0x0041D030u, Nav_ProjectThreatFan, uint32_t *, int32_t)

/* =========================================================================
 * @va 0x0041D1A0 @name Nav_AddThreatRay @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Nav_AddThreatRay(uint32_t *tile, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t range) {
    int32_t cost = range << 8;
    int32_t step_major, step_minor, d_major, d_minor;
    if (x1 < x0) { step_major = -1; d_major = x0 - x1; }
    else         { step_major =  1; d_major = x1 - x0; }
    if (y1 < y0) { d_minor = y0 - y1; step_minor = -G_I32(0x0046050Cu); }
    else         { d_minor = y1 - y0; step_minor =  G_I32(0x0046050Cu); }

    if (d_major < d_minor) {
        int32_t ts = step_major; step_major = step_minor; step_minor = ts;
        int32_t td = d_major;    d_major    = d_minor;    d_minor    = td;
    }

    int32_t err = d_major >> 1;
    for (int32_t rem = d_major; rem > 0; --rem) {
        err += d_minor;
        tile += step_major;
        if (err >= d_major) {
            uint32_t v = *tile;
            if ((v & 0x13u) != 0) return;
            uint32_t nv = (v & 0x7F00u) + (uint32_t)cost;
            *tile = (nv <= 0x7F00u) ? ((v & 0xFFFF80FFu) | nv) : (v | 0x7F00u);
            err -= d_major;
            tile += step_minor;
        }
        uint32_t v = *tile;
        if ((v & 0x13u) != 0) return;
        uint32_t nv = (v & 0x7F00u) + (uint32_t)cost;
        *tile = (nv <= 0x7F00u) ? ((v & 0xFFFF80FFu) | nv) : (v | 0x7F00u);
        cost -= 0x100;
    }
}
AB_WRAP_V6(0x0041D1A0u, Nav_AddThreatRay, uint32_t *, int32_t, int32_t, int32_t, int32_t, int32_t)

/* =========================================================================
 * @va 0x00432610 @name Stealer_InitAllTiles @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_InitAllTiles(void) {
    uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
    while (st < (uint32_t *)(uintptr_t)0x00472000u) {
        CALL_SET_HULK((uint32_t)(uintptr_t)st);
        st += 0x1A;
    }
    reimpl_Stealer_MarkOccupiedTiles();
}
AB_WRAP_V0(0x00432610u, Stealer_InitAllTiles)

/* =========================================================================
 * @va 0x00432640 @name Stealer_FindAtTile @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Stealer_FindAtTile(uint32_t tile_va) {
    uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
    while (st < (uint32_t *)(uintptr_t)0x00472000u) {
        if ((*st & 0x80800000u) == 0x80000000u &&
            (st[3] == tile_va || st[4] == tile_va || st[5] == tile_va || st[6] == tile_va)) {
            return st;
        }
        st += 0x1A;
    }
    return NULL;
}
AB_WRAP_R1(0x00432640u, Stealer_FindAtTile, uint32_t *, uint32_t)

/* =========================================================================
 * @va 0x00432680 @name Stealer_FindStraddlingTiles @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Stealer_FindStraddlingTiles(uint32_t t1, uint32_t t2) {
    uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
    while (st < (uint32_t *)(uintptr_t)0x00472000u) {
        if ((*st & 0x80800000u) == 0x80000000u) {
            if (st[3] == t1 && (st[4] == t2 || st[5] == t2 || st[6] == t2)) return st;
            if (st[3] == t2 && (st[4] == t1 || st[5] == t1 || st[6] == t1)) return st;
        }
        st += 0x1A;
    }
    return NULL;
}
AB_WRAP_R2(0x00432680u, Stealer_FindStraddlingTiles, uint32_t *, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x004326E0 @name Stealer_FindNextAtTile @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Stealer_FindNextAtTile(uint32_t prev_va, uint32_t tile_va) {
    uint32_t *st = (uint32_t *)(uintptr_t)(prev_va + 0x68u);
    while (st < (uint32_t *)(uintptr_t)0x00472000u) {
        if ((*st & 0x80800000u) == 0x80000000u &&
            (st[3] == tile_va || st[4] == tile_va || st[5] == tile_va || st[6] == tile_va)) {
            return st;
        }
        st += 0x1A;
    }
    return NULL;
}
AB_WRAP_R2(0x004326E0u, Stealer_FindNextAtTile, uint32_t *, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x00432730 @name Stealer_FindBlockingDoorTiles @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Stealer_FindBlockingDoorTiles(uint32_t t1, uint32_t t2) {
    uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
    while (st < (uint32_t *)(uintptr_t)0x00472000u) {
        if ((((uint8_t *)st)[3] & 0x80u) != 0) {
            if (st[3] == t1) {
                if ((st[0x0B] & 0x180u) != 0 || st[4] == t2 || st[5] == t2 || st[6] == t2) return st;
            } else if (st[3] == t2) {
                if (st[4] == t1 || st[5] == t1 || st[6] == t1 || (st[0x0B] & 0x180u) != 0) return st;
            }
        }
        st += 0x1A;
    }
    return NULL;
}
AB_WRAP_R2(0x00432730u, Stealer_FindBlockingDoorTiles, uint32_t *, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x00432790 @name Stealer_MarkOccupiedTiles @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_MarkOccupiedTiles(void) {
    uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
    while (st < (uint32_t *)(uintptr_t)0x00472000u) {
        if ((((uint8_t *)st)[3] & 0x80u) != 0 && (st[0x0B] & 0x800000u) == 0) {
            *(uint32_t *)(uintptr_t)st[3] |= 4u;
            if (st[4] != 0) *(uint32_t *)(uintptr_t)st[4] |= 4u;
            if (st[5] != 0) *(uint32_t *)(uintptr_t)st[5] |= 4u;
            if (st[6] != 0) *(uint32_t *)(uintptr_t)st[6] |= 4u;
        }
        st += 0x1A;
    }
}
AB_WRAP_V0(0x00432790u, Stealer_MarkOccupiedTiles)

/* =========================================================================
 * @va 0x004327E0 @name Stealer_UpdateFlowFieldIfEnabled @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_UpdateFlowFieldIfEnabled(void) {
    if (G_U8(0x004A284Cu) != 0 && G_U8(0x004A2814u) != 0) {
        reimpl_Nav_UpdateStealerDangerMap();
    }
}
AB_WRAP_V0(0x004327E0u, Stealer_UpdateFlowFieldIfEnabled)

void reimpl_register_stealer_ai_b(void) {
    AB_REG(0x004121E0u, Stealer_SetTarget, 0);
    AB_REG(0x004122D0u, Stealer_RefreshTargetIfNeeded, 0);
    AB_REG(0x00412310u, Stealer_TickDeathSequence, 0);
    AB_REG(0x00412370u, Stealer_FindNearestTerminator, 0);
    AB_REG(0x00412470u, Stealer_FindNearestWaypoint, 1);
    AB_REG(0x004124F0u, Stealer_FindNearestEntryPoint, 1);
    AB_REG(0x004125C0u, Stealer_UpdatePsykerBossAI, 0);
    AB_REG(0x00412AB0u, Stealer_EndPsychicFreeze, 0);
    AB_REG(0x00412AE0u, Stealer_DamagePsykerBoss, 0);
    AB_REG(0x00412BA0u, Stealer_StartPsychicLoopSFX, 0);
    AB_REG(0x00412BD0u, Stealer_MaintainPsychicLoopSFX, 0);
    AB_REG(0x00412C10u, Stealer_StopPsychicLoopSFX, 0);
    AB_REG(0x00412C20u, Stealer_TrackClosestToPlayer, 0);
    AB_REG(0x00412C80u, Stealer_UpdateScannerAndProximityVoice, 0);
    AB_REG(0x00412DC0u, Stealer_RollSpawnEnemyType, 0);
    AB_REG(0x00412EA0u, Stealer_AccumulateThreatCounters, 0);
    AB_REG(0x00412EF0u, Stealer_TrySwapPathsOnCollision, 0);
    AB_REG(0x0041CB70u, Nav_UpdateStealerDangerMap, 0);
    AB_REG(0x0041D030u, Nav_ProjectThreatFan, 0);
    AB_REG(0x0041D1A0u, Nav_AddThreatRay, 0);
    AB_REG(0x00432610u, Stealer_InitAllTiles, 0);
    AB_REG(0x00432640u, Stealer_FindAtTile, 1);
    AB_REG(0x00432680u, Stealer_FindStraddlingTiles, 1);
    AB_REG(0x004326E0u, Stealer_FindNextAtTile, 1);
    AB_REG(0x00432730u, Stealer_FindBlockingDoorTiles, 1);
    AB_REG(0x00432790u, Stealer_MarkOccupiedTiles, 0);
    AB_REG(0x004327E0u, Stealer_UpdateFlowFieldIfEnabled, 0);
}
