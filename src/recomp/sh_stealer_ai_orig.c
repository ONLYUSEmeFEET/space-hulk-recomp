/*
 * sh_stealer_ai_orig.c – 1:1 C99 Lift of HULKW95.EXE Genestealer/Blip Spawning & AI (R3).
 */

#include "recomp/sh_stealer_ai_orig.h"

#include "recomp/sh_combat_orig.h"
#include "recomp/sh_hal_bridge.h"
#include "recomp/sh_nav_doors_orig.h"
#include "recomp/sh_terminator_orig.h"

#include <stdlib.h>
#include <string.h>

static ShTerminator *find_nearest_terminator(int32_t x, int32_t y, int32_t *out_dist) {
    ShTerminator *best = NULL;
    int32_t best_d = 0x7FFFFFFF;
    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        ShTerminator *t = &g_sh.Terminators[i];
        if ((t->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
        int32_t d = sh_dist_frac16(x, y, t->Cmn.X, t->Cmn.Y);
        if (d < best_d) {
            best_d = d;
            best = t;
        }
    }
    if (out_dist) *out_dist = best_d;
    return best;
}

static ShStealer *alloc_stealer_slot(void) {
    for (int i = 0; i < SH_MAX_STEALERS; ++i) {
        if ((g_sh.Stealers[i].Cmn.Flags & 0x80000000u) == 0) {
            memset(&g_sh.Stealers[i], 0, sizeof(ShStealer));
            return &g_sh.Stealers[i];
        }
    }
    return NULL;
}

/* Weighted EntryPoint selector (1:1 lift of 0x00411040 using obj_weight/term_weight/overall_weight) */
static int pick_entry_point(void) {
    int best_idx = -1;
    int best_score = -0x7FFFFFFF;

    for (int i = 0; i < SH_MAX_ENTRY_POINTS; ++i) {
        ShEntryPoint *ep = &g_sh.EntryPoints[i];
        if ((ep->HulkStd.Flags & 0x80000000u) == 0) continue;
        if (!ep->HulkStd.HulkPtr) continue;

        uint32_t *spawn_tile = sh_step_hulk_ptr(ep->HulkStd.HulkPtr, (int)(ep->HulkStd.Flags & 0xFFu));
        if ((*spawn_tile & 0x45u) != 0) continue; /* Blocked by wall, locked door, or existing stealer */

        int32_t term_dist = 0;
        (void)find_nearest_terminator(ep->HulkStd.X, ep->HulkStd.Y, &term_dist);

        /* Prefer entry points near Terminators but not right inside their LOS, weighted by .MIS weights */
        int score = ep->overall_weight * 4 + ep->term_weight * 2 + ep->obj_weight;
        int tile_d = term_dist >> 16;
        if (tile_d >= 3 && tile_d <= 14) score += 20 - tile_d;
        else if (tile_d < 3)             score -= 10;
        if ((*sh_grid2_from_grid1(spawn_tile) & 0x80000000u) != 0) score -= 25; /* Avoid spawning in direct sight */
        score += (int)(sh_rand_tag(4) & 0x0Fu);

        if (score > best_score) {
            best_score = score;
            best_idx = i;
        }
    }
    return best_idx;
}

/* 1:1 lift of SpawnStealers (0x00410740) */
int sh_orig_spawn_stealers(int count) {
    int spawned = 0;
    for (int k = 0; k < count; ++k) {
        if (g_sh.ActiveStealerCount >= SH_MAX_STEALERS) break;
        if (g_sh.SpawnMaxActive > 0 && g_sh.ActiveStealerCount >= g_sh.SpawnMaxActive) break;

        int ep_idx = pick_entry_point();
        if (ep_idx < 0) break;
        ShEntryPoint *ep = &g_sh.EntryPoints[ep_idx];

        uint32_t *spawn_tile = sh_step_hulk_ptr(ep->HulkStd.HulkPtr, (int)(ep->HulkStd.Flags & 0xFFu));
        int sx = 0, sy = 0;
        if (sh_ptr_to_tile_xy(spawn_tile, &sx, &sy) < 0) continue;

        /* Open red entry door (0x0400) if present on either side of spawn_tile */
        uint32_t *exit_tile = sh_step_hulk_ptr(spawn_tile, (int)(ep->HulkStd.Flags & 0xFFu));
        ShHulkDoor *edoor = sh_orig_find_door_between(ep->HulkStd.HulkPtr, spawn_tile);
        if (!edoor) edoor = sh_orig_find_door_between(spawn_tile, exit_tile);
        if (edoor && (edoor->Cmn.Flags & 0x3Fu) == 0) {
            if (sh_orig_can_open_door(edoor, 0x200000u, spawn_tile)) {
                sh_orig_open_door(edoor, 0x200000u);
            }
        }

        ShStealer *st = alloc_stealer_slot();
        if (!st) break;

        st->Cmn.Flags     = (ep->HulkStd.Flags & 0xFFu) | 0xC0060000u;
        st->Cmn.X         = (sx << 16) + 0x8000;
        st->Cmn.Y         = (sy << 16) + 0x8000;
        st->Cmn.HulkPtr   = spawn_tile;
        st->BlipSize      = 1 + (int)(sh_rand_tag(1) % 3u);
        st->AI_Energy     = 1;
        st->Aggression    = (int32_t)(((sh_rand_tag(1) & 0x1Fu) - 15) + g_sh.LightingScale);
        if (st->Aggression < 0) st->Aggression = 0;
        if (st->Aggression > 128) st->Aggression = 128;
        st->TargetNum     = -1;
        st->SpawnEntryIdx = ep_idx;
        st->AI_Terminator = find_nearest_terminator(st->Cmn.X, st->Cmn.Y, NULL);

        *spawn_tile |= 0x04u;
        g_sh.ActiveStealerCount++;
        g_sh.TotalStealersSpawned++;
        spawned++;
    }
    return spawned;
}

/* Corridor pathfinder for Genestealers (weighted against Terminator fire/Overwatch danger in Grid2) */
static int stealer_next_step(int sx, int sy, int gx, int gy, int aggression,
                             int *out_nx, int *out_ny) {
    int w = g_sh.HulkWidth;
    int h = g_sh.HulkHeight;
    if (sx == gx && sy == gy) return 0;
    if (w <= 0 || h <= 0 || w * h > SH_GRID_CELLS) return 0;

    static int16_t parent[SH_GRID_CELLS];
    static int16_t queue[SH_GRID_CELLS];
    int total = w * h;
    for (int i = 0; i < total; ++i) parent[i] = -2;

    int start = sy * w + sx;
    int goal  = gy * w + gx;
    int qh = 0, qt = 0;
    parent[start] = -1;
    queue[qt++] = (int16_t)start;

    static const int dxs[4] = { 0, 1, 0, -1 };
    static const int dys[4] = { -1, 0, 1, 0 };
    int found = 0;
    int best_fallback = -1;
    int best_fb_dist  = 0x7FFFFFFF;

    while (qh < qt) {
        int cur = queue[qh++];
        if (cur == goal) { found = 1; break; }
        int cx = cur % w;
        int cy = cur / w;
        int md = abs(cx - gx) + abs(cy - gy);
        if (cur != start && md < best_fb_dist) {
            best_fb_dist = md;
            best_fallback = cur;
        }

        for (int d = 0; d < 4; ++d) {
            int nx = cx + dxs[d];
            int ny = cy + dys[d];
            if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
            int nidx = ny * w + nx;
            if (parent[nidx] != -2) continue;

            uint32_t g1 = g_sh.Grid1[nidx];
            if (g1 & 0x01u) continue; /* Wall */
            if (g1 & 0x40u) continue; /* Locked bulkhead (0x200/0x500/0x600/0x800) */
            if (g1 & 0x200000u) continue; /* Active Heavy Flamer fire blocks path! */
            /* Cautious stealers try to avoid active firing lanes when not already adjacent */
            if (aggression < 48 && (g_sh.Grid2[nidx] & 0x10000000u) && md > 2) continue;

            parent[nidx] = (int16_t)cur;
            queue[qt++] = (int16_t)nidx;
        }
    }

    int target = found ? goal : best_fallback;
    if (target < 0) return 0;
    int cur = target;
    while (parent[cur] != -1 && parent[cur] != start) {
        cur = parent[cur];
    }
    *out_nx = cur % w;
    *out_ny = cur / w;
    return 1;
}

/* 1:1 lift of Handle_Single_Stealer (0x00411200) */
static void handle_single_stealer(ShStealer *st) {
    if ((st->Cmn.Flags & 0x80000000u) == 0) return;

    if (st->HitFlashTicks > 0) st->HitFlashTicks--;

    /* Dying animation (12 frames -> clear active bit) */
    if (st->Cmn.Flags & 0x00800000u) {
        st->FrameNum++;
        if (st->FrameNum > 12) {
            st->Cmn.Flags &= ~0x80000000u;
            if (g_sh.ActiveStealerCount > 0) g_sh.ActiveStealerCount--;
        }
        return;
    }

    /* Currently locked in Close Assault with a Terminator (0x00411200 AI_Flags & 0x80) */
    if (st->AI_Flags & 0x00000080u) {
        ShTerminator *tm = st->AI_Terminator;
        if (!tm || (tm->Cmn.Flags & 0x80800000u) != 0x80000000u || tm->StealerPtr != st) {
            st->AI_Flags &= ~0x00000080u;
            st->AI_Terminator = NULL;
        } else {
            uint32_t ang = sh_vec_to_angle8(tm->Cmn.X - st->Cmn.X, tm->Cmn.Y - st->Cmn.Y);
            sh_orig_turn_towards(&st->Cmn.Flags, ang, 16);
            st->FrameNum = (st->FrameNum + 1) & 7;
            return;
        }
    }

    /* Acquire nearest living Terminator */
    int32_t dist = 0;
    ShTerminator *target = find_nearest_terminator(st->Cmn.X, st->Cmn.Y, &dist);
    st->AI_Terminator = target;
    if (!target) return;

    /* Engage lethal Close Assault when within adjacent tile (<= 1.125 tiles = 0x12000) */
    if (dist <= 0x12800 && (target->Cmn.Flags & 0x00100000u) == 0) {
        sh_orig_enter_close_combat(target, st);
        return;
    }

    /* Ranged attack for Hybrids / Chaos Marines / Magus / Patriarch when in LOS */
    uint32_t species = (st->AI_Flags >> 16) & 0x0Fu;
    if (species >= 1u && dist < 0x00090000 && st->AttackCooldown == 0) {
        /* Hybrid/Chaos ranged fire */
        st->AttackCooldown = 45;
        if ((sh_rand_tag(0x22) % 100u) < 35u) {
            target->Attrition -= 24;
            target->HitFlashTicks = 6;
            if (target == g_sh.ActiveTermPtr) g_sh.ScreenShakeTimer = 5;
            if (target->Attrition <= 0) {
                sh_orig_kill_terminator(target, 0x200000u);
            }
        }
    }
    if (st->AttackCooldown > 0) st->AttackCooldown--;

    /* Step along corridor path toward target Terminator */
    int sx = st->Cmn.X >> 16;
    int sy = st->Cmn.Y >> 16;
    int gx = target->Cmn.X >> 16;
    int gy = target->Cmn.Y >> 16;

    if (st->PathCount == 0 || (st->Target.X == 0 && st->Target.Y == 0) ||
        sh_dist_frac16(st->Cmn.X, st->Cmn.Y, st->Target.X, st->Target.Y) < 0x2800) {
        int nx = sx, ny = sy;
        if (stealer_next_step(sx, sy, gx, gy, st->Aggression, &nx, &ny)) {
            st->Target.X = (nx << 16) + 0x8000;
            st->Target.Y = (ny << 16) + 0x8000;
            st->PathCount = 12;
        }
    } else {
        st->PathCount--;
    }

    /* Genestealers move noticeably faster than heavy Terminators (~1.4x Terminator stride) */
    int32_t speed = (species == 0u) ? 0x0B80 : 0x0800; /* Purestrain fast lunge vs Hybrid/Chaos */
    uint32_t want_ang = sh_vec_to_angle8(st->Target.X - st->Cmn.X, st->Target.Y - st->Cmn.Y);
    sh_orig_turn_towards(&st->Cmn.Flags, want_ang, 16);

    int ang_diff = (int)want_ang - (int)(st->Cmn.Flags & 0xFFu);
    if (ang_diff < 0) ang_diff = -ang_diff;
    if (ang_diff > 128) ang_diff = 256 - ang_diff;

    int32_t hit = 0;
    if (ang_diff < 32) {
        sh_orig_move_entity_collide(&st->Cmn, speed, 0x3800, 0, &hit);
    }

    /* Open or bash unlocked doors blocking Genestealer (open red entry hatches immediately!) */
    if (hit == 2) {
        uint32_t *ahead = sh_step_hulk_ptr(st->Cmn.HulkPtr, (int)(st->Cmn.Flags & 0xFFu));
        ShHulkDoor *d = sh_orig_find_door_between(st->Cmn.HulkPtr, ahead);
        if (d && !sh_orig_door_can_unit_pass(d, 0)) {
            int is_red_hatch = ((d->Cmn.Flags & 0x0F00u) == 0x0400u);
            if (is_red_hatch || (g_sh.GameTicks & 7u) == 0) {
                if (sh_orig_can_open_door(d, 0x200000u, st->Cmn.HulkPtr)) {
                    sh_orig_open_door(d, 0x200000u);
                }
            }
        }
    } else if (hit == 3 && dist <= 0x16000 && (target->Cmn.Flags & 0x00100000u) == 0) {
        /* Collided directly with Terminator -> initiate Close Assault! */
        sh_orig_enter_close_combat(target, st);
    }

    if ((g_sh.GameTicks & 1u) == 0) {
        st->FrameNum = (st->FrameNum + 1) & 7;
    }
}

/* 1:1 lift of Handle_EntryPoints_And_Stealers (0x00410600) + Handle_All_Stealers (0x00411180) */
void sh_orig_handle_stealers_and_spawns(void) {
    /* Exact spawn mode state machine from 0x00410600 */
    switch (g_sh.SpawnMode) {
        case 2: /* Maintain constant active cap */
            if (g_sh.ActiveStealerCount < g_sh.SpawnMaxActive) {
                (void)sh_orig_spawn_stealers(1);
            }
            break;
        case 3: /* Limited total reinforcements */
            if (g_sh.TotalStealersSpawned >= g_sh.StealerSpawnCap) break;
            if (g_sh.TotalStealersSpawned + g_sh.PendingSpawnBatch > g_sh.StealerSpawnCap) {
                g_sh.PendingSpawnBatch = g_sh.StealerSpawnCap - g_sh.TotalStealersSpawned;
            }
            /* fallthrough */
        case 1:
        case 4:
            if (g_sh.SpawnDelay > 0 && g_sh.SpawnTimer > g_sh.SpawnDelay) {
                int want = (g_sh.PendingSpawnBatch > 0) ? g_sh.PendingSpawnBatch : 1;
                int got = sh_orig_spawn_stealers(want);
                if (got == want) {
                    g_sh.SpawnTimer = 0;
                    g_sh.PendingSpawnBatch = (g_sh.SpawnBatchSize > 0) ? g_sh.SpawnBatchSize : 1;
                    g_sh.SpawnDelay -= g_sh.SpawnDecrement;
                    if (g_sh.SpawnDelay < 15) g_sh.SpawnDelay = 15;
                } else {
                    g_sh.SpawnTimer -= 10;
                    g_sh.PendingSpawnBatch = want - got;
                }
            }
            break;
        default:
            break;
    }

    /* Original increments SpawnTimer every 2nd tick (`if ((DAT_0047a994 & 1) == 0)`) */
    if ((g_sh.GameTicks & 1u) == 0) {
        g_sh.SpawnTimer++;
    }

    /* Update all active Stealers (0x00411180 -> 0x00411200) */
    for (int i = 0; i < SH_MAX_STEALERS; ++i) {
        if (g_sh.Stealers[i].Cmn.Flags & 0x80000000u) {
            handle_single_stealer(&g_sh.Stealers[i]);
        }
    }
}
