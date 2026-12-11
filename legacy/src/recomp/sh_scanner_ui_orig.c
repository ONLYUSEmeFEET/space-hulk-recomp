/*
 * sh_scanner_ui_orig.c – Exact 1:1 C99 Lift of HULKW95.EXE HUD, MiniScanner & Tactical UI:
 *   - Tact_DrawIcon                (0x004051E0) using SCANNER.CCB[20] (32x14 strip) & [21] (32x12 strip)
 *   - Tact_DrawMeter               (0x00405270) using SCANNER.CCB[19] (32x8 frame) & [18] (27x4 fill)
 *   - Tact_DrawWidgets             (0x00403BC0)
 *   - Hud_UpdateWeaponAndStatusBar (0x00437EC0) using exact HUD[7] layout at 0x0047AE60
 *   - Tact_RenderFrame / Update    (0x00402590 / 0x00402F70) using exact Tact_Widgets[31] (0x0045A428)
 *   - MiniScanner & Radar          (0x00433F70..0x004382B0)
 */

#include "recomp/sh_scanner_ui_orig.h"

#include "recomp/sh_hal_bridge.h"
#include "recomp/sh_nav_doors_orig.h"
#include "recomp/sh_raster_orig.h"
#include "recomp/sh_terminator_orig.h"
#include "recomp/sh_vectorview_orig.h"
#include "recomp/generated/sh_data_tables_orig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put_px(int x, int y, uint8_t col) {
    if (x >= 0 && x < SH_SCREEN_W && y >= 0 && y < SH_SCREEN_H) {
        g_sh.fb_back[y * SH_SCREEN_W + x] = col;
    }
}

static void draw_rect_fill(int x, int y, int w, int h, uint8_t col) {
    for (int py = y; py < y + h; ++py) {
        if (py < 0 || py >= SH_SCREEN_H) continue;
        for (int px = x; px < x + w; ++px) {
            if (px >= 0 && px < SH_SCREEN_W) {
                g_sh.fb_back[py * SH_SCREEN_W + px] = col;
            }
        }
    }
}

static void draw_rect_outline(int x, int y, int w, int h, uint8_t col) {
    for (int px = x; px < x + w; ++px) {
        put_px(px, y, col);
        put_px(px, y + h - 1, col);
    }
    for (int py = y; py < y + h; ++py) {
        put_px(x, py, col);
        put_px(x + w - 1, py, col);
    }
}

static void draw_line_clipped(int x0, int y0, int x1, int y1, uint8_t col,
                              int cx, int cy, int r2) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        int rx = x0 - cx;
        int ry = y0 - cy;
        if (r2 <= 0 || rx * rx + ry * ry <= r2) {
            put_px(x0, y0, col);
        }
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* ============================================================================
 * 1. Exact Retail SCANNER.CCB Icon & Meter Blitters (0x004051E0, 0x00405270, 0x00403BC0)
 * ============================================================================ */

/* Blit a sub-rectangle [src_x, src_y, sub_w, sub_h] from a SCANNER.CCB frame using .LUC */
static void blit_scanner_subrect(const ShCcbFrame *fr, int src_x, int src_y, int sub_w, int sub_h,
                                 int dst_x, int dst_y, const ShPalLut *luc, int use_luc) {
    if (!fr || !fr->pixels || sub_w <= 0 || sub_h <= 0) return;
    if (src_x < 0 || src_y < 0 || src_x + sub_w > (int)fr->width || src_y + sub_h > (int)fr->height) {
        return;
    }
    const uint8_t *luc_dat = (use_luc && luc && luc->data && luc->size >= 65536u) ? luc->data : NULL;
    for (int y = 0; y < sub_h; ++y) {
        int dy = dst_y + y;
        if (dy < 0 || dy >= SH_SCREEN_H) continue;
        const uint8_t *srow = &fr->pixels[(src_y + y) * (int)fr->width + src_x];
        uint8_t *drow = &g_sh.fb_back[dy * SH_SCREEN_W];
        for (int x = 0; x < sub_w; ++x) {
            int dx = dst_x + x;
            if (dx < 0 || dx >= SH_SCREEN_W) continue;
            uint8_t px = srow[x];
            if (px == 0) continue;
            if (luc_dat) {
                drow[dx] = luc_dat[((size_t)drow[dx] << 8) | (size_t)px];
            } else {
                drow[dx] = px;
            }
        }
    }
}

/* 1:1 lift of Tact_DrawIcon (0x004051E0):
 *   icon_id < 30:  SCANNER[20] (864x14, stride 32px -> 27 icons)
 *   icon_id 30..59: SCANNER[21] (352x12, stride 32px -> 11 object icons) */
static void tact_draw_icon(int x, int y, uint8_t icon_id, int use_luc) {
    if (icon_id == 0xFFu) return;
    if (icon_id < 30u) {
        if (g_sh.assets.scanner_ccb.frame_count <= 20) return;
        const ShCcbFrame *strip = &g_sh.assets.scanner_ccb.frames[20];
        int sx = (int)icon_id * 32;
        if (sx + 32 <= (int)strip->width) {
            blit_scanner_subrect(strip, sx, 0, 32, (int)strip->height, x, y, &g_sh.wallset.luc, use_luc);
        }
    } else if (icon_id < 60u) {
        if (g_sh.assets.scanner_ccb.frame_count <= 21) return;
        const ShCcbFrame *strip = &g_sh.assets.scanner_ccb.frames[21];
        int sx = (int)(icon_id - 30u) * 32;
        if (sx + 32 <= (int)strip->width) {
            blit_scanner_subrect(strip, sx, 0, 32, (int)strip->height, x, y, &g_sh.wallset.luc, use_luc);
        }
    }
}

/* 1:1 lift of Tact_DrawMeter (0x00405270):
 *   Draws SCANNER[19] (32x8 frame) at (x, y) and SCANNER[18] (27x4 fill) right-aligned inside it. */
static void tact_draw_meter(int x, int y, int fill_0_to_27) {
    if (g_sh.assets.scanner_ccb.frame_count <= 19) return;
    const ShCcbFrame *frame = &g_sh.assets.scanner_ccb.frames[19];
    const ShCcbFrame *bar   = &g_sh.assets.scanner_ccb.frames[18];
    blit_scanner_subrect(frame, 0, 0, (int)frame->width, (int)frame->height, x, y, &g_sh.wallset.luc, 0);
    if (fill_0_to_27 > 0) {
        if (fill_0_to_27 > 27) fill_0_to_27 = 27;
        int w = fill_0_to_27;
        int bx = x + (27 - w) + 3;
        int by = y + 2;
        blit_scanner_subrect(bar, 0, 0, w, (int)bar->height, bx, by, &g_sh.wallset.luc, 0);
    }
}

/* 1:1 lift of Tact_DrawWidgets (0x00403BC0) */
typedef struct ShHudWidget {
    int32_t  x;
    int32_t  y;
    uint8_t  icon_id;
    uint8_t  flags;
} ShHudWidget;

static void tact_draw_widget_list(const ShHudWidget *list, int count) {
    for (int i = 0; i < count; ++i) {
        uint8_t ic = list[i].icon_id;
        if (ic == 0xFFu) continue;
        if (ic < 60u) {
            tact_draw_icon(list[i].x, list[i].y, ic, 0);
        } else {
            tact_draw_meter(list[i].x, list[i].y, (int)ic - 60);
        }
    }
}

/* ============================================================================
 * 2. Freeze Time Pool (0x00430830) & Grid Outline Helper
 * ============================================================================ */

void sh_orig_update_freeze_time(void) {
    if (g_sh.FreezeTimeMax <= 0) return;

    if (g_sh.GameFrozen && g_sh.TacticalIsFreeze) {
        g_sh.FreezeTimeTicks -= 3;
        if (g_sh.FreezeTimeTicks <= 0) {
            g_sh.FreezeTimeTicks  = 0;
            g_sh.GameFrozen       = 0;
            g_sh.TacticalIsFreeze = 0;
            sh_set_status_msg("FREEZE TIME EXHAUSTED", 60);
        }
    } else if (!g_sh.GameFrozen) {
        if ((g_sh.GameTicks & 1u) == 0 && g_sh.FreezeTimeTicks < g_sh.FreezeTimeMax) {
            g_sh.FreezeTimeTicks++;
        }
    }
}

static void draw_grid_outlines_in_circle(const uint32_t *grid1, int map_w, int map_h,
                                         int origin_x, int origin_y, int tile_px,
                                         int cx, int cy, int radius, uint8_t green) {
    int r2 = radius * radius;
    for (int ty = 0; ty < map_h; ++ty) {
        for (int tx = 0; tx < map_w; ++tx) {
            if ((grid1[ty * map_w + tx] & 0x01u) != 0) continue;
            int x0 = origin_x + tx * tile_px;
            int y0 = origin_y + ty * tile_px;
            int x1 = x0 + tile_px;
            int y1 = y0 + tile_px;
            if (ty == 0 || (grid1[(ty - 1) * map_w + tx] & 0x01u))
                draw_line_clipped(x0, y0, x1, y0, green, cx, cy, r2);
            if (ty == map_h - 1 || (grid1[(ty + 1) * map_w + tx] & 0x01u))
                draw_line_clipped(x0, y1, x1, y1, green, cx, cy, r2);
            if (tx == 0 || (grid1[ty * map_w + (tx - 1)] & 0x01u))
                draw_line_clipped(x0, y0, x0, y1, green, cx, cy, r2);
            if (tx == map_w - 1 || (grid1[ty * map_w + (tx + 1)] & 0x01u))
                draw_line_clipped(x1, y0, x1, y1, green, cx, cy, r2);
        }
    }
}

/* ============================================================================
 * 3. MiniScanner (0x00433F70) & Retail HUD (Hud_UpdateWeaponAndStatusBar 0x00437EC0)
 * ============================================================================ */

void sh_orig_draw_miniscanner(void) {
    if (g_sh.MissionFlags & SH_MF_NOSCAN) return;
    const ShTerminator *cam = g_sh.ActiveTermPtr;
    if (!cam) return;

    int sx = 10;
    int sy = 148;
    int cx = sx + 40;
    int cy = sy + 40;
    int radius = 37;

    if (g_sh.assets.scanner_ccb.frame_count > 0) {
        sh_blit_ccb_2d(&g_sh.assets.scanner_ccb.frames[0], sx, sy, 0, 0,
                       &g_sh.wallset.brt, &g_sh.wallset.luc, 1);
    }

    uint8_t green  = sh_find_nearest_pal_color(&g_sh.active_pal, 30, 240, 70);
    uint8_t white  = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 250, 255);
    uint8_t cyan   = sh_find_nearest_pal_color(&g_sh.active_pal, 80, 215, 255);
    uint8_t red    = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 35, 35);
    uint8_t yellow = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 215, 40);

    int tile_px = 6;
    int cam_px_x = (int)((int64_t)cam->Cmn.X * tile_px / 65536);
    int cam_px_y = (int)((int64_t)cam->Cmn.Y * tile_px / 65536);
    int origin_x = cx - cam_px_x;
    int origin_y = cy - cam_px_y;

    draw_grid_outlines_in_circle(g_sh.Grid1, g_sh.HulkWidth, g_sh.HulkHeight,
                                 origin_x, origin_y, tile_px, cx, cy, radius, green);

    /* Doors (yellow = closed normal, red = red alien entry hatch) */
    for (int i = 0; i < SH_MAX_DOORS; ++i) {
        const ShHulkDoor *d = &g_sh.Doors[i];
        if ((d->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
        if ((d->Cmn.Flags & 0x3Fu) == 3u) continue;
        int dx = origin_x + (d->Cmn.X >> 16) * tile_px + tile_px / 2;
        int dy = origin_y + (d->Cmn.Y >> 16) * tile_px + tile_px / 2;
        int rx = dx - cx, ry = dy - cy;
        if (rx * rx + ry * ry <= radius * radius) {
            uint8_t dc = ((d->Cmn.Flags & 0x0F00u) == 0x0400u) ? red : yellow;
            draw_rect_fill(dx - 1, dy - 1, 3, 3, dc);
        }
    }

    /* Genestealer blips */
    for (int i = 0; i < SH_MAX_STEALERS; ++i) {
        const ShStealer *st = &g_sh.Stealers[i];
        if ((st->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
        int bx = origin_x + (int)((int64_t)st->Cmn.X * tile_px / 65536);
        int by = origin_y + (int)((int64_t)st->Cmn.Y * tile_px / 65536);
        int rx = bx - cx, ry = by - cy;
        if (rx * rx + ry * ry <= radius * radius) {
            draw_rect_fill(bx - 1, by - 1, 3, 3, red);
        }
    }

    /* Squadmate Terminators */
    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        const ShTerminator *tm = &g_sh.Terminators[i];
        if ((tm->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
        int tx = origin_x + (int)((int64_t)tm->Cmn.X * tile_px / 65536);
        int ty = origin_y + (int)((int64_t)tm->Cmn.Y * tile_px / 65536);
        int rx = tx - cx, ry = ty - cy;
        if (rx * rx + ry * ry <= radius * radius) {
            draw_rect_fill(tx - 1, ty - 1, 3, 3, (i == g_sh.ActiveTermIdx) ? white : cyan);
        }
    }

    /* Active Terminator facing vector */
    int ang = (int)(cam->Cmn.Flags & 0xFFu);
    int fx = cx + (sh_sin_angle8(ang) * 11) / 65536;
    int fy = cy - (sh_cos_angle8(ang) * 11) / 65536;
    draw_line_clipped(cx, cy, fx, fy, cyan, cx, cy, radius * radius);
}

/* 1:1 lift of Hud_UpdateWeaponAndStatusBar (0x00437EC0) using exact SCANNER.CCB icons & meters! */
void sh_orig_draw_mission_hud(void) {
    const ShTerminator *cam = g_sh.ActiveTermPtr;
    if (!cam) return;

    uint8_t green = sh_find_nearest_pal_color(&g_sh.active_pal, 45, 240, 65);
    uint8_t white = sh_find_nearest_pal_color(&g_sh.active_pal, 240, 245, 250);

    /* Exact 7 retail HUD widgets at 0x0047AE60 */
    int lw = (cam->LeftWeapon  >= 0 && cam->LeftWeapon  < 16) ? cam->LeftWeapon  : 0;
    int rw = (cam->RightWeapon >= 0 && cam->RightWeapon < 16) ? cam->RightWeapon : 0;
    uint8_t left_icon  = k_orig_weapon_table[lw].raw[0x0D];
    uint8_t right_icon = k_orig_weapon_table[rw].raw[0x0D];
    uint8_t obj_icon   = 0xFFu;
    if (cam->HeldIcon >= 0 && cam->HeldIcon < SH_MAX_OBJECTS) {
        uint8_t otype = g_sh.Objects[cam->HeldIcon].Type;
        if (otype < 12u) obj_icon = k_orig_object_types[otype].icon_id;
    }
    int att_fill = (cam->Attrition * 27) / 127;
    if (att_fill < 0) att_fill = 0;
    if (att_fill > 27) att_fill = 27;

    ShHudWidget hud[7] = {
        {  84, 214, left_icon,              0x80u }, /* Left weapon icon */
        { 204, 214, right_icon,             0x80u }, /* Right weapon icon */
        {  18, 214, obj_icon,               0x80u }, /* Carried object icon */
        { 268, 202, 18u,                    0x00u }, /* Health/Stamina '+' icon */
        { 268, 216, (uint8_t)(60 + att_fill), 0x00u }, /* Health/Stamina 27px meter */
        { 234, 202, 0xFFu,                  0x00u }, /* Optional mission timer icon */
        { 234, 216, 0xFFu,                  0x00u }, /* Optional mission timer meter */
    };
    tact_draw_widget_list(hud, 7);

    /* Exact retail Freeze Time bar (SCANNER[22] 89x12 frame + SCANNER[23] 87x8 fill at x=115, y=218) */
    if (g_sh.assets.scanner_ccb.frame_count > 23) {
        const ShCcbFrame *ft_frame = &g_sh.assets.scanner_ccb.frames[22];
        const ShCcbFrame *ft_fill  = &g_sh.assets.scanner_ccb.frames[23];
        int fx = 115, fy = 218;
        blit_scanner_subrect(ft_frame, 0, 0, (int)ft_frame->width, (int)ft_frame->height,
                             fx, fy, &g_sh.wallset.luc, 0);
        if (g_sh.FreezeTimeMax > 0 && g_sh.FreezeTimeTicks > 0) {
            int fw = (int)(((int64_t)g_sh.FreezeTimeTicks * (int)ft_fill->width) / g_sh.FreezeTimeMax);
            if (fw > (int)ft_fill->width) fw = (int)ft_fill->width;
            if (fw > 0) {
                blit_scanner_subrect(ft_fill, 0, 0, fw, (int)ft_fill->height,
                                     fx + 1, fy + 2, &g_sh.wallset.luc, 0);
            }
        }
    }

    /* Terminator name centered above Freeze Time bar (0x00437EC0: y = 0xD2 = 210) */
    const char *name = g_sh_term_names[cam->Name % SH_TERM_NAME_COUNT];
    int name_x = (SH_SCREEN_W - (int)strlen(name) * 6) / 2;
    sh_draw_text_8(name_x, 209, name, green, 1);

    /* Status toast message (top-center) */
    if (g_sh.StatusMsgTicks > 0) {
        g_sh.StatusMsgTicks--;
        int mx = (SH_SCREEN_W - (int)strlen(g_sh.StatusMsg) * 6) / 2;
        sh_draw_text_8(mx, 10, g_sh.StatusMsg, white, 1);
    }
}

/* ============================================================================
 * 4. Tactical Operations UI (0x00402590 / 0x00402F70) using exact Tact_Widgets[31]
 * ============================================================================ */

static const uint32_t k_tac_mode_opcodes[6] = { 2u, 5u, 4u, 3u, 14u, 12u };

void sh_orig_tactical_tick(const ShInputState *inp) {
    if (!inp) return;

    if (inp->actions_pressed & SH_ACT_FORWARD)    g_sh.TacCursorY--;
    if (inp->actions_pressed & SH_ACT_BACKWARD)   g_sh.TacCursorY++;
    if (inp->actions_pressed & SH_ACT_TURN_LEFT)  g_sh.TacCursorX--;
    if (inp->actions_pressed & SH_ACT_TURN_RIGHT) g_sh.TacCursorX++;

    if (g_sh.TacCursorX < 0) g_sh.TacCursorX = 0;
    if (g_sh.TacCursorY < 0) g_sh.TacCursorY = 0;
    if (g_sh.TacCursorX >= g_sh.HulkWidth)  g_sh.TacCursorX = g_sh.HulkWidth - 1;
    if (g_sh.TacCursorY >= g_sh.HulkHeight) g_sh.TacCursorY = g_sh.HulkHeight - 1;

    int cx = 160, cy = 112;
    int tile_px = (g_sh.HulkWidth > 28 || g_sh.HulkHeight > 28) ? 5 : 6;
    int origin_x = cx - (g_sh.HulkWidth * tile_px) / 2;
    int origin_y = cy - (g_sh.HulkHeight * tile_px) / 2;

    if (inp->tac_mouse_valid && (inp->mouse_left_clicked || inp->mouse_right_clicked)) {
        int fb_x = (inp->tac_fb_w > 0) ? (inp->tac_mouse_fb_x * SH_SCREEN_W) / inp->tac_fb_w : inp->tac_mouse_fb_x;
        int fb_y = (inp->tac_fb_h > 0) ? (inp->tac_mouse_fb_y * SH_SCREEN_H) / inp->tac_fb_h : inp->tac_mouse_fb_y;

        /* Hit-test right-hand Tact_Widgets[14..18] order queue slots (x=260..292, y=22..90) */
        int handled = 0;
        if (fb_x >= 258 && fb_x <= 296 && g_sh.TacSelectedTerm >= 0 && g_sh.TacSelectedTerm < SH_MAX_TERMINATORS) {
            ShTerminator *sel = &g_sh.Terminators[g_sh.TacSelectedTerm];
            for (int slot = 0; slot < 5; ++slot) {
                int wy = k_orig_tact_widgets[14 + slot].y;
                if (fb_y >= wy && fb_y < wy + 13) {
                    if (inp->mouse_right_clicked && (sel->OrderIndex + slot) < sel->OrderCount) {
                        int rm = sel->OrderIndex + slot;
                        for (int k = rm; k + 1 < sel->OrderCount; ++k) {
                            sel->Orders[k] = sel->Orders[k + 1];
                        }
                        sel->OrderCount--;
                        sh_set_status_msg("ORDER REMOVED", 35);
                    }
                    handled = 1;
                    break;
                }
            }
            /* Hit-test Freeze/Unfreeze toggle widget (Tact_Widgets[5] at x=260, y=142) */
            if (!handled && fb_y >= 140 && fb_y <= 156 && inp->mouse_left_clicked) {
                g_sh.GameFrozen = !g_sh.GameFrozen;
                g_sh.TacticalIsFreeze = g_sh.GameFrozen;
                handled = 1;
            }
        }

        int mx = (fb_x - origin_x) / tile_px;
        int my = (fb_y - origin_y) / tile_px;
        if (!handled && mx >= 0 && my >= 0 && mx < g_sh.HulkWidth && my < g_sh.HulkHeight) {
            g_sh.TacCursorX = mx;
            g_sh.TacCursorY = my;
            if (inp->mouse_left_clicked) {
                int picked = -1;
                for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
                    if ((g_sh.Terminators[i].Cmn.Flags & 0x80800000u) == 0x80000000u &&
                        (g_sh.Terminators[i].Cmn.X >> 16) == mx &&
                        (g_sh.Terminators[i].Cmn.Y >> 16) == my) {
                        picked = i;
                        break;
                    }
                }
                if (picked >= 0) {
                    g_sh.TacSelectedTerm = picked;
                    sh_orig_select_terminator(picked);
                } else if (g_sh.TacSelectedTerm >= 0 && g_sh.TacSelectedTerm < SH_MAX_TERMINATORS) {
                    ShTerminator *sel = &g_sh.Terminators[g_sh.TacSelectedTerm];
                    if ((sel->Cmn.Flags & 0x80800000u) == 0x80000000u) {
                        sh_orig_issue_order(sel, k_tac_mode_opcodes[g_sh.TacOrderMode % 6], mx, my, 0);
                        sh_set_status_msg("ORDER QUEUED", 40);
                    }
                }
            } else if (inp->mouse_right_clicked) {
                if (g_sh.TacSelectedTerm >= 0 && g_sh.TacSelectedTerm < SH_MAX_TERMINATORS) {
                    sh_orig_clear_orders(&g_sh.Terminators[g_sh.TacSelectedTerm]);
                    sh_set_status_msg("ORDERS CLEARED", 40);
                }
            }
        }
    }

    if (inp->actions_pressed & SH_ACT_CYCLE_TERM) {
        g_sh.TacSelectedTerm = sh_orig_cycle_terminator(1);
    }
    if (inp->actions_pressed & SH_ACT_USE_DOOR_ITEM) {
        g_sh.TacOrderMode = (g_sh.TacOrderMode + 1) % 6;
    }
    if (inp->actions_pressed & SH_ACT_FIRE_PRIMARY) {
        if (g_sh.TacSelectedTerm >= 0 && g_sh.TacSelectedTerm < SH_MAX_TERMINATORS) {
            ShTerminator *sel = &g_sh.Terminators[g_sh.TacSelectedTerm];
            if ((sel->Cmn.Flags & 0x80800000u) == 0x80000000u) {
                sh_orig_issue_order(sel, k_tac_mode_opcodes[g_sh.TacOrderMode % 6],
                                    g_sh.TacCursorX, g_sh.TacCursorY, 0);
                sh_set_status_msg("ORDER QUEUED", 40);
            }
        }
    }
}

/* 1:1 lift of Tact_RenderFrame (0x00402590) using SCANNER.CCB & Tact_Widgets[31] (0x0045A428) */
void sh_orig_draw_tactical_overlay(void) {
    int cx = 160, cy = 112, radius = 92;
    if (g_sh.assets.scanner_ccb.frame_count > 4) {
        sh_blit_ccb_2d(&g_sh.assets.scanner_ccb.frames[4], cx - 96, cy - 95, 0, 0,
                       &g_sh.wallset.brt, &g_sh.wallset.luc, 1);
    }
    if (g_sh.assets.scanner_ccb.frame_count > 16) {
        const ShCcbFrame *brk = &g_sh.assets.scanner_ccb.frames[16];
        sh_blit_ccb_2d(brk, 6, 8, 0, 0, &g_sh.wallset.brt, &g_sh.wallset.luc, 1);
        sh_blit_ccb_2d(brk, SH_SCREEN_W - 6 - (int)brk->width, 8, 1, 0, &g_sh.wallset.brt, &g_sh.wallset.luc, 1);
        sh_blit_ccb_2d(brk, 6, SH_SCREEN_H - 12 - (int)brk->height, 0, 0, &g_sh.wallset.brt, &g_sh.wallset.luc, 1);
        sh_blit_ccb_2d(brk, SH_SCREEN_W - 6 - (int)brk->width, SH_SCREEN_H - 12 - (int)brk->height, 1, 0,
                       &g_sh.wallset.brt, &g_sh.wallset.luc, 1);
    }

    uint8_t green  = sh_find_nearest_pal_color(&g_sh.active_pal, 30, 240, 70);
    uint8_t white  = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 250, 255);
    uint8_t cyan   = sh_find_nearest_pal_color(&g_sh.active_pal, 80, 215, 255);
    uint8_t red    = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 35, 35);
    uint8_t yellow = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 225, 45);

    int tile_px = (g_sh.HulkWidth > 28 || g_sh.HulkHeight > 28) ? 5 : 6;
    int origin_x = cx - (g_sh.HulkWidth * tile_px) / 2;
    int origin_y = cy - (g_sh.HulkHeight * tile_px) / 2;

    draw_grid_outlines_in_circle(g_sh.Grid1, g_sh.HulkWidth, g_sh.HulkHeight,
                                 origin_x, origin_y, tile_px, cx, cy, radius, green);

    /* Objective zones */
    for (int i = 0; i < SH_MAX_OBJECTIVES; ++i) {
        const ShObjective *o = &g_sh.Objectives[i];
        if ((o->Flags & 0x80000000u) == 0 || (o->Flags & 0x0Fu) == 4u) continue;
        int ox = origin_x + (o->HulkArea.XPos >> 16) * tile_px;
        int oy = origin_y + (o->HulkArea.YPos >> 16) * tile_px;
        int ow = ((o->HulkArea.XSize >> 16) + 1) * tile_px;
        int oh = ((o->HulkArea.YSize >> 16) + 1) * tile_px;
        draw_rect_outline(ox, oy, ow, oh, yellow);
    }

    /* Entry points */
    for (int i = 0; i < SH_MAX_ENTRY_POINTS; ++i) {
        const ShEntryPoint *ep = &g_sh.EntryPoints[i];
        if ((ep->HulkStd.Flags & 0x80000000u) == 0) continue;
        int ex = origin_x + (ep->HulkStd.X >> 16) * tile_px + tile_px / 2;
        int ey = origin_y + (ep->HulkStd.Y >> 16) * tile_px + tile_px / 2;
        draw_rect_fill(ex - 2, ey - 1, 5, 3, red);
    }

    /* Genestealers */
    for (int i = 0; i < SH_MAX_STEALERS; ++i) {
        const ShStealer *st = &g_sh.Stealers[i];
        if ((st->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
        int bx = origin_x + (int)((int64_t)st->Cmn.X * tile_px / 65536);
        int by = origin_y + (int)((int64_t)st->Cmn.Y * tile_px / 65536);
        draw_rect_fill(bx - 1, by - 1, 3, 3, red);
    }

    /* Terminators + Nav_FindPath waypoint lines */
    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        const ShTerminator *tm = &g_sh.Terminators[i];
        if ((tm->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
        int tx = origin_x + (int)((int64_t)tm->Cmn.X * tile_px / 65536);
        int ty = origin_y + (int)((int64_t)tm->Cmn.Y * tile_px / 65536);
        draw_rect_fill(tx - 2, ty - 2, 5, 5, (i == g_sh.ActiveTermIdx) ? white : cyan);
        int px = tx, py = ty;
        int cur_gx = tm->Cmn.X >> 16;
        int cur_gy = tm->Cmn.Y >> 16;
        for (int o = tm->OrderIndex; o < tm->OrderCount; ++o) {
            int gx = tm->Orders[o].X >> 16;
            int gy = tm->Orders[o].Y >> 16;
            int16_t pxs[64], pys[64];
            int plen = sh_orig_nav_trace_path(cur_gx, cur_gy, gx, gy, 1, 1, pxs, pys, 64);
            if (plen > 0) {
                int draw_n = (plen < 64) ? plen : 64;
                for (int k = 0; k < draw_n; ++k) {
                    int wx = origin_x + pxs[k] * tile_px + tile_px / 2;
                    int wy = origin_y + pys[k] * tile_px + tile_px / 2;
                    draw_line_clipped(px, py, wx, wy, yellow, cx, cy, 0);
                    px = wx; py = wy;
                }
            }
            draw_rect_fill(px - 1, py - 1, 3, 3, yellow);
            cur_gx = gx; cur_gy = gy;
        }
    }

    /* Tactical cursor */
    int cur_px = origin_x + g_sh.TacCursorX * tile_px;
    int cur_py = origin_y + g_sh.TacCursorY * tile_px;
    draw_rect_outline(cur_px - 1, cur_py - 1, tile_px + 2, tile_px + 2, white);

    /* Render exact retail Tact_Widgets[31] (0x0045A428) using SCANNER.CCB icon strips & meters! */
    const ShTerminator *sel = g_sh.ActiveTermPtr;
    if (sel) {
        ShHudWidget tw[21];
        for (int i = 0; i < 21; ++i) {
            tw[i].x       = k_orig_tact_widgets[i].x;
            tw[i].y       = k_orig_tact_widgets[i].y;
            tw[i].icon_id = (uint8_t)(k_orig_tact_widgets[i].icon_flags & 0xFFu);
            tw[i].flags   = (uint8_t)((k_orig_tact_widgets[i].icon_flags >> 8) & 0xFFu);
        }
        int lw = (sel->LeftWeapon  >= 0 && sel->LeftWeapon  < 16) ? sel->LeftWeapon  : 0;
        int rw = (sel->RightWeapon >= 0 && sel->RightWeapon < 16) ? sel->RightWeapon : 0;
        tw[0].icon_id = k_orig_weapon_table[rw].raw[0x0D];
        tw[2].icon_id = k_orig_weapon_table[lw].raw[0x0D];
        tw[1].icon_id = (uint8_t)(60 + (sel->RightAmmo > 27 ? 27 : (sel->RightAmmo > 0 ? sel->RightAmmo : 0)));
        tw[3].icon_id = (uint8_t)(60 + (sel->LeftAmmo  > 27 ? 27 : (sel->LeftAmmo  > 0 ? sel->LeftAmmo  : 0)));
        tw[9].icon_id = (uint8_t)(60 + ((sel->Attrition * 27) / 127));
        int ft_fill = (g_sh.FreezeTimeMax > 0) ? (int)(((int64_t)g_sh.FreezeTimeTicks * 27) / g_sh.FreezeTimeMax) : 0;
        if (ft_fill > 27) ft_fill = 27;
        tw[11].icon_id = (uint8_t)(60 + ft_fill);

        /* Right-hand 5 queued order icon slots (Tact_Widgets[14..18] at x=260, y=22..78) */
        for (int s = 0; s < 5; ++s) {
            int oidx = sel->OrderIndex + s;
            if (oidx < sel->OrderCount) {
                uint32_t op = sel->Orders[oidx].Flags & 0xFFu;
                tw[14 + s].icon_id = (op < 21u) ? k_orig_order_icons[op] : 12u;
            } else {
                tw[14 + s].icon_id = 0xFFu;
            }
        }
        /* Active command icon preview at Tact_Widgets[19] */
        uint32_t cur_op = k_tac_mode_opcodes[g_sh.TacOrderMode % 6];
        tw[19].icon_id = (cur_op < 21u) ? k_orig_order_icons[cur_op] : 11u;
        tact_draw_widget_list(tw, 21);

        /* Terminator name centered at bottom */
        const char *tn = g_sh_term_names[sel->Name % SH_TERM_NAME_COUNT];
        sh_draw_text_8((SH_SCREEN_W - (int)strlen(tn) * 6) / 2, 210, tn, green, 1);

        /* Show mission objective banner at top-center of Tactical view when ? help / briefing active */
        if (g_sh.StatusMsgTicks > 0 && g_sh.StatusMsg[0] != '\0') {
            int mx = (SH_SCREEN_W - (int)strlen(g_sh.StatusMsg) * 6) / 2;
            sh_draw_text_8(mx, 4, g_sh.StatusMsg, yellow, 1);
        }
    }
}

/* Library / The Vigil mission preview scanner */
void sh_orig_draw_library_scanner(void) {
    int cx = 160, cy = 114, radius = 92;

    if (g_sh.assets.scanner_ccb.frame_count > 4) {
        sh_blit_ccb_2d(&g_sh.assets.scanner_ccb.frames[4], cx - 96, cy - 95, 0, 0,
                       &g_sh.assets.front_brt, &g_sh.assets.front_luc, 1);
    }
    if (g_sh.assets.scanner_ccb.frame_count > 16) {
        const ShCcbFrame *brk = &g_sh.assets.scanner_ccb.frames[16];
        sh_blit_ccb_2d(brk, 24, 14, 0, 0, &g_sh.assets.front_brt, &g_sh.assets.front_luc, 1);
        sh_blit_ccb_2d(brk, SH_SCREEN_W - 24 - (int)brk->width, 14, 1, 0,
                       &g_sh.assets.front_brt, &g_sh.assets.front_luc, 1);
        sh_blit_ccb_2d(brk, 24, SH_SCREEN_H - 22 - (int)brk->height, 0, 0,
                       &g_sh.assets.front_brt, &g_sh.assets.front_luc, 1);
        sh_blit_ccb_2d(brk, SH_SCREEN_W - 24 - (int)brk->width, SH_SCREEN_H - 22 - (int)brk->height, 1, 0,
                       &g_sh.assets.front_brt, &g_sh.assets.front_luc, 1);
    }

    if (g_sh.PreviewWidth <= 0 || g_sh.PreviewHeight <= 0) return;

    uint8_t green = sh_find_nearest_pal_color(&g_sh.active_pal, 30, 245, 60);
    uint8_t red   = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 30, 30);
    uint8_t cyan  = sh_find_nearest_pal_color(&g_sh.active_pal, 80, 215, 255);

    int tile_px = (g_sh.PreviewWidth > 30 || g_sh.PreviewHeight > 30) ? 4 : 5;
    int origin_x = cx - (g_sh.PreviewWidth * tile_px) / 2;
    int origin_y = cy - (g_sh.PreviewHeight * tile_px) / 2;

    draw_grid_outlines_in_circle(g_sh.PreviewGrid1, g_sh.PreviewWidth, g_sh.PreviewHeight,
                                 origin_x, origin_y, tile_px, cx, cy, radius, green);

    for (int i = 0; i < g_sh.PreviewEntryCount; ++i) {
        int ex = origin_x + g_sh.PreviewEntryX[i] * tile_px + tile_px / 2;
        int ey = origin_y + g_sh.PreviewEntryY[i] * tile_px + tile_px / 2;
        draw_rect_fill(ex - 2, ey - 1, 5, 3, red);
    }
    for (int i = 0; i < g_sh.PreviewTermCount; ++i) {
        int tx = origin_x + g_sh.PreviewTermX[i] * tile_px + tile_px / 2;
        int ty = origin_y + g_sh.PreviewTermY[i] * tile_px + tile_px / 2;
        draw_rect_fill(tx - 1, ty - 1, 3, 3, cyan);
    }
}
