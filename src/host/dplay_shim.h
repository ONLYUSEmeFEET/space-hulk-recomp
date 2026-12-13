#ifndef SH_DPLAY_SHIM_H
#define SH_DPLAY_SHIM_H

#include <windows.h>
#include <stdint.h>

/* DirectPlay 1.0 HRESULTs checked by HULKW95.EXE (0x004320A0 et al.). */
#define SH_DP_OK                  ((HRESULT)0x00000000L)
#define SH_DPERR_GENERIC          ((HRESULT)0x80004005L)
#define SH_DPERR_UNSUPPORTED      ((HRESULT)0x80004001L)
#define SH_DPERR_INVALIDPARAMS    ((HRESULT)0x80070057L)
#define SH_DPERR_CANTADDPLAYER    ((HRESULT)0x88770028L)
#define SH_DPERR_CANTCREATEPLAYER ((HRESULT)0x8877003CL)
#define SH_DPERR_INVALIDOBJECT    ((HRESULT)0x88770082L)
#define SH_DPERR_INVALIDPLAYER    ((HRESULT)0x88770096L)
#define SH_DPERR_NOCONNECTION     ((HRESULT)0x887700AAL)
#define SH_DPERR_NOMESSAGES       ((HRESULT)0x887700BEL)
#define SH_DPERR_NOSESSIONS       ((HRESULT)0x887700C8L)
#define SH_DPERR_SESSIONLOST      ((HRESULT)0x887700D2L)
#define SH_DPERR_UNAVAILABLE      ((HRESULT)0x887700DCL)
#define SH_DPERR_USERCANCEL       ((HRESULT)0x88770118L)

/* DirectPlay 1.0 flags & IDs. */
#define SH_DPID_SYSMSG            0u
#define SH_DPID_ALLPLAYERS        0u

#define SH_DPOPEN_OPENSESSION     1u
#define SH_DPOPEN_CREATESESSION   2u

#define SH_DPENUMSESSIONS_AVAILABLE 2u
#define SH_DPESC_TIMEDOUT         1u

#define SH_DPRECEIVE_ALL          1u
#define SH_DPRECEIVE_TOPLAYER     2u
#define SH_DPRECEIVE_FROMPLAYER   4u
#define SH_DPRECEIVE_PEEK         8u

#define SH_DPSEND_GUARANTEE       1u
#define SH_DPSEND_HIGHPRIORITY    2u
#define SH_DPSEND_TRYONCE         4u

/* DirectPlay 1.0 system message types (idFrom == SH_DPID_SYSMSG). */
#define SH_DPMSG_ADDPLAYER        3u
#define SH_DPMSG_DELETEPLAYER     5u
#define SH_DPMSG_SESSIONLOST      0x31u

#pragma pack(push, 1)

/* 0x7C-byte DirectPlay 1.0 DPSESSIONDESC (verified against HULKW95.EXE 0x004311E0..0x004319E1). */
typedef struct SH_DPSESSIONDESC {
    uint32_t dwSize;            /* +0x00: 0x7C */
    uint8_t  guidSession[16];   /* +0x04: {92A53500-D245-11CE-891B-0000E8CCECA9} */
    uint32_t dwSession;         /* +0x14 */
    uint32_t dwMaxPlayers;      /* +0x18 */
    uint32_t dwCurrentPlayers;  /* +0x1C */
    uint32_t dwFlags;           /* +0x20 */
    char     szSessionName[32]; /* +0x24: decimal mission_id "%i" */
    char     szUserField[32];   /* +0x44: host friendly name */
    uint32_t dwReserved1;       /* +0x64 */
    char     szPassword[4];     /* +0x68 */
    uint32_t dwUser1;           /* +0x6C: host difficulty (0..255) */
    uint32_t dwUser2;           /* +0x70: mission flags */
    uint32_t dwUser3;           /* +0x74: shared RNG seed */
    uint32_t dwUser4;           /* +0x78 */
} SH_DPSESSIONDESC;

/* 0x1C-byte DirectPlay 1.0 DPCAPS (verified against HULKW95.EXE 0x004311A1). */
typedef struct SH_DPCAPS {
    uint32_t dwSize;            /* +0x00: 0x1C */
    uint32_t dwFlags;           /* +0x04 */
    uint32_t dwMaxBufferSize;   /* +0x08 */
    uint32_t dwMaxQueueSize;    /* +0x0C */
    uint32_t dwMaxPlayers;      /* +0x10 */
    uint32_t dwHundredBaud;     /* +0x14 */
    uint32_t dwLatency;         /* +0x18 */
} SH_DPCAPS;

typedef struct SH_DPMSG_GENERIC_S {
    uint32_t dwType;
} SH_DPMSG_GENERIC_S;

typedef struct SH_DPMSG_DELETEPLAYER_S {
    uint32_t dwType;
    uint32_t dpId;
} SH_DPMSG_DELETEPLAYER_S;

#pragma pack(pop)

/* Callback prototypes (exact Win32 stdcall signatures). */
typedef BOOL (WINAPI *SH_LPDPENUMDPCALLBACK)(const uint8_t *lpGuid, char *lpName,
                                             DWORD dwMajor, DWORD dwMinor, void *lpContext);
typedef BOOL (WINAPI *SH_LPDPENUMSESSIONSCALLBACK)(const SH_DPSESSIONDESC *lpSDesc, void *lpContext,
                                                   DWORD *lpdwTimeOut, DWORD dwFlags);
typedef BOOL (WINAPI *SH_LPDPENUMPLAYERSCALLBACK)(uint32_t dpId, char *lpFriendlyName,
                                                  char *lpFormalName, DWORD dwFlags, void *lpContext);

/* Direct callable entry points (also exposed via g_shims_dplay[] ordinals #1 and #2). */
HRESULT WINAPI sh_DirectPlayCreate(void *guid, void **out, void *unk);
HRESULT WINAPI sh_DirectPlayEnumerate(void *callback, void *ctx);

/* Phase 5 MPv2 capability bits negotiated via SHDP_OP_PING / SHDP_OP_PONG (backward-compatible). */
#define SHDP_CAP_PING     0x0001u
#define SHDP_CAP_MIS_SYNC 0x0002u

typedef struct ShdpPeerSnapshot {
    uint32_t dpid;
    char     name[20];
    uint32_t rtt_ms;
    uint32_t caps;
    int      is_local;
} ShdpPeerSnapshot;

typedef struct ShdpNetSnapshot {
    int              active;
    int              is_host;
    int              session_lost;
    uint32_t         local_dpid;
    uint32_t         host_rtt_ms;
    uint32_t         host_caps;
    int              peer_count;
    ShdpPeerSnapshot peers[10];
} ShdpNetSnapshot;

/* Thread-safe read-only snapshot of active DirectPlay UDP session for HUD / F10 overlay. */
void dplay_get_net_snapshot(ShdpNetSnapshot *out);

/* Phase 5 MPv2 Custom/Cut Mission UDP Sync (74,796-byte .mis chunked transfer + SHA-256). */
int  dplay_host_offer_mission(const char *filename, const uint8_t sha256[32], const uint8_t *data, uint32_t size);
int  dplay_client_get_synced_mission(char *out_path, size_t out_sz);
void dplay_set_mp_cache_dir(const char *dir);

#endif /* SH_DPLAY_SHIM_H */
