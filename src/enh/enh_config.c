/*
 * enh_config.c - [Enhanced] INI parser and atomic writer for user/hulk_enhanced.ini.
 */
#include "enh/enh_config.h"
#include "host/host_config.h"
#include "host/hostlog.h"

#include <windows.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

EnhConfig g_enh;

static char *trim_ws(char *s) {
    while (*s && isspace((unsigned char)*s)) ++s;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    return s;
}

static float clamp_f(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static int clamp_i(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static const char *filter_name(EnhTexFilter f) {
    switch (f) {
    case ENH_FILTER_SHARP_BILINEAR: return "sharp";
    case ENH_FILTER_LINEAR:         return "linear";
    default:                        return "nearest";
    }
}

static const char *light_name(EnhLightMode m) {
    return (m == ENH_LIGHT_SMOOTH) ? "smooth" : "palette";
}

static const char *pip_layout_name(EnhPipLayout l) {
    switch (l) {
    case ENH_PIP_TOP:   return "top";
    case ENH_PIP_SIDES: return "sides";
    default:            return "right_grid";
    }
}

static const char *pip_size_name(EnhPipSize s) {
    switch (s) {
    case ENH_PIP_SMALL: return "small";
    case ENH_PIP_LARGE: return "large";
    default:            return "medium";
    }
}

static const char *k_hk_ini_names[ENH_HK_COUNT] = {
    "hk_overlay", "hk_preset", "hk_pip_toggle", "hk_pip_layout",
    "hk_squad_1", "hk_squad_2", "hk_squad_3", "hk_squad_4", "hk_squad_5"
};

void enh_hotkeys_reset_defaults(void) {
    g_enh.hotkeys[ENH_HK_OVERLAY]    = (EnhHotkey){ VK_F10, 0 };
    g_enh.hotkeys[ENH_HK_PRESET]     = (EnhHotkey){ VK_F8,  0 };
    g_enh.hotkeys[ENH_HK_PIP_TOGGLE] = (EnhHotkey){ VK_F9,  0 };
    g_enh.hotkeys[ENH_HK_PIP_LAYOUT] = (EnhHotkey){ VK_F9,  ENH_MOD_SHIFT };
    g_enh.hotkeys[ENH_HK_SQUAD_1]    = (EnhHotkey){ VK_F1,  0 };
    g_enh.hotkeys[ENH_HK_SQUAD_2]    = (EnhHotkey){ VK_F2,  0 };
    g_enh.hotkeys[ENH_HK_SQUAD_3]    = (EnhHotkey){ VK_F3,  0 };
    g_enh.hotkeys[ENH_HK_SQUAD_4]    = (EnhHotkey){ VK_F4,  0 };
    g_enh.hotkeys[ENH_HK_SQUAD_5]    = (EnhHotkey){ VK_F5,  0 };
}

void enh_hotkey_to_display_name(EnhHotkey hk, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    if (hk.vk == 0) { snprintf(out, out_sz, "UNBOUND"); return; }
    char kn[32];
    host_vk_to_display_name(hk.vk, kn, sizeof(kn));
    snprintf(out, out_sz, "%s%s%s%s",
             (hk.mods & ENH_MOD_CTRL)  ? "CTRL+"  : "",
             (hk.mods & ENH_MOD_ALT)   ? "ALT+"   : "",
             (hk.mods & ENH_MOD_SHIFT) ? "SHIFT+" : "",
             kn);
}

void enh_hotkey_to_ini_name(EnhHotkey hk, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    if (hk.vk == 0) { snprintf(out, out_sz, "None"); return; }
    char kn[32];
    host_vk_to_ini_name(hk.vk, kn, sizeof(kn));
    snprintf(out, out_sz, "%s%s%s%s",
             (hk.mods & ENH_MOD_CTRL)  ? "Ctrl+"  : "",
             (hk.mods & ENH_MOD_ALT)   ? "Alt+"   : "",
             (hk.mods & ENH_MOD_SHIFT) ? "Shift+" : "",
             kn);
}

EnhHotkey enh_hotkey_parse(const char *str) {
    EnhHotkey hk = { 0, 0 };
    if (!str || !*str || _stricmp(str, "none") == 0 || _stricmp(str, "unbound") == 0) return hk;
    char buf[64];
    snprintf(buf, sizeof(buf), "%s", str);
    char *p = buf;
    for (;;) {
        char *plus = strchr(p, '+');
        if (!plus) {
            hk.vk = host_parse_vk_name(trim_ws(p));
            break;
        }
        *plus = '\0';
        char *tok = trim_ws(p);
        if (_stricmp(tok, "Ctrl") == 0 || _stricmp(tok, "Control") == 0) hk.mods |= ENH_MOD_CTRL;
        else if (_stricmp(tok, "Shift") == 0) hk.mods |= ENH_MOD_SHIFT;
        else if (_stricmp(tok, "Alt") == 0 || _stricmp(tok, "Menu") == 0) hk.mods |= ENH_MOD_ALT;
        p = plus + 1;
    }
    return hk;
}

uint8_t enh_current_mods(void) {
    uint8_t m = 0;
    if (GetKeyState(VK_SHIFT)   & 0x8000) m |= ENH_MOD_SHIFT;
    if (GetKeyState(VK_CONTROL) & 0x8000) m |= ENH_MOD_CTRL;
    if (GetKeyState(VK_MENU)    & 0x8000) m |= ENH_MOD_ALT;
    return m;
}

int enh_hotkey_matches(EnhHotkey hk, WPARAM wp) {
    if (hk.vk == 0) return 0;
    if ((uint8_t)wp != hk.vk) return 0;
    return (enh_current_mods() == hk.mods) ? 1 : 0;
}

static void enh_set_defaults(void) {
    memset(&g_enh, 0, sizeof(g_enh));
    g_enh.preset_enhanced    = 1;
    g_enh.gl_presenter       = 1;
    g_enh.gpu_3d             = 1;
    g_enh.widescreen         = 1;
    g_enh.fov_scale          = 1.00f;
    g_enh.hud_4_3_safe       = 0;
    g_enh.fixed_radar        = 0;
    g_enh.texture_filter     = ENH_FILTER_NEAREST;
    g_enh.lighting_mode      = ENH_LIGHT_PALETTE;
    g_enh.crt_scanlines      = 0;
    g_enh.vsync              = 1;
    g_enh.fps_cap            = 0;
    g_enh.camera_interp      = 1;
    g_enh.pip_enabled        = 1;
    g_enh.pip_layout         = ENH_PIP_RIGHT_GRID;
    g_enh.pip_size           = ENH_PIP_MEDIUM;
    g_enh.pip_visor_fx       = 0;
    g_enh.pip_keep_kia       = 1;
    g_enh.mouse_turn         = 1;
    g_enh.mouse_sensitivity  = 1.00f;
    g_enh.mouse_invert_y     = 0;
    g_enh.gamepad_twin_stick = 1;
    g_enh.no_auto_turn       = 0;
    g_enh.voice_lang         = ENH_VOICE_EN;
    enh_hotkeys_reset_defaults();
}

static void write_enhanced_section(FILE *fp) {
    fprintf(fp,
        "\n[Enhanced]\n"
        "# Master preset: enhanced (default) or authentic (100%% bit-exact 1996 320x240)\n"
        "# Press F8 in-game to toggle Enhanced / Authentic, F9 for PIP Cams, F10 for Settings Overlay.\n"
        "preset = %s\n"
        "gl_presenter = %d\n"
        "gpu_3d = %d\n"
        "widescreen = %d\n"
        "fov_scale = %.2f\n"
        "hud_4_3_safe = %d\n"
        "fixed_radar = %d\n"
        "# texture_filter: nearest (crisp pixel art), sharp (sharp-bilinear), linear\n"
        "texture_filter = %s\n"
        "# lighting_mode: palette (authentic 8-level LUT) or smooth\n"
        "lighting_mode = %s\n"
        "crt_scanlines = %d\n"
        "vsync = %d\n"
        "fps_cap = %d\n"
        "camera_interp = %d\n"
        "pip_enabled = %d\n"
        "# pip_layout: right_grid (2x2 top-right), top (4 across top), sides (2 left + 2 right); pip_size: small, medium, large\n"
        "pip_layout = %s\n"
        "pip_size = %s\n"
        "pip_visor_fx = %d\n"
        "pip_keep_kia = %d\n"
        "mouse_turn = %d\n"
        "mouse_sensitivity = %.2f\n"
        "mouse_invert_y = %d\n"
        "gamepad_twin_stick = %d\n"
        "no_auto_turn = %d\n"
        "# voice_lang: en (default) or jp (requires user\\extras\\voice_jp\\VOICEA.FF)\n"
        "voice_lang = %s\n",
        g_enh.preset_enhanced ? "enhanced" : "authentic",
        g_enh.gl_presenter,
        g_enh.gpu_3d,
        g_enh.widescreen,
        g_enh.fov_scale,
        g_enh.hud_4_3_safe,
        g_enh.fixed_radar,
        filter_name(g_enh.texture_filter),
        light_name(g_enh.lighting_mode),
        g_enh.crt_scanlines,
        g_enh.vsync,
        g_enh.fps_cap,
        g_enh.camera_interp,
        g_enh.pip_enabled,
        pip_layout_name(g_enh.pip_layout),
        pip_size_name(g_enh.pip_size),
        g_enh.pip_visor_fx,
        g_enh.pip_keep_kia,
        g_enh.mouse_turn,
        g_enh.mouse_sensitivity,
        g_enh.mouse_invert_y,
        g_enh.gamepad_twin_stick,
        g_enh.no_auto_turn,
        g_enh.voice_lang == ENH_VOICE_JP ? "jp" : "en");
    for (int i = 0; i < ENH_HK_COUNT; ++i) {
        char hbuf[48];
        enh_hotkey_to_ini_name(g_enh.hotkeys[i], hbuf, sizeof(hbuf));
        fprintf(fp, "%s = %s\n", k_hk_ini_names[i], hbuf);
    }
}

void enh_config_load(const char *path) {
    enh_set_defaults();
    if (!path || !*path) return;
    snprintf(g_enh.path, sizeof(g_enh.path), "%s", path);

    FILE *fp = fopen(path, "r");
    if (!fp) {
        FILE *app = fopen(path, "a");
        if (app) {
            write_enhanced_section(app);
            fclose(app);
        }
        return;
    }

    char section[64] = "";
    char line[512];
    int found_section = 0;

    while (fgets(line, sizeof(line), fp)) {
        for (char *p = line; *p; ++p) {
            if (*p == ';' || *p == '#') { *p = '\0'; break; }
        }
        char *s = trim_ws(line);
        if (*s == '\0') continue;
        if (*s == '[') {
            char *end = strchr(s, ']');
            if (end) {
                *end = '\0';
                snprintf(section, sizeof(section), "%s", trim_ws(s + 1));
                if (_stricmp(section, "Enhanced") == 0) found_section = 1;
            }
            continue;
        }
        if (_stricmp(section, "Enhanced") != 0) continue;

        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = trim_ws(s);
        char *val = trim_ws(eq + 1);

        if (_stricmp(key, "preset") == 0) {
            g_enh.preset_enhanced = (_stricmp(val, "authentic") == 0) ? 0 : 1;
        } else if (_stricmp(key, "gl_presenter") == 0) {
            g_enh.gl_presenter = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "gpu_3d") == 0) {
            g_enh.gpu_3d = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "widescreen") == 0) {
            g_enh.widescreen = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "fov_scale") == 0) {
            g_enh.fov_scale = clamp_f((float)atof(val), 0.75f, 1.35f);
        } else if (_stricmp(key, "hud_4_3_safe") == 0) {
            g_enh.hud_4_3_safe = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "fixed_radar") == 0) {
            g_enh.fixed_radar = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "texture_filter") == 0) {
            if (_stricmp(val, "linear") == 0) g_enh.texture_filter = ENH_FILTER_LINEAR;
            else if (_stricmp(val, "sharp") == 0) g_enh.texture_filter = ENH_FILTER_SHARP_BILINEAR;
            else g_enh.texture_filter = ENH_FILTER_NEAREST;
        } else if (_stricmp(key, "lighting_mode") == 0) {
            g_enh.lighting_mode = (_stricmp(val, "smooth") == 0) ? ENH_LIGHT_SMOOTH : ENH_LIGHT_PALETTE;
        } else if (_stricmp(key, "crt_scanlines") == 0) {
            g_enh.crt_scanlines = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "vsync") == 0) {
            g_enh.vsync = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "fps_cap") == 0) {
            int cap = atoi(val);
            g_enh.fps_cap = (cap <= 0) ? 0 : clamp_i(cap, 30, 240);
        } else if (_stricmp(key, "camera_interp") == 0) {
            g_enh.camera_interp = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "pip_enabled") == 0) {
            g_enh.pip_enabled = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "pip_layout") == 0) {
            if (_stricmp(val, "top") == 0) g_enh.pip_layout = ENH_PIP_TOP;
            else if (_stricmp(val, "sides") == 0) g_enh.pip_layout = ENH_PIP_SIDES;
            else g_enh.pip_layout = ENH_PIP_RIGHT_GRID;
        } else if (_stricmp(key, "pip_size") == 0) {
            if (_stricmp(val, "small") == 0) g_enh.pip_size = ENH_PIP_SMALL;
            else if (_stricmp(val, "large") == 0) g_enh.pip_size = ENH_PIP_LARGE;
            else g_enh.pip_size = ENH_PIP_MEDIUM;
        } else if (_stricmp(key, "pip_visor_fx") == 0) {
            g_enh.pip_visor_fx = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "pip_keep_kia") == 0) {
            g_enh.pip_keep_kia = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "mouse_turn") == 0) {
            g_enh.mouse_turn = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "mouse_sensitivity") == 0) {
            g_enh.mouse_sensitivity = clamp_f((float)atof(val), 0.20f, 4.00f);
        } else if (_stricmp(key, "mouse_invert_y") == 0) {
            g_enh.mouse_invert_y = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "gamepad_twin_stick") == 0) {
            g_enh.gamepad_twin_stick = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "no_auto_turn") == 0) {
            g_enh.no_auto_turn = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(key, "voice_lang") == 0) {
            g_enh.voice_lang = (_stricmp(val, "jp") == 0 || _stricmp(val, "ja") == 0 || _stricmp(val, "1") == 0)
                                   ? ENH_VOICE_JP : ENH_VOICE_EN;
        } else {
            for (int hi = 0; hi < ENH_HK_COUNT; ++hi) {
                if (_stricmp(key, k_hk_ini_names[hi]) == 0) {
                    g_enh.hotkeys[hi] = enh_hotkey_parse(val);
                    break;
                }
            }
        }
    }
    fclose(fp);

    if (!found_section && !g_host.deterministic && !g_host.replay_path[0]) {
        FILE *app = fopen(path, "a");
        if (app) {
            write_enhanced_section(app);
            fclose(app);
            hl_log("enh_cfg: appended default [Enhanced] section to %s", path);
        }
    }

    hl_log("enh_cfg: preset=%s gl=%d gpu3d=%d wide=%d filter=%s light=%s crt=%d vsync=%d interp=%d fixed_radar=%d no_auto_turn=%d pip=%d(%s/%s)",
           g_enh.preset_enhanced ? "enhanced" : "authentic",
           g_enh.gl_presenter, g_enh.gpu_3d, g_enh.widescreen,
           filter_name(g_enh.texture_filter), light_name(g_enh.lighting_mode),
           g_enh.crt_scanlines, g_enh.vsync, g_enh.camera_interp,
           g_enh.fixed_radar, g_enh.no_auto_turn,
           g_enh.pip_enabled, pip_layout_name(g_enh.pip_layout), pip_size_name(g_enh.pip_size));
}

void enh_config_save(void) {
    if (!g_enh.path[0] || g_host.deterministic || g_host.replay_path[0]) return;

    char tmp_path[300];
    snprintf(tmp_path, sizeof(tmp_path), "%s.enh.tmp", g_enh.path);
    FILE *out = fopen(tmp_path, "w");
    if (!out) return;

    FILE *in = fopen(g_enh.path, "r");
    int wrote_any = 0;
    if (in) {
        char line[512];
        int in_enh = 0;
        int pending_blanks = 0;
        while (fgets(line, sizeof(line), in)) {
            char copy[512];
            snprintf(copy, sizeof(copy), "%s", line);
            char *s = trim_ws(copy);
            if (*s == '[') {
                char *end = strchr(s, ']');
                if (end) {
                    *end = '\0';
                    in_enh = (_stricmp(trim_ws(s + 1), "Enhanced") == 0);
                }
                if (in_enh) continue;
            }
            if (in_enh) continue;
            if (*s == '\0') {
                if (wrote_any) ++pending_blanks;
                continue;
            }
            while (pending_blanks > 0) {
                fputc('\n', out);
                --pending_blanks;
            }
            fputs(line, out);
            wrote_any = 1;
        }
        fclose(in);
    }

    write_enhanced_section(out);
    fclose(out);
    MoveFileExA(tmp_path, g_enh.path, MOVEFILE_REPLACE_EXISTING);
}
