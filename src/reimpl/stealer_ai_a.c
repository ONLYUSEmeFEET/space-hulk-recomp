/*
 * stealer_ai_a.c - Phase 2 Batch 6A: StealerAI subsystem part A (26/53 functions).
 *
 * Covers 0x004103E0 .. 0x00412070.
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"

#include <stdint.h>
#include <stddef.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef uint32_t (__cdecl *fn_step_hulk_t)(uint32_t tile, uint32_t dir);
typedef int32_t  (__cdecl *fn_hulk_coord_t)(uint32_t tile);
typedef uint32_t (__cdecl *fn_rand_tracked_t)(int32_t tag);
typedef int32_t  (__cdecl *fn_abs_t)(int32_t x);
typedef uint32_t (__cdecl *fn_roll_enemy_t)(void);
typedef void     (__cdecl *fn_set_target_t)(uint32_t *st, uint32_t unit_va, uint32_t tile_va);
typedef void     (__cdecl *fn_corpse_spawn_t)(uint32_t *ent, int8_t kind);
typedef int32_t  (__cdecl *fn_sfx_play_t)(int32_t id, int32_t prio, int32_t x, int32_t y, int32_t vol, int32_t group_id);
typedef int32_t  (__cdecl *fn_obj_st_kill_t)(uint32_t st_va, uint32_t mask);
typedef void     (__cdecl *fn_end_freeze_t)(uint32_t st_va);
typedef uint32_t (__cdecl *fn_voice_evt_t)(void *evt, void *a2, uint32_t a3, uint32_t a4,
                                           uint32_t a5, uint32_t a6, uint32_t a7, uint32_t a8);
typedef uint32_t *(__cdecl *fn_term_find_t)(uint32_t mask);
typedef void     (__cdecl *fn_ca_end_t)(void);
typedef uint32_t (__cdecl *fn_ca_start_t)(uint32_t *term, uint32_t st_va, int8_t flag);
typedef void     (__cdecl *fn_st_ptr_t)(uint32_t *st);
typedef void     (__cdecl *fn_st_va_t)(uint32_t st_va);
typedef void     (__cdecl *fn_void_t)(void);
typedef int32_t  (__cdecl *fn_flame_int_t)(void *tile);
typedef void     (__cdecl *fn_hybrid_fire_t)(uint32_t *st, uint32_t tgt_va, int32_t wpn);
typedef uint32_t *(__cdecl *fn_find_entry_t)(uint32_t st_va, uint8_t ceiling);
typedef int32_t  (__cdecl *fn_find_wp_t)(uint32_t st_va);
typedef uint32_t (__cdecl *fn_check_los_t)(uint32_t *ent, int32_t tx, int32_t ty, uint32_t flags, int32_t arg5);
typedef uint32_t (__cdecl *fn_heading_t)(uint32_t src_va, uint32_t dst_va);
typedef uint32_t (__cdecl *fn_centered_t)(uint32_t ent_va);
typedef uint32_t (__cdecl *fn_tile_pass_t)(uint32_t flags, void *from_tile, void *to_tile, uint32_t mask, int8_t flag);
typedef int32_t  (__cdecl *fn_nav_find_t)(int8_t hdg, void *ent, void *goal, void *out,
                                          uint8_t flag5, int8_t flag6, uint8_t ceiling);
typedef uint32_t *(__cdecl *fn_st_find_tile_t)(uint32_t tile_va);
typedef uint32_t *(__cdecl *fn_st_find_next_t)(uint32_t cur_va, uint32_t tile_va);
typedef int64_t  (__cdecl *fn_dist2d_t)(uint32_t a_va, uint32_t b_va);
typedef int32_t  (__cdecl *fn_move_step_t)(uint32_t *ent, int32_t dist, int32_t rad, uint32_t mask,
                                           uint32_t flags, uint32_t col_flags, int8_t flag7, uint8_t flag8);
typedef uint32_t (__cdecl *fn_swap_paths_t)(uint32_t *a, uint32_t *b);

#define CALL_STEP_HULK          ((fn_step_hulk_t)SH_FN(0x0041E200u))
#define CALL_HULK_X             ((fn_hulk_coord_t)SH_FN(0x0041C730u))
#define CALL_HULK_Y             ((fn_hulk_coord_t)SH_FN(0x0041C750u))
#define CALL_RAND_TRACKED       ((fn_rand_tracked_t)SH_FN(0x00429BD0u))
#define CALL_ABS                ((fn_abs_t)SH_FN(0x004289D0u))
#define CALL_ROLL_ENEMY         ((fn_roll_enemy_t)SH_FN(0x00412DC0u))
#define CALL_SET_TARGET         ((fn_set_target_t)SH_FN(0x004121E0u))
#define CALL_CORPSE_SPAWN       ((fn_corpse_spawn_t)SH_FN(0x00404ED0u))
#define CALL_SFX_PLAY           ((fn_sfx_play_t)SH_FN(0x0040AA50u))
#define CALL_OBJ_ST_KILL        ((fn_obj_st_kill_t)SH_FN(0x0040B700u))
#define CALL_END_FREEZE         ((fn_end_freeze_t)SH_FN(0x00412AB0u))
#define CALL_VOICE_EVT          ((fn_voice_evt_t)SH_FN(0x0041ACE0u))
#define CALL_TERM_FIND          ((fn_term_find_t)SH_FN(0x0041FD60u))
#define CALL_CA_END             ((fn_ca_end_t)SH_FN(0x00424F70u))
#define CALL_CA_START           ((fn_ca_start_t)SH_FN(0x00424FB0u))
#define CALL_TICK_DEATH         ((fn_st_ptr_t)SH_FN(0x00412310u))
#define CALL_TRACK_CLOSEST      ((fn_st_va_t)SH_FN(0x00412C20u))
#define CALL_UPDATE_PROX_VOICE  ((fn_void_t)SH_FN(0x00412C80u))
#define CALL_ACCUM_THREAT       ((fn_st_ptr_t)SH_FN(0x00412EA0u))
#define CALL_FLAME_INT          ((fn_flame_int_t)SH_FN(0x0040C3E0u))
#define CALL_HYBRID_FIRE        ((fn_hybrid_fire_t)SH_FN(0x0040DBF0u))
#define CALL_FIND_NEAREST_TERM  ((fn_st_va_t)SH_FN(0x00412370u))
#define CALL_FIND_NEAREST_ENTRY ((fn_find_entry_t)SH_FN(0x004124F0u))
#define CALL_FIND_NEAREST_WP    ((fn_find_wp_t)SH_FN(0x00412470u))
#define CALL_CHECK_LOS          ((fn_check_los_t)SH_FN(0x0041D740u))
#define CALL_HEADING            ((fn_heading_t)SH_FN(0x00420EB0u))
#define CALL_CENTERED           ((fn_centered_t)SH_FN(0x00423400u))
#define CALL_TILE_PASS          ((fn_tile_pass_t)SH_FN(0x004237A0u))
#define CALL_REFRESH_TARGET     ((fn_st_ptr_t)SH_FN(0x004122D0u))
#define CALL_NAV_FIND           ((fn_nav_find_t)SH_FN(0x0041DC00u))
#define CALL_ST_FIND_TILE       ((fn_st_find_tile_t)SH_FN(0x00432640u))
#define CALL_ST_FIND_NEXT       ((fn_st_find_next_t)SH_FN(0x004326E0u))
#define CALL_PSYKER_BOSS_AI     ((fn_st_ptr_t)SH_FN(0x004125C0u))
#define CALL_DIST2D             ((fn_dist2d_t)SH_FN(0x00420E50u))
#define CALL_MOVE_STEP          ((fn_move_step_t)SH_FN(0x00421020u))
#define CALL_SWAP_PATHS         ((fn_swap_paths_t)SH_FN(0x00412EF0u))

/* Forward declarations for intra-module calls */
static void      __cdecl reimpl_Stealer_EvaluateTargetPriorities(void);
static int32_t   __cdecl reimpl_Stealer_SelectBestTargetIndex(int32_t enemy_type);
static void      __cdecl reimpl_Stealer_DespawnToEntryPoint(uint32_t *st);
static void      __cdecl reimpl_Stealer_ResetTargetAndCombat(uint32_t *st);
static uint32_t *__cdecl reimpl_Stealer_AllocSlot(void);
static uint32_t *__cdecl reimpl_Stealer_PickWeightedEntryPoint(int32_t tgt_idx);
static int32_t   __cdecl reimpl_Stealer_SpawnWave(int32_t count);
static void      __cdecl reimpl_Handle_All_Stealers(void);
static void      __cdecl reimpl_Handle_Single_Stealer(uint32_t *st);
static void      __cdecl reimpl_Stealer_StepClimbAnim(uint32_t st_va);
static void      __cdecl reimpl_Stealer_UpdatePathfinding(uint32_t *st);
static uint32_t  __cdecl reimpl_Stealer_CheckTileLayerClear(uint32_t *skip, int8_t invert, uint32_t layer_bit, uint32_t tile_va);
static void      __cdecl reimpl_Stealer_DispatchSpecialAttack(uint32_t *st);
static void      __cdecl reimpl_Stealer_TryEngageCloseAssault(uint32_t *st);
static uint8_t   __cdecl reimpl_Stealer_AdvanceMovement(uint32_t *st);
static void      __cdecl reimpl_Stealer_ChooseRetreatOrCoverTile(uint32_t *st, uint32_t threat_va);
static uint8_t  *__cdecl reimpl_Stealer_FindSafeCoverTile(uint32_t st_va, uint32_t threat_va);
static void      __cdecl reimpl_Stealer_HybridTryRangedAttack(uint32_t *st);
static void      __cdecl reimpl_Stealer_AcquireNewTarget(uint32_t *st);
static void      __cdecl reimpl_Stealer_EnterWaitOrActionState(uint32_t *st, uint32_t *blocker, int32_t mode);

/* =========================================================================
 * @va 0x004103E0 @name Stealer_InitMissionState @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_InitMissionState(void) {
    int32_t keep_cnt = 0;
    G_U8(0x0045D108u) = 0;
    G_I32(0x0045D10Cu) = 0;
    G_U32(0x0045D110u) = 0;
    G_U32(0x0045D114u) = 0;
    G_U32(0x0045D118u) = 0;
    G_U32(0x0045D11Cu) = 0;
    G_U32(0x0045D120u) = 0;
    uint32_t *zp = (uint32_t *)(uintptr_t)0x0045D128u;
    for (int i = 0; i < 0x16; ++i) zp[i] = 0;
    G_U32(0x0045D180u) = 0;
    G_U32(0x0045D184u) = 0;
    G_I32(0x0045D188u) = 0;
    G_I32(0x0045D18Cu) = 0;
    G_I32(0x0045D190u) = 1;
    G_U32(0x0045D194u) = 1;
    G_U32(0x0045D198u) = 0;
    G_I32(0x004A2D58u) = G_I32(0x004717D8u);

    int32_t max_keep = 0;
    if ((G_U8(0x0047292Au) & 2u) != 0) {
        int32_t total = 0;
        uint32_t *p = (uint32_t *)(uintptr_t)0x004717E0u;
        while (p < (uint32_t *)(uintptr_t)0x00472000u) {
            if ((((uint8_t *)p)[3] & 0x80u) != 0 && (p[0x0B] & 0x1C00u) != 0) total++;
            p += 0x1A;
        }
        if (total != 0) max_keep = (total * G_I32(0x004A2854u)) / G_I32(0x004A2800u);
        if (G_I32(0x004717D8u) != 0) {
            int32_t sc = (G_I32(0x004717D8u) * G_I32(0x004A2854u)) / G_I32(0x004A2800u);
            G_I32(0x004717D8u) = (sc == 0) ? 1 : sc;
        }
    }

    uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
    for (int i = 0; i < 0x14; ++i, st += 0x1A) {
        if ((G_U32(0x004A2848u) & 0x2000u) != 0) *st = 0;
        ((uint8_t *)st)[0x43] = 2;
        ((uint8_t *)st)[0x42] = 2;
        st[0x0E] = 400u;
        if ((*st & 0x80000000u) != 0) {
            if ((G_U8(0x0047292Au) & 2u) != 0 && (((uint8_t *)st)[0x2D] & 0x1Cu) != 0) {
                keep_cnt++;
                if (max_keep < keep_cnt) *st = 0;
            }
            if (*st != 0) {
                *st |= 0x40000u;
                ((uint8_t *)st)[0x65] = 0xFFu;
                if ((int32_t)st[0x0F] > 0x7E) st[0x0F] = 0x81u;
                G_I32(0x0045D18Cu) = G_I32(0x0045D18Cu) + 1;
            }
        }
    }

    uint32_t *ep = (uint32_t *)(uintptr_t)0x0046F540u;
    G_I32(0x004A2D60u) = 0;
    for (int i = 0; i < 0x0F; ++i, ep += 7) {
        if ((*ep & 0xC0000000u) != 0) {
            G_I32(0x004A2D60u) = G_I32(0x004A2D60u) + 1;
            ep[4] = 0;
            int32_t row = ((int32_t)ep[2] >> 16) * G_I32(0x0046050Cu);
            uint32_t tile = (uint32_t)(0x00460518u + (uint32_t)(row + ((int32_t)ep[1] >> 16)) * 4u);
            ep[3] = tile;
            uint8_t *next_tile = (uint8_t *)(uintptr_t)CALL_STEP_HULK(tile, *ep & 0xFFu);
            if ((*next_tile & 1u) != 0) *ep |= 0x8000000u;
        }
    }

    reimpl_Stealer_EvaluateTargetPriorities();
    G_I32(0x0045D188u) = G_I32(0x004717D8u);
}
AB_WRAP_V0(0x004103E0u, Stealer_InitMissionState)

/* =========================================================================
 * @va 0x004105C0 @name Stealer_ScaleSpawnBudget @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_ScaleSpawnBudget(void) {
    if ((G_U8(0x0047292Au) & 2u) != 0 && G_I32(0x004A2D58u) != 0) {
        int32_t sc = (G_I32(0x00472D44u) * G_I32(0x004A2D58u)) / G_I32(0x004A2800u);
        G_I32(0x004717D8u) = (sc == 0) ? 1 : sc;
    }
}
AB_WRAP_V0(0x004105C0u, Stealer_ScaleSpawnBudget)

/* =========================================================================
 * @va 0x00410600 @name Handle_EntryPoints_And_Stealers @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Handle_EntryPoints_And_Stealers(void) {
    if ((G_U32(0x004A2848u) & 0x2020u) != 0) return;
    G_U32(0x0045D184u) = ((G_U8(0x0047A994u)) == 0) ? 1u : 0u;
    G_U32(0x004A2D50u) = 0;
    G_U32(0x004A2D4Cu) = 0;
    G_U32(0x004A2DD8u) = 0;

    switch (G_I32(0x004717C8u)) {
    case 2:
        if (G_I32(0x0045D18Cu) < G_I32(0x004717DCu)) {
            reimpl_Stealer_SpawnWave(1);
        }
        break;
    case 3:
        if (G_I32(0x0045D190u) <= G_I32(0x0045D10Cu)) break;
        if (G_I32(0x0045D190u) < G_I32(0x0045D188u) + G_I32(0x0045D10Cu)) {
            G_I32(0x0045D188u) = G_I32(0x0045D190u) - G_I32(0x0045D10Cu);
        }
        /* fall through */
    case 1:
    case 4:
        if (G_I32(0x004717D0u) < G_I32(0x004717CCu)) {
            int32_t spawned = reimpl_Stealer_SpawnWave(G_I32(0x0045D188u));
            if (spawned == G_I32(0x0045D188u)) {
                G_I32(0x004717CCu) = 0;
                G_I32(0x0045D188u) = G_I32(0x004717D8u);
                G_I32(0x004717D0u) = G_I32(0x004717D0u) - G_I32(0x004717D4u);
                if (G_I32(0x004717D0u) < 0x0F) G_I32(0x004717D0u) = 0x0F;
            } else {
                G_I32(0x004717CCu) = G_I32(0x004717CCu) - 10;
                G_I32(0x0045D188u) = G_I32(0x0045D188u) - spawned;
            }
        }
        break;
    }

    if ((G_U32(0x0047A994u) & 1u) == 0) {
        G_I32(0x004717CCu) = G_I32(0x004717CCu) + 1;
    }
    reimpl_Handle_All_Stealers();
}
AB_WRAP_V0(0x00410600u, Handle_EntryPoints_And_Stealers)

/* =========================================================================
 * @va 0x00410740 @name Stealer_SpawnWave @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Stealer_SpawnWave(int32_t count) {
    if ((G_U8(0x004A2848u) & 0x10u) != 0) return -1;
    int32_t spawned = 0;
    for (int32_t rem = count; rem > 0; --rem) {
        uint32_t etype = CALL_ROLL_ENEMY();
        int32_t tgt_idx = reimpl_Stealer_SelectBestTargetIndex((int32_t)etype);
        if (tgt_idx >= 0) {
            uint32_t *ep = reimpl_Stealer_PickWeightedEntryPoint(tgt_idx);
            if (ep != NULL) {
                uint8_t *tile = (uint8_t *)(uintptr_t)CALL_STEP_HULK(ep[3], *ep & 0xFFu);
                if ((*ep & 0x8000000u) == 0) {
                    if ((*tile & 0x44u) != 0) tile = NULL;
                } else {
                    if ((reimpl_Stealer_CheckTileLayerClear(NULL, 1, 0x800000u, (uint32_t)(uintptr_t)tile) & 0xFFu) == 0) {
                        tile = NULL;
                    }
                }
                if (tile != NULL) {
                    uint32_t *st = reimpl_Stealer_AllocSlot();
                    if (st != NULL) {
                        int32_t tx = CALL_HULK_X((uint32_t)(uintptr_t)tile);
                        st[1] = (uint32_t)(tx * 0x10000 + 0x8000);
                        int32_t ty = CALL_HULK_Y((uint32_t)(uintptr_t)tile);
                        st[2] = (uint32_t)(ty * 0x10000 + 0x8000);
                        *st = (*ep & 0xFFu) | 0xC0060000u;
                        st[3] = (uint32_t)(uintptr_t)tile;
                        st[10] = G_U32(0x0045D194u);
                        st[0x0B] = etype;

                        uint32_t agg = ((CALL_RAND_TRACKED(1) & 0x1Fu) - 0x0Fu) + G_U32(0x00472924u);
                        if (G_I32(0x00472924u) < 0x41 && (CALL_RAND_TRACKED(2) & 0x520u) == 0) {
                            agg = CALL_RAND_TRACKED(3) & 0x3Fu;
                        }
                        if ((int32_t)agg > 0x80) agg = 0x80u;
                        if ((int32_t)agg < 0)    agg = 0u;
                        st[0x0F] = agg;
                        ((uint8_t *)st)[0x65] = 0xFFu;

                        if (tgt_idx < 0x0C) {
                            int32_t *obj = (int32_t *)(uintptr_t)0x0046F6F4u + tgt_idx * 7;
                            int32_t cx = ((obj[2] >> 1) + obj[0]) >> 16;
                            int32_t cy = ((obj[3] >> 1) + obj[1]) >> 16;
                            uint32_t tptr = 0x00460518u + (uint32_t)(cy * G_I32(0x0046050Cu) + cx) * 4u;
                            CALL_SET_TARGET(st, 0, tptr);
                            ((int32_t *)(uintptr_t)0x0045D128u)[tgt_idx]++;
                            ((int8_t *)st)[0x65] = (int8_t)tgt_idx;
                        } else {
                            CALL_SET_TARGET(st, 0x00471768u + (uint32_t)tgt_idx * 0xB8u, 0);
                        }

                        st[0x15] = 0;
                        st[0x18] = 0;
                        if ((*ep & 0x8000000u) == 0) {
                            *(uint32_t *)(uintptr_t)st[3] |= 4u;
                        } else {
                            st[0x0B] |= 0x800000u;
                            st[0x15] = ((G_U8(0x00472929u) & 8u) == 0) ? 0x18000u : 0xFFFE8000u;
                        }
                        spawned++;
                        G_I32(0x0045D18Cu) = G_I32(0x0045D18Cu) + 1;
                        ((int32_t *)(uintptr_t)0x0045D128u)[tgt_idx]++;
                    }
                }
            }
        }
    }
    G_I32(0x0045D10Cu) = G_I32(0x0045D10Cu) + spawned;
    return spawned;
}
AB_WRAP_R1(0x00410740u, Stealer_SpawnWave, int32_t, int32_t)

/* =========================================================================
 * @va 0x00410980 @name Stealer_EvaluateTargetPriorities @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_EvaluateTargetPriorities(void) {
    int32_t *prio = (int32_t *)(uintptr_t)0x004A2D80u;
    uint32_t *obj = (uint32_t *)(uintptr_t)0x0046F6E8u;
    uint32_t type_mask = 0;
    while (obj < (uint32_t *)(uintptr_t)0x0046F838u) {
        int32_t val = 0;
        if ((*obj & 0x80000010u) == 0x80000000u) {
            uint32_t ot = *obj & 0x0Fu;
            type_mask |= (1u << ot);
            if (obj[3] != 0) {
                switch (ot) {
                case 1: case 2: case 3: case 4: val = 1; break;
                case 5: val = 5; break;
                case 8: val = 3; break;
                }
            }
        }
        *prio++ = val;
        obj += 7;
    }

    int use_dist = 0;
    int32_t best_score = 0;
    int has_boss_flag = ((G_U8(0x00472001u) & 0x10u) != 0);
    if (has_boss_flag) {
        G_SET_PTR(0x004A2D78u, NULL);
        best_score = 0;
        if (G_I32(0x00472D44u) > 2) use_dist = 1;
    }

    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        int32_t val = 0;
        if ((*t & 0x80800000u) == 0x80000000u && (t[10] & 0x80u) == 0) {
            val = -(G_I32(0x00472D44u) >> 1) + 6;
            if ((type_mask & 1u) != 0 && (int32_t)t[0x0B] >= 0) val += 4;
            if ((type_mask & 1u) != 0 && (t[9] == 0 || t[9] == 9)) val += 1;
            if ((type_mask & 8u) != 0 && t[8] == 8) val += 6;

            int32_t score = val;
            if (use_dist) {
                score = 0;
                uint32_t *o = (uint32_t *)(uintptr_t)0x00472008u;
                while (o < (uint32_t *)(uintptr_t)0x00472738u) {
                    if (o != t && (*o & 0x80000000u) != 0) {
                        int32_t dx = (int32_t)t[1] - (int32_t)o[1];
                        if (dx < 0) dx = -dx;
                        int32_t dy = (int32_t)t[2] - (int32_t)o[2];
                        if (dy < 0) score = (score + dx) - dy;
                        else        score = score + dx + dy;
                    }
                    o += 0x2E;
                }
            }
            if (best_score < score) {
                G_SET_PTR(0x004A2D78u, t);
                best_score = score;
            }
        }
        *prio++ = val;
        t += 0x2E;
    }
}
AB_WRAP_V0(0x00410980u, Stealer_EvaluateTargetPriorities)

/* =========================================================================
 * @va 0x00410B20 @name Stealer_SelectBestTargetIndex @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Stealer_SelectBestTargetIndex(int32_t enemy_type) {
    if (enemy_type == 0x1000 && G_U32(0x004A2D78u) != 0) {
        return (int32_t)((G_U32(0x004A2D78u) - 0x00472008u) / 0xB8u) + 0x0C;
    }
    int32_t *prio = (int32_t *)(uintptr_t)0x004A2D80u;
    int32_t *cnt  = (int32_t *)(uintptr_t)0x0045D128u;
    int32_t best_val = -10000;
    int32_t best_idx = -1;
    for (int32_t i = 0; i <= 0x15; ++i) {
        if (prio[i] != 0) {
            int32_t diff = prio[i] - cnt[i];
            if (best_val < diff) {
                best_val = diff;
                best_idx = i;
            } else if (best_val == diff) {
                if ((CALL_RAND_TRACKED(4) & 0x800u) != 0) {
                    best_val = diff;
                    best_idx = i;
                }
            }
        }
    }
    return (best_val != -10000) ? best_idx : -1;
}
AB_WRAP_R1(0x00410B20u, Stealer_SelectBestTargetIndex, int32_t, int32_t)

/* =========================================================================
 * @va 0x00410BC0 @name Stealer_DespawnToEntryPoint @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_DespawnToEntryPoint(uint32_t *st) {
    *st = 0;
    G_I32(0x0045D18Cu) = G_I32(0x0045D18Cu) - 1;
}
AB_WRAP_V1(0x00410BC0u, Stealer_DespawnToEntryPoint, uint32_t *)

/* =========================================================================
 * @va 0x00410BE0 @name Stealer_Kill @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Stealer_Kill(uint32_t *st, uint32_t killer_mask, int32_t cause) {
    uint32_t flags = st[0x0B];
    uint32_t *killer = NULL;
    if ((killer_mask & 0xFFC00000u) != 0) {
        killer = CALL_TERM_FIND(killer_mask);
    }
    if ((*st & 0x80000000u) == 0) return 0;

    int do_kill = 1;
    int credit_kill = 1;
    if ((flags & 0x100u) != 0) {
        uint32_t *tgt = (uint32_t *)(uintptr_t)st[7];
        uint32_t t10 = tgt[10];
        if (killer == tgt) {
            if ((t10 & 0x10000u) != 0) credit_kill = 0;
            if (cause != 1) {
                do_kill = 0;
                tgt[10] = t10 | 0x10000u;
            }
        } else {
            do_kill = ((t10 & 0x20u) == 0);
            if ((t10 & 0x10000u) == 0) tgt[10] = t10 | 0x10000u;
            else credit_kill = 0;
        }
    }

    if (credit_kill && killer != NULL) {
        killer[0x14] = killer[0x14] + 1u;
        if ((flags & 0x1C00u) != 0) {
            void *evt;
            void *arg2 = killer;
            if (cause == 1) {
                evt = (void *)0x004789C8u;
            } else if (killer == (uint32_t *)G_PTR(0x0047A9A4u) && G_I32(0x00472D44u) > 1) {
                evt = (void *)0x00478A08u;
                arg2 = (void *)3u;
            } else {
                evt = (void *)0x004789E8u;
            }
            CALL_VOICE_EVT(evt, arg2, 0, 0, 0, 0, 0, 0);
        }
    }

    if (!do_kill) return 1;

    if (cause == 1) {
        uint32_t *meta = (uint32_t *)(uintptr_t)(st[3] + G_U32(0x0049DBB4u) * 4u);
        *meta |= 0x4000000u;
        CALL_CORPSE_SPAWN(st, 0);
    } else if ((st[0x0B] & 0x181800u) == 0) {
        CALL_CORPSE_SPAWN(st, 1);
    } else if ((st[0x0B] & 0x180000u) == 0) {
        CALL_CORPSE_SPAWN(st, 0);
    }

    int8_t tidx = ((int8_t *)st)[0x65];
    if (tidx >= 0) ((int32_t *)(uintptr_t)0x0045D128u)[tidx]--;

    int32_t vol = (killer == (uint32_t *)G_PTR(0x0047A9A4u)) ? 0x7700 : 0x7200;
    *st |= 0x800000u;
    st[9] = 7u;
    G_U32(0x00472D4Cu) = G_U32(0x00472D4Cu) + 1u;

    int32_t sfx_id;
    uint32_t etype = flags & 0x181800u;
    if (etype == 0x1000u) {
        sfx_id = 0x2E;
        G_U32(0x0045D118u) = G_U32(0x0045D118u) + 1u;
    } else if (etype == 0x800u) {
        sfx_id = 0x2D;
        G_U32(0x0045D114u) = G_U32(0x0045D114u) + 1u;
    } else if (etype == 0x80000u) {
        sfx_id = 0;
        st[9] = 0x39u;
        CALL_END_FREEZE((uint32_t)(uintptr_t)st);
        CALL_VOICE_EVT((void *)0x0045D068u, (void *)4u, 0, 0, 0, 0, 0, 0);
        G_U32(0x0045D11Cu) = G_U32(0x0045D11Cu) + 1u;
    } else if (etype == 0x100000u) {
        G_U32(0x0045D198u) = st[3];
        sfx_id = 0;
        st[9] = 0x5Au;
        CALL_END_FREEZE((uint32_t)(uintptr_t)st);
        CALL_VOICE_EVT((void *)0x0045D0C8u, (void *)5u, 0, 0, 0, 0, 0, 0);
        G_U32(0x0045D120u) = G_U32(0x0045D120u) + 1u;
    } else {
        sfx_id = 10;
        G_U32(0x0045D110u) = G_U32(0x0045D110u) + 1u;
    }

    if (sfx_id != 0) CALL_SFX_PLAY(sfx_id, 0x78, (int32_t)st[1], (int32_t)st[2], vol, (int32_t)(uintptr_t)st);
    CALL_OBJ_ST_KILL((uint32_t)(uintptr_t)st, killer_mask);
    return 1;
}
AB_WRAP_R3(0x00410BE0u, Stealer_Kill, uint8_t, uint32_t *, uint32_t, int32_t)

/* =========================================================================
 * @va 0x00410E40 @name Stealer_ReleaseAllTargetingUnit @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_ReleaseAllTargetingUnit(uint32_t unit_va) {
    uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
    while (st < (uint32_t *)(uintptr_t)0x00472000u) {
        if ((*st & 0x80000000u) != 0 && st[7] == unit_va) {
            reimpl_Stealer_ResetTargetAndCombat(st);
        }
        st += 0x1A;
    }
}
AB_WRAP_V1(0x00410E40u, Stealer_ReleaseAllTargetingUnit, uint32_t)

/* =========================================================================
 * @va 0x00410E70 @name Stealer_ResetTargetAndCombat @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_ResetTargetAndCombat(uint32_t *st) {
    *st |= 0x60000u;
    st[0x0B] = (st[0x0B] & 0xFFFFFE7Bu) | 1u;
    CALL_SET_TARGET(st, 0, 0);
}
AB_WRAP_V1(0x00410E70u, Stealer_ResetTargetAndCombat, uint32_t *)

/* =========================================================================
 * @va 0x00410EA0 @name Stealer_CancelCloseAssault @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_CancelCloseAssault(uint32_t *st) {
    if ((st[0x0B] & 0x180u) == 0x80u) {
        uint32_t *tgt = (uint32_t *)(uintptr_t)st[7];
        if (tgt == (uint32_t *)G_PTR(0x0047A9A4u)) CALL_CA_END();
        *tgt &= 0xFFCF7FFFu;
        reimpl_Stealer_ResetTargetAndCombat(st);
    }
}
AB_WRAP_V1(0x00410EA0u, Stealer_CancelCloseAssault, uint32_t *)

/* =========================================================================
 * @va 0x00411020 @name Stealer_AllocSlot @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Stealer_AllocSlot(void) {
    uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
    for (int i = 0; i < 0x14; ++i, st += 0x1A) {
        if ((((uint8_t *)st)[3] & 0x80u) == 0) return st;
    }
    return NULL;
}
AB_WRAP_R0(0x00411020u, Stealer_AllocSlot, uint32_t *)

/* =========================================================================
 * @va 0x00411040 @name Stealer_PickWeightedEntryPoint @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Stealer_PickWeightedEntryPoint(int32_t tgt_idx) {
    if (G_I32(0x004A2D60u) == 0) return NULL;
    int32_t tx, ty;
    if (tgt_idx < 0x0C) {
        tx = ((int32_t *)(uintptr_t)0x0046F6F4u)[tgt_idx * 7];
        ty = ((int32_t *)(uintptr_t)0x0046F6F8u)[tgt_idx * 7];
    } else {
        tx = *(int32_t *)(uintptr_t)(0x0047176Cu + (uint32_t)tgt_idx * 0xB8u);
        ty = *(int32_t *)(uintptr_t)(0x00471770u + (uint32_t)tgt_idx * 0xB8u);
    }

    int32_t max_cost = 0;
    uint32_t *ep = (uint32_t *)(uintptr_t)0x0046F540u;
    while (ep < (uint32_t *)(uintptr_t)0x0046F6E4u) {
        if ((((uint8_t *)ep)[3] & 0x80u) != 0) {
            int32_t d = CALL_ABS(((int32_t)ep[1] >> 16) - (tx >> 16));
            d += CALL_ABS(((int32_t)ep[2] >> 16) - (ty >> 16));
            ep[5] = (uint32_t)d;
            int32_t cost = (int32_t)ep[4] + d;
            ep[6] = (uint32_t)cost;
            if (max_cost < cost) max_cost = cost;
        }
        ep += 7;
    }

    uint32_t total_w = 0;
    ep = (uint32_t *)(uintptr_t)0x0046F540u;
    while (ep < (uint32_t *)(uintptr_t)0x0046F6E4u) {
        if ((((uint8_t *)ep)[3] & 0x80u) != 0) {
            int32_t w = (max_cost + 1) - (int32_t)ep[6];
            total_w += (uint32_t)w;
            ep[6] = (uint32_t)w;
        }
        ep += 7;
    }

    uint32_t bit = 0x8000u;
    uint32_t top = bit;
    while ((total_w & bit) == 0 && bit != 0) {
        bit >>= 1;
        top = bit;
    }
    uint32_t r = CALL_RAND_TRACKED(5) & (top * 2u - 1u);
    while ((int32_t)total_w <= (int32_t)r) r -= total_w;
    if (r == 0) r = 1u;

    int32_t acc = 0;
    ep = (uint32_t *)(uintptr_t)0x0046F540u;
    while (ep < (uint32_t *)(uintptr_t)0x0046F6E4u) {
        if ((int32_t)r <= acc) break;
        if ((((uint8_t *)ep)[3] & 0x80u) != 0) acc += (int32_t)ep[6];
        ep += 7;
    }
    return ep - 7;
}
AB_WRAP_R1(0x00411040u, Stealer_PickWeightedEntryPoint, uint32_t *, int32_t)

/* =========================================================================
 * @va 0x00411180 @name Handle_All_Stealers @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Handle_All_Stealers(void) {
    if ((G_U8(0x0047A994u) & 0x1Fu) == 0) reimpl_Stealer_EvaluateTargetPriorities();
    uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
    G_U32(0x004A2D74u) = 0xA0000u;
    while (st < (uint32_t *)(uintptr_t)0x00472000u) {
        G_SET_PTR(0x004A2D6Cu, st);
        if ((*st & 0x800000u) == 0) {
            if ((*st & 0x80000000u) != 0) {
                if (G_PTR(0x0047A9A4u) != NULL) CALL_TRACK_CLOSEST((uint32_t)(uintptr_t)st);
                reimpl_Handle_Single_Stealer(st);
                CALL_ACCUM_THREAT(st);
            }
        } else {
            CALL_TICK_DEATH(st);
        }
        st += 0x1A;
    }
    CALL_UPDATE_PROX_VOICE();
}
AB_WRAP_V0(0x00411180u, Handle_All_Stealers)

/* =========================================================================
 * @va 0x00411200 @name Handle_Single_Stealer @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Handle_Single_Stealer(uint32_t *st) {
    if ((st[0x0B] & 0x1000000u) != 0) {
        reimpl_Stealer_StepClimbAnim((uint32_t)(uintptr_t)st);
        return;
    }
    if ((st[0x0B] & 0x100u) != 0) return;

    CALL_FIND_NEAREST_TERM((uint32_t)(uintptr_t)st);
    reimpl_Stealer_DispatchSpecialAttack(st);
    uint32_t flags = st[0x0B];
    if ((flags & 0x180000u) != 0) return;

    if ((flags & 0x40u) == 0) {
        if ((CALL_CENTERED((uint32_t)(uintptr_t)st) & 0xFFu) != 0 &&
            (*(uint8_t *)(uintptr_t)(st[3] + 3u + G_U32(0x0049DBB4u) * 4u) & 0x40u) != 0 &&
            (st[0x0B] & 0x80u) == 0) {
            uint32_t cur_hdg = *st;
            uint32_t side_dir = ((CALL_RAND_TRACKED(0) & 0x40u) != 0) ? (cur_hdg + 0xC0u) : (cur_hdg + 0x40u);
            uint8_t *cur_tile = (uint8_t *)(uintptr_t)st[3];
            uint32_t *side_tile = (uint32_t *)(uintptr_t)CALL_STEP_HULK((uint32_t)(uintptr_t)cur_tile, side_dir);
            uint32_t danger_mask = ((*(uint8_t *)(uintptr_t)(st[3] + 3u + G_U32(0x0049DBB4u) * 4u) & 0x10u) != 0)
                                   ? 0x10000000u : 0xD0000000u;
            if ((*side_tile & 0x47u) == 0 && (side_tile[G_U32(0x0049DBB4u)] & danger_mask) == 0) {
                CALL_TILE_PASS(0x200000u, cur_tile, side_tile, 0x45u, 0);
                CALL_SET_TARGET(st, 0, (uint32_t)(uintptr_t)side_tile);
            }
        }
    } else {
        uint8_t *blk = (uint8_t *)(uintptr_t)st[0x18];
        int skip_clear_check = 0;
        switch (((uint8_t *)st)[0x66]) {
        case 1:
            if (blk == NULL || (*blk & 4u) == 0) flags = 0;
            break;
        case 2:
            if (st[7] != G_U32(0x004A2D64u)) {
                flags = 0;
                CALL_SET_TARGET(st, G_U32(0x004A2D64u), 0);
            }
            ((uint8_t *)st)[0x66] = 1;
            break;
        case 3:
            if ((*(uint8_t *)(uintptr_t)(st[3] + 3u + G_U32(0x0049DBB4u) * 4u) & 0x80u) != 0) flags &= ~0x40u;
            if (blk == NULL || (blk[G_U32(0x0049DBB4u) * 4u + 3u] & 0x40u) == 0 ||
                (--((int8_t *)(st + 0x19))[0]) == 0) {
                flags &= ~0x40u;
            }
            if ((flags & 0x440u) == 0x400u) CALL_SFX_PLAY(0x1F, 0x12, (int32_t)st[1], (int32_t)st[2], 0x7200, (int32_t)(uintptr_t)st);
            break;
        case 4:
            if ((*(uint8_t *)(uintptr_t)(st[3] + 3u + G_U32(0x0049DBB4u) * 4u) & 0x10u) != 0) flags &= ~0x40u;
            if (blk == NULL || (blk[G_U32(0x0049DBB4u) * 4u + 3u] & 0x10u) == 0) flags &= ~0x40u;
            if ((flags & 0x440u) == 0x400u) CALL_SFX_PLAY(0x1E, 0x12, (int32_t)st[1], (int32_t)st[2], 0x7200, (int32_t)(uintptr_t)st);
            break;
        case 5: {
            int8_t tidx = ((int8_t *)st)[0x65];
            if ((*(uint8_t *)(uintptr_t)(st[3] + 3u + G_U32(0x0049DBB4u) * 4u) & 0x80u) == 0 &&
                (tidx < 0 || tidx > 11)) {
                if (st[7] != 0 && (flags & 0x1000u) == 0) {
                    uint32_t *ep = CALL_FIND_NEAREST_ENTRY((uint32_t)(uintptr_t)st, (flags & 0x800000u) != 0);
                    if (ep != NULL) {
                        uint32_t ep_tile = CALL_STEP_HULK(ep[3], *ep & 0xFFu);
                        if (ep_tile == st[3]) {
                            reimpl_Stealer_DespawnToEntryPoint(st);
                            return;
                        }
                        ep_tile = CALL_STEP_HULK(ep[3], *ep & 0xFFu);
                        CALL_SET_TARGET(st, 0, ep_tile);
                        *st |= 0x60000u;
                        flags = 0;
                    }
                }
            } else {
                flags = 0;
                CALL_SET_TARGET(st, G_U32(0x004A2D64u), 0);
                *st |= 0x60000u;
            }
            break;
        }
        case 6: {
            *st &= 0xEFF9FFFFu;
            if ((--((int8_t *)(st + 0x19))[0]) == 0) flags = 0;
            uint32_t tgt_va = st[7];
            if (tgt_va == 0 ||
                (CALL_CHECK_LOS(st, *(int32_t *)(uintptr_t)(tgt_va + 4u),
                                *(int32_t *)(uintptr_t)(tgt_va + 8u), 0x8000Du, 1) & 0xFFu) == 0) {
                flags = 0;
            } else {
                uint32_t hdg = CALL_HEADING((uint32_t)(uintptr_t)st, st[7]);
                if ((*st & 0xFFu) == hdg) CALL_HYBRID_FIRE(st, st[7], 0x0D);
                else *st = (*st & 0xFFFFFF00u) | hdg;
            }
            if ((flags & 0x40u) == 0) {
                st[0x0B] &= 0xFFFFFDFFu;
                reimpl_Stealer_ChooseRetreatOrCoverTile(st, G_U32(0x004A2D64u));
            } else {
                skip_clear_check = 1;
            }
            break;
        }
        case 8:
            if (st[7] != G_U32(0x004A2D64u)) CALL_SET_TARGET(st, G_U32(0x004A2D64u), 0);
            ((uint8_t *)st)[0x66] = 7;
            break;
        case 9:
            if ((G_U8(0x0047A994u) & 0x0Fu) == 0x0Bu && blk != NULL &&
                (reimpl_Stealer_CheckTileLayerClear(NULL, 1, 0x800000u, (uint32_t)(uintptr_t)blk) & 0xFFu) != 0) {
                if ((*blk & 0x52u) == 0) flags = 0;
            }
            break;
        case 10:
            if (blk == NULL || (*(uint8_t *)(uintptr_t)st[3] & 2u) != 0 ||
                CALL_FLAME_INT(blk) < 10 || (G_U8(0x00472928u) & 8u) != 0) {
                flags = 0;
            }
            break;
        }

        if (!skip_clear_check && (flags & 0x40u) == 0) {
            *st |= 0x10040000u;
            st[0x18] = 0;
            st[0x0B] = (st[0x0B] & ~0x40u) | 0x8000000u;
            if (((uint8_t *)st)[0x66] == 3) {
                if (st[7] == G_U32(0x004A2D64u)) {
                    if ((G_U32(0x0047A994u) & 3u) == 0) {
                        if (G_I32(0x00472D44u) > 1) {
                            CALL_VOICE_EVT((void *)0x00478428u, G_PTR(0x004A2D64u), G_U32(0x004A2D64u), 0, 0, 0, 0, 0);
                        }
                    } else {
                        CALL_VOICE_EVT((void *)0x00478B08u, G_PTR(0x004A2D64u), 0, 0, 0, 0, 0, 0);
                    }
                } else {
                    CALL_VOICE_EVT((void *)0x00478B28u, G_PTR(0x004A2D64u), st[7], 0, 0, 0, 0, 0);
                }
            }
        } else {
            if (((uint8_t *)st)[0x66] != 6) {
                uint32_t r = CALL_RAND_TRACKED(6);
                if (G_I32(0x004A2D68u) < 0xF0000 && (r & 0x3004434u) == 0) {
                    *st |= 0x60000u;
                } else if ((r & 0x18A45A4u) == 0) {
                    *st |= 0x60000u;
                }
            }
        }
    }

    if ((*st & 0x40000u) != 0) reimpl_Stealer_UpdatePathfinding(st);
    if ((*st & 0x10000000u) != 0) reimpl_Stealer_AdvanceMovement(st);
}
AB_WRAP_V1(0x00411200u, Handle_Single_Stealer, uint32_t *)

/* =========================================================================
 * @va 0x00411710 @name Stealer_StepClimbAnim @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_StepClimbAnim(uint32_t st_va) {
    uint32_t *seq = (uint32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(st_va + 0x58u));
    uint32_t cmd = seq[0];
    *(uint32_t *)(uintptr_t)(st_va + 0x54u) = seq[1];
    *(uint32_t *)(uintptr_t)(st_va + 0x58u) = (uint32_t)(uintptr_t)(seq + 2);
    *(uint32_t *)(uintptr_t)(st_va + 0x30u) = cmd & 0xFFFFu;
    if ((cmd & 0x80000000u) != 0) {
        uint32_t f = *(uint32_t *)(uintptr_t)(st_va + 0x2Cu) & 0xFEFFFFFFu;
        if ((cmd & 0x40000000u) != 0) f |= 0x800000u;
        *(uint32_t *)(uintptr_t)(st_va + 0x2Cu) = f;
    }
}
AB_WRAP_V1(0x00411710u, Stealer_StepClimbAnim, uint32_t)

/* =========================================================================
 * @va 0x00411760 @name Stealer_UpdatePathfinding @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_UpdatePathfinding(uint32_t *st) {
    if ((*st & 0x20000u) == 0 && (CALL_CENTERED((uint32_t)(uintptr_t)st) & 0xFFu) == 0) return;

    if ((st[0x0B] & 1u) == 0) CALL_REFRESH_TARGET(st);
    else reimpl_Stealer_AcquireNewTarget(st);

    struct { uint32_t pad; uint32_t x; uint32_t y; uint32_t tile; } goal;
    uint32_t tgt_va = st[7];
    if (tgt_va == 0) {
        goal.tile = st[0x0D];
        if (goal.tile == 0) {
            *st &= 0xEFF9FFFFu;
            return;
        }
        goal.x = ((uint32_t)CALL_HULK_X(goal.tile) << 16) | 0x8000u;
        goal.y = ((uint32_t)CALL_HULK_Y(goal.tile) << 16) | 0x8000u;
    } else {
        goal.x    = *(uint32_t *)(uintptr_t)(tgt_va + 4u);
        goal.y    = *(uint32_t *)(uintptr_t)(tgt_va + 8u);
        goal.tile = *(uint32_t *)(uintptr_t)(tgt_va + 0x0Cu);
    }

    uint8_t on_floor = 1;
    uint8_t use_ceil = 0;
    if ((G_U8(0x00472929u) & 4u) != 0) {
        if ((((uint8_t *)st)[0x2E] & 0x80u) != 0) on_floor = 0;
        if ((G_U8(0x00472929u) & 8u) != 0 || on_floor == 0) use_ceil = 1;
    }

    st[0x17] = 0;
    int32_t rc = CALL_NAV_FIND((int8_t)(*st & 0xFFu), st,
                               &goal, st + 0x11,
                               (uint8_t)((st[0x0B] & 4u) != 0), 0, use_ceil);
    if (rc == 0) {
        reimpl_Stealer_EnterWaitOrActionState(st, NULL, 5);
        *st &= 0xFFF9FFFFu;
        if (G_U8(0x0045D108u) != 0) {
            if ((CALL_VOICE_EVT((void *)0x00478DC8u, (void *)2u, 0, 0, 0, 0, 0, 0) & 0xFFu) != 0) {
                G_U8(0x0045D108u) = 0;
            }
        }
        return;
    }
    if (rc != 1) {
        if (rc == 4) {
            *st |= 0x60000u;
            CALL_SET_TARGET(st, 0, 0);
        }
        return;
    }

    if (!use_ceil || on_floor != G_U8(0x0049E390u)) {
        st[0x0B] &= ~0x40u;
        st[0x18] = 0;
        *st = (*st & 0xFFF9FFFFu) | 0x10000000u;
        return;
    }

    if ((CALL_CENTERED((uint32_t)(uintptr_t)st) & 0xFFu) == 0) {
        st[0x14] = st[3];
        st[0x12] = (st[1] & 0xFFFF8000u) | 0x8000u;
        *st |= 0x10000000u;
        st[0x13] = (st[2] & 0xFFFF8000u) | 0x8000u;
        return;
    }
    if ((reimpl_Stealer_CheckTileLayerClear(st, 0, st[0x0B] & 0x800000u, st[3]) & 0xFFu) == 0) return;
    if ((*(uint8_t *)(uintptr_t)st[3] & 0x50u) != 0) return;

    uint32_t tile_bit = 0x800000u;
    uint32_t f = st[0x0B];
    st[0x0B] = f | 0x1000000u;
    if (on_floor == 0) {
        st[0x0B] = (f & 0xFF7FFFFFu) | 0x1000000u;
        if ((G_U8(0x00472929u) & 8u) != 0) {
            st[0x16] = 0x0045D1F0u;
            tile_bit = 0x400000u;
        } else {
            st[0x16] = 0x0045D228u;
        }
    } else {
        if ((G_U8(0x00472929u) & 8u) != 0) {
            st[0x16] = 0x0045D1C0u;
            tile_bit = 0x400000u;
        } else {
            st[0x16] = 0x0045D1A0u;
        }
    }
    uint32_t *meta = (uint32_t *)(uintptr_t)(st[3] + G_U32(0x0049DBB4u) * 4u);
    *meta |= tile_bit;
    *st &= 0xEFFFFFFFu;
    reimpl_Stealer_StepClimbAnim((uint32_t)(uintptr_t)st);
}
AB_WRAP_V1(0x00411760u, Stealer_UpdatePathfinding, uint32_t *)

/* =========================================================================
 * @va 0x00411A00 @name Stealer_CheckTileLayerClear @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Stealer_CheckTileLayerClear(uint32_t *skip, int8_t invert, uint32_t layer_bit, uint32_t tile_va) {
    if (invert != 0) layer_bit ^= 0x800000u;
    uint32_t *cur = CALL_ST_FIND_TILE(tile_va);
    while (cur != NULL) {
        if (cur != skip && ((cur[0x0B] ^ layer_bit) & 0x800000u) != 0) return 0;
        cur = CALL_ST_FIND_NEXT((uint32_t)(uintptr_t)cur, tile_va);
    }
    return 1;
}
AB_WRAP_R4(0x00411A00u, Stealer_CheckTileLayerClear, uint32_t, uint32_t *, int8_t, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x00411A60 @name Stealer_DispatchSpecialAttack @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_DispatchSpecialAttack(uint32_t *st) {
    uint32_t t = st[0x0B] & 0x181C00u;
    if (t == 0x400u) {
        reimpl_Stealer_TryEngageCloseAssault(st);
    } else if (t == 0x800u || t == 0x1000u) {
        reimpl_Stealer_HybridTryRangedAttack(st);
    } else if (t == 0x80000u || t == 0x100000u) {
        CALL_PSYKER_BOSS_AI(st);
    }
}
AB_WRAP_V1(0x00411A60u, Stealer_DispatchSpecialAttack, uint32_t *)

/* =========================================================================
 * @va 0x00411AC0 @name Stealer_TryEngageCloseAssault @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_TryEngageCloseAssault(uint32_t *st) {
    uint32_t *nearest = (uint32_t *)G_PTR(0x004A2D64u);
    uint32_t f = st[0x0B];
    if ((f & 0x80u) != 0 || nearest == NULL || (f & 0x800000u) != 0) return;
    int32_t dx = (int32_t)nearest[1] - (int32_t)st[1];
    if (dx < 0) dx = -dx;
    int32_t dy = (int32_t)nearest[2] - (int32_t)st[2];
    if (dy < 0) dy = -dy;
    if (dx < 0x20000 && dy < 0x20000) {
        int32_t dist = (int32_t)CALL_DIST2D((uint32_t)(uintptr_t)st, (uint32_t)(uintptr_t)nearest);
        if (dist < 0x1C000) {
            CALL_SET_TARGET(st, (uint32_t)(uintptr_t)nearest, 0);
            if ((CALL_CA_START(nearest, (uint32_t)(uintptr_t)st, 0) & 0xFFu) != 0) {
                st[0x0B] |= 0x84u;
            }
        }
    } else if (dy + dx < 0x2C000) {
        st[0x0B] = f | 4u;
    }
}
AB_WRAP_V1(0x00411AC0u, Stealer_TryEngageCloseAssault, uint32_t *)

/* =========================================================================
 * @va 0x00411B60 @name Stealer_AdvanceMovement @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Stealer_AdvanceMovement(uint32_t *st) {
    uint32_t max_frames;
    int32_t speed;
    if ((st[0x0B] & 0x1800u) == 0x800u) {
        max_frames = 6u;
        speed = 0x2000;
    } else if ((st[0x0B] & 0x1800u) == 0x1000u) {
        max_frames = 4u;
        speed = 0x1555;
    } else {
        max_frames = 6u;
        speed = 0x2AAA;
    }

    uint32_t frame = st[8];
    int32_t dist = (int32_t)CALL_DIST2D((uint32_t)(uintptr_t)st, (uint32_t)(uintptr_t)(st + 0x11));
    int32_t step = dist;
    if (speed <= dist) {
        step = speed;
        if (st[0x17] != 4u) {
            uint32_t hdg = CALL_HEADING((uint32_t)(uintptr_t)st, (uint32_t)(uintptr_t)(st + 0x11));
            if ((*st & 0xFFu) != hdg) *st = (*st & 0xFFFFFF00u) | hdg;
        }
    }

    uint32_t f = st[0x0B];
    int8_t check_doors;
    uint32_t col_flags;
    if ((f & 0x800000u) == 0) {
        check_doors = 1;
        col_flags = ((f & 0x80u) == 0) ? 5u : 1u;
    } else {
        check_doors = 0;
        col_flags = 0x900004u;
    }

    uint8_t cautious = ((*(uint8_t *)(uintptr_t)(st[3] + 3u + G_U32(0x0049DBB4u) * 4u) & 0x80u) == 0 &&
                        (int32_t)st[0x0F] < 0x80 && (f & 0x8000004u) == 0) ? 1u : 0u;
    int32_t col = CALL_MOVE_STEP(st, step, 0x7000, 0x4F32u, 0x200000u, col_flags, check_doors, cautious);
    f = st[0x0B];
    st[0x0B] = f & 0xF7FFFFFFu;
    st[0x17] = G_U32(0x0049D4BCu);
    if (col == 3) {
        uint32_t h = *st;
        *st = ((((h + 0x0Eu) ^ h) & 0xFFu) ^ h) | 0x20000000u;
    } else if (col == 4) {
        uint32_t h = *st;
        *st = ((((h - 0x0Eu) ^ h) & 0xFFu) ^ h) | 0x20000000u;
    }

    if ((f & 0x800000u) == 0) *(uint32_t *)(uintptr_t)st[3] |= 4u;
    if (st[0x14] == st[3] && dist < 0x2000) *st |= 0x40000u;

    if ((st[0x0B] & 0x1000u) == 0 || (G_U8(0x0047A994u) & 1u) != 0) frame++;
    uint8_t wrapped = (frame == max_frames) ? 1u : 0u;
    if (wrapped) frame = 0;
    st[0x0C] = frame;
    st[8] = frame;

    if (wrapped) {
        int8_t repath = (int8_t)(((int8_t *)st)[0x42] - 1);
        ((int8_t *)st)[0x42] = repath;
        if (repath == 0) {
            int32_t next_cd = (st[7] != 0) ? ((G_I32(0x004A2D68u) >> 16) + 3) : 0x18;
            uint32_t et = st[0x0B] & 0x1800u;
            if (et == 0x800u)       next_cd += (next_cd >> 2);
            else if (et == 0x1000u) next_cd <<= 2;
            ((int8_t *)st)[0x42] = (int8_t)next_cd;
            *st |= 0x40000u;
        }
    }
    return wrapped;
}
AB_WRAP_R1(0x00411B60u, Stealer_AdvanceMovement, uint8_t, uint32_t *)

/* =========================================================================
 * @va 0x00411D50 @name Stealer_ChooseRetreatOrCoverTile @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_ChooseRetreatOrCoverTile(uint32_t *st, uint32_t threat_va) {
    uint8_t *tile = NULL;
    if (G_U32(0x004A2D64u) != 0) tile = reimpl_Stealer_FindSafeCoverTile((uint32_t)(uintptr_t)st, threat_va);
    if (tile == NULL) {
        uint32_t *ep = CALL_FIND_NEAREST_ENTRY((uint32_t)(uintptr_t)st, 0);
        if (ep != NULL) {
            tile = (uint8_t *)(uintptr_t)CALL_STEP_HULK(ep[3], *ep & 0xFFu);
        } else {
            int32_t wp = CALL_FIND_NEAREST_WP((uint32_t)(uintptr_t)st);
            if (wp >= 0) {
                int32_t wx = ((int32_t *)(uintptr_t)0x004728D8u)[wp] >> 16;
                int32_t wy = ((int32_t *)(uintptr_t)0x004728F8u)[wp] >> 16;
                tile = (uint8_t *)(uintptr_t)(0x00460518u + (uint32_t)(wy * G_I32(0x0046050Cu) + wx) * 4u);
            }
        }
        if (tile == NULL) return;
    }
    CALL_SET_TARGET(st, 0, (uint32_t)(uintptr_t)tile);
}
AB_WRAP_V2(0x00411D50u, Stealer_ChooseRetreatOrCoverTile, uint32_t *, uint32_t)

/* =========================================================================
 * @va 0x00411DF0 @name Stealer_FindSafeCoverTile @status VERIFIED_AB
 * ========================================================================= */
static uint8_t *__cdecl reimpl_Stealer_FindSafeCoverTile(uint32_t st_va, uint32_t threat_va) {
    int32_t skip_x = -1;
    int32_t skip_y = -1;
    int32_t dx = *(int32_t *)(uintptr_t)(threat_va + 4u) - *(int32_t *)(uintptr_t)(st_va + 4u);
    if (dx < -0x10000) skip_x = 3;
    else if (dx > 0x10000) skip_x = 1;
    int32_t dy = *(int32_t *)(uintptr_t)(threat_va + 8u) - *(int32_t *)(uintptr_t)(st_va + 8u);
    if (dy < -0x10000) skip_y = 0;
    else if (dy > 0x10000) skip_y = 2;

    int32_t map_w = G_I32(0x0046050Cu);
    int32_t steps[4] = { 1, map_w, -1, -map_w };
    uint8_t *best = NULL;
    uint8_t *corner = (uint8_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(st_va + 0x0Cu));
    int32_t side_len = 0;
    for (;;) {
        side_len += 2;
        corner -= (map_w * 4 + 4);
        uint8_t *cur = corner;
        for (int32_t side = 0; side < 4; ++side) {
            int32_t stride = steps[side] * 4;
            for (int32_t k = 0; k < side_len; ++k) {
                cur += stride;
                if (side != skip_x && side != skip_y &&
                    (*cur & 0x57u) == 0 &&
                    (cur[G_U32(0x0049DBB4u) * 4u + 3u] & 0x80u) == 0) {
                    if (best == NULL || (CALL_RAND_TRACKED(7) & 0x100u) != 0) {
                        best = cur;
                    }
                }
            }
        }
        if (best != NULL) return best;
    }
}
AB_WRAP_R2(0x00411DF0u, Stealer_FindSafeCoverTile, uint8_t *, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x00411F10 @name Stealer_HybridTryRangedAttack @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_HybridTryRangedAttack(uint32_t *st) {
    if ((st[0x0B] & 0x800000u) != 0 || st[7] == 0 || (st[0x0B] & 0x40u) != 0) return;
    if (G_I32(0x004A2D68u) >= 0x60000) return;
    uint32_t nearest = G_U32(0x004A2D64u);
    CALL_SET_TARGET(st, nearest, 0);
    if ((CALL_CHECK_LOS(st, *(int32_t *)(uintptr_t)(nearest + 4u),
                        *(int32_t *)(uintptr_t)(nearest + 8u), 0x8000Du, 1) & 0xFFu) != 0) {
        reimpl_Stealer_EnterWaitOrActionState(st, NULL, 6);
        CALL_VOICE_EVT((void *)0x00478D28u, (void *)(uintptr_t)nearest, 0, 0, 0, 0, 0, 0);
        return;
    }
    st[0x0B] |= 4u;
}
AB_WRAP_V1(0x00411F10u, Stealer_HybridTryRangedAttack, uint32_t *)

/* =========================================================================
 * @va 0x00411FA0 @name Stealer_AcquireNewTarget @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_AcquireNewTarget(uint32_t *st) {
    if ((st[0x0B] & 0x180u) != 0) return;
    uint32_t nearest = G_U32(0x004A2D64u);
    if (nearest == 0) {
        int32_t idx = reimpl_Stealer_SelectBestTargetIndex((int32_t)(st[0x0B] & 0x1C00u));
        if (idx < 0x0C) {
            int32_t *obj = (int32_t *)(uintptr_t)0x0046F6F4u + idx * 7;
            int32_t cx = ((obj[2] >> 1) + obj[0]) >> 16;
            int32_t cy = ((obj[3] >> 1) + obj[1]) >> 16;
            uint32_t tptr = 0x00460518u + (uint32_t)(cy * G_I32(0x0046050Cu) + cx) * 4u;
            CALL_SET_TARGET(st, 0, tptr);
            ((int32_t *)(uintptr_t)0x0045D128u)[idx]++;
            ((int8_t *)st)[0x65] = (int8_t)idx;
        } else {
            CALL_SET_TARGET(st, 0x00471768u + (uint32_t)idx * 0xB8u, 0);
        }
    } else if (st[7] != nearest) {
        CALL_SET_TARGET(st, nearest, 0);
    }
}
AB_WRAP_V1(0x00411FA0u, Stealer_AcquireNewTarget, uint32_t *)

/* =========================================================================
 * @va 0x00412070 @name Stealer_EnterWaitOrActionState @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Stealer_EnterWaitOrActionState(uint32_t *st, uint32_t *blocker, int32_t mode) {
    int32_t eff_mode = mode;
    if (mode == 1 || mode == 7) {
        eff_mode = (mode == 7) ? 8 : 2;
        if (st[7] != 0) {
            uint32_t *other = (mode == 1) ? CALL_ST_FIND_TILE((uint32_t)(uintptr_t)blocker) : blocker;
            eff_mode = mode;
            if (other != NULL) {
                int32_t dh = (int32_t)(*st & 0xFFu) - (int32_t)(*other & 0xFFu);
                if (dh < 0) dh = -dh;
                dh ^= 0x80;
                if (dh > 0x80) dh = 0x100 - dh;
                if (dh < 0x1C && ((*st ^ *other) & 0x10000000u) != 0 &&
                    (CALL_SWAP_PATHS(st, other) & 0xFFu) != 0) {
                    return;
                }
            }
        }
    }

    if (eff_mode == 3) {
        CALL_SFX_PLAY(0x20, 0x12, (int32_t)st[1], (int32_t)st[2], 0x6C00, (int32_t)(uintptr_t)st);
        if ((G_U8(0x0047A994u) & 0x24u) != 0) {
            CALL_VOICE_EVT((void *)0x00478AE8u, G_PTR(0x004A2D64u), 0, 0, 0, 0, 0, 0);
        }
    } else if (eff_mode == 4) {
        if ((G_U8(0x0047A994u) & 0x24u) != 0) {
            CALL_VOICE_EVT((void *)0x00478AE8u, G_PTR(0x004A2D64u), 0, 0, 0, 0, 0, 0);
        }
    }

    if (eff_mode == 6) st[0x0B] |= 0x200u;
    *st &= 0xEFFFFFFFu;
    st[0x18] = (uint32_t)(uintptr_t)blocker;
    st[0x0B] = (st[0x0B] & ~4u) | 0x40u;

    int8_t timer;
    if (eff_mode == 6) {
        timer = (int8_t)((CALL_RAND_TRACKED(8) & 3u) + (uint32_t)((int32_t)st[0x0F] >> 3) + 1u);
    } else {
        timer = (int8_t)((CALL_RAND_TRACKED(9) & 7u) - (uint32_t)((int32_t)st[0x0F] >> 2) + 0x21u);
    }
    ((int8_t *)(st + 0x19))[0] = timer;
    ((int8_t *)st)[0x66] = (int8_t)eff_mode;
    if ((*st & 0x40000u) != 0) *st |= 0x20000u;
}
AB_WRAP_V3(0x00412070u, Stealer_EnterWaitOrActionState, uint32_t *, uint32_t *, int32_t)

void reimpl_register_stealer_ai_a(void) {
    AB_REG(0x004103E0u, Stealer_InitMissionState, 0);
    AB_REG(0x004105C0u, Stealer_ScaleSpawnBudget, 0);
    AB_REG(0x00410600u, Handle_EntryPoints_And_Stealers, 0);
    AB_REG(0x00410740u, Stealer_SpawnWave, 0);
    AB_REG(0x00410980u, Stealer_EvaluateTargetPriorities, 0);
    AB_REG(0x00410B20u, Stealer_SelectBestTargetIndex, 0);
    AB_REG(0x00410BC0u, Stealer_DespawnToEntryPoint, 0);
    AB_REG(0x00410BE0u, Stealer_Kill, 0);
    AB_REG(0x00410E40u, Stealer_ReleaseAllTargetingUnit, 0);
    AB_REG(0x00410E70u, Stealer_ResetTargetAndCombat, 0);
    AB_REG(0x00410EA0u, Stealer_CancelCloseAssault, 0);
    AB_REG(0x00411020u, Stealer_AllocSlot, 0);
    AB_REG(0x00411040u, Stealer_PickWeightedEntryPoint, 0);
    AB_REG(0x00411180u, Handle_All_Stealers, 0);
    AB_REG(0x00411200u, Handle_Single_Stealer, 0);
    AB_REG(0x00411710u, Stealer_StepClimbAnim, 0);
    AB_REG(0x00411760u, Stealer_UpdatePathfinding, 0);
    AB_REG(0x00411A00u, Stealer_CheckTileLayerClear, 0);
    AB_REG(0x00411A60u, Stealer_DispatchSpecialAttack, 0);
    AB_REG(0x00411AC0u, Stealer_TryEngageCloseAssault, 0);
    AB_REG(0x00411B60u, Stealer_AdvanceMovement, 0);
    AB_REG(0x00411D50u, Stealer_ChooseRetreatOrCoverTile, 0);
    AB_REG(0x00411DF0u, Stealer_FindSafeCoverTile, 0);
    AB_REG(0x00411F10u, Stealer_HybridTryRangedAttack, 0);
    AB_REG(0x00411FA0u, Stealer_AcquireNewTarget, 0);
    AB_REG(0x00412070u, Stealer_EnterWaitOrActionState, 0);
}
