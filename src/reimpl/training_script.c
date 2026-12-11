/*
 * training_script.c - Phase 2 Batch 5B: TrainingScript subsystem (10/10 functions).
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
typedef void      (__cdecl *fn_orders_begin_t)(uint32_t *term, int32_t *ord, int8_t speak);
typedef void      (__cdecl *fn_net_reassign_t)(void *term);
typedef uint8_t   (__cdecl *fn_yield_prio_t)(int32_t term);
typedef uint32_t  (__cdecl *fn_voice_queue_t)(void *msg, void *unit, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6, void *a7, uint32_t a8);
typedef int32_t   (__cdecl *fn_set_hulk_ptr_t)(int32_t ent);
typedef void      (__cdecl *fn_tact_clear_t)(int32_t slot, int32_t idx);
typedef uint32_t *(__cdecl *fn_obj_first_t)(uint32_t tile, uint32_t type, int8_t unseen);
typedef uint32_t *(__cdecl *fn_obj_nearest_t)(int32_t ent, uint32_t type);
typedef uint32_t  (__cdecl *fn_step_hulk_t)(uint32_t ptr, uint32_t dir);
typedef uint8_t   (__cdecl *fn_weapon_target_t)(int32_t wid, uint32_t tx, uint32_t ty);
typedef int32_t   (__cdecl *fn_select_search_t)(void);
typedef uint32_t *(__cdecl *fn_find_escort_t)(uint32_t *term, int32_t same_squad);
typedef uint32_t *(__cdecl *fn_door_at_t)(int32_t tile);

#define CALL_DEBUG_BREAK    ((fn_void_t)SH_FN(0x00419D80u))
#define CALL_ORDERS_BEGIN   ((fn_orders_begin_t)SH_FN(0x00422FB0u))
#define CALL_NET_REASSIGN   ((fn_net_reassign_t)SH_FN(0x00425650u))
#define CALL_YIELD_PRIO     ((fn_yield_prio_t)SH_FN(0x004241A0u))
#define CALL_VOICE_QUEUE    ((fn_voice_queue_t)SH_FN(0x0041ACE0u))
#define CALL_SET_HULK_PTR   ((fn_set_hulk_ptr_t)SH_FN(0x0041C6E0u))
#define CALL_TACT_REBUILD   ((fn_void_t)SH_FN(0x00402B20u))
#define CALL_TACT_CLEAR     ((fn_tact_clear_t)SH_FN(0x00403530u))
#define CALL_OBJ_FIRST      ((fn_obj_first_t)SH_FN(0x00409F00u))
#define CALL_OBJ_NEAREST    ((fn_obj_nearest_t)SH_FN(0x0040A000u))
#define CALL_STEP_HULK      ((fn_step_hulk_t)SH_FN(0x0041E200u))
#define CALL_WEAPON_TARGET  ((fn_weapon_target_t)SH_FN(0x00422BA0u))
#define CALL_SELECT_SEARCH  ((fn_select_search_t)SH_FN(0x00422DE0u))
#define CALL_FIND_ESCORT    ((fn_find_escort_t)SH_FN(0x00422E70u))
#define CALL_DOOR_AT        ((fn_door_at_t)SH_FN(0x00433720u))

static void     __cdecl reimpl_Script_DeactivateTrack(int32_t track_idx);
static void     __cdecl reimpl_Script_SetMissionEventFlags(uint32_t flags);
static void     __cdecl reimpl_Script_FastForwardInactiveTrack(int32_t track_ptr);
static int32_t *__cdecl reimpl_Script_RewindToMovableOrder(int32_t *ord);
static uint8_t  __cdecl reimpl_Script_AnnounceOrderAndWaypoint(uint32_t term, int32_t *ord, int32_t *base_ord, int8_t speak_unit, int8_t force_prio, uint32_t *flag_ptr, uint32_t flag_bit);
static uint8_t  __cdecl reimpl_Script_IsTileOpenRoom(int32_t x, int32_t y);
static uint8_t  __cdecl reimpl_Script_AssignBestTrackToTerminator(uint32_t *term, int8_t live_reassign);
static uint8_t  __cdecl reimpl_Script_PrependObjectRetrievalOrders(int32_t track_idx, int32_t term);

/* =========================================================================
 * @va 0x004252F0 @name Script_ReassignOnTerminatorDeath @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Script_ReassignOnTerminatorDeath(uint32_t *term, uint32_t dropped_type) {
    uint32_t tr = term[0x12];
    uint32_t off = tr * 8u;
    uint8_t *tr_base = (uint8_t *)(uintptr_t)0x00471778u;

    if ((tr_base[off + 2] & 0x10u) == 0) {
        reimpl_Script_DeactivateTrack((int32_t)tr);
        return;
    }

    tr_base[off + 3] = (uint8_t)dropped_type;
    if (dropped_type != 0) tr_base[off + 2] |= 8u;

    uint32_t my_grp = tr_base[off + 0];
    uint32_t req_w0a = 0, req_w0b = 0, req_w1a = 0, req_w1b = 0, req_squad = 0;
    uint8_t flags = tr_base[off + 2];
    if ((flags & 0x80u) != 0) req_squad = 0x80000u;
    if ((flags & 2u) != 0)    req_w0a = 8u;
    if ((flags & 4u) != 0)    req_w1a = 6u;
    if ((flags & 8u) != 0)  { req_w1a = 0u; req_w1b = 9u; }
    if ((flags & 1u) != 0)  { req_w0a = 1u; req_w0b = 2u; }

    uint8_t best_rank = 1;
    int32_t best_d = 0x7FFFFFFF;
    uint32_t best_grp = 0xFFFFFFFFu;
    uint32_t *best = NULL;

    uint32_t *u = (uint32_t *)(uintptr_t)0x00472008u;
    while (u < (uint32_t *)(uintptr_t)0x00472738u) {
        if (u != term && (*u & 0x80800000u) == 0x80000000u &&
            (u[10] & 0x20000000u) != 0 && u[0x0B] == 0xFFFFFFFFu &&
            ((G_U8(0x0047292Au) & 1u) == 0 || ((req_squad ^ u[10]) & 0x80000u) == 0)) {
            int32_t dx = (int32_t)(term[1] - u[1]);
            if (dx < 0) dx = -dx;
            int32_t dy = (int32_t)(term[2] - u[2]);
            if (dy < 0) dy = -dy;
            int32_t dist = (dx < dy) ? dy : dx;
            uint32_t uoff = u[0x12] * 8u;
            if ((tr_base[uoff + 1] < tr_base[off + 1] || (tr_base[uoff + 2] & 0x10u) == 0) &&
                (req_w0a == 0 || u[8] == req_w0a || u[8] == req_w0b) &&
                (req_w1a == 0 || u[9] == req_w1a || u[9] == req_w1b)) {
                uint32_t ugrp = tr_base[uoff + 0];
                if (ugrp == my_grp) {
                    if (best_grp != my_grp) best_d = 0x7FFFFFFF;
                } else if (best_grp == my_grp) {
                    u += 0x2E;
                    continue;
                }
                if (dist < best_d) {
                    best = u;
                    best_grp = ugrp;
                    best_d = dist;
                    best_rank = tr_base[uoff + 1];
                }
            }
        }
        u += 0x2E;
    }

    if (best_rank < tr_base[off + 1] && best != NULL) {
        uint32_t old_tr = best[0x12];
        uint32_t carried = 0;
        if ((int32_t)best[0x0B] >= 0) {
            carried = *(uint8_t *)(uintptr_t)(0x00472761u + best[0x0B] * 0x28u);
        }
        best[0x12] = tr;
        uint32_t *ord_slot = (uint32_t *)(uintptr_t)(0x0047177Cu + tr * 8u);
        *ord_slot = (uint32_t)(uintptr_t)reimpl_Script_RewindToMovableOrder((int32_t *)(uintptr_t)(*ord_slot));
        if ((tr_base[off + 2] & 8u) != 0 && dropped_type != 0) {
            reimpl_Script_PrependObjectRetrievalOrders((int32_t)tr, (int32_t)(uintptr_t)best);
        }
        CALL_ORDERS_BEGIN(best, (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x0047177Cu + best[0x12] * 8u)), 1);
        term[0x12] = old_tr;
        reimpl_Script_ReassignOnTerminatorDeath(term, carried);
        CALL_DEBUG_BREAK();
        if ((((uint8_t *)term)[0x2B] & 2u) != 0) {
            if (G_U8(0x0045D4D4u) != 0) {
                CALL_NET_REASSIGN(term);
                return;
            }
            best[10] |= 0x2000000u;
            G_SET_PTR(0x0047A9A8u, best);
            G_SET_PTR(0x00477EF8u, best);
        }
    } else {
        reimpl_Script_DeactivateTrack((int32_t)tr);
    }
}
AB_WRAP_V2(0x004252F0u, Script_ReassignOnTerminatorDeath, uint32_t *, uint32_t)

/* =========================================================================
 * @va 0x004256D0 @name Script_DeactivateTrack @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Script_DeactivateTrack(int32_t track_idx) {
    reimpl_Script_FastForwardInactiveTrack((int32_t)(0x00471778u + (uint32_t)track_idx * 8u));
    uint8_t *fl = (uint8_t *)(uintptr_t)(0x0047177Au + (uint32_t)track_idx * 8u);
    uint8_t old = *fl;
    *fl = old | 0x20u;
    if ((old & 0x40u) == 0) CALL_DEBUG_BREAK();
}
AB_WRAP_V1(0x004256D0u, Script_DeactivateTrack, int32_t)

/* =========================================================================
 * @va 0x00425710 @name Script_SetMissionEventFlags @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Script_SetMissionEventFlags(uint32_t flags) {
    G_U32(0x00472D3Cu) |= flags;
    if ((G_U8(0x00472928u) & 1u) != 0) {
        uint8_t *tr = (uint8_t *)(uintptr_t)0x00471778u;
        while (tr < (uint8_t *)(uintptr_t)0x004717C8u) {
            if ((tr[2] & 0x60u) == 0x20u) {
                reimpl_Script_FastForwardInactiveTrack((int32_t)(uintptr_t)tr);
            }
            tr += 8;
        }
    }
}
AB_WRAP_V1(0x00425710u, Script_SetMissionEventFlags, uint32_t)

/* =========================================================================
 * @va 0x00425750 @name Script_FastForwardInactiveTrack @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Script_FastForwardInactiveTrack(int32_t track_ptr) {
    int32_t *start = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(track_ptr + 4));
    if (!start) return;

    int running = 1;
    uint32_t rank = *(uint8_t *)(uintptr_t)(track_ptr + 1);
    uint32_t set_ev = 0;
    int32_t *cur = start - 4;
    int32_t *end = start;

    while (running) {
        int32_t op = cur[4];
        end = cur + 4;
        if (op == 0) {
            running = 0;
            *(uint8_t *)(uintptr_t)(track_ptr + 2) |= 0x40u;
            CALL_DEBUG_BREAK();
        } else if (op == 1) {
            if ((G_U32(0x00472D3Cu) & (uint32_t)cur[5]) != (uint32_t)cur[5]) {
                running = 0;
                end = reimpl_Script_RewindToMovableOrder(end);
            }
        } else if (op == 0x12) {
            running = 0;
            end = reimpl_Script_RewindToMovableOrder(cur - 4);
        }
        cur = end;
    }

    for (int32_t *p = start; p < end; p += 4) {
        if (p[0] == 0x11) set_ev |= (uint32_t)p[1];
        else if (p[0] == 0x13) rank = (uint32_t)p[1];
    }

    *(uint32_t *)(uintptr_t)(track_ptr + 4) = (uint32_t)(uintptr_t)end;
    if (*(uint8_t *)(uintptr_t)(track_ptr + 1) != (uint8_t)rank) {
        *(uint8_t *)(uintptr_t)(track_ptr + 1) = (uint8_t)rank;
        uint8_t *t = (uint8_t *)G_PTR(0x0045A320u);
        t[0x84] = CALL_YIELD_PRIO((int32_t)(uintptr_t)t);
    }
    if (set_ev != 0) reimpl_Script_SetMissionEventFlags(set_ev);
}
AB_WRAP_V1(0x00425750u, Script_FastForwardInactiveTrack, int32_t)

/* =========================================================================
 * @va 0x00425860 @name Script_RewindToMovableOrder @status VERIFIED_AB
 * ========================================================================= */
static int32_t *__cdecl reimpl_Script_RewindToMovableOrder(int32_t *ord) {
    while ((((const uint8_t *)(uintptr_t)0x0047AE18u)[*ord] & 1u) == 0) {
        ord -= 4;
    }
    return ord;
}
AB_WRAP_R1(0x00425860u, Script_RewindToMovableOrder, int32_t *, int32_t *)

/* =========================================================================
 * @va 0x00425890 @name Script_AnnounceOrderAndWaypoint @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Script_AnnounceOrderAndWaypoint(
    uint32_t term, int32_t *ord, int32_t *base_ord, int8_t speak_unit,
    int8_t force_prio, uint32_t *flag_ptr, uint32_t flag_bit)
{
    if ((G_U8(0x004A2849u) & 0x10u) != 0 || (G_U8(0x0047292Au) & 0x20u) != 0) {
        if (flag_ptr != NULL) *flag_ptr |= flag_bit;
        if ((G_U8(0x0047292Au) & 0x20u) != 0) return 1;
    }

    int32_t msg_id = 0;
    int show_wp = 0;
    int32_t ox = ord[1];
    uint32_t oy = (uint32_t)ord[2];
    uint32_t extra_a4 = 0;
    uint32_t extra_a5 = 0;
    int use_a5 = 0;

    switch (ord[0]) {
    case 0: msg_id = 0x26; break;
    case 1: msg_id = 0x2A; break;
    case 2:
        msg_id = reimpl_Script_IsTileOpenRoom(ox, (int32_t)oy) ? 0x2D : 0x2C;
        show_wp = 1;
        break;
    case 3: show_wp = 1; msg_id = 0x2E; break;
    case 4:
    case 5:
    case 9:
    case 10: {
        uint32_t wid;
        if (ord[0] == 4)      wid = *(uint32_t *)(uintptr_t)(term + 0x20);
        else if (ord[0] == 5) wid = *(uint32_t *)(uintptr_t)(term + 0x24);
        else if (ord[0] == 9) wid = *(const uint8_t *)(uintptr_t)(0x0045C7BAu + *(uint32_t *)(uintptr_t)(term + 0x20) * 0x18u);
        else                  wid = *(const uint8_t *)(uintptr_t)(0x0045C7BAu + *(uint32_t *)(uintptr_t)(term + 0x24) * 0x18u);
        switch (wid) {
        case 2:    msg_id = 0x3F; break;
        case 8:    msg_id = 0x2B; break;
        case 9:    msg_id = 0x41; break;
        case 10:   msg_id = 0x40; break;
        case 0x0C: msg_id = 0x42; break;
        case 0x0F: msg_id = 0x43; break;
        default:   msg_id = 0x3E; break;
        }
        show_wp = 1;
        break;
    }
    case 6: show_wp = 1; msg_id = 0x28; break;
    case 7: show_wp = 1; msg_id = 0x29; break;
    case 8: show_wp = 1; msg_id = 0x44; break;
    case 0x0B:
        if (base_ord == ord || ord[-4] != 0x0D) {
            extra_a5 = *(const uint8_t *)(uintptr_t)(0x00472761u + (uint32_t)ox * 0x28u);
            msg_id = (extra_a5 == 2u) ? 0x72 : 0x38;
            use_a5 = 1;
        } else {
            msg_id = 0x6C;
        }
        break;
    case 0x0C: {
        uint32_t ot = 0;
        int32_t ci = *(int32_t *)(uintptr_t)(term + 0x2C);
        if (ci >= 0) ot = *(const uint8_t *)(uintptr_t)(0x00472761u + (uint32_t)ci * 0x28u);
        for (int32_t *p = ord - 4; p >= base_ord; p -= 4) {
            if (p[0] == 0x0B) {
                ot = *(const uint8_t *)(uintptr_t)(0x00472761u + (uint32_t)p[1] * 0x28u);
                break;
            }
        }
        if (ot != 0) { show_wp = 1; msg_id = 0x37; }
        extra_a5 = ot;
        use_a5 = 1;
        break;
    }
    case 0x0D:
        extra_a5 = ((uint32_t)ord[3] & 0xF0000u) >> 16;
        msg_id = (extra_a5 != 0) ? 0x3B : 0x36;
        show_wp = 1;
        use_a5 = 1;
        break;
    case 0x0E:
        extra_a4 = oy;
        if (oy != 0) msg_id = 0x35;
        break;
    case 0x0F: {
        uint32_t f10 = *(uint32_t *)(uintptr_t)(term + 0x28);
        for (int32_t *p = base_ord; p < ord; p += 4) {
            if (p[0] == 0x0F) f10 ^= 0x4000000u;
        }
        msg_id = ((f10 & 0x4000000u) == 0) ? 0x3D : 0x3C;
        extra_a5 = f10;
        use_a5 = 1;
        break;
    }
    case 0x11: msg_id = 0x27; break;
    }

    if (!use_a5) extra_a5 = extra_a4;

    if (msg_id == 0) {
        if (flag_ptr != NULL) *flag_ptr |= flag_bit;
    } else {
        uint32_t uarg = (speak_unit != 0) ? term : 0u;
        uint8_t *vfl = (uint8_t *)(uintptr_t)(0x0047812Fu + (uint32_t)msg_id * 0x20u);
        if (force_prio == 0) *vfl &= 0xBFu;
        else                 *vfl |= 0x40u;
        if ((uint8_t)CALL_VOICE_QUEUE((void *)(uintptr_t)(0x00478128u + (uint32_t)msg_id * 0x20u),
                                      (void *)6, uarg, extra_a4, extra_a5, 0, flag_ptr, flag_bit) == 0) {
            return 0;
        }
    }

    if (!show_wp) {
        G_U32(0x0045A378u) = 0;
        return 1;
    }
    G_U32(0x0045A378u) = 0xC0000000u;
    G_I32(0x0045A37Cu) = ox;
    G_U32(0x0045A380u) = oy;
    CALL_SET_HULK_PTR(0x0045A378);
    return 1;
}
AB_WRAP_R7(0x00425890u, Script_AnnounceOrderAndWaypoint, uint8_t, uint32_t, int32_t *, int32_t *, int8_t, int8_t, uint32_t *, uint32_t)

/* =========================================================================
 * @va 0x00425C00 @name Script_IsTileOpenRoom @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Script_IsTileOpenRoom(int32_t x, int32_t y) {
    uint32_t v = ((const uint32_t *)(uintptr_t)0x00460518u)[(y >> 16) * G_I32(0x0046050Cu) + (x >> 16)];
    if ((v & 0xC8000000u) == 0) return 1;
    if ((v & 0x91000000u) == 0) return 1;
    if ((v & 0x64000000u) == 0) return 1;
    return (v & 0x32000000u) == 0 ? 1 : 0;
}
AB_WRAP_R2(0x00425C00u, Script_IsTileOpenRoom, uint8_t, int32_t, int32_t)

/* =========================================================================
 * @va 0x00425C50 @name Script_UpdatePlayerGuidedOrders @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Script_UpdatePlayerGuidedOrders(uint32_t *term) {
    if (!term) return;
    uint32_t f10 = term[10];
    if ((f10 & 0x20000010u) == 0) return;

    int32_t *base_ord;
    if ((f10 & 0x20000000u) == 0) {
        base_ord = (int32_t *)(uintptr_t)0x0047A9B0u + ((uint8_t *)term)[0x86] * 0x14;
    } else {
        base_ord = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x0047177Cu + term[0x12] * 8u));
    }

    if ((f10 & 0x400u) == 0) {
        reimpl_Script_AnnounceOrderAndWaypoint((uint32_t)(uintptr_t)term, base_ord, base_ord, 1, 0, &term[10], 0x400u);
        return;
    }

    int keep_scanning = 1;
    int advance = 0;
    int moved_past = 0;
    int8_t do_reassign = 0;
    uint32_t set_ev = 0;
    uint32_t *cur = (uint32_t *)(base_ord - 4);
    int32_t map_w = G_I32(0x0046050Cu);

    while (keep_scanning) {
        uint8_t *cur_term = (uint8_t *)G_PTR(0x0045A320u);
        uint32_t op = cur[4];
        uint32_t p1 = cur[5];
        uint32_t p2 = cur[6];
        uint32_t p3 = cur[7];
        uint32_t want_type = (p3 & 0xF0000u) >> 16;

        if (op <= 0x14u) {
            int32_t ty = (int32_t)p2 >> 16;
            int32_t tx = (int32_t)p1 >> 16;
            switch (op) {
            case 0:
                keep_scanning = 0;
                break;
            case 1:
                keep_scanning = 0;
                if ((G_U32(0x00472D3Cu) & p1) == p1 && !moved_past) advance = 1;
                break;
            case 3:
                keep_scanning = 0;
                if (!moved_past) advance = 1;
                break;
            case 4: case 5: case 9: case 10: {
                uint32_t wid;
                if (op == 4)      wid = *(uint32_t *)(cur_term + 0x20);
                else if (op == 5) wid = *(uint32_t *)(cur_term + 0x24);
                else if (op == 9) wid = *(const uint8_t *)(uintptr_t)(0x0045C7BAu + *(uint32_t *)(cur_term + 0x20) * 0x18u);
                else              wid = *(const uint8_t *)(uintptr_t)(0x0045C7BAu + *(uint32_t *)(cur_term + 0x24) * 0x18u);
                keep_scanning = 0;
                if (wid == 8u) {
                    if ((((uint32_t *)(uintptr_t)0x00460518u)[ty * map_w + tx] & 2u) != 0) advance = 1;
                } else {
                    if (CALL_WEAPON_TARGET((int32_t)wid, p1, p2) == 0) advance = 1;
                }
                break;
            }
            case 6: {
                keep_scanning = 0;
                uint32_t *door = CALL_DOOR_AT((int32_t)(uintptr_t)((uint32_t *)(uintptr_t)0x00460518u + ty * map_w + tx));
                if ((*door & 0x3Fu) != 0) advance = 1;
                break;
            }
            case 7: {
                keep_scanning = 0;
                uint32_t *door = CALL_DOOR_AT((int32_t)(uintptr_t)((uint32_t *)(uintptr_t)0x00460518u + ty * map_w + tx));
                if ((*door & 0x3Fu) == 0) advance = 1;
                break;
            }
            case 0x0B:
                keep_scanning = 0;
                if (*(const uint8_t *)(uintptr_t)(0x00472761u + p1 * 0x28u) == 2u) {
                    if ((*(const uint8_t *)(uintptr_t)(0x00472741u + p1 * 0x28u) & 2u) != 0) advance = 1;
                } else if (term[0x0B] != 0xFFFFFFFFu &&
                           *(const uint8_t *)(uintptr_t)(0x00472761u + term[0x0B] * 0x28u) ==
                           *(const uint8_t *)(uintptr_t)(0x00472761u + p1 * 0x28u)) {
                    advance = 1;
                }
                break;
            case 0x0C: {
                keep_scanning = 0;
                uint32_t *cell = (uint32_t *)(uintptr_t)0x00460518u + ty * map_w + tx;
                if (term[0x0B] == 0xFFFFFFFFu && (*cell & 0x20u) != 0 &&
                    CALL_OBJ_FIRST((uint32_t)(uintptr_t)cell, want_type, 0) != NULL) {
                    advance = 1;
                }
                break;
            }
            case 0x0D: {
                keep_scanning = 0;
                uint32_t *found = NULL;
                uint32_t *cached = (uint32_t *)G_PTR(0x0049D4D4u);
                if (cached != NULL && ((uint8_t *)cached)[0x21] == want_type) found = cached;
                uint32_t fwd = CALL_STEP_HULK(term[3], *term & 0xFFu);
                if (found == NULL && (*(uint8_t *)(uintptr_t)fwd & 0x20u) != 0) {
                    found = CALL_OBJ_FIRST(fwd, want_type, 0);
                }
                if (found != NULL && ((uint8_t *)found)[0x21] == want_type) {
                    advance = 1;
                    *found |= 0x40000000u;
                    if (cur[8] == 0x0Bu) {
                        cur[9] = (uint32_t)(((uintptr_t)found - 0x00472740u) / 0x28u);
                        *found |= 0x2000u;
                        if ((cur_term[0x2B] & 0x20u) != 0 && cur[0x0C] == 0x12u) cur[0x0C] = 0x14u;
                        G_SET_PTR(0x0049D4D4u, NULL);
                    } else if (cur[8] == 0x0Cu) {
                        cur[9] = found[1];
                        cur[10] = found[2];
                        G_SET_PTR(0x0049D4D4u, NULL);
                    } else {
                        G_SET_PTR(0x0049D4D4u, found);
                    }
                    break;
                }
                uint32_t *unclaimed = CALL_OBJ_NEAREST((int32_t)(uintptr_t)term, want_type);
                if (unclaimed == NULL ||
                    (((term[1] ^ p1) & 0xFFFF0000u) == 0 && ((term[2] ^ p2) & 0xFFFF0000u) == 0)) {
                    if (unclaimed == NULL) {
                        advance = 1;
                        if (cur[8] == 0x0Bu) {
                            cur[8] = 0x14u;
                            if (cur[0x0C] == 0x0Cu) cur[0x0C] = 0x14u;
                            if (cur[0x0C] == 0x12u && cur[0x10] == 0x0Cu) cur[0x10] = 0x14u;
                        }
                        if (cur[8] == 0x0Cu) cur[8] = 0x14u;
                    } else {
                        int32_t wi = CALL_SELECT_SEARCH();
                        uint32_t wx = ((uint32_t *)(uintptr_t)0x004728D8u)[wi];
                        if (wx == 0) {
                            cur[5] = unclaimed[1];
                            cur[6] = unclaimed[2];
                        } else {
                            cur[5] = wx;
                            cur[6] = ((uint32_t *)(uintptr_t)0x004728F8u)[wi];
                        }
                        term[10] &= 0xFFFFFBFFu;
                    }
                }
                break;
            }
            case 0x0E: {
                keep_scanning = 0;
                uint32_t *leader = NULL;
                if (p1 == 0) {
                    leader = CALL_FIND_ESCORT(term, (int32_t)(p3 & 0x10000000u));
                } else if (p2 != 0) {
                    leader = (uint32_t *)(uintptr_t)p2;
                    if ((*leader & 0x80800000u) != 0x80000000u) leader = NULL;
                }
                if (leader != NULL) {
                    if (cur[6] != (uint32_t)(uintptr_t)leader) {
                        cur[6] = (uint32_t)(uintptr_t)leader;
                        term[10] &= 0xFFFFFBFFu;
                    }
                } else {
                    advance = 1;
                }
                break;
            }
            case 0x0F:
            case 0x10:
                break;
            case 0x11:
                keep_scanning = 0;
                set_ev |= p1;
                if (!moved_past) advance = 1;
                break;
            case 0x12:
                keep_scanning = 0;
                if (!moved_past) {
                    uint32_t off = term[0x12] * 8u;
                    ((uint8_t *)(uintptr_t)0x0047177Au)[off] &= (uint8_t)~p3;
                    ((uint8_t *)(uintptr_t)0x00471779u)[off] = (uint8_t)p1;
                    cur_term[0x84] = CALL_YIELD_PRIO((int32_t)(uintptr_t)cur_term);
                    advance = 1;
                    if ((cur[7] & 0x10u) != 0) do_reassign = 1;
                }
                break;
            case 0x13:
                keep_scanning = 0;
                if (!moved_past) {
                    ((uint8_t *)(uintptr_t)0x00471779u)[term[0x12] * 8u] = (uint8_t)p1;
                    cur_term[0x84] = CALL_YIELD_PRIO((int32_t)(uintptr_t)cur_term);
                    advance = 1;
                }
                break;
            case 0x14:
                if (!moved_past) {
                    advance = 1;
                    keep_scanning = 0;
                }
                break;
            default:
                if (((term[1] ^ p1) & 0xFFFF0000u) == 0 && ((term[2] ^ p2) & 0xFFFF0000u) == 0) {
                    advance = 1;
                    keep_scanning = 0;
                } else {
                    moved_past = 1;
                }
                break;
            }
        }
        if (keep_scanning) cur += 4;
    }

    if (advance) {
        uint32_t *next_ord = cur + 8;
        if ((((uint8_t *)term)[0x2B] & 0x20u) == 0) {
            uint32_t tidx = ((uint8_t *)term)[0x86];
            uint32_t *qbase = (uint32_t *)(uintptr_t)0x0047A9B0u + tidx * 0x14u;
            while (qbase < next_ord) {
                CALL_TACT_CLEAR((int32_t)(uintptr_t)qbase, 0);
                for (int i = 0; i < 0x10; ++i) qbase[i] = qbase[i + 4];
                next_ord -= 4;
                qbase[0x10] = 0;
                qbase[0x11] = 0;
                qbase[0x12] = 0;
                qbase[0x13] = 0;
            }
            if (G_U32(0x0047B020u) != 0) CALL_TACT_REBUILD();
        } else {
            *(uint32_t *)(uintptr_t)(0x0047177Cu + term[0x12] * 8u) = (uint32_t)(uintptr_t)next_ord;
            if (set_ev != 0) reimpl_Script_SetMissionEventFlags(set_ev);
            if (do_reassign != 0) reimpl_Script_AssignBestTrackToTerminator(term, 1);
        }
        term[10] &= 0xFFFFFBFFu;
    }
}
AB_WRAP_V1(0x00425C50u, Script_UpdatePlayerGuidedOrders, uint32_t *)

/* =========================================================================
 * @va 0x00426340 @name Script_AssignBestTrackToTerminator @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Script_AssignBestTrackToTerminator(uint32_t *term, int8_t live_reassign) {
    if ((((uint8_t *)term)[0x2B] & 0x20u) == 0) return 0;
    uint8_t *tr_base = (uint8_t *)(uintptr_t)0x00471778u;
    if ((int32_t)term[0x12] >= 0 && (tr_base[term[0x12] * 8u + 2] & 0x10u) != 0) return 0;

    uint8_t mask = (live_reassign != 0) ? 0x70u : 0x60u;
    int32_t best_score = (live_reassign != 0) ? 1 : -1;
    uint32_t w1 = term[9];
    uint8_t my_squad = ((((uint8_t *)term)[0x2A] & 8u) != 0) ? 0x80u : 0u;
    int32_t best_tr = -1;

    for (int32_t i = 0; i < 10; ++i) {
        uint8_t *tr = tr_base + i * 8;
        if (((tr[2] ^ 0x10u) & mask) == 0x20u) {
            int ok = 1;
            int32_t bonus = 0;
            if (tr[3] != 0 && (int32_t)term[0x0B] >= 0) {
                if (*(const uint8_t *)(uintptr_t)(0x00472761u + term[0x0B] * 0x28u) == tr[3]) {
                    if (live_reassign == 0) bonus = 10;
                } else {
                    ok = 0;
                }
            }
            int32_t score = (int32_t)tr[1] + bonus;
            if (ok && score > best_score) {
                if ((G_U8(0x0047292Au) & 1u) != 0 && ((my_squad ^ tr[2]) & 0x80u) != 0) ok = 0;
                if ((tr[2] & 2u) != 0 && term[8] != 8u) ok = 0;
                if ((tr[2] & 4u) != 0 && w1 != 6u) ok = 0;
                if ((tr[2] & 8u) != 0 && w1 != 0u && w1 != 9u) ok = 0;
                if ((tr[2] & 1u) != 0 && (((uint8_t *)term)[0x2B] & 0x40u) != 0) ok = 0;
                if (ok) {
                    best_tr = i;
                    best_score = score;
                }
            }
        }
    }

    if ((int32_t)term[0x12] >= 0 && best_score <= (int32_t)tr_base[term[0x12] * 8u + 1]) return 0;
    if (best_tr < 0) return 0;

    uint32_t off = (uint32_t)best_tr * 8u;
    tr_base[off + 2] &= 0xDFu;
    if ((int32_t)term[0x12] >= 0) reimpl_Script_DeactivateTrack((int32_t)term[0x12]);
    term[0x12] = (uint32_t)best_tr;
    if (live_reassign != 0) reimpl_Script_FastForwardInactiveTrack((int32_t)(uintptr_t)(tr_base + off));
    if ((tr_base[off + 2] & 8u) != 0 && tr_base[off + 3] != 0) {
        if (reimpl_Script_PrependObjectRetrievalOrders(best_tr, (int32_t)(uintptr_t)term) == 0) return 0;
    }
    CALL_ORDERS_BEGIN(term, (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x0047177Cu + off)), 1);
    CALL_DEBUG_BREAK();
    return 1;
}
AB_WRAP_R2(0x00426340u, Script_AssignBestTrackToTerminator, uint8_t, uint32_t *, int8_t)

/* =========================================================================
 * @va 0x004265B0 @name Script_PrependObjectRetrievalOrders @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Script_PrependObjectRetrievalOrders(int32_t track_idx, int32_t term) {
    uint32_t off = (uint32_t)track_idx * 8u;
    uint8_t *tr_base = (uint8_t *)(uintptr_t)0x00471778u;
    uint32_t want_type = tr_base[off + 3];
    int32_t ci = *(int32_t *)(uintptr_t)(term + 0x2C);
    if (ci != -1) {
        return (*(const uint8_t *)(uintptr_t)(0x00472761u + (uint32_t)ci * 0x28u) == want_type) ? 1 : 0;
    }

    uint32_t *item = CALL_OBJ_NEAREST(term, want_type);
    uint8_t *ord_ptr = (uint8_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x0047177Cu + off));
    uint32_t *dst = (uint32_t *)(ord_ptr - 0x10);

    if (item == NULL || (*item & 0x40000000u) == 0) {
        if (!item) return 0;
        if ((tr_base[off + 2] & 0x10u) != 0) {
            dst[0] = 0x12u;
            dst[1] = tr_base[off + 1];
            dst[2] = 0;
            dst[3] = 0;
        }
        *(uint32_t *)(ord_ptr - 0x20) = 0x0Bu;
        *(uint32_t *)(ord_ptr - 0x1C) = 0;
        *(uint32_t *)(ord_ptr - 0x18) = 0;
        *(uint32_t *)(ord_ptr - 0x14) = want_type << 16;
        dst = (uint32_t *)(ord_ptr - 0x30);
        dst[0] = 0x0Du;
        dst[1] = G_U32(0x004728D8u);
        dst[2] = G_U32(0x004728F8u);
        dst[3] = want_type << 16;
    } else {
        if ((tr_base[off + 2] & 0x10u) != 0) {
            dst[0] = 0x12u;
            dst[1] = tr_base[off + 1];
            dst[2] = 0;
            dst[3] = 0;
            *(uint32_t *)(ord_ptr - 0x20) = 0x14u;
            *(uint32_t *)(ord_ptr - 0x1C) = 0;
            *(uint32_t *)(ord_ptr - 0x18) = 0;
            *(uint32_t *)(ord_ptr - 0x14) = 0;
            dst = (uint32_t *)(ord_ptr - 0x30);
        }
        dst[0] = 0x0Bu;
        dst[1] = (uint32_t)(((uintptr_t)item - 0x00472740u) / 0x28u);
        *item |= 0x2000u;
    }
    *(uint32_t *)(uintptr_t)(0x0047177Cu + off) = (uint32_t)(uintptr_t)dst;
    return 1;
}
AB_WRAP_R2(0x004265B0u, Script_PrependObjectRetrievalOrders, uint8_t, int32_t, int32_t)

void reimpl_register_training_script(void) {
    AB_REG(0x004252F0u, Script_ReassignOnTerminatorDeath, 0);
    AB_REG(0x004256D0u, Script_DeactivateTrack, 0);
    AB_REG(0x00425710u, Script_SetMissionEventFlags, 0);
    AB_REG(0x00425750u, Script_FastForwardInactiveTrack, 0);
    AB_REG(0x00425860u, Script_RewindToMovableOrder, 1);
    AB_REG(0x00425890u, Script_AnnounceOrderAndWaypoint, 0);
    AB_REG(0x00425C00u, Script_IsTileOpenRoom, 1);
    AB_REG(0x00425C50u, Script_UpdatePlayerGuidedOrders, 0);
    AB_REG(0x00426340u, Script_AssignBestTrackToTerminator, 0);
    AB_REG(0x004265B0u, Script_PrependObjectRetrievalOrders, 0);
}
