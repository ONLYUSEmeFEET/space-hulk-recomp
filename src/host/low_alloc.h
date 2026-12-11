/*
 * low_alloc.h - thread-safe low-4GB (< 0x80000000) heap allocator for x64 builds.
 *
 * On i686, simply forwards to malloc/calloc/free.
 * On x64, allocates from a 256 MB VirtualAlloc arena at 0x10000000 so every
 * pointer returned to guest structs fits losslessly in a 32-bit uint32_t.
 */
#ifndef LOW_ALLOC_H
#define LOW_ALLOC_H

#include <stddef.h>
#include <stdint.h>

void  sh_low_alloc_init(void);
void *sh_low_malloc(size_t size);
void *sh_low_calloc(size_t nmemb, size_t size);
void  sh_low_free(void *ptr);

/* Helper to read/write 32-bit guest pointers stored in guest memory (safe on both i686 and x64). */
static inline void *sh_get_ptr32(uintptr_t addr) {
    return (void *)(uintptr_t)(*(volatile uint32_t *)addr);
}
static inline void sh_set_ptr32(uintptr_t addr, const void *ptr) {
    *(volatile uint32_t *)addr = (uint32_t)(uintptr_t)ptr;
}

#endif
