/*
 * input_sdl.c – Normalized Classic 1996 + Modern (WASD / bounded mouse-look /
 *               mouse Tactical Map / SDL2 GameController) input backend.
 */

#include "input_sdl.h"

#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static SDL_GameController *s_pad = NULL;
static uint32_t            s_prev_held = 0;

static float clamp_f(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

int sh_input_init(void) {
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0) {
        int n = SDL_NumJoysticks();
        for (int i = 0; i < n; ++i) {
            if (SDL_IsGameController(i)) {
                s_pad = SDL_GameControllerOpen(i);
                if (s_pad) break;
            }
        }
    }
    s_prev_held = 0;
    return 0;
}

void sh_input_shutdown(void) {
    if (s_pad) {
        SDL_GameControllerClose(s_pad);
        s_pad = NULL;
    }
    s_prev_held = 0;
    SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
}

static SDL_Scancode resolve_key_sc(const char *name, SDL_Scancode fallback) {
    if (!name || !name[0]) return fallback;
    SDL_Scancode sc = SDL_GetScancodeFromName(name);
    return (sc != SDL_SCANCODE_UNKNOWN) ? sc : fallback;
}

void sh_input_poll(const ShConfig *cfg, ShInputState *state) {
    if (!state) return;
    memset(state, 0, sizeof(*state));

    static const SDL_Scancode kFallbacks[SH_BIND_COUNT] = {
        SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D,
        SDL_SCANCODE_PAGEUP, SDL_SCANCODE_PAGEDOWN, SDL_SCANCODE_SPACE, SDL_SCANCODE_TAB,
        SDL_SCANCODE_LCTRL, SDL_SCANCODE_E, SDL_SCANCODE_M, SDL_SCANCODE_Q, SDL_SCANCODE_F5
    };
    SDL_Scancode sc_bind[SH_BIND_COUNT];
    for (int i = 0; i < SH_BIND_COUNT; ++i) {
        sc_bind[i] = resolve_key_sc(cfg ? cfg->key_binds[i] : NULL, kFallbacks[i]);
    }

    float raw_dx = 0.0f;
    float raw_dy = 0.0f;
    uint32_t event_pressed = 0;

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            state->quit_requested = 1;
        } else if (ev.type == SDL_WINDOWEVENT &&
                   (ev.window.event == SDL_WINDOWEVENT_RESIZED ||
                    ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) {
            state->window_resized = 1;
            state->new_width  = ev.window.data1;
            state->new_height = ev.window.data2;
        } else if (ev.type == SDL_MOUSEMOTION) {
            raw_dx += (float)ev.motion.xrel;
            raw_dy += (float)ev.motion.yrel;
        } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
            SDL_Scancode sc = ev.key.keysym.scancode;
            if (sc != SDL_SCANCODE_ESCAPE) {
                const char *kname = SDL_GetScancodeName(sc);
                if (kname && kname[0]) {
                    snprintf(state->last_key_name, sizeof(state->last_key_name), "%s", kname);
                }
            }
            switch (sc) {
                case SDL_SCANCODE_SPACE:     event_pressed |= SH_ACT_FIRE_PRIMARY; break;
                case SDL_SCANCODE_TAB:       event_pressed |= SH_ACT_FIRE_SECONDARY; break;
                case SDL_SCANCODE_RETURN:
                    event_pressed |= (ev.key.keysym.mod & KMOD_CTRL)
                                         ? SH_ACT_TACTICAL_LIVE
                                         : SH_ACT_TACTICAL_FREEZE;
                    break;
                case SDL_SCANCODE_BACKSPACE: event_pressed |= SH_ACT_CYCLE_TERM; break;
                case SDL_SCANCODE_UP:        if (!(ev.key.keysym.mod & KMOD_SHIFT)) event_pressed |= SH_ACT_FORWARD; break;
                case SDL_SCANCODE_DOWN:      if (!(ev.key.keysym.mod & KMOD_SHIFT)) event_pressed |= SH_ACT_BACKWARD; break;
                case SDL_SCANCODE_LEFT:      event_pressed |= SH_ACT_TURN_LEFT; break;
                case SDL_SCANCODE_RIGHT:     event_pressed |= SH_ACT_TURN_RIGHT; break;
                case SDL_SCANCODE_ESCAPE:    event_pressed |= SH_ACT_QUIT_MENU; break;
                case SDL_SCANCODE_EQUALS:
                case SDL_SCANCODE_KP_PLUS:   event_pressed |= SH_ACT_LOOK_UP; break;
                case SDL_SCANCODE_MINUS:
                case SDL_SCANCODE_KP_MINUS:  event_pressed |= SH_ACT_LOOK_DOWN; break;
                case SDL_SCANCODE_C:         event_pressed |= SH_ACT_USE_DOOR_ITEM; break;
                default: break;
            }
            if (sc == sc_bind[SH_BIND_TOGGLE_5CAM])    event_pressed |= SH_ACT_TOGGLE_5CAM;
            if (!cfg || cfg->control_preset == SH_CTRL_MODERN) {
                if (sc == sc_bind[SH_BIND_FORWARD])        event_pressed |= SH_ACT_FORWARD;
                if (sc == sc_bind[SH_BIND_BACKWARD])       event_pressed |= SH_ACT_BACKWARD;
                if (sc == sc_bind[SH_BIND_TURN_LEFT])      event_pressed |= SH_ACT_TURN_LEFT;
                if (sc == sc_bind[SH_BIND_TURN_RIGHT])     event_pressed |= SH_ACT_TURN_RIGHT;
                if (sc == sc_bind[SH_BIND_LOOK_UP])        event_pressed |= SH_ACT_LOOK_UP;
                if (sc == sc_bind[SH_BIND_LOOK_DOWN])      event_pressed |= SH_ACT_LOOK_DOWN;
                if (sc == sc_bind[SH_BIND_FIRE_PRIMARY])   event_pressed |= SH_ACT_FIRE_PRIMARY;
                if (sc == sc_bind[SH_BIND_FIRE_SECONDARY]) event_pressed |= SH_ACT_FIRE_SECONDARY;
                if (sc == sc_bind[SH_BIND_USE])            event_pressed |= SH_ACT_USE_DOOR_ITEM;
                if (sc == sc_bind[SH_BIND_CYCLE_TERM])     event_pressed |= SH_ACT_CYCLE_TERM;
                if (sc == sc_bind[SH_BIND_TACTICAL])       event_pressed |= SH_ACT_TACTICAL_FREEZE;
            }
        } else if (ev.type == SDL_MOUSEBUTTONDOWN) {
            if (!cfg || cfg->control_preset == SH_CTRL_MODERN) {
                /* Keep mouse clicks distinct from keyboard actions_pressed so clicks outside
                 * Tactical Map or window-focus clicks never trigger menus or stray orders. */
                if (ev.button.button == SDL_BUTTON_LEFT) {
                    state->mouse_left_clicked = 1;
                    state->click_x = ev.button.x;
                    state->click_y = ev.button.y;
                }
                if (ev.button.button == SDL_BUTTON_RIGHT) {
                    state->mouse_right_clicked = 1;
                    state->click_x = ev.button.x;
                    state->click_y = ev.button.y;
                }
            }
        } else if (ev.type == SDL_CONTROLLERDEVICEADDED && !s_pad) {
            if (SDL_IsGameController(ev.cdevice.which)) {
                s_pad = SDL_GameControllerOpen(ev.cdevice.which);
            }
        } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED && s_pad) {
            SDL_Joystick *js = SDL_GameControllerGetJoystick(s_pad);
            if (js && SDL_JoystickInstanceID(js) == ev.cdevice.which) {
                SDL_GameControllerClose(s_pad);
                s_pad = NULL;
            }
        }
    }

    /* Apply optional bounded mouse-look ONLY when mouse_look toggle is enabled */
    if (cfg && cfg->mouse_look) {
        float sens = cfg->mouse_sensitivity;
        state->mouse_dx = clamp_f(raw_dx * 0.25f * sens, -12.0f, 12.0f);
        float dy = raw_dy * 0.25f * sens;
        if (cfg->invert_y) dy = -dy;
        state->mouse_dy = clamp_f(dy, -10.0f, 10.0f);
    }

    int mx = 0, my = 0;
    uint32_t mbuttons = SDL_GetMouseState(&mx, &my);
    state->mouse_x = mx;
    state->mouse_y = my;
    state->mouse_left_down  = (mbuttons & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
    state->mouse_right_down = (mbuttons & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0;

    const uint8_t *kb = SDL_GetKeyboardState(NULL);
    uint32_t held = 0;

    int shift = kb[SDL_SCANCODE_LSHIFT] || kb[SDL_SCANCODE_RSHIFT];
    int ctrl  = kb[SDL_SCANCODE_LCTRL]  || kb[SDL_SCANCODE_RCTRL];

    /* Classic 1996 bindings (always active) */
    if (!shift && kb[SDL_SCANCODE_UP])    held |= SH_ACT_FORWARD;
    if (!shift && kb[SDL_SCANCODE_DOWN])  held |= SH_ACT_BACKWARD;
    if (kb[SDL_SCANCODE_LEFT])            held |= SH_ACT_TURN_LEFT;
    if (kb[SDL_SCANCODE_RIGHT])           held |= SH_ACT_TURN_RIGHT;
    if (shift && kb[SDL_SCANCODE_UP])     held |= SH_ACT_LOOK_DOWN;
    if (shift && kb[SDL_SCANCODE_DOWN])   held |= SH_ACT_LOOK_UP;
    if (shift)                            held |= SH_ACT_FINE_AIM;
    if (kb[SDL_SCANCODE_SPACE])           held |= SH_ACT_FIRE_PRIMARY;
    if (kb[SDL_SCANCODE_TAB])             held |= SH_ACT_FIRE_SECONDARY;
    if (ctrl)                             held |= SH_ACT_STRAFE_BURST;
    if (kb[SDL_SCANCODE_RALT] || kb[SDL_SCANCODE_LALT] || kb[SDL_SCANCODE_C]) held |= SH_ACT_USE_DOOR_ITEM;
    if (!ctrl && kb[SDL_SCANCODE_RETURN]) held |= SH_ACT_TACTICAL_FREEZE;
    if (ctrl && kb[SDL_SCANCODE_RETURN])  held |= SH_ACT_TACTICAL_LIVE;
    if (kb[SDL_SCANCODE_BACKSPACE])       held |= SH_ACT_CYCLE_TERM;
    if (kb[SDL_SCANCODE_ESCAPE])                held |= SH_ACT_QUIT_MENU;
    if (kb[sc_bind[SH_BIND_TOGGLE_5CAM]])       held |= SH_ACT_TOGGLE_5CAM;

    /* Modern preset additions (fully remappable via Options -> Remap Keys / config.ini [keybinds]) */
    if (!cfg || cfg->control_preset == SH_CTRL_MODERN) {
        if (kb[sc_bind[SH_BIND_FORWARD]])        held |= SH_ACT_FORWARD;
        if (kb[sc_bind[SH_BIND_BACKWARD]])       held |= SH_ACT_BACKWARD;
        if (kb[sc_bind[SH_BIND_TURN_LEFT]])      held |= SH_ACT_TURN_LEFT;
        if (kb[sc_bind[SH_BIND_TURN_RIGHT]])     held |= SH_ACT_TURN_RIGHT;
        if (kb[sc_bind[SH_BIND_LOOK_UP]])        held |= SH_ACT_LOOK_UP;
        if (kb[sc_bind[SH_BIND_LOOK_DOWN]])      held |= SH_ACT_LOOK_DOWN;
        if (kb[sc_bind[SH_BIND_FIRE_PRIMARY]])   held |= SH_ACT_FIRE_PRIMARY;
        if (kb[sc_bind[SH_BIND_FIRE_SECONDARY]]) held |= SH_ACT_FIRE_SECONDARY;
        if (kb[sc_bind[SH_BIND_STRAFE_BURST]])   held |= SH_ACT_STRAFE_BURST;
        if (kb[sc_bind[SH_BIND_USE]])            held |= SH_ACT_USE_DOOR_ITEM;
        if (kb[sc_bind[SH_BIND_CYCLE_TERM]])     held |= SH_ACT_CYCLE_TERM;
        if (kb[sc_bind[SH_BIND_TACTICAL]])       held |= SH_ACT_TACTICAL_FREEZE;
    }

    /* SDL2 GameController (Xbox / PlayStation) */
    if (s_pad) {
        int16_t lx = SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_LEFTX);
        int16_t ly = SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_LEFTY);
        int16_t ry = SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_RIGHTY);
        int16_t rt = SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
        int16_t lt = SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT);

        if (ly < -10000 || SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_DPAD_UP))    held |= SH_ACT_FORWARD;
        if (ly >  10000 || SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN))  held |= SH_ACT_BACKWARD;
        if (lx < -10000 || SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT))  held |= SH_ACT_TURN_LEFT;
        if (lx >  10000 || SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) held |= SH_ACT_TURN_RIGHT;
        if (ry < -12000) held |= SH_ACT_LOOK_UP;
        if (ry >  12000) held |= SH_ACT_LOOK_DOWN;
        if (rt > 8000 || SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_A))            held |= SH_ACT_FIRE_PRIMARY;
        if (lt > 8000 || SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_B))            held |= SH_ACT_FIRE_SECONDARY;
        if (SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_X))                         held |= SH_ACT_USE_DOOR_ITEM;
        if (SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_Y))                         held |= SH_ACT_CYCLE_TERM;
        if (SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_START))                     held |= SH_ACT_TACTICAL_FREEZE;
        if (SDL_GameControllerGetButton(s_pad, SDL_CONTROLLER_BUTTON_BACK))                      held |= SH_ACT_TOGGLE_5CAM;
    }

    state->actions_held    = held;
    state->actions_pressed = (held & (~s_prev_held)) | event_pressed;
    s_prev_held = held;
}
