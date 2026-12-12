/*
 * voice_speech.c - Phase 2 Batch 10B: VoiceSpeech subsystem (22/22 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"
#include "host/low_alloc.h"
#include "host/shims.h"

#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef uint32_t  (__cdecl *fn_rng_t)(void);
typedef uint32_t  (__cdecl *fn_u32_r_u32_t)(uint32_t a);
typedef void      (__cdecl *fn_void_t)(void);
typedef uint32_t *(__cdecl *fn_obj_lookup_t)(uint32_t *p);
typedef uint32_t  (__cdecl *fn_obj_type_t)(uint32_t *p);
typedef void     *(__cdecl *fn_ff_open_t)(const char *path, int32_t max_entries);
typedef int32_t   (__cdecl *fn_sfx_play_t)(int32_t id, int32_t prio, int32_t x, int32_t y, int32_t vol, int32_t group_id);
typedef int32_t   (__cdecl *fn_sfx_setvol_t)(int32_t handle, int32_t vol);
typedef BOOL      (WINAPI *fn_set_event_t)(HANDLE);

static fn_set_event_t get_shimmed_set_event(void) {
    static fn_set_event_t s_fn = NULL;
    if (!s_fn) s_fn = (fn_set_event_t)shim_resolve("KERNEL32.dll", "SetEvent", 0, NULL);
    return s_fn;
}

#define CALL_RNG            ((fn_rng_t)SH_FN(0x00429C10u))
#define CALL_VOICE_DRV_INIT ((fn_u32_r_u32_t)SH_FN(0x00407B30u))
#define CALL_VOICE_DRV_SHUT ((fn_void_t)SH_FN(0x00407B70u))
#define CALL_VOICE_DRV_STOP ((fn_void_t)SH_FN(0x00407FE0u))
#define CALL_OBJ_LOOKUP     ((fn_obj_lookup_t)SH_FN(0x004169F0u))
#define CALL_OBJ_TYPE       ((fn_obj_type_t)SH_FN(0x00416B70u))
#define CALL_FF_OPEN        ((fn_ff_open_t)SH_FN(0x00401FE0u))
#define CALL_SFX_PLAY       ((fn_sfx_play_t)SH_FN(0x0040AA50u))
#define CALL_SFX_SETVOL     ((fn_sfx_setvol_t)SH_FN(0x0040AE40u))

static void     __cdecl reimpl_Voice_Stop(void);
static void     __cdecl reimpl_Voice_CopyClipList(const uint32_t *src, char *dst_buf, uint32_t *dst_ptrs);
static void     __cdecl reimpl_Voice_Disable(void);
static uint8_t  __cdecl reimpl_Voice_QueueClips(const uint32_t *clips, int32_t prio, uint32_t vol, uint32_t bank_path, uint32_t a5, uint32_t a6, int32_t voice_idx);
static uint8_t  __cdecl reimpl_Voice_SpeakEventRandomVariant(uint8_t *ev, uint32_t spk, uint32_t a3, uint32_t a4, int32_t a5, uint32_t a6, uint32_t a7, uint32_t a8);
static uint8_t  __cdecl reimpl_Voice_BuildAndPlayPhrase(uint8_t *ev, int32_t var_idx, uint32_t a3, uint32_t a4, int32_t a5, uint32_t a6, uint32_t bank_path, uint32_t a8, uint32_t a9);
static uint32_t __cdecl reimpl_Voice_ResolveSpeakerBank(uint32_t spk);
static void     __cdecl reimpl_Voice_InitFastFiles(int32_t lang_idx);
static void     __cdecl reimpl_Voice_CheckStealerPressure(void);
static void     __cdecl reimpl_Voice_CheckMissionProgress(void);
static void     __cdecl reimpl_Voice_EvaluateThreatLevel(void);
static void     __cdecl reimpl_Voice_SubmitCandidate(int32_t id, int32_t prio, uint32_t a3, uint32_t spk, uint32_t a5);

/* @va 0x00415E90 @name Voice_PlayDebriefOutcome @status VERIFIED_AB */
static void __cdecl reimpl_Voice_PlayDebriefOutcome(int32_t code) {
    int32_t idx;
    uint32_t a3 = 0;

    if (code < 9) {
        if (code == 8)      idx = 4;
        else if (code == 1) idx = 1;
        else if (code == 2) idx = 6;
        else if (code == 4) { idx = 2; a3 = G_U32(0x00477EF0u); }
        else                idx = 0x0B;
    } else if (code < 0x41) {
        if (code == 0x40)      idx = 7;
        else if (code == 0x20) idx = 9;
        else                   idx = 0x0B;
    } else if (code < 0x101) {
        if (code == 0x100)     idx = 0x0C;
        else if (code == 0x80) idx = 0;
        else                   idx = 0x0B;
    } else if (code < 0x401) {
        if (code == 0x400)      idx = 3;
        else if (code == 0x200) idx = 8;
        else                    idx = 0x0B;
    } else if (code == 0x800) {
        idx = 0;
    } else if (code == 0x1000) {
        idx = 5;
    } else if (code == 0x2000) {
        idx = 10;
    } else {
        idx = 0x0B;
    }

    reimpl_Voice_SpeakEventRandomVariant(
        (uint8_t *)(uintptr_t)(0x0045D518u + (uint32_t)idx * 0x20u),
        6u, a3, 0, 0, 0, 0, 0);
}
AB_WRAP_V1(0x00415E90u, Voice_PlayDebriefOutcome, int32_t)

/* @va 0x00416AF0 @name Briefing_SpeakObjectiveLine @status VERIFIED_AB */
static uint8_t __cdecl reimpl_Briefing_SpeakObjectiveLine(uint32_t *obj) {
    if (obj == NULL) return 0;
    uint32_t prev_type = 0xFFFFFFFFu;
    uint32_t *parent = CALL_OBJ_LOOKUP(obj + 7);
    if (parent != NULL) {
        prev_type = CALL_OBJ_TYPE(parent);
    }
    uint32_t cur_type = CALL_OBJ_TYPE(obj);
    if (prev_type == cur_type) {
        cur_type |= 1u;
    }
    return reimpl_Voice_SpeakEventRandomVariant(
        (uint8_t *)(uintptr_t)(0x0045D910u + ((cur_type & 0xFFu) - 2u) * 0x20u),
        G_U32(0x004A2748u), G_U32(0x004A273Cu), 0,
        G_I32(0x004A2740u), G_U32(0x004A2744u), 0, 0);
}
AB_WRAP_R1(0x00416AF0u, Briefing_SpeakObjectiveLine, uint8_t, uint32_t *)

/* @va 0x0041AAA0 @name Voice_InitSystem @status VERIFIED_AB */
static uint8_t __cdecl reimpl_Voice_InitSystem(uint32_t a1, uint32_t a2, int32_t lang_idx, uint32_t a4) {
    (void)a1; (void)a2;
    reimpl_Voice_InitFastFiles(lang_idx);
    if ((G_U8(0x004A2849u) & 0x10u) != 0) {
        G_U8(0x0045FF00u) = 0;
    }
    CALL_VOICE_DRV_INIT(a4);
    G_U32(0x0049E508u) = 0;
    return 1;
}
AB_WRAP_R4(0x0041AAA0u, Voice_InitSystem, uint8_t, uint32_t, uint32_t, int32_t, uint32_t)

/* @va 0x0041AAE0 @name Voice_ShutdownSystem @status VERIFIED_AB */
static void __cdecl reimpl_Voice_ShutdownSystem(void) {
    reimpl_Voice_Disable();
    CALL_VOICE_DRV_SHUT();
}
AB_WRAP_V0(0x0041AAE0u, Voice_ShutdownSystem)

/* @va 0x0041AAF0 @name Voice_IsBusy @status VERIFIED_AB */
static uint8_t __cdecl reimpl_Voice_IsBusy(void) {
    if (G_U8(0x0045B184u) != 0) return 1;
    DWORD r = WaitForSingleObject((HANDLE)G_PTR(0x0045B174u), 0);
    return (uint8_t)(r == 0);
}
AB_WRAP_R0(0x0041AAF0u, Voice_IsBusy, uint8_t)

/* @va 0x0041AB20 @name Voice_Stop @status VERIFIED_AB */
static void __cdecl reimpl_Voice_Stop(void) {
    CALL_VOICE_DRV_STOP();
    G_U32(0x0049E508u) = 0;
}
AB_WRAP_V0(0x0041AB20u, Voice_Stop)

/* @va 0x0041AB30 @name Voice_QueueClips @status VERIFIED_AB */
static uint8_t __cdecl reimpl_Voice_QueueClips(
    const uint32_t *clips, int32_t prio, uint32_t vol, uint32_t bank_path,
    uint32_t a5, uint32_t a6, int32_t voice_idx)
{
    if (G_U8(0x0045FF00u) == 0) return 0;

    if (G_I32(0x0049E508u) != 0) {
        if (prio <= G_I32(0x0049E4B8u)) return 0;
        G_I32(0x0049E508u) = 0;
    }

    if (G_U8(0x0045B184u) != 0) {
        if (prio < G_I32(0x0049E4B8u)) return 0;
        reimpl_Voice_Stop();
    }

    G_I32(0x0049E4B8u) = prio;
    WaitForSingleObject((HANDLE)G_PTR(0x004A4278u), INFINITE);
    G_U32(0x0045FEDCu) = vol;
    G_U32(0x0045FED8u) = bank_path;
    G_U32(0x0045FEE0u) = a5;
    G_U32(0x0049E3BCu) = ((const uint32_t *)(uintptr_t)0x0045FEE8u)[voice_idx];
    G_U32(0x0049E6A0u) = a6;
    reimpl_Voice_CopyClipList(clips, (char *)(uintptr_t)0x0049E770u, (uint32_t *)(uintptr_t)0x0049E7C0u);
    ReleaseSemaphore((HANDLE)G_PTR(0x004A4278u), 1, NULL);
    G_U8(0x0045B184u) = 1;
    get_shimmed_set_event()((HANDLE)G_PTR(0x0045B174u));
    return 1;
}
AB_WRAP_R7(0x0041AB30u, Voice_QueueClips, uint8_t, const uint32_t *, int32_t, uint32_t, uint32_t, uint32_t, uint32_t, int32_t)

/* @va 0x0041AC10 @name Voice_CopyClipList @status VERIFIED_AB */
static void __cdecl reimpl_Voice_CopyClipList(const uint32_t *src, char *dst_buf, uint32_t *dst_ptrs) {
    int32_t count = 0;
    if (*src != 0) {
        uint32_t *out = dst_ptrs;
        do {
            if (count > 4) return;
            const char *s = (const char *)(uintptr_t)(*src++);
            strcpy(dst_buf, s);
            *out++ = (uint32_t)(uintptr_t)dst_buf;
            dst_buf += 0x0F;
            count++;
        } while (*src != 0);
    }
    for (int32_t i = count; i < 5; i++) {
        dst_ptrs[i] = 0;
    }
}
AB_WRAP_V3(0x0041AC10u, Voice_CopyClipList, const uint32_t *, char *, uint32_t *)

/* @va 0x0041AC90 @name Voice_Disable @status VERIFIED_AB */
static void __cdecl reimpl_Voice_Disable(void) {
    G_U8(0x0045FF00u) = 0;
}
AB_WRAP_V0(0x0041AC90u, Voice_Disable)

/* @va 0x0041ACA0 @name Voice_EnableAndPrimeCooldown @status VERIFIED_AB */
static void __cdecl reimpl_Voice_EnableAndPrimeCooldown(void) {
    G_U8(0x0045FF00u) = (uint8_t)((G_U8(0x004A2849u) & 0x10u) == 0);
    G_I32(0x0049E508u) = 0x14;
    G_I32(0x0049E4B8u) = 7;
}
AB_WRAP_V0(0x0041ACA0u, Voice_EnableAndPrimeCooldown)

/* @va 0x0041ACD0 @name Voice_TickCooldown @status VERIFIED_AB */
static void __cdecl reimpl_Voice_TickCooldown(void) {
    if (G_I32(0x0049E508u) != 0) {
        G_I32(0x0049E508u) = G_I32(0x0049E508u) - 1;
    }
}
AB_WRAP_V0(0x0041ACD0u, Voice_TickCooldown)

/* @va 0x0041ACE0 @name Voice_SpeakEventRandomVariant @status VERIFIED_AB */
static uint8_t __cdecl reimpl_Voice_SpeakEventRandomVariant(
    uint8_t *ev, uint32_t spk, uint32_t a3, uint32_t a4,
    int32_t a5, uint32_t a6, uint32_t a7, uint32_t a8)
{
    uint32_t bank_path = reimpl_Voice_ResolveSpeakerBank(spk);
    if (bank_path == 0) return 0;

    uint32_t *masks = (uint32_t *)(ev + 8);
    uint32_t avail_mask = masks[0];
    uint32_t skip = CALL_RNG() & 3u;
    uint32_t used = (~avail_mask) | *(uint32_t *)(ev + 0x14);
    if (used == 0xFFFFFFFFu) return 0;

    uint32_t bit = 1u;
    int32_t idx = 0;
    while ((used & bit) != 0) {
        bit <<= 1;
        idx++;
    }

    for (; skip != 0; skip--) {
        bit <<= 1;
        idx++;
        if (idx > 0x1F) { bit = 1u; idx = 0; }
        while ((used & bit) != 0) {
            bit <<= 1;
            idx++;
            if (idx > 0x1F) { bit = 1u; idx = 0; }
        }
    }

    uint8_t ok = reimpl_Voice_BuildAndPlayPhrase(ev, idx, a3, a4, a5, a6, bank_path, a7, a8);
    if (ok == 0) return 0;

    *(uint32_t *)(ev + 0x14) |= bit;
    if ((ev[7] & 1u) == 0) {
        for (int32_t k = 0; k < 3; k++) {
            uint32_t m = masks[k];
            uint32_t cur = *(uint32_t *)(ev + 0x14);
            if ((m & cur) == m) {
                *(uint32_t *)(ev + 0x14) = cur & ~m;
            }
        }
    }
    return 1;
}
AB_WRAP_R8(0x0041ACE0u, Voice_SpeakEventRandomVariant, uint8_t, uint8_t *, uint32_t, uint32_t, uint32_t, int32_t, uint32_t, uint32_t, uint32_t)

/* @va 0x0041ADE0 @name Voice_BuildAndPlayPhrase @status VERIFIED_AB */
static uint8_t __cdecl reimpl_Voice_BuildAndPlayPhrase(
    uint8_t *ev, int32_t var_idx, uint32_t a3, uint32_t a4,
    int32_t a5, uint32_t a6, uint32_t bank_path, uint32_t a8, uint32_t a9)
{
    if (G_U8(0x0045B184u) != 0) {
        if ((int32_t)ev[6] < G_I32(0x0049E4B8u)) return 0;
        if (G_I32(0x0049E4B8u) == (int32_t)ev[6]) {
            if ((ev[7] & 0x40u) == 0) return 0;
            G_I32(0x0049E508u) = 0;
        }
    }
    if ((int32_t)ev[6] == G_I32(0x0049E4B8u) && (ev[7] & 0x40u) != 0) {
        G_I32(0x0049E508u) = 0;
    }

    char *s_cnst = (char *)(uintptr_t)0x004600B0u;
    char *s_num  = (char *)(uintptr_t)0x004600C0u;
    char *s_name = (char *)(uintptr_t)0x004600D0u;
    char *s_jcts = (char *)(uintptr_t)0x004600E0u;
    char *s_spch = (char *)(uintptr_t)0x004600F0u;

    char vch = (char)G_U8(0x0049E764u);
    s_cnst[4] = vch;
    s_num[4]  = vch;
    s_name[4] = vch;
    s_jcts[4] = vch;
    s_spch[4] = vch;

    uint32_t clip_ptrs[5];
    char *clip_buf = (char *)sh_low_malloc(64);
    if (!clip_buf) return 0;
    uint8_t *term_iter = NULL;
    uint32_t term_mask = 0;
    int32_t nclips = 0;
    int done = 0;

    const uint8_t *pc = (const uint8_t *)(uintptr_t)0x0045FF58u +
                        (uint32_t)ev[G_U8(0x0049E7D4u) + 0x1Cu] * 8u;

    do {
        if (nclips > 4) break;
        const uint8_t *next_pc = pc;
        uint32_t name_ent = 0;
        int emit_name = 0;
        int emit_jcts = 0;
        int32_t jcts_off = 0;

        switch (*pc) {
        case 0:
            clip_ptrs[nclips] = 0;
            done = 1;
            break;

        case 1: {
            s_spch[0] = (char)ev[0];
            s_spch[1] = (char)ev[1];
            s_spch[2] = (char)ev[2];
            s_spch[3] = (char)ev[3];
            uint32_t v = ((const uint8_t *)(uintptr_t)(*(const uint32_t *)(ev + 0x18)))[var_idx];
            s_spch[5] = (char)('0' + (v / 100u));
            v %= 100u;
            s_spch[6] = (char)('0' + (v / 10u));
            s_spch[7] = (char)('0' + (v % 10u));
            char *dst = clip_buf + nclips * 9;
            strcpy(dst, s_spch);
            clip_ptrs[nclips++] = (uint32_t)(uintptr_t)dst;
            next_pc = pc + 1;
            break;
        }

        case 3:
            if ((CALL_RNG() & 0x80000u) != 0) { next_pc = pc + 1; break; }
            /* fallthrough */
        case 2:
            next_pc = pc + 1;
            if (a3 != 0) {
                s_name[3] = 'a';
                name_ent = a3;
                emit_name = 1;
            }
            break;

        case 5:
            if ((CALL_RNG() & 0x80000u) != 0) { next_pc = pc + 1; break; }
            /* fallthrough */
        case 4:
            next_pc = pc + 1;
            if (a3 != 0) {
                s_name[3] = 'b';
                name_ent = a3;
                emit_name = 1;
            }
            break;

        case 7:
            if ((CALL_RNG() & 0x80000u) != 0) { next_pc = pc + 1; break; }
            /* fallthrough */
        case 6:
            next_pc = pc + 1;
            if (a4 != 0) {
                s_name[3] = 'a';
                name_ent = a4;
                emit_name = 1;
            }
            break;

        case 9:
            if ((CALL_RNG() & 0x80000u) != 0) { next_pc = pc + 1; break; }
            /* fallthrough */
        case 8:
            next_pc = pc + 1;
            if (a4 != 0) {
                s_name[3] = 'b';
                name_ent = a4;
                emit_name = 1;
            }
            break;

        case 10:
            jcts_off = 0; emit_jcts = 1; break;
        case 0x0E:
            jcts_off = 3; emit_jcts = 1; break;
        case 0x0F:
            jcts_off = 1; emit_jcts = 1; break;
        case 0x10:
            jcts_off = 2; emit_jcts = 1; break;

        case 0x0B:
        case 0x12: {
            int first = (term_iter == NULL);
            if (first) {
                term_iter = (uint8_t *)(uintptr_t)0x00472008u;
                term_mask = a3;
            }
            uint8_t *cur = term_iter;
            if (term_mask != 0) {
                while ((term_mask & 1u) == 0) {
                    term_mask >>= 1;
                    cur += 0xB8;
                }
                if (!first && term_mask == 1u && *pc != 0x12u) {
                    s_cnst[5] = '0';
                    s_cnst[6] = '0';
                    s_cnst[7] = '8';
                    char *dst = clip_buf + nclips * 9;
                    strcpy(dst, s_cnst);
                    clip_ptrs[nclips++] = (uint32_t)(uintptr_t)dst;
                }
                term_mask >>= 1;
                term_iter = cur + 0xB8;
                s_name[3] = 'a';
                name_ent = (uint32_t)(uintptr_t)cur;
                emit_name = 1;
                next_pc = pc; /* stay on opcode until term_mask == 0 */
            } else {
                next_pc = pc + 1;
            }
            break;
        }

        case 0x0C: {
            uint32_t v = a6;
            s_num[5] = '0';
            s_num[6] = '0';
            if ((int32_t)v > 99) {
                s_num[5] = (char)('0' + (v / 100u));
                v %= 100u;
            }
            if ((int32_t)v > 9) {
                s_num[6] = (char)('0' + (v / 10u));
                v %= 10u;
            }
            s_num[7] = (char)('0' + v);
            char *dst = clip_buf + nclips * 9;
            strcpy(dst, s_num);
            clip_ptrs[nclips++] = (uint32_t)(uintptr_t)dst;
            next_pc = pc + 1;
            break;
        }

        case 0x0D: {
            uint32_t v = pc[1];
            s_cnst[6] = (char)('0' + (v / 10u));
            s_cnst[7] = (char)('0' + (v % 10u));
            char *dst = clip_buf + nclips * 9;
            strcpy(dst, s_cnst);
            clip_ptrs[nclips++] = (uint32_t)(uintptr_t)dst;
            next_pc = pc + 2;
            break;
        }

        case 0x11:
            next_pc = pc + 1;
            if (a3 != 0) {
                s_name[3] = 'c';
                name_ent = a3;
                emit_name = 1;
            }
            break;
        }

        if (emit_name) {
            uint32_t id = (uint32_t)(*(const uint8_t *)(uintptr_t)(name_ent + 0x32u)) + 1u;
            s_name[6] = (char)('0' + (id / 10u));
            s_name[7] = (char)('0' + (id % 10u));
            char *dst = clip_buf + nclips * 9;
            strcpy(dst, s_name);
            clip_ptrs[nclips++] = (uint32_t)(uintptr_t)dst;
        } else if (emit_jcts) {
            next_pc = pc + 1;
            if (a5 != 0) {
                uint32_t v = (uint32_t)jcts_off + (uint32_t)((const uint8_t *)(uintptr_t)0x004600A0u)[a5];
                s_jcts[6] = (char)('0' + (v / 10u));
                s_jcts[7] = (char)('0' + (v % 10u));
                char *dst = clip_buf + nclips * 9;
                strcpy(dst, s_jcts);
                clip_ptrs[nclips++] = (uint32_t)(uintptr_t)dst;
            }
        }

        pc = next_pc;
    } while (!done);

    uint32_t shift = (10u - G_U32(0x0049E420u)) & 0x1Fu;
    uint8_t ok = reimpl_Voice_QueueClips(
        clip_ptrs, (int32_t)ev[6], (uint32_t)ev[4] << shift,
        bank_path, a8, a9, G_I32(0x0049E448u));
    sh_low_free(clip_buf);

    if (ok != 0) {
        G_I32(0x0049E508u) = ((ev[7] & 0x20u) != 0) ? 100 : 0x32;
    }
    return ok;
}
AB_WRAP_R9(0x0041ADE0u, Voice_BuildAndPlayPhrase, uint8_t, uint8_t *, int32_t, uint32_t, uint32_t, int32_t, uint32_t, uint32_t, uint32_t, uint32_t)

/* @va 0x0041B3F0 @name Voice_ResolveSpeakerBank @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Voice_ResolveSpeakerBank(uint32_t spk) {
    G_U32(0x0049E420u) = 0;
    G_U32(0x0049E448u) = 0;
    G_U8(0x0049E764u) = 0x41u;

    uint8_t *ent = (uint8_t *)(uintptr_t)spk;
    switch (spk) {
    case 0:
        return 0;
    case 1: {
        int32_t tries = 10;
        uint8_t *cur = (uint8_t *)G_PTR(0x004600FCu);
        do {
            cur += 0xB8;
            if ((uintptr_t)cur > 0x00472680u) cur = (uint8_t *)(uintptr_t)0x00472008u;
            tries--;
        } while (tries != 0 && ((*(const uint32_t *)cur & 0x80800000u) != 0x80000000u));
        G_SET_PTR(0x004600FCu, cur);
        if (tries == 0) return 0;
        ent = cur;
        break;
    }
    case 2:
        ent = (uint8_t *)G_PTR(0x0047A9A8u);
        if (ent == NULL) return 0;
        break;
    case 3: {
        if (G_I32(0x00472D44u) < 2) return 0;
        int32_t tries = 10;
        uint8_t *cur = (uint8_t *)G_PTR(0x004600FCu);
        uint8_t *active = (uint8_t *)G_PTR(0x0047A9A4u);
        do {
            cur += 0xB8;
            if ((uintptr_t)cur > 0x00472680u) cur = (uint8_t *)(uintptr_t)0x00472008u;
            tries--;
        } while (tries != 0 && ((*(const uint32_t *)cur & 0x80800000u) != 0x80000000u) && (cur == active));
        G_SET_PTR(0x004600FCu, cur);
        if (tries == 0) return 0;
        ent = cur;
        break;
    }
    case 4:
        G_U8(0x0049E7D4u) = G_U8(0x0049E444u);
        return 0x0049E710u;
    case 5:
        G_U8(0x0049E7D4u) = G_U8(0x0049E765u);
        return 0x0049E3D0u;
    case 6:
        G_U8(0x0049E7D4u) = G_U8(0x0049E3C0u);
        return 0x0049E6B0u;
    case 7:
        ent = (uint8_t *)G_PTR(0x0047A9A8u);
        if (ent == NULL) return 0;
        if (ent == (uint8_t *)G_PTR(0x0047A9A4u)) {
            G_U32(0x0049E420u) = 0;
            G_U32(0x0049E448u) = 0;
            G_U8(0x0049E764u) = 0x41u;
            return 0;
        }
        break;
    }

    uint8_t vidx = ent[0xB5];
    G_U32(0x0049E448u) = (uint32_t)vidx;
    G_U8(0x0049E764u) = ((const uint8_t *)(uintptr_t)0x0049E428u)[vidx];
    G_U8(0x0049E7D4u) = ((const uint8_t *)(uintptr_t)0x0049E700u)[vidx];

    uint8_t *active = (uint8_t *)G_PTR(0x0047A9A4u);
    if (active != NULL &&
        (((*(const uint32_t *)(ent + 0x28) ^ *(const uint32_t *)(active + 0x28)) & 0x80000u) != 0)) {
        G_U32(0x0049E420u) = 1;
    }
    return 0x0049E510u + (uint32_t)vidx * 0x50u;
}
AB_WRAP_R1(0x0041B3F0u, Voice_ResolveSpeakerBank, uint32_t, uint32_t)

/* @va 0x0041B5E0 @name Voice_InitFastFiles @status VERIFIED_AB */
static void __cdecl reimpl_Voice_InitFastFiles(int32_t lang_idx) {
    char base_dir[24];
    char lang_tbl[32];
    char ext_buf[8];
    char path_buf[80];

    memcpy(base_dir, (const void *)(uintptr_t)0x0045FE88u, 24);
    memset(lang_tbl, 0, sizeof(lang_tbl));
    lang_tbl[0]  = (char)G_U8(0x00460154u);
    lang_tbl[16] = (char)G_U8(0x00460154u);
    memcpy(ext_buf, (const void *)(uintptr_t)0x0046014Cu, 5);
    ext_buf[5] = '\0';

    static const uint32_t k_banks[8] = {
        0x0049E710u, 0x0049E3D0u, 0x0049E6B0u,
        0x0049E510u, 0x0049E560u, 0x0049E5B0u, 0x0049E600u, 0x0049E650u
    };
    const char *lang_sub = lang_tbl + lang_idx * 16;
    for (int i = 0; i < 8; i++) {
        char *dst = (char *)(uintptr_t)k_banks[i];
        strcpy(dst, base_dir);
        strcat(dst, lang_sub);
    }

    const char *s_va = (const char *)(uintptr_t)0x00460144u;
    strcat((char *)(uintptr_t)0x0049E710u, s_va);
    strcat((char *)(uintptr_t)0x0049E3D0u, s_va);
    strcat((char *)(uintptr_t)0x0049E6B0u, s_va);

    if (lang_idx == 0) {
        strcat((char *)(uintptr_t)0x0049E510u, (const char *)(uintptr_t)0x00460144u);
        strcat((char *)(uintptr_t)0x0049E560u, (const char *)(uintptr_t)0x0046013Cu);
        strcat((char *)(uintptr_t)0x0049E5B0u, (const char *)(uintptr_t)0x00460134u);
        strcat((char *)(uintptr_t)0x0049E600u, (const char *)(uintptr_t)0x0046012Cu);
        strcat((char *)(uintptr_t)0x0049E650u, (const char *)(uintptr_t)0x00460124u);
        G_U8(0x0049E429u) = 0x42u;
        G_U8(0x0049E42Au) = 0x43u;
        G_U8(0x0049E42Bu) = 0x44u;
        G_U8(0x0049E42Cu) = 0x45u;
    } else {
        const char *s_alt = (const char *)(uintptr_t)0x00460120u;
        strcat((char *)(uintptr_t)0x0049E510u, s_alt);
        strcat((char *)(uintptr_t)0x0049E560u, s_alt);
        strcat((char *)(uintptr_t)0x0049E5B0u, s_alt);
        strcat((char *)(uintptr_t)0x0049E600u, s_alt);
        strcat((char *)(uintptr_t)0x0049E650u, s_alt);
        G_U8(0x0049E429u) = 0x41u;
        G_U8(0x0049E42Au) = 0x41u;
        G_U8(0x0049E42Bu) = 0x41u;
        G_U8(0x0049E42Cu) = 0x41u;
    }

    G_U8(0x0049E428u) = 0x41u;
    uint8_t lb = (uint8_t)lang_idx;
    G_U8(0x0049E3C0u) = lb;
    G_U8(0x0049E444u) = lb;
    G_U8(0x0049E700u) = lb;
    G_U8(0x0049E701u) = lb;
    G_U8(0x0049E702u) = lb;
    G_U8(0x0049E703u) = lb;
    G_U8(0x0049E704u) = lb;
    G_U8(0x0049E765u) = lb;

    uint32_t *ff_handles = (uint32_t *)(uintptr_t)0x0045FEE8u;
    const uint8_t *letters = (const uint8_t *)(uintptr_t)0x0049E428u;
    const char *s_voice = (const char *)(uintptr_t)0x00460118u;

    for (int i = 0; i < 5; i++) {
        strcpy(path_buf, (const char *)(uintptr_t)(0x0049E510u + (uint32_t)i * 0x50u));
        strcat(path_buf, s_voice);
        ext_buf[0] = (char)letters[i];
        strcat(path_buf, ext_buf);
        ff_handles[i] = (uint32_t)(uintptr_t)CALL_FF_OPEN(path_buf, 10);
    }

    memcpy(path_buf, (const void *)(uintptr_t)0x0045FE88u, 24);
    strcat(path_buf, (const char *)(uintptr_t)0x00460100u);
    G_SET_PTR(0x0045FEFCu, CALL_FF_OPEN(path_buf, 2));
}
AB_WRAP_V1(0x0041B5E0u, Voice_InitFastFiles, int32_t)

/* @va 0x0042AAD0 @name Audio_UpdateAmbientAndVoiceMonitor @status VERIFIED_AB */
static void __cdecl reimpl_Audio_UpdateAmbientAndVoiceMonitor(void) {
    if ((G_U8(0x0047A994u) & 0x0Fu) == 0) {
        uint32_t r = CALL_RNG();
        if (G_I32(0x00483C8Cu) == 0) {
            int32_t v = G_I32(0x00483C94u) + (int32_t)(r & 0x1FFu) + 500;
            G_I32(0x00483C94u) = v;
            if (v > 0x5900) G_I32(0x00483C8Cu) = 1;
        } else {
            int32_t v = G_I32(0x00483C94u) - ((int32_t)(r & 0xFFu) + 200);
            G_I32(0x00483C94u) = v;
            if (v < 0x4A00) G_I32(0x00483C8Cu) = 0;
        }

        if (CALL_SFX_SETVOL(G_I32(0x00478F88u), G_I32(0x00483C94u)) == 0) {
            G_I32(0x00483C94u) = 0x4A00;
            G_I32(0x00483C8Cu) = 0;
            uint8_t sfx = ((const uint8_t *)(uintptr_t)0x00478F98u)[(r & 0x7000u) >> 12];
            G_I32(0x00478F88u) = CALL_SFX_PLAY((int32_t)sfx, 8, 0, 0, 0x4A00, 0);
        }

        if ((r & 0xA00u) == 0) {
            uint32_t idx = (r & 0x7000u) >> 12;
            uint8_t sfx = ((const uint8_t *)(uintptr_t)0x00478F90u)[idx];
            if (idx > 3u || G_I32(0x0045D18Cu) != 0) {
                int32_t vol;
                if ((G_U8(0x0047A994u) & 0x47u) == 0 &&
                    reimpl_Voice_SpeakEventRandomVariant((uint8_t *)(uintptr_t)0x00478B48u, 1u, 0, 0, 0, 0, 0, 0) != 0) {
                    vol = 0x7200;
                } else {
                    uint32_t r2 = CALL_RNG();
                    vol = 0x6600 - (int32_t)(r2 & 0xFFFu);
                }
                CALL_SFX_PLAY((int32_t)sfx, 8, 0, 0, vol, 0);
            }
        }
    }

    if (G_U8(0x0045FF00u) != 0 && (G_U32(0x0049E4E0u) & 7u) == 0) {
        G_I32(0x00477EE0u) = 0;
        G_I32(0x00477EE4u) = 0;
        G_I32(0x00477EECu) = 0;
        reimpl_Voice_EvaluateThreatLevel();
        reimpl_Voice_CheckStealerPressure();
        reimpl_Voice_CheckMissionProgress();

        if (G_I32(0x00477EECu) < 2) {
            uint32_t ef8 = G_U32(0x00477EF8u);
            if (ef8 == 0) {
                uint32_t ef0 = G_U32(0x00477EF0u);
                if (ef0 == 0) {
                    if ((G_U8(0x0047A994u) & 0xFCu) != 0) return;
                } else {
                    int32_t id = (*(const int32_t *)(uintptr_t)(ef0 + 0x50u) < 0x0B) ? 0x17 : 0x16;
                    reimpl_Voice_SubmitCandidate(id, 2, ef0, 2u, 0);
                    G_U32(0x00477EF4u) = ef0;
                    G_U32(0x00477EF0u) = 0;
                }
            } else {
                reimpl_Voice_SubmitCandidate(0x22, 2, ef8, ef8, 0);
                G_U32(0x00477EF8u) = 0;
            }
        }

        int32_t cand = G_I32(0x00477EE0u);
        if (cand != 0 &&
            reimpl_Voice_SpeakEventRandomVariant(
                (uint8_t *)(uintptr_t)(0x00478128u + (uint32_t)cand * 0x20u),
                G_U32(0x0049BA54u), G_U32(0x0049BA5Cu), 0, 0,
                G_U32(0x0049BA48u), 0, 0) != 0) {
            G_I32(0x00477EE8u) = cand;
        }
    }
}
AB_WRAP_V0(0x0042AAD0u, Audio_UpdateAmbientAndVoiceMonitor)

/* @va 0x0042AD20 @name Voice_CheckStealerPressure @status VERIFIED_AB */
static void __cdecl reimpl_Voice_CheckStealerPressure(void) {
    if (G_I32(0x00472D44u) > 1) {
        uint32_t r = CALL_RNG();
        if ((r & 0x101000u) == 0) {
            int32_t dead = G_I32(0x00472D48u);
            if (dead == 0) dead = 1;
            int32_t kills = G_I32(0x00472D4Cu);
            if (dead * 0x0C < kills) {
                if (kills < dead * 0x14) {
                    reimpl_Voice_SubmitCandidate(0x1A, 1, 0, 2u, 0);
                }
            } else if (dead * 4 < kills) {
                reimpl_Voice_SubmitCandidate(0x1B, 1, 0, 2u, 0);
            }
        }
    }
}
AB_WRAP_V0(0x0042AD20u, Voice_CheckStealerPressure)

/* @va 0x0042AD90 @name Voice_CheckMissionProgress @status VERIFIED_AB */
static void __cdecl reimpl_Voice_CheckMissionProgress(void) {
    if (G_I32(0x0045D6C4u) > 29999 &&
        G_I32(0x00472D44u) + G_I32(0x00472D48u) > 2) {
        uint32_t r = CALL_RNG();
        if ((r & 0x101000u) == 0) {
            uint32_t idx;
            int32_t val;
            if ((r & 0x40u) == 0) {
                if (G_I32(0x00472D48u) == 0) return;
                idx = r & 4u;
                if (idx == 0) return;
                val = G_I32(0x00472D44u);
                if (val < 2) return;
            } else {
                idx = r & 3u;
                int32_t dead = G_I32(0x00472D48u);
                if (dead < 2) idx = 0;
                val = dead;
                if (dead > 2 && idx == 0) idx = 1;
            }
            uint8_t ev = ((const uint8_t *)(uintptr_t)0x00478FA0u)[idx];
            reimpl_Voice_SubmitCandidate((int32_t)ev, 1, 0, 2u, (uint32_t)val);
        }
    }
}
AB_WRAP_V0(0x0042AD90u, Voice_CheckMissionProgress)

/* @va 0x0042AE10 @name Voice_EvaluateThreatLevel @status VERIFIED_AB */
static void __cdecl reimpl_Voice_EvaluateThreatLevel(void) {
    if (G_I32(0x0045D18Cu) == 0) {
        G_I32(0x0049BA40u) = 0;
        reimpl_Voice_SubmitCandidate(2, 1, 0, 1u, 0);
        return;
    }

    if (G_U8(0x0046016Cu) != 0) {
        if (reimpl_Voice_SpeakEventRandomVariant((uint8_t *)(uintptr_t)0x00478F28u, 2u, 0, 0, 0, 0, 0, 0) != 0) {
            G_U8(0x0046016Cu) = 0;
            return;
        }
    }

    int32_t sum_threat = 0;
    int32_t in_combat = 0;
    const uint32_t *t = (const uint32_t *)(uintptr_t)0x00472008u;
    const uint32_t *t_end = (const uint32_t *)(uintptr_t)0x00472738u;
    do {
        if ((t[0] & 0x80000000u) != 0) {
            if ((t[0] & 0x200000u) != 0) in_combat++;
            sum_threat += (int32_t)(uint8_t)t[0x2D];
        }
        t += 0x2E;
    } while (t < t_end);

    uint32_t level = 0;
    if (in_combat < 2) {
        if (sum_threat < 0x10) {
            if (G_I32(0x004A2D50u) == 0) {
                if (G_I32(0x004A2D4Cu) == 0) {
                    if (G_I32(0x004A2DD8u) != 0) level = 1;
                } else {
                    level = 2;
                }
            } else {
                level = 3;
            }
        } else {
            level = 4;
        }
    } else {
        level = 5;
    }

    if (G_I32(0x004A2848u) != 0 && level == 1 && G_PTR(0x0047A9A4u) != NULL) {
        if ((CALL_RNG() & 0x70u) == 0) {
            reimpl_Voice_SubmitCandidate(0x68, 1, (uint32_t)(uintptr_t)G_PTR(0x0047A9A4u), 3u, 0);
            return;
        }
    }

    int32_t tbl_idx = (int32_t)(level * 3u);
    uint32_t prio = level;
    int32_t prev = G_I32(0x00477ED8u);
    if ((int32_t)level != prev) {
        if (prev < (int32_t)level) tbl_idx++;
        if (G_I32(0x00477EDCu) < (int32_t)level) {
            tbl_idx++;
            G_I32(0x00477EDCu) = (int32_t)level;
        }
        if ((int32_t)level < prev && G_U32(0x00477EF0u) == 0) {
            tbl_idx = (level > 1u) ? 0x0C : 0x0E;
        }
        prio = level + 1u;
        G_I32(0x00477ED8u) = (int32_t)level;
    }

    if (prio > 2u || G_I32(0x00472D44u) > 1) {
        uint8_t ev = ((const uint8_t *)(uintptr_t)0x00478FA8u)[tbl_idx];
        reimpl_Voice_SubmitCandidate((int32_t)ev, (int32_t)prio, 0, 1u, 0);
    }
}
AB_WRAP_V0(0x0042AE10u, Voice_EvaluateThreatLevel)

/* @va 0x0042AF90 @name Voice_SubmitCandidate @status VERIFIED_AB */
static void __cdecl reimpl_Voice_SubmitCandidate(
    int32_t id, int32_t prio, uint32_t a3, uint32_t spk, uint32_t a5)
{
    if ((id != G_I32(0x00477EE8u) || id == 7) && G_I32(0x00477EE4u) <= prio) {
        if (G_I32(0x00477EECu) < prio) {
            G_I32(0x00477EECu) = prio;
        }
        if (prio == G_I32(0x00477EE4u) && (CALL_RNG() & 0x20000u) != 0) {
            return;
        }
        G_I32(0x00477EE4u) = prio;
        G_I32(0x00477EE0u) = id;
        G_U32(0x0049BA5Cu) = a3;
        G_U32(0x0049BA54u) = spk;
        G_U32(0x0049BA48u) = a5;
    }
}
AB_WRAP_V5(0x0042AF90u, Voice_SubmitCandidate, int32_t, int32_t, uint32_t, uint32_t, uint32_t)

/* @va 0x0042B000 @name Voice_OnKillEvent @status VERIFIED_AB */
static void __cdecl reimpl_Voice_OnKillEvent(uint32_t spk, int32_t enemy_type) {
    uint32_t ef4 = G_U32(0x00477EF4u);
    if (ef4 == 0) {
        if (enemy_type == 8) {
            reimpl_Voice_SpeakEventRandomVariant((uint8_t *)(uintptr_t)0x004784C8u, spk, 0, 0, 0, 0, 0, 0);
            return;
        }
        if (G_I32(0x00477EE4u) < 3 && (CALL_RNG() & 0x880u) == 0) {
            reimpl_Voice_SpeakEventRandomVariant((uint8_t *)(uintptr_t)0x004784A8u, spk, 0, 0, 0, 0, 0, 0);
        }
    } else {
        if (reimpl_Voice_SpeakEventRandomVariant((uint8_t *)(uintptr_t)0x00478E48u, spk, ef4, 0, 0, 0, 0, 0) != 0) {
            G_U32(0x00477EF4u) = 0;
        }
    }
}
AB_WRAP_V2(0x0042B000u, Voice_OnKillEvent, uint32_t, int32_t)

/* @va 0x0042B090 @name Voice_OnMarineDown @status VERIFIED_AB */
static void __cdecl reimpl_Voice_OnMarineDown(uint32_t ent) {
    if (G_U32(0x0047A9A4u) == ent) {
        reimpl_Voice_SpeakEventRandomVariant((uint8_t *)(uintptr_t)0x004782E8u, ent, 0, 0, 0, 0, 0, 0);
        return;
    }
    reimpl_Voice_SpeakEventRandomVariant((uint8_t *)(uintptr_t)0x00478128u, ent, ent, 0, 0, 0, 0, 0);
}
AB_WRAP_V1(0x0042B090u, Voice_OnMarineDown, uint32_t)

void reimpl_register_voice_speech(void) {
    AB_REG(0x00415E90u, Voice_PlayDebriefOutcome, 2);
    AB_REG(0x00416AF0u, Briefing_SpeakObjectiveLine, 2);
    AB_REG(0x0041AAA0u, Voice_InitSystem, 2);
    AB_REG(0x0041AAE0u, Voice_ShutdownSystem, 2);
    AB_REG(0x0041AAF0u, Voice_IsBusy, 2);
    AB_REG(0x0041AB20u, Voice_Stop, 2);
    AB_REG(0x0041AB30u, Voice_QueueClips, 2);
    AB_REG(0x0041AC10u, Voice_CopyClipList, 2);
    AB_REG(0x0041AC90u, Voice_Disable, 0);
    AB_REG(0x0041ACA0u, Voice_EnableAndPrimeCooldown, 0);
    AB_REG(0x0041ACD0u, Voice_TickCooldown, 0);
    AB_REG(0x0041ACE0u, Voice_SpeakEventRandomVariant, 2);
    AB_REG(0x0041ADE0u, Voice_BuildAndPlayPhrase, 2);
    AB_REG(0x0041B3F0u, Voice_ResolveSpeakerBank, 0);
    AB_REG(0x0041B5E0u, Voice_InitFastFiles, 2);
    AB_REG(0x0042AAD0u, Audio_UpdateAmbientAndVoiceMonitor, 2);
    AB_REG(0x0042AD20u, Voice_CheckStealerPressure, 2);
    AB_REG(0x0042AD90u, Voice_CheckMissionProgress, 2);
    AB_REG(0x0042AE10u, Voice_EvaluateThreatLevel, 2);
    AB_REG(0x0042AF90u, Voice_SubmitCandidate, 2);
    AB_REG(0x0042B000u, Voice_OnKillEvent, 2);
    AB_REG(0x0042B090u, Voice_OnMarineDown, 2);
}
