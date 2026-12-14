/*
 * host_config.c - readable user/hulk.ini configuration for display, audio mixer,
 * remappable keyboard controls, and SDL2 gamepad bindings.
 *
 * Always bypassed in --deterministic / --replay runs so bit-exact replay parity
 * against unmodified HULKW95.EXE is permanently preserved.
 */
#include "host/host_config.h"
#include "host/hostlog.h"
#include "host/shims.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

HostConfig g_cfg;

/* Exact 1996 retail HULKSET.EXE defaults (Setup[0x14..0x1E]). */
static const uint8_t k_retail_vk[HK_ACTION_COUNT] = {
    0x26, /* HK_MOVE_FORWARD     VK_UP      */
    0x28, /* HK_MOVE_BACKWARD    VK_DOWN    */
    0x25, /* HK_TURN_LEFT        VK_LEFT    */
    0x27, /* HK_TURN_RIGHT       VK_RIGHT   */
    0x20, /* HK_FIRE_PRIMARY     VK_SPACE   */
    0x09, /* HK_FIRE_SECONDARY   VK_TAB     */
    0x08, /* HK_USE_DOOR         VK_BACK    */
    0x0D, /* HK_TACTICAL_CONFIRM VK_RETURN  */
    0x1B, /* HK_PAUSE_BACK       VK_ESCAPE  */
    0x10, /* HK_LOOK_MODIFIER    VK_SHIFT   */
    0x11, /* HK_AIM_MODIFIER     VK_CONTROL */
};

/* Modern WASD preset (opt-in via preset = wasd). */
static const uint8_t k_wasd_vk[HK_ACTION_COUNT] = {
    'W',  /* HK_MOVE_FORWARD     */
    'S',  /* HK_MOVE_BACKWARD    */
    'A',  /* HK_TURN_LEFT        */
    'D',  /* HK_TURN_RIGHT       */
    0x20, /* HK_FIRE_PRIMARY     VK_SPACE   */
    'Q',  /* HK_FIRE_SECONDARY   */
    'E',  /* HK_USE_DOOR         */
    0x0D, /* HK_TACTICAL_CONFIRM VK_RETURN  */
    0x1B, /* HK_PAUSE_BACK       VK_ESCAPE  */
    0x10, /* HK_LOOK_MODIFIER    VK_SHIFT   */
    0x11, /* HK_AIM_MODIFIER     VK_CONTROL */
};

static void set_defaults(void) {
    memset(&g_cfg, 0, sizeof(g_cfg));
    g_cfg.fullscreen = 1;
    g_cfg.window_scale = 3;
    g_cfg.integer_scale = 0;

    g_cfg.master_volume = 100;
    g_cfg.music_volume = 100;
    g_cfg.voice_volume = 100;
    g_cfg.sfx_volume = 100;

    g_cfg.kb_preset_wasd = 0;
    memcpy(g_cfg.kb_vk, k_retail_vk, sizeof(k_retail_vk));
    g_cfg.kb_overridden = 0;

    g_cfg.gp_enabled = 1;
    g_cfg.gp_deadzone = 0.25f;
    g_cfg.gp_right_stick_cursor = 1;
    g_cfg.gp_cursor_speed = 180.0f;
    g_cfg.gp_bind[GPA_FIRE_PRIMARY]       = GP_RT;
    g_cfg.gp_bind[GPA_FIRE_SECONDARY]     = GP_LT;
    g_cfg.gp_bind[GPA_USE_DOOR]           = GP_X;
    g_cfg.gp_bind[GPA_TACTICAL_CONFIRM]   = GP_Y;
    g_cfg.gp_bind[GPA_PAUSE_BACK]         = GP_START;
    g_cfg.gp_bind[GPA_LOOK_MODIFIER]      = GP_LB;
    g_cfg.gp_bind[GPA_AIM_MODIFIER]       = GP_RB;
    g_cfg.gp_bind[GPA_CURSOR_LEFT_CLICK]  = GP_A;
    g_cfg.gp_bind[GPA_CURSOR_RIGHT_CLICK] = GP_B;

    g_cfg.difficulty = 128;
    g_cfg.difficulty_overridden = 0;
    g_cfg.skip_fmv = 0;

    g_cfg.net_enabled = 0;
    g_cfg.net_port = 23456;
    g_cfg.net_connect_host[0] = '\0';
    g_cfg.net_connect_port = 0;
    g_cfg.net_player_name[0] = '\0';
}

static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) ++s;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    return s;
}

static int clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint8_t parse_vk(const char *s) {
    if (!s || !*s) return 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        unsigned long v = strtoul(s, NULL, 16);
        return (v >= 1 && v <= 0xFE) ? (uint8_t)v : 0;
    }
    if (s[1] == '\0') {
        unsigned char c = (unsigned char)toupper((unsigned char)s[0]);
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return (uint8_t)c;
    }
    static const struct { const char *name; uint8_t vk; } k_map[] = {
        { "Up",        0x26 }, { "Down",      0x28 }, { "Left",     0x25 }, { "Right",    0x27 },
        { "Space",     0x20 }, { "Tab",       0x09 }, { "Backspace",0x08 }, { "Back",     0x08 },
        { "Enter",     0x0D }, { "Return",    0x0D }, { "Escape",   0x1B }, { "Esc",      0x1B },
        { "Shift",     0x10 }, { "LShift",    0xA0 }, { "RShift",   0xA1 },
        { "Ctrl",      0x11 }, { "Control",   0x11 },
        { "LCtrl",     0xA2 }, { "LControl",  0xA2 }, { "RCtrl",    0xA3 }, { "RControl", 0xA3 },
        { "Alt",       0x12 }, { "Menu",      0x12 },
        { "LAlt",      0xA4 }, { "LMenu",     0xA4 }, { "RAlt",     0xA5 }, { "RMenu",    0xA5 },
        { "Pause",     0x13 }, { "CapsLock",  0x14 },
        { "PageUp",    0x21 }, { "PgUp",      0x21 }, { "PageDown", 0x22 }, { "PgDn",     0x22 },
        { "End",       0x23 }, { "Home",      0x24 }, { "Insert",   0x2D }, { "Ins",      0x2D },
        { "Delete",    0x2E }, { "Del",       0x2E },
        { "Num0",      0x60 }, { "Num1",      0x61 }, { "Num2",     0x62 }, { "Num3",     0x63 },
        { "Num4",      0x64 }, { "Num5",      0x65 }, { "Num6",     0x66 }, { "Num7",     0x67 },
        { "Num8",      0x68 }, { "Num9",      0x69 }, { "NumMul",   0x6A }, { "NumAdd",   0x6B },
        { "NumSub",    0x6D }, { "NumDec",    0x6E }, { "NumDiv",   0x6F },
        { "F1",        0x70 }, { "F2",        0x71 }, { "F3",       0x72 }, { "F4",       0x73 },
        { "F5",        0x74 }, { "F6",        0x75 }, { "F7",       0x76 }, { "F8",       0x77 },
        { "F9",        0x78 }, { "F10",       0x79 }, { "F11",      0x7A }, { "F12",      0x7B },
        { "Semicolon", 0xBA }, { "Equals",    0xBB }, { "Comma",    0xBC }, { "Minus",    0xBD },
        { "Period",    0xBE }, { "Slash",     0xBF }, { "Grave",    0xC0 }, { "Tilde",    0xC0 },
        { "LBracket",  0xDB }, { "Backslash", 0xDC }, { "RBracket", 0xDD }, { "Quote",    0xDE },
    };
    for (size_t i = 0; i < sizeof(k_map) / sizeof(k_map[0]); ++i) {
        if (_stricmp(s, k_map[i].name) == 0) return k_map[i].vk;
    }
    return 0;
}

static HostGpButton parse_gp_button(const char *s, HostGpButton fallback) {
    if (!s || !*s) return fallback;
    static const struct { const char *name; HostGpButton btn; } k_map[] = {
        { "None",      GP_NONE },
        { "A",         GP_A },         { "Cross",     GP_A },
        { "B",         GP_B },         { "Circle",    GP_B },
        { "X",         GP_X },         { "Square",    GP_X },
        { "Y",         GP_Y },         { "Triangle",  GP_Y },
        { "LB",        GP_LB },        { "L1",        GP_LB },
        { "RB",        GP_RB },        { "R1",        GP_RB },
        { "LT",        GP_LT },        { "L2",        GP_LT },
        { "RT",        GP_RT },        { "R2",        GP_RT },
        { "Back",      GP_BACK },      { "Select",    GP_BACK }, { "View", GP_BACK },
        { "Start",     GP_START },     { "Menu",      GP_START }, { "Options", GP_START },
        { "L3",        GP_L3 },        { "LeftStick", GP_L3 },
        { "R3",        GP_R3 },        { "RightStick",GP_R3 },
        { "DpadUp",    GP_DPAD_UP },   { "DpadDown",  GP_DPAD_DOWN },
        { "DpadLeft",  GP_DPAD_LEFT }, { "DpadRight", GP_DPAD_RIGHT },
    };
    for (size_t i = 0; i < sizeof(k_map) / sizeof(k_map[0]); ++i) {
        if (_stricmp(s, k_map[i].name) == 0) return k_map[i].btn;
    }
    return fallback;
}

static void write_default_ini(const char *path) {
    FILE *fp = fopen(path, "w");
    if (!fp) {
        hl_log("cfg: cannot write default config %s", path);
        return;
    }
    fputs(
        "; Space Hulk: Vengeance of the Blood Angels - Host Configuration\n"
        "; Auto-generated with 1996 retail defaults. Edit any value and restart\n"
        "; (press Alt+Enter in-game to toggle fullscreen/windowed live).\n"
        "; Delete this file to regenerate clean defaults.\n"
        "\n"
        "[Display]\n"
        "; 1 = borderless fullscreen (default), 0 = resizable window\n"
        "fullscreen = 1\n"
        "; Window scale multiplier when fullscreen = 0 (1..8, default 3 = 960x720)\n"
        "window_scale = 3\n"
        "; 1 = exact integer scaling (crisp 320x240 multiples with letterboxing), 0 = full 4:3 fit\n"
        "integer_scale = 0\n"
        "\n"
        "[Audio]\n"
        "; Host mixer volume multipliers (0..100, default 100)\n"
        "master_volume = 100\n"
        "music_volume = 100\n"
        "voice_volume = 100\n"
        "sfx_volume = 100\n"
        "\n"
        "[Keyboard]\n"
        "; Preset: \"retail\" (1996 defaults: Arrows, Space, Tab, Backspace, Enter, Esc, Shift, Ctrl)\n"
        ";     or  \"wasd\"   (W/S/A/D movement, Space=Primary, Q=Secondary, E=Use/Door, Enter, Esc, Shift, Ctrl)\n"
        "preset = retail\n"
        "\n"
        "; Individual key overrides (leave blank to use the selected preset).\n"
        "; Valid names: Up, Down, Left, Right, Space, Tab, Backspace, Enter, Escape,\n"
        "; Shift, Ctrl, Alt, A..Z, 0..9, F1..F12, Num0..Num9, Insert, Delete, Home,\n"
        "; End, PageUp, PageDown, Comma, Period, Slash, Semicolon, Quote, LBracket,\n"
        "; RBracket, Minus, Equals, or hex VK code (e.g. 0x20).\n"
        "move_forward =\n"
        "move_backward =\n"
        "turn_left =\n"
        "turn_right =\n"
        "fire_primary =\n"
        "fire_secondary =\n"
        "use_door =\n"
        "tactical_confirm =\n"
        "pause_back =\n"
        "look_modifier =\n"
        "aim_modifier =\n"
        "\n"
        "[Gamepad]\n"
        "; 1 = enable SDL2 GameController support (Xbox, PlayStation, Switch), 0 = disable\n"
        "enabled = 1\n"
        "; Analog stick deadzone (0.05..0.80, default 0.25)\n"
        "deadzone = 0.25\n"
        "; 1 = Right Stick moves the in-game mouse cursor (menus & tactical map), 0 = off\n"
        "right_stick_cursor = 1\n"
        "; Right Stick cursor speed in 320x240 pixels per second (40..600, default 180)\n"
        "cursor_speed = 180\n"
        "\n"
        "; Left Stick and D-Pad always control movement/turning and menu navigation.\n"
        "; Button names: A/Cross, B/Circle, X/Square, Y/Triangle, LB/L1, RB/R1,\n"
        "; LT/L2, RT/R2, Back/Select, Start/Options, L3, R3, DpadUp, DpadDown,\n"
        "; DpadLeft, DpadRight, None\n"
        "btn_fire_primary = RT\n"
        "btn_fire_secondary = LT\n"
        "btn_use_door = X\n"
        "btn_tactical_confirm = Y\n"
        "btn_pause_back = Start\n"
        "btn_look_modifier = LB\n"
        "btn_aim_modifier = RB\n"
        "btn_cursor_left_click = A\n"
        "btn_cursor_right_click = B\n"
        "\n"
        "[Gameplay]\n"
        "; Retail HULKSET.EXE difficulty slider: easy (0), normal (128, default), hard (255),\n"
        "; or any integer 0..255. In multiplayer, the host's difficulty governs the match.\n"
        "difficulty = normal\n"
        "; 1 = skip intro and transition FMV movies to jump straight into menus (0 = play FMVs)\n"
        "skip_fmv = 0\n"
        "\n"
        "[Network]\n"
        "; 0 = standard solo Librarium menus (default), 1 = enable vanilla DirectPlay/UDP multiplayer menus\n"
        "; (can also be enabled per launch via --netplay or --connect <ip>)\n"
        "enabled = 0\n"
        "; UDP port for hosting and LAN discovery (1024..65535, default 23456)\n"
        "port = 23456\n"
        "; Optional remote host IPv4 or hostname[:port] for Internet/VPN play (blank = LAN + localhost auto-discovery)\n"
        "connect_host =\n"
        "; Optional player name up to 18 chars (blank = Windows username)\n"
        "player_name =\n",
        fp);
    fclose(fp);
    hl_log("cfg: created default %s", path);
}

void host_config_load(const char *path) {
    set_defaults();
    if (!path || !*path) return;
    snprintf(g_cfg.path, sizeof(g_cfg.path), "%s", path);

    FILE *fp = fopen(path, "r");
    if (!fp) {
        write_default_ini(path);
        return;
    }

    uint8_t overrides[HK_ACTION_COUNT];
    uint8_t has_override[HK_ACTION_COUNT];
    memset(overrides, 0, sizeof(overrides));
    memset(has_override, 0, sizeof(has_override));
    char section[64] = "";
    char line[512];

    while (fgets(line, sizeof(line), fp)) {
        /* Strip comments starting with ';' or '#'. */
        for (char *p = line; *p; ++p) {
            if (*p == ';' || *p == '#') { *p = '\0'; break; }
        }
        char *s = trim(line);
        if (*s == '\0') continue;
        if (*s == '[') {
            char *end = strchr(s, ']');
            if (end) {
                *end = '\0';
                snprintf(section, sizeof(section), "%s", trim(s + 1));
            }
            continue;
        }
        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = trim(s);
        char *val = trim(eq + 1);

        if (_stricmp(section, "Display") == 0) {
            if (_stricmp(key, "fullscreen") == 0)         g_cfg.fullscreen = atoi(val) != 0 ? 1 : 0;
            else if (_stricmp(key, "window_scale") == 0)  g_cfg.window_scale = clamp_int(atoi(val), 1, 8);
            else if (_stricmp(key, "integer_scale") == 0) g_cfg.integer_scale = atoi(val) != 0 ? 1 : 0;
        } else if (_stricmp(section, "Audio") == 0) {
            if (_stricmp(key, "master_volume") == 0)      g_cfg.master_volume = clamp_int(atoi(val), 0, 100);
            else if (_stricmp(key, "music_volume") == 0)  g_cfg.music_volume = clamp_int(atoi(val), 0, 100);
            else if (_stricmp(key, "voice_volume") == 0)  g_cfg.voice_volume = clamp_int(atoi(val), 0, 100);
            else if (_stricmp(key, "sfx_volume") == 0)    g_cfg.sfx_volume = clamp_int(atoi(val), 0, 100);
        } else if (_stricmp(section, "Keyboard") == 0) {
            if (_stricmp(key, "preset") == 0) {
                if (_stricmp(val, "wasd") == 0) {
                    g_cfg.kb_preset_wasd = 1;
                    g_cfg.kb_overridden = 1;
                } else {
                    g_cfg.kb_preset_wasd = 0;
                }
            } else {
                static const char *const k_keys[HK_ACTION_COUNT] = {
                    "move_forward", "move_backward", "turn_left", "turn_right",
                    "fire_primary", "fire_secondary", "use_door",
                    "tactical_confirm", "pause_back", "look_modifier", "aim_modifier"
                };
                for (int i = 0; i < HK_ACTION_COUNT; ++i) {
                    if (_stricmp(key, k_keys[i]) == 0 && *val) {
                        if (_stricmp(val, "none") == 0 || _stricmp(val, "unbound") == 0) {
                            overrides[i] = 0;
                            has_override[i] = 1;
                            g_cfg.kb_overridden = 1;
                        } else {
                            uint8_t vk = parse_vk(val);
                            if (vk != 0) {
                                overrides[i] = vk;
                                has_override[i] = 1;
                                g_cfg.kb_overridden = 1;
                            } else {
                                hl_log("cfg: unknown key '%s' for %s (ignored)", val, key);
                            }
                        }
                        break;
                    }
                }
            }
        } else if (_stricmp(section, "Gamepad") == 0) {
            if (_stricmp(key, "enabled") == 0) g_cfg.gp_enabled = atoi(val) != 0 ? 1 : 0;
            else if (_stricmp(key, "deadzone") == 0) {
                float dz = (float)atof(val);
                if (dz < 0.05f) dz = 0.05f;
                if (dz > 0.80f) dz = 0.80f;
                g_cfg.gp_deadzone = dz;
            } else if (_stricmp(key, "right_stick_cursor") == 0) {
                g_cfg.gp_right_stick_cursor = atoi(val) != 0 ? 1 : 0;
            } else if (_stricmp(key, "cursor_speed") == 0) {
                float sp = (float)atof(val);
                if (sp < 40.0f) sp = 40.0f;
                if (sp > 600.0f) sp = 600.0f;
                g_cfg.gp_cursor_speed = sp;
            } else {
                static const char *const k_gp[GPA_COUNT] = {
                    "btn_fire_primary", "btn_fire_secondary", "btn_use_door",
                    "btn_tactical_confirm", "btn_pause_back",
                    "btn_look_modifier", "btn_aim_modifier",
                    "btn_cursor_left_click", "btn_cursor_right_click"
                };
                for (int i = 0; i < GPA_COUNT; ++i) {
                    if (_stricmp(key, k_gp[i]) == 0) {
                        g_cfg.gp_bind[i] = parse_gp_button(val, g_cfg.gp_bind[i]);
                        break;
                    }
                }
            }
        } else if (_stricmp(section, "Gameplay") == 0) {
            if (_stricmp(key, "difficulty") == 0 && *val) {
                host_config_set_difficulty(val);
            } else if (_stricmp(key, "skip_fmv") == 0) {
                g_cfg.skip_fmv = atoi(val) != 0 ? 1 : 0;
            }
        } else if (_stricmp(section, "Network") == 0) {
            if (_stricmp(key, "enabled") == 0) {
                g_cfg.net_enabled = atoi(val) != 0 ? 1 : 0;
            } else if (_stricmp(key, "port") == 0 && *val) {
                g_cfg.net_port = clamp_int(atoi(val), 1024, 65535);
            } else if (_stricmp(key, "connect_host") == 0 && *val) {
                host_config_set_connect(val);
            } else if (_stricmp(key, "player_name") == 0 && *val) {
                snprintf(g_cfg.net_player_name, sizeof(g_cfg.net_player_name), "%.18s", val);
            }
        }
    }
    fclose(fp);

    /* Resolve final keyboard table: preset first, then explicit per-key overrides. */
    memcpy(g_cfg.kb_vk, g_cfg.kb_preset_wasd ? k_wasd_vk : k_retail_vk, sizeof(g_cfg.kb_vk));
    for (int i = 0; i < HK_ACTION_COUNT; ++i) {
        if (has_override[i]) g_cfg.kb_vk[i] = overrides[i];
    }

    hl_log("cfg: loaded %s (fs=%d scale=%d int_scale=%d vol=%d/%d/%d/%d kb=%s gp=%d diff=%d net=%d port=%d)",
           path, g_cfg.fullscreen, g_cfg.window_scale, g_cfg.integer_scale,
           g_cfg.master_volume, g_cfg.music_volume, g_cfg.voice_volume, g_cfg.sfx_volume,
           g_cfg.kb_preset_wasd ? "wasd" : (g_cfg.kb_overridden ? "custom" : "retail"),
           g_cfg.gp_enabled, g_cfg.difficulty, g_cfg.net_enabled, g_cfg.net_port);
}

void host_config_save_fullscreen(int fullscreen) {
    g_cfg.fullscreen = fullscreen ? 1 : 0;
    if (!g_cfg.path[0] || g_host.deterministic || g_host.replay_path[0]) return;

    FILE *in = fopen(g_cfg.path, "r");
    if (!in) {
        write_default_ini(g_cfg.path);
        in = fopen(g_cfg.path, "r");
        if (!in) return;
    }

    char tmp_path[300];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", g_cfg.path);
    FILE *out = fopen(tmp_path, "w");
    if (!out) {
        fclose(in);
        return;
    }

    char line[512];
    int in_display = 0;
    int replaced = 0;
    while (fgets(line, sizeof(line), in)) {
        char copy[512];
        snprintf(copy, sizeof(copy), "%s", line);
        char *s = trim(copy);
        if (*s == '[') {
            char *end = strchr(s, ']');
            if (end) {
                *end = '\0';
                in_display = (_stricmp(trim(s + 1), "Display") == 0);
            }
            fputs(line, out);
            continue;
        }
        if (in_display && !replaced && _strnicmp(s, "fullscreen", 10) == 0) {
            char *after = s + 10;
            while (*after && isspace((unsigned char)*after)) ++after;
            if (*after == '=') {
                fprintf(out, "fullscreen = %d\n", g_cfg.fullscreen);
                replaced = 1;
                continue;
            }
        }
        fputs(line, out);
    }
    fclose(in);
    fclose(out);

    if (replaced) {
        remove(g_cfg.path);
        rename(tmp_path, g_cfg.path);
    } else {
        remove(tmp_path);
    }
}

void host_config_set_connect(const char *host_port) {
    if (!host_port || !*host_port) {
        g_cfg.net_connect_host[0] = '\0';
        g_cfg.net_connect_port = 0;
        return;
    }
    const char *colon = strrchr(host_port, ':');
    if (colon && colon > host_port && isdigit((unsigned char)colon[1])) {
        size_t hlen = (size_t)(colon - host_port);
        if (hlen >= sizeof(g_cfg.net_connect_host)) hlen = sizeof(g_cfg.net_connect_host) - 1;
        memcpy(g_cfg.net_connect_host, host_port, hlen);
        g_cfg.net_connect_host[hlen] = '\0';
        g_cfg.net_connect_port = clamp_int(atoi(colon + 1), 1024, 65535);
    } else {
        snprintf(g_cfg.net_connect_host, sizeof(g_cfg.net_connect_host), "%s", host_port);
        g_cfg.net_connect_port = 0;
    }
}

void host_config_set_difficulty(const char *val) {
    if (!val || !*val) return;
    if (_stricmp(val, "easy") == 0) {
        g_cfg.difficulty = 0;
    } else if (_stricmp(val, "normal") == 0) {
        g_cfg.difficulty = 128;
    } else if (_stricmp(val, "hard") == 0) {
        g_cfg.difficulty = 255;
    } else {
        g_cfg.difficulty = clamp_int(atoi(val), 0, 255);
    }
    g_cfg.difficulty_overridden = 1;
}

void host_config_apply_keyboard_to_setup(uint8_t setup_cu[48]) {
    if (!setup_cu) return;
    if (g_host.deterministic || g_host.replay_path[0] || g_host.is_setup) return;
    if (!g_cfg.kb_overridden) return;
    memcpy(setup_cu + 0x14, g_cfg.kb_vk, HK_ACTION_COUNT);
}

void host_config_apply_gameplay_to_setup(uint8_t setup_cu[48]) {
    if (!setup_cu) return;
    if (g_host.deterministic || g_host.replay_path[0] || g_host.is_setup) return;
    if (!g_cfg.difficulty_overridden) return;
    uint32_t d = (uint32_t)clamp_int(g_cfg.difficulty, 0, 255);
    memcpy(setup_cu, &d, sizeof(d));
}

void host_config_apply_network_to_setup(uint8_t setup_lm[0x68]) {
    if (!setup_lm) return;
    if (g_host.deterministic || g_host.replay_path[0] || g_host.is_setup) {
        setup_lm[0x64] = 0;
        return;
    }
    if (g_cfg.net_enabled) {
        /* Deterministic UDP Service Provider GUID: {5348554C-4B55-4450-9001-000000000001} */
        static const uint8_t k_udp_sp_guid[16] = {
            0x4C, 0x55, 0x48, 0x53, 0x55, 0x4B, 0x50, 0x44,
            0x90, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01
        };
        memcpy(setup_lm + 0x04, k_udp_sp_guid, sizeof(k_udp_sp_guid));
        setup_lm[0x64] = 1;
    } else {
        setup_lm[0x64] = 0;
    }
}

uint8_t host_resolve_key_vk(uintptr_t wp, intptr_t lp) {
    UINT vk = (UINT)(wp & 0xFFu);
    if (vk == VK_CONTROL) {
        return ((lp & ((intptr_t)1 << 24)) != 0) ? (uint8_t)VK_RCONTROL : (uint8_t)VK_LCONTROL;
    }
    if (vk == VK_MENU) {
        return ((lp & ((intptr_t)1 << 24)) != 0) ? (uint8_t)VK_RMENU : (uint8_t)VK_LMENU;
    }
    if (vk == VK_SHIFT) {
        UINT sc = (UINT)(((uintptr_t)lp >> 16) & 0xFFu);
        UINT ex = MapVirtualKeyA(sc, MAPVK_VSC_TO_VK_EX);
        if (ex == VK_LSHIFT || ex == VK_RSHIFT) return (uint8_t)ex;
        return (uint8_t)VK_LSHIFT;
    }
    return (uint8_t)vk;
}

uint8_t host_parse_vk_name(const char *s) {
    return parse_vk(s);
}

void host_vk_to_display_name(uint8_t vk, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    if (vk == 0) { snprintf(out, out_sz, "UNBOUND"); return; }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        snprintf(out, out_sz, "%c", (char)vk);
        return;
    }
    if (vk >= VK_F1 && vk <= VK_F12) {
        snprintf(out, out_sz, "F%d", (int)(vk - VK_F1 + 1));
        return;
    }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) {
        snprintf(out, out_sz, "NUM %d", (int)(vk - VK_NUMPAD0));
        return;
    }
    switch (vk) {
    case VK_UP:       snprintf(out, out_sz, "UP");        return;
    case VK_DOWN:     snprintf(out, out_sz, "DOWN");      return;
    case VK_LEFT:     snprintf(out, out_sz, "LEFT");      return;
    case VK_RIGHT:    snprintf(out, out_sz, "RIGHT");     return;
    case VK_SPACE:    snprintf(out, out_sz, "SPACE");     return;
    case VK_TAB:      snprintf(out, out_sz, "TAB");       return;
    case VK_BACK:     snprintf(out, out_sz, "BACKSPACE"); return;
    case VK_RETURN:   snprintf(out, out_sz, "ENTER");     return;
    case VK_ESCAPE:   snprintf(out, out_sz, "ESC");       return;
    case VK_SHIFT:    snprintf(out, out_sz, "SHIFT");     return;
    case VK_LSHIFT:   snprintf(out, out_sz, "L-SHIFT");   return;
    case VK_RSHIFT:   snprintf(out, out_sz, "R-SHIFT");   return;
    case VK_CONTROL:  snprintf(out, out_sz, "CTRL");      return;
    case VK_LCONTROL: snprintf(out, out_sz, "L-CTRL");    return;
    case VK_RCONTROL: snprintf(out, out_sz, "R-CTRL");    return;
    case VK_MENU:     snprintf(out, out_sz, "ALT");       return;
    case VK_LMENU:    snprintf(out, out_sz, "L-ALT");     return;
    case VK_RMENU:    snprintf(out, out_sz, "R-ALT");     return;
    case VK_PAUSE:    snprintf(out, out_sz, "PAUSE");     return;
    case VK_CAPITAL:  snprintf(out, out_sz, "CAPS LOCK"); return;
    case VK_PRIOR:    snprintf(out, out_sz, "PAGE UP");   return;
    case VK_NEXT:     snprintf(out, out_sz, "PAGE DOWN"); return;
    case VK_END:      snprintf(out, out_sz, "END");       return;
    case VK_HOME:     snprintf(out, out_sz, "HOME");      return;
    case VK_INSERT:   snprintf(out, out_sz, "INSERT");    return;
    case VK_DELETE:   snprintf(out, out_sz, "DELETE");    return;
    case VK_MULTIPLY: snprintf(out, out_sz, "NUM *");     return;
    case VK_ADD:      snprintf(out, out_sz, "NUM +");     return;
    case VK_SUBTRACT: snprintf(out, out_sz, "NUM -");     return;
    case VK_DECIMAL:  snprintf(out, out_sz, "NUM .");     return;
    case VK_DIVIDE:   snprintf(out, out_sz, "NUM /");     return;
    case 0xBA:        snprintf(out, out_sz, ";");         return;
    case 0xBB:        snprintf(out, out_sz, "=");         return;
    case 0xBC:        snprintf(out, out_sz, ",");         return;
    case 0xBD:        snprintf(out, out_sz, "-");         return;
    case 0xBE:        snprintf(out, out_sz, ".");         return;
    case 0xBF:        snprintf(out, out_sz, "/");         return;
    case 0xC0:        snprintf(out, out_sz, "~");         return;
    case 0xDB:        snprintf(out, out_sz, "[");         return;
    case 0xDC:        snprintf(out, out_sz, "\\");        return;
    case 0xDD:        snprintf(out, out_sz, "]");         return;
    case 0xDE:        snprintf(out, out_sz, "'");         return;
    default:          snprintf(out, out_sz, "KEY %02X", (unsigned)vk); return;
    }
}

void host_vk_to_ini_name(uint8_t vk, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    if (vk == 0) { snprintf(out, out_sz, "None"); return; }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        snprintf(out, out_sz, "%c", (char)vk);
        return;
    }
    if (vk >= VK_F1 && vk <= VK_F12) {
        snprintf(out, out_sz, "F%d", (int)(vk - VK_F1 + 1));
        return;
    }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) {
        snprintf(out, out_sz, "Num%d", (int)(vk - VK_NUMPAD0));
        return;
    }
    switch (vk) {
    case VK_UP:       snprintf(out, out_sz, "Up");        return;
    case VK_DOWN:     snprintf(out, out_sz, "Down");      return;
    case VK_LEFT:     snprintf(out, out_sz, "Left");      return;
    case VK_RIGHT:    snprintf(out, out_sz, "Right");     return;
    case VK_SPACE:    snprintf(out, out_sz, "Space");     return;
    case VK_TAB:      snprintf(out, out_sz, "Tab");       return;
    case VK_BACK:     snprintf(out, out_sz, "Backspace"); return;
    case VK_RETURN:   snprintf(out, out_sz, "Enter");     return;
    case VK_ESCAPE:   snprintf(out, out_sz, "Escape");    return;
    case VK_SHIFT:    snprintf(out, out_sz, "Shift");     return;
    case VK_LSHIFT:   snprintf(out, out_sz, "LShift");    return;
    case VK_RSHIFT:   snprintf(out, out_sz, "RShift");    return;
    case VK_CONTROL:  snprintf(out, out_sz, "Ctrl");      return;
    case VK_LCONTROL: snprintf(out, out_sz, "LCtrl");     return;
    case VK_RCONTROL: snprintf(out, out_sz, "RCtrl");     return;
    case VK_MENU:     snprintf(out, out_sz, "Alt");       return;
    case VK_LMENU:    snprintf(out, out_sz, "LAlt");      return;
    case VK_RMENU:    snprintf(out, out_sz, "RAlt");      return;
    case VK_PAUSE:    snprintf(out, out_sz, "Pause");     return;
    case VK_CAPITAL:  snprintf(out, out_sz, "CapsLock");  return;
    case VK_PRIOR:    snprintf(out, out_sz, "PageUp");    return;
    case VK_NEXT:     snprintf(out, out_sz, "PageDown");  return;
    case VK_END:      snprintf(out, out_sz, "End");       return;
    case VK_HOME:     snprintf(out, out_sz, "Home");      return;
    case VK_INSERT:   snprintf(out, out_sz, "Insert");    return;
    case VK_DELETE:   snprintf(out, out_sz, "Delete");    return;
    case VK_MULTIPLY: snprintf(out, out_sz, "NumMul");    return;
    case VK_ADD:      snprintf(out, out_sz, "NumAdd");    return;
    case VK_SUBTRACT: snprintf(out, out_sz, "NumSub");    return;
    case VK_DECIMAL:  snprintf(out, out_sz, "NumDec");    return;
    case VK_DIVIDE:   snprintf(out, out_sz, "NumDiv");    return;
    case 0xBA:        snprintf(out, out_sz, "Semicolon"); return;
    case 0xBB:        snprintf(out, out_sz, "Equals");    return;
    case 0xBC:        snprintf(out, out_sz, "Comma");     return;
    case 0xBD:        snprintf(out, out_sz, "Minus");     return;
    case 0xBE:        snprintf(out, out_sz, "Period");    return;
    case 0xBF:        snprintf(out, out_sz, "Slash");     return;
    case 0xC0:        snprintf(out, out_sz, "Grave");     return;
    case 0xDB:        snprintf(out, out_sz, "LBracket");  return;
    case 0xDC:        snprintf(out, out_sz, "Backslash"); return;
    case 0xDD:        snprintf(out, out_sz, "RBracket");  return;
    case 0xDE:        snprintf(out, out_sz, "Quote");     return;
    default:          snprintf(out, out_sz, "0x%02X", (unsigned)vk); return;
    }
}

const char *host_gp_button_display_name(HostGpButton b) {
    switch (b) {
    case GP_A:          return "A / CROSS";
    case GP_B:          return "B / CIRCLE";
    case GP_X:          return "X / SQUARE";
    case GP_Y:          return "Y / TRIANGLE";
    case GP_LB:         return "LB / L1";
    case GP_RB:         return "RB / R1";
    case GP_LT:         return "LT / L2";
    case GP_RT:         return "RT / R2";
    case GP_BACK:       return "BACK / VIEW";
    case GP_START:      return "START / MENU";
    case GP_L3:         return "L3";
    case GP_R3:         return "R3";
    case GP_DPAD_UP:    return "D-PAD UP";
    case GP_DPAD_DOWN:  return "D-PAD DOWN";
    case GP_DPAD_LEFT:  return "D-PAD LEFT";
    case GP_DPAD_RIGHT: return "D-PAD RIGHT";
    default:            return "UNBOUND";
    }
}

const char *host_gp_button_ini_name(HostGpButton b) {
    switch (b) {
    case GP_A:          return "A";
    case GP_B:          return "B";
    case GP_X:          return "X";
    case GP_Y:          return "Y";
    case GP_LB:         return "LB";
    case GP_RB:         return "RB";
    case GP_LT:         return "LT";
    case GP_RT:         return "RT";
    case GP_BACK:       return "Back";
    case GP_START:      return "Start";
    case GP_L3:         return "L3";
    case GP_R3:         return "R3";
    case GP_DPAD_UP:    return "DpadUp";
    case GP_DPAD_DOWN:  return "DpadDown";
    case GP_DPAD_LEFT:  return "DpadLeft";
    case GP_DPAD_RIGHT: return "DpadRight";
    default:            return "None";
    }
}

void host_config_sync_live_keyboard(void) {
    if (g_host.deterministic || g_host.replay_path[0]) return;
    g_cfg.kb_overridden = 1;
    memcpy((void *)(uintptr_t)0x004A30A0u, g_cfg.kb_vk, HK_ACTION_COUNT);
}

void host_config_sync_live_difficulty(void) {
    if (g_host.deterministic || g_host.replay_path[0]) return;
    g_cfg.difficulty = clamp_int(g_cfg.difficulty, 0, 255);
    g_cfg.difficulty_overridden = 1;
    *(volatile uint32_t *)(uintptr_t)0x004A308Cu = (uint32_t)g_cfg.difficulty;
}

void host_config_reset_keyboard(int wasd_preset) {
    g_cfg.kb_preset_wasd = wasd_preset ? 1 : 0;
    memcpy(g_cfg.kb_vk, wasd_preset ? k_wasd_vk : k_retail_vk, HK_ACTION_COUNT);
    host_config_sync_live_keyboard();
    host_config_save_controls();
}

void host_config_reset_gamepad(void) {
    g_cfg.gp_bind[GPA_FIRE_PRIMARY]       = GP_RT;
    g_cfg.gp_bind[GPA_FIRE_SECONDARY]     = GP_LT;
    g_cfg.gp_bind[GPA_USE_DOOR]           = GP_X;
    g_cfg.gp_bind[GPA_TACTICAL_CONFIRM]   = GP_Y;
    g_cfg.gp_bind[GPA_PAUSE_BACK]         = GP_START;
    g_cfg.gp_bind[GPA_LOOK_MODIFIER]      = GP_LB;
    g_cfg.gp_bind[GPA_AIM_MODIFIER]       = GP_RB;
    g_cfg.gp_bind[GPA_CURSOR_LEFT_CLICK]  = GP_A;
    g_cfg.gp_bind[GPA_CURSOR_RIGHT_CLICK] = GP_B;
    host_config_save_controls();
}

/* Strip one or two named INI sections, trim trailing blank lines, append new content atomically. */
static void rewrite_ini_sections(const char *sec1, const char *sec2, void (*writer)(FILE *)) {
    if (!g_cfg.path[0] || g_host.deterministic || g_host.replay_path[0]) return;
    char tmp_path[280];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", g_cfg.path);
    FILE *in = fopen(g_cfg.path, "r");
    FILE *out = fopen(tmp_path, "w");
    if (!out) { if (in) fclose(in); return; }

    int skip = 0;
    int pending_blanks = 0;
    int wrote_any = 0;
    if (in) {
        char line[512];
        while (fgets(line, sizeof(line), in)) {
            char copy[512];
            snprintf(copy, sizeof(copy), "%s", line);
            char *s = trim(copy);
            if (*s == '[') {
                skip = ((sec1 && _stricmp(s, sec1) == 0) ||
                        (sec2 && _stricmp(s, sec2) == 0)) ? 1 : 0;
                if (skip) continue;
            }
            if (skip) continue;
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
    if (wrote_any) fputc('\n', out);
    writer(out);
    fclose(out);
    if (!MoveFileExA(tmp_path, g_cfg.path, MOVEFILE_REPLACE_EXISTING)) {
        remove(g_cfg.path);
        rename(tmp_path, g_cfg.path);
    }
}

static void write_controls_sections(FILE *fp) {
    static const char *k_kb_keys[HK_ACTION_COUNT] = {
        "move_forward", "move_backward", "turn_left", "turn_right",
        "fire_primary", "fire_secondary", "use_door", "tactical_confirm",
        "pause_back", "look_modifier", "aim_modifier"
    };
    static const char *k_gp_keys[GPA_COUNT] = {
        "btn_fire_primary", "btn_fire_secondary", "btn_use_door", "btn_tactical_confirm",
        "btn_pause_back", "btn_look_modifier", "btn_aim_modifier",
        "btn_cursor_left_click", "btn_cursor_right_click"
    };
    fprintf(fp, "[Keyboard]\npreset = %s\n", g_cfg.kb_preset_wasd ? "wasd" : "retail");
    for (int i = 0; i < HK_ACTION_COUNT; ++i) {
        char kn[32];
        host_vk_to_ini_name(g_cfg.kb_vk[i], kn, sizeof(kn));
        fprintf(fp, "%s = %s\n", k_kb_keys[i], kn);
    }
    fprintf(fp,
        "\n[Gamepad]\nenabled = %d\ndeadzone = %.2f\nright_stick_cursor = %d\ncursor_speed = %.0f\n",
        g_cfg.gp_enabled, g_cfg.gp_deadzone, g_cfg.gp_right_stick_cursor, g_cfg.gp_cursor_speed);
    for (int i = 0; i < GPA_COUNT; ++i) {
        fprintf(fp, "%s = %s\n", k_gp_keys[i], host_gp_button_ini_name(g_cfg.gp_bind[i]));
    }
}

void host_config_save_controls(void) {
    rewrite_ini_sections("[Keyboard]", "[Gamepad]", write_controls_sections);
    hl_log("cfg: saved controls to %s (kb_preset=%s)", g_cfg.path, g_cfg.kb_preset_wasd ? "wasd" : "retail");
}

static void write_audio_section(FILE *fp) {
    fprintf(fp,
        "[Audio]\n"
        "; Host mixer volume multipliers (0..100, default 100)\n"
        "master_volume = %d\n"
        "music_volume = %d\n"
        "voice_volume = %d\n"
        "sfx_volume = %d\n",
        clamp_int(g_cfg.master_volume, 0, 100),
        clamp_int(g_cfg.music_volume, 0, 100),
        clamp_int(g_cfg.voice_volume, 0, 100),
        clamp_int(g_cfg.sfx_volume, 0, 100));
}

void host_config_save_audio(void) {
    rewrite_ini_sections("[Audio]", NULL, write_audio_section);
    hl_log("cfg: saved audio to %s (master=%d music=%d voice=%d sfx=%d)",
           g_cfg.path, g_cfg.master_volume, g_cfg.music_volume, g_cfg.voice_volume, g_cfg.sfx_volume);
}

static void write_gameplay_section(FILE *fp) {
    int d = clamp_int(g_cfg.difficulty, 0, 255);
    fprintf(fp,
        "[Gameplay]\n"
        "; Retail HULKSET.EXE difficulty slider: easy (0), normal (128, default), hard (255),\n"
        "; or any integer 0..255. In multiplayer, the host's difficulty governs the match.\n");
    if (d == 0)        fprintf(fp, "difficulty = easy\n");
    else if (d == 128) fprintf(fp, "difficulty = normal\n");
    else if (d == 255) fprintf(fp, "difficulty = hard\n");
    else               fprintf(fp, "difficulty = %d\n", d);
    fprintf(fp,
        "; 1 = skip intro and transition FMV movies to jump straight into menus (0 = play FMVs)\n"
        "skip_fmv = %d\n",
        g_cfg.skip_fmv ? 1 : 0);
}

void host_config_save_gameplay(void) {
    rewrite_ini_sections("[Gameplay]", NULL, write_gameplay_section);
    hl_log("cfg: saved gameplay difficulty=%d skip_fmv=%d to %s", g_cfg.difficulty, g_cfg.skip_fmv, g_cfg.path);
}
