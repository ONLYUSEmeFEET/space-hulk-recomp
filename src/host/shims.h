/*
 * shims.h - import binding table and shared host context for hulkhost.
 *
 * Every import of the hosted original EXE resolves to one of:
 *   1. a host shim listed in a shim table (DirectDraw, DirectSound, DirectPlay,
 *      registry, process/module identity, logging wrappers), or
 *   2. the real Windows export (pass-through) for DLLs on the pass-through list.
 * Anything else is a load-time error, so no import is ever silently stubbed.
 */
#ifndef SHIMS_H
#define SHIMS_H

#include "host/pe_loader.h"

#include <windows.h>
#include <stdint.h>

typedef struct ShimEntry {
    const char *dll;     /* upper-case DLL name, e.g. "KERNEL32.DLL" */
    const char *name;    /* export name, or NULL for ordinal */
    uint16_t    ordinal;
    void       *fn;
} ShimEntry;

typedef struct HostCtx {
    PeImage img;
    char    exe_path[MAX_PATH];  /* absolute path of the mapped original EXE */
    char    root[MAX_PATH];      /* game root (CWD), contains HulkData\ */
    char    cmdline[1024];       /* command line presented to the guest */
    char    host_exe[MAX_PATH];  /* absolute path of hulkhost.exe */
    int     windowed;            /* force a normal resizable window instead of a full-screen popup */
    int     win_scale;           /* initial client scale for windowed mode (x320x240) */
    int     has_win_pos;         /* 1 if --window-pos X,Y was specified */
    int     win_x;               /* initial window X coordinate */
    int     win_y;               /* initial window Y coordinate */
    int     win_w;               /* explicit window width (--window-size WxH, 0 = auto) */
    int     win_h;               /* explicit window height (--window-size WxH, 0 = auto) */
    int     gamepad_index;       /* -1 = first available controller, 0..N = specific SDL controller */
    int     bg_gamepad;          /* 1 = allow gamepad input while window is unfocused (local MP) */
    int     is_setup;            /* hosting HULKSET.EXE instead of HULKW95.EXE */
    HWND    game_hwnd;           /* window passed to IDirectDraw::SetCooperativeLevel */
    unsigned long shot_every;    /* save the front buffer every N flips (0 = off) */
    unsigned long gl_shot_every; /* save the live OpenGL framebuffer every N flips (0 = off) */
    unsigned long exit_after;    /* terminate after N flips (0 = never) */
    char    shot_dir[MAX_PATH];  /* where --shot-every writes BMPs */
    char    exe_sha256[65];      /* verified SHA-256 of the mapped guest EXE */
    DWORD   guest_tid;           /* thread ID running the guest main loop */
    int     deterministic;       /* virtual clock + seeded RNG + serialized timers */
    int     fast_mode;           /* skip wall-clock waits in deterministic mode */
    int     ab_verify;           /* Phase 2 per-call A/B comparison against original */
    int     no_reimpl;           /* disable Phase 2 replacements (run pure original EXE) */
    uint32_t rng_seed;           /* deterministic RNG seed (default 0x00125295) */
    unsigned long max_frames;    /* stop recording after N mission frames (0 = unlimited) */
    char    mission[32];         /* jump straight to mission name (e.g. TUT1, CMP01) */
    char    record_path[MAX_PATH];
    char    replay_path[MAX_PATH];
} HostCtx;

extern HostCtx g_host;

/* Shim tables (NULL-terminated) provided by each shim module. */
extern const ShimEntry g_shims_kernel32[];
extern const ShimEntry g_shims_user32[];
extern const ShimEntry g_shims_advapi32[];
extern const ShimEntry g_shims_ddraw[];
extern const ShimEntry g_shims_dsound[];
extern const ShimEntry g_shims_dplay[];
extern const ShimEntry g_shims_winmm[];

void *shim_resolve(const char *dll, const char *name, uint16_t ordinal, void *user);

/* Virtual registry persistence (shim_advapi32.c). */
void vreg_load(const char *path);
void vreg_seed_defaults_if_missing(void);

/* Video presentation (shim_ddraw.c). */
void ddshim_present_window_resized(void);

#endif
