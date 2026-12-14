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

    /* [Gameplay] */
    int   difficulty;                /* 0..255 (0=easy, 128=normal, 255=hard) */
    int   difficulty_overridden;
    int   skip_fmv;                  /* 1 = skip intro/cutscene TGV movies straight to menus */

    /* [Network] */
    int   net_enabled;               /* 0 = solo menus (default), 1 = retail MP menus */
    int   net_port;                  /* UDP port for host bind & LAN broadcast (default 23456) */
    char  net_connect_host[128];     /* optional direct IPv4/hostname for WAN/VPN join */
    int   net_connect_port;          /* optional remote port override (0 = use net_port) */
    char  net_player_name[20];       /* optional player name override (blank = OS username) */
} HostConfig;

extern HostConfig g_cfg;

/* Initialize g_cfg to clean 1996 retail defaults, auto-generate path if absent,
 * and parse any overrides from path. Safe to call before subsystems init. */
void host_config_load(const char *path);

/* Update the fullscreen key in-place inside g_cfg.path (preserving comments). */
void host_config_save_fullscreen(int fullscreen);

/* Parse "host" or "host:port" into g_cfg.net_connect_host / net_connect_port. */
void host_config_set_connect(const char *host_port);

/* Parse "easy"/"normal"/"hard" or "0".."255" into g_cfg.difficulty. */
void host_config_set_difficulty(const char *val);

/* Apply configured keyboard/difficulty overrides into a 48-byte HKCU Setup blob when live. */
void host_config_apply_keyboard_to_setup(uint8_t setup_cu[48]);
void host_config_apply_gameplay_to_setup(uint8_t setup_cu[48]);

/* Apply configured [Network] DirectPlay enable/provider GUID into a 104-byte HKLM Setup blob. */
void host_config_apply_network_to_setup(uint8_t setup_lm[0x68]);

/* Friendly key / gamepad button naming & live rebinding helpers. */
uint8_t     host_resolve_key_vk(uintptr_t wp, intptr_t lp);
void        host_vk_to_display_name(uint8_t vk, char *out, size_t out_sz);
void        host_vk_to_ini_name(uint8_t vk, char *out, size_t out_sz);
uint8_t     host_parse_vk_name(const char *s);
const char *host_gp_button_display_name(HostGpButton b);
const char *host_gp_button_ini_name(HostGpButton b);

/* Apply g_cfg settings live into guest memory and persist INI sections atomically. */
void host_config_sync_live_keyboard(void);
void host_config_sync_live_difficulty(void);
void host_config_reset_keyboard(int wasd_preset);
void host_config_reset_gamepad(void);
void host_config_save_controls(void);
void host_config_save_audio(void);
void host_config_save_gameplay(void);

#endif /* SH_HOST_CONFIG_H */
