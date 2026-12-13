/*
 * enh_pip.h - Atmospheric Squad PIP Helmet-Cams (read-only 12.5 Hz squadmate telemetry).
 *
 * Captures up to 4 non-player squadmates from the current 5-man squad (slots 0..4 or 5..9
 * in 0x00472008) without mutating any simulation, RNG, or animation state.
 */
#ifndef SH_ENH_PIP_H
#define SH_ENH_PIP_H

#include "enh/enh_scene.h"
#include <stdint.h>

#define ENH_PIP_MAX_SLOTS 4

typedef struct EnhPipSlot {
    int       active;
    int       term_idx;        /* 0..9 */
    int       alive;           /* 1 = live 3D feed, 0 = KIA animated static */
    int       in_ca;           /* 1 = squadmate currently in Close Assault */
    int       under_attack;    /* 1 = in_ca or damaged recently */
    int32_t   last_hp;
    double    dmg_alert_until; /* monotonic seconds timestamp */
    char      name[20];

    /* Last composited client-pixel rect for Click-a-PIP-Cam switching. */
    float     screen_x;
    float     screen_y;
    float     screen_w;
    float     screen_h;

    EnhQuad  *quads;
    int       count;
    int       cap;
} EnhPipSlot;

typedef struct EnhPipState {
    EnhPipSlot   slots[ENH_PIP_MAX_SLOTS];
    int          slot_count;
    uint32_t     capture_gen;
    int          in_pip_capture; /* 1 while inside read-only PIP Draw_Hulk capture */
    volatile int switch_req_term;/* -1 = none, 0..9 = pending SP Terminator switch */
} EnhPipState;

extern EnhPipState g_enh_pip;

/* Reset all PIP slot tracking on mission load / scene clear. */
void enh_pip_reset(void);

/* Capture read-only 3D views for up to 4 squadmates (SP) or Co-op teammates (MP).
 * Called once per 12.5 Hz sim tick at the end of Draw_Hulk. */
void enh_pip_capture_all(int player_idx);

/* Monotonic time in seconds (for smooth 60/165+ FPS KIA static & alert border pulse). */
double enh_pip_now_sec(void);

/* Direct SP Terminator switching via F1-F5 or clicking a PIP helmet-cam. */
int  enh_pip_can_switch_sp(void);
void enh_pip_request_switch_term(int term_idx);
void enh_pip_request_switch_squad_slot(int slot_0_to_4);
int  enh_pip_hit_test(int client_x, int client_y);
void enh_pip_poll_switch_request(void);

/* Implemented in renderer_3d.c: read-only Draw_Hulk capture for a squadmate camera. */
void enh_renderer_capture_pip_view(uint32_t *cam);

#endif /* SH_ENH_PIP_H */
