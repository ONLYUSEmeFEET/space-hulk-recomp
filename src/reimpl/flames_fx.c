/*
 * flames_fx.c - Phase 2 Batch 3A: FlamesFX subsystem (11/11 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"

#include <stdint.h>
#include <stddef.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))

typedef void      (__cdecl *fn_audio_stop_t)(int32_t handle);
typedef int32_t   (__cdecl *fn_audio_setvol_t)(int32_t handle, int32_t vol);
typedef int32_t   (__cdecl *fn_audio_play3d_t)(int32_t id, int32_t prio, int32_t x, int32_t y, int32_t vol, int32_t group_id);
typedef uint32_t  (__cdecl *fn_voice_queue_t)(void *msg, void *unit, uint32_t a3, uint32_t a4, int32_t a5, uint32_t a6, void *a7, uint32_t a8);
typedef uint32_t  (__cdecl *fn_rand_tracked_t)(uint32_t tag);
typedef uint32_t *(__cdecl *fn_door_between_t)(int32_t p1, int32_t p2);
typedef void      (__cdecl *fn_ignite_tile_t)(uint32_t dur, uint32_t *tile, int8_t spread, uint32_t cause);
typedef void      (__cdecl *fn_obj_check_t)(int32_t arg);
typedef int32_t   (__cdecl *fn_hulk_to_xy_t)(int32_t hulk_ptr);
typedef void      (__cdecl *fn_proj_step_t)(uint32_t *proj);

#define CALL_AUDIO_STOP     ((fn_audio_stop_t)SH_FN(0x0040ADE0u))
#define CALL_AUDIO_SETVOL   ((fn_audio_setvol_t)SH_FN(0x0040AE40u))
#define CALL_AUDIO_PLAY3D   ((fn_audio_play3d_t)SH_FN(0x0040AA50u))
#define CALL_VOICE_QUEUE    ((fn_voice_queue_t)SH_FN(0x0041ACE0u))
#define CALL_RAND_TRACKED   ((fn_rand_tracked_t)SH_FN(0x00429BD0u))
#define CALL_DOOR_BETWEEN   ((fn_door_between_t)SH_FN(0x004337B0u))
#define CALL_IGNITE_TILE    ((fn_ignite_tile_t)SH_FN(0x0040E560u))
#define CALL_OBJ_CHECK      ((fn_obj_check_t)SH_FN(0x0040B600u))
#define CALL_HULK_TO_X      ((fn_hulk_to_xy_t)SH_FN(0x0041C730u))
#define CALL_HULK_TO_Y      ((fn_hulk_to_xy_t)SH_FN(0x0041C750u))
#define CALL_PROJ_STEP      ((fn_proj_step_t)SH_FN(0x0040C5A0u))

static uint8_t  __cdecl reimpl_Flame_TrySpreadFromTile(int32_t tile_ptr);
static void     __cdecl reimpl_Flame_IgniteTileAndCheckObj(uint32_t *tile_ptr);
static int32_t *__cdecl reimpl_Flame_AllocSlot(void);

/* =========================================================================
 * @va 0x0040C0D0 @name Flame_TickAll @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Flame_TickAll(void) {
    int played = 0;
    if ((G_U8(0x0047A994u) & 7u) != 5u) return;

    int32_t *fl = (int32_t *)(uintptr_t)0x0045BBF0u;
    for (int i = 0; i < 0x3C; ++i, fl += 6) {
        int32_t ttl = fl[3];
        if (ttl == 0) continue;

        if ((G_U8(0x00472928u) & 8u) == 0) {
            ttl -= 1;
            fl[3] = ttl;
        } else if (ttl < 0x15) {
            ttl += 1;
            fl[3] = ttl;
        }

        if (ttl == 0) {
            *(uint32_t *)(uintptr_t)fl[0] &= 0xFFFFFFFDu;
            fl[0] = 0;
            CALL_AUDIO_STOP(fl[5]);
        } else {
            int32_t vol = 0x7200;
            fl[4] += 1;
            if (ttl < 0x10) vol = ttl * 0x400 + 0x3200;

            if ((G_U8(0x00472928u) & 8u) != 0 && ttl > 0x13) {
                *(uint32_t *)(uintptr_t)fl[0] |= 0x40u;
                if ((G_U32(0x0045C9C4u) & 1u) == 0) {
                    CALL_VOICE_QUEUE((void *)0x00478BC8u, (void *)2, 0, 0, 0, 0, (void *)0x0045C9C4u, 1u);
                }
            }
            if ((G_U8(0x00472928u) & 0x10u) != 0 && (uint32_t)fl[4] > G_U32(0x00472918u)) {
                if (reimpl_Flame_TrySpreadFromTile(fl[0]) == 0) {
                    fl[0] = 0;
                    fl[3] = 0;
                    if ((G_U32(0x0045C9C4u) & 2u) == 0) {
                        CALL_VOICE_QUEUE((void *)0x00478BE8u, (void *)2, 0, 0, 0, 0, (void *)0x0045C9C4u, 2u);
                    }
                }
            }
            if (CALL_AUDIO_SETVOL(fl[5], vol) == 0 && !played) {
                played = 1;
                fl[5] = CALL_AUDIO_PLAY3D(9, 0x14, fl[1], fl[2], vol, (int32_t)(uintptr_t)fl);
            }
        }
    }
}
AB_WRAP_V0(0x0040C0D0u, Flame_TickAll)

/* =========================================================================
 * @va 0x0040C220 @name Flame_TrySpreadFromTile @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Flame_TrySpreadFromTile(int32_t tile_ptr) {
    int32_t stride = G_I32(0x0046050Cu) * 4;
    if ((*(uint32_t *)(uintptr_t)(tile_ptr + stride) &
         *(uint32_t *)(uintptr_t)(tile_ptr - stride) &
         *(uint32_t *)(uintptr_t)(tile_ptr + 4) &
         *(uint32_t *)(uintptr_t)(tile_ptr - 4) & 2u) != 0) {
        return 0;
    }

    uint32_t r = CALL_RAND_TRACKED(0x23u);
    uint32_t *dst = (uint32_t *)(uintptr_t)(tile_ptr - 4);
    switch (r & 0xC0u) {
    case 0x00u: dst = (uint32_t *)(uintptr_t)(tile_ptr - stride); break;
    case 0x40u: dst = (uint32_t *)(uintptr_t)(tile_ptr + 4); break;
    case 0x80u: dst = (uint32_t *)(uintptr_t)(tile_ptr + stride); break;
    }

    uint32_t *door = CALL_DOOR_BETWEEN(tile_ptr, (int32_t)(uintptr_t)dst);
    if ((door == NULL || (((uint8_t *)door)[2] & 0x80u) != 0) &&
        ((G_U8(0x00472929u) & 2u) == 0 || (*dst & 0x100000u) != 0)) {
        reimpl_Flame_IgniteTileAndCheckObj(dst);
    }
    return 1;
}
AB_WRAP_R1(0x0040C220u, Flame_TrySpreadFromTile, uint8_t, int32_t)

/* =========================================================================
 * @va 0x0040C3B0 @name Flame_IgniteTileAndCheckObj @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Flame_IgniteTileAndCheckObj(uint32_t *tile_ptr) {
    if ((*tile_ptr & 3u) == 0) {
        CALL_IGNITE_TILE((uint32_t)G_U8(0x0045C878u), tile_ptr, 1, 0x100000u);
        CALL_OBJ_CHECK(0);
    }
}
AB_WRAP_V1(0x0040C3B0u, Flame_IgniteTileAndCheckObj, uint32_t *)

/* =========================================================================
 * @va 0x0040C3E0 @name Flame_GetTileIntensity @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Flame_GetTileIntensity(uint8_t *tile_ptr) {
    if ((*tile_ptr & 2u) == 0) return 0;
    int32_t *fl = (int32_t *)(uintptr_t)0x0045BBF0u;
    for (int i = 0; i < 0x3C; ++i, fl += 6) {
        if ((uint8_t *)(uintptr_t)fl[0] == tile_ptr && fl[3] != 0) {
            return (fl[3] < 0x15) ? fl[3] : 0x14;
        }
    }
    return 0x14;
}
AB_WRAP_R1(0x0040C3E0u, Flame_GetTileIntensity, int32_t, uint8_t *)

/* =========================================================================
 * @va 0x0040C420 @name Fx_MarkTileExplosionFlash @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Fx_MarkTileExplosionFlash(int32_t tile_ptr) {
    uint32_t *aux = (uint32_t *)(uintptr_t)(tile_ptr + G_I32(0x0049DBB4u) * 4);
    *aux |= 0x20000000u;
    G_U32(0x0045BBB8u) = 1u;
}
AB_WRAP_V1(0x0040C420u, Fx_MarkTileExplosionFlash, int32_t)

/* =========================================================================
 * @va 0x0040C440 @name Flame_AddToTile @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Flame_AddToTile(uint32_t *tile_ptr, int32_t ttl) {
    if ((*tile_ptr & 1u) != 0) return;
    if ((G_U32(0x0045B428u) & 2u) != 0) {
        G_U32(0x00472928u) |= 0x80000000u;
    }
    if (ttl == 0) {
        ttl = (int32_t)((CALL_RAND_TRACKED(0x24u) & 7u) + 0x0Cu);
    }
    if ((*tile_ptr & 2u) != 0) {
        int32_t *fl = (int32_t *)(uintptr_t)0x0045BBF0u;
        for (int i = 0; i < 0x3C; ++i, fl += 6) {
            if ((uint32_t *)(uintptr_t)fl[0] == tile_ptr) {
                fl[3] += ttl;
                return;
            }
        }
        *tile_ptr &= 0xFFFFFFFDu;
    }
    if ((*tile_ptr & 2u) == 0) {
        int32_t *slot = reimpl_Flame_AllocSlot();
        slot[0] = (int32_t)(uintptr_t)tile_ptr;
        slot[3] = ttl;
        slot[1] = (CALL_HULK_TO_X((int32_t)(uintptr_t)tile_ptr) << 16) | 0x8000;
        slot[2] = (CALL_HULK_TO_Y((int32_t)(uintptr_t)tile_ptr) << 16) | 0x8000;
        slot[5] = 0;
        slot[4] = 0;
        *tile_ptr |= 2u;
    }
}
AB_WRAP_V2(0x0040C440u, Flame_AddToTile, uint32_t *, int32_t)

/* =========================================================================
 * @va 0x0040C4F0 @name Flame_AllocSlot @status VERIFIED_AB
 * ========================================================================= */
static int32_t *__cdecl reimpl_Flame_AllocSlot(void) {
    int32_t *fl = (int32_t *)(uintptr_t)0x0045BBF0u;
    int32_t best_age = -1;
    int32_t *best = fl;
    for (int i = 0; i < 0x3C; ++i, fl += 6) {
        if (fl[0] == 0) return fl;
        if (best_age < fl[4]) {
            best = fl;
            best_age = fl[4];
        }
    }
    return best;
}
AB_WRAP_R0(0x0040C4F0u, Flame_AllocSlot, int32_t *)

/* =========================================================================
 * @va 0x0040C530 @name Proj_MarkOccupiedTiles @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Proj_MarkOccupiedTiles(void) {
    uint32_t *p = (uint32_t *)(uintptr_t)0x0045C190u;
    uint32_t *end = (uint32_t *)(uintptr_t)0x0045C7A8u;
    while (p < end) {
        if ((((uint8_t *)p)[3] & 0x80u) != 0) {
            *(uint32_t *)(uintptr_t)p[3] |= 0x200000u;
        }
        p += 0x0D;
    }
}
AB_WRAP_V0(0x0040C530u, Proj_MarkOccupiedTiles)

/* =========================================================================
 * @va 0x0040C550 @name Handle_Flames @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Handle_Flames(void) {
    uint32_t *p = (uint32_t *)(uintptr_t)0x0045C190u;
    uint32_t *end = (uint32_t *)(uintptr_t)0x0045C7A8u;
    while (p < end) {
        uint32_t flags = *p;
        if ((flags & 0x80000000u) != 0) {
            if ((flags & 0x800000u) == 0) {
                CALL_PROJ_STEP(p);
            } else {
                uint8_t *cnt = (uint8_t *)p + 0x32;
                if (*cnt == 0) {
                    *p = flags & 0x7FFFFFFFu;
                } else {
                    *cnt = (uint8_t)(*cnt - 1u);
                }
            }
        }
        p += 0x0D;
    }
}
AB_WRAP_V0(0x0040C550u, Handle_Flames)

/* =========================================================================
 * @va 0x00428960 @name Flames_SetTileFireScale @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Flames_SetTileFireScale(int32_t tile_ptr) {
    int32_t *fl = (int32_t *)(uintptr_t)0x0045BBF0u;
    for (int i = 0; i < 0x3C; ++i, fl += 6) {
        if (fl[3] != 0 && fl[0] == tile_ptr) {
            G_I32(0x0049CBA8u) = fl[3];
            if (fl[3] > 0x0E) {
                G_I32(0x0049D3A0u) = 0x12C0000;
            } else {
                G_I32(0x0049D3A0u) = (fl[3] * 0x12C0000) / 0x0F;
            }
            return;
        }
    }
    G_I32(0x0049CBA8u) = 0x0F;
    G_I32(0x0049D3A0u) = 0x12C0000;
}
AB_WRAP_V1(0x00428960u, Flames_SetTileFireScale, int32_t)

/* =========================================================================
 * @va 0x00430070 @name Flames_LookupTileLightLevel @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Flames_LookupTileLightLevel(int32_t tile_ptr) {
    int32_t *fl = (int32_t *)(uintptr_t)0x0045BBF0u;
    for (int i = 0; i < 0x3C; ++i, fl += 6) {
        if (fl[3] != 0 && fl[0] == tile_ptr) {
            G_I32(0x00491130u) = (fl[3] > 0x0E) ? 0x0F : fl[3];
            return;
        }
    }
    G_I32(0x00491130u) = 0x0F;
}
AB_WRAP_V1(0x00430070u, Flames_LookupTileLightLevel, int32_t)

void reimpl_register_flames_fx(void) {
    AB_REG(0x0040C0D0u, Flame_TickAll, 0);
    AB_REG(0x0040C220u, Flame_TrySpreadFromTile, 0);
    AB_REG(0x0040C3B0u, Flame_IgniteTileAndCheckObj, 0);
    AB_REG(0x0040C3E0u, Flame_GetTileIntensity, 1);
    AB_REG(0x0040C420u, Fx_MarkTileExplosionFlash, 0);
    AB_REG(0x0040C440u, Flame_AddToTile, 0);
    AB_REG(0x0040C4F0u, Flame_AllocSlot, 1);
    AB_REG(0x0040C530u, Proj_MarkOccupiedTiles, 0);
    AB_REG(0x0040C550u, Handle_Flames, 0);
    AB_REG(0x00428960u, Flames_SetTileFireScale, 0);
    AB_REG(0x00430070u, Flames_LookupTileLightLevel, 0);
}
