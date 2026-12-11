/*
 * shim_dplay.c - DirectPlay 1.0 entry points (DPLAY.DLL ordinals 1 and 2).
 *
 * Confirmed in Ghidra: ordinal #1 is called at 0x0043117D as DirectPlayCreate(guid, &lpDP, NULL)
 * (3 stdcall arguments, failure -> _exit(0x1008)); ordinal #2 at 0x0043111A enumerates service
 * providers with a callback. Multiplayer is out of scope until the single-player oracle is done,
 * so enumeration reports no providers and creation reports the service as unavailable.
 */
#include "host/shims.h"
#include "host/hostlog.h"

#define DPERR_UNAVAILABLE_ ((HRESULT)0x887700DC)

static HRESULT WINAPI sh_DirectPlayCreate(void *guid, void **out, void *unk) {
    (void)guid; (void)unk;
    if (out) *out = NULL;
    hl_log("DirectPlayCreate -> DPERR_UNAVAILABLE (multiplayer not hosted yet)");
    return DPERR_UNAVAILABLE_;
}

static HRESULT WINAPI sh_DirectPlayEnumerate(void *callback, void *ctx) {
    (void)callback; (void)ctx;
    hl_log("DirectPlayEnumerate -> no service providers");
    return 0;
}

const ShimEntry g_shims_dplay[] = {
    { "DPLAY.DLL", NULL, 1, (void *)sh_DirectPlayCreate },
    { "DPLAY.DLL", NULL, 2, (void *)sh_DirectPlayEnumerate },
    { NULL, NULL, 0, NULL }
};
