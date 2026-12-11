/*
 * hook.c - see hook.h.
 */
#include "host/hook.h"
#include "host/hostlog.h"

#include <windows.h>
#include <string.h>

void *hook_call(uint32_t call_va, void *target) {
    uint8_t *p = (uint8_t *)(uintptr_t)call_va;
    if (p[0] != 0xE8) {
        hl_fatal("hook_call(0x%08X): expected 0xE8 CALL, found 0x%02X", call_va, p[0]);
    }
    int32_t old_rel = 0;
    memcpy(&old_rel, p + 1, 4);
    uint32_t orig_va = call_va + 5u + (uint32_t)old_rel;
    int32_t new_rel = (int32_t)((uintptr_t)target - (uintptr_t)(call_va + 5u));
    memcpy(p + 1, &new_rel, 4);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    hl_log("hook: CALL at 0x%08X (orig 0x%08X) -> %p", call_va, orig_va, target);
    return (void *)(uintptr_t)orig_va;
}

int hook_jmp(uint32_t func_va, void *target, uint8_t saved_orig5[5]) {
    uint8_t *p = (uint8_t *)(uintptr_t)func_va;
    if (saved_orig5) memcpy(saved_orig5, p, 5);
    int32_t rel = (int32_t)((uintptr_t)target - (uintptr_t)(func_va + 5u));
    p[0] = 0xE9;
    memcpy(p + 1, &rel, 4);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    hl_log("hook: JMP at 0x%08X -> %p", func_va, target);
    return 0;
}
