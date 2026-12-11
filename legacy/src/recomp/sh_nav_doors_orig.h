/*
 * sh_nav_doors_orig.h – Exact 1:1 Lift of HULKW95.EXE Nav-Graph, LOS & Doors:
 *   - Grid_BuildMapAndNavGraph (0x0041BEF0)
 *   - UpdateGridOccupancy      (0x0041C580)
 *   - Grid_CheckLineOfSight    (0x0041D980)
 *   - Nav_FindPath             (0x0041DC00)
 *   - All 14 Door functions    (0x00432DB0..0x00433830)
 */

#ifndef SH_NAV_DOORS_ORIG_H
#define SH_NAV_DOORS_ORIG_H

#include "recomp/sh_globals.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 1. Grid Occupancy, LOS & Bidirectional Wave Pathfinder (0x0041BEF0..0x0041E200)
 * ============================================================================ */

void sh_orig_grid_build_nav_graph(void);       /* 0x0041BEF0 */
void sh_orig_update_grid_occupancy(void);      /* 0x0041C580 */

/* Exact tile-to-tile & entity LOS check (0x0041D740, 0x0041D980) */
int  sh_orig_grid_check_los(int32_t x0, int32_t y0, int32_t x1, int32_t y1);
int  sh_orig_grid_check_entity_los(const ShCommon *a, const ShCommon *b);

/* Exact edge passability check between adjacent tiles (respects walls & strict-edge doors) */
int  sh_orig_edge_passable(int x0, int y0, int x1, int y1, int is_terminator, int allow_closed_doors);

/* Bidirectional/wave shortest-path finder (Nav_FindPath 0x0041DC00):
 * Computes shortest path from (sx, sy) to (gx, gy).
 * Returns path length (>0) and writes immediate next tile to (*out_nx, *out_ny), or 0 if unreachable. */
int  sh_orig_nav_find_path(int sx, int sy, int gx, int gy,
                           int is_terminator, int allow_closed_doors,
                           int *out_nx, int *out_ny);

/* Full path extractor for Tactical waypoint drawing (returns number of tiles written, up to max_pts) */
int  sh_orig_nav_trace_path(int sx, int sy, int gx, int gy,
                            int is_terminator, int allow_closed_doors,
                            int16_t *out_xs, int16_t *out_ys, int max_pts);

/* ============================================================================
 * 2. All 14 Door Functions (0x00432DB0..0x00433830)
 * ============================================================================ */

void        sh_orig_door_init_all(void);                                              /* 0x00432DB0 */
void        sh_orig_door_mark_tile_flags(ShHulkDoor *door);                           /* 0x00432EB0 */
void        sh_orig_handle_doors(void);                                               /* 0x00432F80 */
void        sh_orig_open_door(ShHulkDoor *door, uint32_t requestor_mask);             /* 0x004332C0 */
int         sh_orig_can_open_door(ShHulkDoor *door, uint32_t requestor_mask, uint32_t *from_tile); /* 0x00433380 */
int         sh_orig_door_can_unit_pass(const ShHulkDoor *door, int is_terminator);    /* 0x004334C0 */
int         sh_orig_door_try_breach(ShTerminator *t, uint32_t tier_flags, ShHulkDoor *door); /* 0x00433520 */
int         sh_orig_door_damage(ShHulkDoor *door, uint32_t damage);                   /* 0x004335D0 */
void        sh_orig_close_door(ShHulkDoor *door, uint32_t requestor_mask);            /* 0x00433630 */
ShHulkDoor *sh_orig_find_door_between(uint32_t *g1_a, uint32_t *g1_b);                /* 0x004337B0 */

#ifdef __cplusplus
}
#endif

#endif /* SH_NAV_DOORS_ORIG_H */
