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
#include "host/hostlog.h"
#include "host/ddshim.h"

#include <string.h>

static WNDPROC s_guest_wndproc;

static LRESULT CALLBACK host_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN: case WM_LBUTTONUP:
    case WM_RBUTTONDOWN: case WM_RBUTTONUP:
    case WM_MBUTTONDOWN: case WM_MBUTTONUP: {
        int fx = 0, fy = 0;
        ddshim_map_client_to_fb((short)LOWORD(lp), (short)HIWORD(lp), &fx, &fy);
        lp = MAKELPARAM((WORD)fx, (WORD)fy);
        break;
    }
    case WM_PAINT: {
        LRESULT r = CallWindowProcA(s_guest_wndproc, hwnd, msg, wp, lp);
        ddshim_repaint();
        return r;
    }
    case WM_SIZE:
        ddshim_repaint();
        break;
    default:
        break;
    }
    return CallWindowProcA(s_guest_wndproc, hwnd, msg, wp, lp);
}

static HWND WINAPI sh_CreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int x, int y,
                                      int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID param) {
    int is_game = (cls && ((uintptr_t)cls > 0xFFFF) && strcmp(cls, "HulkClass") == 0);
    if (is_game && g_host.windowed) {
        RECT rc = { 0, 0, 320 * g_host.win_scale, 240 * g_host.win_scale };
        style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
        AdjustWindowRectEx(&rc, style, FALSE, ex);
        x = CW_USEDEFAULT;
        y = CW_USEDEFAULT;
        w = rc.right - rc.left;
        h = rc.bottom - rc.top;
    }
    HWND hwnd = CreateWindowExA(ex, cls, title, style, x, y, w, h, parent, menu, inst, param);
    hl_log("CreateWindowExA(class=%s, style=0x%08lX, %dx%d) -> %p",
           ((uintptr_t)cls > 0xFFFF) ? cls : "(atom)", (unsigned long)style, w, h, (void *)hwnd);
    if (is_game && hwnd) {
        g_host.game_hwnd = hwnd;
        s_guest_wndproc = (WNDPROC)SetWindowLongPtrA(hwnd, GWLP_WNDPROC, (LONG_PTR)host_wndproc);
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

const ShimEntry g_shims_user32[] = {
    { "USER32.DLL", "CreateWindowExA", 0, (void *)sh_CreateWindowExA },
    { "USER32.DLL", "LoadIconA",       0, (void *)sh_LoadIconA },
    { NULL, NULL, 0, NULL }
};
