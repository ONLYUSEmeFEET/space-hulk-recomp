/*
 * hal_system_crt.c - Phase 3 Step 3.1A: CRT, DebugCheat, HalSystem, Mission preload,
 * and callback helpers (38 functions).
 *
 * Replaces non-LIFT_1TO1 runtime/system callees so standalone i686/x64 builds can
 * execute with zero guest .text. Verified against HULKW95.EXE via -VerifyAB.
 */
#include "host/ab_verify.h"
#include "host/low_alloc.h"
#include "host/shims.h"

#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef HANDLE  (__stdcall *fn_create_file_a_t)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef BOOL    (__stdcall *fn_qpc_t)(LARGE_INTEGER *);
typedef DWORD   (__stdcall *fn_gtc_t)(void);
typedef LSTATUS (__stdcall *fn_reg_del_t)(HKEY, LPCSTR);
typedef LSTATUS (__stdcall *fn_reg_set_t)(HKEY, LPCSTR, DWORD, DWORD, const BYTE *, DWORD);
typedef LSTATUS (__stdcall *fn_reg_qry_t)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);

typedef int (__cdecl *fn_bsearch_cmp_t)(const void *, const void *);
typedef void     (__cdecl *fn_void_t)(void);
typedef void     (__cdecl *fn_u32_t)(uint32_t a);
typedef void     (__cdecl *fn_i32_t)(int32_t a);
typedef void     (__cdecl *fn_str_t)(const char *s);
typedef void     (__cdecl *fn_ptr_ptr_t)(void *a, void *b);
typedef void     (__cdecl *fn_ptr_u32_t)(void *a, uint32_t b);
typedef void     (__cdecl *fn_u32_u32_t)(uint32_t a, uint32_t b);
typedef uint8_t  (__cdecl *fn_i32_i32_r_u8_t)(int32_t a, int32_t b);
typedef uint8_t  (__cdecl *fn_r_u8_t)(void);
typedef uint32_t (__cdecl *fn_u32_r_u32_t)(uint32_t a);
typedef uint32_t (__cdecl *fn_grid_flags_t)(void *tile, int32_t x, int32_t y);
typedef void    *(__cdecl *fn_grid_step_t)(void *tile, uint32_t dir);
typedef uint32_t (__cdecl *fn_grid_pass_t)(void *a, void *b);
typedef void     (__cdecl *fn_set_screen_t)(void *desc);
typedef int32_t  (__cdecl *fn_draw_cel_t)(void *cel, int32_t mode, uint32_t flags);
typedef void     (__cdecl *fn_cel_setpos_t)(void *cel, int32_t x, int32_t y);
typedef void    *(__cdecl *fn_font_alloc_t)(uint32_t a, uint32_t b, uint32_t c, uint32_t d);
typedef void    *(__cdecl *fn_font_clone_t)(void *src);
typedef void     (__cdecl *fn_font_setstr_t)(uint32_t *item, int8_t flag, const uint8_t *str);
typedef void     (__cdecl *fn_font_u32_t)(uint32_t item_va, uint32_t val);
typedef int32_t  (__cdecl *fn_run_menu_t)(uint32_t *, int32_t, int32_t, int32_t, uint32_t, uint32_t, uint32_t, int32_t, uint32_t *, fn_void_t, uint32_t, int8_t, int32_t);
typedef void     (__cdecl *fn_hud_rect_t)(int32_t *p, int32_t n);
typedef void     (__cdecl *fn_hud_draw_t)(int32_t a, int32_t b, void *c, uint32_t d, int32_t *e);
typedef void     (__cdecl *fn_squad_init_t)(uint32_t dst_va, uint8_t base_id);

#define CALL_DDRAW_FILL       ((fn_ptr_u32_t)SH_FN(0x00404330u))
#define CALL_DDRAW_BLIT       ((fn_ptr_ptr_t)SH_FN(0x00404500u))
#define CALL_DDRAW_LOCK       ((fn_ptr_ptr_t)SH_FN(0x00404540u))
#define CALL_DDRAW_UNLOCK     ((fn_ptr_ptr_t)SH_FN(0x004045C0u))
#define CALL_TGV_STOP         ((fn_void_t)SH_FN(0x00407950u))
#define CALL_RUN_MENU         ((fn_run_menu_t)SH_FN(0x00408020u))
#define CALL_TGV_SHUTDOWN     ((fn_void_t)SH_FN(0x00408A30u))
#define CALL_MUSIC_SHUTDOWN   ((fn_void_t)SH_FN(0x00409000u))
#define CALL_MUSIC_PLAY       ((fn_str_t)SH_FN(0x00409360u))
#define CALL_MUSIC_STOP       ((fn_void_t)SH_FN(0x004093A0u))
#define CALL_FONT_ALLOC       ((fn_font_alloc_t)SH_FN(0x004093F0u))
#define CALL_FONT_CLONE       ((fn_font_clone_t)SH_FN(0x004094A0u))
#define CALL_FONT_SETSTR      ((fn_font_setstr_t)SH_FN(0x004094F0u))
#define CALL_FONT_SETSTYLE    ((fn_font_u32_t)SH_FN(0x00409700u))
#define CALL_SFX_SHUTDOWN     ((fn_void_t)SH_FN(0x0040A470u))
#define CALL_NET_CHECK_LIST   ((fn_i32_i32_r_u8_t)SH_FN(0x00413A30u))
#define CALL_SQUAD_NAMES_INIT ((fn_squad_init_t)SH_FN(0x00413D90u))
#define CALL_BRIEF_START      ((fn_i32_t)SH_FN(0x00416830u))
#define CALL_BRIEF_TICK       ((fn_r_u8_t)SH_FN(0x00416850u))
#define CALL_TGV_STEP         ((fn_u32_r_u32_t)SH_FN(0x00417450u))
#define CALL_LZH_DECOMP       ((fn_u32_u32_t)SH_FN(0x00417F20u))
#define CALL_VOICE_SHUTDOWN   ((fn_void_t)SH_FN(0x0041AAE0u))
#define CALL_VOICE_TICK_CD    ((fn_void_t)SH_FN(0x0041ACD0u))
#define CALL_MISSION_POSTLOAD ((fn_void_t)SH_FN(0x0041BEF0u))
#define CALL_GRID_GETFLAGS    ((fn_grid_flags_t)SH_FN(0x0041C640u))
#define CALL_GRID_STEP        ((fn_grid_step_t)SH_FN(0x0041E200u))
#define CALL_HUD_DRAW_NUM     ((fn_hud_draw_t)SH_FN(0x0041F440u))
#define CALL_HUD_SET_RECT     ((fn_hud_rect_t)SH_FN(0x0041F7A0u))
#define CALL_INPUT_FLUSH      ((fn_void_t)SH_FN(0x00427090u))
#define CALL_LBM_DECODE       ((fn_ptr_ptr_t)SH_FN(0x00432960u))
#define CALL_MAP_POSTLOAD     ((fn_void_t)SH_FN(0x00432DB0u))
#define CALL_GRID_CAN_PASS    ((fn_grid_pass_t)SH_FN(0x004337B0u))
#define CALL_DRAW_CEL         ((fn_draw_cel_t)SH_FN(0x004338E0u))
#define CALL_CEL_SETPOS       ((fn_cel_setpos_t)SH_FN(0x00433A60u))
#define CALL_CEL_FLUSH        ((fn_void_t)SH_FN(0x00433B80u))
#define CALL_DRAW_MENU_BG     ((fn_i32_t)SH_FN(0x00433CF0u))
#define CALL_PAL_CLEAR        ((fn_void_t)SH_FN(0x00433E00u))
#define CALL_SCANNER_RESET_BR ((fn_void_t)SH_FN(0x004382B0u))
#define CALL_SET_SCREEN_DESC  ((fn_set_screen_t)SH_FN(0x00438540u))

/* =========================================================================
 * Callback helpers (7)
 * ========================================================================= */

/* @phase P3 @va 0x00401FC0 FastFile_BSearchCmp */
static int32_t __cdecl reimpl_FastFile_BSearchCmp(const void *a, const void *b) {
    return _stricmp((const char *)a + 4, (const char *)b + 4);
}
AB_WRAP_R2(0x00401FC0u, FastFile_BSearchCmp, int32_t, const void *, const void *)

/* @phase P3 @va 0x00403C80 Tact_MarkerCb_Passable */
static uint8_t __cdecl reimpl_Tact_MarkerCb_Passable(const uint32_t *mk) {
    uint32_t flags = CALL_GRID_GETFLAGS(
        (void *)(uintptr_t)mk[3], (int32_t)mk[1] >> 16, (int32_t)mk[2] >> 16);
    return (uint8_t)((flags & 0x400001u) == 0);
}
AB_WRAP_R1(0x00403C80u, Tact_MarkerCb_Passable, uint8_t, const uint32_t *)

/* @phase P3 @va 0x00403D10 Tact_MarkerCb_AlwaysTrue */
static uint8_t __cdecl reimpl_Tact_MarkerCb_AlwaysTrue(const uint32_t *mk) {
    (void)mk;
    return 1;
}
AB_WRAP_R1(0x00403D10u, Tact_MarkerCb_AlwaysTrue, uint8_t, const uint32_t *)

/* @phase P3 @va 0x00403D20 Tact_MarkerCb_FacingTile */
static uint8_t __cdecl reimpl_Tact_MarkerCb_FacingTile(uint32_t *mk) {
    uint32_t *tile = (uint32_t *)(uintptr_t)mk[3];
    if ((tile[0] & 0x400001u) != 0) return 0;

    int32_t fx = (int32_t)(mk[1] & 0xFFFFu) - 0x8000;
    int32_t fy = (int32_t)(mk[2] & 0xFFFFu) - 0x8000;
    uint32_t dir;
    if (fy < 0) {
        dir = 0x00u;
        if (fx < 0) {
            if (fy > fx) dir = 0xC0u;
        } else {
            if (-fx < fy) dir = 0x40u;
        }
    } else {
        dir = 0x80u;
        if (fx < 0) {
            if (-fx > fy) dir = 0xC0u;
        } else {
            if (fy < fx) dir = 0x40u;
        }
    }

    void *adj = CALL_GRID_STEP(tile, dir);
    if (CALL_GRID_CAN_PASS(tile, adj) == 0) return 0;
    mk[0] = (mk[0] & 0xFFFFFF3Fu) | dir;
    return 1;
}
AB_WRAP_R1(0x00403D20u, Tact_MarkerCb_FacingTile, uint8_t, uint32_t *)

/* @phase P3 @va 0x00413370 Frontend_MissionMenuTick */
static void __cdecl reimpl_Frontend_MissionMenuTick(void) {
    CALL_DDRAW_BLIT(G_PTR(0x0045F288u), G_PTR(0x0045F280u));
    CALL_DDRAW_FILL(G_PTR(0x0045F284u), 0);
    CALL_DRAW_MENU_BG(2);

    uint8_t fade_in = G_U8(0x004A2C8Cu);
    int32_t lvl = G_I32(0x00483EF0u);
    G_U8(0x004A4268u) = 1;

    if (fade_in != 0) {
        if (lvl < 7) lvl++;
        else fade_in = 0;
    }
    if (G_U8(0x004A2CFAu) != 0) {
        if (lvl != 0) lvl--;
        else G_U8(0x004A2CFAu) = 0;
    }
    if (G_U8(0x004A2CF0u) != 0) {
        int32_t a = G_I32(0x00483E9Cu);
        if (a < 5) G_I32(0x00483E9Cu) = a + 1;
        int32_t b = G_I32(0x00483F0Cu);
        if (b < 7) G_I32(0x00483F0Cu) = b + 1;
        else G_U8(0x004A2CF0u) = 0;
    }
    G_U8(0x004A2C8Cu) = fade_in;
    G_I32(0x00483EF0u) = lvl;

    if (G_U8(0x004A2D40u) != 0) {
        int32_t sel = G_I32(0x0049E7D8u);
        if (sel >= 0) {
            uint32_t midx = ((const uint32_t *)(uintptr_t)0x004A2C60u)[sel];
            if (midx == G_U32(0x004A3E00u)) {
                if (fade_in == 0 && lvl < 7) {
                    G_U8(0x004A2C8Cu) = 1;
                    G_U8(0x004A2CFAu) = 0;
                }
            } else {
                if (lvl != 0) {
                    G_U8(0x004A2C8Cu) = 0;
                    G_U8(0x004A2CFAu) = 1;
                } else if (midx != G_U32(0x004A3E08u)) {
                    G_U32(0x004A3E08u) = midx;
                    SetEvent((HANDLE)G_PTR(0x004A3E0Cu));
                }
            }
        } else if (lvl != 0) {
            G_U8(0x004A2CFAu) = 1;
        }
    }

    if (G_U32(0x004A2D20u) == 0x0Eu) {
        if (CALL_NET_CHECK_LIST(1, 0x31) == 0) {
            G_I32(0x0049E7D8u) = -3;
        }
    }
}
AB_WRAP_V0(0x00413370u, Frontend_MissionMenuTick)

/* @phase P3 @va 0x00413C50 Frontend_BriefingTick */
static void __cdecl reimpl_Frontend_BriefingTick(void) {
    G_U8(0x004A4268u) = 0;
    CALL_VOICE_TICK_CD();
    CALL_DDRAW_BLIT(G_PTR(0x0045F288u), G_PTR(0x0045F280u));
    CALL_DDRAW_FILL(G_PTR(0x0045F284u), 0);
    CALL_DRAW_MENU_BG(2);

    int32_t st = G_I32(0x004A2D18u);
    if (st == 0) {
        if (G_I32(0x00483F0Cu) < 7) G_I32(0x00483F0Cu) += 1;
        if (G_I32(0x00483E9Cu) < 5) G_I32(0x00483E9Cu) += 1;
        uint32_t midx = G_U32(0x004A2D14u);
        int32_t lvl = G_I32(0x00483EF0u);
        if (G_U32(0x004A3E00u) == midx) {
            if (lvl < 7) {
                G_I32(0x00483EF0u) = lvl + 1;
                return;
            }
            G_I32(0x004A2D18u) = 1;
            CALL_BRIEF_START(6);
            return;
        }
        if (lvl != 0) {
            G_I32(0x00483EF0u) = lvl - 1;
            return;
        }
        if (G_U32(0x004A3E08u) != midx) {
            G_U32(0x004A3E08u) = midx;
            SetEvent((HANDLE)G_PTR(0x004A3E0Cu));
        }
    } else if (st == 1) {
        if (CALL_BRIEF_TICK() == 0) {
            G_I32(0x004A2D18u) = 2;
            CALL_SCANNER_RESET_BR();
            if (G_U8(0x0045B32Cu) == 0) {
                CALL_MUSIC_PLAY((const char *)(uintptr_t)0x0045D34Cu);
            }
        }
    }
}
AB_WRAP_V0(0x00413C50u, Frontend_BriefingTick)

/* @phase P3 @va 0x0041A3E0 Campaign_MenuBgTick */
static void __cdecl reimpl_Campaign_MenuBgTick(void) {
    CALL_TGV_STEP(0x004A30E0u);
    void *src = (G_U32(0x004A3118u) == G_U32(0x004A2714u))
                    ? G_PTR(0x0045F288u) : G_PTR(0x0045F284u);
    CALL_DDRAW_BLIT(src, G_PTR(0x0045F280u));
}
AB_WRAP_V0(0x0041A3E0u, Campaign_MenuBgTick)

/* =========================================================================
 * HalSystem + Mission Preload (15)
 * ========================================================================= */

/* @phase P3 @va 0x004053D0 HalSys_RegDeleteValue */
static int32_t __cdecl reimpl_HalSys_RegDeleteValue(LPCSTR name) {
    static fn_reg_del_t s_del = NULL;
    if (!s_del) s_del = (fn_reg_del_t)shim_resolve("ADVAPI32.dll", "RegDeleteValueA", 0, NULL);
    return (s_del((HKEY)G_PTR(0x0045F298u), name) == 0) ? -1 : 0;
}
AB_WRAP_R1(0x004053D0u, HalSys_RegDeleteValue, int32_t, LPCSTR)

/* @phase P3 @va 0x004053F0 HalSys_RegCreateZeroValue */
static int32_t __cdecl reimpl_HalSys_RegCreateZeroValue(LPCSTR name, DWORD size) {
    static fn_reg_set_t s_set = NULL;
    if (!s_set) s_set = (fn_reg_set_t)shim_resolve("ADVAPI32.dll", "RegSetValueExA", 0, NULL);
    BYTE zeros[2048];
    memset(zeros, 0, sizeof(zeros));
    DWORD n = (size < sizeof(zeros)) ? size : (DWORD)sizeof(zeros);
    return (s_set((HKEY)G_PTR(0x0045F298u), name, 0, REG_BINARY, zeros, n) == 0) ? 0 : -1;
}
AB_WRAP_R2(0x004053F0u, HalSys_RegCreateZeroValue, int32_t, LPCSTR, DWORD)

/* @phase P3 @va 0x00405440 HalSys_RegReadBinary */
static int32_t __cdecl reimpl_HalSys_RegReadBinary(LPBYTE dst, LPCSTR name) {
    static fn_reg_qry_t s_qry = NULL;
    if (!s_qry) s_qry = (fn_reg_qry_t)shim_resolve("ADVAPI32.dll", "RegQueryValueExA", 0, NULL);
    DWORD sz = 0x1000u;
    return (s_qry((HKEY)G_PTR(0x0045F298u), name, NULL, NULL, dst, &sz) == 0) ? 0 : -1;
}
AB_WRAP_R2(0x00405440u, HalSys_RegReadBinary, int32_t, LPBYTE, LPCSTR)

/* @phase P3 @va 0x00405470 HalSys_RegWriteBinary */
static int32_t __cdecl reimpl_HalSys_RegWriteBinary(const BYTE *src, LPCSTR name, DWORD size) {
    static fn_reg_set_t s_set = NULL;
    if (!s_set) s_set = (fn_reg_set_t)shim_resolve("ADVAPI32.dll", "RegSetValueExA", 0, NULL);
    return (s_set((HKEY)G_PTR(0x0045F298u), name, 0, REG_BINARY, src, size) == 0) ? 0 : -1;
}
AB_WRAP_R3(0x00405470u, HalSys_RegWriteBinary, int32_t, const BYTE *, LPCSTR, DWORD)

/* @phase P3 @va 0x0040C010 Mission_PreloadThreadProc */
static DWORD WINAPI reimpl_Mission_PreloadThreadProc(LPVOID param) {
    (void)param;
    HANDLE ev = CreateEventA(NULL, FALSE, FALSE, NULL);
    G_SET_PTR(0x004A3E0Cu, ev);
    for (;;) {
        WaitForSingleObject(ev, INFINITE);
        uint32_t midx = G_U32(0x004A3E08u);
        G_U32(0x004A3E14u) = midx;
        G_U32(0x004A3E00u) = 0;
        uint32_t src_va = ((const uint32_t *)(uintptr_t)0x0049E7E0u)[midx] + 8u;
        CALL_LZH_DECOMP(src_va, 0x00460500u);
        CALL_MISSION_POSTLOAD();
        CALL_MAP_POSTLOAD();
        CALL_PAL_CLEAR();
        CALL_SCANNER_RESET_BR();
        uint32_t m = G_U32(0x004A3E14u);
        CALL_SQUAD_NAMES_INIT(0x00472008u, ((const uint8_t *)(uintptr_t)0x0045F980u)[m]);
        m = G_U32(0x004A3E14u);
        CALL_SQUAD_NAMES_INIT(0x004723A0u, ((const uint8_t *)(uintptr_t)0x0045F9C8u)[m]);
        G_U32(0x004A3E00u) = G_U32(0x004A3E14u);
        G_U32(0x004A3E14u) = 0;
    }
    return 0;
}

/* @phase P3 @va 0x0040BF90 Mission_StartPreloadThread */
static int32_t __cdecl reimpl_Mission_StartPreloadThread(void) {
    G_U32(0x004A3E00u) = 0;
    HANDLE h = CreateThread(NULL, 0x100000u, reimpl_Mission_PreloadThreadProc, NULL,
                            STACK_SIZE_PARAM_IS_A_RESERVATION, (LPDWORD)(uintptr_t)0x004A3E10u);
    G_SET_PTR(0x004A3E04u, h);
    SetThreadPriority(h, THREAD_PRIORITY_LOWEST);
    return 0;
}
AB_WRAP_R0(0x0040BF90u, Mission_StartPreloadThread, int32_t)

/* @phase P3 @va 0x0040BFD0 Mission_StopPreloadThread */
static void __cdecl reimpl_Mission_StopPreloadThread(void) {
    HANDLE h = (HANDLE)G_PTR(0x004A3E04u);
    if (!h) return;
    TerminateThread(h, 0);
    DWORD code = STILL_ACTIVE;
    do {
        GetExitCodeThread(h, &code);
    } while (code == STILL_ACTIVE);
}
AB_WRAP_V0(0x0040BFD0u, Mission_StopPreloadThread)

/* @phase P3 @va 0x0040F140 Game_Shutdown */
static void __cdecl reimpl_Game_Shutdown(void) {
    if (G_U32(0x004A3D78u) != 0) {
        UnmapViewOfFile(G_PTR(0x004A2E38u));
    }
    CALL_MUSIC_STOP();
    CALL_SFX_SHUTDOWN();
    CALL_VOICE_SHUTDOWN();
    reimpl_Mission_StopPreloadThread();
    CALL_TGV_STOP();
    while (G_U8(0x0045B32Cu) != 0) {
        typedef VOID (WINAPI *fn_sleep_t)(DWORD);
        static fn_sleep_t s_sleep = NULL;
        if (!s_sleep) s_sleep = (fn_sleep_t)shim_resolve("KERNEL32.dll", "Sleep", 0, NULL);
        s_sleep(1);
    }
    CALL_MUSIC_SHUTDOWN();
    CALL_TGV_SHUTDOWN();
}
AB_WRAP_V0(0x0040F140u, Game_Shutdown)

/* @phase P3 @va 0x00416760 Hal_GetTimeMs */
static DWORD __cdecl reimpl_Hal_GetTimeMs(void) {
    static fn_qpc_t s_qpc = NULL;
    static fn_gtc_t s_gtc = NULL;
    if (!s_qpc) {
        s_qpc = (fn_qpc_t)shim_resolve("KERNEL32.dll", "QueryPerformanceCounter", 0, NULL);
        s_gtc = (fn_gtc_t)shim_resolve("KERNEL32.dll", "GetTickCount", 0, NULL);
    }
    if (G_U8(0x004A281Du) != 0) {
        LARGE_INTEGER now;
        s_qpc(&now);
        int64_t base = (int64_t)(((uint64_t)G_U32(0x004A2844u) << 32) | (uint64_t)G_U32(0x004A2840u));
        int64_t diff = now.QuadPart - base;
        int64_t freq = (int64_t)(uint64_t)G_U32(0x004A27F0u);
        return (DWORD)((diff << 8) / freq);
    }
    return s_gtc();
}
AB_WRAP_R0(0x00416760u, Hal_GetTimeMs, DWORD)

/* @phase P3 @va 0x00419880 Hal_PumpMessages */
static void __cdecl reimpl_Hal_PumpMessages(void) {
    MSG msg;
    while (G_U8(0x0045F29Cu) == 0 &&
           (G_I32(0x0049EB88u) == 0 || PeekMessageA(&msg, NULL, 0, 0, PM_NOREMOVE) != 0)) {
        if (GetMessageA(&msg, NULL, 0, 0) == 0) {
            G_U8(0x0045F29Cu) = 1;
        } else {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }
}
AB_WRAP_V0(0x00419880u, Hal_PumpMessages)

/* @phase P3 @va 0x004299E0 Hal_MemAllocTracked */
static void * __cdecl reimpl_Hal_MemAllocTracked(size_t size, uint32_t flags) {
    void *p = sh_low_malloc(size ? size : 1u);
    if (!p) return NULL;

    uint32_t bucket = flags & 0xC0000000u;
    if (bucket == 0x40000000u) G_U32(0x00477D08u) += (uint32_t)size;
    else if (bucket == 0x80000000u) G_U32(0x00477D04u) += (uint32_t)size;
    else if (bucket == 0xC0000000u) G_U32(0x00477D00u) += (uint32_t)size;

    uint32_t *base = (uint32_t *)G_PTR(0x0049C0B0u);
    uint32_t *top  = (uint32_t *)G_PTR(0x0049C4ECu);
    uint32_t *lim  = (uint32_t *)G_PTR(0x0049CA1Cu);

    if (G_U32(0x0049C60Cu) != 0 && base != NULL && top != NULL) {
        uint32_t *cur = top;
        while (cur - 3 >= base) {
            cur -= 3;
            if (cur[0] == 0) {
                cur[0] = (uint32_t)(uintptr_t)p;
                cur[1] = (uint32_t)size;
                cur[2] = flags;
                G_U32(0x0049C60Cu) -= 1u;
                return p;
            }
        }
    }
    if (top != NULL && top < lim) {
        top[0] = (uint32_t)(uintptr_t)p;
        top[1] = (uint32_t)size;
        top[2] = flags;
        G_SET_PTR(0x0049C4ECu, top + 3);
    }
    return p;
}
AB_WRAP_R2(0x004299E0u, Hal_MemAllocTracked, void *, size_t, uint32_t)

/* @phase P3 @va 0x00429B00 Hal_MemFreeTracked */
static void __cdecl reimpl_Hal_MemFreeTracked(void *p) {
    uint32_t p_va = (uint32_t)(uintptr_t)p;
    sh_low_free(p);
    uint32_t *base = (uint32_t *)G_PTR(0x0049C0B0u);
    uint32_t *top  = (uint32_t *)G_PTR(0x0049C4ECu);
    if (!base || !top) return;

    uint32_t *cur = top;
    while (cur - 3 >= base) {
        cur -= 3;
        if (cur[0] == p_va) {
            if (cur + 3 == top) {
                G_SET_PTR(0x0049C4ECu, cur);
                while (cur - 3 >= base && cur[-3] == 0) {
                    cur -= 3;
                    G_SET_PTR(0x0049C4ECu, cur);
                    G_U32(0x0049C60Cu) -= 1u;
                }
            } else {
                cur[0] = 0;
                G_U32(0x0049C60Cu) += 1u;
            }
            return;
        }
    }
}
AB_WRAP_V1(0x00429B00u, Hal_MemFreeTracked, void *)

/* @phase P3 @va 0x00429940 Hal_MemFreeWrapper */
static void __cdecl reimpl_Hal_MemFreeWrapper(void *p) {
    reimpl_Hal_MemFreeTracked(p);
}
AB_WRAP_V1(0x00429940u, Hal_MemFreeWrapper, void *)

/* @phase P3 @va 0x004299D0 Hal_SystemNopStub */
static void __cdecl reimpl_Hal_SystemNopStub(uint32_t unused) {
    (void)unused;
}
AB_WRAP_V1(0x004299D0u, Hal_SystemNopStub, uint32_t)

/* @phase P3 @va 0x00432880 Hal_GetFixedRngSeed */
static uint32_t __cdecl reimpl_Hal_GetFixedRngSeed(void) {
    return 0x00125295u;
}
AB_WRAP_R0(0x00432880u, Hal_GetFixedRngSeed, uint32_t)

/* =========================================================================
 * DebugCheat (9)
 * ========================================================================= */

/* @phase P3 @va 0x004101E0 CheatMenu_SetRowLabel */
static void __cdecl reimpl_CheatMenu_SetRowLabel(
    const uint8_t *lbl, const uint8_t *val, int32_t idx, uint32_t *slots, int32_t cel_lbl, int32_t cel_val)
{
    uint32_t *slot = slots + idx;
    if (*slot == 0) {
        if (idx == 0) *slot = (uint32_t)(uintptr_t)CALL_FONT_ALLOC(G_U32(0x004A3434u), 0, 0x118u, 0x1Au);
        else *slot = (uint32_t)(uintptr_t)CALL_FONT_CLONE((void *)(uintptr_t)slots[0]);
    }
    uint32_t box_va = *slot;
    if (G_I32(0x0045C9D4u) == 0) {
        CALL_FONT_SETSTYLE(box_va, 0);
        CALL_FONT_SETSTR((uint32_t *)(uintptr_t)box_va, 1, lbl);
        *(uint32_t *)(uintptr_t)(box_va + 4u) = 0;
        CALL_FONT_SETSTYLE(box_va, 1);
        CALL_FONT_SETSTR((uint32_t *)(uintptr_t)box_va, 0, val);
        *(uint32_t *)(uintptr_t)(box_va + 4u) = 0;
        return;
    }
    CALL_FONT_SETSTR((uint32_t *)(uintptr_t)box_va, 1, (const uint8_t *)(uintptr_t)0x0045CF6Cu);
    *(uint32_t *)(uintptr_t)(box_va + 4u) = 0;
    const uint32_t *cels = (const uint32_t *)(uintptr_t)0x004A3440u;
    int32_t *c1 = (int32_t *)(uintptr_t)cels[cel_lbl];
    *(uint32_t *)(uintptr_t)(*(const uint32_t *)(uintptr_t)box_va + 0x54u) = (uint32_t)(uintptr_t)c1;
    CALL_CEL_SETPOS(c1, 0x14, 0);
    int32_t *c2 = (int32_t *)(uintptr_t)cels[cel_val];
    c1[0x15] = (int32_t)(uintptr_t)c2;
    CALL_CEL_SETPOS(c2, 300 - c2[0x0E], 0);
    c2[0x15] = 0;
}
AB_WRAP_V6(0x004101E0u, CheatMenu_SetRowLabel, const uint8_t *, const uint8_t *, int32_t, uint32_t *, int32_t, int32_t)

/* @phase P3 @va 0x0040FD40 CheatMenu_Run */
static uint32_t __cdecl reimpl_CheatMenu_Run(uint32_t mask) {
    static const uint32_t k_lbl_vas[9] = {
        0x0045CF58u, 0x0045CF40u, 0x0045CF2Cu, 0x0045CF18u,
        0x0045CF08u, 0x0045CEF0u, 0x0045CEE0u, 0x0045CEC8u, 0x0045CEBCu
    };
    static const int32_t k_cel_ids[9] = { 0x7C, 0x7D, 0x7E, 0x7F, 0x80, 0x81, 0x82, 0x83, 0x84 };
    static const uint32_t k_bits[9]   = { 2, 4, 1, 8, 0x10, 0x80, 0x40, 0x100, 0x200 };

    uint32_t ddsd[27];
    CALL_INPUT_FLUSH();
    CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
    CALL_LBM_DECODE(G_PTR(0x004A30BCu), (void *)(uintptr_t)ddsd[9]);
    G_U32(0x0049CA20u) = ddsd[9];
    CALL_SET_SCREEN_DESC((void *)(uintptr_t)0x0049CA20u);
    uint32_t *copy_box = (uint32_t *)G_PTR(0x004A30C4u);
    uint32_t *c0 = (uint32_t *)(uintptr_t)copy_box[0];
    CALL_DRAW_CEL(c0, 2, 0);
    CALL_DRAW_CEL((void *)(uintptr_t)c0[0x15], 2, 0);
    CALL_CEL_FLUSH();
    CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
    CALL_DDRAW_LOCK(G_PTR(0x0045F27Cu), ddsd);
    G_U32(0x0049CA20u) = ddsd[9];
    CALL_SET_SCREEN_DESC((void *)(uintptr_t)0x0049CA20u);
    CALL_DDRAW_UNLOCK(G_PTR(0x0045F27Cu), ddsd);

    uint32_t *slots = (uint32_t *)(uintptr_t)0x0045CC78u;
    for (int i = 0; i < 9; i++) {
        const uint8_t *val;
        int32_t vcel;
        if ((k_bits[i] & 0x200u) != 0) {
            int32_t cm = G_I32(0x0045D6BCu);
            if (cm == 0) { val = (const uint8_t *)(uintptr_t)0x0045CEACu; vcel = 0x85; }
            else { val = (const uint8_t *)(uintptr_t)(0x0045F788u + (uint32_t)cm * 0x18u); vcel = cm + 0x46; }
        } else if ((k_bits[i] & mask) != 0) {
            val = (const uint8_t *)(uintptr_t)0x0045CEA8u; vcel = 0x86;
        } else {
            val = (const uint8_t *)(uintptr_t)0x0045CEACu; vcel = 0x85;
        }
        reimpl_CheatMenu_SetRowLabel((const uint8_t *)(uintptr_t)k_lbl_vas[i], val, i, slots, k_cel_ids[i], vcel);
    }

    int32_t sel = 0;
    for (;;) {
        sel = CALL_RUN_MENU(slots, 9, 0, 0, 0, 0x0045FDF0u, 0x0045FDB0u, 0, NULL, NULL, 0, 0, sel);
        if (sel < 0) return mask;
        uint32_t bit = k_bits[sel];
        const uint8_t *val;
        int32_t vcel;
        if ((bit & 0x200u) == 0) {
            mask ^= bit;
            if ((mask & bit) != 0) { val = (const uint8_t *)(uintptr_t)0x0045CEA8u; vcel = 0x86; }
            else { val = (const uint8_t *)(uintptr_t)0x0045CEACu; vcel = 0x85; }
        } else {
            int32_t cm = G_I32(0x0045D6BCu) + 1;
            if (cm < 0x15) { mask |= bit; }
            else { mask &= ~bit; cm = 0; }
            G_I32(0x0045D6BCu) = cm;
            if (cm == 0) { val = (const uint8_t *)(uintptr_t)0x0045CEACu; vcel = 0x85; }
            else { val = (const uint8_t *)(uintptr_t)(0x0045F788u + (uint32_t)cm * 0x18u); vcel = cm + 0x46; }
        }
        reimpl_CheatMenu_SetRowLabel((const uint8_t *)(uintptr_t)k_lbl_vas[sel], val, sel, slots, k_cel_ids[sel], vcel);
    }
}
AB_WRAP_R1(0x0040FD40u, CheatMenu_Run, uint32_t, uint32_t)

/* @phase P3 @va 0x004153E0 Debug_DrawPerfAndCheatHUD */
static void __cdecl reimpl_Debug_DrawPerfAndCheatHUD(void) {
    if (G_I32(0x004A2848u) != 0) {
        uint32_t surf = ((const uint32_t *)(uintptr_t)0x004A2E08u)[G_I32(0x004A2DE4u)];
        int32_t *rect = (int32_t *)(uintptr_t)0x004604D8u;
        G_U32(0x0049D594u) = 0x004A4F40u;
        CALL_HUD_SET_RECT(rect, 7);
        CALL_HUD_DRAW_NUM(0, 0, (void *)(uintptr_t)0x0045D6E8u, surf, rect);
        G_U32(0x0049D594u) = 0x0049D440u;
        CALL_HUD_DRAW_NUM(0, 0, (void *)(uintptr_t)0x0045D6F0u, surf, rect);
        G_U32(0x0049D594u) = 0x0049DB7Cu;
        CALL_HUD_DRAW_NUM(0, 0, (void *)(uintptr_t)0x0045D6F8u, surf, rect);
    }
    G_U32(0x004A4F40u) = 0;
    G_U32(0x0049DB7Cu) = 0;
}
AB_WRAP_V0(0x004153E0u, Debug_DrawPerfAndCheatHUD)

/* @phase P3 @va 0x00419D80 Debug_PrintfStub */
static void __cdecl reimpl_Debug_PrintfStub(void) {}
AB_WRAP_V0(0x00419D80u, Debug_PrintfStub)

/* @phase P3 @va 0x00432AA0 Debug_NoOpStub_WallInit */
static void __cdecl reimpl_Debug_NoOpStub_WallInit(void) {}
AB_WRAP_V0(0x00432AA0u, Debug_NoOpStub_WallInit)

/* @phase P3 @va 0x00432B10 Debug_NoOpStub_PolyOverflow */
static void __cdecl reimpl_Debug_NoOpStub_PolyOverflow(void) {}
AB_WRAP_V0(0x00432B10u, Debug_NoOpStub_PolyOverflow)

/* @phase P3 @va 0x00432B20 Debug_NoOpStub_DrawMainView */
static uint32_t __cdecl reimpl_Debug_NoOpStub_DrawMainView(void) { return 0; }
AB_WRAP_R0(0x00432B20u, Debug_NoOpStub_DrawMainView, uint32_t)

/* @phase P3 @va 0x00432D70 Debug_NoOpStub_Frontend1 */
static uint32_t __cdecl reimpl_Debug_NoOpStub_Frontend1(void) { return 0; }
AB_WRAP_R0(0x00432D70u, Debug_NoOpStub_Frontend1, uint32_t)

/* @phase P3 @va 0x00432D80 Debug_NoOpStub_Frontend2 */
static uint32_t __cdecl reimpl_Debug_NoOpStub_Frontend2(void) { return 0; }
AB_WRAP_R0(0x00432D80u, Debug_NoOpStub_Frontend2, uint32_t)

/* =========================================================================
 * CRT Replacements (9)
 * ========================================================================= */

uint32_t g_reimpl_crt_holdrand = 1u;

/* @phase P3 @va 0x00447FD0 CRT_srand */
static void __cdecl reimpl_CRT_srand(uint32_t seed) {
    g_reimpl_crt_holdrand = seed;
}
AB_WRAP_V1(0x00447FD0u, CRT_srand, uint32_t)

/* @phase P3 @va 0x00447FF0 CRT_rand */
static int32_t __cdecl reimpl_CRT_rand(void) {
    g_reimpl_crt_holdrand = g_reimpl_crt_holdrand * 214013u + 2531011u;
    return (int32_t)((g_reimpl_crt_holdrand >> 16) & 0x7FFFu);
}
AB_WRAP_R0(0x00447FF0u, CRT_rand, int32_t)

/* @phase P3 @va 0x004474F0 CRT_bsearch */
static void * __cdecl reimpl_CRT_bsearch(
    const void *key, const void *base, size_t num, size_t width, fn_bsearch_cmp_t cmp)
{
    return bsearch(key, base, num, width, cmp);
}
AB_WRAP_R5(0x004474F0u, CRT_bsearch, void *, const void *, const void *, size_t, size_t, fn_bsearch_cmp_t)

/* @phase P3 @va 0x00447260 CRT_exit */
static void __cdecl reimpl_CRT_exit(int32_t code) {
    typedef VOID (WINAPI *fn_exit_proc_t)(UINT);
    static fn_exit_proc_t s_exit = NULL;
    if (!s_exit) s_exit = (fn_exit_proc_t)shim_resolve("KERNEL32.dll", "ExitProcess", 0, NULL);
    s_exit((UINT)code);
}
AB_WRAP_V1(0x00447260u, CRT_exit, int32_t)

/* Low-level POSIX fd table backed by shimmed CreateFileA so HULKDATA\ path rewriting works.
 * Guarded by a critical section because main, TGV reader, and audio threads share it. */
#define MAX_SH_FDS 64
static HANDLE           s_fds[MAX_SH_FDS];
static CRITICAL_SECTION s_fd_cs;
static volatile LONG    s_fd_cs_init;

static void fd_lock(void) {
    if (InterlockedCompareExchange(&s_fd_cs_init, 1, 0) == 0) {
        InitializeCriticalSection(&s_fd_cs);
        InterlockedExchange(&s_fd_cs_init, 2);
    }
    while (s_fd_cs_init != 2) { SwitchToThread(); }
    EnterCriticalSection(&s_fd_cs);
}
static void fd_unlock(void) { LeaveCriticalSection(&s_fd_cs); }

/* @phase P3 @va 0x00457080 CRT_open */
static int32_t __cdecl reimpl_CRT_open(const char *path, int32_t oflag, int32_t pmode) {
    (void)pmode;
    static fn_create_file_a_t s_create = NULL;
    if (!s_create) s_create = (fn_create_file_a_t)shim_resolve("KERNEL32.dll", "CreateFileA", 0, NULL);

    DWORD access = GENERIC_READ;
    DWORD disp = OPEN_EXISTING;
    if ((oflag & 3) == 1) access = GENERIC_WRITE;
    else if ((oflag & 3) == 2) access = GENERIC_READ | GENERIC_WRITE;
    if ((oflag & 0x0100) != 0) disp = ((oflag & 0x0200) != 0) ? CREATE_ALWAYS : OPEN_ALWAYS;

    HANDLE h = s_create(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, disp, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE || h == NULL) return -1;

    fd_lock();
    for (int32_t i = 3; i < MAX_SH_FDS; i++) {
        if (s_fds[i] == NULL) {
            s_fds[i] = h;
            fd_unlock();
            return i;
        }
    }
    fd_unlock();
    CloseHandle(h);
    return -1;
}
AB_WRAP_R3(0x00457080u, CRT_open, int32_t, const char *, int32_t, int32_t)

/* @phase P3 @va 0x00455F30 CRT_close */
static int32_t __cdecl reimpl_CRT_close(int32_t fd) {
    fd_lock();
    if (fd < 3 || fd >= MAX_SH_FDS || s_fds[fd] == NULL) { fd_unlock(); return -1; }
    HANDLE h = s_fds[fd];
    s_fds[fd] = NULL;
    fd_unlock();
    CloseHandle(h);
    return 0;
}
AB_WRAP_R1(0x00455F30u, CRT_close, int32_t, int32_t)

/* @phase P3 @va 0x00451E40 CRT_lseek */
static int32_t __cdecl reimpl_CRT_lseek(int32_t fd, int32_t off, int32_t origin) {
    fd_lock();
    HANDLE h = (fd >= 3 && fd < MAX_SH_FDS) ? s_fds[fd] : NULL;
    fd_unlock();
    if (h == NULL) return -1;
    DWORD method = (origin == 1) ? FILE_CURRENT : (origin == 2) ? FILE_END : FILE_BEGIN;
    DWORD pos = SetFilePointer(h, off, NULL, method);
    return (pos == INVALID_SET_FILE_POINTER) ? -1 : (int32_t)pos;
}
AB_WRAP_R3(0x00451E40u, CRT_lseek, int32_t, int32_t, int32_t, int32_t)

/* @phase P3 @va 0x00457710 CRT_read */
static int32_t __cdecl reimpl_CRT_read(int32_t fd, void *buf, uint32_t count) {
    fd_lock();
    HANDLE h = (fd >= 3 && fd < MAX_SH_FDS) ? s_fds[fd] : NULL;
    fd_unlock();
    if (h == NULL) return -1;
    DWORD nread = 0;
    if (!ReadFile(h, buf, count, &nread, NULL)) return -1;
    return (int32_t)nread;
}
AB_WRAP_R3(0x00457710u, CRT_read, int32_t, int32_t, void *, uint32_t)

/* @phase P3 @va 0x00451A70 CRT_write */
static int32_t __cdecl reimpl_CRT_write(int32_t fd, const void *buf, uint32_t count) {
    fd_lock();
    HANDLE h = (fd >= 3 && fd < MAX_SH_FDS) ? s_fds[fd] : NULL;
    fd_unlock();
    if (h == NULL) return -1;
    DWORD nwritten = 0;
    if (!WriteFile(h, buf, count, &nwritten, NULL)) return -1;
    return (int32_t)nwritten;
}
AB_WRAP_R3(0x00451A70u, CRT_write, int32_t, int32_t, const void *, uint32_t)

void reimpl_register_hal_system_crt(void) {
    AB_REG(0x00401FC0u, FastFile_BSearchCmp, 1);
    AB_REG(0x00403C80u, Tact_MarkerCb_Passable, 2);
    AB_REG(0x00403D10u, Tact_MarkerCb_AlwaysTrue, 1);
    AB_REG(0x00403D20u, Tact_MarkerCb_FacingTile, 2);
    AB_REG(0x00413370u, Frontend_MissionMenuTick, 2);
    AB_REG(0x00413C50u, Frontend_BriefingTick, 2);
    AB_REG(0x0041A3E0u, Campaign_MenuBgTick, 2);

    AB_REG(0x004053D0u, HalSys_RegDeleteValue, 2);
    AB_REG(0x004053F0u, HalSys_RegCreateZeroValue, 2);
    AB_REG(0x00405440u, HalSys_RegReadBinary, 2);
    AB_REG(0x00405470u, HalSys_RegWriteBinary, 2);
    AB_REG(0x0040BF90u, Mission_StartPreloadThread, 2);
    AB_REG(0x0040BFD0u, Mission_StopPreloadThread, 2);
    AB_REG(0x0040F140u, Game_Shutdown, 2);
    AB_REG(0x00416760u, Hal_GetTimeMs, 2);
    AB_REG(0x00419880u, Hal_PumpMessages, 2);
    AB_REG(0x004299E0u, Hal_MemAllocTracked, 2);
    AB_REG(0x00429B00u, Hal_MemFreeTracked, 2);
    AB_REG(0x00429940u, Hal_MemFreeWrapper, 2);
    AB_REG(0x004299D0u, Hal_SystemNopStub, 1);
    AB_REG(0x00432880u, Hal_GetFixedRngSeed, 1);

    AB_REG(0x0040FD40u, CheatMenu_Run, 2);
    AB_REG(0x004101E0u, CheatMenu_SetRowLabel, 2);
    AB_REG(0x004153E0u, Debug_DrawPerfAndCheatHUD, 2);
    AB_REG(0x00419D80u, Debug_PrintfStub, 1);
    AB_REG(0x00432AA0u, Debug_NoOpStub_WallInit, 1);
    AB_REG(0x00432B10u, Debug_NoOpStub_PolyOverflow, 1);
    AB_REG(0x00432B20u, Debug_NoOpStub_DrawMainView, 1);
    AB_REG(0x00432D70u, Debug_NoOpStub_Frontend1, 1);
    AB_REG(0x00432D80u, Debug_NoOpStub_Frontend2, 1);

    AB_REG(0x00447FD0u, CRT_srand, 2);
    AB_REG(0x00447FF0u, CRT_rand, 2);
    AB_REG(0x004474F0u, CRT_bsearch, 2);
    AB_REG(0x00447260u, CRT_exit, 2);
    AB_REG(0x00457080u, CRT_open, 2);
    AB_REG(0x00455F30u, CRT_close, 2);
    AB_REG(0x00451E40u, CRT_lseek, 2);
    AB_REG(0x00457710u, CRT_read, 2);
    AB_REG(0x00451A70u, CRT_write, 2);
}
