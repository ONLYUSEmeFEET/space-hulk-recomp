/*
 * enh_config.h - Phase 4 Enhanced configuration and SH_ENH_* runtime feature flags.
 *
 * Every Phase 4 enhancement is gated behind sh_enh_enabled() and its individual
 * SH_ENH_* helper so Authentic mode (--authentic, preset = authentic) and all
 * deterministic / .shrec replay runs remain 100% bit-exact to 1996 HULKW95.EXE.
 */
#ifndef SH_ENH_CONFIG_H
#define SH_ENH_CONFIG_H

#include "host/shims.h"
#include <stdint.h>

typedef enum EnhTexFilter {
    ENH_FILTER_NEAREST = 0,
    ENH_FILTER_SHARP_BILINEAR,
    ENH_FILTER_LINEAR
} EnhTexFilter;

typedef enum EnhLightMode {
    ENH_LIGHT_PALETTE = 0,
    ENH_LIGHT_SMOOTH
} EnhLightMode;

typedef enum EnhPipLayout {
    ENH_PIP_RIGHT_GRID = 0,     /* 2x2 grid in top-right corner (default) */
    ENH_PIP_TOP,                /* 4 across the top edge */
    ENH_PIP_SIDES               /* 2 stacked top-left + 2 stacked top-right */
} EnhPipLayout;

typedef enum EnhPipSize {
    ENH_PIP_SMALL = 0,
    ENH_PIP_MEDIUM,
    ENH_PIP_LARGE
} EnhPipSize;

typedef enum EnhVoiceLang {
    ENH_VOICE_EN = 0,
    ENH_VOICE_JP
} EnhVoiceLang;

#define ENH_MOD_SHIFT 0x01u
#define ENH_MOD_CTRL  0x02u
#define ENH_MOD_ALT   0x04u

typedef struct EnhHotkey {
    uint8_t vk;   /* Windows VK code (0 = unbound) */
    uint8_t mods; /* bitmask of ENH_MOD_SHIFT | ENH_MOD_CTRL | ENH_MOD_ALT */
} EnhHotkey;

typedef enum EnhHotkeyAction {
    ENH_HK_OVERLAY = 0,   /* default F10 */
    ENH_HK_PRESET,        /* default F8 */
    ENH_HK_PIP_TOGGLE,    /* default F9 */
    ENH_HK_PIP_LAYOUT,    /* default Shift+F9 */
    ENH_HK_SQUAD_1,       /* default F1 */
    ENH_HK_SQUAD_2,       /* default F2 */
    ENH_HK_SQUAD_3,       /* default F3 */
    ENH_HK_SQUAD_4,       /* default F4 */
    ENH_HK_SQUAD_5,       /* default F5 */
    ENH_HK_COUNT
} EnhHotkeyAction;

typedef struct EnhConfig {
    char path[260];

    /* Master preset: 1 = Enhanced (default on hulk_enhanced_x64), 0 = Authentic */
    int preset_enhanced;

    /* [Enhanced] Display & Rendering */
    int          gl_presenter;      /* 1 = OpenGL 3.3 presenter (fallback GDI on failure) */
    int          gpu_3d;            /* SH_ENH_GPU_3D: native-res OpenGL 3D world renderer */
    int          widescreen;        /* SH_ENH_WIDESCREEN: Hor+ true widescreen 3D FOV */
    float        fov_scale;         /* 0.75 .. 1.35 (default 1.00) */
    int          hud_4_3_safe;      /* 0 = viewport-edge HUD, 1 = 4:3-safe centered HUD */
    int          fixed_radar;       /* 0 = rotating mini-radar (authentic), 1 = fixed north-up */
    EnhTexFilter texture_filter;    /* nearest (default) | sharp | linear */
    EnhLightMode lighting_mode;     /* palette (default) | smooth */
    int          crt_scanlines;     /* 0 = off, 1 = subtle retro scanlines */

    /* [Enhanced] Timing & Interpolation */
    int          vsync;             /* 1 = swap interval 1, 0 = unlocked */
    int          fps_cap;           /* 0 = monitor refresh / vsync, or 30..240 */
    int          camera_interp;     /* SH_ENH_INTERP: 60/120+ FPS camera & cursor interp */

    /* [Enhanced] Squad PIP Helmet-Cams (read-only atmospheric telemetry) */
    int          pip_enabled;       /* SH_ENH_PIP */
    EnhPipLayout pip_layout;        /* right_grid | top | sides */
    EnhPipSize   pip_size;          /* small | medium | large */
    int          pip_visor_fx;      /* 0 = crisp minimalist (default), 1 = subtle scanlines */
    int          pip_keep_kia;      /* 1 = keep fallen marines as KIA static (default), 0 = hide */

    /* [Enhanced] Input Ergonomics (authentic tank feel, MP lockstep safe) */
    int          mouse_turn;        /* SH_ENH_INPUT: captured mouse turning/pitching */
    float        mouse_sensitivity; /* 0.20 .. 4.00 (default 1.00) */
    int          mouse_invert_y;    /* 0 = normal, 1 = inverted */
    int          gamepad_twin_stick;/* 1 = right stick turns/pitches in 1st-person */
    int          no_auto_turn;      /* 0 = authentic wall-edge auto-turn, 1 = disabled (SP only) */

    /* [Enhanced] Extras */
    EnhVoiceLang voice_lang;        /* 0 = English (default), 1 = 3DO Japanese (if installed) */

    /* [Enhanced] Rebindable Hotkeys (supports Ctrl/Shift/Alt combinations) */
    EnhHotkey    hotkeys[ENH_HK_COUNT];
} EnhConfig;

extern EnhConfig g_enh;

/* Load [Enhanced] settings from path (appending defaults if missing). */
void enh_config_load(const char *path);

/* Persist [Enhanced] section into g_enh.path atomically (preserving other sections). */
void enh_config_save(void);

/* Hotkey combo formatting, parsing, matching, and reset helpers. */
void      enh_hotkeys_reset_defaults(void);
void      enh_hotkey_to_display_name(EnhHotkey hk, char *out, size_t out_sz);
void      enh_hotkey_to_ini_name(EnhHotkey hk, char *out, size_t out_sz);
EnhHotkey enh_hotkey_parse(const char *str);
uint8_t   enh_current_mods(void);
int       enh_hotkey_matches(EnhHotkey hk, WPARAM wp);

/* Master runtime gate: strictly 0 during Authentic mode, --deterministic, or --replay. */
static inline int sh_enh_enabled(void) {
#ifdef SH_ENHANCED
    return g_enh.preset_enhanced && !g_host.deterministic && !g_host.replay_path[0];
#else
    return 0;
#endif
}

static inline int sh_enh_gl_present_active(void) {
#ifdef SH_ENHANCED
    return g_enh.gl_presenter && !g_host.fast_mode;
#else
    return 0;
#endif
}

static inline int sh_enh_gpu_3d_active(void) {
    return sh_enh_enabled() && g_enh.gpu_3d;
}

static inline int sh_enh_widescreen_active(void) {
    return sh_enh_gpu_3d_active() && g_enh.widescreen;
}

static inline int sh_enh_interp_active(void) {
    return sh_enh_gpu_3d_active() && g_enh.camera_interp;
}

static inline int sh_enh_pip_active(void) {
    return sh_enh_gpu_3d_active() && g_enh.pip_enabled;
}

static inline int sh_enh_input_active(void) {
    return sh_enh_enabled() && (g_enh.mouse_turn || g_enh.gamepad_twin_stick);
}

#endif /* SH_ENH_CONFIG_H */
