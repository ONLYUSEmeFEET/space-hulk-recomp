/*
 * sh_combat_orig.c – 1:1 C99 Lift of HULKW95.EXE Weapons, Flames, Objectives & Lethal Close Combat.
 */

#include "recomp/sh_combat_orig.h"

#include "recomp/sh_hal_bridge.h"
#include "recomp/sh_sprites_orig.h"
#include "recomp/sh_terminator_orig.h"
#include "recomp/sh_voice_audio_orig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Exact weapon properties extracted from HULKW95.EXE VA 0x0045C7A8 (stride 0x18 B) */
typedef struct ShOrigWeaponDef {
    uint32_t flags;       /* +0x00: bit 0=melee, bit 1=ranged, bit 4=sustain bonus, bit 7=explode on jam */
    uint8_t  jam_add;     /* +0x11: added to Terminator.JamCount per shot */
    uint8_t  ammo_cost;   /* +0x13: ammo consumed per shot (0 = Storm Bolter unlimited) */
    uint8_t  sfx_id;      /* +0x14: HULKFX.FRM SFX index */
    uint8_t  fire_wait;   /* +0x17: cooldown ticks */
    uint8_t  cc_base;     /* From 0x0045C928 Close Combat base win chance out of 128 */
} ShOrigWeaponDef;

static const ShOrigWeaponDef k_weapons[10] = {
    /* 0: Power Glove     */ { 0x0001u, 0, 0, 18,  6, 0x27 },
    /* 1: Storm Bolter    */ { 0x0236u, 3, 0,  0,  3, 0x27 },
    /* 2: Assault Cannon  */ { 0x02F6u, 4, 1,  1,  5, 0x27 },
    /* 3: Power Sword     */ { 0x0001u, 0, 0, 18,  6, 0x47 },
    /* 4: Thunder Hammer  */ { 0x0001u, 0, 0, 18,  8, 0x5F },
    /* 5: Storm Shield    */ { 0x0001u, 0, 0, 18,  6, 0x47 },
    /* 6: Chain Fist      */ { 0x0001u, 0, 0, 18,  8, 0x71 },
    /* 7: Lightning Claw  */ { 0x0001u, 0, 0, 18,  6, 0x6F },
    /* 8: Heavy Flamer    */ { 0x0022u, 0, 1,  3, 15, 0x27 },
    /* 9: Power Fist Alt  */ { 0x0001u, 0, 0, 18,  6, 0x27 }
};

int sh_orig_get_weapon_jam_add(int weapon_id) {
    if (weapon_id < 0 || weapon_id >= 10) return 0;
    return k_weapons[weapon_id].jam_add;
}

int sh_orig_get_weapon_cc_base(int weapon_id) {
    if (weapon_id < 0 || weapon_id >= 10) return 0x27;
    return k_weapons[weapon_id].cc_base;
}

/* Line-of-sight raycast from (x,y) along angle8, returning closest live Stealer hit (<= max_dist) */
static ShStealer *raycast_stealer(int32_t ox, int32_t oy, uint32_t ang8, int32_t max_tiles,
                                  int32_t *out_hit_x, int32_t *out_hit_y) {
    int32_t dx = sh_sin_angle8((int)ang8);
    int32_t dy = -sh_cos_angle8((int)ang8);
    int32_t step = 0x4000; /* 0.25 tile steps */
    int32_t max_steps = max_tiles * 4;
    int32_t cx = ox;
    int32_t cy = oy;

    for (int s = 1; s <= max_steps; ++s) {
        cx += (int32_t)(((int64_t)dx * step) >> 16);
        cy += (int32_t)(((int64_t)dy * step) >> 16);
        int tx = cx >> 16;
        int ty = cy >> 16;
        if (tx < 0 || ty < 0 || tx >= g_sh.HulkWidth || ty >= g_sh.HulkHeight) break;
        uint32_t g1 = g_sh.Grid1[ty * g_sh.HulkWidth + tx];
        if (g1 & 0x01u) break; /* Wall */
        if (g1 & 0x08u) {
            /* Check if closed door blocks shot */
            uint32_t *tp = &g_sh.Grid1[ty * g_sh.HulkWidth + tx];
            ShHulkDoor *d = sh_orig_find_door_between(tp, tp);
            if (d && (d->Cmn.Flags & 0x3Fu) != 3u) break;
        }

        /* Check live Stealers near (cx, cy) */
        for (int i = 0; i < SH_MAX_STEALERS; ++i) {
            ShStealer *st = &g_sh.Stealers[i];
            if ((st->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
            int32_t ddx = st->Cmn.X - cx;
            int32_t ddy = st->Cmn.Y - cy;
            if (ddx < 0) ddx = -ddx;
            if (ddy < 0) ddy = -ddy;
            if (ddx < 0x6000 && ddy < 0x6000) {
                if (out_hit_x) *out_hit_x = cx;
                if (out_hit_y) *out_hit_y = cy;
                return st;
            }
        }
    }
    if (out_hit_x) *out_hit_x = cx;
    if (out_hit_y) *out_hit_y = cy;
    return NULL;
}

/* 1:1 lift of Proj_Spawn (0x0040DD90): spawns a 3D bolt tracer (ART/BULLET.CEL) or explosion (OTHR_EX.CCB) */
static void proj_spawn_3d(int32_t x, int32_t y, int32_t height, uint32_t ang8,
                          uint32_t owner_idx, uint8_t proj_type, int32_t speed) {
    int slot_idx = -1;
    for (int i = 0; i < SH_MAX_FLAMES; ++i) {
        if ((g_sh.Flames[i].Cmn.Flags & 0x80000000u) == 0) {
            slot_idx = i;
            break;
        }
    }
    if (slot_idx < 0) slot_idx = 0;
    ShFlame *f = &g_sh.Flames[slot_idx];
    memset(f, 0, sizeof(*f));
    f->Cmn.Flags = 0x80000000u | (ang8 & 0xFFu);
    f->Cmn.X     = x;
    f->Cmn.Y     = y;
    (void)sh_calc_hulk_ptr(&f->Cmn);
    f->OwnerIdx  = owner_idx;
    f->Duration  = (proj_type == 1u) ? 18u : 0u;
    f->FadeCount = 6u;
    if (proj_type == 2u) {
        f->Cmn.Flags |= 0x00800000u;
    }
    g_sh.ProjType[slot_idx] = proj_type;
    g_sh.ProjH[slot_idx]    = height;
    g_sh.ProjVX[slot_idx]   = (int32_t)(((int64_t)sh_sin_angle8((int)ang8) * speed) >> 16);
    g_sh.ProjVY[slot_idx]   = (int32_t)(((int64_t)(-sh_cos_angle8((int)ang8)) * speed) >> 16);
}

static void spawn_ballistic_tracers(ShTerminator *t, int wpn, uint32_t aim_ang, int32_t hit_x, int32_t hit_y, int had_hit) {
    int bolts = (wpn == SH_WPN_ASSAULT_CANNON) ? 3 : 1;
    for (int b = 0; b < bolts; ++b) {
        int spread = (b == 0) ? 0 : ((b == 1) ? -3 : 3);
        uint32_t bang = (aim_ang + (uint32_t)spread) & 0xFFu;
        int32_t mx = t->Cmn.X + (int32_t)(((int64_t)sh_sin_angle8((int)bang) * 0x7000) >> 16);
        int32_t my = t->Cmn.Y + (int32_t)(((int64_t)(-sh_cos_angle8((int)bang)) * 0x7000) >> 16);
        proj_spawn_3d(mx, my, 0x800000, bang, t->Num, 1u, 0xD000);
    }
    if (had_hit) {
        proj_spawn_3d(hit_x, hit_y, 0x700000, aim_ang, t->Num, 2u, 0);
    }
}

/* 1:1 lift of FUN_0040d350 (FireWeapon) with exact HULKW95.EXE JamCount & Overheat rules */
int sh_orig_fire_weapon(ShTerminator *t, int right_hand, int primary_mode) {
    (void)primary_mode;
    if (!t || (t->Cmn.Flags & 0x80800000u) != 0x80000000u) return 0;
    if (t->Reloading != 0 || t->FireWait != 0) return 0;

    int wpn = right_hand ? t->RightWeapon : t->LeftWeapon;
    if (wpn < 0 || wpn >= 10) return 0;
    const ShOrigWeaponDef *wd = &k_weapons[wpn];
    if ((wd->flags & 0x02u) == 0) return 0; /* Melee-only weapon */

    int is_player = (t->ExtraFlags & 0x20u) != 0;
    int32_t max_jam   = is_player ? g_sh.DiffThresholdA : 25; /* 0x19 */
    int32_t jam_trig  = is_player ? g_sh.DiffThresholdB : 20; /* 0x14 */
    int32_t unjam_lim = is_player ? g_sh.DiffThresholdC : 10; /* 0x0A */
    if (max_jam <= 0)   max_jam   = 25;
    if (jam_trig <= 0)  jam_trig  = 20;
    if (unjam_lim <= 0) unjam_lim = 10;

    int32_t *ammo_ptr   = right_hand ? &t->RightAmmo   : &t->LeftAmmo;
    int32_t *reload_ptr = right_hand ? &t->RightReLoads : &t->LeftReLoads;

    t->FireWait = wd->fire_wait;

    /* Out of ammo check (0x0040D438) */
    if ((g_sh.CheatFlags & SH_CHEAT_INF_AMMO) == 0 && wd->ammo_cost != 0 && *ammo_ptr < 1) {
        if (*reload_ptr > 0) {
            (*reload_ptr)--;
            t->Reloading = 30;
            t->ExtraFlags |= 0x00000800u;
            if (t == g_sh.ActiveTermPtr) {
                sh_set_status_msg("RELOADING...", 30);
                sh_orig_voice_queue(SH_VOICE_RELOADING, t->Num, 4);
            }
        } else if (t == g_sh.ActiveTermPtr) {
            sh_hal_play_sfx(26, 0.7f, 0.0f); /* Empty click SFX 0x1A */
            sh_set_status_msg("OUT OF AMMO", 30);
            sh_orig_voice_queue(SH_VOICE_RELOADING, t->Num, 4);
        }
        return 0;
    }

    /* Exact HULKW95.EXE Bolter Jam & Assault Cannon Overheat-Explode logic (0x0040D470..0x0040D550) */
    if ((g_sh.CheatFlags & SH_CHEAT_INF_AMMO) == 0 && wd->jam_add != 0) {
        if (t->ExtraFlags & 0x00020000u) {
            if (t->JamCount < max_jam) {
                t->JamCount += wd->jam_add;
            }
            if (t->JamCount > unjam_lim) {
                if ((wd->flags & 0x80u) == 0) {
                    /* Storm Bolter jammed – dry click! */
                    if (t == g_sh.ActiveTermPtr) {
                        sh_hal_play_sfx(26, 0.75f, 0.0f);
                        sh_set_status_msg("BOLTER JAMMED!", 30);
                    }
                    return 0;
                } else {
                    /* Assault Cannon overheated while jammed -> 1/8 chance catastrophic explosion! */
                    if ((sh_rand_tag(7) & 7u) == 0) {
                        g_sh.ScreenShakeTimer = 11;
                        sh_hal_play_sfx(5, 1.0f, 0.0f);
                        sh_orig_kill_terminator(t, t->LOSMask);
                        return 0;
                    }
                }
            } else {
                t->ExtraFlags &= ~0x00020000u;
            }
        }
        if (t->JamCount < max_jam) {
            t->JamCount += wd->jam_add;
        }
        if (t->JamCount > jam_trig) {
            t->ExtraFlags |= 0x00020000u;
            if ((wd->flags & 0x80u) == 0) {
                if (t == g_sh.ActiveTermPtr) {
                    sh_hal_play_sfx(26, 0.75f, 0.0f);
                    sh_set_status_msg("BOLTER JAMMED!", 30);
                    sh_orig_voice_queue(SH_VOICE_JAMMED, t->Num, 6);
                }
                return 0;
            }
        }
    }

    /* Deduct ammo */
    if ((g_sh.CheatFlags & SH_CHEAT_INF_AMMO) == 0 && wd->ammo_cost > 0) {
        *ammo_ptr -= wd->ammo_cost;
        if (*ammo_ptr < 0) *ammo_ptr = 0;
    }

    if (right_hand) t->RightFired++;
    else            t->LeftFired++;
    t->FiredCount       = 8;
    t->MuzzleFlashTicks = 4;

    if (t == g_sh.ActiveTermPtr) {
        sh_hal_play_sfx(wd->sfx_id, 0.85f, 0.0f);
    } else {
        sh_orig_audio_play_3d_sfx(wd->sfx_id, t->Cmn.X, t->Cmn.Y, 0.75f);
    }

    /* Heavy Flamer: fill corridor ahead with flames (0x0040DF90 / 0x0040C550) */
    if (wpn == SH_WPN_HEAVY_FLAMER) {
        uint32_t dir = ((t->Cmn.Flags & 0xFFu) + 0x20u) & 0xC0u;
        int dx = 0, dy = 0;
        if (dir == 0x00u)      { dx = 0;  dy = -1; }
        else if (dir == 0x40u) { dx = 1;  dy = 0;  }
        else if (dir == 0x80u) { dx = 0;  dy = 1;  }
        else                   { dx = -1; dy = 0;  }
        int tx = t->Cmn.X >> 16;
        int ty = t->Cmn.Y >> 16;
        for (int step = 1; step <= 6; ++step) {
            int cx = tx + dx * step;
            int cy = ty + dy * step;
            if (cx < 0 || cy < 0 || cx >= g_sh.HulkWidth || cy >= g_sh.HulkHeight) break;
            if (g_sh.Grid1[cy * g_sh.HulkWidth + cx] & 0x01u) break;
            sh_orig_spawn_flame(cx, cy, t->Num, 180);
            /* Mark any FLAME objective room touched by flamer */
            for (int o = 0; o < SH_MAX_OBJECTIVES; ++o) {
                ShObjective *obj = &g_sh.Objectives[o];
                if ((obj->Flags & 0x8000000Fu) == 0x80000003u) {
                    int ox0 = obj->HulkArea.XPos >> 16;
                    int oy0 = obj->HulkArea.YPos >> 16;
                    int ox1 = ox0 + (obj->HulkArea.XSize >> 16);
                    int oy1 = oy0 + (obj->HulkArea.YSize >> 16);
                    if (cx >= ox0 && cx <= ox1 && cy >= oy0 && cy <= oy1) {
                        obj->Flags |= 0x10u; /* Objective cleansed! */
                        sh_set_status_msg("ROOM CLEANSED!", 75);
                    }
                }
            }
        }
        return 1;
    }

    /* Ballistic raycast + 3D tracer bolts (0x0040D350 + 0x0040C5A0) */
    uint32_t aim_ang = t->Cmn.Flags & 0xFFu;
    int32_t hit_x = 0, hit_y = 0;
    ShStealer *hit = raycast_stealer(t->Cmn.X, t->Cmn.Y, aim_ang, 14, &hit_x, &hit_y);
    spawn_ballistic_tracers(t, wpn, aim_ang, hit ? hit->Cmn.X : hit_x, hit ? hit->Cmn.Y : hit_y, hit != NULL);
    if (hit) {
        /* Exact retail hit/kill roll: Overwatch armor bounce vs. manual fire / sustained fire bonus */
        int sustain_bonus = (wd->flags & 0x10u) ? (t->SustainFire >> 3) : 0;
        int hit_chance = is_player ? (78 + sustain_bonus * 6) : (48 + sustain_bonus * 8);
        if (wpn == SH_WPN_ASSAULT_CANNON) hit_chance += 22;
        if (hit_chance > 96) hit_chance = 96;

        int roll = (int)(sh_rand_tag(0x25) % 100u);
        if (roll < hit_chance) {
            hit->AI_Energy -= (wpn == SH_WPN_ASSAULT_CANNON) ? 3 : 1;
            hit->HitFlashTicks = 5;
            if (hit->AI_Energy <= 0) {
                sh_orig_kill_stealer(hit, t->LOSMask, 0);
            }
        } else {
            /* Ricochet off Genestealer carapace (Overwatch armor bounce!) */
            hit->HitFlashTicks = 2;
        }
    }
    return 1;
}

/* 1:1 lift of Overwatch auto-fire check (0x004242E0) */
int sh_orig_check_overwatch(ShTerminator *t) {
    if (!t || (t->Cmn.Flags & 0x80800000u) != 0x80000000u) return 0;
    if (t->ExtraFlags & 0x20u) return 0; /* Player fires manually */
    if (t->RightWeapon != SH_WPN_STORM_BOLTER && t->RightWeapon != SH_WPN_ASSAULT_CANNON) return 0;

    int32_t best_dist = 0x000C0000; /* 12 tiles */
    ShStealer *best = NULL;
    for (int i = 0; i < SH_MAX_STEALERS; ++i) {
        ShStealer *st = &g_sh.Stealers[i];
        if ((st->Cmn.Flags & 0x80800000u) != 0x80000000u) continue;
        int32_t d = sh_dist_frac16(t->Cmn.X, t->Cmn.Y, st->Cmn.X, st->Cmn.Y);
        if (d < best_dist) {
            uint32_t ang = sh_vec_to_angle8(st->Cmn.X - t->Cmn.X, st->Cmn.Y - t->Cmn.Y);
            if (raycast_stealer(t->Cmn.X, t->Cmn.Y, ang, 12, NULL, NULL) == st) {
                best_dist = d;
                best = st;
            }
        }
    }

    if (!best) {
        t->ExtraFlags &= ~0x00008000u;
        return 0;
    }

    uint32_t aim = sh_vec_to_angle8(best->Cmn.X - t->Cmn.X, best->Cmn.Y - t->Cmn.Y);
    t->ExtraFlags |= 0x00008000u;
    int turning = sh_orig_turn_towards(&t->Cmn.Flags, aim, 8);
    if (!turning && t->FireWait == 0) {
        (void)sh_orig_fire_weapon(t, 1, 1);
    }
    return 1;
}

/* Engage Close Assault (0x004237A0 / 0x00411200) */
void sh_orig_enter_close_combat(ShTerminator *t, ShStealer *st) {
    if (!t || !st) return;
    if ((t->Cmn.Flags & 0x80800000u) != 0x80000000u) return;
    if ((st->Cmn.Flags & 0x80800000u) != 0x80000000u) return;
    if (t->Cmn.Flags & 0x00100000u) return; /* Already in Close Combat */

    t->Cmn.Flags |= 0x00300000u;
    t->Cmn.Flags &= ~0x10000000u; /* Stop walking */
    t->StealerPtr        = st;
    t->CAFrameNum        = 10;
    t->CloseCombatTicks  = 0;
    t->ParryWindowTicks  = 22; /* Stealer windup before lethal claw strike */
    t->ParrySuccessTicks = 0;
    if (t == g_sh.ActiveTermPtr) {
        g_sh.CloseAssaultActive = 1;
        g_sh.FramePaceTicks     = SH_PACE_CA_TICKS; /* Immediate 144 ms (6.94 Hz) slow-motion window */
    }

    st->AI_Terminator    = t;
    st->AI_Flags        |= 0x00000080u; /* Engaged in Close Assault */
    st->CloseWindupTicks = 22;

    if (t == g_sh.ActiveTermPtr) {
        sh_hal_play_sfx(18, 0.9f, 0.0f); /* Genestealer screech / clash */
        sh_set_status_msg("CLOSE ASSAULT! PARRY OR STRIKE!", 60);
        sh_orig_voice_queue(SH_VOICE_CLOSE_ASSAULT, t->Num, 8);
    }
}

/* 1:1 lift of FUN_00420850 (ResolveAICloseCombat) */
int sh_orig_resolve_ai_close_combat(ShTerminator *t, ShStealer *st, uint32_t stealer_ang) {
    (void)st;
    const ShOrigWeaponDef *wd = &k_weapons[t->RightWeapon >= 0 && t->RightWeapon < 10 ? t->RightWeapon : 0];
    if ((wd->flags & 1u) == 0) {
        wd = &k_weapons[t->LeftWeapon >= 0 && t->LeftWeapon < 10 ? t->LeftWeapon : 0];
        if ((wd->flags & 1u) == 0) return -1;
    }

    int diff = (int)stealer_ang - (int)(t->Cmn.Flags & 0xFFu);
    int sector = (diff + 0x20);
    if (sector < 0) sector += 0x100;
    if (sector >= 0x100) sector -= 0x100;
    sector &= 0xC0;

    uint32_t roll = sh_rand_tag(0x1F) & 0x7Fu;
    int chance = (int)wd->cc_base + t->Combat;
    if (sector != 0) chance -= 20; /* Flanked/rear attack penalty! */
    if (t->ExtraFlags & 0x02000000u) chance += 15; /* Sergeant bonus */
    if (t->ExtraFlags & 0x00004000u) chance += 30; /* Veteran bonus */
    if (sector == 0 && (t->LeftWeapon == SH_WPN_STORM_SHIELD || t->RightWeapon == SH_WPN_STORM_SHIELD)) {
        chance += 7;
    } else if (sector == 0x40 && t->RightWeapon == SH_WPN_STORM_SHIELD) {
        return 0; /* Storm shield blocks right flank */
    } else if (sector == 0xC0 && t->LeftWeapon == SH_WPN_STORM_SHIELD) {
        return 0; /* Storm shield blocks left flank */
    }

    if (chance > 128) chance = 128;
    if (chance < 8)   chance = 8;

    int res = (int)(roll + 1u) - (128 - chance);
    if (res < 0 && res > -20) res = 0; /* Parry/clash zone (-19..0) */
    if (sector != 0 && res > 0) res = 0;
    return res;
}

/* 1:1 lift of CloseAssault_UpdateFSM / Action (0x00424460 / 0x00424BA0) */
void sh_orig_close_combat_action(ShTerminator *t, int is_right_strike) {
    if (!t || !t->StealerPtr || (t->Cmn.Flags & 0x00100000u) == 0) return;
    ShStealer *st = t->StealerPtr;

    /* Trigger 6-frame animated 1st-person weapon swing (Draw_FirstPerson_CloseCombat_Weapons 0x00424790) */
    t->CAFrameNum = is_right_strike ? 0x86u : 0x06u; /* bit 7 = right hand, low nibble = frames left */

    if (!is_right_strike) {
        /* Left hand = PARRY / Power Glove / Storm Shield block (0x00424BA0) */
        int shield_bonus = (t->LeftWeapon == SH_WPN_STORM_SHIELD) ? 8 : 0;
        if (st->CloseWindupTicks > 0 && st->CloseWindupTicks <= (16 + shield_bonus)) {
            t->ParrySuccessTicks = 18;
            st->CloseWindupTicks = 28;
            g_sh.ScreenShakeTimer = 7;
            sh_hal_play_sfx(0x18, 0.9f, 0.0f); /* Exact 0x00424BA0 left parry clash SFX 0x18 */
            if (t == g_sh.ActiveTermPtr) sh_set_status_msg("PARRIED! COUNTER-STRIKE!", 30);
        } else {
            sh_hal_play_sfx(0x14, 0.7f, 0.0f);
        }
    } else {
        /* Right hand = MELEE STRIKE (0x00424BA0) */
        if (t->FireWait > 0) return;
        t->FireWait = 6;
        int wpn_cc = sh_orig_get_weapon_cc_base(t->LeftWeapon);
        if (sh_orig_get_weapon_cc_base(t->RightWeapon) > wpn_cc) {
            wpn_cc = sh_orig_get_weapon_cc_base(t->RightWeapon);
        }
        int bonus = (t->ParrySuccessTicks > 0) ? 50 : 0;
        int chance = wpn_cc + t->Combat + bonus;
        if (chance > 122) chance = 122;
        int roll = (int)(sh_rand_tag(0x20) & 0x7Fu);
        if (roll < chance) {
            /* Lethal Terminator counter-kill (0x00424BA0: flags & 0xC0 == 0x80) */
            g_sh.ScreenShakeTimer = 7;
            sh_hal_play_sfx(0x15, 0.95f, 0.0f); /* Exact 0x00424BA0 melee kill SFX 0x15 */
            sh_orig_kill_stealer(st, t->LOSMask, 1);
            t->Cmn.Flags &= ~0x00308000u;
            t->StealerPtr = NULL;
            t->CloseCombatTicks = 0;
            g_sh.CloseAssaultActive = 0;
            g_sh.FramePaceTicks = SH_PACE_NORMAL_TICKS;
            if (t == g_sh.ActiveTermPtr) sh_set_status_msg("GENESTEALER SLAIN!", 45);
        } else {
            /* Clash / stagger: push Stealer windup back slightly so player feels the impact */
            g_sh.ScreenShakeTimer = 5;
            st->HitFlashTicks = 4;
            if (st->CloseWindupTicks < 10) st->CloseWindupTicks += 6;
            sh_hal_play_sfx(0x14, 0.8f, 0.0f); /* Claw/weapon clash SFX 0x14 */
            if (t == g_sh.ActiveTermPtr) sh_set_status_msg("CLASH! STRIKE AGAIN!", 25);
        }
    }
}

/* Per-tick lethal Close Combat resolution (0x0042038C..0x004204E7) */
void sh_orig_tick_close_combat(ShTerminator *t, uint32_t inp_bits) {
    (void)inp_bits;
    ShStealer *st = t->StealerPtr;
    if (!st || (st->Cmn.Flags & 0x80800000u) != 0x80000000u) {
        t->Cmn.Flags &= ~0x00308000u;
        t->StealerPtr = NULL;
        return;
    }

    /* Per-tick 1st-person Close Assault weapon swing countdown (0x00424790) */
    uint8_t swing_rem = t->CAFrameNum & 0x0Fu;
    if (swing_rem > 0) {
        t->CAFrameNum = (uint8_t)((t->CAFrameNum & 0xF0u) | (uint8_t)(swing_rem - 1u));
    }

    t->CloseCombatTicks++;
    uint32_t stealer_ang = sh_vec_to_angle8(st->Cmn.X - t->Cmn.X, st->Cmn.Y - t->Cmn.Y);

    if ((t->ExtraFlags & 0x20u) == 0) {
        /* AI Terminator automated Close Combat (exact 0x004203AC..0x00420460) */
        if (t->CAFrameNum > 0) {
            t->CAFrameNum--;
            return;
        }
        int res = sh_orig_resolve_ai_close_combat(t, st, stealer_ang);
        if (res > 0) {
            sh_orig_kill_stealer(st, t->LOSMask, 1);
            t->Cmn.Flags &= ~0x00308000u;
            t->StealerPtr = NULL;
        } else if (res == 0) {
            t->CAFrameNum = 10; /* Parry/clash, retry in 10 ticks */
        } else {
            /* Lethal Genestealer kill! */
            sh_orig_kill_terminator(t, 0x200000u);
        }
        return;
    }

    /* Player Terminator Close Combat – GENUINELY LETHAL if unparried! */
    if (st->CloseWindupTicks > 0) {
        st->CloseWindupTicks--;
        if (st->CloseWindupTicks == 0) {
            /* Unparried Genestealer claw strike connects! */
            t->HitFlashTicks = 10;
            g_sh.ScreenShakeTimer = 10;
            sh_hal_play_sfx(18, 1.0f, 0.0f);

            /* Heavy lethal claw damage: 2 unparried slashes (or 1 critical) kills a Terminator! */
            int dmg = (g_sh.CheatFlags & SH_CHEAT_GODMODE) ? 0 : (68 + (int)(sh_rand_tag(0x21) & 0x3Fu));
            t->Attrition -= dmg;
            if (t->Attrition <= 0) {
                t->Attrition = 0;
                sh_set_status_msg("TERMINATOR SLAIN IN CLOSE ASSAULT!", 90);
                sh_orig_kill_terminator(t, 0x200000u);
                return;
            }
            /* Re-windup for next lethal slash */
            st->CloseWindupTicks = 20;
            sh_set_status_msg("ARMOR BREACHED! PARRY NOW!", 35);
        }
    }
}

/* 1:1 lift of FUN_0041fe40 (KillTerminator) */
void sh_orig_kill_terminator(ShTerminator *t, uint32_t killer_mask) {
    (void)killer_mask;
    if (!t || (t->Cmn.Flags & 0x80000000u) == 0 || (t->Cmn.Flags & 0x00800000u) != 0) return;

    t->FrameNum = 0;
    t->Cmn.Flags |= 0x00800000u; /* Dying state -> Handle_Terminators runs 16-frame death */
    t->Cmn.Flags &= ~0x00308000u;
    sh_orig_clear_orders(t);

    /* Release engaging Stealer */
    if (t->StealerPtr) {
        t->StealerPtr->AI_Flags &= ~0x00000080u;
        t->StealerPtr->AI_Terminator = NULL;
        t->StealerPtr = NULL;
    }

    /* Spawn Terminator gore/corpse parts so fallen brothers don't vanish into thin air! */
    sh_orig_corpse_part_spawn(t->Cmn.X, t->Cmn.Y, 0);

    /* If active player Terminator died, immediately finalize casualty count & start Death Dissolve (0x004158D0) */
    if (t == g_sh.ActiveTermPtr) {
        t->Cmn.Flags &= ~0x80000000u;
        if (g_sh.AliveTermCount > 0) g_sh.AliveTermCount--;
        g_sh.DeadTermCount++;
        g_sh.CloseAssaultActive = 0;
        g_sh.FramePaceTicks     = SH_PACE_NORMAL_TICKS;
        g_sh.GameMode           = SH_GM_DEATH_FX;
        g_sh.DeathDissolveTicks = 28;
        g_sh.ScreenShakeTimer   = 8;
        sh_set_status_msg("BROTHER FALLEN!", 60);
    } else {
        char dmsg[64];
        snprintf(dmsg, sizeof(dmsg), "BROTHER %s HAS FALLEN!",
                 g_sh_term_names[t->Name % SH_TERM_NAME_COUNT]);
        sh_set_status_msg(dmsg, 60);
        sh_orig_voice_queue(SH_VOICE_BROTHER_DOWN, t->Num, 9);
    }

    /* Drop held object if carrying one */
    if (t->HeldIcon >= 0 && t->HeldIcon < SH_MAX_OBJECTS) {
        ShObject *o = &g_sh.Objects[t->HeldIcon];
        o->Cmn.Flags &= ~0x00000100u;
        o->Cmn.X = t->Cmn.X;
        o->Cmn.Y = t->Cmn.Y;
        (void)sh_calc_hulk_ptr(&o->Cmn);
        t->HeldIcon = -1;
    }

    if (t->Cmn.HulkPtr) {
        *sh_grid2_from_grid1(t->Cmn.HulkPtr) |= 0x08000000u; /* Blood/corpse marker */
    }
    sh_hal_play_sfx(20, 1.0f, 0.0f); /* Terminator death scream */
}

/* 1:1 lift of FUN_00410be0 (KillStealer) */
void sh_orig_kill_stealer(ShStealer *st, uint32_t killer_mask, int is_melee) {
    if (!st || (st->Cmn.Flags & 0x80000000u) == 0 || (st->Cmn.Flags & 0x00800000u) != 0) return;

    st->Cmn.Flags |= 0x00800000u; /* Dying animation */
    st->AI_Flags  &= ~0x00000080u;
    st->FrameNum   = 0;
    sh_orig_corpse_part_spawn(st->Cmn.X, st->Cmn.Y, 1);

    if (st->AI_Terminator && st->AI_Terminator->StealerPtr == st) {
        st->AI_Terminator->Cmn.Flags &= ~0x00308000u;
        st->AI_Terminator->StealerPtr = NULL;
    }

    /* Credit killer Terminator kills & Combat XP */
    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        ShTerminator *t = &g_sh.Terminators[i];
        if ((t->Cmn.Flags & 0x80000000u) && t->LOSMask == killer_mask) {
            t->Kills++;
            t->Combat += is_melee ? 4 : 2;
            break;
        }
    }

    /* Increment per-species death stats */
    uint32_t species = (st->AI_Flags >> 16) & 0x0Fu;
    if (species == 1u)      g_sh.HybridDeaths++;
    else if (species == 2u) g_sh.ChaosDeaths++;
    else if (species == 3u) g_sh.MagusDeaths++;
    else if (species == 4u) g_sh.PatriarchDeaths++;
    else                    g_sh.StealerDeaths++;

    if (st->Cmn.HulkPtr) {
        *sh_grid2_from_grid1(st->Cmn.HulkPtr) |= 0x04000000u; /* Alien gore splatter */
    }
    sh_orig_audio_play_3d_sfx(19, st->Cmn.X, st->Cmn.Y, 0.85f); /* Spatial stealer death shriek */
    if (is_melee) {
        sh_orig_voice_queue(SH_VOICE_STEALER_KILL, g_sh.ActiveTermIdx, 5);
    }
}

/* Flames (0x0040C550) */
void sh_orig_spawn_flame(int tile_x, int tile_y, uint32_t owner_idx, uint32_t duration) {
    if (tile_x < 0 || tile_y < 0 || tile_x >= g_sh.HulkWidth || tile_y >= g_sh.HulkHeight) return;
    /* Reuse existing flame on same tile or allocate free slot */
    ShFlame *slot = NULL;
    for (int i = 0; i < SH_MAX_FLAMES; ++i) {
        if ((g_sh.Flames[i].Cmn.Flags & 0x80000000u) != 0 &&
            (g_sh.Flames[i].Cmn.X >> 16) == tile_x &&
            (g_sh.Flames[i].Cmn.Y >> 16) == tile_y) {
            slot = &g_sh.Flames[i];
            break;
        }
        if (!slot && (g_sh.Flames[i].Cmn.Flags & 0x80000000u) == 0) {
            slot = &g_sh.Flames[i];
        }
    }
    if (!slot) slot = &g_sh.Flames[0];

    memset(slot, 0, sizeof(*slot));
    slot->Cmn.Flags = 0x80000000u;
    slot->Cmn.X     = (tile_x << 16) + 0x8000;
    slot->Cmn.Y     = (tile_y << 16) + 0x8000;
    (void)sh_calc_hulk_ptr(&slot->Cmn);
    slot->Duration  = duration;
    slot->OwnerIdx  = owner_idx;
    slot->Intensity = 15;
    slot->FadeCount = 12;
    int sidx = (int)(slot - &g_sh.Flames[0]);
    g_sh.ProjType[sidx] = 0u;
    g_sh.ProjVX[sidx]   = 0;
    g_sh.ProjVY[sidx]   = 0;
    g_sh.ProjH[sidx]    = 0;
}

/* 1:1 lift of Handle_Flames (0x0040C550) + Proj_StepSingle (0x0040C5A0) */
void sh_orig_handle_flames(void) {
    for (int i = 0; i < SH_MAX_FLAMES; ++i) {
        ShFlame *f = &g_sh.Flames[i];
        if ((f->Cmn.Flags & 0x80000000u) == 0) continue;

        uint8_t ptype = g_sh.ProjType[i];
        if (ptype == 1u && (f->Cmn.Flags & 0x00800000u) == 0) {
            int32_t nx = f->Cmn.X + g_sh.ProjVX[i];
            int32_t ny = f->Cmn.Y + g_sh.ProjVY[i];
            int ntx = nx >> 16;
            int nty = ny >> 16;
            int hit_wall = (ntx < 0 || nty < 0 || ntx >= g_sh.HulkWidth || nty >= g_sh.HulkHeight ||
                            (g_sh.Grid1[nty * g_sh.HulkWidth + ntx] & 1u) != 0);
            if (!hit_wall) {
                uint32_t *next_ptr = &g_sh.Grid1[nty * g_sh.HulkWidth + ntx];
                ShHulkDoor *d = sh_orig_find_door_between(f->Cmn.HulkPtr, next_ptr);
                if (d && (d->Cmn.Flags & 0x3Fu) == 0 && (d->Cmn.Flags & 0x00800000u) == 0) {
                    hit_wall = 1;
                }
            }
            if (hit_wall || f->Duration == 0) {
                g_sh.ProjType[i] = 2u;
                f->Cmn.Flags |= 0x00800000u;
                f->FadeCount = 6u;
                f->Frame = 0;
            } else {
                f->Cmn.X = nx;
                f->Cmn.Y = ny;
                (void)sh_calc_hulk_ptr(&f->Cmn);
                f->Duration--;
                f->Frame++;
            }
            continue;
        }

        if ((f->Cmn.Flags & 0x00800000u) == 0) {
            f->Frame++;
            for (int s = 0; s < SH_MAX_STEALERS; ++s) {
                ShStealer *st = &g_sh.Stealers[s];
                if ((st->Cmn.Flags & 0x80800000u) == 0x80000000u &&
                    st->Cmn.HulkPtr == f->Cmn.HulkPtr) {
                    uint32_t owner_mask = (f->OwnerIdx < SH_MAX_TERMINATORS)
                                              ? g_sh.Terminators[f->OwnerIdx].LOSMask
                                              : 0u;
                    sh_orig_kill_stealer(st, owner_mask, 0);
                }
            }
            if (f->Duration > 0) {
                f->Duration--;
            } else {
                f->Cmn.Flags |= 0x00800000u;
            }
        } else {
            f->Frame++;
            if (f->FadeCount == 0) {
                f->Cmn.Flags &= ~0x80000000u;
            } else {
                f->FadeCount--;
            }
        }
    }
}

static int point_in_hulk_area(int32_t x, int32_t y, const Orig_HulkArea *area) {
    if (x < area->XPos || y < area->YPos) return 0;
    if (x > area->XPos + area->XSize + 0x10000) return 0;
    if (y > area->YPos + area->YSize + 0x10000) return 0;
    return 1;
}

/* 1:1 lift of FUN_0040baf0 (CheckObjectives) */
int sh_orig_check_objectives(void) {
    if (g_sh.AliveTermCount <= 0) {
        g_sh.QuitMissionLoop = 1;
        g_sh.MissionEndFlags = SH_END_SQUAD_DEAD;
        return 1;
    }

    int incomplete = 0;
    int completed  = 0;
    int has_area_obj = 0;
    uint32_t area_req_flags = 0;
    uint32_t area_term_mask = 0;
    uint32_t area_term_count = 0;

    for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
        g_sh.Terminators[i].ExtraFlags &= ~0x00400000u;
    }

    for (int i = 0; i < SH_MAX_OBJECTIVES; ++i) {
        ShObjective *obj = &g_sh.Objectives[i];
        if ((obj->Flags & 0x80000000u) == 0) continue;

        uint32_t otype = obj->Flags & 0x0Fu;
        int done = 0;

        switch (otype) {
            case 1: /* AREA / Exit zone */
                if ((obj->ObjFlags & 0x80000000u) == 0) {
                    /* Simple reach-zone objective: any alive Terminator inside */
                    for (int t = 0; t < SH_MAX_TERMINATORS; ++t) {
                        ShTerminator *tm = &g_sh.Terminators[t];
                        if ((tm->Cmn.Flags & 0x80800000u) == 0x80000000u &&
                            point_in_hulk_area(tm->Cmn.X, tm->Cmn.Y, &obj->HulkArea)) {
                            tm->ExtraFlags |= 0x00400000u;
                            done = 1;
                        }
                    }
                } else {
                    has_area_obj   = 1;
                    area_req_flags = obj->ObjFlags & 0x0FFFu;
                    for (int t = 0; t < SH_MAX_TERMINATORS; ++t) {
                        ShTerminator *tm = &g_sh.Terminators[t];
                        if ((tm->Cmn.Flags & 0x80800000u) == 0x80000000u &&
                            point_in_hulk_area(tm->Cmn.X, tm->Cmn.Y, &obj->HulkArea)) {
                            area_term_mask |= (1u << t);
                            area_term_count++;
                            tm->ExtraFlags |= 0x00400000u;
                        }
                    }
                    done = 1;
                }
                break;
            case 2: /* KILL */
            case 3: /* FLAME */
            case 7: /* EXPL / SWCH */
                done = (obj->Flags & 0x10u) != 0;
                break;
            case 4: /* Waypoint / Corridor marker – not a blocking win condition */
            case 5: /* Optional / relic carrier */
                done = 1;
                break;
            case 8: /* Defend area against Genestealer breach */
                done = 1;
                for (int s = 0; s < SH_MAX_STEALERS; ++s) {
                    ShStealer *st = &g_sh.Stealers[s];
                    if ((st->Cmn.Flags & 0x80800000u) == 0x80000000u &&
                        point_in_hulk_area(st->Cmn.X, st->Cmn.Y, &obj->HulkArea)) {
                        g_sh.QuitMissionLoop = 1;
                        g_sh.MissionEndFlags = SH_END_FAIL_OBJ;
                        return 1;
                    }
                }
                break;
            case 9: /* Carry / retrieve object */
                for (int t = 0; t < SH_MAX_TERMINATORS; ++t) {
                    if ((g_sh.Terminators[t].Cmn.Flags & 0x80800000u) == 0x80000000u &&
                        g_sh.Terminators[t].HeldIcon >= 0) {
                        obj->Flags |= 0x10u;
                    }
                }
                done = (obj->Flags & 0x10u) != 0;
                break;
            default:
                done = 1;
                break;
        }

        if (done) {
            if (otype != 4) completed++;
        } else {
            incomplete++;
        }
    }

    if (has_area_obj) {
        if ((area_req_flags & 0x800u) && area_term_count < (area_req_flags & 0x3FFu)) {
            incomplete++;
        } else if ((area_req_flags & 0x400u) && (int)area_term_count < g_sh.AliveTermCount) {
            incomplete++;
        } else if ((area_req_flags & 0xC00u) == 0 && (area_term_mask & area_req_flags) != area_req_flags) {
            incomplete++;
        }
    }

    g_sh.ObjectivesCompleted = completed;

    if (incomplete == 0 && g_sh.ObjectivesTotal > 0) {
        g_sh.QuitMissionLoop = 1;
        g_sh.MissionEndFlags = SH_END_VICTORY;
        return 1;
    }
    return 0;
}
