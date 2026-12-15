/*
 * mis_autowall.h - Auto-wall grid2 face synthesizer & grid1 AI nav-waypoint generator.
 */
#ifndef SH_MIS_AUTOWALL_H
#define SH_MIS_AUTOWALL_H

#include "mission/mis_format.h"
#include <stdint.h>

/* Synthesize grid2 N/E/S/W wall-face nibbles from grid1 walls, respecting
 * doc->custom_wall_mask[] overrides, and strip unsupported double-height flags. */
void mis_autowall_apply(ShMisDoc *doc, uint32_t default_style);

/* Stamp grid1 |= MIS_G1_NAV_WAYPOINT (0x00800000) on corridor corners,
 * junctions, doorways, door approaches, room centers, entity tiles, and
 * <= 14-tile intervals along straight corridors so Grid_BuildMapAndNavGraph
 * builds a complete connected AI navigation graph. */
void mis_nav_synthesize(ShMisDoc *doc);

/* Helper: detect ideal cardinal door orientation at (x,y).
 * Returns 1 if (x,y) is a valid 1-tile corridor chokepoint (writes *out_dir), else 0. */
int  mis_detect_door_dir(const ShMisDoc *doc, int32_t x, int32_t y, uint32_t *out_dir);

/* Helper: detect ideal entry-portal facing at (x,y) pointing into an adjacent floor tile.
 * Returns 1 if an adjacent walkable tile exists (writes *out_dir), else 0. */
int  mis_detect_portal_dir(const ShMisDoc *doc, int32_t x, int32_t y, uint32_t *out_dir);

#endif /* SH_MIS_AUTOWALL_H */
