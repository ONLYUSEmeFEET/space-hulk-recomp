#ifndef SH_CONFIG_INI_H
#define SH_CONFIG_INI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum ShControlPreset {
    SH_CTRL_MODERN  = 0,
    SH_CTRL_CLASSIC = 1
} ShControlPreset;

typedef enum ShHudLayout {
    SH_HUD_SINGLE_VISOR      = 0, /* Authentic 1996 full-screen visor */
    SH_HUD_COMMAND_DECK_5CAM = 1  /* 1 primary + 4 live squadmate helmet-cams */
} ShHudLayout;

typedef enum ShKeyBindSlot {
    SH_BIND_FORWARD        = 0,
    SH_BIND_BACKWARD       = 1,
    SH_BIND_TURN_LEFT      = 2,
    SH_BIND_TURN_RIGHT     = 3,
    SH_BIND_LOOK_UP        = 4,
    SH_BIND_LOOK_DOWN      = 5,
    SH_BIND_FIRE_PRIMARY   = 6,
    SH_BIND_FIRE_SECONDARY = 7,
    SH_BIND_STRAFE_BURST   = 8,
    SH_BIND_USE            = 9,
    SH_BIND_TACTICAL       = 10,
    SH_BIND_CYCLE_TERM     = 11,
    SH_BIND_TOGGLE_5CAM    = 12,
    SH_BIND_COUNT          = 13
} ShKeyBindSlot;

typedef struct ShConfig {
    /* [video] */
    int window_width;
    int window_height;
    int fullscreen;
    int vsync;
    int integer_scale;
    int hi_res_mode;
    int smooth_camera;

    /* [audio] 0..100 */
    int master_volume;
    int music_volume;
    int sfx_volume;
    int voice_volume;

    /* [controls] */
    ShControlPreset control_preset;
    int             mouse_look;        /* Optional toggle: 0 = OFF, 1 = ON */
    float           mouse_sensitivity;
    int             invert_y;

    /* [keybinds] full remappable key names (SDL scancode names) */
    char key_binds[SH_BIND_COUNT][24];

    /* [hud] */
    ShHudLayout hud_layout;

    /* [paths] */
    char data_dir[256];
    char packs_dir[256];
    char saves_dir[256];
} ShConfig;

void sh_config_defaults(ShConfig *cfg);
void sh_config_reset_keybinds(ShConfig *cfg);
const char *sh_config_bind_label(int slot);
int  sh_config_load(const char *path, ShConfig *cfg);
int  sh_config_save(const char *path, const ShConfig *cfg);

#ifdef __cplusplus
}
#endif

#endif /* SH_CONFIG_INI_H */
