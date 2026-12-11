/*
 * sh_voice_audio_orig.h – Milestone L6: 1:1 C99 Lift of HULKW95.EXE
 * VoiceSpeech Priority Queue & Grammar (0x0041ACD0..0x0041B5E0),
 * 2D Spatial Stereo Pan/Attenuation (0x0040AF30),
 * Ambient Monitor (0x0042AAD0), Motion-Tracker Pling (0x0042B0D0) & Heartbeat (0x0042B1D0).
 */

#ifndef SH_VOICE_AUDIO_ORIG_H
#define SH_VOICE_AUDIO_ORIG_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum ShVoiceEvent {
    SH_VOICE_NONE          = 0,
    SH_VOICE_ORDER_ACK     = 1,  /* ORDR: Affirmative / Moving / Opening */
    SH_VOICE_JAMMED        = 2,  /* WARN: Weapon jammed */
    SH_VOICE_RELOADING     = 3,  /* WARN: Reloading / Out of ammo */
    SH_VOICE_STEALER_SEEN  = 4,  /* WARN: Genestealer sighted */
    SH_VOICE_CLOSE_ASSAULT = 5,  /* BATT: Close Assault clash / battle cry */
    SH_VOICE_STEALER_KILL  = 6,  /* BATT: Target eliminated */
    SH_VOICE_BROTHER_DOWN  = 7,  /* WARN: Brother down! */
    SH_VOICE_VICTORY       = 8,  /* DBRF: Mission accomplished */
    SH_VOICE_DEFEAT        = 9   /* DBRF: Mission failed */
} ShVoiceEvent;

void sh_orig_voice_reset(void);

/* 1:1 lift of Voice_QueueSpeech (0x0041ACE0): priority/cooldown voice queue */
void sh_orig_voice_queue(ShVoiceEvent ev, int term_idx, int priority);

/* 1:1 lift of Voice_HandleQueue (0x0041B200) */
void sh_orig_voice_tick(void);

/* 1:1 lift of Audio_CalcSpatial (0x0040AF30): computes [0..1] gain & [-1..+1] stereo pan */
void sh_orig_audio_calc_spatial(int32_t world_x, int32_t world_y, float *out_gain, float *out_pan);

/* Play a 2D spatialized HULKFX.FRM SFX at world coordinates (x, y) */
void sh_orig_audio_play_3d_sfx(int sfx_id, int32_t world_x, int32_t world_y, float base_gain);

/* 1:1 lift of Audio_AmbientMonitor (0x0042AAD0), Motion-Tracker Pling (0x0042B0D0),
 * and Heartbeat Bip/Bop (0x0042B1D0 / 0x0042B260) */
void sh_orig_audio_ambient_tick(void);

#ifdef __cplusplus
}
#endif

#endif /* SH_VOICE_AUDIO_ORIG_H */
