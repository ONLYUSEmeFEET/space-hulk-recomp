/*
 * hal_netplay_entry.c - Phase 3 Step 3.1D: Audio Streamer (11), NetplayDPlay & UI (20),
 * and WinMain / WndProc / Startup Init (19) = 50 functions.
 */
#include "host/ab_verify.h"
#include "host/low_alloc.h"
#include "host/shims.h"

#include <windows.h>
#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

#define COM_VTBL(obj) (*(void ** const *)(obj))
typedef HRESULT (WINAPI *fn_ds_create_buf_t)(void *, const void *, void **, void *);
typedef HRESULT (WINAPI *fn_dsb_get_pos_t)(void *, DWORD *, DWORD *);
typedef HRESULT (WINAPI *fn_dsb_lock_t)(void *, DWORD, DWORD, void **, DWORD *, void **, DWORD *, DWORD);
typedef HRESULT (WINAPI *fn_dsb_play_t)(void *, DWORD, DWORD, DWORD);
typedef HRESULT (WINAPI *fn_dsb_set_pos_t)(void *, DWORD);
typedef HRESULT (WINAPI *fn_dsb_set_vol_t)(void *, LONG);
typedef HRESULT (WINAPI *fn_dsb_stop_t)(void *);
typedef HRESULT (WINAPI *fn_dsb_unlock_t)(void *, void *, DWORD, void *, DWORD);
typedef HRESULT (WINAPI *fn_dd_create_pal_t)(void *, DWORD, void *, void **, void *);
typedef HRESULT (WINAPI *fn_dd_create_surf_t)(void *, const void *, void **, void *);
typedef HRESULT (WINAPI *fn_dds_get_attached_t)(void *, const uint32_t *, void **);
typedef HRESULT (WINAPI *fn_dds_get_blt_status_t)(void *, DWORD);
typedef HRESULT (WINAPI *fn_dds_get_caps_t)(void *, uint32_t *);
typedef HRESULT (WINAPI *fn_dds_get_pf_t)(void *, void *);

typedef HICON (WINAPI *fn_load_icon_a_t)(HINSTANCE, LPCSTR);
typedef int   (WINAPI *fn_get_sys_metrics_t)(int);
typedef HWND  (WINAPI *fn_create_win_ex_a_t)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
typedef BOOL  (WINAPI *fn_get_cursor_pos_t)(LPPOINT);
typedef BOOL  (WINAPI *fn_qpf_t)(LARGE_INTEGER *);
typedef BOOL  (WINAPI *fn_qpc_t)(LARGE_INTEGER *);
typedef LSTATUS (WINAPI *fn_reg_open_t)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
typedef LSTATUS (WINAPI *fn_reg_query_t)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
typedef LSTATUS (WINAPI *fn_reg_close_t)(HKEY);

#define DDERR_WASSTILLDRAWING_H ((HRESULT)0x8876021Cu)

/* Callee helpers */
#define CALL_FF_OPEN(ff, n)           ((void *(__cdecl *)(void *, const char *))SH_FN(0x00402190u))((ff), (n))
#define CALL_FF_CLOSE(h)              ((void (__cdecl *)(void *))SH_FN(0x004022C0u))(h)
#define CALL_FF_READ(ff, h, b, sz)    ((uint8_t (__cdecl *)(void *, void *, void *, uint32_t))SH_FN(0x004022F0u))((ff), (h), (b), (sz))
#define CALL_DD_INIT_DEV()            ((uint32_t (__cdecl *)(void))SH_FN(0x00403EE0u))()
#define CALL_DD_COLOR_FILL(s, c)      ((uint32_t (__cdecl *)(void *, uint32_t))SH_FN(0x00404330u))((s), (c))
#define CALL_DD_SET_PAL(s, p)         ((uint32_t (__cdecl *)(void *, void *))SH_FN(0x004044E0u))((s), (p))
#define CALL_DD_BLTFAST(s, d)         ((uint32_t (__cdecl *)(void *, void *))SH_FN(0x00404500u))((s), (d))
#define CALL_DD_LOCK(s, d)            ((uint32_t (__cdecl *)(void *, uint32_t *))SH_FN(0x00404540u))((s), (d))
#define CALL_DD_UNLOCK(s, d)          ((uint32_t (__cdecl *)(void *, const uint32_t *))SH_FN(0x004045C0u))((s), (d))
#define CALL_DD_BLIT_BACK(s)          ((void (__cdecl *)(void *))SH_FN(0x00404610u))(s)
#define CALL_DD_BLIT_PRIM(s)          ((void (__cdecl *)(void *))SH_FN(0x00404700u))(s)
#define CALL_PRESENT_POLL(n)          ((void (__cdecl *)(int32_t))SH_FN(0x00408E50u))(n)
#define CALL_CEL_SETPAL(c, p)         ((void (__cdecl *)(void *, const void *))SH_FN(0x00408D90u))((c), (p))
#define CALL_MENU_ALLOC_SLOT(a,b,c,d) ((void *(__cdecl *)(void *, int32_t, int32_t, int32_t))SH_FN(0x004093F0u))((a), (b), (c), (d))
#define CALL_MENU_SET_TEXT(a, b, c)   ((void (__cdecl *)(void *, char, const void *))SH_FN(0x004094F0u))((a), (b), (c))
#define CALL_MAIN_GAME()              ((uint32_t (__cdecl *)(void))SH_FN(0x0040ECE0u))()
#define CALL_GAME_INIT_SUBSYS()       ((int32_t (__cdecl *)(void))SH_FN(0x0040F190u))()
#define CALL_MISSION_ABORT_UI()       ((void (__cdecl *)(void))SH_FN(0x00416280u))()
#define CALL_FIX_MUL_15(a, b)         ((int32_t (__cdecl *)(int32_t, int32_t))SH_FN(0x00417150u))((a), (b))
#define CALL_INIT_RENDER_LIST(p)      ((void (__cdecl *)(void *))SH_FN(0x004173F0u))(p)
#define CALL_DD_CLEAR_IF_ACTIVE()     ((void (__cdecl *)(void))SH_FN(0x0041BE20u))()
#define CALL_DD_FLIP_PRIMARY()        ((uint32_t (__cdecl *)(void))SH_FN(0x0041BE30u))()
#define CALL_INPUT_NOP()              ((void (__cdecl *)(void))SH_FN(0x00427090u))()
#define CALL_RENDERER_ALLOC_LUTS()    ((uint8_t (__cdecl *)(void))SH_FN(0x00428FB0u))()
#define CALL_DD_REL_CLIPPER()         ((void (__cdecl *)(void))SH_FN(0x00429920u))()
#define CALL_MEM_ALLOC(sz, fl)        ((void *(__cdecl *)(size_t, uint32_t))SH_FN(0x004299E0u))((sz), (fl))
#define CALL_FREE_BANNER(p)           ((void (__cdecl *)(void *))SH_FN(0x00432890u))(p)
#define CALL_LOAD_BANNER(n)           ((void *(__cdecl *)(const char *))SH_FN(0x004328B0u))(n)
#define CALL_DRAW_BANNER(b, dst)      ((void (__cdecl *)(void *, void *))SH_FN(0x00432960u))((b), (dst))
#define CALL_SCRDESC_CLIP(s, x, y)    ((void (__cdecl *)(void *, int32_t, int32_t))SH_FN(0x00433A60u))((s), (x), (y))
#define CALL_SCRDESC_INIT(s,w,h,p)    ((void (__cdecl *)(void *, int32_t, int32_t, int32_t))SH_FN(0x00433B00u))((s), (w), (h), (p))
#define CALL_SCANNER_PAN(dx, dy)      ((void (__cdecl *)(int32_t, int32_t))SH_FN(0x00437370u))((dx), (dy))
#define CALL_SCANNER_RECENTER()       ((void (__cdecl *)(void))SH_FN(0x00437440u))()
#define CALL_RASTER_SET_DESC(d)       ((void (__cdecl *)(const void *))SH_FN(0x00438540u))(d)
#define CALL_DRAW_CEL(c)              ((void (__cdecl *)(const uint32_t *))SH_FN(0x004460ACu))(c)
#define CALL_MENU_SET_SLOT_LABEL(s,t,i) ((void (__cdecl *)(uint32_t *, const uint8_t *, int32_t))SH_FN(0x00413B50u))((s), (t), (i))
#define CALL_CRT_EXIT(code)           ((void (__cdecl *)(int32_t))SH_FN(0x00447260u))(code)

/* Forward declarations */
static uint32_t __cdecl reimpl_AudioStream_QueueFile(uint8_t *st, const char *name, void *ff);
static uint32_t __cdecl reimpl_AudioStream_CloseAll(uint8_t *st);
static uint32_t __cdecl reimpl_AudioStream_OpenWav(void *ff, const char *name, uint32_t *out_h, uint32_t *out_wfx);
static uint32_t __cdecl reimpl_AudioStream_FindDataChunk(void *ff, uint32_t *ph, uint32_t *out_sz);
static uint32_t __cdecl reimpl_AudioStream_ReadPcm(void *ff, void *h, DWORD nbytes, void *dst, DWORD *rem, DWORD *out_read);
static uint32_t __cdecl reimpl_AudioStream_CloseWav(uint32_t *ph, uint32_t *pwfx);
static uint32_t __cdecl reimpl_Netplay_SyncTurn(uint32_t mask, int32_t retries);
static uint32_t __cdecl reimpl_Netplay_DestroyPlayer(void);
static uint32_t __cdecl reimpl_Netplay_CloseSession(void);
static uint32_t __cdecl reimpl_HalDDraw_CreatePrimaryAndBack(void);
static void * __cdecl reimpl_HalDDraw_CreateOffscreenSurface(uint32_t w, uint32_t h, int32_t sysmem);
static void __cdecl reimpl_HalDDraw_ParsePixelFormatMasks(const uint8_t *ddpf);
static uint32_t __cdecl reimpl_HalInput_HitTestRadarCircle(void);
static uint32_t __cdecl reimpl_Game_InitAll(void);
static void __cdecl reimpl_Hal_InitQPC(void);
static void __cdecl reimpl_HalInput_InitCursorScale(void);
static void __cdecl reimpl_HalInput_OnLButtonDown(int32_t x, int32_t y);
static void __cdecl reimpl_HalInput_OnLButtonUp(void);
static void __cdecl reimpl_HalInput_OnRButtonDown(int32_t x, int32_t y);
static void __cdecl reimpl_HalInput_OnRButtonUp(void);
static void __cdecl reimpl_HalInput_OnMouseMove(int32_t x, int32_t y);
static uint32_t __cdecl reimpl_Game_CreateWindow(HINSTANCE hinst);
static LRESULT CALLBACK reimpl_Game_WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
static void __cdecl reimpl_HalInput_ProcessKeyEvent(uint32_t vk, uint32_t *out_edge, uint32_t cfg_va, char is_up);
static uint32_t __cdecl reimpl_Game_InitAndValidateWindow(void);
static uint32_t __cdecl reimpl_HalDDraw_InitAllSurfaces(void);
static uint32_t __cdecl reimpl_Hal_MemTrackerInit(void);

/* =========================================================================
 * Audio Streamer (11)
 * ========================================================================= */

/* @phase P3 @va 0x00429C40 AudioStream_Init */
static uint32_t __cdecl reimpl_AudioStream_Init(
    uint8_t *st, int32_t num_chunks, int32_t chunk_sz, const char *probe_wav, void *ff)
{
    *(uint32_t *)(st + 0x00) = 0;
    *(int32_t  *)(st + 0x1C4) = chunk_sz * num_chunks;
    *(int32_t  *)(st + 0x1C8) = chunk_sz;
    if ((uint8_t)reimpl_AudioStream_QueueFile(st, probe_wav, ff) == 0) return 0u;

    uint32_t dsbd[5];
    dsbd[0] = 0x14u;
    dsbd[1] = 0xE0u;
    dsbd[2] = (uint32_t)(chunk_sz * num_chunks);
    dsbd[3] = 0;
    dsbd[4] = *(uint32_t *)(st + 0x00);

    void *ds = G_PTR(0x0045F294u);
    void *dsb = NULL;
    fn_ds_create_buf_t create_buf = (fn_ds_create_buf_t)COM_VTBL(ds)[0x0C / 4];
    if (create_buf(ds, dsbd, &dsb, NULL) != 0) return 0u;
    sh_set_ptr32((uintptr_t)(st + 0x1C0), dsb);

    const uint8_t *wfx = (const uint8_t *)sh_get_ptr32((uintptr_t)(st + 0x00));
    st[0x1E0] = (*(const uint16_t *)(wfx + 14) == 8) ? 0x80u : 0x00u;
    if ((uint8_t)reimpl_AudioStream_CloseAll(st) == 0) return 0u;
    *(uint32_t *)(st + 0x1EC) = 0;
    *(uint32_t *)(st + 0x1F0) = 0;
    return 1u;
}
AB_WRAP_R5(0x00429C40u, AudioStream_Init, uint32_t, uint8_t *, int32_t, int32_t, const char *, void *)

/* @phase P3 @va 0x00429D20 AudioStream_QueueFile */
static uint32_t __cdecl reimpl_AudioStream_QueueFile(uint8_t *st, const char *name, void *ff) {
    int32_t idx = *(int32_t *)(st + 0x1D8);
    uint32_t *ph   = (uint32_t *)(st + 0x20 + idx * 4);
    uint32_t *pwfx = (uint32_t *)(st + 0x00 + idx * 4);
    if (reimpl_AudioStream_OpenWav(ff, name, ph, pwfx) != 0) return 0u;
    if (*(const uint16_t *)(uintptr_t)(*pwfx) != 1) {
        reimpl_AudioStream_CloseWav(ph, pwfx);
        return 0u;
    }
    if (reimpl_AudioStream_FindDataChunk(ff, ph, (uint32_t *)(st + 0x1A0 + idx * 4)) != 0) {
        reimpl_AudioStream_CloseWav(ph, pwfx);
        return 0u;
    }
    sh_set_ptr32((uintptr_t)(st + 0x180 + idx * 4), ff);
    *(int32_t *)(st + 0x1D8) = idx + 1;
    return 1u;
}
AB_WRAP_R3(0x00429D20u, AudioStream_QueueFile, uint32_t, uint8_t *, const char *, void *)

/* @phase P3 @va 0x00429DC0 AudioStream_CloseAll */
static uint32_t __cdecl reimpl_AudioStream_CloseAll(uint8_t *st) {
    int32_t n = *(int32_t *)(st + 0x1D8);
    while (n > 0) {
        n--;
        *(int32_t *)(st + 0x1D8) = n;
        reimpl_AudioStream_CloseWav((uint32_t *)(st + 0x20 + n * 4), (uint32_t *)(st + 0x00 + n * 4));
    }
    return 1u;
}
AB_WRAP_R1(0x00429DC0u, AudioStream_CloseAll, uint32_t, uint8_t *)

/* @phase P3 @va 0x00429E00 AudioStream_Prefill */
static uint32_t __cdecl reimpl_AudioStream_Prefill(uint8_t *st) {
    if (*(int32_t *)(st + 0x1D8) == 0) return 0u;
    *(uint32_t *)(st + 0x1EC) = 0;
    *(uint32_t *)(st + 0x1DC) = 0;

    void *dsb = sh_get_ptr32((uintptr_t)(st + 0x1C0));
    DWORD buf_sz = *(DWORD *)(st + 0x1C4);
    void *p1 = NULL, *p2 = NULL;
    DWORD l1 = 0, l2 = 0;
    fn_dsb_lock_t lock = (fn_dsb_lock_t)COM_VTBL(dsb)[0x2C / 4];
    if (lock(dsb, 0, buf_sz, &p1, &l1, &p2, &l2, 0) != 0) return 0u;

    if (p1 && l1) {
        int32_t cur = *(int32_t *)(st + 0x1DC);
        DWORD total = 0;
        reimpl_AudioStream_ReadPcm(sh_get_ptr32((uintptr_t)(st + 0x180 + cur * 4)),
                                   sh_get_ptr32((uintptr_t)(st + 0x20 + cur * 4)),
                                   l1, p1, (DWORD *)(st + 0x1A0 + cur * 4), &total);
        while (total < l1 && *(int32_t *)(st + 0x1EC) == 0) {
            cur = *(int32_t *)(st + 0x1DC) + 1;
            *(int32_t *)(st + 0x1DC) = cur;
            if (cur == *(int32_t *)(st + 0x1D8)) {
                uint32_t chunks = total / *(uint32_t *)(st + 0x1C8);
                *(int32_t *)(st + 0x1EC) = 1;
                *(uint32_t *)(st + 0x1F0) = chunks + 1u;
                memset((uint8_t *)p1 + total, st[0x1E0], l1 - total);
                break;
            }
            DWORD got = 0;
            reimpl_AudioStream_ReadPcm(sh_get_ptr32((uintptr_t)(st + 0x180 + cur * 4)),
                                       sh_get_ptr32((uintptr_t)(st + 0x20 + cur * 4)),
                                       l1 - total, (uint8_t *)p1 + total,
                                       (DWORD *)(st + 0x1A0 + cur * 4), &got);
            total += got;
        }
    }
    fn_dsb_unlock_t unlock = (fn_dsb_unlock_t)COM_VTBL(dsb)[0x4C / 4];
    unlock(dsb, p1, l1, p2, 0);
    *(uint32_t *)(st + 0x1D4) = 0;
    *(uint32_t *)(st + 0x1D0) = 0;
    *(uint32_t *)(st + 0x1CC) = 0;
    *(uint32_t *)(st + 0x1E4) = 0;
    return 1u;
}
AB_WRAP_R1(0x00429E00u, AudioStream_Prefill, uint32_t, uint8_t *)

/* @phase P3 @va 0x00429FB0 AudioStream_Play */
static uint32_t __cdecl reimpl_AudioStream_Play(uint8_t *st) {
    void *dsb = sh_get_ptr32((uintptr_t)(st + 0x1C0));
    fn_dsb_set_pos_t set_pos = (fn_dsb_set_pos_t)COM_VTBL(dsb)[0x34 / 4];
    if (set_pos(dsb, 0) != 0) return 0u;
    fn_dsb_play_t play = (fn_dsb_play_t)COM_VTBL(dsb)[0x30 / 4];
    return (play(dsb, 0, 0, 1u) == 0) ? 1u : 0u;
}
AB_WRAP_R1(0x00429FB0u, AudioStream_Play, uint32_t, uint8_t *)

/* @phase P3 @va 0x00429FF0 AudioStream_Stop */
static uint32_t __cdecl reimpl_AudioStream_Stop(uint8_t *st) {
    void *dsb = sh_get_ptr32((uintptr_t)(st + 0x1C0));
    fn_dsb_set_vol_t set_vol = (fn_dsb_set_vol_t)COM_VTBL(dsb)[0x3C / 4];
    if (set_vol(dsb, -10000) != 0) return 0u;
    fn_dsb_stop_t stop = (fn_dsb_stop_t)COM_VTBL(dsb)[0x48 / 4];
    return (stop(dsb) == 0) ? 1u : 0u;
}
AB_WRAP_R1(0x00429FF0u, AudioStream_Stop, uint32_t, uint8_t *)

/* @phase P3 @va 0x0042A030 AudioStream_Poll */
static uint32_t __cdecl reimpl_AudioStream_Poll(uint8_t *st) {
    void *dsb = sh_get_ptr32((uintptr_t)(st + 0x1C0));
    DWORD play_pos = 0, write_pos = 0;
    fn_dsb_get_pos_t get_pos = (fn_dsb_get_pos_t)COM_VTBL(dsb)[0x10 / 4];
    get_pos(dsb, &play_pos, &write_pos);

    uint32_t next_off = *(uint32_t *)(st + 0x1CC);
    uint32_t chunk_sz = *(uint32_t *)(st + 0x1C8);
    uint32_t buf_sz   = *(uint32_t *)(st + 0x1C4);
    /* Retail HULKW95.EXE (VA 0x0042A055, file off 0x00029455) used strict '>'
     * (cmp/jbe), which spins in the caller's while (poll == 1) loop and drains
     * the entire WAV to EOF whenever play_pos lands exactly on next_off. Wait
     * whenever play_pos is anywhere inside [next_off, next_off + chunk_sz). */
    if (play_pos >= next_off && play_pos < next_off + chunk_sz) return 2u;

    if (*(int32_t *)(st + 0x1EC) != 0 && *(int32_t *)(st + 0x1F0) == 0) {
        if (*(int32_t *)(st + 0x1E4) == 0) *(int32_t *)(st + 0x1E4) = 1;
        return 0u;
    }

    uint32_t last_play = *(uint32_t *)(st + 0x1D0);
    int32_t delta = (play_pos < last_play) ? (int32_t)(buf_sz - last_play + play_pos) : (int32_t)(play_pos - last_play);
    *(int32_t *)(st + 0x1D4) += delta;
    *(uint32_t *)(st + 0x1D0) = play_pos;

    fn_dsb_lock_t lock = (fn_dsb_lock_t)COM_VTBL(dsb)[0x2C / 4];
    fn_dsb_unlock_t unlock = (fn_dsb_unlock_t)COM_VTBL(dsb)[0x4C / 4];

    if (*(int32_t *)(st + 0x1EC) != 0 && *(int32_t *)(st + 0x1F0) != 0) {
        int32_t rem_chunks = *(int32_t *)(st + 0x1F0) - 1;
        *(int32_t *)(st + 0x1F0) = rem_chunks;
        if (rem_chunks > 1) {
            void *p1 = NULL, *p2 = NULL;
            DWORD l1 = 0, l2 = 0;
            if (lock(dsb, next_off, chunk_sz, &p1, &l1, &p2, &l2, 0) != 0) return 2u;
            if (p1 && l1) memset(p1, st[0x1E0], l1);
            unlock(dsb, p1, l1, p2, l2);
            next_off += chunk_sz;
            if (next_off >= buf_sz) next_off -= buf_sz;
            *(uint32_t *)(st + 0x1CC) = next_off;
        }
        return 2u;
    }

    void *p1 = NULL, *p2 = NULL;
    DWORD l1 = 0, l2 = 0;
    if (lock(dsb, next_off, chunk_sz, &p1, &l1, &p2, &l2, 0) != 0) return 2u;

    void *ptrs[2] = { p1, p2 };
    DWORD lens[2] = { l1, l2 };
    for (int s = 0; s < 2; s++) {
        if (!ptrs[s] || lens[s] == 0) continue;
        if (*(int32_t *)(st + 0x1E4) != 0) {
            memset(ptrs[s], st[0x1E0], lens[s]);
            continue;
        }
        int32_t cur = *(int32_t *)(st + 0x1DC);
        DWORD total = 0;
        reimpl_AudioStream_ReadPcm(sh_get_ptr32((uintptr_t)(st + 0x180 + cur * 4)),
                                   sh_get_ptr32((uintptr_t)(st + 0x20 + cur * 4)),
                                   lens[s], ptrs[s], (DWORD *)(st + 0x1A0 + cur * 4), &total);
        while (total < lens[s] && *(int32_t *)(st + 0x1EC) == 0) {
            cur = *(int32_t *)(st + 0x1DC) + 1;
            *(int32_t *)(st + 0x1DC) = cur;
            if (cur == *(int32_t *)(st + 0x1D8)) {
                memset((uint8_t *)ptrs[s] + total, st[0x1E0], lens[s] - total);
                *(int32_t *)(st + 0x1EC) = 1;
                uint32_t dist = (next_off < play_pos) ? (next_off + buf_sz - play_pos) : (next_off - play_pos);
                *(uint32_t *)(st + 0x1F0) = (dist / chunk_sz) + 1u;
                break;
            }
            DWORD got = 0;
            reimpl_AudioStream_ReadPcm(sh_get_ptr32((uintptr_t)(st + 0x180 + cur * 4)),
                                       sh_get_ptr32((uintptr_t)(st + 0x20 + cur * 4)),
                                       lens[s] - total, (uint8_t *)ptrs[s] + total,
                                       (DWORD *)(st + 0x1A0 + cur * 4), &got);
            total += got;
        }
        if (s == 0 && *(int32_t *)(st + 0x1E4) == 0) break;
    }

    unlock(dsb, p1, l1, p2, l2);
    next_off += chunk_sz;
    if (next_off >= buf_sz) next_off -= buf_sz;
    *(uint32_t *)(st + 0x1CC) = next_off;
    return 1u;
}
AB_WRAP_R1(0x0042A030u, AudioStream_Poll, uint32_t, uint8_t *)

/* @phase P3 @va 0x0042A530 AudioStream_OpenWav */
static uint32_t __cdecl reimpl_AudioStream_OpenWav(void *ff, const char *name, uint32_t *out_h, uint32_t *out_wfx) {
    uint32_t err = 0;
    void *h = CALL_FF_OPEN(ff, name);
    if (!h) {
        err = 0xE100u;
    } else {
        *out_h = (uint32_t)(uintptr_t)h;
        uint32_t tag = 0, sz = 0;
        uint8_t fmt16[16];
        if (!CALL_FF_READ(ff, h, &tag, 4) || tag != 0x46464952u ||
            !CALL_FF_READ(ff, h, &sz, 4) ||
            !CALL_FF_READ(ff, h, &tag, 4) || tag != 0x45564157u ||
            !CALL_FF_READ(ff, h, &tag, 4) || tag != 0x20746D66u ||
            !CALL_FF_READ(ff, h, &sz, 4) || sz < 0x10u) {
            err = 0xE101u;
        } else if (!CALL_FF_READ(ff, h, fmt16, 16)) {
            err = 0xE102u;
        } else {
            uint32_t extra = 0;
            if (*(const uint16_t *)fmt16 != 1) {
                if (!CALL_FF_READ(ff, h, &extra, 4)) err = 0xE102u;
            }
            if (err == 0) {
                uint8_t *wfx = (uint8_t *)sh_low_malloc(extra + 0x12u);
                *out_wfx = (uint32_t)(uintptr_t)wfx;
                if (!wfx) {
                    err = 0xE000u;
                } else {
                    memcpy(wfx, fmt16, 16);
                    *(uint16_t *)(wfx + 16) = (uint16_t)extra;
                    if (extra == 0 || !CALL_FF_READ(ff, h, wfx + 20, extra)) {
                        *out_h = (uint32_t)(uintptr_t)h;
                        return 0u;
                    }
                    err = 0xE101u;
                }
            }
        }
    }
    if (*out_wfx) {
        sh_low_free((void *)(uintptr_t)(*out_wfx));
        *out_wfx = 0;
    }
    if (h) {
        CALL_FF_CLOSE(h);
        h = NULL;
    }
    *out_h = (uint32_t)(uintptr_t)h;
    return err;
}
AB_WRAP_R4(0x0042A530u, AudioStream_OpenWav, uint32_t, void *, const char *, uint32_t *, uint32_t *)

/* @phase P3 @va 0x0042A710 AudioStream_FindDataChunk */
static uint32_t __cdecl reimpl_AudioStream_FindDataChunk(void *ff, uint32_t *ph, uint32_t *out_sz) {
    uint32_t tag = 0, sz = 0;
    if (CALL_FF_READ(ff, (void *)(uintptr_t)(*ph), &tag, 4) && tag == 0x61746164u) {
        if (!CALL_FF_READ(ff, (void *)(uintptr_t)(*ph), &sz, 4)) return 0xE101u;
        *out_sz = sz;
        return 0u;
    }
    return 0xE101u;
}
AB_WRAP_R3(0x0042A710u, AudioStream_FindDataChunk, uint32_t, void *, uint32_t *, uint32_t *)

/* @phase P3 @va 0x0042A790 AudioStream_ReadPcm */
static uint32_t __cdecl reimpl_AudioStream_ReadPcm(
    void *ff, void *h, DWORD nbytes, void *dst, DWORD *rem, DWORD *out_read)
{
    if ((int32_t)*rem < (int32_t)nbytes) nbytes = *rem;
    if (!CALL_FF_READ(ff, h, dst, nbytes)) {
        *out_read = 0;
        return 0xE101u;
    }
    *rem -= nbytes;
    *out_read = nbytes;
    return 0u;
}
AB_WRAP_R6(0x0042A790u, AudioStream_ReadPcm, uint32_t, void *, void *, DWORD, void *, DWORD *, DWORD *)

/* @phase P3 @va 0x0042A7F0 AudioStream_CloseWav */
static uint32_t __cdecl reimpl_AudioStream_CloseWav(uint32_t *ph, uint32_t *pwfx) {
    if (*pwfx) {
        sh_low_free((void *)(uintptr_t)(*pwfx));
        *pwfx = 0;
    }
    if (*ph) {
        CALL_FF_CLOSE((void *)(uintptr_t)(*ph));
        *ph = 0;
    }
    return 0u;
}
AB_WRAP_R2(0x0042A7F0u, AudioStream_CloseWav, uint32_t, uint32_t *, uint32_t *)

/* =========================================================================
 * NetplayDPlay & Netplay UI / Pause (20) - single-player safe
 * ========================================================================= */

/* @phase P3 @va 0x00406C20 Netplay_InitLobbyUI */
static void __cdecl reimpl_Netplay_InitLobbyUI(void) {
    static const uint32_t k_cels[4] = { 0x004A3670u, 0x004A3660u, 0x004A3678u, 0x004A3680u };
    static const uint32_t k_pals[4] = { 0x0045FDA0u, 0x0045FDD0u, 0x0045FDC0u, 0x0045FDC0u };
    for (int i = 0; i < 4; i++) {
        int32_t *cel = (int32_t *)G_PTR(k_cels[i]);
        CALL_SCRDESC_CLIP(cel, 0x118 - cel[14], 0);
        CALL_CEL_SETPAL(cel, (const void *)(uintptr_t)k_pals[i]);
    }
    int32_t *wait_cel = (int32_t *)G_PTR(0x004A367Cu);
    CALL_SCRDESC_CLIP(wait_cel, (int32_t)((0x140u - (uint32_t)wait_cel[14]) >> 1), 0x78 - (int32_t)((uint32_t)wait_cel[17] >> 1));
    CALL_CEL_SETPAL(wait_cel, (const void *)(uintptr_t)0x0045FDA0u);
    G_SET_PTR(0x004A49B8u, wait_cel);

    int32_t *row_cel = (int32_t *)G_PTR(0x00483E90u);
    row_cel[21] = 0;
    uint8_t *pal_map = (uint8_t *)(uintptr_t)row_cel[8];
    pal_map[2] = 0x87u;
    pal_map[3] = 0x87u;
    CALL_SCRDESC_INIT(row_cel, 0x20, row_cel[17], 0);

    uint32_t *slots = (uint32_t *)(uintptr_t)0x004A4D90u;
    for (int i = 0; i < 11; i++) {
        slots[i] = (uint32_t)(uintptr_t)CALL_MENU_ALLOC_SLOT(G_PTR(0x004A3434u), 0, 0, 0);
        CALL_SCRDESC_CLIP(row_cel, 0x14, 0);
        memcpy((void *)(uintptr_t)(0x004A45F0u + (uint32_t)i * 0x58u), row_cel, 0x58u);
        CALL_SCRDESC_CLIP(row_cel, 0x3C, 0);
        memcpy((void *)(uintptr_t)(0x004A49C0u + (uint32_t)i * 0x58u), row_cel, 0x58u);
    }
    G_I32(0x004A4DC4u) = row_cel[9];
}
AB_WRAP_V0(0x00406C20u, Netplay_InitLobbyUI)

/* @phase P3 @va 0x00406DD0 Netplay_RunLobby */
static uint32_t __cdecl reimpl_Netplay_RunLobby(int32_t mission, char *is_host, char wait, int32_t slot) {
    (void)mission; (void)is_host; (void)wait; (void)slot;
    return 0u; /* Netplay lobby disabled in single-player port */
}
AB_WRAP_R4(0x00406DD0u, Netplay_RunLobby, uint32_t, int32_t, char *, char, int32_t)

/* @phase P3 @va 0x00407510 Netplay_StartEnumThread */
static uint32_t __cdecl reimpl_Netplay_StartEnumThread(void) {
    G_U8(0x0045B0CCu) = 1;
    memset((void *)(uintptr_t)0x00484050u, 0, 0x1E0u);
    return 1u;
}
AB_WRAP_R0(0x00407510u, Netplay_StartEnumThread, uint32_t)

/* @phase P3 @va 0x00407560 Netplay_StopEnumThread */
static void __cdecl reimpl_Netplay_StopEnumThread(void) {
    G_U8(0x0045B0CCu) = 0;
    G_SET_PTR(0x0045B0C8u, NULL);
}
AB_WRAP_V0(0x00407560u, Netplay_StopEnumThread)

/* @phase P3 @va 0x00413A30 Netplay_CheckSessionListChanged */
static uint32_t __cdecl reimpl_Netplay_CheckSessionListChanged(int32_t lo, int32_t hi) {
    (void)lo; (void)hi;
    return (G_I32(0x004A2C60u) == 0) ? 1u : 0u;
}
AB_WRAP_R2(0x00413A30u, Netplay_CheckSessionListChanged, uint32_t, int32_t, int32_t)

/* @phase P3 @va 0x00413A90 Netplay_PopulateSessionMenu */
static void __cdecl reimpl_Netplay_PopulateSessionMenu(int32_t lo, int32_t hi) {
    (void)lo; (void)hi;
    G_I32(0x004A2D40u) = 0;
    G_I32(0x004A2C60u) = 0;
    G_I32(0x004A2D00u) = 0x0E;
    CALL_MENU_SET_SLOT_LABEL((uint32_t *)G_PTR(0x0049EA50u), (const uint8_t *)(uintptr_t)0x0045D490u, 0x8F);
    G_I32(0x004A2CF4u) = 1;
    ((int32_t *)(uintptr_t)0x004A2C60u)[1] = 0;
}
AB_WRAP_V2(0x00413A90u, Netplay_PopulateSessionMenu, int32_t, int32_t)

/* @phase P3 @va 0x00416110 Netplay_EnterWaitPause */
static void __cdecl reimpl_Netplay_EnterWaitPause(void) {
    CALL_DD_BLIT_PRIM(G_PTR(0x0045F284u));
    G_I32(0x004A27ECu) = G_I32(0x0045D4C4u);
    G_I32(0x0045D4C4u) = 1;
    G_U8(0x0045D4D4u) = 0;
    G_I32(0x0045D4CCu) = 5;
}
AB_WRAP_V0(0x00416110u, Netplay_EnterWaitPause)

/* @phase P3 @va 0x00416150 Netplay_TickWaitPause */
static void __cdecl reimpl_Netplay_TickWaitPause(void) {
    CALL_DD_BLTFAST(G_PTR(0x0045F284u), G_PTR(0x0045F280u));
    if ((G_U32(0x004734B8u) & 0x200u) != 0) {
        CALL_INPUT_NOP();
        reimpl_Netplay_DestroyPlayer();
        reimpl_Netplay_CloseSession();
        G_U8(0x0045D4D4u) = 0;
        CALL_MISSION_ABORT_UI();
        G_U32(0x0045D6E4u) = ((G_U8(0x004A2848u) & 8u) == 0) ? 1u : 0x800u;
        return;
    }
    uint8_t *term = (uint8_t *)G_PTR(0x0047A9A4u);
    if (term && (term[2] & 0x80u) != 0) G_I32(0x0045D4D8u) = 1;
    if (reimpl_Netplay_SyncTurn(3u, 1) == 0) {
        G_I32(0x0045D4C4u) = G_I32(0x004A27ECu);
        G_U8(0x0045D4D4u) = 1;
        G_U32(0x0047AF78u) = 0;
        G_I32(0x0045D4CCu) = 0;
        return;
    }
    uint32_t desc[27];
    CALL_DD_LOCK(G_PTR(0x0045F280u), desc);
    G_U32(0x0049CA20u) = desc[9];
    CALL_RASTER_SET_DESC((const void *)(uintptr_t)0x0049CA20u);
    CALL_DRAW_CEL((const uint32_t *)G_PTR(0x00483F8Cu));
    CALL_DD_UNLOCK(G_PTR(0x0045F280u), desc);
}
AB_WRAP_V0(0x00416150u, Netplay_TickWaitPause)

/* @phase P3 @va 0x00425650 Netplay_TransferLeaderOnDeath */
static void __cdecl reimpl_Netplay_TransferLeaderOnDeath(uint8_t *dead_term) {
    if (G_U8(0x0045D4D4u) == 0) return;
    uint8_t *cand = NULL;
    for (int off = 0; off < 0x730; off += 0xB8) {
        uint8_t *t = (uint8_t *)(uintptr_t)(0x00472008u + (uint32_t)off);
        if (t != dead_term && (t[3] & 0x80u) != 0 && (*(uint32_t *)(t + 0x28) & 0x20u) != 0) {
            cand = t;
        }
    }
    if (cand) {
        *(uint32_t *)(dead_term + 0x28) &= ~0x02000000u;
        *(uint32_t *)(cand + 0x28) |= 0x02000000u;
        if (cand == (uint8_t *)G_PTR(0x0047A9A4u)) G_I32(0x0045D4DCu) = 0;
        G_SET_PTR(0x00477EF8u, cand);
        G_SET_PTR(0x0047A9A8u, cand);
        if (dead_term == (uint8_t *)G_PTR(0x0047A9A4u)) G_I32(0x0045D4DCu) = 1;
    }
}
AB_WRAP_V1(0x00425650u, Netplay_TransferLeaderOnDeath, uint8_t *)

/* @phase P3 @va 0x00430980 Netplay_PollPackets */
static uint32_t __cdecl reimpl_Netplay_PollPackets(uint32_t mask) {
    (void)mask;
    return 0u;
}
AB_WRAP_R1(0x00430980u, Netplay_PollPackets, uint32_t, uint32_t)

/* @phase P3 @va 0x00431020 Netplay_SyncTurn */
static uint32_t __cdecl reimpl_Netplay_SyncTurn(uint32_t mask, int32_t retries) {
    (void)mask; (void)retries;
    return 0u;
}
AB_WRAP_R2(0x00431020u, Netplay_SyncTurn, uint32_t, uint32_t, int32_t)

/* @phase P3 @va 0x004310C0 Netplay_AdvanceTurn */
static void __cdecl reimpl_Netplay_AdvanceTurn(uint32_t turn) {
    memcpy((void *)(uintptr_t)0x00484810u, (const void *)(uintptr_t)0x00484230u, 40u);
    G_U32(0x0048483Cu) = 0;
    G_U32(0x00484800u) = turn;
    G_U32(0x00484234u) = turn;
    for (uint32_t va = 0x0048485Cu; va < 0x004849C4u; va += 36u) {
        G_U32(va) &= ~1u;
    }
}
AB_WRAP_V1(0x004310C0u, Netplay_AdvanceTurn, uint32_t)

/* @phase P3 @va 0x00431170 Netplay_InitProvider */
static void __cdecl reimpl_Netplay_InitProvider(void *guid) {
    (void)guid;
    G_U32(0x004847A0u) = 0;
}
AB_WRAP_V1(0x00431170u, Netplay_InitProvider, void *)

/* @phase P3 @va 0x00431B30 Netplay_HandshakeStart */
static uint32_t __cdecl reimpl_Netplay_HandshakeStart(void) {
    return 0u;
}
AB_WRAP_R0(0x00431B30u, Netplay_HandshakeStart, uint32_t)

/* @phase P3 @va 0x00432350 Netplay_ResetState */
static void __cdecl reimpl_Netplay_ResetState(void) {
    memset((void *)(uintptr_t)0x00484050u, 0, 0x1E0u);
    memset((void *)(uintptr_t)0x004847B0u, 0, 0x50u);
    memset((void *)(uintptr_t)0x00484310u, 0, 0x24u);
    memset((void *)(uintptr_t)0x00484660u, 0, 0x140u);
    memset((void *)(uintptr_t)0x00484230u, 0, 0x28u);
    memset((void *)(uintptr_t)0x00484810u, 0, 0x28u);
    G_U32(0x00484328u) = 1u;
    G_U32(0x00484804u) = 0;
    G_U32(0x0047A084u) = 0;
    G_U32(0x00484280u) = 0xFFFFFFFFu;
    G_U32(0x0047A088u) = 0;
}
AB_WRAP_V0(0x00432350u, Netplay_ResetState)

/* @phase P3 @va 0x00432490 Netplay_LeaveSession */
static uint32_t __cdecl reimpl_Netplay_LeaveSession(void) {
    return 0u;
}
AB_WRAP_R0(0x00432490u, Netplay_LeaveSession, uint32_t)

/* @phase P3 @va 0x00432510 Netplay_DestroyPlayer */
static uint32_t __cdecl reimpl_Netplay_DestroyPlayer(void) {
    G_U32(0x0047A084u) = 0;
    return 1u;
}
AB_WRAP_R0(0x00432510u, Netplay_DestroyPlayer, uint32_t)

/* @phase P3 @va 0x00432560 Netplay_CloseSession */
static uint32_t __cdecl reimpl_Netplay_CloseSession(void) {
    return 1u;
}
AB_WRAP_R0(0x00432560u, Netplay_CloseSession, uint32_t)

/* @phase P3 @va 0x004325C0 Netplay_GetMasterSlot */
static int32_t __cdecl reimpl_Netplay_GetMasterSlot(void) {
    uint32_t master = G_U32(0x0047A088u);
    for (int32_t i = 0; i < 10; i++) {
        if (G_U32(0x00484854u + (uint32_t)i * 36u) == master) return i;
    }
    return -1;
}
AB_WRAP_R0(0x004325C0u, Netplay_GetMasterSlot, int32_t)

/* =========================================================================
 * WinMain, WndProc, Input Handlers, and Startup Init (19)
 * ========================================================================= */

/* @phase P3 @va 0x00429980 Hal_MemTrackerInit */
static uint32_t __cdecl reimpl_Hal_MemTrackerInit(void) {
    void *tbl = sh_low_malloc(0x960u);
    G_SET_PTR(0x0049C0B0u, tbl);
    if (!tbl) return 0u;
    G_SET_PTR(0x0049C4ECu, tbl);
    G_U32(0x0049C60Cu) = 0;
    G_U32(0x0049C4E4u) = 0x1000u;
    G_U32(0x0049CA1Cu) = (uint32_t)(uintptr_t)tbl + 0x960u;
    G_U32(0x0049C608u) = 0xFFFFF000u;
    return 0xFFFFF001u;
}
AB_WRAP_R0(0x00429980u, Hal_MemTrackerInit, uint32_t)

/* @phase P3 @va 0x004167C0 Hal_InitQPC */
static void __cdecl reimpl_Hal_InitQPC(void) {
    static fn_qpf_t s_qpf = NULL;
    static fn_qpc_t s_qpc = NULL;
    if (!s_qpf) s_qpf = (fn_qpf_t)shim_resolve("KERNEL32.dll", "QueryPerformanceFrequency", 0, NULL);
    if (!s_qpc) s_qpc = (fn_qpc_t)shim_resolve("KERNEL32.dll", "QueryPerformanceCounter", 0, NULL);

    LARGE_INTEGER freq;
    BOOL ok = s_qpf(&freq);
    G_U8(0x004A281Du) = (uint8_t)ok;
    if (ok) {
        s_qpc((LARGE_INTEGER *)(uintptr_t)0x004A2840u);
        uint64_t scaled = (uint64_t)freq.QuadPart << 8;
        G_U32(0x004A27F0u) = (uint32_t)(scaled / 1000ull);
    }
}
AB_WRAP_V0(0x004167C0u, Hal_InitQPC)

/* @phase P3 @va 0x00417610 HalDDraw_ParsePixelFormatMasks */
static void __cdecl reimpl_HalDDraw_ParsePixelFormatMasks(const uint8_t *ddpf) {
    uint32_t rm = *(const uint32_t *)(ddpf + 0x10);
    uint32_t gm = *(const uint32_t *)(ddpf + 0x14);
    uint32_t bm = *(const uint32_t *)(ddpf + 0x18);
    G_U32(0x004A1FC4u) = rm;
    uint32_t sr = 0; while (rm && (rm & 0x8000u) == 0) { rm <<= 1; sr++; }
    G_U32(0x004A1FB8u) = sr;

    G_U32(0x004A1FC8u) = gm;
    uint32_t sg = 0; while (gm && (gm & 0x8000u) == 0) { gm <<= 1; sg++; }
    G_U32(0x004A1FBCu) = sg;

    G_U32(0x004A1FC0u) = bm;
    uint32_t sb = 0; while (bm && (bm & 0x8000u) == 0) { bm <<= 1; sb++; }
    G_U32(0x004A1FB4u) = sb;
}
AB_WRAP_V1(0x00417610u, HalDDraw_ParsePixelFormatMasks, const uint8_t *)

/* @phase P3 @va 0x004040B0 HalDDraw_CreatePrimaryAndBack */
static uint32_t __cdecl reimpl_HalDDraw_CreatePrimaryAndBack(void) {
    uint32_t ddsd[27];
    memset(ddsd, 0, sizeof(ddsd));
    ddsd[0] = 0x6Cu;
    ddsd[1] = 0x21u; /* DDSD_CAPS | DDSD_BACKBUFFERCOUNT */
    ddsd[5] = 1u;    /* dwBackBufferCount */
    ddsd[26] = 0x00000218u; /* DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX */

    void *dd = G_PTR(0x0045F28Cu);
    void *prim = NULL;
    fn_dd_create_surf_t create_surf = (fn_dd_create_surf_t)COM_VTBL(dd)[0x18 / 4];
    if (create_surf(dd, ddsd, &prim, NULL) != 0) return 0u;
    G_SET_PTR(0x0045F278u, prim);

    uint32_t caps = 0;
    fn_dds_get_caps_t get_caps = (fn_dds_get_caps_t)COM_VTBL(prim)[0x38 / 4];
    get_caps(prim, &caps);

    uint32_t back_caps = 4u; /* DDSCAPS_BACKBUFFER */
    void *back = NULL;
    fn_dds_get_attached_t get_att = (fn_dds_get_attached_t)COM_VTBL(prim)[0x30 / 4];
    if (get_att(prim, &back_caps, &back) != 0) return 0u;
    G_SET_PTR(0x0045F27Cu, back);

    fn_dds_get_caps_t get_bcaps = (fn_dds_get_caps_t)COM_VTBL(back)[0x38 / 4];
    get_bcaps(back, &caps);

    uint8_t ddpf[32];
    memset(ddpf, 0, sizeof(ddpf));
    *(uint32_t *)ddpf = 32u;
    fn_dds_get_pf_t get_pf = (fn_dds_get_pf_t)COM_VTBL(prim)[0x54 / 4];
    get_pf(prim, ddpf);
    if (G_I32(0x0045A6FCu) != 0) {
        reimpl_HalDDraw_ParsePixelFormatMasks(ddpf);
    }
    if (*(uint32_t *)(ddpf + 12) == 8u) {
        G_U32(0x0049EAD4u) = 0xFFu;
    } else {
        G_U32(0x0049EAD4u) = *(uint32_t *)(ddpf + 16) | *(uint32_t *)(ddpf + 20) | *(uint32_t *)(ddpf + 24);
    }
    if (CALL_DD_COLOR_FILL(back, 0u) == 0) return 0u;
    CALL_DD_FLIP_PRIMARY();
    return (CALL_DD_COLOR_FILL(back, 0u) != 0) ? 1u : 0u;
}
AB_WRAP_R0(0x004040B0u, HalDDraw_CreatePrimaryAndBack, uint32_t)

/* @phase P3 @va 0x00404240 HalDDraw_CreateOffscreenSurface */
static void * __cdecl reimpl_HalDDraw_CreateOffscreenSurface(uint32_t w, uint32_t h, int32_t sysmem) {
    uint32_t ddsd[27];
    memset(ddsd, 0, sizeof(ddsd));
    ddsd[0] = 0x6Cu;
    ddsd[1] = 6u; /* DDSD_HEIGHT | DDSD_WIDTH */
    ddsd[2] = h;
    ddsd[3] = w;
    ddsd[26] = sysmem ? 0x840u : 0x40u;

    void *dd = G_PTR(0x0045F28Cu);
    void *surf = NULL;
    fn_dd_create_surf_t create_surf = (fn_dd_create_surf_t)COM_VTBL(dd)[0x18 / 4];
    if (create_surf(dd, ddsd, &surf, NULL) != 0) return NULL;
    return surf;
}
AB_WRAP_R3(0x00404240u, HalDDraw_CreateOffscreenSurface, void *, uint32_t, uint32_t, int32_t)

/* @phase P3 @va 0x0041BD70 HalDDraw_InitAllSurfaces */
static uint32_t __cdecl reimpl_HalDDraw_InitAllSurfaces(void) {
    if (CALL_DD_INIT_DEV() == 0 || reimpl_HalDDraw_CreatePrimaryAndBack() == 0) {
        CALL_DD_CLEAR_IF_ACTIVE();
        return 0u;
    }
    if (G_I32(0x004A4F4Cu) == 0) {
        G_SET_PTR(0x0045F280u, G_PTR(0x0045F27Cu));
    } else {
        void *s = reimpl_HalDDraw_CreateOffscreenSurface(320u, 240u, 1);
        G_SET_PTR(0x0045F280u, s);
        if (!s) { CALL_DD_CLEAR_IF_ACTIVE(); return 0u; }
    }
    void *s1 = reimpl_HalDDraw_CreateOffscreenSurface(320u, 240u, 1);
    G_SET_PTR(0x0045F284u, s1);
    if (!s1) { CALL_DD_CLEAR_IF_ACTIVE(); return 0u; }
    void *s2 = reimpl_HalDDraw_CreateOffscreenSurface(320u, 240u, 1);
    G_SET_PTR(0x0045F288u, s2);
    if (!s2) { CALL_DD_CLEAR_IF_ACTIVE(); return 0u; }
    return 1u;
}
AB_WRAP_R0(0x0041BD70u, HalDDraw_InitAllSurfaces, uint32_t)

/* @phase P3 @va 0x00419510 HalInput_InitCursorScale */
static void __cdecl reimpl_HalInput_InitCursorScale(void) {
    static fn_get_sys_metrics_t s_gsm = NULL;
    if (!s_gsm) s_gsm = (fn_get_sys_metrics_t)shim_resolve("USER32.dll", "GetSystemMetrics", 0, NULL);

    int32_t w = s_gsm(SM_CXSCREEN);
    int32_t h = s_gsm(SM_CYSCREEN);
    G_I32(0x0049EC24u) = w;
    G_I32(0x0049EC30u) = h;
    G_I32(0x0049EC14u) = w >> 1;
    G_I32(0x0049EC1Cu) = h >> 1;
    G_I32(0x0049EC18u) = (int32_t)(0x01400000LL / (int64_t)w);
    G_I32(0x0049EC20u) = (int32_t)(0x00F00000LL / (int64_t)h);
}
AB_WRAP_V0(0x00419510u, HalInput_InitCursorScale)

/* @va 0x00404DE0 @name HalInput_HitTestRadarCircle @status REIMPL */
static uint32_t __cdecl reimpl_HalInput_HitTestRadarCircle(void) {
    int32_t r = G_I32(0x0047AFA4u) >> 16;
    const int32_t *rect = (const int32_t *)G_PTR(0x004A2728u);
    int32_t dx = (G_I32(0x0045A8DCu) >> 16) - (rect[0] >> 16);
    int32_t h, dy;
    if (dx < 0 || dx > r * 2) {
        dy = 1;
        h = 0;
    } else {
        int32_t cy = (G_I32(0x0045A8E0u) >> 16) - (rect[1] >> 16);
        int32_t rx = dx - r;
        double d = (double)(r * r - rx * rx);
        h = (d > 0.0) ? (int32_t)sqrt(d) : 0;
        dy = (cy < r) ? (r - cy) : (cy - r);
    }
    if (h < dy) {
        if (G_I32(0x0045A8E0u) < 0x00780001) {
            return (G_I32(0x0045A8DCu) < 0x00A00001) ? 1u : 2u;
        }
        return (G_I32(0x0045A8DCu) < 0x00A00001) ? 3u : 4u;
    }
    return 5u;
}
AB_WRAP_R0(0x00404DE0u, HalInput_HitTestRadarCircle, uint32_t)

/* @phase P3 @va 0x00419570 HalInput_OnLButtonDown */
static void __cdecl reimpl_HalInput_OnLButtonDown(int32_t x, int32_t y) {
    if (G_I32(0x0047B020u) == 0) CALL_SCANNER_RECENTER();
    if (G_U8(0x004A4F34u) != 0) {
        int32_t fx = CALL_FIX_MUL_15(x << 16, G_I32(0x0049EC18u));
        int32_t fy = CALL_FIX_MUL_15(y << 16, G_I32(0x0049EC20u));
        G_I32(0x0045A8DCu) = fx;
        G_I32(0x004A4EB8u) = fx;
        G_I32(0x0045A8E0u) = fy;
        G_I32(0x004A4EBCu) = fy;
        uint32_t zone = reimpl_HalInput_HitTestRadarCircle();
        if (zone == 1u) G_I32(0x004A4F58u) += 1;
        else if (zone == 2u) G_U32(0x004734CCu) |= 2u;
        else G_U32(0x004734CCu) |= 1u;
        G_I32(0x0049EC28u) = fx;
        G_I32(0x0049EC2Cu) = fy;
    }
}
AB_WRAP_V2(0x00419570u, HalInput_OnLButtonDown, int32_t, int32_t)

/* @phase P3 @va 0x00419620 HalInput_OnLButtonUp */
static void __cdecl reimpl_HalInput_OnLButtonUp(void) {}
AB_WRAP_V0(0x00419620u, HalInput_OnLButtonUp)

/* @phase P3 @va 0x00419630 HalInput_OnRButtonDown */
static void __cdecl reimpl_HalInput_OnRButtonDown(int32_t x, int32_t y) {
    if (G_U8(0x004A4F34u) != 0) {
        int32_t fx = CALL_FIX_MUL_15(x << 16, G_I32(0x0049EC18u));
        int32_t fy = CALL_FIX_MUL_15(y << 16, G_I32(0x0049EC20u));
        G_I32(0x0045A8DCu) = fx;
        G_I32(0x004A4EB8u) = fx;
        G_I32(0x0045A8E0u) = fy;
        G_I32(0x004A4EBCu) = fy;
        uint32_t zone = reimpl_HalInput_HitTestRadarCircle();
        if (zone == 1u) G_I32(0x004A4F58u) -= 1;
        else if (zone == 2u) G_U32(0x004734CCu) |= 0x102u;
        else if (zone == 5u) G_U32(0x004734CCu) |= 0x104u;
        G_I32(0x0049EC28u) = fx;
        G_I32(0x0049EC2Cu) = fy;
    }
}
AB_WRAP_V2(0x00419630u, HalInput_OnRButtonDown, int32_t, int32_t)

/* @phase P3 @va 0x004196D0 HalInput_OnRButtonUp */
static void __cdecl reimpl_HalInput_OnRButtonUp(void) {}
AB_WRAP_V0(0x004196D0u, HalInput_OnRButtonUp)

/* @phase P3 @va 0x004196E0 HalInput_OnMouseMove */
static void __cdecl reimpl_HalInput_OnMouseMove(int32_t x, int32_t y) {
    int32_t ox = G_I32(0x0049EC0Cu);
    if ((G_U32(0x004734F0u) & 0x80u) != 0 && ox != x && G_I32(0x0049EC10u) != y) {
        int32_t dy = CALL_FIX_MUL_15(y - G_I32(0x0049EC10u), G_I32(0x0049EC20u));
        int32_t dx = CALL_FIX_MUL_15(x - ox, G_I32(0x0049EC18u));
        CALL_SCANNER_PAN(dx, dy);
        G_I32(0x004A4EB8u) = CALL_FIX_MUL_15(x << 16, G_I32(0x0049EC18u));
        G_I32(0x004A4EBCu) = CALL_FIX_MUL_15(y << 16, G_I32(0x0049EC20u));
        G_I32(0x0049EC0Cu) = x;
        G_I32(0x0049EC10u) = y;
        return;
    }
    if (G_U8(0x004A4F34u) != 0 && (G_U32(0x004734F0u) & 0x80u) == 0) {
        int32_t sx = G_I32(0x0049EC18u) * x;
        int32_t sy = G_I32(0x0049EC20u) * y;
        if ((G_I32(0x004A4EB8u) & (int32_t)0xFFFF0000u) != sx) G_I32(0x004A4EB8u) = sx;
        if ((G_I32(0x004A4EBCu) & (int32_t)0xFFFF0000u) != sy) G_I32(0x004A4EBCu) = sy;
    }
}
AB_WRAP_V2(0x004196E0u, HalInput_OnMouseMove, int32_t, int32_t)

/* @phase P3 @va 0x00419BF0 HalInput_ProcessKeyEvent */
static void __cdecl reimpl_HalInput_ProcessKeyEvent(uint32_t vk, uint32_t *out_edge, uint32_t cfg_va, char is_up) {
    static fn_get_cursor_pos_t s_gcp = NULL;
    if (!s_gcp) s_gcp = (fn_get_cursor_pos_t)shim_resolve("USER32.dll", "GetCursorPos", 0, NULL);

    const uint8_t *cfg = (const uint8_t *)(uintptr_t)cfg_va;
    uint32_t bit = (cfg[0x18] == vk) ? 1u : 0u;
    if (cfg[0x14] == vk) bit = 0x20u;
    if (cfg[0x15] == vk) bit = 0x40u;
    if (cfg[0x16] == vk) bit = 0x10u;
    if (cfg[0x17] == vk) bit = 0x08u;
    if (cfg[0x19] == vk) bit = 0x02u;
    if (cfg[0x1B] == vk) bit = 0x400u;
    if (cfg[0x1C] == vk) bit = 0x200u;
    if (cfg[0x1A] == vk) bit = 0x04u;
    if (cfg[0x1D] == vk) bit = 0x100u;
    if (cfg[0x1E] == vk) {
        bit = 0x80u;
        POINT pt;
        s_gcp(&pt);
        G_I32(0x0049EC0Cu) = pt.x;
        G_I32(0x0049EC10u) = pt.y;
    }
    if (bit != 0) {
        if (is_up != 0) {
            *out_edge |= bit;
            G_U32(0x004734F0u) &= ~bit;
            return;
        }
        if ((G_U32(0x004734F0u) & bit) == 0) {
            *out_edge |= bit;
            G_U32(0x004734F0u) |= bit;
        }
        if (G_U8(0x004A4F34u) != 0) {
            G_I32(0x0049EC28u) = G_I32(0x0045A8DCu);
            G_I32(0x0049EC2Cu) = G_I32(0x0045A8E0u);
        }
    }
}
AB_WRAP_V4(0x00419BF0u, HalInput_ProcessKeyEvent, uint32_t, uint32_t *, uint32_t, char)

/* @phase P3 @va 0x004199E0 Game_WndProc */
static LRESULT CALLBACK reimpl_Game_WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        EndPaint(hwnd, &ps);
        return 1;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    case WM_SETCURSOR:
        SetCursor(NULL);
        return 1;
    case WM_ACTIVATEAPP:
        G_U32(0x0049EB88u) = (uint32_t)wp;
        return 0;
    case WM_KEYDOWN: {
        uint8_t *hist = (uint8_t *)(uintptr_t)0x0045C9E8u;
        for (int i = 0; i < 14; i++) hist[i] = hist[i + 1];
        hist[14] = (uint8_t)wp;
        reimpl_HalInput_ProcessKeyEvent((uint32_t)wp, (uint32_t *)(uintptr_t)0x004734C8u, 0x004A308Cu, 0);
        break;
    }
    case WM_KEYUP:
        reimpl_HalInput_ProcessKeyEvent((uint32_t)wp, (uint32_t *)(uintptr_t)0x004734C4u, 0x004A308Cu, 1);
        break;
    case WM_MOUSEMOVE:
        reimpl_HalInput_OnMouseMove((int32_t)(lp & 0xFFFFu), (int32_t)((int32_t)lp >> 16));
        return 0;
    case WM_LBUTTONDOWN:
        reimpl_HalInput_OnLButtonDown((int32_t)(lp & 0xFFFFu), (int32_t)((int32_t)lp >> 16));
        return 0;
    case WM_LBUTTONUP:
        reimpl_HalInput_OnLButtonUp();
        break;
    case WM_RBUTTONDOWN:
        reimpl_HalInput_OnRButtonDown((int32_t)(lp & 0xFFFFu), (int32_t)((int32_t)lp >> 16));
        break;
    case WM_RBUTTONUP:
        reimpl_HalInput_OnRButtonUp();
        break;
    default:
        break;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}
static AbSlot *s_ab_Game_WndProc;
static LRESULT CALLBACK ab_Game_WndProc(HWND a1, UINT a2, WPARAM a3, LPARAM a4) {
    return reimpl_Game_WndProc(a1, a2, a3, a4);
}

/* @phase P3 @va 0x00419900 Game_CreateWindow */
static uint32_t __cdecl reimpl_Game_CreateWindow(HINSTANCE hinst) {
    static fn_load_icon_a_t s_load_icon = NULL;
    static fn_get_sys_metrics_t s_gsm = NULL;
    static fn_create_win_ex_a_t s_cwe = NULL;
    if (!s_load_icon) s_load_icon = (fn_load_icon_a_t)shim_resolve("USER32.dll", "LoadIconA", 0, NULL);
    if (!s_gsm) s_gsm = (fn_get_sys_metrics_t)shim_resolve("USER32.dll", "GetSystemMetrics", 0, NULL);
    if (!s_cwe) s_cwe = (fn_create_win_ex_a_t)shim_resolve("USER32.dll", "CreateWindowExA", 0, NULL);

    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = reimpl_Game_WndProc;
    wc.hInstance = hinst;
    wc.hIcon = s_load_icon(hinst, (LPCSTR)0x66);
    HCURSOR cur = LoadCursorA(NULL, IDC_ARROW);
    G_SET_PTR(0x0049EB84u, cur);
    wc.hCursor = cur;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = (LPCSTR)(uintptr_t)0x0045F2D8u;
    if (RegisterClassA(&wc) == 0) return 0u;

    int w = s_gsm(SM_CXSCREEN);
    int h = s_gsm(SM_CYSCREEN);
    HWND hwnd = s_cwe(0, (LPCSTR)(uintptr_t)0x0045F2D8u, (LPCSTR)(uintptr_t)0x0045F2ACu,
                      0x90080000u, 0, 0, w, h, NULL, NULL, hinst, NULL);
    G_SET_PTR(0x0049EB90u, hwnd);
    if (!hwnd) return 0u;
    UpdateWindow(hwnd);
    SetFocus(hwnd);
    return 1u;
}
AB_WRAP_R1(0x00419900u, Game_CreateWindow, uint32_t, HINSTANCE)

/* @phase P3 @va 0x004102E0 Game_LoadRegistryConfig */
static uint32_t __cdecl reimpl_Game_LoadRegistryConfig(void) {
    static fn_reg_open_t  s_open  = NULL;
    static fn_reg_query_t s_query = NULL;
    static fn_reg_close_t s_close = NULL;
    if (!s_open)  s_open  = (fn_reg_open_t)shim_resolve("ADVAPI32.dll", "RegOpenKeyExA", 0, NULL);
    if (!s_query) s_query = (fn_reg_query_t)shim_resolve("ADVAPI32.dll", "RegQueryValueExA", 0, NULL);
    if (!s_close) s_close = (fn_reg_close_t)shim_resolve("ADVAPI32.dll", "RegCloseKey", 0, NULL);

    int ok_lm = 0, ok_cu = 0;
    HKEY hk = NULL;
    if (s_open(HKEY_LOCAL_MACHINE, (LPCSTR)(uintptr_t)0x0045CF78u, 0, KEY_ALL_ACCESS, &hk) == 0) {
        DWORD sz = 0x68u;
        if (s_query(hk, (LPCSTR)(uintptr_t)0x0045CF70u, NULL, NULL, (LPBYTE)(uintptr_t)0x004A3024u, &sz) == 0 && sz == 0x68u) {
            ok_lm = 1;
        }
        s_close(hk);
    }
    HKEY hk_cu = NULL;
    if (s_open(HKEY_CURRENT_USER, (LPCSTR)(uintptr_t)0x0045CF78u, 0, KEY_ALL_ACCESS, &hk_cu) == 0) {
        G_SET_PTR(0x0045F298u, hk_cu);
        DWORD sz = 0x30u;
        if (s_query(hk_cu, (LPCSTR)(uintptr_t)0x0045CF70u, NULL, NULL, (LPBYTE)(uintptr_t)0x004A308Cu, &sz) == 0 && sz == 0x30u) {
            ok_cu = 1;
        }
    }
    if (ok_lm && ok_cu) return 1u;
    if (!ok_lm && ok_cu) s_close((HKEY)G_PTR(0x0045F298u));
    return 0u;
}
AB_WRAP_R0(0x004102E0u, Game_LoadRegistryConfig, uint32_t)

/* @phase P3 @va 0x00417220 HalDDraw_InitRenderBuffers */
static void __cdecl reimpl_HalDDraw_InitRenderBuffers(void *surf_a, void *surf_b) {
    uint32_t desc[27];
    if (!surf_a) {
        G_SET_PTR(0x004A23F8u, CALL_MEM_ALLOC(0x12C10u, 0x80000000u));
    } else {
        CALL_DD_LOCK(surf_a, desc);
        void *p = (void *)(uintptr_t)(desc[9] - 0x10u);
        G_SET_PTR(0x004A23F8u, p);
        G_SET_PTR(0x004A2714u, p);
        CALL_DD_UNLOCK(surf_a, desc);
    }
    if (!surf_b) {
        G_SET_PTR(0x004A23FCu, CALL_MEM_ALLOC(0x12C10u, 0x80000000u));
    } else {
        CALL_DD_LOCK(surf_b, desc);
        void *p = (void *)(uintptr_t)(desc[9] - 0x10u);
        G_SET_PTR(0x004A23FCu, p);
        G_SET_PTR(0x004A2718u, p);
        CALL_DD_UNLOCK(surf_b, desc);
    }
    G_SET_PTR(0x004A2404u, CALL_MEM_ALLOC(0x780u, 0x80000000u));
    G_SET_PTR(0x004A2400u, CALL_MEM_ALLOC(0x4B00u, 0x80000000u));
}
AB_WRAP_V2(0x00417220u, HalDDraw_InitRenderBuffers, void *, void *)

/* @phase P3 @va 0x0040EA10 Game_InitAll */
static uint32_t __cdecl reimpl_Game_InitAll(void) {
    memset((void *)(uintptr_t)0x004A2E50u, 0, 0x26Cu);
    if ((uint8_t)reimpl_Game_LoadRegistryConfig() == 0) {
        typedef BOOL (WINAPI *fn_create_proc_a_t)(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES,
                                                  BOOL, DWORD, LPVOID, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION);
        static fn_create_proc_a_t s_create_proc = NULL;
        if (!s_create_proc) s_create_proc = (fn_create_proc_a_t)shim_resolve("KERNEL32.dll", "CreateProcessA", 0, NULL);
        STARTUPINFOA si;
        PROCESS_INFORMATION pi;
        memset(&si, 0, sizeof(si));
        si.cb = sizeof(si);
        if (!s_create_proc((LPCSTR)(uintptr_t)0x0045CD00u, NULL, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
            return 0u;
        }
        WaitForSingleObject(pi.hProcess, INFINITE);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        if ((uint8_t)reimpl_Game_LoadRegistryConfig() == 0) {
            CALL_CRT_EXIT(0x100F);
            return 0u;
        }
    }
    if ((uint8_t)reimpl_Hal_MemTrackerInit() == 0) return 0u;
    G_U32(0x0045A6FCu) = G_U8(0x004A309Cu);
    reimpl_Hal_InitQPC();
    if (reimpl_HalDDraw_InitAllSurfaces() == 0) return 0u;
    if (CALL_RENDERER_ALLOC_LUTS() == 0) return 0u;
    G_U32(0x0045D4A4u) = 1u;

    if (G_PTR(0x0045F290u) == NULL) {
        void *dd = G_PTR(0x0045F28Cu);
        void *pal = NULL;
        fn_dd_create_pal_t create_pal = (fn_dd_create_pal_t)COM_VTBL(dd)[0x14 / 4];
        if (create_pal(dd, 0x44u, (void *)(uintptr_t)0x0049BCB0u, &pal, NULL) != 0) return 0u;
        G_SET_PTR(0x0045F290u, pal);
    }
    CALL_DD_SET_PAL(G_PTR(0x0045F278u), G_PTR(0x0045F290u));
    CALL_PRESENT_POLL(0);

    void *banner = CALL_LOAD_BANNER((const char *)(uintptr_t)0x0045CCDCu);
    uint32_t desc[27];
    CALL_DD_LOCK(G_PTR(0x0045F280u), desc);
    CALL_DRAW_BANNER(banner, (void *)(uintptr_t)desc[9]);
    CALL_DD_UNLOCK(G_PTR(0x0045F280u), desc);
    CALL_DD_BLIT_BACK(G_PTR(0x0045F280u));
    CALL_PRESENT_POLL(0);
    CALL_DD_LOCK(G_PTR(0x0045F280u), desc);
    CALL_DRAW_BANNER(banner, (void *)(uintptr_t)desc[9]);
    CALL_DD_UNLOCK(G_PTR(0x0045F280u), desc);
    CALL_FREE_BANNER(banner);

    if (CALL_GAME_INIT_SUBSYS() < 0) return 0u;
    reimpl_HalInput_InitCursorScale();
    reimpl_HalDDraw_InitRenderBuffers(G_PTR(0x0045F288u), G_PTR(0x0045F284u));
    CALL_INIT_RENDER_LIST((void *)(uintptr_t)0x004A36D0u);
    CALL_INIT_RENDER_LIST((void *)(uintptr_t)0x004A3A24u);
    CALL_INIT_RENDER_LIST((void *)(uintptr_t)0x004A30E0u);
    return 1u;
}
AB_WRAP_R0(0x0040EA10u, Game_InitAll, uint32_t)

/* @phase P3 @va 0x00419D10 Game_InitAndValidateWindow */
static uint32_t __cdecl reimpl_Game_InitAndValidateWindow(void) {
    if (reimpl_Game_InitAll() == 0) {
        DestroyWindow((HWND)G_PTR(0x0049EB90u));
        return 0u;
    }
    return 1u;
}
AB_WRAP_R0(0x00419D10u, Game_InitAndValidateWindow, uint32_t)

/* @phase P3 @va 0x004197E0 Game_WinMain */
static uint32_t WINAPI reimpl_Game_WinMain(HINSTANCE hinst, HINSTANCE hprev, LPSTR cmd, int show) {
    (void)hprev; (void)cmd; (void)show;
    G_SET_PTR(0x0049EB4Cu, GetCurrentProcess());
    if (reimpl_Game_CreateWindow(hinst) == 0) return 1u;
    if (reimpl_Game_InitAndValidateWindow() == 0) return 1u;
    void *prim = G_PTR(0x0045F278u);
    fn_dds_get_blt_status_t get_blt = (fn_dds_get_blt_status_t)COM_VTBL(prim)[0x34 / 4];
    while (get_blt(prim, 2u) == DDERR_WASSTILLDRAWING_H) {}
    CALL_MAIN_GAME();
    CALL_DD_REL_CLIPPER();
    CALL_DD_CLEAR_IF_ACTIVE();
    return 0x1000u;
}
static AbSlot *s_ab_Game_WinMain;
static uint32_t WINAPI ab_Game_WinMain(HINSTANCE a1, HINSTANCE a2, LPSTR a3, int a4) {
    return reimpl_Game_WinMain(a1, a2, a3, a4);
}

/* Public entry point for standalone builds. */
uint32_t reimpl_entry_winmain(HINSTANCE hinst) {
    return reimpl_Game_WinMain(hinst, NULL, (LPSTR)"", SW_SHOWNORMAL);
}

void reimpl_register_hal_netplay_entry(void) {
    AB_REG(0x00429C40u, AudioStream_Init, 2);
    AB_REG(0x00429D20u, AudioStream_QueueFile, 2);
    AB_REG(0x00429DC0u, AudioStream_CloseAll, 2);
    AB_REG(0x00429E00u, AudioStream_Prefill, 2);
    AB_REG(0x00429FB0u, AudioStream_Play, 2);
    AB_REG(0x00429FF0u, AudioStream_Stop, 2);
    AB_REG(0x0042A030u, AudioStream_Poll, 2);
    AB_REG(0x0042A530u, AudioStream_OpenWav, 2);
    AB_REG(0x0042A710u, AudioStream_FindDataChunk, 2);
    AB_REG(0x0042A790u, AudioStream_ReadPcm, 2);
    AB_REG(0x0042A7F0u, AudioStream_CloseWav, 2);

    AB_REG(0x00406C20u, Netplay_InitLobbyUI, 2);
    AB_REG(0x00406DD0u, Netplay_RunLobby, 2);
    AB_REG(0x00407510u, Netplay_StartEnumThread, 2);
    AB_REG(0x00407560u, Netplay_StopEnumThread, 2);
    AB_REG(0x00413A30u, Netplay_CheckSessionListChanged, 2);
    AB_REG(0x00413A90u, Netplay_PopulateSessionMenu, 2);
    AB_REG(0x00416110u, Netplay_EnterWaitPause, 2);
    AB_REG(0x00416150u, Netplay_TickWaitPause, 2);
    AB_REG(0x00425650u, Netplay_TransferLeaderOnDeath, 2);
    AB_REG(0x00430980u, Netplay_PollPackets, 2);
    AB_REG(0x00431020u, Netplay_SyncTurn, 2);
    AB_REG(0x004310C0u, Netplay_AdvanceTurn, 2);
    AB_REG(0x00431170u, Netplay_InitProvider, 2);
    AB_REG(0x00431B30u, Netplay_HandshakeStart, 2);
    AB_REG(0x00432350u, Netplay_ResetState, 2);
    AB_REG(0x00432490u, Netplay_LeaveSession, 2);
    AB_REG(0x00432510u, Netplay_DestroyPlayer, 2);
    AB_REG(0x00432560u, Netplay_CloseSession, 2);
    AB_REG(0x004325C0u, Netplay_GetMasterSlot, 1);

    AB_REG(0x00429980u, Hal_MemTrackerInit, 2);
    AB_REG(0x004167C0u, Hal_InitQPC, 2);
    AB_REG(0x00417610u, HalDDraw_ParsePixelFormatMasks, 2);
    AB_REG(0x004040B0u, HalDDraw_CreatePrimaryAndBack, 2);
    AB_REG(0x00404240u, HalDDraw_CreateOffscreenSurface, 2);
    AB_REG(0x0041BD70u, HalDDraw_InitAllSurfaces, 2);
    AB_REG(0x00419510u, HalInput_InitCursorScale, 2);
    AB_REG(0x00404DE0u, HalInput_HitTestRadarCircle, 1);
    AB_REG(0x00419570u, HalInput_OnLButtonDown, 2);
    AB_REG(0x00419620u, HalInput_OnLButtonUp, 1);
    AB_REG(0x00419630u, HalInput_OnRButtonDown, 2);
    AB_REG(0x004196D0u, HalInput_OnRButtonUp, 1);
    AB_REG(0x004196E0u, HalInput_OnMouseMove, 2);
    AB_REG(0x00419BF0u, HalInput_ProcessKeyEvent, 2);
    AB_REG(0x004199E0u, Game_WndProc, 2);
    AB_REG(0x00419900u, Game_CreateWindow, 2);
    AB_REG(0x004102E0u, Game_LoadRegistryConfig, 2);
    AB_REG(0x00417220u, HalDDraw_InitRenderBuffers, 2);
    AB_REG(0x0040EA10u, Game_InitAll, 2);
    AB_REG(0x00419D10u, Game_InitAndValidateWindow, 2);
    AB_REG(0x004197E0u, Game_WinMain, 2);
}
