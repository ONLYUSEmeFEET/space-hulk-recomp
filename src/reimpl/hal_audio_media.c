/*
 * hal_audio_media.c - Phase 3 Step 3.1C: AudioSFX HAL (23), VoiceSpeech HAL (5),
 * Music HAL (7), and TGVVideo HAL (21) = 56 functions.
 */
#include "host/ab_verify.h"
#include "host/low_alloc.h"
#include "host/oracle.h"
#include "host/shims.h"

#include <windows.h>
#include <mmsystem.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

/* COM vtable call helpers (stdcall, 32-bit vtable slot offsets). */
#define COM_VTBL(obj) (*(void ** const *)(obj))
typedef HRESULT (WINAPI *fn_com_release_t)(void *);
typedef HRESULT (WINAPI *fn_dsound_create_t)(void *, void **, void *);
typedef HRESULT (WINAPI *fn_ds_create_buf_t)(void *, const void *, void **, void *);
typedef HRESULT (WINAPI *fn_ds_get_caps_t)(void *, void *);
typedef HRESULT (WINAPI *fn_ds_dup_buf_t)(void *, void *, void **);
typedef HRESULT (WINAPI *fn_ds_set_coop_t)(void *, HWND, DWORD);
typedef HRESULT (WINAPI *fn_dsb_get_caps_t)(void *, void *);
typedef HRESULT (WINAPI *fn_dsb_get_pos_t)(void *, DWORD *, DWORD *);
typedef HRESULT (WINAPI *fn_dsb_get_fmt_t)(void *, void *, DWORD, DWORD *);
typedef HRESULT (WINAPI *fn_dsb_get_freq_t)(void *, DWORD *);
typedef HRESULT (WINAPI *fn_dsb_get_status_t)(void *, DWORD *);
typedef HRESULT (WINAPI *fn_dsb_lock_t)(void *, DWORD, DWORD, void **, DWORD *, void **, DWORD *, DWORD);
typedef HRESULT (WINAPI *fn_dsb_play_t)(void *, DWORD, DWORD, DWORD);
typedef HRESULT (WINAPI *fn_dsb_set_fmt_t)(void *, const void *);
typedef HRESULT (WINAPI *fn_dsb_set_vol_t)(void *, LONG);
typedef HRESULT (WINAPI *fn_dsb_set_pan_t)(void *, LONG);
typedef HRESULT (WINAPI *fn_dsb_set_freq_t)(void *, DWORD);
typedef HRESULT (WINAPI *fn_dsb_stop_t)(void *);
typedef HRESULT (WINAPI *fn_dsb_unlock_t)(void *, void *, DWORD, void *, DWORD);
typedef HRESULT (WINAPI *fn_dsb_restore_t)(void *);

typedef void     (WINAPI *fn_sleep_t)(DWORD);
typedef HANDLE   (WINAPI *fn_create_thread_t)(LPSECURITY_ATTRIBUTES, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPDWORD);
typedef BOOL     (WINAPI *fn_set_event_t)(HANDLE);
typedef MMRESULT (WINAPI *fn_time_set_event_t)(UINT, UINT, LPTIMECALLBACK, DWORD_PTR, UINT);
typedef MMRESULT (WINAPI *fn_time_kill_event_t)(UINT);

#define DSERR_BUFFERLOST_H ((HRESULT)0x88780096u)

/* Callee helpers */
#define CALL_CRT_OPEN(p, f, m)     ((int32_t (__cdecl *)(const char *, int32_t, int32_t))SH_FN(0x00457080u))((p), (f), (m))
#define CALL_CRT_CLOSE(fd)         ((int32_t (__cdecl *)(int32_t))SH_FN(0x00455F30u))(fd)
#define CALL_CRT_READ(fd, b, c)    ((int32_t (__cdecl *)(int32_t, void *, uint32_t))SH_FN(0x00457710u))((fd), (b), (c))
#define CALL_CRT_EXIT(code)        ((void (__cdecl *)(int32_t))SH_FN(0x00447260u))(code)
#define CALL_MEM_FREE(p)           ((void (__cdecl *)(void *))SH_FN(0x00429B00u))(p)
#define CALL_FIX_MUL_15(a, b)      ((int32_t (__cdecl *)(int32_t, int32_t))SH_FN(0x00417150u))((a), (b))
#define CALL_LOAD_CHUNK_LIST(p, o, t, f) ((void (__cdecl *)(const char *, void *, uint32_t, uint32_t))SH_FN(0x00416FB0u))((p), (o), (t), (f))
#define CALL_FF_INIT(p, n)         ((void *(__cdecl *)(const char *, int32_t))SH_FN(0x00401FE0u))((p), (n))
#define CALL_PUMP_WIN_MSGS()       ((void (__cdecl *)(void))SH_FN(0x00419880u))()
#define CALL_PRESENT_POLL(n)       ((void (__cdecl *)(int32_t))SH_FN(0x00408E50u))(n)
#define CALL_BLIT_TO_BACK(s)       ((void (__cdecl *)(void *))SH_FN(0x00404610u))(s)
#define CALL_APPLY_PAL(p)          ((void (__cdecl *)(void *))SH_FN(0x00417550u))(p)
#define CALL_BUILD_16BPP_LUT(l, p) ((void (__cdecl *)(void *, void *))SH_FN(0x00417690u))((l), (p))
#define CALL_VOICE_DEQUEUE(q, a, b) ((void (__cdecl *)(void *, void *, void *))SH_FN(0x0041AC10u))((q), (a), (b))
#define CALL_STREAM_INIT(s, a, b, c, d) ((void (__cdecl *)(void *, int32_t, int32_t, const char *, void *))SH_FN(0x00429C40u))((s), (a), (b), (c), (d))
#define CALL_STREAM_QUEUE(s, n, ff) ((uint8_t (__cdecl *)(void *, const char *, void *))SH_FN(0x00429D20u))((s), (n), (ff))
#define CALL_STREAM_CLOSE(s)       ((void (__cdecl *)(void *))SH_FN(0x00429DC0u))(s)
#define CALL_STREAM_PREFILL(s)     ((void (__cdecl *)(void *))SH_FN(0x00429E00u))(s)
#define CALL_STREAM_PLAY(s)        ((void (__cdecl *)(void *))SH_FN(0x00429FB0u))(s)
#define CALL_STREAM_STOP(s)        ((void (__cdecl *)(void *))SH_FN(0x00429FF0u))(s)
#define CALL_STREAM_POLL(s)        ((int32_t (__cdecl *)(void *))SH_FN(0x0042A030u))(s)
#define CALL_TGV_INIT_BUF()        ((void (__cdecl *)(void))SH_FN(0x00401000u))()
#define CALL_TGV_PREBUF(n)         ((uint8_t (__cdecl *)(int32_t))SH_FN(0x00401200u))(n)
#define CALL_TGV_DECODE_AUDIO()    ((uint8_t (__cdecl *)(void))SH_FN(0x00401780u))()
#define CALL_TGV_GET_AUDIO()       ((void *(__cdecl *)(void))SH_FN(0x00401CD0u))()
#define CALL_TGV_ADV_AUDIO()       ((void (__cdecl *)(void))SH_FN(0x00401E90u))()
#define CALL_TGV_INIT_DEC()        ((void (__cdecl *)(void))SH_FN(0x004079F0u))()
#define CALL_TGV_DEC_FRAME(f)      ((void (__cdecl *)(int32_t))SH_FN(0x00407A80u))(f)
#define CALL_TGV_CHECK_ABORT()     ((uint8_t (__cdecl *)(void))SH_FN(0x004079A0u))()
#define CALL_TGV_FREE_DEC(p)       ((void (__cdecl *)(void *))SH_FN(0x00414590u))(p)

static fn_sleep_t get_shimmed_sleep(void) {
    static fn_sleep_t s_fn = NULL;
    if (!s_fn) s_fn = (fn_sleep_t)shim_resolve("KERNEL32.dll", "Sleep", 0, NULL);
    return s_fn;
}

static fn_create_thread_t get_shimmed_create_thread(void) {
    static fn_create_thread_t s_fn = NULL;
    if (!s_fn) s_fn = (fn_create_thread_t)shim_resolve("KERNEL32.dll", "CreateThread", 0, NULL);
    return s_fn;
}

static fn_set_event_t get_shimmed_set_event(void) {
    static fn_set_event_t s_fn = NULL;
    if (!s_fn) s_fn = (fn_set_event_t)shim_resolve("KERNEL32.dll", "SetEvent", 0, NULL);
    return s_fn;
}

static fn_time_set_event_t get_shimmed_tset(void) {
    static fn_time_set_event_t s_fn = NULL;
    if (!s_fn) s_fn = (fn_time_set_event_t)shim_resolve("WINMM.dll", "timeSetEvent", 0, NULL);
    return s_fn;
}

static fn_time_kill_event_t get_shimmed_tkill(void) {
    static fn_time_kill_event_t s_fn = NULL;
    if (!s_fn) s_fn = (fn_time_kill_event_t)shim_resolve("WINMM.dll", "timeKillEvent", 0, NULL);
    return s_fn;
}

/* Forward declarations */
static void * __cdecl reimpl_AudioSFX_SetupPrimaryBuffer(void *old_prim, uint32_t rate, uint32_t ch, uint32_t bits);
static uint32_t __cdecl reimpl_AudioSFX_ResetChannels(void);
static void __cdecl reimpl_AudioSFX_ReleaseBank(uint8_t *bank, int32_t count);
static uint32_t __cdecl reimpl_AudioSFX_LoadBank(uint8_t *bank, int32_t count, const char *path);
static void * __cdecl reimpl_AudioSFX_CreateBufferFromWav(const uint32_t *wav);
static uint32_t __cdecl reimpl_AudioSFX_ParseWav(const uint32_t *wav, uint32_t *out_fmt, uint32_t *out_data, uint32_t *out_len);
static uint32_t __cdecl reimpl_AudioSFX_UploadPcm(void *dsb, const void *pcm, uint32_t len);
static uint32_t __cdecl reimpl_AudioSFX_PlaySound(int32_t sfx_id, int32_t prio, int32_t wx, int32_t wy, int32_t vol, int32_t group_id);
static uint8_t * __cdecl reimpl_AudioSFX_FindChannelByHandle(int32_t handle);
static void __cdecl reimpl_AudioSFX_StopChannel(uint8_t *ch);
static uint32_t __cdecl reimpl_AudioSFX_CalcSpatialPanVol(int32_t wx, int32_t wy, int32_t vol, int32_t *out_l, int32_t *out_r);
static void WINAPI reimpl_AudioSFX_MotionTrackerTimerCb(UINT uID, UINT uMsg, DWORD_PTR uUser, DWORD_PTR d1, DWORD_PTR d2);
static void WINAPI reimpl_AudioSFX_HeartbeatTimerCb1(UINT uID, UINT uMsg, DWORD_PTR uUser, DWORD_PTR d1, DWORD_PTR d2);
static void WINAPI reimpl_AudioSFX_HeartbeatTimerCb2(UINT uID, UINT uMsg, DWORD_PTR uUser, DWORD_PTR d1, DWORD_PTR d2);
static DWORD WINAPI reimpl_VoiceSpeech_ThreadProc(LPVOID param);
static void __cdecl reimpl_VoiceSpeech_AbortCurrent(void);
static DWORD WINAPI reimpl_Music_ThreadProc(LPVOID param);
static void __cdecl reimpl_Music_StopImmediate(void);
static const char * __cdecl reimpl_Music_GetDefaultTrack(void);
static uint32_t __cdecl reimpl_TGV_OpenAndStartReader(const char *path);
static DWORD WINAPI reimpl_TGV_ReaderThreadProc(LPVOID param);
static void __cdecl reimpl_TGV_InitAudioStream(void);
static void __cdecl reimpl_TGV_StartNoAudioTimer(void);
static DWORD WINAPI reimpl_TGV_AudioThreadProc(LPVOID param);
static void __cdecl reimpl_TGV_StartAudioPlayback(void);
static void __cdecl reimpl_TGV_StopAudioPlayback(void);
static void WINAPI reimpl_TGV_FrameTimerCb(UINT uID, UINT uMsg, DWORD_PTR uUser, DWORD_PTR d1, DWORD_PTR d2);
static void __cdecl reimpl_TGV_SyncVideoClock(void);
static uint32_t __cdecl reimpl_TGV_FillSilenceTail(void);
static void __cdecl reimpl_TGV_StopReaderAndFree(void);
static void __cdecl reimpl_TGV_StopNoAudioTimer(void);
static void __cdecl reimpl_TGV_StopAudioStream(void);
static void __cdecl reimpl_TGV_WaitThreadExit(HANDLE hThread);
static void __cdecl reimpl_TGV_StartAsyncLoad(const char *path);
static DWORD WINAPI reimpl_TGV_PrebufThreadProc(LPVOID param);
static void __cdecl reimpl_TGV_PlayLoaded(void);
static void __cdecl reimpl_TGV_Shutdown(void);

/* =========================================================================
 * AudioSFX HAL (23)
 * ========================================================================= */

/* @phase P3 @va 0x004298B0 AudioSFX_InitDirectSound */
static uint32_t __cdecl reimpl_AudioSFX_InitDirectSound(HWND hwnd) {
    static fn_dsound_create_t s_dscreate = NULL;
    if (!s_dscreate) s_dscreate = (fn_dsound_create_t)shim_resolve("DSOUND.dll", "DirectSoundCreate", 0, NULL);

    void *ds = NULL;
    HRESULT hr = s_dscreate(NULL, &ds, NULL);
    G_SET_PTR(0x0045F294u, ds);
    if (hr == 0 && ds != NULL) {
        fn_ds_set_coop_t set_coop = (fn_ds_set_coop_t)COM_VTBL(ds)[0x18 / 4];
        if (set_coop(ds, hwnd, 2u) != 0) {
            fn_com_release_t rel = (fn_com_release_t)COM_VTBL(ds)[8 / 4];
            rel(ds);
            return 1u;
        }
        return 0u;
    }
    CALL_CRT_EXIT(0x1010);
    return 1u;
}
AB_WRAP_R1(0x004298B0u, AudioSFX_InitDirectSound, uint32_t, HWND)

/* @phase P3 @va 0x0040A660 AudioSFX_SetupPrimaryBuffer */
static void * __cdecl reimpl_AudioSFX_SetupPrimaryBuffer(
    void *old_prim, uint32_t rate, uint32_t ch, uint32_t bits)
{
    if (old_prim != NULL) {
        fn_com_release_t rel = (fn_com_release_t)COM_VTBL(old_prim)[8 / 4];
        rel(old_prim);
    }
    void *ds = G_PTR(0x0045F294u);
    uint8_t dscaps[0x60];
    memset(dscaps, 0, sizeof(dscaps));
    *(uint32_t *)dscaps = 0x60u;
    fn_ds_get_caps_t get_caps = (fn_ds_get_caps_t)COM_VTBL(ds)[0x10 / 4];
    get_caps(ds, dscaps);

    uint32_t dsbd[5];
    memset(dsbd, 0, sizeof(dsbd));
    dsbd[0] = 0x14u;
    dsbd[1] = 1u; /* DSBCAPS_PRIMARYBUFFER */
    void *prim = NULL;
    fn_ds_create_buf_t create_buf = (fn_ds_create_buf_t)COM_VTBL(ds)[0x0C / 4];
    create_buf(ds, dsbd, &prim, NULL);

    uint8_t wfx[18];
    memset(wfx, 0, sizeof(wfx));
    fn_dsb_get_fmt_t get_fmt = (fn_dsb_get_fmt_t)COM_VTBL(prim)[0x14 / 4];
    get_fmt(prim, wfx, 18u, NULL);

    uint16_t nChannels = 1;
    uint16_t nBlockAlign = 1;
    uint32_t nAvgBytesPerSec = rate;
    uint16_t wBitsPerSample = 8;

    if ((dscaps[4] & 8u) != 0 && ch != 1u) {
        nChannels = (uint16_t)ch;
        nAvgBytesPerSec *= 2u;
        nBlockAlign = 2;
    }
    if ((dscaps[4] & 2u) != 0 && bits != 8u) {
        nAvgBytesPerSec <<= 1;
        nBlockAlign <<= 1;
        wBitsPerSample = (uint16_t)bits;
    }
    *(uint16_t *)(wfx + 2)  = nChannels;
    *(uint32_t *)(wfx + 4)  = rate;
    *(uint32_t *)(wfx + 8)  = nAvgBytesPerSec;
    *(uint16_t *)(wfx + 12) = nBlockAlign;
    *(uint16_t *)(wfx + 14) = wBitsPerSample;

    fn_dsb_set_fmt_t set_fmt = (fn_dsb_set_fmt_t)COM_VTBL(prim)[0x38 / 4];
    set_fmt(prim, wfx);
    return prim;
}
AB_WRAP_R4(0x0040A660u, AudioSFX_SetupPrimaryBuffer, void *, void *, uint32_t, uint32_t, uint32_t)

/* @phase P3 @va 0x0040A3D0 AudioSFX_Init */
static uint32_t __cdecl reimpl_AudioSFX_Init(
    int32_t max_ch, uint8_t *bank, int32_t count, const char *path, uint32_t master_vol)
{
    G_U32(0x004A3EE4u) = master_vol;
    G_SET_PTR(0x0045B610u, reimpl_AudioSFX_SetupPrimaryBuffer(G_PTR(0x0045B610u), 22050u, 2u, 16u));
    G_U32(0x0049E4E8u) = 0;
    if (max_ch > 6) return 0u;
    G_SET_PTR(0x004A3EECu, CreateSemaphoreA(NULL, 1, 1, NULL));
    G_I32(0x004A4040u) = max_ch;
    G_I32(0x004A3ED4u) = count;
    G_SET_PTR(0x004A4028u, bank);
    if ((uint8_t)reimpl_AudioSFX_ResetChannels() == 0) return 0u;
    reimpl_AudioSFX_LoadBank((uint8_t *)G_PTR(0x004A4028u), G_I32(0x004A3ED4u), path);
    return 1u;
}
AB_WRAP_R5(0x0040A3D0u, AudioSFX_Init, uint32_t, int32_t, uint8_t *, int32_t, const char *, uint32_t)

/* @phase P3 @va 0x0040A470 AudioSFX_Shutdown */
static void __cdecl reimpl_AudioSFX_Shutdown(void) {
    reimpl_AudioSFX_ReleaseBank((uint8_t *)G_PTR(0x004A4028u), G_I32(0x004A3ED4u));
    void *prim = G_PTR(0x0045B610u);
    if (prim != NULL) {
        fn_com_release_t rel = (fn_com_release_t)COM_VTBL(prim)[8 / 4];
        rel(prim);
        G_SET_PTR(0x0045B610u, NULL);
    }
}
AB_WRAP_V0(0x0040A470u, AudioSFX_Shutdown)

/* @phase P3 @va 0x0040A4B0 AudioSFX_ResetChannels */
static uint32_t __cdecl reimpl_AudioSFX_ResetChannels(void) {
    int32_t n = G_I32(0x004A4040u);
    uint8_t *p = (uint8_t *)(uintptr_t)0x004A3EF0u;
    for (int32_t i = 0; i < n; i++, p += 0x34) {
        *(int32_t *)(p + 0x1C) = -1;
    }
    return 1u;
}
AB_WRAP_R0(0x0040A4B0u, AudioSFX_ResetChannels, uint32_t)

/* @phase P3 @va 0x0040A560 AudioSFX_ReleaseBank */
static void __cdecl reimpl_AudioSFX_ReleaseBank(uint8_t *bank, int32_t count) {
    for (int32_t i = 0; i < count; i++) {
        void *dsb = sh_get_ptr32((uintptr_t)(bank + 0x10));
        if (dsb != NULL) {
            fn_com_release_t rel = (fn_com_release_t)COM_VTBL(dsb)[8 / 4];
            rel(dsb);
            sh_set_ptr32((uintptr_t)(bank + 0x10), NULL);
        }
    }
}
AB_WRAP_V2(0x0040A560u, AudioSFX_ReleaseBank, uint8_t *, int32_t)

/* @phase P3 @va 0x0040A590 AudioSFX_LoadBank */
static uint32_t __cdecl reimpl_AudioSFX_LoadBank(uint8_t *bank, int32_t count, const char *path) {
    uint32_t caps[5];
    caps[0] = 0x14u;
    CALL_LOAD_CHUNK_LIST(path, (void *)(uintptr_t)0x004A3E20u, 0x52494646u, 0xC0000000u);
    uint32_t *chunks = (uint32_t *)(uintptr_t)0x004A3E20u;
    uint8_t *base = (uint8_t *)G_PTR(0x004A4028u);
    for (int32_t i = 0; i < count; i++, bank += 0x14) {
        if ((bank[0] & 1u) == 0) {
            void *dsb = reimpl_AudioSFX_CreateBufferFromWav((const uint32_t *)(uintptr_t)chunks[bank[1]]);
            sh_set_ptr32((uintptr_t)(bank + 0x10), dsb);
            fn_dsb_get_caps_t get_caps = (fn_dsb_get_caps_t)COM_VTBL(dsb)[0x0C / 4];
            get_caps(dsb, caps);
            *(uint32_t *)(bank + 4) = caps[2];
            fn_dsb_get_freq_t get_freq = (fn_dsb_get_freq_t)COM_VTBL(dsb)[0x20 / 4];
            get_freq(dsb, (DWORD *)(bank + 0x0C));
        } else {
            uint8_t *ref = base + (uint32_t)bank[1] * 0x14u;
            *(uint32_t *)(bank + 0x10) = *(uint32_t *)(ref + 0x10);
            *(uint32_t *)(bank + 4)    = *(uint32_t *)(ref + 4);
            *(uint32_t *)(bank + 0x0C) = *(uint32_t *)(ref + 8);
        }
        *(uint32_t *)(bank + 8) = *(uint32_t *)(bank + 0x0C);
    }
    CALL_MEM_FREE((void *)(uintptr_t)chunks[0]);
    return 1u;
}
AB_WRAP_R3(0x0040A590u, AudioSFX_LoadBank, uint32_t, uint8_t *, int32_t, const char *)

/* @phase P3 @va 0x0040A790 AudioSFX_CreateBufferFromWav */
static void * __cdecl reimpl_AudioSFX_CreateBufferFromWav(const uint32_t *wav) {
    uint32_t dsbd[5];
    memset(dsbd, 0, sizeof(dsbd));
    uint32_t pcm_ptr = 0;
    if (reimpl_AudioSFX_ParseWav(wav, &dsbd[4], &pcm_ptr, &dsbd[2]) == 0) return NULL;

    dsbd[0] = 0x14u;
    dsbd[1] = 0xE8u;
    void *ds = G_PTR(0x0045F294u);
    void *dsb = NULL;
    fn_ds_create_buf_t create_buf = (fn_ds_create_buf_t)COM_VTBL(ds)[0x0C / 4];
    if (create_buf(ds, dsbd, &dsb, NULL) < 0) return NULL;

    if (reimpl_AudioSFX_UploadPcm(dsb, (const void *)(uintptr_t)pcm_ptr, dsbd[2]) == 0) {
        fn_com_release_t rel = (fn_com_release_t)COM_VTBL(dsb)[8 / 4];
        rel(dsb);
        return NULL;
    }
    return dsb;
}
AB_WRAP_R1(0x0040A790u, AudioSFX_CreateBufferFromWav, void *, const uint32_t *)

/* @va 0x0040A840 @name AudioSFX_ParseWav @status REIMPL */
static uint32_t __cdecl reimpl_AudioSFX_ParseWav(
    const uint32_t *wav, uint32_t *out_fmt, uint32_t *out_data, uint32_t *out_len)
{
    if (out_fmt) *out_fmt = 0;
    if (out_data) *out_data = 0;
    if (out_len) *out_len = 0;
    if (wav[0] != 0x46464952u || wav[2] != 0x45564157u) return 0u;
    const uint8_t *end = (const uint8_t *)wav + wav[1] + 8u;
    const uint8_t *cur = (const uint8_t *)(wav + 3);
    while (cur < end) {
        uint32_t tag = *(const uint32_t *)cur;
        uint32_t sz  = *(const uint32_t *)(cur + 4);
        const uint8_t *body = cur + 8;
        if (tag == 0x20746D66u) {
            if (out_fmt && *out_fmt == 0) {
                if (sz < 0x0Eu) return 0u;
                *out_fmt = (uint32_t)(uintptr_t)body;
                if ((!out_data || *out_data != 0) && (!out_len || *out_len != 0)) return 1u;
            }
        } else if (tag == 0x61746164u) {
            if ((out_data && *out_data == 0) || (out_len && *out_len == 0)) {
                if (out_data) *out_data = (uint32_t)(uintptr_t)body;
                if (out_len) *out_len = sz;
                if (!out_fmt || *out_fmt != 0) return 1u;
            }
        }
        cur = body + ((sz + 1u) & ~1u);
    }
    return 0u;
}
AB_WRAP_R4(0x0040A840u, AudioSFX_ParseWav, uint32_t, const uint32_t *, uint32_t *, uint32_t *, uint32_t *)

/* @phase P3 @va 0x0040A930 AudioSFX_UploadPcm */
static uint32_t __cdecl reimpl_AudioSFX_UploadPcm(void *dsb, const void *pcm, uint32_t len) {
    if (!dsb || !pcm || len == 0) return 0u;
    void *p1 = NULL, *p2 = NULL;
    DWORD l1 = 0, l2 = 0;
    fn_dsb_lock_t lock = (fn_dsb_lock_t)COM_VTBL(dsb)[0x2C / 4];
    if (lock(dsb, 0, len, &p1, &l1, &p2, &l2, 0) < 0) return 0u;
    if (p1 && l1) memcpy(p1, pcm, l1);
    if (p2 && l2) memcpy(p2, (const uint8_t *)pcm + l1, l2);
    fn_dsb_unlock_t unlock = (fn_dsb_unlock_t)COM_VTBL(dsb)[0x4C / 4];
    unlock(dsb, p1, l1, p2, l2);
    return 1u;
}
AB_WRAP_R3(0x0040A930u, AudioSFX_UploadPcm, uint32_t, void *, const void *, uint32_t)

/* @phase P3 @va 0x0040AA50 AudioSFX_PlaySound */
static uint32_t __cdecl reimpl_AudioSFX_PlaySound(
    int32_t sfx_id, int32_t prio, int32_t wx, int32_t wy, int32_t vol, int32_t group_id)
{
    if ((G_U8(0x004A2849u) & 0x10u) != 0) return 0u;
    if (sfx_id < 0 || sfx_id > G_I32(0x004A3ED4u)) return 0u;

    int32_t scaled_vol = CALL_FIX_MUL_15(vol, G_I32(0x004A3EE4u));
    int32_t left_v = 0, right_v = 0;
    if ((uint8_t)reimpl_AudioSFX_CalcSpatialPanVol(wx, wy, scaled_vol, &left_v, &right_v) == 0) {
        return 0u;
    }

    HANDLE sem = (HANDLE)G_PTR(0x004A3EECu);
    if (WaitForSingleObject(sem, 0) != WAIT_OBJECT_0) {
        WaitForSingleObject(sem, INFINITE);
    }

    int32_t max_ch = G_I32(0x004A4040u);
    uint8_t *base = (uint8_t *)(uintptr_t)0x004A3EF0u;
    uint8_t *end  = base + max_ch * 0x34;
    uint8_t *slot = base;
    uint8_t *victim = base;
    int32_t min_prio = 0x7FFFFFFF;
    DWORD min_pos = 0x7FFFFFFFu;

    for (; slot < end; slot += 0x34) {
        if (*(int32_t *)(slot + 0x1C) < 0) break;
        void *dsb = sh_get_ptr32((uintptr_t)(slot + 0x10));
        DWORD status = 0;
        fn_dsb_get_status_t get_st = (fn_dsb_get_status_t)COM_VTBL(dsb)[0x24 / 4];
        get_st(dsb, &status);
        if ((status & 1u) == 0) break;
        DWORD play_pos = 0, write_pos = 0;
        fn_dsb_get_pos_t get_pos = (fn_dsb_get_pos_t)COM_VTBL(dsb)[0x10 / 4];
        get_pos(dsb, &play_pos, &write_pos);
        int32_t sp = *(int32_t *)(slot + 0x18);
        if (sp <= min_prio && (sp < min_prio || play_pos < min_pos)) {
            min_pos = play_pos;
            min_prio = sp;
            victim = slot;
        }
    }

    uint8_t *bank_entry = (uint8_t *)G_PTR(0x004A4028u) + sfx_id * 0x14;
    if (slot == end) {
        if (prio < min_prio || (prio == min_prio && (bank_entry[0] & 4u) != 0)) {
            ReleaseSemaphore(sem, 1, NULL);
            return 0u;
        }
        reimpl_AudioSFX_StopChannel(victim);
        slot = victim;
    }

    if (sfx_id != *(int32_t *)(slot + 0x1C)) {
        if (*(int32_t *)(slot + 0x1C) >= 0) {
            void *old_dsb = sh_get_ptr32((uintptr_t)(slot + 0x10));
            fn_com_release_t rel = (fn_com_release_t)COM_VTBL(old_dsb)[8 / 4];
            rel(old_dsb);
        }
        void *ds = G_PTR(0x0045F294u);
        void *new_dsb = NULL;
        fn_ds_dup_buf_t dup_buf = (fn_ds_dup_buf_t)COM_VTBL(ds)[0x14 / 4];
        dup_buf(ds, sh_get_ptr32((uintptr_t)(bank_entry + 0x10)), &new_dsb);
        sh_set_ptr32((uintptr_t)(slot + 0x10), new_dsb);
        *(int32_t *)(slot + 0x1C) = sfx_id;
        *(uint32_t *)(slot + 0x14) = *(uint32_t *)(bank_entry + 4);
        *(int32_t *)(slot + 0x18) = prio;
    }

    void *dsb = sh_get_ptr32((uintptr_t)(slot + 0x10));
    fn_dsb_set_freq_t set_freq = (fn_dsb_set_freq_t)COM_VTBL(dsb)[0x44 / 4];
    fn_dsb_set_pan_t  set_pan  = (fn_dsb_set_pan_t)COM_VTBL(dsb)[0x40 / 4];
    fn_dsb_set_vol_t  set_vol  = (fn_dsb_set_vol_t)COM_VTBL(dsb)[0x3C / 4];
    fn_dsb_play_t     play     = (fn_dsb_play_t)COM_VTBL(dsb)[0x30 / 4];

    set_freq(dsb, *(uint32_t *)(bank_entry + 8));
    set_pan(dsb, (right_v - left_v) * 2);
    set_vol(dsb, ((left_v + right_v) >> 3) - 0x1FFF);
    play(dsb, 0, 0, (bank_entry[0] & 2u) ? 1u : 0u);

    uint32_t handle = G_U32(0x0045BAA4u);
    if (handle > 0x7FFFFFF0u) handle = 1u;
    handle += 1u;
    G_U32(0x0045BAA4u) = handle;

    *(uint32_t *)(slot + 0x2C) = handle;
    *(int32_t *)(slot + 0x20)  = wx;
    *(int32_t *)(slot + 0x24)  = wy;
    *(int32_t *)(slot + 0x28)  = scaled_vol;
    *(int32_t *)(slot + 0x30)  = group_id;

    for (uint8_t *p = base; p < end; p += 0x34) {
        if (p != slot && *(int32_t *)(p + 0x1C) == sfx_id && *(int32_t *)(p + 0x30) == group_id) {
            *(int32_t *)(p + 0x18) >>= 1;
        }
    }
    ReleaseSemaphore(sem, 1, NULL);
    return handle;
}
AB_WRAP_R6(0x0040AA50u, AudioSFX_PlaySound, uint32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t)

/* @phase P3 @va 0x0040ADE0 AudioSFX_StopByHandle */
static void __cdecl reimpl_AudioSFX_StopByHandle(int32_t handle) {
    uint8_t *ch = reimpl_AudioSFX_FindChannelByHandle(handle);
    if (ch != NULL && *(int32_t *)(ch + 0x1C) >= 0) {
        reimpl_AudioSFX_StopChannel(ch);
    }
}
AB_WRAP_V1(0x0040ADE0u, AudioSFX_StopByHandle, int32_t)

/* @phase P3 @va 0x0040AE10 AudioSFX_SetPositionByHandle */
static uint32_t __cdecl reimpl_AudioSFX_SetPositionByHandle(int32_t handle, int32_t wx, int32_t wy) {
    uint8_t *ch = reimpl_AudioSFX_FindChannelByHandle(handle);
    if (ch != NULL && *(int32_t *)(ch + 0x1C) >= 0) {
        *(int32_t *)(ch + 0x20) = wx;
        *(int32_t *)(ch + 0x24) = wy;
        return 1u;
    }
    return 0u;
}
AB_WRAP_R3(0x0040AE10u, AudioSFX_SetPositionByHandle, uint32_t, int32_t, int32_t, int32_t)

/* @phase P3 @va 0x0040AE40 AudioSFX_SetVolumeByHandle */
static uint32_t __cdecl reimpl_AudioSFX_SetVolumeByHandle(int32_t handle, int32_t vol) {
    uint8_t *ch = reimpl_AudioSFX_FindChannelByHandle(handle);
    if (ch != NULL && *(int32_t *)(ch + 0x1C) >= 0) {
        *(int32_t *)(ch + 0x28) = CALL_FIX_MUL_15(vol, G_I32(0x004A3EE4u));
        return 1u;
    }
    return 0u;
}
AB_WRAP_R2(0x0040AE40u, AudioSFX_SetVolumeByHandle, uint32_t, int32_t, int32_t)

/* @phase P3 @va 0x0040AE80 AudioSFX_FindChannelByHandle */
static uint8_t * __cdecl reimpl_AudioSFX_FindChannelByHandle(int32_t handle) {
    int32_t n = G_I32(0x004A4040u);
    uint8_t *p = (uint8_t *)(uintptr_t)0x004A3EF0u;
    uint8_t *end = p + n * 0x34;
    for (; p < end; p += 0x34) {
        if (*(int32_t *)(p + 0x2C) == handle) return p;
    }
    return NULL;
}
AB_WRAP_R1(0x0040AE80u, AudioSFX_FindChannelByHandle, uint8_t *, int32_t)

/* @phase P3 @va 0x0040AEC0 AudioSFX_StopAll */
static void __cdecl reimpl_AudioSFX_StopAll(void) {
    int32_t n = G_I32(0x004A4040u);
    uint8_t *p = (uint8_t *)(uintptr_t)0x004A3EF0u;
    uint8_t *end = p + n * 0x34;
    for (; p < end; p += 0x34) {
        if (*(int32_t *)(p + 0x1C) >= 0) {
            reimpl_AudioSFX_StopChannel(p);
        }
    }
}
AB_WRAP_V0(0x0040AEC0u, AudioSFX_StopAll)

/* @phase P3 @va 0x0040AF10 AudioSFX_StopChannel */
static void __cdecl reimpl_AudioSFX_StopChannel(uint8_t *ch) {
    void *dsb = sh_get_ptr32((uintptr_t)(ch + 0x10));
    fn_dsb_stop_t stop = (fn_dsb_stop_t)COM_VTBL(dsb)[0x48 / 4];
    fn_com_release_t rel = (fn_com_release_t)COM_VTBL(dsb)[8 / 4];
    stop(dsb);
    rel(dsb);
    *(int32_t *)(ch + 0x1C) = -1;
}
AB_WRAP_V1(0x0040AF10u, AudioSFX_StopChannel, uint8_t *)

/* @va 0x0040AF30 @name AudioSFX_CalcSpatialPanVol @status REIMPL */
static uint32_t __cdecl reimpl_AudioSFX_CalcSpatialPanVol(
    int32_t wx, int32_t wy, int32_t vol, int32_t *out_l, int32_t *out_r)
{
    if (wx == 0 && wy == 0) {
        *out_l = vol;
        *out_r = vol;
        return 1u;
    }
    uint32_t *ent = (uint32_t *)G_PTR(0x0047A9A4u);
    if (!ent) {
        ent = (uint32_t *)G_PTR((G_U8(0x00472929u) & 0x40u) ? 0x0045C9DCu : 0x0045C9E0u);
    }
    int32_t ex = (int32_t)ent[1];
    int32_t ey = (int32_t)ent[2];
    int32_t fwd = 0, side = 0;
    switch (ent[0] & 0xC0u) {
    case 0x00u: fwd = ey - wy; side = wx - ex; break;
    case 0x40u: fwd = wx - ex; side = wy - ey; break;
    case 0x80u: fwd = wy - ey; side = ex - wx; break;
    case 0xC0u: fwd = ex - wx; side = ey - wy; break;
    }
    int32_t abs_s = (side < 0) ? -side : side;
    if (abs_s > 0x80000) return 0u;
    int32_t abs_f = (fwd < 0) ? -fwd : fwd;
    if (abs_f > 0x80000) return 0u;
    int32_t dist = (abs_f < abs_s) ? abs_s : abs_f;
    int32_t atten = (0x80000 - (dist >> 1)) >> 3;
    int32_t pan = side >> 4;
    int32_t lv, rv;
    if (pan < 0) {
        lv = atten + pan;
        if (lv < 0) lv = 0;
        rv = atten;
    } else {
        rv = atten - pan;
        if (rv < 0) rv = 0;
        lv = atten;
    }
    *out_l = (lv * vol) >> 16;
    *out_r = (rv * vol) >> 16;
    return 1u;
}
AB_WRAP_R5(0x0040AF30u, AudioSFX_CalcSpatialPanVol, uint32_t, int32_t, int32_t, int32_t, int32_t *, int32_t *)

/* @phase P3 @va 0x0040B130 AudioSFX_UpdateAllSpatial */
static void __cdecl reimpl_AudioSFX_UpdateAllSpatial(void) {
    int32_t n = G_I32(0x004A4040u);
    uint8_t *p = (uint8_t *)(uintptr_t)0x004A3EF0u;
    uint8_t *end = p + n * 0x34;
    for (; p < end; p += 0x34) {
        if (*(int32_t *)(p + 0x1C) >= 0) {
            int32_t lv = 0, rv = 0;
            if ((uint8_t)reimpl_AudioSFX_CalcSpatialPanVol(
                    *(int32_t *)(p + 0x20), *(int32_t *)(p + 0x24), *(int32_t *)(p + 0x28), &lv, &rv) == 0) {
                reimpl_AudioSFX_StopChannel(p);
            } else {
                void *dsb = sh_get_ptr32((uintptr_t)(p + 0x10));
                fn_dsb_set_vol_t set_vol = (fn_dsb_set_vol_t)COM_VTBL(dsb)[0x3C / 4];
                fn_dsb_set_pan_t set_pan = (fn_dsb_set_pan_t)COM_VTBL(dsb)[0x40 / 4];
                set_vol(dsb, ((lv + rv) >> 3) - 0x1FFF);
                set_pan(dsb, (lv - rv) * 2);
            }
        }
    }
}
AB_WRAP_V0(0x0040B130u, AudioSFX_UpdateAllSpatial)

/* @phase P3 @va 0x0042AAB0 AudioSFX_StopMissionTimers */
static void __cdecl reimpl_AudioSFX_StopMissionTimers(void) {
    fn_time_kill_event_t tkill = get_shimmed_tkill();
    tkill((UINT)G_U32(0x0049BA50u));
    tkill((UINT)G_U32(0x0049BA60u));
}
AB_WRAP_V0(0x0042AAB0u, AudioSFX_StopMissionTimers)

/* @phase P3 @va 0x0042B0D0 AudioSFX_MotionTrackerTimerCb */
static void WINAPI reimpl_AudioSFX_MotionTrackerTimerCb(
    UINT uID, UINT uMsg, DWORD_PTR uUser, DWORD_PTR d1, DWORD_PTR d2)
{
    (void)uID; (void)uMsg; (void)uUser; (void)d1; (void)d2;
    if (G_U8(0x0045F29Cu) != 0) return;
    fn_time_set_event_t tset = get_shimmed_tset();
    int32_t dist = G_I32(0x0049BA40u);
    if (dist == 0) {
        G_U32(0x0049BA50u) = (uint32_t)tset(500u, 5u, reimpl_AudioSFX_MotionTrackerTimerCb, 0, 0);
        return;
    }
    uint8_t *term = (uint8_t *)G_PTR(0x0047A9A4u);
    if (!term || (term[2] & 0x80u) == 0) {
        G_I32(0x00483C90u) = dist * 2;
        G_I32(0x00483C98u) = (G_I32(0x0045B72Cu) - (dist >> 9)) + 0x500;
    } else if (G_I32(0x00483C90u) < 0xA0000) {
        G_I32(0x00483C90u) += 0x4000;
        if (G_I32(0x00483C98u) > 0x60) {
            G_I32(0x00483C98u) -= 0x60;
        }
    }
    G_I32(0x0045B728u) = G_I32(0x00483C98u);
    reimpl_AudioSFX_PlaySound(0x0C, 0x0F, 0, 0, 0x6000, 0);
    G_U32(0x0049BA50u) = (uint32_t)tset((UINT)(G_I32(0x00483C90u) >> 9), 5u, reimpl_AudioSFX_MotionTrackerTimerCb, 0, 0);
}
static AbSlot *s_ab_AudioSFX_MotionTrackerTimerCb;
static void WINAPI ab_AudioSFX_MotionTrackerTimerCb(UINT a1, UINT a2, DWORD_PTR a3, DWORD_PTR a4, DWORD_PTR a5) {
    int full = 0;
    if (!ab_enter(s_ab_AudioSFX_MotionTrackerTimerCb, &full)) {
        reimpl_AudioSFX_MotionTrackerTimerCb(a1, a2, a3, a4, a5);
        return;
    }
    ab_before_orig(s_ab_AudioSFX_MotionTrackerTimerCb, full);
    ((void (WINAPI *)(UINT, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR))(uintptr_t)0x0042B0D0u)(a1, a2, a3, a4, a5);
    ab_after_orig(s_ab_AudioSFX_MotionTrackerTimerCb, full);
    reimpl_AudioSFX_MotionTrackerTimerCb(a1, a2, a3, a4, a5);
    ab_after_reimpl(s_ab_AudioSFX_MotionTrackerTimerCb, full, 0, 0);
}

/* @phase P3 @va 0x0042B1D0 AudioSFX_HeartbeatTimerCb1 */
static void WINAPI reimpl_AudioSFX_HeartbeatTimerCb1(
    UINT uID, UINT uMsg, DWORD_PTR uUser, DWORD_PTR d1, DWORD_PTR d2)
{
    (void)uID; (void)uMsg; (void)uUser; (void)d1; (void)d2;
    if (G_U8(0x0045F29Cu) != 0) return;
    fn_time_set_event_t tset = get_shimmed_tset();
    if (G_I32(0x0049BA4Cu) == 0) {
        G_U32(0x0049BA60u) = (uint32_t)tset(1000u, 5u, reimpl_AudioSFX_HeartbeatTimerCb1, 0, 0);
        return;
    }
    reimpl_AudioSFX_PlaySound(0x1B, 0x0E, 0, 0, 0x6000, 0);
    G_U32(0x0049BA60u) = (uint32_t)tset((UINT)(G_I32(0x0049BA58u) >> 12), 5u, reimpl_AudioSFX_HeartbeatTimerCb2, 0, 0);
}
static AbSlot *s_ab_AudioSFX_HeartbeatTimerCb1;
static void WINAPI ab_AudioSFX_HeartbeatTimerCb1(UINT a1, UINT a2, DWORD_PTR a3, DWORD_PTR a4, DWORD_PTR a5) {
    int full = 0;
    if (!ab_enter(s_ab_AudioSFX_HeartbeatTimerCb1, &full)) {
        reimpl_AudioSFX_HeartbeatTimerCb1(a1, a2, a3, a4, a5);
        return;
    }
    ab_before_orig(s_ab_AudioSFX_HeartbeatTimerCb1, full);
    ((void (WINAPI *)(UINT, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR))(uintptr_t)0x0042B1D0u)(a1, a2, a3, a4, a5);
    ab_after_orig(s_ab_AudioSFX_HeartbeatTimerCb1, full);
    reimpl_AudioSFX_HeartbeatTimerCb1(a1, a2, a3, a4, a5);
    ab_after_reimpl(s_ab_AudioSFX_HeartbeatTimerCb1, full, 0, 0);
}

/* @phase P3 @va 0x0042B260 AudioSFX_HeartbeatTimerCb2 */
static void WINAPI reimpl_AudioSFX_HeartbeatTimerCb2(
    UINT uID, UINT uMsg, DWORD_PTR uUser, DWORD_PTR d1, DWORD_PTR d2)
{
    (void)uID; (void)uMsg; (void)uUser; (void)d1; (void)d2;
    fn_time_set_event_t tset = get_shimmed_tset();
    if (G_I32(0x0049BA4Cu) == 0) {
        G_U32(0x0049BA60u) = (uint32_t)tset(1000u, 5u, reimpl_AudioSFX_HeartbeatTimerCb2, 0, 0);
        return;
    }
    reimpl_AudioSFX_PlaySound(0x1C, 0x0E, 0, 0, 0x6000, 0);
    int32_t rate = G_I32(0x0049BA58u);
    G_U32(0x0049BA60u) = (uint32_t)tset((UINT)((rate - (rate >> 2)) >> 10), 5u, reimpl_AudioSFX_HeartbeatTimerCb1, 0, 0);
}
static AbSlot *s_ab_AudioSFX_HeartbeatTimerCb2;
static void WINAPI ab_AudioSFX_HeartbeatTimerCb2(UINT a1, UINT a2, DWORD_PTR a3, DWORD_PTR a4, DWORD_PTR a5) {
    int full = 0;
    if (!ab_enter(s_ab_AudioSFX_HeartbeatTimerCb2, &full)) {
        reimpl_AudioSFX_HeartbeatTimerCb2(a1, a2, a3, a4, a5);
        return;
    }
    ab_before_orig(s_ab_AudioSFX_HeartbeatTimerCb2, full);
    ((void (WINAPI *)(UINT, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR))(uintptr_t)0x0042B260u)(a1, a2, a3, a4, a5);
    ab_after_orig(s_ab_AudioSFX_HeartbeatTimerCb2, full);
    reimpl_AudioSFX_HeartbeatTimerCb2(a1, a2, a3, a4, a5);
    ab_after_reimpl(s_ab_AudioSFX_HeartbeatTimerCb2, full, 0, 0);
}

/* =========================================================================
 * VoiceSpeech HAL (5)
 * ========================================================================= */

/* @phase P3 @va 0x00407B30 VoiceSpeech_StartThread */
static uint32_t __cdecl reimpl_VoiceSpeech_StartThread(uint32_t vol) {
    fn_create_thread_t create_thread_fn = get_shimmed_create_thread();
    G_U32(0x004A427Cu) = vol;
    G_SET_PTR(0x004A4278u, CreateSemaphoreA(NULL, 1, 1, NULL));
    G_SET_PTR(0x004A4270u, create_thread_fn(NULL, 0x100000u, reimpl_VoiceSpeech_ThreadProc, NULL,
                                            STACK_SIZE_PARAM_IS_A_RESERVATION, (LPDWORD)(uintptr_t)0x004A4274u));
    return 1u;
}
AB_WRAP_R1(0x00407B30u, VoiceSpeech_StartThread, uint32_t, uint32_t)

/* @phase P3 @va 0x00407B70 VoiceSpeech_StopThread */
static void __cdecl reimpl_VoiceSpeech_StopThread(void) {
    fn_set_event_t set_event_fn = get_shimmed_set_event();
    reimpl_VoiceSpeech_AbortCurrent();
    while (G_U8(0x0045B184u) != 0) {}
    set_event_fn((HANDLE)G_PTR(0x0045B180u));
    set_event_fn((HANDLE)G_PTR(0x0045B174u));
    DWORD code = 0;
    do {
        GetExitCodeThread((HANDLE)G_PTR(0x004A4270u), &code);
    } while (code == STILL_ACTIVE);
    void *dsb = G_PTR(0x0049BC40u);
    if (dsb != NULL) {
        fn_com_release_t rel = (fn_com_release_t)COM_VTBL(dsb)[8 / 4];
        rel(dsb);
        G_SET_PTR(0x0049BC40u, NULL);
    }
}
AB_WRAP_V0(0x00407B70u, VoiceSpeech_StopThread)

/* @phase P3 @va 0x00407BE0 VoiceSpeech_ThreadProc */
static DWORD WINAPI reimpl_VoiceSpeech_ThreadProc(LPVOID param) {
    (void)param;
    fn_sleep_t sleep_fn = get_shimmed_sleep();
    G_SET_PTR(0x0045B174u, CreateEventA(NULL, FALSE, FALSE, NULL));
    G_SET_PTR(0x0045B178u, CreateEventA(NULL, FALSE, FALSE, NULL));
    G_SET_PTR(0x0045B17Cu, CreateEventA(NULL, FALSE, FALSE, NULL));
    G_SET_PTR(0x0045B180u, CreateEventA(NULL, FALSE, FALSE, NULL));
    CALL_STREAM_INIT((void *)(uintptr_t)0x0049BA80u, 6, 0x2000,
                     (const char *)(uintptr_t)0x0045B1CCu, G_PTR(0x0045FEE8u));
    char fname[80];
    for (;;) {
        int fading = 0;
        for (;;) {
            ResetEvent((HANDLE)G_PTR(0x0045B17Cu));
            ResetEvent((HANDLE)G_PTR(0x0045B178u));
            G_U8(0x0045B184u) = 0;
            WaitForSingleObject((HANDLE)G_PTR(0x0045B174u), INFINITE);
            if (WaitForSingleObject((HANDLE)G_PTR(0x0045B180u), 0) == WAIT_OBJECT_0) {
                return 0;
            }
            G_U8(0x0045B184u) = 1;
            WaitForSingleObject((HANDLE)G_PTR(0x004A4278u), INFINITE);
            CALL_VOICE_DEQUEUE((void *)(uintptr_t)0x0049E7C0u, (void *)(uintptr_t)0x0049E450u, (void *)(uintptr_t)0x0049E430u);
            G_I32(0x0045B168u) = G_I32(0x004A427Cu);
            G_U32(0x0045B16Cu) = G_U32(0x0045FED8u);
            G_SET_PTR(0x004A4280u, G_PTR(0x0049E3BCu));
            G_SET_PTR(0x0045B170u, G_PTR(0x0045FEE0u));
            G_U32(0x004A426Cu) = G_U32(0x0049E6A0u);
            ReleaseSemaphore((HANDLE)G_PTR(0x004A4278u), 1, NULL);

            fading = 0;
            strcpy(fname, (const char *)G_PTR(0x0049E430u));
            strcat(fname, (const char *)(uintptr_t)0x0045B1C4u);
            if (WaitForSingleObject((HANDLE)G_PTR(0x0045B17Cu), 0) != WAIT_OBJECT_0) break;
        }

        int aborted = 0;
        if (CALL_STREAM_QUEUE((void *)(uintptr_t)0x0049BA80u, fname, G_PTR(0x004A4280u)) == 0) {
            aborted = 1;
        } else {
            uint32_t *extra = (uint32_t *)(uintptr_t)0x0049E434u;
            while (*extra != 0 && !aborted) {
                strcpy(fname, (const char *)(uintptr_t)(*extra));
                strcat(fname, (const char *)(uintptr_t)0x0045B1C4u);
                extra++;
                CALL_STREAM_QUEUE((void *)(uintptr_t)0x0049BA80u, fname, G_PTR(0x004A4280u));
                if (WaitForSingleObject((HANDLE)G_PTR(0x0045B17Cu), 0) == WAIT_OBJECT_0) {
                    aborted = 1;
                }
            }
        }
        if (!aborted) {
            CALL_STREAM_PREFILL((void *)(uintptr_t)0x0049BA80u);
            void *dsb = G_PTR(0x0049BC40u);
            fn_dsb_set_vol_t set_vol = (fn_dsb_set_vol_t)COM_VTBL(dsb)[0x3C / 4];
            set_vol(dsb, ((G_I32(0x0045B168u) * 2) >> 3) - 0x1FFF);
            CALL_STREAM_PLAY((void *)(uintptr_t)0x0049BA80u);

            int32_t st = 1;
            while (!aborted && st != 0) {
                sleep_fn(100);
                do {
                    if (WaitForSingleObject((HANDLE)G_PTR(0x0045B17Cu), 0) == WAIT_OBJECT_0) {
                        aborted = 1;
                    } else if (fading) {
                        if (G_I32(0x0045B168u) < 1) {
                            aborted = 1;
                            if (G_I32(0x0049BC6Cu) == 0) {
                                G_I32(0x0049BC6Cu) = 1;
                                G_I32(0x0049BC70u) = 1;
                            }
                        } else {
                            set_vol(dsb, ((G_I32(0x0045B168u) * 2) >> 3) - 0x1FFF);
                            G_I32(0x0045B168u) -= 0x1000;
                            if (G_I32(0x0045B168u) < 0) G_I32(0x0045B168u) = 0;
                        }
                    } else if (WaitForSingleObject((HANDLE)G_PTR(0x0045B178u), 0) == WAIT_OBJECT_0) {
                        fading = 1;
                        G_I32(0x0049BC6Cu) = 1;
                        G_I32(0x0049BC70u) = 1;
                    }
                    st = CALL_STREAM_POLL((void *)(uintptr_t)0x0049BA80u);
                } while (st == 1);
            }
        }
        CALL_STREAM_STOP((void *)(uintptr_t)0x0049BA80u);
        uint32_t *done_ptr = (uint32_t *)G_PTR(0x0045B170u);
        if (!aborted && done_ptr != NULL) {
            *done_ptr |= G_U32(0x004A426Cu);
        }
        CALL_STREAM_CLOSE((void *)(uintptr_t)0x0049BA80u);
    }
}
static AbSlot *s_ab_VoiceSpeech_ThreadProc;
static DWORD WINAPI ab_VoiceSpeech_ThreadProc(LPVOID a1) {
    return reimpl_VoiceSpeech_ThreadProc(a1);
}

/* @phase P3 @va 0x00407FE0 VoiceSpeech_FadeOut */
static void __cdecl reimpl_VoiceSpeech_FadeOut(void) {
    if (G_U8(0x0045B184u) != 0) {
        get_shimmed_set_event()((HANDLE)G_PTR(0x0045B178u));
    }
}
AB_WRAP_V0(0x00407FE0u, VoiceSpeech_FadeOut)

/* @phase P3 @va 0x00408000 VoiceSpeech_AbortCurrent */
static void __cdecl reimpl_VoiceSpeech_AbortCurrent(void) {
    if (G_U8(0x0045B184u) != 0) {
        get_shimmed_set_event()((HANDLE)G_PTR(0x0045B17Cu));
    }
}
AB_WRAP_V0(0x00408000u, VoiceSpeech_AbortCurrent)

/* =========================================================================
 * Music HAL (7)
 * ========================================================================= */

/* @phase P3 @va 0x00408F60 Music_StartThread */
static uint32_t __cdecl reimpl_Music_StartThread(uint32_t vol) {
    char path[80];
    strcpy(path, (const char *)(uintptr_t)0x0045B348u);
    strcat(path, (const char *)(uintptr_t)0x0045B33Cu);
    void *ff = CALL_FF_INIT(path, 2);
    G_SET_PTR(0x0045B338u, ff);
    if (!ff) return 0u;
    G_U32(0x0045B334u) = vol;
    G_SET_PTR(0x004A4258u, CreateThread(NULL, 0x100000u, reimpl_Music_ThreadProc, NULL,
                                        STACK_SIZE_PARAM_IS_A_RESERVATION, (LPDWORD)(uintptr_t)0x004A4254u));
    return 1u;
}
AB_WRAP_R1(0x00408F60u, Music_StartThread, uint32_t, uint32_t)

/* @phase P3 @va 0x00409000 Music_StopThread */
static void __cdecl reimpl_Music_StopThread(void) {
    reimpl_Music_StopImmediate();
    SetEvent((HANDLE)G_PTR(0x0045B328u));
    SetEvent((HANDLE)G_PTR(0x0045B31Cu));
    DWORD code = 0;
    do {
        GetExitCodeThread((HANDLE)G_PTR(0x004A4258u), &code);
    } while (code == STILL_ACTIVE);
}
AB_WRAP_V0(0x00409000u, Music_StopThread)

/* @phase P3 @va 0x00409050 Music_ThreadProc */
static DWORD WINAPI reimpl_Music_ThreadProc(LPVOID param) {
    (void)param;
    fn_sleep_t sleep_fn = get_shimmed_sleep();
    G_SET_PTR(0x0045B31Cu, CreateEventA(NULL, FALSE, FALSE, NULL));
    G_SET_PTR(0x0045B320u, CreateEventA(NULL, FALSE, FALSE, NULL));
    G_SET_PTR(0x0045B324u, CreateEventA(NULL, FALSE, FALSE, NULL));
    G_SET_PTR(0x0045B328u, CreateEventA(NULL, FALSE, FALSE, NULL));
    CALL_STREAM_INIT((void *)(uintptr_t)0x004A4060u, 4, 0x8000,
                     (const char *)(uintptr_t)0x0045B384u, G_PTR(0x0045B338u));
    char fname[80];
    for (;;) {
        G_U8(0x0045B32Cu) = 0;
        ResetEvent((HANDLE)G_PTR(0x0045B324u));
        ResetEvent((HANDLE)G_PTR(0x0045B320u));
        for (;;) {
            WaitForSingleObject((HANDLE)G_PTR(0x0045B31Cu), INFINITE);
            if (WaitForSingleObject((HANDLE)G_PTR(0x0045B328u), 0) == WAIT_OBJECT_0) {
                return 0;
            }
            if (G_U32(0x004A425Cu) != 0) break;
        }
        G_U8(0x0045B32Cu) = 1;
        uint32_t req = G_U32(0x004A425Cu);
        if (req < 0x21u) {
            strcpy(fname, reimpl_Music_GetDefaultTrack());
        } else {
            strcpy(fname, (const char *)(uintptr_t)req);
            G_U32(0x004A425Cu) = 0;
        }
        strcat(fname, (const char *)(uintptr_t)0x0045B1C4u);
        CALL_STREAM_QUEUE((void *)(uintptr_t)0x004A4060u, fname, G_PTR(0x0045B338u));
        G_I32(0x0045B330u) = G_I32(0x0045B334u);
        void *dsb = G_PTR(0x004A4220u);
        fn_dsb_set_vol_t set_vol = (fn_dsb_set_vol_t)COM_VTBL(dsb)[0x3C / 4];
        set_vol(dsb, ((G_I32(0x0045B334u) * 2) >> 3) - 0x1FFF);
        CALL_STREAM_PREFILL((void *)(uintptr_t)0x004A4060u);
        CALL_STREAM_PLAY((void *)(uintptr_t)0x004A4060u);

        int aborted = 0, fading = 0;
        G_I32(0x004A4054u) = 2;
        while (!aborted && G_I32(0x0049EB88u) != 0 && G_I32(0x004A4054u) != 0) {
            sleep_fn(100);
            do {
                if (WaitForSingleObject((HANDLE)G_PTR(0x0045B324u), 0) == WAIT_OBJECT_0) {
                    aborted = 1;
                } else if (fading) {
                    if (G_I32(0x0045B330u) < 1) {
                        aborted = 1;
                        if (G_I32(0x004A424Cu) == 0) {
                            G_I32(0x004A424Cu) = 1;
                            G_I32(0x004A4250u) = 1;
                        }
                    } else {
                        set_vol(dsb, ((G_I32(0x0045B330u) * 2) >> 3) - 0x1FFF);
                        G_I32(0x0045B330u) -= 0x1000;
                        if (G_I32(0x0045B330u) < 0) G_I32(0x0045B330u) = 0;
                    }
                } else if (WaitForSingleObject((HANDLE)G_PTR(0x0045B320u), 0) == WAIT_OBJECT_0) {
                    fading = 1;
                    G_I32(0x004A4250u) = 1;
                    G_I32(0x004A424Cu) = 1;
                }
                G_I32(0x004A4054u) = CALL_STREAM_POLL((void *)(uintptr_t)0x004A4060u);
            } while (G_I32(0x004A4054u) == 1);
        }
        CALL_STREAM_STOP((void *)(uintptr_t)0x004A4060u);
        CALL_STREAM_CLOSE((void *)(uintptr_t)0x004A4060u);
        uint32_t cur_req = G_U32(0x004A425Cu);
        if (!aborted && cur_req < 0x21u && (cur_req & 0x10u) != 0) {
            SetEvent((HANDLE)G_PTR(0x0045B31Cu));
        }
    }
}
static AbSlot *s_ab_Music_ThreadProc;
static DWORD WINAPI ab_Music_ThreadProc(LPVOID a1) {
    return reimpl_Music_ThreadProc(a1);
}

/* @phase P3 @va 0x00409360 Music_PlayTrack */
static void __cdecl reimpl_Music_PlayTrack(uint32_t track) {
    if (G_U8(0x0045B32Cu) != 0) {
        SetEvent((HANDLE)G_PTR(0x0045B320u));
    }
    G_U32(0x004A425Cu) = track;
    if (track != 0 && G_PTR(0x0045B31Cu) != NULL) {
        G_U8(0x0045B32Cu) = 1;
    }
    SetEvent((HANDLE)G_PTR(0x0045B31Cu));
}
AB_WRAP_V1(0x00409360u, Music_PlayTrack, uint32_t)

/* @phase P3 @va 0x004093A0 Music_FadeOut */
static void __cdecl reimpl_Music_FadeOut(void) {
    if (G_U8(0x0045B32Cu) != 0) {
        SetEvent((HANDLE)G_PTR(0x0045B320u));
    }
}
AB_WRAP_V0(0x004093A0u, Music_FadeOut)

/* @phase P3 @va 0x004093C0 Music_StopImmediate */
static void __cdecl reimpl_Music_StopImmediate(void) {
    if (G_U8(0x0045B32Cu) != 0) {
        SetEvent((HANDLE)G_PTR(0x0045B324u));
    }
}
AB_WRAP_V0(0x004093C0u, Music_StopImmediate)

/* @phase P3 @va 0x004093E0 Music_GetDefaultTrack */
static const char * __cdecl reimpl_Music_GetDefaultTrack(void) {
    return (const char *)(uintptr_t)0x0045B390u;
}
AB_WRAP_R0(0x004093E0u, Music_GetDefaultTrack, const char *)

/* =========================================================================
 * TGVVideo HAL (21)
 * ========================================================================= */

/* @phase P3 @va 0x00401070 TGV_OpenAndStartReader */
static uint32_t __cdecl reimpl_TGV_OpenAndStartReader(const char *path) {
    G_I32(0x004A50A4u) = -1;
    int32_t fd = CALL_CRT_OPEN(path, 0x8000, 0);
    G_I32(0x004A50A4u) = fd;
    if (fd == -1) return 0u;
    HANDLE h = CreateThread(NULL, 0x100000u, reimpl_TGV_ReaderThreadProc, NULL,
                            STACK_SIZE_PARAM_IS_A_RESERVATION, (LPDWORD)(uintptr_t)0x004A50E8u);
    G_SET_PTR(0x004A50ECu, h);
    return (uint32_t)SetThreadPriority(h, THREAD_PRIORITY_NORMAL);
}
AB_WRAP_R1(0x00401070u, TGV_OpenAndStartReader, uint32_t, const char *)

/* @phase P3 @va 0x004010D0 TGV_ReaderThreadProc */
static DWORD WINAPI reimpl_TGV_ReaderThreadProc(LPVOID param) {
    (void)param;
    fn_sleep_t sleep_fn = get_shimmed_sleep();
    G_U8(0x004A5114u) = 0;
    uint32_t blocks_read = 0;
    while (G_U8(0x004A5114u) == 0) {
        while (G_I32(0x0049EB88u) == 0 && G_U8(0x0045B104u) == 0) {
            sleep_fn(1000);
        }
        uint32_t ap = G_U32(0x004A50E4u);
        uint32_t vp = G_U32(0x004A50B0u);
        uint32_t lo = (vp < ap) ? vp : ap;
        uint32_t hi = (vp < ap) ? ap : vp;
        if (lo == 0xFFFFFFFFu) lo = hi;
        uint32_t wp = G_U32(0x004A50B8u);
        int32_t avail;
        if (hi == lo && blocks_read == 0) {
            avail = 0x40000;
        } else if (wp < lo) {
            avail = (int32_t)(lo - wp);
        } else if (wp > hi) {
            avail = (int32_t)(lo - wp + 0x40000u);
        } else {
            avail = (int32_t)(hi - wp);
        }
        if (avail > 0x2000) {
            int32_t n = CALL_CRT_READ(G_I32(0x004A50A4u), (void *)(uintptr_t)wp, 0x2000u);
            if (n > 0) {
                blocks_read++;
                wp += (uint32_t)n;
                if (wp >= G_U32(0x004A5118u)) wp = G_U32(0x004A50A8u);
                G_U32(0x004A50B8u) = wp;
            }
            if (n != 0x2000) G_U8(0x004A5114u) = 1;
        } else {
            sleep_fn(0);
        }
    }
    while (G_U8(0x004A5100u) == 0 && G_U8(0x004A506Cu) == 0) {
        sleep_fn(0);
    }
    CALL_CRT_CLOSE(G_I32(0x004A50A4u));
    return 0;
}
static AbSlot *s_ab_TGV_ReaderThreadProc;
static DWORD WINAPI ab_TGV_ReaderThreadProc(LPVOID a1) {
    return reimpl_TGV_ReaderThreadProc(a1);
}

/* @phase P3 @va 0x00401290 TGV_InitAudioStream */
static void __cdecl reimpl_TGV_InitAudioStream(void) {
    G_U8(0x004A511Du) = 0;
    G_U8(0x004A5100u) = 0;
    G_I32(0x004A5088u) = 0;
    G_U8(0x004A5115u) = 0;
    if ((uintptr_t)CALL_TGV_GET_AUDIO() == (uintptr_t)0xFFFFFFFFu) return;

    const uint8_t *hdr = (const uint8_t *)G_PTR(0x004A50E4u);
    G_U32(0x004A50C0u) = hdr[0x12];
    G_U8(0x004A50F8u)  = (hdr[0x10] != 1) ? 1 : 0;
    G_U8(0x004A5108u)  = (hdr[0x10] == 1) ? 1 : 0;
    G_U32(0x004A507Cu) = (uint32_t)(hdr[0x11] - 1);

    uint8_t *wfx = (uint8_t *)sh_low_calloc(1, 18);
    uint16_t ch = hdr[0x11];
    uint32_t rate = *(const uint32_t *)(hdr + 0x0C);
    uint16_t align = (uint16_t)hdr[0x10] * ch;
    uint32_t bps = (uint32_t)align * rate;
    G_U32(0x004A5070u) = bps / 15u;
    *(uint16_t *)(wfx + 0)  = 1;
    *(uint16_t *)(wfx + 2)  = ch;
    *(uint32_t *)(wfx + 4)  = rate;
    *(uint32_t *)(wfx + 8)  = bps;
    *(uint16_t *)(wfx + 12) = align;
    *(uint16_t *)(wfx + 14) = (uint16_t)(hdr[0x10] << 3);

    uint32_t dsbd[5];
    dsbd[0] = 0x14u;
    dsbd[1] = 0x80u;
    dsbd[2] = bps * 4u;
    dsbd[3] = 0;
    dsbd[4] = (uint32_t)(uintptr_t)wfx;

    void *ds = G_PTR(0x0045F294u);
    void *dsb = NULL;
    fn_ds_create_buf_t create_buf = (fn_ds_create_buf_t)COM_VTBL(ds)[0x0C / 4];
    HRESULT hr = create_buf(ds, dsbd, &dsb, NULL);
    sh_low_free(wfx);
    if (hr != 0) {
        CALL_CRT_EXIT(0x1003);
        return;
    }
    G_SET_PTR(0x004A50FCu, dsb);
    G_U32(0x004A50C8u) = 0;
    G_U32(0x004A5074u) = 0;
    G_U32(0x004A50F0u) = bps * 4u;

    void *prim = reimpl_AudioSFX_SetupPrimaryBuffer(G_PTR(0x0045B610u), rate, ch, (uint32_t)hdr[0x10] << 3);
    G_SET_PTR(0x0045B610u, prim);
    if (!prim) {
        CALL_CRT_EXIT(0x1004);
        return;
    }
    if (G_U32(0x004A50C0u) != 0) {
        G_U32(0x004A50C4u) = 0;
        G_U32(0x004A50F4u) = 0;
    }
    CALL_TGV_ADV_AUDIO();
    for (int i = 0; i < 6; i++) {
        uint8_t done = CALL_TGV_DECODE_AUDIO();
        G_U8(0x004A5100u) = done;
        if (done != 0) break;
    }
    HANDLE h = CreateThread(NULL, 0x100000u, reimpl_TGV_AudioThreadProc, NULL,
                            STACK_SIZE_PARAM_IS_A_RESERVATION, (LPDWORD)(uintptr_t)0x004A5110u);
    G_SET_PTR(0x004A5104u, h);
    SetThreadPriority(h, THREAD_PRIORITY_NORMAL);
    reimpl_TGV_StartAudioPlayback();
}
AB_WRAP_V0(0x00401290u, TGV_InitAudioStream)

/* @phase P3 @va 0x004014F0 TGV_StartNoAudioTimer */
static void __cdecl reimpl_TGV_StartNoAudioTimer(void) {
    fn_time_set_event_t tset = get_shimmed_tset();
    G_U32(0x004A5084u) = (uint32_t)tset(0x42u, 10u, reimpl_TGV_FrameTimerCb, 0, TIME_PERIODIC);
    G_U8(0x004A511Cu) = 1;
}
AB_WRAP_V0(0x004014F0u, TGV_StartNoAudioTimer)

/* @phase P3 @va 0x00401510 TGV_AudioThreadProc */
static DWORD WINAPI reimpl_TGV_AudioThreadProc(LPVOID param) {
    (void)param;
    fn_sleep_t sleep_fn = get_shimmed_sleep();
    for (;;) {
        if (G_I32(0x004A508Cu) + 2 < G_I32(0x004A5088u) && G_U8(0x004A5100u) == 0 && G_U8(0x004A511Du) == 0) {
            sleep_fn(10);
        }
        if (G_U8(0x004A511Du) == 0) {
            G_U8(0x004A5100u) = CALL_TGV_DECODE_AUDIO();
            sleep_fn(0);
        }
        if (G_U8(0x004A5100u) != 0 || G_U8(0x004A511Du) != 0) {
            if (G_U8(0x004A511Du) == 0) {
                void *dsb = G_PTR(0x004A50FCu);
                fn_dsb_set_vol_t set_vol = (fn_dsb_set_vol_t)COM_VTBL(dsb)[0x3C / 4];
                fn_dsb_get_pos_t get_pos = (fn_dsb_get_pos_t)COM_VTBL(dsb)[0x10 / 4];
                fn_dsb_get_status_t get_st = (fn_dsb_get_status_t)COM_VTBL(dsb)[0x24 / 4];
                if (G_I32(0x004A50B4u) > -9000) G_I32(0x004A50B4u) -= 500;
                set_vol(dsb, G_I32(0x004A50B4u));
                while ((uint8_t)reimpl_TGV_FillSilenceTail() == 0) {
                    sleep_fn(0);
                }
                G_I32(0x004A50B4u) -= 3000;
                if (G_I32(0x004A50B4u) < -9999) G_I32(0x004A50B4u) = -9999;
                set_vol(dsb, G_I32(0x004A50B4u));
                int done = 0;
                DWORD prev_pos = 0;
                DWORD status = 1;
                do {
                    sleep_fn(0);
                    DWORD play_pos = 0, write_pos = 0;
                    get_pos(dsb, &play_pos, &write_pos);
                    if (play_pos > G_U32(0x004A50C8u) || play_pos < prev_pos) done = 1;
                    prev_pos = play_pos;
                    get_st(dsb, &status);
                } while (status == 1 && !done);
            }
            reimpl_TGV_StopAudioPlayback();
            return 0;
        }
    }
}
static AbSlot *s_ab_TGV_AudioThreadProc;
static DWORD WINAPI ab_TGV_AudioThreadProc(LPVOID a1) {
    return reimpl_TGV_AudioThreadProc(a1);
}

/* @phase P3 @va 0x00401670 TGV_StartAudioPlayback */
static void __cdecl reimpl_TGV_StartAudioPlayback(void) {
    G_U8(0x004A5115u) = 1;
    int32_t vol = ((int32_t)((G_U32(0x004A3094u) << 8) | 0xF8u) >> 3) - 0x1FFF;
    G_I32(0x004A50B4u) = vol;
    void *dsb = G_PTR(0x004A50FCu);
    fn_dsb_set_vol_t set_vol = (fn_dsb_set_vol_t)COM_VTBL(dsb)[0x3C / 4];
    fn_dsb_play_t play = (fn_dsb_play_t)COM_VTBL(dsb)[0x30 / 4];
    set_vol(dsb, vol);
    play(dsb, 0, 0, 1u);
}
AB_WRAP_V0(0x00401670u, TGV_StartAudioPlayback)

/* @phase P3 @va 0x004016B0 TGV_StopAudioPlayback */
static void __cdecl reimpl_TGV_StopAudioPlayback(void) {
    void *dsb = G_PTR(0x004A50FCu);
    fn_dsb_stop_t stop = (fn_dsb_stop_t)COM_VTBL(dsb)[0x48 / 4];
    stop(dsb);
    G_U8(0x004A5115u) = 0;
    G_U8(0x004A5100u) = 1;
}
AB_WRAP_V0(0x004016B0u, TGV_StopAudioPlayback)

/* @phase P3 @va 0x004016D0 TGV_FrameTimerCb */
static void WINAPI reimpl_TGV_FrameTimerCb(
    UINT uID, UINT uMsg, DWORD_PTR uUser, DWORD_PTR d1, DWORD_PTR d2)
{
    (void)uID; (void)uMsg; (void)uUser; (void)d1; (void)d2;
    G_I32(0x004A508Cu) += 1;
}
static AbSlot *s_ab_TGV_FrameTimerCb;
static void WINAPI ab_TGV_FrameTimerCb(UINT a1, UINT a2, DWORD_PTR a3, DWORD_PTR a4, DWORD_PTR a5) {
    reimpl_TGV_FrameTimerCb(a1, a2, a3, a4, a5);
}

/* @phase P3 @va 0x004016E0 TGV_SyncVideoClock */
static void __cdecl reimpl_TGV_SyncVideoClock(void) {
    CALL_PUMP_WIN_MSGS();
    if (G_U8(0x004A5115u) == 0) {
        G_I32(0x004A508Cu) += 1;
        return;
    }
    void *dsb = G_PTR(0x004A50FCu);
    DWORD play_pos = 0, write_pos = 0;
    fn_dsb_get_pos_t get_pos = (fn_dsb_get_pos_t)COM_VTBL(dsb)[0x10 / 4];
    get_pos(dsb, &play_pos, &write_pos);
    int32_t delta = (int32_t)play_pos - G_I32(0x004A5074u);
    if (delta < 0) delta += G_I32(0x004A50F0u);
    if (delta > G_I32(0x004A5070u)) {
        if (G_I32(0x004A508Cu) < G_I32(0x004A5088u)) {
            G_I32(0x004A508Cu) += 1;
        }
        G_I32(0x004A5074u) += G_I32(0x004A5070u);
        if (G_I32(0x004A5074u) >= G_I32(0x004A50F0u)) {
            G_I32(0x004A5074u) -= G_I32(0x004A50F0u);
        }
    }
}
AB_WRAP_V0(0x004016E0u, TGV_SyncVideoClock)

/* @phase P3 @va 0x004018B0 TGV_WriteAudioPcm */
static uint32_t __cdecl reimpl_TGV_WriteAudioPcm(const void *pcm, int32_t bytes) {
    fn_sleep_t sleep_fn = get_shimmed_sleep();
    void *dsb = G_PTR(0x004A50FCu);
    int32_t cur = G_I32(0x004A50C8u);
    int32_t buf_sz = G_I32(0x004A50F0u);
    int32_t end = cur + bytes;
    if (end >= buf_sz) end -= buf_sz;

    fn_dsb_get_pos_t get_pos = (fn_dsb_get_pos_t)COM_VTBL(dsb)[0x10 / 4];
    DWORD play_pos = 0, write_pos = 0;
    get_pos(dsb, &play_pos, &write_pos);
    while ((cur < end && (int32_t)play_pos > cur && (int32_t)play_pos < end) ||
           (end < cur && ((int32_t)play_pos > cur || (int32_t)play_pos < end))) {
        sleep_fn(0);
        while (G_I32(0x0049EB88u) == 0 && G_U8(0x0045B104u) == 0) sleep_fn(1000);
        get_pos(dsb, &play_pos, &write_pos);
    }
    while (G_I32(0x0049EB88u) == 0 && G_U8(0x0045B104u) == 0) sleep_fn(1000);

    void *p1 = NULL, *p2 = NULL;
    DWORD l1 = 0, l2 = 0;
    fn_dsb_lock_t lock = (fn_dsb_lock_t)COM_VTBL(dsb)[0x2C / 4];
    HRESULT hr = lock(dsb, (DWORD)cur, (DWORD)bytes, &p1, &l1, &p2, &l2, 0);
    if (hr == DSERR_BUFFERLOST_H) {
        while (G_I32(0x0049EB88u) == 0 && G_U8(0x0045B104u) == 0) sleep_fn(1000);
        fn_dsb_restore_t restore = (fn_dsb_restore_t)COM_VTBL(dsb)[0x50 / 4];
        restore(dsb);
        hr = lock(dsb, (DWORD)cur, (DWORD)bytes, &p1, &l1, &p2, &l2, 0);
    }
    if (hr == 0) {
        if (p1 && l1) memcpy(p1, pcm, l1);
        if (p2 && l2) memcpy(p2, (const uint8_t *)pcm + l1, l2);
        fn_dsb_unlock_t unlock = (fn_dsb_unlock_t)COM_VTBL(dsb)[0x4C / 4];
        if (unlock(dsb, p1, l1, p2, l2) == 0) {
            cur += bytes;
            if (cur >= buf_sz) cur -= buf_sz;
            G_I32(0x004A50C8u) = cur;
            return 1u;
        }
    }
    return 0u;
}
AB_WRAP_R2(0x004018B0u, TGV_WriteAudioPcm, uint32_t, const void *, int32_t)

/* @phase P3 @va 0x00401AB0 TGV_FillSilenceTail */
static uint32_t __cdecl reimpl_TGV_FillSilenceTail(void) {
    void *dsb = G_PTR(0x004A50FCu);
    int32_t cur = G_I32(0x004A50C8u);
    int32_t buf_sz = G_I32(0x004A50F0u);
    DWORD play_pos = 0, write_pos = 0;
    fn_dsb_get_pos_t get_pos = (fn_dsb_get_pos_t)COM_VTBL(dsb)[0x10 / 4];
    get_pos(dsb, &play_pos, &write_pos);
    int32_t len = (cur <= (int32_t)play_pos) ? ((int32_t)play_pos - cur) : (buf_sz - cur);
    void *p1 = NULL, *p2 = NULL;
    DWORD l1 = 0, l2 = 0;
    fn_dsb_lock_t lock = (fn_dsb_lock_t)COM_VTBL(dsb)[0x2C / 4];
    HRESULT hr = lock(dsb, (DWORD)cur, (DWORD)len, &p1, &l1, &p2, &l2, 0);
    if (hr == DSERR_BUFFERLOST_H) {
        fn_dsb_restore_t restore = (fn_dsb_restore_t)COM_VTBL(dsb)[0x50 / 4];
        restore(dsb);
        hr = lock(dsb, (DWORD)cur, (DWORD)len, &p1, &l1, &p2, &l2, 0);
    }
    if (hr == 0) {
        uint8_t fill = (G_U8(0x004A50F8u) != 0) ? 0x00u : 0x80u;
        if (p1 && l1) memset(p1, fill, l1);
        fn_dsb_unlock_t unlock = (fn_dsb_unlock_t)COM_VTBL(dsb)[0x4C / 4];
        if (unlock(dsb, p1, l1, p2, l2) == 0) {
            return (cur > (int32_t)play_pos) ? 1u : 0u;
        }
    }
    return 0u;
}
AB_WRAP_R0(0x00401AB0u, TGV_FillSilenceTail, uint32_t)

/* @phase P3 @va 0x00401EC0 TGV_StopReaderAndFree */
static void __cdecl reimpl_TGV_StopReaderAndFree(void) {
    if (G_U8(0x004A5114u) == 0) {
        G_U8(0x004A5114u) = 1;
        reimpl_TGV_WaitThreadExit((HANDLE)G_PTR(0x004A50ECu));
    }
    CALL_MEM_FREE(G_PTR(0x004A50A8u));
}
AB_WRAP_V0(0x00401EC0u, TGV_StopReaderAndFree)

/* @phase P3 @va 0x00401EF0 TGV_StopNoAudioTimer */
static void __cdecl reimpl_TGV_StopNoAudioTimer(void) {
    if (G_U8(0x004A511Cu) != 0) {
        fn_time_kill_event_t tkill = get_shimmed_tkill();
        tkill((UINT)G_U32(0x004A5084u));
    }
}
AB_WRAP_V0(0x00401EF0u, TGV_StopNoAudioTimer)

/* @phase P3 @va 0x00401F10 TGV_StopAudioStream */
static void __cdecl reimpl_TGV_StopAudioStream(void) {
    if (G_U8(0x004A428Cu) != 0) {
        fn_sleep_t sleep_fn = get_shimmed_sleep();
        G_U8(0x004A511Du) = 1;
        while (G_U8(0x004A5115u) != 0) sleep_fn(0);
        reimpl_TGV_WaitThreadExit((HANDLE)G_PTR(0x004A5104u));
        void *dsb = G_PTR(0x004A50FCu);
        fn_com_release_t rel = (fn_com_release_t)COM_VTBL(dsb)[8 / 4];
        rel(dsb);
        G_SET_PTR(0x0045B610u, reimpl_AudioSFX_SetupPrimaryBuffer(G_PTR(0x0045B610u), 22050u, 2u, 16u));
    }
}
AB_WRAP_V0(0x00401F10u, TGV_StopAudioStream)

/* @phase P3 @va 0x00401F80 TGV_WaitThreadExit */
static void __cdecl reimpl_TGV_WaitThreadExit(HANDLE hThread) {
    fn_sleep_t sleep_fn = get_shimmed_sleep();
    DWORD code = 0;
    do {
        sleep_fn(0);
        GetExitCodeThread(hThread, &code);
    } while (code == STILL_ACTIVE);
}
AB_WRAP_V1(0x00401F80u, TGV_WaitThreadExit, HANDLE)

/* @phase P3 @va 0x00407650 TGV_PlayBlocking */
static void __cdecl reimpl_TGV_PlayBlocking(const char *path) {
    fn_sleep_t sleep_fn = get_shimmed_sleep();
    G_U8(0x0045B104u) = 0;
    G_U8(0x0045B108u) = 1;
    reimpl_TGV_StartAsyncLoad(path);
    while (G_I32(0x004A4290u) == 0) sleep_fn(100);
    reimpl_TGV_WaitThreadExit((HANDLE)G_PTR(0x004A4284u));
    if (G_I32(0x004A4290u) != 2) {
        reimpl_TGV_PlayLoaded();
    }
    G_U8(0x0045B108u) = 0;
}
AB_WRAP_V1(0x00407650u, TGV_PlayBlocking, const char *)

/* @phase P3 @va 0x004076D0 TGV_StartAsyncLoad */
static void __cdecl reimpl_TGV_StartAsyncLoad(const char *path) {
    G_U8(0x0045B108u) = 1;
    G_I32(0x004A4290u) = 0;
    CALL_TGV_INIT_BUF();
    reimpl_TGV_OpenAndStartReader(path);
    HANDLE h = CreateThread(NULL, 0x100000u, reimpl_TGV_PrebufThreadProc, (LPVOID)path,
                            STACK_SIZE_PARAM_IS_A_RESERVATION, (LPDWORD)(uintptr_t)0x004A4288u);
    G_SET_PTR(0x004A4284u, h);
    SetThreadPriority(h, THREAD_PRIORITY_NORMAL);
}
AB_WRAP_V1(0x004076D0u, TGV_StartAsyncLoad, const char *)

/* @phase P3 @va 0x00407730 TGV_PrebufThreadProc */
static DWORD WINAPI reimpl_TGV_PrebufThreadProc(LPVOID param) {
    (void)param;
    G_U8(0x0045B108u) = 1;
    G_U8(0x004A428Cu) = CALL_TGV_PREBUF(6);
    if (G_I32(0x004A4290u) == 2) {
        reimpl_TGV_StopReaderAndFree();
        return 0;
    }
    G_I32(0x004A4290u) = 1;
    return 1;
}
static AbSlot *s_ab_TGV_PrebufThreadProc;
static DWORD WINAPI ab_TGV_PrebufThreadProc(LPVOID a1) {
    return reimpl_TGV_PrebufThreadProc(a1);
}

/* @phase P3 @va 0x00407780 TGV_PlayLoaded */
static void __cdecl reimpl_TGV_PlayLoaded(void) {
    fn_sleep_t sleep_fn = get_shimmed_sleep();
    G_U8(0x0045B108u) = 1;
    if (G_I32(0x004A4290u) == 2) {
        G_U8(0x0045B108u) = 0;
        return;
    }
    G_I32(0x00483BB4u) = 0;
    G_U8(0x004A506Cu) = 0;
    CALL_TGV_INIT_DEC();
    CALL_TGV_DEC_FRAME(0);
    G_I32(0x00483BB4u) = 1;
    if (G_I32(0x0045A6FCu) == 0) {
        CALL_APPLY_PAL((void *)(uintptr_t)0x004A1FD0u);
    } else {
        CALL_BUILD_16BPP_LUT(G_PTR(0x0049CA18u), (void *)(uintptr_t)0x004A1FD0u);
        G_U8(0x0045DF50u) = 0;
        G_U8(0x0045DF54u) = 0;
    }
    uint32_t dec_fb = *(uint32_t *)((uint8_t *)G_PTR(0x004A45E4u) + 0x28);
    void *surf = (dec_fb == G_U32(0x004A2714u)) ? G_PTR(0x0045F288u) : G_PTR(0x0045F284u);
    CALL_BLIT_TO_BACK(surf);
    CALL_PRESENT_POLL(0);
    if (G_U8(0x004A428Cu) == 0) {
        G_U8(0x004A5100u) = 1;
        reimpl_TGV_StartNoAudioTimer();
    } else {
        reimpl_TGV_InitAudioStream();
    }
    int finished = 0;
    for (;;) {
        if (G_U8(0x004A506Cu) == 0) {
            CALL_TGV_DEC_FRAME(0);
            dec_fb = *(uint32_t *)((uint8_t *)G_PTR(0x004A45E4u) + 0x28);
            surf = (dec_fb == G_U32(0x004A2714u)) ? G_PTR(0x0045F288u) : G_PTR(0x0045F284u);
            CALL_BLIT_TO_BACK(surf);
            if (G_U8(0x004A428Cu) == 0 || G_U8(0x004A5100u) == 0) {
                while (G_I32(0x004A508Cu) <= G_I32(0x00483BB4u) || G_I32(0x004A5088u) <= G_I32(0x00483BB4u)) {
                    reimpl_TGV_SyncVideoClock();
                }
            } else {
                while (G_I32(0x004A508Cu) <= G_I32(0x00483BB4u) && G_U8(0x004A5115u) != 0) {
                    reimpl_TGV_SyncVideoClock();
                }
            }
            G_I32(0x00483BB4u) += 1;
            CALL_PRESENT_POLL(0);
        } else {
            sleep_fn(0);
        }
        if (G_U8(0x004A506Cu) != 0 && G_U8(0x004A5100u) != 0) finished = 1;
        if (CALL_TGV_CHECK_ABORT() != 0 || finished) {
            reimpl_TGV_Shutdown();
            return;
        }
    }
}
AB_WRAP_V0(0x00407780u, TGV_PlayLoaded)

/* @phase P3 @va 0x00407950 TGV_Shutdown */
static void __cdecl reimpl_TGV_Shutdown(void) {
    if (G_U8(0x0045B108u) == 0) return;
    G_U8(0x0045B104u) = 1;
    if (G_U8(0x004A428Cu) != 0) {
        reimpl_TGV_StopAudioStream();
    } else {
        reimpl_TGV_StopNoAudioTimer();
        if (G_U8(0x004A428Cu) != 0) reimpl_TGV_StopAudioStream();
    }
    reimpl_TGV_StopReaderAndFree();
    CALL_TGV_FREE_DEC(G_PTR(0x00483BB0u));
    G_U8(0x0045B108u) = 0;
    G_U8(0x0045B104u) = 0;
}
AB_WRAP_V0(0x00407950u, TGV_Shutdown)

/* @phase P3 @va 0x00408A30 TGV_KillIntroTimer */
static void __cdecl reimpl_TGV_KillIntroTimer(void) {
    fn_time_kill_event_t tkill = get_shimmed_tkill();
    tkill((UINT)G_U32(0x004A4260u));
}
AB_WRAP_V0(0x00408A30u, TGV_KillIntroTimer)

void reimpl_register_hal_audio_media(void) {
    oracle_register_sim_timer_cb((void *)reimpl_AudioSFX_MotionTrackerTimerCb);
    oracle_register_sim_timer_cb((void *)reimpl_AudioSFX_HeartbeatTimerCb1);
    oracle_register_sim_timer_cb((void *)reimpl_AudioSFX_HeartbeatTimerCb2);
    oracle_register_voice_thread_proc((void *)reimpl_VoiceSpeech_ThreadProc);

    AB_REG(0x004298B0u, AudioSFX_InitDirectSound, 2);
    AB_REG(0x0040A660u, AudioSFX_SetupPrimaryBuffer, 2);
    AB_REG(0x0040A3D0u, AudioSFX_Init, 2);
    AB_REG(0x0040A470u, AudioSFX_Shutdown, 2);
    AB_REG(0x0040A4B0u, AudioSFX_ResetChannels, 2);
    AB_REG(0x0040A560u, AudioSFX_ReleaseBank, 2);
    AB_REG(0x0040A590u, AudioSFX_LoadBank, 2);
    AB_REG(0x0040A790u, AudioSFX_CreateBufferFromWav, 2);
    AB_REG(0x0040A840u, AudioSFX_ParseWav, 2);
    AB_REG(0x0040A930u, AudioSFX_UploadPcm, 2);
    AB_REG(0x0040AA50u, AudioSFX_PlaySound, 2);
    AB_REG(0x0040ADE0u, AudioSFX_StopByHandle, 2);
    AB_REG(0x0040AE10u, AudioSFX_SetPositionByHandle, 2);
    AB_REG(0x0040AE40u, AudioSFX_SetVolumeByHandle, 2);
    AB_REG(0x0040AE80u, AudioSFX_FindChannelByHandle, 2);
    AB_REG(0x0040AEC0u, AudioSFX_StopAll, 2);
    AB_REG(0x0040AF10u, AudioSFX_StopChannel, 2);
    AB_REG(0x0040AF30u, AudioSFX_CalcSpatialPanVol, 2);
    AB_REG(0x0040B130u, AudioSFX_UpdateAllSpatial, 2);
    AB_REG(0x0042AAB0u, AudioSFX_StopMissionTimers, 2);
    AB_REG(0x0042B0D0u, AudioSFX_MotionTrackerTimerCb, 2);
    AB_REG(0x0042B1D0u, AudioSFX_HeartbeatTimerCb1, 2);
    AB_REG(0x0042B260u, AudioSFX_HeartbeatTimerCb2, 2);

    AB_REG(0x00407B30u, VoiceSpeech_StartThread, 2);
    AB_REG(0x00407B70u, VoiceSpeech_StopThread, 2);
    AB_REG(0x00407BE0u, VoiceSpeech_ThreadProc, 2);
    AB_REG(0x00407FE0u, VoiceSpeech_FadeOut, 2);
    AB_REG(0x00408000u, VoiceSpeech_AbortCurrent, 2);

    AB_REG(0x00408F60u, Music_StartThread, 2);
    AB_REG(0x00409000u, Music_StopThread, 2);
    AB_REG(0x00409050u, Music_ThreadProc, 2);
    AB_REG(0x00409360u, Music_PlayTrack, 2);
    AB_REG(0x004093A0u, Music_FadeOut, 2);
    AB_REG(0x004093C0u, Music_StopImmediate, 2);
    AB_REG(0x004093E0u, Music_GetDefaultTrack, 1);

    AB_REG(0x00401070u, TGV_OpenAndStartReader, 2);
    AB_REG(0x004010D0u, TGV_ReaderThreadProc, 2);
    AB_REG(0x00401290u, TGV_InitAudioStream, 2);
    AB_REG(0x004014F0u, TGV_StartNoAudioTimer, 2);
    AB_REG(0x00401510u, TGV_AudioThreadProc, 2);
    AB_REG(0x00401670u, TGV_StartAudioPlayback, 2);
    AB_REG(0x004016B0u, TGV_StopAudioPlayback, 2);
    AB_REG(0x004016D0u, TGV_FrameTimerCb, 2);
    AB_REG(0x004016E0u, TGV_SyncVideoClock, 2);
    AB_REG(0x004018B0u, TGV_WriteAudioPcm, 2);
    AB_REG(0x00401AB0u, TGV_FillSilenceTail, 2);
    AB_REG(0x00401EC0u, TGV_StopReaderAndFree, 2);
    AB_REG(0x00401EF0u, TGV_StopNoAudioTimer, 2);
    AB_REG(0x00401F10u, TGV_StopAudioStream, 2);
    AB_REG(0x00401F80u, TGV_WaitThreadExit, 2);
    AB_REG(0x00407650u, TGV_PlayBlocking, 2);
    AB_REG(0x004076D0u, TGV_StartAsyncLoad, 2);
    AB_REG(0x00407730u, TGV_PrebufThreadProc, 2);
    AB_REG(0x00407780u, TGV_PlayLoaded, 2);
    AB_REG(0x00407950u, TGV_Shutdown, 2);
    AB_REG(0x00408A30u, TGV_KillIntroTimer, 2);
}
