/*
 * close_assault.c - Phase 2 Batch 7B: CloseAssault subsystem (21/21 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"
#ifdef SH_ENHANCED
#include "enh/enh_config.h"
#include "enh/enh_scene.h"
#endif

#include <stdint.h>
#include <stddef.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void     *(__cdecl *fn_ff_load_t)(const char *path, uint32_t *out_sz, uint32_t flags);
typedef void     *(__cdecl *fn_mem_alloc_t)(size_t sz, uint32_t flags);
typedef void      (__cdecl *fn_tgv_decode_t)(void *ctx, void *frame);
typedef void      (__cdecl *fn_draw_cel_t)(void *cel, int32_t mode, int32_t arg3);
typedef void      (__cdecl *fn_term_melee_dmg_t)(uint32_t *term, uint32_t st_va);
typedef uint32_t  (__cdecl *fn_rand_tracked_t)(int32_t tag);
typedef uint32_t  (__cdecl *fn_rand_fast_t)(void);
typedef uint32_t  (__cdecl *fn_voice_evt_t)(void *evt, void *a2, uint32_t a3, uint32_t a4,
                                            uint32_t a5, uint32_t a6, uint32_t a7, uint32_t a8);
typedef uint32_t  (__cdecl *fn_heading_t)(uint32_t src_va, uint32_t dst_va);
typedef void      (__cdecl *fn_door_open_t)(uint32_t *door, uint32_t mask);
typedef uint32_t *(__cdecl *fn_door_between_t)(uint32_t t1, uint32_t t2);
typedef void      (__cdecl *fn_st_reset_t)(uint32_t *st);
typedef void      (__cdecl *fn_st_set_tgt_t)(uint32_t *st, uint32_t unit_va, uint32_t tile_va);
typedef uint32_t  (__cdecl *fn_term_kill_t)(uint32_t *term, uint32_t killer_mask);
typedef int32_t   (__cdecl *fn_sfx_play_t)(int32_t id, int32_t prio, int32_t x, int32_t y, int32_t vol, int32_t group_id);
typedef void      (__cdecl *fn_sfx_stop_t)(int32_t handle);
typedef void      (__cdecl *fn_sfx_vol_t)(int32_t handle, int32_t vol);
typedef void      (__cdecl *fn_cel_pos_t)(void *cel, int32_t x, int32_t y);
typedef void      (__cdecl *fn_cel_flip_t)(void *cel);
typedef void      (__cdecl *fn_void_t)(void);
typedef int32_t   (__cdecl *fn_st_kill_t)(uint32_t *st, uint32_t killer_mask, int32_t cause);
typedef uint32_t  (__cdecl *fn_check_los_t)(uint32_t *tile, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t mask, int32_t arg7);
typedef int32_t   (__cdecl *fn_clock_t)(void);

#define CALL_FF_LOAD            ((fn_ff_load_t)SH_FN(0x00429780u))
#define CALL_MEM_ALLOC          ((fn_mem_alloc_t)SH_FN(0x004299E0u))
#define CALL_TGV_DECODE         ((fn_tgv_decode_t)SH_FN(0x00413E30u))
#define CALL_DRAW_CEL           ((fn_draw_cel_t)SH_FN(0x004338E0u))
#define CALL_TERM_MELEE_DMG     ((fn_term_melee_dmg_t)SH_FN(0x0041FDD0u))
#define CALL_RAND_TRACKED       ((fn_rand_tracked_t)SH_FN(0x00429BD0u))
#define CALL_RAND_FAST          ((fn_rand_fast_t)SH_FN(0x00429C10u))
#define CALL_VOICE_EVT          ((fn_voice_evt_t)SH_FN(0x0041ACE0u))
#define CALL_HEADING            ((fn_heading_t)SH_FN(0x00420EB0u))
#define CALL_DOOR_OPEN          ((fn_door_open_t)SH_FN(0x004332C0u))
#define CALL_DOOR_BETWEEN       ((fn_door_between_t)SH_FN(0x004337B0u))
#define CALL_ST_RESET           ((fn_st_reset_t)SH_FN(0x00410E70u))
#define CALL_ST_SET_TGT         ((fn_st_set_tgt_t)SH_FN(0x004121E0u))
#define CALL_TERM_KILL          ((fn_term_kill_t)SH_FN(0x0041FE40u))
#define CALL_SFX_PLAY           ((fn_sfx_play_t)SH_FN(0x0040AA50u))
#define CALL_SFX_STOP           ((fn_sfx_stop_t)SH_FN(0x0040ADE0u))
#define CALL_SFX_VOL            ((fn_sfx_vol_t)SH_FN(0x0040AE40u))
#define CALL_CEL_POS            ((fn_cel_pos_t)SH_FN(0x00433A60u))
#define CALL_CEL_FLIP           ((fn_cel_flip_t)SH_FN(0x00433C20u))
#define CALL_CEL_NOP2           ((fn_void_t)SH_FN(0x00433C50u))
#define CALL_ST_KILL            ((fn_st_kill_t)SH_FN(0x00410BE0u))
#define CALL_VOICE_PRIME        ((fn_void_t)SH_FN(0x0041ACA0u))
#define CALL_INPUT_NOP          ((fn_void_t)SH_FN(0x00427090u))
#define CALL_CHECK_LOS          ((fn_check_los_t)SH_FN(0x0041D980u))
#define CALL_GUEST_CLOCK        ((fn_clock_t)SH_FN(0x00447610u))

static void     __cdecl reimpl_CloseAssault_SetAnim(uint32_t anim_id, uint32_t flags);
static uint32_t __cdecl reimpl_CloseAssault_RenderAnimFrame(uint32_t flags, int8_t advance);
static int32_t  __cdecl reimpl_CloseAssault_ResolveAIMeleeRoll(uint32_t *term, uint32_t st_va, int32_t hdg);
static uint32_t __cdecl reimpl_CloseAssault_EngageStealer(uint32_t *term);
static int32_t *__cdecl reimpl_CloseAssault_AdvanceWeaponAnim(int32_t *frame_ptr);
static uint32_t __cdecl reimpl_CloseAssault_StepStealerOverlay(void);
static void     __cdecl reimpl_CloseAssault_LoadPlayerWeaponTimings(void);
static void     __cdecl reimpl_CloseAssault_UpdateFSM(void);
static void     __cdecl reimpl_CloseAssault_SelectNextFSMState(void);
static void     __cdecl reimpl_CloseAssault_EndPlayerEngagement(void);
static uint32_t __cdecl reimpl_CloseAssault_StartEngagement(uint32_t *term, uint32_t st_va, int8_t skip_los);
static uint32_t __cdecl reimpl_CloseAssault_DebugHookStubA(void);
static void     __cdecl reimpl_CloseAssault_DebugHookStubB(void);

/* =========================================================================
 * @va 0x0041E9D0 @name CloseAssault_InitAnimations @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_CloseAssault_InitAnimations(void) {
    uint32_t sz = 0;
    uint8_t *buf = (uint8_t *)CALL_FF_LOAD((const char *)(uintptr_t)0x00460334u, &sz, 0x40000000u);
    if (!buf) return 1;

    uint8_t *cur = buf;
    for (int i = 0; i < 17; ++i) {
        int32_t cnt = ((const int32_t *)(uintptr_t)0x00460220u)[i];
        ((uint32_t *)(uintptr_t)0x0049DB00u)[i] = (uint32_t)(uintptr_t)cur;
        for (int32_t k = 0; k < cnt; ++k) {
            cur += *(int32_t *)(cur + 4);
        }
    }
    if ((size_t)(cur - buf) != sz) return 1;

    uint32_t *ctx = (uint32_t *)(uintptr_t)0x0049D7B0u;
    G_SET_PTR(0x0049D7A8u, ctx);
    for (int i = 0; i < 0xD1; ++i) ctx[i] = 0;

    ctx[10]   = (uint32_t)(uintptr_t)CALL_MEM_ALLOC(0xF310u, 0x40000000u);
    ctx[0x0B] = (uint32_t)(uintptr_t)CALL_MEM_ALLOC(0xF310u, 0x40000000u);
    ctx[0x0D] = (uint32_t)(uintptr_t)CALL_MEM_ALLOC(0x06C0u, 0x40000000u);
    ctx[0x0C] = (uint32_t)(uintptr_t)CALL_MEM_ALLOC(0x3CC0u, 0x40000000u);
    if (ctx[10] && ctx[0x0B] && ctx[0x0D] && ctx[0x0C]) {
        G_U32(0x0049D754u) = 0;
        G_U32(0x0049D75Cu) = 0;
        G_U32(0x0049D76Cu) = 0xF00000u;
        G_SET_PTR(0x0049D7A4u, (void *)0x0049D750u);
        G_U32(0x0049D770u) = 0x0049C500u;
        G_U32(0x0049D784u) = 0x0Fu;
        G_U32(0x0049D78Cu) = 0x11FFFFFu;
        G_U32(0x0049D794u) = 0xD8u;
        G_U32(0x0049D764u) = 0xF00000u;
        G_U32(0x0049D788u) = 0x120u;
        G_U32(0x0049D798u) = 0xD7FFFFu;
        G_U32(0x0049D790u) = 0x120u;
        return 0;
    }
    return 1;
}
AB_WRAP_R0(0x0041E9D0u, CloseAssault_InitAnimations, uint32_t)

/* =========================================================================
 * @va 0x0041EB50 @name CloseAssault_SetAnim @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CloseAssault_SetAnim(uint32_t anim_id, uint32_t flags) {
    if ((flags & 1u) != 0) {
        G_U32(0x0049D744u) = anim_id;
        G_U32(0x0049DAF8u) = flags;
        G_U32(0x0049D74Cu) = 0;
    } else {
        G_U32(0x0049D748u) = anim_id;
        G_U32(0x0049DAFCu) = flags;
    }
}
AB_WRAP_V2(0x0041EB50u, CloseAssault_SetAnim, uint32_t, uint32_t)

/* =========================================================================
 * @va 0x0041EB80 @name CloseAssault_RenderAnimFrame @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_CloseAssault_RenderAnimFrame(uint32_t flags, int8_t advance) {
    int32_t cur_anim = G_I32(0x0049D744u);
    if (((const int32_t *)(uintptr_t)0x00460220u)[cur_anim] == G_I32(0x0049D74Cu)) {
        cur_anim = G_I32(0x0049D748u);
        G_I32(0x0049D744u) = cur_anim;
        G_U32(0x0049DAF8u) = G_U32(0x0049DAFCu);
        G_I32(0x0049D74Cu) = 0;
    }
    uint32_t *cel = (uint32_t *)G_PTR(0x0049D7A4u);
    if (cur_anim != -1 && (advance != 0 || G_I32(0x0049D74Cu) == 0)) {
        G_U32(0x0049DAF8u) |= flags;
        if ((flags & 4u) != 0) {
            G_SET_PTR(0x0049DAF4u, G_PTR(0x0049DB00u));
        } else if (G_I32(0x0049D74Cu) == 0) {
            G_SET_PTR(0x0049DAF4u, (void *)(uintptr_t)((const uint32_t *)(uintptr_t)0x0049DB00u)[cur_anim]);
        }
        uint32_t *ctx = (uint32_t *)G_PTR(0x0049D7A8u);
        uint8_t *frm = (uint8_t *)G_PTR(0x0049DAF4u);
        CALL_TGV_DECODE(ctx, frm);
        if ((flags & 4u) == 0) {
            G_I32(0x0049D74Cu) = G_I32(0x0049D74Cu) + 1;
            G_SET_PTR(0x0049DAF4u, frm + *(int32_t *)(frm + 4));
        }
        cel[0x0D] &= 0xFFFFFFBFu;
        uint32_t fb = ctx[10];
        cel[9]    = fb + 0x10u;
        cel[10]   = fb + 0x12Fu;
        cel[0x0C] = fb + 0xF1F0u;
        cel[0x0B] = fb + 0xF30Fu;
        if ((flags & 2u) == 0) {
            cel[0] = 0u;         cel[2] = 0x1400000u; cel[4] = 0x1400000u; cel[6] = 0u;
        } else {
            cel[0] = 0x1400000u; cel[2] = 0u;         cel[4] = 0u;         cel[6] = 0x1400000u;
        }
#ifdef SH_ENHANCED
        if (sh_enh_gpu_3d_active() && g_enh_scene.has_3d_frame) {
            enh_scene_push_overlay(cel, 0.0f, 0.0f, 320.0f, 240.0f,
                                   ((flags & 2u) != 0) ? 1 : 0, ENH_OV_FULL_COVER, 1);
        } else {
            CALL_DRAW_CEL(cel, 1, 0);
        }
#else
        CALL_DRAW_CEL(cel, 1, 0);
#endif
        return 1;
    }
#ifdef SH_ENHANCED
    if (sh_enh_gpu_3d_active() && g_enh_scene.has_3d_frame) {
        enh_scene_push_overlay(cel, 0.0f, 0.0f, 320.0f, 240.0f,
                               (cel[0] != 0u) ? 1 : 0, ENH_OV_FULL_COVER, 1);
    } else {
        CALL_DRAW_CEL(cel, 1, 0);
    }
#else
    CALL_DRAW_CEL(cel, 1, 0);
#endif
    return 0;
}
AB_WRAP_R2(0x0041EB80u, CloseAssault_RenderAnimFrame, uint32_t, uint32_t, int8_t)

/* =========================================================================
 * @va 0x00420850 @name CloseAssault_ResolveAIMeleeRoll @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_CloseAssault_ResolveAIMeleeRoll(uint32_t *term, uint32_t st_va, int32_t hdg) {
    uint32_t wl = term[9];
    uint32_t wr = term[8];
    const uint8_t *wt = (const uint8_t *)(uintptr_t)(0x0045C7A8u + wr * 0x18u);
    if ((*wt & 1u) == 0) {
        wt = (const uint8_t *)(uintptr_t)(0x0045C7A8u + wl * 0x18u);
        if ((*wt & 1u) == 0) return -1;
    }

    int32_t rel = hdg - (int32_t)(*term & 0xFFu) + 0x20;
    if (rel < 0) rel += 0x100;
    if (rel > 0x100) rel -= 0x100;
    uint32_t quad = (uint32_t)rel & 0xC0u;

    uint32_t r = CALL_RAND_TRACKED(0x1F);
    uint8_t base = (quad == 0)
                   ? ((const uint8_t *)(uintptr_t)0x0045C928u)[(uint32_t)wt[0x16] * 7u]
                   : ((const uint8_t *)(uintptr_t)0x0045C929u)[(uint32_t)wt[0x16] * 7u];
    int32_t score = (int32_t)base + (int32_t)term[0x19];
    if ((term[10] & 0x2000000u) != 0) score += 0x0F;
    if ((term[10] & 0x4000u) != 0)    score += 0x1E;
    if (quad == 0) {
        if (wl == 5u || wr == 5u) score += 7;
    } else if (quad == 0x40u) {
        if (wr == 5u) return 0;
    } else if (quad == 0xC0u && wl == 5u) {
        return 0;
    }
    if (score > 0x80) score = 0x80;
    int32_t res = ((int32_t)(r & 0x7Fu) + 1) - (0x80 - score);
    if (res < 0 && res > -0x14) res = 0;
    if (quad != 0 && res > 0)   res = 0;
    if (res == 0) CALL_TERM_MELEE_DMG(term, st_va);
    return res;
}
AB_WRAP_R3(0x00420850u, CloseAssault_ResolveAIMeleeRoll, int32_t, uint32_t *, uint32_t, int32_t)

/* =========================================================================
 * @va 0x004209B0 @name CloseAssault_EngageStealer @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_CloseAssault_EngageStealer(uint32_t *term) {
    uint32_t t0 = *term;
    if ((t0 & 0x100000u) != 0) return 1;
    uint32_t st_va = term[0x13];
    if ((*(uint8_t *)(uintptr_t)(st_va + 0x2Eu) & 0x80u) == 0 && *(int32_t *)(uintptr_t)(st_va + 0x54u) == 0) {
        *term = t0 | 0x8000u;
        uint32_t hdg = CALL_HEADING((uint32_t)(uintptr_t)term, st_va);
        if (hdg != (t0 & 0xFFu)) return 2;
        if ((*(uint8_t *)(uintptr_t)term[3] & 8u) != 0) {
            uint32_t *dr = CALL_DOOR_BETWEEN(term[3], *(uint32_t *)(uintptr_t)(term[0x13] + 0x0Cu));
            if (dr != NULL) CALL_DOOR_OPEN(dr, 0x200000u);
        }
        ((uint8_t *)(term + 0x0C))[0] = 0;
        ((uint8_t *)term)[0x31] = 8u;
        *term = (*term & 0xEFFEFFFFu) | 0x100000u;
        ((uint8_t *)term)[0x33] = 10u;
        CALL_VOICE_EVT((void *)0x00478A48u, term, 0, 0, 0, 0, 0, 0);
        return 0;
    }
    return 1;
}
AB_WRAP_R1(0x004209B0u, CloseAssault_EngageStealer, uint32_t, uint32_t *)

/* =========================================================================
 * @va 0x00421AB0 @name CloseAssault_OnStealerContact @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CloseAssault_OnStealerContact(uint32_t *st, uint32_t *term) {
    int handled = 0;
    if ((st[0x0B] & 0x80u) != 0 && (uint32_t *)(uintptr_t)st[7] == term &&
        (*term & 0x300000u) == 0x200000u && (uint32_t *)(uintptr_t)term[0x13] == st) {
        uint32_t rc = reimpl_CloseAssault_EngageStealer(term);
        if (rc == 0) {
            handled = 1;
            *st &= 0xEFFFFFFFu;
            st[0x0B] = (st[0x0B] & ~0x80u) | 0x100u;
        } else if (rc == 2u) {
            handled = 1;
        }
    }
    if (handled) return;

    if ((*term & 0x308000u) == 0x200000u && (uint32_t *)(uintptr_t)term[0x13] != st &&
        (st[0x0B] & 0x80u) == 0) {
        CALL_ST_RESET((uint32_t *)(uintptr_t)term[0x13]);
        term[0x13] = (uint32_t)(uintptr_t)st;
        CALL_ST_SET_TGT(st, (uint32_t)(uintptr_t)term, 0);
        st[0x0B] |= 0x84u;
        uint32_t rc = reimpl_CloseAssault_EngageStealer(term);
        if (rc == 0) {
            handled = 1;
            *st &= 0xEFFFFFFFu;
            st[0x0B] = (st[0x0B] & ~0x80u) | 0x100u;
        } else if (rc == 2u) {
            handled = 1;
        }
    }
    if (handled) return;

    if ((*term & 0x200000u) == 0 && (st[0x0B] & 0x180u) == 0) {
        if ((uint32_t *)(uintptr_t)st[7] == term) {
            if ((reimpl_CloseAssault_StartEngagement(term, (uint32_t)(uintptr_t)st, 1) & 0xFFu) != 0) {
                st[0x0B] |= 0x84u;
                reimpl_CloseAssault_EngageStealer(term);
            }
        }
    } else if ((G_U8(0x0047A994u) & 7u) == 0) {
        uint32_t hdg = CALL_HEADING((uint32_t)(uintptr_t)term, (uint32_t)(uintptr_t)st);
        if (reimpl_CloseAssault_ResolveAIMeleeRoll(term, (uint32_t)(uintptr_t)st, (int32_t)hdg) < 0) {
            CALL_TERM_KILL(term, 0x200000u);
        }
    }
}
AB_WRAP_V2(0x00421AB0u, CloseAssault_OnStealerContact, uint32_t *, uint32_t *)

/* =========================================================================
 * @va 0x00424460 @name CloseAssault_HandlePlayerMeleeInput @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CloseAssault_HandlePlayerMeleeInput(int8_t is_attack) {
    if (G_PTR(0x00472938u) != NULL && G_PTR(0x00472934u) != NULL) return;
    int do_r = 0, do_l = 0;
    uint32_t rnd = CALL_RAND_FAST();
    uint32_t st_flags = G_U32(0x0049D4C4u);
    if (G_U8(0x0049D3BCu) != 0) st_flags ^= 8u;

    uint32_t *cels = (uint32_t *)(uintptr_t)0x0049D3C0u;
    uint32_t *player = (uint32_t *)G_PTR(0x0047A9A4u);
    const uint32_t *tbl;
    uint32_t variant;

    if (is_attack == 0) {
        tbl = (const uint32_t *)(uintptr_t)0x004733C0u;
        if (cels[G_I32(0x0049D438u)] != 0 && G_PTR(0x00472938u) == NULL) do_r = 1;
        if (cels[G_I32(0x0049D48Cu)] != 0 && G_PTR(0x00472934u) == NULL && do_r && (rnd & 0x400000u) != 0) {
            do_r = 0; do_l = 1;
        }
        variant = rnd & 3u;
        if ((G_U32(0x0049D4C4u) & 2u) != 0) {
            int32_t rem = G_I32(0x0049D478u) - G_I32(0x0049D440u);
            int32_t win = ((st_flags & 8u) != 0) ? G_I32(0x0049D4F4u) : G_I32(0x0049D494u);
            if (rem < 4 || rem >= win || (((uint8_t *)player)[0x2B] & 8u) != 0) {
                if (rem < 4) { do_l = 0; do_r = 0; }
            } else {
                tbl = (const uint32_t *)(uintptr_t)0x00473410u;
                variant = (uint32_t)(8 - rem);
                if ((st_flags & 8u) == 0) {
                    if (cels[G_I32(0x0049D438u)] != 0 && G_PTR(0x00472938u) == NULL) {
                        do_r = 1; do_l = 0; G_U8(0x0049D4B9u) = 0;
                    }
                } else {
                    if (cels[G_I32(0x0049D48Cu)] != 0 && G_PTR(0x00472934u) == NULL) {
                        do_r = 0; do_l = 1; G_U8(0x0049D4B9u) = 0;
                    }
                }
            }
        }
    } else {
        tbl = (const uint32_t *)(uintptr_t)0x00473320u;
        if (cels[G_I32(0x0049D438u)] != 0 && G_PTR(0x00472938u) == NULL &&
            (((const uint8_t *)(uintptr_t)0x0045C7A9u)[player[8] * 0x18u] & 1u) != 0) {
            do_r = 1;
        }
        if (cels[G_I32(0x0049D48Cu)] != 0 && G_PTR(0x00472934u) == NULL &&
            (((const uint8_t *)(uintptr_t)0x0045C7A9u)[player[9] * 0x18u] & 1u) != 0) {
            do_l = 1;
            if (do_r && (rnd & 0x800000u) != 0) {
                if ((rnd & 0x400000u) == 0) do_l = 0;
                else                         do_r = 0;
            }
        }
        variant = rnd & 3u;
        if ((G_U32(0x0049D4C4u) & 1u) != 0) {
            int32_t rem = G_I32(0x0049D478u) - G_I32(0x0049D440u);
            int32_t win = ((st_flags & 8u) != 0) ? G_I32(0x0049D3FCu) : G_I32(0x0049D3ACu);
            if (rem > 3 && rem < win) {
                tbl = (const uint32_t *)(uintptr_t)0x00473370u;
                G_U8(0x0049D4B8u) = 1;
                variant = (uint32_t)(8 - rem);
            }
        }
    }

    if (do_r) {
        uint8_t *anim = (uint8_t *)(uintptr_t)tbl[player[8]];
        G_SET_PTR(0x00472938u, anim);
        if (anim != NULL) {
            G_SET_PTR(0x00472938u, anim + variant * 0x0Cu);
            if ((((const uint8_t *)(uintptr_t)0x0045C7A8u)[player[8] * 0x18u] & 1u) != 0) {
                G_I32(0x0049D47Cu) = CALL_SFX_PLAY(0x12, 0x78, 0, 0, 0x6C00, 0);
            }
        }
    }
    if (do_l) {
        uint8_t *anim = (uint8_t *)(uintptr_t)tbl[player[9]];
        G_SET_PTR(0x00472934u, anim);
        if (anim != NULL) {
            G_SET_PTR(0x00472934u, anim + variant * 0x0Cu);
            if ((((const uint8_t *)(uintptr_t)0x0045C7A8u)[player[9] * 0x18u] & 1u) != 0) {
                G_I32(0x0049D4D0u) = CALL_SFX_PLAY(0x16, 0x78, 0, 0, 0x6C00, 0);
            }
        }
    }
}
AB_WRAP_V1(0x00424460u, CloseAssault_HandlePlayerMeleeInput, int8_t)

/* =========================================================================
 * @va 0x00424720 @name CloseAssault_TriggerDoorBashSwing @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CloseAssault_TriggerDoorBashSwing(void *term) {
    if (term == G_PTR(0x0047A9A4u) && G_PTR(0x00472934u) == NULL && G_PTR(0x00472938u) == NULL) {
        uint32_t r = CALL_RAND_FAST();
        G_SET_PTR(0x00472934u, (uint8_t *)G_PTR(0x00473388u) + (r & 3u) * 0x0Cu);
        if (G_I32(0x0049D4D0u) == 0) {
            G_I32(0x0049D4D0u) = CALL_SFX_PLAY(0x16, 0x78, 0, 0, 0x6C00, 0);
        }
    }
}
AB_WRAP_V1(0x00424720u, CloseAssault_TriggerDoorBashSwing, void *)

/* =========================================================================
 * @va 0x00424790 @name Draw_FirstPerson_CloseCombat_Weapons @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Draw_FirstPerson_CloseCombat_Weapons(void) {
    uint8_t adv = 1;
    if (G_I32(0x0049D4F0u) != 0) {
        adv = (uint8_t)(reimpl_CloseAssault_StepStealerOverlay() & 0xFFu);
    }

    uint32_t *cels = (uint32_t *)(uintptr_t)0x0049D3C0u;
    uint32_t *player = (uint32_t *)G_PTR(0x0047A9A4u);

    int32_t *anim_l = (int32_t *)G_PTR(0x00472934u);
    if (anim_l != NULL) {
        uint8_t *cel = (uint8_t *)(uintptr_t)cels[G_I32(0x0049D48Cu)];
        if (cel != NULL) {
            CALL_CEL_POS(cel, anim_l[0], anim_l[1]);
            *(uint32_t *)(cel + 0x34) &= 0xFFFFFFBFu;
            if ((((uint8_t *)(anim_l + 2))[0] & 1u) != 0 &&
                (((const uint8_t *)(uintptr_t)0x0045C7A8u)[player[9] * 0x18u] & 1u) != 0) {
                CALL_SFX_VOL(G_I32(0x0049D4D0u), 0x10000);
            }
            CALL_CEL_NOP2();
#ifdef SH_ENHANCED
            if (sh_enh_gpu_3d_active() && g_enh_scene.has_3d_frame) {
                const uint32_t *uc = (const uint32_t *)cel;
                float x0 = (float)anim_l[0];
                float y0 = (float)anim_l[1];
                enh_scene_push_overlay(uc, x0, y0, x0 + (float)uc[0x0E], y0 + (float)uc[0x11],
                                       0, ENH_OV_LEFT_WEAPON, 0);
            } else {
                CALL_DRAW_CEL(cel, 1, 0);
            }
#else
            CALL_DRAW_CEL(cel, 1, 0);
#endif
            if (adv != 0) {
                anim_l = reimpl_CloseAssault_AdvanceWeaponAnim(anim_l);
                G_SET_PTR(0x00472934u, anim_l);
#ifdef SH_ENHANCED
                if (sh_enh_gpu_3d_active() && g_enh_scene.has_3d_frame && anim_l != NULL) {
                    const uint32_t *uc = (const uint32_t *)cel;
                    float nx0 = (float)anim_l[0];
                    float ny0 = (float)anim_l[1];
                    enh_scene_set_last_overlay_target(nx0, ny0, nx0 + (float)uc[0x0E], ny0 + (float)uc[0x11]);
                }
#endif
            }
        }
    }
    if (G_PTR(0x00472934u) == NULL && G_I32(0x0049D4D0u) != 0) {
        CALL_SFX_STOP(G_I32(0x0049D4D0u));
        G_I32(0x0049D4D0u) = 0;
    }

    int32_t *anim_r = (int32_t *)G_PTR(0x00472938u);
    if (anim_r != NULL) {
        uint8_t *cel = (uint8_t *)(uintptr_t)cels[G_I32(0x0049D438u)];
        if (cel != NULL) {
            CALL_CEL_POS(cel, anim_r[0], anim_r[1]);
            *(uint32_t *)(cel + 0x34) &= 0xFFFFFFBFu;
            CALL_CEL_FLIP(cel);
            if ((((uint8_t *)(anim_r + 2))[0] & 1u) != 0 &&
                (((const uint8_t *)(uintptr_t)0x0045C7A8u)[player[8] * 0x18u] & 1u) != 0) {
                CALL_SFX_VOL(G_I32(0x0049D47Cu), 0x10000);
            }
            CALL_CEL_NOP2();
#ifdef SH_ENHANCED
            if (sh_enh_gpu_3d_active() && g_enh_scene.has_3d_frame) {
                const uint32_t *uc = (const uint32_t *)cel;
                float x0 = (float)anim_r[0];
                float y0 = (float)anim_r[1];
                enh_scene_push_overlay(uc, x0, y0, x0 + (float)uc[0x0E], y0 + (float)uc[0x11],
                                       1, ENH_OV_RIGHT_WEAPON, 0);
            } else {
                CALL_DRAW_CEL(cel, 1, 0);
            }
#else
            CALL_DRAW_CEL(cel, 1, 0);
#endif
            if (adv != 0) {
                anim_r = reimpl_CloseAssault_AdvanceWeaponAnim(anim_r);
                G_SET_PTR(0x00472938u, anim_r);
#ifdef SH_ENHANCED
                if (sh_enh_gpu_3d_active() && g_enh_scene.has_3d_frame && anim_r != NULL) {
                    const uint32_t *uc = (const uint32_t *)cel;
                    float nx0 = (float)anim_r[0];
                    float ny0 = (float)anim_r[1];
                    enh_scene_set_last_overlay_target(nx0, ny0, nx0 + (float)uc[0x0E], ny0 + (float)uc[0x11]);
                }
#endif
            }
        }
    }
    if (G_PTR(0x00472938u) == NULL && G_I32(0x0049D47Cu) != 0) {
        CALL_SFX_STOP(G_I32(0x0049D47Cu));
        G_I32(0x0049D47Cu) = 0;
    }
}
AB_WRAP_V0(0x00424790u, Draw_FirstPerson_CloseCombat_Weapons)

/* =========================================================================
 * @va 0x004249A0 @name CloseAssault_AdvanceWeaponAnim @status VERIFIED_AB
 * ========================================================================= */
static int32_t *__cdecl reimpl_CloseAssault_AdvanceWeaponAnim(int32_t *frame_ptr) {
    int32_t *next = frame_ptr + 3;
    if (*next == 0x2712) {
        if ((CALL_RAND_FAST() & 0x800u) == 0 || G_I32(0x0049D4F0u) == 0) next = frame_ptr + 6;
        else next = next + frame_ptr[4] * 3;
    }
    if (*next == 0x2711) {
        if (G_I32(0x0049D4F0u) == 0) next = next + 3;
        else                         next = next + next[1] * 3;
    }
    if (*next == 10000) next = NULL;
    return next;
}
AB_WRAP_R1(0x004249A0u, CloseAssault_AdvanceWeaponAnim, int32_t *, int32_t *)

/* =========================================================================
 * @va 0x00424A00 @name CloseAssault_StepStealerOverlay @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_CloseAssault_StepStealerOverlay(void) {
    uint32_t flags = 0;
    uint8_t adv = 1;
    uint32_t p0 = *(uint32_t *)G_PTR(0x0047A9A4u);
    if ((p0 & 0x100000u) != 0) {
        if (G_I32(0x0049D440u) == G_I32(0x0049D4DCu)) flags = 4u;
        if (G_U8(0x0049D3BCu) != 0) flags |= 2u;
        int8_t do_adv = (G_I32(0x0047B020u) == 0) ? 1 : 0;
        if (G_U8(0x0049D508u) != 0 && (G_U8(0x0047A994u) & 1u) != 0) do_adv = 0;
        adv = (uint8_t)(reimpl_CloseAssault_RenderAnimFrame(flags, do_adv) & 0xFFu);
        if (G_U8(0x0049D490u) == 0 && adv != 0) {
            G_I32(0x0049D440u) = G_I32(0x0049D440u) + 1;
        }
    }
    G_I32(0x0049D4F0u) = G_I32(0x0049D4F0u) + 1;
    if (G_U8(0x0049D490u) == 0) {
        reimpl_CloseAssault_UpdateFSM();
    }
    return adv;
}
AB_WRAP_R0(0x00424A00u, CloseAssault_StepStealerOverlay, uint32_t)

/* =========================================================================
 * @va 0x00424AA0 @name CloseAssault_ResetMissionState @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CloseAssault_ResetMissionState(void) {
    G_U32(0x0049D4B0u) = 0xFFFFFFFFu;
    G_U32(0x0049D4B4u) = 0xFFFFFFFFu;
    G_U32(0x0049D3C0u) = 0;
    G_U32(0x0049D3C4u) = 0;
    G_U32(0x0049D504u) = 0;
    reimpl_CloseAssault_LoadPlayerWeaponTimings();
}
AB_WRAP_V0(0x00424AA0u, CloseAssault_ResetMissionState)

/* =========================================================================
 * @va 0x00424AD0 @name CloseAssault_LoadPlayerWeaponTimings @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CloseAssault_LoadPlayerWeaponTimings(void) {
    uint32_t *player = (uint32_t *)G_PTR(0x0047A9A4u);
    uint32_t wr = player[8];
    uint32_t wl = player[9];
    G_U32(0x0049D3ACu) = (uint32_t)((const uint8_t *)(uintptr_t)0x0045C7B0u)[wr * 0x18u] + 7u;
    G_U32(0x0049D494u) = (uint32_t)((const uint8_t *)(uintptr_t)0x0045C7B1u)[wr * 0x18u] + 7u;
    G_U32(0x0049D3CCu) = *(const uint32_t *)(uintptr_t)(0x0045C7ACu + wr * 0x18u);
    G_U32(0x0049D3C0u) = ((const uint32_t *)(uintptr_t)0x0049D220u)[wr];
    G_U32(0x0049D438u) = 0;
    G_U32(0x0049D4F8u) = *(const uint32_t *)(uintptr_t)(0x0045C7ACu + wl * 0x18u);
    G_U32(0x0049D48Cu) = 1;
    G_U32(0x0049D3FCu) = (uint32_t)((const uint8_t *)(uintptr_t)0x0045C7B0u)[wl * 0x18u] + 7u;
    G_U32(0x0049D4F4u) = (uint32_t)((const uint8_t *)(uintptr_t)0x0045C7B1u)[wl * 0x18u] + 7u;
    G_U32(0x0049D3C4u) = ((const uint32_t *)(uintptr_t)0x0049D220u)[wl];
}
AB_WRAP_V0(0x00424AD0u, CloseAssault_LoadPlayerWeaponTimings)

/* =========================================================================
 * @va 0x00424B80 @name CloseAssault_InitStubThunk @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CloseAssault_InitStubThunk(void) { }
AB_WRAP_V0(0x00424B80u, CloseAssault_InitStubThunk)

/* =========================================================================
 * @va 0x00424B90 @name CloseAssault_InitStub @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CloseAssault_InitStub(void) { }
AB_WRAP_V0(0x00424B90u, CloseAssault_InitStub)

/* =========================================================================
 * @va 0x00424BA0 @name CloseAssault_UpdateFSM @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CloseAssault_UpdateFSM(void) {
    uint8_t *fsm = (uint8_t *)G_PTR(0x00472D38u);
    if (G_I32(0x0049D4A8u) == 0) {
        reimpl_CloseAssault_SelectNextFSMState();
        if (G_I32(0x0049D4A8u) == 0) return;
        uint32_t anim = (G_I32(0x0049D4A8u) < 0)
                        ? 0xFFFFFFFFu
                        : (uint32_t)fsm[G_I32(0x0049D4A8u) * 0x10 + 0x3D];
        reimpl_CloseAssault_SetAnim(anim, 0);
        if (G_I32(0x0049D4A8u) == 0) return;
    }

    if (G_I32(0x0049D440u) < G_I32(0x0049D478u)) return;

    uint32_t *player = (uint32_t *)G_PTR(0x0047A9A4u);
    if ((G_U32(0x0049D4C4u) & 0x80u) != 0) {
        uint8_t died = ((G_U32(0x0049D4C4u) & 0x40u) != 0) ? 1u : 0u;
        G_U8(0x0049D448u) = died;
        if (G_U8(0x0045D4D4u) == 0) {
            reimpl_CloseAssault_EndPlayerEngagement();
            if (died == 0) {
                CALL_SFX_STOP(G_I32(0x0049D47Cu));
                CALL_SFX_STOP(G_I32(0x0049D4D0u));
            } else {
                CALL_TERM_KILL(player, 0x200000u);
                G_I32(0x0045D6D8u) = 0x0C;
            }
            *player &= 0xFFCF7FFFu;
            return;
        }
        G_U32(0x00472930u) |= 4u;
        if (died != 0) {
            G_U32(0x00472930u) |= 5u;
            G_I32(0x0045D6D8u) = 0x0C;
        }
        return;
    }

    if (G_I32(0x0049D4A8u) > 0) G_I32(0x0049D4ECu) = G_I32(0x0049D4A8u);
    int32_t st = G_I32(0x0049D4ECu);
    G_SET_PTR(0x0049D498u, fsm + st * 0x10 + 0x38);
    uint8_t sf = fsm[st * 0x10 + 0x3C];
    G_U32(0x0049D4C4u) = sf;
    G_I32(0x0049D440u) = 0;
    uint32_t dur = fsm[st * 0x10 + 0x3E];
    G_U32(0x0049D4DCu) = dur;
    G_U32(0x0049D478u) = ((sf & 0x10u) == 0) ? (dur + 1u) : dur;
    G_U8(0x0049D4B9u) = 1;
    G_U8(0x0049D4B8u) = 0;

    if ((sf & 0xC0u) == 0x80u) {
        if (G_U8(0x0045D4D4u) == 0) {
            CALL_ST_KILL((uint32_t *)(uintptr_t)player[0x13], player[7], 1);
        } else {
            G_U32(0x00472930u) |= 2u;
        }
    }
    if ((G_U32(0x0049D4C4u) & 4u) != 0) {
        G_U8(0x0049D3BCu) = ((CALL_RAND_FAST() & 0x20u) != 0) ? 1u : 0u;
    }
    uint32_t eff = G_U32(0x0049D4C4u);
    if (G_U8(0x0049D3BCu) != 0) eff ^= 8u;
    if ((G_U32(0x0049D4C4u) & 2u) != 0) {
        uint32_t w = ((eff & 8u) == 0) ? player[8] : player[9];
        if (w == 5u) G_U8(0x0049D4B9u) = 0;
    }
    if ((G_U32(0x0049D4C4u) & 0x20u) != 0) {
        int32_t sfx;
        if ((eff & 8u) == 0) { CALL_SFX_STOP(G_I32(0x0049D47Cu)); sfx = 0x14; }
        else                 { CALL_SFX_STOP(G_I32(0x0049D4D0u)); sfx = 0x18; }
        uint32_t *ene = (uint32_t *)(uintptr_t)player[0x13];
        CALL_SFX_PLAY(sfx, 0x78, (int32_t)ene[1], (int32_t)ene[2], 0x7700, (int32_t)(uintptr_t)ene);
        G_I32(0x0045D6D8u) = 0x0C;
        CALL_TERM_MELEE_DMG(player, player[0x13]);
    }
    if ((G_U8(0x0049D4C4u) & 0xC0u) == 0x80u) {
        int32_t sfx;
        if ((eff & 8u) == 0) { CALL_SFX_STOP(G_I32(0x0049D47Cu)); sfx = 0x15; }
        else                 { CALL_SFX_STOP(G_I32(0x0049D4D0u)); sfx = 0x19; }
        uint32_t *ene = (uint32_t *)(uintptr_t)player[0x13];
        CALL_SFX_PLAY(sfx, 0x78, (int32_t)ene[1], (int32_t)ene[2], 0x7700, (int32_t)(uintptr_t)ene);
        G_I32(0x0045D6D8u) = 7;
    }
    G_I32(0x0049D4A8u) = 0;
    while (G_I32(0x0049D3D0u) != 0) {
        G_I32(0x0049D3D0u) = G_I32(0x0049D3D0u) - 1;
        reimpl_CloseAssault_DebugHookStubA();
        reimpl_CloseAssault_DebugHookStubB();
    }
}
AB_WRAP_V0(0x00424BA0u, CloseAssault_UpdateFSM)

/* =========================================================================
 * @va 0x00424EC0 @name CloseAssault_SelectNextFSMState @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CloseAssault_SelectNextFSMState(void) {
    if (G_I32(0x0049D478u) - G_I32(0x0049D440u) >= 4) return;
    if ((G_U8(0x0049D4C4u) & 0x80u) != 0) {
        G_I32(0x0049D4A8u) = -1;
        return;
    }
    uint32_t r = CALL_RAND_FAST();
    uint32_t idx = r & 7u;
    if ((G_U8(0x0049D4C4u) & 1u) != 0) {
        idx = (G_U8(0x0049D4B8u) == 0) ? (r & 3u) : (idx | 4u);
    } else if ((G_U8(0x0049D4C4u) & 2u) != 0) {
        idx = (G_U8(0x0049D4B9u) == 0) ? (r & 3u) : (idx | 4u);
    }
    uint8_t *fsm = (uint8_t *)G_PTR(0x00472D38u);
    uint8_t *player = (uint8_t *)G_PTR(0x0047A9A4u);
    int32_t st = G_I32(0x0049D4ECu);
    if ((player[0x2A] & 1u) == 0 && (G_U8(0x004A2848u) & 2u) == 0) {
        G_I32(0x0049D4A8u) = fsm[st * 0x10 + (int32_t)idx + 0x40];
    } else {
        G_I32(0x0049D4A8u) = fsm[st * 0x10 + 0x3F];
    }
}
AB_WRAP_V0(0x00424EC0u, CloseAssault_SelectNextFSMState)

/* =========================================================================
 * @va 0x00424F70 @name CloseAssault_EndPlayerEngagement @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CloseAssault_EndPlayerEngagement(void) {
    G_I32(0x0049D4F0u) = 0;
    G_U8(0x0047A99Cu) = 0;
    CALL_SFX_STOP(G_I32(0x0049D47Cu));
    CALL_SFX_STOP(G_I32(0x0049D4D0u));
    CALL_VOICE_PRIME();
    CALL_INPUT_NOP();
}
AB_WRAP_V0(0x00424F70u, CloseAssault_EndPlayerEngagement)

/* =========================================================================
 * @va 0x00424FB0 @name CloseAssault_StartEngagement @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_CloseAssault_StartEngagement(uint32_t *term, uint32_t st_va, int8_t skip_los) {
    static const int32_t k_start_states[13] = {
        0x24, 0x00, 0x12, 0x29, 0x1C, 0x21, 0x21, 0x2E, 0x2E, 0x2E, 0x16, 0x16, 0x16
    };
    if ((*(uint8_t *)(uintptr_t)(st_va + 0x2Eu) & 0x80u) != 0) return 0;
    if (skip_los == 0 &&
        (CALL_CHECK_LOS((uint32_t *)(uintptr_t)term[3],
                        (int32_t)term[1] >> 16, (int32_t)term[2] >> 16,
                        *(int32_t *)(uintptr_t)(st_va + 4u) >> 16,
                        *(int32_t *)(uintptr_t)(st_va + 8u) >> 16, 0x49u, 2) & 0xFFu) == 0) {
        return 0;
    }
    uint32_t t0 = *term;
    if ((t0 & 0x200000u) != 0) {
        CALL_VOICE_EVT((void *)0x00478A88u, term, 0, 0, 0, 0, 0, 0);
        return 0;
    }
    term[0x13] = st_va;
    term[10] &= 0xFFFEFFFFu;
    *term = (t0 & 0xFFF7FFFFu) | 0x200000u;

    if (term == (uint32_t *)G_PTR(0x0047A9A4u)) {
        G_U8(0x0049D508u) = (G_U8(0x0045D4D4u) != 0 && G_U32(0x004A27E4u) < 0x168u) ? 1u : 0u;
        if ((G_U8(0x004A2848u) & 1u) != 0) {
            G_I32(0x0049D4ECu) = 0;
        } else {
            int32_t agg = *(int32_t *)(uintptr_t)(st_va + 0x3Cu);
            if (agg < 0x81 && (int32_t)term[0x18] > 7) {
                int32_t idx = (int32_t)(CALL_RAND_FAST() & 3u) + ((agg + G_I32(0x004A27E8u) - 0x80) >> 5);
                if (idx < 0) idx = 0;
                if (idx > 0x0C) idx = 0x0C;
                G_I32(0x0049D4ECu) = k_start_states[idx];
            } else {
                G_I32(0x0049D4ECu) = 0x16;
            }
        }
        uint8_t *fsm = (uint8_t *)G_PTR(0x00472D38u);
        int32_t st = G_I32(0x0049D4ECu);
        G_I32(0x0049D4A8u) = 0;
        G_SET_PTR(0x0049D498u, fsm + st * 0x10 + 0x38);
        G_U32(0x0049D4C4u) = fsm[st * 0x10 + 0x3C];
        G_I32(0x0049D440u) = 0;
        G_U8(0x0049D3BCu) = 0;
        G_U32(0x0049D478u) = fsm[st * 0x10 + 0x3E];
        G_U32(0x0049D4DCu) = G_U32(0x0049D478u);
        reimpl_CloseAssault_SetAnim(fsm[st * 0x10 + 0x3D], 1u);
        G_I32(0x0049D3D0u) = 0;
        reimpl_CloseAssault_UpdateFSM();
        G_U8(0x0049D4B9u) = 1;
        G_I32(0x0049D4F0u) = 1;
        G_U8(0x0049D4B8u) = 0;
        G_I32(0x0049D43Cu) = 0;
        G_U8(0x0049D490u) = 0;
        G_U32(0x0049D49Cu) = 0;
        G_U8(0x0047A99Cu) = 1;
        G_U32(0x0047A9A0u) = 10u;
        G_U8(0x0049D4E8u) = 1;
        G_I32(0x0049D3B0u) = CALL_GUEST_CLOCK();
        if (G_PTR(0x00472934u) == NULL && term[9] == 5u) {
            G_SET_PTR(0x00472934u, (void *)0x00472DD8u);
            G_I32(0x0049D4D0u) = CALL_SFX_PLAY(0x16, 0x78, 0, 0, 0x6C00, 0);
        }
        if (G_PTR(0x00472938u) == NULL && term[8] == 5u) {
            G_SET_PTR(0x00472938u, (void *)0x00472DD8u);
            G_I32(0x0049D47Cu) = CALL_SFX_PLAY(0x12, 0x78, 0, 0, 0x6C00, 0);
        }
    } else {
        CALL_VOICE_EVT((void *)0x00478A68u, (void *)7u, 0, 0, 0, 0, 0, 0);
    }
    return 1;
}
AB_WRAP_R3(0x00424FB0u, CloseAssault_StartEngagement, uint32_t, uint32_t *, uint32_t, int8_t)

/* =========================================================================
 * @va 0x004252D0 @name CloseAssault_DebugHookStubA @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_CloseAssault_DebugHookStubA(void) { return 0; }
AB_WRAP_R0(0x004252D0u, CloseAssault_DebugHookStubA, uint32_t)

/* =========================================================================
 * @va 0x004252E0 @name CloseAssault_DebugHookStubB @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_CloseAssault_DebugHookStubB(void) { }
AB_WRAP_V0(0x004252E0u, CloseAssault_DebugHookStubB)

void reimpl_register_close_assault(void) {
    AB_REG(0x0041E9D0u, CloseAssault_InitAnimations, 2);
    AB_REG(0x0041EB50u, CloseAssault_SetAnim, 0);
    AB_REG(0x0041EB80u, CloseAssault_RenderAnimFrame, 2);
    AB_REG(0x00420850u, CloseAssault_ResolveAIMeleeRoll, 0);
    AB_REG(0x004209B0u, CloseAssault_EngageStealer, 0);
    AB_REG(0x00421AB0u, CloseAssault_OnStealerContact, 0);
    AB_REG(0x00424460u, CloseAssault_HandlePlayerMeleeInput, 0);
    AB_REG(0x00424720u, CloseAssault_TriggerDoorBashSwing, 0);
    AB_REG(0x00424790u, Draw_FirstPerson_CloseCombat_Weapons, 2);
    AB_REG(0x004249A0u, CloseAssault_AdvanceWeaponAnim, 0);
    AB_REG(0x00424A00u, CloseAssault_StepStealerOverlay, 2);
    AB_REG(0x00424AA0u, CloseAssault_ResetMissionState, 0);
    AB_REG(0x00424AD0u, CloseAssault_LoadPlayerWeaponTimings, 0);
    AB_REG(0x00424B80u, CloseAssault_InitStubThunk, 1);
    AB_REG(0x00424B90u, CloseAssault_InitStub, 1);
    AB_REG(0x00424BA0u, CloseAssault_UpdateFSM, 0);
    AB_REG(0x00424EC0u, CloseAssault_SelectNextFSMState, 0);
    AB_REG(0x00424F70u, CloseAssault_EndPlayerEngagement, 0);
    AB_REG(0x00424FB0u, CloseAssault_StartEngagement, 0);
    AB_REG(0x004252D0u, CloseAssault_DebugHookStubA, 1);
    AB_REG(0x004252E0u, CloseAssault_DebugHookStubB, 1);
}
