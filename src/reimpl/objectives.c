/*
 * objectives.c - Phase 2 Batch 4A: Objectives subsystem (26/26 functions).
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

typedef uint32_t *(__cdecl *fn_term_by_id_t)(uint32_t unit_id);
typedef uint32_t  (__cdecl *fn_voice_queue_t)(void *msg, void *unit, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6, void *a7, uint32_t a8);
typedef int32_t   (__cdecl *fn_obj_count_alive_t)(uint32_t type);
typedef void      (__cdecl *fn_voice_stop_t)(void);
typedef uint8_t   (__cdecl *fn_voice_busy_t)(void);
typedef uint8_t   (__cdecl *fn_scanner_pan_done_t)(void);
typedef void      (__cdecl *fn_scanner_pan_t)(int32_t x, int32_t y, int32_t ticks, int32_t hold);
typedef uint8_t   (__cdecl *fn_brief_speak_t)(uint32_t *obj);
typedef void      (__cdecl *fn_debug_break_t)(void);

#define CALL_TERM_BY_ID         ((fn_term_by_id_t)SH_FN(0x0041FD60u))
#define CALL_VOICE_QUEUE        ((fn_voice_queue_t)SH_FN(0x0041ACE0u))
#define CALL_OBJ_COUNT_ALIVE    ((fn_obj_count_alive_t)SH_FN(0x0040A310u))
#define CALL_VOICE_STOP         ((fn_voice_stop_t)SH_FN(0x0041AB20u))
#define CALL_VOICE_BUSY         ((fn_voice_busy_t)SH_FN(0x0041AAF0u))
#define CALL_SCANNER_PAN_DONE   ((fn_scanner_pan_done_t)SH_FN(0x004374A0u))
#define CALL_SCANNER_PAN        ((fn_scanner_pan_t)SH_FN(0x00437E60u))
#define CALL_BRIEF_SPEAK        ((fn_brief_speak_t)SH_FN(0x00416AF0u))
#define CALL_DEBUG_BREAK        ((fn_debug_break_t)SH_FN(0x00419D80u))

static uint8_t   __cdecl reimpl_Obj_IsEntityInRect(uint32_t ent, int32_t *rect);
static uint8_t   __cdecl reimpl_Obj_IsEntityInRectInset(uint32_t ent, int32_t *rect);
static int32_t   __cdecl reimpl_Obj_CountCarriedObjects(uint32_t type, uint32_t in_zone_only);
static uint8_t   __cdecl reimpl_Obj_AnyTileInRectHasFlag(int32_t *rect, uint32_t mask);
static uint8_t   __cdecl reimpl_Obj_AreNoStealersWithFlagAlive(uint32_t flag);
static uint32_t *__cdecl reimpl_Obj_FindFirstByType(uint32_t type);
static uint32_t *__cdecl reimpl_Obj_FindNextByType(uint32_t *cur);
static int32_t   __cdecl reimpl_Obj_CheckFlamerFailed(void);
static int32_t   __cdecl reimpl_Obj_CountFreeHandTerminators(void);
static uint8_t   __cdecl reimpl_Briefing_AdvanceNextObjective(void);
static uint32_t *__cdecl reimpl_Briefing_FindNextActiveObjective(uint32_t *start);
static uint8_t   __cdecl reimpl_Briefing_FocusMapOnObjective(uint32_t *obj);
static void      __cdecl reimpl_Briefing_StopObjectiveWalkthrough(void);
static uint32_t  __cdecl reimpl_Briefing_EncodeObjectiveSpeechId(uint32_t *obj);

/* =========================================================================
 * @va 0x0040B210 @name Obj_OnDoorStateChanged @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Obj_OnDoorStateChanged(uint32_t *door) {
    uint32_t *obj = reimpl_Obj_FindFirstByType(4u);
    if (!obj) return;
    int matched = 0;
    uint32_t dir = *door & 0xC0u;
    int32_t map_w = G_I32(0x0046050Cu);
    while (!matched) {
        if (!obj) return;
        uint32_t *obj_tile = (uint32_t *)(uintptr_t)0x00460518u +
                             ((int32_t)obj[4] >> 16) * map_w + ((int32_t)obj[3] >> 16);
        if ((uint32_t *)(uintptr_t)door[3] == obj_tile) {
            if (dir == 0x40u && obj[5] == 0x20000u) matched = 1;
            if (dir == 0x80u && obj[6] == 0x20000u) matched = 1;
        }
        if ((uint32_t *)(uintptr_t)door[4] == obj_tile) {
            if (dir == 0xC0u && obj[5] == 0x20000u) matched = 1;
            if (dir == 0x00u && obj[6] == 0x20000u) matched = 1;
        }
        if (matched) {
            if ((*door & 0x800000u) == 0) {
                uint32_t *term = CALL_TERM_BY_ID(door[7]);
                if ((*door & 0x20000u) == 0) {
                    *obj |= 0x10u;
                    CALL_VOICE_QUEUE((void *)0x00478508u, term, 0, 0, 0, 0, NULL, 0);
                } else {
                    *obj &= 0xFFFFFFEFu;
                    CALL_VOICE_QUEUE((void *)0x00478E68u, (void *)2, (uint32_t)(uintptr_t)term, 0, 0, 0, NULL, 0);
                }
            } else {
                *obj &= 0xFFFFFFEFu;
                G_U8(0x0045F29Cu) = 1;
                G_U32(0x0045D6E4u) = 0x10u;
            }
        } else {
            obj = reimpl_Obj_FindNextByType(obj);
        }
    }
}
AB_WRAP_V1(0x0040B210u, Obj_OnDoorStateChanged, uint32_t *)

/* =========================================================================
 * @va 0x0040B350 @name Obj_OnObjectMovedOrDropped @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Obj_OnObjectMovedOrDropped(uint8_t *term) {
    if ((G_U8(0x004A2849u) & 0x20u) != 0) return;
    for (uint32_t *obj = reimpl_Obj_FindFirstByType(2u); obj != NULL; obj = reimpl_Obj_FindNextByType(obj)) {
        int any_in = 0;
        uint32_t want_type = obj[1] & 0xFFFu;
        uint32_t *item = (uint32_t *)(uintptr_t)0x00472740u;
        while (!any_in && item < (uint32_t *)(uintptr_t)0x004728D0u) {
            if ((uint32_t)((uint8_t *)item)[0x21] == want_type &&
                (*item & 0x80800100u) == 0x80000000u &&
                reimpl_Obj_IsEntityInRect((uint32_t)(uintptr_t)item, (int32_t *)(obj + 3)) != 0) {
                any_in = 1;
            }
            item += 10;
        }
        if (any_in) {
            if ((*obj & 0x10u) == 0) {
                G_U32(0x0049ECD4u) = term[0x86];
                CALL_VOICE_QUEUE((void *)0x00478508u, term, 0, 0, 0, 0, NULL, 0);
                *obj |= 0x10u;
            }
        } else if ((*obj & 0x10u) != 0) {
            *obj &= 0xFFFFFFEFu;
            CALL_VOICE_QUEUE((void *)0x00478E68u, (void *)2, (uint32_t)(uintptr_t)term, 0, 0, 0, NULL, 0);
        }
    }
}
AB_WRAP_V1(0x0040B350u, Obj_OnObjectMovedOrDropped, uint8_t *)

/* =========================================================================
 * @va 0x0040B440 @name Obj_IsEntityInRect @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Obj_IsEntityInRect(uint32_t ent, int32_t *rect) {
    int32_t x = *(int32_t *)(uintptr_t)(ent + 4);
    int32_t y = *(int32_t *)(uintptr_t)(ent + 8);
    if (rect[0] < x && rect[1] < y && x < rect[0] + rect[2] && y < rect[1] + rect[3]) {
        return 1;
    }
    return 0;
}
AB_WRAP_R2(0x0040B440u, Obj_IsEntityInRect, uint8_t, uint32_t, int32_t *)

/* =========================================================================
 * @va 0x0040B480 @name Obj_IsEntityInRectInset @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Obj_IsEntityInRectInset(uint32_t ent, int32_t *rect) {
    int32_t x = *(int32_t *)(uintptr_t)(ent + 4);
    int32_t y = *(int32_t *)(uintptr_t)(ent + 8);
    if (rect[0] + 0x6000 < x && rect[1] + 0x6000 < y &&
        x < (rect[0] + rect[2]) - 0x6000 && y < (rect[1] + rect[3]) - 0x6000) {
        return 1;
    }
    return 0;
}
AB_WRAP_R2(0x0040B480u, Obj_IsEntityInRectInset, uint8_t, uint32_t, int32_t *)

/* =========================================================================
 * @va 0x0040B4E0 @name Obj_CountCarriedObjects @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Obj_CountCarriedObjects(uint32_t type, uint32_t in_zone_only) {
    int32_t count = 0;
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((*t & 0x80000000u) != 0 && (*t & 0x800000u) == 0) {
            int32_t idx = (int32_t)t[0x0B];
            if (idx >= 0 &&
                (in_zone_only == 0 || ((t[10] & 0x400000u) != 0 && idx != -1)) &&
                *(uint8_t *)(uintptr_t)(0x00472761u + (uint32_t)idx * 0x28u) == type) {
                count++;
                G_U32(0x0049ECD4u) = ((uint8_t *)t)[0x86];
            }
        }
        t += 0x2E;
    }
    return count;
}
AB_WRAP_R2(0x0040B4E0u, Obj_CountCarriedObjects, int32_t, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x0040B560 @name Obj_OnSwitchToggled @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Obj_OnSwitchToggled(uint8_t *term, uint32_t *sw) {
    uint32_t *obj = reimpl_Obj_FindFirstByType(7u);
    while (obj != NULL) {
        if (reimpl_Obj_IsEntityInRect((uint32_t)(uintptr_t)sw, (int32_t *)(obj + 3)) == 0) {
            obj = reimpl_Obj_FindNextByType(obj);
        } else {
            uint32_t want_on = (obj[1] & 0x40000000u) == 0 ? 0xFFFFFFFFu : 0u;
            if (((*sw ^ want_on) & 0x200u) == 0) {
                CALL_VOICE_QUEUE((void *)0x00478508u, term, 0, 0, 0, 0, NULL, 0);
                *obj |= 0x10u;
            } else {
                CALL_VOICE_QUEUE((void *)0x00478E68u, (void *)2, (uint32_t)(uintptr_t)term, 0, 0, 0, NULL, 0);
                *obj &= 0xFFFFFFEFu;
            }
            obj = NULL;
        }
    }
}
AB_WRAP_V2(0x0040B560u, Obj_OnSwitchToggled, uint8_t *, uint32_t *)

/* =========================================================================
 * @va 0x0040B600 @name Obj_OnTileBurned @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Obj_OnTileBurned(uint32_t unit_id) {
    uint32_t *obj = reimpl_Obj_FindFirstByType(3u);
    if (!obj) return;
    int any_done = 0;
    do {
        if (reimpl_Obj_AnyTileInRectHasFlag((int32_t *)(obj + 3), 2u) != 0) {
            any_done = 1;
            *obj &= 0x7FFFFFFFu;
        }
        obj = reimpl_Obj_FindNextByType(obj);
    } while (obj != NULL);

    if (any_done) {
        uint32_t *term = CALL_TERM_BY_ID(unit_id);
        CALL_VOICE_QUEUE((void *)0x00478508u, term, 0, 0, 0, 0, NULL, 0);
        return;
    }
    int32_t fail = reimpl_Obj_CheckFlamerFailed();
    G_I32(0x0045D6E4u) = fail;
    if (fail != 0) G_U8(0x0045F29Cu) = 1;
}
AB_WRAP_V1(0x0040B600u, Obj_OnTileBurned, uint32_t)

/* =========================================================================
 * @va 0x0040B690 @name Obj_AnyTileInRectHasFlag @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Obj_AnyTileInRectHasFlag(int32_t *rect, uint32_t mask) {
    int32_t map_w = G_I32(0x0046050Cu);
    int32_t h = rect[3] >> 16;
    uint32_t *cell = (uint32_t *)(uintptr_t)0x00460518u + (rect[1] >> 16) * map_w + (rect[0] >> 16);
    if (h != 0) {
        int32_t w = rect[2] >> 16;
        for (int32_t row = h; row != 0; --row) {
            for (int32_t col = w; col != 0; --col) {
                if ((*cell & mask) != 0) return 1;
                cell++;
            }
            cell += (map_w - w);
        }
    }
    return 0;
}
AB_WRAP_R2(0x0040B690u, Obj_AnyTileInRectHasFlag, uint8_t, int32_t *, uint32_t)

/* =========================================================================
 * @va 0x0040B700 @name Obj_OnStealerKilled @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Obj_OnStealerKilled(int32_t stealer, uint32_t killer_id) {
    int any_done = 0;
    uint32_t *obj = reimpl_Obj_FindFirstByType(5u);
    while (obj != NULL) {
        uint32_t sub = obj[1] & 0xFF000000u;
        if (sub <= 0x10000000u) {
            if (sub == 0x10000000u) {
                if ((*(uint8_t *)(uintptr_t)(stealer + 0x2E) & 8u) != 0 &&
                    reimpl_Obj_AreNoStealersWithFlagAlive(0x80000u) != 0) {
                    any_done = 1;
                    *obj &= 0x7FFFFFFFu;
                    G_U32(0x004A3E18u) = 0x3Cu;
                }
            } else if (sub == 0x08000000u) {
                if ((*(uint8_t *)(uintptr_t)(stealer + 0x2E) & 0x10u) != 0 &&
                    reimpl_Obj_AreNoStealersWithFlagAlive(0x100000u) != 0) {
                    any_done = 1;
                    *obj &= 0x7FFFFFFFu;
                    G_U32(0x004A3E18u) = 0x3Cu;
                }
            }
        } else if (sub == 0x20000000u) {
            if ((*(uint8_t *)(uintptr_t)(stealer + 0x2D) & 8u) != 0 &&
                reimpl_Obj_AreNoStealersWithFlagAlive(0x800u) != 0) {
                any_done = 1;
                *obj &= 0x7FFFFFFFu;
            }
        } else if (sub == 0x40000000u) {
            if (G_U32(0x0045D18Cu) == 0) {
                any_done = 1;
                *obj &= 0x7FFFFFFFu;
            }
        } else if (sub == 0x80000000u) {
            if ((obj[1] & 0xFFFFu) <= G_U32(0x00472D4Cu)) {
                any_done = 1;
                *obj &= 0x7FFFFFFFu;
            }
        }
        obj = reimpl_Obj_FindNextByType(obj);
    }
    if (any_done && (killer_id & 0xFFC00000u) != 0) {
        uint32_t *term = CALL_TERM_BY_ID(killer_id);
        CALL_VOICE_QUEUE((void *)0x00478508u, term, 0, 0, 0, 0, NULL, 0);
    }
}
AB_WRAP_V2(0x0040B700u, Obj_OnStealerKilled, int32_t, uint32_t)

/* =========================================================================
 * @va 0x0040B840 @name Obj_AreNoStealersWithFlagAlive @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Obj_AreNoStealersWithFlagAlive(uint32_t flag) {
    uint32_t *st = (uint32_t *)(uintptr_t)0x004717E0u;
    while (st < (uint32_t *)(uintptr_t)0x00472000u) {
        if ((*st & 0x80800000u) == 0x80000000u && (st[0x0B] & flag) != 0) {
            return 0;
        }
        st += 0x1A;
    }
    return 1;
}
AB_WRAP_R1(0x0040B840u, Obj_AreNoStealersWithFlagAlive, uint8_t, uint32_t)

/* =========================================================================
 * @va 0x0040B870 @name Obj_FindFirstByType @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Obj_FindFirstByType(uint32_t type) {
    uint32_t *o = (uint32_t *)(uintptr_t)0x0046F6E8u;
    uint32_t want = type | 0x80000000u;
    while (o < (uint32_t *)(uintptr_t)0x0046F838u) {
        if ((*o & 0x8000000Fu) == want) return o;
        o += 7;
    }
    return NULL;
}
AB_WRAP_R1(0x0040B870u, Obj_FindFirstByType, uint32_t *, uint32_t)

/* =========================================================================
 * @va 0x0040B8A0 @name Obj_FindNextByType @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Obj_FindNextByType(uint32_t *cur) {
    uint32_t want = (*cur & 0x0Fu) | 0x80000000u;
    cur += 7;
    while (cur < (uint32_t *)(uintptr_t)0x0046F838u) {
        if ((*cur & 0x8000000Fu) == want) return cur;
        cur += 7;
    }
    return NULL;
}
AB_WRAP_R1(0x0040B8A0u, Obj_FindNextByType, uint32_t *, uint32_t *)

/* =========================================================================
 * @va 0x0040B8E0 @name Obj_OnTerminatorDeath @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Obj_OnTerminatorDeath(uint32_t *term) {
    int hands_failed = 0;
    for (uint32_t *obj = reimpl_Obj_FindFirstByType(1u); obj != NULL; obj = reimpl_Obj_FindNextByType(obj)) {
        uint32_t p = obj[1];
        if ((p & 0x800u) == 0) {
            uint32_t bit = 1u;
            for (uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u; t != term; t += 0x2E) {
                bit <<= 1;
            }
            if ((p & bit) != 0) {
                G_U8(0x0045F29Cu) = 1;
                G_U32(0x0045D6E4u) = 4u;
            }
        } else if (G_U32(0x00472D44u) < (p & 0xFFu)) {
            G_U8(0x0045F29Cu) = 1;
            G_U32(0x0045D6E4u) = 2u;
        }
    }

    if (term[8] == 8u && reimpl_Obj_FindFirstByType(3u) != NULL) {
        int32_t fail = reimpl_Obj_CheckFlamerFailed();
        G_I32(0x0045D6E4u) = fail;
        if (fail != 0) G_U8(0x0045F29Cu) = 1;
    }

    int32_t need_hands = 0;
    int32_t free_hands = reimpl_Obj_CountFreeHandTerminators();
    for (uint32_t *obj = reimpl_Obj_FindFirstByType(9u); obj != NULL; obj = reimpl_Obj_FindNextByType(obj)) {
        if ((*obj & 0x800000u) != 0) need_hands += (int32_t)(obj[1] & 0xFFFFu);
    }
    if (need_hands != 0 && free_hands < need_hands) hands_failed = 1;

    if (free_hands == 0) {
        for (uint32_t *obj = reimpl_Obj_FindFirstByType(2u); obj != NULL; obj = reimpl_Obj_FindNextByType(obj)) {
            if ((*obj & 0x10u) == 0) hands_failed = 1;
        }
        for (uint32_t *obj = reimpl_Obj_FindFirstByType(7u); obj != NULL; obj = reimpl_Obj_FindNextByType(obj)) {
            if ((*obj & 0x10u) == 0) hands_failed = 1;
        }
    }
    if (hands_failed) {
        G_U8(0x0045F29Cu) = 1;
        G_U32(0x0045D6E4u) = 0x2000u;
    }
}
AB_WRAP_V1(0x0040B8E0u, Obj_OnTerminatorDeath, uint32_t *)

/* =========================================================================
 * @va 0x0040BA30 @name Obj_CheckFlamerFailed @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Obj_CheckFlamerFailed(void) {
    int any_flamer = 0;
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((*t & 0x80800000u) == 0x80000000u && t[8] == 8u) {
            any_flamer = 1;
            if (t[0x0E] != 0 || t[0x1B] != 0 || CALL_OBJ_COUNT_ALIVE(4u) != 0) return 0;
        }
        t += 0x2E;
    }
    return any_flamer ? 0x1000 : 8;
}
AB_WRAP_R0(0x0040BA30u, Obj_CheckFlamerFailed, int32_t)

/* =========================================================================
 * @va 0x0040BAB0 @name Obj_CountFreeHandTerminators @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Obj_CountFreeHandTerminators(void) {
    int32_t count = 0;
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((*t & 0x80800000u) == 0x80000000u && (t[9] == 0u || t[9] == 9u)) {
            count++;
        }
        t += 0x2E;
    }
    return count;
}
AB_WRAP_R0(0x0040BAB0u, Obj_CountFreeHandTerminators, int32_t)

/* =========================================================================
 * @va 0x0040BAF0 @name Obj_EvaluateAll @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Obj_EvaluateAll(void) {
    if (G_U32(0x004A3E18u) != 0) G_U32(0x004A3E18u) = G_U32(0x004A3E18u) - 1u;

    int32_t incomplete = 0;
    uint32_t reach_mask = 0;
    uint32_t reach_count = 0;
    uint32_t reach_spec = 0;
    int has_reach = 0;

    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        t[10] &= 0xFFBFFFFFu;
        t += 0x2E;
    }

    uint32_t *obj = (uint32_t *)(uintptr_t)0x0046F6E8u;
    while (obj < (uint32_t *)(uintptr_t)0x0046F838u) {
        uint32_t flags = *obj;
        if ((flags & 0x80000000u) != 0) {
            uint32_t p = obj[1];
            int done = 0;
            int announce = 0;
            switch (flags & 0x0Fu) {
            case 1:
                if ((p & 0x80000000u) == 0) {
                    done = 1;
                } else {
                    reach_spec = p & 0xFFFu;
                    uint32_t bit = 1u;
                    uint32_t *u = (uint32_t *)(uintptr_t)0x00472008u;
                    while (u < (uint32_t *)(uintptr_t)0x00472738u) {
                        if ((((uint8_t *)u)[3] & 0x80u) != 0 &&
                            reimpl_Obj_IsEntityInRectInset((uint32_t)(uintptr_t)u, (int32_t *)(obj + 3)) != 0) {
                            reach_mask |= bit;
                            G_U32(0x0049ECD4u) = ((uint8_t *)u)[0x86];
                            reach_count++;
                            u[10] |= 0x400000u;
                        }
                        u += 0x2E;
                        bit <<= 1;
                    }
                    done = 1;
                    has_reach = 1;
                }
                break;
            case 2:
            case 4:
            case 7:
                if ((flags & 0x10u) != 0) done = 1;
                break;
            case 3:
            case 5:
                break;
            case 6:
                if (G_U32(0x0045D6C8u) == 0) {
                    G_U32(0x004A281Cu) = 0;
                    G_U32(0x004A5048u) = 0;
                    G_U32(0x0045D6C8u) = (p & 0xFFFFu) * 60000u;
                    G_U32(0x00483C68u) = G_U32(0x0045D6C8u) - 75000u;
                    if ((p & 0x40000000u) != 0) G_U32(0x004A5048u) = 1u;
                }
                if ((p & 0x80000000u) != 0 && G_U32(0x0045D6C8u) < G_U32(0x0045D6C4u)) {
                    done = 1;
                }
                if ((p & 0x40000000u) != 0) {
                    done = 1;
                    if (G_U32(0x0045D6C8u) < G_U32(0x0045D6C4u)) {
                        if ((*obj & 0x400000u) == 0) {
                            G_U8(0x0045F29Cu) = 1;
                            G_U32(0x0045D6E4u) = 0x20u;
                        } else {
                            G_U32(0x00472928u) |= 0x80000000u;
                        }
                    } else if (G_U32(0x00483C68u) < G_U32(0x0045D6C4u)) {
                        CALL_VOICE_QUEUE((void *)0x00478DE8u, (void *)2, 0, 0, 0, 0, NULL, 0);
                        G_U32(0x00483C68u) += G_U32(0x0045D6CCu) * 0x1Eu;
                    }
                }
                break;
            case 8:
                if (reimpl_Obj_AnyTileInRectHasFlag((int32_t *)(obj + 3), 4u) == 0) {
                    done = 1;
                } else {
                    G_U8(0x0045F29Cu) = 1;
                    G_U32(0x0045D6E4u) = 0x40u;
                }
                break;
            case 9: {
                uint32_t carried = (uint32_t)reimpl_Obj_CountCarriedObjects(p >> 16, flags & 0x800000u);
                if (carried < (p & 0xFFFFu)) {
                    *obj &= 0xFFFFFFEFu;
                    if ((uint32_t)CALL_OBJ_COUNT_ALIVE(p >> 16) < (p & 0xFFFFu)) {
                        G_U8(0x0045F29Cu) = 1;
                        G_U32(0x0045D6E4u) = 0x200u;
                    }
                } else {
                    done = 1;
                    if ((*obj & 0x10u) == 0) {
                        announce = 1;
                        *obj |= 0x10u;
                    }
                }
                break;
            }
            default:
                done = 1;
                break;
            }
            if (done) {
                if (announce) CALL_VOICE_QUEUE((void *)0x00478508u, (void *)1, 0, 0, 0, 0, NULL, 0);
            } else {
                incomplete++;
            }
        }
        obj += 7;
    }

    if (has_reach) {
        if ((reach_spec & 0x800u) != 0 && reach_count < (reach_spec & 0x3FFu)) incomplete++;
        if ((reach_spec & 0x400u) != 0 && (int32_t)reach_count < G_I32(0x00472D44u)) incomplete++;
        if ((reach_spec & 0xC00u) == 0 && (reach_mask & reach_spec) != reach_spec) incomplete++;
    }
    if (incomplete == 0 && G_U32(0x004A3E18u) == 0) {
        G_U8(0x0045F29Cu) = 1;
        G_U32(0x0045D6E4u) = 0x80u;
        if ((G_U32(0x00472928u) & 0x200000u) != 0 && G_U32(0x0049ECD4u) != G_U32(0x0047A98Cu)) {
            G_U32(0x0045D6E4u) = 0x4000u;
        }
    }
    return G_U8(0x0045F29Cu) != 0 ? 1 : 0;
}
AB_WRAP_R0(0x0040BAF0u, Obj_EvaluateAll, uint8_t)

/* =========================================================================
 * @va 0x0040BE80 @name Obj_SaveStateToBuffer @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Obj_SaveStateToBuffer(int32_t buf) {
    uint32_t *dst = (uint32_t *)(uintptr_t)(buf + 0x128);
    uint32_t *src = (uint32_t *)(uintptr_t)0x0046F6E8u;
    while (src < (uint32_t *)(uintptr_t)0x0046F838u) {
        dst[0] = src[0];
        dst[1] = src[1];
        dst += 2;
        src += 7;
    }
}

static AbSlot *s_ab_Obj_SaveStateToBuffer;
static void __cdecl ab_Obj_SaveStateToBuffer(int32_t buf) {
    int full = 0;
    if (!ab_enter(s_ab_Obj_SaveStateToBuffer, &full)) {
        reimpl_Obj_SaveStateToBuffer(buf);
        return;
    }
    ab_track_ptr((void *)(uintptr_t)(buf + 0x128), 0x60u);
    ab_before_orig(s_ab_Obj_SaveStateToBuffer, full);
    ((void (__cdecl *)(int32_t))0x0040BE80u)(buf);
    ab_after_orig(s_ab_Obj_SaveStateToBuffer, full);
    reimpl_Obj_SaveStateToBuffer(buf);
    ab_after_reimpl(s_ab_Obj_SaveStateToBuffer, full, 0, 0);
}

/* =========================================================================
 * @va 0x0040BEB0 @name Obj_IsObjectInDropZone @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Obj_IsObjectInDropZone(uint32_t item) {
    uint32_t *obj = reimpl_Obj_FindFirstByType(2u);
    while (obj != NULL) {
        if (reimpl_Obj_IsEntityInRect(item, (int32_t *)(obj + 3)) != 0 &&
            (*(uint8_t *)(uintptr_t)(item + 0x21) != 6u || (*(uint8_t *)(uintptr_t)(item + 1) & 2u) != 0)) {
            return 1;
        }
        obj = reimpl_Obj_FindNextByType(obj);
    }
    return 0;
}
AB_WRAP_R1(0x0040BEB0u, Obj_IsObjectInDropZone, uint8_t, uint32_t)

/* =========================================================================
 * @va 0x0040BF10 @name Obj_IsBurnZoneVisible @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Obj_IsBurnZoneVisible(void) {
    int32_t map_w = G_I32(0x0046050Cu);
    uint32_t *obj = reimpl_Obj_FindFirstByType(3u);
    while (obj != NULL) {
        uint32_t *row_ptr = (uint32_t *)(uintptr_t)0x00467A48u + ((int32_t)obj[4] >> 16) * (map_w + 1);
        int32_t h = (int32_t)obj[6] >> 16;
        if (h != 0) {
            int32_t w = (int32_t)obj[5] >> 16;
            for (int32_t r = h; r != 0; --r) {
                if (w != 0) {
                    uint32_t *p = row_ptr + (w - 1);
                    for (int32_t c = w; c != 0; --c, --p) {
                        if ((((uint8_t *)p)[3] & 0x80u) != 0) return 1;
                    }
                }
                row_ptr += map_w;
            }
        }
        obj = reimpl_Obj_FindNextByType(obj);
    }
    return 0;
}
AB_WRAP_R0(0x0040BF10u, Obj_IsBurnZoneVisible, uint8_t)

/* =========================================================================
 * @va 0x00416830 @name Briefing_StartObjectiveWalkthrough @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Briefing_StartObjectiveWalkthrough(uint32_t unit) {
    CALL_VOICE_STOP();
    G_U32(0x0045D8A4u) = 0;
    G_U32(0x004A2748u) = unit;
    reimpl_Briefing_AdvanceNextObjective();
}
AB_WRAP_V1(0x00416830u, Briefing_StartObjectiveWalkthrough, uint32_t)

/* =========================================================================
 * @va 0x00416850 @name Briefing_TickObjectiveWalkthrough @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Briefing_TickObjectiveWalkthrough(void) {
    if (G_PTR(0x0045D8A0u) == NULL && G_I32(0x0045D8A4u) > 1) return 0;

    if (G_U8(0x004A274Cu) != 0) {
        if (CALL_SCANNER_PAN_DONE() != 0) {
            uint32_t *cur = (uint32_t *)G_PTR(0x0045D8A0u);
            uint32_t *next = reimpl_Briefing_FindNextActiveObjective(cur + 7);
            if (next != NULL && reimpl_Briefing_EncodeObjectiveSpeechId(next) == G_U32(0x004A2738u)) {
                *cur &= 0xFFBFFFFFu;
                G_SET_PTR(0x0045D8A0u, next);
                reimpl_Briefing_FocusMapOnObjective(next);
            } else if (G_U8(0x004A2734u) == 0) {
                *cur &= 0xFFBFFFFFu;
                G_U8(0x004A274Cu) = 0;
            }
        }
    }

    if (G_U8(0x004A2734u) != 0) {
        if (CALL_VOICE_BUSY() == 0) {
            G_U8(0x004A2734u) = 0;
            G_I32(0x0045D8A4u) = G_I32(0x0045D8A4u) + 1;
        }
    }

    if (G_U8(0x004A2734u) == 0 && G_U8(0x004A274Cu) == 0) {
        if (G_PTR(0x0045D8A0u) != NULL) {
            G_SET_PTR(0x0045D8A0u, (uint32_t *)G_PTR(0x0045D8A0u) + 7);
        }
        return reimpl_Briefing_AdvanceNextObjective();
    }
    return 1;
}
AB_WRAP_R0(0x00416850u, Briefing_TickObjectiveWalkthrough, uint8_t)

/* =========================================================================
 * @va 0x00416920 @name Briefing_AdvanceNextObjective @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Briefing_AdvanceNextObjective(void) {
    if (G_I32(0x0045D8A4u) == 0) {
        if ((uint8_t)CALL_VOICE_QUEUE((void *)0x0045DA30u, G_PTR(0x004A2748u), 0, 0, 0, 0, NULL, 0) != 0) {
            G_U8(0x004A2734u) = 1;
            G_U8(0x004A274Cu) = 0;
            G_SET_PTR(0x0045D8A0u, (uint32_t *)G_PTR(0x0045D8A0u) - 7);
            return 1;
        }
        CALL_VOICE_STOP();
        return 1;
    }

    uint32_t *start = (G_I32(0x0045D8A4u) == 1)
                    ? (uint32_t *)(uintptr_t)0x0046F6E8u
                    : (uint32_t *)G_PTR(0x0045D8A0u);
    uint32_t *found = reimpl_Briefing_FindNextActiveObjective(start);
    G_SET_PTR(0x0045D8A0u, found);
    if (!found) {
        reimpl_Briefing_StopObjectiveWalkthrough();
        return 0;
    }
    G_U32(0x004A2738u) = reimpl_Briefing_EncodeObjectiveSpeechId(found);
    G_U8(0x004A274Cu) = reimpl_Briefing_FocusMapOnObjective(found);
    uint8_t spoke = CALL_BRIEF_SPEAK(found);
    G_U8(0x004A2734u) = spoke;
    if (spoke == 0) CALL_DEBUG_BREAK();
    return 1;
}
AB_WRAP_R0(0x00416920u, Briefing_AdvanceNextObjective, uint8_t)

/* =========================================================================
 * @va 0x004169F0 @name Briefing_FindNextActiveObjective @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Briefing_FindNextActiveObjective(uint32_t *start) {
    while (start < (uint32_t *)(uintptr_t)0x0046F838u) {
        if ((*start & 0x80000010u) == 0x80000000u) return start;
        start += 7;
    }
    return NULL;
}
AB_WRAP_R1(0x004169F0u, Briefing_FindNextActiveObjective, uint32_t *, uint32_t *)

/* =========================================================================
 * @va 0x00416A30 @name Briefing_FocusMapOnObjective @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Briefing_FocusMapOnObjective(uint32_t *obj) {
    if ((*obj & 0x40000000u) == 0) return 0;
    uint32_t *next = reimpl_Briefing_FindNextActiveObjective(obj + 7);
    int32_t hold = 0;
    if (next != NULL && reimpl_Briefing_EncodeObjectiveSpeechId(next) == G_U32(0x004A2738u)) {
        hold = 5;
    }
    CALL_SCANNER_PAN(((int32_t)obj[5] >> 1) + (int32_t)obj[3],
                     ((int32_t)obj[6] >> 1) + (int32_t)obj[4], 10, hold);
    *obj |= 0x400000u;
    return 1;
}
AB_WRAP_R1(0x00416A30u, Briefing_FocusMapOnObjective, uint8_t, uint32_t *)

/* =========================================================================
 * @va 0x00416AC0 @name Briefing_StopObjectiveWalkthrough @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Briefing_StopObjectiveWalkthrough(void) {
    uint32_t *o = (uint32_t *)(uintptr_t)0x0046F6E8u;
    while (o < (uint32_t *)(uintptr_t)0x0046F838u) {
        *o &= 0xFFBFFFFFu;
        o += 7;
    }
    CALL_VOICE_STOP();
    G_U8(0x004A2734u) = 0;
    G_U8(0x004A274Cu) = 0;
    G_SET_PTR(0x0045D8A0u, NULL);
}
AB_WRAP_V0(0x00416AC0u, Briefing_StopObjectiveWalkthrough)

/* =========================================================================
 * @va 0x00416B70 @name Briefing_EncodeObjectiveSpeechId @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Briefing_EncodeObjectiveSpeechId(uint32_t *obj) {
    uint32_t p = obj[1];
    uint32_t ret = 0;
    switch (*obj & 0x0Fu) {
    case 1: {
        uint32_t mask = p & 0x3FFu;
        G_U32(0x004A273Cu) = mask;
        G_U32(0x004A2744u) = mask;
        if ((p & 0x80000000u) == 0) {
            ret = (mask << 16) | 8u;
            if ((p & 0x400u) != 0) ret = 9u;
            if ((p & 0x800u) != 0) return (mask > 1u) ? 0x0Au : 0x24u;
        } else {
            ret = (mask << 16) | 2u;
            if ((p & 0x400u) != 0) ret = 4u;
            if ((p & 0x800u) != 0) return (mask > 1u) ? 0x06u : 0x22u;
        }
        break;
    }
    case 2:
        G_U32(0x004A2740u) = p & 0xFFu;
        return ((p & 0xFFu) << 16) | 0x0Cu;
    case 3:
        return 0x10u;
    case 4:
        return 0x12u;
    case 5: {
        uint32_t sub = p & 0xFF000000u;
        if (sub == 0x08000000u) return 0x18u;
        if (sub == 0x02000000u) return 0x19u;
        if (sub == 0x20000000u) return 0x16u;
        if (sub == 0x10000000u) return 0x17u;
        if (sub == 0x40000000u) return 0x15u;
        if (sub == 0x80000000u) {
            G_U32(0x004A2744u) = p & 0xFFFFu;
            return 0x14u;
        }
        return ret;
    }
    case 6:
        G_U32(0x004A2744u) = p & 0xFFFFu;
        return ((p & 0x40000000u) != 0) ? 0x1Bu : 0x1Au;
    case 7:
        return ((p & 0x40000000u) != 0) ? 0x1Eu : 0x1Cu;
    case 8:
        return 0x20u;
    case 9: {
        uint32_t cnt = p & 0xFFFFu;
        uint32_t ot = (p & 0xFF0000u) >> 16;
        G_U32(0x004A2744u) = cnt;
        G_U32(0x004A2740u) = ot;
        ret = (ot << 16) | 0x0Eu;
        if (cnt != 1u) return ret | 1u;
        break;
    }
    }
    return ret;
}
AB_WRAP_R1(0x00416B70u, Briefing_EncodeObjectiveSpeechId, uint32_t, uint32_t *)

void reimpl_register_objectives(void) {
    AB_REG(0x0040B210u, Obj_OnDoorStateChanged, 0);
    AB_REG(0x0040B350u, Obj_OnObjectMovedOrDropped, 0);
    AB_REG(0x0040B440u, Obj_IsEntityInRect, 1);
    AB_REG(0x0040B480u, Obj_IsEntityInRectInset, 1);
    AB_REG(0x0040B4E0u, Obj_CountCarriedObjects, 0);
    AB_REG(0x0040B560u, Obj_OnSwitchToggled, 0);
    AB_REG(0x0040B600u, Obj_OnTileBurned, 0);
    AB_REG(0x0040B690u, Obj_AnyTileInRectHasFlag, 1);
    AB_REG(0x0040B700u, Obj_OnStealerKilled, 0);
    AB_REG(0x0040B840u, Obj_AreNoStealersWithFlagAlive, 1);
    AB_REG(0x0040B870u, Obj_FindFirstByType, 1);
    AB_REG(0x0040B8A0u, Obj_FindNextByType, 1);
    AB_REG(0x0040B8E0u, Obj_OnTerminatorDeath, 0);
    AB_REG(0x0040BA30u, Obj_CheckFlamerFailed, 1);
    AB_REG(0x0040BAB0u, Obj_CountFreeHandTerminators, 1);
    AB_REG(0x0040BAF0u, Obj_EvaluateAll, 0);
    AB_REG(0x0040BE80u, Obj_SaveStateToBuffer, 1);
    AB_REG(0x0040BEB0u, Obj_IsObjectInDropZone, 1);
    AB_REG(0x0040BF10u, Obj_IsBurnZoneVisible, 1);
    AB_REG(0x00416830u, Briefing_StartObjectiveWalkthrough, 0);
    AB_REG(0x00416850u, Briefing_TickObjectiveWalkthrough, 0);
    AB_REG(0x00416920u, Briefing_AdvanceNextObjective, 0);
    AB_REG(0x004169F0u, Briefing_FindNextActiveObjective, 1);
    AB_REG(0x00416A30u, Briefing_FocusMapOnObjective, 0);
    AB_REG(0x00416AC0u, Briefing_StopObjectiveWalkthrough, 0);
    AB_REG(0x00416B70u, Briefing_EncodeObjectiveSpeechId, 0);
}
