/*
 * enh_overlay.c - Pure-C11 Blood Angels Gothic Settings Overlay (F10).
 *
 * Player-centric 5-tab layout with concise labels, inline slider bars,
 * cycle arrows, action badges, subtle section dividers, and a live
 * contextual description bar for the currently highlighted setting.
 */
#include "enh/enh_overlay.h"
#include "enh/enh_config.h"
#include "enh/enh_extras.h"
#include "enh/enh_font.h"
#include "enh/enh_input.h"
#include "enh/gl_loader.h"
#include "host/ddshim.h"
#include "host/disc_import.h"
#include "host/dplay_shim.h"
#include "host/host_config.h"
#include "host/host_gamepad.h"
#include "host/hostlog.h"
#include "host/shims.h"

#include <commdlg.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

#define G_U8(va)  (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_U32(va) (*(volatile uint32_t *)(uintptr_t)(va))

#define OV_NUM_TABS 6
#define OV_MAX_ROWS 9

typedef enum OvCtrlKind {
    OV_CTRL_TOGGLE = 0,
    OV_CTRL_CYCLE,
    OV_CTRL_SLIDER,
    OV_CTRL_TEXT,
    OV_CTRL_ACTION,
    OV_CTRL_INFO
} OvCtrlKind;

static int    s_ready = 0;
static int    s_open  = 0;
static int    s_tab   = 0; /* 0=Video, 1=Audio/Game, 2=HUD/Cams, 3=Controls, 4=Extras, 5=Cheats */
static int    s_include_dev_3do = 0;

static void tdo_import_progress_cb(int done, int total, const char *status, void *ctx) {
    sh_progress_update((ShProgressWin *)ctx, done, total, status);
}

static void browse_and_import_3do_disc(void) {
    char file_buf[MAX_PATH] = "";
    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter =
        "3DO Disc Images (*.iso, *.bin, *.img, *.cue)\0*.iso;*.bin;*.img;*.cue\0"
        "All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = sizeof(file_buf);
    ofn.lpstrTitle = "Select 3DO US or Japan Space Hulk Disc Image";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameA(&ofn)) return;

    char user_dir[MAX_PATH], extras_dir[MAX_PATH];
    snprintf(user_dir, sizeof(user_dir), "%s", g_host.host_exe);
    char *sl = strrchr(user_dir, '\\');
    if (sl) *sl = '\0';
    strncat(user_dir, "\\user", sizeof(user_dir) - strlen(user_dir) - 1);
    snprintf(extras_dir, sizeof(extras_dir), "%s\\extras", user_dir);

    ShProgressWin *pw = sh_progress_open("Space Hulk - Importing 3DO Disc", "Scanning 3DO disc image...");
    int maps_n = 0, jp_n = 0;
    char err[256] = "";
    int rc = sh_disc_import_3do(file_buf, extras_dir, g_host.root, s_include_dev_3do,
                                &maps_n, &jp_n, tdo_import_progress_cb, pw, err, sizeof(err));
    sh_progress_close(pw);

    if (rc != 0) {
        MessageBoxA(NULL, err[0] ? err : "Failed to import from 3DO disc image.",
                    "3DO Disc Import", MB_OK | MB_ICONWARNING);
        return;
    }
    enh_extras_scan(g_host.root, user_dir);
    char summary[256];
    if (maps_n > 0 && jp_n > 0)
        snprintf(summary, sizeof(summary),
                 "Imported %d 3DO mission(s) and %d Japanese voice clips!\n\n"
                 "You can launch the missions and switch Voice Audio to Japanese right now.",
                 maps_n, jp_n);
    else if (jp_n > 0)
        snprintf(summary, sizeof(summary),
                 "Imported %d Japanese voice clips!\n\nSwitch Voice Audio to Japanese to enable live.",
                 jp_n);
    else
        snprintf(summary, sizeof(summary),
                 "Imported %d 3DO mission(s)!\n\nThey are now listed below under Extra Missions.",
                 maps_n);
    MessageBoxA(NULL, summary, "3DO Disc Import Complete", MB_OK | MB_ICONINFORMATION);
}
static int    s_ctrl_sub = 0; /* 0=Main Controls, 1=Rebind Keyboard, 2=Rebind Hotkeys, 3=Rebind Gamepad */
static int    s_extras_sub = 0; /* 0=Main Extras, 1=Random Mission Generator */
static MisGenParams s_rand_params = { 0u, MIS_GEN_ANY, MIS_GEN_MEDIUM, 0u, MIS_GEN_STANDARD };
static char   s_rand_status[48] = "";

static int has_sibling_editor(char *out_exe, size_t out_sz) {
    char dir[MAX_PATH], exe[MAX_PATH];
    snprintf(dir, sizeof(dir), "%s", g_host.host_exe);
    char *sl = strrchr(dir, '\\');
    if (sl) *sl = '\0';
    snprintf(exe, sizeof(exe), "%s\\hulk_editor_x64.exe", dir);
    DWORD attr = GetFileAttributesA(exe);
    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        if (out_exe && out_sz) snprintf(out_exe, out_sz, "%s", exe);
        return 1;
    }
    return 0;
}

static void launch_sibling_editor(void) {
    char exe[MAX_PATH], dir[MAX_PATH], cmd[MAX_PATH + 8];
    if (!has_sibling_editor(exe, sizeof(exe))) return;
    snprintf(dir, sizeof(dir), "%s", exe);
    char *sl = strrchr(dir, '\\');
    if (sl) *sl = '\0';
    snprintf(cmd, sizeof(cmd), "\"%s\"", exe);
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        hl_log("enh_overlay: launched Mission Editor (%s)", exe);
    }
}
static int    s_sel   = 0;
static int    s_scroll = 0;
static int    s_editing_ip = 0;
static char   s_ip_buf[64] = "";
static int    s_listening = 0; /* 1=KB key, 2=Hotkey combo, 3=Gamepad button */
static int    s_listen_idx = 0;
static int    s_dragging_slider = 0;
static int    s_drag_row = -1;
static int    s_last_cw = 1280;
static int    s_last_ch = 720;

static GLuint s_prog = 0;
static GLuint s_vao  = 0;
static GLuint s_vbo  = 0;
static GLint  s_u_col = -1;

static const char *k_rect_vs =
    "#version 330 core\n"
    "layout(location = 0) in vec2 a_pos;\n"
    "void main() {\n"
    "    gl_Position = vec4(a_pos, 0.0, 1.0);\n"
    "}\n";

static const char *k_rect_fs =
    "#version 330 core\n"
    "out vec4 frag_color;\n"
    "uniform vec4 u_col;\n"
    "void main() {\n"
    "    frag_color = u_col;\n"
    "}\n";

static const char *k_tab_names[OV_NUM_TABS] = {
    "1:VIDEO", "2:AUDIO/GAME", "3:HUD/CAMS", "4:CONTROLS", "5:EXTRAS", "6:CHEATS"
};

static const char *k_cheat_names[9] = {
    "INVINCIBLE",
    "SQUAD INVINCIBLE",
    "INFINITE AMMO",
    "NO OVERHEAT",
    "UNLIMITED FREEZE",
    "AUTO-WIN MELEE",
    "FREEZE STEALERS",
    "NO SPAWNS",
    "INSTANT WIN"
};

static const char *k_cheat_descs[9] = {
    "YOUR CONTROLLED TERMINATOR CANNOT TAKE DAMAGE.",
    "ALL AI SQUADMATES ARE INVULNERABLE TO DAMAGE.",
    "WEAPONS NEVER RUN OUT OF AMMO OR FLAMER FUEL.",
    "STORM BOLTERS AND ASSAULT CANNONS NEVER JAM OR OVERHEAT.",
    "FREEZE-TIME GAUGE NEVER DRAINS IN TACTICAL MODE.",
    "AUTOMATICALLY WIN EVERY CLOSE ASSAULT ENCOUNTER.",
    "GENESTEALERS FREEZE IN PLACE AND STOP ATTACKING.",
    "PREVENTS NEW GENESTEALER BLIPS FROM SPAWNING.",
    "IMMEDIATELY COMPLETES THE CURRENT MISSION OBJECTIVES."
};

static const uint32_t k_cheat_bits[9] = {
    0x0002u, 0x0004u, 0x0040u, 0x0100u, 0x0080u,
    0x0001u, 0x0020u, 0x0010u, 0x0008u
};

static int cheats_allowed(void) {
    if (!sh_enh_enabled()) return 0;
    if (g_cfg.net_enabled) return 0;
    if (G_U8(0x0045D4D4u) != 0u) return 0;
    return 1;
}

static const char *k_kb_action_names[HK_ACTION_COUNT] = {
    "MOVE FORWARD", "MOVE BACKWARD", "TURN LEFT", "TURN RIGHT",
    "PRIMARY FIRE", "SECONDARY FIRE", "USE / DOOR", "TACTICAL MAP",
    "PAUSE / BACK", "LOOK MODIFIER", "AIM MODIFIER"
};

static const char *k_hk_action_names[ENH_HK_COUNT] = {
    "OPTIONS MENU", "PRESET TOGGLE", "HELMET CAMS", "CAM LAYOUT",
    "SQUAD SLOT 1", "SQUAD SLOT 2", "SQUAD SLOT 3", "SQUAD SLOT 4", "SQUAD SLOT 5"
};

static const char *k_gp_action_names[GPA_COUNT] = {
    "PRIMARY FIRE", "SECONDARY FIRE", "USE / DOOR", "TACTICAL MAP",
    "PAUSE / BACK", "LOOK MODIFIER", "AIM MODIFIER",
    "CURSOR CLICK", "CURSOR R-CLICK"
};

static int get_tab_count(int tab) {
    switch (tab) {
    case 0: return 8;
    case 1: return 8; /* 4 Audio sliders + Difficulty slider + Preset + Skip FMV + Reset */
    case 2: return 7;
    case 3:
        if (s_ctrl_sub == 1) return 2 + HK_ACTION_COUNT + 1; /* Back + Preset + 11 keys + Reset */
        if (s_ctrl_sub == 2) return 1 + ENH_HK_COUNT + 1;    /* Back + 9 hotkeys + Reset */
        if (s_ctrl_sub == 3) return 1 + GPA_COUNT + 1;       /* Back + 9 buttons + Reset */
        return 8; /* 5 settings + 3 Rebind sub-page buttons */
    case 4:
        if (s_extras_sub == 1) return 6; /* Back + Mode + Size + Theme + Intensity + Generate */
        return 7 + ((g_enh_extras.mission_count > 0) ? g_enh_extras.mission_count : 1);
    case 5: return 9;
    default: return 1;
    }
}

static void clamp_scroll(int cnt) {
    if (s_sel < 0) s_sel = 0;
    if (s_sel >= cnt) s_sel = cnt - 1;
    if (cnt <= OV_MAX_ROWS) {
        s_scroll = 0;
        return;
    }
    if (s_sel < s_scroll) s_scroll = s_sel;
    if (s_sel >= s_scroll + OV_MAX_ROWS) s_scroll = s_sel - OV_MAX_ROWS + 1;
    if (s_scroll < 0) s_scroll = 0;
    if (s_scroll > cnt - OV_MAX_ROWS) s_scroll = cnt - OV_MAX_ROWS;
}

/* Frame pacing combines VSync + FPS cap into 7 clean steps:
 * 0=VSYNC, 1=60, 2=120, 3=144, 4=165, 5=240, 6=UNCAPPED */
static int get_frame_pacing_idx(void) {
    if (g_enh.vsync && g_enh.fps_cap <= 0) return 0;
    if (g_enh.fps_cap == 60)  return 1;
    if (g_enh.fps_cap == 120) return 2;
    if (g_enh.fps_cap == 144) return 3;
    if (g_enh.fps_cap == 165) return 4;
    if (g_enh.fps_cap == 240) return 5;
    return 6;
}

static void set_frame_pacing_idx(int idx) {
    static const int k_caps[7] = { 0, 60, 120, 144, 165, 240, 0 };
    idx = (idx + 7) % 7;
    g_enh.vsync   = (idx == 0) ? 1 : 0;
    g_enh.fps_cap = k_caps[idx];
}

static GLuint compile_sh(GLenum type, const char *src) {
    GLuint sh = g_gl.CreateShader(type);
    g_gl.ShaderSource(sh, 1, &src, NULL);
    g_gl.CompileShader(sh);
    GLint ok = 0;
    g_gl.GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) { g_gl.DeleteShader(sh); return 0; }
    return sh;
}

int enh_overlay_init(void) {
    if (s_ready) return 1;
    enh_font_init();
    GLuint vs = compile_sh(GL_VERTEX_SHADER, k_rect_vs);
    GLuint fs = compile_sh(GL_FRAGMENT_SHADER, k_rect_fs);
    if (!vs || !fs) return 0;
    s_prog = g_gl.CreateProgram();
    g_gl.AttachShader(s_prog, vs);
    g_gl.AttachShader(s_prog, fs);
    g_gl.LinkProgram(s_prog);
    g_gl.DeleteShader(vs);
    g_gl.DeleteShader(fs);
    GLint ok = 0;
    g_gl.GetProgramiv(s_prog, GL_LINK_STATUS, &ok);
    if (!ok) { g_gl.DeleteProgram(s_prog); s_prog = 0; return 0; }
    s_u_col = g_gl.GetUniformLocation(s_prog, "u_col");

    g_gl.GenVertexArrays(1, &s_vao);
    g_gl.GenBuffers(1, &s_vbo);
    g_gl.BindVertexArray(s_vao);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo);
    g_gl.BufferData(GL_ARRAY_BUFFER, sizeof(float) * 12, NULL, GL_STREAM_DRAW);
    g_gl.EnableVertexAttribArray(0);
    g_gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (const void *)0);
    g_gl.BindVertexArray(0);

    s_ready = 1;
    return 1;
}

void enh_overlay_shutdown(void) {
    if (!s_ready) return;
    if (s_vbo)  g_gl.DeleteBuffers(1, &s_vbo);
    if (s_vao)  g_gl.DeleteVertexArrays(1, &s_vao);
    if (s_prog) g_gl.DeleteProgram(s_prog);
    s_vbo = s_vao = s_prog = 0;
    s_ready = 0;
    s_open = 0;
}

int enh_overlay_is_open(void) {
    return s_open;
}

int enh_overlay_is_listening_gamepad(void) {
    return (s_open && s_listening == 3) ? 1 : 0;
}

void enh_overlay_toggle(void) {
    if (g_host.deterministic || g_host.replay_path[0]) return;
    s_open = !s_open;
    s_editing_ip = 0;
    s_listening = 0;
    s_dragging_slider = 0;
    s_drag_row = -1;
    s_ctrl_sub = 0;
    enh_input_set_overlay_open(s_open);
    if (!s_open) {
        enh_config_save();
    }
    hl_log("enh_overlay: %s (F10)", s_open ? "OPEN" : "CLOSED");
    ddshim_repaint();
}

void enh_overlay_close(void) {
    if (!s_open) return;
    s_open = 0;
    s_editing_ip = 0;
    s_listening = 0;
    s_dragging_slider = 0;
    s_drag_row = -1;
    s_ctrl_sub = 0;
    enh_input_set_overlay_open(0);
    enh_config_save();
    ddshim_repaint();
}

static int step_difficulty(int cur, int dir) {
    /* Clean 16-unit steps that always land squarely on 0 (Easy), 128 (Normal), and 255 (Hard). */
    if (dir > 0) {
        if (cur < 128 && cur + 16 >= 128) return 128;
        int next = (cur == 255) ? 255 : cur + 16;
        if (next >= 252) next = 255;
        return next;
    } else {
        if (cur > 128 && cur - 16 <= 128) return 128;
        int next = (cur == 255) ? 240 : cur - 16;
        if (next < 0) next = 0;
        return next;
    }
}

static int set_slider_frac(int tab, int idx, float frac, int save_now) {
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    if (tab == 0 && idx == 2) {
        float v = 0.75f + frac * (1.35f - 0.75f);
        g_enh.fov_scale = floorf(v * 100.0f + 0.5f) / 100.0f;
        if (save_now) enh_config_save();
        return 1;
    }
    if (tab == 1 && idx >= 0 && idx <= 3) {
        int v = (int)(frac * 100.0f + 0.5f);
        if (v < 0) v = 0;
        if (v > 100) v = 100;
        if (idx == 0) g_cfg.master_volume = v;
        else if (idx == 1) g_cfg.music_volume = v;
        else if (idx == 2) g_cfg.voice_volume = v;
        else g_cfg.sfx_volume = v;
        if (save_now) host_config_save_audio();
        return 1;
    }
    if (tab == 1 && idx == 4) {
        int d = (int)(frac * 255.0f + 0.5f);
        if (d < 0) d = 0;
        if (d > 255) d = 255;
        /* Gentle magnetic snap near Normal (128) for effortless centering. */
        if (d >= 124 && d <= 132) d = 128;
        g_cfg.difficulty = d;
        host_config_sync_live_difficulty();
        if (save_now) host_config_save_gameplay();
        return 1;
    }
    if (tab == 3 && s_ctrl_sub == 0 && idx == 1) {
        float v = 0.20f + frac * (4.00f - 0.20f);
        g_enh.mouse_sensitivity = floorf(v * 20.0f + 0.5f) / 20.0f;
        if (save_now) enh_config_save();
        return 1;
    }
    return 0;
}

static void save_slider_for_row(int tab, int idx) {
    if (tab == 1 && idx >= 0 && idx <= 3) { host_config_save_audio(); return; }
    if (tab == 1 && idx == 4)              { host_config_save_gameplay(); return; }
    enh_config_save();
}

static void adjust_item(int tab, int idx, int dir) {
    if (tab == 0) {
        switch (idx) {
        case 0: g_enh.preset_enhanced = !g_enh.preset_enhanced; break;
        case 1: g_enh.widescreen = !g_enh.widescreen; break;
        case 2:
            g_enh.fov_scale += (dir < 0 ? -0.05f : 0.05f);
            if (g_enh.fov_scale < 0.75f) g_enh.fov_scale = 0.75f;
            if (g_enh.fov_scale > 1.35f) g_enh.fov_scale = 1.35f;
            break;
        case 3: g_enh.texture_filter = (EnhTexFilter)(((int)g_enh.texture_filter + (dir < 0 ? 2 : 1)) % 3); break;
        case 4: g_enh.lighting_mode = (g_enh.lighting_mode == ENH_LIGHT_SMOOTH) ? ENH_LIGHT_PALETTE : ENH_LIGHT_SMOOTH; break;
        case 5: g_enh.crt_scanlines = !g_enh.crt_scanlines; break;
        case 6: g_enh.camera_interp = !g_enh.camera_interp; break;
        case 7: set_frame_pacing_idx(get_frame_pacing_idx() + (dir < 0 ? -1 : 1)); break;
        }
    } else if (tab == 1) {
        switch (idx) {
        case 0:
            g_cfg.master_volume += (dir < 0 ? -5 : 5);
            if (g_cfg.master_volume < 0) g_cfg.master_volume = 0;
            if (g_cfg.master_volume > 100) g_cfg.master_volume = 100;
            host_config_save_audio();
            return;
        case 1:
            g_cfg.music_volume += (dir < 0 ? -5 : 5);
            if (g_cfg.music_volume < 0) g_cfg.music_volume = 0;
            if (g_cfg.music_volume > 100) g_cfg.music_volume = 100;
            host_config_save_audio();
            return;
        case 2:
            g_cfg.voice_volume += (dir < 0 ? -5 : 5);
            if (g_cfg.voice_volume < 0) g_cfg.voice_volume = 0;
            if (g_cfg.voice_volume > 100) g_cfg.voice_volume = 100;
            host_config_save_audio();
            return;
        case 3:
            g_cfg.sfx_volume += (dir < 0 ? -5 : 5);
            if (g_cfg.sfx_volume < 0) g_cfg.sfx_volume = 0;
            if (g_cfg.sfx_volume > 100) g_cfg.sfx_volume = 100;
            host_config_save_audio();
            return;
        case 4:
            g_cfg.difficulty = step_difficulty(g_cfg.difficulty, dir);
            host_config_sync_live_difficulty();
            host_config_save_gameplay();
            return;
        case 5: {
            int p = (g_cfg.difficulty <= 42) ? 0 : (g_cfg.difficulty >= 212 ? 2 : 1);
            p = (p + (dir < 0 ? 2 : 1)) % 3;
            g_cfg.difficulty = (p == 0) ? 0 : (p == 1 ? 128 : 255);
            host_config_sync_live_difficulty();
            host_config_save_gameplay();
            return;
        }
        case 6:
            g_cfg.skip_fmv = !g_cfg.skip_fmv;
            host_config_save_gameplay();
            return;
        case 7:
            if (dir > 0) {
                g_cfg.master_volume = 100;
                g_cfg.music_volume  = 100;
                g_cfg.voice_volume  = 100;
                g_cfg.sfx_volume    = 100;
                g_cfg.difficulty    = 128;
                g_cfg.skip_fmv      = 0;
                host_config_sync_live_difficulty();
                host_config_save_audio();
                host_config_save_gameplay();
            }
            return;
        }
    } else if (tab == 2) {
        switch (idx) {
        case 0: g_enh.hud_4_3_safe = !g_enh.hud_4_3_safe; break;
        case 1: g_enh.fixed_radar = !g_enh.fixed_radar; break;
        case 2: g_enh.pip_enabled = !g_enh.pip_enabled; break;
        case 3: g_enh.pip_layout = (EnhPipLayout)(((int)g_enh.pip_layout + (dir < 0 ? 2 : 1)) % 3); break;
        case 4: g_enh.pip_size = (EnhPipSize)(((int)g_enh.pip_size + (dir < 0 ? 2 : 1)) % 3); break;
        case 5: g_enh.pip_visor_fx = !g_enh.pip_visor_fx; break;
        case 6: g_enh.pip_keep_kia = !g_enh.pip_keep_kia; break;
        }
    } else if (tab == 3) {
        if (s_ctrl_sub == 0) {
            switch (idx) {
            case 0: g_enh.mouse_turn = !g_enh.mouse_turn; break;
            case 1:
                g_enh.mouse_sensitivity += (dir < 0 ? -0.10f : 0.10f);
                if (g_enh.mouse_sensitivity < 0.20f) g_enh.mouse_sensitivity = 0.20f;
                if (g_enh.mouse_sensitivity > 4.00f) g_enh.mouse_sensitivity = 4.00f;
                break;
            case 2: g_enh.mouse_invert_y = !g_enh.mouse_invert_y; break;
            case 3: g_enh.gamepad_twin_stick = !g_enh.gamepad_twin_stick; break;
            case 4: g_enh.no_auto_turn = !g_enh.no_auto_turn; break;
            case 5: if (dir > 0) { s_ctrl_sub = 1; s_sel = 0; s_scroll = 0; } return;
            case 6: if (dir > 0) { s_ctrl_sub = 2; s_sel = 0; s_scroll = 0; } return;
            case 7: if (dir > 0) { s_ctrl_sub = 3; s_sel = 0; s_scroll = 0; } return;
            }
        } else if (s_ctrl_sub == 1) {
            /* Keyboard rebind sub-page */
            if (idx == 0) { s_ctrl_sub = 0; s_sel = 5; s_scroll = 0; return; }
            if (idx == 1) {
                host_config_reset_keyboard(!g_cfg.kb_preset_wasd);
                return;
            }
            if (idx >= 2 && idx < 2 + HK_ACTION_COUNT) {
                int act = idx - 2;
                if (dir < 0) {
                    /* Right-click / Left resets this key to current preset default */
                    static const uint8_t k_ret[11] = { 0x26,0x28,0x25,0x27,0x20,0x09,0x08,0x0D,0x1B,0x10,0x11 };
                    static const uint8_t k_wsd[11] = { 'W','S','A','D',0x20,'Q','E',0x0D,0x1B,0x10,0x11 };
                    g_cfg.kb_vk[act] = g_cfg.kb_preset_wasd ? k_wsd[act] : k_ret[act];
                    host_config_sync_live_keyboard();
                    host_config_save_controls();
                } else {
                    s_listening = 1;
                    s_listen_idx = act;
                }
                return;
            }
            if (idx == 2 + HK_ACTION_COUNT && dir > 0) {
                host_config_reset_keyboard(0);
                return;
            }
            return;
        } else if (s_ctrl_sub == 2) {
            /* Enhanced Hotkeys (combo-capable) rebind sub-page */
            if (idx == 0) { s_ctrl_sub = 0; s_sel = 6; s_scroll = 0; return; }
            if (idx >= 1 && idx < 1 + ENH_HK_COUNT) {
                int act = idx - 1;
                if (dir < 0) {
                    if (act == ENH_HK_OVERLAY) g_enh.hotkeys[act] = (EnhHotkey){ VK_F10, 0 };
                    else g_enh.hotkeys[act] = (EnhHotkey){ 0, 0 };
                    enh_config_save();
                } else {
                    s_listening = 2;
                    s_listen_idx = act;
                }
                return;
            }
            if (idx == 1 + ENH_HK_COUNT && dir > 0) {
                enh_hotkeys_reset_defaults();
                enh_config_save();
                return;
            }
            return;
        } else if (s_ctrl_sub == 3) {
            /* Gamepad rebind sub-page */
            if (idx == 0) { s_ctrl_sub = 0; s_sel = 7; s_scroll = 0; return; }
            if (idx >= 1 && idx < 1 + GPA_COUNT) {
                int act = idx - 1;
                if (dir < 0) {
                    int b = ((int)g_cfg.gp_bind[act] + 16) % 17;
                    g_cfg.gp_bind[act] = (HostGpButton)b;
                    host_config_save_controls();
                } else if (host_gamepad_is_active()) {
                    host_gamepad_begin_capture();
                    s_listening = 3;
                    s_listen_idx = act;
                } else {
                    int b = ((int)g_cfg.gp_bind[act] + 1) % 17;
                    g_cfg.gp_bind[act] = (HostGpButton)b;
                    host_config_save_controls();
                }
                return;
            }
            if (idx == 1 + GPA_COUNT && dir > 0) {
                host_config_reset_gamepad();
                return;
            }
            return;
        }
    } else if (tab == 4) {
        if (s_extras_sub == 1) {
            if (idx == 0) { s_extras_sub = 0; s_sel = 5; s_scroll = 0; return; }
            if (idx == 1) {
                int n = (int)s_rand_params.archetype + (dir < 0 ? (MIS_GEN_ARCH_COUNT - 1) : 1);
                s_rand_params.archetype = (MisGenArchetype)(n % MIS_GEN_ARCH_COUNT);
                return;
            }
            if (idx == 2) {
                int n = (int)s_rand_params.size + (dir < 0 ? 2 : 1);
                s_rand_params.size = (MisGenSize)(n % 3);
                return;
            }
            if (idx == 3) {
                s_rand_params.theme_id = (s_rand_params.theme_id + (dir < 0 ? 16u : 1u)) % 17u;
                return;
            }
            if (idx == 4) {
                int n = (int)s_rand_params.intensity + (dir < 0 ? 2 : 1);
                s_rand_params.intensity = (MisGenIntensity)(n % 3);
                return;
            }
            if (idx == 5 && dir > 0) {
                s_rand_params.seed = 0u;
                int rc = enh_extras_generate_random(&s_rand_params, s_rand_status, sizeof(s_rand_status));
                if (rc == 1) {
                    s_extras_sub = 0;
                    enh_overlay_close();
                }
                return;
            }
            return;
        }
        if (idx == 0) {
            if (dir > 0) browse_and_import_3do_disc();
            return;
        }
        if (idx == 1) {
            s_include_dev_3do = !s_include_dev_3do;
            return;
        }
        if (idx == 2) {
            if (!sh_enh_enabled() || !g_enh_extras.has_voice_jp) return;
            g_enh.voice_lang = (g_enh.voice_lang == ENH_VOICE_JP) ? ENH_VOICE_EN : ENH_VOICE_JP;
            enh_extras_request_voice_reload();
            enh_config_save();
            return;
        }
        if (idx == 3) {
            g_cfg.net_enabled = !g_cfg.net_enabled;
            hl_log("enh_overlay: MP network mode %s", g_cfg.net_enabled ? "ON" : "OFF");
            return;
        }
        if (idx == 4) {
            if (dir < 0) {
                if (g_cfg.net_connect_host[0]) {
                    g_cfg.net_connect_host[0] = '\0';
                    g_cfg.net_connect_port = 0;
                } else {
                    host_config_set_connect("127.0.0.1");
                    g_cfg.net_enabled = 1;
                }
                return;
            }
            s_editing_ip = 1;
            if (g_cfg.net_connect_host[0]) {
                if (g_cfg.net_connect_port > 0)
                    snprintf(s_ip_buf, sizeof(s_ip_buf), "%s:%d", g_cfg.net_connect_host, g_cfg.net_connect_port);
                else
                    snprintf(s_ip_buf, sizeof(s_ip_buf), "%s", g_cfg.net_connect_host);
            } else {
                s_ip_buf[0] = '\0';
            }
            return;
        }
        if (idx == 5) {
            if (dir > 0) { s_extras_sub = 1; s_sel = 5; s_scroll = 0; s_rand_status[0] = '\0'; }
            return;
        }
        if (idx == 6) {
            if (dir > 0) launch_sibling_editor();
            return;
        }
        if (dir <= 0) return;
        if (!sh_enh_enabled() || g_enh_extras.mission_count <= 0) return;
        int m_idx = idx - 7;
        if (m_idx >= 0 && m_idx < g_enh_extras.mission_count) {
            if (enh_extras_request_launch(m_idx) == 0) {
                enh_overlay_close();
            }
        }
        return;
    } else if (tab == 5) {
        if (!cheats_allowed() || idx < 0 || idx >= 9) return;
        uint32_t bit = k_cheat_bits[idx];
        uint32_t nv = G_U32(0x004A2848u) ^ bit;
        G_U32(0x004A2848u) = nv;
        G_U32(0x004A2F74u) = nv;
        G_U32(0x004A45E8u) = nv;
        return;
    }
    enh_config_save();
}

typedef struct OvRowInfo {
    char       label[64];
    char       val[64];
    char       desc[120];
    OvCtrlKind kind;
    float      slider_frac; /* 0..1 for OV_CTRL_SLIDER */
    int        slider_ticks;/* 1 = draw Easy/Normal/Hard ticks & color ramp */
    int        is_positive; /* green tint */
    int        is_muted;    /* grey tint */
    int        is_alert;    /* red tint */
    int        has_divider_above;
} OvRowInfo;

static void get_row_info(int tab, int idx, OvRowInfo *R) {
    memset(R, 0, sizeof(*R));
    if (tab == 0) {
        switch (idx) {
        case 0:
            snprintf(R->label, sizeof(R->label), "PRESET");
            snprintf(R->val, sizeof(R->val), "%s", g_enh.preset_enhanced ? "ENHANCED" : "AUTHENTIC");
            snprintf(R->desc, sizeof(R->desc), "HOTKEY F8: SWITCH BETWEEN ENHANCED HD AND BIT-EXACT 1996 MODE.");
            R->kind = OV_CTRL_CYCLE;
            R->is_positive = g_enh.preset_enhanced;
            break;
        case 1:
            snprintf(R->label, sizeof(R->label), "WIDESCREEN");
            snprintf(R->val, sizeof(R->val), "%s", g_enh.widescreen ? "16:9" : "4:3");
            snprintf(R->desc, sizeof(R->desc), "EXPANDS HORIZONTAL 3D VIEW TO FILL WIDESCREEN DISPLAYS (HOR+).");
            R->kind = OV_CTRL_CYCLE;
            R->is_positive = g_enh.widescreen;
            break;
        case 2:
            snprintf(R->label, sizeof(R->label), "FIELD OF VIEW");
            snprintf(R->val, sizeof(R->val), "%.2fX", g_enh.fov_scale);
            snprintf(R->desc, sizeof(R->desc), "ADJUSTS 3D CAMERA ZOOM (0.75X TO 1.35X).");
            R->kind = OV_CTRL_SLIDER;
            R->slider_frac = (g_enh.fov_scale - 0.75f) / (1.35f - 0.75f);
            break;
        case 3:
            snprintf(R->label, sizeof(R->label), "TEXTURE FILTER");
            snprintf(R->val, sizeof(R->val), "%s",
                     g_enh.texture_filter == ENH_FILTER_LINEAR ? "LINEAR" :
                     (g_enh.texture_filter == ENH_FILTER_SHARP_BILINEAR ? "SHARP" : "NEAREST"));
            snprintf(R->desc, sizeof(R->desc), "NEAREST KEEPS CRISP 1996 PIXELS; SHARP/LINEAR SMOOTH WALLS.");
            R->kind = OV_CTRL_CYCLE;
            break;
        case 4:
            snprintf(R->label, sizeof(R->label), "LIGHTING");
            snprintf(R->val, sizeof(R->val), "%s", g_enh.lighting_mode == ENH_LIGHT_SMOOTH ? "SMOOTH" : "CLASSIC");
            snprintf(R->desc, sizeof(R->desc), "SMOOTH BLENDS CORRIDOR SHADING; CLASSIC USES THE 8-STEP 1996 LUT.");
            R->kind = OV_CTRL_CYCLE;
            break;
        case 5:
            snprintf(R->label, sizeof(R->label), "CRT SCANLINES");
            snprintf(R->val, sizeof(R->val), "%s", g_enh.crt_scanlines ? "ON" : "OFF");
            snprintf(R->desc, sizeof(R->desc), "ADDS SUBTLE RETRO CRT SCANLINES OVER THE VIEWPORT.");
            R->kind = OV_CTRL_TOGGLE;
            R->is_positive = g_enh.crt_scanlines;
            R->is_muted = !g_enh.crt_scanlines;
            break;
        case 6:
            R->has_divider_above = 1;
            snprintf(R->label, sizeof(R->label), "SMOOTH MOTION");
            snprintf(R->val, sizeof(R->val), "%s", g_enh.camera_interp ? "60+ FPS" : "12.5 HZ");
            snprintf(R->desc, sizeof(R->desc), "INTERPOLATES CAMERA & SPRITES AT 60/165+ FPS OVER THE 12.5 HZ SIM.");
            R->kind = OV_CTRL_CYCLE;
            R->is_positive = g_enh.camera_interp;
            break;
        case 7: {
            static const char *k_pace[7] = { "VSYNC", "60 FPS", "120 FPS", "144 FPS", "165 FPS", "240 FPS", "UNCAPPED" };
            int pi = get_frame_pacing_idx();
            snprintf(R->label, sizeof(R->label), "FRAME PACING");
            snprintf(R->val, sizeof(R->val), "%s", k_pace[pi]);
            snprintf(R->desc, sizeof(R->desc), "LOCKS PRESENTATION TO MONITOR VSYNC OR A CUSTOM FPS CAP.");
            R->kind = OV_CTRL_CYCLE;
            break;
        }
        }
    } else if (tab == 1) {
        switch (idx) {
        case 0:
            snprintf(R->label, sizeof(R->label), "MASTER VOLUME");
            if (g_cfg.master_volume == 0) { snprintf(R->val, sizeof(R->val), "MUTED"); R->is_muted = 1; }
            else snprintf(R->val, sizeof(R->val), "%d%%", g_cfg.master_volume);
            snprintf(R->desc, sizeof(R->desc), "OVERALL MIXER VOLUME (LIVE)  -  DRAG SLIDER OR USE LEFT/RIGHT.");
            R->kind = OV_CTRL_SLIDER;
            R->slider_frac = (float)g_cfg.master_volume / 100.0f;
            break;
        case 1:
            snprintf(R->label, sizeof(R->label), "MUSIC VOLUME");
            if (g_cfg.music_volume == 0) { snprintf(R->val, sizeof(R->val), "MUTED"); R->is_muted = 1; }
            else snprintf(R->val, sizeof(R->val), "%d%%", g_cfg.music_volume);
            snprintf(R->desc, sizeof(R->desc), "BACKGROUND MUSIC VOLUME (LIVE)  -  DRAG SLIDER OR USE LEFT/RIGHT.");
            R->kind = OV_CTRL_SLIDER;
            R->slider_frac = (float)g_cfg.music_volume / 100.0f;
            break;
        case 2:
            snprintf(R->label, sizeof(R->label), "VOICE VOLUME");
            if (g_cfg.voice_volume == 0) { snprintf(R->val, sizeof(R->val), "MUTED"); R->is_muted = 1; }
            else snprintf(R->val, sizeof(R->val), "%d%%", g_cfg.voice_volume);
            snprintf(R->desc, sizeof(R->desc), "BRIEFING & TERMINATOR RADIO SPEECH VOLUME (LIVE).");
            R->kind = OV_CTRL_SLIDER;
            R->slider_frac = (float)g_cfg.voice_volume / 100.0f;
            break;
        case 3:
            snprintf(R->label, sizeof(R->label), "SFX VOLUME");
            if (g_cfg.sfx_volume == 0) { snprintf(R->val, sizeof(R->val), "MUTED"); R->is_muted = 1; }
            else snprintf(R->val, sizeof(R->val), "%d%%", g_cfg.sfx_volume);
            snprintf(R->desc, sizeof(R->desc), "WEAPONS, DOORS, GENESTEALERS & UI SOUND EFFECTS VOLUME (LIVE).");
            R->kind = OV_CTRL_SLIDER;
            R->slider_frac = (float)g_cfg.sfx_volume / 100.0f;
            break;
        case 4: {
            int d = g_cfg.difficulty;
            if (d < 0) d = 0;
            if (d > 255) d = 255;
            const char *tier = (d == 0) ? "EASY" : (d < 96 ? "LOW" : (d <= 160 ? "NORMAL" : (d < 255 ? "HIGH" : "HARD")));
            R->has_divider_above = 1;
            snprintf(R->label, sizeof(R->label), "DIFFICULTY");
            snprintf(R->val, sizeof(R->val), "%s (%d)", tier, d);
            snprintf(R->desc, sizeof(R->desc), "0=EASY, 128=NORMAL, 255=HARD. APPLIES ON NEXT MISSION LAUNCH (MP: HOST).");
            R->kind = OV_CTRL_SLIDER;
            R->slider_frac = (float)d / 255.0f;
            R->slider_ticks = 1;
            if (d <= 64) R->is_positive = 1;
            else if (d >= 192) R->is_alert = 1;
            break;
        }
        case 5: {
            int d = g_cfg.difficulty;
            snprintf(R->label, sizeof(R->label), "DIFFICULTY PRESET");
            snprintf(R->val, sizeof(R->val), "%s",
                     d == 0 ? "EASY" : (d == 128 ? "NORMAL" : (d == 255 ? "HARD" : "CUSTOM")));
            snprintf(R->desc, sizeof(R->desc), "QUICK-SNAP DIFFICULTY TO EASY (0), NORMAL (128), OR HARD (255).");
            R->kind = OV_CTRL_CYCLE;
            if (d == 0) R->is_positive = 1;
            else if (d == 255) R->is_alert = 1;
            break;
        }
        case 6:
            snprintf(R->label, sizeof(R->label), "SKIP FMV MOVIES");
            snprintf(R->val, sizeof(R->val), "%s", g_cfg.skip_fmv ? "ON" : "OFF");
            snprintf(R->desc, sizeof(R->desc), "SKIPS STARTUP LOGOS & TRANSITION FMVS TO JUMP STRAIGHT TO MENUS.");
            R->kind = OV_CTRL_TOGGLE;
            R->is_positive = g_cfg.skip_fmv;
            R->is_muted = !g_cfg.skip_fmv;
            break;
        case 7:
            R->has_divider_above = 1;
            snprintf(R->label, sizeof(R->label), "RESET AUDIO & GAME");
            snprintf(R->val, sizeof(R->val), "RESET");
            snprintf(R->desc, sizeof(R->desc), "RESTORES 100%% VOLUMES, NORMAL DIFFICULTY (128), AND FMV PLAYBACK.");
            R->kind = OV_CTRL_ACTION;
            break;
        }
    } else if (tab == 2) {
        switch (idx) {
        case 0:
            snprintf(R->label, sizeof(R->label), "HUD LAYOUT");
            snprintf(R->val, sizeof(R->val), "%s", g_enh.hud_4_3_safe ? "4:3 SAFE" : "WIDE");
            snprintf(R->desc, sizeof(R->desc), "ANCHORS RADAR AND WEAPON HUD TO SCREEN EDGES OR CENTERED 4:3.");
            R->kind = OV_CTRL_CYCLE;
            break;
        case 1:
            snprintf(R->label, sizeof(R->label), "MINI-RADAR");
            snprintf(R->val, sizeof(R->val), "%s", g_enh.fixed_radar ? "NORTH-UP" : "ROTATING");
            snprintf(R->desc, sizeof(R->desc), "NORTH-UP KEEPS THE RADAR FIXED LIKE THE TACTICAL MAP.");
            R->kind = OV_CTRL_CYCLE;
            R->is_positive = g_enh.fixed_radar;
            break;
        case 2:
            R->has_divider_above = 1;
            snprintf(R->label, sizeof(R->label), "HELMET CAMS");
            snprintf(R->val, sizeof(R->val), "%s", g_enh.pip_enabled ? "ON" : "OFF");
            snprintf(R->desc, sizeof(R->desc), "HOTKEY F9: LIVE SQUADMATE PIP FEEDS (CLICK OR F1-F5 TO SWITCH).");
            R->kind = OV_CTRL_TOGGLE;
            R->is_positive = g_enh.pip_enabled;
            R->is_muted = !g_enh.pip_enabled;
            break;
        case 3:
            snprintf(R->label, sizeof(R->label), "CAM LAYOUT");
            snprintf(R->val, sizeof(R->val), "%s",
                     g_enh.pip_layout == ENH_PIP_TOP ? "TOP ROW" :
                     (g_enh.pip_layout == ENH_PIP_SIDES ? "SIDES" : "2X2 GRID"));
            snprintf(R->desc, sizeof(R->desc), "HOTKEY SHIFT+F9: CYCLE HELMET CAM ARRANGEMENT ON SCREEN.");
            R->kind = OV_CTRL_CYCLE;
            break;
        case 4:
            snprintf(R->label, sizeof(R->label), "CAM SIZE");
            snprintf(R->val, sizeof(R->val), "%s",
                     g_enh.pip_size == ENH_PIP_SMALL ? "SMALL" :
                     (g_enh.pip_size == ENH_PIP_LARGE ? "LARGE" : "MEDIUM"));
            snprintf(R->desc, sizeof(R->desc), "ADJUSTS THE SIZE OF SQUAD HELMET-CAM WINDOWS.");
            R->kind = OV_CTRL_CYCLE;
            break;
        case 5:
            snprintf(R->label, sizeof(R->label), "CAM SCANLINES");
            snprintf(R->val, sizeof(R->val), "%s", g_enh.pip_visor_fx ? "ON" : "OFF");
            snprintf(R->desc, sizeof(R->desc), "ADDS SUBTLE VISOR SCANLINES TO HELMET-CAM FEEDS.");
            R->kind = OV_CTRL_TOGGLE;
            R->is_positive = g_enh.pip_visor_fx;
            R->is_muted = !g_enh.pip_visor_fx;
            break;
        case 6:
            snprintf(R->label, sizeof(R->label), "KIA FEEDS");
            snprintf(R->val, sizeof(R->val), "%s", g_enh.pip_keep_kia ? "STATIC" : "HIDE");
            snprintf(R->desc, sizeof(R->desc), "KEEPS FALLEN MARINES AS ANIMATED STATIC OR HIDES THEIR FEED.");
            R->kind = OV_CTRL_CYCLE;
            break;
        }
    } else if (tab == 3) {
        if (s_ctrl_sub == 0) {
            switch (idx) {
            case 0:
                snprintf(R->label, sizeof(R->label), "MOUSE LOOK");
                snprintf(R->val, sizeof(R->val), "%s", g_enh.mouse_turn ? "ON" : "OFF");
                snprintf(R->desc, sizeof(R->desc), "CAPTURED RAW MOUSE TURNING & PITCH IN 1ST-PERSON (MP SAFE).");
                R->kind = OV_CTRL_TOGGLE;
                R->is_positive = g_enh.mouse_turn;
                R->is_muted = !g_enh.mouse_turn;
                break;
            case 1:
                snprintf(R->label, sizeof(R->label), "SENSITIVITY");
                snprintf(R->val, sizeof(R->val), "%.2f", g_enh.mouse_sensitivity);
                snprintf(R->desc, sizeof(R->desc), "ADJUSTS RAW MOUSE TURNING SPEED (0.20 TO 4.00).");
                R->kind = OV_CTRL_SLIDER;
                R->slider_frac = (g_enh.mouse_sensitivity - 0.20f) / (4.00f - 0.20f);
                break;
            case 2:
                snprintf(R->label, sizeof(R->label), "INVERT LOOK Y");
                snprintf(R->val, sizeof(R->val), "%s", g_enh.mouse_invert_y ? "ON" : "OFF");
                snprintf(R->desc, sizeof(R->desc), "INVERTS VERTICAL PITCH FOR MOUSE AND GAMEPAD RIGHT STICK.");
                R->kind = OV_CTRL_TOGGLE;
                R->is_positive = g_enh.mouse_invert_y;
                R->is_muted = !g_enh.mouse_invert_y;
                break;
            case 3:
                snprintf(R->label, sizeof(R->label), "TWIN-STICK PAD");
                snprintf(R->val, sizeof(R->val), "%s", g_enh.gamepad_twin_stick ? "ON" : "OFF");
                snprintf(R->desc, sizeof(R->desc), "RIGHT STICK TURNS AND PITCHES IN 1ST-PERSON ON CONTROLLERS.");
                R->kind = OV_CTRL_TOGGLE;
                R->is_positive = g_enh.gamepad_twin_stick;
                R->is_muted = !g_enh.gamepad_twin_stick;
                break;
            case 4:
                snprintf(R->label, sizeof(R->label), "WALL AUTO-TURN");
                snprintf(R->val, sizeof(R->val), "%s", g_enh.no_auto_turn ? "OFF" : "ON");
                snprintf(R->desc, sizeof(R->desc), "SINGLE-PLAYER: AUTOMATICALLY TURNS CORNERS WHEN WALKING INTO WALLS.");
                R->kind = OV_CTRL_TOGGLE;
                R->is_positive = !g_enh.no_auto_turn;
                R->is_muted = g_enh.no_auto_turn;
                break;
            case 5:
                R->has_divider_above = 1;
                snprintf(R->label, sizeof(R->label), "REBIND KEYBOARD");
                snprintf(R->val, sizeof(R->val), "OPEN >");
                snprintf(R->desc, sizeof(R->desc), "REBIND ALL 11 GAMEPLAY KEYS (SUPPORTS NUMPAD & RIGHT-SIDE KEYS).");
                R->kind = OV_CTRL_ACTION;
                R->is_positive = 1;
                break;
            case 6:
                snprintf(R->label, sizeof(R->label), "REBIND HOTKEYS");
                snprintf(R->val, sizeof(R->val), "OPEN >");
                snprintf(R->desc, sizeof(R->desc), "REBIND MENU, PRESET, CAMS & SQUAD KEYS (SUPPORTS CTRL/SHIFT/ALT COMBOS).");
                R->kind = OV_CTRL_ACTION;
                R->is_positive = 1;
                break;
            case 7:
                snprintf(R->label, sizeof(R->label), "REBIND GAMEPAD");
                snprintf(R->val, sizeof(R->val), "OPEN >");
                snprintf(R->desc, sizeof(R->desc), "REBIND ALL 9 CONTROLLER BUTTONS & TRIGGERS LIVE.");
                R->kind = OV_CTRL_ACTION;
                R->is_positive = 1;
                break;
            }
        } else if (s_ctrl_sub == 1) {
            if (idx == 0) {
                snprintf(R->label, sizeof(R->label), "<< BACK TO CONTROLS");
                snprintf(R->val, sizeof(R->val), "ESC");
                snprintf(R->desc, sizeof(R->desc), "RETURN TO THE MAIN CONTROLS TAB.");
                R->kind = OV_CTRL_INFO;
                R->is_muted = 1;
            } else if (idx == 1) {
                snprintf(R->label, sizeof(R->label), "KEYBOARD PRESET");
                snprintf(R->val, sizeof(R->val), "%s", g_cfg.kb_preset_wasd ? "WASD" : "RETAIL 1996");
                snprintf(R->desc, sizeof(R->desc), "QUICK-SWITCH BETWEEN 1996 ARROW DEFAULTS AND WASD.");
                R->kind = OV_CTRL_CYCLE;
            } else if (idx >= 2 && idx < 2 + HK_ACTION_COUNT) {
                int act = idx - 2;
                if (act == 0) R->has_divider_above = 1;
                snprintf(R->label, sizeof(R->label), "%s", k_kb_action_names[act]);
                if (s_listening == 1 && s_listen_idx == act) {
                    snprintf(R->val, sizeof(R->val), "PRESS KEY...");
                    snprintf(R->desc, sizeof(R->desc), "PRESS ANY KEY TO BIND  -  ESC TO CANCEL.");
                    R->is_alert = 1;
                } else {
                    host_vk_to_display_name(g_cfg.kb_vk[act], R->val, sizeof(R->val));
                    if (g_cfg.kb_vk[act] == 0) R->is_muted = 1;
                    snprintf(R->desc, sizeof(R->desc), "ENTER/CLICK: REBIND KEY  -  RIGHT-CLICK: RESET TO PRESET.");
                }
                R->kind = OV_CTRL_TEXT;
            } else {
                R->has_divider_above = 1;
                snprintf(R->label, sizeof(R->label), "RESET KEYBOARD DEFAULTS");
                snprintf(R->val, sizeof(R->val), "RESET");
                snprintf(R->desc, sizeof(R->desc), "RESTORES ALL 11 GAMEPLAY KEYS TO 1996 RETAIL DEFAULTS.");
                R->kind = OV_CTRL_ACTION;
            }
        } else if (s_ctrl_sub == 2) {
            if (idx == 0) {
                snprintf(R->label, sizeof(R->label), "<< BACK TO CONTROLS");
                snprintf(R->val, sizeof(R->val), "ESC");
                snprintf(R->desc, sizeof(R->desc), "RETURN TO THE MAIN CONTROLS TAB.");
                R->kind = OV_CTRL_INFO;
                R->is_muted = 1;
            } else if (idx >= 1 && idx < 1 + ENH_HK_COUNT) {
                int act = idx - 1;
                if (act == 0) R->has_divider_above = 1;
                snprintf(R->label, sizeof(R->label), "%s", k_hk_action_names[act]);
                if (s_listening == 2 && s_listen_idx == act) {
                    uint8_t cm = enh_current_mods();
                    snprintf(R->val, sizeof(R->val), "%s%s%sPRESS KEY...",
                             (cm & ENH_MOD_CTRL)  ? "CTRL+"  : "",
                             (cm & ENH_MOD_ALT)   ? "ALT+"   : "",
                             (cm & ENH_MOD_SHIFT) ? "SHIFT+" : "");
                    snprintf(R->desc, sizeof(R->desc), "PRESS ANY KEY OR HOLD CTRL/SHIFT/ALT + KEY  -  ESC TO CANCEL.");
                    R->is_alert = 1;
                } else {
                    enh_hotkey_to_display_name(g_enh.hotkeys[act], R->val, sizeof(R->val));
                    if (g_enh.hotkeys[act].vk == 0) R->is_muted = 1;
                    snprintf(R->desc, sizeof(R->desc),
                             act == ENH_HK_OVERLAY
                                 ? "ENTER/CLICK: REBIND (SUPPORTS COMBOS)  -  RIGHT-CLICK: RESET TO F10."
                                 : "ENTER/CLICK: REBIND (SUPPORTS COMBOS)  -  RIGHT-CLICK: UNBIND.");
                }
                R->kind = OV_CTRL_TEXT;
            } else {
                R->has_divider_above = 1;
                snprintf(R->label, sizeof(R->label), "RESET HOTKEY DEFAULTS");
                snprintf(R->val, sizeof(R->val), "RESET");
                snprintf(R->desc, sizeof(R->desc), "RESTORES F1-F5, F8, F9, SHIFT+F9, AND F10 DEFAULTS.");
                R->kind = OV_CTRL_ACTION;
            }
        } else if (s_ctrl_sub == 3) {
            if (idx == 0) {
                snprintf(R->label, sizeof(R->label), "<< BACK TO CONTROLS");
                snprintf(R->val, sizeof(R->val), "ESC");
                snprintf(R->desc, sizeof(R->desc), "RETURN TO THE MAIN CONTROLS TAB.");
                R->kind = OV_CTRL_INFO;
                R->is_muted = 1;
            } else if (idx >= 1 && idx < 1 + GPA_COUNT) {
                int act = idx - 1;
                if (act == 0) R->has_divider_above = 1;
                snprintf(R->label, sizeof(R->label), "%s", k_gp_action_names[act]);
                if (s_listening == 3 && s_listen_idx == act) {
                    snprintf(R->val, sizeof(R->val), "PRESS BUTTON...");
                    snprintf(R->desc, sizeof(R->desc), "PRESS ANY BUTTON OR TRIGGER ON YOUR GAMEPAD  -  ESC TO CANCEL.");
                    R->is_alert = 1;
                } else {
                    snprintf(R->val, sizeof(R->val), "%s", host_gp_button_display_name(g_cfg.gp_bind[act]));
                    if (g_cfg.gp_bind[act] == GP_NONE) R->is_muted = 1;
                    snprintf(R->desc, sizeof(R->desc),
                             host_gamepad_is_active()
                                 ? "ENTER/CLICK: PRESS GAMEPAD BUTTON  -  LEFT/RIGHT-CLICK: CYCLE."
                                 : "LEFT/RIGHT OR CLICK: CYCLE BUTTON (CONNECT GAMEPAD FOR LIVE CAPTURE).");
                }
                R->kind = OV_CTRL_CYCLE;
            } else {
                R->has_divider_above = 1;
                snprintf(R->label, sizeof(R->label), "RESET GAMEPAD DEFAULTS");
                snprintf(R->val, sizeof(R->val), "RESET");
                snprintf(R->desc, sizeof(R->desc), "RESTORES DEFAULT XBOX / PLAYSTATION BUTTON MAPPINGS.");
                R->kind = OV_CTRL_ACTION;
            }
        }
    } else if (tab == 4) {
        if (s_extras_sub == 1) {
            ShdpNetSnapshot ns;
            dplay_get_net_snapshot(&ns);
            if (idx == 0) {
                snprintf(R->label, sizeof(R->label), "<< BACK TO EXTRAS");
                snprintf(R->val, sizeof(R->val), "ESC");
                snprintf(R->desc, sizeof(R->desc), "RETURN TO THE EXTRAS & MISSIONS LIST.");
                R->kind = OV_CTRL_INFO;
                R->is_muted = 1;
            } else if (idx == 1) {
                R->has_divider_above = 1;
                snprintf(R->label, sizeof(R->label), "MISSION MODE");
                snprintf(R->val, sizeof(R->val), "%s", mis_gen_archetype_name(s_rand_params.archetype));
                snprintf(R->desc, sizeof(R->desc), "SELECT OBJECTIVE ARCHETYPE (OR ANY MODE FOR SURPRISE).");
                R->kind = OV_CTRL_CYCLE;
            } else if (idx == 2) {
                snprintf(R->label, sizeof(R->label), "MAP SIZE");
                snprintf(R->val, sizeof(R->val), "%s", mis_gen_size_name(s_rand_params.size));
                snprintf(R->desc, sizeof(R->desc), "SMALL (32X24), MEDIUM (44X34), OR LARGE (56X44) CORRIDOR NETWORK.");
                R->kind = OV_CTRL_CYCLE;
            } else if (idx == 3) {
                snprintf(R->label, sizeof(R->label), "TILESET THEME");
                snprintf(R->val, sizeof(R->val), "%s",
                         s_rand_params.theme_id == 0u ? "RANDOM" : mis_theme_info(s_rand_params.theme_id)->name);
                snprintf(R->desc, sizeof(R->desc), "PICK ANY OF THE 16 SPACE HULK SHIP THEMES OR RANDOM.");
                R->kind = OV_CTRL_CYCLE;
            } else if (idx == 4) {
                snprintf(R->label, sizeof(R->label), "WAVE INTENSITY");
                snprintf(R->val, sizeof(R->val), "%s", mis_gen_intensity_name(s_rand_params.intensity));
                snprintf(R->desc, sizeof(R->desc), "CONTROLS GENESTEALER ENTRY PORTALS AND REINFORCEMENT TEMPO.");
                R->kind = OV_CTRL_CYCLE;
            } else {
                R->has_divider_above = 1;
                snprintf(R->label, sizeof(R->label), "GENERATE & PLAY");
                if (!sh_enh_enabled()) {
                    snprintf(R->val, sizeof(R->val), "LOCKED (F8)");
                    R->is_muted = 1;
                    R->kind = OV_CTRL_INFO;
                    snprintf(R->desc, sizeof(R->desc), "PRESS F8 TO SWITCH TO ENHANCED MODE TO PLAY RANDOM MISSIONS.");
                } else if (ns.active && !ns.is_host) {
                    snprintf(R->val, sizeof(R->val), "HOST ONLY");
                    R->is_muted = 1;
                    R->kind = OV_CTRL_INFO;
                    snprintf(R->desc, sizeof(R->desc), "ONLY THE MULTIPLAYER HOST CAN ROLL A NEW RANDOM MISSION.");
                } else if (s_rand_status[0]) {
                    snprintf(R->val, sizeof(R->val), "%s", s_rand_status);
                    R->is_positive = 1;
                    R->kind = OV_CTRL_ACTION;
                    snprintf(R->desc, sizeof(R->desc), "SAVED TO USER/EXTRAS/MISSIONS/  -  PRESS ENTER TO ROLL AGAIN.");
                } else {
                    snprintf(R->val, sizeof(R->val), g_cfg.net_enabled ? "ARM MP MAP" : "LAUNCH");
                    R->is_positive = 1;
                    R->kind = OV_CTRL_ACTION;
                    snprintf(R->desc, sizeof(R->desc),
                             g_cfg.net_enabled
                                 ? "GENERATES & ARMS A GUARANTEED-COMPLETABLE MAP FOR YOUR MP HOST LOBBY."
                                 : "GENERATES, VERIFIES, SAVES, AND LAUNCHES A GUARANTEED-COMPLETABLE MAP.");
                }
            }
            return;
        }
        if (idx == 0) {
            snprintf(R->label, sizeof(R->label), "IMPORT 3DO DISC");
            snprintf(R->val, sizeof(R->val), "BROWSE");
            R->is_positive = 1;
            R->kind = OV_CTRL_ACTION;
            snprintf(R->desc, sizeof(R->desc), "PICK A 3DO US OR JAPAN .ISO/.BIN TO IMPORT CUT MAPS & JP VOICES.");
        } else if (idx == 1) {
            snprintf(R->label, sizeof(R->label), "INCLUDE DEV MAPS");
            snprintf(R->val, sizeof(R->val), "%s", s_include_dev_3do ? "ON" : "OFF");
            R->is_positive = s_include_dev_3do;
            R->is_muted = !s_include_dev_3do;
            R->kind = OV_CTRL_TOGGLE;
            snprintf(R->desc, sizeof(R->desc), "WHEN ON, 3DO IMPORT ALSO ADDS THE 5 MINOR DRAFT & DEV TEST MAPS.");
        } else if (idx == 2) {
            snprintf(R->label, sizeof(R->label), "VOICE AUDIO");
            if (!sh_enh_enabled()) {
                snprintf(R->val, sizeof(R->val), "LOCKED");
                R->is_muted = 1;
            } else if (!g_enh_extras.has_voice_jp) {
                snprintf(R->val, sizeof(R->val), "ENGLISH");
                R->is_muted = 1;
                snprintf(R->desc, sizeof(R->desc), "USE IMPORT 3DO DISC ABOVE WITH A 3DO JAPAN DISC FOR JP VOICES.");
            } else {
                snprintf(R->val, sizeof(R->val), "%s", g_enh.voice_lang == ENH_VOICE_JP ? "JAPANESE" : "ENGLISH");
                R->is_positive = (g_enh.voice_lang == ENH_VOICE_JP);
                snprintf(R->desc, sizeof(R->desc), "LIVE SWITCH BETWEEN PC ENGLISH AND 3DO JAPANESE VOICE BANKS.");
            }
            R->kind = OV_CTRL_CYCLE;
        } else if (idx == 3) {
            ShdpNetSnapshot ns;
            dplay_get_net_snapshot(&ns);
            R->has_divider_above = 1;
            snprintf(R->label, sizeof(R->label), "NETPLAY");
            if (ns.active) {
                if (ns.session_lost) {
                    snprintf(R->val, sizeof(R->val), "LINK LOST");
                    R->is_alert = 1;
                } else if (ns.is_host) {
                    uint32_t max_rtt = 0;
                    for (int p = 0; p < ns.peer_count; ++p)
                        if (!ns.peers[p].is_local && ns.peers[p].rtt_ms > max_rtt) max_rtt = ns.peers[p].rtt_ms;
                    if (max_rtt > 0) snprintf(R->val, sizeof(R->val), "HOST %dP %uMS", ns.peer_count, (unsigned)max_rtt);
                    else snprintf(R->val, sizeof(R->val), "HOST %dP OK", ns.peer_count > 0 ? ns.peer_count : 1);
                    R->is_positive = 1;
                } else {
                    if (ns.host_rtt_ms > 0) snprintf(R->val, sizeof(R->val), "JOINED %uMS", (unsigned)ns.host_rtt_ms);
                    else snprintf(R->val, sizeof(R->val), "JOINED OK");
                    R->is_positive = 1;
                }
            } else if (g_cfg.net_enabled) {
                snprintf(R->val, sizeof(R->val), "ON (%d)", g_cfg.net_port);
                R->is_positive = 1;
            } else {
                snprintf(R->val, sizeof(R->val), "OFF");
                R->is_muted = 1;
            }
            snprintf(R->desc, sizeof(R->desc), "ENABLES UDP CO-OP & DEATHMATCH LOBBY MENUS (PORT %d).", g_cfg.net_port);
            R->kind = OV_CTRL_TOGGLE;
        } else if (idx == 4) {
            snprintf(R->label, sizeof(R->label), "DIRECT IP");
            if (s_editing_ip) {
                snprintf(R->val, sizeof(R->val), "%s_", s_ip_buf);
                snprintf(R->desc, sizeof(R->desc), "TYPE HOST IP:PORT, THEN PRESS ENTER TO SAVE OR ESC TO CANCEL.");
            } else if (g_cfg.net_connect_host[0]) {
                if (g_cfg.net_connect_port > 0)
                    snprintf(R->val, sizeof(R->val), "%s:%d", g_cfg.net_connect_host, g_cfg.net_connect_port);
                else
                    snprintf(R->val, sizeof(R->val), "%s", g_cfg.net_connect_host);
                snprintf(R->desc, sizeof(R->desc), "ENTER/CLICK TO EDIT IP; LEFT TO CLEAR BACK TO LAN AUTO.");
            } else {
                snprintf(R->val, sizeof(R->val), "LAN AUTO");
                snprintf(R->desc, sizeof(R->desc), "ENTER/CLICK TO TYPE A DIRECT HOST IP; LEFT FOR 127.0.0.1.");
            }
            R->kind = OV_CTRL_TEXT;
        } else if (idx == 5) {
            R->has_divider_above = 1;
            snprintf(R->label, sizeof(R->label), "RANDOM MISSION GENERATOR");
            snprintf(R->val, sizeof(R->val), "OPEN >");
            R->is_positive = 1;
            R->kind = OV_CTRL_ACTION;
            snprintf(R->desc, sizeof(R->desc), "ROLL GUARANTEED-COMPLETABLE SPACE HULK MAPS (SOLO OR MP HOST).");
        } else if (idx == 6) {
            int has_ed = has_sibling_editor(NULL, 0);
            snprintf(R->label, sizeof(R->label), "LAUNCH MISSION EDITOR");
            snprintf(R->val, sizeof(R->val), has_ed ? "OPEN" : "MISSING");
            R->is_positive = has_ed;
            R->is_muted = !has_ed;
            R->kind = has_ed ? OV_CTRL_ACTION : OV_CTRL_INFO;
            snprintf(R->desc, sizeof(R->desc),
                     has_ed ? "OPENS HULK_EDITOR_X64.EXE TO BUILD OR REMIX CUSTOM .MIS MAPS."
                            : "PLACE HULK_EDITOR_X64.EXE NEXT TO HULK_ENHANCED_X64.EXE.");
        } else if (g_enh_extras.mission_count <= 0) {
            R->has_divider_above = 1;
            snprintf(R->label, sizeof(R->label), "NO EXTRA MISSIONS FOUND");
            snprintf(R->val, sizeof(R->val), "NONE");
            snprintf(R->desc, sizeof(R->desc), "USE RANDOM GENERATOR ABOVE OR DROP .MIS FILES INTO USER/EXTRAS/MISSIONS/.");
            R->kind = OV_CTRL_INFO;
            R->is_muted = 1;
        } else {
            int m_idx = idx - 7;
            if (m_idx == 0) R->has_divider_above = 1;
            if (m_idx >= 0 && m_idx < g_enh_extras.mission_count) {
                const EnhExtraMission *m = &g_enh_extras.missions[m_idx];
                const char *short_name = strstr(m->title, ": ");
                snprintf(R->label, sizeof(R->label), "%s", short_name ? (short_name + 2) : m->title);
                if (!sh_enh_enabled()) {
                    snprintf(R->val, sizeof(R->val), "LOCKED");
                    R->is_muted = 1;
                    R->kind = OV_CTRL_INFO;
                } else if (enh_extras_has_override() &&
                           _stricmp(g_enh_extras.override_mis_path, m->path) == 0) {
                    snprintf(R->val, sizeof(R->val), "PLAYING");
                    R->is_positive = 1;
                    R->kind = OV_CTRL_ACTION;
                } else {
                    snprintf(R->val, sizeof(R->val), "PLAY");
                    R->is_positive = 1;
                    R->kind = OV_CTRL_ACTION;
                }
                snprintf(R->desc, sizeof(R->desc), "%s  -  PRESS ENTER OR CLICK TO LAUNCH.", m->title);
            }
        }
    } else if (tab == 5 && idx >= 0 && idx < 9) {
        snprintf(R->label, sizeof(R->label), "%s", k_cheat_names[idx]);
        if (!cheats_allowed()) {
            snprintf(R->val, sizeof(R->val), "LOCKED");
            snprintf(R->desc, sizeof(R->desc), "CHEATS ARE LOCKED IN MULTIPLAYER AND AUTHENTIC MODE.");
            R->kind = OV_CTRL_INFO;
            R->is_muted = 1;
        } else {
            int on = (G_U32(0x004A2848u) & k_cheat_bits[idx]) != 0u;
            snprintf(R->val, sizeof(R->val), "%s", on ? "ON" : "OFF");
            snprintf(R->desc, sizeof(R->desc), "%s", k_cheat_descs[idx]);
            R->kind = OV_CTRL_TOGGLE;
            R->is_positive = on;
            R->is_muted = !on;
        }
    }
}

typedef struct OvLayout {
    float px, py, pw, ph;
    float tab_y, tab_h, tab_w;
    float list_y, row_h;
    float fscale;
} OvLayout;

static void compute_layout(int cw, int ch, OvLayout *L) {
    L->pw = (float)cw * 0.62f;
    if (L->pw < 560.0f) L->pw = (float)cw * 0.88f;
    if (L->pw > 860.0f) L->pw = 860.0f;
    L->ph = (float)ch * 0.74f;
    if (L->ph < 420.0f) L->ph = (float)ch * 0.88f;
    if (L->ph > 640.0f) L->ph = 640.0f;
    L->px = ((float)cw - L->pw) * 0.5f;
    L->py = ((float)ch - L->ph) * 0.5f;
    L->fscale = (L->ph >= 500.0f) ? 2.0f : 1.5f;
    L->tab_y  = L->py + 50.0f;
    L->tab_h  = 30.0f;
    L->tab_w  = (L->pw - 24.0f) / (float)OV_NUM_TABS;
    L->list_y = L->tab_y + L->tab_h + 14.0f;
    L->row_h  = (L->ph - (L->list_y - L->py) - 52.0f) / (float)OV_MAX_ROWS;
    if (L->row_h < 28.0f) L->row_h = 28.0f;
}

static void get_slider_track_x(const OvLayout *L, float *out_x, float *out_w) {
    float bar_w = (L->pw >= 680.0f) ? 160.0f : 120.0f;
    float val_col = (L->fscale >= 2.0f) ? 142.0f : 108.0f;
    *out_w = bar_w;
    *out_x = L->px + L->pw - 26.0f - val_col - bar_w - 10.0f;
}

int enh_overlay_handle_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    (void)hwnd;
    if (!s_open) return 0;

    switch (msg) {
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN: {
        if (s_listening != 0) {
            if (wp == VK_ESCAPE) {
                s_listening = 0;
                ddshim_repaint();
                return 1;
            }
            if (s_listening == 1) {
                /* Retail gameplay keybind (resolves L/R Ctrl, Shift, Alt distinctly). */
                uint8_t vk = host_resolve_key_vk((uintptr_t)wp, (intptr_t)lp);
                if (vk != 0) {
                    for (int k = 0; k < HK_ACTION_COUNT; ++k) {
                        if (k != s_listen_idx && g_cfg.kb_vk[k] == vk) {
                            g_cfg.kb_vk[k] = 0;
                        }
                    }
                    g_cfg.kb_vk[s_listen_idx] = vk;
                    host_config_sync_live_keyboard();
                    host_config_save_controls();
                    s_listening = 0;
                    ddshim_repaint();
                }
                return 1;
            }
            if (s_listening == 2) {
                /* Enhanced Hotkey combo capture: wait for non-modifier key while holding Ctrl/Shift/Alt. */
                if (wp == VK_SHIFT || wp == VK_LSHIFT || wp == VK_RSHIFT ||
                    wp == VK_CONTROL || wp == VK_LCONTROL || wp == VK_RCONTROL ||
                    wp == VK_MENU || wp == VK_LMENU || wp == VK_RMENU) {
                    ddshim_repaint(); /* refresh live "CTRL+PRESS KEY..." preview */
                    return 1;
                }
                uint8_t vk = (uint8_t)wp;
                if (vk != 0) {
                    g_enh.hotkeys[s_listen_idx].vk   = vk;
                    g_enh.hotkeys[s_listen_idx].mods = enh_current_mods();
                    enh_config_save();
                    s_listening = 0;
                    ddshim_repaint();
                }
                return 1;
            }
            return 1;
        }
        if (s_editing_ip) {
            if (wp == VK_ESCAPE) {
                s_editing_ip = 0;
                ddshim_repaint();
                return 1;
            }
            if (wp == VK_RETURN) {
                s_editing_ip = 0;
                if (s_ip_buf[0]) {
                    host_config_set_connect(s_ip_buf);
                    g_cfg.net_enabled = 1;
                    hl_log("enh_overlay: MP quick-connect set to '%s'", s_ip_buf);
                } else {
                    g_cfg.net_connect_host[0] = '\0';
                    g_cfg.net_connect_port = 0;
                    hl_log("enh_overlay: MP quick-connect cleared (LAN AUTO)");
                }
                ddshim_repaint();
                return 1;
            }
            if (wp == VK_BACK) {
                size_t n = strlen(s_ip_buf);
                if (n > 0) s_ip_buf[n - 1] = '\0';
                ddshim_repaint();
                return 1;
            }
            return 1;
        }
        int cnt = get_tab_count(s_tab);
        uint8_t vk_ex = host_resolve_key_vk((uintptr_t)wp, (intptr_t)lp);
        int is_back = (wp == VK_ESCAPE) ||
                      (g_cfg.kb_vk[HK_PAUSE_BACK] != 0 &&
                       (vk_ex == g_cfg.kb_vk[HK_PAUSE_BACK] || (uint8_t)wp == g_cfg.kb_vk[HK_PAUSE_BACK]));
        if (is_back) {
            if (s_tab == 3 && s_ctrl_sub != 0) {
                s_sel = 4 + s_ctrl_sub;
                s_ctrl_sub = 0;
                s_scroll = 0;
                ddshim_repaint();
                return 1;
            }
            if (s_tab == 4 && s_extras_sub != 0) {
                s_sel = 5;
                s_extras_sub = 0;
                s_scroll = 0;
                ddshim_repaint();
                return 1;
            }
            s_extras_sub = 0;
            enh_overlay_close();
            return 1;
        }
        if (enh_hotkey_matches(g_enh.hotkeys[ENH_HK_OVERLAY], wp)) {
            s_extras_sub = 0;
            enh_overlay_close();
            return 1;
        }
        if (wp == VK_TAB) {
            int dir = (GetKeyState(VK_SHIFT) & 0x8000) ? (OV_NUM_TABS - 1) : 1;
            s_tab = (s_tab + dir) % OV_NUM_TABS;
            s_ctrl_sub = 0;
            s_extras_sub = 0;
            if (s_tab == 4) enh_extras_rescan();
            s_dragging_slider = 0;
            s_drag_row = -1;
            s_sel = 0;
            s_scroll = 0;
            ddshim_repaint();
            return 1;
        }
        if (wp >= '1' && wp <= ('0' + OV_NUM_TABS)) {
            s_tab = (int)(wp - '1');
            s_ctrl_sub = 0;
            s_extras_sub = 0;
            if (s_tab == 4) enh_extras_rescan();
            s_dragging_slider = 0;
            s_drag_row = -1;
            s_sel = 0;
            s_scroll = 0;
            ddshim_repaint();
            return 1;
        }
        if (wp == VK_PRIOR) {
            s_sel -= OV_MAX_ROWS;
            clamp_scroll(cnt);
            ddshim_repaint();
            return 1;
        }
        if (wp == VK_NEXT) {
            s_sel += OV_MAX_ROWS;
            clamp_scroll(cnt);
            ddshim_repaint();
            return 1;
        }
        if (wp == VK_UP || wp == 'W') {
            s_sel = (s_sel + cnt - 1) % cnt;
            clamp_scroll(cnt);
            ddshim_repaint();
            return 1;
        }
        if (wp == VK_DOWN || wp == 'S') {
            s_sel = (s_sel + 1) % cnt;
            clamp_scroll(cnt);
            ddshim_repaint();
            return 1;
        }
        if (wp == VK_LEFT || wp == 'A') {
            adjust_item(s_tab, s_sel, -1);
            ddshim_repaint();
            return 1;
        }
        if (wp == VK_RIGHT || wp == 'D' || wp == VK_RETURN || wp == VK_SPACE) {
            adjust_item(s_tab, s_sel, +1);
            ddshim_repaint();
            return 1;
        }
        return 1;
    }
    case WM_SYSKEYUP:
    case WM_KEYUP:
        if (s_listening == 2) ddshim_repaint();
        return 1;
    case WM_CHAR:
        if (s_editing_ip) {
            char ch = (char)wp;
            if ((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                ch == '.' || ch == ':' || ch == '-') {
                size_t n = strlen(s_ip_buf);
                if (n + 1 < sizeof(s_ip_buf)) {
                    s_ip_buf[n] = ch;
                    s_ip_buf[n + 1] = '\0';
                    ddshim_repaint();
                }
            }
        }
        return 1;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN: {
        float mx = (float)(short)LOWORD(lp);
        float my = (float)(short)HIWORD(lp);
        OvLayout L;
        compute_layout(s_last_cw, s_last_ch, &L);
        if (msg == WM_MOUSEMOVE && s_dragging_slider && s_drag_row >= 0) {
            float bar_x = 0.0f, bar_w = 120.0f;
            get_slider_track_x(&L, &bar_x, &bar_w);
            float frac = (mx - bar_x) / bar_w;
            if (set_slider_frac(s_tab, s_drag_row, frac, 0)) {
                ddshim_repaint();
            }
            return 1;
        }
        if (my >= L.tab_y && my <= L.tab_y + L.tab_h &&
            mx >= L.px + 12.0f && mx <= L.px + L.pw - 12.0f) {
            int t = (int)((mx - (L.px + 12.0f)) / L.tab_w);
            if (t >= 0 && t < OV_NUM_TABS && msg == WM_LBUTTONDOWN) {
                s_editing_ip = 0;
                s_listening = 0;
                s_dragging_slider = 0;
                s_drag_row = -1;
                s_ctrl_sub = 0;
                s_extras_sub = 0;
                s_tab = t;
                if (s_tab == 4) enh_extras_rescan();
                s_sel = 0;
                s_scroll = 0;
                ddshim_repaint();
            }
            return 1;
        }
        int cnt = get_tab_count(s_tab);
        int vis = (cnt > OV_MAX_ROWS) ? OV_MAX_ROWS : cnt;
        if (mx >= L.px + 14.0f && mx <= L.px + L.pw - 14.0f &&
            my >= L.list_y && my < L.list_y + (float)vis * L.row_h) {
            int r = s_scroll + (int)((my - L.list_y) / L.row_h);
            if (r >= 0 && r < cnt) {
                if (s_sel != r) { s_sel = r; ddshim_repaint(); }
                if (msg == WM_LBUTTONDOWN) {
                    OvRowInfo info;
                    get_row_info(s_tab, r, &info);
                    if (info.kind == OV_CTRL_SLIDER) {
                        float bar_x = 0.0f, bar_w = 120.0f;
                        get_slider_track_x(&L, &bar_x, &bar_w);
                        if (mx >= bar_x - 10.0f && mx <= bar_x + bar_w + 10.0f) {
                            s_dragging_slider = 1;
                            s_drag_row = r;
                            set_slider_frac(s_tab, r, (mx - bar_x) / bar_w, 0);
                            ddshim_repaint();
                            return 1;
                        }
                    }
                    adjust_item(s_tab, r, +1);
                    ddshim_repaint();
                }
                if (msg == WM_RBUTTONDOWN) { adjust_item(s_tab, r, -1); ddshim_repaint(); }
            }
        }
        return 1;
    }
    case WM_MOUSEWHEEL: {
        int cnt = get_tab_count(s_tab);
        int delta = (short)HIWORD(wp);
        int step = (cnt > 18) ? 3 : 1;
        if (delta > 0) s_sel -= step;
        else if (delta < 0) s_sel += step;
        clamp_scroll(cnt);
        ddshim_repaint();
        return 1;
    }
    case WM_LBUTTONUP:
        if (s_dragging_slider) {
            int dr = s_drag_row;
            s_dragging_slider = 0;
            s_drag_row = -1;
            if (dr >= 0) save_slider_for_row(s_tab, dr);
            ddshim_repaint();
        }
        return 1;
    case WM_RBUTTONUP:
        return 1;
    default:
        return 0;
    }
}

static void draw_rect(int cw, int ch, float x, float y, float w, float h,
                      float r, float g, float b, float a) {
    float x0 = (x / (float)cw) * 2.0f - 1.0f;
    float x1 = ((x + w) / (float)cw) * 2.0f - 1.0f;
    float y0 = 1.0f - (y / (float)ch) * 2.0f;
    float y1 = 1.0f - ((y + h) / (float)ch) * 2.0f;
    float verts[12] = { x0, y0, x1, y0, x1, y1, x0, y0, x1, y1, x0, y1 };
    g_gl.UseProgram(s_prog);
    g_gl.Uniform4f(s_u_col, r, g, b, a);
    g_gl.BindVertexArray(s_vao);
    g_gl.BindBuffer(GL_ARRAY_BUFFER, s_vbo);
    g_gl.BufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    g_gl.BindVertexArray(0);
}

static void draw_border(int cw, int ch, float x, float y, float w, float h, float t,
                        float r, float g, float b, float a) {
    draw_rect(cw, ch, x, y, w, t, r, g, b, a);
    draw_rect(cw, ch, x, y + h - t, w, t, r, g, b, a);
    draw_rect(cw, ch, x, y, t, h, r, g, b, a);
    draw_rect(cw, ch, x + w - t, y, t, h, r, g, b, a);
}

void enh_overlay_render(int cw, int ch) {
    if (!s_open || cw <= 0 || ch <= 0) return;
    if (!enh_overlay_init()) return;
    s_last_cw = cw;
    s_last_ch = ch;

    /* Live gamepad button capture while listening on Rebind Gamepad sub-page. */
    if (s_listening == 3) {
        HostGpButton pressed = host_gamepad_poll_any_button();
        if (pressed != GP_NONE) {
            int lo = (s_listen_idx < GPA_CURSOR_LEFT_CLICK) ? 0 : GPA_CURSOR_LEFT_CLICK;
            int hi = (s_listen_idx < GPA_CURSOR_LEFT_CLICK) ? GPA_CURSOR_LEFT_CLICK : GPA_COUNT;
            for (int k = lo; k < hi; ++k) {
                if (k != s_listen_idx && g_cfg.gp_bind[k] == pressed) {
                    g_cfg.gp_bind[k] = GP_NONE;
                }
            }
            g_cfg.gp_bind[s_listen_idx] = pressed;
            host_config_save_controls();
            s_listening = 0;
        }
    }

    OvLayout L;
    compute_layout(cw, ch, &L);

    g_gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, cw, ch);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    /* Subtle dark backdrop scrim */
    draw_rect(cw, ch, 0.0f, 0.0f, (float)cw, (float)ch, 0.0f, 0.0f, 0.0f, 0.50f);

    /* Blood Angels Gothic panel body + double crimson/gold borders */
    draw_rect(cw, ch, L.px, L.py, L.pw, L.ph, 0.07f, 0.04f, 0.05f, 0.95f);
    draw_border(cw, ch, L.px, L.py, L.pw, L.ph, 3.0f, 0.62f, 0.10f, 0.10f, 1.0f);
    draw_border(cw, ch, L.px + 5.0f, L.py + 5.0f, L.pw - 10.0f, L.ph - 10.0f, 1.5f, 0.78f, 0.60f, 0.22f, 0.90f);

    /* Header banner */
    draw_rect(cw, ch, L.px + 7.0f, L.py + 7.0f, L.pw - 14.0f, 36.0f, 0.24f, 0.05f, 0.06f, 0.95f);
    enh_font_draw(cw, ch, L.px + 18.0f, L.py + 18.0f, L.fscale * 0.95f,
                  0.95f, 0.78f, 0.32f, 1.0f, 1, "BLOOD ANGELS // OPTIONS");

    const char *badge = g_enh.preset_enhanced ? "ENHANCED" : "AUTHENTIC";
    float bs = L.fscale * 0.78f;
    float bw = enh_font_measure_w(badge, bs);
    draw_rect(cw, ch, L.px + L.pw - 26.0f - bw, L.py + 14.0f, bw + 14.0f, 22.0f,
              g_enh.preset_enhanced ? 0.08f : 0.26f,
              g_enh.preset_enhanced ? 0.26f : 0.18f,
              g_enh.preset_enhanced ? 0.12f : 0.08f, 0.90f);
    draw_border(cw, ch, L.px + L.pw - 26.0f - bw, L.py + 14.0f, bw + 14.0f, 22.0f, 1.0f,
                g_enh.preset_enhanced ? 0.35f : 0.85f,
                g_enh.preset_enhanced ? 0.90f : 0.70f,
                g_enh.preset_enhanced ? 0.45f : 0.30f, 0.90f);
    enh_font_draw(cw, ch, L.px + L.pw - 19.0f - bw, L.py + 20.0f, bs,
                  g_enh.preset_enhanced ? 0.40f : 0.95f,
                  g_enh.preset_enhanced ? 0.98f : 0.80f,
                  g_enh.preset_enhanced ? 0.50f : 0.38f, 1.0f, 1, badge);

    /* Tabs */
    for (int t = 0; t < OV_NUM_TABS; ++t) {
        float tx = L.px + 12.0f + (float)t * L.tab_w;
        int active = (t == s_tab);
        draw_rect(cw, ch, tx + 2.0f, L.tab_y, L.tab_w - 4.0f, L.tab_h,
                  active ? 0.44f : 0.12f,
                  active ? 0.08f : 0.08f,
                  active ? 0.09f : 0.10f, 0.95f);
        draw_border(cw, ch, tx + 2.0f, L.tab_y, L.tab_w - 4.0f, L.tab_h, active ? 2.0f : 1.0f,
                    active ? 0.92f : 0.36f,
                    active ? 0.72f : 0.24f,
                    active ? 0.26f : 0.20f, 0.95f);
        float ts = L.fscale * 0.68f;
        float tw = enh_font_measure_w(k_tab_names[t], ts);
        enh_font_draw(cw, ch, tx + (L.tab_w - tw) * 0.5f, L.tab_y + (L.tab_h - 7.0f * ts) * 0.5f,
                      ts, active ? 1.0f : 0.70f, active ? 0.90f : 0.68f, active ? 0.48f : 0.66f, 1.0f, 1, k_tab_names[t]);
    }

    /* Item rows */
    int cnt = get_tab_count(s_tab);
    clamp_scroll(cnt);
    int vis = (cnt > OV_MAX_ROWS) ? OV_MAX_ROWS : cnt;
    float rs = L.fscale * 0.86f;
    OvRowInfo sel_info;
    memset(&sel_info, 0, sizeof(sel_info));

    for (int row = 0; row < vis; ++row) {
        int i = s_scroll + row;
        float ry = L.list_y + (float)row * L.row_h;
        int sel = (i == s_sel);

        OvRowInfo info;
        get_row_info(s_tab, i, &info);
        if (sel) sel_info = info;

        if (info.has_divider_above && row > 0) {
            draw_rect(cw, ch, L.px + 20.0f, ry - 2.0f, L.pw - 40.0f, 1.0f, 0.65f, 0.46f, 0.18f, 0.55f);
        }

        if (sel) {
            draw_rect(cw, ch, L.px + 14.0f, ry + 1.0f, L.pw - 28.0f, L.row_h - 4.0f, 0.36f, 0.08f, 0.09f, 0.90f);
            draw_border(cw, ch, L.px + 14.0f, ry + 1.0f, L.pw - 28.0f, L.row_h - 4.0f, 1.5f, 0.88f, 0.70f, 0.28f, 0.95f);
        } else if (row & 1) {
            draw_rect(cw, ch, L.px + 14.0f, ry + 1.0f, L.pw - 28.0f, L.row_h - 4.0f, 0.10f, 0.07f, 0.08f, 0.48f);
        }

        float ty = ry + (L.row_h - 3.0f - 7.0f * rs) * 0.5f;
        enh_font_draw(cw, ch, L.px + 28.0f, ty, rs,
                      sel ? 1.0f : 0.85f, sel ? 0.95f : 0.83f, sel ? 0.80f : 0.81f, 1.0f, 1, info.label);

        /* Right-side control rendering by kind */
        float vr = 0.95f, vg = 0.82f, vb = 0.36f;
        if (info.is_alert)         { vr = 1.0f;  vg = 0.28f; vb = 0.24f; }
        else if (info.is_muted)    { vr = 0.60f; vg = 0.52f; vb = 0.52f; }
        else if (info.is_positive) { vr = 0.38f; vg = 0.95f; vb = 0.48f; }

        char disp[80];
        if (info.kind == OV_CTRL_CYCLE && sel) {
            snprintf(disp, sizeof(disp), "< %s >", info.val);
        } else {
            snprintf(disp, sizeof(disp), "%s", info.val);
        }

        float vw = enh_font_measure_w(disp, rs);
        float sb_pad = (cnt > OV_MAX_ROWS) ? 14.0f : 0.0f;
        float vx = L.px + L.pw - 28.0f - sb_pad - vw;

        if (info.kind == OV_CTRL_ACTION || info.kind == OV_CTRL_TOGGLE) {
            float pill_w = vw + 16.0f;
            float pill_h = L.row_h - 10.0f;
            if (pill_h < 18.0f) pill_h = 18.0f;
            float pill_x = L.px + L.pw - 22.0f - sb_pad - pill_w;
            float pill_y = ry + (L.row_h - 3.0f - pill_h) * 0.5f;
            draw_rect(cw, ch, pill_x, pill_y, pill_w, pill_h,
                      info.is_positive ? 0.08f : 0.14f,
                      info.is_positive ? 0.24f : 0.10f,
                      info.is_positive ? 0.11f : 0.11f, 0.90f);
            draw_border(cw, ch, pill_x, pill_y, pill_w, pill_h, 1.0f,
                        vr * 0.85f, vg * 0.85f, vb * 0.85f, 0.85f);
            vx = pill_x + 8.0f;
        } else if (info.kind == OV_CTRL_SLIDER) {
            float bar_x = 0.0f, bar_w = 120.0f;
            get_slider_track_x(&L, &bar_x, &bar_w);
            float bar_h = 10.0f;
            float bar_y = ry + (L.row_h - 3.0f - bar_h) * 0.5f;
            float frac = info.slider_frac;
            if (frac < 0.0f) frac = 0.0f;
            if (frac > 1.0f) frac = 1.0f;
            float fr = 0.88f, fg = 0.66f, fb = 0.24f;
            if (info.slider_ticks) {
                if (frac <= 0.25f)      { fr = 0.32f; fg = 0.88f; fb = 0.44f; }
                else if (frac >= 0.75f) { fr = 0.92f; fg = 0.26f; fb = 0.22f; }
            } else if (info.is_muted) {
                fr = 0.45f; fg = 0.40f; fb = 0.40f;
            }
            draw_rect(cw, ch, bar_x, bar_y, bar_w, bar_h, 0.14f, 0.09f, 0.10f, 0.95f);
            draw_rect(cw, ch, bar_x + 1.0f, bar_y + 1.0f, (bar_w - 2.0f) * frac, bar_h - 2.0f,
                      fr, fg, fb, 0.95f);
            draw_border(cw, ch, bar_x, bar_y, bar_w, bar_h, 1.0f,
                        sel ? 0.92f : 0.62f, sel ? 0.74f : 0.45f, sel ? 0.30f : 0.22f, 0.92f);
            if (info.slider_ticks) {
                /* Center tick mark at Normal (128 / 255) */
                float mx_tick = bar_x + (bar_w - 2.0f) * (128.0f / 255.0f) + 1.0f;
                draw_rect(cw, ch, mx_tick, bar_y - 3.0f, 1.5f, bar_h + 6.0f, 0.85f, 0.72f, 0.36f, 0.75f);
            }
            /* Crisp gold slider thumb handle */
            float thumb_w = 6.0f;
            float thumb_h = bar_h + 6.0f;
            float thumb_x = bar_x + (bar_w - 2.0f) * frac + 1.0f - thumb_w * 0.5f;
            float thumb_y = bar_y - 3.0f;
            draw_rect(cw, ch, thumb_x, thumb_y, thumb_w, thumb_h,
                      sel ? 1.0f : 0.90f, sel ? 0.88f : 0.72f, sel ? 0.44f : 0.32f, 1.0f);
            draw_border(cw, ch, thumb_x, thumb_y, thumb_w, thumb_h, 1.0f, 0.28f, 0.12f, 0.08f, 0.95f);
        }

        enh_font_draw(cw, ch, vx, ty, rs, vr, vg, vb, 1.0f, 1, disp);
    }

    /* Gold scrollbar track + range counter whenever tab exceeds OV_MAX_ROWS */
    if (cnt > OV_MAX_ROWS) {
        float track_x = L.px + L.pw - 18.0f;
        float track_y = L.list_y + 2.0f;
        float track_h = (float)OV_MAX_ROWS * L.row_h - 6.0f;
        draw_rect(cw, ch, track_x, track_y, 5.0f, track_h, 0.16f, 0.11f, 0.12f, 0.85f);
        float thumb_h = track_h * ((float)OV_MAX_ROWS / (float)cnt);
        if (thumb_h < 18.0f) thumb_h = 18.0f;
        float max_scr = (float)(cnt - OV_MAX_ROWS);
        float thumb_y = track_y + (track_h - thumb_h) * ((float)s_scroll / max_scr);
        draw_rect(cw, ch, track_x, thumb_y, 5.0f, thumb_h, 0.88f, 0.70f, 0.26f, 0.95f);

        char sc_buf[24];
        snprintf(sc_buf, sizeof(sc_buf), "%d-%d/%d", s_scroll + 1, s_scroll + vis, cnt);
        float sc_s = L.fscale * 0.56f;
        float sc_w = enh_font_measure_w(sc_buf, sc_s);
        enh_font_draw(cw, ch, L.px + L.pw - 22.0f - sc_w, L.list_y - 11.0f, sc_s,
                      0.82f, 0.70f, 0.36f, 0.90f, 1, sc_buf);
    }

    /* Live contextual description + compact hotkey bar */
    float fy = L.py + L.ph - 36.0f;
    draw_rect(cw, ch, L.px + 10.0f, fy - 4.0f, L.pw - 20.0f, 28.0f, 0.14f, 0.05f, 0.06f, 0.92f);
    draw_border(cw, ch, L.px + 10.0f, fy - 4.0f, L.pw - 20.0f, 28.0f, 1.0f, 0.45f, 0.14f, 0.14f, 0.70f);
    float ds = L.fscale * 0.62f;
    const char *desc = sel_info.desc[0] ? sel_info.desc : "TAB: SWITCH TABS  -  F10/ESC: SAVE & CLOSE";
    float dw = enh_font_measure_w(desc, ds);
    enh_font_draw(cw, ch, L.px + (L.pw - dw) * 0.5f, fy + 4.0f, ds,
                  0.88f, 0.80f, 0.64f, 0.96f, 1, desc);

    glDisable(GL_BLEND);
}
