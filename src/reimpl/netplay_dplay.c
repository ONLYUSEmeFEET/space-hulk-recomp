/*
 * netplay_dplay.c - Vanilla 1996 DirectPlay 1.0 Multiplayer Subsystem (NetplayDPlay).
 *
 * Lifts all retail multiplayer lobby, session-enumeration, wait-pause, latency-calibration,
 * and per-tick lockstep exchange functions from HULKW95.EXE:
 *   - 0x00406C20..0x0040764F (raw 0x006020..0x006A4F): Lobby UI, Terminator slot picker, Enum thread
 *   - 0x00413A30..0x00413B4F (raw 0x012E30..0x012F4F): Join Network Mission menu list sync
 *   - 0x00416110..0x0041627F (raw 0x015510..0x01567F): In-game peer wait/desync overlay
 *   - 0x00425650..0x004256CF (raw 0x024A50..0x024ACF): Squad commander transfer on death
 *   - 0x00430980..0x0043260F (raw 0x02FD80..0x031A0F): DirectPlay 1.0 protocol & lockstep engine
 *
 * All COM calls go through the 10-method IDirectPlay 1.0 vtable provided by src/host/shim_dplay.c,
 * preserving 100% wire and protocol interoperability with unmodified HULKW95.EXE.
 */
#include "host/ab_verify.h"
#include "host/dplay_shim.h"
#include "host/host_config.h"
#include "host/hostlog.h"
#include "host/shims.h"

#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define G_U8(va)         (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)        (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)        (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)        ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))
#define COM_VTBL(obj)    (*(void ** const *)(obj))

/* Guest memory structs matching HULKW95.EXE exact byte layouts. */
#pragma pack(push, 1)
typedef struct NetSessionSlot {
    uint32_t dwSession;          /* +0x00 */
    char     szSessionName[32];  /* +0x04 */
    uint32_t dwUser1;            /* +0x24: host difficulty */
    uint32_t dwUser2;            /* +0x28: mission flags */
    uint32_t dwUser3;            /* +0x2C: shared RNG seed */
} NetSessionSlot;                /* 0x30 (48) bytes */

typedef struct NetPlayerSlot {
    char     szName[20];         /* +0x00 */
    uint32_t dpId;               /* +0x14 (0x00484854 + i*36) */
    uint32_t dwReserved;         /* +0x18 */
    uint32_t dwFlags;            /* +0x1C (0x0048485C + i*36) */
    uint32_t dwRetireTick;       /* +0x20 (0x00484860 + i*36) */
} NetPlayerSlot;                 /* 0x24 (36) bytes */

typedef struct NetEnumPlayerRec {
    uint32_t dwFlags;            /* +0x00 */
    uint32_t dpId;               /* +0x04 */
    char     szFriendly[20];     /* +0x08 */
    char     szFormal[52];       /* +0x1C */
} NetEnumPlayerRec;              /* 0x50 (80) bytes */
#pragma pack(pop)

/* IDirectPlay 1.0 COM method typedefs (exact slot indices matching vtable byte offsets / 4). */
typedef HRESULT (WINAPI *fn_dp_close_t)(void *);
typedef HRESULT (WINAPI *fn_dp_create_player_t)(void *, uint32_t *, char *, char *, HANDLE *);
typedef HRESULT (WINAPI *fn_dp_destroy_player_t)(void *, uint32_t);
typedef HRESULT (WINAPI *fn_dp_enable_new_t)(void *, BOOL);
typedef HRESULT (WINAPI *fn_dp_enum_players_t)(void *, uint32_t, SH_LPDPENUMPLAYERSCALLBACK, void *, DWORD);
typedef HRESULT (WINAPI *fn_dp_enum_sessions_t)(void *, SH_DPSESSIONDESC *, DWORD, SH_LPDPENUMSESSIONSCALLBACK, void *, DWORD);
typedef HRESULT (WINAPI *fn_dp_get_caps_t)(void *, SH_DPCAPS *);
typedef HRESULT (WINAPI *fn_dp_open_t)(void *, SH_DPSESSIONDESC *);
typedef HRESULT (WINAPI *fn_dp_receive_t)(void *, uint32_t *, uint32_t *, DWORD, void *, uint32_t *);
typedef HRESULT (WINAPI *fn_dp_send_t)(void *, uint32_t, uint32_t, DWORD, void *, uint32_t);

/* Game function calls routed via SH_FN. */
typedef void     (__cdecl *fn_void_t)(void);
typedef void     (__cdecl *fn_u32_t)(uint32_t);
typedef void     (__cdecl *fn_ptr_t)(void *);
typedef void     (__cdecl *fn_ptr_ptr_t)(void *, void *);
typedef uint32_t (__cdecl *fn_rand_t)(int32_t);
typedef void     (__cdecl *fn_cel_setpal_t)(void *, const void *);
typedef void     (__cdecl *fn_scrdesc_clip_t)(void *, int32_t, int32_t);
typedef void     (__cdecl *fn_scrdesc_init_t)(void *, int32_t, int32_t, int32_t);
typedef void     (__cdecl *fn_cel_setpix_t)(void *, uint32_t, int32_t);
typedef void     (__cdecl *fn_draw_cel_t)(const void *, int32_t, int32_t);
typedef void *   (__cdecl *fn_menu_alloc_t)(void *, int32_t, int32_t, int32_t);
typedef void     (__cdecl *fn_menu_set_lbl_t)(uint32_t *, const uint8_t *, int32_t);
typedef int32_t  (__cdecl *fn_run_menu_t)(uint32_t *, int32_t, int32_t, int32_t, uint32_t,
                                          uint32_t, uint32_t, int32_t, uint32_t *, fn_void_t,
                                          uint32_t, int8_t, int32_t);

#define CALL_DD_BLTFAST         ((fn_ptr_ptr_t)SH_FN(0x00404500u))
#define CALL_DD_LOCK            ((fn_ptr_ptr_t)SH_FN(0x00404540u))
#define CALL_DD_UNLOCK          ((fn_ptr_ptr_t)SH_FN(0x004045C0u))
#define CALL_DD_BLIT_PRIM       ((fn_ptr_t)SH_FN(0x00404700u))
#define CALL_RUN_MENU           ((fn_run_menu_t)SH_FN(0x00408020u))
#define CALL_CEL_SETPAL         ((fn_cel_setpal_t)SH_FN(0x00408D90u))
#define CALL_DDRAW_SYNC         ((fn_u32_t)SH_FN(0x00408E50u))
#define CALL_MENU_ALLOC_SLOT    ((fn_menu_alloc_t)SH_FN(0x004093F0u))
#define CALL_MENU_SET_SLOT_LBL  ((fn_menu_set_lbl_t)SH_FN(0x00413B50u))
#define CALL_MISSION_ABORT_UI   ((fn_void_t)SH_FN(0x00416280u))
#define CALL_INPUT_NOP          ((fn_void_t)SH_FN(0x00427090u))
#define CALL_RAND_TRACKED       ((fn_rand_t)SH_FN(0x00429BD0u))
#define CALL_DRAW_CEL           ((fn_draw_cel_t)SH_FN(0x004338E0u))
#define CALL_SCRDESC_CLIP       ((fn_scrdesc_clip_t)SH_FN(0x00433A60u))
#define CALL_SCRDESC_INIT       ((fn_scrdesc_init_t)SH_FN(0x00433B00u))
#define CALL_CEL_SETPIX         ((fn_cel_setpix_t)SH_FN(0x00433B30u))
#define CALL_RASTER_SET_DESC    ((fn_ptr_t)SH_FN(0x00438540u))

/* Forward declarations for internal calls. */
static void     __cdecl reimpl_DPlay_LogError(HRESULT hr);
static uint32_t __cdecl reimpl_DPlay_FindPlayerSlotById(uint32_t dpid, const NetPlayerSlot *tbl);
static uint8_t  __cdecl reimpl_DPlay_WaitForMessage(int32_t timeout_ticks);
static uint32_t __cdecl reimpl_Netplay_PollPackets(uint32_t req_mask);
static uint32_t __cdecl reimpl_Netplay_SyncTurn(uint32_t req_mask, int32_t max_retries);
static uint32_t __cdecl reimpl_Netplay_DestroyPlayer(void);
static uint32_t __cdecl reimpl_Netplay_CloseSession(void);
static int32_t  __cdecl reimpl_DPlay_EnumSessions(uint32_t timeout_ms, NetSessionSlot *out_slots);
static uint32_t __cdecl reimpl_DPlay_EnumPlayers(void);
static void     __cdecl reimpl_Netplay_StopEnumThread(void);

/* =========================================================================
 * DirectPlay 1.0 Low-Level Helpers (0x00432080..0x004325F0)
 * ========================================================================= */

/* @phase P3 @va 0x004320A0 DPlay_LogError */
static void __cdecl reimpl_DPlay_LogError(HRESULT hr) {
    if (hr == SH_DP_OK) return;
    hl_log("dplay: HRESULT 0x%08lX (low 0x%04X)", (unsigned long)hr, (unsigned)(hr & 0xFFFFu));
}
AB_WRAP_V1(0x004320A0u, DPlay_LogError, HRESULT)

/* @phase P3 @va 0x00431930 DPlay_FindPlayerSlotById */
static uint32_t __cdecl reimpl_DPlay_FindPlayerSlotById(uint32_t dpid, const NetPlayerSlot *tbl) {
    for (uint32_t i = 0; i < 10u; ++i) {
        if (tbl[i].dpId == dpid) return i;
    }
    return 10u;
}
AB_WRAP_R2(0x00431930u, DPlay_FindPlayerSlotById, uint32_t, uint32_t, const NetPlayerSlot *)

/* @phase P3 @va 0x00432080 DPlay_ClearPlayerTable */
static void __cdecl reimpl_DPlay_ClearPlayerTable(void) {
    memset((void *)(uintptr_t)0x00484840u, 0, sizeof(NetPlayerSlot) * 10u);
}
AB_WRAP_V0(0x00432080u, DPlay_ClearPlayerTable)

/* @phase P3 @va 0x00432350 Netplay_ResetState (DPlay_InitStateAndBenchClock) */
static void __cdecl reimpl_Netplay_ResetState(void) {
    memset((void *)(uintptr_t)0x00484050u, 0, 0x1E0u);
    memset((void *)(uintptr_t)0x004847B0u, 0, 0x50u);
    memset((void *)(uintptr_t)0x00484310u, 0, 0x24u);
    memset((void *)(uintptr_t)0x00484660u, 0, 0x140u);
    memset((void *)(uintptr_t)0x00484230u, 0, 0x28u);
    memset((void *)(uintptr_t)0x00484810u, 0, 0x28u);
    G_U32(0x00484328u) = 1u; /* write-only benchmark counter in retail */
    G_U32(0x00484804u) = 0u;
    G_U32(0x0047A084u) = 0u;
    G_U32(0x00484280u) = 0xFFFFFFFFu;
    G_U32(0x0047A088u) = 0u;
}
AB_WRAP_V0(0x00432350u, Netplay_ResetState)

/* @phase P3 @va 0x004323F0 DPlay_WaitForMessage */
static uint8_t __cdecl reimpl_DPlay_WaitForMessage(int32_t timeout_ticks) {
    void *dp = G_PTR(0x0047A080u);
    if (!dp) return 1u;
    fn_dp_receive_t dp_recv = (fn_dp_receive_t)COM_VTBL(dp)[0x54 / 4];

    DWORD t0 = GetTickCount();
    uint8_t buf[0x16C];
    HRESULT hr = SH_DPERR_NOMESSAGES;
    for (;;) {
        uint32_t id_from = 0;
        uint32_t id_to = G_U32(0x0047A084u);
        uint32_t sz = 0x16Cu;
        hr = dp_recv(dp, &id_from, &id_to, SH_DPRECEIVE_TOPLAYER | SH_DPRECEIVE_PEEK, buf, &sz);
        G_U32(0x004847A0u) = (uint32_t)hr;
        if (hr != SH_DPERR_NOMESSAGES) break;
        if ((int32_t)(GetTickCount() - t0) >= timeout_ticks) break;
        Sleep(1);
    }
    if (hr == SH_DPERR_NOMESSAGES) return 1u;
    if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
    return 0u;
}
AB_WRAP_R1(0x004323F0u, DPlay_WaitForMessage, uint8_t, int32_t)

/* @phase P3 @va 0x00432510 Netplay_DestroyPlayer */
static uint32_t __cdecl reimpl_Netplay_DestroyPlayer(void) {
    uint32_t dpid = G_U32(0x0047A084u);
    if (dpid == 0u) return 1u;
    void *dp = G_PTR(0x0047A080u);
    if (!dp) {
        G_U32(0x0047A084u) = 0u;
        return 1u;
    }
    G_U32(0x00484804u) = G_U32(0x00484804u) - 1u;
    fn_dp_destroy_player_t dp_destroy = (fn_dp_destroy_player_t)COM_VTBL(dp)[0x20 / 4];
    HRESULT hr = dp_destroy(dp, dpid);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) {
        reimpl_DPlay_LogError(hr);
        return 0u;
    }
    G_U32(0x0047A084u) = 0u;
    return 1u;
}
AB_WRAP_R0(0x00432510u, Netplay_DestroyPlayer, uint32_t)

/* @phase P3 @va 0x00432560 Netplay_CloseSession */
static uint32_t __cdecl reimpl_Netplay_CloseSession(void) {
    void *dp = G_PTR(0x0047A080u);
    if (!dp) return 1u;
    fn_dp_close_t dp_close = (fn_dp_close_t)COM_VTBL(dp)[0x10 / 4];
    HRESULT hr = dp_close(dp);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) {
        reimpl_DPlay_LogError(hr);
        return 0u;
    }
    return 1u;
}
AB_WRAP_R0(0x00432560u, Netplay_CloseSession, uint32_t)

/* @phase P3 @va 0x00432490 Netplay_LeaveSession (DPlay_ShutdownSession) */
static uint32_t __cdecl reimpl_Netplay_LeaveSession(void) {
    if (G_U32(0x0047A084u) == 0u) return 0u;
    if (G_PTR(0x0047A080u) != NULL && G_U32(0x0047A084u) != 0u) {
        DWORD t0 = GetTickCount();
        while ((int32_t)(GetTickCount() - t0) < 1000) {
            reimpl_DPlay_WaitForMessage(10);
            if (reimpl_Netplay_PollPackets(0u) != 0u) {
                hl_log("dplay: LeaveSession error during drain (0x100C)");
                break;
            }
        }
    }
    reimpl_Netplay_DestroyPlayer();
    reimpl_Netplay_CloseSession();
    return G_U32(0x004847A0u);
}
AB_WRAP_R0(0x00432490u, Netplay_LeaveSession, uint32_t)

/* @phase P3 @va 0x00432590 DPlay_GetLocalSlotIndex */
static int32_t __cdecl reimpl_DPlay_GetLocalSlotIndex(void) {
    uint32_t local_dpid = G_U32(0x00484324u);
    const NetPlayerSlot *slots = (const NetPlayerSlot *)(uintptr_t)0x00484840u;
    for (int32_t i = 0; i < 10; ++i) {
        if (slots[i].dpId == local_dpid) return i;
    }
    return -1;
}
AB_WRAP_R0(0x00432590u, DPlay_GetLocalSlotIndex, int32_t)

/* @phase P3 @va 0x004325C0 Netplay_GetMasterSlot */
static int32_t __cdecl reimpl_Netplay_GetMasterSlot(void) {
    uint32_t master = G_U32(0x0047A088u);
    const NetPlayerSlot *slots = (const NetPlayerSlot *)(uintptr_t)0x00484840u;
    for (int32_t i = 0; i < 10; ++i) {
        if (slots[i].dpId == master) return i;
    }
    return -1;
}
AB_WRAP_R0(0x004325C0u, Netplay_GetMasterSlot, int32_t)

/* @phase P3 @va 0x004325F0 DPlay_CountOccupiedSlots */
static uint32_t __cdecl reimpl_DPlay_CountOccupiedSlots(void) {
    const NetPlayerSlot *slots = (const NetPlayerSlot *)(uintptr_t)0x00484840u;
    uint32_t cnt = 0;
    for (int i = 0; i < 10; ++i) {
        if (slots[i].dpId != 0u) cnt++;
    }
    return cnt;
}
AB_WRAP_R0(0x004325F0u, DPlay_CountOccupiedSlots, uint32_t)

/* =========================================================================
 * DirectPlay Provider, Session, Player & Lobby Protocol (0x00431170..0x0043207F)
 * ========================================================================= */

/* @phase P3 @va 0x00431170 Netplay_InitProvider (DPlay_CreateProvider) */
static void __cdecl reimpl_Netplay_InitProvider(void *guid) {
    void *dp = NULL;
    HRESULT hr = sh_DirectPlayCreate(guid, &dp, NULL);
    G_SET_PTR(0x0047A080u, dp);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) {
        reimpl_DPlay_LogError(hr);
        exit(0x1008);
    }
    SH_DPCAPS *caps = (SH_DPCAPS *)(uintptr_t)0x00484260u;
    memset(caps, 0, sizeof(*caps));
    caps->dwSize = (uint32_t)sizeof(*caps);
    fn_dp_get_caps_t dp_get_caps = (fn_dp_get_caps_t)COM_VTBL(dp)[0x3C / 4];
    hr = dp_get_caps(dp, caps);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
}
AB_WRAP_V1(0x00431170u, Netplay_InitProvider, void *)

/* @phase P3 @va 0x004311E0 DPlay_HostSession */
static uint32_t __cdecl reimpl_DPlay_HostSession(const char *sess_name, const char *user_field,
                                                 uint32_t user1, uint32_t user2, uint32_t user3) {
    void *dp = G_PTR(0x0047A080u);
    if (!dp) return 0u;

    SH_DPSESSIONDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = (uint32_t)sizeof(desc);
    memcpy(desc.guidSession, (const void *)(uintptr_t)0x0047A070u, 16u);
    desc.dwMaxPlayers = G_U32(0x00484040u);
    desc.dwFlags = SH_DPOPEN_CREATESESSION;
    desc.dwUser1 = user1;
    desc.dwUser2 = user2;
    desc.dwUser3 = user3;
    if (sess_name) snprintf(desc.szSessionName, sizeof(desc.szSessionName), "%s", sess_name);
    if (user_field) snprintf(desc.szUserField, sizeof(desc.szUserField), "%s", user_field);

    fn_dp_open_t dp_open = (fn_dp_open_t)COM_VTBL(dp)[0x50 / 4];
    HRESULT hr = dp_open(dp, &desc);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);

    fn_dp_enable_new_t dp_en = (fn_dp_enable_new_t)COM_VTBL(dp)[0x28 / 4];
    hr = dp_en(dp, TRUE);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
    return 0u;
}
AB_WRAP_R5(0x004311E0u, DPlay_HostSession, uint32_t, const char *, const char *, uint32_t, uint32_t, uint32_t)

static BOOL WINAPI enum_sessions_cb(const SH_DPSESSIONDESC *sdesc, void *ctx, DWORD *timeout, DWORD flags) {
    (void)timeout;
    if ((flags & SH_DPESC_TIMEDOUT) != 0) return FALSE;
    uint32_t idx = G_U32(0x00484284u);
    G_U32(0x00484284u) = idx + 1u;
    if ((int32_t)(idx + 1u) >= 10) {
        hl_log("dplay: error: too many missions");
        return FALSE;
    }
    NetSessionSlot *slots = (NetSessionSlot *)ctx;
    slots[idx].dwSession = sdesc->dwSession;
    slots[idx].dwUser1 = sdesc->dwUser1;
    slots[idx].dwUser2 = sdesc->dwUser2;
    slots[idx].dwUser3 = sdesc->dwUser3;
    snprintf(slots[idx].szSessionName, sizeof(slots[idx].szSessionName), "%s", sdesc->szSessionName);
    slots[idx + 1u].dwSession = 0u;
    return TRUE;
}

/* @phase P3 @va 0x004312F0 DPlay_EnumSessions */
static int32_t __cdecl reimpl_DPlay_EnumSessions(uint32_t timeout_ms, NetSessionSlot *out_slots) {
    void *dp = G_PTR(0x0047A080u);
    if (!dp || !out_slots) return 0;

    SH_DPSESSIONDESC *desc = (SH_DPSESSIONDESC *)(uintptr_t)0x00484290u;
    memset(desc, 0, sizeof(*desc));
    desc->dwSize = (uint32_t)sizeof(*desc);
    memcpy(desc->guidSession, (const void *)(uintptr_t)0x0047A070u, 16u);
    G_U32(0x00484284u) = 0u;
    out_slots[0].dwSession = 0u;

    fn_dp_enum_sessions_t dp_enum = (fn_dp_enum_sessions_t)COM_VTBL(dp)[0x38 / 4];
    HRESULT hr = dp_enum(dp, desc, timeout_ms, enum_sessions_cb, out_slots, SH_DPENUMSESSIONS_AVAILABLE);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK && hr != SH_DPERR_UNAVAILABLE) reimpl_DPlay_LogError(hr);
    return G_I32(0x00484284u);
}
AB_WRAP_R2(0x004312F0u, DPlay_EnumSessions, int32_t, uint32_t, NetSessionSlot *)

static BOOL WINAPI enum_players_cb(uint32_t dpId, char *friendly, char *formal, DWORD flags, void *ctx) {
    uint32_t idx = G_U32(0x00484284u);
    if (idx >= 10u) return FALSE;
    G_U32(0x00484284u) = idx + 1u;
    NetEnumPlayerRec *recs = (NetEnumPlayerRec *)ctx;
    recs[idx].dwFlags = flags;
    recs[idx].dpId = dpId;
    snprintf(recs[idx].szFriendly, sizeof(recs[idx].szFriendly), "%s", friendly ? friendly : "");
    snprintf(recs[idx].szFormal, sizeof(recs[idx].szFormal), "%s", formal ? formal : "");
    if (idx + 1u < 10u) recs[idx + 1u].dpId = 0u;
    return TRUE;
}

/* @phase P3 @va 0x00431420 DPlay_EnumPlayers */
static uint32_t __cdecl reimpl_DPlay_EnumPlayers(void) {
    void *dp = G_PTR(0x0047A080u);
    if (!dp) return 0u;

    NetEnumPlayerRec *recs = (NetEnumPlayerRec *)(uintptr_t)0x00484340u;
    recs[0].dpId = 0u;
    G_U32(0x00484284u) = 0u;

    fn_dp_enum_players_t dp_enum = (fn_dp_enum_players_t)COM_VTBL(dp)[0x34 / 4];
    HRESULT hr = dp_enum(dp, 0u, enum_players_cb, recs, 0x20u);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);

    uint32_t cnt = 0;
    while (cnt < 10u && recs[cnt].dpId != 0u) {
        if (recs[cnt].szFriendly[0] == 'S') {
            G_U32(0x0047A088u) = recs[cnt].dpId;
        }
        cnt++;
    }
    G_U32(0x00484804u) = cnt;
    return cnt;
}
AB_WRAP_R0(0x00431420u, DPlay_EnumPlayers, uint32_t)

/* @phase P3 @va 0x00431960 DPlay_JoinSession */
static uint32_t __cdecl reimpl_DPlay_JoinSession(int32_t sess_idx, uint32_t *out_user1, uint32_t *out_user2) {
    void *dp = G_PTR(0x0047A080u);
    if (!dp || sess_idx < 0 || sess_idx >= 10) return 0u;

    const NetSessionSlot *slots = (const NetSessionSlot *)(uintptr_t)0x00484050u;
    SH_DPSESSIONDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = (uint32_t)sizeof(desc);
    memcpy(desc.guidSession, (const void *)(uintptr_t)0x0047A070u, 16u);
    desc.dwFlags = SH_DPOPEN_OPENSESSION;
    desc.dwSession = slots[sess_idx].dwSession;

    fn_dp_open_t dp_open = (fn_dp_open_t)COM_VTBL(dp)[0x50 / 4];
    HRESULT hr = dp_open(dp, &desc);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) {
        reimpl_DPlay_LogError(hr);
        return 0u;
    }
    if (out_user1) *out_user1 = desc.dwUser1;
    if (out_user2) *out_user2 = desc.dwUser2;

    fn_dp_enable_new_t dp_en = (fn_dp_enable_new_t)COM_VTBL(dp)[0x28 / 4];
    hr = dp_en(dp, TRUE);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
    return 1u;
}
AB_WRAP_R3(0x00431960u, DPlay_JoinSession, uint32_t, int32_t, uint32_t *, uint32_t *)

/* @phase P3 @va 0x00432020 DPlay_CreateLocalPlayer */
static uint32_t __cdecl reimpl_DPlay_CreateLocalPlayer(char *friendly_name) {
    void *dp = G_PTR(0x0047A080u);
    if (!dp || !friendly_name) return 0u;

    memcpy((void *)(uintptr_t)0x00484310u, friendly_name, 20u);
    uint32_t dpid = 0;
    fn_dp_create_player_t dp_cp = (fn_dp_create_player_t)COM_VTBL(dp)[0x14 / 4];
    HRESULT hr = dp_cp(dp, &dpid, friendly_name, (char *)(uintptr_t)0x0047A2FCu, NULL);
    G_U32(0x0047A084u) = dpid;
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) {
        reimpl_DPlay_LogError(hr);
        return 0u;
    }
    G_U32(0x00484324u) = dpid;
    return 1u;
}
AB_WRAP_R1(0x00432020u, DPlay_CreateLocalPlayer, uint32_t, char *)

/* @phase P3 @va 0x00431F30 DPlay_ClaimTerminatorSlot */
static void __cdecl reimpl_DPlay_ClaimTerminatorSlot(int32_t slot_idx) {
    if (slot_idx < 0 || slot_idx >= 10) return;
    NetPlayerSlot *slots = (NetPlayerSlot *)(uintptr_t)0x00484840u;
    const NetPlayerSlot *local_rec = (const NetPlayerSlot *)(uintptr_t)0x00484310u;

    uint8_t pkt[0x28];
    memset(pkt, 0, sizeof(pkt));
    pkt[0] = 1u;
    pkt[1] = (uint8_t)slot_idx;
    memcpy(pkt + 4, local_rec, sizeof(NetPlayerSlot));

    uint32_t local_dpid = G_U32(0x0047A084u);
    if (G_U32(0x0047A088u) == local_dpid) {
        /* Host claims directly in local table if free. */
        if ((slots[slot_idx].dwFlags & 0x40u) != 0u) return;
        uint32_t prev = reimpl_DPlay_FindPlayerSlotById(G_U32(0x0047A088u), slots);
        if (prev < 10u) {
            G_U32(0x00484804u) = G_U32(0x00484804u) - 1u;
            memset(&slots[prev], 0, sizeof(NetPlayerSlot));
        }
        G_U32(0x00484804u) = G_U32(0x00484804u) + 1u;
        slots[slot_idx] = *local_rec;
        slots[slot_idx].dwFlags |= 0x40u;
        G_U32(0x0048427Cu) = (uint32_t)slot_idx;
        return;
    }

    /* Client sends 0x28-byte type-1 claim packet to Host. */
    void *dp = G_PTR(0x0047A080u);
    if (!dp) return;
    fn_dp_send_t dp_send = (fn_dp_send_t)COM_VTBL(dp)[0x5C / 4];
    HRESULT hr = dp_send(dp, local_dpid, G_U32(0x0047A088u), SH_DPSEND_TRYONCE, pkt, 0x28u);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
}
AB_WRAP_V1(0x00431F30u, DPlay_ClaimTerminatorSlot, int32_t)

/* @phase P3 @va 0x00431510 DPlay_SargeLobbyPoll */
static uint8_t __cdecl reimpl_DPlay_SargeLobbyPoll(void) {
    void *dp = G_PTR(0x0047A080u);
    if (!dp) return 0u;
    fn_dp_receive_t dp_recv = (fn_dp_receive_t)COM_VTBL(dp)[0x54 / 4];
    fn_dp_send_t dp_send = (fn_dp_send_t)COM_VTBL(dp)[0x5C / 4];
    NetPlayerSlot *slots = (NetPlayerSlot *)(uintptr_t)0x00484840u;

    uint8_t tx[0x16C];
    memset(tx, 0, sizeof(tx));
    tx[0] = 0x0Au;
    tx[1] = G_U8(0x00484280u);
    memcpy(tx + 4, slots, sizeof(NetPlayerSlot) * 10u);

    uint8_t rx[0x16C];
    for (;;) {
        uint32_t id_from = 0;
        uint32_t id_to = G_U32(0x0047A084u);
        uint32_t sz = 0x16Cu;
        HRESULT hr = dp_recv(dp, &id_from, &id_to, SH_DPRECEIVE_TOPLAYER, rx, &sz);
        G_U32(0x004847A0u) = (uint32_t)hr;
        if (hr == SH_DPERR_NOMESSAGES) break;
        if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);

        if (id_from == SH_DPID_SYSMSG) {
            uint32_t sys_type = *(const uint32_t *)rx;
            if (sys_type == SH_DPMSG_SESSIONLOST) return 2u;
            if (sys_type == SH_DPMSG_DELETEPLAYER) {
                uint32_t gone_dpid = *(const uint32_t *)(rx + 4);
                uint32_t s = reimpl_DPlay_FindPlayerSlotById(gone_dpid, slots);
                if (s < 10u) {
                    memset(tx + 4 + s * sizeof(NetPlayerSlot), 0, sizeof(NetPlayerSlot));
                }
            }
        } else if (rx[0] == 1u) {
            int32_t want = (int8_t)rx[1];
            if (want >= 0 && want < 10) {
                NetPlayerSlot *tx_slots = (NetPlayerSlot *)(tx + 4);
                if ((tx_slots[want].dwFlags & 0x40u) == 0u) {
                    uint32_t prev = reimpl_DPlay_FindPlayerSlotById(id_from, slots);
                    if (prev < 10u) {
                        G_U32(0x00484804u) = G_U32(0x00484804u) - 1u;
                        memset(&tx_slots[prev], 0, sizeof(NetPlayerSlot));
                    }
                    G_U32(0x00484804u) = G_U32(0x00484804u) + 1u;
                    memcpy(&tx_slots[want], rx + 4, sizeof(NetPlayerSlot));
                    tx_slots[want].dwFlags |= 0x40u;
                }
            }
        } else {
            hl_log("dplay: sargecheck unknown msg type %u", (unsigned)rx[0]);
        }
        memcpy(slots, tx + 4, sizeof(NetPlayerSlot) * 10u);
    }

    if (G_I32(0x00484804u) > 1) {
        uint32_t now = (uint32_t)GetTickCount();
        if ((int32_t)(now - G_U32(0x00483C9Cu)) > 50) {
            HRESULT hr = dp_send(dp, G_U32(0x0047A084u), SH_DPID_ALLPLAYERS, SH_DPSEND_TRYONCE, tx, 0x16Cu);
            G_U32(0x004847A0u) = (uint32_t)hr;
            if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
            G_U32(0x00483C9Cu) = (uint32_t)GetTickCount();
        }
    }
    return 0u;
}
AB_WRAP_R0(0x00431510u, DPlay_SargeLobbyPoll, uint8_t)

/* @phase P3 @va 0x00431760 DPlay_TermLobbyPoll */
static uint8_t __cdecl reimpl_DPlay_TermLobbyPoll(void) {
    if ((int32_t)G_U32(0x0047A088u) < 0) return 2u;
    void *dp = G_PTR(0x0047A080u);
    if (!dp) return 2u;
    fn_dp_receive_t dp_recv = (fn_dp_receive_t)COM_VTBL(dp)[0x54 / 4];
    fn_dp_send_t dp_send = (fn_dp_send_t)COM_VTBL(dp)[0x5C / 4];
    NetPlayerSlot *slots = (NetPlayerSlot *)(uintptr_t)0x00484840u;

    uint8_t rx[0x16C];
    for (;;) {
        uint32_t id_from = 0;
        uint32_t id_to = G_U32(0x0047A084u);
        uint32_t sz = 0x16Cu;
        HRESULT hr = dp_recv(dp, &id_from, &id_to, SH_DPRECEIVE_TOPLAYER, rx, &sz);
        G_U32(0x004847A0u) = (uint32_t)hr;
        if (hr == SH_DPERR_NOMESSAGES) return 0u;
        if (hr == SH_DPERR_INVALIDPLAYER) return 2u;
        if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);

        if (id_from == SH_DPID_SYSMSG) {
            uint32_t sys_type = *(const uint32_t *)rx;
            if (sys_type == SH_DPMSG_SESSIONLOST) return 2u;
            if (sys_type == SH_DPMSG_DELETEPLAYER) {
                uint32_t gone = *(const uint32_t *)(rx + 4);
                if (gone == G_U32(0x0047A088u)) {
                    G_U32(0x0047A088u) = 0xFFFFFFFFu;
                    return 2u;
                }
            }
            continue;
        }

        if (rx[0] == 0x0Au) {
            memcpy(slots, rx + 4, sizeof(NetPlayerSlot) * 10u);
            uint32_t my_slot = reimpl_DPlay_FindPlayerSlotById(G_U32(0x0047A084u), slots);
            G_U32(0x0048427Cu) = my_slot;
            G_U8(0x00484231u) = (uint8_t)my_slot;
            G_U8(0x00484811u) = (uint8_t)my_slot;
        } else if (rx[0] == 2u) {
            memcpy(slots, rx + 4, sizeof(NetPlayerSlot) * 10u);
            uint32_t my_slot = reimpl_DPlay_FindPlayerSlotById(G_U32(0x0047A084u), slots);
            G_U32(0x0048427Cu) = my_slot;
            G_U8(0x00484231u) = (uint8_t)my_slot;
            G_U8(0x00484811u) = (uint8_t)my_slot;
            uint8_t ack[2] = { 3u, (uint8_t)my_slot };
            hr = dp_send(dp, G_U32(0x0047A084u), G_U32(0x0047A088u), SH_DPSEND_TRYONCE, ack, 2u);
            G_U32(0x004847A0u) = (uint32_t)hr;
            if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
            return 1u;
        } else {
            hl_log("dplay: termcheck unknown msg type %u", (unsigned)rx[0]);
        }
    }
}
AB_WRAP_R0(0x00431760u, DPlay_TermLobbyPoll, uint8_t)

/* @phase P3 @va 0x00431A30 DPlay_PollLobby */
static uint8_t __cdecl reimpl_DPlay_PollLobby(void) {
    if (G_U32(0x0047A088u) == G_U32(0x0047A084u)) {
        return reimpl_DPlay_SargeLobbyPoll();
    }
    return reimpl_DPlay_TermLobbyPoll();
}
AB_WRAP_R0(0x00431A30u, DPlay_PollLobby, uint8_t)

/* =========================================================================
 * Lockstep Tick Engine & Calibration Barriers (0x00430980..0x00431F2F)
 * ========================================================================= */

/* @phase P3 @va 0x00430CA0 Net_StorePeerTickAndCheckReady */
static uint8_t __cdecl reimpl_Net_StorePeerTickAndCheckReady(const uint8_t *pkt) {
    NetPlayerSlot *slots = (NetPlayerSlot *)(uintptr_t)0x00484840u;
    if (pkt != NULL) {
        int32_t s = (int8_t)pkt[1];
        if (s >= 0 && s < 10) {
            slots[s].dwFlags |= 1u;
            memcpy((void *)(uintptr_t)(0x00484660u + (uint32_t)s * 32u), pkt + 8, 32u);
        }
    }
    uint32_t cur_tick = G_U32(0x00484800u);
    for (int i = 0; i < 10; ++i) {
        uint32_t fl = slots[i].dwFlags;
        if ((fl & 0x202u) == 2u && slots[i].dwRetireTick < cur_tick) {
            fl |= 0x200u;
            slots[i].dwFlags = fl;
        }
        if ((fl & 3u) == 3u) {
            slots[i].dwFlags = fl | 0x200u;
        }
    }
    for (int i = 0; i < 10; ++i) {
        uint32_t fl = slots[i].dwFlags;
        if ((fl & 0x201u) == 0u && (fl & 0x40u) != 0u) {
            return 0u;
        }
    }
    return 1u;
}
AB_WRAP_R1(0x00430CA0u, Net_StorePeerTickAndCheckReady, uint8_t, const uint8_t *)

/* @phase P3 @va 0x00430D40 Net_RequestMissingTicks */
static uint32_t __cdecl reimpl_Net_RequestMissingTicks(void) {
    void *dp = G_PTR(0x0047A080u);
    if (!dp) return 1u;
    fn_dp_send_t dp_send = (fn_dp_send_t)COM_VTBL(dp)[0x5C / 4];
    const NetPlayerSlot *slots = (const NetPlayerSlot *)(uintptr_t)0x00484840u;

    uint8_t req[8];
    memset(req, 0, sizeof(req));
    req[0] = 0x0Cu;
    req[1] = G_U8(0x0048427Cu);
    *(uint32_t *)(req + 4) = G_U32(0x00484800u);

    for (int i = 0; i < 10; ++i) {
        uint32_t fl = slots[i].dwFlags;
        if ((fl & 0x201u) == 0u && (fl & 0x40u) != 0u) {
            HRESULT hr = dp_send(dp, G_U32(0x0047A084u), slots[i].dpId, SH_DPSEND_TRYONCE, req, 8u);
            G_U32(0x004847A0u) = (uint32_t)hr;
            if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
        }
    }
    return 1u;
}
AB_WRAP_R0(0x00430D40u, Net_RequestMissingTicks, uint32_t)

/* @phase P3 @va 0x00430980 Netplay_PollPackets (Net_PollAndExchangeTick) */
static uint32_t __cdecl reimpl_Netplay_PollPackets(uint32_t req_mask) {
    void *dp = G_PTR(0x0047A080u);
    if (!dp) return 0u;
    fn_dp_receive_t dp_recv = (fn_dp_receive_t)COM_VTBL(dp)[0x54 / 4];
    fn_dp_send_t dp_send = (fn_dp_send_t)COM_VTBL(dp)[0x5C / 4];
    NetPlayerSlot *slots = (NetPlayerSlot *)(uintptr_t)0x00484840u;

    uint8_t rx[0x16C];
    for (;;) {
        uint32_t id_from = 0;
        uint32_t id_to = G_U32(0x0047A084u);
        uint32_t sz = 0x16Cu;
        HRESULT hr = dp_recv(dp, &id_from, &id_to, SH_DPRECEIVE_TOPLAYER, rx, &sz);
        G_U32(0x004847A0u) = (uint32_t)hr;
        if (hr == SH_DPERR_NOMESSAGES) break;
        if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);

        if (id_from == SH_DPID_SYSMSG) {
            uint32_t sys_type = *(const uint32_t *)rx;
            if (sys_type == SH_DPMSG_DELETEPLAYER) {
                uint32_t gone = *(const uint32_t *)(rx + 4);
                G_U32(0x00484804u) = G_U32(0x00484804u) - 1u;
                uint32_t s = reimpl_DPlay_FindPlayerSlotById(gone, slots);
                if (s < 10u) {
                    slots[s].dwFlags |= 0x200u;
                    /* Clear player-control bits (0x30) on that Terminator so AI/retire handles it. */
                    G_U32(0x00472030u + s * 0xB8u) &= ~0x30u;
                    hl_log("dplay: peer dpid=%u slot=%u left mid-mission -> retired", (unsigned)gone, (unsigned)s);
                }
                continue;
            }
            hl_log("dplay: unexpected system msg %u in PollPackets", (unsigned)sys_type);
            return 1u;
        }

        uint8_t mtype = rx[0];
        if (mtype == 8u) {
            rx[0] = 9u;
            hr = dp_send(dp, G_U32(0x0047A084u), id_from, SH_DPSEND_TRYONCE, rx, 2u);
            G_U32(0x004847A0u) = (uint32_t)hr;
            if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
        } else if (mtype == 0x0Bu) {
            uint32_t ptick = *(const uint32_t *)(rx + 4);
            if (ptick == G_U32(0x00484800u) && (G_U32(0x0048483Cu) & 2u) == 0u) {
                int32_t s = (int8_t)rx[1];
                if (s >= 0 && s < 10 && (slots[s].dwFlags & 1u) == 0u) {
                    if (reimpl_Net_StorePeerTickAndCheckReady(rx) != 0u) {
                        G_U32(0x0048483Cu) |= 2u;
                    }
                }
            }
        } else if (mtype == 0x0Cu) {
            uint32_t rtick = *(const uint32_t *)(rx + 4);
            if ((G_U32(0x0048483Cu) & 1u) != 0u && rtick == G_U32(0x00484800u)) {
                G_U8(0x00484230u) = 0x0Bu;
                hr = dp_send(dp, G_U32(0x0047A084u), id_from, SH_DPSEND_TRYONCE,
                             (void *)(uintptr_t)0x00484230u, 0x28u);
                G_U32(0x004847A0u) = (uint32_t)hr;
                if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
            } else if ((int32_t)(rtick - G_U32(0x00484800u)) == -1) {
                G_U8(0x00484810u) = 0x0Bu;
                hr = dp_send(dp, G_U32(0x0047A084u), id_from, SH_DPSEND_TRYONCE,
                             (void *)(uintptr_t)0x00484810u, 0x28u);
                G_U32(0x004847A0u) = (uint32_t)hr;
                if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
            }
        } else {
            hl_log("dplay: PollPackets unknown msg type %u (exit 0x1005)", (unsigned)mtype);
            exit(0x1005);
        }
    }

    uint32_t pending = (~G_U32(0x0048483Cu)) & req_mask;
    if (pending == 1u || pending == 3u) {
        if (reimpl_Net_StorePeerTickAndCheckReady((const uint8_t *)(uintptr_t)0x00484230u) != 0u) {
            G_U32(0x0048483Cu) |= 2u;
        }
        G_U8(0x00484230u) = 0x0Bu;
        if (G_I32(0x00484804u) > 1) {
            HRESULT hr = dp_send(dp, G_U32(0x0047A084u), SH_DPID_ALLPLAYERS, SH_DPSEND_TRYONCE,
                                 (void *)(uintptr_t)0x00484230u, 0x28u);
            G_U32(0x004847A0u) = (uint32_t)hr;
            if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
        }
        G_U32(0x0048483Cu) |= 1u;
    } else if (pending == 2u) {
        reimpl_Net_RequestMissingTicks();
        if (reimpl_Net_StorePeerTickAndCheckReady(NULL) != 0u) {
            G_U32(0x0048483Cu) |= 2u;
        }
    } else if (pending != 0u) {
        return 1u;
    }
    return 0u;
}
AB_WRAP_R1(0x00430980u, Netplay_PollPackets, uint32_t, uint32_t)

/* @phase P3 @va 0x00430DC0 Net_SendReceiveAllBarrier (SndRcvAll) */
static uint32_t __cdecl reimpl_Net_SendReceiveAllBarrier(
    uint8_t ready_flag, uint8_t ack_type, void *send_buf, uint32_t send_len, int32_t *out_retries)
{
    void *dp = G_PTR(0x0047A080u);
    if (!dp) return 2u;
    fn_dp_send_t dp_send = (fn_dp_send_t)COM_VTBL(dp)[0x5C / 4];
    fn_dp_receive_t dp_recv = (fn_dp_receive_t)COM_VTBL(dp)[0x54 / 4];
    NetPlayerSlot *slots = (NetPlayerSlot *)(uintptr_t)0x00484840u;

    uint32_t local_slot = G_U32(0x0048427Cu);
    if (local_slot < 10u) slots[local_slot].dwFlags |= (uint32_t)ready_flag;

    HRESULT hr = dp_send(dp, G_U32(0x0047A084u), SH_DPID_ALLPLAYERS, SH_DPSEND_TRYONCE, send_buf, send_len);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);

    *out_retries = 0;
    uint8_t rx[0x16C];
    int32_t remaining = 0;

    for (;;) {
        remaining = G_I32(0x00484804u) - 1;
        while (remaining > 0) {
            if (reimpl_DPlay_WaitForMessage(1000) != 0u) break;
            uint32_t id_from = 0;
            uint32_t id_to = G_U32(0x0047A084u);
            uint32_t sz = 0x16Cu;
            hr = dp_recv(dp, &id_from, &id_to, SH_DPRECEIVE_TOPLAYER, rx, &sz);
            G_U32(0x004847A0u) = (uint32_t)hr;
            if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);

            if (rx[0] == ack_type) remaining--;

            if (id_from == SH_DPID_SYSMSG) {
                uint32_t sys_type = *(const uint32_t *)rx;
                if (sys_type == SH_DPMSG_DELETEPLAYER) {
                    G_U32(0x00484804u) = G_U32(0x00484804u) - 1u;
                } else {
                    hl_log("dplay: SndRcvAll unexpected sys msg %u", (unsigned)sys_type);
                    exit(0x1006);
                }
            } else {
                int32_t s = (int8_t)rx[1];
                if (s >= 0 && s < 10) {
                    switch (rx[0]) {
                    case 3: slots[s].dwFlags |= 0x10u; break;
                    case 5: slots[s].dwFlags |= 0x04u; break;
                    case 7: slots[s].dwFlags |= 0x08u; break;
                    case 9: slots[s].dwFlags |= 0x20u; break;
                    case 1: case 11: case 12: break;
                    default:
                        hl_log("dplay: SndRcvAll unknown msg type %u", (unsigned)rx[0]);
                        break;
                    }
                }
            }
        }

        remaining = G_I32(0x00484804u);
        G_U32(0x00484804u) = 0u;
        for (int i = 0; i < 10; ++i) {
            if ((slots[i].dwFlags & 0x40u) != 0u) {
                G_U32(0x00484804u) = G_U32(0x00484804u) + 1u;
                if ((slots[i].dwFlags & (uint32_t)ready_flag) != 0u) {
                    remaining--;
                } else {
                    hr = dp_send(dp, G_U32(0x0047A084u), slots[i].dpId, SH_DPSEND_TRYONCE, send_buf, send_len);
                    G_U32(0x004847A0u) = (uint32_t)hr;
                    if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);
                }
            }
        }
        if (remaining <= 0) return 0u;
        (*out_retries)++;
        if (*out_retries >= 10000) return 2u;
    }
}
AB_WRAP_R5(0x00430DC0u, Net_SendReceiveAllBarrier, uint32_t, uint8_t, uint8_t, void *, uint32_t, int32_t *)

/* @phase P3 @va 0x00431020 Netplay_SyncTurn (DPlay_MandatoryComsWait) */
static uint32_t __cdecl reimpl_Netplay_SyncTurn(uint32_t req_mask, int32_t max_retries) {
    uint32_t local_slot = G_U32(0x0048427Cu);
    if (local_slot < 10u && (G_U32(0x0048485Cu + local_slot * 36u) & 2u) != 0u) {
        G_U32(0x0048483Cu) |= 2u;
    }
    int32_t tries = 0;
    while (((~G_U32(0x0048483Cu)) & req_mask) != 0u && tries < max_retries) {
        tries++;
        if (reimpl_Netplay_PollPackets(req_mask) != 0u) {
            hl_log("dplay: MandatoryComs error");
            return 1u;
        }
        if (((~G_U32(0x0048483Cu)) & req_mask) != 0u) {
            reimpl_DPlay_WaitForMessage(600);
        }
    }
    if (((~G_U32(0x0048483Cu)) & req_mask) != 0u && tries >= max_retries) {
        return 2u;
    }
    return 0u;
}
AB_WRAP_R2(0x00431020u, Netplay_SyncTurn, uint32_t, uint32_t, int32_t)

/* @phase P3 @va 0x004310C0 Netplay_AdvanceTurn (DPlay_BeginTickSync) */
static void __cdecl reimpl_Netplay_AdvanceTurn(uint32_t turn) {
    memcpy((void *)(uintptr_t)0x00484810u, (const void *)(uintptr_t)0x00484230u, 40u);
    G_U32(0x0048483Cu) = 0u;
    G_U32(0x00484800u) = turn;
    G_U32(0x00484234u) = turn;
    for (uint32_t va = 0x0048485Cu; va < 0x004849C4u; va += 36u) {
        G_U32(va) &= ~1u;
    }
}
AB_WRAP_V1(0x004310C0u, Netplay_AdvanceTurn, uint32_t)

/* @phase P3 @va 0x00431A50 DPlay_HostLaunchMission */
static uint32_t __cdecl reimpl_DPlay_HostLaunchMission(void) {
    G_U32(0x00484804u) = 0u;
    const NetEnumPlayerRec *recs = (const NetEnumPlayerRec *)(uintptr_t)0x00484340u;
    const NetPlayerSlot *slots = (const NetPlayerSlot *)(uintptr_t)0x00484840u;
    for (int i = 0; i < 10 && recs[i].dpId != 0u; ++i) {
        if (reimpl_DPlay_FindPlayerSlotById(recs[i].dpId, slots) < 10u) {
            G_U32(0x00484804u) = G_U32(0x00484804u) + 1u;
        }
    }
    if (G_I32(0x00484804u) <= 1) return G_U32(0x00484804u);

    void *dp = G_PTR(0x0047A080u);
    if (!dp) return 0u;
    fn_dp_enable_new_t dp_en = (fn_dp_enable_new_t)COM_VTBL(dp)[0x28 / 4];
    HRESULT hr = dp_en(dp, FALSE);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);

    uint8_t tx[0x16C];
    memset(tx, 0, sizeof(tx));
    tx[0] = 2u;
    tx[1] = G_U8(0x0048427Cu);
    G_U8(0x00484231u) = tx[1];
    memcpy(tx + 4, slots, sizeof(NetPlayerSlot) * 10u);

    int32_t retries = 0;
    if (reimpl_Net_SendReceiveAllBarrier(0x10u, 3u, tx, 0x16Cu, &retries) != 0u) {
        return 0u;
    }
    hl_log("dplay: HostLaunchMission complete (players=%u)", (unsigned)G_U32(0x00484804u));
    return G_U32(0x00484804u);
}
AB_WRAP_R0(0x00431A50u, DPlay_HostLaunchMission, uint32_t)

/* @phase P3 @va 0x00431B30 Netplay_HandshakeStart (DPlay_CalibrateNetworkLatency) */
static uint32_t __cdecl reimpl_Netplay_HandshakeStart(void) {
    void *dp = G_PTR(0x0047A080u);
    if (!dp) return 1u;
    fn_dp_enable_new_t dp_en = (fn_dp_enable_new_t)COM_VTBL(dp)[0x28 / 4];
    fn_dp_receive_t dp_recv = (fn_dp_receive_t)COM_VTBL(dp)[0x54 / 4];
    fn_dp_send_t dp_send = (fn_dp_send_t)COM_VTBL(dp)[0x5C / 4];

    HRESULT hr = dp_en(dp, FALSE);
    G_U32(0x004847A0u) = (uint32_t)hr;
    if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);

    uint8_t tx[0x16C];
    memset(tx, 0x55, sizeof(tx));
    tx[1] = G_U8(0x0048427Cu);

    if (G_U32(0x0047A088u) == G_U32(0x0047A084u)) {
        /* HOST calibration sequence: 4/5 barrier -> 6/7 500ms echo burst -> 8/9 rate broadcast */
        int32_t retries = 0;
        tx[0] = 4u;
        if (reimpl_Net_SendReceiveAllBarrier(0x04u, 5u, tx, 2u, &retries) != 0u) {
            hl_log("dplay: calibrate phase 1 (4/5) failed");
            return 1u;
        }

        int attempt = 0;
        for (; attempt < 10000; ++attempt) {
            uint32_t bursts = 0;
            tx[0] = 6u;
            DWORD t0 = GetTickCount();
            do {
                if (reimpl_Net_SendReceiveAllBarrier(0x08u, 7u, tx, 0x16Cu, &retries) != 0u) {
                    hl_log("dplay: calibrate phase 2 (6/7) failed");
                    return 1u;
                }
                bursts++;
            } while ((int32_t)(GetTickCount() - t0) < 500 && retries < 1);
            uint32_t elapsed = (uint32_t)(GetTickCount() - t0);
            /* 64-bit intermediate + non-zero divisor prevents 32-bit loopback overflow. */
            G_U32(0x00484808u) = (uint32_t)(((uint64_t)bursts * 728000ull) / (elapsed ? elapsed : 1u));
            for (uint32_t va = 0x0048485Cu; va < 0x004849C4u; va += 36u) {
                G_U32(va) &= ~8u;
            }
            if (retries < 1) break;
        }
        if (retries >= 1 && attempt >= 10000) return 1u;

        tx[0] = 8u;
        *(uint32_t *)(tx + 4) = G_U32(0x00484808u);
        if (reimpl_Net_SendReceiveAllBarrier(0x20u, 9u, tx, 8u, &retries) != 0u) {
            hl_log("dplay: calibrate phase 3 (8/9) failed");
            return 1u;
        }
        hl_log("dplay: CalibrateNetworkLatency(host) -> OK (rate=%u B/s)", (unsigned)G_U32(0x00484808u));
        return 0u;
    }

    /* CLIENT calibration responder loop */
    uint8_t rx[0x16C];
    for (;;) {
        if (reimpl_DPlay_WaitForMessage(10000) != 0u) {
            hl_log("dplay: CalibrateNetworkLatency(client) timed out");
            return 2u;
        }
        uint32_t id_from = 0;
        uint32_t id_to = G_U32(0x0047A084u);
        uint32_t sz = 0x16Cu;
        hr = dp_recv(dp, &id_from, &id_to, SH_DPRECEIVE_TOPLAYER, rx, &sz);
        G_U32(0x004847A0u) = (uint32_t)hr;
        if (hr != SH_DP_OK) reimpl_DPlay_LogError(hr);

        if (id_from == SH_DPID_SYSMSG) {
            uint32_t sys_type = *(const uint32_t *)rx;
            if (sys_type == SH_DPMSG_DELETEPLAYER) {
                G_U32(0x00484804u) = G_U32(0x00484804u) - 1u;
            } else {
                hl_log("dplay: calibrate client unexpected sys msg %u", (unsigned)sys_type);
                return 2u;
            }
            continue;
        }
        if (id_from != G_U32(0x0047A088u)) {
            hl_log("dplay: calibrate client msg from unknown src %u", (unsigned)id_from);
            continue;
        }

        uint8_t mtype = rx[0];
        if (mtype == 2u) {
            tx[0] = 3u;
            dp_send(dp, G_U32(0x0047A084u), id_from, SH_DPSEND_TRYONCE, tx, 2u);
        } else if (mtype == 4u) {
            tx[0] = 5u;
            dp_send(dp, G_U32(0x0047A084u), id_from, SH_DPSEND_TRYONCE, tx, 2u);
        } else if (mtype == 6u) {
            memcpy(tx, rx, sizeof(tx));
            tx[0] = 7u;
            tx[1] = G_U8(0x0048427Cu);
            dp_send(dp, G_U32(0x0047A084u), id_from, SH_DPSEND_TRYONCE, tx, 0x16Cu);
        } else if (mtype == 8u) {
            G_U32(0x00484808u) = *(const uint32_t *)(rx + 4);
            tx[0] = 9u;
            dp_send(dp, G_U32(0x0047A084u), id_from, SH_DPSEND_TRYONCE, tx, 2u);
            hl_log("dplay: CalibrateNetworkLatency(client) -> OK (rate=%u B/s)", (unsigned)G_U32(0x00484808u));
            return 0u;
        }
    }
}
AB_WRAP_R0(0x00431B30u, Netplay_HandshakeStart, uint32_t)

/* =========================================================================
 * Lobby UI, Slot Selection & Session Enumeration (0x00406C20..0x0040764F)
 * ========================================================================= */

/* @phase P3 @va 0x00406C20 Netplay_InitLobbyUI */
static void __cdecl reimpl_Netplay_InitLobbyUI(void) {
    static const uint32_t k_cels[4] = { 0x004A3670u, 0x004A3660u, 0x004A3678u, 0x004A3680u };
    static const uint32_t k_pals[4] = { 0x0045FDA0u, 0x0045FDD0u, 0x0045FDC0u, 0x0045FDC0u };
    for (int i = 0; i < 4; i++) {
        int32_t *cel = (int32_t *)G_PTR(k_cels[i]);
        CALL_SCRDESC_CLIP(cel, 0x118 - cel[14], 0);
        CALL_CEL_SETPAL(cel, (const void *)(uintptr_t)k_pals[i]);
    }
    int32_t *wait_cel = (int32_t *)G_PTR(0x004A367Cu);
    CALL_SCRDESC_CLIP(wait_cel, (int32_t)((0x140u - (uint32_t)wait_cel[14]) >> 1),
                      0x78 - (int32_t)((uint32_t)wait_cel[17] >> 1));
    CALL_CEL_SETPAL(wait_cel, (const void *)(uintptr_t)0x0045FDA0u);
    G_SET_PTR(0x004A49B8u, wait_cel);

    int32_t *row_cel = (int32_t *)G_PTR(0x00483E90u);
    row_cel[21] = 0;
    uint8_t *pal_map = (uint8_t *)(uintptr_t)row_cel[8];
    pal_map[2] = 0x87u;
    pal_map[3] = 0x87u;
    CALL_SCRDESC_INIT(row_cel, 0x20, row_cel[17], 0);

    uint32_t *slots = (uint32_t *)(uintptr_t)0x004A4D90u;
    for (int i = 0; i < 11; i++) {
        slots[i] = (uint32_t)(uintptr_t)CALL_MENU_ALLOC_SLOT(G_PTR(0x004A3434u), 0, 0, 0);
        CALL_SCRDESC_CLIP(row_cel, 0x14, 0);
        memcpy((void *)(uintptr_t)(0x004A45F0u + (uint32_t)i * 0x58u), row_cel, 0x58u);
        CALL_SCRDESC_CLIP(row_cel, 0x3C, 0);
        memcpy((void *)(uintptr_t)(0x004A49C0u + (uint32_t)i * 0x58u), row_cel, 0x58u);
    }
    G_I32(0x004A4DC4u) = row_cel[9];
}
AB_WRAP_V0(0x00406C20u, Netplay_InitLobbyUI)

/* @phase P3 @va 0x00407320 NetLobby_IsSlotFree */
static uint8_t __cdecl reimpl_NetLobby_IsSlotFree(int32_t slot_idx) {
    if (slot_idx < 0 || slot_idx >= 10) return 0u;
    return ((G_U32(0x0048485Cu + (uint32_t)slot_idx * 36u) & 0x40u) == 0u) ? 1u : 0u;
}
AB_WRAP_R1(0x00407320u, NetLobby_IsSlotFree, uint8_t, int32_t)

/* @phase P3 @va 0x004073E0 NetLobby_FormatSlotRow */
static void __cdecl reimpl_NetLobby_FormatSlotRow(
    int32_t row_idx, uint32_t name_id, uint32_t wpn_r, uint32_t wpn_l,
    uint8_t is_mine, uint8_t is_free, uint8_t init_pos, uint8_t is_host_slot)
{
    uint8_t show_host = (G_U8(0x004A4E00u) != 0) ? is_host_slot : 0u;
    uint32_t *cels = (uint32_t *)(uintptr_t)0x004A3440u;
    uint32_t *menu_slots = (uint32_t *)(uintptr_t)0x004A4D90u;
    uint32_t *name_cel = (uint32_t *)(uintptr_t)cels[name_id];
    uint32_t *row_item = (uint32_t *)(uintptr_t)menu_slots[row_idx];
    row_item[1] = (uint32_t)(uintptr_t)name_cel;

    if (init_pos != 0) {
        CALL_CEL_SETPAL(name_cel, (const void *)(uintptr_t)0x0045FDA0u);
        CALL_SCRDESC_CLIP(name_cel, 0x14, 0);
    }

    uint32_t *w1 = (uint32_t *)(uintptr_t)(0x004A49C0u + (uint32_t)row_idx * 0x58u);
    uint32_t *w2 = (uint32_t *)(uintptr_t)(0x004A45F0u + (uint32_t)row_idx * 0x58u);
    const uint32_t *wpn_off = (const uint32_t *)(uintptr_t)0x0045B0D0u;
    uint32_t pix_base = G_U32(0x004A4DC4u);

    name_cel[21] = (uint32_t)(uintptr_t)w1;
    CALL_CEL_SETPIX(w1, wpn_off[wpn_r] + pix_base, 0);
    w1[21] = (uint32_t)(uintptr_t)w2;
    CALL_CEL_SETPIX(w2, wpn_off[wpn_l] + pix_base, 0);

    int32_t *status_cel = NULL;
    uint32_t status_pal = 0x0045FDA0u;
    if (is_free != 0) {
        status_cel = (int32_t *)G_PTR(0x004A3670u);
        status_pal = 0x0045FDA0u;
    } else if (is_mine != 0) {
        status_cel = (int32_t *)G_PTR(show_host ? 0x004A3680u : 0x004A3660u);
        status_pal = 0x0045FDD0u;
    } else {
        status_cel = (int32_t *)G_PTR(show_host ? 0x004A3680u : 0x004A3678u);
        status_pal = 0x0045FDC0u;
    }
    w2[21] = (uint32_t)(uintptr_t)status_cel;
    CALL_CEL_SETPAL(status_cel, (const void *)(uintptr_t)status_pal);
    if (init_pos != 0) {
        CALL_SCRDESC_CLIP(status_cel, 0x118 - status_cel[14], 0);
    }
}
static AbSlot *s_ab_NetLobby_FormatSlotRow;
static void __cdecl ab_NetLobby_FormatSlotRow(
    int32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
    uint8_t a5, uint8_t a6, uint8_t a7, uint8_t a8)
{
    reimpl_NetLobby_FormatSlotRow(a1, a2, a3, a4, a5, a6, a7, a8);
}

/* @phase P3 @va 0x00407340 NetLobby_BuildSlotList */
static int32_t __cdecl reimpl_NetLobby_BuildSlotList(int32_t selected_slot, uint8_t init_pos) {
    int32_t row_count = 1;
    int32_t *row_to_slot = (int32_t *)(uintptr_t)0x004A4DD4u;
    const NetPlayerSlot *slots = (const NetPlayerSlot *)(uintptr_t)0x00484840u;

    for (int32_t i = 0; i < 10; ++i) {
        const uint8_t *term = (const uint8_t *)(uintptr_t)(0x00472008u + (uint32_t)i * 0xB8u);
        if ((term[3] & 0x80u) != 0u) {
            uint8_t is_host_slot = (slots[i].szName[0] == 'S') ? 1u : 0u;
            uint8_t is_free = ((slots[i].dwFlags & 0x40u) == 0u) ? 1u : 0u;
            uint8_t is_mine = (i == selected_slot) ? 1u : 0u;
            uint32_t wpn_r = *(const uint32_t *)(term + 0x20);
            uint32_t wpn_l = *(const uint32_t *)(term + 0x24);
            uint32_t name_id = term[0x32];
            reimpl_NetLobby_FormatSlotRow(row_count, name_id, wpn_r, wpn_l,
                                          is_mine, is_free, init_pos, is_host_slot);
            row_to_slot[row_count - 1] = i;
            row_count++;
        }
    }
    return row_count;
}
AB_WRAP_R2(0x00407340u, NetLobby_BuildSlotList, int32_t, int32_t, uint8_t)

/* @phase P3 @va 0x00407280 NetLobby_MenuCallback */
static void __cdecl reimpl_NetLobby_MenuCallback(void) {
    CALL_DD_BLTFAST(G_PTR(0x0045F288u), G_PTR(0x0045F280u));
    reimpl_DPlay_EnumPlayers();
    int8_t st = (int8_t)reimpl_DPlay_PollLobby();
    if (st == 1) {
        G_I32(0x0049E7D8u) = (G_I32(0x004A4E04u) == -1) ? -2 : -4;
    } else if (st == 2) {
        G_I32(0x0049E7D8u) = -2;
    }

    int32_t cur_slot = G_I32(0x004A4E04u);
    int32_t want_slot = G_I32(0x004A4E08u);
    if (want_slot > -1) {
        reimpl_DPlay_ClaimTerminatorSlot(want_slot);
        cur_slot = reimpl_DPlay_GetLocalSlotIndex();
        if (cur_slot == G_I32(0x004A4E08u)) {
            G_I32(0x004A4E08u) = -1;
        }
    }
    G_I32(0x004A4E04u) = cur_slot;
    reimpl_NetLobby_BuildSlotList(cur_slot, 0u);
}
AB_WRAP_V0(0x00407280u, NetLobby_MenuCallback)

/* @phase P3 @va 0x00406DD0 Netplay_RunLobby (NetLobby_RunSession) */
static uint32_t __cdecl reimpl_Netplay_RunLobby(int32_t mission, char *is_host, char wait_for_host, int32_t initial_slot) {
    char player_name[24];
    memset(player_name, 0, sizeof(player_name));
    memcpy(player_name, "SPlayer", 8u);

    CALL_DD_BLTFAST(G_PTR(0x0045F288u), G_PTR(0x0045F27Cu));
    CALL_DDRAW_SYNC(1u);
    CALL_DD_BLTFAST(G_PTR(0x0045F288u), G_PTR(0x0045F27Cu));
    reimpl_Netplay_StopEnumThread();

    if (g_cfg.net_player_name[0] != '\0') {
        snprintf(player_name + 1, 19u, "%s", g_cfg.net_player_name);
    } else {
        const char *u = getenv("USERNAME");
        snprintf(player_name + 1, 19u, "%s", (u && u[0]) ? u : "Marine");
    }

    char sess_name[32];
    snprintf(sess_name, sizeof(sess_name), "%i", mission);
    G_U32(0x00484040u) = 10u;

    /* Ensure mission preload thread has finished loading the selected mission. */
    if (G_I32(0x004A3E00u) != mission) {
        if (G_I32(0x004A3E08u) != mission) {
            G_I32(0x004A3E08u) = mission;
            SetEvent((HANDLE)G_PTR(0x004A3E0Cu));
        }
        while (G_I32(0x004A3E00u) != mission) {
            Sleep(1);
        }
    }

    G_U8(0x004A4E00u) = (((const uint8_t *)(uintptr_t)0x0045FC8Au)[(uint32_t)mission * 4u] & 4u) ? 0u : 1u;

    /* Enumerate active sessions and look for an existing session matching mission. */
    NetSessionSlot *sess_tbl = (NetSessionSlot *)(uintptr_t)0x00484050u;
    reimpl_DPlay_EnumSessions(40u, sess_tbl);
    int32_t found_idx = 0;
    while (found_idx < 10) {
        if (sess_tbl[found_idx].dwSession != 0u &&
            (int32_t)strtol(sess_tbl[found_idx].szSessionName, NULL, 10) == mission) {
            break;
        }
        found_idx++;
    }

    if (*is_host != 0 && found_idx < 10) {
        /* If a session for this mission already exists on LAN/localhost, join it instead. */
        *is_host = 0;
    }

    if (*is_host != 0) {
        uint32_t diff = G_U32(0x004A308Cu);
        uint32_t flags = G_U32(0x004A2F74u);
        uint32_t seed = CALL_RAND_TRACKED(0);
        G_U32(0x004A4DBCu) = diff;
        G_U32(0x004A45E8u) = flags;
        G_U32(0x004A4DFCu) = seed;
        player_name[0] = 'S';
        reimpl_DPlay_HostSession(sess_name, player_name, diff, flags, seed);
        reimpl_DPlay_ClearPlayerTable();
    } else {
        if (found_idx >= 10) {
            if (wait_for_host == 0) return 0u;
            int32_t *wait_cel = (int32_t *)G_PTR(0x004A49B8u);
            CALL_SCRDESC_CLIP(wait_cel, (int32_t)((0x140u - (uint32_t)wait_cel[14]) >> 1),
                              0x78 - (int32_t)((uint32_t)wait_cel[17] >> 1));
            CALL_CEL_SETPAL(wait_cel, (const void *)(uintptr_t)0x0045FDA0u);
            while (found_idx >= 10) {
                uint32_t ddsd[27];
                CALL_DD_LOCK(G_PTR(0x0045F27Cu), ddsd);
                G_U32(0x0049CA20u) = ddsd[9];
                CALL_RASTER_SET_DESC((void *)(uintptr_t)0x0049CA20u);
                CALL_DRAW_CEL(G_PTR(0x004A49B8u), 2, 0);
                CALL_DD_UNLOCK(G_PTR(0x0045F27Cu), ddsd);
                CALL_DDRAW_SYNC(2u);
                if ((G_U8(0x004734B9u) & 2u) != 0u) return 0u;
                reimpl_DPlay_EnumSessions(40u, sess_tbl);
                found_idx = 0;
                while (found_idx < 10) {
                    if (sess_tbl[found_idx].dwSession != 0u &&
                        (int32_t)strtol(sess_tbl[found_idx].szSessionName, NULL, 10) == mission) {
                        break;
                    }
                    found_idx++;
                }
            }
        }
        player_name[0] = '-';
        if (reimpl_DPlay_JoinSession(found_idx, (uint32_t *)(uintptr_t)0x004A4DBCu,
                                     (uint32_t *)(uintptr_t)0x004A45E8u) == 0u) {
            return 0u;
        }
        G_U32(0x004A4DBCu) = sess_tbl[found_idx].dwUser1;
        G_U32(0x004A45E8u) = sess_tbl[found_idx].dwUser2;
        G_U32(0x004A4DFCu) = sess_tbl[found_idx].dwUser3;
    }

    G_I32(0x004A4E08u) = initial_slot;
    G_I32(0x004A4E04u) = -1;
    if (reimpl_DPlay_CreateLocalPlayer(player_name) == 0u) {
        reimpl_Netplay_CloseSession();
        return 0u;
    }

    reimpl_DPlay_EnumPlayers();
    reimpl_DPlay_PollLobby();

    /* Set mission title header cel into lobby row 0. */
    uint32_t title_cel_va = (mission < 0x2C)
        ? ((const uint32_t *)(uintptr_t)0x004A34ACu)[mission]
        : ((const uint32_t *)(uintptr_t)0x004A35E4u)[mission];
    uint32_t *row0 = (uint32_t *)G_PTR(0x004A4D90u);
    row0[1] = title_cel_va;
    *(uint32_t *)(uintptr_t)(title_cel_va + 0x54u) = 0u;
    CALL_CEL_SETPAL((void *)(uintptr_t)title_cel_va, (const void *)(uintptr_t)0x0045FDC0u);

    int32_t row_cnt = reimpl_NetLobby_BuildSlotList(G_I32(0x004A4E04u), 1u);
    int32_t cur_sel = (initial_slot > -1) ? (initial_slot + 1) : 1;
    const int32_t *row_to_slot = (const int32_t *)(uintptr_t)0x004A4DD0u; /* indexed by 1..row_cnt-1 */

    int running = 1;
    while (running) {
        cur_sel = CALL_RUN_MENU((uint32_t *)(uintptr_t)0x004A4D90u, row_cnt, 0, 0, 0u,
                                0x0045FDA0u, 0x0045FDD0u, 0, NULL,
                                reimpl_NetLobby_MenuCallback, 0x18u, 0, cur_sel);
        if (*is_host == 0) {
            if (cur_sel == -4) {
                running = 0;
                cur_sel = 1;
            } else if (cur_sel == -2) {
                running = 0;
                reimpl_Netplay_CloseSession();
            } else if (cur_sel >= 1 && cur_sel < row_cnt) {
                int32_t slot = row_to_slot[cur_sel];
                if (reimpl_NetLobby_IsSlotFree(slot) != 0u) {
                    G_I32(0x004A4E08u) = slot;
                }
            }
        } else {
            if (cur_sel == -2) {
                running = 0;
                reimpl_Netplay_CloseSession();
            } else if (cur_sel >= 1 && cur_sel < row_cnt) {
                int32_t slot = row_to_slot[cur_sel];
                if (G_I32(0x004A4E04u) == slot) {
                    uint32_t pcnt = reimpl_DPlay_HostLaunchMission();
                    G_U32(0x004A4DC0u) = pcnt;
                    if ((int32_t)pcnt > 1) running = 0;
                } else if (reimpl_NetLobby_IsSlotFree(slot) != 0u) {
                    G_I32(0x004A4E08u) = slot;
                }
            }
        }
    }

    G_U32(0x004A4DC0u) = reimpl_DPlay_CountOccupiedSlots();
    return (cur_sel >= 1) ? 1u : 0u;
}
AB_WRAP_R4(0x00406DD0u, Netplay_RunLobby, uint32_t, int32_t, char *, char, int32_t)

static int __cdecl cmp_sessions_by_mission(const void *a, const void *b) {
    const NetSessionSlot *sa = (const NetSessionSlot *)a;
    const NetSessionSlot *sb = (const NetSessionSlot *)b;
    long ma = strtol(sa->szSessionName, NULL, 10);
    long mb = strtol(sb->szSessionName, NULL, 10);
    const char *na = (const char *)(uintptr_t)(0x0045F2F0u + (uint32_t)ma * 0x18u);
    const char *nb = (const char *)(uintptr_t)(0x0045F2F0u + (uint32_t)mb * 0x18u);
    return strcmp(na, nb);
}

static DWORD WINAPI enum_sessions_thread_proc(LPVOID unused) {
    (void)unused;
    while (G_U8(0x0045B0CCu) != 0u) {
        NetSessionSlot *scratch = (NetSessionSlot *)(uintptr_t)0x004836C8u;
        int32_t n = reimpl_DPlay_EnumSessions(1000u, scratch);
        if (n > 1) {
            qsort(scratch, (size_t)n, sizeof(NetSessionSlot), cmp_sessions_by_mission);
        }
        if (G_U8(0x0045B0CCu) == 0u) break;
        memcpy((void *)(uintptr_t)0x00484050u, scratch, 0x1E0u);
    }
    G_SET_PTR(0x0045B0C8u, NULL);
    return 0;
}

/* @phase P3 @va 0x00407510 Netplay_StartEnumThread */
static uint32_t __cdecl reimpl_Netplay_StartEnumThread(void) {
    G_U8(0x0045B0CCu) = 1u;
    if (G_PTR(0x0045B0C8u) == NULL) {
        memset((void *)(uintptr_t)0x00484050u, 0, 0x1E0u);
        DWORD tid = 0;
        /* Use 1 MB stack reservation on x64 instead of retail 0x2710 (10 KB). */
        HANDLE h = CreateThread(NULL, 0x100000u, enum_sessions_thread_proc, NULL,
                                STACK_SIZE_PARAM_IS_A_RESERVATION, &tid);
        G_SET_PTR(0x0045B0C8u, h);
    }
    return 1u;
}
AB_WRAP_R0(0x00407510u, Netplay_StartEnumThread, uint32_t)

/* @phase P3 @va 0x00407560 Netplay_StopEnumThread */
static void __cdecl reimpl_Netplay_StopEnumThread(void) {
    G_U8(0x0045B0CCu) = 0u;
    HANDLE h = (HANDLE)G_PTR(0x0045B0C8u);
    while (G_PTR(0x0045B0C8u) != NULL) {
        Sleep(1);
    }
    if (h) CloseHandle(h);
}
AB_WRAP_V0(0x00407560u, Netplay_StopEnumThread)

/* =========================================================================
 * Join Network Mission Menu List Sync (0x00413A30..0x00413B4F)
 * ========================================================================= */

/* @phase P3 @va 0x00413A30 Netplay_CheckSessionListChanged */
static uint32_t __cdecl reimpl_Netplay_CheckSessionListChanged(int32_t lo, int32_t hi) {
    const NetSessionSlot *sess = (const NetSessionSlot *)(uintptr_t)0x00484050u;
    const int32_t *displayed = (const int32_t *)(uintptr_t)0x004A2C60u;
    int32_t idx = 0;
    for (int i = 0; i < 10; ++i) {
        if (sess[i].dwSession == 0u) break;
        int32_t mid = (int32_t)strtol(sess[i].szSessionName, NULL, 10);
        if (mid >= lo && mid <= hi) {
            if (displayed[idx] != mid) return 0u;
            idx++;
        }
    }
    return (displayed[idx] == 0) ? 1u : 0u;
}
AB_WRAP_R2(0x00413A30u, Netplay_CheckSessionListChanged, uint32_t, int32_t, int32_t)

/* @phase P3 @va 0x00413A90 Netplay_PopulateSessionMenu */
static void __cdecl reimpl_Netplay_PopulateSessionMenu(int32_t lo, int32_t hi) {
    G_U8(0x004A2D40u) = 1u;
    const NetSessionSlot *sess = (const NetSessionSlot *)(uintptr_t)0x00484050u;
    int32_t *out_ids = (int32_t *)(uintptr_t)0x004A2C60u;
    uint32_t *slots = (uint32_t *)(uintptr_t)0x0049EA50u;
    int32_t cnt = 0;

    for (int i = 0; i < 10; ++i) {
        if (sess[i].dwSession == 0u) break;
        int32_t mid = (int32_t)strtol(sess[i].szSessionName, NULL, 10);
        out_ids[cnt] = mid;
        if (mid >= lo && mid <= hi) {
            int32_t cel_idx = (mid < 0x2C) ? (mid + 0x1B) : (mid + 0x69);
            const uint8_t *name = (const uint8_t *)(uintptr_t)(0x0045F2F0u + (uint32_t)mid * 0x18u);
            CALL_MENU_SET_SLOT_LBL((uint32_t *)(uintptr_t)slots[cnt], name, cel_idx);
            cnt++;
        }
    }

    if (cnt == 0) {
        G_U8(0x004A2D40u) = 0u;
        out_ids[0] = 0;
        G_U8(0x004A2D00u) = 0x0Eu;
        CALL_MENU_SET_SLOT_LBL((uint32_t *)(uintptr_t)slots[0], (const uint8_t *)(uintptr_t)0x0045D490u, 0x8F);
        cnt = 1;
    }
    G_I32(0x004A2CF4u) = cnt;
    out_ids[cnt] = 0;
}
AB_WRAP_V2(0x00413A90u, Netplay_PopulateSessionMenu, int32_t, int32_t)

/* =========================================================================
 * In-Game Wait-Pause & Commander Transfer (0x00416110, 0x00416150, 0x00425650)
 * ========================================================================= */

/* @phase P3 @va 0x00416110 Netplay_EnterWaitPause */
static void __cdecl reimpl_Netplay_EnterWaitPause(void) {
    CALL_DD_BLIT_PRIM(G_PTR(0x0045F284u));
    G_I32(0x004A27ECu) = G_I32(0x0045D4C4u);
    G_I32(0x0045D4C4u) = 1;
    G_U8(0x0045D4D4u) = 0u;
    G_I32(0x0045D4CCu) = 5;
}
AB_WRAP_V0(0x00416110u, Netplay_EnterWaitPause)

/* @phase P3 @va 0x00416150 Netplay_TickWaitPause */
static void __cdecl reimpl_Netplay_TickWaitPause(void) {
    CALL_DD_BLTFAST(G_PTR(0x0045F284u), G_PTR(0x0045F280u));
    if ((G_U32(0x004734B8u) & 0x200u) != 0u) {
        CALL_INPUT_NOP();
        reimpl_Netplay_DestroyPlayer();
        reimpl_Netplay_CloseSession();
        G_U8(0x0045D4D4u) = 0u;
        CALL_MISSION_ABORT_UI();
        G_U32(0x0045D6E4u) = ((G_U8(0x004A2848u) & 8u) == 0u) ? 1u : 0x800u;
        return;
    }
    uint8_t *term = (uint8_t *)G_PTR(0x0047A9A4u);
    if (term && (term[2] & 0x80u) != 0u) G_I32(0x0045D4D8u) = 1;
    if (reimpl_Netplay_SyncTurn(3u, 1) == 0u) {
        G_I32(0x0045D4C4u) = G_I32(0x004A27ECu);
        G_U8(0x0045D4D4u) = 1u;
        G_U32(0x0047AF78u) = 0u;
        G_I32(0x0045D4CCu) = 0;
        return;
    }
    uint32_t desc[27];
    CALL_DD_LOCK(G_PTR(0x0045F280u), desc);
    G_U32(0x0049CA20u) = desc[9];
    CALL_RASTER_SET_DESC((void *)(uintptr_t)0x0049CA20u);
    CALL_DRAW_CEL(G_PTR(0x00483F8Cu), 2, 0);
    CALL_DD_UNLOCK(G_PTR(0x0045F280u), desc);
}
AB_WRAP_V0(0x00416150u, Netplay_TickWaitPause)

/* @phase P3 @va 0x00425650 Netplay_TransferLeaderOnDeath */
static void __cdecl reimpl_Netplay_TransferLeaderOnDeath(uint8_t *dead_term) {
    if (G_U8(0x0045D4D4u) == 0u) return;
    uint8_t *cand = NULL;
    for (int off = 0; off < 0x730; off += 0xB8) {
        uint8_t *t = (uint8_t *)(uintptr_t)(0x00472008u + (uint32_t)off);
        if (t != dead_term && (t[3] & 0x80u) != 0u && (*(uint32_t *)(t + 0x28) & 0x20u) != 0u) {
            cand = t;
        }
    }
    if (cand) {
        *(uint32_t *)(dead_term + 0x28) &= ~0x02000000u;
        *(uint32_t *)(cand + 0x28) |= 0x02000000u;
        if (cand == (uint8_t *)G_PTR(0x0047A9A4u)) G_I32(0x0045D4DCu) = 0;
        G_SET_PTR(0x00477EF8u, cand);
        G_SET_PTR(0x0047A9A8u, cand);
        if (dead_term == (uint8_t *)G_PTR(0x0047A9A4u)) G_I32(0x0045D4DCu) = 1;
    }
}
AB_WRAP_V1(0x00425650u, Netplay_TransferLeaderOnDeath, uint8_t *)

void reimpl_register_netplay_dplay(void) {
    AB_REG(0x00406C20u, Netplay_InitLobbyUI, 2);
    AB_REG(0x00406DD0u, Netplay_RunLobby, 2);
    AB_REG(0x00407280u, NetLobby_MenuCallback, 2);
    AB_REG(0x00407320u, NetLobby_IsSlotFree, 1);
    AB_REG(0x00407340u, NetLobby_BuildSlotList, 2);
    AB_REG(0x004073E0u, NetLobby_FormatSlotRow, 2);
    AB_REG(0x00407510u, Netplay_StartEnumThread, 2);
    AB_REG(0x00407560u, Netplay_StopEnumThread, 2);
    AB_REG(0x00413A30u, Netplay_CheckSessionListChanged, 2);
    AB_REG(0x00413A90u, Netplay_PopulateSessionMenu, 2);
    AB_REG(0x00416110u, Netplay_EnterWaitPause, 2);
    AB_REG(0x00416150u, Netplay_TickWaitPause, 2);
    AB_REG(0x00425650u, Netplay_TransferLeaderOnDeath, 2);
    AB_REG(0x00430980u, Netplay_PollPackets, 2);
    AB_REG(0x00430CA0u, Net_StorePeerTickAndCheckReady, 2);
    AB_REG(0x00430D40u, Net_RequestMissingTicks, 2);
    AB_REG(0x00430DC0u, Net_SendReceiveAllBarrier, 2);
    AB_REG(0x00431020u, Netplay_SyncTurn, 2);
    AB_REG(0x004310C0u, Netplay_AdvanceTurn, 2);
    AB_REG(0x00431170u, Netplay_InitProvider, 2);
    AB_REG(0x004311E0u, DPlay_HostSession, 2);
    AB_REG(0x004312F0u, DPlay_EnumSessions, 2);
    AB_REG(0x00431420u, DPlay_EnumPlayers, 2);
    AB_REG(0x00431510u, DPlay_SargeLobbyPoll, 2);
    AB_REG(0x00431760u, DPlay_TermLobbyPoll, 2);
    AB_REG(0x00431930u, DPlay_FindPlayerSlotById, 1);
    AB_REG(0x00431960u, DPlay_JoinSession, 2);
    AB_REG(0x00431A30u, DPlay_PollLobby, 2);
    AB_REG(0x00431A50u, DPlay_HostLaunchMission, 2);
    AB_REG(0x00431B30u, Netplay_HandshakeStart, 2);
    AB_REG(0x00431F30u, DPlay_ClaimTerminatorSlot, 2);
    AB_REG(0x00432020u, DPlay_CreateLocalPlayer, 2);
    AB_REG(0x00432080u, DPlay_ClearPlayerTable, 2);
    AB_REG(0x004320A0u, DPlay_LogError, 2);
    AB_REG(0x00432350u, Netplay_ResetState, 2);
    AB_REG(0x004323F0u, DPlay_WaitForMessage, 2);
    AB_REG(0x00432490u, Netplay_LeaveSession, 2);
    AB_REG(0x00432510u, Netplay_DestroyPlayer, 2);
    AB_REG(0x00432560u, Netplay_CloseSession, 2);
    AB_REG(0x00432590u, DPlay_GetLocalSlotIndex, 1);
    AB_REG(0x004325C0u, Netplay_GetMasterSlot, 1);
    AB_REG(0x004325F0u, DPlay_CountOccupiedSlots, 1);
}
