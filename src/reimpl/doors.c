/*
 * doors.c - Phase 2 Batch 3A: Doors subsystem (14/14 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"

#include <stdint.h>
#include <stddef.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))

typedef int32_t   (__cdecl *fn_set_hulk_ptr_t)(int32_t ent);
typedef uint32_t  (__cdecl *fn_step_hulk_ptr_t)(uint32_t ptr, uint32_t dir);
typedef uint32_t  (__cdecl *fn_rand_tracked_t)(uint32_t tag);
typedef uint32_t *(__cdecl *fn_find_term_between_t)(int32_t p1, int32_t p2);
typedef uint32_t *(__cdecl *fn_find_stealer_between_t)(uint32_t p1, uint32_t p2);
typedef uint32_t *(__cdecl *fn_find_stealer_between2_t)(int32_t p1, int32_t p2);
typedef void      (__cdecl *fn_stealer_kill_t)(uint32_t *stealer, uint32_t cause, int32_t arg3);
typedef uint32_t  (__cdecl *fn_obj_door_changed_t)(uint32_t *door);
typedef int32_t   (__cdecl *fn_audio_play3d_t)(int32_t id, int32_t prio, uint32_t x, uint32_t y, int32_t vol, int32_t group_id);
typedef uint32_t *(__cdecl *fn_term_by_id_t)(uint32_t unit_id);
typedef uint32_t  (__cdecl *fn_voice_queue_t)(void *msg, void *unit, uint32_t a3, uint32_t a4, int32_t a5, uint32_t a6, void *a7, uint32_t a8);
typedef uint32_t  (__cdecl *fn_weapon_ai_fire_t)(int32_t mode, uint32_t *target, uint32_t *unit);
typedef void      (__cdecl *fn_term_breach_anim_t)(void *unit);

#define CALL_SET_HULK_PTR       ((fn_set_hulk_ptr_t)SH_FN(0x0041C6E0u))
#define CALL_STEP_HULK_PTR      ((fn_step_hulk_ptr_t)SH_FN(0x0041E200u))
#define CALL_RAND_TRACKED       ((fn_rand_tracked_t)SH_FN(0x00429BD0u))
#define CALL_FIND_TERM_BETWEEN  ((fn_find_term_between_t)SH_FN(0x0041FD80u))
#define CALL_FIND_STEALER_BTW   ((fn_find_stealer_between_t)SH_FN(0x00432680u))
#define CALL_FIND_STEALER_BTW2  ((fn_find_stealer_between2_t)SH_FN(0x00432730u))
#define CALL_STEALER_KILL       ((fn_stealer_kill_t)SH_FN(0x00410BE0u))
#define CALL_OBJ_DOOR_CHANGED   ((fn_obj_door_changed_t)SH_FN(0x0040B210u))
#define CALL_AUDIO_PLAY3D       ((fn_audio_play3d_t)SH_FN(0x0040AA50u))
#define CALL_TERM_BY_ID         ((fn_term_by_id_t)SH_FN(0x0041FD60u))
#define CALL_VOICE_QUEUE        ((fn_voice_queue_t)SH_FN(0x0041ACE0u))
#define CALL_WEAPON_AI_FIRE     ((fn_weapon_ai_fire_t)SH_FN(0x0040E610u))
#define CALL_TERM_BREACH_ANIM   ((fn_term_breach_anim_t)SH_FN(0x00424720u))

static void    __cdecl reimpl_Door_MarkTileFlags(void);
static void    __cdecl reimpl_Door_Close(uint32_t *door, uint32_t unit_id);
static uint8_t __cdecl reimpl_Door_Damage(int32_t door, int32_t dmg);
static uint8_t __cdecl reimpl_Door_TryBreach(uint32_t unit_id, int32_t door_type, uint32_t *door);

/* =========================================================================
 * @va 0x00432DB0 @name Door_InitAll @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Door_InitAll(void) {
    uint32_t *door = (uint32_t *)(uintptr_t)0x0046EF78u;
    for (int i = 0; i < 0x29; ++i, door += 9) {
        if ((*door & 0x80000000u) != 0) {
            uint32_t dtype = *door & 0xF00u;
            CALL_SET_HULK_PTR((int32_t)(uintptr_t)door);
            uint32_t aux_off = (uint32_t)(G_I32(0x0049DBB4u) * 4);
            *(uint32_t *)(uintptr_t)(door[3] + aux_off) |= 0x2000000u;
            uint32_t other_tile = CALL_STEP_HULK_PTR(door[3], *door & 0xC0u);
            door[4] = other_tile;
            *(uint32_t *)(uintptr_t)(other_tile + aux_off) |= 0x1000000u;

            if (dtype == 0x500u) {
                if ((G_U32(0x00472928u) & 0x40000u) != 0) {
                    dtype = 0x700u;
                    door[8] = (CALL_RAND_TRACKED(0x14u) & 0x7Fu) + 1000u;
                    *door = (*door & 0xFFFFB0FFu) | 0x703u;
                } else {
                    door[8] = (CALL_RAND_TRACKED(0x15u) & 0x7Fu) + 200u;
                }
            } else if (dtype == 0x700u || dtype == 0x4700u) {
                door[8] = (CALL_RAND_TRACKED(0x13u) & 0x7Fu) + 500u;
            } else {
                door[8] = (CALL_RAND_TRACKED(0x15u) & 0x7Fu) + 200u;
            }

            if (G_I32(0x00472920u) == 2) {
                if (dtype == 0x100u || dtype == 0x200u || dtype == 0x300u) {
                    *door = (*door & 0xFFFFDFFFu) | 0x40000u;
                }
                *door |= 0x1000u;
            }
        }
    }
    reimpl_Door_MarkTileFlags();
}
AB_WRAP_V0(0x00432DB0u, Door_InitAll)

/* =========================================================================
 * @va 0x00432EE0 @name Door_MarkTileFlags @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Door_MarkTileFlags(void) {
    uint32_t *door = (uint32_t *)(uintptr_t)0x0046EF78u;
    for (int i = 0; i < 0x29; ++i, door += 9) {
        uint32_t flags = *door;
        uint32_t dtype = flags & 0xF00u;
        if ((flags & 0x80000000u) != 0 &&
            (((flags & 0x800000u) == 0 || dtype == 0x800u) && ((flags & 0x3Fu) != 3u))) {
            *(uint32_t *)(uintptr_t)door[3] |= 8u;
            *(uint32_t *)(uintptr_t)door[4] |= 8u;
            if (dtype <= 0x400u) {
                if (dtype == 0x400u) {
                    *(uint32_t *)(uintptr_t)door[3] |= 0x80u;
                } else if (dtype == 0x200u) {
                    *(uint32_t *)(uintptr_t)door[3] |= 0x40u;
                }
            } else {
                if (dtype == 0x500u || dtype == 0x600u) {
                    *(uint32_t *)(uintptr_t)door[3] |= 0x40u;
                } else if (dtype == 0x800u) {
                    *(uint32_t *)(uintptr_t)door[3] |= 0x80u;
                    *(uint32_t *)(uintptr_t)door[3] |= 0x40u;
                }
            }
        }
    }
}
AB_WRAP_V0(0x00432EE0u, Door_MarkTileFlags)

/* =========================================================================
 * @va 0x00432F80 @name Door_HandleAll @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Door_HandleAll(void) {
    uint32_t *door = (uint32_t *)(uintptr_t)0x0046EF78u;
    uint32_t flags = *door;
    while ((flags & 0xC0000000u) != 0) {
        uint32_t anim = flags & 0x3Fu;
        uint32_t dtype = flags & 0xF00u;
        if (anim != 0) {
            if (anim < 3u) {
                uint32_t next_anim;
                if ((flags & 0x20000u) == 0) {
                    if ((*(uint8_t *)(uintptr_t)door[3] & 0x10u) != 0 &&
                        (*(uint8_t *)(uintptr_t)door[4] & 0x10u) != 0 &&
                        CALL_FIND_TERM_BETWEEN((int32_t)door[3], (int32_t)door[4]) != NULL) {
                        flags |= 0x20000u;
                        next_anim = 3u;
                    } else {
                        next_anim = anim - 1u;
                        if (next_anim == 0) {
                            CALL_OBJ_DOOR_CHANGED(door);
                            if (dtype != 0x400u &&
                                (*(uint8_t *)(uintptr_t)door[3] & 4u) != 0 &&
                                (*(uint8_t *)(uintptr_t)door[4] & 4u) != 0) {
                                uint32_t *st = CALL_FIND_STEALER_BTW(door[3], door[4]);
                                if (st != NULL) {
                                    CALL_STEALER_KILL(st, 0x100000u, 0);
                                }
                            }
                        }
                    }
                } else {
                    next_anim = anim + 1u;
                    if (next_anim == 3u) {
                        CALL_OBJ_DOOR_CHANGED(door);
                        if (dtype == 0x400u) {
                            flags &= 0xFFFDFFFFu;
                            next_anim = anim;
                        } else {
                            if (dtype == 0x200u || dtype == 0x500u || dtype == 0x600u || dtype == 0x800u) {
                                *(uint32_t *)(uintptr_t)door[3] &= 0xFFFFFF3Fu;
                            }
                            *(uint32_t *)(uintptr_t)door[3] &= 0xFFFFFFF7u;
                            *(uint32_t *)(uintptr_t)door[4] &= 0xFFFFFFF7u;
                        }
                    }
                }
                *door = (flags & 0xFFFFFFC0u) | next_anim;
            } else if ((flags & 0x4000u) != 0) {
                uint32_t occ = *(uint32_t *)(uintptr_t)door[3] | *(uint32_t *)(uintptr_t)door[4];
                uint32_t mask = occ & 0x14u;
                if ((occ & 4u) != 0 && CALL_FIND_STEALER_BTW2((int32_t)door[3], (int32_t)door[4]) == NULL) {
                    mask = occ & 0x10u;
                }
                if (mask == 0x10u && CALL_FIND_TERM_BETWEEN((int32_t)door[3], (int32_t)door[4]) == NULL) {
                    mask = 0;
                }
                if (mask == 0) {
                    reimpl_Door_Close(door, door[7]);
                }
            }
        }
        door += 9;
        flags = *door;
    }
}
AB_WRAP_V0(0x00432F80u, Door_HandleAll)

/* =========================================================================
 * @va 0x00433170 @name Door_FindAdjacentToTile @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Door_FindAdjacentToTile(uint32_t tile_ptr) {
    uint32_t *door = (uint32_t *)(uintptr_t)0x0046EF78u;
    int32_t map_w = G_I32(0x0046050Cu);
    for (;;) {
        if (((uint8_t *)door)[3] < 0x80u) return NULL;
        uint32_t t = door[3];
        if (t == tile_ptr) return door;
        switch (*door & 0xC0u) {
        case 0x00u: t += (uint32_t)(map_w * -4); break;
        case 0x40u: t += 4u; break;
        case 0x80u: t += (uint32_t)(map_w * 4); break;
        case 0xC0u: t -= 4u; break;
        }
        if (t == tile_ptr) return door;
        door += 9;
    }
}
AB_WRAP_R1(0x00433170u, Door_FindAdjacentToTile, uint32_t *, uint32_t)

/* =========================================================================
 * @va 0x004332C0 @name Door_Open @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Door_Open(uint32_t *door, uint32_t unit_id) {
    uint32_t flags = *door;
    if ((flags & 0xC0000000u) == 0) return;
    uint32_t dtype = flags & 0xF00u;
    if (dtype == 0x800u || (flags & 0x800000u) != 0) return;

    if ((unit_id & 0x200000u) == 0) {
        if (dtype == 0x600u || dtype == 0x500u) {
            flags |= 0x820003u;
            *(uint32_t *)(uintptr_t)door[3] &= 0xFFFFFF3Fu;
        }
    } else if (dtype == 0x300u) {
        flags |= 0x820003u;
    }

    if ((flags & 0x3Fu) == 0) flags += 1u;
    *door = flags | 0x20000u;
    door[7] = unit_id;
    if ((flags & 0x800000u) != 0) {
        CALL_AUDIO_PLAY3D(0x11, 0x14, door[1], door[2], 0x7FFF, (int32_t)(uintptr_t)door);
    } else {
        CALL_AUDIO_PLAY3D(0x0B, 0x14, door[1], door[2], 0x7700, (int32_t)(uintptr_t)door);
    }
}
AB_WRAP_V2(0x004332C0u, Door_Open, uint32_t *, uint32_t)

/* =========================================================================
 * @va 0x00433380 @name Door_CanUnitPass @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Door_CanUnitPass(uint32_t *door, uint32_t unit_id, uint32_t unit_tile) {
    if ((G_U8(0x004A2849u) & 0x20u) != 0) return 1;
    uint32_t flags = *door;
    if ((flags & 0xC0000000u) == 0) return 1;
    uint32_t dtype = flags & 0xF00u;
    if (dtype == 0x800u) return 0;
    if ((flags & 0x800000u) != 0) return 1;
    if (unit_id == 0x100000u) return 0;

    if (unit_id == 0x200000u) {
        if (dtype == 0x200u || dtype == 0x600u || dtype == 0x500u) return 0;
        if (dtype == 0x300u) {
            if (reimpl_Door_Damage((int32_t)(uintptr_t)door, 1) == 0) return 0;
            if (G_I32(0x00472D44u) > 1) {
                CALL_VOICE_QUEUE((void *)0x00478DA8u, (void *)2, 0, 0, 0, 0, NULL, 0);
            }
        }
    } else {
        if (dtype == 0x400u) return 0;
        uint32_t *term = CALL_TERM_BY_ID(unit_id);
        if (dtype == 0x700u && door[3] != unit_tile) {
            if (reimpl_Door_TryBreach(unit_id, 0x700, door) != 0) return 1;
            CALL_VOICE_QUEUE((void *)0x00478C08u, term, 0, 0, 0, 0, NULL, 0);
            return 0;
        }
        if (dtype == 0x600u || dtype == 0x500u) {
            if (reimpl_Door_TryBreach(unit_id, (int32_t)dtype, door) != 0) return 1;
            if ((((uint8_t *)term)[0x29] & 1u) == 0) {
                if ((uint8_t)CALL_VOICE_QUEUE((void *)0x00478C28u, term, 0, 0, 0, 0, NULL, 0) != 0) {
                    term[10] |= 0x100u;
                }
            }
            return 0;
        }
    }
    return 1;
}
AB_WRAP_R3(0x00433380u, Door_CanUnitPass, uint8_t, uint32_t *, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x00433520 @name Door_TryBreach @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Door_TryBreach(uint32_t unit_id, int32_t door_type, uint32_t *door) {
    uint32_t *term = CALL_TERM_BY_ID(unit_id);
    if (!term) return 0;
    uint32_t w0 = term[8];
    if (term[9] != 6u && w0 != 6u) {
        if ((w0 == 2u || w0 == 1u) &&
            door_type != 0x500 &&
            (((uint8_t *)term)[0x2A] & 2u) == 0 &&
            (*term & 0x8000000u) == 0) {
            CALL_WEAPON_AI_FIRE(8, door, term);
        }
        return 0;
    }

    CALL_TERM_BREACH_ANIM(term);
    uint32_t diff_idx = (uint32_t)G_U8(0x0045C84Eu) * 7u;
    int32_t dmg = 0;
    if (door_type == 0x500 || door_type == 0x4700) {
        dmg = (int32_t)*(const uint8_t *)(uintptr_t)(0x0045C92Du + diff_idx);
    } else if (door_type == 0x600) {
        dmg = (int32_t)*(const uint8_t *)(uintptr_t)(0x0045C92Bu + diff_idx);
    }
    if (reimpl_Door_Damage((int32_t)(uintptr_t)door, dmg) != 0) {
        CALL_AUDIO_PLAY3D(0x11, 0x14, door[1], door[2], 0x7FFF, (int32_t)(uintptr_t)door);
        return 1;
    }
    return 0;
}
AB_WRAP_R3(0x00433520u, Door_TryBreach, uint8_t, uint32_t, int32_t, uint32_t *)

/* =========================================================================
 * @va 0x00433610 @name Door_Damage @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Door_Damage(int32_t door, int32_t dmg) {
    int32_t hp = *(int32_t *)(uintptr_t)(door + 0x20) - dmg;
    *(int32_t *)(uintptr_t)(door + 0x20) = hp;
    if (hp < 1) {
        *(int32_t *)(uintptr_t)(door + 0x20) = 0;
        return 1;
    }
    return 0;
}
AB_WRAP_R2(0x00433610u, Door_Damage, uint8_t, int32_t, int32_t)

/* =========================================================================
 * @va 0x00433630 @name Door_Close @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Door_Close(uint32_t *door, uint32_t unit_id) {
    uint32_t flags = *door;
    if ((flags & 0xC0000000u) == 0 || (flags & 0x800000u) != 0) return;
    uint32_t dtype = flags & 0xF00u;
    if ((flags & 0x3Fu) == 3u) flags -= 1u;
    *door = flags & 0xFFFDFFFFu;
    CALL_AUDIO_PLAY3D(0x0B, 0x14, door[1], door[2], 0x7700, (int32_t)(uintptr_t)door);
    door[7] = unit_id;
    *(uint32_t *)(uintptr_t)door[3] |= 8u;
    *(uint32_t *)(uintptr_t)door[4] |= 8u;

    if ((unit_id & 0xFFC00000u) != 0 && (*door & 0x4000u) == 0) {
        if (dtype == 0x200u) {
            uint32_t *term = CALL_TERM_BY_ID(unit_id);
            CALL_VOICE_QUEUE((void *)0x00478D68u, term, 0, 0, 0, 0, NULL, 0);
            G_U32(0x0045D108u) = 1u;
            if ((G_U8(0x00472928u) & 1u) != 0) *door |= 0x4000u;
        }
        if (dtype == 0x300u) {
            uint32_t *term = CALL_TERM_BY_ID(unit_id);
            CALL_VOICE_QUEUE((void *)0x00478D88u, term, 0, 0, 0, 0, NULL, 0);
        }
    }
}
AB_WRAP_V2(0x00433630u, Door_Close, uint32_t *, uint32_t)

/* =========================================================================
 * @va 0x00433720 @name Door_FindAtTile @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Door_FindAtTile(int32_t tile_ptr) {
    uint32_t *door = (uint32_t *)(uintptr_t)0x0046EF78u;
    for (;;) {
        if (((uint8_t *)door)[3] < 0x80u) return NULL;
        if ((int32_t)door[3] == tile_ptr || (int32_t)door[4] == tile_ptr) return door;
        door += 9;
    }
}
AB_WRAP_R1(0x00433720u, Door_FindAtTile, uint32_t *, int32_t)

/* =========================================================================
 * @va 0x00433750 @name Door_FindIntactAtTile @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Door_FindIntactAtTile(int32_t tile_ptr) {
    uint32_t *door = (uint32_t *)(uintptr_t)0x0046EF78u;
    uint32_t *end = (uint32_t *)(uintptr_t)0x0046F53Cu;
    while (door < end) {
        if ((((uint8_t *)door)[2] & 0x80u) == 0) {
            if ((int32_t)door[3] == tile_ptr || (int32_t)door[4] == tile_ptr) return door;
        }
        door += 9;
    }
    return NULL;
}
AB_WRAP_R1(0x00433750u, Door_FindIntactAtTile, uint32_t *, int32_t)

/* =========================================================================
 * @va 0x004337B0 @name Door_FindBetweenTiles @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Door_FindBetweenTiles(int32_t p1, int32_t p2) {
    uint32_t *door = (uint32_t *)(uintptr_t)0x0046EF78u;
    for (;;) {
        if (((uint8_t *)door)[3] < 0x80u) return NULL;
        if (((int32_t)door[3] == p1 && (int32_t)door[4] == p2) ||
            ((int32_t)door[3] == p2 && (int32_t)door[4] == p1)) {
            return door;
        }
        door += 9;
    }
}
AB_WRAP_R2(0x004337B0u, Door_FindBetweenTiles, uint32_t *, int32_t, int32_t)

/* =========================================================================
 * @va 0x004337F0 @name Door_FindBetweenTilesAlt @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Door_FindBetweenTilesAlt(int32_t p1, int32_t p2) {
    uint32_t *door = (uint32_t *)(uintptr_t)0x0046EF78u;
    for (;;) {
        if (((uint8_t *)door)[3] < 0x80u) return NULL;
        if (((int32_t)door[3] == p1 && (int32_t)door[4] == p2) ||
            ((int32_t)door[3] == p2 && (int32_t)door[4] == p1)) {
            return door;
        }
        door += 9;
    }
}
AB_WRAP_R2(0x004337F0u, Door_FindBetweenTilesAlt, uint32_t *, int32_t, int32_t)

/* =========================================================================
 * @va 0x00433830 @name Door_DestroyByWeapon @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Door_DestroyByWeapon(uint32_t *door, uint32_t unit_id) {
    if (!door) return 0;
    uint32_t flags = *door;
    if ((flags & 0x80000000u) == 0) return 0;
    if ((flags & 0x800000u) != 0) return 0;
    if ((unit_id & 0x200000u) != 0) return 0;

    uint32_t dtype = flags & 0xF00u;
    if (dtype == 0x400u || dtype == 0x500u) return 0;
    if (dtype == 0x800u) {
        *door = flags | 0x801000u;
        *(uint32_t *)(uintptr_t)door[3] &= 0xFFFFFF7Fu;
    } else {
        *door = flags | 0x821003u;
        if (dtype == 0x600u) {
            *(uint32_t *)(uintptr_t)door[3] &= 0xFFFFFFBFu;
        }
    }
    door[7] = unit_id;
    CALL_OBJ_DOOR_CHANGED(door);
    return 1;
}
AB_WRAP_R2(0x00433830u, Door_DestroyByWeapon, uint8_t, uint32_t *, uint32_t)

void reimpl_register_doors(void) {
    AB_REG(0x00432DB0u, Door_InitAll, 0);
    AB_REG(0x00432EE0u, Door_MarkTileFlags, 0);
    AB_REG(0x00432F80u, Door_HandleAll, 0);
    AB_REG(0x00433170u, Door_FindAdjacentToTile, 1);
    AB_REG(0x004332C0u, Door_Open, 0);
    AB_REG(0x00433380u, Door_CanUnitPass, 0);
    AB_REG(0x00433520u, Door_TryBreach, 0);
    AB_REG(0x00433610u, Door_Damage, 0);
    AB_REG(0x00433630u, Door_Close, 0);
    AB_REG(0x00433720u, Door_FindAtTile, 1);
    AB_REG(0x00433750u, Door_FindIntactAtTile, 1);
    AB_REG(0x004337B0u, Door_FindBetweenTiles, 1);
    AB_REG(0x004337F0u, Door_FindBetweenTilesAlt, 1);
    AB_REG(0x00433830u, Door_DestroyByWeapon, 0);
}
