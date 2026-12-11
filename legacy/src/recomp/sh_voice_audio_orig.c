/*
 * sh_voice_audio_orig.c – Milestone L6: 1:1 C99 Lift of HULKW95.EXE
 * VoiceSpeech Priority Queue, 2D Spatial Stereo Audio, Motion-Tracker Pling & Heartbeat.
 */

#include "recomp/sh_voice_audio_orig.h"

#include "recomp/sh_globals.h"
#include "recomp/sh_hal_bridge.h"
#include "recomp/sh_terminator_orig.h"

#include <stdio.h>
#include <string.h>

typedef struct ShVoiceQueueItem {
    ShVoiceEvent ev;
    int          term_idx;
    int          priority;
} ShVoiceQueueItem;

static ShVoiceQueueItem s_vq[8];
static int              s_vq_count        = 0;
static int              s_voice_cooldown  = 0;
static int              s_pling_timer     = 0;
static int              s_heartbeat_timer = 0;
static int              s_heartbeat_phase = 0;

void sh_orig_voice_reset(void) {
    s_vq_count        = 0;
    s_voice_cooldown  = 0;
    s_pling_timer     = 20;
    s_heartbeat_timer = 15;
    s_heartbeat_phase = 0;
}

void sh_orig_voice_queue(ShVoiceEvent ev, int term_idx, int priority) {
    if (ev == SH_VOICE_NONE) return;
    /* Coalesce identical pending events so voice lines don't spam */
    for (int i = 0; i < s_vq_count; ++i) {
        if (s_vq[i].ev == ev) {
            if (priority > s_vq[i].priority) s_vq[i].priority = priority;
            return;
        }
    }
    if (s_vq_count < 8) {
        s_vq[s_vq_count].ev       = ev;
        s_vq[s_vq_count].term_idx = term_idx;
        s_vq[s_vq_count].priority = priority;
        s_vq_count++;
    } else {
        /* Replace lowest-priority entry if new event has higher priority */
        int low = 0;
        for (int i = 1; i < 8; ++i) {
            if (s_vq[i].priority < s_vq[low].priority) low = i;
        }
        if (priority > s_vq[low].priority) {
            s_vq[low].ev       = ev;
            s_vq[low].term_idx = term_idx;
            s_vq[low].priority = priority;
        }
    }
}

/* Maps voice event + Terminator voice bank ('A'..'E') to verified retail VOICE*.FF WAV clip */
static void play_voice_event_clip(ShVoiceEvent ev, int term_idx) {
    int bank = (term_idx >= 0) ? (term_idx % 5) : 0;
    char letter = (char)('A' + bank);
    char clip[24];
    uint32_t r = sh_rand_raw();

    switch (ev) {
        case SH_VOICE_ORDER_ACK:
            snprintf(clip, sizeof(clip), "ORDR%c%03u.WAV", letter, (unsigned)(1u + (r % 12u)));
            break;
        case SH_VOICE_JAMMED:
            snprintf(clip, sizeof(clip), "WARN%c%03u.WAV", letter, (unsigned)(1u + (r % 8u)));
            break;
        case SH_VOICE_RELOADING:
            snprintf(clip, sizeof(clip), "WARN%c%03u.WAV", letter, (unsigned)(10u + (r % 8u)));
            break;
        case SH_VOICE_STEALER_SEEN:
            snprintf(clip, sizeof(clip), "WARN%c%03u.WAV", letter, (unsigned)(20u + (r % 12u)));
            break;
        case SH_VOICE_CLOSE_ASSAULT:
            snprintf(clip, sizeof(clip), "BATT%c%03u.WAV", letter, (unsigned)(1u + (r % 14u)));
            break;
        case SH_VOICE_STEALER_KILL:
            snprintf(clip, sizeof(clip), "BATT%c%03u.WAV", letter, (unsigned)(16u + (r % 14u)));
            break;
        case SH_VOICE_BROTHER_DOWN:
            snprintf(clip, sizeof(clip), "WARN%c%03u.WAV", letter, (unsigned)(40u + (r % 10u)));
            break;
        case SH_VOICE_VICTORY:
            snprintf(clip, sizeof(clip), "DBRF%c%03u.WAV", letter, (unsigned)(1u + (r % 6u)));
            break;
        case SH_VOICE_DEFEAT:
            snprintf(clip, sizeof(clip), "DBRF%c%03u.WAV", letter, (unsigned)(8u + (r % 6u)));
            break;
        default:
            return;
    }

    sh_hal_play_voice_wav(bank, clip);
}

void sh_orig_voice_tick(void) {
    if (s_voice_cooldown > 0) {
        s_voice_cooldown--;
        return;
    }
    if (s_vq_count <= 0) return;

    int best = 0;
    for (int i = 1; i < s_vq_count; ++i) {
        if (s_vq[i].priority > s_vq[best].priority) best = i;
    }
    ShVoiceQueueItem item = s_vq[best];
    for (int i = best; i + 1 < s_vq_count; ++i) {
        s_vq[i] = s_vq[i + 1];
    }
    s_vq_count--;

    play_voice_event_clip(item.ev, item.term_idx);
    s_voice_cooldown = 28; /* ~2.0 s cooldown between spoken phrases */
}

/* 1:1 lift of Audio_CalcSpatial (0x0040AF30) */
void sh_orig_audio_calc_spatial(int32_t world_x, int32_t world_y, float *out_gain, float *out_pan) {
    float gain = 1.0f;
    float pan  = 0.0f;

    if (g_sh.ActiveTermPtr) {
        int32_t dx = world_x - g_sh.ActiveTermPtr->Cmn.X;
        int32_t dy = world_y - g_sh.ActiveTermPtr->Cmn.Y;
        int32_t dist = sh_dist_frac16(0, 0, dx, dy);
        float tiles = (float)dist / 65536.0f;

        if (tiles <= 1.0f) {
            gain = 1.0f;
        } else if (tiles >= 14.0f) {
            gain = 0.0f;
        } else {
            gain = 1.0f - (tiles - 1.0f) / 13.0f;
        }

        if (dist > 0x2000) {
            int cam_ang = (int)(g_sh.ActiveTermPtr->Cmn.Flags & 0xFFu);
            /* Camera right vector = (cos(ang), sin(ang)) since forward = (sin(ang), -cos(ang)) */
            int32_t rx = sh_cos_angle8(cam_ang);
            int32_t ry = sh_sin_angle8(cam_ang);
            float right_dot = ((float)dx * (float)rx + (float)dy * (float)ry) / (65536.0f * (float)dist);
            if (right_dot < -1.0f) right_dot = -1.0f;
            if (right_dot >  1.0f) right_dot =  1.0f;
            pan = right_dot;
        }
    }

    if (out_gain) *out_gain = gain;
    if (out_pan)  *out_pan  = pan;
}

void sh_orig_audio_play_3d_sfx(int sfx_id, int32_t world_x, int32_t world_y, float base_gain) {
    float g = 1.0f, p = 0.0f;
    sh_orig_audio_calc_spatial(world_x, world_y, &g, &p);
    float final_gain = base_gain * g;
    if (final_gain >= 0.04f) {
        sh_hal_play_sfx(sfx_id, final_gain, p);
    }
}

/* 1:1 lift of Audio_AmbientMonitor (0x0042AAD0), Motion-Tracker Pling (0x0042B0D0),
 * and Heartbeat Bip/Bop (0x0042B1D0 / 0x0042B260) */
void sh_orig_audio_ambient_tick(void) {
    ShTerminator *t = g_sh.ActiveTermPtr;
    if (!t || (t->Cmn.Flags & 0x80800000u) != 0x80000000u) return;

    /* 1. Motion-tracker proximity pling (0x0042B0D0): faster ping as nearest Stealer closes in */
    int32_t min_d = 0x7FFFFFFF;
    for (int i = 0; i < SH_MAX_STEALERS; ++i) {
        const ShStealer *st = &g_sh.Stealers[i];
        if ((st->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
        int32_t d = sh_dist_frac16(t->Cmn.X, t->Cmn.Y, st->Cmn.X, st->Cmn.Y);
        if (d < min_d) min_d = d;
    }

    if (min_d < 0x000A0000) { /* Within 10 tiles */
        if (s_pling_timer > 0) {
            s_pling_timer--;
        } else {
            int tile_d = min_d >> 16;
            int period = 8 + tile_d * 3; /* 8 ticks at 0 tiles -> 38 ticks at 10 tiles */
            s_pling_timer = period;
            float vol = 0.28f + (10 - tile_d) * 0.03f;
            if (vol > 0.55f) vol = 0.55f;
            sh_hal_play_sfx(27, vol, -0.35f); /* Scanner blip SFX (left-panned toward scanner) */
        }
    }

    /* 2. Heartbeat bip/bop during Close Assault or low attrition (0x0042B1D0 / 0x0042B260) */
    int stressed = ((t->Cmn.Flags & 0x00100000u) != 0) || (t->Attrition < 64);
    if (stressed) {
        if (s_heartbeat_timer > 0) {
            s_heartbeat_timer--;
        } else {
            s_heartbeat_phase ^= 1;
            int sfx = s_heartbeat_phase ? 28 : 29;
            sh_hal_play_sfx(sfx, 0.35f, 0.0f);
            s_heartbeat_timer = s_heartbeat_phase ? 4 : 11; /* Authentic lub-dub cadence */
        }
    }
}
