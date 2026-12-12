/*
 * shim_dsound.c - DirectSound (DX2/3-era) emulated with a software mixer on SDL2 audio.
 *
 * Guest usage confirmed in Ghidra:
 *   0x004298B0  DirectSoundCreate(NULL) + IDirectSound::SetCooperativeLevel(hwnd, DSSCL_PRIORITY)
 *   0x00429C40  CreateSoundBuffer(DSBUFFERDESC{0x14, flags 0xE0 = CTRLPAN|CTRLVOLUME|CTRLFREQUENCY})
 *               for streaming (music / speech / TGV), refilled from a WinMM timer (0x0042A030) via
 *               GetCurrentPosition + Lock/Unlock
 *   0x0040AA50  DuplicateSoundBuffer per SFX voice, then SetVolume/SetPan/SetFrequency/Play,
 *               GetStatus/GetCurrentPosition to pick a voice to steal
 * Secondary buffers are mixed in the SDL audio callback. Play cursors advance with the
 * mixer, so the guest's own streaming logic sees a real, monotonic audio clock.
 */
#include "host/shims.h"
#include "host/host_config.h"
#include "host/low_alloc.h"
#include "host/hostlog.h"

#include <SDL.h>

#include <mmsystem.h>
#include <dsound.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MIX_RATE     44100
#define MAX_BUFFERS  128

typedef struct PcmStore {
    LONG     ref;
    uint8_t *data;
    DWORD    bytes;
} PcmStore;

typedef struct DSBuf {
    void       **vtbl;
    LONG         ref;
    PcmStore    *pcm;
    WAVEFORMATEX fmt;
    DWORD        flags;
    int          playing, looping;
    double       pos;          /* in sample frames (end of last mixed block) */
    double       prev_pos;     /* in sample frames (start of last mixed block) */
    double       block_frames; /* sample frames mixed in last block */
    LARGE_INTEGER mix_qpc;     /* QPC timestamp of last mix_cb */
    DWORD        freq;         /* playback rate (Hz) */
    LONG         volume;       /* hundredths of dB, 0 .. -10000 */
    LONG         pan;          /* -10000 .. 10000 */
    int          is_primary;
} DSBuf;

typedef struct DSObj {
    void **vtbl;
    LONG   ref;
} DSObj;

static DSObj *s_ds;
static DSBuf *s_bufs[MAX_BUFFERS];
static SDL_mutex *s_mx;
static SDL_AudioDeviceID s_dev;
static int s_audio_ok;
static LARGE_INTEGER s_qpc_freq;

/* ------------------------------------------------------------------------- */
/* Mixer                                                                      */
/* ------------------------------------------------------------------------- */

static float db_to_gain(LONG hundredths) {
    if (hundredths <= -10000) return 0.0f;
    return powf(10.0f, (float)hundredths / 2000.0f);
}

static DWORD frame_bytes(const DSBuf *b) { return (DWORD)b->fmt.nBlockAlign ? b->fmt.nBlockAlign : 1; }
static DWORD total_frames(const DSBuf *b) { return b->pcm ? b->pcm->bytes / frame_bytes(b) : 0; }

static void sample_at(const DSBuf *b, DWORD frame, float *l, float *r) {
    const uint8_t *p = b->pcm->data + frame * frame_bytes(b);
    if (b->fmt.wBitsPerSample == 8) {
        float a = ((int)p[0] - 128) / 128.0f;
        float c = b->fmt.nChannels == 2 ? ((int)p[1] - 128) / 128.0f : a;
        *l = a;
        *r = c;
    } else {
        float a = (int16_t)(p[0] | (p[1] << 8)) / 32768.0f;
        float c = b->fmt.nChannels == 2 ? (int16_t)(p[2] | (p[3] << 8)) / 32768.0f : a;
        *l = a;
        *r = c;
    }
}

static float buf_host_gain(const DSBuf *b) {
    if (g_host.deterministic || g_host.replay_path[0]) return 1.0f;
    float master = (float)g_cfg.master_volume / 100.0f;
    int cat = g_cfg.sfx_volume;
    if (b->flags == 0xE0u && b->fmt.nSamplesPerSec == 44100u && b->fmt.nChannels == 2u &&
        b->pcm && b->pcm->bytes == 131072u) {
        cat = g_cfg.music_volume;
    } else if (b->flags == 0xE0u && b->fmt.nSamplesPerSec == 22050u && b->fmt.nChannels == 1u &&
               b->pcm && b->pcm->bytes == 49152u) {
        cat = g_cfg.voice_volume;
    } else if (b->flags == 0x80u && b->fmt.nSamplesPerSec == 22050u && b->fmt.nChannels == 2u &&
               b->pcm && b->pcm->bytes == 352800u) {
        cat = 100;
    }
    return master * ((float)cat / 100.0f);
}

static void SDLCALL mix_cb(void *user, Uint8 *stream, int len) {
    (void)user;
    int frames = len / 4;
    static float acc[8192 * 2];
    if (frames > 8192) frames = 8192;
    memset(acc, 0, (size_t)frames * 2 * sizeof(float));
    LARGE_INTEGER now_qpc;
    QueryPerformanceCounter(&now_qpc);
    SDL_LockMutex(s_mx);
    for (int i = 0; i < MAX_BUFFERS; ++i) {
        DSBuf *b = s_bufs[i];
        if (!b || !b->playing || b->is_primary || !b->pcm) continue;
        DWORD n = total_frames(b);
        if (n == 0) continue;
        float g = db_to_gain(b->volume) * buf_host_gain(b);
        float gl = g * (b->pan > 0 ? db_to_gain(-b->pan) : 1.0f);
        float gr = g * (b->pan < 0 ? db_to_gain(b->pan) : 1.0f);
        double step = (double)b->freq / (double)MIX_RATE;
        double start_pos = b->pos;
        for (int f = 0; f < frames; ++f) {
            DWORD idx = (DWORD)b->pos;
            float l, r;
            sample_at(b, idx, &l, &r);
            acc[f * 2] += l * gl;
            acc[f * 2 + 1] += r * gr;
            b->pos += step;
            if (b->pos >= (double)n) {
                if (b->looping) b->pos = fmod(b->pos, (double)n);
                else {
                    b->playing = 0;
                    b->pos = 0;
                    break;
                }
            }
        }
        if (b->playing) {
            b->prev_pos = start_pos;
            b->block_frames = (double)frames * step;
            b->mix_qpc = now_qpc;
        } else {
            b->prev_pos = b->pos;
            b->block_frames = 0.0;
            b->mix_qpc.QuadPart = 0;
        }
    }
    SDL_UnlockMutex(s_mx);
    int16_t *out = (int16_t *)stream;
    for (int f = 0; f < frames * 2; ++f) {
        float v = acc[f] * 32767.0f;
        if (v > 32767.0f) v = 32767.0f;
        if (v < -32768.0f) v = -32768.0f;
        out[f] = (int16_t)v;
    }
    if (frames * 4 < len) memset(stream + frames * 4, 0, (size_t)(len - frames * 4));
}

static void ensure_audio(void) {
    if (s_mx) return;
    QueryPerformanceFrequency(&s_qpc_freq);
    s_mx = SDL_CreateMutex();
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        hl_log("dsound: SDL audio init failed: %s (running silent)", SDL_GetError());
        return;
    }
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = MIX_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 512;
    want.callback = mix_cb;
    s_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!s_dev) {
        hl_log("dsound: SDL_OpenAudioDevice failed: %s (running silent)", SDL_GetError());
        return;
    }
    SDL_PauseAudioDevice(s_dev, 0);
    s_audio_ok = 1;
    hl_log("dsound: SDL audio %d Hz, %d ch, %d samples", have.freq, have.channels, have.samples);
}

static void register_buf(DSBuf *b) {
    SDL_LockMutex(s_mx);
    for (int i = 0; i < MAX_BUFFERS; ++i) {
        if (!s_bufs[i]) {
            s_bufs[i] = b;
            SDL_UnlockMutex(s_mx);
            return;
        }
    }
    SDL_UnlockMutex(s_mx);
    hl_fatal("dsound: more than %d sound buffers", MAX_BUFFERS);
}

/* ------------------------------------------------------------------------- */
/* IDirectSoundBuffer                                                         */
/* ------------------------------------------------------------------------- */

#define UNIMPL(iface, idx, mname)                                                      \
    static HRESULT WINAPI iface##_unimpl_##idx(void *self) {                           \
        (void)self;                                                                    \
        hl_fatal("Unimplemented %s::%s (vtable slot %d, offset 0x%X) called by guest", \
                 #iface, mname, idx, (idx) * 4);                                       \
    }

static HRESULT WINAPI buf_QueryInterface(DSBuf *self, REFIID riid, void **out) {
    (void)self; (void)riid;
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI buf_AddRef(DSBuf *self) { return (ULONG)InterlockedIncrement(&self->ref); }
static ULONG WINAPI buf_Release(DSBuf *self) {
    LONG r = InterlockedDecrement(&self->ref);
    if (r == 0) {
        SDL_LockMutex(s_mx);
        for (int i = 0; i < MAX_BUFFERS; ++i)
            if (s_bufs[i] == self) s_bufs[i] = NULL;
        SDL_UnlockMutex(s_mx);
        if (self->pcm && InterlockedDecrement(&self->pcm->ref) == 0) {
            sh_low_free(self->pcm->data);
            free(self->pcm);
        }
        sh_low_free(self);
    }
    return (ULONG)(r < 0 ? 0 : r);
}
static HRESULT WINAPI buf_GetCaps(DSBuf *self, DSBCAPS *caps) {
    caps->dwFlags = self->flags;
    caps->dwBufferBytes = self->pcm ? self->pcm->bytes : 0;
    caps->dwUnlockTransferRate = 0;
    caps->dwPlayCpuOverhead = 0;
    return DS_OK;
}
static HRESULT WINAPI buf_GetCurrentPosition(DSBuf *self, DWORD *play, DWORD *write) {
    SDL_LockMutex(s_mx);
    DWORD fb = frame_bytes(self);
    DWORD bytes = self->pcm ? self->pcm->bytes : 0;
    double cur_pos = self->pos;
    if (self->playing && !g_host.deterministic && self->mix_qpc.QuadPart != 0 &&
        s_qpc_freq.QuadPart != 0 && self->block_frames > 0.0) {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        double dt = (double)(now.QuadPart - self->mix_qpc.QuadPart) / (double)s_qpc_freq.QuadPart;
        if (dt < 0.0) dt = 0.0;
        double adv = dt * (double)self->freq;
        if (adv > self->block_frames) adv = self->block_frames;
        cur_pos = self->prev_pos + adv;
        DWORD n = total_frames(self);
        if (n > 0) {
            if (self->looping) cur_pos = fmod(cur_pos, (double)n);
            else if (cur_pos >= (double)n) cur_pos = (double)(n - 1);
        }
    }
    DWORD p = (DWORD)cur_pos * fb;
    if (bytes) p %= bytes;
    /* While playing, the write cursor leads the play cursor by ~15 ms like a typical driver.
     * A stopped buffer reports write == play (TGV pre-fill at 0x004018B0 depends on this). */
    DWORD lead = self->playing ? (self->fmt.nAvgBytesPerSec * 15 / 1000 + fb - 1) / fb * fb : 0;
    SDL_UnlockMutex(s_mx);
    if (play) *play = p;
    if (write) *write = bytes ? (p + lead) % bytes : 0;
    return DS_OK;
}
static HRESULT WINAPI buf_GetFormat(DSBuf *self, WAVEFORMATEX *fmt, DWORD size, DWORD *written) {
    DWORD n = size < sizeof(WAVEFORMATEX) ? size : (DWORD)sizeof(WAVEFORMATEX);
    if (fmt) memcpy(fmt, &self->fmt, n);
    if (written) *written = sizeof(WAVEFORMATEX);
    return DS_OK;
}
static HRESULT WINAPI buf_GetVolume(DSBuf *self, LONG *v) { *v = self->volume; return DS_OK; }
static HRESULT WINAPI buf_GetPan(DSBuf *self, LONG *v) { *v = self->pan; return DS_OK; }
static HRESULT WINAPI buf_GetFrequency(DSBuf *self, DWORD *v) { *v = self->freq; return DS_OK; }
static HRESULT WINAPI buf_GetStatus(DSBuf *self, DWORD *st) {
    SDL_LockMutex(s_mx);
    *st = (self->playing ? DSBSTATUS_PLAYING : 0) | (self->playing && self->looping ? DSBSTATUS_LOOPING : 0);
    SDL_UnlockMutex(s_mx);
    return DS_OK;
}
UNIMPL(buf, 10, "Initialize")
static HRESULT WINAPI buf_Lock(DSBuf *self, DWORD off, DWORD bytes, void **p1, DWORD *n1, void **p2, DWORD *n2,
                               DWORD flags) {
    DWORD size = self->pcm ? self->pcm->bytes : 0;
    if (size == 0) return DSERR_INVALIDPARAM;
    if (flags & DSBLOCK_FROMWRITECURSOR) buf_GetCurrentPosition(self, NULL, &off);
    if (flags & DSBLOCK_ENTIREBUFFER) bytes = size;
    if (off >= size || bytes > size) return DSERR_INVALIDPARAM;
    *p1 = self->pcm->data + off;
    if (off + bytes <= size) {
        *n1 = bytes;
        if (p2) *p2 = NULL;
        if (n2) *n2 = 0;
    } else {
        *n1 = size - off;
        if (p2) *p2 = self->pcm->data;
        if (n2) *n2 = bytes - (size - off);
    }
    return DS_OK;
}
static HRESULT WINAPI buf_Play(DSBuf *self, DWORD r1, DWORD prio, DWORD flags) {
    (void)r1; (void)prio;
    SDL_LockMutex(s_mx);
    self->playing = 1;
    self->looping = (flags & DSBPLAY_LOOPING) != 0;
    self->prev_pos = self->pos;
    self->block_frames = 0.0;
    self->mix_qpc.QuadPart = 0;
    SDL_UnlockMutex(s_mx);
    return DS_OK;
}
static HRESULT WINAPI buf_SetCurrentPosition(DSBuf *self, DWORD pos) {
    SDL_LockMutex(s_mx);
    self->pos = (double)(pos / frame_bytes(self));
    self->prev_pos = self->pos;
    self->block_frames = 0.0;
    self->mix_qpc.QuadPart = 0;
    SDL_UnlockMutex(s_mx);
    return DS_OK;
}
static HRESULT WINAPI buf_SetFormat(DSBuf *self, const WAVEFORMATEX *fmt) {
    /* Only meaningful on the primary buffer; the host mixer output format is independent. */
    if (!fmt) return DSERR_INVALIDPARAM;
    memcpy(&self->fmt, fmt, sizeof(PCMWAVEFORMAT));
    hl_log("IDirectSoundBuffer::SetFormat(%lu Hz, %u-bit, %u ch)%s", (unsigned long)fmt->nSamplesPerSec,
           fmt->wBitsPerSample, fmt->nChannels, self->is_primary ? " [primary]" : "");
    return DS_OK;
}
static HRESULT WINAPI buf_SetVolume(DSBuf *self, LONG v) {
    if (v > 0) v = 0;
    if (v < -10000) v = -10000;
    self->volume = v;
    return DS_OK;
}
static HRESULT WINAPI buf_SetPan(DSBuf *self, LONG v) {
    if (v > 10000) v = 10000;
    if (v < -10000) v = -10000;
    self->pan = v;
    return DS_OK;
}
static HRESULT WINAPI buf_SetFrequency(DSBuf *self, DWORD f) {
    self->freq = f ? f : self->fmt.nSamplesPerSec;
    return DS_OK;
}
static HRESULT WINAPI buf_Stop(DSBuf *self) {
    SDL_LockMutex(s_mx);
    self->playing = 0;
    self->prev_pos = self->pos;
    self->block_frames = 0.0;
    self->mix_qpc.QuadPart = 0;
    SDL_UnlockMutex(s_mx);
    return DS_OK;
}
static HRESULT WINAPI buf_Unlock(DSBuf *self, void *p1, DWORD n1, void *p2, DWORD n2) {
    (void)self; (void)p1; (void)n1; (void)p2; (void)n2;
    return DS_OK;
}
static HRESULT WINAPI buf_Restore(DSBuf *self) { (void)self; return DS_OK; }

static void *s_buf_vtbl[] = {
    (void *)buf_QueryInterface, (void *)buf_AddRef, (void *)buf_Release, (void *)buf_GetCaps,
    (void *)buf_GetCurrentPosition, (void *)buf_GetFormat, (void *)buf_GetVolume, (void *)buf_GetPan,
    (void *)buf_GetFrequency, (void *)buf_GetStatus, (void *)buf_unimpl_10, (void *)buf_Lock,
    (void *)buf_Play, (void *)buf_SetCurrentPosition, (void *)buf_SetFormat, (void *)buf_SetVolume,
    (void *)buf_SetPan, (void *)buf_SetFrequency, (void *)buf_Stop, (void *)buf_Unlock,
    (void *)buf_Restore,
};

/* ------------------------------------------------------------------------- */
/* IDirectSound                                                               */
/* ------------------------------------------------------------------------- */

static HRESULT WINAPI ds_QueryInterface(DSObj *self, REFIID riid, void **out) {
    (void)self; (void)riid;
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ds_AddRef(DSObj *self) { return (ULONG)InterlockedIncrement(&self->ref); }
static ULONG WINAPI ds_Release(DSObj *self) {
    LONG r = InterlockedDecrement(&self->ref);
    return (ULONG)(r < 0 ? 0 : r);
}
static HRESULT WINAPI ds_CreateSoundBuffer(DSObj *self, DSBUFFERDESC *d, DSBuf **out, IUnknown *unk) {
    (void)self; (void)unk;
#ifdef _WIN64
    const uint32_t *u = (const uint32_t *)d;
    DWORD dflags = u[1];
    DWORD dbytes = u[2];
    const WAVEFORMATEX *dwfx = (const WAVEFORMATEX *)(uintptr_t)u[4];
#else
    DWORD dflags = d->dwFlags;
    DWORD dbytes = d->dwBufferBytes;
    const WAVEFORMATEX *dwfx = d->lpwfxFormat;
#endif
    DSBuf *b = (DSBuf *)sh_low_calloc(1, sizeof(*b));
    b->vtbl = s_buf_vtbl;
    b->ref = 1;
    b->flags = dflags;
    if (dflags & DSBCAPS_PRIMARYBUFFER) {
        b->is_primary = 1;
        b->fmt.wFormatTag = WAVE_FORMAT_PCM;
        b->fmt.nChannels = 2;
        b->fmt.nSamplesPerSec = 22050;
        b->fmt.wBitsPerSample = 16;
        b->fmt.nBlockAlign = 4;
        b->fmt.nAvgBytesPerSec = 22050 * 4;
    } else {
        if (!dwfx || dwfx->wFormatTag != WAVE_FORMAT_PCM) {
            hl_fatal("dsound: CreateSoundBuffer with non-PCM format");
        }
        memcpy(&b->fmt, dwfx, sizeof(PCMWAVEFORMAT));
        b->fmt.cbSize = 0;
        b->pcm = (PcmStore *)calloc(1, sizeof(PcmStore));
        b->pcm->ref = 1;
        b->pcm->bytes = dbytes;
        b->pcm->data = (uint8_t *)sh_low_malloc(dbytes ? dbytes : 1);
        memset(b->pcm->data, b->fmt.wBitsPerSample == 8 ? 0x80 : 0, dbytes);
    }
    b->freq = b->fmt.nSamplesPerSec;
    register_buf(b);
    *out = b;
    hl_log("IDirectSound::CreateSoundBuffer(flags=0x%08lX, %lu bytes, %lu Hz %u-bit %u ch) -> %p",
           (unsigned long)dflags, (unsigned long)dbytes, (unsigned long)b->fmt.nSamplesPerSec,
           b->fmt.wBitsPerSample, b->fmt.nChannels, (void *)b);
    return DS_OK;
}
static HRESULT WINAPI ds_GetCaps(DSObj *self, DSCAPS *caps) {
    (void)self;
    DWORD size = caps->dwSize;
    memset(caps, 0, size);
    caps->dwSize = size;
    caps->dwFlags = DSCAPS_EMULDRIVER | DSCAPS_PRIMARY16BIT | DSCAPS_PRIMARYSTEREO | DSCAPS_SECONDARY16BIT |
                    DSCAPS_SECONDARY8BIT | DSCAPS_SECONDARYSTEREO | DSCAPS_SECONDARYMONO;
    caps->dwMinSecondarySampleRate = 100;
    caps->dwMaxSecondarySampleRate = 100000;
    return DS_OK;
}
static HRESULT WINAPI ds_DuplicateSoundBuffer(DSObj *self, DSBuf *src, DSBuf **out) {
    (void)self;
    if (!src || src->is_primary) return DSERR_INVALIDPARAM;
    DSBuf *b = (DSBuf *)sh_low_calloc(1, sizeof(*b));
    *b = *src;
    b->ref = 1;
    b->playing = 0;
    b->looping = 0;
    b->pos = 0;
    b->prev_pos = 0;
    b->block_frames = 0.0;
    b->mix_qpc.QuadPart = 0;
    InterlockedIncrement(&b->pcm->ref);
    register_buf(b);
    *out = b;
    return DS_OK;
}
static HRESULT WINAPI ds_SetCooperativeLevel(DSObj *self, HWND hwnd, DWORD level) {
    (void)self;
    hl_log("IDirectSound::SetCooperativeLevel(%p, %lu)", (void *)hwnd, (unsigned long)level);
    return DS_OK;
}
static HRESULT WINAPI ds_Compact(DSObj *self) { (void)self; return DS_OK; }
static HRESULT WINAPI ds_GetSpeakerConfig(DSObj *self, DWORD *cfg) { (void)self; *cfg = DSSPEAKER_STEREO; return DS_OK; }
UNIMPL(ds, 9, "SetSpeakerConfig")
UNIMPL(ds, 10, "Initialize")

static void *s_ds_vtbl[] = {
    (void *)ds_QueryInterface, (void *)ds_AddRef, (void *)ds_Release, (void *)ds_CreateSoundBuffer,
    (void *)ds_GetCaps, (void *)ds_DuplicateSoundBuffer, (void *)ds_SetCooperativeLevel, (void *)ds_Compact,
    (void *)ds_GetSpeakerConfig, (void *)ds_unimpl_9, (void *)ds_unimpl_10,
};

static HRESULT WINAPI sh_DirectSoundCreate(GUID *guid, DSObj **out, IUnknown *unk) {
    (void)guid; (void)unk;
    ensure_audio();
    if (!s_ds) s_ds = (DSObj *)sh_low_calloc(1, sizeof(*s_ds));
    s_ds->vtbl = s_ds_vtbl;
    s_ds->ref++;
    *out = s_ds;
    hl_log("DirectSoundCreate -> %p (audio %s)", (void *)s_ds, s_audio_ok ? "on" : "silent");
    return DS_OK;
}

const ShimEntry g_shims_dsound[] = {
    { "DSOUND.DLL", "DirectSoundCreate", 0, (void *)sh_DirectSoundCreate },
    { NULL, NULL, 0, NULL }
};
