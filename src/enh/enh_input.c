/*
 * enh_input.c - WM_INPUT raw relative mouse turning/pitching & automatic cursor capture/release.
 */
#include "enh/enh_input.h"
#include "enh/enh_config.h"
#include "enh/enh_scene.h"
#include "host/hostlog.h"
#include "host/shims.h"

#include <math.h>
#include <string.h>

static int      s_raw_registered = 0;
static int      s_captured       = 0;
static int      s_cursor_hidden  = 0;
static int      s_overlay_open   = 0;
static float    s_accum_dx       = 0.0f;
static float    s_accum_dy       = 0.0f;
static uint32_t s_mouse_btns     = 0u;

void enh_input_register_raw_mouse(HWND hwnd) {
    if (s_raw_registered || !hwnd) return;
    RAWINPUTDEVICE rid;
    rid.usUsagePage = 0x01; /* HID_USAGE_PAGE_GENERIC */
    rid.usUsage     = 0x02; /* HID_USAGE_GENERIC_MOUSE */
    rid.dwFlags     = 0;
    rid.hwndTarget  = hwnd;
    if (RegisterRawInputDevices(&rid, 1, sizeof(rid))) {
        s_raw_registered = 1;
        hl_log("enh_input: WM_INPUT raw mouse registered");
    } else {
        hl_log("enh_input: RegisterRawInputDevices failed (err=%lu)", (unsigned long)GetLastError());
    }
}

void enh_input_set_overlay_open(int open) {
    s_overlay_open = open ? 1 : 0;
    if (s_overlay_open) enh_input_release_capture();
}

int enh_input_is_captured(void) {
    return s_captured;
}

int enh_input_is_fp_active(void) {
    if (!sh_enh_enabled()) return 0;
    if (g_host.deterministic || g_host.replay_path[0]) return 0;
    if (s_overlay_open) return 0;
    if (!g_enh_scene.has_3d_frame) return 0;
    if (g_enh_scene.death_static_active || g_enh_scene.fade_out_active) return 0;
    if (g_enh_scene.dim_factor < 0.95f) return 0;
    if (*(volatile uint32_t *)(uintptr_t)0x004A4F34u != 0u) return 0; /* Tactical / Briefing Map */
    if (!g_host.game_hwnd || GetForegroundWindow() != g_host.game_hwnd) return 0;
    return 1;
}

void enh_input_release_capture(void) {
    if (s_captured) {
        ClipCursor(NULL);
        s_captured = 0;
    }
    if (s_cursor_hidden) {
        ShowCursor(TRUE);
        s_cursor_hidden = 0;
    }
    s_accum_dx = 0.0f;
    s_accum_dy = 0.0f;
    s_mouse_btns = 0u;
}

void enh_input_sync_capture(HWND hwnd) {
    if (!hwnd) hwnd = g_host.game_hwnd;
    int want = (g_enh.mouse_turn && enh_input_is_fp_active() && hwnd != NULL) ? 1 : 0;

    if (want && !s_captured) {
        if (!s_raw_registered) enh_input_register_raw_mouse(hwnd);
        RECT rc;
        if (GetClientRect(hwnd, &rc)) {
            POINT tl = { rc.left, rc.top };
            POINT br = { rc.right, rc.bottom };
            ClientToScreen(hwnd, &tl);
            ClientToScreen(hwnd, &br);
            RECT clip = { tl.x, tl.y, br.x, br.y };
            ClipCursor(&clip);
        }
        if (!s_cursor_hidden) {
            ShowCursor(FALSE);
            s_cursor_hidden = 1;
        }
        s_captured = 1;
        s_accum_dx = 0.0f;
        s_accum_dy = 0.0f;
        s_mouse_btns = 0u;
    } else if (!want && s_captured) {
        enh_input_release_capture();
    }
}

int enh_input_handle_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    (void)hwnd;
    switch (msg) {
    case WM_ACTIVATEAPP:
        if (wp == 0) enh_input_release_capture();
        return 0;
    case WM_KILLFOCUS:
        enh_input_release_capture();
        return 0;
    case WM_INPUT: {
        if (!s_captured) return 0;
        UINT sz = 0;
        if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, NULL, &sz, sizeof(RAWINPUTHEADER)) != 0 || sz == 0) {
            return 0;
        }
        uint8_t stack_buf[128];
        if (sz > sizeof(stack_buf)) return 0;
        if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, stack_buf, &sz, sizeof(RAWINPUTHEADER)) == sz) {
            const RAWINPUT *raw = (const RAWINPUT *)stack_buf;
            if (raw->header.dwType == RIM_TYPEMOUSE &&
                (raw->data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) == 0) {
                float sens = g_enh.mouse_sensitivity;
                if (sens < 0.20f) sens = 0.20f;
                if (sens > 4.00f) sens = 4.00f;
                s_accum_dx += (float)raw->data.mouse.lLastX * sens;
                s_accum_dy += (float)raw->data.mouse.lLastY * sens;
                /* Clamp accumulator so violent flicks never buffer multi-second spins. */
                if (s_accum_dx >  120.0f) s_accum_dx =  120.0f;
                if (s_accum_dx < -120.0f) s_accum_dx = -120.0f;
                if (s_accum_dy >   80.0f) s_accum_dy =   80.0f;
                if (s_accum_dy <  -80.0f) s_accum_dy =  -80.0f;
            }
        }
        return 1;
    }
    case WM_LBUTTONDOWN:
        if (s_captured) { s_mouse_btns |= 0x01u; return 1; }
        return 0;
    case WM_LBUTTONUP:
        if (s_captured) { s_mouse_btns &= ~0x01u; return 1; }
        return 0;
    case WM_RBUTTONDOWN:
        if (s_captured) { s_mouse_btns |= 0x02u; return 1; }
        return 0;
    case WM_RBUTTONUP:
        if (s_captured) { s_mouse_btns &= ~0x02u; return 1; }
        return 0;
    case WM_MBUTTONDOWN:
        if (s_captured) { s_mouse_btns |= 0x04u; return 1; }
        return 0;
    case WM_MBUTTONUP:
        if (s_captured) { s_mouse_btns &= ~0x04u; return 1; }
        return 0;
    case WM_MOUSEMOVE:
        if (s_captured) return 1;
        return 0;
    default:
        return 0;
    }
}

uint32_t enh_input_poll_mouse_bits(uint32_t existing_held_bits) {
    enh_input_sync_capture(g_host.game_hwnd);
    if (!s_captured) return 0u;

    uint32_t bits = s_mouse_btns;
    int walking = ((existing_held_bits & 0x60u) != 0u) ? 1 : 0;

    /* Horizontal mouse turning mapped to authentic retail tank turn bits (0x08 right, 0x10 left). */
    const float k_coarse_x = 18.0f;
    const float k_fine_x   = 6.0f;
    int coarse_turn = 0;

    if (s_accum_dx >= k_coarse_x) {
        bits |= 0x08u;
        s_accum_dx -= k_coarse_x;
        coarse_turn = 1;
    } else if (s_accum_dx <= -k_coarse_x) {
        bits |= 0x10u;
        s_accum_dx += k_coarse_x;
        coarse_turn = 1;
    } else if (!walking && s_accum_dx >= k_fine_x) {
        bits |= (0x100u | 0x08u); /* fine +2 turn */
        s_accum_dx -= k_fine_x;
    } else if (!walking && s_accum_dx <= -k_fine_x) {
        bits |= (0x100u | 0x10u); /* fine -2 turn */
        s_accum_dx += k_fine_x;
    } else {
        s_accum_dx *= 0.45f;
        if (fabsf(s_accum_dx) < 0.5f) s_accum_dx = 0.0f;
    }

    /* Vertical mouse pitching when standing still (0x100 | 0x40 = look up, 0x100 | 0x20 = look down). */
    const float k_pitch_y = 10.0f;
    if (!walking && !coarse_turn) {
        float dy = g_enh.mouse_invert_y ? -s_accum_dy : s_accum_dy;
        if (dy >= k_pitch_y) {
            bits |= (0x100u | 0x20u); /* Look Down */
            s_accum_dy -= g_enh.mouse_invert_y ? -k_pitch_y : k_pitch_y;
        } else if (dy <= -k_pitch_y) {
            bits |= (0x100u | 0x40u); /* Look Up */
            s_accum_dy += g_enh.mouse_invert_y ? -k_pitch_y : k_pitch_y;
        } else {
            s_accum_dy *= 0.45f;
            if (fabsf(s_accum_dy) < 0.5f) s_accum_dy = 0.0f;
        }
    } else {
        s_accum_dy *= 0.5f;
    }

    return bits;
}
