/*
 * sh_nav_doors_orig.c – Exact 1:1 Lift of HULKW95.EXE Nav-Graph, LOS & All 14 Door Functions.
 *
 * Uses exact HULKW95.EXE door bitmasks:
 *   flags & 0x3Fu      : animation state (0=closed, 1..2=moving, 3=open)
 *   flags & 0x0F00u    : door type (0x100=normal, 0x200=locked, 0x300=reinforced,
 *                        0x400=red alien entry, 0x500..0x700=bulkhead, 0x800=sealed)
 *   flags & 0x00020000u: opening direction (1=opening, 0=closing)
 *   flags & 0x00800000u: destroyed/breached
 */

#include "recomp/sh_nav_doors_orig.h"

#include "recomp/sh_combat_orig.h"
#include "recomp/sh_hal_bridge.h"
#include "recomp/generated/sh_data_tables_orig.h"

#include <stdlib.h>
#include <string.h>

static ShTerminator *find_term_by_los_mask(uint32_t mask) {
    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        if ((g_sh.Terminators[i].Cmn.Flags & 0x80000000u) &&
            g_sh.Terminators[i].LOSMask == mask) {
            return &g_sh.Terminators[i];
        }
    }
    return NULL;
}

/* ============================================================================
 * 1. Exact Strict-Edge Door Lookup & Door State Machine (0x00432DB0..0x00433830)
 * ============================================================================ */

/* 1:1 lift of Door_FindBetweenTiles (0x004337B0 / 0x004337F0):
 * Matches ONLY the exact directed edge (HulkPtr, DestHulkPtr[0]) in either direction.
 * Permanently eliminates the invisible corridor wall bug when walking past side doors. */
ShHulkDoor *sh_orig_find_door_between(uint32_t *g1_a, uint32_t *g1_b) {
    if (!g1_a || !g1_b || g1_a == g1_b) return NULL;
    for (int i = 0; i < SH_MAX_DOORS; ++i) {
        ShHulkDoor *d = &g_sh.Doors[i];
        if ((d->Cmn.Flags & 0x80000000u) == 0) continue;
        if ((d->Cmn.HulkPtr == g1_a && d->Cmn.DestHulkPtr[0] == g1_b) ||
            (d->Cmn.HulkPtr == g1_b && d->Cmn.DestHulkPtr[0] == g1_a)) {
            return d;
        }
    }
    return NULL;
}

/* 1:1 lift of Door_MarkTileFlags (0x00432EB0) */
void sh_orig_door_mark_tile_flags(ShHulkDoor *door) {
    if (!door || (door->Cmn.Flags & 0x80000000u) == 0) return;
    if ((door->Cmn.Flags & 0x3Fu) == 0 && (door->Cmn.Flags & 0x00800000u) == 0) {
        if (door->Cmn.HulkPtr) *door->Cmn.HulkPtr |= 0x08u;
        if (door->Cmn.DestHulkPtr[0]) *door->Cmn.DestHulkPtr[0] |= 0x08u;
    }
}

/* 1:1 lift of Door_InitAll (0x00432DB0) */
void sh_orig_door_init_all(void) {
    for (int i = 0; i < SH_MAX_DOORS; ++i) {
        ShHulkDoor *d = &g_sh.Doors[i];
        if ((d->Cmn.Flags & 0x80000000u) == 0) continue;
        sh_calc_hulk_ptr(&d->Cmn);
        uint32_t ang = d->Cmn.Flags & 0xFFu;
        if (!d->Cmn.DestHulkPtr[0]) {
            d->Cmn.DestHulkPtr[0] = sh_step_hulk_ptr(d->Cmn.HulkPtr, (int)ang);
        }
        sh_orig_door_mark_tile_flags(d);
    }
}

/* 1:1 lift of Door_CanUnitPass (0x004334C0) */
int sh_orig_door_can_unit_pass(const ShHulkDoor *door, int is_terminator) {
    if (!door || (door->Cmn.Flags & 0x80000000u) == 0) return 1;
    uint32_t fl = door->Cmn.Flags;
    if ((fl & 0x00800000u) != 0) return 1; /* Destroyed */
    uint32_t state = fl & 0x3Fu;
    if (state >= 3u) return 1; /* Fully open */
    if (!is_terminator && (fl & 0x0F00u) == 0x0400u && state > 0u) return 1;
    return 0;
}

/* 1:1 lift of CanOpenDoor (0x00433380) */
int sh_orig_can_open_door(ShHulkDoor *door, uint32_t requestor_mask, uint32_t *from_tile) {
    if (!door) return 0;
    uint32_t flags = door->Cmn.Flags;
    if ((flags & 0xC0000000u) == 0) return 1;
    uint32_t dtype = flags & 0x0F00u;
    if (dtype == 0x0800u) return 0;       /* Permanently sealed */
    if (flags & 0x00800000u) return 1;    /* Already destroyed */
    if (requestor_mask == 0x100000u) return 0;

    if (requestor_mask == 0x200000u) {
        if (dtype == 0x0200u || dtype == 0x0500u || dtype == 0x0600u) return 0;
        if (dtype == 0x0300u) {
            door->DeathCount -= 40;
            if (door->DeathCount > 0) return 0;
            return 1;
        }
        return 1;
    }

    if (dtype == 0x0400u) return 0; /* Red alien entry door */
    ShTerminator *t = find_term_by_los_mask(requestor_mask);
    if (dtype == 0x0700u && door->Cmn.HulkPtr != from_tile) {
        if (t && t->LeftWeapon == SH_WPN_CHAIN_FIST) return 1;
        return 0;
    }
    if (dtype == 0x0500u || dtype == 0x0600u) {
        if (t && t->LeftWeapon == SH_WPN_CHAIN_FIST) return 1;
        return 0;
    }
    return 1;
}

/* 1:1 lift of Door_Open (0x004332C0) */
void sh_orig_open_door(ShHulkDoor *door, uint32_t requestor_mask) {
    if (!door) return;
    uint32_t flags = door->Cmn.Flags;
    if ((flags & 0xC0000000u) == 0) return;
    uint32_t dtype = flags & 0x0F00u;
    if (dtype == 0x0800u || (flags & 0x00800000u)) return;

    if ((requestor_mask & 0x200000u) == 0) {
        if (dtype == 0x0600u || dtype == 0x0500u) {
            flags |= 0x00820003u;
            if (door->Cmn.HulkPtr) *door->Cmn.HulkPtr &= ~0x000000C0u;
        }
    } else if (dtype == 0x0300u) {
        flags |= 0x00820003u;
    }

    if ((flags & 0x3Fu) == 0) {
        flags += 1u;
    }
    door->Cmn.Flags = flags | 0x00020000u;
    door->Requestor = requestor_mask;
    if (flags & 0x00800000u) {
        sh_hal_play_sfx(17, 0.9f, 0.0f);
    } else {
        sh_hal_play_sfx(11, 0.75f, 0.0f);
    }
}

/* 1:1 lift of Door_Close (0x00433630) */
void sh_orig_close_door(ShHulkDoor *door, uint32_t requestor_mask) {
    if (!door) return;
    uint32_t flags = door->Cmn.Flags;
    if ((flags & 0xC0000000u) == 0 || (flags & 0x00800000u)) return;

    if ((flags & 0x3Fu) == 3u) {
        flags -= 1u;
    }
    door->Cmn.Flags = flags & ~0x00020000u;
    door->Requestor = requestor_mask;
    if (door->Cmn.HulkPtr) *door->Cmn.HulkPtr |= 0x08u;
    if (door->Cmn.DestHulkPtr[0]) *door->Cmn.DestHulkPtr[0] |= 0x08u;
    sh_hal_play_sfx(11, 0.7f, 0.0f);
}

/* 1:1 lift of Door_Damage (0x004335D0) */
int sh_orig_door_damage(ShHulkDoor *door, uint32_t damage) {
    if (!door || (door->Cmn.Flags & 0x80000000u) == 0) return 0;
    if ((door->Cmn.Flags & 0x00800000u) != 0 || damage == 0u) return 0;
    if (door->DeathCount <= 0) door->DeathCount = 12;
    door->DeathCount -= (int32_t)damage;
    if (door->DeathCount <= 0) {
        door->DeathCount = 0;
        door->Cmn.Flags |= 0x00820003u;
        if (door->Cmn.HulkPtr) *door->Cmn.HulkPtr &= ~0x08u;
        if (door->Cmn.DestHulkPtr[0]) *door->Cmn.DestHulkPtr[0] &= ~0x08u;
        sh_hal_play_sfx(17, 0.85f, 0.0f);
        return 1;
    }
    return 0;
}

/* 1:1 lift of Door_TryBreach (0x00433520):
 * UB fix verified in Ghidra 0x00433520: initialized local `dmg = 0` and handled
 * both `0x700` (intended bulkhead tier) and `0x4700` (retail typo). */
int sh_orig_door_try_breach(ShTerminator *t, uint32_t tier_flags, ShHulkDoor *door) {
    if (!t || !door || (door->Cmn.Flags & 0x80000000u) == 0) return 0;
    if (t->RightWeapon != SH_WPN_CHAIN_FIST && t->LeftWeapon != SH_WPN_CHAIN_FIST) {
        return 0;
    }
    uint32_t dmg = 0; /* UB fix (0x00433520: local_4 was uninitialized) */
    uint32_t diff_row = (uint32_t)(g_sh.Difficulty >> 5) & 15u;
    if (tier_flags == 0x500u || tier_flags == 0x700u || tier_flags == 0x4700u) {
        /* 0x00433520 UB fix: 0x4700 -> 0x700 bulkhead tier */
        dmg = k_orig_damage_table[diff_row][5];
    } else if (tier_flags == 0x600u) {
        dmg = k_orig_damage_table[diff_row][3];
    } else {
        dmg = 4u;
    }
    if (dmg == 0u) dmg = 4u;
    return sh_orig_door_damage(door, dmg);
}

/* 1:1 lift of Door_HandleAll (0x00432F80) */
void sh_orig_handle_doors(void) {
    for (int i = 0; i < SH_MAX_DOORS; ++i) {
        ShHulkDoor *d = &g_sh.Doors[i];
        uint32_t flags = d->Cmn.Flags;
        if ((flags & 0xC0000000u) == 0) continue;

        uint32_t state = flags & 0x3Fu;
        uint32_t dtype = flags & 0x0F00u;
        if (state == 0) continue;

        if (state < 3u) {
            if ((flags & 0x00020000u) == 0) {
                /* Closing: abort if Terminator occupies doorway */
                int term_blocking = 0;
                if (d->Cmn.HulkPtr && d->Cmn.DestHulkPtr[0] &&
                    ((*d->Cmn.HulkPtr & 0x10u) && (*d->Cmn.DestHulkPtr[0] & 0x10u))) {
                    term_blocking = 1;
                }
                if (term_blocking) {
                    flags |= 0x00020000u;
                    state = 3u;
                } else {
                    state -= 1u;
                    if (state == 0 && dtype != 0x0400u &&
                        d->Cmn.HulkPtr && d->Cmn.DestHulkPtr[0] &&
                        ((*d->Cmn.HulkPtr & 0x04u) && (*d->Cmn.DestHulkPtr[0] & 0x04u))) {
                        /* Crush stealer caught in closing door (0x00433058) */
                        for (int s = 0; s < SH_MAX_STEALERS; ++s) {
                            ShStealer *st = &g_sh.Stealers[s];
                            if ((st->Cmn.Flags & 0x80800000u) == 0x80000000u &&
                                (st->Cmn.HulkPtr == d->Cmn.HulkPtr ||
                                 st->Cmn.HulkPtr == d->Cmn.DestHulkPtr[0])) {
                                sh_orig_kill_stealer(st, 0x100000u, 0);
                            }
                        }
                    }
                }
            } else {
                /* Opening */
                state += 1u;
                if (state == 3u) {
                    if (dtype == 0x0400u) {
                        /* Red entry door runs 1 -> 2 -> 2 -> 1 -> 0 spawn hatch */
                        flags &= ~0x00020000u;
                        state = 2u;
                    } else {
                        if (d->Cmn.HulkPtr) {
                            if (dtype == 0x0200u || dtype == 0x0500u ||
                                dtype == 0x0600u || dtype == 0x0800u) {
                                *d->Cmn.HulkPtr &= ~0x000000C0u;
                            }
                            *d->Cmn.HulkPtr &= ~0x08u;
                        }
                        if (d->Cmn.DestHulkPtr[0]) {
                            *d->Cmn.DestHulkPtr[0] &= ~0x08u;
                        }
                    }
                }
            }
            d->Cmn.Flags = (flags & ~0x3Fu) | state;
        } else if (flags & 0x4000u) {
            /* Auto-closing door (0x004330EC) */
            uint32_t occ = 0;
            if (d->Cmn.HulkPtr) occ |= *d->Cmn.HulkPtr;
            if (d->Cmn.DestHulkPtr[0]) occ |= *d->Cmn.DestHulkPtr[0];
            if ((occ & 0x14u) == 0) {
                sh_orig_close_door(d, d->Requestor);
            }
        }
    }
}

/* ============================================================================
 * 2. Grid Occupancy, LOS & Wave Pathfinder (0x0041BEF0..0x0041E200)
 * ============================================================================ */

void sh_orig_grid_build_nav_graph(void) {
    sh_orig_door_init_all();
    sh_orig_update_grid_occupancy();
}

/* Exact adjacent-tile edge passability (walls + strict-edge doors) */
int sh_orig_edge_passable(int x0, int y0, int x1, int y1, int is_terminator, int allow_closed_doors) {
    if (x0 < 0 || y0 < 0 || x0 >= g_sh.HulkWidth || y0 >= g_sh.HulkHeight) return 0;
    if (x1 < 0 || y1 < 0 || x1 >= g_sh.HulkWidth || y1 >= g_sh.HulkHeight) return 0;
    int idx0 = y0 * g_sh.HulkWidth + x0;
    int idx1 = y1 * g_sh.HulkWidth + x1;
    uint32_t g0 = g_sh.Grid1[idx0];
    uint32_t g1 = g_sh.Grid1[idx1];
    if ((g0 & 1u) != 0 || (g1 & 1u) != 0) return 0;

    int dx = x1 - x0;
    int dy = y1 - y0;
    if (abs(dx) + abs(dy) != 1) return 0;

    /* Check strict-edge door between (x0,y0) and (x1,y1) */
    ShHulkDoor *door = sh_orig_find_door_between(&g_sh.Grid1[idx0], &g_sh.Grid1[idx1]);
    if (door) {
        if (sh_orig_door_can_unit_pass(door, is_terminator)) return 1;
        if (allow_closed_doors) {
            uint32_t req = is_terminator ? 0x00000001u : 0x200000u;
            if (sh_orig_can_open_door(door, req, &g_sh.Grid1[idx0])) return 1;
        }
        return 0;
    }
    return 1;
}

/* 1:1 lift of Grid_CheckLineOfSight (0x0041D980) */
int sh_orig_grid_check_los(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    int32_t dx = x1 - x0;
    int32_t dy = y1 - y0;
    int steps = (abs(dx) > abs(dy) ? abs(dx) : abs(dy)) >> 13;
    if (steps < 1) steps = 1;
    if (steps > 128) steps = 128;

    int prev_tx = x0 >> 16;
    int prev_ty = y0 >> 16;
    for (int i = 1; i <= steps; ++i) {
        int32_t px = x0 + (int32_t)(((int64_t)dx * i) / steps);
        int32_t py = y0 + (int32_t)(((int64_t)dy * i) / steps);
        int tx = px >> 16;
        int ty = py >> 16;
        if (tx < 0 || ty < 0 || tx >= g_sh.HulkWidth || ty >= g_sh.HulkHeight) return 0;
        if ((g_sh.Grid1[ty * g_sh.HulkWidth + tx] & 1u) != 0) return 0;
        if (tx != prev_tx || ty != prev_ty) {
            if (abs(tx - prev_tx) + abs(ty - prev_ty) == 1) {
                if (!sh_orig_edge_passable(prev_tx, prev_ty, tx, ty, 1, 0)) return 0;
            }
            prev_tx = tx;
            prev_ty = ty;
        }
    }
    return 1;
}

int sh_orig_grid_check_entity_los(const ShCommon *a, const ShCommon *b) {
    if (!a || !b) return 0;
    return sh_orig_grid_check_los(a->X, a->Y, b->X, b->Y);
}

/* 1:1 lift of Nav_FindPath (0x0041DC00): BFS wave over open corridor graph */
static int16_t s_bfs_parent[SH_GRID_CELLS];
static int16_t s_bfs_queue[SH_GRID_CELLS];

int sh_orig_nav_trace_path(int sx, int sy, int gx, int gy,
                           int is_terminator, int allow_closed_doors,
                           int16_t *out_xs, int16_t *out_ys, int max_pts) {
    int w = g_sh.HulkWidth;
    int h = g_sh.HulkHeight;
    if (w <= 0 || h <= 0 || sx < 0 || sy < 0 || gx < 0 || gy < 0 || sx >= w || sy >= h || gx >= w || gy >= h) {
        return 0;
    }
    if (sx == gx && sy == gy) return 0;
    int n_cells = w * h;
    if (n_cells > SH_GRID_CELLS) n_cells = SH_GRID_CELLS;

    for (int i = 0; i < n_cells; ++i) s_bfs_parent[i] = -2;

    int start_idx = sy * w + sx;
    int goal_idx  = gy * w + gx;
    s_bfs_parent[start_idx] = -1;

    int qhead = 0, qtail = 0;
    s_bfs_queue[qtail++] = (int16_t)start_idx;

    static const int dx4[4] = { 0, 1, 0, -1 };
    static const int dy4[4] = { -1, 0, 1, 0 };

    int found = 0;
    while (qhead < qtail) {
        int cur = s_bfs_queue[qhead++];
        if (cur == goal_idx) {
            found = 1;
            break;
        }
        int cx = cur % w;
        int cy = cur / w;
        for (int d = 0; d < 4; ++d) {
            int nx = cx + dx4[d];
            int ny = cy + dy4[d];
            if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
            int nidx = ny * w + nx;
            if (s_bfs_parent[nidx] != -2) continue;
            if (!sh_orig_edge_passable(cx, cy, nx, ny, is_terminator, allow_closed_doors)) continue;
            s_bfs_parent[nidx] = (int16_t)cur;
            if (qtail < SH_GRID_CELLS) {
                s_bfs_queue[qtail++] = (int16_t)nidx;
            }
        }
    }
    if (!found) return 0;

    int16_t rev[256];
    int len = 0;
    int cur = goal_idx;
    while (cur != -1 && cur != start_idx && len < 256) {
        rev[len++] = (int16_t)cur;
        cur = s_bfs_parent[cur];
    }
    int written = 0;
    for (int i = len - 1; i >= 0 && written < max_pts; --i) {
        int idx = rev[i];
        if (out_xs) out_xs[written] = (int16_t)(idx % w);
        if (out_ys) out_ys[written] = (int16_t)(idx / w);
        written++;
    }
    return len;
}

int sh_orig_nav_find_path(int sx, int sy, int gx, int gy,
                          int is_terminator, int allow_closed_doors,
                          int *out_nx, int *out_ny) {
    int16_t fx[2], fy[2];
    int len = sh_orig_nav_trace_path(sx, sy, gx, gy, is_terminator, allow_closed_doors, fx, fy, 1);
    if (len > 0) {
        if (out_nx) *out_nx = fx[0];
        if (out_ny) *out_ny = fy[0];
    }
    return len;
}
