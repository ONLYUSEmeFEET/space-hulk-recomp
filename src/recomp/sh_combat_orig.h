/*
 * sh_combat_orig.h – 1:1 C99 Lift of HULKW95.EXE Weapons, Flames, Ballistics,
 *                    Objectives & Lethal Close Combat (R3).
 *
 * Covers:
 *   - FireWeapon / Bolter Jam / Flamer (0x0040D260 / 0x0040D350)
 *   - Handle_Flames                    (0x0040C550)
 *   - Overwatch auto-fire              (0x004242E0)
 *   - ResolveAICloseCombat             (0x00420850)
 *   - PlayerCloseCombatAction / Tick   (0x00424460 / 0x0042038C)
 *   - KillTerminator / KillStealer     (0x0041FE40 / 0x00410BE0)
 *   - CheckObjectives                  (0x0040BAF0)
 */

#ifndef SH_COMBAT_ORIG_H
#define SH_COMBAT_ORIG_H

#include "recomp/sh_globals.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Weapon fire (right_hand=1 right, 0 left; primary_mode=1 normal, 0 alt/burst) */
int  sh_orig_fire_weapon(ShTerminator *t, int right_hand, int primary_mode);

/* Overwatch check for standing / AI Terminators (0x004242E0) */
int  sh_orig_check_overwatch(ShTerminator *t);

/* Close Combat entry, tick & player strike/parry (0x00420850, 0x00424460) */
void sh_orig_enter_close_combat(ShTerminator *t, ShStealer *st);
void sh_orig_tick_close_combat(ShTerminator *t, uint32_t inp_bits);
void sh_orig_close_combat_action(ShTerminator *t, int is_right_strike);
int  sh_orig_resolve_ai_close_combat(ShTerminator *t, ShStealer *st, uint32_t stealer_ang);

/* Unit death & scoring (0x0041FE40, 0x00410BE0) */
void sh_orig_kill_terminator(ShTerminator *t, uint32_t killer_mask);
void sh_orig_kill_stealer(ShStealer *st, uint32_t killer_mask, int is_melee);

/* Flames (0x0040C550) */
void sh_orig_spawn_flame(int tile_x, int tile_y, uint32_t owner_idx, uint32_t duration);
void sh_orig_handle_flames(void);

/* Objectives & Win/Loss evaluation (0x0040BAF0) */
int  sh_orig_check_objectives(void);

/* Exact weapon table query (for RNG / Jam distribution parity tests) */
int  sh_orig_get_weapon_jam_add(int weapon_id);
int  sh_orig_get_weapon_cc_base(int weapon_id);

#ifdef __cplusplus
}
#endif

#endif /* SH_COMBAT_ORIG_H */
