/*
 * terminator.c - Phase 2 Batch 4B: Terminator subsystem (25/25 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"
#ifdef SH_ENHANCED
#include "enh/enh_config.h"
#endif

#include <math.h>
#include <stdint.h>
#include <stddef.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))
#define G_F64(va)  (*(const double      *)(uintptr_t)(va))

typedef void      (__cdecl *fn_void_t)(void);
typedef int32_t   (__cdecl *fn_set_hulk_ptr_t)(int32_t ent);
typedef uint8_t   (__cdecl *fn_yield_prio_t)(int32_t term);
typedef uint32_t *(__cdecl *fn_obj_alloc_t)(void);
typedef int32_t   (__cdecl *fn_obj_find_unassigned_t)(int32_t num_terms, uint32_t type);
typedef void      (__cdecl *fn_scanner_follow_t)(void *ent);
typedef void      (__cdecl *fn_script_ff_t)(int32_t track);
typedef void      (__cdecl *fn_script_assign_t)(uint32_t *term, int8_t arg2);
typedef void      (__cdecl *fn_tact_clear_order_t)(int32_t slot, int32_t idx);
typedef uint8_t   (__cdecl *fn_obj_drop_at_t)(uint32_t *obj, const void *ent, int8_t dmg);
typedef void      (__cdecl *fn_audio_stop_t)(uint32_t handle);
typedef int32_t   (__cdecl *fn_audio_play3d_t)(int32_t id, int32_t prio, uint32_t x, uint32_t y, int32_t vol, int32_t group_id);
typedef void      (__cdecl *fn_stealer_release_t)(uint32_t term);
typedef uint32_t  (__cdecl *fn_voice_queue_t)(void *msg, void *unit, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6, void *a7, uint32_t a8);
typedef void      (__cdecl *fn_script_reassign_t)(uint32_t *term, uint32_t obj_type);
typedef void      (__cdecl *fn_net_reassign_t)(void *term);
typedef void      (__cdecl *fn_obj_term_death_t)(uint32_t *term);
typedef void      (__cdecl *fn_weapon_player_fire_t)(int8_t primary, int8_t flag);
typedef void      (__cdecl *fn_stealer_kill_t)(uint32_t *stealer, uint32_t cause, int32_t arg3);
typedef void      (__cdecl *fn_stealer_reset_t)(uint32_t *stealer);
typedef uint8_t   (__cdecl *fn_grid_los_t)(uint32_t *ptr, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t mask, int32_t mode);
typedef uint32_t  (__cdecl *fn_step_hulk_ptr_t)(uint32_t ptr, uint32_t dir);
typedef int32_t   (__cdecl *fn_ca_ai_roll_t)(uint32_t *term, uint32_t stealer, uint32_t heading);
typedef int32_t   (__cdecl *fn_dist2d_t)(int32_t e1, int32_t e2);
typedef uint32_t  (__cdecl *fn_heading_t)(int32_t e1, int32_t e2);
typedef uint8_t   (__cdecl *fn_orders_overwatch_t)(int8_t a1, int8_t a2, int8_t a3, int8_t a4);
typedef void      (__cdecl *fn_ca_player_melee_t)(int8_t primary);
typedef void      (__cdecl *fn_obj_player_interact_t)(uint32_t *term);
typedef void      (__cdecl *fn_door_op_t)(uint32_t *door, uint32_t unit_id);
typedef uint8_t   (__cdecl *fn_door_can_pass_t)(uint32_t *door, uint32_t unit_id, uint32_t tile);
typedef uint32_t *(__cdecl *fn_door_between_t)(int32_t p1, int32_t p2);
typedef void      (__cdecl *fn_orders_finish_side_t)(int32_t term);
typedef void      (__cdecl *fn_orders_clear_side_t)(int32_t term);
typedef void      (__cdecl *fn_stealer_cancel_ca_t)(uint32_t *stealer);
typedef void      (__cdecl *fn_stealer_wait_t)(uint32_t *stealer, uint32_t *tile, int32_t state);
typedef void      (__cdecl *fn_stealer_set_target_t)(uint32_t *stealer, uint32_t target, int32_t arg3);
typedef void      (__cdecl *fn_stealer_swap_t)(uint32_t *s1, uint32_t *s2);
typedef int32_t   (__cdecl *fn_mul16_t)(int32_t a, int32_t b);
typedef void      (__cdecl *fn_move_project_t)(void *ent, int32_t dist);
typedef void      (__cdecl *fn_move_apply_t)(int32_t ent);
typedef void      (__cdecl *fn_move_clamp_t)(uint32_t coord, int32_t rad);
typedef void      (__cdecl *fn_ca_contact_t)(uint32_t *stealer, uint32_t *term);
typedef void      (__cdecl *fn_move_overlapped_t)(int32_t ent, int32_t rad, int32_t crad);
typedef uint8_t   (__cdecl *fn_orders_yield_t)(uint32_t *t1, uint32_t *t2);
typedef uint8_t   (__cdecl *fn_orders_fblock_t)(uint32_t *t1, uint32_t *t2);
typedef int32_t   (__cdecl *fn_flame_intensity_t)(uint8_t *tile);
typedef uint8_t   (__cdecl *fn_roll_chance128_t)(int32_t thresh);
typedef int32_t   (__cdecl *fn_stealer_layer_clear_t)(uint32_t *s, int8_t a2, uint32_t mask, uint32_t tile);
typedef uint32_t  (__cdecl *fn_rand_fast_t)(void);
typedef void      (__cdecl *fn_obj_enter_tile_t)(uint32_t unit_id, uint32_t tile);
typedef void      (__cdecl *fn_ca_engage_t)(uint32_t *term);
typedef void      (__cdecl *fn_ca_start_t)(uint32_t *term, uint32_t stealer, int8_t flag);

#define CALL_SET_HULK_PTR       ((fn_set_hulk_ptr_t)SH_FN(0x0041C6E0u))
#define CALL_YIELD_PRIO         ((fn_yield_prio_t)SH_FN(0x004241A0u))
#define CALL_OBJ_ALLOC          ((fn_obj_alloc_t)SH_FN(0x00409EE0u))
#define CALL_OBJ_FIND_UNASS     ((fn_obj_find_unassigned_t)SH_FN(0x0040A350u))
#define CALL_SCANNER_FOLLOW     ((fn_scanner_follow_t)SH_FN(0x00437AD0u))
#define CALL_CA_INIT_STUB       ((fn_void_t)SH_FN(0x00424B80u))
#define CALL_SCRIPT_FF          ((fn_script_ff_t)SH_FN(0x00425750u))
#define CALL_SCRIPT_ASSIGN      ((fn_script_assign_t)SH_FN(0x00426340u))
#define CALL_TACT_CLEAR_ORDER   ((fn_tact_clear_order_t)SH_FN(0x00403530u))
#define CALL_OBJ_DROP_AT        ((fn_obj_drop_at_t)SH_FN(0x00409D70u))
#define CALL_AUDIO_STOP         ((fn_audio_stop_t)SH_FN(0x0040ADE0u))
#define CALL_AUDIO_PLAY3D       ((fn_audio_play3d_t)SH_FN(0x0040AA50u))
#define CALL_STEALER_RELEASE    ((fn_stealer_release_t)SH_FN(0x00410E40u))
#define CALL_VOICE_QUEUE        ((fn_voice_queue_t)SH_FN(0x0041ACE0u))
#define CALL_SCRIPT_REASSIGN    ((fn_script_reassign_t)SH_FN(0x004252F0u))
#define CALL_NET_REASSIGN       ((fn_net_reassign_t)SH_FN(0x00425650u))
#define CALL_OBJ_TERM_DEATH     ((fn_obj_term_death_t)SH_FN(0x0040B8E0u))
#define CALL_STEALER_SCALE      ((fn_void_t)SH_FN(0x004105C0u))
#define CALL_NAV_TERM_COSTS     ((fn_void_t)SH_FN(0x0041D2C0u))
#define CALL_WEAPON_PLAYER_FIRE ((fn_weapon_player_fire_t)SH_FN(0x0040D260u))
#define CALL_STEALER_KILL       ((fn_stealer_kill_t)SH_FN(0x00410BE0u))
#define CALL_STEALER_RESET      ((fn_stealer_reset_t)SH_FN(0x00410E70u))
#define CALL_GRID_LOS           ((fn_grid_los_t)SH_FN(0x0041D980u))
#define CALL_STEP_HULK_PTR      ((fn_step_hulk_ptr_t)SH_FN(0x0041E200u))
#define CALL_CA_AI_ROLL         ((fn_ca_ai_roll_t)SH_FN(0x00420850u))
#define CALL_DIST2D             ((fn_dist2d_t)SH_FN(0x00420E50u))
#define CALL_HEADING            ((fn_heading_t)SH_FN(0x00420EB0u))
#define CALL_ORDERS_EXEC        ((fn_void_t)SH_FN(0x00421E40u))
#define CALL_ORDERS_OVERWATCH   ((fn_orders_overwatch_t)SH_FN(0x004242E0u))
#define CALL_CA_PLAYER_MELEE    ((fn_ca_player_melee_t)SH_FN(0x00424460u))
#define CALL_CA_END_PLAYER      ((fn_void_t)SH_FN(0x00424F70u))
#define CALL_OBJ_PLAYER_INTER   ((fn_obj_player_interact_t)SH_FN(0x004266D0u))
#define CALL_HAL_INPUT_NOP      ((fn_void_t)SH_FN(0x00427090u))
#define CALL_DOOR_OPEN          ((fn_door_op_t)SH_FN(0x004332C0u))
#define CALL_DOOR_CAN_PASS      ((fn_door_can_pass_t)SH_FN(0x00433380u))
#define CALL_DOOR_CLOSE         ((fn_door_op_t)SH_FN(0x00433630u))
#define CALL_DOOR_BETWEEN       ((fn_door_between_t)SH_FN(0x004337B0u))
#define CALL_DOOR_BETWEEN_ALT   ((fn_door_between_t)SH_FN(0x004337F0u))
#define CALL_ORDERS_FINISH_SIDE ((fn_orders_finish_side_t)SH_FN(0x00424120u))
#define CALL_ORDERS_CLEAR_SIDE  ((fn_orders_clear_side_t)SH_FN(0x00424210u))
#define CALL_STEALER_CANCEL_CA  ((fn_stealer_cancel_ca_t)SH_FN(0x00410EA0u))
#define CALL_STEALER_WAIT       ((fn_stealer_wait_t)SH_FN(0x00412070u))
#define CALL_STEALER_SET_TARGET ((fn_stealer_set_target_t)SH_FN(0x004121E0u))
#define CALL_STEALER_SWAP       ((fn_stealer_swap_t)SH_FN(0x00412EF0u))
#define CALL_MUL16              ((fn_mul16_t)SH_FN(0x00417150u))
#define CALL_MOVE_PROJECT       ((fn_move_project_t)SH_FN(0x00420EE0u))
#define CALL_MOVE_APPLY         ((fn_move_apply_t)SH_FN(0x00420F50u))
#define CALL_MOVE_CLAMP_X       ((fn_move_clamp_t)SH_FN(0x00420FA0u))
#define CALL_MOVE_CLAMP_Y       ((fn_move_clamp_t)SH_FN(0x00420FE0u))
#define CALL_CA_CONTACT         ((fn_ca_contact_t)SH_FN(0x00421AB0u))
#define CALL_MOVE_OVERLAPPED    ((fn_move_overlapped_t)SH_FN(0x00421BF0u))
#define CALL_ORDERS_YIELD       ((fn_orders_yield_t)SH_FN(0x00423DE0u))
#define CALL_ORDERS_FBLOCK      ((fn_orders_fblock_t)SH_FN(0x00423D00u))
#define CALL_FLAME_INTENSITY    ((fn_flame_intensity_t)SH_FN(0x0040C3E0u))
#define CALL_ROLL_CHANCE128     ((fn_roll_chance128_t)SH_FN(0x0040E5F0u))
#define CALL_STEALER_LAYER_CLR  ((fn_stealer_layer_clear_t)SH_FN(0x00411A00u))
#define CALL_RAND_FAST          ((fn_rand_fast_t)SH_FN(0x00429C10u))
#define CALL_OBJ_ENTER_TILE     ((fn_obj_enter_tile_t)SH_FN(0x0040A080u))
#define CALL_CA_ENGAGE          ((fn_ca_engage_t)SH_FN(0x004209B0u))
#define CALL_CA_LOAD_TIMINGS    ((fn_void_t)SH_FN(0x00424AD0u))
#define CALL_CA_START           ((fn_ca_start_t)SH_FN(0x00424FB0u))

static void      __cdecl reimpl_Term_InitRosterDefaults(void);
static int32_t  *__cdecl reimpl_Term_DeserializeCampaignEntry(uint32_t *term, int32_t *entry);
static uint32_t *__cdecl reimpl_Term_FindFirstOnTile(uint32_t tile);
static uint32_t *__cdecl reimpl_Term_FindNextOnTile(uint32_t tile, int32_t prev_term);
static uint32_t *__cdecl reimpl_Term_FindByUnitMask(uint32_t unit_mask);
static uint8_t   __cdecl reimpl_Term_AdjustHealth(uint32_t *term, int32_t dmg, uint32_t cause);
static uint8_t   __cdecl reimpl_Term_Kill(uint32_t *term, uint32_t cause);
static void      __cdecl reimpl_Term_MarkOccupiedTiles(void);
static void      __cdecl reimpl_Update_Single_Terminator(uint32_t idx, uint32_t *term);
static uint8_t   __cdecl reimpl_Term_MoveStep(uint32_t *term);
static int32_t   __cdecl reimpl_Move_StepWithCollision(uint32_t *ent, int32_t step, int32_t rad, int32_t crad, uint32_t unit_id, uint32_t block_mask, int8_t check_units, int8_t check_overwatch);
static int32_t   __cdecl reimpl_Move_CheckCornerDoorBlock(int32_t diag, int32_t adj_x, int32_t adj_y, int32_t origin);
static uint8_t   __cdecl reimpl_Term_TurnTowardHeading(uint32_t *term, uint32_t target_h, int32_t rate);
static uint8_t   __cdecl reimpl_Term_ApplyPlayerMovementInput(uint32_t input);
static void      __cdecl reimpl_Term_UpdateFirstPersonPitch(uint32_t input, int32_t term_idx);
static int32_t   __cdecl reimpl_Move_CheckTilePassable(uint32_t unit_id, uint8_t *from_tile, uint32_t *to_tile, uint32_t block_mask, int8_t check_overwatch);
static void      __cdecl reimpl_Move_OnEnterTile(uint32_t unit_id, uint8_t *from_tile, uint32_t *to_tile, int8_t mark_occ);
static void      __cdecl reimpl_Term_SetPlayerControlled(uint32_t *term);

/* =========================================================================
 * @va 0x0041F7C0 @name InitTerminators @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_InitTerminators(void) {
    G_U32(0x00472D44u) = 0;
    G_U32(0x00472D48u) = 0;
    G_U32(0x00472D4Cu) = 0;
    for (int i = 0; i < 8; ++i)   ((uint32_t *)(uintptr_t)0x00472D50u)[i] = 0;
    for (int i = 0; i < 10; ++i)  ((uint32_t *)(uintptr_t)0x0049D410u)[i] = 0;
    for (int i = 0; i < 10; ++i)  ((uint32_t *)(uintptr_t)0x0049D450u)[i] = 0;
    for (int i = 0; i < 200; ++i) ((uint32_t *)(uintptr_t)0x0047A9B0u)[i] = 0;
    for (int i = 0; i < 0x14; ++i)((uint32_t *)(uintptr_t)0x0045A328u)[i] = 0;

    G_U32(0x0045A378u) = 0;
    G_U32(0x0045A37Cu) = 0;
    G_U32(0x0045A380u) = 0;
    G_U32(0x004A4F64u) = 0;
    G_U32(0x0045A384u) = 0;
    G_U32(0x004A4F68u) = 0;
    G_U32(0x004A4F6Cu) = 0;
    G_U32(0x00472D3Cu) = 0;
    G_U32(0x00472D40u) = 0;
    G_U32(0x004A4F70u) = 0;
    G_U32(0x00472930u) = 0;
    G_U32(0x004A4F60u) = 0xFFFFFFFFu;
    G_U32(0x004A5020u) = 0xFFFFFFFFu;
    G_U32(0x00472934u) = 0;
    G_U32(0x00472938u) = 0;

    reimpl_Term_InitRosterDefaults();

    int32_t *camp = (int32_t *)(uintptr_t)0x004A2E50u;
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if (camp != NULL) {
            camp = reimpl_Term_DeserializeCampaignEntry(t, camp);
        }
        uint8_t name_id = ((uint8_t *)t)[0x32];
        const char *s = (const char *)(uintptr_t)(0x0047ACD0u + (uint32_t)name_id * 10u);
        uint32_t len = 0;
        while (s[len] != '\0') len++;
        t[0x2B] = len * 6u;
        ((uint8_t *)t)[0xB5] = *(const uint8_t *)(uintptr_t)(0x0047ADE8u + (uint32_t)name_id);
        t += 0x2E;
    }

    if (camp != NULL && (G_U8(0x00472929u) & 0x10u) != 0 && G_U32(0x004A2848u) == 0) {
        for (;;) {
            uint32_t *best = NULL;
            uint32_t *u = (uint32_t *)(uintptr_t)0x00472008u;
            while (u < (uint32_t *)(uintptr_t)0x00472738u) {
                if ((*u & 0x80000000u) != 0 && u[0x12] == 0xFFFFFFFFu && (u[10] & 0x20000000u) != 0) {
                    if (best == NULL) {
                        best = u;
                    } else {
                        if (best[8] == 8u && u[8] != 8u) best = u;
                        if (best[0x0B] == 0xFFFFFFFFu && u[0x0B] != 0xFFFFFFFFu) best = u;
                    }
                }
                u += 0x2E;
            }
            if (!best) break;
            CALL_SCRIPT_ASSIGN(best, 0);
        }
        uint8_t *tr = (uint8_t *)(uintptr_t)0x0047177Au;
        while (tr < (uint8_t *)(uintptr_t)0x004717CAu) {
            if ((*tr & 0x60u) == 0x20u) {
                CALL_SCRIPT_FF((int32_t)(uintptr_t)(tr - 2));
            }
            tr += 8;
        }
    }

    CALL_SCANNER_FOLLOW(G_PTR(0x0047A9A4u));
    reimpl_Term_MarkOccupiedTiles();
    CALL_CA_INIT_STUB();
}
AB_WRAP_V0(0x0041F7C0u, InitTerminators)

/* =========================================================================
 * @va 0x0041F9A0 @name Term_InitRosterDefaults @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Term_InitRosterDefaults(void) {
    uint8_t *script_buf = (uint8_t *)(uintptr_t)0x0046F838u;
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    uint8_t *tr = (uint8_t *)(uintptr_t)0x0047177Au;
    for (int i = 0; i < 10; ++i, t += 0x2E, tr += 8, script_buf += 800) {
        ((uint8_t *)t)[0x86] = (uint8_t)i;
        ((uint32_t *)(uintptr_t)0x00492850u)[i] = 0x780000u;
        ((uint32_t *)(uintptr_t)0x004927D0u)[i] = 0;
        if ((((uint8_t *)t)[3] & 0x80u) != 0) {
            ((uint8_t *)t)[0x32] = (uint8_t)i;
            G_I32(0x00472D44u) = G_I32(0x00472D44u) + 1;
            t[0x18] = 0x7Fu;
            CALL_SET_HULK_PTR((int32_t)(uintptr_t)t);
            uint32_t f10 = t[10];
            t[10] = f10 | 0x4000000u;
            if (i == G_I32(0x0047A98Cu)) {
                t[10] = f10 | 0x5000020u;
                G_SET_PTR(0x0047A9A4u, t);
                ((uint8_t *)t)[0x87] = 1;
                ((uint8_t *)t)[0x88] = 1;
            } else if ((G_U8(0x004A2849u) & 0x20u) != 0) {
                if ((G_U32(0x00472928u) & 0x40000000u) == 0) *t = 0;
                G_U32(0x00472928u) &= 0xFFFFFFFEu;
            }
            if ((G_U32(0x00472928u) & 1u) != 0 && (*tr & 0x40u) == 0) {
                *(uint32_t *)(tr + 2) = (uint32_t)(uintptr_t)script_buf;
                t[10] |= 0x20000000u;
                t[0x12] = (uint32_t)i;
            }
            ((uint8_t *)t)[0x84] = CALL_YIELD_PRIO((int32_t)(uintptr_t)t);
            if (t[8] != 1u && t[8] != 2u) {
                t[10] |= 0x40000000u;
            }
        }
    }
}
AB_WRAP_V0(0x0041F9A0u, Term_InitRosterDefaults)

/* =========================================================================
 * @va 0x0041FAC0 @name Term_SerializeCampaignState @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Term_SerializeCampaignState(uint32_t *out) {
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        out[0] = t[1];
        out[1] = t[2];
        ((uint8_t *)out)[9]  = (uint8_t)t[0x0E];
        ((uint8_t *)out)[10] = (uint8_t)t[0x1B];
        ((uint8_t *)out)[11] = (uint8_t)t[0x0F];
        ((uint8_t *)out)[12] = (uint8_t)t[0x1A];
        ((uint8_t *)out)[15] = ((uint8_t *)t)[0x32];
        out[6] = t[0x19];
        out[4] = t[0x14];
        ((uint8_t *)out)[14] = 0;
        ((uint8_t *)out)[13] = 0;
        uint32_t f = *t;
        if ((f & 0x80800000u) == 0x80000000u) {
            ((uint8_t *)out)[8] = 0x80u;
            if ((int32_t)t[0x0B] >= 0) {
                uint32_t oi = t[0x0B];
                ((uint8_t *)out)[13] = *(uint8_t *)(uintptr_t)(0x00472761u + oi * 0x28u);
                if ((((uint32_t *)(uintptr_t)0x00472740u)[oi * 10u] & 0x400u) != 0) {
                    ((uint8_t *)out)[14] |= 1u;
                }
            }
        } else {
            ((uint8_t *)out)[8] = ((f & 0x800000u) == 0) ? 0x40u : 0u;
        }
        t += 0x2E;
        out += 7;
    }
}

static AbSlot *s_ab_Term_SerializeCampaignState;
static void __cdecl ab_Term_SerializeCampaignState(uint32_t *out) {
    int full = 0;
    if (!ab_enter(s_ab_Term_SerializeCampaignState, &full)) {
        reimpl_Term_SerializeCampaignState(out);
        return;
    }
    ab_track_ptr(out, 0x118u);
    ab_before_orig(s_ab_Term_SerializeCampaignState, full);
    ((void (__cdecl *)(uint32_t *))0x0041FAC0u)(out);
    ab_after_orig(s_ab_Term_SerializeCampaignState, full);
    reimpl_Term_SerializeCampaignState(out);
    ab_after_reimpl(s_ab_Term_SerializeCampaignState, full, 0, 0);
}

/* =========================================================================
 * @va 0x0041FB80 @name Term_DeserializeCampaignEntry @status VERIFIED_AB
 * ========================================================================= */
static int32_t *__cdecl reimpl_Term_DeserializeCampaignEntry(uint32_t *term, int32_t *entry) {
    ((uint8_t *)term)[0x32] = ((uint8_t *)entry)[0x0F];
    term[0x19] = (uint32_t)entry[6];
    if ((G_U8(0x00472929u) & 0x10u) == 0 || G_U32(0x004A2848u) != 0) {
        return entry + 7;
    }
    if ((((uint8_t *)entry)[8] & 0x80u) == 0) {
        if ((((uint8_t *)term)[3] & 0x80u) != 0) {
            *term = 0;
            G_I32(0x00472D44u) = G_I32(0x00472D44u) - 1;
        }
        term[0x0B] = 0xFFFFFFFFu;
        ((uint8_t *)(uintptr_t)0x0047177Au)[term[0x12] * 8u] |= 0x20u;
    } else if ((((uint8_t *)entry)[8] & 0x20u) == 0) {
        term[1] = (uint32_t)(G_I32(0x00472738u) * 0x10000 + entry[0]);
        term[2] = (uint32_t)(entry[1] + G_I32(0x0047273Cu) * 0x10000);
        CALL_SET_HULK_PTR((int32_t)(uintptr_t)term);
        term[0x0E] = ((uint8_t *)entry)[9];
        term[0x1B] = ((uint8_t *)entry)[10];
        term[0x0F] = ((uint8_t *)entry)[11];
        term[0x1A] = ((uint8_t *)entry)[12];
        ((uint8_t *)(uintptr_t)0x0047177Au)[term[0x12] * 8u] |= 0x20u;
        term[0x12] = 0xFFFFFFFFu;
        uint8_t carry_type = ((uint8_t *)entry)[0x0D];
        if (carry_type == 0) {
            term[0x0B] = 0xFFFFFFFFu;
            return entry + 7;
        }
        int32_t oi = CALL_OBJ_FIND_UNASS(((uint8_t *)term)[0x86], carry_type);
        if (oi >= 0) {
            term[0x0B] = (uint32_t)oi;
            return entry + 7;
        }
        uint32_t *o = CALL_OBJ_ALLOC();
        if (o != NULL) {
            ((uint8_t *)o)[0x21] = carry_type;
            *o = 0x80000100u;
            o[7] = 0;
            ((uint8_t *)o)[0x20] = 0;
            if ((((uint8_t *)entry)[0x0E] & 1u) != 0) *o |= 0x400u;
            term[0x0B] = (uint32_t)(((uintptr_t)o - 0x00472740u) / 0x28u);
            return entry + 7;
        }
    }
    return entry + 7;
}
AB_WRAP_R2(0x0041FB80u, Term_DeserializeCampaignEntry, int32_t *, uint32_t *, int32_t *)

/* =========================================================================
 * @va 0x0041FCD0 @name Term_FindFirstOnTile @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Term_FindFirstOnTile(uint32_t tile) {
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((t[3] == tile || t[4] == tile || t[5] == tile || t[6] == tile) &&
            (*t & 0x80800000u) == 0x80000000u) {
            return t;
        }
        t += 0x2E;
    }
    return NULL;
}
AB_WRAP_R1(0x0041FCD0u, Term_FindFirstOnTile, uint32_t *, uint32_t)

/* =========================================================================
 * @va 0x0041FD10 @name Term_FindNextOnTile @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Term_FindNextOnTile(uint32_t tile, int32_t prev_term) {
    uint32_t *t = (uint32_t *)(uintptr_t)(prev_term + 0xB8);
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((t[3] == tile || t[4] == tile || t[5] == tile || t[6] == tile) &&
            (*t & 0x80800000u) == 0x80000000u) {
            return t;
        }
        t += 0x2E;
    }
    return NULL;
}
AB_WRAP_R2(0x0041FD10u, Term_FindNextOnTile, uint32_t *, uint32_t, int32_t)

/* =========================================================================
 * @va 0x0041FD60 @name Term_FindByUnitMask @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Term_FindByUnitMask(uint32_t unit_mask) {
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((t[7] & unit_mask) != 0) return t;
        t += 0x2E;
    }
    return NULL;
}
AB_WRAP_R1(0x0041FD60u, Term_FindByUnitMask, uint32_t *, uint32_t)

/* =========================================================================
 * @va 0x0041FD80 @name Term_FindStraddlingTiles @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Term_FindStraddlingTiles(int32_t p1, int32_t p2) {
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((((uint8_t *)t)[3] & 0x80u) != 0) {
            if ((int32_t)t[3] == p1 &&
                ((int32_t)t[4] == p2 || (int32_t)t[5] == p2 || (int32_t)t[6] == p2)) {
                return t;
            }
            if ((int32_t)t[3] == p2 &&
                ((int32_t)t[4] == p1 || (int32_t)t[5] == p1 || (int32_t)t[6] == p1)) {
                return t;
            }
        }
        t += 0x2E;
    }
    return NULL;
}
AB_WRAP_R2(0x0041FD80u, Term_FindStraddlingTiles, uint32_t *, int32_t, int32_t)

/* =========================================================================
 * @va 0x0041FDD0 @name Term_ApplyStealerMeleeDamage @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Term_ApplyStealerMeleeDamage(uint32_t *term, int32_t stealer) {
    int32_t dmg = ((*(int32_t *)(uintptr_t)(stealer + 0x3C) >> 3) - ((int32_t)term[0x19] >> 2)) + 2;
    if (dmg > 0) {
        reimpl_Term_AdjustHealth(term, dmg, 0);
    }
}
AB_WRAP_V2(0x0041FDD0u, Term_ApplyStealerMeleeDamage, uint32_t *, int32_t)

/* =========================================================================
 * @va 0x0041FE00 @name Term_AdjustHealth @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Term_AdjustHealth(uint32_t *term, int32_t dmg, uint32_t cause) {
    int32_t hp = (int32_t)term[0x18] - dmg;
    if (hp > 0x7F) hp = 0x7F;
    if (hp < 0) hp = 0;
    term[0x18] = (uint32_t)hp;
    if (hp != 0) return 0;
    if (cause != 0) return reimpl_Term_Kill(term, cause);
    return 0;
}
AB_WRAP_R3(0x0041FE00u, Term_AdjustHealth, uint8_t, uint32_t *, int32_t, uint32_t)

/* =========================================================================
 * @va 0x0041FE40 @name Term_Kill @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Term_Kill(uint32_t *term, uint32_t cause) {
    uint32_t f = *term;
    if ((f & 0x80000000u) == 0 || (f & 0x800000u) != 0) return 0;

    if (term == (uint32_t *)G_PTR(0x0047A9A4u)) {
        if ((G_U8(0x004A2848u) & 2u) != 0) return 0;
        CALL_AUDIO_STOP(G_U32(0x0049D47Cu));
        CALL_AUDIO_STOP(G_U32(0x0049D4D0u));
        G_U32(0x00472934u) = 0;
        G_U32(0x00472938u) = 0;
    } else if ((G_U8(0x004A2848u) & 4u) != 0) {
        return 0;
    }

    ((uint8_t *)term)[0x30] = 0;
    *term |= 0x800000u;

    uint32_t tidx = ((uint8_t *)term)[0x86];
    if ((((uint8_t *)term)[0x2B] & 0x20u) == 0) {
        int32_t slot = (int32_t)(0x0047A9B0u + tidx * 0x50u);
        CALL_TACT_CLEAR_ORDER(slot, 4);
        CALL_TACT_CLEAR_ORDER(slot, 3);
        CALL_TACT_CLEAR_ORDER(slot, 2);
        CALL_TACT_CLEAR_ORDER(slot, 1);
        CALL_TACT_CLEAR_ORDER(slot, 0);
    }

    uint32_t drop_type = 0;
    CALL_STEALER_RELEASE((uint32_t)(uintptr_t)term);
    if (term[0x0B] != 0xFFFFFFFFu) {
        uint32_t oi = term[0x0B];
        CALL_OBJ_DROP_AT((uint32_t *)(uintptr_t)0x00472740u + oi * 10u, term, 1);
        drop_type = *(uint8_t *)(uintptr_t)(0x00472761u + oi * 0x28u);
        term[0x0B] = 0xFFFFFFFFu;
    }

    void *voice_msg;
    if ((term[10] & 0x20u) == 0) {
        voice_msg = ((cause & 0x200000u) == 0) ? (void *)0x004784E8u : (void *)0x00478708u;
    } else {
        voice_msg = (void *)0x00478728u;
    }
    CALL_VOICE_QUEUE(voice_msg, term, 0, 0, 0, 0, NULL, 0);

    uint32_t *tile = (uint32_t *)(uintptr_t)term[3];
    tile[G_I32(0x0049DBB4u)] |= 0x8000000u;

    if (G_U8(0x0045D4D4u) != 0 && (((uint8_t *)term)[0x2B] & 2u) != 0) {
        CALL_NET_REASSIGN(term);
    }
    if ((((uint8_t *)term)[0x2B] & 0x20u) != 0) {
        CALL_SCRIPT_REASSIGN(term, drop_type);
    }

    uint32_t tick = G_U32(0x0047A994u);
    if ((G_U32(0x00472928u) & 0x10000u) != 0) {
        int any_a = 0, any_b = 0;
        uint32_t *u = (uint32_t *)(uintptr_t)0x00472008u;
        while (u < (uint32_t *)(uintptr_t)0x00472738u) {
            if ((*u & 0x80800000u) == 0x80000000u) {
                if ((u[10] & 0x80000u) == 0) any_a = 1;
                else any_b = 1;
            }
            u += 0x2E;
        }
        if (!any_a || !any_b) G_U32(0x00472928u) &= 0xFFFEFFFFu;
    }

    if (G_U8(0x0045D4D4u) != 0) {
        ((uint32_t *)(uintptr_t)0x0048485Cu)[tidx * 9u] |= 2u;
        ((uint32_t *)(uintptr_t)0x00484860u)[tidx * 9u] = tick;
    }
    return 1;
}
AB_WRAP_R2(0x0041FE40u, Term_Kill, uint8_t, uint32_t *, uint32_t)

/* =========================================================================
 * @va 0x004200B0 @name Term_MarkOccupiedTiles @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Term_MarkOccupiedTiles(void) {
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((((uint8_t *)t)[3] & 0x80u) != 0) {
            *(uint32_t *)(uintptr_t)t[3] |= 0x80010u;
            if (t[4] != 0) *(uint32_t *)(uintptr_t)t[4] |= 0x10u;
            if (t[5] != 0) *(uint32_t *)(uintptr_t)t[5] |= 0x10u;
            if (t[6] != 0) *(uint32_t *)(uintptr_t)t[6] |= 0x10u;
        }
        t += 0x2E;
    }
}
AB_WRAP_V0(0x004200B0u, Term_MarkOccupiedTiles)

/* =========================================================================
 * @va 0x00420100 @name Handle_Terminators @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Handle_Terminators(void) {
    if (G_U8(0x004A284Cu) != 0 && G_U8(0x004A27DCu) != 0) {
        CALL_NAV_TERM_COSTS();
    }
    G_I32(0x0045A324u) = 0;
    for (;;) {
        int32_t idx = G_I32(0x0045A324u);
        uint32_t *term = (uint32_t *)(uintptr_t)0x00472008u + idx * 0x2E;
        G_SET_PTR(0x0045A320u, term);
        if ((term[10] & 0x20u) != 0) {
            G_U32(0x0049D400u) = ((uint32_t *)(uintptr_t)0x0049D410u)[idx];
        }
        if ((*term & 0x80000000u) != 0) {
            if ((*term & 0x800000u) == 0) {
                if (term[0x1C] != 0) {
                    term[0x1C]--;
                    if (term[0x1C] == 0) term[10] &= 0xFFFFF7FFu;
                }
                if ((int32_t)term[0x10] != 0) term[0x10]--;
                if ((int32_t)term[0x10] < 10) term[10] &= 0xFFFDFFFFu;
                reimpl_Update_Single_Terminator((uint32_t)idx, term);
            } else {
                uint8_t anim = ++((uint8_t *)term)[0x30];
                if (anim > 0x0Fu) {
                    *term &= 0x7FFFFFFFu;
                    uint32_t *aux = (uint32_t *)(uintptr_t)(term[3] + (uint32_t)(G_I32(0x0049DBB4u) * 4));
                    *aux |= 0x8000000u;
                    G_I32(0x00472D44u) = G_I32(0x00472D44u) - 1;
                    G_I32(0x00472D48u) = G_I32(0x00472D48u) + 1;
                    G_SET_PTR(0x00477EF0u, term);
                    CALL_OBJ_TERM_DEATH(term);
                    CALL_STEALER_SCALE();
                }
            }
        }
        G_I32(0x0045A324u) = G_I32(0x0045A324u) + 1;
        if (G_I32(0x0045A324u) >= 10) break;
    }

    uint8_t *player = (uint8_t *)G_PTR(0x0047A9A4u);
    if (!player) {
        G_U32(0x0049BA4Cu) = 0;
    } else if (G_U32(0x0045D18Cu) == 0) {
        G_U32(0x0049BA4Cu) = 1500000u;
    } else if ((player[2] & 0x20u) != 0) {
        G_U32(0x0049BA4Cu) = 500000u;
    } else {
        G_U32(0x0049BA4Cu) = 1000000u;
    }
}
AB_WRAP_V0(0x00420100u, Handle_Terminators)

/* =========================================================================
 * @va 0x004202A0 @name Update_Single_Terminator @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Update_Single_Terminator(uint32_t idx, uint32_t *term) {
    (void)idx;
    uint32_t f = *term;
    *term = f & 0xDFFFFFFFu;
    if ((f & 0x148000u) == 0x40000u) {
        CALL_ORDERS_EXEC();
    }

    if ((*term & 0x300000u) == 0x200000u) {
        uint8_t los = 1;
        if ((*term & 0x8000u) == 0) {
            uint32_t *st = (uint32_t *)(uintptr_t)term[0x13];
            los = CALL_GRID_LOS((uint32_t *)(uintptr_t)term[3],
                                (int32_t)term[1] >> 16, (int32_t)term[2] >> 16,
                                (int32_t)st[1] >> 16, (int32_t)st[2] >> 16, 0x49u, 2);
        }
        uint32_t *st = (uint32_t *)(uintptr_t)term[0x13];
        if (los == 0 || (*st & 0x80800000u) != 0x80000000u ||
            (uint32_t *)(uintptr_t)st[7] != term ||
            CALL_DIST2D((int32_t)(uintptr_t)st, (int32_t)(uintptr_t)term) > 0x1C000 ||
            (((uint8_t *)st)[0x2C] & 0x80u) == 0) {
            if ((uint32_t *)G_PTR(0x0047A9A4u) == term) {
                CALL_CA_END_PLAYER();
                CALL_VOICE_QUEUE((void *)0x00478A28u, (void *)3, (uint32_t)(uintptr_t)term, 0, 0, 0, NULL, 0);
            }
            *term &= 0xFFCF7FFFu;
            if (term[0x13] != 0) CALL_STEALER_RESET((uint32_t *)(uintptr_t)term[0x13]);
        }
    }

    if ((*term & 0x108000u) == 0) {
        if (G_I32(0x0047A98Cu) == G_I32(0x0045A324u) && (((uint8_t *)term)[0x2B] & 8u) != 0) {
            G_U32(0x0045D6D8u) = 6u;
        }
        if ((term[10] & 0x20u) != 0) {
            reimpl_Term_ApplyPlayerMovementInput(G_U32(0x0049D400u));
            reimpl_Term_UpdateFirstPersonPitch(G_U32(0x0049D400u), ((uint8_t *)term)[0x86]);
        }
    } else {
        uint32_t h = CALL_HEADING((int32_t)(uintptr_t)term, (int32_t)term[0x13]);
        uint32_t ca_h = G_U32(0x0049D4D8u);
        if ((*term & 0x100000u) != 0) {
            if ((term[10] & 0x20u) == 0) {
                if (((uint8_t *)term)[0x33] == 0) {
                    int32_t roll = CALL_CA_AI_ROLL(term, term[0x13], h);
                    if (roll <= 0 && (((uint8_t *)term)[0x2A] & 1u) == 0 && (G_U8(0x004A2848u) & 2u) == 0) {
                        if (roll != 0) {
                            reimpl_Term_Kill(term, 0x200000u);
                            return;
                        }
                        ((uint8_t *)term)[0x33] = 10;
                    } else {
                        CALL_STEALER_KILL((uint32_t *)(uintptr_t)term[0x13], term[7], 1);
                        *term &= 0xFFCF7FFFu;
                    }
                } else {
                    ((uint8_t *)term)[0x33]--;
                    if ((term[10] & 0x10000u) != 0) {
                        CALL_STEALER_KILL((uint32_t *)(uintptr_t)term[0x13], term[7], 1);
                        *term &= 0xFFCF7FFFu;
                    }
                }
            } else {
                ca_h = h;
                if (G_U8(0x0045D4D4u) != 0) {
                    uint32_t nf = ((uint32_t *)(uintptr_t)0x0049D450u)[((uint8_t *)term)[0x86]];
                    if ((nf & 2u) != 0) CALL_STEALER_KILL((uint32_t *)(uintptr_t)term[0x13], term[7], 1);
                    if ((nf & 1u) != 0) {
                        reimpl_Term_Kill(term, 0x200000u);
                        if ((((uint8_t *)term)[0x2B] & 1u) != 0) G_U32(0x0045D6D8u) = 0x0Cu;
                    }
                    if ((nf & 4u) != 0) {
                        if ((((uint8_t *)term)[0x2B] & 1u) != 0) {
                            CALL_AUDIO_STOP(G_U32(0x0049D47Cu));
                            CALL_AUDIO_STOP(G_U32(0x0049D4D0u));
                            if ((nf & 1u) == 0) {
                                CALL_CA_END_PLAYER();
                                *term &= 0xFFCF7FFFu;
                            }
                        } else {
                            *term &= 0xFFCF7FFFu;
                        }
                    }
                }
            }
        }
        G_U32(0x0049D4D8u) = ca_h;
        if ((term[10] & 0x20u) == 0) {
            reimpl_Term_TurnTowardHeading(term, h, 8);
            if ((*term & 0x108000u) != 0) return;
        } else {
            reimpl_Term_TurnTowardHeading(term, h, 0x10);
            reimpl_Term_UpdateFirstPersonPitch(G_U32(0x0049D400u), ((uint8_t *)term)[0x86]);
        }
    }

    term[0x28] = 0;
    if ((*term & 0x10108000u) == 0x10000000u) {
        reimpl_Term_MoveStep(term);
    } else {
        *term &= 0xFFFEFFFFu;
    }

    if ((term[10] & 0x20u) != 0) {
        uint32_t inp = G_U32(0x0049D400u);
        if ((inp & 1u) != 0) {
            if ((uint32_t *)G_PTR(0x0047A9A4u) == term) CALL_HAL_INPUT_NOP();
            if ((*term & 0x100000u) == 0) CALL_WEAPON_PLAYER_FIRE(1, (inp & 0x80u) == 0);
            else if ((uint32_t *)G_PTR(0x0047A9A4u) == term) CALL_CA_PLAYER_MELEE(1);
        }
        if ((inp & 2u) != 0) {
            if ((uint32_t *)G_PTR(0x0047A9A4u) == term) CALL_HAL_INPUT_NOP();
            if ((*term & 0x100000u) == 0) CALL_WEAPON_PLAYER_FIRE(0, (inp & 0x80u) == 0);
            else if ((uint32_t *)G_PTR(0x0047A9A4u) == term) CALL_CA_PLAYER_MELEE(0);
        }
        if ((inp & 4u) != 0) {
            if ((uint32_t *)G_PTR(0x0047A9A4u) == term) CALL_HAL_INPUT_NOP();
            if ((*term & 0x108000u) == 0) {
                uint32_t t0 = term[3];
                uint32_t t1 = CALL_STEP_HULK_PTR(t0, (*term + 0x20u) & 0xC0u);
                uint32_t *door = CALL_DOOR_BETWEEN_ALT((int32_t)t0, (int32_t)t1);
                if (door == NULL || (*door & 0x800000u) != 0 || (G_U32(0x004734B8u) & 0x180u) != 0) {
                    if (term[9] == 0u || term[9] == 9u) CALL_OBJ_PLAYER_INTER(term);
                } else if ((*door & 0x3Fu) == 0) {
                    if (CALL_DOOR_CAN_PASS(door, term[7], term[3]) != 0) CALL_DOOR_OPEN(door, term[7]);
                } else {
                    CALL_DOOR_CLOSE(door, term[7]);
                }
            }
        }
    }

    f = *term;
    if ((f & 0x800000u) != 0) return;

    if ((f & 0x108000u) == 0) {
        if ((f & 0x10200000u) == 0) *term = f | 0x60000u;
        if ((*term & 0x200000u) == 0) {
            uint32_t f10 = term[10];
            if ((f10 & 0x8000u) != 0 || ((((uint8_t *)term)[0x86] + G_U32(0x0047A994u)) & 3u) == 0) {
                uint8_t fired = 0;
                if ((f10 & 0x4000000u) != 0) {
                    fired = CALL_ORDERS_OVERWATCH(1, 1, (f10 & 0x1000u) != 0, 1);
                } else if ((f10 & 0x40000000u) == 0) {
                    fired = CALL_ORDERS_OVERWATCH(0, 0, (f10 & 0x1000u) != 0, 0);
                }
                if (fired == 0) {
                    if ((term[10] & 0x8000u) != 0) {
                        *term |= 0x60000u;
                        term[10] &= 0xFFFF7FFFu;
                    }
                } else {
                    *term &= 0xEFF9FFFFu;
                    term[10] |= 0x8000u;
                    reimpl_Term_TurnTowardHeading(term, G_U32(0x0049DB98u), 8);
                }
            }
        }
    }

    uint32_t mv = *term & 0x20010000u;
    if (mv == 0) {
        ((uint8_t *)term)[0x31] = 8;
        if ((term[10] & 0x20u) == 0 && (int32_t)term[0x11] < 0x1F) term[0x11]++;
    } else if (mv == 0x20000000u) {
        term[0x11] = 0;
        ((uint8_t *)term)[0x31] = 8;
    } else if (mv == 0x10000u || mv == 0x20010000u) {
        term[0x11] = 0;
    }

    if (((int8_t *)term)[0x89] != 0) ((int8_t *)term)[0x89]--;
    if (((int8_t *)term)[0xB4] != 0) ((int8_t *)term)[0xB4]--;

    if ((int32_t)term[0x18] < 0x7F &&
        (*(uint8_t *)(uintptr_t)term[3] & 2u) == 0 &&
        (((uint8_t *)term)[0x2B] & 8u) == 0 &&
        (*term & 0x100000u) == 0 &&
        (G_U32(0x0047A994u) & 3u) == 0) {
        reimpl_Term_AdjustHealth(term, -1, 0);
    }
}
AB_WRAP_V2(0x004202A0u, Update_Single_Terminator, uint32_t, uint32_t *)

/* =========================================================================
 * @va 0x00420A70 @name Term_MoveStep @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Term_MoveStep(uint32_t *term) {
    uint32_t f10 = term[10];
    int manual = ((f10 & 0x20u) != 0 && (f10 & 0x30000000u) != 0x10000000u);
    int keep_walking = 1;
    int8_t can_ow = (f10 & 0x4000000u) != 0;
    uint8_t step_done = 0;
    uint32_t phase = ((uint8_t *)term)[0x30];
    int32_t step_dist = 0x1000;
    int32_t dist_to_wp = 0;
    uint32_t want_h;

    if (manual) {
        term[0x24] = *term;
        want_h = *term & 0xFFu;
    } else {
        CALL_ORDERS_OVERWATCH(can_ow, 0, 0, can_ow);
        if ((term[10] & 0x20u) == 0) {
            step_dist = ((const int32_t *)(uintptr_t)0x00472D70u)[phase];
        }
        dist_to_wp = CALL_DIST2D((int32_t)(uintptr_t)term, (int32_t)(uintptr_t)(term + 0x24));
        if (dist_to_wp < step_dist) step_dist = dist_to_wp;
        want_h = CALL_HEADING((int32_t)(uintptr_t)term, (int32_t)(uintptr_t)(term + 0x24));
        term[0x24] = want_h;
        if ((*term & 0x8000000u) != 0) want_h ^= 0x80u;
    }

    if ((*term & 0x1000000u) != 0) step_dist >>= 1;
    if ((((uint8_t *)term)[0x2B] & 8u) != 0) step_dist >>= 1;

    int32_t da = (int32_t)(want_h - (*term & 0xFFu));
    if (da < 0) da = -da;
    if (da > 0x80) da = 0x100 - da;

    uint8_t last_blk = ((uint8_t *)term)[0xB6];
    int sliding = (last_blk == 4u || last_blk == 7u);

    if (da < 4 || sliding) {
        int32_t slide = reimpl_Move_StepWithCollision(term, step_dist, 0x6000, 0x43E1, term[7], 1u, 1, 0);
#ifdef SH_ENHANCED
        /* Optional Enhanced SP-only toggle: disable wall-edge auto-rotation for manual player control
         * (AI squadmates keep wall-slide auto-turn; strictly off in Authentic, replays, and MP). */
        if (manual && sh_enh_enabled() && g_enh.no_auto_turn && G_U8(0x0045D4D4u) == 0) {
            if (slide == 3 || slide == 4) slide = 7;
        }
#endif
        if (slide == 3) {
            if (G_I32(0x0049D4BCu) == 4) {
                uint32_t f = *term;
                uint32_t nh = ((f & 0xFFu) + 8u) & 0xFFu;
                if (((f ^ nh) & 0xC0u) != 0) nh &= 0xC0u;
                *term = (f & 0xFFFFFF00u) | nh | 0x20000000u;
            }
        } else if (slide == 4) {
            if (G_I32(0x0049D4BCu) == 4) {
                uint32_t f = *term;
                uint32_t ref = (f & 0xFFu) - 1u;
                uint32_t nh = ((f & 0xFFu) - 8u) & 0xFFu;
                if (((ref ^ nh) & 0xC0u) != 0) nh &= 0xC0u;
                *term = (f & 0xFFFFFF00u) | nh | 0x20000000u;
            }
        } else {
            if (manual) {
                want_h = *term;
                if ((G_U8(0x0049D400u) & 0x88u) == 8u) want_h += 4u;
                if ((G_U8(0x0049D400u) & 0x90u) == 0x10u) want_h -= 4u;
                want_h &= 0xFFu;
            } else {
                want_h = CALL_HEADING((int32_t)(uintptr_t)term, (int32_t)(uintptr_t)(term + 0x24));
                if ((*term & 0x8000000u) != 0) want_h ^= 0x80u;
            }
            int32_t da2 = (int32_t)(want_h - (*term & 0xFFu));
            if (da2 < 0) da2 = -da2;
            if (da2 > 0x80) da2 = 0x100 - da2;
            if (da2 < 2) {
                if (G_I32(0x0049D3D4u) == 0 && G_I32(0x0049D4E4u) == 0) {
                    keep_walking = 0;
                    step_done = 1;
                }
            } else if ((((uint8_t *)term)[0x2A] & 0x80u) == 0) {
                reimpl_Term_TurnTowardHeading(term, want_h, 6);
            }
        }
        *(uint32_t *)(uintptr_t)term[3] |= 0x80010u;
        if (term[0x27] == term[3] && dist_to_wp < 0x2000) {
            *term |= 0x40000u;
        }
    } else {
        reimpl_Term_TurnTowardHeading(term, want_h, 6);
        G_I32(0x0049D4BCu) = 0;
    }

    ((uint8_t *)term)[0xB6] = (uint8_t)G_I32(0x0049D4BCu);
    if (G_I32(0x0049D4BCu) != 0) keep_walking = 0;

    int32_t next_phase;
    if (phase != 0 || keep_walking) {
        uint32_t f = *term;
        *term = f | 0x10000u;
        if ((f & 0x8000000u) == 0) {
            next_phase = (int32_t)phase + 1;
            if (next_phase == 8) { next_phase = 0; step_done = 1; }
        } else {
            next_phase = (int32_t)phase - 1;
            if (next_phase < 0) { next_phase = 7; step_done = 1; }
        }
    } else {
        *term &= 0xFFFEFFFFu;
        next_phase = 0;
        step_done = 1;
    }

    if (term == (uint32_t *)G_PTR(0x0047A9A4u)) {
        if ((((uint8_t *)term)[0x31] & 3u) == 0) {
            CALL_AUDIO_PLAY3D(0x0D, 10, term[1], term[2], 0x5900, 0);
        }
        if (G_I32(0x0049D4BCu) != 0) {
            CALL_AUDIO_PLAY3D(0x1D, 10, term[1], term[2], 0x6000, 0);
        }
    }

    term[0x2C] = ((const uint32_t *)(uintptr_t)0x00472D90u)[next_phase];
    ((uint8_t *)term)[0x31] = ((const uint8_t *)(uintptr_t)0x00472DB0u)[next_phase * 4];
    ((uint8_t *)term)[0x30] = (uint8_t)next_phase;

    if (step_done != 0) {
        if (G_I32(0x0049D4BCu) == 0) {
            term[10] &= 0xFF7BDCFFu;
        } else if ((term[10] & 0x300000u) == 0x200000u) {
            uint8_t rem = --((uint8_t *)term)[0x85];
            if (rem == 0) CALL_ORDERS_FINISH_SIDE((int32_t)(uintptr_t)G_PTR(0x0045A320u));
        }
        uint8_t cnt = --((uint8_t *)term)[0x87];
        if (cnt == 0) {
            ((uint8_t *)term)[0x87] = (uint8_t)term[0x22];
            uint32_t f = *term;
            *term = f | 0x40000u;
            if (manual) *term = (f & 0xEFFFFFFFu) | 0x40000u;
        }
        if (step_dist == 0) *term &= 0xEFFFFFFFu;
    }
    return step_done;
}
AB_WRAP_R1(0x00420A70u, Term_MoveStep, uint8_t, uint32_t *)

/* =========================================================================
 * @va 0x00421020 @name Move_StepWithCollision @status VERIFIED_AB
 * ========================================================================= */
static int32_t move_sqrt_dist(int32_t dx, int32_t dy) {
    int32_t sy = CALL_MUL16(dy, dy);
    int32_t sx = CALL_MUL16(dx, dx);
    double d = sqrt((double)(sy + sx) * G_F64(0x00459088u)) * G_F64(0x00459090u);
    return (int32_t)d;
}

static int32_t __cdecl reimpl_Move_StepWithCollision(
    uint32_t *ent, int32_t step, int32_t rad, int32_t crad,
    uint32_t unit_id, uint32_t block_mask, int8_t check_units, int8_t check_overwatch)
{
    G_I32(0x0049D4BCu) = 0;
    uint32_t *scratch = (uint32_t *)(uintptr_t)0x0049D3E0u;
    for (int i = 0; i < 7; ++i) scratch[i] = ent[i];

    CALL_MOVE_PROJECT(scratch, step);
    G_I32(0x0049D4C8u) = G_I32(0x0049D4E4u);
    G_I32(0x0049D3C8u) = G_I32(0x0049D3D4u);

    uint32_t *old_t0 = (uint32_t *)(uintptr_t)ent[3];
    uint32_t *old_t1 = (uint32_t *)(uintptr_t)ent[4];
    uint32_t *old_t2 = (uint32_t *)(uintptr_t)ent[5];
    uint32_t *old_t3 = (uint32_t *)(uintptr_t)ent[6];

    uint32_t h = scratch[0];
    if ((*ent & 0x8000000u) != 0) h ^= 0x80u;

    int32_t map_w = G_I32(0x0046050Cu);
    uint32_t base_tile = scratch[3];
    uint8_t is_horiz = 0;
    uint32_t *diag_fwd = NULL;
    uint32_t *diag_side = NULL;
    switch (h & 0xC0u) {
    case 0x00u:
        is_horiz = 0;
        diag_fwd  = (uint32_t *)(uintptr_t)(base_tile + (uint32_t)(map_w * -4) + 4u);
        diag_side = (uint32_t *)(uintptr_t)(base_tile + (uint32_t)(map_w * -4) - 4u);
        break;
    case 0x40u:
        is_horiz = 1;
        diag_fwd  = (uint32_t *)(uintptr_t)(base_tile + (uint32_t)(map_w * 4) + 4u);
        diag_side = (uint32_t *)(uintptr_t)(base_tile + (uint32_t)(map_w * -4) + 4u);
        break;
    case 0x80u:
        is_horiz = 0;
        diag_fwd  = (uint32_t *)(uintptr_t)(base_tile + (uint32_t)(map_w * 4) - 4u);
        diag_side = (uint32_t *)(uintptr_t)(base_tile + (uint32_t)(map_w * 4) + 4u);
        break;
    case 0xC0u:
        is_horiz = 1;
        diag_fwd  = (uint32_t *)(uintptr_t)(base_tile + (uint32_t)(map_w * -4) - 4u);
        diag_side = (uint32_t *)(uintptr_t)(base_tile + (uint32_t)(map_w * 4) - 4u);
        break;
    }

    int32_t slide_dir = 7;
    CALL_MOVE_OVERLAPPED(0x0049D3E0, rad, crad);

    uint32_t *nt1 = (uint32_t *)(uintptr_t)scratch[4];
    if (nt1 != NULL && nt1 != old_t1 && nt1 != old_t0 && nt1 != old_t2 && nt1 != old_t3) {
        int32_t blk = reimpl_Move_CheckTilePassable(unit_id, (uint8_t *)old_t0, nt1, block_mask, check_overwatch);
        if (blk != 0) {
            G_I32(0x0049D4BCu) = blk;
            CALL_MOVE_CLAMP_X(ent[1], rad);
            slide_dir = (is_horiz == 0) ? 4 : 3;
        }
    }

    uint32_t *nt2 = (uint32_t *)(uintptr_t)scratch[5];
    if (nt2 != NULL && nt2 != old_t2 && nt2 != old_t0 && nt2 != old_t1 && nt2 != old_t3) {
        int32_t blk = reimpl_Move_CheckTilePassable(unit_id, (uint8_t *)old_t0, nt2, block_mask, check_overwatch);
        if (blk != 0) {
            G_I32(0x0049D4BCu) = blk;
            CALL_MOVE_CLAMP_Y(ent[2], rad);
            slide_dir = (is_horiz == 0) ? 3 : 4;
        }
    }

    uint32_t *nt3 = (uint32_t *)(uintptr_t)scratch[6];
    if (nt3 != NULL && nt3 != old_t3 && nt3 != old_t0 && nt3 != old_t1 && nt3 != old_t2) {
        int32_t blk = reimpl_Move_CheckTilePassable(unit_id, (uint8_t *)(uintptr_t)scratch[4], nt3, block_mask, check_overwatch);
        if (blk == 0) blk = reimpl_Move_CheckTilePassable(unit_id, (uint8_t *)(uintptr_t)scratch[5], nt3, block_mask, check_overwatch);
        if (blk == 0) blk = reimpl_Move_CheckCornerDoorBlock((int32_t)(uintptr_t)nt3, (int32_t)scratch[4], (int32_t)scratch[5], (int32_t)scratch[3]);
        if (blk != 0) {
            G_I32(0x0049D4BCu) = blk;
            if (diag_fwd == nt3) {
                G_I32(0x0049D4E4u) = 0;
                G_I32(0x0049D3D4u) = 0;
                if (slide_dir == 7) {
                    uint32_t h2 = scratch[0] + 0x20u;
                    if ((*ent & 0x8000000u) != 0) h2 ^= 0x80u;
                    if ((h2 & 0xC0u) == 0 || (h2 & 0xC0u) == 0x80u) {
                        slide_dir = (is_horiz == 0) ? 4 : 3;
                    } else {
                        slide_dir = (is_horiz == 0) ? 3 : 4;
                    }
                }
            } else if (diag_side == nt3) {
                slide_dir = 3;
                if (is_horiz == 0) CALL_MOVE_CLAMP_Y(ent[2], rad);
                else               CALL_MOVE_CLAMP_X(ent[1], rad);
            } else {
                slide_dir = 4;
                if (is_horiz == 0) CALL_MOVE_CLAMP_X(ent[1], rad);
                else               CALL_MOVE_CLAMP_Y(ent[2], rad);
            }
        }
    }

    uint32_t *term_cursor = (uint32_t *)(uintptr_t)0x00472008u;
    if (check_units != 0) {
        int32_t min_d = rad + 0x6000;
        for (int i = 0; i < 7; ++i) scratch[i] = ent[i];
        CALL_MOVE_APPLY(0x0049D3E0);
        while (term_cursor < (uint32_t *)(uintptr_t)0x00472738u) {
            if (ent != term_cursor && (*term_cursor & 0x80800000u) == 0x80000000u) {
                int32_t dx = (int32_t)(term_cursor[1] - scratch[1]);
                if (dx < 0) dx = -dx;
                if (dx < min_d) {
                    int32_t dy = (int32_t)(term_cursor[2] - scratch[2]);
                    if (dy < 0) dy = -dy;
                    if (dy < min_d && move_sqrt_dist(dx, dy) < min_d) {
                        G_I32(0x0049D4E4u) = 0;
                        G_I32(0x0049D3D4u) = 0;
                        if (unit_id == 0x200000u) {
                            uint32_t *st = (uint32_t *)G_PTR(0x004A2D6Cu);
                            if ((((uint8_t *)st)[0x2D] & 4u) == 0) {
                                reimpl_Term_AdjustHealth(term_cursor, 0x0C, 0x200000u);
                                CALL_STEALER_SET_TARGET(st, (uint32_t)(uintptr_t)term_cursor, 0);
                                CALL_STEALER_WAIT(st, NULL, 6);
                            } else {
                                CALL_CA_CONTACT(st, term_cursor);
                            }
                        }
                        if ((unit_id & 0xFFC00000u) != 0 &&
                            CALL_ORDERS_YIELD((uint32_t *)G_PTR(0x0045A320u), term_cursor) != 0) {
                            uint32_t bh = CALL_HEADING((int32_t)(uintptr_t)ent, (int32_t)(uintptr_t)term_cursor);
                            int32_t rel = (int32_t)((bh ^ 0x80u) - (*ent & 0xFFu));
                            if (rel < 0) rel += 0x100;
                            slide_dir = (rel > 0x7F) ? 4 : 3;
                        }
                        G_I32(0x0049D4BCu) = 6;
                    }
                }
            }
            term_cursor += 0x2E;
        }
    }

    if (G_I32(0x0049D4BCu) != 6) {
        uint32_t layer_xor = (check_units != 0) ? 0x800000u : 0u;
        int32_t min_d = rad + 0x7000;
        for (int i = 0; i < 7; ++i) scratch[i] = ent[i];
        CALL_MOVE_APPLY(0x0049D3E0);
        uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
        while (st < (uint32_t *)(uintptr_t)0x00472000u) {
            if (ent != st && ((st[0x0B] ^ layer_xor) & 0x800000u) != 0 &&
                (*st & 0x80800000u) == 0x80000000u) {
                int32_t dx = (int32_t)(st[1] - scratch[1]);
                if (dx < 0) dx = -dx;
                if (dx < min_d) {
                    int32_t dy = (int32_t)(st[2] - scratch[2]);
                    if (dy < 0) dy = -dy;
                    if (dy < min_d && move_sqrt_dist(dx, dy) < min_d) {
                        if (unit_id == 0x200000u) {
                            uint32_t *cur_st = (uint32_t *)G_PTR(0x004A2D6Cu);
                            int32_t da = (int32_t)((*st & 0xFFu) - (*cur_st & 0xFFu));
                            if (da < 0) da = -da;
                            da = (int32_t)((uint32_t)da ^ 0x80u);
                            if (da > 0x80) da = 0x100 - da;
                            if (da < 0x1C && (*st & 0x10000000u) != 0) {
                                CALL_STEALER_SWAP(st, cur_st);
                            }
                        }
                        G_I32(0x0049D4E4u) = 0;
                        G_I32(0x0049D3D4u) = 0;
                        G_I32(0x0049D4BCu) = 5;
                    }
                }
            }
            st += 0x1A;
        }

        if (G_I32(0x0049D4BCu) != 5 && check_units != 0) {
            for (int i = 0; i < 7; ++i) scratch[i] = ent[i];
            CALL_MOVE_APPLY(0x0049D3E0);
            uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
            while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
                if (ent != o && (*o & 0x80800900u) == 0x80000800u) {
                    int32_t obj_d = *(int32_t *)(uintptr_t)(0x0045B438u + (uint32_t)((uint8_t *)o)[0x21] * 0x1Cu) + rad;
                    int32_t dx = (int32_t)(o[1] - scratch[1]);
                    if (dx < 0) dx = -dx;
                    if (dx < obj_d) {
                        int32_t dy = (int32_t)(o[2] - scratch[2]);
                        if (dy < 0) dy = -dy;
                        if (dy < obj_d && move_sqrt_dist(dx, dy) < obj_d) {
                            G_I32(0x0049D4E4u) = 0;
                            G_I32(0x0049D3D4u) = 0;
                            G_I32(0x0049D4BCu) = 7;
                            /* Original 0x00421799 passes EBP (term_cursor = 0x00472738) here. */
                            uint32_t bh = CALL_HEADING((int32_t)(uintptr_t)ent, (int32_t)(uintptr_t)term_cursor);
                            int32_t rel = (int32_t)((bh ^ 0x80u) - (*ent & 0xFFu));
                            if (rel < 0) rel += 0x100;
                            slide_dir = (rel > 0x7F) ? 4 : 3;
                        }
                    }
                }
                o += 10;
            }
        }
    }

    CALL_MOVE_APPLY((int32_t)(uintptr_t)ent);
    CALL_MOVE_OVERLAPPED((int32_t)(uintptr_t)ent, rad, crad);

    uint32_t *et1 = (uint32_t *)(uintptr_t)ent[4];
    if (et1 != NULL && et1 != old_t1 && et1 != old_t0 && et1 != old_t2 && et1 != old_t3) {
        reimpl_Move_OnEnterTile(unit_id, (uint8_t *)old_t0, et1, check_units);
    }
    uint32_t *et2 = (uint32_t *)(uintptr_t)ent[5];
    if (et2 != NULL && et2 != old_t2 && et2 != old_t0 && et2 != old_t1 && et2 != old_t3) {
        reimpl_Move_OnEnterTile(unit_id, (uint8_t *)old_t0, et2, check_units);
    }
    uint32_t *et3 = (uint32_t *)(uintptr_t)ent[6];
    if (et3 != NULL && et3 != old_t3 && et3 != old_t0 && et3 != old_t1 && et3 != old_t2) {
        reimpl_Move_OnEnterTile(unit_id, (uint8_t *)(uintptr_t)ent[4], et3, check_units);
        reimpl_Move_OnEnterTile(unit_id, (uint8_t *)(uintptr_t)ent[5], et3, check_units);
    }

    if (unit_id == 0x200000u) {
        uint32_t *cur_st = (uint32_t *)G_PTR(0x004A2D6Cu);
        if (G_I32(0x0049D4BCu) == 4 && (cur_st[0x0B] & 0x80u) != 0) {
            CALL_STEALER_CANCEL_CA(cur_st);
        }
    } else if (unit_id != 0x100000u && G_I32(0x0049D4BCu) == 0) {
        *(uint32_t *)((uint8_t *)G_PTR(0x0045A320u) + 0x28) &= 0xFF7BFFFFu;
    }
    return slide_dir;
}

static AbSlot *s_ab_Move_StepWithCollision;
static int32_t __cdecl ab_Move_StepWithCollision(
    uint32_t *ent, int32_t step, int32_t rad, int32_t crad,
    uint32_t unit_id, uint32_t block_mask, int8_t check_units, int8_t check_overwatch)
{
    int full = 0;
    if (!ab_enter(s_ab_Move_StepWithCollision, &full))
        return reimpl_Move_StepWithCollision(ent, step, rad, crad, unit_id, block_mask, check_units, check_overwatch);
    ab_before_orig(s_ab_Move_StepWithCollision, full);
    int32_t ro = ((int32_t (__cdecl *)(uint32_t *, int32_t, int32_t, int32_t, uint32_t, uint32_t, int8_t, int8_t))0x00421020u)(
        ent, step, rad, crad, unit_id, block_mask, check_units, check_overwatch);
    ab_after_orig(s_ab_Move_StepWithCollision, full);
    int32_t rr = reimpl_Move_StepWithCollision(ent, step, rad, crad, unit_id, block_mask, check_units, check_overwatch);
    ab_after_reimpl(s_ab_Move_StepWithCollision, full, (uint32_t)ro, (uint32_t)rr);
    return rr;
}

/* =========================================================================
 * @va 0x004219E0 @name Move_CheckCornerDoorBlock @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Move_CheckCornerDoorBlock(int32_t diag, int32_t adj_x, int32_t adj_y, int32_t origin) {
    int32_t aux = G_I32(0x0049DBB4u) * 4 + 3;
    if (adj_x != 0 && (*(uint8_t *)(uintptr_t)(adj_x + aux) & 3u) != 0) {
        if ((*(uint8_t *)(uintptr_t)(diag + aux) & 3u) != 0 && CALL_DOOR_BETWEEN(diag, adj_x) != NULL) return 4;
        if ((*(uint8_t *)(uintptr_t)(origin + aux) & 3u) != 0 && CALL_DOOR_BETWEEN(origin, adj_x) != NULL) return 4;
    }
    if (adj_y != 0 && (*(uint8_t *)(uintptr_t)(adj_y + aux) & 3u) != 0) {
        if ((*(uint8_t *)(uintptr_t)(diag + aux) & 3u) != 0 && CALL_DOOR_BETWEEN(diag, adj_y) != NULL) return 4;
        if ((*(uint8_t *)(uintptr_t)(origin + aux) & 3u) != 0 && CALL_DOOR_BETWEEN(origin, adj_y) != NULL) return 4;
    }
    return 0;
}
AB_WRAP_R4(0x004219E0u, Move_CheckCornerDoorBlock, int32_t, int32_t, int32_t, int32_t, int32_t)

/* =========================================================================
 * @va 0x00421DC0 @name Term_TurnTowardHeading @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Term_TurnTowardHeading(uint32_t *term, uint32_t target_h, int32_t rate) {
    uint32_t cur = *term & 0xFFu;
    int32_t diff = (int32_t)(target_h - cur);
    if (diff == 0) return 0;
    if (diff < 0) diff += 0x100;
    uint8_t turning = 1;
    if (diff > 0x40) rate *= 2;
    if (diff < 0x80) {
        if (diff < rate) turning = 0;
        else target_h = cur + (uint32_t)rate;
    } else {
        if (0x100 - diff < rate) turning = 0;
        else target_h = cur - (uint32_t)rate;
    }
    *term = (*term & 0xFFFFFF00u) | (target_h & 0xFFu) | 0x20000000u;
    return turning;
}
AB_WRAP_R3(0x00421DC0u, Term_TurnTowardHeading, uint8_t, uint32_t *, uint32_t, int32_t)

/* =========================================================================
 * @va 0x00423400 @name Term_IsCenteredInSingleTile @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Term_IsCenteredInSingleTile(int32_t ent) {
    if (*(int32_t *)(uintptr_t)(ent + 0x10) == 0 &&
        *(int32_t *)(uintptr_t)(ent + 0x14) == 0 &&
        *(int32_t *)(uintptr_t)(ent + 0x18) == 0) {
        return 1;
    }
    return 0;
}
AB_WRAP_R1(0x00423400u, Term_IsCenteredInSingleTile, uint8_t, int32_t)

/* =========================================================================
 * @va 0x00423510 @name Term_ApplyPlayerMovementInput @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Term_ApplyPlayerMovementInput(uint32_t input) {
    if ((input & 0x80u) != 0) return 0;
    uint32_t *term = (uint32_t *)G_PTR(0x0045A320u);
    if ((term[10] & 0x30000000u) == 0x10000000u) {
        if ((input & 0x78u) == 0) return 0;
        int32_t slot = (int32_t)(0x0047A9B0u + (uint32_t)G_I32(0x0045A324u) * 0x50u);
        CALL_TACT_CLEAR_ORDER(slot, 4);
        CALL_TACT_CLEAR_ORDER(slot, 3);
        CALL_TACT_CLEAR_ORDER(slot, 2);
        CALL_TACT_CLEAR_ORDER(slot, 1);
        CALL_TACT_CLEAR_ORDER(slot, 0);
        term[10] &= 0xEFFFFFFFu;
        CALL_ORDERS_CLEAR_SIDE((int32_t)(uintptr_t)term);
    }
    uint32_t h = *term;
    uint32_t f = h;
    if ((input & 0x120u) == 0x20u) {
        f = (h & 0xF6FFFFFFu) | 0x10000000u;
        term[0x0D] = 0xFFFFFFFFu;
    }
    if ((input & 0x140u) == 0x40u) {
        f |= 0x19000000u;
        term[0x0D] = 0xFFFFFFFFu;
    }
    if ((f & 0x10000000u) == 0) {
        if ((input & 8u) != 0) {
            term[0x0D] = 0xFFFFFFFFu;
            h += ((input & 0x100u) == 0) ? 8u : 2u;
        }
        if ((input & 0x10u) != 0) {
            term[0x0D] = 0xFFFFFFFFu;
            h -= ((input & 0x100u) == 0) ? 8u : 2u;
        }
    }
    *term = (f & 0xFFFFFF00u) | (h & 0xFFu);
    return 0;
}
AB_WRAP_R1(0x00423510u, Term_ApplyPlayerMovementInput, uint8_t, uint32_t)

/* =========================================================================
 * @va 0x004236B0 @name Term_UpdateFirstPersonPitch @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Term_UpdateFirstPersonPitch(uint32_t input, int32_t term_idx) {
    int32_t *pitch = (int32_t *)(uintptr_t)0x00492850u + term_idx;
    int32_t *vel   = (int32_t *)(uintptr_t)0x004927D0u + term_idx;
    if ((input & 0x100u) == 0 || (input & 0x60u) == 0) {
        if (*pitch == 0x780000) return;
        int32_t dv = 0x780000 - *pitch;
        if (dv > 0x120000) dv = 0x120000;
        *vel = dv;
    } else {
        if ((input & 0x40u) == 0) {
            if (*vel > -0x120000) *vel -= 0x20000;
        } else {
            if (*vel < 0x120000) *vel += 0x20000;
        }
    }
    int32_t np = *pitch + *vel;
    *pitch = np;
    if (np < 0x0A0000) { *pitch = 0x0A0000; *vel = 0; }
    if (*pitch > 0xE50000) { *pitch = 0xE50000; *vel = 0; }
}
AB_WRAP_V2(0x004236B0u, Term_UpdateFirstPersonPitch, uint32_t, int32_t)

/* =========================================================================
 * @va 0x004237A0 @name Move_CheckTilePassable @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Move_CheckTilePassable(
    uint32_t unit_id, uint8_t *from_tile, uint32_t *to_tile, uint32_t block_mask, int8_t check_overwatch)
{
    uint32_t hit = *to_tile & block_mask;
    if (hit != 0) {
        if (unit_id != 0x200000u || (block_mask & 0x800004u) == 0) return 4;
        uint32_t *cur_st = (uint32_t *)G_PTR(0x004A2D6Cu);
        if ((hit & 4u) != 0) {
            CALL_STEALER_WAIT(cur_st, to_tile, 1);
            return 5;
        }
        if ((hit & 0x800000u) == 0) return 4;
        if (CALL_STEALER_LAYER_CLR(NULL, 1, 0x800000u, (uint32_t)(uintptr_t)to_tile) == 0 ||
            (*to_tile & 0x42u) != 0) {
            CALL_STEALER_WAIT(cur_st, to_tile, 9);
            return 5;
        }
        if ((*to_tile & 0x10u) != 0) {
            if ((G_U8(0x0047A994u) & 0x1Fu) == 0) {
                uint32_t *t = reimpl_Term_FindFirstOnTile((uint32_t)(uintptr_t)to_tile);
                if (t != NULL) {
                    int32_t sfx = ((CALL_RAND_FAST() & 0x80u) != 0) ? 0x1F : 0x1E;
                    CALL_AUDIO_PLAY3D(sfx, 0x12, cur_st[1], cur_st[2], 0x7200, (int32_t)(uintptr_t)cur_st);
                    reimpl_Term_AdjustHealth(t, ((int32_t)cur_st[0x0F] >> 2) + 0x10, 0x200000u);
                }
            }
            return 6;
        }
    }

    int32_t aux = G_I32(0x0049DBB4u) * 4 + 3;
    if (unit_id == 0x200000u) {
        uint32_t *cur_st = (uint32_t *)G_PTR(0x004A2D6Cu);
        if (check_overwatch != 0 &&
            (*((uint8_t *)to_tile + aux) & 0x40u) != 0 &&
            CALL_ROLL_CHANCE128((int32_t)cur_st[0x0F]) == 0) {
            CALL_STEALER_WAIT(cur_st, to_tile, 3);
            return 9;
        }
        if ((*((uint8_t *)to_tile + aux) & 0x10u) != 0 && (from_tile[aux] & 0x10u) == 0) {
            CALL_STEALER_WAIT(cur_st, to_tile, 4);
            return 9;
        }
    } else if ((unit_id & 0xFFC00000u) != 0 && (*to_tile & 0x10u) != 0) {
        uint32_t *self = reimpl_Term_FindByUnitMask(unit_id);
        if ((self[10] & 0x20u) == 0) {
            for (uint32_t *other = reimpl_Term_FindFirstOnTile((uint32_t)(uintptr_t)to_tile);
                 self != NULL && other != NULL;
                 other = reimpl_Term_FindNextOnTile((uint32_t)(uintptr_t)to_tile, (int32_t)(uintptr_t)other)) {
                if (CALL_ORDERS_FBLOCK(self, other) != 0) return 6;
            }
        }
    }

    if ((*to_tile & 0x0Au) == 0) return 0;

    if ((*from_tile & 8u) != 0 && (*to_tile & 8u) != 0) {
        uint32_t *door = CALL_DOOR_BETWEEN((int32_t)(uintptr_t)from_tile, (int32_t)(uintptr_t)to_tile);
        if (door != NULL && CALL_DOOR_CAN_PASS(door, unit_id, (uint32_t)(uintptr_t)from_tile) == 0) {
            return 3;
        }
    }

    if ((*to_tile & 2u) != 0) {
        if (unit_id == 0x200000u) {
            uint32_t *cur_st = (uint32_t *)G_PTR(0x004A2D6Cu);
            if ((*from_tile & 2u) == 0 &&
                CALL_FLAME_INTENSITY((uint8_t *)to_tile) > 9 &&
                (((uint8_t *)cur_st)[0x2F] & 8u) == 0) {
                CALL_STEALER_WAIT(cur_st, to_tile, 10);
                return 8;
            }
        } else {
            if (unit_id == 0x100000u) return 8;
            uint32_t *t = reimpl_Term_FindByUnitMask(unit_id);
            if (t != NULL && (((uint8_t *)t)[0x28] & 0x20u) == 0 &&
                (*from_tile & 2u) == 0 && (G_U8(0x00472928u) & 8u) == 0 &&
                CALL_FLAME_INTENSITY((uint8_t *)to_tile) > 5) {
                return 8;
            }
        }
    }
    return 0;
}
AB_WRAP_R5(0x004237A0u, Move_CheckTilePassable, int32_t, uint32_t, uint8_t *, uint32_t *, uint32_t, int8_t)

/* =========================================================================
 * @va 0x00423AA0 @name Move_OnEnterTile @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Move_OnEnterTile(uint32_t unit_id, uint8_t *from_tile, uint32_t *to_tile, int8_t mark_occ) {
    if (mark_occ != 0) {
        if (unit_id == 0x100000u) {
            *to_tile |= 0x20u;
        } else if (unit_id == 0x200000u) {
            *to_tile |= 4u;
        } else {
            *to_tile |= 0x10u;
            if ((*((uint8_t *)to_tile + G_I32(0x0049DBB4u) * 4 + 3) & 8u) != 0) {
                uint32_t *t = reimpl_Term_FindByUnitMask(unit_id);
                CALL_VOICE_QUEUE((void *)0x00478CE8u, t, 0, 0, 0, 0, NULL, 0);
            }
        }
    }
    if ((*to_tile & 0x2Au) != 0) {
        if ((*from_tile & 8u) != 0 && (*to_tile & 8u) != 0) {
            uint32_t *door = CALL_DOOR_BETWEEN((int32_t)(uintptr_t)from_tile, (int32_t)(uintptr_t)to_tile);
            if (door != NULL) CALL_DOOR_OPEN(door, unit_id);
        }
        if ((*to_tile & 0x20u) != 0) {
            CALL_OBJ_ENTER_TILE(unit_id, (uint32_t)(uintptr_t)to_tile);
        }
        if ((*to_tile & 2u) != 0 && (unit_id & 0x100000u) == 0 && (*from_tile & 2u) == 0) {
            if ((unit_id & 0x200000u) == 0) {
                uint32_t *t = reimpl_Term_FindByUnitMask(unit_id);
                if (t != NULL) {
                    reimpl_Term_AdjustHealth(t, CALL_FLAME_INTENSITY((uint8_t *)to_tile), 0x100000u);
                }
            } else {
                int32_t fl = CALL_FLAME_INTENSITY((uint8_t *)to_tile);
                if (CALL_ROLL_CHANCE128(fl * 4 + 0x20) != 0) {
                    CALL_STEALER_KILL((uint32_t *)G_PTR(0x004A2D6Cu), 0x100000u, 0);
                    return;
                }
            }
        }
    }
}
AB_WRAP_V4(0x00423AA0u, Move_OnEnterTile, uint32_t, uint8_t *, uint32_t *, int8_t)

/* =========================================================================
 * @va 0x00426C80 @name Term_SwitchToFirstAlive @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Term_SwitchToFirstAlive(void) {
    if ((G_U8(0x00472929u) & 0x40u) == 0) return 0;
    if ((G_U8(0x0047292Bu) & 0x80u) != 0) return 0;
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((*t & 0x80800000u) == 0x80000000u) {
            reimpl_Term_SetPlayerControlled(t);
            return 1;
        }
        t += 0x2E;
    }
    return 0;
}
AB_WRAP_R0(0x00426C80u, Term_SwitchToFirstAlive, uint8_t)

/* =========================================================================
 * @va 0x00426CD0 @name Term_SetPlayerControlled @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Term_SetPlayerControlled(uint32_t *term) {
    uint32_t *old = (uint32_t *)G_PTR(0x0047A9A4u);
    if (old == term) return;

    CALL_HAL_INPUT_NOP();
    if (old != NULL) {
        if (G_U8(0x0045D4D4u) == 0) old[10] &= 0xFCFFFFDFu;
        else                         old[10] &= 0xFEFFFFFFu;
        *(uint32_t *)G_PTR(0x0047A9A4u) &= 0xEFFFFFFFu;
        if ((((uint8_t *)old)[2] & 0x20u) != 0) {
            CALL_CA_END_PLAYER();
            G_U32(0x00472934u) = 0;
            G_U32(0x00472938u) = 0;
            CALL_AUDIO_STOP(G_U32(0x0049D4D0u));
            CALL_AUDIO_STOP(G_U32(0x0049D47Cu));
        }
    }

    G_SET_PTR(0x0047A9A4u, term);
    if (term == NULL) {
        G_U32(0x0047A98Cu) = 0xFFFFFFFFu;
    } else {
        if (G_U8(0x0045D4D4u) == 0) {
            term[10] |= 0x1000020u;
            if ((G_U8(0x00472929u) & 0x40u) != 0) {
                uint32_t *prev_cmd = (uint32_t *)G_PTR(0x0047A9A8u);
                if (prev_cmd != NULL) prev_cmd[10] &= 0xFDFFFFFFu;
                G_SET_PTR(0x0047A9A8u, term);
                term[10] |= 0x2000000u;
            }
        } else {
            uint32_t f10 = term[10];
            term[10] = f10 | 0x1000000u;
            if ((uint32_t *)G_PTR(0x0047A9A8u) == term) term[10] = f10 | 0x3000000u;
        }
        G_U32(0x0047A98Cu) = ((uint8_t *)term)[0x86];
        ((uint8_t *)term)[0x87] = 1;
        ((uint8_t *)term)[0x88] = 1;
        CALL_CA_LOAD_TIMINGS();
        uint32_t f = *term;
        *term = (f & 0xFFCFFFFFu) | 0x60000u;
        if ((f & 0x200000u) != 0) {
            CALL_CA_START(term, term[0x13], 1);
            if ((f & 0x108000u) != 0) CALL_CA_ENGAGE(term);
        }
        CALL_SCANNER_FOLLOW(term);
    }
    G_U32(0x0049BA58u) = 1000000u;
}
AB_WRAP_V1(0x00426CD0u, Term_SetPlayerControlled, uint32_t *)

void reimpl_register_terminator(void) {
    AB_REG(0x0041F7C0u, InitTerminators, 0);
    AB_REG(0x0041F9A0u, Term_InitRosterDefaults, 0);
    AB_REG(0x0041FAC0u, Term_SerializeCampaignState, 1);
    AB_REG(0x0041FB80u, Term_DeserializeCampaignEntry, 0);
    AB_REG(0x0041FCD0u, Term_FindFirstOnTile, 1);
    AB_REG(0x0041FD10u, Term_FindNextOnTile, 1);
    AB_REG(0x0041FD60u, Term_FindByUnitMask, 1);
    AB_REG(0x0041FD80u, Term_FindStraddlingTiles, 1);
    AB_REG(0x0041FDD0u, Term_ApplyStealerMeleeDamage, 0);
    AB_REG(0x0041FE00u, Term_AdjustHealth, 0);
    AB_REG(0x0041FE40u, Term_Kill, 0);
    AB_REG(0x004200B0u, Term_MarkOccupiedTiles, 0);
    AB_REG(0x00420100u, Handle_Terminators, 0);
    AB_REG(0x004202A0u, Update_Single_Terminator, 0);
    AB_REG(0x00420A70u, Term_MoveStep, 0);
    AB_REG(0x00421020u, Move_StepWithCollision, 0);
    AB_REG(0x004219E0u, Move_CheckCornerDoorBlock, 1);
    AB_REG(0x00421DC0u, Term_TurnTowardHeading, 0);
    AB_REG(0x00423400u, Term_IsCenteredInSingleTile, 1);
    AB_REG(0x00423510u, Term_ApplyPlayerMovementInput, 0);
    AB_REG(0x004236B0u, Term_UpdateFirstPersonPitch, 0);
    AB_REG(0x004237A0u, Move_CheckTilePassable, 0);
    AB_REG(0x00423AA0u, Move_OnEnterTile, 0);
    AB_REG(0x00426C80u, Term_SwitchToFirstAlive, 0);
    AB_REG(0x00426CD0u, Term_SetPlayerControlled, 0);
}
