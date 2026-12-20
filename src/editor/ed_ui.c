/*
 * ed_ui.c - Hand-rolled pure-C11 Blood Angels Gothic immediate-mode UI (2.0x scissored).
 *
 * Wider docks (276px left, 368px right) with zero clipped labels, multi-line
 * word-wrapped descriptions/errors, scrollable right inspector, visual legend,
 * Right-Click backward cycling, and Mouse Wheel stepper/list control.
 */
#include "editor/ed_ui.h"
#include "editor/ed_canvas.h"
#include "mission/mis_autowall.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int hit_rect(const EdApp *app, float x, float y, float w, float h) {
    return (app->mx >= (int)x && app->mx < (int)(x + w) &&
            app->my >= (int)y && app->my < (int)(y + h));
}

/* Returns +1 on Left-Click, -1 on Right-Click, 0 otherwise */
static int ui_button_dir(EdApp *app, float x, float y, float w, float h,
                         const char *label, int active, int accent, int disabled) {
    int hov = !disabled && hit_rect(app, x, y, w, h);
    float br = 0.14f, bg = 0.12f, bb = 0.13f;
    float or_ = 0.42f, og = 0.34f, ob = 0.22f;
    float tr = 0.92f, tg = 0.88f, tb = 0.80f;

    if (disabled) {
        br = 0.10f; bg = 0.10f; bb = 0.11f;
        or_ = 0.24f; og = 0.22f; ob = 0.20f;
        tr = 0.45f; tg = 0.44f; tb = 0.42f;
    } else if (accent == 2) {
        br = hov ? 0.14f : 0.09f; bg = hov ? 0.48f : 0.36f; bb = hov ? 0.22f : 0.16f;
        or_ = 0.95f; og = 0.80f; ob = 0.28f;
        tr = 1.0f; tg = 0.98f; tb = 0.88f;
    } else if (accent == 1 || active) {
        br = hov ? 0.56f : 0.44f; bg = hov ? 0.14f : 0.10f; bb = hov ? 0.14f : 0.10f;
        or_ = 0.95f; og = 0.78f; ob = 0.28f;
        tr = 1.0f; tg = 0.95f; tb = 0.80f;
    } else if (hov) {
        br = 0.24f; bg = 0.18f; bb = 0.16f;
        or_ = 0.82f; og = 0.66f; ob = 0.28f;
    }

    ed_gfx_rect(app->win_w, app->win_h, x, y, w, h, br, bg, bb, 0.98f);
    ed_gfx_outline(app->win_w, app->win_h, x, y, w, h, 1.0f, or_, og, ob, 0.95f);
    ed_gfx_text(app->win_w, app->win_h, x + 6.0f, y + (h - 14.0f) * 0.5f, w - 10.0f, tr, tg, tb, 1.0f, label);
    if (!hov) return 0;
    if (app->mouse_clicked)  return  1;
    if (app->mouse_rclicked) return -1;
    return 0;
}

static int ui_button(EdApp *app, float x, float y, float w, float h,
                     const char *label, int active, int accent, int disabled) {
    return ui_button_dir(app, x, y, w, h, label, active, accent, disabled) > 0 ? 1 : 0;
}

/* Numeric stepper supporting +/- buttons, Shift (+/-10), and Mouse Wheel over row */
static int ui_stepper(EdApp *app, float x, float y, float w, const char *label, const char *val_str) {
    int delta = 0;
    int step = app->shift_held ? 10 : 1;
    int hov_row = hit_rect(app, x, y, w, 26.0f);
    if (hov_row && app->wheel_y != 0) {
        delta = (app->wheel_y > 0) ? step : -step;
        app->wheel_y = 0; /* consume wheel so inspector doesn't also scroll */
    }
    ed_gfx_text(app->win_w, app->win_h, x, y + 6.0f, w - 134.0f,
                hov_row ? 0.98f : 0.82f, hov_row ? 0.88f : 0.76f, 0.64f, 1.0f, label);
    float bx = x + w - 128.0f;
    if (ui_button(app, bx, y, 26.0f, 26.0f, "-", 0, 0, 0)) delta = -step;
    ed_gfx_rect(app->win_w, app->win_h, bx + 28.0f, y, 72.0f, 26.0f, 0.08f, 0.08f, 0.10f, 1.0f);
    ed_gfx_outline(app->win_w, app->win_h, bx + 28.0f, y, 72.0f, 26.0f, 1.0f,
                   hov_row ? 0.80f : 0.32f, hov_row ? 0.65f : 0.26f, 0.20f, 0.9f);
    ed_gfx_text(app->win_w, app->win_h, bx + 34.0f, y + 6.0f, 62.0f, 0.96f, 0.90f, 0.72f, 1.0f, val_str);
    if (ui_button(app, bx + 102.0f, y, 26.0f, 26.0f, "+", 0, 0, 0)) delta = step;
    return delta;
}

static void draw_topbar(EdApp *app) {
    int vw = app->win_w, vh = app->win_h;
    ed_gfx_rect(vw, vh, 0, 0, (float)vw, (float)ED_TOPBAR_H, 0.09f, 0.07f, 0.08f, 1.0f);
    ed_gfx_rect(vw, vh, 0, (float)(ED_TOPBAR_H - 2), (float)vw, 2.0f, 0.68f, 0.52f, 0.20f, 0.95f);

    int blocked = (app->modal != ED_MODAL_NONE);
    float x = 8.0f;
    if (ui_button(app, x, 7, 50, 26, "NEW",  0, 0, blocked)) ed_request_guarded_action(app, ED_ACT_NEW);
    x += 54;
    if (ui_button(app, x, 7, 62, 26, "OPEN", 0, 0, blocked)) ed_request_guarded_action(app, ED_ACT_OPEN);
    x += 66;
    if (ui_button(app, x, 7, 62, 26, "SAVE", 0, 0, blocked)) ed_action_save(app, 0);
    x += 66;
    if (ui_button(app, x, 7, 86, 26, "RANDOM", 0, 1, blocked)) {
        app->modal = ED_MODAL_RANDOM;
        app->show_quickstart = 0;
    }
    x += 94;

    ed_gfx_rect(vw, vh, x, 9, 1, 22, 0.55f, 0.44f, 0.22f, 0.8f);
    x += 7;
    if (ui_button(app, x, 7, 62, 26, "UNDO", 0, 0, blocked || !ed_history_can_undo(&app->hist))) {
        if (ed_history_undo(&app->hist, &app->doc)) { app->dirty = 1; ed_revalidate(app); }
    }
    x += 66;
    if (ui_button(app, x, 7, 62, 26, "REDO", 0, 0, blocked || !ed_history_can_redo(&app->hist))) {
        if (ed_history_redo(&app->hist, &app->doc)) { app->dirty = 1; ed_revalidate(app); }
    }
    x += 66;
    if (ui_button(app, x, 7, 50, 26, "FIT", 0, 0, blocked)) ed_fit_camera(app);
    x += 58;

    ed_gfx_rect(vw, vh, x, 9, 1, 22, 0.55f, 0.44f, 0.22f, 0.8f);
    x += 7;
    if (ui_button(app, x, 7, 62, 26, "GRID",  app->show_grid,   0, blocked)) app->show_grid   = !app->show_grid;
    x += 66;
    if (ui_button(app, x, 7, 62, 26, "WALL",  app->show_walls,  0, blocked)) app->show_walls  = !app->show_walls;
    x += 66;
    if (ui_button(app, x, 7, 62, 26, "ZONE",  app->show_zones,  0, blocked)) app->show_zones  = !app->show_zones;
    x += 66;
    if (ui_button(app, x, 7, 74, 26, "ORDER", app->show_orders, 0, blocked)) app->show_orders = !app->show_orders;
    x += 78;
    if (ui_button(app, x, 7, 74, 26, "REACH", app->show_reach,  0, blocked)) app->show_reach  = !app->show_reach;
    x += 78;
    if (ui_button(app, x, 7, 74, 26, "LAMPS", app->show_lamps,  0, blocked)) app->show_lamps  = !app->show_lamps;

    float px = (float)vw - 156.0f;
    int launching = 0;
#ifdef _WIN32
    if (app->playtest_launch_ms != 0u && (GetTickCount() - app->playtest_launch_ms) < 1500u) {
        launching = 1;
    }
#endif
    if (ui_button(app, px, 6, 148, 28, launching ? "LAUNCHING..." : "F5 PLAYTEST", launching, 2, blocked)) {
        ed_action_playtest(app);
    }
}

static void draw_legend_row(int vw, int vh, float x, float y,
                            float r, float g, float b, const char *label) {
    ed_gfx_rect(vw, vh, x, y + 2.0f, 12.0f, 12.0f, r, g, b, 0.95f);
    ed_gfx_outline(vw, vh, x, y + 2.0f, 12.0f, 12.0f, 1.0f, 0.9f, 0.85f, 0.7f, 0.7f);
    ed_gfx_text(vw, vh, x + 18.0f, y, 230.0f, 0.78f, 0.76f, 0.70f, 1.0f, label);
}

static void draw_left_dock(EdApp *app) {
    int vw = app->win_w, vh = app->win_h;
    int dy = ED_TOPBAR_H, dh = vh - ED_TOPBAR_H - ED_STATUS_H;
    ed_gfx_scissor_push(vw, vh, 0, dy, ED_LEFT_W, dh);
    ed_gfx_rect(vw, vh, 0, (float)dy, (float)ED_LEFT_W, (float)dh, 0.08f, 0.07f, 0.08f, 1.0f);
    ed_gfx_rect(vw, vh, (float)(ED_LEFT_W - 1), (float)dy, 1.0f, (float)dh, 0.55f, 0.42f, 0.18f, 0.85f);

    int blocked = (app->modal != ED_MODAL_NONE);
    float y = (float)dy + 8.0f;
    float full_w = (float)ED_LEFT_W - 16.0f;
    float col_w  = (full_w - 6.0f) * 0.5f;

    ed_gfx_text(vw, vh, 10, y, full_w, 0.95f, 0.80f, 0.30f, 1.0f, "TOOLS (WHEEL: CYCLE)");
    y += 22.0f;

    static const char *k_tool_lbl[ED_TOOL_COUNT] = {
        "1 SELECT", "2 CARVE",  "3 ROOM",   "4 WALLS",
        "5 ERASE",  "6 DOOR",   "7 MARINE", "8 ORDERS",
        "9 PORTAL", "0 ALIEN",  "I ITEM",   "O ZONE"
    };
    for (int i = 0; i < ED_TOOL_COUNT; ++i) {
        float bx = (i % 2 == 0) ? 8.0f : (8.0f + col_w + 6.0f);
        float by = y + (float)(i / 2) * 30.0f;
        if (ui_button(app, bx, by, col_w, 26.0f, k_tool_lbl[i], app->tool == (EdTool)i, 0, blocked)) {
            app->tool = (EdTool)i;
            app->pick_obj_idx = -1;
        }
    }
    y += 6.0f * 30.0f + 8.0f;
    ed_gfx_rect(vw, vh, 8, y, full_w, 1, 0.45f, 0.36f, 0.18f, 0.7f);
    y += 10.0f;

    ed_gfx_text(vw, vh, 10, y, full_w, 0.95f, 0.80f, 0.30f, 1.0f, "TOOL OPTIONS");
    y += 22.0f;

    if (app->tool == ED_TOOL_CARVE || app->tool == ED_TOOL_ROOM || app->tool == ED_TOOL_WALLFACE) {
        if (ui_button(app, 8, y, full_w, 26, app->flag_lamp ? "[X] CEILING LAMP" : "[ ] CEILING LAMP",
                      app->flag_lamp, 0, blocked)) {
            app->flag_lamp = !app->flag_lamp;
        }
        y += 30.0f;
        int can_dh = mis_theme_info(app->doc.theme_id)->double_height;
        if (ui_button(app, 8, y, full_w, 26,
                      can_dh ? (app->flag_dbl_height ? "[X] DOUBLE HEIGHT" : "[ ] DOUBLE HEIGHT")
                             : "DBL-HT: THM 3/8/13/14",
                      can_dh && app->flag_dbl_height, 0, blocked || !can_dh)) {
            app->flag_dbl_height = !app->flag_dbl_height;
        }
        y += 30.0f;
        if (ui_button(app, 8, y, full_w, 26, app->flag_hazard ? "[X] HAZARD TILE" : "[ ] HAZARD TILE",
                      app->flag_hazard, 0, blocked)) {
            app->flag_hazard = !app->flag_hazard;
        }
        y += 34.0f;
        ed_gfx_text(vw, vh, 10, y, full_w, 0.80f, 0.74f, 0.64f, 1.0f, "WALL STYLE (1-15)");
        y += 20.0f;
        for (int s = 1; s <= 15; ++s) {
            int col = (s - 1) % 5;
            int row = (s - 1) / 5;
            char sb[8];
            snprintf(sb, sizeof(sb), "%d", s);
            if (ui_button(app, 8.0f + (float)col * 52.0f, y + (float)row * 30.0f, 48.0f, 26.0f,
                          sb, app->paint_wall_style == (uint32_t)s, 0, blocked)) {
                app->paint_wall_style = (uint32_t)s;
            }
        }
    } else if (app->tool == ED_TOOL_DOOR) {
        char db[64];
        snprintf(db, sizeof(db), "KIND: %s", mis_door_kind_name(mis_door_flags_for_kind(app->place_door_kind, 0, 0)));
        int dir = ui_button_dir(app, 8, y, full_w, 28, db, 0, 0, blocked);
        if (dir != 0) app->place_door_kind = (app->place_door_kind + (dir > 0 ? 1 : 5)) % 6;
        y += 34.0f;
        y += ed_gfx_text_wrap(vw, vh, 10, y, full_w - 4, 3, 0.74f, 0.74f, 0.70f, 1.0f,
                              "ONLY PLACES IN 1-TILE CORRIDORS. R-CLICK DOOR TO DELETE.");
    } else if (app->tool == ED_TOOL_ORDER) {
        char tb[64];
        snprintf(tb, sizeof(tb), "MARINE SLOT: %d / 10", app->order_term_slot + 1);
        int dir = ui_button_dir(app, 8, y, full_w, 28, tb, 1, 0, blocked);
        if (dir != 0) {
            app->order_term_slot = (app->order_term_slot + (dir > 0 ? 1 : 9)) % MIS_MAX_ORDER_TRACKS;
            app->sel_kind = ED_SEL_TERM; app->sel_idx = app->order_term_slot;
        }
        y += 34.0f;
        y += ed_gfx_text_wrap(vw, vh, 10, y, full_w - 4, 5, 0.74f, 0.74f, 0.70f, 1.0f,
                              "L-CLICK FLOOR: ADD OR DRAG STEP. R-CLICK: UNDO STEP.");
    } else if (app->tool == ED_TOOL_ALIEN) {
        static const uint32_t k_cls[5] = { 0x401u, 0x801u, 0x1001u, 0x80001u, 0x100001u };
        for (int i = 0; i < 5; ++i) {
            if (ui_button(app, 8, y, full_w, 26, mis_alien_class_name(k_cls[i]),
                          app->place_alien_cls == k_cls[i], 0, blocked)) {
                app->place_alien_cls = k_cls[i];
            }
            y += 30.0f;
        }
    } else if (app->tool == ED_TOOL_ITEM) {
        static const uint8_t k_subs[7] = { 6, 7, 4, 5, 2, 3, 1 };
        for (int i = 0; i < 7; ++i) {
            if (ui_button(app, 8, y, full_w, 26, mis_item_subtype_name(k_subs[i]),
                          app->place_item_sub == k_subs[i], 0, blocked)) {
                app->place_item_sub = k_subs[i];
            }
            y += 30.0f;
        }
    } else {
        char db[64];
        snprintf(db, sizeof(db), "FACING: %s [R]", mis_dir_name(app->place_dir));
        int dir = ui_button_dir(app, 8, y, full_w, 28, db, 0, 0, blocked);
        if (dir != 0) app->place_dir = (app->place_dir + (dir > 0 ? 0x40u : 0xC0u)) & 0xC0u;
        y += 34.0f;
        y += ed_gfx_text_wrap(vw, vh, 10, y, full_w - 4, 5, 0.74f, 0.74f, 0.70f, 1.0f,
                              "L-CLICK: SELECT. R-CLICK: DELETE ENTITY. M-CLICK: PICK.");
    }

    /* Compact Visual Legend pinned near bottom of Left Dock */
    float ly = (float)(dy + dh) - 128.0f;
    if (ly > y + 8.0f) {
        ed_gfx_rect(vw, vh, 8, ly - 6.0f, full_w, 1, 0.45f, 0.36f, 0.18f, 0.7f);
        ed_gfx_text(vw, vh, 10, ly, full_w, 0.95f, 0.80f, 0.30f, 1.0f, "MAP LEGEND");
        ly += 20.0f;
        draw_legend_row(vw, vh, 10, ly, 0.82f, 0.12f, 0.12f, "SPACE MARINE (1-10)"); ly += 19.0f;
        draw_legend_row(vw, vh, 10, ly, 0.95f, 0.75f, 0.18f, "CORRIDOR DOOR");       ly += 19.0f;
        draw_legend_row(vw, vh, 10, ly, 0.80f, 0.12f, 0.45f, "ALIEN ENTRY PORTAL");  ly += 19.0f;
        draw_legend_row(vw, vh, 10, ly, 0.20f, 0.85f, 0.92f, "ITEM / SWITCH");       ly += 19.0f;
        draw_legend_row(vw, vh, 10, ly, 1.00f, 0.88f, 0.45f, "CEILING LAMP (DOT)");
    }

    ed_gfx_scissor_pop();
}

static void draw_right_inspector(EdApp *app) {
    int vw = app->win_w, vh = app->win_h;
    int rx = vw - ED_RIGHT_W, ry = ED_TOPBAR_H, rh = vh - ED_TOPBAR_H - ED_STATUS_H;
    ed_gfx_scissor_push(vw, vh, rx, ry, ED_RIGHT_W, rh);
    ed_gfx_rect(vw, vh, (float)rx, (float)ry, (float)ED_RIGHT_W, (float)rh, 0.08f, 0.07f, 0.08f, 1.0f);
    ed_gfx_rect(vw, vh, (float)rx, (float)ry, 1.0f, (float)rh, 0.55f, 0.42f, 0.18f, 0.85f);

    int blocked = (app->modal != ED_MODAL_NONE);
    float x = (float)rx + 10.0f;
    float w = (float)ED_RIGHT_W - 24.0f;
    float y = (float)ry + 8.0f;

    /* Unified 4-Tab Bar with full readable names */
    static const char *k_tabs[4] = { "SELECT", "MAP", "GOALS", "CHECK" };
    float tw = (w - 12.0f) * 0.25f;
    for (int i = 0; i < 4; ++i) {
        if (ui_button(app, x + (float)i * (tw + 4.0f), y, tw, 26.0f, k_tabs[i],
                      app->right_tab == i, (i == 3 && app->val.error_count > 0) ? 1 : 0, blocked)) {
            app->right_tab = i;
            app->right_scroll = 0;
        }
    }
    ed_gfx_scissor_pop();

    /* Scrollable content region below tabs */
    int cy = ry + 42;
    int ch = rh - 44;
    if (ch <= 0) return;
    ed_gfx_scissor_push(vw, vh, rx + 2, cy, ED_RIGHT_W - 4, ch);

    if (app->right_scroll < 0) app->right_scroll = 0;
    float start_y = (float)cy + 4.0f - (float)app->right_scroll;
    y = start_y;

    ShMisDoc *doc = &app->doc;
    char buf[120];

    if (app->right_tab == 0) {
        if (app->sel_kind == ED_SEL_TERM && app->sel_idx >= 0 && app->sel_idx < MIS_MAX_TERMINATORS) {
            MisTerminator *tm = &doc->terms[app->sel_idx];
            snprintf(buf, sizeof(buf), "MARINE #%d AT (%d,%d)", app->sel_idx + 1, tm->x, tm->y);
            ed_gfx_text(vw, vh, x, y, w, 0.95f, 0.80f, 0.30f, 1.0f, buf); y += 24;

            snprintf(buf, sizeof(buf), "FACING: %s [R]", mis_dir_name(tm->flags));
            int dir = ui_button_dir(app, x, y, w, 26, buf, 0, 0, blocked);
            if (dir != 0) {
                ed_history_push(&app->hist, doc);
                uint32_t nd = (tm->flags + (dir > 0 ? 0x40u : 0xC0u)) & 0xC0u;
                tm->flags = (tm->flags & ~0xC0u) | nd;
                doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
            y += 30;

            static const uint32_t k_pwpn[5] = { 1, 8, 2, 3, 4 };
            snprintf(buf, sizeof(buf), "PRIMARY: %s", mis_weapon_name(tm->wpn1));
            dir = ui_button_dir(app, x, y, w, 26, buf, 0, 0, blocked);
            if (dir != 0) {
                ed_history_push(&app->hist, doc);
                int cur = 0;
                for (int k = 0; k < 5; ++k) if (k_pwpn[k] == tm->wpn1) cur = k;
                tm->wpn1 = k_pwpn[(cur + (dir > 0 ? 1 : 4)) % 5];
                /* Keep paired melee loadouts legal per official Space Hulk rules */
                if (tm->wpn1 == 3u) tm->wpn2 = 3u;
                else if (tm->wpn1 == 4u) tm->wpn2 = 5u;
                else if (tm->wpn2 == 3u || tm->wpn2 == 5u) tm->wpn2 = 0u;
                mis_term_apply_default_ammo(tm);
                doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
            y += 30;

            static const uint32_t k_swpn[6] = { 0, 6, 7, 9, 5, 3 };
            snprintf(buf, sizeof(buf), "SECOND: %s", mis_weapon_name(tm->wpn2));
            dir = ui_button_dir(app, x, y, w, 26, buf, 0, 0, blocked);
            if (dir != 0) {
                ed_history_push(&app->hist, doc);
                int cur = 0;
                for (int k = 0; k < 6; ++k) if (k_swpn[k] == tm->wpn2) cur = k;
                tm->wpn2 = k_swpn[(cur + (dir > 0 ? 1 : 5)) % 6];
                if (tm->wpn2 == 3u) tm->wpn1 = 3u;
                else if (tm->wpn2 == 5u) tm->wpn1 = 4u;
                else if (tm->wpn1 == 3u || tm->wpn1 == 4u) tm->wpn1 = 1u;
                mis_term_apply_default_ammo(tm);
                doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
            y += 30;

            if (tm->wpn1 == 8u || tm->wpn1 == 2u) {
                int amax = (tm->wpn1 == 8u) ? 6 : 50;
                char vb[32];
                snprintf(vb, sizeof(vb), "%u", (unsigned)tm->ammo1);
                int da = ui_stepper(app, x, y, w, (tm->wpn1 == 8u) ? "FLAMER AMMO" : "CANNON AMMO", vb);
                if (da != 0 && !blocked) {
                    int na = (int)tm->ammo1 + da;
                    if (na < 0) na = 0;
                    if (na > amax) na = amax;
                    if ((uint32_t)na != tm->ammo1) {
                        ed_history_push(&app->hist, doc);
                        tm->ammo1 = (uint32_t)na;
                        doc->modified = 1; app->dirty = 1; ed_revalidate(app);
                    }
                }
                y += 30;
                snprintf(vb, sizeof(vb), "%u", (unsigned)tm->reserve1);
                int dr = ui_stepper(app, x, y, w, "RESERVE CLIPS", vb);
                if (dr != 0 && !blocked) {
                    int nr = (int)tm->reserve1 + (dr > 0 ? 1 : -1);
                    if (nr < 0) nr = 0;
                    if (nr > 5) nr = 5;
                    if ((uint32_t)nr != tm->reserve1) {
                        ed_history_push(&app->hist, doc);
                        tm->reserve1 = (uint32_t)nr;
                        doc->modified = 1; app->dirty = 1; ed_revalidate(app);
                    }
                }
                y += 30;
            }
            if (tm->wpn2 == 9u) {
                char vb[32];
                snprintf(vb, sizeof(vb), "%u", (unsigned)tm->ammo2);
                int da2 = ui_stepper(app, x, y, w, "CYCLONE AMMO", vb);
                if (da2 != 0 && !blocked) {
                    int na2 = (int)tm->ammo2 + da2;
                    if (na2 < 0) na2 = 0;
                    if (na2 > 10) na2 = 10;
                    if ((uint32_t)na2 != tm->ammo2) {
                        ed_history_push(&app->hist, doc);
                        tm->ammo2 = (uint32_t)na2;
                        doc->modified = 1; app->dirty = 1; ed_revalidate(app);
                    }
                }
                y += 30;
                snprintf(vb, sizeof(vb), "%u", (unsigned)tm->reserve2);
                int dr2 = ui_stepper(app, x, y, w, "MISSILE RACKS", vb);
                if (dr2 != 0 && !blocked) {
                    int nr2 = (int)tm->reserve2 + (dr2 > 0 ? 1 : -1);
                    if (nr2 < 0) nr2 = 0;
                    if (nr2 > 5) nr2 = 5;
                    if ((uint32_t)nr2 != tm->reserve2) {
                        ed_history_push(&app->hist, doc);
                        tm->reserve2 = (uint32_t)nr2;
                        doc->modified = 1; app->dirty = 1; ed_revalidate(app);
                    }
                }
                y += 30;
            }
            y += 4;

            if (ui_button(app, x, y, w, 26, "DELETE MARINE", 0, 1, blocked)) {
                ed_history_push(&app->hist, doc);
                tm->flags = 0u; app->sel_kind = ED_SEL_NONE;
                doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
            y += 36;

            MisOrderTrack *tr = &doc->orders[app->sel_idx];
            int tr_act = ((tr->hdr[2] & 0x40u) == 0u) && (tr->step_count > 0);
            snprintf(buf, sizeof(buf), "STANDING ORDERS (%d STEPS)", tr->step_count);
            ed_gfx_text(vw, vh, x, y, w, 0.95f, 0.80f, 0.30f, 1.0f, buf); y += 22;

            if (ui_button(app, x, y, w * 0.52f, 26, tr_act ? "[X] ACTIVE" : "[ ] INACTIVE", tr_act, 0, blocked)) {
                ed_history_push(&app->hist, doc);
                tr->hdr[2] ^= 0x40u; doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
            if (ui_button(app, x + w * 0.55f, y, w * 0.45f, 26, "CLEAR ALL", 0, 0, blocked)) {
                ed_history_push(&app->hist, doc);
                tr->step_count = 0; tr->hdr[2] |= 0x40u; doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
            y += 32;

            static const uint32_t k_ops[7] = { 0x02, 0x03, 0x04, 0x06, 0x07, 0x08, 0x00 };
            for (int k = 0; k < tr->step_count; ++k) {
                snprintf(buf, sizeof(buf), "%d. %s (%d,%d)", k + 1,
                         mis_order_opcode_name(tr->steps[k].opcode),
                         (int)((int32_t)tr->steps[k].x_fp >> 16),
                         (int)((int32_t)tr->steps[k].y_fp >> 16));
                int odir = ui_button_dir(app, x, y, w - 32.0f, 26, buf, app->sel_order_step == k, 0, blocked);
                if (odir != 0) {
                    app->sel_order_step = k;
                    ed_history_push(&app->hist, doc);
                    int cur = 0;
                    for (int m = 0; m < 7; ++m) if (k_ops[m] == tr->steps[k].opcode) cur = m;
                    tr->steps[k].opcode = k_ops[(cur + (odir > 0 ? 1 : 6)) % 7];
                    doc->modified = 1; app->dirty = 1; ed_revalidate(app);
                }
                if (ui_button(app, x + w - 28.0f, y, 28.0f, 26, "X", 0, 0, blocked)) {
                    ed_history_push(&app->hist, doc);
                    for (int m = k; m + 1 < tr->step_count; ++m) tr->steps[m] = tr->steps[m + 1];
                    tr->step_count--;
                    if (tr->step_count == 0) tr->hdr[2] |= 0x40u;
                    doc->modified = 1; app->dirty = 1; ed_revalidate(app);
                    break;
                }
                y += 30;
            }
        } else if (app->sel_kind == ED_SEL_DOOR && app->sel_idx >= 0) {
            MisDoor *d = &doc->doors[app->sel_idx];
            snprintf(buf, sizeof(buf), "DOOR #%d AT (%d,%d)", app->sel_idx + 1, d->x, d->y);
            ed_gfx_text(vw, vh, x, y, w, 0.95f, 0.80f, 0.30f, 1.0f, buf); y += 26;
            snprintf(buf, sizeof(buf), "KIND: %s", mis_door_kind_name(d->flags));
            int dir = ui_button_dir(app, x, y, w, 26, buf, 0, 0, blocked);
            if (dir != 0) {
                ed_history_push(&app->hist, doc);
                int ki = (mis_door_kind_index(d->flags) + (dir > 0 ? 1 : 5)) % 6;
                d->flags = mis_door_flags_for_kind(ki, d->flags & 0xC0u, (d->flags & 0x03u) != 0u);
                doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
            y += 32;
            int open = (d->flags & 0x03u) != 0u;
            if (ui_button(app, x, y, w, 26, open ? "START: OPEN" : "START: CLOSED", open, 0, blocked)) {
                ed_history_push(&app->hist, doc);
                d->flags = open ? (d->flags & ~0x03u) : (d->flags | 0x03u);
                doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
            y += 32;
            if (ui_button(app, x, y, w, 26, "DELETE DOOR", 0, 1, blocked)) {
                ed_history_push(&app->hist, doc);
                d->flags = 0u; mis_compact_doors(doc); app->sel_kind = ED_SEL_NONE;
                doc->modified = 1; doc->geometry_dirty = 1; app->dirty = 1; ed_revalidate(app);
            }
        } else if (app->sel_kind == ED_SEL_PORTAL && app->sel_idx >= 0) {
            MisPortal *p = &doc->portals[app->sel_idx];
            snprintf(buf, sizeof(buf), "PORTAL #%d AT (%d,%d)", app->sel_idx + 1, p->x, p->y);
            ed_gfx_text(vw, vh, x, y, w, 0.95f, 0.80f, 0.30f, 1.0f, buf); y += 26;
            snprintf(buf, sizeof(buf), "FACING: %s [R]", mis_dir_name(p->flags));
            if (ui_button_dir(app, x, y, w, 26, buf, 0, 0, blocked) != 0) ed_canvas_on_rotate(app);
            y += 32;
            if (ui_button(app, x, y, w, 26, "DELETE PORTAL", 0, 1, blocked)) {
                ed_history_push(&app->hist, doc);
                p->flags = 0u; app->sel_kind = ED_SEL_NONE;
                doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
        } else if (app->sel_kind == ED_SEL_ALIEN && app->sel_idx >= 0) {
            MisAlien *a = &doc->aliens[app->sel_idx];
            snprintf(buf, sizeof(buf), "ALIEN #%d AT (%d,%d)", app->sel_idx + 1, a->x, a->y);
            ed_gfx_text(vw, vh, x, y, w, 0.95f, 0.80f, 0.30f, 1.0f, buf); y += 26;
            snprintf(buf, sizeof(buf), "CLASS: %s", mis_alien_class_name(a->class_id));
            int dir = ui_button_dir(app, x, y, w, 26, buf, 0, 0, blocked);
            if (dir != 0) {
                static const uint32_t k_c[5] = { 0x401u, 0x801u, 0x1001u, 0x80001u, 0x100001u };
                ed_history_push(&app->hist, doc);
                int cur = 0; for (int k = 0; k < 5; ++k) if (k_c[k] == a->class_id) cur = k;
                a->class_id = k_c[(cur + (dir > 0 ? 1 : 4)) % 5];
                doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
            y += 32;
            if (ui_button(app, x, y, w, 26, "DELETE ALIEN", 0, 1, blocked)) {
                ed_history_push(&app->hist, doc);
                a->flags = 0u; app->sel_kind = ED_SEL_NONE;
                doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
        } else if (app->sel_kind == ED_SEL_ITEM && app->sel_idx >= 0) {
            MisItem *it = &doc->items[app->sel_idx];
            snprintf(buf, sizeof(buf), "ITEM #%d AT (%d,%d)", app->sel_idx + 1, it->x, it->y);
            ed_gfx_text(vw, vh, x, y, w, 0.95f, 0.80f, 0.30f, 1.0f, buf); y += 26;
            snprintf(buf, sizeof(buf), "TYPE: %s", mis_item_subtype_name(it->subtype));
            int dir = ui_button_dir(app, x, y, w, 26, buf, 0, 0, blocked);
            if (dir != 0) {
                static const uint8_t k_s[8] = { 6, 8, 7, 4, 5, 2, 3, 1 };
                ed_history_push(&app->hist, doc);
                int cur = 0; for (int k = 0; k < 8; ++k) if (k_s[k] == it->subtype) cur = k;
                it->subtype = k_s[(cur + (dir > 0 ? 1 : 7)) % 8];
                doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
            y += 32;
            if (ui_button(app, x, y, w, 26, "DELETE ITEM", 0, 1, blocked)) {
                ed_history_push(&app->hist, doc);
                it->flags = 0u; app->sel_kind = ED_SEL_NONE;
                doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
        } else {
            y += ed_gfx_text_wrap(vw, vh, x, y, w, 4, 0.78f, 0.76f, 0.72f, 1.0f,
                                  "LEFT-CLICK ANY MARINE, DOOR, PORTAL, ALIEN, ITEM, OR ZONE ON THE MAP TO INSPECT AND EDIT IT.");
            y += 14;
            y += ed_gfx_text_wrap(vw, vh, x, y, w, 4, 0.66f, 0.64f, 0.60f, 1.0f,
                                  "RIGHT-CLICK ANY ENTITY TO DELETE IT. MIDDLE-CLICK TO EYEDROPPER OR FIT VIEW.");
            y += 14;
            y += ed_gfx_text_wrap(vw, vh, x, y, w, 4, 0.66f, 0.64f, 0.60f, 1.0f,
                                  "WHEEL: ZOOM CANVAS. SHIFT+WHEEL: ROTATE. CTRL+WHEEL: CYCLE TOOL OR WALL STYLE.");
        }
    } else if (app->right_tab == 1) {
        snprintf(buf, sizeof(buf), "GRID SIZE: %d X %d", doc->map_w, doc->map_h);
        if (ui_button(app, x, y, w, 28, buf, 0, 0, blocked)) {
            app->resize_w = doc->map_w; app->resize_h = doc->map_h;
            app->modal = ED_MODAL_RESIZE;
        }
        y += 34;

        snprintf(buf, sizeof(buf), "THEME: %s", mis_theme_info(doc->theme_id)->name);
        int tdir = ui_button_dir(app, x, y, w, 28, buf, 0, 0, blocked);
        if (tdir != 0) {
            ed_history_push(&app->hist, doc);
            if (tdir > 0) doc->theme_id = (doc->theme_id % 16u) + 1u;
            else          doc->theme_id = (doc->theme_id <= 1u) ? 16u : (doc->theme_id - 1u);
            mis_autowall_apply(doc, app->paint_wall_style);
            doc->modified = 1; app->dirty = 1; ed_revalidate(app);
        }
        y += 34;

        int is_mp = (doc->mission_flags & MIS_FLAG_MP_SLOTS) != 0u;
        int is_dm = (doc->mission_flags & 0x200000u) != 0u;
        const char *mlbl = is_mp ? (is_dm ? "MODE: MP DEATHMATCH" : "MODE: MP CO-OP") : "MODE: SINGLEPLAYER";
        if (ui_button_dir(app, x, y, w, 28, mlbl, is_mp, 0, blocked) != 0) {
            ed_history_push(&app->hist, doc);
            doc->mission_flags &= ~(MIS_FLAG_MP_COOP | MIS_FLAG_MP_DM);
            if (!is_mp) doc->mission_flags |= MIS_FLAG_MP_COOP;
            else if (!is_dm) doc->mission_flags |= MIS_FLAG_MP_DM;
            doc->modified = 1; app->dirty = 1; ed_revalidate(app);
        }
        y += 40;

        int d;
        snprintf(buf, sizeof(buf), "%u", doc->freeze_cap);
        if ((d = ui_stepper(app, x, y, w, "FREEZE TIME CAP", buf)) != 0) {
            ed_history_push(&app->hist, doc);
            int nv = (int)doc->freeze_cap + d; if (nv < 0) nv = 0; if (nv > 255) nv = 255;
            doc->freeze_cap = (uint32_t)nv; doc->modified = 1; app->dirty = 1;
        }
        y += 34;
        snprintf(buf, sizeof(buf), "%u", doc->wave_params[1]);
        if ((d = ui_stepper(app, x, y, w, "INITIAL DELAY", buf)) != 0) {
            ed_history_push(&app->hist, doc);
            int nv = (int)doc->wave_params[1] + d; if (nv < 0) nv = 0; if (nv > 500) nv = 500;
            doc->wave_params[1] = (uint32_t)nv; doc->modified = 1; app->dirty = 1;
        }
        y += 34;
        snprintf(buf, sizeof(buf), "%u", doc->wave_params[2]);
        if ((d = ui_stepper(app, x, y, w, "WAVE INTERVAL", buf)) != 0) {
            ed_history_push(&app->hist, doc);
            int nv = (int)doc->wave_params[2] + d; if (nv < 15) nv = 15; if (nv > 500) nv = 500;
            doc->wave_params[2] = (uint32_t)nv; doc->modified = 1; app->dirty = 1;
        }
        y += 34;
        snprintf(buf, sizeof(buf), "%u", doc->wave_params[4]);
        if ((d = ui_stepper(app, x, y, w, "ALIENS PER WAVE", buf)) != 0) {
            ed_history_push(&app->hist, doc);
            int nv = (int)doc->wave_params[4] + d; if (nv < 1) nv = 1; if (nv > 10) nv = 10;
            doc->wave_params[4] = (uint32_t)nv; doc->modified = 1; app->dirty = 1;
        }
        y += 40;
        y += ed_gfx_text_wrap(vw, vh, x, y, w, 3, 0.68f, 0.66f, 0.62f, 1.0f,
                              "TIP: USE MOUSE WHEEL OVER ANY NUMBER ABOVE, OR SHIFT+CLICK FOR +/-10.");
    } else if (app->right_tab == 2) {
        if (ui_button(app, x, y, w, 28, "+ ADD OBJECTIVE", 0, 1, blocked)) {
            for (int i = 0; i < MIS_MAX_OBJECTIVES; ++i) {
                if ((doc->objectives[i].flags & 0x80000000u) == 0u) {
                    ed_history_push(&app->hist, doc);
                    doc->objectives[i].flags  = 0xC0000001u;
                    doc->objectives[i].param1 = 0x80000400u;
                    doc->objectives[i].x = doc->map_w / 2 - 1;
                    doc->objectives[i].y = doc->map_h / 2 - 1;
                    doc->objectives[i].w = 3;
                    doc->objectives[i].h = 3;
                    app->sel_kind = ED_SEL_OBJ; app->sel_idx = i;
                    doc->modified = 1; app->dirty = 1; ed_revalidate(app);
                    break;
                }
            }
        }
        y += 36;
        for (int i = 0; i < MIS_MAX_OBJECTIVES; ++i) {
            MisObjective *o = &doc->objectives[i];
            if ((o->flags & 0x80000000u) == 0u) continue;
            uint32_t ot = o->flags & 0x0Fu;
            snprintf(buf, sizeof(buf), "%d. %s", i + 1, mis_obj_type_name(ot));
            int is_sel = (app->sel_kind == ED_SEL_OBJ && app->sel_idx == i);
            int odir = ui_button_dir(app, x, y, w - 98.0f, 26, buf, is_sel, 0, blocked);
            if (odir != 0) {
                app->sel_kind = ED_SEL_OBJ; app->sel_idx = i;
                ed_history_push(&app->hist, doc);
                uint32_t nt = (odir > 0) ? ((ot % 9u) + 1u) : (ot <= 1u ? 9u : ot - 1u);
                o->flags = (nt == 5u || nt == 6u || nt == 9u) ? (0x80000000u | nt) : (0xC0000000u | nt);
                if (nt == 1u) o->param1 = 0x80000400u;
                else if (nt == 2u) o->param1 = 7u;
                else if (nt == 5u) o->param1 = 0x8000000Au;
                else if (nt == 6u) o->param1 = 0x80000003u;
                else if (nt == 7u) o->param1 = 0x80000000u;
                else if (nt == 9u) { o->flags |= 0x800000u; o->param1 = (6u << 16) | 1u; }
                else o->param1 = 0u;
                doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
            if (ot == 2u || ot == 4u || ot == 7u || ot == 9u) {
                if (ui_button(app, x + w - 94.0f, y, 62.0f, 26, "PICK", app->pick_obj_idx == i, 0, blocked)) {
                    app->pick_obj_idx = i;
                    ed_set_toast(app, "CLICK TARGET DOOR, ITEM, OR SWITCH ON MAP");
                }
            } else if (o->w > 0 && o->h > 0) {
                if (ui_button(app, x + w - 94.0f, y, 62.0f, 26, "ZOOM", 0, 0, blocked)) {
                    ed_focus_tile(app, o->x + o->w / 2, o->y + o->h / 2);
                }
            }
            if (ui_button(app, x + w - 28.0f, y, 28.0f, 26, "X", 0, 0, blocked)) {
                ed_history_push(&app->hist, doc);
                o->flags = 0u; doc->modified = 1; app->dirty = 1; ed_revalidate(app);
            }
            y += 32;
        }
    } else {
        const MisTelemetry *st = &app->val.stats;
        snprintf(buf, sizeof(buf), "ERRORS: %d   WARNINGS: %d", app->val.error_count, app->val.warning_count);
        ed_gfx_text(vw, vh, x, y, w,
                    app->val.error_count > 0 ? 1.0f : 0.35f,
                    app->val.error_count > 0 ? 0.30f : 0.92f, 0.30f, 1.0f, buf);
        y += 24;
        snprintf(buf, sizeof(buf), "WALKABLE: %.1f%%  1-WIDE: %.0f%%", st->walkable_pct, st->corridor_1w_pct);
        ed_gfx_text(vw, vh, x, y, w, 0.82f, 0.80f, 0.74f, 1.0f, buf); y += 20;
        snprintf(buf, sizeof(buf), "DOORS: %d/40   PORTALS: %d/15", st->door_count, st->portal_count);
        ed_gfx_text(vw, vh, x, y, w, 0.82f, 0.80f, 0.74f, 1.0f, buf); y += 20;
        snprintf(buf, sizeof(buf), "RLE RUNS: %d/499  NAV: %d", st->rle_runs, st->nav_nodes);
        ed_gfx_text(vw, vh, x, y, w, 0.82f, 0.80f, 0.74f, 1.0f, buf); y += 20;
        if (st->nearest_portal_bfs >= 0) {
            snprintf(buf, sizeof(buf), "NEAREST PORTAL: %d TILES", st->nearest_portal_bfs);
            ed_gfx_text(vw, vh, x, y, w, 0.82f, 0.80f, 0.74f, 1.0f, buf); y += 20;
        }
        y += 8;
        ed_gfx_rect(vw, vh, x, y, w, 1, 0.45f, 0.36f, 0.18f, 0.7f);
        y += 10;

        if (app->val.issue_count == 0) {
            y += ed_gfx_text_wrap(vw, vh, x, y, w, 3, 0.38f, 0.92f, 0.42f, 1.0f,
                                  "ALL CHECKS PASSED. MISSION IS VALID AND READY FOR F5 PLAYTEST.");
        }
        for (int i = 0; i < app->val.issue_count; ++i) {
            const MisIssue *is = &app->val.issues[i];
            int is_err = (is->severity == MIS_SEV_ERROR);
            float card_h = 44.0f;
            int hov = !blocked && hit_rect(app, x, y, w, card_h);
            ed_gfx_rect(vw, vh, x, y, w, card_h,
                        is_err ? (hov ? 0.45f : 0.30f) : (hov ? 0.32f : 0.20f),
                        is_err ? 0.10f : 0.18f, 0.10f, 0.95f);
            ed_gfx_outline(vw, vh, x, y, w, card_h, 1.0f,
                           is_err ? 0.95f : 0.88f, is_err ? 0.32f : 0.72f, 0.24f, 0.95f);
            ed_gfx_text_wrap(vw, vh, x + 6.0f, y + 4.0f, w - 12.0f, 2,
                             1.0f, 0.94f, 0.84f, 1.0f, is->msg);
            if (hov && app->mouse_clicked && is->focus_x >= 0 && is->focus_y >= 0) {
                ed_focus_tile(app, is->focus_x, is->focus_y);
            }
            y += card_h + 6.0f;
        }
    }

    float content_h = (y - start_y) + 16.0f;
    int max_scroll = (int)(content_h - (float)ch);
    if (max_scroll < 0) max_scroll = 0;
    if (app->right_scroll > max_scroll) app->right_scroll = max_scroll;
    if (max_scroll > 0) {
        float track_x = (float)(rx + ED_RIGHT_W - 8);
        float track_y = (float)cy + 4.0f;
        float track_h = (float)ch - 8.0f;
        ed_gfx_rect(vw, vh, track_x, track_y, 5.0f, track_h, 0.16f, 0.12f, 0.12f, 0.85f);
        float thumb_h = track_h * ((float)ch / content_h);
        if (thumb_h < 24.0f) thumb_h = 24.0f;
        float thumb_y = track_y + (track_h - thumb_h) * ((float)app->right_scroll / (float)max_scroll);
        ed_gfx_rect(vw, vh, track_x, thumb_y, 5.0f, thumb_h, 0.88f, 0.70f, 0.26f, 0.95f);
    }

    ed_gfx_scissor_pop();
}

static void draw_statusbar(EdApp *app) {
    int vw = app->win_w, vh = app->win_h;
    float sy = (float)(vh - ED_STATUS_H);
    ed_gfx_rect(vw, vh, 0, sy, (float)vw, (float)ED_STATUS_H, 0.08f, 0.06f, 0.07f, 1.0f);
    ed_gfx_rect(vw, vh, 0, sy, (float)vw, 1.0f, 0.62f, 0.48f, 0.18f, 0.9f);

    const char *tile_desc = "VOID";
    if (app->hover_in_canvas && app->hover_tx >= 0 && app->hover_ty >= 0 &&
        app->hover_tx < app->doc.map_w && app->hover_ty < app->doc.map_h) {
        int32_t idx = app->hover_ty * app->doc.map_w + app->hover_tx;
        if ((app->doc.grid1[idx] & MIS_G1_WALL) == 0u) {
            tile_desc = (app->doc.grid2[idx] & MIS_G2_CEILING_LAMP) ? "FLOOR+LAMP" : "FLOOR";
        }
    }

    char left[120];
    if (app->toast_timer > 0.0f && app->toast[0]) {
        snprintf(left, sizeof(left), "%s", app->toast);
    } else if (app->is_readonly_retail) {
        snprintf(left, sizeof(left), "[RETAIL REMIX - SAVE AS] (%d,%d) %s",
                 app->hover_tx, app->hover_ty, tile_desc);
    } else {
        snprintf(left, sizeof(left), "(%d,%d) %s  /  WHEEL:ZOOM  R-CLICK:DEL  M-CLICK:PICK",
                 app->hover_tx, app->hover_ty, tile_desc);
    }
    ed_gfx_text(vw, vh, 10, sy + 8, (float)vw - 260.0f,
                app->toast_timer > 0.0f ? 1.0f : 0.85f,
                app->toast_timer > 0.0f ? 0.85f : 0.80f, 0.65f, 1.0f, left);

    char right[64];
    snprintf(right, sizeof(right), "%d/7500  %s", app->doc.map_w * app->doc.map_h,
             app->val.error_count == 0 ? "OK" : "ERR");
    ed_gfx_text(vw, vh, (float)vw - 230.0f, sy + 8, 220.0f,
                app->val.error_count == 0 ? 0.35f : 1.0f,
                app->val.error_count == 0 ? 0.92f : 0.32f, 0.32f, 1.0f, right);
}

static void draw_modals(EdApp *app) {
    int vw = app->win_w, vh = app->win_h;

    if (app->show_quickstart && app->modal == ED_MODAL_NONE) {
        float bw = 590.0f, bh = 112.0f;
        float bx = (float)ED_LEFT_W + ((float)(vw - ED_LEFT_W - ED_RIGHT_W) - bw) * 0.5f;
        float by = (float)ED_TOPBAR_H + 16.0f;
        ed_gfx_rect(vw, vh, bx, by, bw, bh, 0.10f, 0.07f, 0.08f, 0.95f);
        ed_gfx_outline(vw, vh, bx, by, bw, bh, 2.0f, 0.92f, 0.76f, 0.28f, 1.0f);
        ed_gfx_text(vw, vh, bx + 14, by + 12, bw - 28, 0.98f, 0.84f, 0.32f, 1.0f,
                    "SPACE HULK MISSION EDITOR - QUICK START");
        if (ui_button(app, bx + 14,  by + 44, 180, 32, "NEW TEMPLATE", 0, 0, 0)) {
            app->show_quickstart = 0; app->modal = ED_MODAL_NEW_TMPL;
        }
        if (ui_button(app, bx + 204, by + 44, 180, 32, "ROLL RANDOM", 0, 1, 0)) {
            app->show_quickstart = 0; app->modal = ED_MODAL_RANDOM;
            ed_action_roll_random(app, 1);
        }
        if (ui_button(app, bx + 394, by + 44, 182, 32, "OPEN / REMIX", 0, 0, 0)) {
            app->show_quickstart = 0; ed_action_open_dialog(app);
        }
        ed_gfx_text(vw, vh, bx + 14, by + 86, bw - 28, 0.68f, 0.68f, 0.68f, 1.0f,
                    "CLICK CANVAS OR PRESS ESC TO START EDITING");
        return;
    }

    if (app->modal == ED_MODAL_NONE) return;

    if (app->modal == ED_MODAL_RANDOM) {
        float mw = 360.0f, mh = 326.0f;
        float mx = (float)ED_LEFT_W + 14.0f, my = (float)ED_TOPBAR_H + 14.0f;
        ed_gfx_rect(vw, vh, mx, my, mw, mh, 0.09f, 0.07f, 0.08f, 0.96f);
        ed_gfx_outline(vw, vh, mx, my, mw, mh, 2.0f, 0.95f, 0.78f, 0.28f, 1.0f);
        float x = mx + 12.0f, w = mw - 24.0f, y = my + 12.0f;
        ed_gfx_text(vw, vh, x, y, w, 0.98f, 0.84f, 0.32f, 1.0f, "RANDOM MISSION GENERATOR");
        y += 28;
        char buf[64];
        int dir;
        snprintf(buf, sizeof(buf), "MODE: %s", mis_gen_archetype_name(app->rand_params.archetype));
        if ((dir = ui_button_dir(app, x, y, w, 28, buf, 0, 0, 0)) != 0) {
            app->rand_params.archetype = (MisGenArchetype)((app->rand_params.archetype + (dir > 0 ? 1 : MIS_GEN_ARCH_COUNT - 1)) % MIS_GEN_ARCH_COUNT);
        }
        y += 34;
        snprintf(buf, sizeof(buf), "SIZE: %s", mis_gen_size_name(app->rand_params.size));
        if ((dir = ui_button_dir(app, x, y, w, 28, buf, 0, 0, 0)) != 0) {
            app->rand_params.size = (MisGenSize)((app->rand_params.size + (dir > 0 ? 1 : 2)) % 3);
        }
        y += 34;
        snprintf(buf, sizeof(buf), "THEME: %s",
                 app->rand_params.theme_id == 0u ? "RANDOM" : mis_theme_info(app->rand_params.theme_id)->name);
        if ((dir = ui_button_dir(app, x, y, w, 28, buf, 0, 0, 0)) != 0) {
            app->rand_params.theme_id = (app->rand_params.theme_id + (dir > 0 ? 1u : 16u)) % 17u;
        }
        y += 34;
        snprintf(buf, sizeof(buf), "INTENSITY: %s", mis_gen_intensity_name(app->rand_params.intensity));
        if ((dir = ui_button_dir(app, x, y, w, 28, buf, 0, 0, 0)) != 0) {
            app->rand_params.intensity = (MisGenIntensity)((app->rand_params.intensity + (dir > 0 ? 1 : 2)) % 3);
        }
        y += 34;
        snprintf(buf, sizeof(buf), "SEED: #%s", app->rand_seed_hex[0] ? app->rand_seed_hex : "AUTO");
        if (ui_button(app, x, y, w, 28, buf, app->rand_seed_editing, 0, 0)) {
            app->rand_seed_editing = !app->rand_seed_editing;
        }
        y += 42;
        if (ui_button(app, x, y, w * 0.48f, 32, "ROLL AGAIN", 0, 1, 0)) {
            ed_action_roll_random(app, 1);
        }
        if (ui_button(app, x + w * 0.52f, y, w * 0.48f, 32, "KEEP & EDIT", 0, 2, 0)) {
            app->modal = ED_MODAL_NONE; app->rand_seed_editing = 0;
        }
        return;
    }

    ed_gfx_rect(vw, vh, 0, 0, (float)vw, (float)vh, 0.0f, 0.0f, 0.0f, 0.55f);
    float mw = 440.0f, mh = 290.0f;
    float mx = ((float)vw - mw) * 0.5f, my = ((float)vh - mh) * 0.5f;
    ed_gfx_rect(vw, vh, mx, my, mw, mh, 0.09f, 0.07f, 0.08f, 0.98f);
    ed_gfx_outline(vw, vh, mx, my, mw, mh, 2.0f, 0.95f, 0.78f, 0.28f, 1.0f);
    float x = mx + 16.0f, w = mw - 32.0f, y = my + 16.0f;

    if (app->modal == ED_MODAL_NEW_TMPL) {
        ed_gfx_text(vw, vh, x, y, w, 0.98f, 0.84f, 0.32f, 1.0f, "NEW MISSION FROM TEMPLATE");
        y += 32;
        for (int i = 0; i < MIS_TMPL_COUNT; ++i) {
            if (ui_button(app, x, y, w, 28, mis_template_name((MisTemplateKind)i), 0, 0, 0)) {
                ed_action_new_template(app, (MisTemplateKind)i);
                app->modal = ED_MODAL_NONE;
            }
            y += 32;
        }
        if (ui_button(app, x, my + mh - 40, w, 28, "CANCEL [ESC]", 0, 0, 0)) app->modal = ED_MODAL_NONE;
    } else if (app->modal == ED_MODAL_RESIZE) {
        ed_gfx_text(vw, vh, x, y, w, 0.98f, 0.84f, 0.32f, 1.0f, "RESIZE MISSION GRID");
        y += 36;
        char buf[32];
        int d;
        snprintf(buf, sizeof(buf), "%d", app->resize_w);
        if ((d = ui_stepper(app, x, y, w, "WIDTH (16..150)", buf)) != 0) {
            app->resize_w += d;
            if (app->resize_w < MIS_MIN_DIM) app->resize_w = MIS_MIN_DIM;
            if (app->resize_w > MIS_MAX_DIM) app->resize_w = MIS_MAX_DIM;
        }
        y += 36;
        snprintf(buf, sizeof(buf), "%d", app->resize_h);
        if ((d = ui_stepper(app, x, y, w, "HEIGHT (16..150)", buf)) != 0) {
            app->resize_h += d;
            if (app->resize_h < MIS_MIN_DIM) app->resize_h = MIS_MIN_DIM;
            if (app->resize_h > MIS_MAX_DIM) app->resize_h = MIS_MAX_DIM;
        }
        y += 40;
        snprintf(buf, sizeof(buf), "TILES: %d / 7500", app->resize_w * app->resize_h);
        ed_gfx_text(vw, vh, x, y, w, 0.85f, 0.80f, 0.65f, 1.0f, buf);
        if (ui_button(app, x, my + mh - 44, w * 0.48f, 30, "APPLY", 0, 2,
                      app->resize_w * app->resize_h > (int)MIS_MAX_TILES)) {
            ed_history_push(&app->hist, &app->doc);
            mis_resize_grid(&app->doc, app->resize_w, app->resize_h);
            app->dirty = 1; ed_revalidate(app); ed_fit_camera(app);
            app->modal = ED_MODAL_NONE;
        }
        if (ui_button(app, x + w * 0.52f, my + mh - 44, w * 0.48f, 30, "CANCEL", 0, 0, 0)) {
            app->modal = ED_MODAL_NONE;
        }
    } else if (app->modal == ED_MODAL_PLAYTEST_ERR) {
        ed_gfx_text(vw, vh, x, y, w, 1.0f, 0.35f, 0.30f, 1.0f, "PLAYTEST BLOCKED BY ERRORS");
        y += 34;
        const MisIssue *first = NULL;
        for (int i = 0; i < app->val.issue_count; ++i) {
            if (app->val.issues[i].severity == MIS_SEV_ERROR) { first = &app->val.issues[i]; break; }
        }
        if (first) {
            ed_gfx_text_wrap(vw, vh, x, y, w, 4, 0.95f, 0.90f, 0.80f, 1.0f, first->msg);
        }
        if (ui_button(app, x, my + mh - 44, w * 0.55f, 30, "JUMP TO ERROR", 0, 1, 0)) {
            app->right_tab = 3;
            if (first && first->focus_x >= 0) ed_focus_tile(app, first->focus_x, first->focus_y);
            app->modal = ED_MODAL_NONE;
        }
        if (ui_button(app, x + w * 0.58f, my + mh - 44, w * 0.42f, 30, "CLOSE", 0, 0, 0)) {
            app->modal = ED_MODAL_NONE;
        }
    } else if (app->modal == ED_MODAL_CONFIRM_DIRTY) {
        ed_gfx_text(vw, vh, x, y, w, 0.98f, 0.84f, 0.32f, 1.0f, "UNSAVED CHANGES");
        y += 34;
        ed_gfx_text_wrap(vw, vh, x, y, w, 3, 0.85f, 0.82f, 0.78f, 1.0f,
                         "SAVE YOUR MISSION BEFORE CONTINUING?");
        float by = my + mh - 44;
        if (ui_button(app, x, by, 124, 30, "SAVE", 0, 2, 0)) {
            ed_action_save(app, 0);
            if (!app->dirty) {
                EdPendingAction pa = app->pending_act;
                app->pending_act = ED_ACT_NONE; app->modal = ED_MODAL_NONE;
                if (pa == ED_ACT_QUIT) app->quit_requested = 1;
                else if (pa == ED_ACT_NEW) app->modal = ED_MODAL_NEW_TMPL;
                else if (pa == ED_ACT_OPEN) ed_action_open_dialog(app);
                else if (pa == ED_ACT_RANDOM) app->modal = ED_MODAL_RANDOM;
            }
        }
        if (ui_button(app, x + 134, by, 132, 30, "DISCARD", 0, 1, 0)) {
            EdPendingAction pa = app->pending_act;
            app->dirty = 0; app->pending_act = ED_ACT_NONE; app->modal = ED_MODAL_NONE;
            if (pa == ED_ACT_QUIT) app->quit_requested = 1;
            else if (pa == ED_ACT_NEW) app->modal = ED_MODAL_NEW_TMPL;
            else if (pa == ED_ACT_OPEN) ed_action_open_dialog(app);
            else if (pa == ED_ACT_RANDOM) app->modal = ED_MODAL_RANDOM;
        }
        if (ui_button(app, x + 276, by, 132, 30, "CANCEL", 0, 0, 0)) {
            app->pending_act = ED_ACT_NONE; app->modal = ED_MODAL_NONE;
        }
    }
}

void ed_ui_render_and_update(EdApp *app) {
    draw_topbar(app);
    draw_left_dock(app);
    draw_right_inspector(app);
    draw_statusbar(app);
    draw_modals(app);

    /* Unconsumed Mouse Wheel over Right Inspector scrolls the panel smoothly */
    if (app->wheel_y != 0 && app->mx >= app->win_w - ED_RIGHT_W && app->modal == ED_MODAL_NONE) {
        app->right_scroll -= app->wheel_y * 36;
        if (app->right_scroll < 0) app->right_scroll = 0;
        app->wheel_y = 0;
    }
}
