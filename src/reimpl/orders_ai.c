/*
 * orders_ai.c - Phase 2 Batch 5A: OrdersAI subsystem (21/21 functions).
 *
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

typedef void      (__cdecl *fn_void_t)(void);
typedef void      (__cdecl *fn_nav_flame_t)(int32_t arg);
typedef void      (__cdecl *fn_nav_door_t)(uint32_t dtype, int32_t cost);
typedef void      (__cdecl *fn_nav_update_t)(int32_t *wp, uint32_t mask);
typedef uint32_t *(__cdecl *fn_obj_vis_t)(int32_t ent, uint32_t type);
typedef uint32_t *(__cdecl *fn_obj_first_t)(uint32_t tile, uint32_t type, int8_t unseen);
typedef uint32_t *(__cdecl *fn_obj_nearest_t)(int32_t ent, uint32_t type);
typedef uint8_t   (__cdecl *fn_weapon_fire_t)(uint32_t *term, int8_t primary, int8_t flag, int8_t a4, int8_t a5);
typedef uint32_t  (__cdecl *fn_voice_queue_t)(void *msg, void *unit, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6, void *a7, uint32_t a8);
typedef uint8_t   (__cdecl *fn_ent_los_t)(uint32_t *ent, int32_t tx, int32_t ty, uint32_t mask, int32_t mode);
typedef uint8_t   (__cdecl *fn_grid_los_t)(uint32_t *ptr, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t mask, int32_t mode);
typedef uint32_t  (__cdecl *fn_step_hulk_t)(uint32_t ptr, uint32_t dir);
typedef uint32_t *(__cdecl *fn_term_first_t)(uint32_t tile);
typedef uint32_t *(__cdecl *fn_term_next_t)(uint32_t tile, int32_t prev);
typedef int32_t   (__cdecl *fn_dist2d_t)(int32_t e1, int32_t e2);
typedef uint8_t   (__cdecl *fn_turn_t)(uint32_t *term, uint32_t h, int32_t rate);
typedef uint8_t   (__cdecl *fn_centered_t)(int32_t ent);
typedef void      (__cdecl *fn_script_ev_t)(uint32_t flags);
typedef void      (__cdecl *fn_script_guided_t)(uint32_t *term);
typedef uint8_t   (__cdecl *fn_script_assign_t)(uint32_t *term, int8_t arg2);
typedef void      (__cdecl *fn_script_announce_t)(uint32_t term, int32_t *ord1, int32_t *ord2, int8_t a4, int8_t a5, uint32_t *a6, int32_t a7);
typedef uint8_t   (__cdecl *fn_obj_pickup_t)(uint8_t *term, uint32_t *obj);
typedef uint8_t   (__cdecl *fn_obj_drop_t)(uint32_t *term, uint32_t x, uint32_t y);
typedef uint32_t  (__cdecl *fn_atan2_t)(int32_t dy, int32_t dx);
typedef uint32_t *(__cdecl *fn_door_adj_t)(uint32_t tile);
typedef void      (__cdecl *fn_door_op_t)(uint32_t *door, uint32_t uid);
typedef uint8_t   (__cdecl *fn_door_pass_t)(uint32_t *door, uint32_t uid, uint32_t tile);
typedef uint32_t *(__cdecl *fn_door_between_t)(int32_t p1, int32_t p2);
typedef uint32_t *(__cdecl *fn_door_intact_t)(int32_t tile);
typedef uint32_t  (__cdecl *fn_rand_tracked_t)(uint32_t tag);
typedef int32_t   (__cdecl *fn_hulk_xy_t)(int32_t ptr);
typedef int32_t   (__cdecl *fn_nav_find_t)(uint8_t dir, void *src, void *dst, void *out, uint8_t cost_mode, int8_t turn, int8_t vents);
typedef uint32_t  (__cdecl *fn_weapon_ai_fire_t)(uint32_t mode, void *target, uint32_t *unit);
typedef uint32_t  (__cdecl *fn_combat_find_t)(uint32_t *term, int32_t range, uint8_t flags, uint32_t mask, int8_t a5, int8_t a6, int8_t a7);

#define CALL_NAV_FLAME          ((fn_nav_flame_t)SH_FN(0x0041D370u))
#define CALL_NAV_DOOR           ((fn_nav_door_t)SH_FN(0x0041D3D0u))
#define CALL_NAV_UPDATE         ((fn_nav_update_t)SH_FN(0x0041D430u))
#define CALL_OBJ_VIS            ((fn_obj_vis_t)SH_FN(0x00409E50u))
#define CALL_OBJ_FIRST          ((fn_obj_first_t)SH_FN(0x00409F00u))
#define CALL_OBJ_NEAREST        ((fn_obj_nearest_t)SH_FN(0x0040A000u))
#define CALL_WEAPON_FIRE        ((fn_weapon_fire_t)SH_FN(0x0040D350u))
#define CALL_VOICE_QUEUE        ((fn_voice_queue_t)SH_FN(0x0041ACE0u))
#define CALL_ENT_LOS            ((fn_ent_los_t)SH_FN(0x0041D740u))
#define CALL_GRID_LOS           ((fn_grid_los_t)SH_FN(0x0041D980u))
#define CALL_STEP_HULK          ((fn_step_hulk_t)SH_FN(0x0041E200u))
#define CALL_TERM_FIRST         ((fn_term_first_t)SH_FN(0x0041FCD0u))
#define CALL_TERM_NEXT          ((fn_term_next_t)SH_FN(0x0041FD10u))
#define CALL_DIST2D             ((fn_dist2d_t)SH_FN(0x00420E50u))
#define CALL_TURN               ((fn_turn_t)SH_FN(0x00421DC0u))
#define CALL_CENTERED           ((fn_centered_t)SH_FN(0x00423400u))
#define CALL_SCRIPT_EV          ((fn_script_ev_t)SH_FN(0x00425710u))
#define CALL_SCRIPT_GUIDED      ((fn_script_guided_t)SH_FN(0x00425C50u))
#define CALL_SCRIPT_ASSIGN      ((fn_script_assign_t)SH_FN(0x00426340u))
#define CALL_SCRIPT_ANNOUNCE    ((fn_script_announce_t)SH_FN(0x00425890u))
#define CALL_OBJ_PICKUP         ((fn_obj_pickup_t)SH_FN(0x004267C0u))
#define CALL_OBJ_DROP           ((fn_obj_drop_t)SH_FN(0x00426940u))
#define CALL_ATAN2              ((fn_atan2_t)SH_FN(0x00429610u))
#define CALL_DOOR_ADJ           ((fn_door_adj_t)SH_FN(0x00433170u))
#define CALL_DOOR_OPEN          ((fn_door_op_t)SH_FN(0x004332C0u))
#define CALL_DOOR_PASS          ((fn_door_pass_t)SH_FN(0x00433380u))
#define CALL_DOOR_CLOSE         ((fn_door_op_t)SH_FN(0x00433630u))
#define CALL_DOOR_BETWEEN       ((fn_door_between_t)SH_FN(0x004337B0u))
#define CALL_DOOR_INTACT        ((fn_door_intact_t)SH_FN(0x00433750u))
#define CALL_RAND_TRACKED       ((fn_rand_tracked_t)SH_FN(0x00429BD0u))
#define CALL_DEBUG_BREAK        ((fn_void_t)SH_FN(0x00419D80u))
#define CALL_HULK_TO_X          ((fn_hulk_xy_t)SH_FN(0x0041C730u))
#define CALL_HULK_TO_Y          ((fn_hulk_xy_t)SH_FN(0x0041C750u))
#define CALL_NAV_FIND           ((fn_nav_find_t)SH_FN(0x0041DC00u))
#define CALL_TACT_REBUILD_UI    ((fn_void_t)SH_FN(0x00402B20u))
#define CALL_WEAPON_AI_FIRE     ((fn_weapon_ai_fire_t)SH_FN(0x0040E610u))
#define CALL_COMBAT_FIND        ((fn_combat_find_t)SH_FN(0x0041E330u))

static uint8_t   __cdecl reimpl_Orders_ComputeWeaponTargetPoint(int32_t weapon_id, uint32_t tx, uint32_t ty);
static int32_t   __cdecl reimpl_Orders_SelectNextSearchWaypoint(void);
static uint32_t *__cdecl reimpl_Orders_FindEscortLeader(uint32_t *term, int32_t same_squad);
static void      __cdecl reimpl_Orders_BeginOrder(uint32_t *term, int32_t *ord, int8_t speak);
static uint8_t   __cdecl reimpl_Orders_StepPathfindMove(int8_t backward, int8_t fire_on_move);
static void      __cdecl reimpl_Orders_AdvanceOrderQueue(void);
static uint8_t   __cdecl reimpl_Orders_StartMoveForward(void);
static uint8_t   __cdecl reimpl_Orders_StartMoveBackward(void);
static void      __cdecl reimpl_Orders_IdleGuardAndFace(int8_t allow_fire);
static uint8_t   __cdecl reimpl_Orders_RequestFriendlyYield(uint32_t *self, uint32_t *other);
static uint8_t   __cdecl reimpl_Orders_StartFriendlySidestep(uint32_t *self, uint32_t *other);
static void      __cdecl reimpl_Orders_FinishSidestepPhase(int32_t term);
static uint8_t   __cdecl reimpl_Orders_GetYieldPriority(int32_t term);
static void      __cdecl reimpl_Orders_ClearSidestepState(int32_t term);
static int32_t   __cdecl reimpl_Orders_ScoreSidestepTile(uint32_t *tile, uint32_t *self, uint32_t *other);
static uint8_t   __cdecl reimpl_Orders_ScanAndOverwatchFire(int8_t a1, int8_t a2, int8_t a3, int8_t a4);
static int32_t   __cdecl reimpl_Orders_ChooseIdleGuardHeading(uint32_t *term);

/* =========================================================================
 * @va 0x0041D2C0 @name Nav_UpdateTerminatorCostMap @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Nav_UpdateTerminatorCostMap(void) {
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    for (int i = 0; i < 10; ++i, t += 0x2E) {
        if ((*t & 0x80000000u) != 0) {
            int32_t add = ((*t & 0x30000000u) == 0 || (t[10] & 0x200000u) != 0) ? 0x0F : 5;
            uint32_t *cell = (uint32_t *)(uintptr_t)t[3];
            uint32_t v = *cell;
            uint32_t c = (uint32_t)add + ((v & 0x7F00u) >> 8);
            if (c > 0x7Fu) c = 0x7Fu;
            *cell = (v & 0xFFFF80FFu) | (c << 8);
        }
    }
    CALL_NAV_FLAME(1);
    CALL_NAV_DOOR(0x200u, 0x1E);
    CALL_NAV_DOOR(0x300u, 0x0F);
    CALL_NAV_UPDATE((int32_t *)G_PTR(0x0049DBA0u), 0x80u);
}
AB_WRAP_V0(0x0041D2C0u, Nav_UpdateTerminatorCostMap)

/* =========================================================================
 * @va 0x00421E40 @name Orders_ExecuteCurrentOrder @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Orders_ExecuteCurrentOrder(void) {
    uint32_t *term = (uint32_t *)G_PTR(0x0045A320u);
    uint32_t f10 = term[10];
    if ((f10 & 0x20u) != 0 &&
        ((f10 & 0x20000000u) != 0 || ((f10 & 0x2000030u) == 0x30u && (G_U32(0x00472928u) & 0x200000u) == 0))) {
        CALL_SCRIPT_GUIDED(term);
        return;
    }

    int32_t *ord;
    if ((f10 & 0x20000000u) == 0) {
        ord = (int32_t *)(uintptr_t)0x0047A9B0u + G_I32(0x0045A324u) * 0x14;
    } else {
        ord = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x0047177Cu + term[0x12] * 8u));
    }

    G_I32(0x0049D4CCu) = ord[0];
    G_U32(0x0049D480u) = (uint32_t)ord[1];
    G_U32(0x0049D484u) = (uint32_t)ord[2];
    G_U32(0x0049D488u) = (uint32_t)ord[3];

    int8_t allow_fire = (f10 & 0x4000000u) != 0 ? 1 : 0;
    int8_t is_direct_fire = 0;

    if (G_U8(0x004A27DCu) == 0 && ((((const uint8_t *)(uintptr_t)0x0047AE18u)[G_I32(0x0049D4CCu)] & 1u) != 0)) {
        return;
    }

    term[10] |= 0x10000000u;
    if ((term[10] & 0x200000u) != 0) {
        if ((term[10] & 0x100000u) == 0) {
            G_U32(0x0049D480u) = term[0x1D];
            G_U32(0x0049D484u) = term[0x1E];
            G_I32(0x0049D4CCu) = 2;
        } else {
            uint8_t ot = ((const uint8_t *)(uintptr_t)0x0047AE18u)[G_I32(0x0049D4CCu)] & 9u;
            if (ot == 1u) {
                reimpl_Orders_ClearSidestepState((int32_t)(uintptr_t)term);
            } else if (ot != 8u) {
                G_U32(0x0049D480u) = term[0x1F];
                G_U32(0x0049D484u) = term[0x20];
                G_I32(0x0049D4CCu) = 2;
            }
        }
        term[0x25] = G_U32(0x0049D480u);
        term[0x26] = G_U32(0x0049D484u);
        /* Original 0x00421FC1 computes unshifted offset (overwritten by Nav_FindPath). */
        term[0x27] = 0x00460518u + (G_U32(0x0049D484u) * G_U32(0x0046050Cu) + G_U32(0x0049D480u)) * 4u;
    }

    switch (G_I32(0x0049D4CCu)) {
    case 1:
        if ((G_U32(0x00472D3Cu) & G_U32(0x0049D480u)) == G_U32(0x0049D480u)) {
            reimpl_Orders_AdvanceOrderQueue();
        }
        /* fall through */
    default:
        if (CALL_SCRIPT_ASSIGN(term, 1) == 0) {
            if ((((uint8_t *)term)[0x2B] & 0x20u) != 0) G_U32(0x00472928u) &= 0xFFFEFFFFu;
            term[10] &= 0xEFFFFFFFu;
            reimpl_Orders_IdleGuardAndFace(allow_fire);
        }
        *term &= 0xEFF9FFFFu;
        return;

    case 2:
        break;

    case 3: {
        uint32_t ang = CALL_ATAN2((int32_t)term[2] - (int32_t)G_U32(0x0049D484u),
                                  (int32_t)G_U32(0x0049D480u) - (int32_t)term[1]);
        term[0x0D] = (ang & 0xFF0000u) >> 16;
        reimpl_Orders_AdvanceOrderQueue();
        return;
    }

    case 4:
    case 5:
    case 9:
    case 10: {
        uint32_t wid;
        if (G_I32(0x0049D4CCu) == 4) {
            is_direct_fire = 1;
            wid = term[8];
        } else if (G_I32(0x0049D4CCu) == 5) {
            is_direct_fire = 1;
            wid = term[9];
        } else if (G_I32(0x0049D4CCu) == 9) {
            is_direct_fire = 0;
            wid = *(const uint8_t *)(uintptr_t)(0x0045C7BAu + term[8] * 0x18u);
        } else {
            is_direct_fire = 0;
            wid = *(const uint8_t *)(uintptr_t)(0x0045C7BAu + term[9] * 0x18u);
        }

        int in_range = 0;
        if ((*(const uint32_t *)(uintptr_t)(0x0045C7A8u + wid * 0x18u) & 0x20u) == 0) {
            if (((term[1] ^ G_U32(0x0049D480u)) & 0xFFFF0000u) == 0 &&
                ((term[2] ^ G_U32(0x0049D484u)) & 0xFFFF0000u) == 0) {
                in_range = 1;
            }
        } else {
            if (CALL_ENT_LOS(term, (int32_t)G_U32(0x0049D480u), (int32_t)G_U32(0x0049D484u), 9u, 1) != 0) {
                if (CALL_GRID_LOS((uint32_t *)(uintptr_t)term[3],
                                  (int32_t)term[1] >> 16, (int32_t)term[2] >> 16,
                                  (int32_t)G_U32(0x0049D480u) >> 16, (int32_t)G_U32(0x0049D484u) >> 16,
                                  0x80004u, 1) != 0) {
                    *term &= 0xEFFFFFFFu;
                    uint32_t ang = CALL_ATAN2((int32_t)term[2] - (int32_t)G_U32(0x0049D484u),
                                              (int32_t)G_U32(0x0049D480u) - (int32_t)term[1]);
                    if (CALL_TURN(term, (ang & 0xFF0000u) >> 16, 8) != 0) return;
                    in_range = 1;
                } else {
                    uint32_t hit_tile = G_U32(0x0049DBA4u);
                    if ((*(uint8_t *)(uintptr_t)(hit_tile + 2u) & 8u) == 0) return;
                    if ((term[10] & 0x2000u) == 0) {
                        uint32_t *blocker = CALL_TERM_FIRST(hit_tile);
                        if (blocker != NULL &&
                            (uint8_t)CALL_VOICE_QUEUE((void *)0x00478868u, term, (uint32_t)(uintptr_t)blocker, 0, 0, 0, NULL, 0) != 0) {
                            term[10] |= 0x2000u;
                        }
                    }
                }
            }
        }

        if (in_range) {
            if (((uint8_t *)term)[0x89] != 0) return;
            uint8_t keep_firing = reimpl_Orders_ComputeWeaponTargetPoint((int32_t)wid, G_U32(0x0049D480u), G_U32(0x0049D484u));
            if ((((uint8_t *)term)[0x2A] & 2u) != 0) return;
            uint8_t fired = (G_I32(0x0049D4CCu) == 5)
                          ? CALL_WEAPON_FIRE(term, 0, is_direct_fire, 0, 0)
                          : CALL_WEAPON_FIRE(term, 1, is_direct_fire, 0, 0);
            if (fired == 0) keep_firing = 0;
            if (keep_firing != 0) return;
            reimpl_Orders_AdvanceOrderQueue();
            return;
        }
        break;
    }

    case 6:
    case 7: {
        if ((((uint8_t *)term)[2] & 2u) == 0 && CALL_CENTERED((int32_t)(uintptr_t)term) == 0) return;
        if (reimpl_Orders_StepPathfindMove(0, allow_fire) != 0) return;
        uint32_t t0 = term[3];
        uint32_t t1 = CALL_STEP_HULK(t0, G_U32(0x0049D488u));
        uint32_t *door = CALL_DOOR_BETWEEN((int32_t)t0, (int32_t)t1);
        if (door == NULL) {
            door = CALL_DOOR_ADJ(t0);
            if (door == NULL) return;
        }
        uint32_t dh = *door & 0xC0u;
        if (term[3] != door[3]) dh ^= 0x80u;
        if (CALL_TURN(term, dh, 6) != 0) return;
        if (G_I32(0x0049D4CCu) == 6) {
            if (CALL_DOOR_PASS(door, term[7], term[3]) != 0) {
                CALL_DOOR_OPEN(door, term[7]);
                reimpl_Orders_AdvanceOrderQueue();
                return;
            }
        } else {
            CALL_DOOR_CLOSE(door, term[7]);
        }
        reimpl_Orders_AdvanceOrderQueue();
        return;
    }

    case 8:
        if ((((uint8_t *)term)[2] & 2u) == 0 && CALL_CENTERED((int32_t)(uintptr_t)term) == 0) return;
        if (reimpl_Orders_StepPathfindMove(1, allow_fire) != 0) {
            *term &= 0xFFF9FFFFu;
            return;
        }
        reimpl_Orders_AdvanceOrderQueue();
        return;

    case 0x0B: {
        uint32_t *obj = (uint32_t *)(uintptr_t)0x00472740u + G_U32(0x0049D480u) * 10u;
        if ((*obj & 0xC0800100u) != 0xC0000000u) {
            reimpl_Orders_AdvanceOrderQueue();
            return;
        }
        uint32_t ox = obj[1];
        uint32_t oy = obj[2];
        G_U32(0x0049D480u) = ox;
        G_U32(0x0049D484u) = oy;
        int32_t dx = (int32_t)(ox - term[1]);
        int32_t adx = dx < 0 ? -dx : dx;
        int32_t dy = (int32_t)(term[2] - oy);
        int32_t ady = dy < 0 ? -dy : dy;
        if (adx <= 0x10000 && ady <= 0x10000 &&
            CALL_DIST2D((int32_t)(uintptr_t)term, (int32_t)(uintptr_t)obj) <= 0x10000) {
            *term &= 0xEFFFFFFFu;
            uint32_t ang = CALL_ATAN2(dy, dx);
            if (CALL_TURN(term, (ang & 0xFF0000u) >> 16, 6) != 0) return;
            CALL_OBJ_PICKUP((uint8_t *)term, obj);
            reimpl_Orders_AdvanceOrderQueue();
            return;
        }
        break;
    }

    case 0x0C: {
        if ((int32_t)term[0x0B] == -1) {
            reimpl_Orders_AdvanceOrderQueue();
            return;
        }
        int32_t dx = (int32_t)(G_U32(0x0049D480u) - term[1]);
        int32_t adx = dx < 0 ? -dx : dx;
        int32_t dy = (int32_t)(term[2] - G_U32(0x0049D484u));
        int32_t ady = dy < 0 ? -dy : dy;
        if (adx <= 0x18000 && ady <= 0x18000) {
            *term &= 0xEFFFFFFFu;
            uint32_t ang = CALL_ATAN2(dy, dx);
            if (CALL_TURN(term, (ang & 0xFF0000u) >> 16, 6) != 0) return;
            if (CALL_OBJ_DROP(term, G_U32(0x0049D480u), G_U32(0x0049D484u)) != 0) {
                reimpl_Orders_AdvanceOrderQueue();
                return;
            }
        }
        break;
    }

    case 0x0D: {
        int found = 0;
        uint32_t want_type = (G_U32(0x0049D488u) & 0xF0000u) >> 16;
        uint32_t *cached = (uint32_t *)G_PTR(0x0049D4D4u);
        uint32_t *item = NULL;
        if (cached != NULL && ((uint8_t *)cached)[0x21] == want_type) {
            found = 1;
            item = cached;
        } else {
            item = CALL_OBJ_VIS((int32_t)(uintptr_t)term, want_type);
            if (item != NULL) {
                if ((((uint8_t *)term)[0x29] & 2u) == 0 && term != (uint32_t *)G_PTR(0x0047A9A4u)) {
                    if ((uint8_t)CALL_VOICE_QUEUE((void *)0x00478CC8u, term, 0, 0, 0, 0, NULL, 0) != 0) {
                        term[10] |= 0x200u;
                    }
                }
                G_U32(0x0049D480u) = item[1];
                G_U32(0x0049D484u) = item[2];
                int32_t dx = (int32_t)(term[1] - G_U32(0x0049D480u));
                int32_t dy = (int32_t)(term[2] - G_U32(0x0049D484u));
                if (dx >= -0x20000 && dx <= 0x20000 && dy >= -0x20000 && dy <= 0x20000) {
                    *item |= 0x40000000u;
                    if (want_type != 0 ||
                        ((*(const uint8_t *)(uintptr_t)(0x0045B430u + (uint32_t)((uint8_t *)item)[0x21] * 0x1Cu)) & 4u) != 0) {
                        found = 1;
                        if (term != (uint32_t *)G_PTR(0x0047A9A4u)) {
                            CALL_VOICE_QUEUE((void *)0x00478C88u, term, 0, 0, ((uint8_t *)item)[0x21], 0, NULL, 0);
                        }
                    }
                }
            }
        }
        if (found) {
            if (ord[4] == 0x0B) {
                ord[5] = (int32_t)(((uintptr_t)item - 0x00472740u) / 0x28u);
                *item |= 0x2000u;
                if (ord[8] == 0x12) ord[8] = 0x14;
                G_SET_PTR(0x0049D4D4u, NULL);
            } else {
                G_SET_PTR(0x0049D4D4u, item);
                if (ord[4] == 0x0C) {
                    ord[5] = (int32_t)item[1];
                    ord[6] = (int32_t)item[2];
                    G_SET_PTR(0x0049D4D4u, NULL);
                }
            }
            reimpl_Orders_AdvanceOrderQueue();
            term[10] &= 0xFFFFFDFFu;
            return;
        }

        int no_unseen = ((((uint8_t *)term)[0x2B] & 0x20u) != 0 && CALL_OBJ_FIRST(0, want_type, 1) == NULL);
        int32_t dx = (int32_t)(term[1] - G_U32(0x0049D480u));
        int32_t dy = (int32_t)(term[2] - G_U32(0x0049D484u));
        if (no_unseen || (dx > -0x4000 && dx < 0x4000 && dy > -0x4000 && dy < 0x4000)) {
            term[10] &= 0xFFFFFDFFu;
            if (!no_unseen && term != (uint32_t *)G_PTR(0x0047A9A4u)) {
                void *msg = (want_type == 0) ? (void *)0x00478C48u : (void *)0x00478CA8u;
                CALL_VOICE_QUEUE(msg, term, 0, 0, want_type, 0, NULL, 0);
            }
            uint32_t *unclaimed = CALL_OBJ_NEAREST((int32_t)(uintptr_t)term, want_type);
            if (no_unseen || (((uint8_t *)term)[0x2B] & 0x20u) == 0 || unclaimed == NULL) {
                if (ord[4] == 0x0B) {
                    ord[4] = 0x14;
                    if (ord[8] == 0x0C) ord[8] = 0x14;
                    if (ord[8] == 0x12 && ord[0x0C] == 0x0C) ord[0x0C] = 0x14;
                }
                reimpl_Orders_AdvanceOrderQueue();
            } else {
                int32_t wi = reimpl_Orders_SelectNextSearchWaypoint();
                uint32_t wx = ((uint32_t *)(uintptr_t)0x004728D8u)[wi];
                if (wx == 0) {
                    G_U32(0x0049D480u) = unclaimed[1];
                    G_U32(0x0049D484u) = unclaimed[2];
                } else {
                    G_U32(0x0049D480u) = wx;
                    G_U32(0x0049D484u) = ((uint32_t *)(uintptr_t)0x004728F8u)[wi];
                }
                ord[1] = (int32_t)G_U32(0x0049D480u);
                ord[2] = (int32_t)G_U32(0x0049D484u);
            }
        }
        break;
    }

    case 0x0E: {
        if (CALL_SCRIPT_ASSIGN(term, 1) != 0) return;
        uint32_t *leader;
        if (G_U32(0x0049D480u) == 0) {
            leader = reimpl_Orders_FindEscortLeader(term, (int32_t)(G_U32(0x0049D488u) & 0x10000000u));
        } else {
            leader = (uint32_t *)(uintptr_t)ord[2];
            if ((*leader & 0x80000000u) == 0) leader = NULL;
        }
        if (leader == NULL) {
            reimpl_Orders_AdvanceOrderQueue();
            return;
        }
        G_U32(0x0049D480u) = leader[1];
        G_U32(0x0049D484u) = leader[2];
        int32_t dx = (int32_t)(leader[1] - term[1]);
        if (dx < 0) dx = -dx;
        int32_t dy = (int32_t)(leader[2] - term[2]);
        if (dy < 0) dy = -dy;
        if (dx <= 0x30000 && dy <= 0x30000 &&
            CALL_GRID_LOS((uint32_t *)(uintptr_t)term[3],
                          (int32_t)term[1] >> 16, (int32_t)term[2] >> 16,
                          (int32_t)leader[1] >> 16, (int32_t)leader[2] >> 16, 1u, 2) != 0) {
            *term &= 0xEFFFFFFFu;
            reimpl_Orders_IdleGuardAndFace(allow_fire);
            return;
        }
        break;
    }

    case 0x0F:
        term[10] ^= 0x4000000u;
        reimpl_Orders_AdvanceOrderQueue();
        return;

    case 0x10:
        term[10] ^= 0x80000000u;
        reimpl_Orders_AdvanceOrderQueue();
        return;

    case 0x11:
        CALL_SCRIPT_EV(G_U32(0x0049D480u));
        reimpl_Orders_AdvanceOrderQueue();
        return;

    case 0x12: {
        uint32_t tr = term[0x12];
        ((uint8_t *)(uintptr_t)0x0047177Au)[tr * 8u] &= (uint8_t)~G_U8(0x0049D488u);
        ((uint8_t *)(uintptr_t)0x00471779u)[tr * 8u] = (uint8_t)G_U32(0x0049D480u);
        ((uint8_t *)term)[0x84] = reimpl_Orders_GetYieldPriority((int32_t)(uintptr_t)term);
        uint32_t flags = G_U32(0x0049D488u);
        reimpl_Orders_AdvanceOrderQueue();
        if ((flags & 0x10u) != 0) CALL_SCRIPT_ASSIGN(term, 1);
        return;
    }

    case 0x13:
        ((uint8_t *)(uintptr_t)0x00471779u)[term[0x12] * 8u] = (uint8_t)G_U32(0x0049D480u);
        ((uint8_t *)term)[0x84] = reimpl_Orders_GetYieldPriority((int32_t)(uintptr_t)term);
        reimpl_Orders_AdvanceOrderQueue();
        return;

    case 0x14:
        reimpl_Orders_AdvanceOrderQueue();
        return;
    }

    if ((((uint8_t *)term)[2] & 2u) != 0 || CALL_CENTERED((int32_t)(uintptr_t)term) != 0) {
        if (reimpl_Orders_StepPathfindMove(0, allow_fire) == 0) {
            reimpl_Orders_AdvanceOrderQueue();
            return;
        }
        *term &= 0xFFF9FFFFu;
    }
}
AB_WRAP_V0(0x00421E40u, Orders_ExecuteCurrentOrder)

/* =========================================================================
 * @va 0x00422BA0 @name Orders_ComputeWeaponTargetPoint @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Orders_ComputeWeaponTargetPoint(int32_t weapon_id, uint32_t tx, uint32_t ty) {
    uint32_t wflags = *(const uint32_t *)(uintptr_t)(0x0045C7A8u + weapon_id * 0x18);
    if ((wflags & 0x20u) == 0) return 0;

    int32_t map_w = G_I32(0x0046050Cu);
    uint32_t *cell = (uint32_t *)(uintptr_t)0x00460518u + ((int32_t)ty >> 16) * map_w + ((int32_t)tx >> 16);
    uint32_t cv = *cell;
    G_U32(0x0049CE30u) = tx;
    G_U32(0x0049CE34u) = ty;

    if ((wflags & 0x200u) == 0) {
        G_U32(0x0049CE38u) = 0;
        return 0;
    }

    G_U32(0x0049CE38u) = (CALL_RAND_TRACKED(0x20u) & 0x1FFFu) + 0x7000u;
    if ((cv & 4u) == 0) {
        if ((cv & 0x20u) != 0) {
            uint32_t *obj = CALL_OBJ_FIRST((uint32_t)(uintptr_t)cell, 0, 0);
            if (obj != NULL) {
                int32_t half_h = *(const int32_t *)(uintptr_t)(0x0045B444u + (uint32_t)((uint8_t *)obj)[0x21] * 0x1Cu) >> 1;
                G_U32(0x0049CE38u) = (uint32_t)(half_h + (int32_t)obj[7]);
                G_U32(0x0049CE30u) = obj[1];
                G_U32(0x0049CE34u) = obj[2];
            }
        } else if ((cv & 8u) != 0) {
            uint32_t *door = CALL_DOOR_INTACT((int32_t)(uintptr_t)cell);
            if (door != NULL) {
                uint32_t dir = *door & 0xC0u;
                if ((uint32_t *)(uintptr_t)door[3] != cell) dir ^= 0x80u;
                switch (dir) {
                case 0x00u: G_U32(0x0049CE34u) &= 0xFFFF0000u; break;
                case 0x40u: G_U32(0x0049CE30u) |= 0x0000FFFFu; break;
                case 0x80u: G_U32(0x0049CE34u) |= 0x0000FFFFu; break;
                case 0xC0u: G_U32(0x0049CE30u) &= 0xFFFF0000u; break;
                }
            }
        }
    }
    return ((cv & 0x2Cu) != 0) ? 1 : 0;
}
AB_WRAP_R3(0x00422BA0u, Orders_ComputeWeaponTargetPoint, uint8_t, int32_t, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x00422DE0 @name Orders_SelectNextSearchWaypoint @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Orders_SelectNextSearchWaypoint(void) {
    int32_t *counts = (int32_t *)(uintptr_t)0x00472D50u;
    int32_t best_idx = 0;
    int32_t min_cnt = counts[0];
    for (int i = 1; i < 8; ++i) {
        if (counts[i] < min_cnt) {
            min_cnt = counts[i];
            best_idx = i;
        }
    }
    uint32_t *term = (uint32_t *)G_PTR(0x0045A320u);
    int32_t *wx = (int32_t *)(uintptr_t)0x004728D8u;
    int32_t *wy = (int32_t *)(uintptr_t)0x004728F8u;
    int32_t best_d = 0x7FFFFFFF;
    for (int i = 0; i < 8; ++i) {
        if (counts[i] <= min_cnt) {
            int32_t dx = wx[i] - (int32_t)term[1];
            if (dx < 0) dx = -dx;
            int32_t dy = wy[i] - (int32_t)term[2];
            if (dy < 0) dy = -dy;
            if (dx + dy < best_d) {
                best_d = dx + dy;
                best_idx = i;
            }
        }
    }
    counts[best_idx]++;
    return best_idx;
}
AB_WRAP_R0(0x00422DE0u, Orders_SelectNextSearchWaypoint, int32_t)

/* =========================================================================
 * @va 0x00422E70 @name Orders_FindEscortLeader @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Orders_FindEscortLeader(uint32_t *term, int32_t same_squad) {
    int32_t best_d = 0x7FFFFFFF;
    uint32_t best_grp = 0xFFFFFFFFu;
    uint32_t *best = NULL;
    uint32_t my_grp = ((const uint8_t *)(uintptr_t)0x00471778u)[term[0x12] * 8u];
    uint8_t my_rank = ((const uint8_t *)(uintptr_t)0x00471779u)[term[0x12] * 8u];
    uint8_t cur_rank = my_rank;

    uint32_t *u = (uint32_t *)(uintptr_t)0x00472008u;
    while (u < (uint32_t *)(uintptr_t)0x00472738u) {
        if (u != term && (*u & 0x80800000u) == 0x80000000u &&
            (same_squad == 0 || ((u[10] ^ term[10]) & 0x80000u) == 0)) {
            int32_t dx = (int32_t)(term[1] - u[1]);
            if (dx < 0) dx = -dx;
            int32_t dy = (int32_t)(term[2] - u[2]);
            if (dy < 0) dy = -dy;
            int32_t dist = (dx < dy) ? dy : dx;
            uint32_t u_grp = ((const uint8_t *)(uintptr_t)0x00471778u)[u[0x12] * 8u];
            uint8_t u_rank = ((const uint8_t *)(uintptr_t)0x00471779u)[u[0x12] * 8u];
            if (cur_rank < u_rank || (u_grp == my_grp && best_grp != my_grp && my_rank < u_rank)) {
                if (u_grp == my_grp) {
                    if (best_grp != my_grp) best_d = 0x7FFFFFFF;
                } else if (best_grp == my_grp) {
                    u += 0x2E;
                    continue;
                }
                if (cur_rank < u_rank) best_d = 0x7FFFFFFF;
                if (dist < best_d) {
                    best = u;
                    best_grp = u_grp;
                    best_d = dist;
                    cur_rank = u_rank;
                }
            }
        }
        u += 0x2E;
    }
    return best;
}
AB_WRAP_R2(0x00422E70u, Orders_FindEscortLeader, uint32_t *, uint32_t *, int32_t)

/* =========================================================================
 * @va 0x00422FB0 @name Orders_BeginOrder @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Orders_BeginOrder(uint32_t *term, int32_t *ord, int8_t speak) {
    int32_t ack = 0;
    *term &= 0xEFFFFFFFu;
    term[10] &= 0xFFFFEFFFu;
    G_I32(0x0049D4CCu) = ord[0];
    G_I32(0x0049D480u) = ord[1];
    G_I32(0x0049D484u) = ord[2];
    G_I32(0x0049D488u) = ord[3];

    uint32_t f10 = term[10];
    uint8_t step_cnt = ((f10 & 0x20u) != 0) ? 1u : 3u;
    int set_steps = 0;

    switch (ord[0]) {
    case 0:
        if (term[0x0D] == 0xFFFFFFFFu) term[10] = f10 | 0x40u;
        if ((((uint8_t *)term)[0x2B] & 0x20u) != 0) CALL_DEBUG_BREAK();
        ack = 0x25;
        break;
    case 2:
        set_steps = 1;
        break;
    case 4: case 5: case 6: case 7: case 8: case 9: case 10: case 11: case 12: case 0x11:
        step_cnt = 1;
        set_steps = 1;
        break;
    case 0x0D:
        step_cnt = 1;
        term[10] = f10 | 0x1000u;
        G_SET_PTR(0x0049D4D4u, NULL);
        set_steps = 1;
        break;
    case 0x0E: {
        uint32_t *leader = (ord[1] == 0)
                         ? reimpl_Orders_FindEscortLeader(term, ord[3] & 0x10000000)
                         : (uint32_t *)(uintptr_t)(0x00471F50u + (uint32_t)ord[1] * 0xB8u);
        ord[2] = (int32_t)(uintptr_t)leader;
        ((uint8_t *)term)[0x84] = reimpl_Orders_GetYieldPriority((int32_t)(uintptr_t)term);
        step_cnt = 1;
        set_steps = 1;
        break;
    }
    case 0x0F:
        if ((f10 & 0x4000000u) == 0) ack = 0x24;
        break;
    default:
        break;
    }

    if (set_steps) {
        uint8_t *cur = (uint8_t *)G_PTR(0x0045A320u);
        cur[0x87] = step_cnt;
        cur[0x88] = step_cnt;
        *(uint32_t *)(cur + 0x34) = 0xFFFFFFFFu;
    }

    if (term == (uint32_t *)G_PTR(0x0047A9A4u) &&
        ((((uint8_t *)term)[0x2B] & 0x20u) != 0 || G_U8(0x0045D4DCu) != 0)) {
        CALL_SCRIPT_ANNOUNCE((uint32_t)(uintptr_t)term, ord, ord, 1, 1, NULL, 0);
    }
    if (speak != 0 && ack != 0) {
        CALL_VOICE_QUEUE((void *)0x004785A8u, term, 0, 0, 0, 0, NULL, 0);
    }
}
AB_WRAP_V3(0x00422FB0u, Orders_BeginOrder, uint32_t *, int32_t *, int8_t)

/* =========================================================================
 * @va 0x00423170 @name Orders_InitAllTerminatorOrders @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Orders_InitAllTerminatorOrders(void) {
    uint8_t *t = (uint8_t *)(uintptr_t)0x00472008u;
    G_SET_PTR(0x0045A320u, t);
    G_I32(0x0045A324u) = 0;
    for (;;) {
        if ((t[3] & 0x80u) != 0) {
            int32_t *ord;
            if ((*(uint32_t *)(t + 0x28) & 0x20000000u) == 0) {
                ord = (int32_t *)(uintptr_t)0x0047A9B0u + G_I32(0x0045A324u) * 0x14;
            } else {
                ord = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x0047177Cu + *(uint32_t *)(t + 0x48) * 8u));
            }
            reimpl_Orders_BeginOrder((uint32_t *)t, ord, 0);
        }
        t += 0xB8;
        G_SET_PTR(0x0045A320u, t);
        G_I32(0x0045A324u) = G_I32(0x0045A324u) + 1;
        if (G_I32(0x0045A324u) >= 10) break;
    }
}
AB_WRAP_V0(0x00423170u, Orders_InitAllTerminatorOrders)

/* =========================================================================
 * @va 0x00423230 @name Orders_StepPathfindMove @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Orders_StepPathfindMove(int8_t backward, int8_t fire_on_move) {
    uint32_t *term = (uint32_t *)G_PTR(0x0045A320u);
    uint8_t dir = (uint8_t)(*term & 0xFFu);
    if (backward != 0) dir = (uint8_t)(dir - 0x80u);

    uint32_t dst_ent[4];
    dst_ent[0] = 0;
    dst_ent[1] = G_U32(0x0049D480u);
    dst_ent[2] = G_U32(0x0049D484u);
    int32_t map_w = G_I32(0x0046050Cu);
    dst_ent[3] = (uint32_t)(uintptr_t)((uint32_t *)(uintptr_t)0x00460518u +
                 ((int32_t)G_U32(0x0049D484u) >> 16) * map_w + ((int32_t)G_U32(0x0049D480u) >> 16));

    uint32_t src_tmp[4];
    uint32_t *src = term;
    if (CALL_CENTERED((int32_t)(uintptr_t)term) == 0 && term[0x27] == term[3]) {
        int32_t alt = (int32_t)term[4];
        if (alt == 0) alt = (int32_t)term[5];
        src_tmp[0] = *term;
        src_tmp[1] = (uint32_t)(CALL_HULK_TO_X(alt) << 16);
        src_tmp[2] = (uint32_t)(CALL_HULK_TO_Y(alt) << 16);
        src_tmp[3] = (uint32_t)alt;
        src = src_tmp;
    }

    int32_t res = CALL_NAV_FIND(dir, src, dst_ent, term + 0x24, (fire_on_move == 0) ? 1 : 0, 1, 0);
    term[0x24] = 0;
    if (term[0x27] == G_U32(0x0049D3ECu)) term[0x24] |= 0x40000u;

    switch (res) {
    case 0:
    case 5:
        return 1;
    case 1:
        break;
    case 4:
        if (CALL_CENTERED((int32_t)(uintptr_t)term) != 0) {
            *term &= 0xEFFFFFFFu;
            return 0;
        }
        break;
    default:
        return 0;
    }

    if (backward != 0) {
        reimpl_Orders_StartMoveBackward();
        return 1;
    }
    reimpl_Orders_StartMoveForward();
    return 1;
}
AB_WRAP_R2(0x00423230u, Orders_StepPathfindMove, uint8_t, int8_t, int8_t)

/* =========================================================================
 * @va 0x00423420 @name Orders_AdvanceOrderQueue @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Orders_AdvanceOrderQueue(void) {
    uint32_t *term = (uint32_t *)G_PTR(0x0045A320u);
    uint32_t f10 = term[10];
    if ((f10 & 0x200000u) != 0) {
        if ((f10 & 0x100000u) != 0) {
            reimpl_Orders_ClearSidestepState((int32_t)(uintptr_t)term);
        } else {
            reimpl_Orders_FinishSidestepPhase((int32_t)(uintptr_t)term);
        }
        return;
    }
    if ((f10 & 0x20000000u) != 0) {
        uint32_t *pp = (uint32_t *)(uintptr_t)(0x0047177Cu + term[0x12] * 8u);
        *pp += 0x10u;
        reimpl_Orders_BeginOrder(term, (int32_t *)(uintptr_t)(*pp), 1);
        *term |= 0x60000u;
        return;
    }
    int32_t idx = G_I32(0x0045A324u);
    uint32_t *q = (uint32_t *)(uintptr_t)0x0047A9B0u + idx * 0x14;
    for (int i = 0; i < 0x10; ++i) q[i] = q[i + 4];
    q[0x10] = 0;
    if (G_U32(0x0045A31Cu) != 0) CALL_TACT_REBUILD_UI();
    reimpl_Orders_BeginOrder(term, (int32_t *)q, 1);
    *term |= 0x60000u;
}
AB_WRAP_V0(0x00423420u, Orders_AdvanceOrderQueue)

/* =========================================================================
 * @va 0x00423780 @name Orders_StartMoveForward @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Orders_StartMoveForward(void) {
    uint32_t *term = (uint32_t *)G_PTR(0x0045A320u);
    *term = (*term & 0xF6FFFFFFu) | 0x10000000u;
    return 1;
}
AB_WRAP_R0(0x00423780u, Orders_StartMoveForward, uint8_t)

/* =========================================================================
 * @va 0x00423BD0 @name Orders_StartMoveBackward @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Orders_StartMoveBackward(void) {
    uint8_t *term = (uint8_t *)G_PTR(0x0045A320u);
    term[0x30] = 7;
    *(uint32_t *)term |= 0x19000000u;
    return 1;
}
AB_WRAP_R0(0x00423BD0u, Orders_StartMoveBackward, uint8_t)

/* =========================================================================
 * @va 0x00423BF0 @name Orders_IdleGuardAndFace @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Orders_IdleGuardAndFace(int8_t allow_fire) {
    uint32_t *term = (uint32_t *)G_PTR(0x0045A320u);
    if (allow_fire != 0) {
        if (reimpl_Orders_ScanAndOverwatchFire(1, 1, 1, 1) != 0) {
            CALL_TURN(term, G_U32(0x0049DB98u), 8);
            return;
        }
    }
    int32_t h = (int32_t)term[0x0D];
    if (h == -1) {
        if (term != (uint32_t *)G_PTR(0x0047A9A4u) && (term[10] & 0x60u) == 0x40u) {
            h = reimpl_Orders_ChooseIdleGuardHeading(term);
            if (h == -1) term[10] &= 0xFFFFFFBFu;
        }
    }
    if (h >= 0) CALL_TURN(term, (uint32_t)h, 4);
    if (allow_fire == 0) reimpl_Orders_ScanAndOverwatchFire(0, 0, 0, 0);
}
AB_WRAP_V1(0x00423BF0u, Orders_IdleGuardAndFace, int8_t)

/* =========================================================================
 * @va 0x00423D00 @name Orders_CheckFriendlyBlock @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Orders_CheckFriendlyBlock(uint32_t *self, uint32_t *other) {
    uint32_t of10 = other[10];
    if ((of10 & 0x8000u) != 0) return 1;
    uint32_t of0 = *other;
    if ((of0 & 0x20000000u) != 0) return 1;

    int32_t otype;
    if ((of10 & 0x20000000u) == 0) {
        otype = ((int32_t *)(uintptr_t)0x0047A9B0u)[((uint8_t *)other)[0x86] * 0x14];
    } else {
        otype = *(int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x0047177Cu + other[0x12] * 8u));
    }
    uint8_t oflags = ((const uint8_t *)(uintptr_t)0x0047AE18u)[otype];
    if ((oflags & 1u) == 0 || ((oflags & 4u) != 0 && (of0 & 0x10000000u) == 0)) {
        reimpl_Orders_RequestFriendlyYield(self, other);
        return 0;
    }

    uint32_t h1 = *self;
    if ((h1 & 0x8000000u) != 0) h1 ^= 0x80u;
    uint32_t h2 = of0;
    if ((h2 & 0x8000000u) != 0) h2 ^= 0x80u;
    int32_t da = (int32_t)((h2 & 0xFFu) - (h1 & 0xFFu));
    if (da < 0) da = -da;
    if (da > 0x80) da = 0x100 - da;
    if (da < 0x11) return 0;
    if (da < 99) return 1;
    reimpl_Orders_RequestFriendlyYield(self, other);
    return 1;
}
AB_WRAP_R2(0x00423D00u, Orders_CheckFriendlyBlock, uint8_t, uint32_t *, uint32_t *)

/* =========================================================================
 * @va 0x00423DE0 @name Orders_RequestFriendlyYield @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Orders_RequestFriendlyYield(uint32_t *self, uint32_t *other) {
    self[0x28] |= other[7];
    int32_t otype;
    if ((((uint8_t *)other)[0x2B] & 0x20u) == 0) {
        otype = ((int32_t *)(uintptr_t)0x0047A9B0u)[((uint8_t *)other)[0x86] * 0x14];
    } else {
        otype = *(int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x0047177Cu + other[0x12] * 8u));
    }
    uint8_t oflags = ((const uint8_t *)(uintptr_t)0x0047AE18u)[otype];
    if ((oflags & 1u) != 0 && (self[7] & other[0x28]) == 0 &&
        ((oflags & 4u) == 0 || (*other & 0x10000000u) != 0)) {
        uint32_t h1 = *self;
        if ((h1 & 0x8000000u) != 0) h1 ^= 0x80u;
        uint32_t h2 = other[0x24];
        if ((*other & 0x8000000u) != 0) h2 ^= 0x80u;
        int32_t da = (int32_t)((h2 & 0xFFu) - (h1 & 0xFFu));
        if (da < 0) da = -da;
        if (da > 0x80) da = 0x100 - da;
        if (da < 0x43) return 0;
    }

    self[10] |= 0x800000u;
    uint8_t ok = reimpl_Orders_StartFriendlySidestep(self, other);
    if (((self[10] & 0x20u) != 0 || (other[10] & 0x20u) != 0) && (self[10] & 0x40000u) == 0) {
        if ((((uint8_t *)other)[0x2A] & 4u) != 0 ||
            (uint8_t)CALL_VOICE_QUEUE((void *)0x00478588u, self, (uint32_t)(uintptr_t)other, 0, 0, 0, NULL, 0) != 0) {
            self[10] |= 0x40000u;
        }
    }
    return ok == 0 ? 1 : 0;
}
AB_WRAP_R2(0x00423DE0u, Orders_RequestFriendlyYield, uint8_t, uint32_t *, uint32_t *)

/* =========================================================================
 * @va 0x00423EF0 @name Orders_StartFriendlySidestep @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Orders_StartFriendlySidestep(uint32_t *self, uint32_t *other) {
    if ((other[10] & 0x20u) != 0) return 0;
    int32_t best_score = 0xFB;
    if (((uint8_t *)self)[0x84] < ((uint8_t *)other)[0x84] &&
        ((self[10] & 0x20000000u) == 0 || (self[10] & 0x200000u) == 0)) {
        return 0;
    }
    if ((other[10] & 0x300000u) == 0x200000u) return 1;

    uint32_t best_x = 0, best_y = 0;
    if (CALL_CENTERED((int32_t)(uintptr_t)other) == 0 && (CALL_RAND_TRACKED(0x21u) & 0x100u) != 0) {
        best_score = 0;
        best_x = (other[1] & 0xFFFF8000u) | 0x8000u;
        best_y = (other[2] & 0xFFFF8000u) | 0x8000u;
    }

    uint32_t oh = other[0x24];
    uint32_t sh = self[0x24];
    int32_t map_w = G_I32(0x0046050Cu);
    for (uint32_t d = 0; d < 4u; ++d) {
        uint32_t cx = (other[1] & 0xFFFF8000u) | 0x8000u;
        uint32_t cy = (other[2] & 0xFFFF8000u) | 0x8000u;
        uint32_t *cell = (uint32_t *)(uintptr_t)other[3];
        switch (d) {
        case 0: cy -= 0x10000u; cell -= map_w; break;
        case 1: cx += 0x10000u; cell += 1;     break;
        case 2: cy += 0x10000u; cell += map_w; break;
        case 3: cx -= 0x10000u; cell -= 1;     break;
        }
        int32_t sc = reimpl_Orders_ScoreSidestepTile(cell, other, self);
        if (((oh + 0x20u) & 0xC0u) == d) sc--;
        if (((sh + 0x20u) & 0xC0u) == d) sc++;
        if (sc < best_score || (sc == best_score && (CALL_RAND_TRACKED(0x22u) & 0x400u) != 0)) {
            best_score = sc;
            best_x = cx;
            best_y = cy;
        }
    }

    if (best_score < 0x33) {
        if (other[0x1F] == 0) {
            other[0x1F] = other[1];
            other[0x20] = other[2];
        }
        other[0x1D] = best_x;
        other[0x1E] = best_y;
        ((uint8_t *)other)[0x84] = ((uint8_t *)self)[0x84];
        if ((other[10] & 0x200000u) == 0) {
            other[10] |= 0x200000u;
            *other &= 0xEFFFFFFFu;
        }
        *other |= 0x60000u;
        other[10] &= 0xFFEFFFFFu;
        ((uint8_t *)other)[0x85] = 10;
        return 1;
    }
    return 0;
}
AB_WRAP_R2(0x00423EF0u, Orders_StartFriendlySidestep, uint8_t, uint32_t *, uint32_t *)

/* =========================================================================
 * @va 0x00424120 @name Orders_FinishSidestepPhase @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Orders_FinishSidestepPhase(int32_t term) {
    uint32_t f10 = *(uint32_t *)(uintptr_t)(term + 0x28);
    if ((f10 & 0x100000u) != 0) return;
    *(uint32_t *)(uintptr_t)(term + 0x28) = f10 | 0x100000u;
    int32_t otype;
    if ((f10 & 0x20000000u) == 0) {
        otype = ((int32_t *)(uintptr_t)0x0047A9B0u)[*(uint8_t *)(uintptr_t)(term + 0x86) * 0x14];
    } else {
        otype = *(int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x0047177Cu + *(uint32_t *)(uintptr_t)(term + 0x48) * 8u));
    }
    G_I32(0x0049D4CCu) = otype;
    if ((((const uint8_t *)(uintptr_t)0x0047AE18u)[otype] & 1u) != 0) {
        reimpl_Orders_ClearSidestepState(term);
    }
    *(uint8_t *)(uintptr_t)(term + 0x84) = reimpl_Orders_GetYieldPriority(term);
}
AB_WRAP_V1(0x00424120u, Orders_FinishSidestepPhase, int32_t)

/* =========================================================================
 * @va 0x004241A0 @name Orders_GetYieldPriority @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Orders_GetYieldPriority(int32_t term) {
    if ((*(uint32_t *)(uintptr_t)(term + 0x28) & 0x20000000u) == 0) {
        int32_t idx = G_I32(0x0045A324u);
        if (((int32_t *)(uintptr_t)0x0047A9B0u)[idx * 0x14] == 0x0E) {
            int32_t leader = *(int32_t *)(uintptr_t)(0x0047A9B8u + (uint32_t)idx * 0x50u);
            if (leader != 0) return *(uint8_t *)(uintptr_t)(leader + 0x84);
        }
        return 2;
    }
    uint32_t tr = *(uint32_t *)(uintptr_t)(term + 0x48);
    int32_t *ord = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x0047177Cu + tr * 8u));
    if (ord[0] == 0x0E && ord[2] != 0) return 0;
    return ((const uint8_t *)(uintptr_t)0x00471779u)[tr * 8u];
}
AB_WRAP_R1(0x004241A0u, Orders_GetYieldPriority, uint8_t, int32_t)

/* =========================================================================
 * @va 0x00424210 @name Orders_ClearSidestepState @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Orders_ClearSidestepState(int32_t term) {
    *(uint32_t *)(uintptr_t)(term + 0x74) = 0;
    *(uint32_t *)(uintptr_t)(term + 0x78) = 0;
    *(uint32_t *)(uintptr_t)(term + 0x7C) = 0;
    *(uint32_t *)(uintptr_t)(term + 0x80) = 0;
    *(uint8_t  *)(uintptr_t)(term + 0x85) = 0;
    *(uint32_t *)(uintptr_t)(term + 0x28) &= 0xFFCFFFFFu;
    *(uint8_t  *)(uintptr_t)(term + 0x84) = reimpl_Orders_GetYieldPriority(term);
}
AB_WRAP_V1(0x00424210u, Orders_ClearSidestepState, int32_t)

/* =========================================================================
 * @va 0x00424250 @name Orders_ScoreSidestepTile @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Orders_ScoreSidestepTile(uint32_t *tile, uint32_t *self, uint32_t *other) {
    if ((*tile & 0x81u) != 0) return 0xFA;
    if ((*tile & 0x10u) == 0) return 10;
    uint32_t *u = CALL_TERM_FIRST((uint32_t)(uintptr_t)tile);
    if (!u) return 10;
    int32_t score = 10;
    for (; u != NULL; u = CALL_TERM_NEXT((uint32_t)(uintptr_t)tile, (int32_t)(uintptr_t)u)) {
        if (u != self) {
            score += (u == other) ? 0xD2 : 10;
            if ((u[10] & 0x10000000u) != 0) score += 4;
            if ((u[10] & 0x100000u) != 0) score += 2;
        }
    }
    return score;
}
AB_WRAP_R3(0x00424250u, Orders_ScoreSidestepTile, int32_t, uint32_t *, uint32_t *, uint32_t *)

/* =========================================================================
 * @va 0x004242E0 @name Orders_ScanAndOverwatchFire @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Orders_ScanAndOverwatchFire(int8_t a1, int8_t a2, int8_t a3, int8_t a4) {
    uint32_t *term = (uint32_t *)G_PTR(0x0045A320u);
    uint32_t f10 = term[10];
    if ((f10 & 0x20u) != 0 &&
        (G_I32(0x0047B024u) != 6 || (f10 & 0x2000000u) == 0) &&
        (f10 & 0x30000000u) != 0x10000000u) {
        return 0;
    }
    if ((f10 & 0x20000u) != 0) return 0;

    uint32_t woff = term[8] * 0x18u;
    int has_ranged = ((*(const uint8_t *)(uintptr_t)(0x0045C7A8u + woff) & 4u) != 0 &&
                      (*(const int8_t *)(uintptr_t)(0x0045C7B6u + woff) == -1 || term[0x0E] != 0));
    int8_t use_ow = (term[8] == 1u) ? a1 : 0;
    uint8_t scan_flags = (use_ow != 0 && has_ranged) ? 0x0Cu : 4u;
    if (a4 != 0) scan_flags |= 0x20u;
    int32_t range = has_ranged ? 0xC0000 : 0x40000;

    uint32_t hit = CALL_COMBAT_FIND(term, range, scan_flags, 0x80029u, a2, a3, a3);
    if (hit != 0 && has_ranged && G_I32(0x0049E3A8u) < 0x10 && ((uint8_t *)term)[0x89] == 0) {
        CALL_WEAPON_AI_FIRE(hit, G_PTR(0x0049DB54u), term);
    }
    if (a2 != 0 && (hit & 4u) != 0) return 1;
    if (!has_ranged && (hit & 0x20u) != 0) {
        if ((term[10] & 0x220u) == 0) {
            if ((uint8_t)CALL_VOICE_QUEUE((void *)0x00478CC8u, term, 0, 0, 0, 0, NULL, 0) != 0) {
                term[10] |= 0x200u;
            }
        }
        return 0;
    }
    if (a3 != 0 && (hit & 0x28u) != 0) return 1;
    return 0;
}
AB_WRAP_R4(0x004242E0u, Orders_ScanAndOverwatchFire, uint8_t, int8_t, int8_t, int8_t, int8_t)

/* =========================================================================
 * @va 0x00426E40 @name Orders_ChooseIdleGuardHeading @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Orders_ChooseIdleGuardHeading(uint32_t *term) {
    uint8_t *p_n = (uint8_t *)(uintptr_t)term[3];
    uint8_t *p_e = p_n;
    uint8_t *p_s = p_n;
    uint8_t *p_w = p_n;
    int32_t stride = G_I32(0x0046050Cu) * 4;
    uint32_t mask = 0;
    for (int i = 5; i != 0 && mask == 0; --i) {
        p_e += 4;
        p_w -= 4;
        p_s += stride;
        p_n -= stride;
        if ((*p_n & 0x11u) != 0) mask |= 1u;
        if ((*p_e & 0x11u) != 0) mask |= 2u;
        if ((*p_s & 0x11u) != 0) mask |= 4u;
        if ((*p_w & 0x11u) != 0) mask |= 8u;
    }

    uint32_t cur_h = *term & 0xFFu;
    int32_t arc = 0x40;
    int32_t best_h = (int32_t)(uintptr_t)p_n;
    switch (mask) {
    case 0: case 15: return -1;
    case 1: arc = 0xC0; /* fall through */
    case 11: best_h = 0x80; break;
    case 2: arc = 0xC0; /* fall through */
    case 7: best_h = 0xC0; break;
    case 3: arc = 0x80; best_h = 0xA0; break;
    case 4: arc = 0xC0; /* fall through */
    case 14: best_h = 0x00; break;
    case 5: best_h = (cur_h > 0x80u) ? 0xC0 : 0x40; break;
    case 6: arc = 0x80; best_h = 0xE0; break;
    case 8: arc = 0xC0; /* fall through */
    case 13: best_h = 0x40; break;
    case 9: arc = 0x80; best_h = 0x60; break;
    case 10: best_h = (cur_h > 0x40u && cur_h < 0xC0u) ? 0x80 : 0x00; break;
    case 12: arc = 0x80; best_h = 0x20; break;
    }

    if (best_h >= 0) {
        int32_t da = (int32_t)cur_h - best_h;
        if (da < 0) da = -da;
        if (da <= (arc >> 1) - 0x1C) best_h = -1;
    }
    return best_h;
}
AB_WRAP_R1(0x00426E40u, Orders_ChooseIdleGuardHeading, int32_t, uint32_t *)

void reimpl_register_orders_ai(void) {
    AB_REG(0x0041D2C0u, Nav_UpdateTerminatorCostMap, 0);
    AB_REG(0x00421E40u, Orders_ExecuteCurrentOrder, 0);
    AB_REG(0x00422BA0u, Orders_ComputeWeaponTargetPoint, 0);
    AB_REG(0x00422DE0u, Orders_SelectNextSearchWaypoint, 0);
    AB_REG(0x00422E70u, Orders_FindEscortLeader, 1);
    AB_REG(0x00422FB0u, Orders_BeginOrder, 0);
    AB_REG(0x00423170u, Orders_InitAllTerminatorOrders, 0);
    AB_REG(0x00423230u, Orders_StepPathfindMove, 0);
    AB_REG(0x00423420u, Orders_AdvanceOrderQueue, 0);
    AB_REG(0x00423780u, Orders_StartMoveForward, 0);
    AB_REG(0x00423BD0u, Orders_StartMoveBackward, 0);
    AB_REG(0x00423BF0u, Orders_IdleGuardAndFace, 0);
    AB_REG(0x00423D00u, Orders_CheckFriendlyBlock, 0);
    AB_REG(0x00423DE0u, Orders_RequestFriendlyYield, 0);
    AB_REG(0x00423EF0u, Orders_StartFriendlySidestep, 0);
    AB_REG(0x00424120u, Orders_FinishSidestepPhase, 0);
    AB_REG(0x004241A0u, Orders_GetYieldPriority, 1);
    AB_REG(0x00424210u, Orders_ClearSidestepState, 0);
    AB_REG(0x00424250u, Orders_ScoreSidestepTile, 1);
    AB_REG(0x004242E0u, Orders_ScanAndOverwatchFire, 0);
    AB_REG(0x00426E40u, Orders_ChooseIdleGuardHeading, 1);
}
