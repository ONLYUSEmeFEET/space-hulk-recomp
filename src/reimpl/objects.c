/*
 * objects.c - Phase 2 Batch 3B: Objects subsystem (22/22 functions).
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

typedef int32_t   (__cdecl *fn_set_hulk_ptr_t)(int32_t ent);
typedef uint32_t  (__cdecl *fn_rand_tracked_t)(uint32_t tag);
typedef int32_t   (__cdecl *fn_audio_play3d_t)(int32_t id, int32_t prio, uint32_t x, uint32_t y, int32_t vol, int32_t group_id);
typedef uint8_t   (__cdecl *fn_audio_setpos_t)(uint32_t handle, uint32_t x, uint32_t y);
typedef void      (__cdecl *fn_audio_stop_t)(uint32_t handle);
typedef void      (__cdecl *fn_fx_flash_t)(uint32_t tile_ptr);
typedef uint8_t   (__cdecl *fn_roll_chance128_t)(int32_t thresh);
typedef uint8_t   (__cdecl *fn_grid_los_t)(uint32_t *ptr, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t mask, int32_t mode);
typedef uint8_t   (__cdecl *fn_obj_in_dropzone_t)(uint32_t obj_ptr);
typedef void      (__cdecl *fn_splash_dmg_t)(int32_t radius, int32_t x, int32_t y, int8_t arg4, uint32_t cause);
typedef int32_t   (__cdecl *fn_hulk_to_xy_t)(uint32_t hulk_ptr);
typedef uint32_t *(__cdecl *fn_term_by_id_t)(uint32_t unit_id);
typedef void      (__cdecl *fn_term_kill_t)(uint32_t *term, uint32_t cause);
typedef uint32_t  (__cdecl *fn_voice_queue_t)(void *msg, void *unit, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6, void *a7, uint32_t a8);
typedef void      (__cdecl *fn_scanner_gas_pal_t)(int32_t level, int32_t pal_ptr);
typedef int32_t   (__cdecl *fn_dist2d_t)(int32_t e1, int32_t e2);
typedef uint32_t  (__cdecl *fn_heading_t)(int32_t e1, int32_t e2);
typedef uint32_t  (__cdecl *fn_obj_moved_t)(void *term);
typedef void      (__cdecl *fn_obj_switch_t)(void *term, uint32_t *obj);
typedef int32_t   (__cdecl *fn_abs_t)(int32_t v);
typedef void      (__cdecl *fn_door_op_t)(uint32_t *door, uint32_t unit_id);
typedef void      (__cdecl *fn_move_project_t)(void *ent, int32_t dist);
typedef uint32_t  (__cdecl *fn_weapon_reload_t)(void *term, int8_t primary);
typedef int32_t   (__cdecl *fn_move_step_t)(uint32_t *ent, int32_t step, int32_t rad, int32_t crad,
                                            uint32_t unit_id, uint32_t block_mask, int8_t check_units, int8_t check_overwatch);
typedef void      (__cdecl *fn_obj_tick_cb_t)(uint32_t *obj, void *desc);

#define CALL_SET_HULK_PTR       ((fn_set_hulk_ptr_t)SH_FN(0x0041C6E0u))
#define CALL_RAND_TRACKED       ((fn_rand_tracked_t)SH_FN(0x00429BD0u))
#define CALL_AUDIO_PLAY3D       ((fn_audio_play3d_t)SH_FN(0x0040AA50u))
#define CALL_AUDIO_SETPOS       ((fn_audio_setpos_t)SH_FN(0x0040AE10u))
#define CALL_AUDIO_STOP         ((fn_audio_stop_t)SH_FN(0x0040ADE0u))
#define CALL_FX_FLASH           ((fn_fx_flash_t)SH_FN(0x0040C420u))
#define CALL_ROLL_CHANCE128     ((fn_roll_chance128_t)SH_FN(0x0040E5F0u))
#define CALL_GRID_LOS           ((fn_grid_los_t)SH_FN(0x0041D980u))
#define CALL_OBJ_IN_DROPZONE    ((fn_obj_in_dropzone_t)SH_FN(0x0040BEB0u))
#define CALL_SPLASH_DMG         ((fn_splash_dmg_t)SH_FN(0x0040E310u))
#define CALL_HULK_TO_X          ((fn_hulk_to_xy_t)SH_FN(0x0041C730u))
#define CALL_HULK_TO_Y          ((fn_hulk_to_xy_t)SH_FN(0x0041C750u))
#define CALL_TERM_BY_ID         ((fn_term_by_id_t)SH_FN(0x0041FD60u))
#define CALL_TERM_KILL          ((fn_term_kill_t)SH_FN(0x0041FE40u))
#define CALL_VOICE_QUEUE        ((fn_voice_queue_t)SH_FN(0x0041ACE0u))
#define CALL_SCANNER_GAS_PAL    ((fn_scanner_gas_pal_t)SH_FN(0x00437E00u))
#define CALL_DIST2D             ((fn_dist2d_t)SH_FN(0x00420E50u))
#define CALL_HEADING            ((fn_heading_t)SH_FN(0x00420EB0u))
#define CALL_OBJ_MOVED          ((fn_obj_moved_t)SH_FN(0x0040B350u))
#define CALL_OBJ_SWITCH         ((fn_obj_switch_t)SH_FN(0x0040B560u))
#define CALL_ABS                ((fn_abs_t)SH_FN(0x004289D0u))
#define CALL_DOOR_OPEN          ((fn_door_op_t)SH_FN(0x004332C0u))
#define CALL_DOOR_CLOSE         ((fn_door_op_t)SH_FN(0x00433630u))
#define CALL_MOVE_PROJECT       ((fn_move_project_t)SH_FN(0x00420EE0u))
#define CALL_MOVE_STEP          ((fn_move_step_t)SH_FN(0x00421020u))
#define CALL_WEAPON_RELOAD      ((fn_weapon_reload_t)SH_FN(0x0040E950u))

static void      __cdecl reimpl_Objects_StampTileFlags(void);
static uint8_t   __cdecl reimpl_Object_ApplyDamage(uint32_t *obj, int32_t dmg);
static uint8_t   __cdecl reimpl_Object_DropAtUnit(uint32_t *obj, const void *ent, int8_t drop_dmg);
static uint32_t *__cdecl reimpl_Object_FindFirstOnTile(uint32_t tile, uint32_t type, int8_t unseen_only);
static uint32_t *__cdecl reimpl_Object_FindNextOnTile(int32_t prev_obj, uint32_t tile, uint32_t type);
static uint8_t   __cdecl reimpl_Object_PickupOrActivate(uint8_t *term, uint32_t *obj);
static uint8_t   __cdecl reimpl_Object_DropCarried(uint32_t *term, uint32_t drop_x, uint32_t drop_y);
static uint8_t   __cdecl reimpl_Object_TryConsumeAmmoPickup(uint8_t *term, int32_t obj_type);
static void      __cdecl reimpl_Object_RemoveFromMapOnPickup(uint8_t *term, uint32_t *obj);

/* =========================================================================
 * @va 0x004097B0 @name Objects_InitMission @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Objects_InitMission(void) {
    uint8_t used_spawn[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    G_U32(0x0045B42Cu) = 0;
    G_U32(0x0045B428u) = 0;

    uint8_t *gauge_pal = (uint8_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(G_U32(0x00483EB4u) + 0x20u));
    for (int i = 1; i <= 8; ++i) {
        gauge_pal[i] = 3;
    }

    if ((G_U8(0x0047292Au) & 0x10u) != 0) {
        int32_t *sp = (int32_t *)(uintptr_t)0x004728D8u;
        int32_t total = 0;
        for (int i = 0; i < 8; ++i) {
            if (sp[i] != 0) total++;
        }
        int32_t keep = 0;
        if (total != 0) {
            keep = (total * G_I32(0x004A2854u)) / G_I32(0x004A2800u);
            if (keep == 0) keep = 1;
        }
        int32_t seen = 0;
        for (int i = 0; i < 8; ++i) {
            if (sp[i] != 0) seen++;
            if (seen > keep) sp[i] = 0;
        }
    }

    int32_t keep_objs = 0;
    if ((G_U8(0x0047292Au) & 8u) != 0) {
        uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
        int32_t total = 0;
        while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
            if ((((uint8_t *)o)[3] & 0x80u) != 0 && ((uint8_t *)o)[0x21] != 6u) {
                total++;
            }
            o += 10;
        }
        if (total != 0) {
            keep_objs = (G_I32(0x004A2854u) * total) / G_I32(0x004A2800u);
            if (keep_objs == 0) keep_objs = 1;
        }
    }

    int32_t seen_objs = 0;
    uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
    uint32_t *sp_x = (uint32_t *)(uintptr_t)0x004728D8u;
    uint32_t *sp_y = (uint32_t *)(uintptr_t)0x004728F8u;
    while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
        if ((G_U8(0x0047292Au) & 8u) != 0 && (*o & 0x80000000u) != 0 && ((uint8_t *)o)[0x21] != 6u) {
            seen_objs++;
            if (seen_objs > keep_objs) *o = 0;
        }
        if ((*o & 0x80000000u) != 0) {
            if (((*o >> 8) & 0x11u) == 0x10u) {
                for (;;) {
                    uint32_t idx = CALL_RAND_TRACKED(0x19u) & 7u;
                    if (sp_x[idx] != 0 && used_spawn[idx] == 0) {
                        o[1] = sp_x[idx];
                        o[2] = sp_y[idx];
                        used_spawn[idx] = 1;
                        break;
                    }
                }
            }
            CALL_SET_HULK_PTR((int32_t)(uintptr_t)o);
            uint8_t otype = ((uint8_t *)o)[0x21];
            if (*(int32_t *)(uintptr_t)(0x0045B438u + (uint32_t)otype * 0x1Cu) != 0 &&
                (otype != 6u || (*o & 0x200u) != 0)) {
                *o |= 0x800u;
            }
            if ((*o & 0x100u) != 0) {
                *o &= 0xBFFFF5FFu;
            }
        }
        o += 10;
    }
    reimpl_Objects_StampTileFlags();
}
AB_WRAP_V0(0x004097B0u, Objects_InitMission)

/* =========================================================================
 * @va 0x00409970 @name Objects_StampTileFlags @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Objects_StampTileFlags(void) {
    uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
    while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
        if ((*o & 0x80000100u) == 0x80000000u) {
            uint32_t mask = (((uint8_t *)o)[0x21] == 6u && (*o & 0x200u) != 0) ? 0xE0u : 0x20u;
            *(uint32_t *)(uintptr_t)o[3] |= mask;
            if (o[4] != 0) *(uint32_t *)(uintptr_t)o[4] |= mask;
            if (o[5] != 0) *(uint32_t *)(uintptr_t)o[5] |= mask;
            if (o[6] != 0) *(uint32_t *)(uintptr_t)o[6] |= mask;
        }
        o += 10;
    }
}
AB_WRAP_V0(0x00409970u, Objects_StampTileFlags)

/* =========================================================================
 * @va 0x004099E0 @name Handle_Objects @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Handle_Objects(void) {
    uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
    while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
        if ((*o & 0x80000100u) == 0x80000000u) {
            uint32_t off = (uint32_t)((uint8_t *)o)[0x21] * 0x1Cu;
            uint32_t cb_va = *(const uint32_t *)(uintptr_t)(0x0045B434u + off);
            if (cb_va != 0u) {
                ((fn_obj_tick_cb_t)SH_FN(cb_va))(o, (void *)(uintptr_t)(0x0045B430u + off));
            }
        }
        o += 10;
    }
}
AB_WRAP_V0(0x004099E0u, Handle_Objects)

/* =========================================================================
 * @va 0x00409A30 @name Object_TickGeneric @status REIMPL
 * File offset 0x00008E30 (unlisted .data callback in 0x0045B434 table).
 * ========================================================================= */
static void __cdecl reimpl_Object_TickGeneric(uint32_t *obj, void *desc) {
    (void)desc;
    uint32_t f = *obj;
    if ((f & 0x800000u) != 0) {
        uint8_t cnt = ((uint8_t *)obj)[0x20];
        if (cnt != 0) {
            ((uint8_t *)obj)[0x20] = (uint8_t)(cnt - 1u);
        } else {
            *obj = f & 0x7FFFFFFFu;
        }
    }
}
AB_WRAP_V2(0x00409A30u, Object_TickGeneric, uint32_t *, void *)

/* =========================================================================
 * @va 0x00409B60 @name Object_BobHeight @status REIMPL
 * File offset 0x00008F60 (helper for Object_TickHovering).
 * ========================================================================= */
static int32_t __cdecl reimpl_Object_BobHeight(int32_t z) {
    if ((z & 1) != 0) {
        int32_t step = (int32_t)((CALL_RAND_TRACKED(0x1Du) & 0x1FEu) + 0x200u);
        z += step;
        if (z > 0x4000) z = 0x4000;
    } else {
        int32_t step = (int32_t)((CALL_RAND_TRACKED(0x1Eu) & 0x1FEu) + 0x200u);
        z -= step;
        if (z < 0x2000) z = 0x1FFF;
    }
    return z;
}
AB_WRAP_R1(0x00409B60u, Object_BobHeight, int32_t, int32_t)

/* =========================================================================
 * @va 0x00409A60 @name Object_TickHovering @status REIMPL
 * File offset 0x00008E60 (unlisted .data callback for object type 1).
 * ========================================================================= */
static void __cdecl reimpl_Object_TickHovering(uint32_t *obj, void *desc) {
    (void)desc;
    uint32_t f = *obj;
    uint8_t frame = ((uint8_t *)obj)[0x20];
    if ((f & 0x800000u) != 0) {
        if (frame != 0) {
            ((uint8_t *)obj)[0x20] = (uint8_t)(frame - 1u);
        } else {
            *obj = f & 0x7FFFFFFFu;
        }
        return;
    }
    ((uint8_t *)obj)[0x20] = (frame < 2u) ? (uint8_t)(frame + 1u) : 0u;
    obj[7] = (uint32_t)reimpl_Object_BobHeight((int32_t)obj[7]);

    uint32_t hdg = f & 0xFFu;
    int32_t res = CALL_MOVE_STEP(obj, 0x1000, G_I32(0x0045B454u), G_I32(0x0045B45Cu),
                                 0x100000u, 5u, 1, 0);
    if (res >= 3 && res <= 4) {
        hdg = CALL_RAND_TRACKED(0x1Au) & 0xFFu;
    } else if ((G_U8(0x0047A994u) & 7u) == 0 && (CALL_RAND_TRACKED(0x1Bu) & 3u) == 0) {
        hdg = CALL_RAND_TRACKED(0x1Cu) & 0xFFu;
    }
    f = (f & 0xFFFFFF00u) | (hdg & 0xFFu);

    if (CALL_AUDIO_SETPOS(obj[9], obj[1], obj[2]) == 0) {
        obj[9] = (uint32_t)CALL_AUDIO_PLAY3D(0x28, 0x46, obj[1], obj[2], 0x7200, (int32_t)(uintptr_t)obj);
    }
    *obj = f;
}
AB_WRAP_V2(0x00409A60u, Object_TickHovering, uint32_t *, void *)

/* =========================================================================
 * @va 0x00409BC0 @name Object_TickForceField @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Object_TickForceField(uint32_t *obj) {
    if ((G_U8(0x0047A994u) & 1u) == 0) return;
    if ((*obj & 0x200u) != 0) {
        if (CALL_AUDIO_SETPOS(obj[9], obj[1], obj[2]) == 0) {
            obj[9] = (uint32_t)CALL_AUDIO_PLAY3D(0x29, 0x46, obj[1], obj[2], 0x7200, (int32_t)(uintptr_t)obj);
        }
        uint8_t frame = ((uint8_t *)obj)[0x20];
        ((uint8_t *)obj)[0x20] = (frame < 3u) ? (uint8_t)(frame + 1u) : 1u;
    } else {
        ((uint8_t *)obj)[0x20] = 0;
    }
}
AB_WRAP_V1(0x00409BC0u, Object_TickForceField, uint32_t *)

/* =========================================================================
 * @va 0x00409C30 @name Object_ApplyDamage @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Object_ApplyDamage(uint32_t *obj, int32_t dmg) {
    uint32_t flags = *obj;
    if ((flags & 0x80800100u) != 0x80000000u) return 0;
    uint32_t desc_flags = *(uint32_t *)(uintptr_t)(0x0045B430u + (uint32_t)((uint8_t *)obj)[0x21] * 0x1Cu);
    if ((desc_flags & 0x200u) == 0) {
        if (CALL_ROLL_CHANCE128(dmg) == 0) return 0;
    }
    if ((desc_flags & 1u) != 0 && (flags & 0x400u) == 0) {
        *obj |= 0x400u;
        return 0;
    }
    if ((desc_flags & 2u) == 0) return 0;

    ((uint8_t *)obj)[0x20] = 6u;
    *obj |= 0x800000u;
    if ((desc_flags & 0x100u) != 0) {
        G_U32(0x00472928u) |= 0x80000000u;
    }
    if (obj[9] != 0) {
        CALL_AUDIO_STOP(obj[9]);
        obj[9] = 0;
    }
    if ((desc_flags & 0x400u) != 0) {
        CALL_FX_FLASH(obj[3]);
        CALL_AUDIO_PLAY3D(0, 200, obj[1], obj[2], 0x7700, 0);
    }
    return 1;
}
AB_WRAP_R2(0x00409C30u, Object_ApplyDamage, uint8_t, uint32_t *, int32_t)

/* =========================================================================
 * @va 0x00409D10 @name Object_DamageAllOnTile @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Object_DamageAllOnTile(uint32_t tile, int32_t weapon_idx) {
    uint32_t *obj = reimpl_Object_FindFirstOnTile(tile, 0, 0);
    while (obj != NULL) {
        int32_t dmg = (int32_t)*(const int8_t *)(uintptr_t)(0x0045C92Au + weapon_idx * 7);
        reimpl_Object_ApplyDamage(obj, dmg);
        obj = reimpl_Object_FindNextOnTile((int32_t)(uintptr_t)obj, tile, 0);
    }
}
AB_WRAP_V2(0x00409D10u, Object_DamageAllOnTile, uint32_t, int32_t)

/* =========================================================================
 * @va 0x00409D70 @name Object_DropAtUnit @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Object_DropAtUnit(uint32_t *obj, const void *ent_p, int8_t drop_dmg) {
    const uint8_t *ent = (const uint8_t *)ent_p;
    uint32_t otype = ((uint8_t *)obj)[0x21];
    *obj &= 0xFFBFDCFFu;
    uint8_t sfx = *(const uint8_t *)(uintptr_t)(0x0045B44Au + otype * 0x1Cu);
    if (sfx != 0) {
        CALL_AUDIO_PLAY3D((int32_t)sfx, 0x14, *(const uint32_t *)(ent + 4),
                          *(const uint32_t *)(ent + 8), 0x7200, 0);
    }
    uint32_t *tile = (uint32_t *)(uintptr_t)(*(const uint32_t *)(ent + 0x0C));
    *tile |= 0x20u;
    obj[3] = (uint32_t)(uintptr_t)tile;
    obj[1] = *(const uint32_t *)(ent + 4);
    obj[2] = *(const uint32_t *)(ent + 8);

    if (drop_dmg == 0) {
        *obj |= 0x200u;
    } else {
        if (reimpl_Object_ApplyDamage(obj, 0x3F) != 0) return 1;
    }

    uint32_t flags = *obj;
    *obj = flags | 0x40000000u;
    if (otype == 1u) {
        *obj = flags | 0x40000A00u;
        return 1;
    }
    if (otype != 6u) return 1;
    if ((flags & 0x200u) == 0) {
        *obj = (flags & 0xFFFFF7FFu) | 0x40000000u;
        return 1;
    }
    *obj = flags | 0x40000800u;
    *tile |= 0xC0u;
    return 1;
}
AB_WRAP_R3(0x00409D70u, Object_DropAtUnit, uint8_t, uint32_t *, const void *, int8_t)

/* =========================================================================
 * @va 0x00409E50 @name Object_FindVisibleToUnit @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Object_FindVisibleToUnit(int32_t ent, uint32_t type) {
    uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
    uint32_t *found = NULL;
    int32_t aux_off = G_I32(0x0049DBB4u) * 4;
    while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
        if ((*o & 0xC0800100u) == 0x80000000u &&
            ((*(uint8_t *)(uintptr_t)(o[3] + (uint32_t)aux_off + 3u)) & 0x80u) != 0 &&
            (type == 0 || ((uint8_t *)o)[0x21] == type)) {
            if (CALL_GRID_LOS((uint32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(ent + 0x0C)),
                              *(int32_t *)(uintptr_t)(ent + 4) >> 16,
                              *(int32_t *)(uintptr_t)(ent + 8) >> 16,
                              (int32_t)o[1] >> 16, (int32_t)o[2] >> 16, 0x9Fu, 0) != 0) {
                found = o;
            }
        }
        o += 10;
    }
    return found;
}
AB_WRAP_R2(0x00409E50u, Object_FindVisibleToUnit, uint32_t *, int32_t, uint32_t)

/* =========================================================================
 * @va 0x00409EE0 @name Object_AllocSlot @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Object_AllocSlot(void) {
    uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
    while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
        if ((((uint8_t *)o)[3] & 0x80u) == 0) return o;
        o += 10;
    }
    return NULL;
}
AB_WRAP_R0(0x00409EE0u, Object_AllocSlot, uint32_t *)

/* =========================================================================
 * @va 0x00409F00 @name Object_FindFirstOnTile @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Object_FindFirstOnTile(uint32_t tile, uint32_t type, int8_t unseen_only) {
    uint32_t mask = (unseen_only != 0) ? 0xC0800100u : 0x80800100u;
    uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
    while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
        if ((*o & mask) == 0x80000000u &&
            (tile == 0 || o[3] == tile || o[4] == tile || o[5] == tile || o[6] == tile)) {
            if (type == 0 || ((uint8_t *)o)[0x21] == type) return o;
        }
        o += 10;
    }
    return NULL;
}
AB_WRAP_R3(0x00409F00u, Object_FindFirstOnTile, uint32_t *, uint32_t, uint32_t, int8_t)

/* =========================================================================
 * @va 0x00409F70 @name Object_FindNextOnTile @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Object_FindNextOnTile(int32_t prev_obj, uint32_t tile, uint32_t type) {
    uint32_t *o = (uint32_t *)(uintptr_t)(prev_obj + 0x28);
    while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
        if ((*o & 0x80800100u) == 0x80000000u &&
            (o[3] == tile || o[4] == tile || o[5] == tile || o[6] == tile)) {
            if (type == 0 || ((uint8_t *)o)[0x21] == type) return o;
        }
        o += 10;
    }
    return NULL;
}
AB_WRAP_R3(0x00409F70u, Object_FindNextOnTile, uint32_t *, int32_t, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x00409FD0 @name Object_AnyActiveWithoutFlags @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Object_AnyActiveWithoutFlags(uint32_t forbid_flags) {
    uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
    uint32_t mask = forbid_flags | 0x80000000u;
    while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
        if ((*o & mask) == 0x80000000u) return 1;
        o += 10;
    }
    return 0;
}
AB_WRAP_R1(0x00409FD0u, Object_AnyActiveWithoutFlags, uint8_t, uint32_t)

/* =========================================================================
 * @va 0x0040A000 @name Object_FindNearestUnclaimed @status VERIFIED_AB
 * ========================================================================= */
static uint32_t *__cdecl reimpl_Object_FindNearestUnclaimed(int32_t ent, uint32_t type) {
    uint32_t *best = NULL;
    int32_t best_dist = 0x7FFFFFFF;
    uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
    while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
        if ((*o & 0x80802100u) == 0x80000000u && ((uint8_t *)o)[0x21] == type) {
            if (CALL_OBJ_IN_DROPZONE((uint32_t)(uintptr_t)o) == 0) {
                int32_t dx = (int32_t)o[1] - *(int32_t *)(uintptr_t)(ent + 4);
                if (dx < 0) dx = -dx;
                int32_t dy = (int32_t)o[2] - *(int32_t *)(uintptr_t)(ent + 8);
                if (dy < 0) dy = -dy;
                if (dx + dy < best_dist) {
                    best_dist = dx + dy;
                    best = o;
                }
            }
        }
        o += 10;
    }
    return best;
}
AB_WRAP_R2(0x0040A000u, Object_FindNearestUnclaimed, uint32_t *, int32_t, uint32_t)

/* =========================================================================
 * @va 0x0040A080 @name Object_OnUnitEnterTile @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Object_OnUnitEnterTile(uint32_t unit_id, uint32_t tile) {
    if (unit_id == 0x100000u) return;
    uint32_t *obj = reimpl_Object_FindFirstOnTile(tile, 0, 0);
    while (obj != NULL) {
        uint8_t otype = ((uint8_t *)obj)[0x21];
        uint32_t desc_flags = *(uint32_t *)(uintptr_t)(0x0045B430u + (uint32_t)otype * 0x1Cu);
        if (unit_id == 0x200000u) {
            if ((desc_flags & 0x20u) != 0) {
                int32_t ty = CALL_HULK_TO_Y(tile) << 16;
                int32_t tx = CALL_HULK_TO_X(tile) << 16;
                CALL_SPLASH_DMG(0x14, tx, ty, 0, 0x100000u);
            }
        } else {
            uint32_t *term = CALL_TERM_BY_ID(unit_id);
            if ((desc_flags & 0x40u) == 0) {
                if ((((desc_flags & 0x10u) != 0 && term[9] == 0) || term[9] == 9u) &&
                    reimpl_Object_TryConsumeAmmoPickup((uint8_t *)term, (int32_t)otype) != 0) {
                    *obj &= 0x7FFFFFFFu;
                    if (term != (uint32_t *)G_PTR(0x0047A9A4u)) {
                        CALL_VOICE_QUEUE((void *)0x00478C68u, term, 0, 0, ((uint8_t *)obj)[0x21], 0, NULL, 0);
                    }
                }
            } else {
                if (reimpl_Object_ApplyDamage(obj, 0x80) != 0) {
                    CALL_TERM_KILL(term, 0x100000u);
                }
            }
            if ((*obj & 0xC0000000u) == 0x80000000u && term != (uint32_t *)G_PTR(0x0047A9A4u)) {
                CALL_VOICE_QUEUE((void *)0x00478C88u, term, 0, 0, ((uint8_t *)obj)[0x21], 0, NULL, 0);
            }
            *obj |= 0x40000000u;
        }
        obj = reimpl_Object_FindNextOnTile((int32_t)(uintptr_t)obj, tile, 0);
    }
}
AB_WRAP_V2(0x0040A080u, Object_OnUnitEnterTile, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x0040A1F0 @name Objects_UpdateHazardGauge @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Objects_UpdateHazardGauge(void) {
    if ((G_U8(0x004A2849u) & 0x20u) != 0) return;
    if ((G_U8(0x0047A994u) & 0x0Fu) != 5u) return;

    int32_t active_leaks = 0;
    uint8_t *o = (uint8_t *)(uintptr_t)0x00472740u;
    while (o < (uint8_t *)(uintptr_t)0x004728D0u) {
        if (o[0x21] == 2u && (o[1] & 2u) == 0) active_leaks++;
        o += 0x28;
    }

    int32_t delta = active_leaks;
    if (active_leaks == 0) {
        if ((G_U32(0x0045B428u) & 1u) == 0) {
            CALL_VOICE_QUEUE((void *)0x00478B88u, (void *)2, 0, 0, 0, 0, (void *)0x0045B428u, 1u);
        }
        int32_t gauge = G_I32(0x0045B42Cu);
        if (gauge == 0) return;
        if (gauge < 0x200) {
            G_U32(0x0045B428u) &= 0xFFFFFFFBu;
            if (gauge < 0x180) G_U32(0x0045B428u) &= 0xFFFFFFF9u;
        }
        delta = -1;
    } else {
        G_U32(0x0045B428u) &= 0xFFFFFFFEu;
    }

    int32_t new_gauge = G_I32(0x0045B42Cu) + delta;
    G_I32(0x0045B42Cu) = new_gauge;
    CALL_SCANNER_GAS_PAL(new_gauge >> 3, *(int32_t *)(uintptr_t)(G_U32(0x00483EB4u) + 0x20u));

    if (new_gauge > 0x180 && (G_U32(0x0045B428u) & 2u) == 0) {
        CALL_VOICE_QUEUE((void *)0x00478BA8u, (void *)2, 0, 0, 0, 0, NULL, 0);
        G_U32(0x0045B428u) |= 2u;
    }
    if (new_gauge > 0x200 && (G_U32(0x0045B428u) & 4u) == 0) {
        G_U32(0x0045B428u) |= 4u;
    }
}
AB_WRAP_V0(0x0040A1F0u, Objects_UpdateHazardGauge)

/* =========================================================================
 * @va 0x0040A310 @name Object_CountAliveByType @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Object_CountAliveByType(uint32_t type) {
    int32_t count = 0;
    uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
    while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
        if (((uint8_t *)o)[0x21] == type && (*o & 0x80800000u) == 0x80000000u) {
            count++;
        }
        o += 10;
    }
    return count;
}
AB_WRAP_R1(0x0040A310u, Object_CountAliveByType, int32_t, uint32_t)

/* =========================================================================
 * @va 0x0040A350 @name Object_FindUnassignedCarried @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Object_FindUnassignedCarried(int32_t num_terms, uint32_t type) {
    int32_t found = -1;
    uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
    int32_t idx = 0;
    while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
        if (found != -1) return found;
        if (((uint8_t *)o)[0x21] == type && (*o & 0x80000100u) == 0x80000100u) {
            found = idx;
            uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
            uint32_t *t_end = t + num_terms * 0x2E;
            while (t < t_end) {
                if ((int32_t)t[0x0B] == idx) found = -1;
                t += 0x2E;
            }
        }
        o += 10;
        idx++;
    }
    return found;
}
AB_WRAP_R2(0x0040A350u, Object_FindUnassignedCarried, int32_t, int32_t, uint32_t)

/* =========================================================================
 * @va 0x004266D0 @name Object_PlayerInteractOrDrop @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Object_PlayerInteractOrDrop(uint32_t *term) {
    if ((int32_t)term[0x0B] >= 0) {
        reimpl_Object_DropCarried(term, 0, 0);
        return;
    }
    uint32_t tx = term[1];
    uint32_t ty = term[2];
    int32_t best_dist = 0x20000;
    uint32_t *best = NULL;
    uint32_t *o = (uint32_t *)(uintptr_t)0x00472740u;
    while (o < (uint32_t *)(uintptr_t)0x004728D0u) {
        if ((*o & 0x80800100u) == 0x80000000u) {
            int32_t dx = (int32_t)(tx - o[1]);
            if (dx < 0) dx = -dx;
            if (dx <= 0x10000) {
                int32_t dy = (int32_t)(ty - o[2]);
                if (dy < 0) dy = -dy;
                if (dy <= 0x10000) {
                    int32_t dist = CALL_DIST2D((int32_t)(uintptr_t)term, (int32_t)(uintptr_t)o);
                    if (dist < best_dist) {
                        uint32_t h = CALL_HEADING((int32_t)(uintptr_t)term, (int32_t)(uintptr_t)o);
                        int32_t da = (int32_t)(h - (*term & 0xFFu));
                        if (da < 0) da = -da;
                        if (da > 0x80) da = 0x100 - da;
                        if (da < 0x20) {
                            best_dist = dist;
                            best = o;
                        }
                    }
                }
            }
        }
        o += 10;
    }
    if (best != NULL) {
        reimpl_Object_PickupOrActivate((uint8_t *)term, best);
    }
}
AB_WRAP_V1(0x004266D0u, Object_PlayerInteractOrDrop, uint32_t *)

/* =========================================================================
 * @va 0x004267C0 @name Object_PickupOrActivate @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Object_PickupOrActivate(uint8_t *term, uint32_t *obj) {
    *obj &= 0xFFBFFFFFu;
    uint32_t desc_flags = *(uint32_t *)(uintptr_t)(0x0045B430u + (uint32_t)((uint8_t *)obj)[0x21] * 0x1Cu);
    if ((desc_flags & 4u) == 0) {
        if ((desc_flags & 8u) != 0) {
            CALL_AUDIO_PLAY3D(0x2A, 0x46, *(uint32_t *)(term + 4), *(uint32_t *)(term + 8), 0x7200, (int32_t)(uintptr_t)obj);
            if ((G_U8(0x0047292Au) & 4u) == 0) {
                *obj |= 0x200u;
                CALL_OBJ_SWITCH(term, obj);
            } else {
                *obj ^= 0x200u;
                int32_t best_d = 1000;
                uint32_t *best_door = (uint32_t *)(uintptr_t)0x0046EF78u;
                uint32_t *d = best_door;
                while (d < (uint32_t *)(uintptr_t)0x0046F53Cu) {
                    if ((*d & 0x800000u) == 0) {
                        int32_t dx = CALL_ABS(((int32_t)d[1] >> 16) - ((int32_t)obj[1] >> 16));
                        int32_t dy = CALL_ABS(((int32_t)d[2] >> 16) - ((int32_t)obj[2] >> 16));
                        if (dx + dy < best_d) {
                            best_d = dx + dy;
                            best_door = d;
                        }
                    }
                    d += 9;
                }
                if ((*best_door & 0x3Fu) == 0) {
                    CALL_DOOR_OPEN(best_door, *(uint32_t *)(term + 0x1C));
                } else {
                    CALL_DOOR_CLOSE(best_door, *(uint32_t *)(term + 0x1C));
                }
            }
        }
    } else {
        if ((desc_flags & 0x10u) != 0 &&
            reimpl_Object_TryConsumeAmmoPickup(term, (int32_t)((uint8_t *)obj)[0x21]) != 0) {
            reimpl_Object_RemoveFromMapOnPickup(term, obj);
            return 1;
        }
        reimpl_Object_DropCarried((uint32_t *)term, 0, 0);
        if (*(int32_t *)(term + 0x2C) != -1) return 0;
        *(int32_t *)(term + 0x2C) = (int32_t)(((uintptr_t)obj - 0x00472740u) / 0x28u);
        reimpl_Object_RemoveFromMapOnPickup(term, obj);
    }
    CALL_OBJ_MOVED(term);
    return 1;
}
AB_WRAP_R2(0x004267C0u, Object_PickupOrActivate, uint8_t, uint8_t *, uint32_t *)

/* =========================================================================
 * @va 0x00426940 @name Object_DropCarried @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Object_DropCarried(uint32_t *term, uint32_t drop_x, uint32_t drop_y) {
    uint32_t obj_idx = term[0x0B];
    if (obj_idx == 0xFFFFFFFFu) return 0;

    uint32_t *obj = (uint32_t *)(uintptr_t)0x00472740u + obj_idx * 10u;
    uint8_t otype = ((uint8_t *)obj)[0x21];

    uint32_t tmp[7];
    if (drop_x == 0) {
        for (int i = 0; i < 7; ++i) tmp[i] = term[i];
        tmp[0] &= 0xF7FFFFFFu;
        int32_t dist = (otype == 6u || otype == 1u) ? 0x16A0A : 0x8000;
        CALL_MOVE_PROJECT(tmp, dist);
    } else {
        tmp[1] = drop_x;
        tmp[2] = drop_y;
    }

    tmp[1] = (tmp[1] & 0xFFFF8000u) | 0x8000u;
    tmp[2] = (tmp[2] & 0xFFFF8000u) | 0x8000u;
    int32_t map_w = G_I32(0x0046050Cu);
    uint32_t *tile = (uint32_t *)(uintptr_t)0x00460518u + ((int32_t)tmp[2] >> 16) * map_w + ((int32_t)tmp[1] >> 16);
    tmp[3] = (uint32_t)(uintptr_t)tile;

    if (otype == 6u || otype == 1u) {
        if ((*tile & 0x10u) != 0 && drop_x == 0) {
            for (int i = 0; i < 7; ++i) tmp[i] = term[i];
            tmp[0] &= 0xF7FFFFFFu;
            CALL_MOVE_PROJECT(tmp, 0x21F0F);
            tmp[1] = (tmp[1] & 0xFFFF8000u) | 0x8000u;
            tmp[2] = (tmp[2] & 0xFFFF8000u) | 0x8000u;
            tile = (uint32_t *)(uintptr_t)0x00460518u + ((int32_t)tmp[2] >> 16) * map_w + ((int32_t)tmp[1] >> 16);
            tmp[3] = (uint32_t)(uintptr_t)tile;
        }
        if ((*tile & 0xD5u) != 0) return 0;
        if ((*tile & 8u) != 0 && (*(uint8_t *)(uintptr_t)term[3] & 8u) != 0) return 0;
        if (otype == 6u) G_U32(0x0045D108u) = 1u;
    } else if ((*tile & 1u) != 0) {
        return 0;
    }

    if (CALL_GRID_LOS((uint32_t *)(uintptr_t)term[3],
                      (int32_t)term[1] >> 16, (int32_t)term[2] >> 16,
                      (int32_t)tmp[1] >> 16, (int32_t)tmp[2] >> 16, 0x8Du, 3) == 0) {
        return 0;
    }
    if ((*tile & 0x20u) != 0 &&
        reimpl_Object_FindFirstOnTile((uint32_t)(uintptr_t)tile, otype, 0) != NULL) {
        return 0;
    }
    if (reimpl_Object_DropAtUnit(obj, tmp, 0) != 0) {
        term[0x0B] = 0xFFFFFFFFu;
    }
    CALL_OBJ_MOVED(term);
    return 1;
}
AB_WRAP_R3(0x00426940u, Object_DropCarried, uint8_t, uint32_t *, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x00426B80 @name Object_TryConsumeAmmoPickup @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Object_TryConsumeAmmoPickup(uint8_t *term, int32_t obj_type) {
    if (obj_type == 4) {
        if (*(int32_t *)(term + 0x20) == 8) {
            *(int32_t *)(term + 0x6C) += 1;
            CALL_WEAPON_RELOAD(term, 1);
            return 1;
        }
    } else if (obj_type == 5) {
        if (*(int32_t *)(term + 0x20) == 2) {
            *(int32_t *)(term + 0x6C) += 1;
            CALL_WEAPON_RELOAD(term, 1);
            return 1;
        }
    } else if (obj_type == 0x0B) {
        if (*(int32_t *)(term + 0x24) == 9) {
            *(int32_t *)(term + 0x68) += 1;
            CALL_WEAPON_RELOAD(term, 0);
            return 1;
        }
    }
    return 0;
}
AB_WRAP_R2(0x00426B80u, Object_TryConsumeAmmoPickup, uint8_t, uint8_t *, int32_t)

/* =========================================================================
 * @va 0x00426BF0 @name Object_RemoveFromMapOnPickup @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Object_RemoveFromMapOnPickup(uint8_t *term, uint32_t *obj) {
    if (!obj) return;
    *obj = (*obj & 0xBFFFDDFFu) | 0x100u;
    uint32_t *tile = (uint32_t *)(uintptr_t)obj[3];
    obj[3] = 0;
    if (tile != NULL) {
        if (((uint8_t *)obj)[0x21] == 6u) *tile &= 0xFFFFFF3Fu;
        *tile &= 0xFFFFFFDFu;
    }
    if (obj[9] != 0) {
        CALL_AUDIO_STOP(obj[9]);
        obj[9] = 0;
    }
    if (term != (uint8_t *)G_PTR(0x0047A9A4u)) {
        CALL_VOICE_QUEUE((void *)0x00478C68u, term, 0, 0, ((uint8_t *)obj)[0x21], 0, NULL, 0);
    }
}
AB_WRAP_V2(0x00426BF0u, Object_RemoveFromMapOnPickup, uint8_t *, uint32_t *)

void reimpl_register_objects(void) {
    AB_REG(0x004097B0u, Objects_InitMission, 0);
    AB_REG(0x00409970u, Objects_StampTileFlags, 0);
    AB_REG(0x004099E0u, Handle_Objects, 0);
    AB_REG(0x00409A30u, Object_TickGeneric, 0);
    AB_REG(0x00409A60u, Object_TickHovering, 0);
    AB_REG(0x00409B60u, Object_BobHeight, 0);
    AB_REG(0x00409BC0u, Object_TickForceField, 0);
    AB_REG(0x00409C30u, Object_ApplyDamage, 0);
    AB_REG(0x00409D10u, Object_DamageAllOnTile, 0);
    AB_REG(0x00409D70u, Object_DropAtUnit, 0);
    AB_REG(0x00409E50u, Object_FindVisibleToUnit, 0);
    AB_REG(0x00409EE0u, Object_AllocSlot, 1);
    AB_REG(0x00409F00u, Object_FindFirstOnTile, 1);
    AB_REG(0x00409F70u, Object_FindNextOnTile, 1);
    AB_REG(0x00409FD0u, Object_AnyActiveWithoutFlags, 1);
    AB_REG(0x0040A000u, Object_FindNearestUnclaimed, 1);
    AB_REG(0x0040A080u, Object_OnUnitEnterTile, 0);
    AB_REG(0x0040A1F0u, Objects_UpdateHazardGauge, 0);
    AB_REG(0x0040A310u, Object_CountAliveByType, 1);
    AB_REG(0x0040A350u, Object_FindUnassignedCarried, 1);
    AB_REG(0x004266D0u, Object_PlayerInteractOrDrop, 0);
    AB_REG(0x004267C0u, Object_PickupOrActivate, 0);
    AB_REG(0x00426940u, Object_DropCarried, 0);
    AB_REG(0x00426B80u, Object_TryConsumeAmmoPickup, 0);
    AB_REG(0x00426BF0u, Object_RemoveFromMapOnPickup, 0);
}
