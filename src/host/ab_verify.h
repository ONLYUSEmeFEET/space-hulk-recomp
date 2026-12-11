/*
 * ab_verify.h - Phase 2 per-call A/B detour verification harness.
 *
 * Each replaced guest function is registered with its original VA, C replacement, and an
 * A/B wrapper. When --ab-verify is active, every call snapshots guest .data/.bss + CRT
 * RNG state, runs the original function, restores the snapshot, runs the C replacement,
 * and compares return values and memory byte-for-byte. On mismatch it logs the exact VA
 * and first differing byte and aborts.
 *
 * When --ab-verify is off (default), the detour jumps directly to the C replacement with
 * zero overhead, while .shrec replay still verifies every frame's sim_hash and fb_hash.
 */
#ifndef AB_VERIFY_H
#define AB_VERIFY_H

#include <stdint.h>
#include <stddef.h>

#define AB_DATA_BASE  0x0045A000u
#define AB_DATA_SIZE  0x0004C254u /* .data + .bss: 0x0045A000..0x004A6254 */

typedef struct AbSlot {
    uint32_t    va;
    const char *name;
    void       *reimpl_fn;
    void       *ab_wrapper_fn;
    int         pure_fn;        /* 1 = verify full .data/.bss on first 64 calls + ret on 100% of calls */
    uint8_t     orig5[5];
    uint8_t     jmp5[5];
    uint64_t    calls;
    uint64_t    full_mem_checks;
} AbSlot;

/* Register a replaced function. Call before ab_install_all(). */
AbSlot *ab_register(uint32_t va, const char *name, void *reimpl_fn, void *ab_wrapper_fn, int pure_fn);

/* Install all registered detours (call after pe_load and oracle_install_hooks). */
void ab_install_all(void);

/* Print A/B call counts to the host log (call on clean exit / replay end). */
void ab_report(void);

/* Low-level helpers used by typed A/B wrappers. */
int  ab_enter(AbSlot *slot, int *out_full_mem);
void ab_track_ptr(void *ptr, size_t size); /* snapshot/restore/compare a mutable caller/stack buffer */
void ab_before_orig(AbSlot *slot, int full_mem);
void ab_after_orig(AbSlot *slot, int full_mem);
void ab_after_reimpl(AbSlot *slot, int full_mem, uint32_t ret_orig, uint32_t ret_reimpl);

/* Register all Phase 2/3 replacement modules (defined in src/reimpl/). */
void reimpl_register_all(void);

/* Function-VA dispatch: in hosted mode, calls go through the guest VA detour;
 * in standalone mode (SH_STANDALONE), calls resolve directly to the native C function. */
void *sh_fn_from_va(uint32_t va);
#ifdef SH_STANDALONE
#define SH_FN(va) sh_fn_from_va((uint32_t)(va))
#else
#define SH_FN(va) ((uintptr_t)(va))
#endif

#ifdef SH_STANDALONE
#define AB_WRAP_R0(va, sym, rty)                                         static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_R1(va, sym, rty, t1)                                     static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_R2(va, sym, rty, t1, t2)                                 static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_R3(va, sym, rty, t1, t2, t3)                             static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_R4(va, sym, rty, t1, t2, t3, t4)                         static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_R5(va, sym, rty, t1, t2, t3, t4, t5)                     static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_R6(va, sym, rty, t1, t2, t3, t4, t5, t6)                 static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_R7(va, sym, rty, t1, t2, t3, t4, t5, t6, t7)             static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_R8(va, sym, rty, t1, t2, t3, t4, t5, t6, t7, t8)         static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_R9(va, sym, rty, t1, t2, t3, t4, t5, t6, t7, t8, t9)     static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_V0(va, sym)                                              static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_V1(va, sym, t1)                                          static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_V2(va, sym, t1, t2)                                      static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_V3(va, sym, t1, t2, t3)                                  static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_V4(va, sym, t1, t2, t3, t4)                              static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_V5(va, sym, t1, t2, t3, t4, t5)                          static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_WRAP_V6(va, sym, t1, t2, t3, t4, t5, t6)                      static AbSlot *s_ab_##sym; static void ab_##sym(void) {}
#define AB_REG(va, sym, pure) \
    s_ab_##sym = ab_register((va), #sym, (void *)reimpl_##sym, (void *)ab_##sym, (pure))
#else
/* Concise typed A/B wrapper generators for __cdecl functions returning uint32_t or void. */
#define AB_WRAP_R0(va, sym, rty) \
    static AbSlot *s_ab_##sym; \
    static rty __cdecl ab_##sym(void) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) return reimpl_##sym(); \
        ab_before_orig(s_ab_##sym, full); \
        rty ro = ((rty (__cdecl *)(void))(uintptr_t)(va))(); \
        ab_after_orig(s_ab_##sym, full); \
        rty rr = reimpl_##sym(); \
        ab_after_reimpl(s_ab_##sym, full, (uint32_t)(uintptr_t)ro, (uint32_t)(uintptr_t)rr); \
        return rr; \
    }

#define AB_WRAP_R1(va, sym, rty, t1) \
    static AbSlot *s_ab_##sym; \
    static rty __cdecl ab_##sym(t1 a1) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) return reimpl_##sym(a1); \
        ab_before_orig(s_ab_##sym, full); \
        rty ro = ((rty (__cdecl *)(t1))(uintptr_t)(va))(a1); \
        ab_after_orig(s_ab_##sym, full); \
        rty rr = reimpl_##sym(a1); \
        ab_after_reimpl(s_ab_##sym, full, (uint32_t)(uintptr_t)ro, (uint32_t)(uintptr_t)rr); \
        return rr; \
    }

#define AB_WRAP_R2(va, sym, rty, t1, t2) \
    static AbSlot *s_ab_##sym; \
    static rty __cdecl ab_##sym(t1 a1, t2 a2) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) return reimpl_##sym(a1, a2); \
        ab_before_orig(s_ab_##sym, full); \
        rty ro = ((rty (__cdecl *)(t1, t2))(uintptr_t)(va))(a1, a2); \
        ab_after_orig(s_ab_##sym, full); \
        rty rr = reimpl_##sym(a1, a2); \
        ab_after_reimpl(s_ab_##sym, full, (uint32_t)(uintptr_t)ro, (uint32_t)(uintptr_t)rr); \
        return rr; \
    }

#define AB_WRAP_R3(va, sym, rty, t1, t2, t3) \
    static AbSlot *s_ab_##sym; \
    static rty __cdecl ab_##sym(t1 a1, t2 a2, t3 a3) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) return reimpl_##sym(a1, a2, a3); \
        ab_before_orig(s_ab_##sym, full); \
        rty ro = ((rty (__cdecl *)(t1, t2, t3))(uintptr_t)(va))(a1, a2, a3); \
        ab_after_orig(s_ab_##sym, full); \
        rty rr = reimpl_##sym(a1, a2, a3); \
        ab_after_reimpl(s_ab_##sym, full, (uint32_t)(uintptr_t)ro, (uint32_t)(uintptr_t)rr); \
        return rr; \
    }

#define AB_WRAP_R4(va, sym, rty, t1, t2, t3, t4) \
    static AbSlot *s_ab_##sym; \
    static rty __cdecl ab_##sym(t1 a1, t2 a2, t3 a3, t4 a4) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) return reimpl_##sym(a1, a2, a3, a4); \
        ab_before_orig(s_ab_##sym, full); \
        rty ro = ((rty (__cdecl *)(t1, t2, t3, t4))(uintptr_t)(va))(a1, a2, a3, a4); \
        ab_after_orig(s_ab_##sym, full); \
        rty rr = reimpl_##sym(a1, a2, a3, a4); \
        ab_after_reimpl(s_ab_##sym, full, (uint32_t)(uintptr_t)ro, (uint32_t)(uintptr_t)rr); \
        return rr; \
    }

#define AB_WRAP_R5(va, sym, rty, t1, t2, t3, t4, t5) \
    static AbSlot *s_ab_##sym; \
    static rty __cdecl ab_##sym(t1 a1, t2 a2, t3 a3, t4 a4, t5 a5) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) return reimpl_##sym(a1, a2, a3, a4, a5); \
        ab_before_orig(s_ab_##sym, full); \
        rty ro = ((rty (__cdecl *)(t1, t2, t3, t4, t5))(uintptr_t)(va))(a1, a2, a3, a4, a5); \
        ab_after_orig(s_ab_##sym, full); \
        rty rr = reimpl_##sym(a1, a2, a3, a4, a5); \
        ab_after_reimpl(s_ab_##sym, full, (uint32_t)(uintptr_t)ro, (uint32_t)(uintptr_t)rr); \
        return rr; \
    }

#define AB_WRAP_R6(va, sym, rty, t1, t2, t3, t4, t5, t6) \
    static AbSlot *s_ab_##sym; \
    static rty __cdecl ab_##sym(t1 a1, t2 a2, t3 a3, t4 a4, t5 a5, t6 a6) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) return reimpl_##sym(a1, a2, a3, a4, a5, a6); \
        ab_before_orig(s_ab_##sym, full); \
        rty ro = ((rty (__cdecl *)(t1, t2, t3, t4, t5, t6))(uintptr_t)(va))(a1, a2, a3, a4, a5, a6); \
        ab_after_orig(s_ab_##sym, full); \
        rty rr = reimpl_##sym(a1, a2, a3, a4, a5, a6); \
        ab_after_reimpl(s_ab_##sym, full, (uint32_t)(uintptr_t)ro, (uint32_t)(uintptr_t)rr); \
        return rr; \
    }

#define AB_WRAP_R7(va, sym, rty, t1, t2, t3, t4, t5, t6, t7) \
    static AbSlot *s_ab_##sym; \
    static rty __cdecl ab_##sym(t1 a1, t2 a2, t3 a3, t4 a4, t5 a5, t6 a6, t7 a7) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) return reimpl_##sym(a1, a2, a3, a4, a5, a6, a7); \
        ab_before_orig(s_ab_##sym, full); \
        rty ro = ((rty (__cdecl *)(t1, t2, t3, t4, t5, t6, t7))(uintptr_t)(va))(a1, a2, a3, a4, a5, a6, a7); \
        ab_after_orig(s_ab_##sym, full); \
        rty rr = reimpl_##sym(a1, a2, a3, a4, a5, a6, a7); \
        ab_after_reimpl(s_ab_##sym, full, (uint32_t)(uintptr_t)ro, (uint32_t)(uintptr_t)rr); \
        return rr; \
    }

#define AB_WRAP_R8(va, sym, rty, t1, t2, t3, t4, t5, t6, t7, t8) \
    static AbSlot *s_ab_##sym; \
    static rty __cdecl ab_##sym(t1 a1, t2 a2, t3 a3, t4 a4, t5 a5, t6 a6, t7 a7, t8 a8) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) return reimpl_##sym(a1, a2, a3, a4, a5, a6, a7, a8); \
        ab_before_orig(s_ab_##sym, full); \
        rty ro = ((rty (__cdecl *)(t1, t2, t3, t4, t5, t6, t7, t8))(uintptr_t)(va))(a1, a2, a3, a4, a5, a6, a7, a8); \
        ab_after_orig(s_ab_##sym, full); \
        rty rr = reimpl_##sym(a1, a2, a3, a4, a5, a6, a7, a8); \
        ab_after_reimpl(s_ab_##sym, full, (uint32_t)(uintptr_t)ro, (uint32_t)(uintptr_t)rr); \
        return rr; \
    }

#define AB_WRAP_R9(va, sym, rty, t1, t2, t3, t4, t5, t6, t7, t8, t9) \
    static AbSlot *s_ab_##sym; \
    static rty __cdecl ab_##sym(t1 a1, t2 a2, t3 a3, t4 a4, t5 a5, t6 a6, t7 a7, t8 a8, t9 a9) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) return reimpl_##sym(a1, a2, a3, a4, a5, a6, a7, a8, a9); \
        ab_before_orig(s_ab_##sym, full); \
        rty ro = ((rty (__cdecl *)(t1, t2, t3, t4, t5, t6, t7, t8, t9))(uintptr_t)(va))(a1, a2, a3, a4, a5, a6, a7, a8, a9); \
        ab_after_orig(s_ab_##sym, full); \
        rty rr = reimpl_##sym(a1, a2, a3, a4, a5, a6, a7, a8, a9); \
        ab_after_reimpl(s_ab_##sym, full, (uint32_t)(uintptr_t)ro, (uint32_t)(uintptr_t)rr); \
        return rr; \
    }

#define AB_WRAP_V0(va, sym) \
    static AbSlot *s_ab_##sym; \
    static void __cdecl ab_##sym(void) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) { reimpl_##sym(); return; } \
        ab_before_orig(s_ab_##sym, full); \
        ((void (__cdecl *)(void))(uintptr_t)(va))(); \
        ab_after_orig(s_ab_##sym, full); \
        reimpl_##sym(); \
        ab_after_reimpl(s_ab_##sym, full, 0, 0); \
    }

#define AB_WRAP_V1(va, sym, t1) \
    static AbSlot *s_ab_##sym; \
    static void __cdecl ab_##sym(t1 a1) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) { reimpl_##sym(a1); return; } \
        ab_before_orig(s_ab_##sym, full); \
        ((void (__cdecl *)(t1))(uintptr_t)(va))(a1); \
        ab_after_orig(s_ab_##sym, full); \
        reimpl_##sym(a1); \
        ab_after_reimpl(s_ab_##sym, full, 0, 0); \
    }

#define AB_WRAP_V2(va, sym, t1, t2) \
    static AbSlot *s_ab_##sym; \
    static void __cdecl ab_##sym(t1 a1, t2 a2) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) { reimpl_##sym(a1, a2); return; } \
        ab_before_orig(s_ab_##sym, full); \
        ((void (__cdecl *)(t1, t2))(uintptr_t)(va))(a1, a2); \
        ab_after_orig(s_ab_##sym, full); \
        reimpl_##sym(a1, a2); \
        ab_after_reimpl(s_ab_##sym, full, 0, 0); \
    }

#define AB_WRAP_V3(va, sym, t1, t2, t3) \
    static AbSlot *s_ab_##sym; \
    static void __cdecl ab_##sym(t1 a1, t2 a2, t3 a3) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) { reimpl_##sym(a1, a2, a3); return; } \
        ab_before_orig(s_ab_##sym, full); \
        ((void (__cdecl *)(t1, t2, t3))(uintptr_t)(va))(a1, a2, a3); \
        ab_after_orig(s_ab_##sym, full); \
        reimpl_##sym(a1, a2, a3); \
        ab_after_reimpl(s_ab_##sym, full, 0, 0); \
    }

#define AB_WRAP_V4(va, sym, t1, t2, t3, t4) \
    static AbSlot *s_ab_##sym; \
    static void __cdecl ab_##sym(t1 a1, t2 a2, t3 a3, t4 a4) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) { reimpl_##sym(a1, a2, a3, a4); return; } \
        ab_before_orig(s_ab_##sym, full); \
        ((void (__cdecl *)(t1, t2, t3, t4))(uintptr_t)(va))(a1, a2, a3, a4); \
        ab_after_orig(s_ab_##sym, full); \
        reimpl_##sym(a1, a2, a3, a4); \
        ab_after_reimpl(s_ab_##sym, full, 0, 0); \
    }

#define AB_WRAP_V5(va, sym, t1, t2, t3, t4, t5) \
    static AbSlot *s_ab_##sym; \
    static void __cdecl ab_##sym(t1 a1, t2 a2, t3 a3, t4 a4, t5 a5) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) { reimpl_##sym(a1, a2, a3, a4, a5); return; } \
        ab_before_orig(s_ab_##sym, full); \
        ((void (__cdecl *)(t1, t2, t3, t4, t5))(uintptr_t)(va))(a1, a2, a3, a4, a5); \
        ab_after_orig(s_ab_##sym, full); \
        reimpl_##sym(a1, a2, a3, a4, a5); \
        ab_after_reimpl(s_ab_##sym, full, 0, 0); \
    }

#define AB_WRAP_V6(va, sym, t1, t2, t3, t4, t5, t6) \
    static AbSlot *s_ab_##sym; \
    static void __cdecl ab_##sym(t1 a1, t2 a2, t3 a3, t4 a4, t5 a5, t6 a6) { \
        int full = 0; \
        if (!ab_enter(s_ab_##sym, &full)) { reimpl_##sym(a1, a2, a3, a4, a5, a6); return; } \
        ab_before_orig(s_ab_##sym, full); \
        ((void (__cdecl *)(t1, t2, t3, t4, t5, t6))(uintptr_t)(va))(a1, a2, a3, a4, a5, a6); \
        ab_after_orig(s_ab_##sym, full); \
        reimpl_##sym(a1, a2, a3, a4, a5, a6); \
        ab_after_reimpl(s_ab_##sym, full, 0, 0); \
    }

#define AB_REG(va, sym, pure) \
    s_ab_##sym = ab_register((va), #sym, (void *)reimpl_##sym, (void *)ab_##sym, (pure))
#endif

#endif
