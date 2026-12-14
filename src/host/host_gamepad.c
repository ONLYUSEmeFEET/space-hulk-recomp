/*
 * host_gamepad.c - SDL2 GameController support (Xbox / PlayStation / Switch)
 * with hot-plugging, remappable bindings from user/hulk.ini, and optional
 * Right Stick virtual mouse cursor for menus and the tactical map.
 *
 * Completely bypassed in --deterministic / --replay runs.
 */
#include "host/host_gamepad.h"
#include "host/ddshim.h"
#include "host/host_config.h"
#include "host/hostlog.h"
#include "host/shims.h"
#ifdef SH_ENHANCED
#include "enh/enh_config.h"
#include "enh/enh_input.h"
#include "enh/enh_overlay.h"
#endif

#include <SDL.h>
#include <windows.h>
#include <math.h>
#include <stddef.h>

static SDL_GameController *s_ctrl;
static int s_sdl_inited;
static ULONGLONG s_last_scan_ms;
static LARGE_INTEGER s_qpf;
static LARGE_INTEGER s_last_poll_qpc;
static float s_cur_fx = 160.0f;
static float s_cur_fy = 120.0f;
static int   s_cur_synced;
static int   s_prev_lmb;
static int   s_prev_rmb;
static uint32_t s_capture_prev_mask;

static void try_open_controller(void) {
    if (s_ctrl) return;
    int n = SDL_NumJoysticks();
    int gc_idx = 0;
    for (int i = 0; i < n; ++i) {
        if (SDL_IsGameController(i)) {
            if (g_host.gamepad_index >= 0 && gc_idx != g_host.gamepad_index) {
                ++gc_idx;
                continue;
            }
            s_ctrl = SDL_GameControllerOpen(i);
            if (s_ctrl) {
                const char *name = SDL_GameControllerName(s_ctrl);
                hl_log("gamepad: connected '%s' (joy %d, pad_slot %d, bg=%d)",
                       name ? name : "unknown", i, gc_idx, g_host.bg_gamepad);
                return;
            }
            ++gc_idx;
        }
    }
}

void host_gamepad_init(void) {
    if (g_host.deterministic || g_host.replay_path[0] || !g_cfg.gp_enabled) return;
    if (!s_sdl_inited) {
        if (g_host.bg_gamepad) {
            SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        }
        if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
            hl_log("gamepad: SDL_INIT_GAMECONTROLLER failed: %s", SDL_GetError());
            return;
        }
        s_sdl_inited = 1;
        QueryPerformanceFrequency(&s_qpf);
    }
    try_open_controller();
    s_last_scan_ms = GetTickCount64();
}

void host_gamepad_shutdown(void) {
    if (s_ctrl) {
        SDL_GameControllerClose(s_ctrl);
        s_ctrl = NULL;
    }
    s_prev_lmb = 0;
    s_prev_rmb = 0;
    s_cur_synced = 0;
}

int host_gamepad_is_active(void) {
    return (s_ctrl != NULL && SDL_GameControllerGetAttached(s_ctrl)) ? 1 : 0;
}

static int button_down(SDL_GameController *c, HostGpButton b) {
    switch (b) {
    case GP_NONE:       return 0;
    case GP_A:          return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_A) != 0;
    case GP_B:          return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_B) != 0;
    case GP_X:          return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_X) != 0;
    case GP_Y:          return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_Y) != 0;
    case GP_LB:         return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) != 0;
    case GP_RB:         return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) != 0;
    case GP_LT:         return SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 8000;
    case GP_RT:         return SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 8000;
    case GP_BACK:       return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_BACK) != 0;
    case GP_START:      return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_START) != 0;
    case GP_L3:         return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_LEFTSTICK) != 0;
    case GP_R3:         return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_RIGHTSTICK) != 0;
    case GP_DPAD_UP:    return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_UP) != 0;
    case GP_DPAD_DOWN:  return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_DOWN) != 0;
    case GP_DPAD_LEFT:  return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_LEFT) != 0;
    case GP_DPAD_RIGHT: return SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != 0;
    default:            return 0;
    }
}

static float norm_axis(Sint16 raw) {
    float v = (float)raw / 32767.0f;
    if (v < -1.0f) v = -1.0f;
    if (v >  1.0f) v =  1.0f;
    return v;
}

static void update_virtual_cursor(SDL_GameController *c, float dt) {
    HWND hwnd = g_host.game_hwnd;
    if (!hwnd || GetForegroundWindow() != hwnd) {
        s_prev_lmb = 0;
        s_prev_rmb = 0;
        return;
    }

    int moved = 0;
    int cx = 0, cy = 0;

    if (g_cfg.gp_right_stick_cursor) {
        float rx = norm_axis(SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTX));
        float ry = norm_axis(SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTY));
        float mag = sqrtf(rx * rx + ry * ry);
        if (mag > g_cfg.gp_deadzone) {
            /* Sync from current Windows cursor if the user moved the real mouse. */
            POINT pt;
            if (GetCursorPos(&pt)) {
                ScreenToClient(hwnd, &pt);
                int fx = 160, fy = 120;
                ddshim_map_client_to_fb(pt.x, pt.y, &fx, &fy);
                if (!s_cur_synced || fabsf((float)fx - s_cur_fx) > 2.0f || fabsf((float)fy - s_cur_fy) > 2.0f) {
                    s_cur_fx = (float)fx;
                    s_cur_fy = (float)fy;
                    s_cur_synced = 1;
                }
            }
            float scaled = (mag - g_cfg.gp_deadzone) / (1.0f - g_cfg.gp_deadzone);
            if (scaled > 1.0f) scaled = 1.0f;
            float nx = (rx / mag) * scaled;
            float ny = (ry / mag) * scaled;
            s_cur_fx += nx * g_cfg.gp_cursor_speed * dt;
            s_cur_fy += ny * g_cfg.gp_cursor_speed * dt;
            if (s_cur_fx < 10.0f)  s_cur_fx = 10.0f;
            if (s_cur_fx > 309.0f) s_cur_fx = 309.0f;
            if (s_cur_fy < 10.0f)  s_cur_fy = 10.0f;
            if (s_cur_fy > 229.0f) s_cur_fy = 229.0f;

            ddshim_map_fb_to_client((int)(s_cur_fx + 0.5f), (int)(s_cur_fy + 0.5f), &cx, &cy);
            POINT scr = { cx, cy };
            ClientToScreen(hwnd, &scr);
            SetCursorPos(scr.x, scr.y);
            PostMessageA(hwnd, WM_MOUSEMOVE, 0, MAKELPARAM((WORD)cx, (WORD)cy));
            moved = 1;
        }
    }

    int lmb = button_down(c, g_cfg.gp_bind[GPA_CURSOR_LEFT_CLICK]);
    int rmb = button_down(c, g_cfg.gp_bind[GPA_CURSOR_RIGHT_CLICK]);
    if (lmb != s_prev_lmb || rmb != s_prev_rmb) {
        if (!moved) {
            POINT pt;
            if (GetCursorPos(&pt)) {
                ScreenToClient(hwnd, &pt);
                cx = pt.x;
                cy = pt.y;
            }
        }
        LPARAM lp = MAKELPARAM((WORD)cx, (WORD)cy);
        if (lmb != s_prev_lmb) {
            PostMessageA(hwnd, lmb ? WM_LBUTTONDOWN : WM_LBUTTONUP, lmb ? MK_LBUTTON : 0, lp);
            s_prev_lmb = lmb;
        }
        if (rmb != s_prev_rmb) {
            PostMessageA(hwnd, rmb ? WM_RBUTTONDOWN : WM_RBUTTONUP, rmb ? MK_RBUTTON : 0, lp);
            s_prev_rmb = rmb;
        }
    }
}

uint32_t host_gamepad_poll_bits(void) {
    if (g_host.deterministic || g_host.replay_path[0] || !g_cfg.gp_enabled) return 0u;
    if (!s_sdl_inited) host_gamepad_init();
    if (!s_sdl_inited) return 0u;

    SDL_GameControllerUpdate();

    if (s_ctrl && !SDL_GameControllerGetAttached(s_ctrl)) {
        hl_log("gamepad: disconnected");
        SDL_GameControllerClose(s_ctrl);
        s_ctrl = NULL;
        s_prev_lmb = 0;
        s_prev_rmb = 0;
    }
    if (!s_ctrl) {
        ULONGLONG now_ms = GetTickCount64();
        if (now_ms - s_last_scan_ms >= 500ull) {
            s_last_scan_ms = now_ms;
            try_open_controller();
        }
        if (!s_ctrl) return 0u;
    }

    /* Compute elapsed delta for smooth virtual cursor movement. */
    float dt = 0.016f;
    if (s_qpf.QuadPart != 0) {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        if (s_last_poll_qpc.QuadPart != 0) {
            dt = (float)((double)(now.QuadPart - s_last_poll_qpc.QuadPart) / (double)s_qpf.QuadPart);
            if (dt < 0.0f) dt = 0.0f;
            if (dt > 0.05f) dt = 0.05f;
        }
        s_last_poll_qpc = now;
    }

    int twin_stick_fp = 0;
    int ov_open = 0;
    int ov_gp_listen = 0;
#ifdef SH_ENHANCED
    ov_open = enh_overlay_is_open();
    ov_gp_listen = enh_overlay_is_listening_gamepad();
    twin_stick_fp = (!ov_open && sh_enh_enabled() && g_enh.gamepad_twin_stick && enh_input_is_fp_active()) ? 1 : 0;
#endif
    if (!twin_stick_fp && !ov_gp_listen) {
        update_virtual_cursor(s_ctrl, dt);
    } else if (ov_gp_listen) {
        /* Suppress virtual mouse clicks while capturing a gamepad button in F10 Rebind. */
        s_prev_lmb = 0;
        s_prev_rmb = 0;
    }

    /* Never leak digital gamepad inputs into the underlying game while F10 overlay is open. */
    if (ov_open) return 0u;

    /* Ignore digital input when game window is not focused (unless --bg-gamepad is set). */
    if (!g_host.bg_gamepad && g_host.game_hwnd && GetForegroundWindow() != g_host.game_hwnd) return 0u;

    uint32_t bits = 0u;
    float lx = norm_axis(SDL_GameControllerGetAxis(s_ctrl, SDL_CONTROLLER_AXIS_LEFTX));
    float ly = norm_axis(SDL_GameControllerGetAxis(s_ctrl, SDL_CONTROLLER_AXIS_LEFTY));
    float dz = g_cfg.gp_deadzone;

    if (ly < -dz || button_down(s_ctrl, GP_DPAD_UP))    bits |= 0x20u; /* Move Forward  */
    if (ly >  dz || button_down(s_ctrl, GP_DPAD_DOWN))  bits |= 0x40u; /* Move Backward */
    if (lx < -dz || button_down(s_ctrl, GP_DPAD_LEFT))  bits |= 0x10u; /* Turn Left     */
    if (lx >  dz || button_down(s_ctrl, GP_DPAD_RIGHT)) bits |= 0x08u; /* Turn Right    */

#ifdef SH_ENHANCED
    if (twin_stick_fp) {
        float rx = norm_axis(SDL_GameControllerGetAxis(s_ctrl, SDL_CONTROLLER_AXIS_RIGHTX));
        float ry = norm_axis(SDL_GameControllerGetAxis(s_ctrl, SDL_CONTROLLER_AXIS_RIGHTY));
        int walking = ((bits & 0x60u) != 0u) ? 1 : 0;
        float fine_hi = dz + (1.0f - dz) * 0.45f;
        int coarse_turn = 0;
        if (rx > fine_hi) {
            bits |= 0x08u;
            coarse_turn = 1;
        } else if (rx < -fine_hi) {
            bits |= 0x10u;
            coarse_turn = 1;
        } else if (rx > dz) {
            bits |= walking ? 0x08u : (0x100u | 0x08u);
        } else if (rx < -dz) {
            bits |= walking ? 0x10u : (0x100u | 0x10u);
        }
        if (!walking && !coarse_turn) {
            float py = g_enh.mouse_invert_y ? -ry : ry;
            if (py > dz)      bits |= (0x100u | 0x20u); /* Look Down */
            else if (py < -dz) bits |= (0x100u | 0x40u); /* Look Up   */
        }
    }
#endif

    if (button_down(s_ctrl, g_cfg.gp_bind[GPA_FIRE_PRIMARY]))     bits |= 0x01u;
    if (button_down(s_ctrl, g_cfg.gp_bind[GPA_FIRE_SECONDARY]))   bits |= 0x02u;
    if (button_down(s_ctrl, g_cfg.gp_bind[GPA_USE_DOOR]))         bits |= 0x04u;
    if (button_down(s_ctrl, g_cfg.gp_bind[GPA_TACTICAL_CONFIRM])) bits |= 0x400u;
    if (button_down(s_ctrl, g_cfg.gp_bind[GPA_PAUSE_BACK]))       bits |= 0x200u;
    if (button_down(s_ctrl, g_cfg.gp_bind[GPA_LOOK_MODIFIER]))    bits |= 0x100u;
    if (button_down(s_ctrl, g_cfg.gp_bind[GPA_AIM_MODIFIER]))     bits |= 0x80u;

    return bits;
}

static const HostGpButton k_gp_capture_order[16] = {
    GP_A, GP_B, GP_X, GP_Y, GP_LB, GP_RB, GP_LT, GP_RT,
    GP_BACK, GP_START, GP_L3, GP_R3,
    GP_DPAD_UP, GP_DPAD_DOWN, GP_DPAD_LEFT, GP_DPAD_RIGHT
};

static uint32_t sample_capture_mask(void) {
    if (!s_ctrl || !SDL_GameControllerGetAttached(s_ctrl)) return 0u;
    uint32_t mask = 0u;
    for (uint32_t i = 0; i < 16u; ++i) {
        if (button_down(s_ctrl, k_gp_capture_order[i])) mask |= (1u << i);
    }
    return mask;
}

void host_gamepad_begin_capture(void) {
    if (g_host.deterministic || g_host.replay_path[0]) {
        s_capture_prev_mask = 0u;
        return;
    }
    if (!s_sdl_inited) host_gamepad_init();
    if (!s_sdl_inited) {
        s_capture_prev_mask = 0u;
        return;
    }
    SDL_GameControllerUpdate();
    if (!s_ctrl) try_open_controller();
    /* Snapshot currently held buttons so the click that opened capture never self-binds. */
    s_capture_prev_mask = sample_capture_mask();
    s_prev_lmb = 0;
    s_prev_rmb = 0;
}

HostGpButton host_gamepad_poll_any_button(void) {
    if (g_host.deterministic || g_host.replay_path[0]) return GP_NONE;
    if (!s_sdl_inited) host_gamepad_init();
    if (!s_sdl_inited) return GP_NONE;
    SDL_GameControllerUpdate();
    if (!s_ctrl) try_open_controller();
    if (!s_ctrl || !SDL_GameControllerGetAttached(s_ctrl)) return GP_NONE;

    uint32_t cur = sample_capture_mask();
    uint32_t rising = cur & ~s_capture_prev_mask;
    s_capture_prev_mask = cur;
    if (rising == 0u) return GP_NONE;
    for (uint32_t i = 0; i < 16u; ++i) {
        if ((rising & (1u << i)) != 0u) return k_gp_capture_order[i];
    }
    return GP_NONE;
}
