/*
 * oracle.c - deterministic virtual clock, virtual WinMM timer queue, mission jump,
 * and .shrec recorder/replayer for the hosted HULKW95.EXE.
 */
#include "host/oracle.h"
#include "host/ab_verify.h"
#include "host/ddshim.h"
#include "host/hook.h"
#include "host/hostlog.h"
#include "host/shims.h"

#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------------- */
/* FNV-1a 64-bit                                                             */
/* ------------------------------------------------------------------------- */

uint64_t fnv1a_update(uint64_t h, const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0; i < len; ++i) {
        h ^= (uint64_t)p[i];
        h *= 0x100000001B3ull;
    }
    return h;
}

/* ------------------------------------------------------------------------- */
/* Virtual clock & deterministic WinMM timers                                */
/* ------------------------------------------------------------------------- */

#define MAX_VTIMERS 16

typedef struct VTimer {
    int       active;
    UINT      id;
    uint64_t  fire_ms;
    UINT      period_ms;
    int       periodic;
    void     *cb;
    DWORD_PTR user;
} VTimer;

static volatile uint64_t s_vclock_ms = 1000; /* non-zero start avoids 0-init edge cases */
static VTimer s_timers[MAX_VTIMERS];
static UINT   s_next_tid = 0x7000;
static int    s_pumping_timers;

uint64_t oracle_vclock_ms(void) { return s_vclock_ms; }

static void pump_timers(void) {
    if (s_pumping_timers) return;
    if (GetCurrentThreadId() != g_host.guest_tid) return;
    s_pumping_timers = 1;
    for (;;) {
        int best = -1;
        for (int i = 0; i < MAX_VTIMERS; ++i) {
            if (!s_timers[i].active) continue;
            if (s_timers[i].fire_ms <= s_vclock_ms) {
                if (best < 0 || s_timers[i].fire_ms < s_timers[best].fire_ms) best = i;
            }
        }
        if (best < 0) break;
        VTimer t = s_timers[best];
        if (t.periodic) {
            s_timers[best].fire_ms += t.period_ms ? t.period_ms : 1;
        } else {
            s_timers[best].active = 0;
        }
        LPTIMECALLBACK fn = (LPTIMECALLBACK)t.cb;
        fn(t.id, 0, t.user, 0, 0);
    }
    s_pumping_timers = 0;
}

void oracle_vclock_advance(uint32_t delta_ms) {
    if (delta_ms == 0) return;
    s_vclock_ms += delta_ms;
    pump_timers();
}

void oracle_get_local_time(SYSTEMTIME *st) {
    /* Deterministic base: 1996-05-13 12:00:00.000 + s_vclock_ms */
    uint64_t ms = s_vclock_ms;
    memset(st, 0, sizeof(*st));
    st->wYear = 1996;
    st->wMonth = 5;
    st->wDayOfWeek = 1;
    st->wDay = 13;
    st->wMilliseconds = (WORD)(ms % 1000);
    uint64_t sec = ms / 1000;
    st->wSecond = (WORD)(sec % 60);
    uint64_t min = sec / 60;
    st->wMinute = (WORD)(min % 60);
    uint64_t hr = 12 + (min / 60);
    st->wHour = (WORD)(hr % 24);
}

static void *s_sim_timer_cbs[8];
static int   s_sim_timer_cb_count;

void oracle_register_sim_timer_cb(void *cb_proc) {
    if (s_sim_timer_cb_count < 8) {
        s_sim_timer_cbs[s_sim_timer_cb_count++] = cb_proc;
    }
}

static int is_sim_timer_cb(void *cb_proc) {
    uintptr_t va = (uintptr_t)cb_proc;
    if (va == 0x00404810u || va == 0x0042B0D0u) return 1;
    for (int i = 0; i < s_sim_timer_cb_count; ++i) {
        if (s_sim_timer_cbs[i] == cb_proc) return 1;
    }
    return 0;
}

UINT oracle_timer_set(UINT delay_ms, void *cb_proc, DWORD_PTR user, UINT fuEvent) {
    if (!g_host.deterministic) return 0;
    /* Virtualize the 20 ms mission clock timer (0x00404810) and motion tracker timer (0x0042B0D0)
     * so they fire synchronously on the guest thread with zero async races. */
    if (!is_sim_timer_cb(cb_proc)) return 0;
    for (int i = 0; i < MAX_VTIMERS; ++i) {
        if (!s_timers[i].active) {
            UINT id = s_next_tid++;
            s_timers[i].active = 1;
            s_timers[i].id = id;
            s_timers[i].fire_ms = s_vclock_ms + (delay_ms ? delay_ms : 1);
            s_timers[i].period_ms = delay_ms;
            s_timers[i].periodic = (fuEvent & TIME_PERIODIC) != 0;
            s_timers[i].cb = cb_proc;
            s_timers[i].user = user;
            return id;
        }
    }
    hl_fatal("oracle: virtual timer table full");
}

int oracle_timer_kill(UINT timer_id) {
    for (int i = 0; i < MAX_VTIMERS; ++i) {
        if (s_timers[i].active && s_timers[i].id == timer_id) {
            s_timers[i].active = 0;
            return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Recorder / Replayer state                                                 */
/* ------------------------------------------------------------------------- */

static ShrecHeader s_hdr;
static ShrecFrame *s_frames;
static uint32_t    s_frame_count;
static uint32_t    s_frame_cap;
static uint32_t    s_replay_idx;
static uint32_t    s_mismatches;
static ShrecFrame  s_cur_frame;
static int         s_mission_active;
static int         s_mission_started_once;

/* Original guest function pointers returned by hook_call. */
static uint32_t (__cdecl *orig_StartMission)(void);
static uint32_t (__cdecl *orig_MissionFrameLoop)(void);
static void     (__cdecl *orig_SampleInput)(void);
static uint32_t (__cdecl *orig_HallMenu)(void);
static void     (__cdecl *orig_PlayIntroTgv)(const char *name, char flag);

static void push_frame(const ShrecFrame *f) {
    if (s_frame_count == s_frame_cap) {
        s_frame_cap = s_frame_cap ? s_frame_cap * 2 : 1024;
        s_frames = (ShrecFrame *)realloc(s_frames, (size_t)s_frame_cap * sizeof(ShrecFrame));
    }
    s_frames[s_frame_count++] = *f;
}

static void save_shrec(void) {
    if (!g_host.record_path[0]) return;
    s_hdr.magic = SHREC_MAGIC;
    s_hdr.version = SHREC_VERSION;
    s_hdr.frame_count = s_frame_count;
    snprintf(s_hdr.exe_sha256, sizeof(s_hdr.exe_sha256), "%s", g_host.exe_sha256);

    FILE *fp = fopen(g_host.record_path, "wb");
    if (!fp) hl_fatal("oracle: cannot write %s", g_host.record_path);
    fwrite(&s_hdr, sizeof(s_hdr), 1, fp);
    if (s_frame_count) fwrite(s_frames, sizeof(ShrecFrame), s_frame_count, fp);
    fclose(fp);
    hl_log("oracle: saved %u frames to %s (mission=%s idx=%u seed=0x%08X)", s_frame_count,
           g_host.record_path, s_hdr.mission_name, s_hdr.mission_idx, s_hdr.rng_seed);
}

int oracle_init(void) {
    if (g_host.replay_path[0]) {
        FILE *fp = fopen(g_host.replay_path, "rb");
        if (!fp) hl_fatal("oracle: cannot open replay %s", g_host.replay_path);
        if (fread(&s_hdr, sizeof(s_hdr), 1, fp) != 1 || s_hdr.magic != SHREC_MAGIC ||
            s_hdr.version != SHREC_VERSION) {
            fclose(fp);
            hl_fatal("oracle: %s is not a valid v%u .shrec file", g_host.replay_path, SHREC_VERSION);
        }
        if (strcmp(s_hdr.exe_sha256, g_host.exe_sha256) != 0) {
            fclose(fp);
            hl_fatal("oracle: replay %s EXE hash mismatch", g_host.replay_path);
        }
        s_frames = (ShrecFrame *)malloc((size_t)s_hdr.frame_count * sizeof(ShrecFrame));
        if (s_hdr.frame_count && fread(s_frames, sizeof(ShrecFrame), s_hdr.frame_count, fp) != s_hdr.frame_count) {
            fclose(fp);
            hl_fatal("oracle: truncated replay %s", g_host.replay_path);
        }
        fclose(fp);
        s_frame_count = s_hdr.frame_count;
        g_host.deterministic = 1;
        g_host.rng_seed = s_hdr.rng_seed;
        snprintf(g_host.mission, sizeof(g_host.mission), "%s", s_hdr.mission_name);
        hl_log("oracle: loaded replay %s (%u frames, mission=%s idx=%u seed=0x%08X)",
               g_host.replay_path, s_frame_count, s_hdr.mission_name, s_hdr.mission_idx, s_hdr.rng_seed);
    } else if (g_host.record_path[0]) {
        g_host.deterministic = 1;
    }
    return 0;
}

/* Look up mission name in the original catalog at 0x0045FA10 (stride 9 bytes, 70 entries). */
static int find_mission_index(const char *name) {
    const char *table = (const char *)0x0045FA10u;
    for (int i = 0; i < 70; ++i) {
        const char *entry = table + i * 9;
        if (entry[0] && _stricmp(entry, name) == 0) return i;
    }
    return -1;
}

static uint64_t hash_sim_state(void) {
    uint64_t h = FNV1A_OFFSET;
    /* Entire loaded 74,796-byte .MIS working image (Grid1, Grid2, Doors, EntryPoints,
     * Objectives, OrderScripts, Scripts, Stealers, Terminators, Objects, flags). */
    h = fnv1a_update(h, (const void *)0x00460500u, 0x1242Cu);
    /* Projectiles and flames tables cleared by StartMission. */
    h = fnv1a_update(h, (const void *)0x0045BBF0u, 0x168u * 4u);
    h = fnv1a_update(h, (const void *)0x0045C190u, 0x186u * 4u);
    /* Core scalar simulation globals. */
    static const uint32_t k_scalars[] = {
        0x0047A994u, /* FrameCounter */
        0x0045D6C4u, /* MissionClockMs */
        0x0045D6D0u, /* FramePaceTicks */
        0x0045D4C4u, /* GameFrozen */
        0x0045D4CCu, /* MissionLoopState */
        0x0049D4F0u, /* CloseAssaultActive */
        0x00477CD8u, /* CustomRngState */
        0x0047A98Cu, /* ActiveTermIdx */
        0x0047A9A4u, /* ActiveTermPtr */
        0x004A27E4u, /* FrameDelta4Ms */
        0x0049D3B0u, /* CloseAssaultClockStart */
    };
    for (size_t i = 0; i < sizeof(k_scalars) / sizeof(k_scalars[0]); ++i) {
        h = fnv1a_update(h, (const void *)(uintptr_t)k_scalars[i], 4);
    }
    return h;
}

/* ------------------------------------------------------------------------- */
/* Guest hooks                                                               */
/* ------------------------------------------------------------------------- */

static void __cdecl hk_PlayIntroTgv(const char *name, char flag) {
    if (g_host.mission[0]) {
        /* Mark skip flag so MainGame skips all 4 intro movies immediately. */
        *(uint32_t *)0x004A4264u |= 1u;
        hl_log("oracle: skipping intro TGV (%s) for direct mission jump", name ? name : "?");
        return;
    }
    orig_PlayIntroTgv(name, flag);
}

static uint32_t __cdecl hk_HallMenu(void) {
    if (g_host.mission[0]) {
        if (s_mission_started_once) {
            /* Second visit means the mission finished; exit cleanly. */
            if (g_host.record_path[0]) save_shrec();
            hl_log("oracle: mission ended after %u frames; exiting", s_frame_count);
            hl_close();
            ExitProcess(s_mismatches ? 1 : 0);
        }
        int idx = find_mission_index(g_host.mission);
        if (idx < 0) hl_fatal("oracle: unknown mission '%s' (not in 0x0045FA10 catalog)", g_host.mission);
        /* Populate mission launch struct at 0x004A2E50 (same fields as menu selection). */
        *(uint8_t *)0x004A2F6Cu = (uint8_t)idx;
        *(uint8_t *)0x004A2F6Du = g_host.replay_path[0] ? s_hdr.player_term : 0;
        *(uint8_t *)0x004A2F6Eu = 0;
        *(uint8_t *)0x004A2F70u = 0; /* single-player */
        *(uint32_t *)0x004A2F68u = 0;
        if (idx < 50) {
            /* Vigil mission: populate default squad names/data via 0x00413310(0x004A2E50). */
            ((void (__cdecl *)(uint32_t))SH_FN(0x00413310u))(0x004A2E50u);
        }
        s_mission_started_once = 1;
        hl_log("oracle: jumping directly to mission '%s' (idx=%d)", g_host.mission, idx);
        return 1;
    }
    return orig_HallMenu();
}

static uint32_t __cdecl hk_StartMission(void) {
    if (g_host.deterministic) {
        /* Keep window active flag set so headless/background runs never pause. */
        *(uint32_t *)0x0049EB88u = 1;
        /* Reset virtual timers and seed BOTH RNGs deterministically before StartMission.
         * Use vclock >= 10000 so Hal_GetTickMs() (elapsed since startup QPC at 1000 ms) is
         * 9000 ms >= 0xD8, avoiding unsigned underflow in StartMission's frame-stamp ring. */
        memset(s_timers, 0, sizeof(s_timers));
        s_vclock_ms = 10000;
        ((void (__cdecl *)(uint32_t))SH_FN(0x00447FD0u))(g_host.rng_seed); /* CRT _srand */
        *(uint32_t *)0x00477CD8u = g_host.rng_seed;                 /* custom RNG */
        hl_log("oracle: StartMission (deterministic seed=0x%08X, vclock=%llu)", g_host.rng_seed,
               (unsigned long long)s_vclock_ms);
    }
    uint32_t r = orig_StartMission();
    if (r) {
        s_mission_active = 1;
        uint8_t midx = *(uint8_t *)0x004A2F6Cu;
        const char *mname = (const char *)(uintptr_t)(0x0045FA10u + (uint32_t)midx * 9u);
        if (g_host.record_path[0]) {
            memset(&s_hdr, 0, sizeof(s_hdr));
            s_hdr.mission_idx = midx;
            s_hdr.player_term = *(uint8_t *)0x004A2F6Du;
            s_hdr.rng_seed = g_host.rng_seed;
            snprintf(s_hdr.mission_name, sizeof(s_hdr.mission_name), "%s", mname);
            s_frame_count = 0;
        }
        s_replay_idx = 0;
        s_mismatches = 0;
    }
    return r;
}

static void __cdecl hk_SampleInput(void) {
    if (g_host.replay_path[0] && s_mission_active && s_replay_idx < s_frame_count) {
        const ShrecFrame *f = &s_frames[s_replay_idx];
        uint32_t tidx = f->term_idx;
        if (tidx < 10) ((uint32_t *)0x0049D410u)[tidx] = f->term_in;
        *(uint32_t *)0x004734B8u = f->in_b8;
        *(uint32_t *)0x004734BCu = f->in_bc;
        *(uint32_t *)0x0045A8DCu = f->mouse_x;
        *(uint32_t *)0x0045A8E0u = f->mouse_y;
        *(uint32_t *)0x004A4EB8u = f->mouse_x;
        *(uint32_t *)0x004A4EBCu = f->mouse_y;
        *(uint32_t *)0x004734CCu = f->click_cc;
        *(uint32_t *)0x004734D0u = f->click_d0;
        *(uint32_t *)0x004A4F58u = f->click_f58;
        return;
    }

    orig_SampleInput();

    if (g_host.record_path[0] && s_mission_active) {
        memset(&s_cur_frame, 0, sizeof(s_cur_frame));
        s_cur_frame.frame_num = *(uint32_t *)0x0047A994u;
        s_cur_frame.in_b8 = *(uint32_t *)0x004734B8u;
        s_cur_frame.in_bc = *(uint32_t *)0x004734BCu;
        uint32_t tidx = *(uint32_t *)0x0047A98Cu;
        s_cur_frame.term_idx = tidx;
        s_cur_frame.term_in = (tidx < 10) ? ((uint32_t *)0x0049D410u)[tidx] : 0;
        s_cur_frame.mouse_x = *(uint32_t *)0x0045A8DCu;
        s_cur_frame.mouse_y = *(uint32_t *)0x0045A8E0u;
        s_cur_frame.click_cc = *(uint32_t *)0x004734CCu;
        s_cur_frame.click_d0 = *(uint32_t *)0x004734D0u;
        s_cur_frame.click_f58 = *(uint32_t *)0x004A4F58u;
    }
}

static void __cdecl hk_PollInputNoop(uint32_t a, char b) {
    (void)a; (void)b;
}

static uint32_t __cdecl hk_MissionFrameLoop(void) {
    if (g_host.deterministic) {
        *(uint32_t *)0x0049EB88u = 1;
    }
    uint32_t r = orig_MissionFrameLoop();

    if (!s_mission_active) return r;

    uint64_t sh = hash_sim_state();
    uint64_t fh = ddshim_hash_front();

    if (g_host.record_path[0]) {
        s_cur_frame.vclock_ms = (uint32_t)s_vclock_ms;
        s_cur_frame.sim_hash = sh;
        s_cur_frame.fb_hash = fh;
        push_frame(&s_cur_frame);
        if (g_host.max_frames && s_frame_count >= g_host.max_frames) {
            save_shrec();
            hl_log("oracle: recorded %u frames (--max-frames reached); exiting", s_frame_count);
            hl_close();
            ExitProcess(0);
        }
    } else if (g_host.replay_path[0]) {
        if (s_replay_idx < s_frame_count) {
            const ShrecFrame *exp = &s_frames[s_replay_idx];
            if (exp->sim_hash != sh || exp->fb_hash != fh) {
                ++s_mismatches;
                if (s_mismatches <= 10) {
                    hl_log("oracle: MISMATCH at frame %u (game_tick=%u): sim=%016llX (exp %016llX) fb=%016llX (exp %016llX)",
                           s_replay_idx, exp->frame_num, (unsigned long long)sh, (unsigned long long)exp->sim_hash,
                           (unsigned long long)fh, (unsigned long long)exp->fb_hash);
                }
            }
            ++s_replay_idx;
        }
        if (s_replay_idx >= s_frame_count) {
            ab_report();
            if (s_mismatches == 0) {
                hl_log("oracle: REPLAY VERIFY PASS (%u/%u frames bit-exact, last sim=%016llX fb=%016llX)",
                       s_frame_count, s_frame_count, (unsigned long long)sh, (unsigned long long)fh);
            } else {
                hl_log("oracle: REPLAY VERIFY FAIL (%u mismatches in %u frames)", s_mismatches, s_frame_count);
            }
            hl_close();
            ExitProcess(s_mismatches == 0 ? 0 : 1);
        }
    }
    return r;
}

void oracle_sample_input(void) {
    if (orig_SampleInput) {
        hk_SampleInput();
    } else {
        ((void (__cdecl *)(void))SH_FN(0x00416390u))();
    }
}

void oracle_play_intro_tgv(const char *name, char flag) {
    if (orig_PlayIntroTgv) {
        hk_PlayIntroTgv(name, flag);
    } else {
        ((void (__cdecl *)(const char *, char))SH_FN(0x00408B70u))(name, flag);
    }
}

uint32_t oracle_hall_menu(void) {
    if (orig_HallMenu) {
        return hk_HallMenu();
    }
    return ((uint32_t (__cdecl *)(void))SH_FN(0x0040FC90u))();
}

uint32_t oracle_start_mission(void) {
    if (orig_StartMission) {
        return hk_StartMission();
    }
    return ((uint32_t (__cdecl *)(void))SH_FN(0x00414930u))();
}

uint32_t oracle_mission_frame_loop(void) {
    if (orig_MissionFrameLoop) {
        return hk_MissionFrameLoop();
    }
    return ((uint32_t (__cdecl *)(void))SH_FN(0x0042A830u))();
}

void oracle_install_hooks(void) {
    if (g_host.is_setup) return;
    if (!g_host.deterministic && !g_host.mission[0] && !g_host.record_path[0] && !g_host.replay_path[0]) {
        return;
    }
#ifdef SH_STANDALONE
    orig_PlayIntroTgv     = (void (__cdecl *)(const char *, char))SH_FN(0x00408B70u);
    orig_HallMenu         = (uint32_t (__cdecl *)(void))SH_FN(0x0040FC90u);
    orig_StartMission     = (uint32_t (__cdecl *)(void))SH_FN(0x00414930u);
    orig_SampleInput      = (void (__cdecl *)(void))SH_FN(0x00416390u);
    orig_MissionFrameLoop = (uint32_t (__cdecl *)(void))SH_FN(0x0042A830u);
    (void)hk_PollInputNoop;
#else
    orig_PlayIntroTgv    = (void (__cdecl *)(const char *, char))hook_call(0x0040ED09u, (void *)hk_PlayIntroTgv);
    orig_HallMenu        = (uint32_t (__cdecl *)(void))hook_call(0x0040F0AFu, (void *)hk_HallMenu);
    orig_StartMission    = (uint32_t (__cdecl *)(void))hook_call(0x0040EE52u, (void *)hk_StartMission);
    orig_SampleInput     = (void (__cdecl *)(void))hook_call(0x0042A856u, (void *)hk_SampleInput);
    orig_MissionFrameLoop = (uint32_t (__cdecl *)(void))hook_call(0x0040F0E4u, (void *)hk_MissionFrameLoop);
    if (g_host.replay_path[0]) {
        /* Prevent mid-frame live key/mouse polling from overwriting replayed DAT_004734BC. */
        (void)hook_call(0x0040487Du, (void *)hk_PollInputNoop);
    }
#endif
}
