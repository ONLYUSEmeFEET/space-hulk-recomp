/*
 * mis_autowall.c - grid2 wall-face synthesis & grid1 0x00800000 AI nav-waypoint builder.
 */
#include "mission/mis_autowall.h"

#include <string.h>

void mis_autowall_apply(ShMisDoc *doc, uint32_t default_style) {
    if (!doc || doc->map_w <= 0 || doc->map_h <= 0) return;
    if (default_style == 0u || default_style > 15u) default_style = 1u;

    const MisThemeInfo *ti = mis_theme_info(doc->theme_id);
    int allow_dbl = ti ? (int)ti->double_height : 0;

    int32_t w = doc->map_w;
    int32_t h = doc->map_h;
    for (int32_t y = 0; y < h; ++y) {
        for (int32_t x = 0; x < w; ++x) {
            int32_t idx = y * w + x;
            if ((uint32_t)idx >= MIS_MAX_TILES) continue;

            if (doc->grid1[idx] & MIS_G1_WALL) {
                /* Solid wall/void tile: clear wall nibbles & double-height */
                doc->grid2[idx] &= ~0x0020FFFFu;
                continue;
            }

            uint32_t g2 = doc->grid2[idx];
            if (!allow_dbl) g2 &= ~MIS_G2_DOUBLE_HEIGHT;
            uint8_t cm = doc->custom_wall_mask[idx];

            /* West (nibble 0, bits 0..3) */
            if (!mis_tile_walkable(doc, x - 1, y)) {
                if (!(cm & 1u) || (g2 & MIS_G2_WALL_W_MASK) == 0u) {
                    g2 = (g2 & ~MIS_G2_WALL_W_MASK) | default_style;
                }
            } else {
                g2 &= ~MIS_G2_WALL_W_MASK;
                cm &= (uint8_t)~1u;
            }

            /* East (nibble 1, bits 4..7) */
            if (!mis_tile_walkable(doc, x + 1, y)) {
                if (!(cm & 2u) || (g2 & MIS_G2_WALL_E_MASK) == 0u) {
                    g2 = (g2 & ~MIS_G2_WALL_E_MASK) | (default_style << 4);
                }
            } else {
                g2 &= ~MIS_G2_WALL_E_MASK;
                cm &= (uint8_t)~2u;
            }

            /* North (nibble 2, bits 8..11) */
            if (!mis_tile_walkable(doc, x, y - 1)) {
                if (!(cm & 4u) || (g2 & MIS_G2_WALL_N_MASK) == 0u) {
                    g2 = (g2 & ~MIS_G2_WALL_N_MASK) | (default_style << 8);
                }
            } else {
                g2 &= ~MIS_G2_WALL_N_MASK;
                cm &= (uint8_t)~4u;
            }

            /* South (nibble 3, bits 12..15) */
            if (!mis_tile_walkable(doc, x, y + 1)) {
                if (!(cm & 8u) || (g2 & MIS_G2_WALL_S_MASK) == 0u) {
                    g2 = (g2 & ~MIS_G2_WALL_S_MASK) | (default_style << 12);
                }
            } else {
                g2 &= ~MIS_G2_WALL_S_MASK;
                cm &= (uint8_t)~8u;
            }

            doc->grid2[idx] = g2;
            doc->custom_wall_mask[idx] = cm;
        }
    }
}

void mis_nav_synthesize(ShMisDoc *doc) {
    if (!doc || doc->map_w <= 0 || doc->map_h <= 0) return;
    int32_t w = doc->map_w;
    int32_t h = doc->map_h;
    int32_t total = w * h;
    if (total <= 0 || (uint32_t)total > MIS_MAX_TILES) return;

    /* Clear existing nav-waypoint flags before recomputing cleanly */
    for (int32_t i = 0; i < total; ++i) {
        doc->grid1[i] &= ~MIS_G1_NAV_WAYPOINT;
    }

    /* 1. Mark structural waypoints: corners, T/X junctions, dead ends, room thresholds */
    for (int32_t y = 1; y < h - 1; ++y) {
        for (int32_t x = 1; x < w - 1; ++x) {
            if (!mis_tile_walkable(doc, x, y)) continue;
            int n = mis_tile_walkable(doc, x, y - 1);
            int s = mis_tile_walkable(doc, x, y + 1);
            int e = mis_tile_walkable(doc, x + 1, y);
            int west = mis_tile_walkable(doc, x - 1, y);
            int deg = n + s + e + west;

            int is_straight_ns = (n && s && !e && !west);
            int is_straight_ew = (e && west && !n && !s);

            if (!is_straight_ns && !is_straight_ew) {
                /* Dead-end, L-bend, T-junction, or open room tile */
                if (deg <= 3) {
                    /* Dead end, L-corner, or T-junction */
                    doc->grid1[y * w + x] |= MIS_G1_NAV_WAYPOINT;
                } else {
                    /* All 4 cardinal neighbors open: mark if any diagonal is a wall (room corner/threshold)
                     * or on a sparse 4x4 room grid so open halls stay well-connected without bloating nodes. */
                    int nw = mis_tile_walkable(doc, x - 1, y - 1);
                    int ne = mis_tile_walkable(doc, x + 1, y - 1);
                    int sw = mis_tile_walkable(doc, x - 1, y + 1);
                    int se = mis_tile_walkable(doc, x + 1, y + 1);
                    if (!nw || !ne || !sw || !se || ((x % 4 == 0) && (y % 4 == 0))) {
                        doc->grid1[y * w + x] |= MIS_G1_NAV_WAYPOINT;
                    }
                }
            }
        }
    }

    /* 2. Mark both tiles of every active door */
    for (int i = 0; i < MIS_MAX_DOORS; ++i) {
        if ((doc->doors[i].flags & 0x80000000u) == 0u) continue;
        int32_t x = doc->doors[i].x, y = doc->doors[i].y;
        if (mis_tile_walkable(doc, x, y)) doc->grid1[y * w + x] |= MIS_G1_NAV_WAYPOINT;
        int32_t nx, ny;
        mis_step_dir(x, y, doc->doors[i].flags & 0xC0u, &nx, &ny);
        if (mis_tile_walkable(doc, nx, ny)) doc->grid1[ny * w + nx] |= MIS_G1_NAV_WAYPOINT;
    }

    /* 3. Mark portal target tiles */
    for (int i = 0; i < MIS_MAX_PORTALS; ++i) {
        if ((doc->portals[i].flags & 0x80000000u) == 0u) continue;
        int32_t nx, ny;
        mis_step_dir(doc->portals[i].x, doc->portals[i].y, doc->portals[i].flags & 0xC0u, &nx, &ny);
        if (mis_tile_walkable(doc, nx, ny)) doc->grid1[ny * w + nx] |= MIS_G1_NAV_WAYPOINT;
    }

    /* 4. Insert intermediate waypoints along straight corridors every 12 tiles
     *    (Nav_CanConnectWaypoints rejects edges > 20 tiles). */
    for (int32_t y = 1; y < h - 1; ++y) {
        int run = 0;
        for (int32_t x = 1; x < w - 1; ++x) {
            if (!mis_tile_walkable(doc, x, y)) { run = 0; continue; }
            if (doc->grid1[y * w + x] & MIS_G1_NAV_WAYPOINT) { run = 0; continue; }
            run++;
            if (run >= 12) {
                doc->grid1[y * w + x] |= MIS_G1_NAV_WAYPOINT;
                run = 0;
            }
        }
    }
    for (int32_t x = 1; x < w - 1; ++x) {
        int run = 0;
        for (int32_t y = 1; y < h - 1; ++y) {
            if (!mis_tile_walkable(doc, x, y)) { run = 0; continue; }
            if (doc->grid1[y * w + x] & MIS_G1_NAV_WAYPOINT) { run = 0; continue; }
            run++;
            if (run >= 12) {
                doc->grid1[y * w + x] |= MIS_G1_NAV_WAYPOINT;
                run = 0;
            }
        }
    }
}

int mis_detect_door_dir(const ShMisDoc *doc, int32_t x, int32_t y, uint32_t *out_dir) {
    if (!mis_tile_walkable(doc, x, y)) return 0;
    int n = mis_tile_walkable(doc, x, y - 1);
    int s = mis_tile_walkable(doc, x, y + 1);
    int e = mis_tile_walkable(doc, x + 1, y);
    int w = mis_tile_walkable(doc, x - 1, y);

    /* Strict 1-tile corridor chokepoint only:
     * Solid walls on BOTH flanking sides AND walkable floor on BOTH pass-through sides.
     * Prevents orphaned doors sticking out into open rooms or dead-end alcoves. */
    if (!n && !s && e && w) {
        if (out_dir) *out_dir = MIS_DIR_E;
        return 1;
    }
    if (!e && !w && n && s) {
        if (out_dir) *out_dir = MIS_DIR_S;
        return 1;
    }
    return 0;
}

int mis_detect_portal_dir(const ShMisDoc *doc, int32_t x, int32_t y, uint32_t *out_dir) {
    static const uint32_t k_dirs[4] = { MIS_DIR_N, MIS_DIR_E, MIS_DIR_S, MIS_DIR_W };
    for (int i = 0; i < 4; ++i) {
        int32_t nx, ny;
        mis_step_dir(x, y, k_dirs[i], &nx, &ny);
        if (mis_tile_walkable(doc, nx, ny)) {
            if (out_dir) *out_dir = k_dirs[i];
            return 1;
        }
    }
    return 0;
}
