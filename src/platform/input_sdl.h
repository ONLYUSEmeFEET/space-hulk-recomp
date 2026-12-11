#ifndef SH_INPUT_SDL_H
#define SH_INPUT_SDL_H

#include "config_ini.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum ShActionBit {
    SH_ACT_FORWARD        = 1u << 0,
    SH_ACT_BACKWARD       = 1u << 1,
    SH_ACT_TURN_LEFT      = 1u << 2,
    SH_ACT_TURN_RIGHT     = 1u << 3,
    SH_ACT_LOOK_UP        = 1u << 4,
    SH_ACT_LOOK_DOWN      = 1u << 5,
    SH_ACT_FINE_AIM       = 1u << 6,
    SH_ACT_FIRE_PRIMARY   = 1u << 7,
    SH_ACT_FIRE_SECONDARY = 1u << 8,  /* Grenade Launcher / Close Combat Parry */
    SH_ACT_STRAFE_BURST   = 1u << 9,  /* Assault Cannon 5-burst / Self-Destruct modifier */
    SH_ACT_USE_DOOR_ITEM  = 1u << 10, /* Open/Close/ChainFist/PickUp/Drop */
    SH_ACT_TACTICAL_FREEZE= 1u << 11, /* Freeze Time + Tactical Operations */
    SH_ACT_TACTICAL_LIVE  = 1u << 12, /* Tactical Operations without Freeze Time */
    SH_ACT_CYCLE_TERM     = 1u << 13, /* Next Terminator */
    SH_ACT_QUIT_MENU      = 1u << 14,
    SH_ACT_TOGGLE_5CAM    = 1u << 15  /* Toggle Single Visor <-> Squad Command Deck */
} ShActionBit;

typedef struct ShInputState {
    uint32_t actions_held;
    uint32_t actions_pressed; /* Rising edge on this poll */
    float    mouse_dx;        /* Bounded yaw delta in modern preset */
    float    mouse_dy;        /* Bounded pitch delta in modern preset */
    int      mouse_x;         /* Window-space cursor for Tactical Map */
    int      mouse_y;
    int      mouse_left_down;
    int      mouse_right_down;
    int      mouse_left_clicked;
    int      mouse_right_clicked;
    int      click_x;          /* Latched window-space X at click time */
    int      click_y;          /* Latched window-space Y at click time */
    int      tac_mouse_valid;  /* 1 if click/mouse is inside rendered framebuffer */
    int      tac_mouse_fb_x;   /* Framebuffer-space cursor X for Tactical Map */
    int      tac_mouse_fb_y;   /* Framebuffer-space cursor Y for Tactical Map */
    int      tac_fb_w;         /* Active software framebuffer width (320 or 640) */
    int      tac_fb_h;         /* Active software framebuffer height (240 or 480) */
    int      quit_requested;
    int      window_resized;
    int      new_width;
    int      new_height;
    char     last_key_name[24]; /* Captured key name for in-game Key Remapping UI */
} ShInputState;

int  sh_input_init(void);
void sh_input_shutdown(void);
void sh_input_poll(const ShConfig *cfg, ShInputState *state);

#ifdef __cplusplus
}
#endif

#endif /* SH_INPUT_SDL_H */
