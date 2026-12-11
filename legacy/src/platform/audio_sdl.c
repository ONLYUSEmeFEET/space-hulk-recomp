/*
 * audio_sdl.c – Native Windows 11 SDL2 44.1 kHz stereo S16 audio mixer.
 *               Replaces DSOUND.DLL (0x004298B9) and WINMM.dll!timeSetEvent
 *               (0x004296A0..0x00429A50) with independent Music/SFX/Voice sliders.
 *               Frees old PCM buffers outside the SDL audio lock to prevent stalls.
 */

#include "audio_sdl.h"

#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SH_AUDIO_OUT_RATE    44100
#define SH_AUDIO_SFX_SLOTS   16
#define SH_AUDIO_TOTAL_SLOTS (2 + SH_AUDIO_SFX_SLOTS) /* 0=Music, 1=Voice, 2..17=SFX */

typedef struct MixerChannel {
    int        active;
    int        loop;
    ShAudioBus bus;
    uint32_t   gen;         /* Monotonic birth generation for oldest-SFX stealing */
    int16_t   *samples;
    uint32_t   frame_count;
    uint16_t   channels;
    double     pos;
    double     step;
    float      vol_l;
    float      vol_r;
} MixerChannel;

static SDL_AudioDeviceID s_dev = 0;
static MixerChannel      s_ch[SH_AUDIO_TOTAL_SLOTS];
static uint32_t          s_next_gen   = 1;
static float             s_vol_master = 1.0f;
static float             s_vol_music  = 0.8f;
static float             s_vol_sfx    = 0.9f;
static float             s_vol_voice  = 1.0f;

static int clamp_i(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static float clamp_f(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static float bus_gain(ShAudioBus bus) {
    switch (bus) {
        case SH_BUS_MUSIC: return s_vol_master * s_vol_music;
        case SH_BUS_VOICE: return s_vol_master * s_vol_voice;
        case SH_BUS_SFX:   return s_vol_master * s_vol_sfx;
        default:           return s_vol_master;
    }
}

static void SDLCALL audio_callback(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    if (len <= 0) return;
    int frames = len / (int)(2 * sizeof(int16_t));
    int16_t *out = (int16_t *)stream;
    memset(out, 0, (size_t)len);

    for (int f = 0; f < frames; ++f) {
        float acc_l = 0.0f;
        float acc_r = 0.0f;
        for (int i = 0; i < SH_AUDIO_TOTAL_SLOTS; ++i) {
            MixerChannel *c = &s_ch[i];
            if (!c->active || !c->samples || c->frame_count == 0) continue;

            uint32_t idx = (uint32_t)c->pos;
            if (idx >= c->frame_count) {
                if (c->loop) {
                    c->pos = fmod(c->pos, (double)c->frame_count);
                    idx = (uint32_t)c->pos;
                } else {
                    c->active = 0;
                    continue;
                }
            }
            uint32_t idx2 = (idx + 1u < c->frame_count) ? (idx + 1u) : (c->loop ? 0u : idx);
            float frac = (float)(c->pos - (double)idx);

            float sl, sr;
            if (c->channels == 2) {
                float l0 = c->samples[idx * 2u + 0u];
                float r0 = c->samples[idx * 2u + 1u];
                float l1 = c->samples[idx2 * 2u + 0u];
                float r1 = c->samples[idx2 * 2u + 1u];
                sl = l0 + (l1 - l0) * frac;
                sr = r0 + (r1 - r0) * frac;
            } else {
                float m0 = c->samples[idx];
                float m1 = c->samples[idx2];
                sl = sr = m0 + (m1 - m0) * frac;
            }

            float g = bus_gain(c->bus);
            acc_l += sl * c->vol_l * g;
            acc_r += sr * c->vol_r * g;

            c->pos += c->step;
            if (c->pos >= (double)c->frame_count) {
                if (c->loop) {
                    c->pos = fmod(c->pos, (double)c->frame_count);
                } else {
                    c->active = 0;
                }
            }
        }
        if (acc_l >  32767.0f) acc_l =  32767.0f;
        if (acc_l < -32768.0f) acc_l = -32768.0f;
        if (acc_r >  32767.0f) acc_r =  32767.0f;
        if (acc_r < -32768.0f) acc_r = -32768.0f;
        out[f * 2 + 0] = (int16_t)acc_l;
        out[f * 2 + 1] = (int16_t)acc_r;
    }
}

int sh_audio_init(const ShConfig *cfg) {
    if (s_dev != 0) sh_audio_shutdown();
    memset(s_ch, 0, sizeof(s_ch));
    s_next_gen = 1;
    if (cfg) {
        sh_audio_set_volumes(cfg->master_volume, cfg->music_volume, cfg->sfx_volume, cfg->voice_volume);
    }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "[audio] SDL_InitSubSystem(AUDIO) failed: %s\n", SDL_GetError());
        return -1;
    }
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq     = SH_AUDIO_OUT_RATE;
    want.format   = AUDIO_S16SYS;
    want.channels = 2;
    want.samples  = 1024;
    want.callback = audio_callback;

    s_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (s_dev == 0) {
        fprintf(stderr, "[audio] SDL_OpenAudioDevice failed (continuing muted): %s\n", SDL_GetError());
        return -2;
    }
    SDL_PauseAudioDevice(s_dev, 0);
    return 0;
}

void sh_audio_shutdown(void) {
    int16_t *to_free[SH_AUDIO_TOTAL_SLOTS];
    memset(to_free, 0, sizeof(to_free));

    if (s_dev) {
        SDL_LockAudioDevice(s_dev);
        for (int i = 0; i < SH_AUDIO_TOTAL_SLOTS; ++i) {
            to_free[i] = s_ch[i].samples;
            memset(&s_ch[i], 0, sizeof(s_ch[i]));
        }
        SDL_UnlockAudioDevice(s_dev);
        SDL_CloseAudioDevice(s_dev);
        s_dev = 0;
    } else {
        for (int i = 0; i < SH_AUDIO_TOTAL_SLOTS; ++i) {
            to_free[i] = s_ch[i].samples;
            memset(&s_ch[i], 0, sizeof(s_ch[i]));
        }
    }
    for (int i = 0; i < SH_AUDIO_TOTAL_SLOTS; ++i) {
        free(to_free[i]);
    }
}

void sh_audio_set_volumes(int master, int music, int sfx, int voice) {
    float fm = (float)clamp_i(master, 0, 100) / 100.0f;
    float fu = (float)clamp_i(music,  0, 100) / 100.0f;
    float fs = (float)clamp_i(sfx,    0, 100) / 100.0f;
    float fv = (float)clamp_i(voice,  0, 100) / 100.0f;
    if (s_dev) SDL_LockAudioDevice(s_dev);
    s_vol_master = fm;
    s_vol_music  = fu;
    s_vol_sfx    = fs;
    s_vol_voice  = fv;
    if (s_dev) SDL_UnlockAudioDevice(s_dev);
}

int sh_audio_play_wav(ShAudioBus bus, const ShWavInfo *wav, float volume, float pan, int loop) {
    /* Muted / headless mode: return cleanly without pinning active channels */
    if (s_dev == 0) return -10;
    if (!wav || !wav->pcm_data || wav->pcm_size == 0 || wav->audio_format != 1) return -1;
    if (wav->sample_rate == 0) return -1;
    if (wav->channels != 1 && wav->channels != 2) return -2;
    if (wav->bits_per_sample != 8 && wav->bits_per_sample != 16) return -3;

    uint32_t bytes_per_sample = wav->bits_per_sample / 8u;
    uint32_t frame_bytes = bytes_per_sample * wav->channels;
    uint32_t frames = wav->pcm_size / frame_bytes;
    if (frames == 0) return -4;

    int16_t *pcm16 = (int16_t *)malloc((size_t)frames * wav->channels * sizeof(int16_t));
    if (!pcm16) return -5;

    size_t total_samples = (size_t)frames * wav->channels;
    if (wav->bits_per_sample == 16) {
        for (size_t i = 0; i < total_samples; ++i) {
            uint16_t u = (uint16_t)wav->pcm_data[i * 2u] |
                         ((uint16_t)wav->pcm_data[i * 2u + 1u] << 8);
            pcm16[i] = (int16_t)u;
        }
    } else {
        for (size_t i = 0; i < total_samples; ++i) {
            int v = ((int)wav->pcm_data[i] - 128) << 8;
            pcm16[i] = (int16_t)v;
        }
    }

    volume = clamp_f(volume, 0.0f, 1.5f);
    pan    = clamp_f(pan, -1.0f, 1.0f);
    float vl = volume * (pan <= 0.0f ? 1.0f : (1.0f - pan));
    float vr = volume * (pan >= 0.0f ? 1.0f : (1.0f + pan));

    int16_t *old_samples = NULL;
    SDL_LockAudioDevice(s_dev);
    int slot = -1;
    if (bus == SH_BUS_MUSIC) {
        slot = 0;
    } else if (bus == SH_BUS_VOICE) {
        slot = 1;
    } else {
        int oldest_slot = 2;
        uint32_t oldest_gen = 0xFFFFFFFFu;
        for (int i = 2; i < SH_AUDIO_TOTAL_SLOTS; ++i) {
            if (!s_ch[i].active) { slot = i; break; }
            if (s_ch[i].gen < oldest_gen) {
                oldest_gen = s_ch[i].gen;
                oldest_slot = i;
            }
        }
        if (slot < 0) slot = oldest_slot;
    }

    old_samples = s_ch[slot].samples;
    s_ch[slot].active      = 1;
    s_ch[slot].loop        = loop ? 1 : 0;
    s_ch[slot].bus         = bus;
    s_ch[slot].gen         = s_next_gen++;
    s_ch[slot].samples     = pcm16;
    s_ch[slot].frame_count = frames;
    s_ch[slot].channels    = wav->channels;
    s_ch[slot].pos         = 0.0;
    s_ch[slot].step        = (double)wav->sample_rate / (double)SH_AUDIO_OUT_RATE;
    s_ch[slot].vol_l       = vl;
    s_ch[slot].vol_r       = vr;
    SDL_UnlockAudioDevice(s_dev);

    free(old_samples); /* Always free outside the SDL audio device lock */
    return slot;
}

void sh_audio_stop_bus(ShAudioBus bus) {
    if (!s_dev) return;
    int16_t *to_free[SH_AUDIO_TOTAL_SLOTS];
    memset(to_free, 0, sizeof(to_free));

    SDL_LockAudioDevice(s_dev);
    for (int i = 0; i < SH_AUDIO_TOTAL_SLOTS; ++i) {
        if (s_ch[i].bus == bus) {
            to_free[i] = s_ch[i].samples;
            memset(&s_ch[i], 0, sizeof(s_ch[i]));
        }
    }
    SDL_UnlockAudioDevice(s_dev);

    for (int i = 0; i < SH_AUDIO_TOTAL_SLOTS; ++i) {
        free(to_free[i]);
    }
}

int sh_audio_is_bus_playing(ShAudioBus bus) {
    if (!s_dev) return 0;
    int playing = 0;
    SDL_LockAudioDevice(s_dev);
    for (int i = 0; i < SH_AUDIO_TOTAL_SLOTS; ++i) {
        if (s_ch[i].bus == bus && s_ch[i].active) {
            playing = 1;
            break;
        }
    }
    SDL_UnlockAudioDevice(s_dev);
    return playing;
}
