/*
 * mis_validate.h - Real-time engine-safety validator, BFS reachability map,
 *                  RLE run-cap verifier, and tactical pacing telemetry.
 */
#ifndef SH_MIS_VALIDATE_H
#define SH_MIS_VALIDATE_H

#include "mission/mis_format.h"
#include <stdint.h>

#define MIS_MAX_ISSUES 64

typedef enum MisSeverity {
    MIS_SEV_WARNING = 0,
    MIS_SEV_ERROR   = 1
} MisSeverity;

typedef struct MisIssue {
    MisSeverity severity;
    int32_t     focus_x; /* -1 if map-wide */
    int32_t     focus_y;
    char        msg[96];
} MisIssue;

typedef struct MisTelemetry {
    int32_t total_tiles;
    int32_t walkable_tiles;
    int32_t corridor_1w_tiles;
    float   walkable_pct;
    float   corridor_1w_pct;
    int     rle_runs;
    int     nav_nodes;
    int     door_count;
    int     portal_count;
    int     term_count;
    int     alien_count;
    int     item_count;
    int     obj_count;
    int     nearest_portal_bfs; /* -1 if no portals/unreachable */
    int     farthest_obj_bfs;   /* -1 if none */
} MisTelemetry;

typedef struct MisValReport {
    MisIssue     issues[MIS_MAX_ISSUES];
    int          issue_count;
    int          error_count;
    int          warning_count;

    /* Per-tile BFS distance from Terminator 0 (-1 = unreachable / wall) */
    int16_t      bfs_dist[MIS_MAX_TILES];
    MisTelemetry stats;
} MisValReport;

/* Run full validation, BFS reachability, RLE cap, and pacing telemetry.
 * Returns report->error_count (0 = valid & playable). */
int mis_validate(const ShMisDoc *doc, MisValReport *rep);

/* Verify nav-graph connectivity between all active Terminators and objective zones
 * using Nav_CanConnectWaypoints rules (<= 20-tile unobstructed LOS between grid1&0x800000 nodes).
 * Returns 1 if nav graph connects spawn to all objectives, else 0. */
int mis_validate_nav_connectivity(const ShMisDoc *doc);

#endif /* SH_MIS_VALIDATE_H */
