/*
 * ab_verify.c - see ab_verify.h.
 */
#include "host/ab_verify.h"
#include "host/hostlog.h"
#include "host/oracle.h"
#include "host/shims.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_AB_SLOTS 1024
#define FN_HT_SIZE   4096u
#define FN_HT_MASK   (FN_HT_SIZE - 1u)
#define AB_MAX_TRACK 4
#define AB_MAX_TRACK_SIZE 0x8000u

typedef struct FnHtEntry {
    uint32_t va;
    void    *fn;
} FnHtEntry;

static FnHtEntry s_fn_ht[FN_HT_SIZE];
static AbSlot   s_slots[MAX_AB_SLOTS];
static int      s_slot_count;
static int      s_in_ab;
static uint8_t *s_snap_pre;
static uint8_t *s_snap_orig;
static uint32_t s_holdrand_pre;
static uint32_t s_holdrand_orig;
static uint32_t s_reimpl_holdrand_pre;
static uint32_t s_reimpl_holdrand_orig;
static OracleVoiceSnap s_voice_pre;
extern uint32_t g_reimpl_crt_holdrand;
static int      s_mut_count;
static void    *s_mut_ptr[AB_MAX_TRACK];
static size_t   s_mut_size[AB_MAX_TRACK];
static uint8_t *s_mut_pre[AB_MAX_TRACK];
static uint8_t *s_mut_orig[AB_MAX_TRACK];

#ifdef SH_STANDALONE
static uint32_t *guest_holdrand_ptr(void) {
    return &g_reimpl_crt_holdrand;
}
#else
/* Guest MSVC 4.x CRT _getptd() at 0x0044D2B0; holdrand is at ptd + 0x14. */
static uint32_t *guest_holdrand_ptr(void) {
    uint8_t *ptd = ((uint8_t *(__cdecl *)(void))0x0044D2B0u)();
    return (uint32_t *)(ptd + 0x14);
}
#endif

void *sh_fn_from_va(uint32_t va) {
    uint32_t idx = (va * 2654435761u) >> 20;
    for (uint32_t probe = 0; probe < FN_HT_SIZE; ++probe) {
        FnHtEntry *e = &s_fn_ht[(idx + probe) & FN_HT_MASK];
        if (e->va == va) return e->fn;
        if (e->va == 0) break;
    }
    hl_fatal("sh_fn_from_va: unregistered guest code VA 0x%08X", va);
    return NULL;
}

AbSlot *ab_register(uint32_t va, const char *name, void *reimpl_fn, void *ab_wrapper_fn, int pure_fn) {
    if (s_slot_count >= MAX_AB_SLOTS) hl_fatal("ab_verify: too many slots");
    AbSlot *s = &s_slots[s_slot_count++];
    memset(s, 0, sizeof(*s));
    s->va = va;
    s->name = name;
    s->reimpl_fn = reimpl_fn;
    s->ab_wrapper_fn = ab_wrapper_fn;
    s->pure_fn = pure_fn;

    uint32_t idx = (va * 2654435761u) >> 20;
    for (uint32_t probe = 0; probe < FN_HT_SIZE; ++probe) {
        FnHtEntry *e = &s_fn_ht[(idx + probe) & FN_HT_MASK];
        if (e->va == va) {
            hl_fatal("ab_verify: duplicate registration for VA 0x%08X (%s)", va, name);
        }
        if (e->va == 0) {
            e->va = va;
            e->fn = reimpl_fn;
            break;
        }
    }
    return s;
}

static void write_patch5(uint32_t va, const uint8_t bytes[5]) {
    uint8_t *p = (uint8_t *)(uintptr_t)va;
    memcpy(p, bytes, 5);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
}

/* Pure single-threaded simulation state regions (excludes async voice/music stream
 * thread structs at 0x0045B168 / 0x0049BA80..0x0049BC7F and OS/COM handles). */
typedef struct AbRegion {
    uint32_t base;
    uint32_t size;
} AbRegion;

static const AbRegion k_regions[] = {
    { 0x0045B184u, 1u                        }, /* VoiceSpeech active flag (deterministic in --deterministic mode) */
    { 0x0045B700u, 0x004600A0u - 0x0045B700u }, /* mission/sim .data before voice phrase scratch */
    { 0x004600FCu, 4u                        }, /* Voice_ResolveSpeakerBank round-robin cursor */
    { 0x00460160u, 0x004784E0u - 0x00460160u }, /* grid, entities, doors, objectives, terminators, objects */
    { 0x00479000u, 0x0049BA80u - 0x00479000u }, /* post-voice-events .data + .bss (up to async voice stream) */
    { 0x0049BC80u, 0x0049E3F0u - 0x0049BC80u }, /* trig tables, RNG counter, Close Assault, term inputs, nav/LOS */
    { 0x0049E4B8u, 4u                        }, /* Voice_BuildAndPlayPhrase current priority (main thread) */
    { 0x0049E508u, 4u                        }, /* Voice_TickCooldown timer (main thread) */
    { 0x004A2D4Cu, 0x004A2DDCu - 0x004A2D4Cu }, /* Stealer AI target priorities & scratch */
};
#define NUM_REGIONS (sizeof(k_regions) / sizeof(k_regions[0]))

#ifndef SH_STANDALONE
static size_t regions_total_size(void) {
    size_t s = 0;
    for (size_t i = 0; i < NUM_REGIONS; ++i) s += k_regions[i].size;
    return s;
}
#endif

static void regions_save(uint8_t *dst) {
    size_t off = 0;
    for (size_t i = 0; i < NUM_REGIONS; ++i) {
        memcpy(dst + off, (const void *)(uintptr_t)k_regions[i].base, k_regions[i].size);
        off += k_regions[i].size;
    }
}

static void regions_restore(const uint8_t *src) {
    size_t off = 0;
    for (size_t i = 0; i < NUM_REGIONS; ++i) {
        memcpy((void *)(uintptr_t)k_regions[i].base, src + off, k_regions[i].size);
        off += k_regions[i].size;
    }
}

void ab_install_all(void) {
#ifdef SH_STANDALONE
    hl_log("ab_verify: standalone dispatch table ready (%d functions, zero guest .text)", s_slot_count);
    return;
#else
    if (s_slot_count == 0) return;
    if (g_host.ab_verify) {
        size_t sz = regions_total_size();
        s_snap_pre = (uint8_t *)malloc(sz);
        s_snap_orig = (uint8_t *)malloc(sz);
        if (!s_snap_pre || !s_snap_orig) hl_fatal("ab_verify: out of memory");
        for (int t = 0; t < AB_MAX_TRACK; ++t) {
            s_mut_pre[t] = (uint8_t *)malloc(AB_MAX_TRACK_SIZE);
            s_mut_orig[t] = (uint8_t *)malloc(AB_MAX_TRACK_SIZE);
            if (!s_mut_pre[t] || !s_mut_orig[t]) hl_fatal("ab_verify: out of memory (track)");
        }
    }
    int ab_limit = s_slot_count;
    char lim_env[32];
    if (GetEnvironmentVariableA("HULKHOST_AB_LIMIT", lim_env, sizeof(lim_env)) > 0) {
        ab_limit = atoi(lim_env);
    }
    for (int i = 0; i < s_slot_count; ++i) {
        AbSlot *s = &s_slots[i];
        void *target = (g_host.ab_verify && i < ab_limit) ? s->ab_wrapper_fn : s->reimpl_fn;
        memcpy(s->orig5, (const void *)(uintptr_t)s->va, 5);
        int32_t rel = (int32_t)((uintptr_t)target - (uintptr_t)(s->va + 5u));
        s->jmp5[0] = 0xE9;
        memcpy(s->jmp5 + 1, &rel, 4);
        write_patch5(s->va, s->jmp5);
    }
    hl_log("ab_verify: installed %d replacement detours (mode=%s)", s_slot_count,
           g_host.ab_verify ? "A/B-VERIFY" : "REPLACE-ONLY");
#endif
}

int ab_enter(AbSlot *slot, int *out_full_mem) {
#ifdef SH_STANDALONE
    (void)slot; (void)out_full_mem;
    return 0;
#else
    if (!g_host.ab_verify || s_in_ab || GetCurrentThreadId() != g_host.guest_tid) {
        return 0; /* run replacement directly */
    }
    if (slot->pure_fn == 2) {
        slot->calls++;
        return 0; /* allocator / non-idempotent init: run replacement directly, verified by replay */
    }
    s_in_ab = 1;
    s_mut_count = 0;
    slot->calls++;
    int full = (!slot->pure_fn) || (slot->full_mem_checks < 64);
    if (full) slot->full_mem_checks++;
    *out_full_mem = full;
    return 1;
#endif
}

void ab_track_ptr(void *ptr, size_t size) {
    if (!ptr || size == 0 || size > AB_MAX_TRACK_SIZE || s_mut_count >= AB_MAX_TRACK) return;
    s_mut_ptr[s_mut_count] = ptr;
    s_mut_size[s_mut_count] = size;
    s_mut_count++;
}

void ab_before_orig(AbSlot *slot, int full_mem) {
    s_holdrand_pre = *guest_holdrand_ptr();
    s_reimpl_holdrand_pre = g_reimpl_crt_holdrand;
    oracle_voice_save(&s_voice_pre);
    for (int t = 0; t < s_mut_count; ++t) {
        memcpy(s_mut_pre[t], s_mut_ptr[t], s_mut_size[t]);
    }
    if (full_mem) {
        regions_save(s_snap_pre);
    }
    write_patch5(slot->va, slot->orig5);
}

void ab_after_orig(AbSlot *slot, int full_mem) {
    s_holdrand_orig = *guest_holdrand_ptr();
    s_reimpl_holdrand_orig = g_reimpl_crt_holdrand;
    for (int t = 0; t < s_mut_count; ++t) {
        memcpy(s_mut_orig[t], s_mut_ptr[t], s_mut_size[t]);
    }
    if (full_mem) {
        regions_save(s_snap_orig);
        regions_restore(s_snap_pre);
    }
    for (int t = 0; t < s_mut_count; ++t) {
        memcpy(s_mut_ptr[t], s_mut_pre[t], s_mut_size[t]);
    }
    *guest_holdrand_ptr() = s_holdrand_pre;
    g_reimpl_crt_holdrand = s_reimpl_holdrand_pre;
    oracle_voice_restore(&s_voice_pre);
    write_patch5(slot->va, slot->jmp5);
}

void ab_after_reimpl(AbSlot *slot, int full_mem, uint32_t ret_orig, uint32_t ret_reimpl) {
    uint32_t holdrand_reimpl = *guest_holdrand_ptr();
    uint32_t reimpl_holdrand_cur = g_reimpl_crt_holdrand;
    if (ret_orig != ret_reimpl) {
        hl_fatal("ab_verify: MISMATCH in %s (0x%08X) call #%llu: ret orig=0x%08X reimpl=0x%08X",
                 slot->name, slot->va, (unsigned long long)slot->calls, ret_orig, ret_reimpl);
    }
    if (s_holdrand_orig != holdrand_reimpl || s_reimpl_holdrand_orig != reimpl_holdrand_cur) {
        hl_fatal("ab_verify: MISMATCH in %s (0x%08X) call #%llu: CRT holdrand orig=0x%08X/0x%08X reimpl=0x%08X/0x%08X",
                 slot->name, slot->va, (unsigned long long)slot->calls,
                 s_holdrand_orig, s_reimpl_holdrand_orig, holdrand_reimpl, reimpl_holdrand_cur);
    }
    for (int t = 0; t < s_mut_count; ++t) {
        if (memcmp(s_mut_orig[t], s_mut_ptr[t], s_mut_size[t]) != 0) {
            for (size_t i = 0; i < s_mut_size[t]; ++i) {
                uint8_t cv = ((const uint8_t *)s_mut_ptr[t])[i];
                if (s_mut_orig[t][i] != cv) {
                    hl_fatal("ab_verify: MISMATCH in %s (0x%08X) call #%llu arg[%d]+0x%X: orig=0x%02X reimpl=0x%02X",
                             slot->name, slot->va, (unsigned long long)slot->calls, t, (unsigned)i, s_mut_orig[t][i], cv);
                }
            }
        }
    }
    if (full_mem) {
        size_t off = 0;
        for (size_t r = 0; r < NUM_REGIONS; ++r) {
            const uint8_t *cur = (const uint8_t *)(uintptr_t)k_regions[r].base;
            const uint8_t *exp = s_snap_orig + off;
            if (memcmp(exp, cur, k_regions[r].size) != 0) {
                for (size_t i = 0; i < k_regions[r].size; ++i) {
                    if (exp[i] != cur[i]) {
                        hl_fatal("ab_verify: MISMATCH in %s (0x%08X) call #%llu at VA 0x%08X: orig=0x%02X reimpl=0x%02X",
                                 slot->name, slot->va, (unsigned long long)slot->calls,
                                 (unsigned)(k_regions[r].base + i), exp[i], cur[i]);
                    }
                }
            }
            off += k_regions[r].size;
        }
    }
    s_in_ab = 0;
}

void ab_report(void) {
    if (!g_host.ab_verify || s_slot_count == 0) return;
    uint64_t ab_calls = 0;
    uint64_t replay_only_calls = 0;
    int ab_funcs_hit = 0;
    int replay_only_funcs_hit = 0;
    for (int i = 0; i < s_slot_count; ++i) {
        AbSlot *s = &s_slots[i];
        if (s->pure_fn == 2) {
            replay_only_calls += s->calls;
            if (s->calls > 0) replay_only_funcs_hit++;
            hl_log("ab_verify: REPLAY_ONLY 0x%08X %-30s calls=%llu (pure=2, no per-call A/B)",
                   s->va, s->name, (unsigned long long)s->calls);
        } else {
            ab_calls += s->calls;
            if (s->calls > 0) ab_funcs_hit++;
            hl_log("ab_verify: PASS 0x%08X %-30s calls=%llu (mem_checks=%llu)", s->va, s->name,
                   (unsigned long long)s->calls, (unsigned long long)s->full_mem_checks);
        }
    }
    hl_log("ab_verify: SUMMARY %d registered (%d A/B-compared: %llu calls, %d replay-only pure=2: %llu calls), 0 mismatches",
           s_slot_count, ab_funcs_hit, (unsigned long long)ab_calls,
           replay_only_funcs_hit, (unsigned long long)replay_only_calls);
}
