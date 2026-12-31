/*
 * shim_user32.c - window creation and window-procedure adaptation.
 *
 * The guest creates a WS_POPUP window the size of the desktop and expects an
 * exclusive 320x240 display mode, so mouse coordinates arrive in display-mode
 * pixels. We keep the guest window and its WndProc (0x004199E0) intact, but
 * subclass it to (a) translate mouse coordinates from the scaled client area back
 * into framebuffer pixels and (b) repaint the last presented frame.
 */
#include "host/shims.h"
#include "host/host_config.h"
#include "host/hostlog.h"
#include "host/ddshim.h"
#ifdef SH_ENHANCED
#include "enh/enh_config.h"
#include "enh/enh_input.h"
#include "enh/enh_overlay.h"
#include "enh/enh_pip.h"
#endif

#include <stdio.h>
#include <string.h>

static WNDPROC s_guest_wndproc;
static RECT    s_saved_win_rc;
static int     s_has_saved_win_rc;

static void toggle_fullscreen(HWND hwnd) {
    if (!hwnd || g_host.deterministic || g_host.replay_path[0]) return;
    HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoA(mon, &mi)) return;

    if (!g_host.windowed) {
        /* Switch from borderless fullscreen to resizable window. */
        DWORD style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
        RECT rc;
        if (s_has_saved_win_rc) {
            rc = s_saved_win_rc;
        } else {
            int scale = g_host.win_scale > 0 ? g_host.win_scale : 3;
            int base_w = 320;
#ifdef SH_ENHANCED
            if (sh_enh_widescreen_active()) base_w = 427; /* ~16:9 (1281x720 at scale 3) */
#endif
            RECT adj = { 0, 0, base_w * scale, 240 * scale };
            AdjustWindowRectEx(&adj, style, FALSE, 0);
            int w = adj.right - adj.left;
            int h = adj.bottom - adj.top;
            int mw = mi.rcWork.right - mi.rcWork.left;
            int mh = mi.rcWork.bottom - mi.rcWork.top;
            if (w > mw) w = mw;
            if (h > mh) h = mh;
            rc.left = mi.rcWork.left + (mw - w) / 2;
            rc.top  = mi.rcWork.top  + (mh - h) / 2;
            rc.right  = rc.left + w;
            rc.bottom = rc.top  + h;
        }
        SetWindowLongPtrA(hwnd, GWL_STYLE, (LONG_PTR)style);
        SetWindowPos(hwnd, HWND_NOTOPMOST, rc.left, rc.top,
                     rc.right - rc.left, rc.bottom - rc.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        g_host.windowed = 1;
        host_config_save_fullscreen(0);
        hl_log("display: switched to windowed (%ldx%ld)",
               (long)(rc.right - rc.left), (long)(rc.bottom - rc.top));
    } else {
        /* Switch from windowed to borderless fullscreen on current monitor. */
        if (GetWindowRect(hwnd, &s_saved_win_rc)) s_has_saved_win_rc = 1;
        DWORD style = WS_POPUP | WS_VISIBLE;
        SetWindowLongPtrA(hwnd, GWL_STYLE, (LONG_PTR)style);
        SetWindowPos(hwnd, HWND_TOP,
                     mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        g_host.windowed = 0;
        host_config_save_fullscreen(1);
        hl_log("display: switched to borderless fullscreen (%ldx%ld)",
               (long)(mi.rcMonitor.right - mi.rcMonitor.left),
               (long)(mi.rcMonitor.bottom - mi.rcMonitor.top));
    }
    ddshim_repaint();
}

static LRESULT CALLBACK host_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
#ifdef SH_ENHANCED
    if (!g_host.replay_path[0]) {
        if (enh_overlay_handle_wndproc(hwnd, msg, wp, lp)) {
            return 0;
        }
        if ((msg == WM_SYSKEYDOWN || msg == WM_KEYDOWN) &&
            (lp & (1 << 30)) == 0 && !g_host.deterministic) {
            if (enh_hotkey_matches(g_enh.hotkeys[ENH_HK_OVERLAY], wp)) {
                enh_overlay_toggle();
                return 0;
            }
            if (enh_hotkey_matches(g_enh.hotkeys[ENH_HK_PRESET], wp)) {
                g_enh.preset_enhanced = !g_enh.preset_enhanced;
                if (!g_enh.preset_enhanced) enh_input_release_capture();
                enh_config_save();
                hl_log("enh: live preset switched to %s",
                       g_enh.preset_enhanced ? "enhanced" : "authentic");
                ddshim_repaint();
                return 0;
            }
            if (enh_hotkey_matches(g_enh.hotkeys[ENH_HK_PIP_LAYOUT], wp)) {
                g_enh.pip_enabled = 1;
                g_enh.pip_layout = (EnhPipLayout)(((int)g_enh.pip_layout + 1) % 3);
                enh_config_save();
                hl_log("enh: PIP layout cycled to %d", (int)g_enh.pip_layout);
                ddshim_repaint();
                return 0;
            }
            if (enh_hotkey_matches(g_enh.hotkeys[ENH_HK_PIP_TOGGLE], wp)) {
                g_enh.pip_enabled = !g_enh.pip_enabled;
                enh_config_save();
                hl_log("enh: PIP helmet-cams %s", g_enh.pip_enabled ? "ON" : "OFF");
                ddshim_repaint();
                return 0;
            }
            for (int sq = 0; sq < 5; ++sq) {
                if (enh_hotkey_matches(g_enh.hotkeys[ENH_HK_SQUAD_1 + sq], wp)) {
                    if (enh_pip_can_switch_sp()) {
                        enh_pip_request_switch_squad_slot(sq);
                        return 0;
                    }
                }
            }
        }
        if ((msg == WM_SYSKEYUP || msg == WM_KEYUP) &&
            g_enh.hotkeys[ENH_HK_OVERLAY].vk != 0 &&
            (uint8_t)wp == g_enh.hotkeys[ENH_HK_OVERLAY].vk) {
            return 0;
        }
        if (enh_input_handle_wndproc(hwnd, msg, wp, lp)) {
            return 0;
        }
    }
#endif
    switch (msg) {
    case WM_LBUTTONDOWN:
#ifdef SH_ENHANCED
        if (!g_host.replay_path[0] && sh_enh_pip_active() && !enh_overlay_is_open()) {
            int hit = enh_pip_hit_test((short)LOWORD(lp), (short)HIWORD(lp));
            if (hit >= 0) {
                enh_pip_request_switch_term(hit);
                return 0;
            }
        }
#endif
        /* fallthrough */
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN: case WM_RBUTTONUP:
    case WM_MBUTTONDOWN: case WM_MBUTTONUP: {
        if (g_host.replay_path[0]) return 0;
        int fx = 0, fy = 0;
        ddshim_map_client_to_fb((short)LOWORD(lp), (short)HIWORD(lp), &fx, &fy);
        lp = MAKELPARAM((WORD)fx, (WORD)fy);
        break;
    }
    case WM_KEYDOWN:
        if (g_host.replay_path[0]) return 0;
        break;
    case WM_KEYUP:
        if (g_host.replay_path[0]) return 0;
        break;
    case WM_PAINT: {
        LRESULT r = CallWindowProcA(s_guest_wndproc, hwnd, msg, wp, lp);
        ddshim_repaint();
        return r;
    }
    case WM_SIZE:
        ddshim_repaint();
        break;
    case WM_SYSKEYDOWN:
        if (wp == VK_RETURN && (lp & (1 << 29)) != 0) {
            if ((lp & (1 << 30)) == 0) toggle_fullscreen(hwnd);
            return 0;
        }
        break;
    case WM_SYSCHAR:
        if (wp == VK_RETURN) return 0;
        break;
    case WM_ACTIVATEAPP:
        /* Keep the guest active in deterministic/headless runs AND in netplay/local-MP mode so
         * focus loss (Alt-Tab or 2-4 window same-PC play) never freezes the lockstep loop. */
        if ((g_host.deterministic || g_cfg.net_enabled || g_host.bg_gamepad) && wp == 0) wp = 1;
        break;
    case WM_DESTROY:
#ifdef SH_ENHANCED
        enh_input_release_capture();
#endif
        break;
    default:
        break;
    }
    return CallWindowProcA(s_guest_wndproc, hwnd, msg, wp, lp);
}

static HWND WINAPI sh_CreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int x, int y,
                                      int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID param) {
    int is_game = (cls && ((uintptr_t)cls > 0xFFFF) && strcmp(cls, "HulkClass") == 0);
    char title_buf[128];
    if (is_game && g_host.windowed) {
        char hl_buf[8];
        int headless = (GetEnvironmentVariableA("HULKHOST_HEADLESS", hl_buf, sizeof(hl_buf)) > 0 &&
                        strcmp(hl_buf, "1") == 0) ? 1 : 0;
        style = headless ? (WS_OVERLAPPEDWINDOW & ~WS_VISIBLE) : (WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        if (g_host.win_w > 0 && g_host.win_h > 0) {
            w = g_host.win_w;
            h = g_host.win_h;
        } else {
            int base_w = 320;
#ifdef SH_ENHANCED
            if (sh_enh_widescreen_active()) base_w = 427; /* ~16:9 (1280x720 at scale 3) */
#endif
            RECT rc = { 0, 0, base_w * g_host.win_scale, 240 * g_host.win_scale };
            AdjustWindowRectEx(&rc, style, FALSE, ex);
            w = rc.right - rc.left;
            h = rc.bottom - rc.top;
        }
        x = g_host.has_win_pos ? g_host.win_x : CW_USEDEFAULT;
        y = g_host.has_win_pos ? g_host.win_y : CW_USEDEFAULT;
    }
    if (is_game && g_cfg.net_enabled && g_cfg.net_player_name[0] && title) {
        snprintf(title_buf, sizeof(title_buf), "%s - %s", title, g_cfg.net_player_name);
        title = title_buf;
    }
    HWND hwnd = CreateWindowExA(ex, cls, title, style, x, y, w, h, parent, menu, inst, param);
    hl_log("CreateWindowExA(class=%s, style=0x%08lX, %dx%d) -> %p",
           ((uintptr_t)cls > 0xFFFF) ? cls : "(atom)", (unsigned long)style, w, h, (void *)hwnd);
    if (is_game && hwnd) {
        g_host.game_hwnd = hwnd;
        s_guest_wndproc = (WNDPROC)SetWindowLongPtrA(hwnd, GWLP_WNDPROC, (LONG_PTR)host_wndproc);
#ifdef SH_ENHANCED
        if (!g_host.deterministic && !g_host.replay_path[0]) {
            enh_input_register_raw_mouse(hwnd);
        }
#endif
    }
    return hwnd;
}

static HICON WINAPI sh_LoadIconA(HINSTANCE inst, LPCSTR name) {
    HICON icon = LoadIconA(inst, name);
    if (!icon && inst == (HINSTANCE)g_host.img.base) {
        hl_log("LoadIconA(guest, %p) failed (err %lu); using IDI_APPLICATION", (void *)name,
               (unsigned long)GetLastError());
        icon = LoadIconA(NULL, IDI_APPLICATION);
    }
    return icon;
}

/*
 * Mouse coordinate virtualization.
 *
 * The 1996 game ran in an exclusive 320x240 mode, so "screen" coordinates were framebuffer
 * pixels. It converts mouse positions with a scale computed once at 0x00419510 from
 * GetSystemMetrics(SM_CXSCREEN/SM_CYSCREEN) (0x1400000 / width, 0xF00000 / height), and its
 * 20 ms WinMM timer (0x00404970) clamps the pointer to 10..309 x 10..229 and warps it back with
 * SetCursorPos in those same screen units. On a modern desktop that confines the real cursor
 * to the top-left 320x240 pixels of the monitor and lets click handlers (0x00419570) produce
 * coordinates far outside the framebuffer, which the pointer blitter (0x00404BB0) then writes
 * out of bounds. So after SetDisplayMode the guest is shown a screen the size of the display
 * mode, and its cursor calls are mapped between framebuffer pixels and the game window.
 */
static int WINAPI sh_GetSystemMetrics(int index) {
    int w, h;
    if ((index == SM_CXSCREEN || index == SM_CYSCREEN) && ddshim_mode_size(&w, &h) == 0) {
        static LONG logged;
        if (InterlockedExchange(&logged, 1) == 0) hl_log("GetSystemMetrics: guest sees a %dx%d screen", w, h);
        return index == SM_CXSCREEN ? w : h;
    }
    return GetSystemMetrics(index);
}

static BOOL WINAPI sh_SetCursorPos(int x, int y) {
    int w, h;
    if (!g_host.game_hwnd || ddshim_mode_size(&w, &h) != 0) return SetCursorPos(x, y);
    /* Only move the real cursor while the game window is active (it was full-screen in 1996). */
    if (GetForegroundWindow() != g_host.game_hwnd) return TRUE;
    POINT pt;
    ddshim_map_fb_to_client(x, y, (int *)&pt.x, (int *)&pt.y);
    ClientToScreen(g_host.game_hwnd, &pt);
    return SetCursorPos(pt.x, pt.y);
}

static BOOL WINAPI sh_GetCursorPos(LPPOINT out) {
    int w, h;
    if (!GetCursorPos(out)) return FALSE;
    if (!g_host.game_hwnd || ddshim_mode_size(&w, &h) != 0) return TRUE;
    POINT pt = *out;
    ScreenToClient(g_host.game_hwnd, &pt);
    int fx, fy;
    ddshim_map_client_to_fb(pt.x, pt.y, &fx, &fy);
    out->x = fx;
    out->y = fy;
    return TRUE;
}

const ShimEntry g_shims_user32[] = {
    { "USER32.DLL", "CreateWindowExA",  0, (void *)sh_CreateWindowExA },
    { "USER32.DLL", "LoadIconA",        0, (void *)sh_LoadIconA },
    { "USER32.DLL", "GetSystemMetrics", 0, (void *)sh_GetSystemMetrics },
    { "USER32.DLL", "SetCursorPos",     0, (void *)sh_SetCursorPos },
    { "USER32.DLL", "GetCursorPos",     0, (void *)sh_GetCursorPos },
    { NULL, NULL, 0, NULL }
};
