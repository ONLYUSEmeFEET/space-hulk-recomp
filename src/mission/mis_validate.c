/*
 * mis_validate.c - Engine crash guards, BFS reachability, RLE cap, & pacing telemetry.
 */
#include "mission/mis_validate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void add_issue(MisValReport *rep, MisSeverity sev, int32_t fx, int32_t fy, const char *msg) {
    if (sev == MIS_SEV_ERROR) rep->error_count++;
    else rep->warning_count++;
    if (rep->issue_count >= MIS_MAX_ISSUES) return;
    MisIssue *it = &rep->issues[rep->issue_count++];
    it->severity = sev;
    it->focus_x  = fx;
    it->focus_y  = fy;
    snprintf(it->msg, sizeof(it->msg), "%s", msg);
}

static int is_official_weapon_pair(uint32_t w1, uint32_t w2) {
    static const uint32_t k_pairs[][2] = {
        { 1, 0 }, { 8, 0 }, { 2, 0 }, { 1, 6 }, { 1, 7 }, { 1, 9 },
        { 3, 3 }, { 4, 5 }, { 8, 9 }, { 2, 6 }, { 2, 7 }, { 8, 7 }
    };
    for (size_t i = 0; i < sizeof(k_pairs) / sizeof(k_pairs[0]); ++i) {
        if (k_pairs[i][0] == w1 && k_pairs[i][1] == w2) return 1;
    }
    return 0;
}

static int find_door_covering(const ShMisDoc *doc, int32_t x, int32_t y) {
    for (int i = 0; i < MIS_MAX_DOORS; ++i) {
        if ((doc->doors[i].flags & 0x80000000u) == 0u) continue;
        if (doc->doors[i].x == x && doc->doors[i].y == y) return i;
        int32_t nx, ny;
        mis_step_dir(doc->doors[i].x, doc->doors[i].y, doc->doors[i].flags & 0xC0u, &nx, &ny);
        if (nx == x && ny == y) return i;
    }
    return -1;
}

/* Return 1 if a Terminator-impassable door (0x400 stealer vent) sits directly between (x1,y1) and (x2,y2). */
static int door_blocks_terminator_edge(const ShMisDoc *doc, int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
    for (int i = 0; i < MIS_MAX_DOORS; ++i) {
        uint32_t fl = doc->doors[i].flags;
        if ((fl & 0x80000000u) == 0u) continue;
        if ((fl & 0x0F00u) != 0x0400u) continue;
        int32_t dx = doc->doors[i].x, dy = doc->doors[i].y;
        int32_t nx, ny;
        mis_step_dir(dx, dy, fl & 0xC0u, &nx, &ny);
        if ((dx == x1 && dy == y1 && nx == x2 && ny == y2) ||
            (dx == x2 && dy == y2 && nx == x1 && ny == y1)) {
            return 1;
        }
    }
    return 0;
}

static int rect_has_reachable_tile(const ShMisDoc *doc, const MisValReport *rep,
                                   int32_t rx, int32_t ry, int32_t rw, int32_t rh, int *out_min_dist) {
    int best = 999999;
    int found = 0;
    for (int32_t y = ry; y < ry + rh; ++y) {
        for (int32_t x = rx; x < rx + rw; ++x) {
            if (!mis_tile_walkable(doc, x, y)) continue;
            int16_t d = rep->bfs_dist[y * doc->map_w + x];
            if (d >= 0) {
                found = 1;
                if (d < best) best = d;
            }
        }
    }
    if (out_min_dist) *out_min_dist = found ? best : -1;
    return found;
}

int mis_validate(const ShMisDoc *doc, MisValReport *rep) {
    memset(rep, 0, sizeof(*rep));
    for (uint32_t i = 0; i < MIS_MAX_TILES; ++i) rep->bfs_dist[i] = -1;
    rep->stats.nearest_portal_bfs = -1;
    rep->stats.farthest_obj_bfs   = -1;

    if (!doc) {
        add_issue(rep, MIS_SEV_ERROR, -1, -1, "NULL MISSION DOCUMENT");
        return rep->error_count;
    }

    int32_t w = doc->map_w;
    int32_t h = doc->map_h;

    /* 1. Grid dimensions & local vis-grid bounds (renderer_3d.c:346, math_grid_b2b.c:210) */
    if (w < MIS_MIN_DIM || h < MIS_MIN_DIM || w > MIS_MAX_DIM || h > MIS_MAX_DIM) {
        char buf[96];
        snprintf(buf, sizeof(buf), "GRID %dx%d OUT OF SAFE RANGE (%d..%d)", w, h, MIS_MIN_DIM, MIS_MAX_DIM);
        add_issue(rep, MIS_SEV_ERROR, -1, -1, buf);
        return rep->error_count;
    }
    if ((uint32_t)(w * h) > MIS_MAX_TILES) {
        char buf[96];
        snprintf(buf, sizeof(buf), "GRID TILES %d EXCEEDS MAX %u", w * h, (unsigned)MIS_MAX_TILES);
        add_issue(rep, MIS_SEV_ERROR, -1, -1, buf);
        return rep->error_count;
    }

    rep->stats.total_tiles = w * h;

    /* 2. Walkable span, 1-tile outer hull safety border, RLE 499-run cap, nav nodes */
    int32_t min_x = w, max_x = -1, min_y = h, max_y = -1;
    int border_breach = 0;
    int32_t breach_x = -1, breach_y = -1;
    int rle_runs = 0;
    int run_active = 0;

    for (int32_t y = 0; y < h; ++y) {
        for (int32_t x = 0; x < w; ++x) {
            uint32_t g1 = doc->grid1[y * w + x];
            int walk = ((g1 & MIS_G1_WALL) == 0u);
            if (walk) {
                rep->stats.walkable_tiles++;
                if (g1 & MIS_G1_NAV_WAYPOINT) rep->stats.nav_nodes++;
                if (x < min_x) min_x = x;
                if (x > max_x) max_x = x;
                if (y < min_y) min_y = y;
                if (y > max_y) max_y = y;
                if (x == 0 || y == 0 || x == w - 1 || y == h - 1) {
                    if (!border_breach) { border_breach = 1; breach_x = x; breach_y = y; }
                }
                if (x > 0 && y > 0 && x < w - 1 && y < h - 1) {
                    int ns_wall = !mis_tile_walkable(doc, x, y - 1) && !mis_tile_walkable(doc, x, y + 1);
                    int ew_wall = !mis_tile_walkable(doc, x - 1, y) && !mis_tile_walkable(doc, x + 1, y);
                    if (ns_wall || ew_wall) rep->stats.corridor_1w_tiles++;
                }
                if (!run_active) {
                    run_active = 1;
                    rle_runs++;
                }
            } else {
                run_active = 0;
            }
        }
    }
    rep->stats.rle_runs = rle_runs;
    if (rep->stats.total_tiles > 0) {
        rep->stats.walkable_pct = 100.0f * (float)rep->stats.walkable_tiles / (float)rep->stats.total_tiles;
    }
    if (rep->stats.walkable_tiles > 0) {
        rep->stats.corridor_1w_pct = 100.0f * (float)rep->stats.corridor_1w_tiles / (float)rep->stats.walkable_tiles;
    }

    int32_t span_x = (max_x >= min_x) ? (max_x - min_x) : 0;
    int32_t span_y = (max_y >= min_y) ? (max_y - min_y) : 0;
    int32_t max_span = (span_x > span_y) ? span_x : span_y;
    if (max_span < 2) {
        add_issue(rep, MIS_SEV_ERROR, -1, -1, "FLOOR SPAN TOO SMALL (NEED >= 2 TILES TO AVOID DIV/0)");
    }
    if (border_breach) {
        add_issue(rep, MIS_SEV_ERROR, breach_x, breach_y, "FLOOR TOUCHES OUTER MAP EDGE (KEEP BORDER SOLID)");
    }
    if (rle_runs > 499) {
        char buf[96];
        snprintf(buf, sizeof(buf), "RLE FLOOR RUNS %d EXCEEDS ENGINE CAP 499", rle_runs);
        add_issue(rep, MIS_SEV_ERROR, -1, -1, buf);
    }
    if (rep->stats.walkable_tiles > 4 && rep->stats.nav_nodes == 0) {
        add_issue(rep, MIS_SEV_WARNING, -1, -1, "NO AI NAV WAYPOINTS (SAVE WILL AUTO-SYNTHESIZE)");
    }

    /* 3. Doors: contiguous slots, cap <= 40, valid walkable endpoints */
    int seen_inactive_door = 0;
    int door_gap_reported = 0;
    for (int i = 0; i < MIS_MAX_DOORS; ++i) {
        if ((doc->doors[i].flags & 0x80000000u) == 0u) {
            seen_inactive_door = 1;
            continue;
        }
        rep->stats.door_count++;
        if (seen_inactive_door && !door_gap_reported) {
            door_gap_reported = 1;
            add_issue(rep, MIS_SEV_ERROR, doc->doors[i].x, doc->doors[i].y,
                      "DOOR ARRAY HAS GAP (SAVE COMPACTS DOORS)");
        }
        int32_t dx = doc->doors[i].x, dy = doc->doors[i].y;
        int32_t nx, ny;
        mis_step_dir(dx, dy, doc->doors[i].flags & 0xC0u, &nx, &ny);
        if (!mis_tile_walkable(doc, dx, dy) || !mis_tile_walkable(doc, nx, ny)) {
            char buf[96];
            snprintf(buf, sizeof(buf), "DOOR #%d NOT BETWEEN TWO WALKABLE TILES", i + 1);
            add_issue(rep, MIS_SEV_ERROR, dx, dy, buf);
        }
        for (int j = i + 1; j < MIS_MAX_DOORS; ++j) {
            if ((doc->doors[j].flags & 0x80000000u) == 0u) continue;
            int32_t jx = doc->doors[j].x, jy = doc->doors[j].y, jnx, jny;
            mis_step_dir(jx, jy, doc->doors[j].flags & 0xC0u, &jnx, &jny);
            if ((dx == jx && dy == jy) || (dx == jnx && dy == jny) ||
                (nx == jx && ny == jy) || (nx == jnx && ny == jny)) {
                char buf[96];
                snprintf(buf, sizeof(buf), "DOOR #%d OVERLAPS DOOR #%d", i + 1, j + 1);
                add_issue(rep, MIS_SEV_WARNING, dx, dy, buf);
            }
        }
        if ((doc->doors[i].flags & 0x0F00u) == 0x0400u) {
            int on_portal = 0;
            for (int p = 0; p < MIS_MAX_PORTALS; ++p) {
                if ((doc->portals[p].flags & 0x80000000u) == 0u) continue;
                int32_t px, py;
                mis_step_dir(doc->portals[p].x, doc->portals[p].y, doc->portals[p].flags & 0xC0u, &px, &py);
                if ((px == dx && py == dy) || (px == nx && py == ny)) { on_portal = 1; break; }
            }
            if (!on_portal) {
                char buf[96];
                snprintf(buf, sizeof(buf), "DOOR #%d IS A 0x400 STEALER VENT NOT ON A PORTAL (BLOCKS MARINES)", i + 1);
                add_issue(rep, MIS_SEV_WARNING, dx, dy, buf);
            }
        }
    }
    if (rep->stats.door_count > MIS_SAFE_MAX_DOORS) {
        char buf[96];
        snprintf(buf, sizeof(buf), "TOO MANY DOORS (%d > MAX %d)", rep->stats.door_count, MIS_SAFE_MAX_DOORS);
        add_issue(rep, MIS_SEV_ERROR, -1, -1, buf);
    }

    /* 4. Terminators: Slot 0 active in SP, walkable, non-overlapping, MP flag check */
    int has_flamer = 0;
    int flamer_fuel_total = 0;
    int free_hands = 0;
    int is_mp = ((doc->mission_flags & MIS_FLAG_MP_SLOTS) != 0u);
    for (int i = 0; i < MIS_MAX_TERMINATORS; ++i) {
        if ((doc->terms[i].flags & 0x80000000u) == 0u) continue;
        rep->stats.term_count++;
        if (doc->terms[i].wpn1 == 8u) {
            has_flamer = 1;
            flamer_fuel_total += (int)doc->terms[i].ammo1 + (int)doc->terms[i].reserve1 * 6;
        }
        if (doc->terms[i].wpn2 == 0u || doc->terms[i].wpn2 == 9u) free_hands++;
        if (!mis_tile_walkable(doc, doc->terms[i].x, doc->terms[i].y)) {
            char buf[96];
            snprintf(buf, sizeof(buf), "TERMINATOR #%d ON SOLID WALL", i + 1);
            add_issue(rep, MIS_SEV_ERROR, doc->terms[i].x, doc->terms[i].y, buf);
        }
        if (!is_official_weapon_pair(doc->terms[i].wpn1, doc->terms[i].wpn2)) {
            char buf[96];
            snprintf(buf, sizeof(buf), "TERMINATOR #%d HAS NON-STANDARD WEAPON PAIR", i + 1);
            add_issue(rep, MIS_SEV_WARNING, doc->terms[i].x, doc->terms[i].y, buf);
        }
        for (int j = i + 1; j < MIS_MAX_TERMINATORS; ++j) {
            if ((doc->terms[j].flags & 0x80000000u) == 0u) continue;
            if (doc->terms[i].x == doc->terms[j].x && doc->terms[i].y == doc->terms[j].y) {
                char buf[96];
                snprintf(buf, sizeof(buf), "TERMINATOR #%d AND #%d OVERLAP", i + 1, j + 1);
                add_issue(rep, MIS_SEV_ERROR, doc->terms[i].x, doc->terms[i].y, buf);
            }
        }
    }
    if (rep->stats.term_count == 0) {
        add_issue(rep, MIS_SEV_ERROR, -1, -1, "NO ACTIVE TERMINATORS PLACED");
    } else if (!is_mp && (doc->terms[0].flags & 0x80000000u) == 0u) {
        add_issue(rep, MIS_SEV_ERROR, -1, -1, "TERMINATOR SLOT #1 MUST BE ACTIVE IN SINGLEPLAYER");
    }

    /* 5. BFS Reachability from Terminator 0 (or first active Terminator) */
    int32_t start_x = -1, start_y = -1;
    for (int i = 0; i < MIS_MAX_TERMINATORS; ++i) {
        if ((doc->terms[i].flags & 0x80000000u) != 0u &&
            mis_tile_walkable(doc, doc->terms[i].x, doc->terms[i].y)) {
            start_x = doc->terms[i].x;
            start_y = doc->terms[i].y;
            break;
        }
    }
    if (start_x >= 0) {
        int32_t *q = (int32_t *)malloc((size_t)w * (size_t)h * sizeof(int32_t));
        if (q) {
            int qh = 0, qt = 0;
            int32_t sidx = start_y * w + start_x;
            rep->bfs_dist[sidx] = 0;
            q[qt++] = sidx;
            static const int32_t dx4[4] = { 0, 1, 0, -1 };
            static const int32_t dy4[4] = { -1, 0, 1, 0 };
            while (qh < qt) {
                int32_t cur = q[qh++];
                int32_t cx = cur % w;
                int32_t cy = cur / w;
                int16_t cd = rep->bfs_dist[cur];
                for (int d = 0; d < 4; ++d) {
                    int32_t nx = cx + dx4[d];
                    int32_t ny = cy + dy4[d];
                    if (!mis_tile_walkable(doc, nx, ny)) continue;
                    if (door_blocks_terminator_edge(doc, cx, cy, nx, ny)) continue;
                    int32_t nidx = ny * w + nx;
                    if (rep->bfs_dist[nidx] >= 0) continue;
                    rep->bfs_dist[nidx] = (int16_t)(cd + 1);
                    q[qt++] = nidx;
                }
            }
            free(q);
        }
    }

    /* 6. Entry Portals: target tile walkable + safe distance warning */
    for (int i = 0; i < MIS_MAX_PORTALS; ++i) {
        if ((doc->portals[i].flags & 0x80000000u) == 0u) continue;
        rep->stats.portal_count++;
        int32_t px = doc->portals[i].x, py = doc->portals[i].y;
        int32_t nx, ny;
        mis_step_dir(px, py, doc->portals[i].flags & 0xC0u, &nx, &ny);
        if (!mis_tile_walkable(doc, nx, ny)) {
            char buf[96];
            snprintf(buf, sizeof(buf), "PORTAL #%d FACES SOLID WALL (MUST FACE FLOOR)", i + 1);
            add_issue(rep, MIS_SEV_ERROR, px, py, buf);
        } else {
            /* Official Space Hulk portal rules: dead-end stub, paired 0x400 vent, never inside objective rect */
            int pdeg = mis_tile_walkable(doc, nx, ny - 1) + mis_tile_walkable(doc, nx, ny + 1) +
                       mis_tile_walkable(doc, nx + 1, ny) + mis_tile_walkable(doc, nx - 1, ny);
            if (pdeg != 1) {
                char buf[96];
                snprintf(buf, sizeof(buf), "PORTAL #%d NOT IN A 1-WIDE DEAD-END STUB", i + 1);
                add_issue(rep, MIS_SEV_WARNING, px, py, buf);
            }
            int has_vent = 0;
            for (int d = 0; d < MIS_MAX_DOORS; ++d) {
                uint32_t dfl = doc->doors[d].flags;
                if ((dfl & 0x80000000u) == 0u || (dfl & 0x0F00u) != 0x0400u) continue;
                int32_t dnx, dny;
                mis_step_dir(doc->doors[d].x, doc->doors[d].y, dfl & 0xC0u, &dnx, &dny);
                if ((doc->doors[d].x == nx && doc->doors[d].y == ny) || (dnx == nx && dny == ny)) {
                    has_vent = 1; break;
                }
            }
            if (!has_vent) {
                char buf[96];
                snprintf(buf, sizeof(buf), "PORTAL #%d MISSING 0x400 STEALER VENT DOOR", i + 1);
                add_issue(rep, MIS_SEV_WARNING, px, py, buf);
            }
            for (int o = 0; o < MIS_MAX_OBJECTIVES; ++o) {
                const MisObjective *obj = &doc->objectives[o];
                if ((obj->flags & 0x80000000u) == 0u || obj->w <= 0 || obj->h <= 0) continue;
                if (nx >= obj->x && nx < obj->x + obj->w && ny >= obj->y && ny < obj->y + obj->h) {
                    char buf[96];
                    snprintf(buf, sizeof(buf), "PORTAL #%d EXITS INSIDE OBJECTIVE/EXTRACTION ZONE", i + 1);
                    add_issue(rep, MIS_SEV_WARNING, px, py, buf);
                    break;
                }
            }
            if (start_x >= 0) {
                int16_t pd = rep->bfs_dist[ny * w + nx];
                if (pd < 0) {
                    /* Portal vestibule is behind a 0x400 Stealer Vent door; check the corridor side */
                    int32_t nx2, ny2;
                    mis_step_dir(nx, ny, doc->portals[i].flags & 0xC0u, &nx2, &ny2);
                    if (mis_tile_walkable(doc, nx2, ny2)) {
                        int16_t pd2 = rep->bfs_dist[ny2 * w + nx2];
                        if (pd2 >= 0) pd = (int16_t)(pd2 + 1);
                    }
                }
                if (pd >= 0) {
                    if (rep->stats.nearest_portal_bfs < 0 || pd < rep->stats.nearest_portal_bfs) {
                        rep->stats.nearest_portal_bfs = pd;
                    }
                    if (pd < 8) {
                        char buf[96];
                        snprintf(buf, sizeof(buf), "PORTAL #%d VERY CLOSE TO SPAWN (%d TILES)", i + 1, (int)pd);
                        add_issue(rep, MIS_SEV_WARNING, px, py, buf);
                    }
                }
            }
        }
    }

    /* 7. Initial Aliens */
    int has_hybrid = 0, has_magus = 0, has_patriarch = 0;
    for (int i = 0; i < MIS_MAX_ALIENS; ++i) {
        if ((doc->aliens[i].flags & 0x80000000u) == 0u) continue;
        rep->stats.alien_count++;
        uint32_t cid = doc->aliens[i].class_id;
        if (cid & 0x000800u) has_hybrid = 1;
        if (cid & 0x080000u) has_magus = 1;
        if (cid & 0x100000u) has_patriarch = 1;
        if (!mis_tile_walkable(doc, doc->aliens[i].x, doc->aliens[i].y)) {
            char buf[96];
            snprintf(buf, sizeof(buf), "ALIEN #%d ON SOLID WALL", i + 1);
            add_issue(rep, MIS_SEV_ERROR, doc->aliens[i].x, doc->aliens[i].y, buf);
        }
    }

    /* 8. Items & Random-Spawn Infinite Loop Guard (objects.c:138-148) */
    int rand_spawn_objs = 0;
    int rand_spawn_coords = 0;
    for (int i = 0; i < MIS_MAX_RAND_SPAWNS; ++i) {
        if (doc->rand_spawn_used[i]) rand_spawn_coords++;
    }
    int item_counts[16];
    memset(item_counts, 0, sizeof(item_counts));
    for (int i = 0; i < MIS_MAX_ITEMS; ++i) {
        if ((doc->items[i].flags & 0x80000000u) == 0u) continue;
        rep->stats.item_count++;
        if (doc->items[i].subtype < 16u) item_counts[doc->items[i].subtype]++;
        if (((doc->items[i].flags >> 8) & 0x11u) == 0x10u) {
            rand_spawn_objs++;
        } else if (!mis_tile_walkable(doc, doc->items[i].x, doc->items[i].y)) {
            char buf[96];
            snprintf(buf, sizeof(buf), "ITEM #%d ON SOLID WALL", i + 1);
            add_issue(rep, MIS_SEV_ERROR, doc->items[i].x, doc->items[i].y, buf);
        } else {
            if (find_door_covering(doc, doc->items[i].x, doc->items[i].y) >= 0) {
                char buf[96];
                snprintf(buf, sizeof(buf), "ITEM #%d OVERLAPS A DOOR TILE", i + 1);
                add_issue(rep, MIS_SEV_WARNING, doc->items[i].x, doc->items[i].y, buf);
            }
            if (doc->items[i].subtype == 2u && (doc->items[i].flags & 0x40000000u) == 0u) {
                char buf[96];
                snprintf(buf, sizeof(buf), "SWITCH #%d HIDDEN ON SCANNER (SET BIT 30)", i + 1);
                add_issue(rep, MIS_SEV_WARNING, doc->items[i].x, doc->items[i].y, buf);
            }
        }
    }
    if (rand_spawn_objs > rand_spawn_coords) {
        add_issue(rep, MIS_SEV_ERROR, -1, -1, "RANDOM-SPAWN ITEMS EXCEED SPAWN COORDS (HANGS ENGINE)");
    }

    /* 9. Standing-Order Crash Guards (training_script.c:192, 442, 448, 454) */
    for (int i = 0; i < MIS_MAX_ORDER_TRACKS; ++i) {
        const MisOrderTrack *tr = &doc->orders[i];
        if ((tr->hdr[2] & 0x40u) != 0u) continue; /* inactive track */
        int cnt = tr->step_count;
        if (cnt > MIS_SAFE_ORDER_STEPS) {
            char buf[96];
            snprintf(buf, sizeof(buf), "TERM #%d ORDER TRACK EXCEEDS 49 STEPS", i + 1);
            add_issue(rep, MIS_SEV_ERROR, -1, -1, buf);
            cnt = MIS_SAFE_ORDER_STEPS;
        }
        for (int k = 0; k < cnt; ++k) {
            uint32_t op = tr->steps[k].opcode;
            int32_t ox = (int32_t)tr->steps[k].x_fp >> 16;
            int32_t oy = (int32_t)tr->steps[k].y_fp >> 16;
            if (op == 0x06u || op == 0x07u) {
                if (find_door_covering(doc, ox, oy) < 0) {
                    char buf[96];
                    snprintf(buf, sizeof(buf), "TERM #%d ORDER #%d DOOR OP ON NON-DOOR TILE", i + 1, k + 1);
                    add_issue(rep, MIS_SEV_ERROR, ox, oy, buf);
                }
            } else if (op == 0x0Bu) {
                uint32_t idx = tr->steps[k].x_fp;
                if (idx >= MIS_MAX_ITEMS || (doc->items[idx].flags & 0x80000000u) == 0u) {
                    char buf[96];
                    snprintf(buf, sizeof(buf), "TERM #%d ORDER #%d PICKUP INVALID ITEM SLOT", i + 1, k + 1);
                    add_issue(rep, MIS_SEV_ERROR, -1, -1, buf);
                }
            }
        }
    }

    /* 10. Objectives & Completability Invariants (objectives.c) */
    int reach_obj_count = 0;
    for (int i = 0; i < MIS_MAX_OBJECTIVES; ++i) {
        const MisObjective *o = &doc->objectives[i];
        if ((o->flags & 0x80000000u) == 0u) continue;
        rep->stats.obj_count++;
        uint32_t ot = o->flags & 0x0Fu;

        if (ot == 1u && (o->param1 & 0x80000000u) != 0u) {
            reach_obj_count++;
            if (o->w < 1 || o->h < 1) {
                add_issue(rep, MIS_SEV_ERROR, o->x, o->y, "EXTRACTION ZONE HAS ZERO SIZE");
            } else {
                int md = -1;
                if (!rect_has_reachable_tile(doc, rep, o->x, o->y, o->w, o->h, &md)) {
                    add_issue(rep, MIS_SEV_ERROR, o->x, o->y, "EXTRACTION ZONE UNREACHABLE FROM SQUAD 1");
                } else if (md > rep->stats.farthest_obj_bfs) {
                    rep->stats.farthest_obj_bfs = md;
                }
            }
        } else if (ot == 2u) {
            uint32_t st = o->param1 & 0xFFFu;
            if (free_hands == 0) add_issue(rep, MIS_SEV_ERROR, o->x, o->y, "DELIVER OBJ NEEDS FREE-HAND TERMINATOR");
            if (st < 16u && item_counts[st] == 0) add_issue(rep, MIS_SEV_ERROR, o->x, o->y, "DELIVER OBJ MISSING MATCHING ITEM");
            int md = -1;
            if (!rect_has_reachable_tile(doc, rep, o->x, o->y, o->w, o->h, &md)) {
                add_issue(rep, MIS_SEV_ERROR, o->x, o->y, "DELIVER ZONE UNREACHABLE");
            }
        } else if (ot == 3u) {
            if (!has_flamer) {
                add_issue(rep, MIS_SEV_ERROR, o->x, o->y, "CLEANSE OBJ REQUIRES A HEAVY FLAMER");
            } else if (flamer_fuel_total == 0 && item_counts[4] == 0) {
                add_issue(rep, MIS_SEV_ERROR, o->x, o->y, "CLEANSE OBJ HAS ZERO FLAMER FUEL");
            } else if (flamer_fuel_total == 0) {
                add_issue(rep, MIS_SEV_WARNING, o->x, o->y, "FLAMER STARTS EMPTY (REQUIRES FUEL PICKUP)");
            }
            int md = -1;
            if (!rect_has_reachable_tile(doc, rep, o->x, o->y, o->w, o->h, &md)) {
                add_issue(rep, MIS_SEV_ERROR, o->x, o->y, "CLEANSE ZONE UNREACHABLE");
            } else if (md > rep->stats.farthest_obj_bfs) {
                rep->stats.farthest_obj_bfs = md;
            }
        } else if (ot == 4u) {
            /* Seal Door: exact 2x1 or 1x2 anchored to min(door[3], door[4]) per objectives.c:55-91 */
            int matched = 0;
            for (int d = 0; d < MIS_MAX_DOORS; ++d) {
                if ((doc->doors[d].flags & 0x80000000u) == 0u) continue;
                uint32_t dir = doc->doors[d].flags & 0xC0u;
                int32_t x1 = doc->doors[d].x, y1 = doc->doors[d].y;
                int32_t x2, y2;
                mis_step_dir(x1, y1, dir, &x2, &y2);
                if (o->x == x1 && o->y == y1 &&
                    ((dir == MIS_DIR_E && o->w == 2 && o->h == 1) ||
                     (dir == MIS_DIR_S && o->w == 1 && o->h == 2))) {
                    matched = 1; break;
                }
                if (o->x == x2 && o->y == y2 &&
                    ((dir == MIS_DIR_W && o->w == 2 && o->h == 1) ||
                     (dir == MIS_DIR_N && o->w == 1 && o->h == 2))) {
                    matched = 1; break;
                }
            }
            if (!matched) {
                add_issue(rep, MIS_SEV_ERROR, o->x, o->y, "SEAL DOOR ZONE MUST EXACTLY SPAN A DOOR (2X1 OR 1X2)");
            }
        } else if (ot == 5u) {
            uint32_t sub = o->param1 & 0xFF000000u;
            if (sub == 0x20000000u && !has_hybrid)    add_issue(rep, MIS_SEV_ERROR, -1, -1, "KILL HYBRIDS OBJ HAS NO HYBRIDS");
            if (sub == 0x10000000u && !has_magus)     add_issue(rep, MIS_SEV_ERROR, -1, -1, "KILL MAGUS OBJ HAS NO MAGUS");
            if (sub == 0x08000000u && !has_patriarch) add_issue(rep, MIS_SEV_ERROR, -1, -1, "KILL PATRIARCH OBJ HAS NO PATRIARCH");
        } else if (ot == 6u) {
            uint32_t mins = o->param1 & 0xFFFFu;
            if (mins == 0u) add_issue(rep, MIS_SEV_ERROR, -1, -1, "TIMER OBJECTIVE CANNOT BE 0 MINUTES");
            else if (mins == 1u) add_issue(rep, MIS_SEV_WARNING, -1, -1, "1-MIN TIMER MAY UNDERFLOW VOICE WARNING (USE >= 2)");
        } else if (ot == 7u) {
            if (free_hands == 0) add_issue(rep, MIS_SEV_ERROR, o->x, o->y, "SWITCH OBJ NEEDS FREE-HAND TERMINATOR");
            int has_sw = 0;
            for (int k = 0; k < MIS_MAX_ITEMS; ++k) {
                if ((doc->items[k].flags & 0x80000000u) == 0u) continue;
                if (doc->items[k].x >= o->x && doc->items[k].x < o->x + o->w &&
                    doc->items[k].y >= o->y && doc->items[k].y < o->y + o->h) {
                    has_sw = 1; break;
                }
            }
            if (!has_sw) add_issue(rep, MIS_SEV_ERROR, o->x, o->y, "SWITCH OBJ ZONE CONTAINS NO SWITCH ITEM");
        } else if (ot == 9u) {
            uint32_t st = o->param1 >> 16;
            uint32_t need = o->param1 & 0xFFFFu;
            if (free_hands < (int)need) add_issue(rep, MIS_SEV_ERROR, -1, -1, "RETRIEVE OBJ NEEDS MORE FREE-HAND TERMINATORS");
            if (st < 16u && item_counts[st] < (int)need) add_issue(rep, MIS_SEV_ERROR, -1, -1, "RETRIEVE OBJ HAS FEWER MATCHING ITEMS THAN REQUIRED");
        }
    }
    if (reach_obj_count > 1) {
        add_issue(rep, MIS_SEV_ERROR, -1, -1, "ENGINE ONLY SUPPORTS 1 EXTRACTION (REACH) OBJECTIVE");
    }
    if (rep->stats.obj_count == 0) {
        add_issue(rep, MIS_SEV_WARNING, -1, -1, "NO OBJECTIVES DEFINED (MISSION WILL AUTO-WIN)");
    }

    return rep->error_count;
}

/* Line-of-sight check along axis-aligned or Bresenham grid steps (matching Nav_CanConnectWaypoints <= 20 tiles) */
static int nav_los_clear(const ShMisDoc *doc, int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    int32_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int32_t dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    if (dx > 20 || dy > 20) return 0;
    int32_t sx = (x0 < x1) ? 1 : -1;
    int32_t sy = (y0 < y1) ? 1 : -1;
    int32_t err = dx - dy;
    int32_t cx = x0, cy = y0;
    for (;;) {
        if (!mis_tile_walkable(doc, cx, cy)) return 0;
        if (cx == x1 && cy == y1) return 1;
        int32_t e2 = 2 * err;
        if (e2 > -dy) { err -= dy; cx += sx; }
        if (e2 < dx)  { err += dx; cy += sy; }
    }
}

int mis_validate_nav_connectivity(const ShMisDoc *doc) {
    if (!doc || doc->map_w <= 0 || doc->map_h <= 0) return 0;
    int32_t w = doc->map_w, h = doc->map_h;
    int32_t nx[512], ny[512];
    int ncnt = 0;
    for (int32_t y = 0; y < h && ncnt < 512; ++y) {
        for (int32_t x = 0; x < w && ncnt < 512; ++x) {
            if ((doc->grid1[y * w + x] & (MIS_G1_WALL | MIS_G1_NAV_WAYPOINT)) == MIS_G1_NAV_WAYPOINT) {
                nx[ncnt] = x;
                ny[ncnt] = y;
                ncnt++;
            }
        }
    }
    if (ncnt == 0) return 0;

    /* Find closest nav node to Terminator 0 */
    int32_t tx = doc->terms[0].x, ty = doc->terms[0].y;
    int start_node = -1;
    for (int i = 0; i < ncnt; ++i) {
        if (nav_los_clear(doc, tx, ty, nx[i], ny[i])) { start_node = i; break; }
    }
    if (start_node < 0) return 0;

    uint8_t vis[512];
    int q[512];
    memset(vis, 0, sizeof(vis));
    int qh = 0, qt = 0;
    vis[start_node] = 1;
    q[qt++] = start_node;
    while (qh < qt) {
        int u = q[qh++];
        for (int v = 0; v < ncnt; ++v) {
            if (vis[v]) continue;
            if (nav_los_clear(doc, nx[u], ny[u], nx[v], ny[v])) {
                vis[v] = 1;
                q[qt++] = v;
            }
        }
    }

    /* Verify every spatial objective zone can see at least one visited nav node */
    for (int i = 0; i < MIS_MAX_OBJECTIVES; ++i) {
        const MisObjective *o = &doc->objectives[i];
        if ((o->flags & 0x80000000u) == 0u) continue;
        uint32_t ot = o->flags & 0x0Fu;
        if (ot == 1u && (o->param1 & 0x80000000u) == 0u) continue;
        if (ot == 5u || ot == 6u || ot == 9u) continue;
        int ok = 0;
        for (int32_t y = o->y; y < o->y + o->h && !ok; ++y) {
            for (int32_t x = o->x; x < o->x + o->w && !ok; ++x) {
                if (!mis_tile_walkable(doc, x, y)) continue;
                for (int v = 0; v < ncnt; ++v) {
                    if (vis[v] && nav_los_clear(doc, x, y, nx[v], ny[v])) { ok = 1; break; }
                }
            }
        }
        if (!ok) return 0;
    }
    return 1;
}
