/*
 * ab_verify.c - see ab_verify.h.
 */
#include "host/ab_verify.h"
#include "host/hostlog.h"
#include "host/shims.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_AB_SLOTS 1024

static AbSlot   s_slots[MAX_AB_SLOTS];
static int      s_slot_count;
static int      s_in_ab;
static uint8_t *s_snap_pre;
static uint8_t *s_snap_orig;
static uint32_t s_holdrand_pre;
static uint32_t s_holdrand_orig;
static void    *s_mut_ptr;
static size_t   s_mut_size;
static uint8_t  s_mut_pre[512];
static uint8_t  s_mut_orig[512];

/* Guest MSVC 4.x CRT _getptd() at 0x0044D2B0; holdrand is at ptd + 0x14. */
static uint32_t *guest_holdrand_ptr(void) {
    uint8_t *ptd = ((uint8_t *(__cdecl *)(void))0x0044D2B0u)();
    return (uint32_t *)(ptd + 0x14);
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
    { 0x0045B700u, 0x0047A9F0u - 0x0045B700u }, /* all mission/sim .data: flags, projectiles, flames, 74KB .MIS, RNG */
    { 0x0049C4E0u, 0x0049E3B0u - 0x0049C4E0u }, /* RNG counter, Close Assault FSM, term inputs, nav/LOS globals */
};
#define NUM_REGIONS (sizeof(k_regions) / sizeof(k_regions[0]))

static size_t regions_total_size(void) {
    size_t s = 0;
    for (size_t i = 0; i < NUM_REGIONS; ++i) s += k_regions[i].size;
    return s;
}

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
    if (s_slot_count == 0) return;
    if (g_host.ab_verify) {
        size_t sz = regions_total_size();
        s_snap_pre = (uint8_t *)malloc(sz);
        s_snap_orig = (uint8_t *)malloc(sz);
        if (!s_snap_pre || !s_snap_orig) hl_fatal("ab_verify: out of memory");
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
}

int ab_enter(AbSlot *slot, int *out_full_mem) {
    if (!g_host.ab_verify || s_in_ab || GetCurrentThreadId() != g_host.guest_tid) {
        return 0; /* run replacement directly */
    }
    s_in_ab = 1;
    s_mut_ptr = NULL;
    s_mut_size = 0;
    slot->calls++;
    int full = (!slot->pure_fn) || (slot->full_mem_checks < 64);
    if (full) slot->full_mem_checks++;
    *out_full_mem = full;
    return 1;
}

void ab_track_ptr(void *ptr, size_t size) {
    if (!ptr || size == 0 || size > sizeof(s_mut_pre)) return;
    s_mut_ptr = ptr;
    s_mut_size = size;
}

void ab_before_orig(AbSlot *slot, int full_mem) {
    s_holdrand_pre = *guest_holdrand_ptr();
    if (s_mut_ptr) memcpy(s_mut_pre, s_mut_ptr, s_mut_size);
    if (full_mem) {
        regions_save(s_snap_pre);
    }
    write_patch5(slot->va, slot->orig5);
}

void ab_after_orig(AbSlot *slot, int full_mem) {
    s_holdrand_orig = *guest_holdrand_ptr();
    if (s_mut_ptr) memcpy(s_mut_orig, s_mut_ptr, s_mut_size);
    if (full_mem) {
        regions_save(s_snap_orig);
        regions_restore(s_snap_pre);
    }
    if (s_mut_ptr) memcpy(s_mut_ptr, s_mut_pre, s_mut_size);
    *guest_holdrand_ptr() = s_holdrand_pre;
    write_patch5(slot->va, slot->jmp5);
}

void ab_after_reimpl(AbSlot *slot, int full_mem, uint32_t ret_orig, uint32_t ret_reimpl) {
    uint32_t holdrand_reimpl = *guest_holdrand_ptr();
    if (ret_orig != ret_reimpl) {
        hl_fatal("ab_verify: MISMATCH in %s (0x%08X) call #%llu: ret orig=0x%08X reimpl=0x%08X",
                 slot->name, slot->va, (unsigned long long)slot->calls, ret_orig, ret_reimpl);
    }
    if (s_holdrand_orig != holdrand_reimpl) {
        hl_fatal("ab_verify: MISMATCH in %s (0x%08X) call #%llu: CRT holdrand orig=0x%08X reimpl=0x%08X",
                 slot->name, slot->va, (unsigned long long)slot->calls, s_holdrand_orig, holdrand_reimpl);
    }
    if (s_mut_ptr && memcmp(s_mut_orig, s_mut_ptr, s_mut_size) != 0) {
        for (size_t i = 0; i < s_mut_size; ++i) {
            uint8_t cv = ((const uint8_t *)s_mut_ptr)[i];
            if (s_mut_orig[i] != cv) {
                hl_fatal("ab_verify: MISMATCH in %s (0x%08X) call #%llu arg+0x%X: orig=0x%02X reimpl=0x%02X",
                         slot->name, slot->va, (unsigned long long)slot->calls, (unsigned)i, s_mut_orig[i], cv);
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
    uint64_t total_calls = 0;
    for (int i = 0; i < s_slot_count; ++i) {
        AbSlot *s = &s_slots[i];
        total_calls += s->calls;
        hl_log("ab_verify: PASS 0x%08X %-30s calls=%llu (mem_checks=%llu)", s->va, s->name,
               (unsigned long long)s->calls, (unsigned long long)s->full_mem_checks);
    }
    hl_log("ab_verify: SUMMARY %d functions, %llu total verified calls, 0 mismatches",
           s_slot_count, (unsigned long long)total_calls);
}
