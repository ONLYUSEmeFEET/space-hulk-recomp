/*
 * hal_ddraw_input.c - Phase 3 Step 3.1B: HalDDraw (21), HalInput (16),
 * Raster_Upscale2x8to16bpp (1), and CRT_clock (1) = 39 functions.
 */
#include "host/ab_verify.h"
#ifdef SH_ENHANCED
#include "enh/enh_config.h"
#include "enh/enh_input.h"
#include "enh/enh_interp.h"
#endif
#include "host/host_gamepad.h"
#include "host/oracle.h"
#include "host/shims.h"

#include <windows.h>
#include <mmsystem.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <time.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void (WINAPI *fn_sleep_t)(DWORD);
typedef BOOL (WINAPI *fn_set_cursor_pos_t)(int, int);
typedef HRESULT (WINAPI *fn_ddraw_create_t)(void *, void **, void *);
typedef MMRESULT (WINAPI *fn_time_set_event_t)(UINT, UINT, LPTIMECALLBACK, DWORD_PTR, UINT);
typedef MMRESULT (WINAPI *fn_time_kill_event_t)(UINT);
typedef MMRESULT (WINAPI *fn_joy_get_dev_caps_a_t)(UINT_PTR, LPJOYCAPSA, UINT);
typedef MMRESULT (WINAPI *fn_joy_get_pos_ex_t)(UINT, LPJOYINFOEX);

/* COM vtable call helpers (stdcall, 32-bit vtable slot offsets). */
#define COM_VTBL(obj) (*(void ** const *)(obj))
typedef HRESULT (WINAPI *fn_com_release_t)(void *);
typedef HRESULT (WINAPI *fn_dd_get_caps_t)(void *, void *, void *);
typedef HRESULT (WINAPI *fn_dd_set_coop_t)(void *, HWND, DWORD);
typedef HRESULT (WINAPI *fn_dd_set_mode_t)(void *, DWORD, DWORD, DWORD);
typedef HRESULT (WINAPI *fn_dd_wait_vblank_t)(void *, DWORD, HANDLE);
typedef HRESULT (WINAPI *fn_dds_blt_t)(void *, void *, void *, void *, DWORD, void *);
typedef HRESULT (WINAPI *fn_dds_bltfast_t)(void *, DWORD, DWORD, void *, void *, DWORD);
typedef HRESULT (WINAPI *fn_dds_flip_t)(void *, void *, DWORD);
typedef HRESULT (WINAPI *fn_dds_get_blt_status_t)(void *, DWORD);
typedef HRESULT (WINAPI *fn_dds_get_flip_status_t)(void *, DWORD);
typedef HRESULT (WINAPI *fn_dds_lock_t)(void *, void *, void *, DWORD, HANDLE);
typedef HRESULT (WINAPI *fn_dds_restore_t)(void *);
typedef HRESULT (WINAPI *fn_dds_set_palette_t)(void *, void *);
typedef HRESULT (WINAPI *fn_dds_unlock_t)(void *, void *);
typedef HRESULT (WINAPI *fn_ddp_set_entries_t)(void *, DWORD, DWORD, DWORD, void *);

#define DDERR_SURFACELOST_H ((HRESULT)0x887601C2u)
#define DDERR_WASSTILLDRAWING_H ((HRESULT)0x8876021Cu)
#define DDERR_WRONGMODE_H ((HRESULT)0x8876024Cu)

/* Callee helpers */
#define CALL_CRT_OPEN(p, f, m)     ((int32_t (__cdecl *)(const char *, int32_t, int32_t))SH_FN(0x00457080u))((p), (f), (m))
#define CALL_CRT_CLOSE(fd)         ((int32_t (__cdecl *)(int32_t))SH_FN(0x00455F30u))(fd)
#define CALL_CRT_LSEEK(fd, o, w)   ((int32_t (__cdecl *)(int32_t, int32_t, int32_t))SH_FN(0x00451E40u))((fd), (o), (w))
#define CALL_CRT_READ(fd, b, c)    ((int32_t (__cdecl *)(int32_t, void *, uint32_t))SH_FN(0x00457710u))((fd), (b), (c))
#define CALL_CRT_EXIT(code)        ((void (__cdecl *)(int32_t))SH_FN(0x00447260u))(code)
#define CALL_IFF_FIND_CHUNK(fd, t) ((uint8_t (__cdecl *)(int32_t, const void *))SH_FN(0x004289E0u))((fd), (t))
#define CALL_BSWAP32(v)            ((uint32_t (__cdecl *)(uint32_t))SH_FN(0x00429950u))(v)
#define CALL_PUMP_WIN_MSGS()       ((void (__cdecl *)(void))SH_FN(0x00419880u))()
#define CALL_GAME_SHUTDOWN()       ((void (__cdecl *)(void))SH_FN(0x0040F140u))()
#define CALL_HAL_GET_TIME_MS()     ((uint32_t (__cdecl *)(void))SH_FN(0x00416760u))()
#define CALL_HAL_SYS_NOP(x)        ((void (__cdecl *)(uint32_t))SH_FN(0x004299D0u))(x)
#define CALL_FIX_MUL_16_16(a, b)   ((int32_t (__cdecl *)(int32_t, int32_t))SH_FN(0x00417170u))((a), (b))
#define CALL_SCRDESC_INIT(s, w, h, p) ((void (__cdecl *)(void *, int32_t, int32_t, int32_t))SH_FN(0x00433B00u))((s), (w), (h), (p))
#define CALL_SCRDESC_CLIP(s, x, y) ((void (__cdecl *)(void *, int32_t, int32_t))SH_FN(0x00433A60u))((s), (x), (y))

static fn_sleep_t get_shimmed_sleep(void) {
    static fn_sleep_t s_fn = NULL;
    if (!s_fn) s_fn = (fn_sleep_t)shim_resolve("KERNEL32.dll", "Sleep", 0, NULL);
    return s_fn;
}

/* Forward declarations within this file */
static uint32_t __cdecl reimpl_HalDDraw_ColorFillSurface(void *surf, uint32_t color);
static void __cdecl reimpl_Hal_PresentAndPollInput(int32_t pace_ticks);
static uint32_t __cdecl reimpl_HalDDraw_LockSurface(void *surf, uint32_t *desc);
static uint32_t __cdecl reimpl_HalDDraw_UnlockSurface(void *surf, const uint32_t *desc);
static void __cdecl reimpl_HalDDraw_Build16bppPaletteLut(uint16_t *lut64k, uint8_t *pal);
static void __cdecl reimpl_HalDDraw_ApplyPaletteEntries(uint8_t *pal);
static uint32_t __cdecl reimpl_HalDDraw_FlipPrimary(void);
static void __cdecl reimpl_HalDDraw_ReleaseClipper(void);
static void __cdecl reimpl_HalDDraw_ClearIfActive(void);
static void __cdecl reimpl_Hal_WaitFramePacing(int32_t pace_ticks);
static void __cdecl reimpl_HalInput_PollFrame(void);
static void __cdecl reimpl_HalInput_PumpMessages(void);
static void __cdecl reimpl_HalInput_UpdateCursor(void);
static void __cdecl reimpl_HalInput_DrawSoftwareCursor(int32_t ox, int32_t oy, int32_t nx, int32_t ny, uint8_t *fb);
static void __cdecl reimpl_HalInput_InitJoystick(UINT_PTR joy_id, uint32_t cfg_va);
static void __cdecl reimpl_HalInput_PollJoystick(void);
static uint32_t __cdecl reimpl_HalInput_ReadJoystickBits(uint32_t cfg_va);
static uint32_t __cdecl reimpl_HalInput_MapJoystickAxes(uint32_t x, int32_t xmax, int32_t xmin, uint32_t y, int32_t ymax, int32_t ymin);
static int32_t __cdecl reimpl_HalInput_ConfigureMaskAndJoy(uint32_t mask, uint32_t cfg_va);
static uint32_t __cdecl reimpl_HalInput_UpdateControls(uint32_t prev_mask, char latch_edges);
static void __cdecl reimpl_Raster_Upscale2x8to16bpp(const uint8_t *src, uint16_t *dst, const uint16_t *lut64k, const uint8_t *blend_lut);
static int32_t __cdecl reimpl_CRT_clock(void);

/* =========================================================================
 * CRT_clock (1)
 * ========================================================================= */

/* @phase P3 @va 0x00447610 CRT_clock */
static int32_t __cdecl reimpl_CRT_clock(void) {
    if (g_host.deterministic) {
        return (int32_t)(oracle_vclock_ms() - 1000ull);
    }
    return (int32_t)clock();
}
AB_WRAP_R0(0x00447610u, CRT_clock, int32_t)

/* =========================================================================
 * HalDDraw (21)
 * ========================================================================= */

/* @phase P3 @va 0x00403EE0 HalDDraw_InitDeviceAndMode */
static uint32_t __cdecl reimpl_HalDDraw_InitDeviceAndMode(void) {
    static fn_ddraw_create_t s_ddcreate = NULL;
    if (!s_ddcreate) s_ddcreate = (fn_ddraw_create_t)shim_resolve("DDRAW.dll", "DirectDrawCreate", 0, NULL);

    HRESULT hr;
    void *existing = G_PTR(0x0045F28Cu);
    if (existing == NULL) {
        void *dd = NULL;
        hr = s_ddcreate(NULL, &dd, NULL);
        G_SET_PTR(0x004A4F48u, dd);
    } else {
        G_SET_PTR(0x004A4F48u, existing);
        hr = 0;
    }

    void *dd = G_PTR(0x004A4F48u);
    if (hr == 0 && dd != NULL) {
        fn_dd_set_coop_t set_coop = (fn_dd_set_coop_t)COM_VTBL(dd)[0x50 / 4];
        fn_dd_set_mode_t set_mode = (fn_dd_set_mode_t)COM_VTBL(dd)[0x54 / 4];
        fn_dd_get_caps_t get_caps = (fn_dd_get_caps_t)COM_VTBL(dd)[0x2C / 4];

        hr = set_coop(dd, (HWND)G_PTR(0x0049EB90u), 0x53u);
        if (hr == 0) {
            if (G_I32(0x0045A6FCu) == 0) {
                hr = set_mode(dd, 320, 240, 8);
            } else {
                HRESULT hr16 = set_mode(dd, 640, 480, 16);
                hr = 0;
                if (hr16 != 0) {
                    hr = set_mode(dd, 320, 240, 8);
                    G_I32(0x0045A6FCu) = 0;
                }
            }
            G_I32(0x004A4F4Cu) = 1;
            if (hr == 0) {
                uint8_t caps[0xAC];
                memset(caps, 0, sizeof(caps));
                *(uint32_t *)caps = 0xACu;
                hr = get_caps(dd, caps, NULL);
                if (hr == 0) {
                    G_U32(0x004A4F50u) = (caps[7] & 0x08u) ? 1u : 0u;
                    G_U32(0x004A4F54u) = (caps[6] & 0x08u) ? 1u : 0u;
                    G_SET_PTR(0x0045F28Cu, dd);
                    return 1u;
                }
            }
        }
    }
    CALL_CRT_EXIT(0x1011);
    return 0u;
}
AB_WRAP_R0(0x00403EE0u, HalDDraw_InitDeviceAndMode, uint32_t)

/* @phase P3 @va 0x00404300 HalDDraw_ClearAndPresent */
static void __cdecl reimpl_HalDDraw_ClearAndPresent(void) {
    reimpl_HalDDraw_ColorFillSurface(G_PTR(0x0045F27Cu), 0u);
    reimpl_Hal_PresentAndPollInput(0);
    reimpl_HalDDraw_ColorFillSurface(G_PTR(0x0045F27Cu), 0u);
}
AB_WRAP_V0(0x00404300u, HalDDraw_ClearAndPresent)

/* @phase P3 @va 0x00404330 HalDDraw_ColorFillSurface */
static uint32_t __cdecl reimpl_HalDDraw_ColorFillSurface(void *surf, uint32_t color) {
    uint32_t bltfx[25];
    memset(bltfx, 0, sizeof(bltfx));
    bltfx[0] = 100u;
    bltfx[20] = color;

    fn_dds_blt_t blt = (fn_dds_blt_t)COM_VTBL(surf)[0x14 / 4];
    fn_dds_restore_t restore = (fn_dds_restore_t)COM_VTBL(surf)[0x6C / 4];
    fn_dds_get_blt_status_t get_blt_status = (fn_dds_get_blt_status_t)COM_VTBL(surf)[0x34 / 4];

    HRESULT hr;
    do {
        hr = blt(surf, NULL, NULL, NULL, 0x01000400u, bltfx);
        if (hr == DDERR_SURFACELOST_H) {
            restore(surf);
            hr = DDERR_WASSTILLDRAWING_H;
        }
    } while (hr == DDERR_WASSTILLDRAWING_H);
    if (hr != 0) return 0u;
    do {
        hr = get_blt_status(surf, 2u);
    } while (hr == DDERR_WASSTILLDRAWING_H);
    return 1u;
}
AB_WRAP_R2(0x00404330u, HalDDraw_ColorFillSurface, uint32_t, void *, uint32_t)

/* @phase P3 @va 0x004043C0 HalDDraw_LoadPaletteFile */
static uint32_t __cdecl reimpl_HalDDraw_LoadPaletteFile(const char *path) {
    int32_t fd = CALL_CRT_OPEN(path, 0x8000, 0);
    if (fd == -1) return 0u;
    if (CALL_CRT_LSEEK(fd, 0x0C, 1) == -1) return 0u;
    if (CALL_IFF_FIND_CHUNK(fd, (const void *)(uintptr_t)0x00477D10u) == 0) {
        CALL_CRT_CLOSE(fd);
        return 0u;
    }
    uint32_t sz = 0;
    if (CALL_CRT_READ(fd, &sz, 4u) == 4) {
        sz = CALL_BSWAP32(sz);
    }
    if (sz != 0x300u) {
        CALL_CRT_CLOSE(fd);
        return 0u;
    }
    uint8_t *dst = (uint8_t *)(uintptr_t)0x0049BCB0u;
    uint8_t *end = (uint8_t *)(uintptr_t)0x0049C0B0u;
    while (dst < end) {
        if (CALL_CRT_READ(fd, dst, 3u) != 3) {
            CALL_CRT_CLOSE(fd);
            return 0u;
        }
        dst[3] = 0;
        dst += 4;
    }
    G_U8(0x0049BCB0u) = 0;
    G_U8(0x0049BCB1u) = 0;
    G_U8(0x0049BCB2u) = 0;
    CALL_CRT_CLOSE(fd);
    return 1u;
}
AB_WRAP_R1(0x004043C0u, HalDDraw_LoadPaletteFile, uint32_t, const char *)

/* @phase P3 @va 0x004044E0 HalDDraw_SetPalette */
static uint32_t __cdecl reimpl_HalDDraw_SetPalette(void *surf, void *pal) {
    fn_dds_set_palette_t set_pal = (fn_dds_set_palette_t)COM_VTBL(surf)[0x7C / 4];
    set_pal(surf, pal);
    return 0u;
}
AB_WRAP_R2(0x004044E0u, HalDDraw_SetPalette, uint32_t, void *, void *)

/* @phase P3 @va 0x00404500 HalDDraw_BltFast */
static uint32_t __cdecl reimpl_HalDDraw_BltFast(void *src_surf, void *dst_surf) {
    fn_dds_bltfast_t bltfast = (fn_dds_bltfast_t)COM_VTBL(dst_surf)[0x1C / 4];
    HRESULT hr = bltfast(dst_surf, 0, 0, src_surf, NULL, 0);
    return (hr == 0) ? 1u : 0u;
}
AB_WRAP_R2(0x00404500u, HalDDraw_BltFast, uint32_t, void *, void *)

/* @phase P3 @va 0x00404540 HalDDraw_LockSurface */
static uint32_t __cdecl reimpl_HalDDraw_LockSurface(void *surf, uint32_t *desc) {
    memset(desc, 0, 0x6Cu);
    desc[0] = 0x6Cu;
    fn_dds_lock_t lock = (fn_dds_lock_t)COM_VTBL(surf)[0x64 / 4];
    fn_dds_restore_t restore = (fn_dds_restore_t)COM_VTBL(surf)[0x6C / 4];
    HRESULT hr;
    do {
        hr = lock(surf, NULL, desc, 0, NULL);
        if (hr == DDERR_SURFACELOST_H) {
            HRESULT rhr = restore(surf);
            if (rhr == DDERR_WRONGMODE_H) {
                void *prim = G_PTR(0x0045F278u);
                fn_dds_restore_t prim_restore = (fn_dds_restore_t)COM_VTBL(prim)[0x6C / 4];
                prim_restore(prim);
            }
            hr = DDERR_WASSTILLDRAWING_H;
        }
    } while (hr == DDERR_WASSTILLDRAWING_H);
    return (hr == 0) ? 1u : 0u;
}
AB_WRAP_R2(0x00404540u, HalDDraw_LockSurface, uint32_t, void *, uint32_t *)

/* @phase P3 @va 0x004045C0 HalDDraw_UnlockSurface */
static uint32_t __cdecl reimpl_HalDDraw_UnlockSurface(void *surf, const uint32_t *desc) {
    fn_dds_unlock_t unlock = (fn_dds_unlock_t)COM_VTBL(surf)[0x80 / 4];
    HRESULT hr = unlock(surf, (void *)(uintptr_t)desc[9]);
    return (hr == 0) ? 1u : 0u;
}
AB_WRAP_R2(0x004045C0u, HalDDraw_UnlockSurface, uint32_t, void *, const uint32_t *)

/* @phase P3 @va 0x004045E0 HalDDraw_GetSurfacePtr */
static uint32_t __cdecl reimpl_HalDDraw_GetSurfacePtr(void *surf) {
    uint32_t desc[27];
    reimpl_HalDDraw_LockSurface(surf, desc);
    reimpl_HalDDraw_UnlockSurface(surf, desc);
    return desc[9];
}
AB_WRAP_R1(0x004045E0u, HalDDraw_GetSurfacePtr, uint32_t, void *)

/* @phase P3 @va 0x00404610 HalDDraw_BlitToBackBuffer */
static void __cdecl reimpl_HalDDraw_BlitToBackBuffer(void *src_surf) {
    void *back = G_PTR(0x0045F27Cu);
    if (back == src_surf) return;
    if (G_I32(0x0045A6FCu) != 0) {
        if (G_U8(0x0045DF50u) != 0) {
            reimpl_HalDDraw_Build16bppPaletteLut((uint16_t *)G_PTR(0x0049CA18u), (uint8_t *)(uintptr_t)0x004A1FD0u);
            G_U8(0x0045DF50u) = 0;
        }
        uint32_t back_desc[27];
        uint32_t src_desc[27];
        reimpl_HalDDraw_LockSurface(back, back_desc);
        reimpl_HalDDraw_LockSurface(src_surf, src_desc);
        const uint8_t *blend = (G_U8(0x0045DF54u) != 0) ? (const uint8_t *)G_PTR(0x0049C600u) : NULL;
        reimpl_Raster_Upscale2x8to16bpp(
            (const uint8_t *)(uintptr_t)src_desc[9],
            (uint16_t *)(uintptr_t)back_desc[9],
            (const uint16_t *)G_PTR(0x0049CA18u),
            blend);
        reimpl_HalDDraw_UnlockSurface(src_surf, src_desc);
        reimpl_HalDDraw_UnlockSurface(back, back_desc);
        return;
    }
    reimpl_HalDDraw_BltFast(src_surf, back);
}
AB_WRAP_V1(0x00404610u, HalDDraw_BlitToBackBuffer, void *)

/* @phase P3 @va 0x00404700 HalDDraw_BlitToPrimary */
static void __cdecl reimpl_HalDDraw_BlitToPrimary(void *dst_surf) {
    if (G_I32(0x004A4F4Cu) != 0) {
        reimpl_HalDDraw_BltFast(G_PTR(0x0045F280u), dst_surf);
        return;
    }
    if (reimpl_HalDDraw_BltFast(G_PTR(0x0045F278u), dst_surf) == 0) {
        reimpl_HalDDraw_BltFast(G_PTR(0x0045F280u), dst_surf);
    }
}
AB_WRAP_V1(0x00404700u, HalDDraw_BlitToPrimary, void *)

/* @phase P3 @va 0x00408E50 Hal_PresentAndPollInput */
static void __cdecl reimpl_Hal_PresentAndPollInput(int32_t pace_ticks) {
    CALL_PUMP_WIN_MSGS();
    if (G_U8(0x0045F29Cu) != 0) {
        CALL_GAME_SHUTDOWN();
        reimpl_HalDDraw_ReleaseClipper();
        reimpl_HalDDraw_ClearIfActive();
        {
            typedef VOID (WINAPI *fn_exit_proc_t)(UINT);
            static fn_exit_proc_t s_exit = NULL;
            if (!s_exit) s_exit = (fn_exit_proc_t)shim_resolve("KERNEL32.dll", "ExitProcess", 0, NULL);
            s_exit(0x1000u);
        }
    }
    uint32_t desc[27];
    if (reimpl_HalDDraw_LockSurface(G_PTR(0x0045F27Cu), desc) == 0) {
        desc[9] = 0;
    }
    reimpl_HalDDraw_UnlockSurface(G_PTR(0x0045F27Cu), desc);
    reimpl_HalDDraw_FlipPrimary();
    if (G_I32(0x0045A6FCu) == 0 && G_U8(0x0045DF50u) != 0) {
        reimpl_HalDDraw_ApplyPaletteEntries((uint8_t *)(uintptr_t)0x004A1FD0u);
    }
    void *prim = G_PTR(0x0045F278u);
    fn_dds_get_flip_status_t get_flip = (fn_dds_get_flip_status_t)COM_VTBL(prim)[0x48 / 4];
    fn_sleep_t sleep_fn = get_shimmed_sleep();
    while (get_flip(prim, 2u) == DDERR_WASSTILLDRAWING_H) {
        sleep_fn(0);
        prim = G_PTR(0x0045F278u);
        get_flip = (fn_dds_get_flip_status_t)COM_VTBL(prim)[0x48 / 4];
    }
    G_U32(0x0049EAD8u) = desc[9];
    reimpl_Hal_WaitFramePacing(pace_ticks);
    G_U32(0x0045B1E0u) = 0;
    CALL_HAL_SYS_NOP(0x80000000u);
    uint32_t inp = reimpl_HalInput_UpdateControls(G_U32(0x004734B8u), 1);
    G_U32(0x004734B8u) = inp;
    G_U32(0x004734C0u) = inp;
}
AB_WRAP_V1(0x00408E50u, Hal_PresentAndPollInput, int32_t)

#ifdef SH_ENHANCED
static void enh_pace_pump_cb(void)   { reimpl_HalInput_PumpMessages(); }
static void enh_pace_cursor_cb(void) { reimpl_HalInput_UpdateCursor(); }
static uint32_t enh_pace_time_cb(void) { return CALL_HAL_GET_TIME_MS(); }
#endif

/* @phase P3 @va 0x004166B0 Hal_WaitFramePacing */
static void __cdecl reimpl_Hal_WaitFramePacing(int32_t pace_ticks) {
    void *prim = G_PTR(0x0045F278u);
    fn_dds_get_flip_status_t get_flip = (fn_dds_get_flip_status_t)COM_VTBL(prim)[0x48 / 4];
    fn_sleep_t sleep_fn = get_shimmed_sleep();
    while (get_flip(prim, 2u) == DDERR_WASSTILLDRAWING_H) {
        sleep_fn(0);
        prim = G_PTR(0x0045F278u);
        get_flip = (fn_dds_get_flip_status_t)COM_VTBL(prim)[0x48 / 4];
    }
    uint32_t *ring = (uint32_t *)(uintptr_t)0x004A2820u;
    uint32_t prev_slot = (G_U32(0x00483C6Cu) - 1u) & 3u;
    uint32_t now = CALL_HAL_GET_TIME_MS();
    uint32_t target = ring[prev_slot] + (uint32_t)(pace_ticks * 18);
#ifdef SH_ENHANCED
    if (sh_enh_interp_active() && !g_host.fast_mode && !g_host.deterministic && !g_host.replay_path[0] && now < target) {
        enh_interp_wait_loop(now, target, enh_pace_pump_cb, enh_pace_cursor_cb, enh_pace_time_cb);
        now = CALL_HAL_GET_TIME_MS();
    } else
#endif
    while (now < target) {
        sleep_fn(0);
        reimpl_HalInput_PumpMessages();
        now = CALL_HAL_GET_TIME_MS();
    }
    reimpl_HalInput_PollFrame();
    uint32_t cur_slot = G_U32(0x00483C6Cu) & 3u;
    G_U32(0x00483C6Cu) += 1u;
    G_U32(0x004A27E4u) = now - ring[cur_slot];
    ring[cur_slot] = now;
}
AB_WRAP_V1(0x004166B0u, Hal_WaitFramePacing, int32_t)

/* @phase P3 @va 0x004170C0 HalDDraw_InitScreenDesc */
static void __cdecl reimpl_HalDDraw_InitScreenDesc(void) {
    G_U32(0x00483EECu) = 0x0045DEC0u;
    G_U32(0x004A2724u) = 0x0045DDB8u;
    G_U32(0x004A2728u) = 0x0045DE68u;
    G_U32(0x004A271Cu) = 0x0045DE10u;
    CALL_SCRDESC_INIT((void *)(uintptr_t)0x0045DE10u, 320, 240, 320);
    CALL_SCRDESC_CLIP(G_PTR(0x004A271Cu), 0, 0);
    ((int32_t *)G_PTR(0x004A271Cu))[13] = 7;
}
AB_WRAP_V0(0x004170C0u, HalDDraw_InitScreenDesc)

/* @phase P3 @va 0x004174B0 HalDDraw_SetPaletteBrightness */
static void __cdecl reimpl_HalDDraw_SetPaletteBrightness(uint32_t unused, int32_t level) {
    (void)unused;
    if (G_I32(0x00483C70u) == level) return;
    const uint8_t *src = (const uint8_t *)(uintptr_t)0x0049BCB0u;
    uint8_t *dst = (uint8_t *)(uintptr_t)0x004A1FD0u;
    for (int i = 0; i < 0x400; i += 4) {
        dst[i + 0] = (uint8_t)(((uint32_t)src[i + 0] * (uint32_t)level) >> 5);
        dst[i + 1] = (uint8_t)(((uint32_t)src[i + 1] * (uint32_t)level) >> 5);
        dst[i + 2] = (uint8_t)(((uint32_t)src[i + 2] * (uint32_t)level) >> 5);
        dst[i + 3] = 0;
    }
    if (G_I32(0x0045A6FCu) != 0) {
        reimpl_HalDDraw_Build16bppPaletteLut((uint16_t *)G_PTR(0x0049CA18u), dst);
    } else {
        G_U8(0x0045DF50u) = 1;
    }
    G_I32(0x00483C70u) = level;
}
AB_WRAP_V2(0x004174B0u, HalDDraw_SetPaletteBrightness, uint32_t, int32_t)

/* @phase P3 @va 0x00417550 HalDDraw_ApplyPaletteEntries */
static void __cdecl reimpl_HalDDraw_ApplyPaletteEntries(uint8_t *pal) {
    if (G_U8(0x0045DF50u) != 0) {
        pal[0] = 0;
        pal[1] = 0;
        pal[2] = 0;
        void *ddp = G_PTR(0x0045F290u);
        fn_ddp_set_entries_t set_entries = (fn_ddp_set_entries_t)COM_VTBL(ddp)[0x18 / 4];
        set_entries(ddp, 0, 0, 256, pal);
        G_U8(0x0045DF50u) = 0;
    }
}
AB_WRAP_V1(0x00417550u, HalDDraw_ApplyPaletteEntries, uint8_t *)

/* @phase P3 @va 0x00417690 HalDDraw_Build16bppPaletteLut */
static void __cdecl reimpl_HalDDraw_Build16bppPaletteLut(uint16_t *lut64k, uint8_t *pal) {
    pal[0] = 0;
    pal[1] = 0;
    pal[2] = 0;
    int32_t half[256];
    uint8_t sh_b = G_U8(0x004A1FB4u) & 0x1Fu;
    uint8_t sh_r = G_U8(0x004A1FB8u) & 0x1Fu;
    uint8_t sh_g = G_U8(0x004A1FBCu) & 0x1Fu;
    int32_t m_b = G_I32(0x004A1FC0u);
    int32_t m_r = G_I32(0x004A1FC4u);
    int32_t m_g = G_I32(0x004A1FC8u);
    for (int i = 0; i < 256; i++) {
        int32_t r = ((int32_t)((uint32_t)pal[i * 4 + 0] << 7) >> sh_r) & m_r;
        int32_t g = ((int32_t)((uint32_t)pal[i * 4 + 1] << 7) >> sh_g) & m_g;
        int32_t b = ((int32_t)((uint32_t)pal[i * 4 + 2] << 7) >> sh_b) & m_b;
        half[i] = r + g + b;
    }
    uint16_t *out = lut64k;
    for (int i = 0; i < 256; i++) {
        uint16_t hi = (uint16_t)half[i];
        for (int j = 0; j < 256; j++) {
            *out++ = (uint16_t)((uint16_t)half[j] + hi);
        }
    }
}
AB_WRAP_V2(0x00417690u, HalDDraw_Build16bppPaletteLut, uint16_t *, uint8_t *)

/* @phase P3 @va 0x0041BE20 HalDDraw_ClearIfActive */
static void __cdecl reimpl_HalDDraw_ClearIfActive(void) {
    if (G_I32(0x0049EB88u) != 0) {
        reimpl_HalDDraw_ClearAndPresent();
    }
}
AB_WRAP_V0(0x0041BE20u, HalDDraw_ClearIfActive)

/* @phase P3 @va 0x0041BE30 HalDDraw_FlipPrimary */
static uint32_t __cdecl reimpl_HalDDraw_FlipPrimary(void) {
    HRESULT hr;
    do {
        void *prim = G_PTR(0x0045F278u);
        fn_dds_flip_t flip = (fn_dds_flip_t)COM_VTBL(prim)[0x2C / 4];
        hr = flip(prim, NULL, 0);
        if (hr == DDERR_SURFACELOST_H && G_U8(0x0045F29Cu) == 0) {
            reimpl_HalDDraw_InitDeviceAndMode();
            prim = G_PTR(0x0045F278u);
            fn_dds_restore_t restore = (fn_dds_restore_t)COM_VTBL(prim)[0x6C / 4];
            restore(prim);
            hr = DDERR_WASSTILLDRAWING_H;
        }
    } while (hr == DDERR_WASSTILLDRAWING_H);
    return (hr == 0) ? 1u : 0u;
}
AB_WRAP_R0(0x0041BE30u, HalDDraw_FlipPrimary, uint32_t)

/* @phase P3 @va 0x00429920 HalDDraw_ReleaseClipper */
static void __cdecl reimpl_HalDDraw_ReleaseClipper(void) {
    void *obj = G_PTR(0x0045F294u);
    if (obj != NULL) {
        fn_com_release_t rel = (fn_com_release_t)COM_VTBL(obj)[8 / 4];
        rel(obj);
        G_SET_PTR(0x0045F294u, NULL);
    }
}
AB_WRAP_V0(0x00429920u, HalDDraw_ReleaseClipper)

/* @phase P3 @va 0x00432850 HalDDraw_WaitVBlank */
static uint32_t __cdecl reimpl_HalDDraw_WaitVBlank(uint32_t unused, int32_t count) {
    (void)unused;
    for (; count != 0; count--) {
        void *dd = G_PTR(0x004A4F48u);
        fn_dd_wait_vblank_t wait_vb = (fn_dd_wait_vblank_t)COM_VTBL(dd)[0x58 / 4];
        wait_vb(dd, 4u, NULL);
    }
    return 0u;
}
AB_WRAP_R2(0x00432850u, HalDDraw_WaitVBlank, uint32_t, uint32_t, int32_t)

/* =========================================================================
 * HalInput (17)
 * ========================================================================= */

/* @phase P3 @va 0x00404810 HalInput_TimerCallback */
static void WINAPI reimpl_HalInput_TimerCallback(
    UINT uTimerID, UINT uMsg, DWORD_PTR dwUser, DWORD_PTR dw1, DWORD_PTR dw2)
{
    (void)uTimerID; (void)uMsg; (void)dwUser; (void)dw1; (void)dw2;
    static fn_time_set_event_t s_tset = NULL;
    if (!s_tset) s_tset = (fn_time_set_event_t)shim_resolve("WINMM.dll", "timeSetEvent", 0, NULL);

    if (G_I32(0x0049EB88u) != 0) {
        int32_t now = reimpl_CRT_clock();
        if (G_I32(0x0045D4C4u) == 0 && G_U8(0x004A281Cu) != 0) {
            int32_t delta = now - G_I32(0x0045D6C0u);
            if (!g_host.deterministic && !g_host.replay_path[0]) {
                if (delta < 0) delta = 0;
                else if (delta > 1000) delta = 1000;
            }
            G_I32(0x0045D6C4u) += delta;
        }
        G_I32(0x0045D6C0u) = now;
        G_U32(0x004A4F40u) += 1u;
        G_U32(0x0045B1E0u) += 1u;
    }
    G_U32(0x004A4F30u) = (uint32_t)s_tset(0x14u, 10u, reimpl_HalInput_TimerCallback, 0, 0);
}
static AbSlot *s_ab_HalInput_TimerCallback;
static void WINAPI ab_HalInput_TimerCallback(
    UINT a1, UINT a2, DWORD_PTR a3, DWORD_PTR a4, DWORD_PTR a5)
{
    int full = 0;
    if (!ab_enter(s_ab_HalInput_TimerCallback, &full)) {
        reimpl_HalInput_TimerCallback(a1, a2, a3, a4, a5);
        return;
    }
    ab_before_orig(s_ab_HalInput_TimerCallback, full);
    ((void (WINAPI *)(UINT, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR))(uintptr_t)0x00404810u)(a1, a2, a3, a4, a5);
    ab_after_orig(s_ab_HalInput_TimerCallback, full);
    reimpl_HalInput_TimerCallback(a1, a2, a3, a4, a5);
    ab_after_reimpl(s_ab_HalInput_TimerCallback, full, 0, 0);
}

/* @phase P3 @va 0x00404750 HalInput_Init */
static uint32_t __cdecl reimpl_HalInput_Init(void) {
    static fn_time_set_event_t s_tset = NULL;
    if (!s_tset) s_tset = (fn_time_set_event_t)shim_resolve("WINMM.dll", "timeSetEvent", 0, NULL);

    G_U32(0x004A4E98u) = 0x004A4ED0u;
    G_U32(0x004A4E9Cu) = 0x004A4F00u;
    G_SET_PTR(0x004A4EA4u, CreateSemaphoreA(NULL, 1, 1, NULL));
    G_U8(0x004A4F34u) = 0;
    UINT tid = s_tset(0x14u, 10u, reimpl_HalInput_TimerCallback, 0, 0);
    G_U32(0x004A4F30u) = (uint32_t)tid;
    if (tid != 0) {
        G_U32(0x004A4EA8u) = 0;
        G_I32(0x004A4F38u) = 0xA0;
        G_I32(0x0045A8DCu) = 0xA0;
        G_I32(0x004A4F3Cu) = 0x78;
        G_I32(0x0045A8E0u) = 0x78;
        int32_t r = reimpl_HalInput_ConfigureMaskAndJoy(0x607u, 0x004A2E50u);
        G_I32(0x004A27E0u) = r;
        if (r >= 0) return 0u;
    }
    return 1u;
}
AB_WRAP_R0(0x00404750u, HalInput_Init, uint32_t)

/* @phase P3 @va 0x00404800 HalInput_Shutdown */
static void __cdecl reimpl_HalInput_Shutdown(void) {
    static fn_time_kill_event_t s_tkill = NULL;
    if (!s_tkill) s_tkill = (fn_time_kill_event_t)shim_resolve("WINMM.dll", "timeKillEvent", 0, NULL);
    s_tkill((UINT)G_U32(0x004A4F30u));
}
AB_WRAP_V0(0x00404800u, HalInput_Shutdown)

/* @phase P3 @va 0x00404870 HalInput_PollFrame */
static void __cdecl reimpl_HalInput_PollFrame(void) {
    reimpl_HalInput_PumpMessages();
    if (!g_host.replay_path[0]) {
        reimpl_HalInput_UpdateControls(G_U32(0x004734B8u), 0);
    }
    if (G_U8(0x004A4F34u) != 0) {
        reimpl_HalInput_UpdateCursor();
    }
}
AB_WRAP_V0(0x00404870u, HalInput_PollFrame)

/* @phase P3 @va 0x004048A0 HalInput_PumpMessages */
static void __cdecl reimpl_HalInput_PumpMessages(void) {
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0x200u, 0x209u, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    while (PeekMessageA(&msg, NULL, 0x100u, 0x108u, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}
AB_WRAP_V0(0x004048A0u, HalInput_PumpMessages)

/* @phase P3 @va 0x00404970 HalInput_UpdateCursor */
static void __cdecl reimpl_HalInput_UpdateCursor(void) {
    static fn_set_cursor_pos_t s_set_cursor = NULL;
    if (!s_set_cursor) s_set_cursor = (fn_set_cursor_pos_t)shim_resolve("USER32.dll", "SetCursorPos", 0, NULL);

    HANDLE sem = (HANDLE)G_PTR(0x004A4EA4u);
    if (WaitForSingleObject(sem, 0) != WAIT_OBJECT_0) return;

    int32_t old_x = G_I32(0x0045A8DCu);
    int32_t old_y = G_I32(0x0045A8E0u);
    int32_t nx = G_I32(0x004A4EB8u);
    int32_t ny = G_I32(0x004A4EBCu);

    uint32_t inp = G_U32(0x004734BCu);
    if ((inp & 0x180u) == 0 && (inp & 0x78u) != 0) {
        int32_t spd = G_I32(0x0045A8E8u);
        if (spd < 0x60000) {
            if (spd == 0) spd = 0x8000;
            spd += 0x4000;
            G_I32(0x0045A8E8u) = spd;
        }
        if ((inp & 0x20u) != 0) ny -= spd;
        if ((inp & 0x08u) != 0) nx += spd;
        if ((inp & 0x40u) != 0) ny += spd;
        if ((inp & 0x10u) != 0) nx -= spd;
    } else {
        G_I32(0x0045A8E8u) = 0;
    }

    if (old_x != nx || old_y != ny) {
        if (ny < 0xA0000) { G_I32(0x0045A8E8u) = 0; ny = 0xA0000; }
        if (nx > 0x1350000) { G_I32(0x0045A8E8u) = 0; nx = 0x1350000; }
        if (ny > 0xE50000) { G_I32(0x0045A8E8u) = 0; ny = 0xE50000; }
        if (nx < 0xA0000) { G_I32(0x0045A8E8u) = 0; nx = 0xA0000; }
        G_I32(0x0045A8DCu) = nx;
        G_I32(0x0045A8E0u) = ny;

        if (G_I32(0x004A4EB8u) != nx || G_I32(0x004A4EBCu) != ny) {
            int32_t sy = CALL_FIX_MUL_16_16(ny, G_I32(0x0049EC20u)) >> 16;
            int32_t sx = CALL_FIX_MUL_16_16(nx, G_I32(0x0049EC18u)) >> 16;
            s_set_cursor(sx, sy);
            G_I32(0x004A4EB8u) = nx;
            G_I32(0x004A4EBCu) = ny;
        }
        reimpl_HalInput_DrawSoftwareCursor(
            (old_x >> 16) - 3, (old_y >> 16) - 3,
            (nx >> 16) - 3, (ny >> 16) - 3,
            (uint8_t *)G_PTR(0x0049EAD8u));
    }
    ReleaseSemaphore(sem, 1, NULL);
}
AB_WRAP_V0(0x00404970u, HalInput_UpdateCursor)

/* @phase P3 @va 0x00404B50 HalInput_ResetCursorCenter */
static void __cdecl reimpl_HalInput_ResetCursorCenter(void) {
    static fn_set_cursor_pos_t s_set_cursor = NULL;
    if (!s_set_cursor) s_set_cursor = (fn_set_cursor_pos_t)shim_resolve("USER32.dll", "SetCursorPos", 0, NULL);

    G_I32(0x0045A8DCu) = 0x00A00000;
    G_I32(0x0045A8E0u) = 0x00780000;
    int32_t cx = G_I32(0x0049EC14u);
    int32_t cy = G_I32(0x0049EC1Cu);
    G_I32(0x004A4EB8u) = cx << 16;
    G_I32(0x004A4EBCu) = cy << 16;
    s_set_cursor(cx, cy);
    G_U8(0x004A4E90u) = 1;
}
AB_WRAP_V0(0x00404B50u, HalInput_ResetCursorCenter)

/* @phase P3 @va 0x00404BA0 HalInput_DisableCursor */
static void __cdecl reimpl_HalInput_DisableCursor(void) {
    G_U8(0x004A4F34u) = 0;
}
AB_WRAP_V0(0x00404BA0u, HalInput_DisableCursor)

/* @va 0x00404BB0 @name HalInput_DrawSoftwareCursor @status REIMPL */
static void __cdecl reimpl_HalInput_DrawSoftwareCursor(
    int32_t ox, int32_t oy, int32_t nx, int32_t ny, uint8_t *fb)
{
    if (!fb) return;
    const uint8_t *rle_base = (const uint8_t *)(uintptr_t)0x0045A8B8u;
    const uint8_t *col_lut  = (const uint8_t *)(uintptr_t)0x0045A8D8u;

    const uint8_t *draw_rle = NULL;
    const uint8_t *erase_rle = NULL;
    int32_t row, min_row, switch_row;
    if (oy < ny || oy == -1) {
        row = ny + 6;
        min_row = (oy == -1) ? ny : oy;
        draw_rle = rle_base;
        switch_row = oy + 6;
    } else {
        row = oy + 6;
        min_row = ny;
        erase_rle = rle_base;
        switch_row = ny + 6;
        if (ny == oy) draw_rle = rle_base;
    }

    uint8_t *row_ptr = fb + row * 320;
    uint8_t *buf_a = (uint8_t *)G_PTR(0x004A4E98u);
    uint8_t *buf_b = (uint8_t *)G_PTR(0x004A4E9Cu);
    uint8_t *restore_src = buf_b;
    uint8_t *save_dst = buf_a;
    G_SET_PTR(0x004A4E98u, buf_b);
    G_SET_PTR(0x004A4E9Cu, buf_a);

    for (; row >= min_row; row--) {
        if (!erase_rle) {
            if (switch_row == row) erase_rle = rle_base;
        } else if (row < oy) {
            erase_rle = NULL;
        }
        if (erase_rle) {
            uint8_t xoff = *erase_rle++;
            while (xoff != 0xFFu) {
                row_ptr[ox + xoff] = *restore_src++;
                xoff = erase_rle[1];
                erase_rle += 2;
            }
        }
        if (!draw_rle) {
            if (switch_row == row) draw_rle = rle_base;
        } else if (row < ny) {
            draw_rle = NULL;
        }
        if (draw_rle) {
            uint8_t xoff = *draw_rle++;
            while (xoff != 0xFFu) {
                uint8_t *p = &row_ptr[nx + xoff];
                *save_dst++ = *p;
                *p = col_lut[*draw_rle];
                xoff = draw_rle[1];
                draw_rle += 2;
            }
        }
        row_ptr -= 320;
    }
}
AB_WRAP_V5(0x00404BB0u, HalInput_DrawSoftwareCursor, int32_t, int32_t, int32_t, int32_t, uint8_t *)

/* @phase P3 @va 0x0041ED20 HalInput_InitJoystick */
static void __cdecl reimpl_HalInput_InitJoystick(UINT_PTR joy_id, uint32_t cfg_va) {
    static fn_joy_get_dev_caps_a_t s_jcaps = NULL;
    if (!s_jcaps) s_jcaps = (fn_joy_get_dev_caps_a_t)shim_resolve("WINMM.dll", "joyGetDevCapsA", 0, NULL);

    G_U32(0x0049D5A4u) = (uint32_t)joy_id;
    memset((void *)(uintptr_t)0x0049D5B0u, 0, 0x194u);
    if ((int32_t)joy_id >= 0) {
        G_U32(0x0049D5A8u) = cfg_va;
        if (s_jcaps(joy_id, (LPJOYCAPSA)(uintptr_t)0x0049D5B0u, 0x194u) != 0) {
            G_U32(0x0049D5A4u) = 0xFFFFFFFFu;
        }
    }
}
AB_WRAP_V2(0x0041ED20u, HalInput_InitJoystick, UINT_PTR, uint32_t)

/* @phase P3 @va 0x0041EDA0 HalInput_PollJoystick */
static void __cdecl reimpl_HalInput_PollJoystick(void) {
    int use_sdl = (!g_host.deterministic && !g_host.replay_path[0]);
    uint32_t gp_bits = use_sdl ? host_gamepad_poll_bits() : 0u;
    uint32_t mouse_bits = 0u;
#ifdef SH_ENHANCED
    if (use_sdl) {
        uint32_t existing = G_U32(0x004734F0u) | gp_bits;
        mouse_bits = enh_input_poll_mouse_bits(existing);
    }
#endif
    int has_winmm = (G_I32(0x0049D5A4u) >= 0 && G_U32(0x0049D5A8u) != 0);
    if (has_winmm || (use_sdl && (host_gamepad_is_active() || mouse_bits != 0u || G_U32(0x00460354u) != 0u))) {
        uint32_t cur = gp_bits | mouse_bits;
        if (has_winmm && !host_gamepad_is_active()) {
            cur |= reimpl_HalInput_ReadJoystickBits(G_U32(0x0049D5A8u));
        }
        uint32_t prev = G_U32(0x00460354u);
        G_U32(0x00460350u) |= (~prev) & cur;
        G_U32(0x0046034Cu) |= (~cur) & prev;
        G_U32(0x00460354u) = cur;
    }
}
AB_WRAP_V0(0x0041EDA0u, HalInput_PollJoystick)

/* @phase P3 @va 0x0041EE00 HalInput_ReadJoystickBits */
static uint32_t __cdecl reimpl_HalInput_ReadJoystickBits(uint32_t cfg_va) {
    static fn_joy_get_pos_ex_t s_jpos = NULL;
    if (!s_jpos) s_jpos = (fn_joy_get_pos_ex_t)shim_resolve("WINMM.dll", "joyGetPosEx", 0, NULL);

    JOYINFOEX ji;
    memset(&ji, 0, sizeof(ji));
    ji.dwSize = sizeof(ji);
    ji.dwFlags = 0x83u;
    uint32_t bits = 0;
    if (s_jpos(G_U32(0x0049D5A4u), &ji) == 0) {
        bits = reimpl_HalInput_MapJoystickAxes(
            ji.dwXpos, G_I32(0x0049D5D8u), G_I32(0x0049D5D4u),
            ji.dwYpos, G_I32(0x0049D5E0u), G_I32(0x0049D5DCu));
        static const uint32_t k_btn_masks[7] = { 1u, 2u, 4u, 0x400u, 0x200u, 0x100u, 0x80u };
        const int8_t *cfg = (const int8_t *)(uintptr_t)cfg_va;
        for (int i = 0; i < 7; i++) {
            int8_t b = cfg[0x1F + i];
            if (b != 0 && (ji.dwButtons & (1u << ((uint32_t)(b - 1) & 0x1Fu))) != 0) {
                bits |= k_btn_masks[i];
            }
        }
    }
    return bits;
}
AB_WRAP_R1(0x0041EE00u, HalInput_ReadJoystickBits, uint32_t, uint32_t)

/* @phase P3 @va 0x0041EF40 HalInput_MapJoystickAxes */
static uint32_t __cdecl reimpl_HalInput_MapJoystickAxes(
    uint32_t x, int32_t xmax, int32_t xmin, uint32_t y, int32_t ymax, int32_t ymin)
{
    uint32_t bits = 0;
    uint32_t qx = (uint32_t)(xmax - xmin) >> 2;
    if (x < (uint32_t)xmin + qx) bits |= 0x10u;
    if (x > (uint32_t)xmax - qx) bits |= 0x08u;
    uint32_t qy = (uint32_t)(ymax - ymin) >> 2;
    if (y < (uint32_t)ymin + qy) bits |= 0x20u;
    if (y > (uint32_t)ymax - qy) bits |= 0x40u;
    return bits;
}
AB_WRAP_R6(0x0041EF40u, HalInput_MapJoystickAxes, uint32_t, uint32_t, int32_t, int32_t, uint32_t, int32_t, int32_t)

/* @phase P3 @va 0x00426FE0 HalInput_ConfigureMaskAndJoy */
static int32_t __cdecl reimpl_HalInput_ConfigureMaskAndJoy(uint32_t mask, uint32_t cfg_va) {
    G_U32(0x0049D3A8u) = mask;
    reimpl_HalInput_InitJoystick((UINT_PTR)G_U32(cfg_va + 0x1D4u), cfg_va + 0x23Cu);
    return 0;
}
AB_WRAP_R2(0x00426FE0u, HalInput_ConfigureMaskAndJoy, int32_t, uint32_t, uint32_t)

/* @phase P3 @va 0x00427010 HalInput_UpdateControls */
static uint32_t __cdecl reimpl_HalInput_UpdateControls(uint32_t prev_mask, char latch_edges) {
    (void)prev_mask;
    reimpl_HalInput_PollJoystick();
    uint32_t edge_mask = G_U32(0x0049D3A8u);
    if (latch_edges != 0) {
        uint32_t edges = G_U32(0x00460350u) | G_U32(0x004734C8u);
        G_U32(0x00460350u) = 0;
        G_U32(0x004734C8u) = 0;
        G_U32(0x004734ECu) = edges & edge_mask;
    }
    uint32_t held = ((G_U32(0x004734F0u) | G_U32(0x00460354u)) & ~edge_mask) | G_U32(0x004734D0u);
    uint32_t out = held | G_U32(0x004734ECu);
    if (latch_edges != 0) {
        uint32_t click = G_U32(0x004734CCu);
        G_U32(0x004734CCu) = 0;
        G_U32(0x004734D0u) = click;
    }
    G_U32(0x004734BCu) = out;
    return out;
}
AB_WRAP_R2(0x00427010u, HalInput_UpdateControls, uint32_t, uint32_t, char)

/* @phase P3 @va 0x00427090 HalInput_NopStub */
static void __cdecl reimpl_HalInput_NopStub(void) {}
AB_WRAP_V0(0x00427090u, HalInput_NopStub)

/* @phase P3 @va 0x004270A0 HalInput_FlushControls */
static void __cdecl reimpl_HalInput_FlushControls(void) {
    reimpl_HalInput_PollFrame();
    G_U32(0x004734B8u) = 0;
    G_U32(0x004734BCu) = 0;
    G_U32(0x004734D4u) = 0;
    G_U32(0x004734C8u) = 0;
    G_U32(0x004734C0u) = 0;
}
AB_WRAP_V0(0x004270A0u, HalInput_FlushControls)

/* =========================================================================
 * Raster_Upscale2x8to16bpp (1)
 * ========================================================================= */

/* @phase P3 @va 0x00438F0C Raster_Upscale2x8to16bpp */
static void __cdecl reimpl_Raster_Upscale2x8to16bpp(
    const uint8_t *src, uint16_t *dst, const uint16_t *lut64k, const uint8_t *blend_lut)
{
    if (blend_lut != NULL) {
        for (int y = 0; y < 239; y++) {
            const uint8_t *s = src;
            uint16_t *d = dst;
            for (int x = 0; x < 159; x++) {
                uint8_t p00 = s[0], p01 = s[1], p02 = s[2];
                uint8_t p10 = s[320], p11 = s[321], p12 = s[322];
                uint16_t k00 = (uint16_t)(((uint16_t)p00 << 8) | p00);
                uint16_t k01 = (uint16_t)(((uint16_t)p01 << 8) | p00);
                uint16_t k10 = (uint16_t)(((uint16_t)p10 << 8) | p00);
                uint16_t k11 = (uint16_t)(((uint16_t)blend_lut[((uint32_t)p11 << 8) | p10] << 8)
                                        | blend_lut[((uint32_t)p01 << 8) | p00]);
                d[0] = lut64k[k00];
                d[1] = lut64k[k01];
                d[640] = lut64k[k10];
                d[641] = lut64k[k11];

                uint16_t q00 = (uint16_t)(((uint16_t)p01 << 8) | p01);
                uint16_t q01 = (uint16_t)(((uint16_t)p02 << 8) | p01);
                uint16_t q10 = (uint16_t)(((uint16_t)p11 << 8) | p01);
                uint16_t q11 = (uint16_t)(((uint16_t)blend_lut[((uint32_t)p12 << 8) | p11] << 8)
                                        | blend_lut[((uint32_t)p02 << 8) | p01]);
                d[2] = lut64k[q00];
                d[3] = lut64k[q01];
                d[642] = lut64k[q10];
                d[643] = lut64k[q11];

                s += 2;
                d += 4;
            }
            src += 320;
            dst += 1280;
        }
    } else {
        for (int y = 0; y < 239; y++) {
            const uint8_t *s = src;
            uint16_t *d = dst;
            for (int x = 0; x < 159; x++) {
                uint8_t p00 = s[0], p01 = s[1], p02 = s[2];
                uint8_t p10 = s[320], p11 = s[321], p12 = s[322];
                d[0]   = lut64k[((uint16_t)p00 << 8) | p00];
                d[1]   = lut64k[((uint16_t)p01 << 8) | p00];
                d[640] = lut64k[((uint16_t)p10 << 8) | p00];
                d[641] = lut64k[((uint16_t)p11 << 8) | p00];

                d[2]   = lut64k[((uint16_t)p01 << 8) | p01];
                d[3]   = lut64k[((uint16_t)p02 << 8) | p01];
                d[642] = lut64k[((uint16_t)p11 << 8) | p01];
                d[643] = lut64k[((uint16_t)p12 << 8) | p01];

                s += 2;
                d += 4;
            }
            src += 320;
            dst += 1280;
        }
    }
}
AB_WRAP_V4(0x00438F0Cu, Raster_Upscale2x8to16bpp, const uint8_t *, uint16_t *, const uint16_t *, const uint8_t *)

void reimpl_register_hal_ddraw_input(void) {
    oracle_register_sim_timer_cb((void *)reimpl_HalInput_TimerCallback);

    AB_REG(0x00447610u, CRT_clock, 2);

    AB_REG(0x00403EE0u, HalDDraw_InitDeviceAndMode, 2);
    AB_REG(0x00404300u, HalDDraw_ClearAndPresent, 2);
    AB_REG(0x00404330u, HalDDraw_ColorFillSurface, 2);
    AB_REG(0x004043C0u, HalDDraw_LoadPaletteFile, 2);
    AB_REG(0x004044E0u, HalDDraw_SetPalette, 2);
    AB_REG(0x00404500u, HalDDraw_BltFast, 2);
    AB_REG(0x00404540u, HalDDraw_LockSurface, 2);
    AB_REG(0x004045C0u, HalDDraw_UnlockSurface, 2);
    AB_REG(0x004045E0u, HalDDraw_GetSurfacePtr, 2);
    AB_REG(0x00404610u, HalDDraw_BlitToBackBuffer, 2);
    AB_REG(0x00404700u, HalDDraw_BlitToPrimary, 2);
    AB_REG(0x00408E50u, Hal_PresentAndPollInput, 2);
    AB_REG(0x004166B0u, Hal_WaitFramePacing, 2);
    AB_REG(0x004170C0u, HalDDraw_InitScreenDesc, 2);
    AB_REG(0x004174B0u, HalDDraw_SetPaletteBrightness, 2);
    AB_REG(0x00417550u, HalDDraw_ApplyPaletteEntries, 2);
    AB_REG(0x00417690u, HalDDraw_Build16bppPaletteLut, 2);
    AB_REG(0x0041BE20u, HalDDraw_ClearIfActive, 2);
    AB_REG(0x0041BE30u, HalDDraw_FlipPrimary, 2);
    AB_REG(0x00429920u, HalDDraw_ReleaseClipper, 2);
    AB_REG(0x00432850u, HalDDraw_WaitVBlank, 2);

    AB_REG(0x00404810u, HalInput_TimerCallback, 2);
    AB_REG(0x00404750u, HalInput_Init, 2);
    AB_REG(0x00404800u, HalInput_Shutdown, 2);
    AB_REG(0x00404870u, HalInput_PollFrame, 2);
    AB_REG(0x004048A0u, HalInput_PumpMessages, 2);
    AB_REG(0x00404970u, HalInput_UpdateCursor, 2);
    AB_REG(0x00404B50u, HalInput_ResetCursorCenter, 2);
    AB_REG(0x00404BA0u, HalInput_DisableCursor, 2);
    AB_REG(0x00404BB0u, HalInput_DrawSoftwareCursor, 2);
    AB_REG(0x0041ED20u, HalInput_InitJoystick, 2);
    AB_REG(0x0041EDA0u, HalInput_PollJoystick, 2);
    AB_REG(0x0041EE00u, HalInput_ReadJoystickBits, 2);
    AB_REG(0x0041EF40u, HalInput_MapJoystickAxes, 1);
    AB_REG(0x00426FE0u, HalInput_ConfigureMaskAndJoy, 2);
    AB_REG(0x00427010u, HalInput_UpdateControls, 2);
    AB_REG(0x00427090u, HalInput_NopStub, 1);
    AB_REG(0x004270A0u, HalInput_FlushControls, 2);

    AB_REG(0x00438F0Cu, Raster_Upscale2x8to16bpp, 2);
}
