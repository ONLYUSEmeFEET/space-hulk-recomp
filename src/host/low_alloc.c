/*
 * low_alloc.c - low-4GB (< 0x80000000) arena allocator for native x64 builds.
 */
#include "host/low_alloc.h"
#include "host/hostlog.h"

#include <windows.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN64

#define LOW_ARENA_BASE  ((uintptr_t)0x10000000u)
#define LOW_ARENA_SIZE  ((size_t)0x10000000u) /* 256 MB */
#define LOW_COMMIT_STEP ((size_t)0x00400000u) /* 4 MB commit chunks */
#define LOW_ALIGN       16u

typedef struct LowBlock {
    size_t size;           /* payload size (16-byte aligned) */
    int    is_free;
    struct LowBlock *next;
} LowBlock;

static CRITICAL_SECTION s_cs;
static int       s_init;
static uint8_t  *s_base;
static size_t    s_committed;
static size_t    s_used;
static LowBlock *s_free_list;

void sh_low_alloc_init(void) {
    if (s_init) return;
    InitializeCriticalSection(&s_cs);
    /* Try 0x10000000, then scan upward below 0x70000000 if occupied. */
    for (uintptr_t addr = LOW_ARENA_BASE; addr < 0x60000000u; addr += 0x04000000u) {
        s_base = (uint8_t *)VirtualAlloc((void *)addr, LOW_ARENA_SIZE, MEM_RESERVE, PAGE_NOACCESS);
        if (s_base) break;
    }
    if (!s_base) hl_fatal("low_alloc: failed to reserve 256 MB low-4GB arena");
    s_committed = 0;
    s_used = 0;
    s_free_list = NULL;
    s_init = 1;
    hl_log("low_alloc: reserved 256 MB low-4GB arena at 0x%08llX", (unsigned long long)(uintptr_t)s_base);
}

static void ensure_committed(size_t need) {
    if (need <= s_committed) return;
    size_t target = (need + LOW_COMMIT_STEP - 1u) & ~(LOW_COMMIT_STEP - 1u);
    if (target > LOW_ARENA_SIZE) hl_fatal("low_alloc: out of low-4GB arena memory (need %lu)", (unsigned long)need);
    void *p = VirtualAlloc(s_base + s_committed, target - s_committed, MEM_COMMIT, PAGE_READWRITE);
    if (!p) hl_fatal("low_alloc: VirtualAlloc(MEM_COMMIT) failed (%lu)", (unsigned long)GetLastError());
    s_committed = target;
}

void *sh_low_malloc(size_t size) {
    if (!s_init) sh_low_alloc_init();
    if (size == 0) size = 16;
    size = (size + (LOW_ALIGN - 1u)) & ~(size_t)(LOW_ALIGN - 1u);

    size_t hdr = (sizeof(LowBlock) + (LOW_ALIGN - 1u)) & ~(size_t)(LOW_ALIGN - 1u);

    EnterCriticalSection(&s_cs);
    /* First-fit search in address-ordered free list with block splitting. */
    LowBlock **pp = &s_free_list;
    while (*pp) {
        LowBlock *b = *pp;
        if (b->size >= size) {
            if (b->size >= size + hdr + 32u) {
                LowBlock *rem = (LowBlock *)((uint8_t *)b + hdr + size);
                rem->size = b->size - size - hdr;
                rem->is_free = 1;
                rem->next = b->next;
                b->size = size;
                *pp = rem;
            } else {
                *pp = b->next;
            }
            b->is_free = 0;
            b->next = NULL;
            LeaveCriticalSection(&s_cs);
            return (uint8_t *)b + hdr;
        }
        pp = &b->next;
    }

    size_t total = hdr + size;
    ensure_committed(s_used + total);
    LowBlock *b = (LowBlock *)(s_base + s_used);
    s_used += total;
    b->size = size;
    b->is_free = 0;
    b->next = NULL;
    LeaveCriticalSection(&s_cs);
    return (uint8_t *)b + hdr;
}

void *sh_low_calloc(size_t nmemb, size_t size) {
    size_t total = nmemb * size;
    void *p = sh_low_malloc(total);
    if (p && total) memset(p, 0, total);
    return p;
}

void sh_low_free(void *ptr) {
    if (!ptr) return;
    if ((uintptr_t)ptr < (uintptr_t)s_base || (uintptr_t)ptr >= (uintptr_t)s_base + LOW_ARENA_SIZE) {
        free(ptr);
        return;
    }
    size_t hdr = (sizeof(LowBlock) + (LOW_ALIGN - 1u)) & ~(size_t)(LOW_ALIGN - 1u);
    LowBlock *b = (LowBlock *)((uint8_t *)ptr - hdr);
    EnterCriticalSection(&s_cs);
    if (!b->is_free) {
        b->is_free = 1;
        /* Insert into address-ordered free list and coalesce adjacent blocks. */
        LowBlock *prev = NULL;
        LowBlock *cur = s_free_list;
        while (cur && cur < b) {
            prev = cur;
            cur = cur->next;
        }
        b->next = cur;
        if (prev) prev->next = b;
        else s_free_list = b;

        if (cur && (uint8_t *)b + hdr + b->size == (uint8_t *)cur) {
            b->size += hdr + cur->size;
            b->next = cur->next;
        }
        if (prev && (uint8_t *)prev + hdr + prev->size == (uint8_t *)b) {
            prev->size += hdr + b->size;
            prev->next = b->next;
        }
    }
    LeaveCriticalSection(&s_cs);
}

#else

void sh_low_alloc_init(void) {}
void *sh_low_malloc(size_t size) { return malloc(size); }
void *sh_low_calloc(size_t nmemb, size_t size) { return calloc(nmemb, size); }
void sh_low_free(void *ptr) { free(ptr); }

#endif
