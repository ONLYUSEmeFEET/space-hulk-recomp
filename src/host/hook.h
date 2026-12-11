/*
 * hook.h - minimal x86 call-site and function-entry patching for the hosted 32-bit guest.
 */
#ifndef HOOK_H
#define HOOK_H

#include <stdint.h>

/* Patch a 5-byte relative CALL (0xE8) at `call_va` to call `target` instead.
 * Returns the original callee address, or NULL if `call_va` is not a 0xE8 instruction. */
void *hook_call(uint32_t call_va, void *target);

/* Patch a 5-byte relative JMP (0xE9) at function entry `func_va` to jump to `target`.
 * Saves the original 5 bytes into `saved_orig5` if non-NULL. */
int hook_jmp(uint32_t func_va, void *target, uint8_t saved_orig5[5]);

#endif
