/*
 * ed_main.c - Space Hulk: Vengeance of the Blood Angels Standalone Mission Editor.
 *
 * Pure C11 + SDL2 + OpenGL 3.3 Core (zero extra DLLs beyond SDL2.dll).
 * Supports interactive desktop authoring, 1-click F5 Playtest (--enhanced),
 * and headless CLI verification modes (--roundtrip-test, --selftest-validator,
 * --selftest-templates, --selftest-random).
 */
#include "editor/ed_canvas.h"
#include "editor/ed_state.h"
#include "editor/ed_ui.h"
#include "enh/gl_loader.h"
#include "mission/mis_autowall.h"
#include "mission/mis_format.h"
#include "mission/mis_gen.h"
#include "mission/mis_validate.h"

#include <SDL.h>
#include <windows.h>
#include <commdlg.h>

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void ensure_dir_recursive(const char *dir) {
    char tmp[MAX_PATH];
    snprintf(tmp, sizeof(tmp), "%s", dir);
    for (char *p = tmp + 1; *p; ++p) {
        if (*p == '\\' || *p == '/') {
            if (p > tmp && p[-1] == ':') continue;
            char c = *p; *p = '\0';
            CreateDirectoryA(tmp, NULL);
            *p = c;
        }
    }
    CreateDirectoryA(tmp, NULL);
}

static int path_is_readonly_retail(const char *path) {
    if (!path || !path[0]) return 0;
    char full[MAX_PATH];
    if (!GetFullPathNameA(path, MAX_PATH, full, NULL)) {
        snprintf(full, sizeof(full), "%s", path);
    }
    for (char *p = full; *p; ++p) {
        if (*p == '/') *p = '\\';
        *p = (char)tolower((unsigned char)*p);
    }
    if (strstr(full, "\\hulkdata\\") != NULL) return 1;
    DWORD attr = GetFileAttributesA(path);
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_READONLY)) return 1;
    return 0;
}

/* =========================================================================
 * Headless CLI Self-Tests (--roundtrip-test, --selftest-validator, etc.)
 * ========================================================================= */

static int cli_roundtrip_test(const char *dir) {
    char pattern[MAX_PATH];
    snprintf(pattern, sizeof(pattern), "%s\\*.mis", dir);
    WIN32_FIND_DATAA fd;
    HANDLE hf = FindFirstFileA(pattern, &fd);
    if (hf == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "[roundtrip] ERROR: no .mis files found in %s\n", dir);
        return 1;
    }

    ShMisDoc *doc = (ShMisDoc *)calloc(1, sizeof(ShMisDoc));
    uint8_t  *orig = (uint8_t *)malloc(MIS_FILE_SIZE);
    MisValReport *rep = (MisValReport *)calloc(1, sizeof(MisValReport));
    if (!doc || !orig || !rep) { FindClose(hf); return 1; }

    int total = 0, byte_fails = 0, val_errs_on_retail = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        char full[MAX_PATH];
        snprintf(full, sizeof(full), "%s\\%s", dir, fd.cFileName);
        FILE *fp = fopen(full, "rb");
        if (!fp) continue;
        fseek(fp, 0, SEEK_END);
        long sz = ftell(fp);
        if (sz != (long)MIS_FILE_SIZE) { fclose(fp); continue; }
        fseek(fp, 0, SEEK_SET);
        size_t got = fread(orig, 1, MIS_FILE_SIZE, fp);
        fclose(fp);
        if (got != MIS_FILE_SIZE) continue;

        total++;
        char err[128] = "";
        if (mis_load_file(full, doc, err, sizeof(err)) != 0) {
            fprintf(stderr, "[roundtrip] FAIL load %s: %s\n", fd.cFileName, err);
            byte_fails++;
            continue;
        }
        mis_pack_raw(doc);
        if (memcmp(orig, doc->raw, MIS_FILE_SIZE) != 0) {
            fprintf(stderr, "[roundtrip] FAIL byte mismatch on %s\n", fd.cFileName);
            byte_fails++;
        }

        int errs = mis_validate(doc, rep);
        if (errs > 0) {
            val_errs_on_retail++;
            fprintf(stdout, "[roundtrip] note: retail %s reported %d val issue(s) (first: %s)\n",
                    fd.cFileName, errs, rep->issue_count > 0 ? rep->issues[0].msg : "?");
        }
    } while (FindNextFileA(hf, &fd));
    FindClose(hf);

    free(doc); free(orig); free(rep);
    printf("[roundtrip] checked %d retail .MIS files: %d byte diffs, %d retail validator notes\n",
           total, byte_fails, val_errs_on_retail);
    return (total > 0 && byte_fails == 0) ? 0 : 1;
}

static int cli_selftest_validator(void) {
    ShMisDoc *doc = (ShMisDoc *)calloc(1, sizeof(ShMisDoc));
    MisValReport *rep = (MisValReport *)calloc(1, sizeof(MisValReport));
    if (!doc || !rep) return 1;

    int pass = 0, fail = 0;
#define CHECK_ERR(name, mut) do { \
    mis_init_template(doc, MIS_TMPL_STARTER); \
    mut; \
    int ec = mis_validate(doc, rep); \
    if (ec > 0) { pass++; } \
    else { fprintf(stderr, "[selftest-validator] FAIL: %s did not trigger ERROR\n", name); fail++; } \
} while (0)

    /* Baseline template must have 0 errors */
    mis_init_template(doc, MIS_TMPL_STARTER);
    if (mis_validate(doc, rep) != 0) {
        fprintf(stderr, "[selftest-validator] FAIL: baseline Starter template has %d errors\n", rep->error_count);
        fail++;
    } else {
        pass++;
    }

    CHECK_ERR("grid_over_7500",      { doc->map_w = 100; doc->map_h = 80; });
    CHECK_ERR("grid_dim_too_small",  { doc->map_w = 10; doc->map_h = 10; });
    CHECK_ERR("grid_dim_too_large",  { doc->map_w = 200; doc->map_h = 20; });
    CHECK_ERR("max_span_div0",       { for (uint32_t i = 0; i < MIS_MAX_TILES; ++i) doc->grid1[i] = MIS_G1_WALL; });
    CHECK_ERR("outer_border_breach", { doc->grid1[0] = 0u; });
    CHECK_ERR("door_array_gap",      { doc->doors[0].flags = 0u; doc->doors[1].flags = 0xC000A140u; });
    CHECK_ERR("door_over_40",        { for (int i = 0; i < 41; ++i) { doc->doors[i].flags = 0xC000A140u; doc->doors[i].x = 8; doc->doors[i].y = 11; } });
    CHECK_ERR("seal_door_bad_rect",  { doc->objectives[0].flags = 0xC0000004u; doc->objectives[0].x = 3; doc->objectives[0].y = 3; doc->objectives[0].w = 1; doc->objectives[0].h = 1; });
    CHECK_ERR("rand_spawn_loop",     { doc->items[0].flags = 0x80001000u; doc->rand_spawn_used[0] = 0; });
    CHECK_ERR("order_door_non_door", { doc->orders[1].hdr[2] = 0; doc->orders[1].step_count = 1; doc->orders[1].steps[0].opcode = 0x06u; doc->orders[1].steps[0].x_fp = (3u<<16)|0x8000u; doc->orders[1].steps[0].y_fp = (10u<<16)|0x8000u; });
    CHECK_ERR("order_pickup_oob",    { doc->orders[1].hdr[2] = 0; doc->orders[1].step_count = 1; doc->orders[1].steps[0].opcode = 0x0Bu; doc->orders[1].steps[0].x_fp = 99u; });
    CHECK_ERR("missing_term0_sp",    { doc->terms[0].flags = 0u; });
    CHECK_ERR("timer_zero_min",      { doc->objectives[0].flags = 0x80000006u; doc->objectives[0].param1 = 0x80000000u; });
    CHECK_ERR("two_reach_objs",      { doc->objectives[0].flags = 0xC0000001u; doc->objectives[0].param1 = 0x80000400u; });
    CHECK_ERR("portal_faces_wall",   { doc->portals[0].flags = 0xC0000000u | MIS_DIR_N; doc->portals[0].x = 2; doc->portals[0].y = 2; });
    CHECK_ERR("rle_over_499",        {
        doc->map_w = 50; doc->map_h = 50;
        for (int y = 2; y < 48; ++y)
            for (int x = 2; x < 48; ++x)
                doc->grid1[y * 50 + x] = ((x & 1) == 0) ? 0u : MIS_G1_WALL;
    });
#undef CHECK_ERR

    free(doc); free(rep);
    printf("[selftest-validator] %d PASS, %d FAIL\n", pass, fail);
    return (fail == 0) ? 0 : 1;
}

static int cli_selftest_templates(const char *out_dir) {
    ensure_dir_recursive(out_dir);
    ShMisDoc *doc = (ShMisDoc *)calloc(1, sizeof(ShMisDoc));
    MisValReport *rep = (MisValReport *)calloc(1, sizeof(MisValReport));
    if (!doc || !rep) return 1;

    int fails = 0;
    for (int i = 0; i < MIS_TMPL_COUNT; ++i) {
        mis_init_template(doc, (MisTemplateKind)i);
        int ec = mis_validate(doc, rep);
        int nav = mis_validate_nav_connectivity(doc);
        char path[MAX_PATH], err[128] = "";
        snprintf(path, sizeof(path), "%s\\tmpl_%d.mis", out_dir, i);
        int sc = mis_save_file(path, doc, err, sizeof(err));
        if (ec != 0 || !nav || sc != 0) {
            fprintf(stderr, "[selftest-templates] FAIL %s: errs=%d nav=%d save=%d (%s)\n",
                    mis_template_name((MisTemplateKind)i), ec, nav, sc, err);
            fails++;
        } else {
            printf("[selftest-templates] PASS %s -> %s (nav=%d, rle=%d)\n",
                   mis_template_name((MisTemplateKind)i), path, rep->stats.nav_nodes, rep->stats.rle_runs);
        }
    }
    free(doc); free(rep);
    return (fails == 0) ? 0 : 1;
}

static int cli_selftest_random(int count, const char *out_dir) {
    if (count < 1) count = 10;
    ensure_dir_recursive(out_dir);
    ShMisDoc *doc = (ShMisDoc *)calloc(1, sizeof(ShMisDoc));
    MisValReport *rep = (MisValReport *)calloc(1, sizeof(MisValReport));
    if (!doc || !rep) return 1;

    int pass = 0, fail = 0;
    int saved_arch[MIS_GEN_ARCH_COUNT];
    memset(saved_arch, 0, sizeof(saved_arch));

    for (int i = 0; i < count; ++i) {
        MisGenParams p;
        p.seed      = 0x100001u + (uint32_t)i * 7919u;
        p.archetype = (MisGenArchetype)(1 + (i % (MIS_GEN_ARCH_COUNT - 1)));
        p.size      = (MisGenSize)(i % 3);
        p.theme_id  = 0u;
        p.intensity = (MisGenIntensity)(i % 3);

        MisGenResult res;
        if (mis_gen_generate(&p, doc, &res) != 0) {
            fprintf(stderr, "[selftest-random] FAIL seed=0x%06X arch=%d\n", p.seed, (int)p.archetype);
            fail++;
            continue;
        }
        int ec = mis_validate(doc, rep);
        int nav = mis_validate_nav_connectivity(doc);
        if (ec != 0 || !nav) {
            fprintf(stderr, "[selftest-random] FAIL post-check seed=0x%06X errs=%d nav=%d\n", p.seed, ec, nav);
            fail++;
            continue;
        }
        pass++;
        if (!saved_arch[res.used_archetype]) {
            saved_arch[res.used_archetype] = 1;
            char path[MAX_PATH], err[128] = "";
            snprintf(path, sizeof(path), "%s\\%s", out_dir, res.filename);
            if (mis_save_file(path, doc, err, sizeof(err)) != 0) {
                fprintf(stderr, "[selftest-random] FAIL save %s: %s\n", path, err);
                fail++;
            }
        }
    }

    free(doc); free(rep);
    printf("[selftest-random] %d / %d PASS (%d FAIL)\n", pass, count, fail);
    return (fail == 0) ? 0 : 1;
}

/* =========================================================================
 * Interactive Editor Actions
 * ========================================================================= */

void ed_revalidate(EdApp *app) {
    mis_validate(&app->doc, &app->val);
}

void ed_fit_camera(EdApp *app) {
    int cx, cy, cw, ch;
    ed_canvas_bounds(app, &cx, &cy, &cw, &ch);
    if (cw <= 0 || ch <= 0 || app->doc.map_w <= 0 || app->doc.map_h <= 0) return;
    float px_w = (float)(cw - 32) / (float)app->doc.map_w;
    float px_h = (float)(ch - 32) / (float)app->doc.map_h;
    float tp = (px_w < px_h) ? px_w : px_h;
    if (tp < 8.0f) tp = 8.0f;
    if (tp > 48.0f) tp = 48.0f;
    app->tile_px = floorf(tp);
    app->cam_x = (float)app->doc.map_w * 0.5f;
    app->cam_y = (float)app->doc.map_h * 0.5f;
}

void ed_focus_tile(EdApp *app, int32_t tx, int32_t ty) {
    app->cam_x = (float)tx + 0.5f;
    app->cam_y = (float)ty + 0.5f;
    if (app->tile_px < 20.0f) app->tile_px = 24.0f;
    app->pulse_tx = tx;
    app->pulse_ty = ty;
    app->pulse_timer = 2.0f;
}

void ed_set_toast(EdApp *app, const char *msg) {
    snprintf(app->toast, sizeof(app->toast), "%s", msg ? msg : "");
    app->toast_timer = 3.2f;
}

void ed_action_new_template(EdApp *app, MisTemplateKind kind) {
    mis_init_template(&app->doc, kind);
    app->current_path[0] = '\0';
    app->is_readonly_retail = 0;
    app->dirty = 0;
    app->sel_kind = ED_SEL_NONE;
    app->sel_idx = -1;
    ed_history_clear(&app->hist, &app->doc);
    ed_revalidate(app);
    ed_fit_camera(app);
    ed_set_toast(app, "LOADED TEMPLATE");
}

static void load_mission_path(EdApp *app, const char *path) {
    char err[128] = "";
    if (mis_load_file(path, &app->doc, err, sizeof(err)) != 0) {
        ed_set_toast(app, err);
        return;
    }
    snprintf(app->current_path, sizeof(app->current_path), "%s", path);
    app->is_readonly_retail = path_is_readonly_retail(path);
    app->dirty = 0;
    app->sel_kind = ED_SEL_NONE;
    app->sel_idx = -1;
    app->show_quickstart = 0;
    ed_history_clear(&app->hist, &app->doc);
    ed_revalidate(app);
    ed_fit_camera(app);
    ed_set_toast(app, app->is_readonly_retail ? "OPENED RETAIL MAP (READ-ONLY REMIX)" : "MISSION LOADED");
}

void ed_action_open_dialog(EdApp *app) {
    char file_buf[MAX_PATH] = "";
    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = "Space Hulk Missions (*.mis)\0*.mis\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = sizeof(file_buf);
    ofn.lpstrInitialDir = app->user_missions_dir;
    ofn.lpstrTitle = "Open Space Hulk Mission (.mis)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameA(&ofn)) {
        load_mission_path(app, file_buf);
    }
}

void ed_action_save(EdApp *app, int force_save_as) {
    char target[MAX_PATH];
    if (force_save_as || !app->current_path[0] || app->is_readonly_retail) {
        ensure_dir_recursive(app->user_missions_dir);
        char file_buf[MAX_PATH] = "custom_mission.mis";
        OPENFILENAMEA ofn;
        memset(&ofn, 0, sizeof(ofn));
        ofn.lStructSize = sizeof(ofn);
        ofn.lpstrFilter = "Space Hulk Missions (*.mis)\0*.mis\0";
        ofn.lpstrFile = file_buf;
        ofn.nMaxFile = sizeof(file_buf);
        ofn.lpstrInitialDir = app->user_missions_dir;
        ofn.lpstrDefExt = "mis";
        ofn.lpstrTitle = "Save Space Hulk Mission (.mis)";
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetSaveFileNameA(&ofn)) return;
        if (path_is_readonly_retail(file_buf)) {
            ed_set_toast(app, "CANNOT OVERWRITE RETAIL HULKDATA FILES");
            return;
        }
        snprintf(target, sizeof(target), "%s", file_buf);
    } else {
        snprintf(target, sizeof(target), "%s", app->current_path);
    }

    char err[128] = "";
    if (mis_save_file(target, &app->doc, err, sizeof(err)) != 0) {
        ed_set_toast(app, err);
        return;
    }
    snprintf(app->current_path, sizeof(app->current_path), "%s", target);
    app->is_readonly_retail = 0;
    app->dirty = 0;
    ed_set_toast(app, "MISSION SAVED");
}

void ed_action_roll_random(EdApp *app, int new_seed) {
    MisGenParams p = app->rand_params;
    if (new_seed || !app->rand_seed_hex[0]) {
        p.seed = 0u;
    } else {
        p.seed = (uint32_t)strtoul(app->rand_seed_hex, NULL, 16);
    }
    MisGenResult res;
    if (mis_gen_generate(&p, &app->doc, &res) == 0) {
        snprintf(app->rand_seed_hex, sizeof(app->rand_seed_hex), "%06X", res.used_seed);
        app->current_path[0] = '\0';
        app->is_readonly_retail = 0;
        app->dirty = 1;
        app->sel_kind = ED_SEL_NONE;
        ed_history_clear(&app->hist, &app->doc);
        ed_revalidate(app);
        ed_fit_camera(app);
        ed_set_toast(app, res.title);
    } else {
        ed_set_toast(app, "RANDOM GENERATION FAILED - TRY AGAIN");
    }
}

void ed_action_playtest(EdApp *app) {
    /* Debounce rapid double-clicks during initial launch */
    if (app->playtest_launch_ms != 0u && (GetTickCount() - app->playtest_launch_ms) < 1500u) {
        return;
    }
    ed_revalidate(app);
    if (app->val.error_count > 0) {
        app->modal = ED_MODAL_PLAYTEST_ERR;
        return;
    }

    /* Check if prior playtest instance is still running */
    if (app->playtest_proc) {
        if (WaitForSingleObject(app->playtest_proc, 0) == WAIT_TIMEOUT) {
            TerminateProcess(app->playtest_proc, 0);
            WaitForSingleObject(app->playtest_proc, 1000);
        }
        CloseHandle(app->playtest_proc);
        app->playtest_proc = NULL;
    }

    char extras_dir[MAX_PATH], tmp_mis[MAX_PATH], game_exe[MAX_PATH];
    snprintf(extras_dir, sizeof(extras_dir), "%s\\user\\extras", app->exe_dir);
    ensure_dir_recursive(extras_dir);
    snprintf(tmp_mis, sizeof(tmp_mis), "%s\\_editor_playtest.mis", extras_dir);
    snprintf(game_exe, sizeof(game_exe), "%s\\hulk_enhanced_x64.exe", app->exe_dir);

    if (GetFileAttributesA(game_exe) == INVALID_FILE_ATTRIBUTES) {
        ed_set_toast(app, "HULK_ENHANCED_X64.EXE NOT FOUND NEXT TO EDITOR");
        return;
    }

    char err[128] = "";
    if (mis_save_file(tmp_mis, &app->doc, err, sizeof(err)) != 0) {
        ed_set_toast(app, err);
        return;
    }

    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
             "\"%s\" --enhanced --extra-mission \"%s\" --skip-fmv --windowed 3",
             game_exe, tmp_mis);

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, app->exe_dir, &si, &pi)) {
        AllowSetForegroundWindow(pi.dwProcessId);
        CloseHandle(pi.hThread);
        app->playtest_proc = pi.hProcess;
        app->playtest_launch_ms = GetTickCount();
        ed_set_toast(app, "LAUNCHED PLAYTEST (--ENHANCED)");
    } else {
        ed_set_toast(app, "FAILED TO LAUNCH PLAYTEST");
    }
}

void ed_request_guarded_action(EdApp *app, EdPendingAction act) {
    if (app->dirty) {
        app->pending_act = act;
        app->modal = ED_MODAL_CONFIRM_DIRTY;
        return;
    }
    if (act == ED_ACT_QUIT) app->quit_requested = 1;
    else if (act == ED_ACT_NEW) app->modal = ED_MODAL_NEW_TMPL;
    else if (act == ED_ACT_OPEN) ed_action_open_dialog(app);
    else if (act == ED_ACT_RANDOM) app->modal = ED_MODAL_RANDOM;
}

/* =========================================================================
 * Entry Point
 * ========================================================================= */

int main(int argc, char **argv) {
    const char *open_path = NULL;
    const char *shot_and_exit = NULL;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--roundtrip-test") == 0 && i + 1 < argc) {
            return cli_roundtrip_test(argv[i + 1]);
        }
        if (strcmp(argv[i], "--selftest-validator") == 0) {
            return cli_selftest_validator();
        }
        if (strcmp(argv[i], "--selftest-templates") == 0 && i + 1 < argc) {
            return cli_selftest_templates(argv[i + 1]);
        }
        if (strcmp(argv[i], "--selftest-random") == 0 && i + 2 < argc) {
            return cli_selftest_random(atoi(argv[i + 1]), argv[i + 2]);
        }
        if (strcmp(argv[i], "--open") == 0 && i + 1 < argc) {
            open_path = argv[++i];
        }
        if (strcmp(argv[i], "--shot-and-exit") == 0 && i + 1 < argc) {
            shot_and_exit = argv[++i];
        }
    }

    /* Hide stray console window when double-clicked directly from Explorer */
    if (argc == 1) {
        DWORD pids[4];
        if (GetConsoleProcessList(pids, 4) == 1) {
            FreeConsole();
        }
    }

    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    Uint32 win_flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    if (shot_and_exit) win_flags |= SDL_WINDOW_HIDDEN;
    SDL_Window *win = SDL_CreateWindow(
        "Space Hulk: VOTBA - Mission Editor",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        1280, 720, win_flags);
    if (!win) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GLContext glctx = SDL_GL_CreateContext(win);
    if (!glctx) {
        fprintf(stderr, "SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    SDL_GL_MakeCurrent(win, glctx);
    SDL_GL_SetSwapInterval(1);

    if (sh_gl_load_core33() != 0 || ed_gfx_init() != 0) {
        fprintf(stderr, "OpenGL 3.3 Core initialization failed\n");
        MessageBoxA(NULL, "OpenGL 3.3 Core initialization failed.", "Space Hulk Mission Editor", MB_OK | MB_ICONERROR);
        SDL_GL_DeleteContext(glctx);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    EdApp *app = (EdApp *)calloc(1, sizeof(EdApp));
    if (!app || ed_history_init(&app->hist) != 0) {
        fprintf(stderr, "Out of memory\n");
        return 1;
    }

    /* Resolve module-relative paths */
    GetModuleFileNameA(NULL, app->exe_dir, MAX_PATH);
    char *sl = strrchr(app->exe_dir, '\\');
    if (sl) *sl = '\0';
    snprintf(app->user_missions_dir, sizeof(app->user_missions_dir),
             "%s\\user\\extras\\missions", app->exe_dir);
    ensure_dir_recursive(app->user_missions_dir);

    app->win_w = 1280;
    app->win_h = 720;
    app->show_grid = 1;
    app->show_walls = 1;
    app->show_zones = 1;
    app->show_orders = 1;
    app->show_lamps = 0; /* subtle/off by default; toggle with LAMPS button */
    app->show_quickstart = 1;
    app->paint_wall_style = 1u;
    app->place_dir = MIS_DIR_E;
    app->place_alien_cls = 0x401u;
    app->place_item_sub = 6u;
    app->pick_obj_idx = -1;
    app->dragging_wp_step = -1;
    app->rand_params.size = MIS_GEN_MEDIUM;
    app->rand_params.intensity = MIS_GEN_STANDARD;

    if (open_path) {
        load_mission_path(app, open_path);
    } else {
        ed_action_new_template(app, MIS_TMPL_STARTER);
        app->show_quickstart = 1;
    }

    Uint32 last_ticks = SDL_GetTicks();
    while (!app->quit_requested) {
        Uint32 now = SDL_GetTicks();
        float dt = (float)(now - last_ticks) * 0.001f;
        if (dt > 0.1f) dt = 0.1f;
        last_ticks = now;
        if (app->toast_timer > 0.0f) app->toast_timer -= dt;
        if (app->pulse_timer > 0.0f) app->pulse_timer -= dt;

        app->mouse_clicked = 0;
        app->mouse_rclicked = 0;
        app->wheel_y = 0;
        SDL_Keymod km = SDL_GetModState();
        app->shift_held = ((km & KMOD_SHIFT) != 0);
        app->ctrl_held  = ((km & KMOD_CTRL)  != 0);

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                ed_request_guarded_action(app, ED_ACT_QUIT);
            } else if (ev.type == SDL_DROPFILE) {
                if (ev.drop.file) {
                    load_mission_path(app, ev.drop.file);
                    SDL_free(ev.drop.file);
                }
            } else if (ev.type == SDL_MOUSEMOTION) {
                app->mx = ev.motion.x;
                app->my = ev.motion.y;
                int cx, cy, cw, ch;
                ed_canvas_bounds(app, &cx, &cy, &cw, &ch);
                app->hover_in_canvas = (app->mx >= cx && app->mx < cx + cw && app->my >= cy && app->my < cy + ch);
                ed_canvas_screen_to_tile(app, app->mx, app->my, &app->hover_tx, &app->hover_ty);

                if (app->mmb_down) {
                    int dx = app->mx - app->mmb_start_mx, dy = app->my - app->mmb_start_my;
                    if (!app->mmb_panning && (dx * dx + dy * dy >= 36)) {
                        app->mmb_panning = 1;
                        app->pan_last_mx = app->mx; app->pan_last_my = app->my;
                    }
                    if (app->mmb_panning) {
                        app->cam_x -= (float)(app->mx - app->pan_last_mx) / app->tile_px;
                        app->cam_y -= (float)(app->my - app->pan_last_my) / app->tile_px;
                        app->pan_last_mx = app->mx; app->pan_last_my = app->my;
                    }
                } else if (app->rmb_down) {
                    int dx = app->mx - app->rmb_start_mx, dy = app->my - app->rmb_start_my;
                    if (!app->rmb_is_pan && (dx * dx + dy * dy >= 36)) {
                        app->rmb_is_pan = 1;
                        app->pan_last_mx = app->mx; app->pan_last_my = app->my;
                    }
                    if (app->rmb_is_pan) {
                        app->cam_x -= (float)(app->mx - app->pan_last_mx) / app->tile_px;
                        app->cam_y -= (float)(app->my - app->pan_last_my) / app->tile_px;
                        app->pan_last_mx = app->mx; app->pan_last_my = app->my;
                    }
                } else if (app->lmb_down && app->hover_in_canvas && app->modal == ED_MODAL_NONE) {
                    ed_canvas_on_lmb_drag(app, app->hover_tx, app->hover_ty);
                }
            } else if (ev.type == SDL_MOUSEBUTTONDOWN) {
                app->mx = ev.button.x; app->my = ev.button.y;
                {
                    int cx, cy, cw, ch;
                    ed_canvas_bounds(app, &cx, &cy, &cw, &ch);
                    app->hover_in_canvas = (app->mx >= cx && app->mx < cx + cw && app->my >= cy && app->my < cy + ch);
                    ed_canvas_screen_to_tile(app, app->mx, app->my, &app->hover_tx, &app->hover_ty);
                }
                if (ev.button.button == SDL_BUTTON_LEFT) {
                    app->mouse_clicked = 1;
                    app->mouse_held = 1;
                    if (app->hover_in_canvas && app->modal == ED_MODAL_NONE) {
                        ed_canvas_on_lmb_down(app, app->hover_tx, app->hover_ty);
                    }
                } else if (ev.button.button == SDL_BUTTON_RIGHT) {
                    if (!app->hover_in_canvas || app->modal != ED_MODAL_NONE) {
                        app->mouse_rclicked = 1;
                    } else {
                        app->rmb_down = 1;
                        app->rmb_is_pan = 0;
                        app->rmb_start_mx = app->mx;
                        app->rmb_start_my = app->my;
                    }
                } else if (ev.button.button == SDL_BUTTON_MIDDLE) {
                    app->mmb_down = 1;
                    app->mmb_panning = 0;
                    app->mmb_start_mx = app->mx;
                    app->mmb_start_my = app->my;
                    app->pan_last_mx = app->mx;
                    app->pan_last_my = app->my;
                }
            } else if (ev.type == SDL_MOUSEBUTTONUP) {
                if (ev.button.button == SDL_BUTTON_LEFT) {
                    app->mouse_held = 0;
                    if (app->lmb_down) ed_canvas_on_lmb_up(app, app->hover_tx, app->hover_ty);
                } else if (ev.button.button == SDL_BUTTON_RIGHT) {
                    if (app->rmb_down && !app->rmb_is_pan && app->hover_in_canvas && app->modal == ED_MODAL_NONE) {
                        ed_canvas_on_rclick(app, app->hover_tx, app->hover_ty);
                    }
                    app->rmb_down = 0; app->rmb_is_pan = 0;
                } else if (ev.button.button == SDL_BUTTON_MIDDLE) {
                    if (app->mmb_down && !app->mmb_panning && app->hover_in_canvas && app->modal == ED_MODAL_NONE) {
                        ed_canvas_on_mclick(app, app->hover_tx, app->hover_ty);
                    }
                    app->mmb_down = 0; app->mmb_panning = 0;
                }
            } else if (ev.type == SDL_MOUSEWHEEL) {
                int wy = ev.wheel.y;
                if (wy == 0) continue;
                if (app->modal != ED_MODAL_NONE) {
                    app->wheel_y += wy;
                } else if (app->hover_in_canvas) {
                    if (app->shift_held) {
                        /* Shift + Wheel rotates facing */
                        if (wy > 0) ed_canvas_on_rotate(app);
                        else { ed_canvas_on_rotate(app); ed_canvas_on_rotate(app); ed_canvas_on_rotate(app); }
                    } else if (app->ctrl_held) {
                        /* Ctrl + Wheel cycles wall style or active tool */
                        if (app->tool == ED_TOOL_CARVE || app->tool == ED_TOOL_ROOM || app->tool == ED_TOOL_WALLFACE) {
                            int ns = (int)app->paint_wall_style + (wy > 0 ? 1 : -1);
                            if (ns < 1) ns = 15;
                            if (ns > 15) ns = 1;
                            app->paint_wall_style = (uint32_t)ns;
                        } else {
                            int nt = ((int)app->tool + (wy > 0 ? -1 : 1) + ED_TOOL_COUNT) % ED_TOOL_COUNT;
                            app->tool = (EdTool)nt;
                        }
                    } else {
                        /* Smooth cursor-centered Zoom */
                        int cx, cy, cw, ch;
                        ed_canvas_bounds(app, &cx, &cy, &cw, &ch);
                        float mid_x = (float)cx + (float)cw * 0.5f;
                        float mid_y = (float)cy + (float)ch * 0.5f;
                        float before_x = app->cam_x + ((float)app->mx - mid_x) / app->tile_px;
                        float before_y = app->cam_y + ((float)app->my - mid_y) / app->tile_px;
                        float factor = (wy > 0) ? 1.15f : (1.0f / 1.15f);
                        float nt = app->tile_px * factor;
                        if (nt < 8.0f) nt = 8.0f;
                        if (nt > 64.0f) nt = 64.0f;
                        app->tile_px = nt;
                        app->cam_x = before_x - ((float)app->mx - mid_x) / app->tile_px;
                        app->cam_y = before_y - ((float)app->my - mid_y) / app->tile_px;
                    }
                } else if (app->mx < ED_LEFT_W) {
                    /* Wheel over Left Dock cycles tools */
                    int nt = ((int)app->tool + (wy > 0 ? -1 : 1) + ED_TOOL_COUNT) % ED_TOOL_COUNT;
                    app->tool = (EdTool)nt;
                } else {
                    /* Wheel over Right Inspector adjusts hovered stepper or scrolls panel */
                    app->wheel_y += wy;
                }
            } else if (ev.type == SDL_KEYDOWN) {
                SDL_Keycode sym = ev.key.keysym.sym;
                if (app->rand_seed_editing && app->modal == ED_MODAL_RANDOM) {
                    if (sym == SDLK_BACKSPACE) {
                        size_t l = strlen(app->rand_seed_hex);
                        if (l > 0) app->rand_seed_hex[l - 1] = '\0';
                    } else if (sym == SDLK_RETURN || sym == SDLK_ESCAPE) {
                        app->rand_seed_editing = 0;
                    } else if ((sym >= '0' && sym <= '9') || (sym >= 'a' && sym <= 'f')) {
                        size_t l = strlen(app->rand_seed_hex);
                        if (l < 6) {
                            app->rand_seed_hex[l] = (char)toupper((int)sym);
                            app->rand_seed_hex[l + 1] = '\0';
                        }
                    }
                    continue;
                }
                if (sym == SDLK_ESCAPE) {
                    if (app->modal != ED_MODAL_NONE) { app->modal = ED_MODAL_NONE; app->rand_seed_editing = 0; }
                    else if (app->show_quickstart) app->show_quickstart = 0;
                    else if (app->pick_obj_idx >= 0) app->pick_obj_idx = -1;
                    else app->tool = ED_TOOL_SELECT;
                } else if (sym == SDLK_F5) {
                    ed_action_playtest(app);
                } else if (sym == SDLK_HOME) {
                    ed_fit_camera(app);
                } else if (app->ctrl_held && sym == SDLK_s) {
                    ed_action_save(app, app->shift_held);
                } else if (app->ctrl_held && sym == SDLK_o) {
                    ed_request_guarded_action(app, ED_ACT_OPEN);
                } else if (app->ctrl_held && sym == SDLK_n) {
                    ed_request_guarded_action(app, ED_ACT_NEW);
                } else if (app->ctrl_held && sym == SDLK_z) {
                    if (ed_history_undo(&app->hist, &app->doc)) { app->dirty = 1; ed_revalidate(app); }
                } else if (app->ctrl_held && sym == SDLK_y) {
                    if (ed_history_redo(&app->hist, &app->doc)) { app->dirty = 1; ed_revalidate(app); }
                } else if (app->modal == ED_MODAL_NONE) {
                    if (sym == SDLK_r) ed_canvas_on_rotate(app);
                    else if (sym >= SDLK_1 && sym <= SDLK_9) app->tool = (EdTool)(sym - SDLK_1);
                    else if (sym == SDLK_0) app->tool = ED_TOOL_ALIEN;
                    else if (sym == SDLK_i) app->tool = ED_TOOL_ITEM;
                    else if (sym == SDLK_o) app->tool = ED_TOOL_OBJZONE;
                    else if (sym == SDLK_w) app->cam_y -= 2.0f;
                    else if (sym == SDLK_s) app->cam_y += 2.0f;
                    else if (sym == SDLK_a) app->cam_x -= 2.0f;
                    else if (sym == SDLK_d) app->cam_x += 2.0f;
                    else if (sym == SDLK_UP) {
                        if (app->mx >= app->win_w - ED_RIGHT_W) {
                            app->right_scroll -= 36;
                            if (app->right_scroll < 0) app->right_scroll = 0;
                        } else {
                            app->cam_y -= 2.0f;
                        }
                    } else if (sym == SDLK_DOWN) {
                        if (app->mx >= app->win_w - ED_RIGHT_W) {
                            app->right_scroll += 36;
                        } else {
                            app->cam_y += 2.0f;
                        }
                    } else if (sym == SDLK_LEFT)  app->cam_x -= 2.0f;
                    else if (sym == SDLK_RIGHT) app->cam_x += 2.0f;
                    else if (sym == SDLK_PAGEUP) {
                        app->right_scroll -= 140;
                        if (app->right_scroll < 0) app->right_scroll = 0;
                    } else if (sym == SDLK_PAGEDOWN) {
                        app->right_scroll += 140;
                    }
                }
            }
        }

        SDL_GetWindowSize(win, &app->win_w, &app->win_h);
        glViewport(0, 0, app->win_w, app->win_h);
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glClearColor(0.05f, 0.05f, 0.06f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        ed_canvas_render(app);
        ed_ui_render_and_update(app);

        if (shot_and_exit) {
            static int s_ed_shot_frames = 0;
            app->show_quickstart = 0;
            s_ed_shot_frames++;
            if (s_ed_shot_frames >= 3) {
                int sw = app->win_w, sh = app->win_h;
                int row = (sw * 3 + 3) & ~3;
                uint8_t *rgb = (uint8_t *)malloc((size_t)sw * (size_t)sh * 3u);
                uint8_t *line = (uint8_t *)calloc(1, (size_t)row);
                if (rgb && line) {
                    glPixelStorei(GL_PACK_ALIGNMENT, 1);
                    glReadBuffer(GL_BACK);
                    glReadPixels(0, 0, sw, sh, GL_RGB, GL_UNSIGNED_BYTE, rgb);
                    FILE *fp = fopen(shot_and_exit, "wb");
                    if (fp) {
                        BITMAPFILEHEADER fh;
                        BITMAPINFOHEADER ih;
                        memset(&fh, 0, sizeof(fh));
                        memset(&ih, 0, sizeof(ih));
                        fh.bfType = 0x4D42;
                        fh.bfOffBits = sizeof(fh) + sizeof(ih);
                        fh.bfSize = fh.bfOffBits + (DWORD)(row * sh);
                        ih.biSize = sizeof(ih);
                        ih.biWidth = sw;
                        ih.biHeight = sh;
                        ih.biPlanes = 1;
                        ih.biBitCount = 24;
                        fwrite(&fh, sizeof(fh), 1, fp);
                        fwrite(&ih, sizeof(ih), 1, fp);
                        for (int y = 0; y < sh; ++y) {
                            const uint8_t *src = rgb + (size_t)y * (size_t)sw * 3u;
                            for (int x = 0; x < sw; ++x) {
                                line[x * 3 + 0] = src[x * 3 + 2];
                                line[x * 3 + 1] = src[x * 3 + 1];
                                line[x * 3 + 2] = src[x * 3 + 0];
                            }
                            fwrite(line, 1, (size_t)row, fp);
                        }
                        fclose(fp);
                    }
                }
                free(rgb);
                free(line);
                app->quit_requested = 1;
            }
        }

        SDL_GL_SwapWindow(win);
    }

    if (app->playtest_proc) {
        CloseHandle(app->playtest_proc);
        app->playtest_proc = NULL;
    }
    ed_history_shutdown(&app->hist);
    free(app);
    ed_gfx_shutdown();
    SDL_GL_DeleteContext(glctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
