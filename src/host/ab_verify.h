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
void ab_before_orig(AbSlot *slot, int full_mem);
void ab_after_orig(AbSlot *slot, int full_mem);
void ab_after_reimpl(AbSlot *slot, int full_mem, uint32_t ret_orig, uint32_t ret_reimpl);

/* Register all Phase 2 replacement modules (defined in src/reimpl/). */
void reimpl_register_all(void);

#endif
