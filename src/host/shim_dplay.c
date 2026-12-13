/*
 * shim_dplay.c - DirectPlay 1.0 COM shim backed by WinSock2 UDP (DPLAY.DLL ordinals #1 & #2).
 *
 * Implements the exact 10 IDirectPlay 1.0 COM methods called by HULKW95.EXE:
 *   Close(+0x10), CreatePlayer(+0x14), DestroyPlayer(+0x20), EnableNewPlayers(+0x28),
 *   EnumPlayers(+0x34), EnumSessions(+0x38), GetCaps(+0x3C), Open(+0x50),
 *   Receive(+0x54), Send(+0x5C).
 *
 * Architecture:
 *   - Host binds INADDR_ANY:<g_cfg.net_port> (default 23456) and relays star-topology UDP packets.
 *   - Clients bind INADDR_ANY:0 (ephemeral port), enabling same-PC testing and zero-config NAT traversal.
 *   - Discovery probes 255.255.255.255:<port>, 127.0.0.1:<port>, and optional g_cfg.net_connect_host.
 *   - Heartbeats (1.5 s) detect crashed peers (> 8 s silence) and synthesize retail DPMSG_DELETEPLAYER
 *     (type 5) or DPMSG_SESSIONLOST (type 0x31).
 *   - The IDirectPlay COM object is allocated via sh_low_malloc (< 4 GB) for x64 32-bit guest ptr safety.
 */
#include <winsock2.h>
#include <ws2tcpip.h>
#include <bcrypt.h>
#include <direct.h>

#include "host/dplay_shim.h"
#include "host/host_config.h"
#include "host/hostlog.h"
#include "host/low_alloc.h"
#include "host/shims.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SHDP_MAGIC            0x50444853u /* 'SHDP' */
#define SHDP_VERSION          1u
#define SHDP_MAX_PLAYERS      10
#define SHDP_MAX_DISCOVERED   16
#define SHDP_RX_QUEUE_CAP     256
#define SHDP_MAX_PAYLOAD      512
#define SHDP_HEARTBEAT_MS     1500u
#define SHDP_PING_MS          1000u
#define SHDP_TIMEOUT_MS       8000u

enum {
    SHDP_OP_ENUM_REQ   = 1,
    SHDP_OP_ENUM_RSP   = 2,
    SHDP_OP_JOIN_REQ   = 3,
    SHDP_OP_JOIN_RSP   = 4,
    SHDP_OP_PLAYER_ADD = 5,
    SHDP_OP_PLAYER_DEL = 6,
    SHDP_OP_PLAYER_DIR = 7,
    SHDP_OP_DATA       = 8,
    SHDP_OP_HEARTBEAT  = 9,
    /* Phase 5 MPv2 extension opcodes (ignored by vanilla v1 peers). */
    SHDP_OP_PING       = 0x20,
    SHDP_OP_PONG       = 0x21,
    SHDP_OP_CAP        = 0x22,
    SHDP_OP_MIS_OFFER  = 0x23,
    SHDP_OP_MIS_CHUNK  = 0x24,
    SHDP_OP_MIS_ACK    = 0x25
};

#define SHDP_MIS_SIZE        0x1242Cu /* 74,796 bytes */
#define SHDP_MIS_CHUNK_BYTES 448u
#define SHDP_MIS_CHUNK_COUNT ((SHDP_MIS_SIZE + SHDP_MIS_CHUNK_BYTES - 1u) / SHDP_MIS_CHUNK_BYTES) /* 167 */

#pragma pack(push, 1)
typedef struct ShdpHeader {
    uint32_t magic;
    uint8_t  version;
    uint8_t  op;
    uint16_t payload_len;
    uint32_t session_id;
    uint32_t src_dpid;
    uint32_t dst_dpid;
    uint32_t seq;
} ShdpHeader;

typedef struct ShdpPlayerWire {
    uint32_t dpid;
    uint32_t nonce;
    char     friendly[20];
    char     formal[20];
} ShdpPlayerWire;

typedef struct ShdpJoinRsp {
    uint32_t        status; /* 0 = OK, else DPERR */
    SH_DPSESSIONDESC sdesc;
} ShdpJoinRsp;

typedef struct ShdpPlayerAdd {
    uint32_t nonce;
    char     friendly[20];
    char     formal[20];
} ShdpPlayerAdd;

typedef struct ShdpPlayerDir {
    uint32_t       count;
    ShdpPlayerWire entries[SHDP_MAX_PLAYERS];
} ShdpPlayerDir;

typedef struct ShdpPingPayload {
    uint32_t send_ms;
    uint32_t caps;
} ShdpPingPayload;

typedef struct ShdpMisOffer {
    uint8_t  sha256[32];
    uint32_t total_size;
    char     filename[32];
} ShdpMisOffer;

typedef struct ShdpMisChunk {
    uint16_t chunk_idx;
    uint16_t chunk_len;
    uint8_t  data[SHDP_MIS_CHUNK_BYTES];
} ShdpMisChunk;

typedef struct ShdpMisAck {
    uint8_t  sha256[32];
    uint8_t  status;     /* 0 = NEED_CHUNK, 1 = COMPLETE_OK, 2 = HASH_FAIL */
    uint8_t  pad[3];
    uint16_t next_chunk;
} ShdpMisAck;
#pragma pack(pop)

typedef struct ShdpPeer {
    int                used;
    uint32_t           dpid;
    uint32_t           nonce;
    char               friendly[20];
    char               formal[20];
    struct sockaddr_in addr;
    DWORD              last_seen_ms;
    uint32_t           rtt_ms;
    uint32_t           caps;
} ShdpPeer;

typedef struct ShdpDiscovered {
    SH_DPSESSIONDESC   sdesc;
    struct sockaddr_in addr;
} ShdpDiscovered;

typedef struct ShdpRxMsg {
    uint32_t id_from;
    uint32_t id_to;
    uint32_t size;
    uint8_t  data[SHDP_MAX_PAYLOAD];
} ShdpRxMsg;

typedef struct ShDPlay {
    void             **vtbl;
    LONG               refcount;
    CRITICAL_SECTION   cs;

    SOCKET             sock;
    HANDLE             pump_thread;
    volatile LONG      pump_stop;

    int                session_open;
    int                is_host;
    int                enable_new_players;
    int                session_lost;
    SH_DPSESSIONDESC   sdesc;
    struct sockaddr_in host_addr;
    DWORD              host_last_seen_ms;
    DWORD              last_hb_sent_ms;
    DWORD              last_ping_sent_ms;
    uint32_t           host_rtt_ms;
    uint32_t           host_caps;
    uint32_t           local_dpid;
    uint32_t           local_nonce;
    uint32_t           next_dpid;
    uint32_t           tx_seq;

    ShdpPeer           peers[SHDP_MAX_PLAYERS];

    /* Client join / player-add handshake state. */
    int                join_ack;
    uint32_t           join_status;
    SH_DPSESSIONDESC   join_sdesc;

    /* Discovered sessions from EnumSessions. */
    int                disc_count;
    ShdpDiscovered     disc[SHDP_MAX_DISCOVERED];

    /* Incoming message ring queue for IDirectPlay::Receive. */
    ShdpRxMsg          rxq[SHDP_RX_QUEUE_CAP];
    int                rx_head;
    int                rx_tail;
    int                rx_count;

    /* Phase 5 MPv2 Custom/Cut Mission UDP Sync state. */
    int                mis_host_active;
    ShdpMisOffer       mis_offer;
    uint8_t           *mis_host_buf;

    int                mis_rx_active;
    ShdpMisOffer       mis_rx_offer;
    uint8_t           *mis_rx_buf;
    uint8_t            mis_rx_got[SHDP_MIS_CHUNK_COUNT];
    uint16_t           mis_rx_count;
    char               mis_synced_path[MAX_PATH];
} ShDPlay;

static int s_wsa_ready = 0;
static ShDPlay *volatile s_active_dp = NULL;
static char s_mp_cache_dir[MAX_PATH] = "";

static int shdp_sha256_buf(const uint8_t *buf, uint32_t len, uint8_t out_hash[32]) {
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE h = NULL;
    int rc = -1;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0 &&
        BCryptCreateHash(alg, &h, NULL, 0, NULL, 0, 0) == 0) {
        if (BCryptHashData(h, (PUCHAR)buf, (ULONG)len, 0) == 0 &&
            BCryptFinishHash(h, out_hash, 32, 0) == 0) {
            rc = 0;
        }
    }
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    return rc;
}

static void shdp_cache_path_for_hash(const uint8_t sha256[32], char *out, size_t out_sz) {
    char hex16[17];
    for (int i = 0; i < 8; ++i) sprintf(hex16 + i * 2, "%02x", sha256[i]);
    hex16[16] = '\0';
    if (s_mp_cache_dir[0]) {
        snprintf(out, out_sz, "%s\\%s.mis", s_mp_cache_dir, hex16);
    } else {
        snprintf(out, out_sz, "mp_cache_%s.mis", hex16);
    }
}

void dplay_set_mp_cache_dir(const char *dir) {
    if (!dir) return;
    snprintf(s_mp_cache_dir, sizeof(s_mp_cache_dir), "%s", dir);
}

int dplay_client_get_synced_mission(char *out_path, size_t out_sz) {
    if (!out_path || out_sz == 0) return 0;
    out_path[0] = '\0';
    ShDPlay *dp = s_active_dp;
    if (!dp) return 0;
    EnterCriticalSection(&dp->cs);
    int has = (dp->mis_synced_path[0] != '\0') ? 1 : 0;
    if (has) snprintf(out_path, out_sz, "%s", dp->mis_synced_path);
    LeaveCriticalSection(&dp->cs);
    return has;
}

static uint32_t local_mpv2_caps(void) {
#ifdef SH_ENHANCED
    return SHDP_CAP_PING | SHDP_CAP_MIS_SYNC;
#else
    return SHDP_CAP_PING;
#endif
}

void dplay_get_net_snapshot(ShdpNetSnapshot *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    ShDPlay *dp = s_active_dp;
    if (!dp) return;
    EnterCriticalSection(&dp->cs);
    if (dp->session_open) {
        out->active = 1;
        out->is_host = dp->is_host;
        out->session_lost = dp->session_lost;
        out->local_dpid = dp->local_dpid;
        out->host_rtt_ms = dp->host_rtt_ms;
        out->host_caps = dp->host_caps;
        int n = 0;
        for (int i = 0; i < SHDP_MAX_PLAYERS && n < 10; ++i) {
            if (!dp->peers[i].used) continue;
            ShdpPeerSnapshot *ps = &out->peers[n++];
            ps->dpid = dp->peers[i].dpid;
            snprintf(ps->name, sizeof(ps->name), "%s", dp->peers[i].friendly);
            ps->rtt_ms = dp->peers[i].rtt_ms;
            ps->caps = dp->peers[i].caps;
            ps->is_local = (dp->peers[i].dpid == dp->local_dpid) ? 1 : 0;
        }
        out->peer_count = n;
    }
    LeaveCriticalSection(&dp->cs);
}

static int ensure_wsa(void) {
    if (s_wsa_ready) return 1;
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        hl_log("dplay: WSAStartup failed (%d)", WSAGetLastError());
        return 0;
    }
    s_wsa_ready = 1;
    return 1;
}

static int addr_equal(const struct sockaddr_in *a, const struct sockaddr_in *b) {
    return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port;
}

/* Caller must hold dp->cs. */
static void rxq_push_locked(ShDPlay *dp, uint32_t id_from, uint32_t id_to, const void *data, uint32_t size) {
    if (size > SHDP_MAX_PAYLOAD) size = SHDP_MAX_PAYLOAD;
    if (dp->rx_count >= SHDP_RX_QUEUE_CAP) {
        /* Drop oldest message to stay bounded. */
        dp->rx_head = (dp->rx_head + 1) % SHDP_RX_QUEUE_CAP;
        dp->rx_count--;
    }
    ShdpRxMsg *m = &dp->rxq[dp->rx_tail];
    m->id_from = id_from;
    m->id_to = id_to;
    m->size = size;
    if (size > 0 && data) memcpy(m->data, data, size);
    dp->rx_tail = (dp->rx_tail + 1) % SHDP_RX_QUEUE_CAP;
    dp->rx_count++;
}

static void rxq_push_sys_delete_locked(ShDPlay *dp, uint32_t dpid) {
    SH_DPMSG_DELETEPLAYER_S msg;
    msg.dwType = SH_DPMSG_DELETEPLAYER;
    msg.dpId = dpid;
    rxq_push_locked(dp, SH_DPID_SYSMSG, dp->local_dpid, &msg, (uint32_t)sizeof(msg));
}

static void rxq_push_sys_lost_locked(ShDPlay *dp) {
    SH_DPMSG_GENERIC_S msg;
    msg.dwType = SH_DPMSG_SESSIONLOST;
    rxq_push_locked(dp, SH_DPID_SYSMSG, dp->local_dpid, &msg, (uint32_t)sizeof(msg));
}

static int send_udp_raw(SOCKET s, const struct sockaddr_in *dst, uint8_t op,
                        uint32_t session_id, uint32_t src_dpid, uint32_t dst_dpid,
                        uint32_t seq, const void *payload, uint16_t payload_len) {
    if (s == INVALID_SOCKET || !dst) return -1;
    uint8_t buf[sizeof(ShdpHeader) + SHDP_MAX_PAYLOAD + 64];
    if (sizeof(ShdpHeader) + payload_len > sizeof(buf)) return -1;
    ShdpHeader hdr;
    hdr.magic = SHDP_MAGIC;
    hdr.version = SHDP_VERSION;
    hdr.op = op;
    hdr.payload_len = payload_len;
    hdr.session_id = session_id;
    hdr.src_dpid = src_dpid;
    hdr.dst_dpid = dst_dpid;
    hdr.seq = seq;
    memcpy(buf, &hdr, sizeof(hdr));
    if (payload_len > 0 && payload) memcpy(buf + sizeof(hdr), payload, payload_len);
    int n = sendto(s, (const char *)buf, (int)(sizeof(hdr) + payload_len), 0,
                   (const struct sockaddr *)dst, (int)sizeof(*dst));
    return (n >= 0) ? 0 : -1;
}

/* Host helper: broadcast full player directory to all connected remote peers. Caller holds dp->cs. */
static void host_broadcast_player_dir_locked(ShDPlay *dp) {
    ShdpPlayerDir dir;
    memset(&dir, 0, sizeof(dir));
    for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
        if (dp->peers[i].used && dp->peers[i].dpid != 0) {
            ShdpPlayerWire *w = &dir.entries[dir.count++];
            w->dpid = dp->peers[i].dpid;
            w->nonce = dp->peers[i].nonce;
            memcpy(w->friendly, dp->peers[i].friendly, sizeof(w->friendly));
            memcpy(w->formal, dp->peers[i].formal, sizeof(w->formal));
        }
    }
    dp->sdesc.dwCurrentPlayers = dir.count;
    uint16_t plen = (uint16_t)(sizeof(uint32_t) + dir.count * sizeof(ShdpPlayerWire));
    for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
        if (dp->peers[i].used && dp->peers[i].dpid != dp->local_dpid && dp->peers[i].addr.sin_port != 0) {
            send_udp_raw(dp->sock, &dp->peers[i].addr, SHDP_OP_PLAYER_DIR,
                         dp->sdesc.dwSession, dp->local_dpid, dp->peers[i].dpid,
                         ++dp->tx_seq, &dir, plen);
        }
    }
}

/* Host helper: remove peer at index idx and notify remaining peers. Caller holds dp->cs. */
static void host_remove_peer_locked(ShDPlay *dp, int idx, const char *reason) {
    uint32_t gone_dpid = dp->peers[idx].dpid;
    hl_log("dplay: host removing peer dpid=%u name='%s' (%s)",
           (unsigned)gone_dpid, dp->peers[idx].friendly, reason);
    memset(&dp->peers[idx], 0, sizeof(dp->peers[idx]));
    if (gone_dpid != 0) {
        rxq_push_sys_delete_locked(dp, gone_dpid);
        for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
            if (dp->peers[i].used && dp->peers[i].dpid != dp->local_dpid && dp->peers[i].addr.sin_port != 0) {
                send_udp_raw(dp->sock, &dp->peers[i].addr, SHDP_OP_PLAYER_DEL,
                             dp->sdesc.dwSession, SH_DPID_SYSMSG, dp->peers[i].dpid,
                             ++dp->tx_seq, &gone_dpid, (uint16_t)sizeof(gone_dpid));
            }
        }
        host_broadcast_player_dir_locked(dp);
    }
}

static void handle_udp_packet(ShDPlay *dp, const struct sockaddr_in *from, const uint8_t *buf, int len) {
    if (len < (int)sizeof(ShdpHeader)) return;
    ShdpHeader hdr;
    memcpy(&hdr, buf, sizeof(hdr));
    if (hdr.magic != SHDP_MAGIC || hdr.version != SHDP_VERSION) return;
    if ((int)(sizeof(ShdpHeader) + hdr.payload_len) > len) return;
    const uint8_t *payload = buf + sizeof(ShdpHeader);
    DWORD now = GetTickCount();

    EnterCriticalSection(&dp->cs);
    if (!dp->session_open) {
        LeaveCriticalSection(&dp->cs);
        return;
    }

    if (dp->is_host) {
        /* Update last_seen for any known remote peer matching addr or src_dpid. */
        for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
            if (dp->peers[i].used && dp->peers[i].dpid != dp->local_dpid) {
                if ((hdr.src_dpid != 0 && dp->peers[i].dpid == hdr.src_dpid) ||
                    (dp->peers[i].addr.sin_port != 0 && addr_equal(&dp->peers[i].addr, from))) {
                    dp->peers[i].last_seen_ms = now;
                    dp->peers[i].addr = *from;
                }
            }
        }

        switch (hdr.op) {
        case SHDP_OP_ENUM_REQ:
            if (dp->enable_new_players) {
                send_udp_raw(dp->sock, from, SHDP_OP_ENUM_RSP,
                             dp->sdesc.dwSession, dp->local_dpid, 0,
                             ++dp->tx_seq, &dp->sdesc, (uint16_t)sizeof(dp->sdesc));
            }
            break;

        case SHDP_OP_JOIN_REQ: {
            ShdpJoinRsp rsp;
            memset(&rsp, 0, sizeof(rsp));
            if (hdr.session_id != dp->sdesc.dwSession) {
                rsp.status = (uint32_t)SH_DPERR_NOSESSIONS;
            } else if (!dp->enable_new_players) {
                rsp.status = (uint32_t)SH_DPERR_CANTADDPLAYER;
            } else {
                rsp.status = (uint32_t)SH_DP_OK;
                rsp.sdesc = dp->sdesc;
            }
            send_udp_raw(dp->sock, from, SHDP_OP_JOIN_RSP,
                         dp->sdesc.dwSession, dp->local_dpid, 0,
                         ++dp->tx_seq, &rsp, (uint16_t)sizeof(rsp));
            break;
        }

        case SHDP_OP_PLAYER_ADD: {
            if (hdr.session_id != dp->sdesc.dwSession || hdr.payload_len < sizeof(ShdpPlayerAdd)) break;
            ShdpPlayerAdd req;
            memcpy(&req, payload, sizeof(req));
            req.friendly[19] = '\0';
            req.formal[19] = '\0';

            /* Check if this nonce/address already has a player slot (retransmit of PLAYER_ADD). */
            int slot = -1;
            for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                if (dp->peers[i].used && dp->peers[i].nonce == req.nonce && req.nonce != 0) {
                    slot = i;
                    dp->peers[i].addr = *from;
                    dp->peers[i].last_seen_ms = now;
                    break;
                }
            }
            if (slot < 0 && dp->enable_new_players) {
                for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                    if (!dp->peers[i].used) {
                        slot = i;
                        memset(&dp->peers[i], 0, sizeof(dp->peers[i]));
                        dp->peers[i].used = 1;
                        dp->peers[i].dpid = ++dp->next_dpid;
                        dp->peers[i].nonce = req.nonce;
                        memcpy(dp->peers[i].friendly, req.friendly, sizeof(dp->peers[i].friendly));
                        memcpy(dp->peers[i].formal, req.formal, sizeof(dp->peers[i].formal));
                        dp->peers[i].addr = *from;
                        dp->peers[i].last_seen_ms = now;
                        hl_log("dplay: host added player dpid=%u name='%s'",
                               (unsigned)dp->peers[i].dpid, dp->peers[i].friendly);
                        break;
                    }
                }
            }
            if (slot >= 0) {
                host_broadcast_player_dir_locked(dp);
            }
            break;
        }

        case SHDP_OP_PLAYER_DEL: {
            if (hdr.session_id != dp->sdesc.dwSession) break;
            uint32_t dpid = hdr.src_dpid;
            if (hdr.payload_len >= 4) memcpy(&dpid, payload, 4);
            for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                if (dp->peers[i].used && dp->peers[i].dpid == dpid && dpid != dp->local_dpid) {
                    host_remove_peer_locked(dp, i, "client left");
                    break;
                }
            }
            break;
        }

        case SHDP_OP_DATA: {
            if (hdr.session_id != dp->sdesc.dwSession) break;
            if (hdr.dst_dpid == SH_DPID_ALLPLAYERS || hdr.dst_dpid == dp->local_dpid) {
                rxq_push_locked(dp, hdr.src_dpid, dp->local_dpid, payload, hdr.payload_len);
            }
            /* Star-topology relay to other clients. */
            for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                if (!dp->peers[i].used || dp->peers[i].dpid == dp->local_dpid ||
                    dp->peers[i].dpid == hdr.src_dpid || dp->peers[i].addr.sin_port == 0) {
                    continue;
                }
                if (hdr.dst_dpid == SH_DPID_ALLPLAYERS || hdr.dst_dpid == dp->peers[i].dpid) {
                    send_udp_raw(dp->sock, &dp->peers[i].addr, SHDP_OP_DATA,
                                 dp->sdesc.dwSession, hdr.src_dpid, dp->peers[i].dpid,
                                 hdr.seq, payload, hdr.payload_len);
                }
            }
            break;
        }

        case SHDP_OP_HEARTBEAT:
            /* last_seen_ms already refreshed above. */
            break;

        case SHDP_OP_PING: {
            if (hdr.session_id != dp->sdesc.dwSession || hdr.payload_len < sizeof(ShdpPingPayload)) break;
            ShdpPingPayload pp;
            memcpy(&pp, payload, sizeof(pp));
            for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                if (dp->peers[i].used && addr_equal(&dp->peers[i].addr, from)) {
                    dp->peers[i].caps = pp.caps;
                    break;
                }
            }
            ShdpPingPayload rsp;
            rsp.send_ms = pp.send_ms;
            rsp.caps = local_mpv2_caps();
            send_udp_raw(dp->sock, from, SHDP_OP_PONG,
                         dp->sdesc.dwSession, dp->local_dpid, hdr.src_dpid,
                         ++dp->tx_seq, &rsp, (uint16_t)sizeof(rsp));
            break;
        }

        case SHDP_OP_PONG: {
            if (hdr.session_id != dp->sdesc.dwSession || hdr.payload_len < sizeof(ShdpPingPayload)) break;
            ShdpPingPayload pp;
            memcpy(&pp, payload, sizeof(pp));
            uint32_t rtt = (uint32_t)(now - (DWORD)pp.send_ms);
            if (rtt < 5000u) {
                for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                    if (dp->peers[i].used && addr_equal(&dp->peers[i].addr, from)) {
                        dp->peers[i].caps = pp.caps;
                        dp->peers[i].rtt_ms = (dp->peers[i].rtt_ms == 0u)
                            ? rtt : ((dp->peers[i].rtt_ms * 3u + rtt) / 4u);
                        break;
                    }
                }
            }
            break;
        }

        case SHDP_OP_MIS_ACK: {
            if (hdr.session_id != dp->sdesc.dwSession || hdr.payload_len < sizeof(ShdpMisAck)) break;
            if (!dp->mis_host_active || !dp->mis_host_buf) break;
            ShdpMisAck ack;
            memcpy(&ack, payload, sizeof(ack));
            if (memcmp(ack.sha256, dp->mis_offer.sha256, 32) != 0) break;
            if (ack.status == 1u) {
                hl_log("dplay: peer dpid=%u confirmed mission '%s' synced",
                       (unsigned)hdr.src_dpid, dp->mis_offer.filename);
            } else if (ack.status == 0u && ack.next_chunk < SHDP_MIS_CHUNK_COUNT) {
                /* Send a small burst of 4 chunks per ACK to keep UDP smooth & fast. */
                for (uint16_t b = 0; b < 4u && (uint32_t)(ack.next_chunk + b) < SHDP_MIS_CHUNK_COUNT; ++b) {
                    uint16_t ci = (uint16_t)(ack.next_chunk + b);
                    uint32_t off = (uint32_t)ci * SHDP_MIS_CHUNK_BYTES;
                    uint32_t rem = SHDP_MIS_SIZE - off;
                    uint16_t clen = (uint16_t)(rem > SHDP_MIS_CHUNK_BYTES ? SHDP_MIS_CHUNK_BYTES : rem);
                    ShdpMisChunk chk;
                    chk.chunk_idx = ci;
                    chk.chunk_len = clen;
                    memcpy(chk.data, dp->mis_host_buf + off, clen);
                    send_udp_raw(dp->sock, from, SHDP_OP_MIS_CHUNK,
                                 dp->sdesc.dwSession, dp->local_dpid, hdr.src_dpid,
                                 ++dp->tx_seq, &chk, (uint16_t)(4u + clen));
                }
            }
            break;
        }
        }
    } else {
        /* CLIENT */
        if (addr_equal(&dp->host_addr, from)) {
            dp->host_last_seen_ms = now;
        }

        switch (hdr.op) {
        case SHDP_OP_JOIN_RSP: {
            if (hdr.payload_len >= sizeof(ShdpJoinRsp)) {
                ShdpJoinRsp rsp;
                memcpy(&rsp, payload, sizeof(rsp));
                dp->join_status = rsp.status;
                dp->join_sdesc = rsp.sdesc;
                dp->join_ack = 1;
            }
            break;
        }

        case SHDP_OP_PLAYER_DIR: {
            if (hdr.session_id != dp->sdesc.dwSession || hdr.payload_len < sizeof(uint32_t)) break;
            uint32_t cnt = 0;
            memcpy(&cnt, payload, sizeof(cnt));
            if (cnt > SHDP_MAX_PLAYERS) cnt = SHDP_MAX_PLAYERS;
            if (hdr.payload_len < sizeof(uint32_t) + cnt * sizeof(ShdpPlayerWire)) break;
            const ShdpPlayerWire *entries = (const ShdpPlayerWire *)(payload + sizeof(uint32_t));
            memset(dp->peers, 0, sizeof(dp->peers));
            for (uint32_t i = 0; i < cnt; ++i) {
                dp->peers[i].used = 1;
                dp->peers[i].dpid = entries[i].dpid;
                dp->peers[i].nonce = entries[i].nonce;
                memcpy(dp->peers[i].friendly, entries[i].friendly, sizeof(dp->peers[i].friendly));
                memcpy(dp->peers[i].formal, entries[i].formal, sizeof(dp->peers[i].formal));
                dp->peers[i].last_seen_ms = now;
                if (dp->local_dpid == 0 && dp->local_nonce != 0 && entries[i].nonce == dp->local_nonce) {
                    dp->local_dpid = entries[i].dpid;
                    hl_log("dplay: client assigned local dpid=%u name='%s'",
                           (unsigned)dp->local_dpid, dp->peers[i].friendly);
                }
            }
            dp->sdesc.dwCurrentPlayers = cnt;
            break;
        }

        case SHDP_OP_PLAYER_DEL: {
            if (hdr.session_id != dp->sdesc.dwSession || hdr.payload_len < 4) break;
            uint32_t gone_dpid = 0;
            memcpy(&gone_dpid, payload, 4);
            for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                if (dp->peers[i].used && dp->peers[i].dpid == gone_dpid) {
                    memset(&dp->peers[i], 0, sizeof(dp->peers[i]));
                }
            }
            rxq_push_sys_delete_locked(dp, gone_dpid);
            break;
        }

        case SHDP_OP_DATA: {
            if (hdr.session_id != dp->sdesc.dwSession) break;
            rxq_push_locked(dp, hdr.src_dpid, dp->local_dpid, payload, hdr.payload_len);
            break;
        }

        case SHDP_OP_HEARTBEAT:
            break;

        case SHDP_OP_PING: {
            if (hdr.session_id != dp->sdesc.dwSession || hdr.payload_len < sizeof(ShdpPingPayload)) break;
            ShdpPingPayload pp;
            memcpy(&pp, payload, sizeof(pp));
            dp->host_caps = pp.caps;
            ShdpPingPayload rsp;
            rsp.send_ms = pp.send_ms;
            rsp.caps = local_mpv2_caps();
            send_udp_raw(dp->sock, from, SHDP_OP_PONG,
                         dp->sdesc.dwSession, dp->local_dpid, hdr.src_dpid,
                         ++dp->tx_seq, &rsp, (uint16_t)sizeof(rsp));
            break;
        }

        case SHDP_OP_PONG: {
            if (hdr.session_id != dp->sdesc.dwSession || hdr.payload_len < sizeof(ShdpPingPayload)) break;
            ShdpPingPayload pp;
            memcpy(&pp, payload, sizeof(pp));
            dp->host_caps = pp.caps;
            uint32_t rtt = (uint32_t)(now - (DWORD)pp.send_ms);
            if (rtt < 5000u) {
                dp->host_rtt_ms = (dp->host_rtt_ms == 0u)
                    ? rtt : ((dp->host_rtt_ms * 3u + rtt) / 4u);
            }
            break;
        }

        case SHDP_OP_MIS_OFFER: {
            if (hdr.session_id != dp->sdesc.dwSession || hdr.payload_len < sizeof(ShdpMisOffer)) break;
            ShdpMisOffer off;
            memcpy(&off, payload, sizeof(off));
            if (off.total_size != SHDP_MIS_SIZE) break;
            off.filename[sizeof(off.filename) - 1] = '\0';

            char cpath[MAX_PATH];
            shdp_cache_path_for_hash(off.sha256, cpath, sizeof(cpath));
            /* Check if already cached with matching SHA-256. */
            int cached_ok = 0;
            FILE *fp = fopen(cpath, "rb");
            if (fp) {
                uint8_t *tmp = (uint8_t *)malloc(SHDP_MIS_SIZE);
                if (tmp) {
                    if (fread(tmp, 1, SHDP_MIS_SIZE, fp) == SHDP_MIS_SIZE) {
                        uint8_t h[32];
                        if (shdp_sha256_buf(tmp, SHDP_MIS_SIZE, h) == 0 && memcmp(h, off.sha256, 32) == 0) {
                            cached_ok = 1;
                        }
                    }
                    free(tmp);
                }
                fclose(fp);
            }

            ShdpMisAck ack;
            memset(&ack, 0, sizeof(ack));
            memcpy(ack.sha256, off.sha256, 32);
            if (cached_ok) {
                snprintf(dp->mis_synced_path, sizeof(dp->mis_synced_path), "%s", cpath);
                dp->mis_rx_active = 0;
                ack.status = 1u;
                hl_log("dplay: mission '%s' already cached at %s", off.filename, cpath);
            } else {
                if (!dp->mis_rx_buf) dp->mis_rx_buf = (uint8_t *)malloc(SHDP_MIS_SIZE);
                if (dp->mis_rx_buf) {
                    dp->mis_rx_offer = off;
                    memset(dp->mis_rx_got, 0, sizeof(dp->mis_rx_got));
                    dp->mis_rx_count = 0;
                    dp->mis_rx_active = 1;
                    ack.status = 0u;
                    ack.next_chunk = 0u;
                    hl_log("dplay: requesting %u chunks for mission '%s'",
                           (unsigned)SHDP_MIS_CHUNK_COUNT, off.filename);
                } else {
                    ack.status = 2u;
                }
            }
            send_udp_raw(dp->sock, &dp->host_addr, SHDP_OP_MIS_ACK,
                         dp->sdesc.dwSession, dp->local_dpid, 1,
                         ++dp->tx_seq, &ack, (uint16_t)sizeof(ack));
            break;
        }

        case SHDP_OP_MIS_CHUNK: {
            if (hdr.session_id != dp->sdesc.dwSession || !dp->mis_rx_active || !dp->mis_rx_buf) break;
            if (hdr.payload_len < 4u) break;
            uint16_t ci = 0, clen = 0;
            memcpy(&ci, payload, 2);
            memcpy(&clen, payload + 2, 2);
            if (ci >= SHDP_MIS_CHUNK_COUNT || clen == 0 || clen > SHDP_MIS_CHUNK_BYTES) break;
            if (hdr.payload_len < (uint16_t)(4u + clen)) break;
            uint32_t off = (uint32_t)ci * SHDP_MIS_CHUNK_BYTES;
            if (off + clen > SHDP_MIS_SIZE) break;

            if (!dp->mis_rx_got[ci]) {
                memcpy(dp->mis_rx_buf + off, payload + 4, clen);
                dp->mis_rx_got[ci] = 1;
                dp->mis_rx_count++;
            }

            if (dp->mis_rx_count >= SHDP_MIS_CHUNK_COUNT) {
                uint8_t h[32];
                ShdpMisAck ack;
                memset(&ack, 0, sizeof(ack));
                memcpy(ack.sha256, dp->mis_rx_offer.sha256, 32);
                if (shdp_sha256_buf(dp->mis_rx_buf, SHDP_MIS_SIZE, h) == 0 &&
                    memcmp(h, dp->mis_rx_offer.sha256, 32) == 0) {
                    if (s_mp_cache_dir[0]) _mkdir(s_mp_cache_dir);
                    char cpath[MAX_PATH];
                    shdp_cache_path_for_hash(h, cpath, sizeof(cpath));
                    FILE *fp = fopen(cpath, "wb");
                    if (fp) {
                        fwrite(dp->mis_rx_buf, 1, SHDP_MIS_SIZE, fp);
                        fclose(fp);
                        snprintf(dp->mis_synced_path, sizeof(dp->mis_synced_path), "%s", cpath);
                        ack.status = 1u;
                        hl_log("dplay: synced & verified mission '%s' -> %s",
                               dp->mis_rx_offer.filename, cpath);
                    } else {
                        ack.status = 2u;
                    }
                } else {
                    ack.status = 2u;
                    hl_log("dplay: ERROR SHA-256 mismatch on synced mission '%s'",
                           dp->mis_rx_offer.filename);
                }
                dp->mis_rx_active = 0;
                send_udp_raw(dp->sock, &dp->host_addr, SHDP_OP_MIS_ACK,
                             dp->sdesc.dwSession, dp->local_dpid, 1,
                             ++dp->tx_seq, &ack, (uint16_t)sizeof(ack));
            } else {
                /* Find first missing chunk and request next burst every 4th chunk or end. */
                uint16_t next = 0;
                while (next < SHDP_MIS_CHUNK_COUNT && dp->mis_rx_got[next]) ++next;
                if ((dp->mis_rx_count & 3u) == 0u || next == SHDP_MIS_CHUNK_COUNT - 1u) {
                    ShdpMisAck ack;
                    memset(&ack, 0, sizeof(ack));
                    memcpy(ack.sha256, dp->mis_rx_offer.sha256, 32);
                    ack.status = 0u;
                    ack.next_chunk = next;
                    send_udp_raw(dp->sock, &dp->host_addr, SHDP_OP_MIS_ACK,
                                 dp->sdesc.dwSession, dp->local_dpid, 1,
                                 ++dp->tx_seq, &ack, (uint16_t)sizeof(ack));
                }
            }
            break;
        }
        }
    }

    LeaveCriticalSection(&dp->cs);
}

static DWORD WINAPI pump_thread_proc(LPVOID param) {
    ShDPlay *dp = (ShDPlay *)param;
    uint8_t buf[1500];

    while (!dp->pump_stop) {
        SOCKET s = dp->sock;
        if (s == INVALID_SOCKET) {
            Sleep(10);
            continue;
        }

        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(s, &rfds);
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 10000; /* 10 ms */

        int r = select(0, &rfds, NULL, NULL, &tv);
        if (r > 0 && FD_ISSET(s, &rfds)) {
            for (;;) {
                struct sockaddr_in from;
                int fromlen = (int)sizeof(from);
                int n = recvfrom(s, (char *)buf, (int)sizeof(buf), 0,
                                 (struct sockaddr *)&from, &fromlen);
                if (n <= 0) break;
                handle_udp_packet(dp, &from, buf, n);
            }
        }

        /* Periodic heartbeats and dead-peer timeout synthesis. */
        DWORD now = GetTickCount();
        EnterCriticalSection(&dp->cs);
        if (dp->session_open && dp->sock != INVALID_SOCKET) {
            if (now - dp->last_hb_sent_ms >= SHDP_HEARTBEAT_MS) {
                dp->last_hb_sent_ms = now;
                if (now - dp->last_ping_sent_ms >= SHDP_PING_MS) {
                dp->last_ping_sent_ms = now;
                ShdpPingPayload pp;
                pp.send_ms = (uint32_t)now;
                pp.caps = local_mpv2_caps();
                if (dp->is_host) {
                    for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                        if (dp->peers[i].used && dp->peers[i].dpid != dp->local_dpid &&
                            dp->peers[i].addr.sin_port != 0) {
                            send_udp_raw(dp->sock, &dp->peers[i].addr, SHDP_OP_PING,
                                         dp->sdesc.dwSession, dp->local_dpid, dp->peers[i].dpid,
                                         ++dp->tx_seq, &pp, (uint16_t)sizeof(pp));
                        }
                    }
                } else if (!dp->session_lost) {
                    send_udp_raw(dp->sock, &dp->host_addr, SHDP_OP_PING,
                                 dp->sdesc.dwSession, dp->local_dpid, 1,
                                 ++dp->tx_seq, &pp, (uint16_t)sizeof(pp));
                }
            }

            if (dp->is_host) {
                    for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                        if (dp->peers[i].used && dp->peers[i].dpid != dp->local_dpid &&
                            dp->peers[i].addr.sin_port != 0) {
                            send_udp_raw(dp->sock, &dp->peers[i].addr, SHDP_OP_HEARTBEAT,
                                         dp->sdesc.dwSession, dp->local_dpid, dp->peers[i].dpid,
                                         ++dp->tx_seq, NULL, 0);
                        }
                    }
                } else if (!dp->session_lost) {
                    send_udp_raw(dp->sock, &dp->host_addr, SHDP_OP_HEARTBEAT,
                                 dp->sdesc.dwSession, dp->local_dpid, 1,
                                 ++dp->tx_seq, NULL, 0);
                }
            }

            if (now - dp->last_ping_sent_ms >= SHDP_PING_MS) {
                dp->last_ping_sent_ms = now;
                ShdpPingPayload pp;
                pp.send_ms = (uint32_t)now;
                pp.caps = local_mpv2_caps();
                if (dp->is_host) {
                    for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                        if (dp->peers[i].used && dp->peers[i].dpid != dp->local_dpid &&
                            dp->peers[i].addr.sin_port != 0) {
                            send_udp_raw(dp->sock, &dp->peers[i].addr, SHDP_OP_PING,
                                         dp->sdesc.dwSession, dp->local_dpid, dp->peers[i].dpid,
                                         ++dp->tx_seq, &pp, (uint16_t)sizeof(pp));
                        }
                    }
                } else if (!dp->session_lost) {
                    send_udp_raw(dp->sock, &dp->host_addr, SHDP_OP_PING,
                                 dp->sdesc.dwSession, dp->local_dpid, 1,
                                 ++dp->tx_seq, &pp, (uint16_t)sizeof(pp));
                }
            }

            if (dp->is_host) {
                for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                    if (dp->peers[i].used && dp->peers[i].dpid != dp->local_dpid &&
                        dp->peers[i].last_seen_ms != 0 &&
                        (now - dp->peers[i].last_seen_ms) > SHDP_TIMEOUT_MS) {
                        host_remove_peer_locked(dp, i, "heartbeat timeout");
                    }
                }
            } else if (!dp->session_lost && dp->host_last_seen_ms != 0 &&
                       (now - dp->host_last_seen_ms) > SHDP_TIMEOUT_MS) {
                dp->session_lost = 1;
                hl_log("dplay: host heartbeat timeout (>%u ms) -> DPMSG_SESSIONLOST", SHDP_TIMEOUT_MS);
                rxq_push_sys_lost_locked(dp);
            }
        }
        LeaveCriticalSection(&dp->cs);
    }
    return 0;
}

static void stop_session_io(ShDPlay *dp) {
    dp->pump_stop = 1;
    if (dp->pump_thread) {
        WaitForSingleObject(dp->pump_thread, 2000);
        CloseHandle(dp->pump_thread);
        dp->pump_thread = NULL;
    }
    if (dp->sock != INVALID_SOCKET) {
        closesocket(dp->sock);
        dp->sock = INVALID_SOCKET;
    }
    dp->pump_stop = 0;
}

static int start_session_io(ShDPlay *dp, uint16_t bind_port, int is_host) {
    if (!ensure_wsa()) return -1;
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        hl_log("dplay: socket() failed (%d)", WSAGetLastError());
        return -1;
    }

    u_long nonblock = 1;
    ioctlsocket(s, FIONBIO, &nonblock);
    BOOL bcast = TRUE;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&bcast, sizeof(bcast));
    int rcvbuf = 262144;
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, (const char *)&rcvbuf, sizeof(rcvbuf));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(bind_port);
    if (bind(s, (const struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
        hl_log("dplay: bind(port=%u, host=%d) failed (%d)", (unsigned)bind_port, is_host, WSAGetLastError());
        closesocket(s);
        return -1;
    }

    dp->sock = s;
    dp->pump_stop = 0;
    dp->pump_thread = CreateThread(NULL, 0x100000u, pump_thread_proc, dp,
                                   STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (!dp->pump_thread) {
        closesocket(s);
        dp->sock = INVALID_SOCKET;
        return -1;
    }
    return 0;
}

/* =========================================================================
 * IDirectPlay 1.0 COM Methods
 * ========================================================================= */

static HRESULT WINAPI dp_QueryInterface(ShDPlay *self, const void *riid, void **ppv) {
    (void)riid;
    if (!ppv) return E_POINTER;
    *ppv = self;
    InterlockedIncrement(&self->refcount);
    return SH_DP_OK;
}

static ULONG WINAPI dp_AddRef(ShDPlay *self) {
    return (ULONG)InterlockedIncrement(&self->refcount);
}

static ULONG WINAPI dp_Release(ShDPlay *self) {
    LONG r = InterlockedDecrement(&self->refcount);
    if (r <= 0) {
        if (s_active_dp == self) s_active_dp = NULL;
        stop_session_io(self);
        free(self->mis_host_buf);
        free(self->mis_rx_buf);
        DeleteCriticalSection(&self->cs);
        sh_low_free(self);
        return 0;
    }
    return (ULONG)r;
}

int dplay_host_offer_mission(const char *filename, const uint8_t sha256[32], const uint8_t *data, uint32_t size) {
    if (!filename || !sha256 || !data || size != SHDP_MIS_SIZE) return -1;
    ShDPlay *dp = s_active_dp;
    if (!dp) return -1;
    EnterCriticalSection(&dp->cs);
    if (!dp->session_open || !dp->is_host || dp->sock == INVALID_SOCKET) {
        LeaveCriticalSection(&dp->cs);
        return -1;
    }
    if (!dp->mis_host_buf) dp->mis_host_buf = (uint8_t *)malloc(SHDP_MIS_SIZE);
    if (!dp->mis_host_buf) {
        LeaveCriticalSection(&dp->cs);
        return -1;
    }
    memcpy(dp->mis_host_buf, data, SHDP_MIS_SIZE);
    memset(&dp->mis_offer, 0, sizeof(dp->mis_offer));
    memcpy(dp->mis_offer.sha256, sha256, 32);
    dp->mis_offer.total_size = SHDP_MIS_SIZE;
    snprintf(dp->mis_offer.filename, sizeof(dp->mis_offer.filename), "%s", filename);
    dp->mis_host_active = 1;

    int sent = 0;
    for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
        if (dp->peers[i].used && dp->peers[i].dpid != dp->local_dpid &&
            dp->peers[i].addr.sin_port != 0 && (dp->peers[i].caps & SHDP_CAP_MIS_SYNC) != 0u) {
            send_udp_raw(dp->sock, &dp->peers[i].addr, SHDP_OP_MIS_OFFER,
                         dp->sdesc.dwSession, dp->local_dpid, dp->peers[i].dpid,
                         ++dp->tx_seq, &dp->mis_offer, (uint16_t)sizeof(dp->mis_offer));
            ++sent;
        }
    }
    LeaveCriticalSection(&dp->cs);
    hl_log("dplay: offered custom mission '%s' to %d MPv2 peer(s)", filename, sent);
    return sent;
}

static HRESULT WINAPI dp_StubNotImpl(void *self) {
    (void)self;
    return SH_DPERR_UNSUPPORTED;
}

/* Slot 4 (+0x10): IDirectPlay::Close */
static HRESULT WINAPI dp_Close(ShDPlay *self) {
    if (!self) return SH_DPERR_INVALIDOBJECT;
    EnterCriticalSection(&self->cs);
    int was_open = self->session_open;
    if (was_open && self->sock != INVALID_SOCKET && self->local_dpid != 0) {
        if (self->is_host) {
            for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                if (self->peers[i].used && self->peers[i].dpid != self->local_dpid &&
                    self->peers[i].addr.sin_port != 0) {
                    send_udp_raw(self->sock, &self->peers[i].addr, SHDP_OP_PLAYER_DEL,
                                 self->sdesc.dwSession, SH_DPID_SYSMSG, self->peers[i].dpid,
                                 ++self->tx_seq, &self->local_dpid, 4);
                }
            }
        } else {
            send_udp_raw(self->sock, &self->host_addr, SHDP_OP_PLAYER_DEL,
                         self->sdesc.dwSession, self->local_dpid, 1,
                         ++self->tx_seq, &self->local_dpid, 4);
        }
    }
    self->session_open = 0;
    self->local_dpid = 0;
    self->host_rtt_ms = 0;
    self->host_caps = 0;
    self->rx_head = self->rx_tail = self->rx_count = 0;
    memset(self->peers, 0, sizeof(self->peers));
    if (s_active_dp == self) s_active_dp = NULL;
    LeaveCriticalSection(&self->cs);

    stop_session_io(self);
    if (was_open) hl_log("dplay: Close() complete");
    return SH_DP_OK;
}

/* Slot 5 (+0x14): IDirectPlay::CreatePlayer */
static HRESULT WINAPI dp_CreatePlayer(ShDPlay *self, uint32_t *lpdpid, char *lpFriendly,
                                      char *lpFormal, HANDLE *lpEvent) {
    (void)lpEvent;
    if (!self || !lpdpid || !lpFriendly) return SH_DPERR_INVALIDPARAMS;

    EnterCriticalSection(&self->cs);
    if (!self->session_open) {
        LeaveCriticalSection(&self->cs);
        return SH_DPERR_NOCONNECTION;
    }

    if (self->is_host) {
        uint32_t dpid = 1u;
        self->local_dpid = dpid;
        self->next_dpid = 1u;
        memset(&self->peers[0], 0, sizeof(self->peers[0]));
        self->peers[0].used = 1;
        self->peers[0].dpid = dpid;
        self->peers[0].nonce = 1u;
        snprintf(self->peers[0].friendly, sizeof(self->peers[0].friendly), "%.19s", lpFriendly);
        snprintf(self->peers[0].formal, sizeof(self->peers[0].formal), "%.19s", lpFormal ? lpFormal : "");
        self->peers[0].last_seen_ms = GetTickCount();
        *lpdpid = dpid;
        host_broadcast_player_dir_locked(self);
        LeaveCriticalSection(&self->cs);
        hl_log("dplay: CreatePlayer(host) -> dpid=%u name='%s'", (unsigned)dpid, lpFriendly);
        return SH_DP_OK;
    }

    /* Client: request a DPID from Host via SHDP_OP_PLAYER_ADD and wait for SHDP_OP_PLAYER_DIR. */
    self->local_dpid = 0;
    self->local_nonce = ((uint32_t)GetTickCount() ^ ((uint32_t)GetCurrentProcessId() << 12) ^ 0xA5A55A5Au) | 1u;
    ShdpPlayerAdd req;
    memset(&req, 0, sizeof(req));
    req.nonce = self->local_nonce;
    snprintf(req.friendly, sizeof(req.friendly), "%.19s", lpFriendly);
    snprintf(req.formal, sizeof(req.formal), "%.19s", lpFormal ? lpFormal : "");
    uint32_t sess = self->sdesc.dwSession;
    struct sockaddr_in haddr = self->host_addr;
    LeaveCriticalSection(&self->cs);

    for (int attempt = 0; attempt < 20; ++attempt) {
        EnterCriticalSection(&self->cs);
        if (self->local_dpid != 0) {
            *lpdpid = self->local_dpid;
            LeaveCriticalSection(&self->cs);
            hl_log("dplay: CreatePlayer(client) -> dpid=%u name='%s'", (unsigned)*lpdpid, lpFriendly);
            return SH_DP_OK;
        }
        send_udp_raw(self->sock, &haddr, SHDP_OP_PLAYER_ADD, sess, 0, 1,
                     ++self->tx_seq, &req, (uint16_t)sizeof(req));
        LeaveCriticalSection(&self->cs);
        Sleep(75);
    }

    hl_log("dplay: CreatePlayer(client) timed out waiting for host");
    return SH_DPERR_CANTCREATEPLAYER;
}

/* Slot 8 (+0x20): IDirectPlay::DestroyPlayer */
static HRESULT WINAPI dp_DestroyPlayer(ShDPlay *self, uint32_t dpid) {
    if (!self) return SH_DPERR_INVALIDOBJECT;
    EnterCriticalSection(&self->cs);
    if (self->session_open && self->sock != INVALID_SOCKET && dpid != 0) {
        if (self->is_host) {
            for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
                if (self->peers[i].used && self->peers[i].dpid != dpid && self->peers[i].addr.sin_port != 0) {
                    send_udp_raw(self->sock, &self->peers[i].addr, SHDP_OP_PLAYER_DEL,
                                 self->sdesc.dwSession, SH_DPID_SYSMSG, self->peers[i].dpid,
                                 ++self->tx_seq, &dpid, 4);
                }
            }
        } else {
            send_udp_raw(self->sock, &self->host_addr, SHDP_OP_PLAYER_DEL,
                         self->sdesc.dwSession, dpid, 1, ++self->tx_seq, &dpid, 4);
        }
    }
    if (dpid == self->local_dpid) self->local_dpid = 0;
    for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
        if (self->peers[i].used && self->peers[i].dpid == dpid) {
            memset(&self->peers[i], 0, sizeof(self->peers[i]));
        }
    }
    LeaveCriticalSection(&self->cs);
    hl_log("dplay: DestroyPlayer(dpid=%u)", (unsigned)dpid);
    return SH_DP_OK;
}

/* Slot 10 (+0x28): IDirectPlay::EnableNewPlayers */
static HRESULT WINAPI dp_EnableNewPlayers(ShDPlay *self, BOOL bEnable) {
    if (!self) return SH_DPERR_INVALIDOBJECT;
    EnterCriticalSection(&self->cs);
    self->enable_new_players = bEnable ? 1 : 0;
    LeaveCriticalSection(&self->cs);
    return SH_DP_OK;
}

/* Slot 13 (+0x34): IDirectPlay::EnumPlayers */
static HRESULT WINAPI dp_EnumPlayers(ShDPlay *self, uint32_t dwSessionId,
                                     SH_LPDPENUMPLAYERSCALLBACK lpCb, void *lpCtx, DWORD dwFlags) {
    (void)dwSessionId; (void)dwFlags;
    if (!self || !lpCb) return SH_DPERR_INVALIDPARAMS;

    /* Snapshot peers under lock so callback runs unlocked. */
    ShdpPeer snap[SHDP_MAX_PLAYERS];
    int cnt = 0;
    EnterCriticalSection(&self->cs);
    for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
        if (self->peers[i].used && self->peers[i].dpid != 0) {
            snap[cnt++] = self->peers[i];
        }
    }
    LeaveCriticalSection(&self->cs);

    for (int i = 0; i < cnt; ++i) {
        if (!lpCb(snap[i].dpid, snap[i].friendly, snap[i].formal, 0, lpCtx)) break;
    }
    return SH_DP_OK;
}

static void add_probe_target(struct sockaddr_in *targets, int *count, int max_targets,
                             uint32_t ip_net_order, uint16_t port) {
    if (*count >= max_targets) return;
    for (int i = 0; i < *count; ++i) {
        if (targets[i].sin_addr.s_addr == ip_net_order && targets[i].sin_port == htons(port)) return;
    }
    memset(&targets[*count], 0, sizeof(targets[*count]));
    targets[*count].sin_family = AF_INET;
    targets[*count].sin_addr.s_addr = ip_net_order;
    targets[*count].sin_port = htons(port);
    (*count)++;
}

/* Slot 14 (+0x38): IDirectPlay::EnumSessions */
static HRESULT WINAPI dp_EnumSessions(ShDPlay *self, SH_DPSESSIONDESC *lpSDesc, DWORD dwTimeout,
                                      SH_LPDPENUMSESSIONSCALLBACK lpCb, void *lpCtx, DWORD dwFlags) {
    (void)dwFlags;
    if (!self || !lpSDesc || !lpCb) return SH_DPERR_INVALIDPARAMS;
    if (!ensure_wsa()) return SH_DPERR_UNAVAILABLE;

    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return SH_DPERR_UNAVAILABLE;
    BOOL bcast = TRUE;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&bcast, sizeof(bcast));
    u_long nonblock = 1;
    ioctlsocket(s, FIONBIO, &nonblock);

    struct sockaddr_in bind_addr;
    memset(&bind_addr, 0, sizeof(bind_addr));
    bind_addr.sin_family = AF_INET;
    bind_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    bind_addr.sin_port = 0;
    bind(s, (const struct sockaddr *)&bind_addr, sizeof(bind_addr));

    struct sockaddr_in targets[4];
    int n_targets = 0;
    uint16_t port = (uint16_t)(g_cfg.net_port > 0 ? g_cfg.net_port : 23456);
    add_probe_target(targets, &n_targets, 4, htonl(INADDR_LOOPBACK), port);
    add_probe_target(targets, &n_targets, 4, htonl(INADDR_BROADCAST), port);

    if (g_cfg.net_connect_host[0]) {
        uint16_t rport = (uint16_t)(g_cfg.net_connect_port > 0 ? g_cfg.net_connect_port : port);
        struct addrinfo hints, *res = NULL;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        if (getaddrinfo(g_cfg.net_connect_host, NULL, &hints, &res) == 0 && res) {
            const struct sockaddr_in *sin = (const struct sockaddr_in *)res->ai_addr;
            add_probe_target(targets, &n_targets, 4, sin->sin_addr.s_addr, rport);
            freeaddrinfo(res);
        }
    }

    for (int i = 0; i < n_targets; ++i) {
        send_udp_raw(s, &targets[i], SHDP_OP_ENUM_REQ, 0, 0, 0, 0, NULL, 0);
    }

    DWORD wait_ms = dwTimeout;
    if (wait_ms == 0 || wait_ms > 250u) wait_ms = 250u;
    if (wait_ms < 40u) wait_ms = 40u;

    ShdpDiscovered found[SHDP_MAX_DISCOVERED];
    int found_cnt = 0;
    DWORD t0 = GetTickCount();
    DWORD last_hit = 0;
    int reprobed = 0;

    for (;;) {
        DWORD elapsed = GetTickCount() - t0;
        if (elapsed >= wait_ms) break;
        if (found_cnt > 0 && (GetTickCount() - last_hit) >= 50u) break;
        if (!reprobed && elapsed >= 100u && found_cnt == 0) {
            reprobed = 1;
            for (int i = 0; i < n_targets; ++i) {
                send_udp_raw(s, &targets[i], SHDP_OP_ENUM_REQ, 0, 0, 0, 1, NULL, 0);
            }
        }

        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(s, &rfds);
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 15000;
        if (select(0, &rfds, NULL, NULL, &tv) > 0 && FD_ISSET(s, &rfds)) {
            uint8_t buf[512];
            struct sockaddr_in from;
            int fromlen = (int)sizeof(from);
            int n = recvfrom(s, (char *)buf, (int)sizeof(buf), 0, (struct sockaddr *)&from, &fromlen);
            if (n >= (int)(sizeof(ShdpHeader) + sizeof(SH_DPSESSIONDESC))) {
                ShdpHeader hdr;
                memcpy(&hdr, buf, sizeof(hdr));
                if (hdr.magic == SHDP_MAGIC && hdr.version == SHDP_VERSION && hdr.op == SHDP_OP_ENUM_RSP) {
                    SH_DPSESSIONDESC sd;
                    memcpy(&sd, buf + sizeof(ShdpHeader), sizeof(sd));
                    if (memcmp(sd.guidSession, lpSDesc->guidSession, 16) == 0 && sd.dwSession != 0) {
                        int dup = 0;
                        for (int k = 0; k < found_cnt; ++k) {
                            if (found[k].sdesc.dwSession == sd.dwSession) { dup = 1; break; }
                        }
                        if (!dup && found_cnt < SHDP_MAX_DISCOVERED) {
                            found[found_cnt].sdesc = sd;
                            found[found_cnt].addr = from;
                            found_cnt++;
                            last_hit = GetTickCount();
                        }
                    }
                }
            }
        }
    }
    closesocket(s);

    /* Save discovered endpoints so Open(OPENSESSION) can locate the host by dwSession. */
    EnterCriticalSection(&self->cs);
    self->disc_count = found_cnt;
    for (int i = 0; i < found_cnt; ++i) self->disc[i] = found[i];
    LeaveCriticalSection(&self->cs);

    DWORD cb_timeout = dwTimeout;
    for (int i = 0; i < found_cnt; ++i) {
        if (!lpCb(&found[i].sdesc, lpCtx, &cb_timeout, 0)) break;
    }
    return SH_DP_OK;
}

/* Slot 15 (+0x3C): IDirectPlay::GetCaps */
static HRESULT WINAPI dp_GetCaps(ShDPlay *self, SH_DPCAPS *lpCaps) {
    (void)self;
    if (!lpCaps) return SH_DPERR_INVALIDPARAMS;
    uint32_t sz = lpCaps->dwSize ? lpCaps->dwSize : (uint32_t)sizeof(SH_DPCAPS);
    memset(lpCaps, 0, sz);
    lpCaps->dwSize = sz;
    lpCaps->dwMaxBufferSize = SHDP_MAX_PAYLOAD;
    lpCaps->dwMaxQueueSize = SHDP_RX_QUEUE_CAP;
    lpCaps->dwMaxPlayers = SHDP_MAX_PLAYERS;
    lpCaps->dwHundredBaud = 100000;
    lpCaps->dwLatency = 10;
    return SH_DP_OK;
}

/* Slot 20 (+0x50): IDirectPlay::Open */
static HRESULT WINAPI dp_Open(ShDPlay *self, SH_DPSESSIONDESC *lpSDesc) {
    if (!self || !lpSDesc) return SH_DPERR_INVALIDPARAMS;

    /* Close any prior session cleanly first. */
    if (self->session_open) dp_Close(self);

    if (lpSDesc->dwFlags & SH_DPOPEN_CREATESESSION) {
        uint16_t port = (uint16_t)(g_cfg.net_port > 0 ? g_cfg.net_port : 23456);
        EnterCriticalSection(&self->cs);
        self->sdesc = *lpSDesc;
        self->sdesc.dwSize = (uint32_t)sizeof(SH_DPSESSIONDESC);
        self->sdesc.dwSession = ((uint32_t)GetTickCount() ^ ((uint32_t)GetCurrentProcessId() << 8) ^ 0x13572468u) | 1u;
        if (self->sdesc.dwMaxPlayers == 0 || self->sdesc.dwMaxPlayers > SHDP_MAX_PLAYERS) {
            self->sdesc.dwMaxPlayers = SHDP_MAX_PLAYERS;
        }
        self->sdesc.dwCurrentPlayers = 0;
        lpSDesc->dwSession = self->sdesc.dwSession;
        self->is_host = 1;
        self->enable_new_players = 1;
        self->session_lost = 0;
        self->local_dpid = 0;
        self->next_dpid = 1;
        self->rx_head = self->rx_tail = self->rx_count = 0;
        memset(self->peers, 0, sizeof(self->peers));
        self->last_hb_sent_ms = GetTickCount();
        self->session_open = 1;
        s_active_dp = self;
        LeaveCriticalSection(&self->cs);

        if (start_session_io(self, port, 1) != 0) {
            EnterCriticalSection(&self->cs);
            self->session_open = 0;
            LeaveCriticalSection(&self->cs);
            return SH_DPERR_UNAVAILABLE;
        }
        hl_log("dplay: Open(CREATESESSION) session=0x%08X name='%s' port=%u diff=%u flags=0x%X seed=0x%08X",
               (unsigned)self->sdesc.dwSession, self->sdesc.szSessionName, (unsigned)port,
               (unsigned)self->sdesc.dwUser1, (unsigned)self->sdesc.dwUser2, (unsigned)self->sdesc.dwUser3);
        return SH_DP_OK;
    }

    if (lpSDesc->dwFlags & SH_DPOPEN_OPENSESSION) {
        struct sockaddr_in haddr;
        int found = 0;
        EnterCriticalSection(&self->cs);
        for (int i = 0; i < self->disc_count; ++i) {
            if (self->disc[i].sdesc.dwSession == lpSDesc->dwSession) {
                haddr = self->disc[i].addr;
                found = 1;
                break;
            }
        }
        if (!found) {
            LeaveCriticalSection(&self->cs);
            hl_log("dplay: Open(OPENSESSION) session=0x%08X not in discovered list", (unsigned)lpSDesc->dwSession);
            return SH_DPERR_NOSESSIONS;
        }
        self->sdesc = *lpSDesc;
        self->is_host = 0;
        self->enable_new_players = 1;
        self->session_lost = 0;
        self->local_dpid = 0;
        self->host_addr = haddr;
        self->host_last_seen_ms = GetTickCount();
        self->last_hb_sent_ms = GetTickCount();
        self->join_ack = 0;
        self->join_status = (uint32_t)SH_DPERR_UNAVAILABLE;
        self->rx_head = self->rx_tail = self->rx_count = 0;
        memset(self->peers, 0, sizeof(self->peers));
        self->session_open = 1;
        s_active_dp = self;
        LeaveCriticalSection(&self->cs);

        if (start_session_io(self, 0, 0) != 0) {
            EnterCriticalSection(&self->cs);
            self->session_open = 0;
            LeaveCriticalSection(&self->cs);
            return SH_DPERR_UNAVAILABLE;
        }

        for (int attempt = 0; attempt < 20; ++attempt) {
            EnterCriticalSection(&self->cs);
            if (self->join_ack) {
                HRESULT rc = (HRESULT)self->join_status;
                if (rc == SH_DP_OK) {
                    self->sdesc = self->join_sdesc;
                    *lpSDesc = self->join_sdesc;
                }
                LeaveCriticalSection(&self->cs);
                if (rc != SH_DP_OK) {
                    dp_Close(self);
                    return rc;
                }
                hl_log("dplay: Open(OPENSESSION) joined session=0x%08X name='%s' diff=%u seed=0x%08X",
                       (unsigned)lpSDesc->dwSession, lpSDesc->szSessionName,
                       (unsigned)lpSDesc->dwUser1, (unsigned)lpSDesc->dwUser3);
                return SH_DP_OK;
            }
            send_udp_raw(self->sock, &haddr, SHDP_OP_JOIN_REQ,
                         lpSDesc->dwSession, 0, 1, ++self->tx_seq, NULL, 0);
            LeaveCriticalSection(&self->cs);
            Sleep(75);
        }

        dp_Close(self);
        hl_log("dplay: Open(OPENSESSION) timed out joining session=0x%08X", (unsigned)lpSDesc->dwSession);
        return SH_DPERR_NOSESSIONS;
    }

    return SH_DPERR_INVALIDPARAMS;
}

/* Slot 21 (+0x54): IDirectPlay::Receive */
static HRESULT WINAPI dp_Receive(ShDPlay *self, uint32_t *lpidFrom, uint32_t *lpidTo,
                                 DWORD dwFlags, void *lpData, uint32_t *lpdwSize) {
    if (!self || !lpdwSize) return SH_DPERR_INVALIDPARAMS;

    EnterCriticalSection(&self->cs);
    if (self->rx_count == 0) {
        LeaveCriticalSection(&self->cs);
        return SH_DPERR_NOMESSAGES;
    }

    ShdpRxMsg *m = &self->rxq[self->rx_head];
    uint32_t cap = *lpdwSize;
    *lpdwSize = m->size;
    if (lpidFrom) *lpidFrom = m->id_from;
    if (lpidTo) *lpidTo = m->id_to;
    if (lpData && m->size > 0) {
        uint32_t n = (m->size < cap) ? m->size : cap;
        memcpy(lpData, m->data, n);
    }
    if ((dwFlags & SH_DPRECEIVE_PEEK) == 0) {
        self->rx_head = (self->rx_head + 1) % SHDP_RX_QUEUE_CAP;
        self->rx_count--;
    }
    LeaveCriticalSection(&self->cs);
    return SH_DP_OK;
}

/* Slot 23 (+0x5C): IDirectPlay::Send */
static HRESULT WINAPI dp_Send(ShDPlay *self, uint32_t idFrom, uint32_t idTo,
                              DWORD dwFlags, void *lpData, uint32_t dwSize) {
    (void)dwFlags;
    if (!self || (!lpData && dwSize > 0)) return SH_DPERR_INVALIDPARAMS;
    if (dwSize > SHDP_MAX_PAYLOAD) return SH_DPERR_INVALIDPARAMS;

    EnterCriticalSection(&self->cs);
    if (!self->session_open || self->sock == INVALID_SOCKET) {
        LeaveCriticalSection(&self->cs);
        return SH_DPERR_NOCONNECTION;
    }

    uint32_t seq = ++self->tx_seq;
    if (self->is_host) {
        for (int i = 0; i < SHDP_MAX_PLAYERS; ++i) {
            if (!self->peers[i].used || self->peers[i].dpid == idFrom || self->peers[i].addr.sin_port == 0) {
                continue;
            }
            if (idTo == SH_DPID_ALLPLAYERS || idTo == self->peers[i].dpid) {
                send_udp_raw(self->sock, &self->peers[i].addr, SHDP_OP_DATA,
                             self->sdesc.dwSession, idFrom, self->peers[i].dpid,
                             seq, lpData, (uint16_t)dwSize);
            }
        }
    } else {
        send_udp_raw(self->sock, &self->host_addr, SHDP_OP_DATA,
                     self->sdesc.dwSession, idFrom, idTo,
                     seq, lpData, (uint16_t)dwSize);
    }
    LeaveCriticalSection(&self->cs);
    return SH_DP_OK;
}

/* 25-slot DirectPlay 1.0 vtable (slots match HULKW95.EXE byte offsets / 4). */
static void *s_dp_vtbl[25] = {
    (void *)dp_QueryInterface,   /* 0  +0x00 QueryInterface */
    (void *)dp_AddRef,           /* 1  +0x04 AddRef */
    (void *)dp_Release,          /* 2  +0x08 Release */
    (void *)dp_StubNotImpl,      /* 3  +0x0C AddPlayerToGroup */
    (void *)dp_Close,            /* 4  +0x10 Close */
    (void *)dp_CreatePlayer,     /* 5  +0x14 CreatePlayer */
    (void *)dp_StubNotImpl,      /* 6  +0x18 CreateGroup */
    (void *)dp_StubNotImpl,      /* 7  +0x1C DeletePlayerFromGroup */
    (void *)dp_DestroyPlayer,    /* 8  +0x20 DestroyPlayer */
    (void *)dp_StubNotImpl,      /* 9  +0x24 DestroyGroup */
    (void *)dp_EnableNewPlayers, /* 10 +0x28 EnableNewPlayers */
    (void *)dp_StubNotImpl,      /* 11 +0x2C EnumGroupPlayers */
    (void *)dp_StubNotImpl,      /* 12 +0x30 EnumGroups */
    (void *)dp_EnumPlayers,      /* 13 +0x34 EnumPlayers */
    (void *)dp_EnumSessions,     /* 14 +0x38 EnumSessions */
    (void *)dp_GetCaps,          /* 15 +0x3C GetCaps */
    (void *)dp_StubNotImpl,      /* 16 +0x40 GetMessageCount */
    (void *)dp_StubNotImpl,      /* 17 +0x44 GetPlayerCaps */
    (void *)dp_StubNotImpl,      /* 18 +0x48 GetPlayerName */
    (void *)dp_StubNotImpl,      /* 19 +0x4C Initialize */
    (void *)dp_Open,             /* 20 +0x50 Open */
    (void *)dp_Receive,          /* 21 +0x54 Receive */
    (void *)dp_StubNotImpl,      /* 22 +0x58 SaveSession */
    (void *)dp_Send,             /* 23 +0x5C Send */
    (void *)dp_StubNotImpl       /* 24 +0x60 SetPlayerName */
};

/* DPLAY.DLL Ordinal #1: DirectPlayCreate(lpGUID, lplpDP, pUnkOuter) */
HRESULT WINAPI sh_DirectPlayCreate(void *guid, void **out, void *unk) {
    (void)guid; (void)unk;
    if (!out) return SH_DPERR_INVALIDPARAMS;
    *out = NULL;
    if (!ensure_wsa()) return SH_DPERR_UNAVAILABLE;

    /* Allocate in low-4GB arena so 32-bit guest global 0x0047A080 holds the exact pointer on x64. */
    ShDPlay *dp = (ShDPlay *)sh_low_calloc(1, sizeof(ShDPlay));
    if (!dp) return E_OUTOFMEMORY;
    dp->vtbl = s_dp_vtbl;
    dp->refcount = 1;
    dp->sock = INVALID_SOCKET;
    InitializeCriticalSection(&dp->cs);

    *out = dp;
    hl_log("dplay: DirectPlayCreate -> OK (lpDP=%p, port=%d, connect='%s')",
           (void *)dp, g_cfg.net_port, g_cfg.net_connect_host);
    return SH_DP_OK;
}

/* DPLAY.DLL Ordinal #2: DirectPlayEnumerate(lpEnumDPCallback, lpContext) */
HRESULT WINAPI sh_DirectPlayEnumerate(void *callback, void *ctx) {
    if (!callback) return SH_DPERR_INVALIDPARAMS;
    static const uint8_t k_udp_sp_guid[16] = {
        0x4C, 0x55, 0x48, 0x53, 0x55, 0x4B, 0x50, 0x44,
        0x90, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01
    };
    static char s_name[] = "UDP/IP (Space Hulk Recomp)";
    SH_LPDPENUMDPCALLBACK cb = (SH_LPDPENUMDPCALLBACK)callback;
    cb(k_udp_sp_guid, s_name, 1, 0, ctx);
    hl_log("dplay: DirectPlayEnumerate -> 1 provider ('%s')", s_name);
    return SH_DP_OK;
}

const ShimEntry g_shims_dplay[] = {
    { "DPLAY.DLL", NULL, 1, (void *)sh_DirectPlayCreate },
    { "DPLAY.DLL", NULL, 2, (void *)sh_DirectPlayEnumerate },
    { NULL, NULL, 0, NULL }
};
