/*
 * shim_resolve.c - binds guest imports to host shims or real Windows exports.
 */
#include "host/shims.h"
#include "host/hostlog.h"

#include <string.h>

static const ShimEntry *const k_tables[] = {
    g_shims_kernel32, g_shims_user32, g_shims_advapi32,
    g_shims_ddraw,    g_shims_dsound, g_shims_dplay, g_shims_winmm,
};

/* DLLs whose remaining exports are bound to the real Windows implementation. */
static const char *const k_passthrough[] = {
    "KERNEL32.DLL", "USER32.DLL", "GDI32.DLL", "ADVAPI32.DLL", "WINMM.DLL", "COMCTL32.DLL",
};

void *shim_resolve(const char *dll, const char *name, uint16_t ordinal, void *user) {
    (void)user;
    for (size_t t = 0; t < sizeof(k_tables) / sizeof(k_tables[0]); ++t) {
        for (const ShimEntry *e = k_tables[t]; e->dll; ++e) {
            if (_stricmp(e->dll, dll) != 0) continue;
            if (name ? (e->name && strcmp(e->name, name) == 0) : (!e->name && e->ordinal == ordinal)) {
                if (name) hl_log("bind: %s!%s -> SHIM", dll, name);
                else      hl_log("bind: %s!#%u -> SHIM", dll, ordinal);
                return e->fn;
            }
        }
    }
    for (size_t i = 0; i < sizeof(k_passthrough) / sizeof(k_passthrough[0]); ++i) {
        if (_stricmp(k_passthrough[i], dll) != 0) continue;
        HMODULE h = LoadLibraryA(dll);
        if (!h) return NULL;
        FARPROC fn = name ? GetProcAddress(h, name) : GetProcAddress(h, (LPCSTR)(uintptr_t)ordinal);
        if (!fn) hl_log("bind: %s!%s -> NOT FOUND in system DLL", dll, name ? name : "#ordinal");
        return (void *)fn;
    }
    hl_log("bind: %s!%s (#%u) -> NO SHIM", dll, name ? name : "", ordinal);
    return NULL;
}
