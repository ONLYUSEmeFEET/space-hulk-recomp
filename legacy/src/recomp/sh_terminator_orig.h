/*
 * sh_terminator_orig.h – 1:1 C99 Lift of HULKW95.EXE Terminator Physics, Doors & Orders (R2).
 *
 * Covers:
 *   - Handle_Doors             (0x00432F80)
 *   - CanOpenDoor / OpenDoor / CloseDoor / FindDoorBetween (0x00433380, 0x004332C0, 0x00433630, 0x004337F0)
 *   - TurnTowards              (0x00421DC0)
 *   - MoveEntityWithCollision  (0x00421020)
 *   - MoveTerminator           (0x00420A70)
 *   - PlayerInputMove          (0x00423510)
 *   - ExecTerminatorOrders     (0x00421E40)
 *   - Handle_Terminators       (0x00420100 / 0x004202A0)
 *   - CycleActiveTerminator    (0x004236B0 / 0x00426C80)
 */

#ifndef SH_TERMINATOR_ORIG_H
#define SH_TERMINATOR_ORIG_H

#include "recomp/sh_globals.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Fixed-point trig helpers (angle8: 0=North/-Y, 0x40=East/+X, 0x80=South/+Y, 0xC0=West/-X) */
int32_t  sh_sin_angle8(int angle8); /* 16.16 fixed-point sin(angle8 * 2pi / 256) */
int32_t  sh_cos_angle8(int angle8); /* 16.16 fixed-point cos(angle8 * 2pi / 256) */
uint32_t sh_vec_to_angle8(int32_t dx, int32_t dy);
int32_t  sh_dist_frac16(int32_t x1, int32_t y1, int32_t x2, int32_t y2);

/* Door state machine (0x00432F80..0x004337F0) */
ShHulkDoor *sh_orig_find_door_between(uint32_t *g1_a, uint32_t *g1_b);
int         sh_orig_can_open_door(ShHulkDoor *door, uint32_t requestor_mask, uint32_t *from_tile);
void        sh_orig_open_door(ShHulkDoor *door, uint32_t requestor_mask);
void        sh_orig_close_door(ShHulkDoor *door, uint32_t requestor_mask);
void        sh_orig_handle_doors(void);

/* Movement & Collision (0x00421DC0, 0x00421020, 0x00420A70) */
int  sh_orig_turn_towards(uint32_t *flags_ptr, uint32_t target_ang, int max_step);
int  sh_orig_move_entity_collide(ShCommon *cmn, int32_t speed, int32_t radius,
                                 int is_terminator, int32_t *out_hit_reason);
int  sh_orig_move_terminator(ShTerminator *t);

/* Squad switching & Orders */
int  sh_orig_select_terminator(int idx);
int  sh_orig_cycle_terminator(int delta);
void sh_orig_issue_order(ShTerminator *t, uint32_t order_flags, int tile_x, int tile_y, uint32_t param);
void sh_orig_clear_orders(ShTerminator *t);

/* Top-level Terminator tick (0x00420100 + 0x004202A0) */
void sh_orig_handle_terminators(void);

/* Objective & Pickup helpers */
void sh_orig_try_pickup_or_drop(ShTerminator *t);
void sh_orig_handle_objects(void);

#ifdef __cplusplus
}
#endif

#endif /* SH_TERMINATOR_ORIG_H */
