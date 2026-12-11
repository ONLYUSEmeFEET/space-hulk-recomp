/*
 * main.c – Native x86_64 Windows 11 entry point for the 1:1 HULKW95.EXE C99 Recompilation.
 *
 * Supports:
 *   - Default launch: full 1:1 HULKW95.EXE MainGame (INTRO.TGV -> Title -> Antechamber -> Chapel/Vigil -> Mission)
 *   - --mission <TUT3.MIS|TUT4.MIS|CMP01.MIS|...>: jump directly into any mission
 *   - --verify-captures <dir>: automated steady-state visual verification captures
 *   - --hal-test: clean-room SDL2/OpenGL/Audio/Input + TGV smoke test
 */

#include "platform/audio_sdl.h"
#include "platform/config_ini.h"
#include "platform/fs_hulkdata.h"
#include "platform/input_sdl.h"
#include "platform/video_sdl_gl.h"
#include "recomp/sh_combat_orig.h"
#include "recomp/sh_frontend_orig.h"
#include "recomp/sh_globals.h"
#include "recomp/sh_hal_bridge.h"
#include "recomp/sh_mission_orig.h"
#include "recomp/sh_stealer_ai_orig.h"
#include "recomp/sh_terminator_orig.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void render_and_save(const char *out_dir, const char *filename) {
    char bmp[512];
    sh_orig_app_render();
    sh_hal_present();
    snprintf(bmp, sizeof(bmp), "%s\\%s", out_dir, filename);
    sh_video_save_bmp(bmp);
    printf("[verify] Saved %s\n", bmp);
}

static int run_verify_captures(const char *out_dir) {
    ShInputState inp;

    /* 1. Antechamber, Chapel, Library (Vigil TUT3 preview – verify ZERO FRONT.LUC corruption!) */
    g_sh.AppScreen       = SH_APP_ANTECHAMBER;
    g_sh.MenuCursor      = 0;
    g_sh.AntechamberDoor = 0;
    render_and_save(out_dir, "r5_01_antechamber.bmp");

    g_sh.AppScreen  = SH_APP_CHAPEL_CAMPAIGN;
    g_sh.MenuCursor = 0;
    render_and_save(out_dir, "r5_02_chapel.bmp");

    g_sh.AppScreen       = SH_APP_LIBRARY_VIGIL;
    g_sh.VigilCategory   = 0;
    g_sh.VigilMissionSel = 2; /* TUT3.MIS Escape */
    (void)sh_orig_load_mission_preview(15);
    render_and_save(out_dir, "r5_03_library_vigil_tut3.bmp");

    /* 2. TUT3.MIS (Escape – Wallset 7 SCIFIW): start frame vs escape_07_35.png */
    int tut3 = sh_mission_find_by_name("TUT3");
    if (sh_orig_start_mission(tut3, 128, 0, 1) != 0) {
        fprintf(stderr, "[verify] Failed to load TUT3.MIS\n");
        return 1;
    }
    render_and_save(out_dir, "r5_04_tut3_start.bmp");

    /* Advance North down corridor, open Tactical, then engage Close Assault */
    for (int f = 1; f <= 160; ++f) {
        memset(&inp, 0, sizeof(inp));
        if (f <= 48) inp.actions_held |= SH_ACT_FORWARD;
        if (f >= 60 && f <= 75) inp.actions_held |= SH_ACT_TURN_LEFT;
        if (f == 80) inp.actions_held |= SH_ACT_FIRE_PRIMARY;
        sh_orig_app_tick(&inp, "config.ini");
        if (f == 80) {
            render_and_save(out_dir, "r5_05_tut3_corridor_fire.bmp");
        }
        if (f == 120) {
            memset(&inp, 0, sizeof(inp));
            inp.actions_pressed |= SH_ACT_TACTICAL_FREEZE;
            sh_orig_app_tick(&inp, "config.ini");
            render_and_save(out_dir, "r5_06_tut3_tactical.bmp");
            memset(&inp, 0, sizeof(inp));
            inp.actions_pressed |= SH_ACT_TACTICAL_FREEZE;
            sh_orig_app_tick(&inp, "config.ini");
        }
    }

    /* Force Close Assault engagement on Amael to capture Close Assault Genestealer & Death */
    if (g_sh.ActiveTermPtr) {
        ShStealer *st = &g_sh.Stealers[0];
        memset(st, 0, sizeof(*st));
        st->Cmn.Flags = 0xC0060080u;
        st->Cmn.X     = g_sh.ActiveTermPtr->Cmn.X;
        st->Cmn.Y     = g_sh.ActiveTermPtr->Cmn.Y - 0xC000;
        (void)sh_calc_hulk_ptr(&st->Cmn);
        st->AI_Energy = 1;
        g_sh.ActiveStealerCount++;
        sh_orig_enter_close_combat(g_sh.ActiveTermPtr, st);
        memset(&inp, 0, sizeof(inp));
        sh_orig_app_tick(&inp, "config.ini");
        render_and_save(out_dir, "r5_07_tut3_close_assault.bmp");
    }

    /* 2b. Back out to Library (The Vigil) AFTER loading TUT3 wallset 7 -> verify ZERO purple/LUC corruption! */
    g_sh.AppScreen       = SH_APP_LIBRARY_VIGIL;
    g_sh.VigilCategory   = 0;
    g_sh.VigilMissionSel = 2; /* TUT3.MIS Escape */
    (void)sh_orig_load_mission_preview(15);
    render_and_save(out_dir, "r5_03b_library_after_tut3.bmp");

    /* 3. TUT4.MIS (Covering Fire): multi-part articulated squadmates visible in corridor */
    int tut4 = sh_mission_find_by_name("TUT4");
    if (sh_orig_start_mission(tut4, 128, 0, 1) != 0) {
        fprintf(stderr, "[verify] Failed to load TUT4.MIS\n");
        return 2;
    }
    /* Capture squadmates at clear viewing distance (2 tiles ahead in Sci-Fi corridor) */
    for (int f = 1; f <= 12; ++f) {
        memset(&inp, 0, sizeof(inp));
        sh_orig_app_tick(&inp, "config.ini");
    }
    render_and_save(out_dir, "r5_08_tut4_squadmates.bmp");

    /* 4. CMP01.MIS (Incision – Wallset 2 Derelict/Rock): early & steady-state frame 360 */
    int cmp1 = sh_mission_find_by_name("CMP01");
    if (sh_orig_start_mission(cmp1, 128, 1, 1) != 0) {
        fprintf(stderr, "[verify] Failed to load CMP01.MIS\n");
        return 3;
    }
    for (int f = 1; f <= 360; ++f) {
        memset(&inp, 0, sizeof(inp));
        if (f <= 40) inp.actions_held |= SH_ACT_FORWARD;
        if (f == 120) inp.actions_held |= SH_ACT_FIRE_PRIMARY;
        sh_orig_app_tick(&inp, "config.ini");
        if (f == 120) render_and_save(out_dir, "r5_09_cmp01_f120.bmp");
        if (f == 360) render_and_save(out_dir, "r5_10_cmp01_f360.bmp");
    }

    return 0;
}

int main(int argc, char **argv) {
    const char *cfg_path      = "config.ini";
    const char *start_mission = NULL;
    const char *verify_dir    = NULL;
    int hal_test              = 0;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            cfg_path = argv[++i];
        } else if (strcmp(argv[i], "--mission") == 0 && i + 1 < argc) {
            start_mission = argv[++i];
        } else if (strcmp(argv[i], "--verify-captures") == 0 && i + 1 < argc) {
            verify_dir = argv[++i];
        } else if (strcmp(argv[i], "--hal-test") == 0) {
            hal_test = 1;
        }
    }

    memset(&g_sh, 0, sizeof(g_sh));
    g_sh.FramePaceTicks = SH_PACE_NORMAL_TICKS;
    sh_init_sincos_tables();
    sh_config_load(cfg_path, &g_sh.cfg);
    sh_fs_init(&g_sh.fs);
    sh_fs_add_root(&g_sh.fs, g_sh.cfg.packs_dir);
    sh_fs_add_root(&g_sh.fs, g_sh.cfg.data_dir);
    sh_fs_add_root(&g_sh.fs, "HULKDATA");
    sh_fs_add_root(&g_sh.fs, "../packs");
    sh_fs_add_root(&g_sh.fs, "../data/HULKDATA");
    sh_fs_add_root(&g_sh.fs, "../../data/HULKDATA");

    if (SDL_Init(0) != 0) {
        fprintf(stderr, "[main] SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    if (sh_video_init(&g_sh.cfg, "Space Hulk: Vengeance of the Blood Angels (1:1 Recomp)") != 0) {
        SDL_Quit();
        return 2;
    }
    (void)sh_audio_init(&g_sh.cfg);
    (void)sh_input_init();
    (void)sh_hal_load_shared_assets();
    sh_orig_frontend_init();

    int exit_code = 0;
    if (hal_test) {
        ShInputState poll_inp;
        sh_input_poll(&g_sh.cfg, &poll_inp);
        g_sh.AppScreen = SH_APP_TITLE;
        sh_orig_app_render();
        sh_hal_present();
        if (sh_hal_tgv_start("TGV/CHAPEL.TGV", SH_APP_ANTECHAMBER) == 0) {
            ShInputState empty_inp;
            memset(&empty_inp, 0, sizeof(empty_inp));
            for (int f = 0; f < 30; ++f) {
                sh_orig_app_tick(&empty_inp, cfg_path);
                sh_orig_app_render();
                sh_hal_present();
            }
            sh_hal_tgv_stop();
            printf("[hal-test] 1:1 Recomp HAL + TGV playback OK.\n");
        } else {
            printf("[hal-test] 1:1 Recomp HAL init OK (no HULKDATA mounted).\n");
        }
    } else if (verify_dir) {
        exit_code = run_verify_captures(verify_dir);
    } else {
        if (start_mission) {
            int midx = sh_mission_find_by_name(start_mission);
            if (midx >= 0) {
                (void)sh_orig_start_mission(midx, 128, g_sh_mission_catalog[midx].is_campaign, 1);
            }
        } else {
            (void)sh_hal_tgv_start("TGV/INTRO.TGV", SH_APP_TITLE);
        }

        uint64_t freq = SDL_GetPerformanceFrequency();
        uint64_t prev = SDL_GetPerformanceCounter();
        double accum  = 0.0;

        ShInputState inp;
        uint32_t pending_pressed = 0;
        int pending_lclick = 0, pending_rclick = 0;
        int pending_cx = 0, pending_cy = 0;
        char pending_key[24] = {0};

        while (!g_sh.QuitApp) {
            uint64_t now = SDL_GetPerformanceCounter();
            double dt = (double)(now - prev) / (double)freq;
            prev = now;
            if (dt > 0.1) dt = 0.1;
            accum += dt;

            sh_input_poll(&g_sh.cfg, &inp);
            if (inp.quit_requested) { g_sh.QuitApp = 1; break; }
            if (inp.window_resized) sh_video_on_resize(inp.new_width, inp.new_height);

            pending_pressed |= inp.actions_pressed;
            if (inp.last_key_name[0] != '\0') {
                snprintf(pending_key, sizeof(pending_key), "%s", inp.last_key_name);
            }
            if (inp.mouse_left_clicked || inp.mouse_right_clicked) {
                pending_cx = inp.click_x;
                pending_cy = inp.click_y;
            }
            pending_lclick |= inp.mouse_left_clicked;
            pending_rclick |= inp.mouse_right_clicked;

            int use_mx = (pending_lclick || pending_rclick) ? pending_cx : inp.mouse_x;
            int use_my = (pending_lclick || pending_rclick) ? pending_cy : inp.mouse_y;
            int fb_mx = 0, fb_my = 0;
            inp.tac_mouse_valid = sh_video_window_to_fb(use_mx, use_my, SH_SCREEN_W, SH_SCREEN_H, &fb_mx, &fb_my);
            inp.tac_mouse_fb_x  = fb_mx;
            inp.tac_mouse_fb_y  = fb_my;
            inp.tac_fb_w        = SH_SCREEN_W;
            inp.tac_fb_h        = SH_SCREEN_H;

            double step_dt = (double)sh_hal_get_sim_step_ms() / 1000.0;
            while (accum >= step_dt) {
                ShInputState step_inp = inp;
                step_inp.actions_pressed     = pending_pressed;
                step_inp.mouse_left_clicked  = pending_lclick;
                step_inp.mouse_right_clicked = pending_rclick;
                snprintf(step_inp.last_key_name, sizeof(step_inp.last_key_name), "%s", pending_key);
                sh_orig_app_tick(&step_inp, cfg_path);
                pending_pressed = 0;
                pending_lclick  = 0;
                pending_rclick  = 0;
                pending_key[0]  = '\0';
                accum -= step_dt;
                step_dt = (double)sh_hal_get_sim_step_ms() / 1000.0;
                if (g_sh.QuitApp) break;
            }

            sh_orig_app_render();
            sh_hal_present();
            SDL_Delay(1);
        }
    }

    sh_hal_unload_shared_assets();
    sh_input_shutdown();
    sh_audio_shutdown();
    sh_video_shutdown();
    SDL_Quit();
    return exit_code;
}
