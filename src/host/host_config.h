#ifndef SH_HOST_CONFIG_H
#define SH_HOST_CONFIG_H

#include <stdint.h>

/* 11 retail keyboard actions corresponding to HKCU Setup blob bytes [0x14..0x1E]. */
typedef enum HostKeyAction {
    HK_MOVE_FORWARD = 0,
    HK_MOVE_BACKWARD,
    HK_TURN_LEFT,
    HK_TURN_RIGHT,
    HK_FIRE_PRIMARY,
    HK_FIRE_SECONDARY,
    HK_USE_DOOR,
    HK_TACTICAL_CONFIRM,
    HK_PAUSE_BACK,
    HK_LOOK_MODIFIER,
    HK_AIM_MODIFIER,
    HK_ACTION_COUNT
} HostKeyAction;

/* Gamepad button / trigger source identifiers for user/hulk.ini. */
typedef enum HostGpButton {
    GP_NONE = 0,
    GP_A,
    GP_B,
    GP_X,
    GP_Y,
    GP_LB,
    GP_RB,
    GP_LT,
    GP_RT,
    GP_BACK,
    GP_START,
    GP_L3,
    GP_R3,
    GP_DPAD_UP,
    GP_DPAD_DOWN,
    GP_DPAD_LEFT,
    GP_DPAD_RIGHT
} HostGpButton;

typedef enum HostGpAction {
    GPA_FIRE_PRIMARY = 0,
    GPA_FIRE_SECONDARY,
    GPA_USE_DOOR,
    GPA_TACTICAL_CONFIRM,
    GPA_PAUSE_BACK,
    GPA_LOOK_MODIFIER,
    GPA_AIM_MODIFIER,
    GPA_CURSOR_LEFT_CLICK,
    GPA_CURSOR_RIGHT_CLICK,
    GPA_COUNT
} HostGpAction;

typedef struct HostConfig {
    char path[260];

    /* [Display] */
    int fullscreen;       /* 1 = borderless fullscreen, 0 = resizable window */
    int window_scale;     /* 1..8 (default 3 = 960x720) */
    int integer_scale;    /* 1 = exact integer 320x240 multiples, 0 = full 4:3 fit */

    /* [Audio] */
    int master_volume;    /* 0..100 */
    int music_volume;     /* 0..100 */
    int voice_volume;     /* 0..100 */
    int sfx_volume;       /* 0..100 */

    /* [Keyboard] */
    int     kb_preset_wasd;          /* 0 = retail, 1 = wasd */
    uint8_t kb_vk[HK_ACTION_COUNT];  /* resolved VK codes for Setup[0x14..0x1E] */
    int     kb_overridden;           /* non-zero if preset != retail or any key set */

    /* [Gamepad] */
    int   gp_enabled;
    float gp_deadzone;               /* 0.05 .. 0.80 */
    int   gp_right_stick_cursor;     /* 1 = right stick moves 320x240 cursor */
    float gp_cursor_speed;           /* 320x240 pixels/sec */
    HostGpButton gp_bind[GPA_COUNT];
} HostConfig;

extern HostConfig g_cfg;

/* Initialize g_cfg to clean 1996 retail defaults, auto-generate path if absent,
 * and parse any overrides from path. Safe to call before subsystems init. */
void host_config_load(const char *path);

/* Update the fullscreen key in-place inside g_cfg.path (preserving comments). */
void host_config_save_fullscreen(int fullscreen);

/* Apply configured keyboard bindings into a 48-byte HKCU Setup blob when live. */
void host_config_apply_keyboard_to_setup(uint8_t setup_cu[48]);

#endif /* SH_HOST_CONFIG_H */
