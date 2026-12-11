/*
 * config_ini.c – Portable local config.ini persistence (replaces Win95 registry
 *                key Software\Electronic Arts\Key Game\Space Hulk - VOTBA\1.4).
 */

#include "config_ini.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int clamp_i(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static char *trim_ws(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    return s;
}

static const char *const kBindIniKeys[SH_BIND_COUNT] = {
    "key_forward", "key_backward", "key_turn_left", "key_turn_right",
    "key_look_up", "key_look_down", "key_fire_primary", "key_fire_secondary",
    "key_strafe_burst", "key_use", "key_tactical", "key_cycle_term", "key_toggle_5cam"
};

static const char *const kBindLabels[SH_BIND_COUNT] = {
    "MOVE FORWARD", "MOVE BACKWARD", "TURN LEFT", "TURN RIGHT",
    "LOOK UP", "LOOK DOWN", "FIRE / STRIKE", "GRENADE / PARRY",
    "STRAFE / DESTR", "USE / DOOR", "TACTICAL MAP", "CYCLE MARINE", "5-CAM DECK HUD"
};

static const char *const kBindDefaults[SH_BIND_COUNT] = {
    "W", "S", "A", "D",
    "PageUp", "PageDown", "Space", "Tab",
    "Left Ctrl", "E", "M", "Q", "F5"
};

const char *sh_config_bind_label(int slot) {
    if (slot < 0 || slot >= SH_BIND_COUNT) return "";
    return kBindLabels[slot];
}

void sh_config_reset_keybinds(ShConfig *cfg) {
    if (!cfg) return;
    for (int i = 0; i < SH_BIND_COUNT; ++i) {
        snprintf(cfg->key_binds[i], sizeof(cfg->key_binds[i]), "%s", kBindDefaults[i]);
    }
}

void sh_config_defaults(ShConfig *cfg) {
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));
    cfg->window_width      = 1280;
    cfg->window_height     = 960;
    cfg->fullscreen        = 0;
    cfg->vsync             = 1;
    cfg->integer_scale     = 0;
    cfg->hi_res_mode       = 0;
    cfg->smooth_camera     = 1;
    cfg->master_volume     = 100;
    cfg->music_volume      = 80;
    cfg->sfx_volume        = 90;
    cfg->voice_volume      = 100;
    cfg->control_preset    = SH_CTRL_MODERN;
    cfg->mouse_look        = 0;
    cfg->mouse_sensitivity = 1.0f;
    cfg->invert_y          = 0;
    sh_config_reset_keybinds(cfg);
    cfg->hud_layout        = SH_HUD_SINGLE_VISOR;
    snprintf(cfg->data_dir,  sizeof(cfg->data_dir),  "data/HULKDATA");
    snprintf(cfg->packs_dir, sizeof(cfg->packs_dir), "packs");
    snprintf(cfg->saves_dir, sizeof(cfg->saves_dir), "saves");
}

int sh_config_load(const char *path, ShConfig *cfg) {
    if (!path || !cfg) return -1;
    sh_config_defaults(cfg);

    FILE *fp = fopen(path, "r");
    if (!fp) {
        /* Create default portable config.ini on first launch */
        (void)sh_config_save(path, cfg);
        return 1;
    }

    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        /* Discard remainder of overlong lines so they are never split into fake keys */
        if (strchr(line, '\n') == NULL && !feof(fp)) {
            int ch;
            while ((ch = fgetc(fp)) != '\n' && ch != EOF) {
            }
        }
        char *s = trim_ws(line);
        if (*s == '\0' || *s == '#' || *s == ';' || *s == '[') continue;
        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = trim_ws(s);
        char *val = trim_ws(eq + 1);

        if (_stricmp(key, "window_width") == 0) cfg->window_width = clamp_i(atoi(val), 320, 7680);
        else if (_stricmp(key, "window_height") == 0) cfg->window_height = clamp_i(atoi(val), 240, 4320);
        else if (_stricmp(key, "fullscreen") == 0) cfg->fullscreen = atoi(val) ? 1 : 0;
        else if (_stricmp(key, "vsync") == 0) cfg->vsync = atoi(val) ? 1 : 0;
        else if (_stricmp(key, "integer_scale") == 0) cfg->integer_scale = atoi(val) ? 1 : 0;
        else if (_stricmp(key, "hi_res_mode") == 0) cfg->hi_res_mode = atoi(val) ? 1 : 0;
        else if (_stricmp(key, "smooth_camera") == 0) cfg->smooth_camera = atoi(val) ? 1 : 0;
        else if (_stricmp(key, "master_volume") == 0) cfg->master_volume = clamp_i(atoi(val), 0, 100);
        else if (_stricmp(key, "music_volume") == 0) cfg->music_volume = clamp_i(atoi(val), 0, 100);
        else if (_stricmp(key, "sfx_volume") == 0) cfg->sfx_volume = clamp_i(atoi(val), 0, 100);
        else if (_stricmp(key, "voice_volume") == 0) cfg->voice_volume = clamp_i(atoi(val), 0, 100);
        else if (_stricmp(key, "control_preset") == 0) {
            cfg->control_preset = (_stricmp(val, "classic") == 0) ? SH_CTRL_CLASSIC : SH_CTRL_MODERN;
        } else if (_stricmp(key, "mouse_look") == 0) cfg->mouse_look = atoi(val) ? 1 : 0;
        else if (_stricmp(key, "mouse_sensitivity") == 0) {
            float f = (float)atof(val);
            if (f >= 0.1f && f <= 10.0f) cfg->mouse_sensitivity = f;
        } else if (_stricmp(key, "invert_y") == 0) cfg->invert_y = atoi(val) ? 1 : 0;
        else if (_stricmp(key, "hud_layout") == 0) {
            cfg->hud_layout = (_stricmp(val, "command_deck_5cam") == 0)
                                  ? SH_HUD_COMMAND_DECK_5CAM
                                  : SH_HUD_SINGLE_VISOR;
        } else if (_stricmp(key, "data_dir") == 0) snprintf(cfg->data_dir, sizeof(cfg->data_dir), "%s", val);
        else if (_stricmp(key, "packs_dir") == 0) snprintf(cfg->packs_dir, sizeof(cfg->packs_dir), "%s", val);
        else if (_stricmp(key, "saves_dir") == 0) snprintf(cfg->saves_dir, sizeof(cfg->saves_dir), "%s", val);
        else {
            for (int bi = 0; bi < SH_BIND_COUNT; ++bi) {
                if (_stricmp(key, kBindIniKeys[bi]) == 0 && val[0] != '\0') {
                    snprintf(cfg->key_binds[bi], sizeof(cfg->key_binds[bi]), "%s", val);
                    break;
                }
            }
        }
    }

    fclose(fp);
    return 0;
}

int sh_config_save(const char *path, const ShConfig *cfg) {
    if (!path || !cfg) return -1;
    FILE *fp = fopen(path, "w");
    if (!fp) return -2;

    fprintf(fp, "# Space Hulk: Vengeance of the Blood Angels – Windows 11 Recomp Config\n\n");
    fprintf(fp, "[video]\n");
    fprintf(fp, "window_width = %d\n", cfg->window_width);
    fprintf(fp, "window_height = %d\n", cfg->window_height);
    fprintf(fp, "fullscreen = %d\n", cfg->fullscreen);
    fprintf(fp, "vsync = %d\n", cfg->vsync);
    fprintf(fp, "integer_scale = %d\n", cfg->integer_scale);
    fprintf(fp, "hi_res_mode = %d\n", cfg->hi_res_mode);
    fprintf(fp, "smooth_camera = %d\n\n", cfg->smooth_camera);

    fprintf(fp, "[audio]\n");
    fprintf(fp, "master_volume = %d\n", cfg->master_volume);
    fprintf(fp, "music_volume = %d\n", cfg->music_volume);
    fprintf(fp, "sfx_volume = %d\n", cfg->sfx_volume);
    fprintf(fp, "voice_volume = %d\n\n", cfg->voice_volume);

    fprintf(fp, "[controls]\n");
    fprintf(fp, "control_preset = %s\n", cfg->control_preset == SH_CTRL_CLASSIC ? "classic" : "modern");
    fprintf(fp, "mouse_look = %d\n", cfg->mouse_look ? 1 : 0);
    fprintf(fp, "mouse_sensitivity = %.2f\n", cfg->mouse_sensitivity);
    fprintf(fp, "invert_y = %d\n\n", cfg->invert_y);

    fprintf(fp, "[keybinds]\n");
    for (int bi = 0; bi < SH_BIND_COUNT; ++bi) {
        fprintf(fp, "%s = %s\n", kBindIniKeys[bi], cfg->key_binds[bi]);
    }
    fprintf(fp, "\n");

    fprintf(fp, "[hud]\n");
    fprintf(fp, "hud_layout = %s\n\n",
            cfg->hud_layout == SH_HUD_COMMAND_DECK_5CAM ? "command_deck_5cam" : "single_visor");

    fprintf(fp, "[paths]\n");
    fprintf(fp, "data_dir = %s\n", cfg->data_dir);
    fprintf(fp, "packs_dir = %s\n", cfg->packs_dir);
    fprintf(fp, "saves_dir = %s\n", cfg->saves_dir);

    fclose(fp);
    return 0;
}
