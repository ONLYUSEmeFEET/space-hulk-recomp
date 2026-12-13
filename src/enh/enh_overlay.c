/*
 * enh_overlay.c - Pure-C11 Blood Angels Gothic Settings Overlay (F10).
 */
#include "enh/enh_overlay.h"
#include "enh/enh_config.h"
#include "enh/enh_extras.h"
#include "enh/enh_font.h"
#include "enh/enh_input.h"
#include "enh/gl_loader.h"
#include "host/ddshim.h"
#include "host/dplay_shim.h"
#include "host/host_config.h"
#include "host/hostlog.h"
#include "host/shims.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define G_U8(va)  (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_U32(va) (*(volatile uint32_t *)(uintptr_t)(va))

static int    s_ready = 0;
static int    s_open  = 0;
static int    s_tab   = 0; /* 0=Display, 1=Timing/PIP, 2=Controls, 3=Extras/MP, 4=Cheats */
static int    s_sel   = 0;
static int    s_scroll = 0;
static int    s_editing_ip = 0;
static char   s_ip_buf[64] = "";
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

#define OV_NUM_TABS 5
#define OV_MAX_ROWS 9

static const char *k_tab_names[OV_NUM_TABS] = {
    "1:DISPLAY", "2:TIMING/PIP", "3:CONTROLS", "4:EXTRAS/MP", "5:CHEATS"
};

static int get_tab_count(int tab) {
    switch (tab) {
    case 0: return 8;
    case 1: return 8;
    case 2: return 5;
    case 3: return 4 + ((g_enh_extras.mission_count > 0) ? g_enh_extras.mission_count : 1);
    case 4: return 9;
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

static const char *k_cheat_names[9] = {
    "AUTO-WIN CLOSE ASSAULT",
    "PLAYER INVINCIBLE",
    "SQUADMATES INVINCIBLE",
    "FAST MISSION WIN",
    "NO GENESTEALER SPAWNS",
    "FREEZE GENESTEALERS",
    "INFINITE AMMO",
    "UNLIMITED FREEZE-TIME",
    "NO WEAPON OVERHEAT/JAM"
};

static const uint32_t k_cheat_bits[9] = {
    0x0001u, 0x0002u, 0x0004u, 0x0008u, 0x0010u,
    0x0020u, 0x0040u, 0x0080u, 0x0100u
};

static int cheats_allowed(void) {
    if (!sh_enh_enabled()) return 0;
    if (g_cfg.net_enabled) return 0;
    if (G_U8(0x0045D4D4u) != 0u) return 0;
    return 1;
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

void enh_overlay_toggle(void) {
    if (g_host.deterministic || g_host.replay_path[0]) return;
    s_open = !s_open;
    s_editing_ip = 0;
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
    enh_input_set_overlay_open(0);
    enh_config_save();
    ddshim_repaint();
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
        case 3: g_enh.hud_4_3_safe = !g_enh.hud_4_3_safe; break;
        case 4: g_enh.fixed_radar = !g_enh.fixed_radar; break;
        case 5: g_enh.texture_filter = (EnhTexFilter)(((int)g_enh.texture_filter + (dir < 0 ? 2 : 1)) % 3); break;
        case 6: g_enh.lighting_mode = (g_enh.lighting_mode == ENH_LIGHT_SMOOTH) ? ENH_LIGHT_PALETTE : ENH_LIGHT_SMOOTH; break;
        case 7: g_enh.crt_scanlines = !g_enh.crt_scanlines; break;
        }
    } else if (tab == 1) {
        static const int k_caps[6] = { 0, 60, 120, 144, 165, 240 };
        switch (idx) {
        case 0: g_enh.camera_interp = !g_enh.camera_interp; break;
        case 1: g_enh.vsync = !g_enh.vsync; break;
        case 2: {
            int ci = 0;
            for (int i = 0; i < 6; ++i) if (k_caps[i] == g_enh.fps_cap) ci = i;
            ci = (ci + (dir < 0 ? 5 : 1)) % 6;
            g_enh.fps_cap = k_caps[ci];
            break;
        }
        case 3: g_enh.pip_enabled = !g_enh.pip_enabled; break;
        case 4: g_enh.pip_layout = (EnhPipLayout)(((int)g_enh.pip_layout + (dir < 0 ? 2 : 1)) % 3); break;
        case 5: g_enh.pip_size = (EnhPipSize)(((int)g_enh.pip_size + (dir < 0 ? 2 : 1)) % 3); break;
        case 6: g_enh.pip_visor_fx = !g_enh.pip_visor_fx; break;
        case 7: g_enh.pip_keep_kia = !g_enh.pip_keep_kia; break;
        }
    } else if (tab == 2) {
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
        }
    } else if (tab == 3) {
        if (idx == 0) {
            if (!sh_enh_enabled() || !g_enh_extras.has_voice_jp) return;
            g_enh.voice_lang = (g_enh.voice_lang == ENH_VOICE_JP) ? ENH_VOICE_EN : ENH_VOICE_JP;
            enh_extras_request_voice_reload();
            enh_config_save();
            return;
        }
        if (idx == 1) {
            g_cfg.net_enabled = !g_cfg.net_enabled;
            hl_log("enh_overlay: MP network mode %s", g_cfg.net_enabled ? "ON" : "OFF");
            return;
        }
        if (idx == 2) {
            if (dir < 0) {
                /* Cycle quick presets: LAN AUTO <-> 127.0.0.1 */
                if (g_cfg.net_connect_host[0]) {
                    g_cfg.net_connect_host[0] = '\0';
                    g_cfg.net_connect_port = 0;
                } else {
                    host_config_set_connect("127.0.0.1");
                    g_cfg.net_enabled = 1;
                }
                return;
            }
            /* Enter inline IP:port edit mode */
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
        if (idx == 3) return; /* read-only live MP session status */
        if (dir <= 0) return; /* Launch only on Enter/Space/Right/LeftClick */
        if (!sh_enh_enabled() || g_enh_extras.mission_count <= 0) return;
        int m_idx = idx - 4;
        if (m_idx >= 0 && m_idx < g_enh_extras.mission_count) {
            if (enh_extras_request_launch(m_idx) == 0) {
                enh_overlay_close();
            }
        }
        return;
    } else if (tab == 4) {
        if (!cheats_allowed() || idx < 0 || idx >= 9) return;
        uint32_t bit = k_cheat_bits[idx];
        uint32_t nv = G_U32(0x004A2848u) ^ bit;
        G_U32(0x004A2848u) = nv;
        G_U32(0x004A2F74u) = nv;
        G_U32(0x004A45E8u) = nv;
        return; /* cheats are session-only, not written to INI */
    }
    enh_config_save();
}

static void get_item_text(int tab, int idx, char *label, size_t lsz, char *val, size_t vsz) {
    label[0] = '\0';
    val[0]   = '\0';
    if (tab == 0) {
        switch (idx) {
        case 0: snprintf(label, lsz, "MASTER PRESET (F8)");     snprintf(val, vsz, "%s", g_enh.preset_enhanced ? "ENHANCED" : "AUTHENTIC"); break;
        case 1: snprintf(label, lsz, "HOR+ WIDESCREEN 16:9");   snprintf(val, vsz, "%s", g_enh.widescreen ? "ON" : "OFF"); break;
        case 2: snprintf(label, lsz, "FOV SCALE");              snprintf(val, vsz, "%.2fX", g_enh.fov_scale); break;
        case 3: snprintf(label, lsz, "HUD ANCHORING");          snprintf(val, vsz, "%s", g_enh.hud_4_3_safe ? "4:3 SAFE" : "EDGE-ANCHORED"); break;
        case 4: snprintf(label, lsz, "MINI-RADAR MODE");        snprintf(val, vsz, "%s", g_enh.fixed_radar ? "FIXED NORTH-UP" : "ROTATING"); break;
        case 5: snprintf(label, lsz, "TEXTURE FILTER");         snprintf(val, vsz, "%s",
                         g_enh.texture_filter == ENH_FILTER_LINEAR ? "LINEAR" :
                         (g_enh.texture_filter == ENH_FILTER_SHARP_BILINEAR ? "SHARP" : "NEAREST")); break;
        case 6: snprintf(label, lsz, "CORRIDOR LIGHTING");      snprintf(val, vsz, "%s", g_enh.lighting_mode == ENH_LIGHT_SMOOTH ? "SMOOTH 60+ FPS" : "PALETTE LUT"); break;
        case 7: snprintf(label, lsz, "CRT SCANLINES");          snprintf(val, vsz, "%s", g_enh.crt_scanlines ? "ON" : "OFF"); break;
        }
    } else if (tab == 1) {
        switch (idx) {
        case 0: snprintf(label, lsz, "60/165+ FPS INTERP");     snprintf(val, vsz, "%s", g_enh.camera_interp ? "ON" : "OFF (12.5 HZ)"); break;
        case 1: snprintf(label, lsz, "VSYNC");                  snprintf(val, vsz, "%s", g_enh.vsync ? "ON" : "OFF"); break;
        case 2: snprintf(label, lsz, "FPS CAP");                if (g_enh.fps_cap <= 0) snprintf(val, vsz, "AUTO (VSYNC)"); else snprintf(val, vsz, "%d FPS", g_enh.fps_cap); break;
        case 3: snprintf(label, lsz, "SQUAD PIP CAMS (F9)");    snprintf(val, vsz, "%s", g_enh.pip_enabled ? "ON" : "OFF"); break;
        case 4: snprintf(label, lsz, "PIP LAYOUT (SHIFT+F9)");  snprintf(val, vsz, "%s",
                         g_enh.pip_layout == ENH_PIP_TOP ? "TOP ROW" :
                         (g_enh.pip_layout == ENH_PIP_SIDES ? "SPLIT SIDES" : "RIGHT 2X2")); break;
        case 5: snprintf(label, lsz, "PIP SIZE");               snprintf(val, vsz, "%s",
                         g_enh.pip_size == ENH_PIP_SMALL ? "SMALL" :
                         (g_enh.pip_size == ENH_PIP_LARGE ? "LARGE" : "MEDIUM")); break;
        case 6: snprintf(label, lsz, "PIP VISOR SCANLINES");    snprintf(val, vsz, "%s", g_enh.pip_visor_fx ? "ON" : "OFF"); break;
        case 7: snprintf(label, lsz, "PIP FALLEN MARINES");     snprintf(val, vsz, "%s", g_enh.pip_keep_kia ? "KEEP STATIC" : "HIDE DEAD"); break;
        }
    } else if (tab == 2) {
        switch (idx) {
        case 0: snprintf(label, lsz, "MOUSE TURNING/PITCH");    snprintf(val, vsz, "%s", g_enh.mouse_turn ? "ON" : "OFF"); break;
        case 1: snprintf(label, lsz, "MOUSE SENSITIVITY");      snprintf(val, vsz, "%.2f", g_enh.mouse_sensitivity); break;
        case 2: snprintf(label, lsz, "INVERT LOOK Y-AXIS");     snprintf(val, vsz, "%s", g_enh.mouse_invert_y ? "ON" : "OFF"); break;
        case 3: snprintf(label, lsz, "TWIN-STICK GAMEPAD");     snprintf(val, vsz, "%s", g_enh.gamepad_twin_stick ? "ON" : "OFF"); break;
        case 4: snprintf(label, lsz, "NO WALL AUTO-TURN (SP)"); snprintf(val, vsz, "%s", g_enh.no_auto_turn ? "ON" : "OFF"); break;
        }
    } else if (tab == 3) {
        if (idx == 0) {
            snprintf(label, lsz, "VOICE LANGUAGE (3DO JP PACK)");
            if (!sh_enh_enabled()) {
                snprintf(val, vsz, "LOCKED");
            } else if (!g_enh_extras.has_voice_jp) {
                snprintf(val, vsz, "EN ONLY");
            } else {
                snprintf(val, vsz, "%s", g_enh.voice_lang == ENH_VOICE_JP ? "JAPANESE" : "ENGLISH");
            }
        } else if (idx == 1) {
            snprintf(label, lsz, "MP NETWORK MODE");
            if (g_cfg.net_enabled) snprintf(val, vsz, "ON (PORT %d)", g_cfg.net_port);
            else snprintf(val, vsz, "OFF");
        } else if (idx == 2) {
            snprintf(label, lsz, "MP QUICK-CONNECT IP");
            if (s_editing_ip) {
                snprintf(val, vsz, "%s_", s_ip_buf);
            } else if (g_cfg.net_connect_host[0]) {
                if (g_cfg.net_connect_port > 0)
                    snprintf(val, vsz, "%s:%d", g_cfg.net_connect_host, g_cfg.net_connect_port);
                else
                    snprintf(val, vsz, "%s", g_cfg.net_connect_host);
            } else {
                snprintf(val, vsz, "LAN AUTO");
            }
        } else if (idx == 3) {
            snprintf(label, lsz, "MP SESSION STATUS");
            ShdpNetSnapshot ns;
            dplay_get_net_snapshot(&ns);
            if (!ns.active) {
                snprintf(val, vsz, "OFFLINE");
            } else if (ns.session_lost) {
                snprintf(val, vsz, "LINK LOST");
            } else if (ns.is_host) {
                uint32_t max_rtt = 0;
                for (int p = 0; p < ns.peer_count; ++p)
                    if (!ns.peers[p].is_local && ns.peers[p].rtt_ms > max_rtt) max_rtt = ns.peers[p].rtt_ms;
                if (max_rtt > 0) snprintf(val, vsz, "HOST %dP (%u MS)", ns.peer_count, (unsigned)max_rtt);
                else snprintf(val, vsz, "HOST %dP (OK)", ns.peer_count > 0 ? ns.peer_count : 1);
            } else {
                if (ns.host_rtt_ms > 0) snprintf(val, vsz, "CLIENT (%u MS)", (unsigned)ns.host_rtt_ms);
                else snprintf(val, vsz, "CLIENT (OK)");
            }
        } else if (g_enh_extras.mission_count <= 0) {
            snprintf(label, lsz, "NO EXTRA MISSIONS IN USER/EXTRAS/MISSIONS");
            snprintf(val, vsz, "NONE");
        } else {
            int m_idx = idx - 4;
            if (m_idx >= 0 && m_idx < g_enh_extras.mission_count) {
                const EnhExtraMission *m = &g_enh_extras.missions[m_idx];
                snprintf(label, lsz, "%s", m->title);
                if (!sh_enh_enabled()) {
                    snprintf(val, vsz, "LOCKED");
                } else if (enh_extras_has_override() &&
                           _stricmp(g_enh_extras.override_mis_path, m->path) == 0) {
                    snprintf(val, vsz, "PLAYING");
                } else {
                    snprintf(val, vsz, "LAUNCH");
                }
            }
        }
    } else if (tab == 4 && idx >= 0 && idx < 9) {
        snprintf(label, lsz, "%s", k_cheat_names[idx]);
        if (!cheats_allowed()) {
            snprintf(val, vsz, "LOCKED");
        } else {
            int on = (G_U32(0x004A2848u) & k_cheat_bits[idx]) != 0u;
            snprintf(val, vsz, "%s", on ? "ACTIVE" : "OFF");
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
    L->ph = (float)ch * 0.72f;
    if (L->ph < 400.0f) L->ph = (float)ch * 0.88f;
    if (L->ph > 620.0f) L->ph = 620.0f;
    L->px = ((float)cw - L->pw) * 0.5f;
    L->py = ((float)ch - L->ph) * 0.5f;
    L->fscale = (L->ph >= 500.0f) ? 2.0f : 1.5f;
    L->tab_y  = L->py + 52.0f;
    L->tab_h  = 30.0f;
    L->tab_w  = (L->pw - 24.0f) / (float)OV_NUM_TABS;
    L->list_y = L->tab_y + L->tab_h + 16.0f;
    L->row_h  = (L->ph - (L->list_y - L->py) - 44.0f) / (float)OV_MAX_ROWS;
    if (L->row_h < 28.0f) L->row_h = 28.0f;
}

int enh_overlay_handle_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    (void)hwnd;
    if (!s_open) return 0;

    switch (msg) {
    case WM_KEYDOWN: {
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
        if (wp == VK_ESCAPE || wp == VK_F10) {
            enh_overlay_close();
            return 1;
        }
        if (wp == VK_TAB) {
            int dir = (GetKeyState(VK_SHIFT) & 0x8000) ? (OV_NUM_TABS - 1) : 1;
            s_tab = (s_tab + dir) % OV_NUM_TABS;
            s_sel = 0;
            s_scroll = 0;
            ddshim_repaint();
            return 1;
        }
        if (wp >= '1' && wp <= ('0' + OV_NUM_TABS)) {
            s_tab = (int)(wp - '1');
            s_sel = 0;
            s_scroll = 0;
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
        return 1; /* swallow all other keys while overlay is open */
    }
    case WM_KEYUP:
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
        /* Tab hit test */
        if (my >= L.tab_y && my <= L.tab_y + L.tab_h &&
            mx >= L.px + 12.0f && mx <= L.px + L.pw - 12.0f) {
            int t = (int)((mx - (L.px + 12.0f)) / L.tab_w);
            if (t >= 0 && t < OV_NUM_TABS && msg == WM_LBUTTONDOWN) {
                s_tab = t;
                s_sel = 0;
                s_scroll = 0;
                ddshim_repaint();
            }
            return 1;
        }
        /* Row hit test */
        int cnt = get_tab_count(s_tab);
        int vis = (cnt > OV_MAX_ROWS) ? OV_MAX_ROWS : cnt;
        if (mx >= L.px + 14.0f && mx <= L.px + L.pw - 14.0f &&
            my >= L.list_y && my < L.list_y + (float)vis * L.row_h) {
            int r = s_scroll + (int)((my - L.list_y) / L.row_h);
            if (r >= 0 && r < cnt) {
                if (s_sel != r) { s_sel = r; ddshim_repaint(); }
                if (msg == WM_LBUTTONDOWN) { adjust_item(s_tab, r, +1); ddshim_repaint(); }
                if (msg == WM_RBUTTONDOWN) { adjust_item(s_tab, r, -1); ddshim_repaint(); }
            }
        }
        return 1;
    }
    case WM_MOUSEWHEEL: {
        int cnt = get_tab_count(s_tab);
        int delta = (short)HIWORD(wp);
        if (delta > 0 && s_sel > 0) --s_sel;
        else if (delta < 0 && s_sel + 1 < cnt) ++s_sel;
        clamp_scroll(cnt);
        ddshim_repaint();
        return 1;
    }
    case WM_LBUTTONUP:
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

    OvLayout L;
    compute_layout(cw, ch, &L);

    g_gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, cw, ch);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    /* Subtle dark backdrop scrim */
    draw_rect(cw, ch, 0.0f, 0.0f, (float)cw, (float)ch, 0.0f, 0.0f, 0.0f, 0.45f);

    /* Blood Angels Gothic panel body + double crimson/gold borders */
    draw_rect(cw, ch, L.px, L.py, L.pw, L.ph, 0.07f, 0.04f, 0.05f, 0.94f);
    draw_border(cw, ch, L.px, L.py, L.pw, L.ph, 3.0f, 0.62f, 0.10f, 0.10f, 1.0f);
    draw_border(cw, ch, L.px + 5.0f, L.py + 5.0f, L.pw - 10.0f, L.ph - 10.0f, 1.5f, 0.78f, 0.60f, 0.22f, 0.90f);

    /* Header banner */
    draw_rect(cw, ch, L.px + 7.0f, L.py + 7.0f, L.pw - 14.0f, 38.0f, 0.24f, 0.05f, 0.06f, 0.95f);
    enh_font_draw(cw, ch, L.px + 18.0f, L.py + 19.0f, L.fscale,
                  0.95f, 0.78f, 0.32f, 1.0f, 1, "BLOOD ANGELS // ENHANCED CONFIG");

    const char *badge = g_enh.preset_enhanced ? "ENHANCED" : "AUTHENTIC";
    float bw = enh_font_measure_w(badge, L.fscale * 0.85f);
    enh_font_draw(cw, ch, L.px + L.pw - 18.0f - bw, L.py + 21.0f, L.fscale * 0.85f,
                  g_enh.preset_enhanced ? 0.35f : 0.85f,
                  g_enh.preset_enhanced ? 0.95f : 0.75f,
                  g_enh.preset_enhanced ? 0.45f : 0.35f, 1.0f, 1, badge);

    /* Tabs */
    for (int t = 0; t < OV_NUM_TABS; ++t) {
        float tx = L.px + 12.0f + (float)t * L.tab_w;
        int active = (t == s_tab);
        draw_rect(cw, ch, tx + 2.0f, L.tab_y, L.tab_w - 4.0f, L.tab_h,
                  active ? 0.42f : 0.12f,
                  active ? 0.08f : 0.08f,
                  active ? 0.09f : 0.10f, 0.95f);
        draw_border(cw, ch, tx + 2.0f, L.tab_y, L.tab_w - 4.0f, L.tab_h, 1.5f,
                    active ? 0.88f : 0.38f,
                    active ? 0.68f : 0.24f,
                    active ? 0.24f : 0.20f, 0.95f);
        float ts = L.fscale * 0.72f;
        float tw = enh_font_measure_w(k_tab_names[t], ts);
        enh_font_draw(cw, ch, tx + (L.tab_w - tw) * 0.5f, L.tab_y + (L.tab_h - 7.0f * ts) * 0.5f,
                      ts, active ? 1.0f : 0.72f, active ? 0.88f : 0.70f, active ? 0.45f : 0.68f, 1.0f, 1, k_tab_names[t]);
    }

    /* Item rows */
    int cnt = get_tab_count(s_tab);
    clamp_scroll(cnt);
    int vis = (cnt > OV_MAX_ROWS) ? OV_MAX_ROWS : cnt;
    float rs = L.fscale * 0.88f;
    for (int row = 0; row < vis; ++row) {
        int i = s_scroll + row;
        float ry = L.list_y + (float)row * L.row_h;
        int sel = (i == s_sel);
        if (sel) {
            draw_rect(cw, ch, L.px + 14.0f, ry, L.pw - 28.0f, L.row_h - 3.0f, 0.38f, 0.09f, 0.10f, 0.88f);
            draw_border(cw, ch, L.px + 14.0f, ry, L.pw - 28.0f, L.row_h - 3.0f, 1.5f, 0.86f, 0.68f, 0.26f, 0.95f);
        } else if (row & 1) {
            draw_rect(cw, ch, L.px + 14.0f, ry, L.pw - 28.0f, L.row_h - 3.0f, 0.10f, 0.07f, 0.08f, 0.55f);
        }

        char label[64], val[64];
        get_item_text(s_tab, i, label, sizeof(label), val, sizeof(val));
        float ty = ry + (L.row_h - 3.0f - 7.0f * rs) * 0.5f;
        enh_font_draw(cw, ch, L.px + 26.0f, ty, rs,
                      sel ? 1.0f : 0.86f, sel ? 0.95f : 0.84f, sel ? 0.78f : 0.82f, 1.0f, 1, label);

        float vw = enh_font_measure_w(val, rs);
        float vr = 0.95f, vg = 0.82f, vb = 0.36f;
        if (strcmp(val, "OFF") == 0 || strcmp(val, "LOCKED") == 0 || strcmp(val, "NONE") == 0 ||
            strcmp(val, "EN ONLY") == 0 || strcmp(val, "OFFLINE") == 0) {
            vr = 0.62f; vg = 0.52f; vb = 0.52f;
        } else if (strcmp(val, "ACTIVE") == 0 || strcmp(val, "ON") == 0 ||
                   strcmp(val, "LAUNCH") == 0 || strcmp(val, "PLAYING") == 0 ||
                   strcmp(val, "JAPANESE") == 0 || strncmp(val, "ON (", 4) == 0 ||
                   strncmp(val, "HOST ", 5) == 0 || strncmp(val, "CLIENT ", 7) == 0) {
            vr = 0.35f; vg = 0.95f; vb = 0.45f;
        } else if (strcmp(val, "LINK LOST") == 0) {
            vr = 1.0f; vg = 0.28f; vb = 0.25f;
        }
        enh_font_draw(cw, ch, L.px + L.pw - 26.0f - vw, ty, rs, vr, vg, vb, 1.0f, 1, val);
    }

    /* Footer hint bar */
    float fy = L.py + L.ph - 28.0f;
    draw_rect(cw, ch, L.px + 10.0f, fy - 4.0f, L.pw - 20.0f, 22.0f, 0.14f, 0.05f, 0.06f, 0.90f);
    const char *hint = (s_tab == 4 && !cheats_allowed())
        ? "CHEATS LOCKED IN MULTIPLAYER & AUTHENTIC MODE  -  F10/ESC: CLOSE"
        : (s_tab == 3)
        ? "UP/DOWN: SELECT MAP  -  ENTER/CLICK: LAUNCH MISSION  -  TAB: CATEGORY  -  F10/ESC: CLOSE"
        : "UP/DOWN: SELECT  -  LEFT/RIGHT/CLICK: CHANGE  -  TAB: CATEGORY  -  F10/ESC: SAVE";
    float hs = L.fscale * 0.62f;
    float hw = enh_font_measure_w(hint, hs);
    enh_font_draw(cw, ch, L.px + (L.pw - hw) * 0.5f, fy + 2.0f, hs,
                  0.82f, 0.74f, 0.60f, 0.95f, 1, hint);

    glDisable(GL_BLEND);
}
