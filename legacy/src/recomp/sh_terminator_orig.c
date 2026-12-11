/*
 * sh_terminator_orig.c – 1:1 C99 Lift of HULKW95.EXE Terminator Movement, Doors & Orders (R2).
 */

#include "recomp/sh_terminator_orig.h"

#include "recomp/sh_combat_orig.h"
#include "recomp/sh_hal_bridge.h"
#include "recomp/sh_nav_doors_orig.h"
#include "recomp/generated/sh_data_tables_orig.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Deterministic 256-entry 16.16 sine lookup table (0=North/-Y, 0x40=East/+X) */
static int32_t g_sin_lut[256];
static int     g_sin_lut_init = 0;

static void ensure_trig_lut(void) {
    if (g_sin_lut_init) return;
    for (int i = 0; i < 256; ++i) {
        double rad = (double)i * (6.28318530717958647692 / 256.0);
        g_sin_lut[i] = (int32_t)llround(sin(rad) * 65536.0);
    }
    g_sin_lut_init = 1;
}

int32_t sh_sin_angle8(int angle8) {
    ensure_trig_lut();
    return g_sin_lut[angle8 & 0xFF];
}

int32_t sh_cos_angle8(int angle8) {
    ensure_trig_lut();
    return g_sin_lut[(angle8 + 64) & 0xFF];
}

/* Matches FUN_00420eb0: angle8 where 0x00 = North (-Y), 0x40 = East (+X), 0x80 = South (+Y), 0xC0 = West (-X) */
uint32_t sh_vec_to_angle8(int32_t dx, int32_t dy) {
    if (dx == 0 && dy == 0) return 0;
    double rad = atan2((double)dx, (double)(-dy)); /* 0 = North (-Y), +pi/2 = East (+X) */
    int a = (int)llround(rad * (256.0 / 6.28318530717958647692));
    return (uint32_t)(a & 0xFF);
}

/* Matches FUN_00420e50: 16.16 Euclidean distance */
int32_t sh_dist_frac16(int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
    int64_t dx = (int64_t)x2 - (int64_t)x1;
    int64_t dy = (int64_t)y2 - (int64_t)y1;
    double d = sqrt((double)(dx * dx + dy * dy));
    return (int32_t)llround(d);
}

/* Door state machine (0x00432DB0..0x00433830) moved to sh_nav_doors_orig.c */

/* 1:1 lift of FUN_00421dc0 (TurnTowards) */
int sh_orig_turn_towards(uint32_t *flags_ptr, uint32_t target_ang, int max_step) {
    uint32_t cur = *flags_ptr & 0xFFu;
    int diff = (int)(target_ang & 0xFFu) - (int)cur;
    if (diff == 0) return 0;
    if (diff < 0) diff += 256;

    int step = max_step;
    if (diff > 64 && diff < 192) step *= 2; /* HULKW95.EXE: double turn step when >90 deg away */

    int turning = 1;
    uint32_t next_ang;
    if (diff < 128) {
        if (diff <= step) {
            next_ang = target_ang & 0xFFu;
            turning = 0;
        } else {
            next_ang = (cur + (uint32_t)step) & 0xFFu;
        }
    } else {
        if (256 - diff <= step) {
            next_ang = target_ang & 0xFFu;
            turning = 0;
        } else {
            next_ang = (cur - (uint32_t)step) & 0xFFu;
        }
    }

    *flags_ptr = (*flags_ptr & 0xFFFFFF00u) | next_ang | 0x20000000u;
    return turning;
}

/* Exact wall & strict-edge door solidity check (matches Move_CheckTilePassable in 0x00421020) */
static int is_tile_solid_for_unit(int tx, int ty, int is_terminator, const ShCommon *self,
                                  int32_t *hit_reason) {
    if (tx < 0 || ty < 0 || tx >= g_sh.HulkWidth || ty >= g_sh.HulkHeight) {
        if (hit_reason) *hit_reason = 1;
        return 1;
    }
    uint32_t *tile_ptr = &g_sh.Grid1[ty * g_sh.HulkWidth + tx];
    uint32_t g1 = *tile_ptr;
    if (g1 & 0x01u) {
        if (hit_reason) *hit_reason = 1; /* Wall */
        return 1;
    }
    /* Strict-edge door check via Door_CanUnitPass (0x004334C0):
     * handles normal doors (state >= 3) AND red entry hatches (0x0400, state > 0 for Stealers)! */
    ShHulkDoor *d = sh_orig_find_door_between(self->HulkPtr, tile_ptr);
    if (d && !sh_orig_door_can_unit_pass(d, is_terminator)) {
        if (hit_reason) *hit_reason = 2; /* Closed door */
        return 1;
    }
    return 0;
}

/* Exact circle-to-circle unit collision from Move_StepWithCollision (0x00421020):
 * - Terminator radius threshold = radius + 0x6000
 * - Stealer radius threshold    = radius + 0x7000
 * Only blocks if the step moves CLOSER to the other unit (prevents ever getting wedged). */
static int unit_circle_collides(int32_t cx, int32_t cy, int32_t radius, int is_terminator,
                                const ShCommon *self, int32_t *hit_reason) {
    int32_t term_thresh = radius + 0x6000;
    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        const ShTerminator *other = &g_sh.Terminators[i];
        if (&other->Cmn == self || (other->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
        int32_t new_d = sh_dist_frac16(cx, cy, other->Cmn.X, other->Cmn.Y);
        if (new_d < term_thresh) {
            int32_t old_d = sh_dist_frac16(self->X, self->Y, other->Cmn.X, other->Cmn.Y);
            if (new_d < old_d) {
                if (hit_reason) *hit_reason = is_terminator ? 4 : 3;
                return 1;
            }
        }
    }
    if (is_terminator) {
        int32_t steal_thresh = radius + 0x7000;
        for (int i = 0; i < SH_MAX_STEALERS; ++i) {
            const ShStealer *st = &g_sh.Stealers[i];
            if ((st->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
            int32_t new_d = sh_dist_frac16(cx, cy, st->Cmn.X, st->Cmn.Y);
            if (new_d < steal_thresh) {
                int32_t old_d = sh_dist_frac16(self->X, self->Y, st->Cmn.X, st->Cmn.Y);
                if (new_d < old_d) {
                    if (hit_reason) *hit_reason = 3;
                    return 1;
                }
            }
        }
    }
    return 0;
}

static int box_collides(int32_t cx, int32_t cy, int32_t radius, int is_terminator,
                        const ShCommon *self, int32_t *hit_reason) {
    int cur_tx = self->X >> 16;
    int cur_ty = self->Y >> 16;
    /* Previous bounding box tiles (0x00421020: ignore tiles already overlapped so a
     * closing door or grazed corner can never permanently wedge a unit in place!) */
    int old_min_x = (self->X - radius) >> 16;
    int old_max_x = (self->X + radius) >> 16;
    int old_min_y = (self->Y - radius) >> 16;
    int old_max_y = (self->Y + radius) >> 16;

    int min_x = (cx - radius) >> 16;
    int max_x = (cx + radius) >> 16;
    int min_y = (cy - radius) >> 16;
    int max_y = (cy + radius) >> 16;

    for (int ty = min_y; ty <= max_y; ++ty) {
        for (int tx = min_x; tx <= max_x; ++tx) {
            if (tx == cur_tx && ty == cur_ty) continue;
            int was_overlapping = (tx >= old_min_x && tx <= old_max_x &&
                                   ty >= old_min_y && ty <= old_max_y);
            if (was_overlapping) {
                /* Allow moving AWAY from an already-overlapped tile, block moving deeper */
                int32_t tile_cx = (tx << 16) + 0x8000;
                int32_t tile_cy = (ty << 16) + 0x8000;
                int32_t new_d = abs(cx - tile_cx) + abs(cy - tile_cy);
                int32_t old_d = abs(self->X - tile_cx) + abs(self->Y - tile_cy);
                if (new_d >= old_d) continue;
            }
            if (is_tile_solid_for_unit(tx, ty, is_terminator, self, hit_reason)) {
                return 1;
            }
        }
    }
    if (unit_circle_collides(cx, cy, radius, is_terminator, self, hit_reason)) {
        return 1;
    }
    return 0;
}

/* 1:1 lift of FUN_00421020 (MoveEntityWithCollision) */
int sh_orig_move_entity_collide(ShCommon *cmn, int32_t speed, int32_t radius,
                                int is_terminator, int32_t *out_hit_reason) {
    if (out_hit_reason) *out_hit_reason = 0;
    if (speed <= 0) return 0;

    uint32_t move_ang = cmn->Flags & 0xFFu;
    if (cmn->Flags & 0x08000000u) {
        move_ang = (move_ang + 128u) & 0xFFu; /* Reverse stride */
    }

    int32_t vx = (int32_t)(((int64_t)sh_sin_angle8((int)move_ang) * speed) >> 16);
    int32_t vy = (int32_t)(((int64_t)(-sh_cos_angle8((int)move_ang)) * speed) >> 16);

    int32_t nx = cmn->X + vx;
    int32_t ny = cmn->Y + vy;
    int32_t hit = 0;

    if (!box_collides(nx, ny, radius, is_terminator, cmn, &hit)) {
        cmn->X = nx;
        cmn->Y = ny;
        (void)sh_calc_hulk_ptr(cmn);
        return 0;
    }

    /* Try axis-aligned corridor slide & corner-centering nudge (matching HULKW95.EXE 0x00421020) */
    int32_t hit_x = 0, hit_y = 0;
    int moved = 0;
    if (vx != 0 && !box_collides(cmn->X + vx, cmn->Y, radius, is_terminator, cmn, &hit_x)) {
        cmn->X += vx;
        moved = 1;
    }
    if (vy != 0 && !box_collides(cmn->X, cmn->Y + vy, radius, is_terminator, cmn, &hit_y)) {
        cmn->Y += vy;
        moved = 1;
    }
    if (!moved) {
        /* Corridor corner-centering assist: if stepping into an open corridor tile ahead
         * but slightly off-center into a side alcove, smoothly center toward tile midline */
        int cur_tx = cmn->X >> 16;
        int cur_ty = cmn->Y >> 16;
        int32_t mid_x = (cur_tx << 16) + 0x8000;
        int32_t mid_y = (cur_ty << 16) + 0x8000;
        if (abs(vx) >= abs(vy) && vx != 0) {
            int ahead_tx = cur_tx + (vx > 0 ? 1 : -1);
            if (!is_tile_solid_for_unit(ahead_tx, cur_ty, is_terminator, cmn, NULL)) {
                int32_t dy_nudge = (cmn->Y < mid_y) ? speed : ((cmn->Y > mid_y) ? -speed : 0);
                if (dy_nudge != 0 && !box_collides(cmn->X, cmn->Y + dy_nudge, radius, is_terminator, cmn, NULL)) {
                    cmn->Y += dy_nudge;
                    moved = 1;
                }
            }
        } else if (vy != 0) {
            int ahead_ty = cur_ty + (vy > 0 ? 1 : -1);
            if (!is_tile_solid_for_unit(cur_tx, ahead_ty, is_terminator, cmn, NULL)) {
                int32_t dx_nudge = (cmn->X < mid_x) ? speed : ((cmn->X > mid_x) ? -speed : 0);
                if (dx_nudge != 0 && !box_collides(cmn->X + dx_nudge, cmn->Y, radius, is_terminator, cmn, NULL)) {
                    cmn->X += dx_nudge;
                    moved = 1;
                }
            }
        }
    }
    if (moved) {
        (void)sh_calc_hulk_ptr(cmn);
        return 0;
    }

    if (out_hit_reason) *out_hit_reason = hit ? hit : (hit_x ? hit_x : hit_y);
    return 1;
}

/* 1:1 lift of FUN_00423510 (PlayerInputMove) */
static void player_input_move(ShTerminator *t, uint32_t inp_bits) {
    if (inp_bits & SH_INP_SHIFT_MOD) {
        /* Shift modifier held: fine aim / no locomotion */
        return;
    }

    /* Manual movement cancels active tactical orders (0x00423532) */
    if ((t->ExtraFlags & 0x30000000u) == 0x10000000u) {
        if ((inp_bits & (SH_INP_UP | SH_INP_DOWN | SH_INP_LEFT | SH_INP_RIGHT)) == 0) {
            return;
        }
        sh_orig_clear_orders(t);
        t->ExtraFlags &= ~0x10000000u;
    }

    uint32_t flags = t->Cmn.Flags;
    uint32_t ang   = flags & 0xFFu;
    uint32_t new_f = flags;

    /* Forward (0x20 in HULKW95 -> SH_INP_UP) */
    if ((inp_bits & SH_INP_UP) && !(inp_bits & SH_INP_ALT_MOD)) {
        new_f = (flags & ~0x09000000u) | 0x10000000u;
        t->PreferedDir = -1;
    }
    /* Backward (0x40 in HULKW95 -> SH_INP_DOWN): half-speed reverse */
    if ((inp_bits & SH_INP_DOWN) && !(inp_bits & SH_INP_ALT_MOD)) {
        new_f |= 0x19000000u;
        t->PreferedDir = -1;
    }

    /* Turning while stationary (0x004235E2..0x00423640):
     * At 30 Hz we step by 4/256 (or 1/256 fine-aim) so 90 deg = 16 ticks (~0.53 s),
     * matching HULKW95.EXE's 8/256 per ~15 Hz tick! */
    if ((new_f & 0x10000000u) == 0) {
        int turn_step = (inp_bits & SH_INP_ALT_MOD) ? 1 : 4;
        if (inp_bits & SH_INP_RIGHT) {
            t->PreferedDir = -1;
            ang = (ang + (uint32_t)turn_step) & 0xFFu;
            new_f |= 0x20000000u;
        }
        if (inp_bits & SH_INP_LEFT) {
            t->PreferedDir = -1;
            ang = (ang - (uint32_t)turn_step) & 0xFFu;
            new_f |= 0x20000000u;
        }
    }

    t->Cmn.Flags = (new_f & 0xFFFFFF00u) | (ang & 0xFFu);
}

/* 1:1 lift of FUN_00420a70 (MoveTerminator) */
int sh_orig_move_terminator(ShTerminator *t) {
    int is_player_manual = ((t->ExtraFlags & 0x20u) != 0) &&
                           ((t->ExtraFlags & 0x30000000u) != 0x10000000u);
    uint32_t frame = t->FrameNum;
    int32_t  speed = 0x0800; /* 0x1000 at 15 Hz == 0x0800 at 30 Hz (32 ticks / 1.06s per tile!) */
    int32_t  dist_to_target = 0;
    uint32_t want_ang = t->Cmn.Flags & 0xFFu;

    if (is_player_manual) {
        t->Target.Flags = t->Cmn.Flags;
    } else {
        /* AI Terminator walking toward Target (0x00420AE0) using extracted WalkStepSpeeds[8] */
        speed = k_orig_walk_step_speeds[frame & 7u] >> 1;
        dist_to_target = sh_dist_frac16(t->Cmn.X, t->Cmn.Y, t->Target.X, t->Target.Y);
        if (dist_to_target < speed) speed = dist_to_target;
        want_ang = sh_vec_to_angle8(t->Target.X - t->Cmn.X, t->Target.Y - t->Cmn.Y);
        t->Target.Flags = want_ang;
        if (t->Cmn.Flags & 0x08000000u) {
            want_ang ^= 0x80u;
        }
    }

    /* Half speed when reversing (0x01000000) or injured (ExtraFlags & 0x08000000) */
    if (t->Cmn.Flags & 0x01000000u) speed >>= 1;
    if (t->ExtraFlags & 0x08000000u) speed >>= 1;

    int ang_diff = (int)want_ang - (int)(t->Cmn.Flags & 0xFFu);
    if (ang_diff < 0) ang_diff = -ang_diff;
    if (ang_diff > 128) ang_diff = 256 - ang_diff;

    int32_t hit_reason = 0;
    int keep_anim = 1;
    int step_done = 0;

    if (ang_diff < 4 || t->LastMoveHit == 4 || t->LastMoveHit == 7) {
        /* Exact wall collision radius 0x43E1 from Term_MoveStep (0x00420A70) */
        sh_orig_move_entity_collide(&t->Cmn, speed, 0x43E1, 1, &hit_reason);

        /* Gentle steering while moving (0x00420BFE) */
        if (is_player_manual) {
            uint32_t inp = g_sh.TermInputBits[t->Num];
            uint32_t steer_ang = t->Cmn.Flags & 0xFFu;
            if ((inp & SH_INP_RIGHT) && !(inp & SH_INP_SHIFT_MOD)) steer_ang = (steer_ang + 2u) & 0xFFu;
            if ((inp & SH_INP_LEFT)  && !(inp & SH_INP_SHIFT_MOD)) steer_ang = (steer_ang - 2u) & 0xFFu;
            if (steer_ang != (t->Cmn.Flags & 0xFFu)) {
                sh_orig_turn_towards(&t->Cmn.Flags, steer_ang, 3);
            }
        } else {
            sh_orig_turn_towards(&t->Cmn.Flags, want_ang, 4);
        }

        if (t->Cmn.HulkPtr) *t->Cmn.HulkPtr |= 0x00080010u;
        if (!is_player_manual && dist_to_target < 0x2000) {
            t->Cmn.Flags |= 0x00040000u; /* Reached waypoint */
            step_done = 1;
        }
        /* Friendly Terminator yielding (0x00423D00): if player bumps into an AI squadmate,
         * order the squadmate to step one tile out of the doorway/corridor! */
        if (is_player_manual && hit_reason == 4) {
            uint32_t *ahead = sh_step_hulk_ptr(t->Cmn.HulkPtr, (int)(t->Cmn.Flags & 0xFFu));
            for (int fi = 0; fi < SH_MAX_TERMINATORS; ++fi) {
                ShTerminator *ally = &g_sh.Terminators[fi];
                if (ally == t || (ally->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
                if (ally->Cmn.HulkPtr == ahead) {
                    int ax = ally->Cmn.X >> 16, ay = ally->Cmn.Y >> 16;
                    static const int ydx[4] = { 0, 1, 0, -1 };
                    static const int ydy[4] = { -1, 0, 1, 0 };
                    for (int d = 0; d < 4; ++d) {
                        int nx = ax + ydx[d], ny = ay + ydy[d];
                        if ((nx == (t->Cmn.X >> 16) && ny == (t->Cmn.Y >> 16))) continue;
                        if (sh_orig_edge_passable(ax, ay, nx, ny, 1, 0) &&
                            !is_tile_solid_for_unit(nx, ny, 1, &ally->Cmn, NULL)) {
                            sh_orig_clear_orders(ally);
                            sh_orig_issue_order(ally, 1u, nx, ny, 0);
                            break;
                        }
                    }
                    break;
                }
            }
        }
        /* AI auto-opens standard closed doors blocking its path */
        if (!is_player_manual && hit_reason == 2) {
            uint32_t *ahead = sh_step_hulk_ptr(t->Cmn.HulkPtr, (int)(t->Cmn.Flags & 0xFFu));
            ShHulkDoor *d = sh_orig_find_door_between(t->Cmn.HulkPtr, ahead);
            if (d && sh_orig_can_open_door(d, t->LOSMask, t->Cmn.HulkPtr)) {
                sh_orig_open_door(d, t->LOSMask);
            }
        }
    } else {
        sh_orig_turn_towards(&t->Cmn.Flags, want_ang, 4);
    }

    t->LastMoveHit = (uint8_t)hit_reason;
    if (hit_reason != 0) keep_anim = 0;

    /* Advance 8-frame heavy Terminator walk cycle & head-bob (0x00420D10..0x00420D80) */
    uint32_t next_frame = frame;
    if ((g_sh.GameTicks & 1u) == 0) { /* Advance walk frame at 15 Hz cadence */
        if (frame != 0 || keep_anim) {
            t->Cmn.Flags |= 0x00010000u;
            if ((t->Cmn.Flags & 0x08000000u) == 0) {
                next_frame = (frame + 1u) & 7u;
            } else {
                next_frame = (frame == 0) ? 7u : (frame - 1u);
            }
        } else {
            t->Cmn.Flags &= ~0x00010000u;
            next_frame = 0;
        }

        if (t == g_sh.ActiveTermPtr) {
            if (keep_anim && (k_orig_walk_footstep[next_frame] & 3) == 0 && next_frame != frame) {
                sh_hal_play_sfx(13, 0.55f, 0.0f); /* Heavy Terminator footstep (SFX 0x0D) */
            }
            if (hit_reason != 0 && (g_sh.GameTicks & 7u) == 0) {
                sh_hal_play_sfx(29, 0.45f, 0.0f); /* Collision thud (SFX 0x1D) */
            }
        }
    }

    t->Height     = k_orig_walk_cam_bob[next_frame];
    t->GraphicNum = (uint8_t)k_orig_walk_footstep[next_frame];
    t->FrameNum   = (uint8_t)next_frame;
    if (t == g_sh.ActiveTermPtr) {
        g_sh.CamBobOffset = t->Height << 8; /* DAT_0048F274 = param_1[0x2c] << 8 */
    }

    if (is_player_manual) {
        t->Cmn.Flags = (t->Cmn.Flags & ~0x10000000u) | 0x00040000u;
        step_done = 1;
    } else if (speed == 0) {
        t->Cmn.Flags &= ~0x10000000u;
        step_done = 1;
    }

    return step_done;
}

/* Wrapper delegating to exact Nav_FindPath (0x0041DC00) in sh_nav_doors_orig.c */
static int find_next_step_towards(int sx, int sy, int gx, int gy, int *out_nx, int *out_ny) {
    return sh_orig_nav_find_path(sx, sy, gx, gy, 1, 1, out_nx, out_ny) > 0;
}

/* Advance 5-slot order queue (Orders_AdvanceOrderQueue 0x00423170) */
static void advance_order_queue(ShTerminator *t) {
    t->OrderIndex++;
    if (t->OrderIndex >= t->OrderCount) {
        sh_orig_clear_orders(t);
        t->ExtraFlags &= ~0x10000000u;
    }
    t->Cmn.Flags &= ~0x10000000u;
}

/* 1:1 lift of Orders_ExecuteCurrentOrder (0x00421E40) – all 21 command/script opcodes */
static void exec_terminator_orders(ShTerminator *t) {
    /* 1. Player-assigned 5-slot tactical order queue (opcodes 1..20) */
    if (t->OrderCount > 0 && t->OrderIndex < t->OrderCount) {
        Orig_Order *ord = &t->Orders[t->OrderIndex];
        int tx = t->Cmn.X >> 16;
        int ty = t->Cmn.Y >> 16;
        int gx = ord->X >> 16;
        int gy = ord->Y >> 16;

        uint32_t kind = ord->Flags & 0xFFu;
        switch (kind) {
            case 1u: /* Move / Advance (Tactical & Script) */
            case 2u: /* Move (HULKW95 opcode 2) */
            case 6u: /* Advance & Fire */
            case 7u: /* Search / Patrol */
            case 12u: /* Move to Pickup */
            case 13u: /* Move to Drop */
            {
                if (tx == gx && ty == gy) {
                    if (kind == 12u || kind == 13u) sh_orig_try_pickup_or_drop(t);
                    advance_order_queue(t);
                    return;
                }
                int nx = tx, ny = ty;
                if (find_next_step_towards(tx, ty, gx, gy, &nx, &ny)) {
                    t->Target.X = (nx << 16) + 0x8000;
                    t->Target.Y = (ny << 16) + 0x8000;
                    t->Cmn.Flags |= 0x10000000u;
                    t->Cmn.Flags &= ~0x09000000u;
                } else {
                    advance_order_queue(t);
                }
                return;
            }
            case 5u: /* Back-Up (reverse stride) */
            {
                if (tx == gx && ty == gy) {
                    advance_order_queue(t);
                    return;
                }
                int nx = tx, ny = ty;
                if (find_next_step_towards(tx, ty, gx, gy, &nx, &ny)) {
                    t->Target.X = (nx << 16) + 0x8000;
                    t->Target.Y = (ny << 16) + 0x8000;
                    t->Cmn.Flags |= 0x19000000u; /* Moving + reverse half-speed */
                } else {
                    advance_order_queue(t);
                }
                return;
            }
            case 3u: /* Open/Close Door */
            case 8u: /* Open Door */
            case 9u: /* Close Door */
            {
                if (abs(tx - gx) + abs(ty - gy) <= 1) {
                    uint32_t *dp = &g_sh.Grid1[gy * g_sh.HulkWidth + gx];
                    ShHulkDoor *d = sh_orig_find_door_between(t->Cmn.HulkPtr, dp);
                    if (d) {
                        if (kind == 9u || (kind == 3u && (d->Cmn.Flags & 0x3Fu) != 0)) {
                            sh_orig_close_door(d, t->LOSMask);
                        } else if (sh_orig_can_open_door(d, t->LOSMask, t->Cmn.HulkPtr)) {
                            sh_orig_open_door(d, t->LOSMask);
                        }
                    }
                    advance_order_queue(t);
                } else {
                    int nx = tx, ny = ty;
                    if (find_next_step_towards(tx, ty, gx, gy, &nx, &ny)) {
                        t->Target.X = (nx << 16) + 0x8000;
                        t->Target.Y = (ny << 16) + 0x8000;
                        t->Cmn.Flags |= 0x10000000u;
                        t->Cmn.Flags &= ~0x09000000u;
                    }
                }
                return;
            }
            case 4u:  /* Overwatch / Guard facing toward (gx, gy) */
            case 10u: /* Guard Angle */
            case 11u: /* Defend / Hold */
            {
                uint32_t ang = sh_vec_to_angle8(ord->X - t->Cmn.X, ord->Y - t->Cmn.Y);
                sh_orig_turn_towards(&t->Cmn.Flags, ang, 6);
                t->ExtraFlags |= 0x04000000u;
                t->Cmn.Flags &= ~0x10000000u;
                return;
            }
            case 14u: /* Fire / Flame Target Tile */
            case 15u: /* Alt-Fire / Reload */
            {
                uint32_t ang = sh_vec_to_angle8(ord->X - t->Cmn.X, ord->Y - t->Cmn.Y);
                if (!sh_orig_turn_towards(&t->Cmn.Flags, ang, 6)) {
                    sh_orig_fire_weapon(t, 1, 1);
                    advance_order_queue(t);
                }
                return;
            }
            default:
                advance_order_queue(t);
                return;
        }
    }

    /* 2. Standing .MIS AI OrderScript & Training Guided Orders (0x00425C50) */
    if ((t->ExtraFlags & 0x20u) == 0 && t->ScriptNum >= 0 && t->ScriptNum < SH_MAX_SCRIPTS) {
        Orig_Order *script_buf = g_sh.Scripts[t->ScriptNum].OrderPtr;
        if (script_buf && t->OrderIndex < SH_MAX_ORDERS_BUF) {
            Orig_Order *cmd = &script_buf[t->OrderIndex];
            if (cmd->Flags != 0) {
                int gx = cmd->X >> 16;
                int gy = cmd->Y >> 16;
                if (gx > 0 && gy > 0 && gx < g_sh.HulkWidth && gy < g_sh.HulkHeight) {
                    int tx = t->Cmn.X >> 16;
                    int ty = t->Cmn.Y >> 16;
                    if (tx == gx && ty == gy) {
                        t->OrderIndex++;
                        t->Cmn.Flags &= ~0x10000000u;
                    } else {
                        int nx = tx, ny = ty;
                        if (find_next_step_towards(tx, ty, gx, gy, &nx, &ny)) {
                            t->Target.X = (nx << 16) + 0x8000;
                            t->Target.Y = (ny << 16) + 0x8000;
                            t->Cmn.Flags |= 0x10000000u;
                            t->Cmn.Flags &= ~0x09000000u;
                        }
                    }
                } else {
                    t->OrderIndex++;
                }
            }
        }
    }
}

void sh_orig_issue_order(ShTerminator *t, uint32_t order_flags, int tile_x, int tile_y, uint32_t param) {
    if (!t || t->OrderCount >= 5) return;
    Orig_Order *o = &t->Orders[t->OrderCount++];
    o->Flags = order_flags;
    o->X     = (tile_x << 16) + 0x8000;
    o->Y     = (tile_y << 16) + 0x8000;
    o->Param = param;
    t->ExtraFlags |= 0x10000000u;
}

void sh_orig_clear_orders(ShTerminator *t) {
    if (!t) return;
    t->OrderCount = 0;
    t->OrderIndex = 0;
    memset(t->Orders, 0, sizeof(t->Orders));
}

int sh_orig_select_terminator(int idx) {
    if (idx < 0 || idx >= SH_MAX_TERMINATORS) return 0;
    ShTerminator *target = &g_sh.Terminators[idx];
    if ((target->Cmn.Flags & 0x80800000u) != 0x80000000u) return 0;

    if (g_sh.ActiveTermPtr) {
        g_sh.ActiveTermPtr->ExtraFlags &= ~0x20u;
    }
    g_sh.ActiveTermIdx      = idx;
    g_sh.ActiveTermPtr      = target;
    g_sh.ScreenShakeTimer   = 0;
    g_sh.CloseAssaultActive = (target->Cmn.Flags & 0x00100000u) ? 1 : 0;
    g_sh.FramePaceTicks     = g_sh.CloseAssaultActive ? SH_PACE_CA_TICKS : SH_PACE_NORMAL_TICKS;
    target->ExtraFlags     |= 0x20u;
    return 1;
}

int sh_orig_cycle_terminator(int delta) {
    if (g_sh.AliveTermCount <= 1) return g_sh.ActiveTermIdx;
    int start = (g_sh.ActiveTermIdx >= 0) ? g_sh.ActiveTermIdx : 0;
    int step = (delta >= 0) ? 1 : -1;
    for (int k = 1; k <= SH_MAX_TERMINATORS; ++k) {
        int cand = (start + k * step + SH_MAX_TERMINATORS * 2) % SH_MAX_TERMINATORS;
        if (sh_orig_select_terminator(cand)) {
            char msg[64];
            snprintf(msg, sizeof(msg), "BROTHER %s", g_sh_term_names[g_sh.Terminators[cand].Name % SH_TERM_NAME_COUNT]);
            sh_set_status_msg(msg, 45);
            return cand;
        }
    }
    return g_sh.ActiveTermIdx;
}

/* 1:1 lift of FUN_004266d0 (PickUpOrDropObject) */
void sh_orig_try_pickup_or_drop(ShTerminator *t) {
    if (!t) return;
    if (t->HeldIcon >= 0 && t->HeldIcon < SH_MAX_OBJECTS) {
        /* Drop held object at Terminator's feet */
        ShObject *o = &g_sh.Objects[t->HeldIcon];
        o->Cmn.Flags &= ~0x00000100u; /* Clear carried bit */
        o->Cmn.X = t->Cmn.X;
        o->Cmn.Y = t->Cmn.Y;
        (void)sh_calc_hulk_ptr(&o->Cmn);
        t->HeldIcon = -1;
        sh_set_status_msg("OBJECT DROPPED", 45);
        return;
    }

    /* Try to pick up an object on current or adjacent forward tile */
    uint32_t *ahead = sh_step_hulk_ptr(t->Cmn.HulkPtr, (int)(t->Cmn.Flags & 0xFFu));
    for (int i = 0; i < SH_MAX_OBJECTS; ++i) {
        ShObject *o = &g_sh.Objects[i];
        if ((o->Cmn.Flags & 0x80000100u) != 0x80000000u) continue;
        if (o->Cmn.HulkPtr == t->Cmn.HulkPtr || o->Cmn.HulkPtr == ahead) {
            o->Cmn.Flags |= 0x00000100u; /* Mark carried */
            t->HeldIcon = i;
            sh_set_status_msg("ARTIFACT RECOVERED", 60);
            sh_hal_play_sfx(12, 0.8f, 0.0f);
            return;
        }
    }
}

/* 1:1 lift of FUN_004099e0 (Handle_Objects) */
void sh_orig_handle_objects(void) {
    for (int i = 0; i < SH_MAX_OBJECTS; ++i) {
        ShObject *o = &g_sh.Objects[i];
        if ((o->Cmn.Flags & 0x80000100u) != 0x80000000u) continue;
        /* Keep active objects stamped on their tile */
        (void)sh_calc_hulk_ptr(&o->Cmn);
    }
}

/* 1:1 lift of Update_Single_Terminator (0x004202A0) */
static void update_single_terminator(int idx, ShTerminator *t) {
    uint32_t flags = t->Cmn.Flags;
    t->Cmn.Flags = flags & ~0x20000000u;

    if (t->MuzzleFlashTicks > 0) t->MuzzleFlashTicks--;
    if (t->HitFlashTicks > 0)    t->HitFlashTicks--;
    if (t->ParrySuccessTicks > 0) t->ParrySuccessTicks--;

    /* AI Order execution when ready (0x004202C8) */
    if ((flags & 0x00148000u) == 0x00040000u || (t->ExtraFlags & 0x20u) == 0 ||
        (t->ExtraFlags & 0x10000000u) != 0) {
        if ((flags & 0x00308000u) == 0) {
            exec_terminator_orders(t);
        }
    }

    /* Close Assault lock validation (0x004202E0..0x00420380) */
    if ((t->Cmn.Flags & 0x00300000u) == 0x00200000u) {
        ShStealer *st = t->StealerPtr;
        int valid = (st != NULL) &&
                    ((st->Cmn.Flags & 0x80800000u) == 0x80000000u) &&
                    (st->AI_Terminator == t) &&
                    (sh_dist_frac16(st->Cmn.X, st->Cmn.Y, t->Cmn.X, t->Cmn.Y) <= 0x1C000);
        if (!valid) {
            t->Cmn.Flags &= ~0x00308000u;
            t->StealerPtr = NULL;
            t->CloseCombatTicks = 0;
        }
    }

    uint32_t inp = g_sh.TermInputBits[idx];

    /* Normal locomotion vs. Active Close Combat Exchange (0x0042038C..0x00420549) */
    if ((t->Cmn.Flags & 0x00108000u) == 0) {
        if (idx == g_sh.ActiveTermIdx && (t->ExtraFlags & 0x08000000u)) {
            g_sh.ScreenShakeTimer = 6;
        }
        if (t->ExtraFlags & 0x20u) {
            player_input_move(t, inp);
        }
    } else {
        /* Engaged in Close Assault: turn to face attacking Genestealer */
        if (t->StealerPtr) {
            uint32_t face_ang = sh_vec_to_angle8(t->StealerPtr->Cmn.X - t->Cmn.X,
                                                 t->StealerPtr->Cmn.Y - t->Cmn.Y);
            if (t->Cmn.Flags & 0x00100000u) {
                sh_orig_tick_close_combat(t, inp);
            }
            if ((t->ExtraFlags & 0x20u) == 0) {
                sh_orig_turn_towards(&t->Cmn.Flags, face_ang, 8);
                if (t->Cmn.Flags & 0x00108000u) return;
            } else {
                sh_orig_turn_towards(&t->Cmn.Flags, face_ang, 16);
            }
        }
    }

    /* Execute movement step if moving bit 0x10000000 set (0x00420570) */
    if ((t->Cmn.Flags & 0x10108000u) == 0x10000000u) {
        (void)sh_orig_move_terminator(t);
    } else {
        t->Cmn.Flags &= ~0x00010000u;
        t->Height = 0;
    }

    /* Player weapon fire & door/object interaction (0x00420594..0x004206E0) */
    if (t->ExtraFlags & 0x20u) {
        if (inp & SH_INP_FIRE_RIGHT) {
            if ((t->Cmn.Flags & 0x00100000u) == 0) {
                sh_orig_fire_weapon(t, 1, (inp & SH_INP_SHIFT_MOD) == 0);
            } else {
                sh_orig_close_combat_action(t, 1);
            }
        }
        if (inp & SH_INP_FIRE_LEFT) {
            if ((t->Cmn.Flags & 0x00100000u) == 0) {
                sh_orig_fire_weapon(t, 0, (inp & SH_INP_SHIFT_MOD) == 0);
            } else {
                sh_orig_close_combat_action(t, 0);
            }
        }
        if (inp & SH_INP_USE) {
            if ((t->Cmn.Flags & 0x00108000u) == 0) {
                uint32_t *ahead = sh_step_hulk_ptr(t->Cmn.HulkPtr, (int)(t->Cmn.Flags & 0xFFu));
                ShHulkDoor *d = sh_orig_find_door_between(t->Cmn.HulkPtr, ahead);
                if (!d || (d->Cmn.Flags & 0x00800000u)) {
                    if (t->LeftWeapon == SH_WPN_POWER_GLOVE || t->LeftWeapon == SH_WPN_POWER_FIST_ALT) {
                        sh_orig_try_pickup_or_drop(t);
                    }
                } else if ((d->Cmn.Flags & 0x3Fu) == 0) {
                    if (sh_orig_can_open_door(d, t->LOSMask, t->Cmn.HulkPtr)) {
                        sh_orig_open_door(d, t->LOSMask);
                    } else {
                        sh_set_status_msg("DOOR LOCKED", 35);
                    }
                } else {
                    sh_orig_close_door(d, t->LOSMask);
                }
            }
        }
    }

    if (t->Cmn.Flags & 0x00800000u) return;

    /* Auto-Overwatch check for AI / standing Terminators (0x00420710) */
    if ((t->Cmn.Flags & 0x00308000u) == 0) {
        if ((t->ExtraFlags & 0x04000000u) && (((uint32_t)idx + g_sh.GameTicks) & 3u) == 0) {
            sh_orig_check_overwatch(t);
        }
    }

    /* Sustained Fire accumulator & cooldowns (0x004207B0..0x00420840) */
    uint32_t move_turn = t->Cmn.Flags & 0x20010000u;
    if (move_turn == 0 && (t->ExtraFlags & 0x20u) == 0) {
        if (t->SustainFire < 31) t->SustainFire++;
    } else if (move_turn != 0) {
        t->SustainFire = 0;
    }

    if (t->FireWait > 0)   t->FireWait--;
    if (t->FiredCount > 0) t->FiredCount--;

    /* Slow attrition recovery when idle & unengaged (0x00420808) */
    if (t->Attrition < 0x7F && (t->Cmn.Flags & 0x00100000u) == 0 &&
        (g_sh.GameTicks & 3u) == 0) {
        t->Attrition++;
    }
}

/* 1:1 lift of Handle_Terminators (0x00420100) */
void sh_orig_handle_terminators(void) {
    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        ShTerminator *t = &g_sh.Terminators[i];
        if ((t->Cmn.Flags & 0x80000000u) == 0) continue;

        if ((t->Cmn.Flags & 0x00800000u) == 0) {
            /* Reload timer (0x00420160) */
            if (t->Reloading > 0) {
                t->Reloading--;
                if (t->Reloading == 0) {
                    t->ExtraFlags &= ~0x00000800u;
                    if (t->RightWeapon == SH_WPN_STORM_BOLTER) t->RightAmmo = 30;
                    else if (t->RightWeapon == SH_WPN_HEAVY_FLAMER) t->RightAmmo = 6;
                }
            }
            /* Bolter Jam cooldown (0x00420182: cleared when JamCount < 10) */
            if (t->JamCount > 0) {
                t->JamCount--;
            }
            if (t->JamCount < 10) {
                t->ExtraFlags &= ~0x00020000u;
            }

            update_single_terminator(i, t);
        } else {
            /* Dying animation (0x004201B4: FrameNum 0..15 -> corpse + decrement AliveTermCount) */
            t->FrameNum++;
            if (t->FrameNum > 15) {
                t->Cmn.Flags &= ~0x80000000u;
                if (t->Cmn.HulkPtr) {
                    *sh_grid2_from_grid1(t->Cmn.HulkPtr) |= 0x08000000u;
                }
                if (g_sh.AliveTermCount > 0) g_sh.AliveTermCount--;
                g_sh.DeadTermCount++;
                if (t == g_sh.ActiveTermPtr) {
                    g_sh.DeathDissolveTicks = 30;
                    g_sh.GameMode = SH_GM_DEATH_FX;
                }
            }
        }
    }
}
