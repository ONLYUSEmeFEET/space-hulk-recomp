/*
 * math_grid_b2b.c - Phase 2 Batch 2B: remaining 16 MathGrid functions (45/45 MathGrid complete).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"
#include "host/shims.h"

#include <math.h>
#include <stdint.h>
#include <stddef.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))
#define G_F64(va)  (*(const double      *)(uintptr_t)(va))

typedef void *   (__cdecl *fn_mem_alloc_t)(uint32_t size, uint32_t flags);
typedef void     (__cdecl *fn_debug_break_t)(void);
typedef int32_t  (__cdecl *fn_mul16_t)(int32_t a, int32_t b);
typedef uint32_t (__cdecl *fn_atan2_t)(int32_t dy, int32_t dx);
typedef uint32_t (__cdecl *fn_grid_read_t)(uint32_t *ptr, int32_t x, int32_t y);
typedef int32_t  (__cdecl *fn_set_hulk_ptr_t)(int32_t ent);
typedef int32_t *(__cdecl *fn_find_node_t)(int32_t hulk_ptr);
typedef void     (__cdecl *fn_check_vent_t)(int32_t node, int32_t edge);
typedef uint32_t *(__cdecl *fn_door_between_t)(int32_t p1, int32_t p2);

#define CALL_MEM_ALLOC      ((fn_mem_alloc_t)SH_FN(0x004299E0u))
#define CALL_DEBUG_BREAK    ((fn_debug_break_t)SH_FN(0x00419D80u))
#define CALL_MUL16          ((fn_mul16_t)SH_FN(0x00417150u))
#define CALL_ATAN2          ((fn_atan2_t)SH_FN(0x00429610u))
#define CALL_GRID_READ      ((fn_grid_read_t)SH_FN(0x0041C640u))
#define CALL_SET_HULK_PTR   ((fn_set_hulk_ptr_t)SH_FN(0x0041C6E0u))
#define CALL_FIND_NODE      ((fn_find_node_t)SH_FN(0x0041CB50u))
#define CALL_CHECK_VENT     ((fn_check_vent_t)SH_FN(0x0041DF70u))
#define CALL_DOOR_BETWEEN   ((fn_door_between_t)SH_FN(0x004337B0u))

/* Forward declarations for mutual calls within Batch 2B */
static int32_t *__cdecl reimpl_Nav_BuildWaypointEdges(int32_t *waypoints, int32_t *edges_out, int8_t has_vents);
static void     __cdecl reimpl_Nav_UpdateWaypointCosts(int32_t *waypoints, uint32_t block_mask);
static int32_t  __cdecl reimpl_Nav_SampleEdgeCost(uint32_t *hulk_ptr, int32_t dx, int32_t dy, uint32_t block_mask);
static uint8_t  __cdecl reimpl_Nav_CanConnectWaypoints(uint32_t *hulk_ptr, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t block_mask);
static uint8_t  __cdecl reimpl_Grid_CheckLineOfSight(uint32_t *hulk_ptr, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t block_mask, int32_t door_mode);
static void     __cdecl reimpl_Nav_ExpandNode(int32_t node, int8_t allow_vents);

static uint32_t nav_buf_capacity(void) {
    /* 1996 retail allocates 0x7EE0 bytes (32 KB), which some 3DO cut maps (e.g. cmp09a.mis)
     * overflow into adjacent heap allocations (radar.ccb). Give live play 256 KB while
     * keeping deterministic/replay runs 100% bit-exact. */
    return (!g_host.deterministic && !g_host.replay_path[0]) ? 0x40000u : 0x7EE0u;
}

/* =========================================================================
 * @va 0x0041BE90 @name Nav_AllocBuffers @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Nav_AllocBuffers(void) {
    void *p = CALL_MEM_ALLOC(nav_buf_capacity(), 0xC0000000u);
    G_SET_PTR(0x0049DBA0u, p);
    if (!p) return 0;
    p = CALL_MEM_ALLOC(0x280u, 0xC0000000u);
    G_SET_PTR(0x0049DB48u, p);
    if (!p) return 0;
    p = CALL_MEM_ALLOC(0x280u, 0xC0000000u);
    G_SET_PTR(0x0049DB4Cu, p);
    return p != NULL ? 1 : 0;
}
AB_WRAP_R0(0x0041BE90u, Nav_AllocBuffers, uint8_t)

/* =========================================================================
 * @va 0x0041BEF0 @name Grid_BuildMapAndNavGraph @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Grid_BuildMapAndNavGraph(void) {
    int32_t *nav_base = (int32_t *)G_PTR(0x0049DBA0u);
    int32_t run_active = 0;
    int32_t run_skip = 0;
    int32_t *rle_out = (int32_t *)(uintptr_t)0x0049DBC0u;
    int32_t rle_rem = 499;

    int32_t mission_type = G_I32(0x00472920u);
    int has_special_floor = (mission_type == 3 || mission_type == 8 ||
                             mission_type == 0xD || mission_type == 0xE);

    uint32_t xor_mask = 0;
    int32_t min_y = 1000, min_x = 1000;
    int32_t max_y = 0, max_x = 0;
    G_U32(0x00460174u) = 1u;

    uint8_t mflags_hi = G_U8(0x00472929u);
    uint8_t mflags_lo = G_U8(0x00472928u);
    if ((mflags_hi & 0x24u) != 0) {
        G_U32(0x00460174u) = 0x100001u;
        xor_mask = 0x100000u;
        if ((mflags_hi & 0x20u) != 0) {
            G_U8(0x00460168u) = 1u;
        }
    }
    if ((mflags_lo & 0x40u) != 0) G_U8(0x00460170u) = 1u;
    if ((mflags_lo & 0x80u) != 0) G_U8(0x0046016Cu) = 1u;

    int32_t *wp = nav_base;
    G_I32(0x0049DBB4u) = 0x1D4C;

    if (xor_mask != 0) {
        uint32_t *p = (uint32_t *)(uintptr_t)0x00460518u;
        uint32_t *end = (uint32_t *)(uintptr_t)0x00467A48u;
        while (p < end) {
            *p ^= xor_mask;
            p++;
        }
    }

    uint32_t *cell = (uint32_t *)(uintptr_t)0x00460518u;
    uint32_t *aux  = (uint32_t *)(uintptr_t)0x00467A48u;
    uint32_t *vent = (uint32_t *)(uintptr_t)0x00463FB0u;
    int32_t map_w = G_I32(0x0046050Cu);
    int32_t map_h = G_I32(0x00460510u);

    for (int32_t y = 0; y < map_h; ++y) {
        int32_t ym1 = y - 1;
        int32_t yp1 = y + 1;
        for (int32_t x = 0; x < map_w; ++x) {
            int32_t xp1 = x + 1;
            int32_t xm1 = x - 1;

            if (((G_U8(0x00472928u) & 2u) != 0) && ((G_U8(0x004A2849u) & 0x20u) == 0)) {
                *cell |= 0x400000u;
            }
            if ((CALL_GRID_READ(cell - map_w, x, ym1) & 1u) != 0) *cell |= 0x80000000u;
            if ((CALL_GRID_READ(cell + 1, xp1, y) & 1u) != 0)     *cell |= 0x40000000u;
            if ((CALL_GRID_READ(cell + map_w, x, yp1) & 1u) != 0) *cell |= 0x20000000u;
            if ((CALL_GRID_READ(cell - 1, xm1, y) & 1u) != 0)     *cell |= 0x10000000u;

            *cell &= 0xFFF87FFFu;
            if (((*aux & 0x200000u) == 0) || !has_special_floor) {
                *aux &= 0xFFDFFFFFu;
            } else {
                if ((CALL_GRID_READ(aux - map_w, x, ym1) & 0x200000u) == 0) *cell |= 0x40000u;
                if ((CALL_GRID_READ(aux + 1, xp1, y) & 0x200000u) == 0)     *cell |= 0x8000u;
                if ((CALL_GRID_READ(aux + map_w, x, yp1) & 0x200000u) == 0) *cell |= 0x20000u;
                if ((CALL_GRID_READ(aux - 1, xm1, y) & 0x200000u) == 0)     *cell |= 0x10000u;
            }
            aux++;

            if ((CALL_GRID_READ(cell + (1 - map_w), xp1, ym1) & 1u) != 0)  *cell |= 0x08000000u;
            if ((CALL_GRID_READ(cell + (map_w + 1), xp1, yp1) & 1u) != 0)  *cell |= 0x04000000u;
            if ((CALL_GRID_READ(cell + (map_w - 1), xm1, yp1) & 1u) != 0)  *cell |= 0x02000000u;
            if ((CALL_GRID_READ(cell + (-1 - map_w), xm1, ym1) & 1u) != 0) *cell |= 0x01000000u;

            if ((G_U8(0x00472929u) & 0x24u) != 0) {
                if ((CALL_GRID_READ(cell - map_w, x, ym1) & 0x100000u) != 0) *vent |= 0x80000000u;
                if ((CALL_GRID_READ(cell + 1, xp1, y) & 0x100000u) != 0)     *vent |= 0x40000000u;
                if ((CALL_GRID_READ(cell + map_w, x, yp1) & 0x100000u) != 0) *vent |= 0x20000000u;
                if ((CALL_GRID_READ(cell - 1, xm1, y) & 0x100000u) != 0)     *vent |= 0x10000000u;
            }

            uint32_t solid_mask = G_U32(0x00460174u);
            if ((*cell & solid_mask) == solid_mask) {
                if (run_active == 0) {
                    run_skip++;
                } else {
                    rle_rem--;
                    if (rle_rem >= 0) *rle_out++ = (run_active << 16) + run_skip;
                    run_active = 0;
                    run_skip = 1;
                }
            } else {
                if (x < min_x) min_x = x;
                if (max_x < x) max_x = x;
                if (y < min_y) min_y = y;
                if (max_y < y) max_y = y;
                run_active++;
                if ((*cell & 0x800000u) != 0) {
                    uint8_t flags = 0x10u;
                    wp[0] = (int32_t)(uintptr_t)cell;
                    ((uint8_t *)wp)[0x16] = (uint8_t)x;
                    ((uint8_t *)wp)[0x17] = (uint8_t)y;
                    if ((G_U8(0x00472929u) & 4u) != 0) {
                        flags = 0x10u;
                        if ((*cell & 0x100000u) == 0) {
                            flags = ((G_U8(0x00472929u) & 8u) != 0) ? 0x38u : 0x18u;
                        }
                        if ((*cell & 1u) != 0) {
                            flags &= 0xEFu;
                        }
                    }
                    ((uint8_t *)wp)[0x18] = flags;
                    wp += 0xB;
                }
            }
            cell++;
            vent++;
        }
    }

    if (run_active != 0) {
        rle_rem--;
        if (rle_rem >= 0) *rle_out++ = (run_active << 16) + run_skip;
    }

    int32_t span_x = max_x - min_x;
    int32_t span_y = max_y - min_y;
    G_I32(0x00483F98u) = span_x;
    G_I32(0x00483F9Cu) = span_y;
    G_I32(0x00483F90u) = (span_x + min_x * 2) * 0x8000;
    G_I32(0x00483F94u) = (span_y + min_y * 2) * 0x8000;

    int32_t max_span = (span_x < span_y) ? span_y : span_x;
    int32_t zoom = (int32_t)((uint32_t)(0xC00000 / max_span) & 0xFFFF0000u);
    if (zoom < 0x20000) zoom = 0x20000;
    if (zoom > 0x80000) zoom = 0x80000;
    G_I32(0x0047AF90u) = zoom;

    *rle_out = 0;
    if (rle_rem < 0) {
        CALL_DEBUG_BREAK();
        return 0;
    }

    G_SET_PTR(0x0049DB6Cu, wp);
    wp[0] = 0;
    wp[0xB] = 0;
    wp[0x16] = 0;

    int32_t *edges_end = reimpl_Nav_BuildWaypointEdges(
        (int32_t *)G_PTR(0x0049DBA0u), wp + 0x17, (int8_t)((G_U8(0x00472929u) & 4u) != 0));
    G_SET_PTR(0x0049E3B0u, edges_end);

    int32_t rem_edges = ((int32_t)(uintptr_t)nav_base + ((int32_t)nav_buf_capacity() - (int32_t)(uintptr_t)edges_end)) / 0x1C;
    if (rem_edges < 0) {
        CALL_DEBUG_BREAK();
        return 0;
    }

    uint8_t *obj = (uint8_t *)(uintptr_t)0x0046F540u;
    uint8_t *obj_end = (uint8_t *)(uintptr_t)0x0046F6E4u;
    while (obj < obj_end) {
        if ((obj[3] & 0x80u) != 0) {
            CALL_SET_HULK_PTR((int32_t)(uintptr_t)obj);
        }
        obj += 0x1C;
    }
    return 1;
}

static AbSlot *s_ab_Grid_BuildMapAndNavGraph;
static uint8_t __cdecl ab_Grid_BuildMapAndNavGraph(void) {
    int full = 0;
    if (!ab_enter(s_ab_Grid_BuildMapAndNavGraph, &full)) return reimpl_Grid_BuildMapAndNavGraph();
    ab_track_ptr(G_PTR(0x0049DBA0u), 0x7EE0u);
    ab_before_orig(s_ab_Grid_BuildMapAndNavGraph, full);
    uint8_t ro = ((uint8_t (__cdecl *)(void))0x0041BEF0u)();
    ab_after_orig(s_ab_Grid_BuildMapAndNavGraph, full);
    uint8_t rr = reimpl_Grid_BuildMapAndNavGraph();
    ab_after_reimpl(s_ab_Grid_BuildMapAndNavGraph, full, (uint32_t)ro, (uint32_t)rr);
    return rr;
}

/* =========================================================================
 * @va 0x0041C800 @name Nav_BuildWaypointEdges @status VERIFIED_AB
 * ========================================================================= */
static int32_t nav_edge_dist_tiles(int32_t dx, int32_t dy) {
    int32_t sy = CALL_MUL16(dy * 0x10000, dy * 0x10000);
    int32_t sx = CALL_MUL16(dx * 0x10000, dx * 0x10000);
    int32_t sum = sx + sy;
    double d = sqrt((double)sum * G_F64(0x00459078u)) * G_F64(0x00459080u);
    return ((int32_t)d) >> 16;
}

static int32_t *__cdecl reimpl_Nav_BuildWaypointEdges(int32_t *waypoints, int32_t *edges_out, int8_t has_vents) {
    int32_t *cur = waypoints;
    uint32_t *cur_cell = (uint32_t *)(uintptr_t)cur[0];
    int32_t *vent_stack[20];
    uint8_t *edges_limit = (uint8_t *)G_PTR(0x0049DBA0u) + nav_buf_capacity() - 0x40u;

    while (cur_cell != NULL) {
        ((uint8_t *)cur)[0x14] = 0;
        cur[9] = (int32_t)(uintptr_t)edges_out;
        ((uint8_t *)cur)[0x15] = 0;
        uint32_t cx = ((uint8_t *)cur)[0x16];
        uint32_t cy = ((uint8_t *)cur)[0x17];

        if (has_vents == 0) {
            int32_t *other = (int32_t *)G_PTR(0x0049DBA0u);
            while (other[0] != 0) {
                if ((uint32_t *)(uintptr_t)other[0] != cur_cell &&
                    reimpl_Nav_CanConnectWaypoints(cur_cell, (int32_t)cx, (int32_t)cy,
                                                   (int32_t)((uint8_t *)other)[0x16],
                                                   (int32_t)((uint8_t *)other)[0x17], 1u) != 0) {
                    if ((uint8_t *)(edges_out + 7) > edges_limit) {
                        return (int32_t *)(edges_limit + 0x40u);
                    }
                    int32_t dx = (int32_t)((uint8_t *)other)[0x16] - (int32_t)cx;
                    int32_t dy = (int32_t)((uint8_t *)other)[0x17] - (int32_t)cy;
                    edges_out[0] = (int32_t)(uintptr_t)other;
                    edges_out[3] = 0;
                    edges_out[5] = dx;
                    edges_out[6] = dy;
                    edges_out[1] = nav_edge_dist_tiles(dx, dy);
                    uint32_t ang = CALL_ATAN2(dy * -0x10000, dx * 0x10000);
                    edges_out[4] = (int32_t)((ang & 0xFF0000u) >> 16);
                    ((uint8_t *)cur)[0x14]++;
                    edges_out += 7;
                }
                other += 0xB;
            }
        } else {
            int32_t **vsp = vent_stack;
            int32_t *other = (int32_t *)G_PTR(0x0049DBA0u);
            while (other[0] != 0) {
                if ((uint32_t *)(uintptr_t)other[0] != cur_cell) {
                    uint8_t f1 = ((uint8_t *)cur)[0x18];
                    uint8_t f2 = ((uint8_t *)other)[0x18];
                    if (((f1 & f2 & 0x10u) != 0) &&
                        reimpl_Nav_CanConnectWaypoints(cur_cell, (int32_t)cx, (int32_t)cy,
                                                       (int32_t)((uint8_t *)other)[0x16],
                                                       (int32_t)((uint8_t *)other)[0x17], 1u) != 0) {
                        if ((uint8_t *)(edges_out + 7) > edges_limit) {
                            return (int32_t *)(edges_limit + 0x40u);
                        }
                        int32_t dx = (int32_t)((uint8_t *)other)[0x16] - (int32_t)cx;
                        int32_t dy = (int32_t)((uint8_t *)other)[0x17] - (int32_t)cy;
                        edges_out[0] = (int32_t)(uintptr_t)other;
                        edges_out[3] = 0;
                        edges_out[5] = dx;
                        edges_out[6] = dy;
                        edges_out[1] = nav_edge_dist_tiles(dx, dy);
                        uint32_t ang = CALL_ATAN2(dy * -0x10000, dx * 0x10000);
                        edges_out[4] = (int32_t)((ang & 0xFF0000u) >> 16);
                        ((uint8_t *)cur)[0x14]++;
                        edges_out += 7;
                    }
                    if (((f1 & f2 & 8u) != 0) &&
                        reimpl_Nav_CanConnectWaypoints(cur_cell, (int32_t)cx, (int32_t)cy,
                                                       (int32_t)((uint8_t *)other)[0x16],
                                                       (int32_t)((uint8_t *)other)[0x17], 0x100000u) != 0) {
                        if (vsp < vent_stack + 20) *vsp++ = other;
                    }
                }
                other += 0xB;
            }
            while (vsp != vent_stack) {
                int32_t *vother = *--vsp;
                if ((uint8_t *)(edges_out + 7) > edges_limit) {
                    return (int32_t *)(edges_limit + 0x40u);
                }
                int32_t dx = (int32_t)((uint8_t *)vother)[0x16] - (int32_t)cx;
                int32_t dy = (int32_t)((uint8_t *)vother)[0x17] - (int32_t)cy;
                edges_out[0] = (int32_t)(uintptr_t)vother;
                edges_out[5] = dx;
                edges_out[6] = dy;
                int32_t dist = nav_edge_dist_tiles(dx, dy);
                edges_out[1] = dist;
                edges_out[2] = dist;
                edges_out[3] = dist;
                uint32_t ang = CALL_ATAN2(dy * -0x10000, dx * 0x10000);
                edges_out[4] = (int32_t)((ang & 0xFF0000u) >> 16);
                ((uint8_t *)cur)[0x15]++;
                edges_out += 7;
            }
        }
        cur += 0xB;
        cur_cell = (uint32_t *)(uintptr_t)cur[0];
    }
    return edges_out;
}

static AbSlot *s_ab_Nav_BuildWaypointEdges;
static int32_t *__cdecl ab_Nav_BuildWaypointEdges(int32_t *waypoints, int32_t *edges_out, int8_t has_vents) {
    int full = 0;
    if (!ab_enter(s_ab_Nav_BuildWaypointEdges, &full))
        return reimpl_Nav_BuildWaypointEdges(waypoints, edges_out, has_vents);
    ab_track_ptr(G_PTR(0x0049DBA0u), 0x7EE0u);
    ab_before_orig(s_ab_Nav_BuildWaypointEdges, full);
    int32_t *ro = ((int32_t *(__cdecl *)(int32_t *, int32_t *, int8_t))0x0041C800u)(waypoints, edges_out, has_vents);
    ab_after_orig(s_ab_Nav_BuildWaypointEdges, full);
    int32_t *rr = reimpl_Nav_BuildWaypointEdges(waypoints, edges_out, has_vents);
    ab_after_reimpl(s_ab_Nav_BuildWaypointEdges, full, (uint32_t)(uintptr_t)ro, (uint32_t)(uintptr_t)rr);
    return rr;
}

/* =========================================================================
 * @va 0x0041D430 @name Nav_UpdateWaypointCosts @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Nav_UpdateWaypointCosts(int32_t *waypoints, uint32_t block_mask) {
    uint32_t *cell = (uint32_t *)(uintptr_t)waypoints[0];
    while (cell != NULL) {
        int32_t *edge = (int32_t *)(uintptr_t)waypoints[9];
        int32_t count = (int32_t)((uint8_t *)waypoints)[0x14] + (int32_t)((uint8_t *)waypoints)[0x15];
        while (count != 0) {
            int32_t cost = reimpl_Nav_SampleEdgeCost(cell, edge[5], edge[6], block_mask);
            if (cost == 0xFFFFFF) {
                edge[3] = 0xFFFFFF;
                edge[2] = 0xFFFFFF;
            } else {
                edge[3] = edge[1] + cost;
                edge[2] = edge[1];
            }
            edge += 7;
            count--;
        }
        if ((*cell & block_mask) == 0) {
            waypoints[2] = (int32_t)((*cell & 0x7F00u) >> 8);
            waypoints[3] = 0;
        } else {
            waypoints[2] = 0xFFFFFF;
            waypoints[3] = 0xFFFFFF;
        }
        waypoints += 0xB;
        cell = (uint32_t *)(uintptr_t)waypoints[0];
    }
}

static AbSlot *s_ab_Nav_UpdateWaypointCosts;
static void __cdecl ab_Nav_UpdateWaypointCosts(int32_t *waypoints, uint32_t block_mask) {
    int full = 0;
    if (!ab_enter(s_ab_Nav_UpdateWaypointCosts, &full)) {
        reimpl_Nav_UpdateWaypointCosts(waypoints, block_mask);
        return;
    }
    ab_track_ptr(G_PTR(0x0049DBA0u), 0x7EE0u);
    ab_before_orig(s_ab_Nav_UpdateWaypointCosts, full);
    ((void (__cdecl *)(int32_t *, uint32_t))0x0041D430u)(waypoints, block_mask);
    ab_after_orig(s_ab_Nav_UpdateWaypointCosts, full);
    reimpl_Nav_UpdateWaypointCosts(waypoints, block_mask);
    ab_after_reimpl(s_ab_Nav_UpdateWaypointCosts, full, 0, 0);
}

/* =========================================================================
 * @va 0x0041D4E0 @name Nav_SampleEdgeCost @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Nav_SampleEdgeCost(uint32_t *hulk_ptr, int32_t dx, int32_t dy, uint32_t block_mask) {
    int32_t sum = 0;
    int32_t step_major, step_minor;
    if (dx < 0) { dx = -dx; step_major = -1; } else { step_major = 1; }
    if (dy < 0) { dy = -dy; step_minor = -G_I32(0x0046050Cu); } else { step_minor = G_I32(0x0046050Cu); }

    int32_t major = dx, minor = dy;
    if (dx < dy) {
        int32_t tmp = step_major;
        step_major = step_minor;
        step_minor = tmp;
        major = dy;
        minor = dx;
    }

    int32_t err = major >> 1;
    int32_t rem = major;
    if (minor == 0 && major == 1) return 0;

    for (;;) {
        err += minor;
        hulk_ptr += step_major;
        if (major <= err) {
            if ((*hulk_ptr & block_mask) != 0) return 0xFFFFFF;
            err -= major;
            sum += (int32_t)((*hulk_ptr & 0x7F00u) >> 1);
            hulk_ptr += step_minor;
        }
        if (rem - 1 == 0) break;
        if ((*hulk_ptr & block_mask) != 0) return 0xFFFFFF;
        sum += (int32_t)(*hulk_ptr & 0x7F00u);
        rem--;
    }
    return sum >> 8;
}
AB_WRAP_R4(0x0041D4E0u, Nav_SampleEdgeCost, int32_t, uint32_t *, int32_t, int32_t, uint32_t)

/* =========================================================================
 * @va 0x0041D5D0 @name Nav_CanConnectWaypoints @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Nav_CanConnectWaypoints(
    uint32_t *hulk_ptr, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t block_mask)
{
    int32_t step_major, step_minor;
    int32_t dx, dy;
    if (x1 < x0) { step_major = -1; dx = x0 - x1; } else { step_major = 1; dx = x1 - x0; }
    if (y1 < y0) { step_minor = -G_I32(0x0046050Cu); dy = y0 - y1; } else { step_minor = G_I32(0x0046050Cu); dy = y1 - y0; }

    int32_t major = dx, minor = dy;
    if (dx < dy) {
        int32_t tmp = step_major;
        step_major = step_minor;
        step_minor = tmp;
        major = dy;
        minor = dx;
    }

    int32_t err = major >> 1;
    if (minor == 0 && major == 1) return 1;
    if (major > 0x14) return 0;

    int32_t rem = major - 1;
    for (;;) {
        err += minor;
        hulk_ptr += step_major;
        if (major <= err) {
            if ((*hulk_ptr & (block_mask | 0x800000u)) != 0) return 0;
            if ((block_mask & 1u) != 0) {
                int32_t aux_off = G_I32(0x0049DBB4u) * 4;
                if ((((uint8_t *)hulk_ptr)[aux_off + 3] & 3u) != 0) {
                    uint32_t *prev = hulk_ptr - step_major;
                    if ((((uint8_t *)prev)[aux_off + 3] & 3u) != 0) {
                        if (CALL_DOOR_BETWEEN((int32_t)(uintptr_t)hulk_ptr, (int32_t)(uintptr_t)prev) != NULL)
                            return 0;
                    }
                    uint32_t *next = hulk_ptr + step_minor;
                    if ((((uint8_t *)next)[G_I32(0x0049DBB4u) * 4 + 3] & 3u) != 0) {
                        if (CALL_DOOR_BETWEEN((int32_t)(uintptr_t)hulk_ptr, (int32_t)(uintptr_t)next) != NULL)
                            return 0;
                    }
                }
            }
            err -= major;
            hulk_ptr += step_minor;
        }
        if (rem == 0) break;
        if ((*hulk_ptr & (block_mask | 0x800000u)) != 0) return 0;
        rem--;
    }
    return 1;
}
AB_WRAP_R6(0x0041D5D0u, Nav_CanConnectWaypoints, uint8_t, uint32_t *, int32_t, int32_t, int32_t, int32_t, uint32_t)

/* =========================================================================
 * @va 0x0041D740 @name Grid_CheckEntityLOS @status VERIFIED_AB
 * ========================================================================= */
static uint8_t __cdecl reimpl_Grid_CheckEntityLOS(
    uint32_t *ent, int32_t tx, int32_t ty, uint32_t block_mask, int32_t door_mode)
{
    if (ent[3] == 0) return 0;
    int32_t sx = (int32_t)ent[1] >> 16;
    int32_t sy = (int32_t)ent[2] >> 16;
    int32_t dx = tx >> 16;
    int32_t dy = ty >> 16;

    if (reimpl_Grid_CheckLineOfSight((uint32_t *)(uintptr_t)ent[3], sx, sy, dx, dy, block_mask, door_mode) == 0)
        return 0;

    int32_t adj_x = sx;
    int32_t adj_y = sy;
    switch (ent[0] & 0xC0u) {
    case 0x00u: adj_x = sx + 1; adj_y = sy - 1; break;
    case 0x40u: adj_x = sx + 1; adj_y = sx + 1; break; /* original binary sets both to sx + 1 (0x0041D7CA) */
    case 0x80u: adj_x = sx - 1; adj_y = sy + 1; break;
    case 0xC0u: adj_x = sx - 1; adj_y = sy - 1; break;
    }

    if (ent[4] != 0 &&
        reimpl_Grid_CheckLineOfSight((uint32_t *)(uintptr_t)ent[4], adj_x, sy, dx, dy, block_mask, door_mode) == 0)
        return 0;
    if (ent[5] != 0 &&
        reimpl_Grid_CheckLineOfSight((uint32_t *)(uintptr_t)ent[5], sx, adj_y, dx, dy, block_mask, door_mode) == 0)
        return 0;
    if (ent[6] != 0 &&
        reimpl_Grid_CheckLineOfSight((uint32_t *)(uintptr_t)ent[6], adj_x, adj_y, dx, dy, block_mask, door_mode) == 0)
        return 0;
    return 1;
}
AB_WRAP_R5(0x0041D740u, Grid_CheckEntityLOS, uint8_t, uint32_t *, int32_t, int32_t, uint32_t, int32_t)

/* =========================================================================
 * @va 0x0041D980 @name Grid_CheckLineOfSight @status VERIFIED_AB
 * ========================================================================= */
static int los_door_blocks(uint32_t *door, int32_t door_mode) {
    switch (door_mode) {
    case 0: return (*door & 0x801000u) == 0;
    case 1: return (*door & 0x840000u) == 0;
    case 2: return 1;
    case 3: return (*door & 0x800000u) == 0;
    default: return 0;
    }
}

static uint8_t __cdecl reimpl_Grid_CheckLineOfSight(
    uint32_t *hulk_ptr, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
    uint32_t block_mask, int32_t door_mode)
{
    int32_t step_major, step_minor;
    int32_t dx, dy;
    if (x1 < x0) { step_major = -1; dx = x0 - x1; } else { step_major = 1; dx = x1 - x0; }
    if (y1 < y0) { step_minor = -G_I32(0x0046050Cu); dy = y0 - y1; } else { step_minor = G_I32(0x0046050Cu); dy = y1 - y0; }

    int32_t major = dx, minor = dy;
    if (dx < dy) {
        int32_t tmp = step_major;
        step_major = step_minor;
        step_minor = tmp;
        major = dy;
        minor = dx;
    }

    int32_t err = major >> 1;
    if ((block_mask & 8u) == 0) {
        if (major == 1) return 1;
        int32_t rem = major - 1;
        if (rem > 0) {
            for (;;) {
                hulk_ptr += step_major;
                err += minor;
                if (major <= err) {
                    G_SET_PTR(0x0049DBA4u, hulk_ptr);
                    if ((*hulk_ptr & block_mask) != 0) return 0;
                    err -= major;
                    hulk_ptr += step_minor;
                }
                G_SET_PTR(0x0049DBA4u, hulk_ptr);
                if ((*hulk_ptr & block_mask) != 0) return 0;
                rem--;
                if (rem < 1) return 1;
            }
        }
    } else {
        uint32_t non_door_mask = block_mask & 0xFFFFFFF7u;
        for (int32_t rem = major; rem > 0; --rem) {
            err += minor;
            uint32_t *p1 = hulk_ptr + step_major;
            uint32_t *p2 = p1;
            if (major <= err) {
                uint32_t v = *p1;
                G_SET_PTR(0x0049DBA4u, p1);
                if ((non_door_mask & v) != 0) return 0;
                if ((block_mask & v & 8u) != 0) {
                    uint32_t *door = CALL_DOOR_BETWEEN((int32_t)(uintptr_t)p1, (int32_t)(uintptr_t)hulk_ptr);
                    if (door != NULL && los_door_blocks(door, door_mode)) return 0;
                }
                err -= major;
                p2 = p1 + step_minor;
                hulk_ptr = p1;
            }
            uint32_t v2 = *p2;
            G_SET_PTR(0x0049DBA4u, p2);
            if (rem > 1 && (non_door_mask & v2) != 0) return 0;
            if ((block_mask & v2 & 8u) != 0) {
                uint32_t *door = CALL_DOOR_BETWEEN((int32_t)(uintptr_t)p2, (int32_t)(uintptr_t)hulk_ptr);
                if (door != NULL && los_door_blocks(door, door_mode)) return 0;
            }
            hulk_ptr = p2;
        }
    }
    return 1;
}
AB_WRAP_R7(0x0041D980u, Grid_CheckLineOfSight, uint8_t, uint32_t *, int32_t, int32_t, int32_t, int32_t, uint32_t, int32_t)

/* =========================================================================
 * @va 0x0041DC00 @name Nav_FindPath @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Nav_FindPath(
    uint8_t start_dir, void *ent_src_p, void *ent_dst_p, void *out_wp_p,
    uint8_t cost_mode, int8_t turn_penalty, int8_t allow_vents)
{
    uint8_t *ent_src = (uint8_t *)ent_src_p;
    uint8_t *ent_dst = (uint8_t *)ent_dst_p;
    uint8_t *out_wp  = (uint8_t *)out_wp_p;
    int32_t *dyn_wp = (int32_t *)G_PTR(0x0049DB6Cu);
    if (turn_penalty == 0) {
        if (G_U8(0x004A2814u) == 0) return 5;
    } else {
        if (G_U8(0x004A27DCu) == 0) return 5;
    }

    if (G_U8(0x004A284Cu) == 0) {
        if (G_I32(0x0049DB7Cu) > 1000) return 5;
    } else {
        if (G_I32(0x0049DB7Cu) > 500) return 5;
    }

    uint32_t *src_cell = (uint32_t *)(uintptr_t)(*(uint32_t *)(ent_src + 0x0C));
    uint32_t *dst_cell = (uint32_t *)(uintptr_t)(*(uint32_t *)(ent_dst + 0x0C));
    if (dst_cell == src_cell) return 4;

    uint32_t block_mask = (turn_penalty != 0) ? 0x80u : 0x40u;
    G_U8(0x0049DB78u) = cost_mode;
    G_U32(0x0049DB58u) = (turn_penalty != 0) ? 1u : 0u;

    int32_t *dst_node = dyn_wp + 0xB;
    dyn_wp[0] = (int32_t)(uintptr_t)src_cell;
    ((uint8_t *)dyn_wp)[0x16] = (uint8_t)(*(uint32_t *)(ent_src + 4) >> 16);
    ((uint8_t *)dyn_wp)[0x17] = (uint8_t)(*(uint32_t *)(ent_src + 8) >> 16);

    if (allow_vents != 0) {
        uint8_t flags = 0x10u;
        if ((*src_cell & 0x100000u) == 0) {
            flags = ((G_U8(0x00472929u) & 8u) != 0) ? 0x38u : 0x18u;
        }
        if ((*src_cell & 1u) != 0) flags &= 0xEFu;
        ((uint8_t *)dyn_wp)[0x18] = flags;
    }

    int32_t *term_node;
    if ((*dst_cell & 0x800000u) == 0) {
        dst_node[0] = (int32_t)(uintptr_t)dst_cell;
        term_node = dyn_wp + 0x16;
        ((uint8_t *)dyn_wp)[0x42] = (uint8_t)(*(uint32_t *)(ent_dst + 4) >> 16);
        ((uint8_t *)dyn_wp)[0x43] = (uint8_t)(*(uint32_t *)(ent_dst + 8) >> 16);
        ((uint8_t *)dyn_wp)[0x44] = 0x10u;
    } else {
        int32_t *found = CALL_FIND_NODE((int32_t)(uintptr_t)dst_cell);
        term_node = dst_node;
        dst_node = found;
    }
    term_node[0] = 0;

    if (term_node != (int32_t *)G_PTR(0x0049DB6Cu)) {
        reimpl_Nav_BuildWaypointEdges((int32_t *)G_PTR(0x0049DB6Cu), (int32_t *)G_PTR(0x0049E3B0u), allow_vents);
        reimpl_Nav_UpdateWaypointCosts((int32_t *)G_PTR(0x0049DB6Cu), block_mask);
    }

    int32_t *n = (int32_t *)G_PTR(0x0049DBA0u);
    while (n[0] != 0) {
        n[1] = 0xFFFFFF;
        ((uint8_t *)n)[0x18] &= 0xF9u;
        n += 0xB;
    }

    ((uint8_t *)dyn_wp)[0x18] |= 2u;
    dyn_wp[1] = 0;
    dyn_wp[8] = 0;
    dyn_wp[10] = 0;
    ((uint8_t *)dyn_wp)[0x19] = start_dir;
    dyn_wp[2] = 0;

    ((uint8_t *)dst_node)[0x18] |= 4u;
    dst_node[1] = 0;
    dst_node[8] = 0;
    dst_node[10] = 0;
    dst_node[2] = 0;

    G_I32(0x0049DB8Cu) = 0;
    G_U8(0x0049E398u) = 0;
    int32_t *q0 = (int32_t *)G_PTR(0x0049DB48u);
    G_SET_PTR(0x0049E3ACu, q0);
    G_I32(0x0049DB5Cu) = 0xFFFFFF;
    G_SET_PTR(0x0049DB60u, NULL);
    G_SET_PTR(0x0049DB74u, q0 + 0xA0);

    reimpl_Nav_ExpandNode((int32_t)(uintptr_t)dyn_wp, allow_vents);
    uint32_t saved_turn = G_U32(0x0049DB58u);
    if (G_U8(0x0049E398u) == 0) {
        G_U32(0x0049DB58u) = 0;
        reimpl_Nav_ExpandNode((int32_t)(uintptr_t)dst_node, allow_vents);
    }
    uint32_t qidx = 0;
    G_U32(0x0049DB58u) = saved_turn;

    const uint32_t *q_ptrs = (const uint32_t *)(uintptr_t)0x0049DB48u;
    while (G_U8(0x0049E398u) == 0) {
        int32_t *q_end = (int32_t *)G_PTR(0x0049E3ACu);
        int32_t *q_cur = (int32_t *)(uintptr_t)q_ptrs[qidx];
        if (q_end == q_cur) {
            G_U8(0x0049E398u) = 1;
        } else {
            qidx ^= 1u;
            int32_t *q_next = (int32_t *)(uintptr_t)q_ptrs[qidx];
            G_SET_PTR(0x0049E3ACu, q_next);
            G_SET_PTR(0x0049DB74u, q_next + 0xA0);
            for (; q_cur < q_end; ++q_cur) {
                reimpl_Nav_ExpandNode(*q_cur, allow_vents);
            }
        }
        int32_t countdown = G_I32(0x0049DB8Cu);
        if (countdown != 0) {
            countdown--;
            G_I32(0x0049DB8Cu) = countdown;
            if (countdown == 0) G_U8(0x0049E398u) = 1;
        }
    }

    int32_t best_cost = G_I32(0x0049DB5Cu);
    int32_t *best_edge = (int32_t *)G_PTR(0x0049DB60u);
    G_I32(0x0049DB70u) = best_cost;

    if (best_cost < 0xFFFFFF && best_edge != NULL) {
        uint32_t *target_node = (uint32_t *)(uintptr_t)best_edge[0];
        *(uint32_t *)(out_wp + 4) = ((uint32_t)((uint8_t *)target_node)[0x16] << 16) | 0x8000u;
        *(uint32_t *)(out_wp + 8) = ((uint32_t)((uint8_t *)target_node)[0x17] << 16) | 0x8000u;
        *(uint32_t *)(out_wp + 0x0C) = target_node[0];
        *(int32_t *)G_PTR(0x0049DB6Cu) = 0;
        if (allow_vents != 0) {
            CALL_CHECK_VENT((int32_t)(uintptr_t)dyn_wp, (int32_t)(uintptr_t)best_edge);
        }
        return 1;
    }

    *(int32_t *)G_PTR(0x0049DB6Cu) = 0;
    return 0;
}

static AbSlot *s_ab_Nav_FindPath;
static int32_t __cdecl ab_Nav_FindPath(
    uint8_t start_dir, void *ent_src, void *ent_dst, void *out_wp,
    uint8_t cost_mode, int8_t turn_penalty, int8_t allow_vents)
{
    int full = 0;
    if (!ab_enter(s_ab_Nav_FindPath, &full))
        return reimpl_Nav_FindPath(start_dir, ent_src, ent_dst, out_wp, cost_mode, turn_penalty, allow_vents);
    ab_track_ptr(out_wp, 0x10u);
    ab_track_ptr(G_PTR(0x0049DBA0u), 0x7EE0u);
    ab_track_ptr(G_PTR(0x0049DB48u), 0x280u);
    ab_track_ptr(G_PTR(0x0049DB4Cu), 0x280u);
    ab_before_orig(s_ab_Nav_FindPath, full);
    int32_t ro = ((int32_t (__cdecl *)(uint8_t, void *, void *, void *, uint8_t, int8_t, int8_t))(uintptr_t)0x0041DC00u)(
        start_dir, ent_src, ent_dst, out_wp, cost_mode, turn_penalty, allow_vents);
    ab_after_orig(s_ab_Nav_FindPath, full);
    int32_t rr = reimpl_Nav_FindPath(start_dir, ent_src, ent_dst, out_wp, cost_mode, turn_penalty, allow_vents);
    ab_after_reimpl(s_ab_Nav_FindPath, full, (uint32_t)ro, (uint32_t)rr);
    return rr;
}

/* =========================================================================
 * @va 0x0041DFA0 @name Nav_ExpandNode @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Nav_ExpandNode(int32_t node, int8_t allow_vents) {
    uint32_t count = *(uint8_t *)(uintptr_t)(node + 0x14);
    if (allow_vents != 0) count += *(uint8_t *)(uintptr_t)(node + 0x15);
    if (G_U8(0x00460164u) != 0) CALL_DEBUG_BREAK();

    int32_t base_cost = *(int32_t *)(uintptr_t)(node + 4);
    int32_t *edge = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(node + 0x24));
    uint8_t side = *(uint8_t *)(uintptr_t)(node + 0x18) & 6u;
    int32_t *first_edge = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(node + 0x28));
    int32_t parent = *(int32_t *)(uintptr_t)(node + 0x20);

    while (count != 0 && G_U8(0x0049E398u) == 0) {
        G_I32(0x0049DB7Cu) = G_I32(0x0049DB7Cu) + 1;
        int32_t next = edge[0];
        if (parent != next) {
            int32_t step_cost;
            if (G_U8(0x0049DB78u) == 0) {
                step_cost = *(int32_t *)(uintptr_t)(next + 8) + edge[3];
            } else {
                step_cost = edge[2] + *(int32_t *)(uintptr_t)(next + 0x0C);
            }
            int32_t total = base_cost + step_cost;
            uint32_t turn_pen = G_U32(0x0049DB58u);
            if (turn_pen != 0) {
                int32_t da = edge[4] - (int32_t)*(uint8_t *)(uintptr_t)(node + 0x19);
                if (da < 0) da = -da;
                if (da > 0x80) da = 0x100 - da;
                if (da > 0x20) {
                    total += (int32_t)turn_pen;
                    if (da > 0x60) total += (int32_t)turn_pen;
                }
            }

            if (((side ^ 6u) & *(uint8_t *)(uintptr_t)(next + 0x18)) == 0) {
                if (total < *(int32_t *)(uintptr_t)(next + 4)) {
                    *(int32_t *)(uintptr_t)(next + 4) = total;
                    *(int32_t *)(uintptr_t)(next + 0x20) = node;
                    *(uint8_t *)(uintptr_t)(next + 0x19) = (uint8_t)edge[4];
                    *(uint8_t *)(uintptr_t)(next + 0x18) |= side;
                    *(uint32_t *)(uintptr_t)(next + 0x28) = (uint32_t)(uintptr_t)(first_edge ? first_edge : edge);
                    int32_t *q_cur = (int32_t *)G_PTR(0x0049E3ACu);
                    if ((int32_t *)G_PTR(0x0049DB74u) == q_cur) {
                        CALL_DEBUG_BREAK();
                        G_U8(0x0049E398u) = 1;
                    } else {
                        *q_cur = next;
                        G_SET_PTR(0x0049E3ACu, q_cur + 1);
                    }
                    if (G_U8(0x00460164u) != 0) CALL_DEBUG_BREAK();
                }
            } else {
                int32_t overlap = (G_U8(0x0049DB78u) == 0)
                                ? *(int32_t *)(uintptr_t)(next + 8)
                                : *(int32_t *)(uintptr_t)(next + 0x0C);
                int32_t meet_cost = (total + *(int32_t *)(uintptr_t)(next + 4)) - overlap;
                if (meet_cost < G_I32(0x0049DB5Cu)) {
                    if (turn_pen != 0 && side == 4u) {
                        int32_t da = (int32_t)((uint32_t)edge[4] ^ 0x80u) - (int32_t)*(uint8_t *)(uintptr_t)(next + 0x19);
                        if (da < 0) da = -da;
                        if (da > 0x80) da = 0x100 - da;
                        if (da > 0x20) {
                            meet_cost += (int32_t)turn_pen;
                            if (da > 0x60) meet_cost += (int32_t)turn_pen;
                        }
                    }
                    if (meet_cost < G_I32(0x0049DB5Cu)) {
                        if (side == 4u) {
                            int32_t *fe = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(next + 0x28));
                            if (fe != NULL) G_SET_PTR(0x0049DB60u, fe);
                        } else {
                            G_SET_PTR(0x0049DB60u, first_edge ? first_edge : edge);
                        }
                        if (G_PTR(0x0049DB60u) != NULL) {
                            G_I32(0x0049DB5Cu) = meet_cost;
                            if (G_I32(0x0049DB8Cu) == 0) G_I32(0x0049DB8Cu) = 5;
                        }
                    }
                }
            }
        }
        edge += 7;
        count--;
    }
}

static AbSlot *s_ab_Nav_ExpandNode;
static void __cdecl ab_Nav_ExpandNode(int32_t node, int8_t allow_vents) {
    int full = 0;
    if (!ab_enter(s_ab_Nav_ExpandNode, &full)) {
        reimpl_Nav_ExpandNode(node, allow_vents);
        return;
    }
    ab_track_ptr(G_PTR(0x0049DBA0u), 0x7EE0u);
    ab_track_ptr(G_PTR(0x0049DB48u), 0x280u);
    ab_track_ptr(G_PTR(0x0049DB4Cu), 0x280u);
    ab_before_orig(s_ab_Nav_ExpandNode, full);
    ((void (__cdecl *)(int32_t, int8_t))0x0041DFA0u)(node, allow_vents);
    ab_after_orig(s_ab_Nav_ExpandNode, full);
    reimpl_Nav_ExpandNode(node, allow_vents);
    ab_after_reimpl(s_ab_Nav_ExpandNode, full, 0, 0);
}

/* =========================================================================
 * @va 0x0041EFA0 @name Math_InitSinTable @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Math_InitSinTable(void) {
    uint32_t *dst = (uint32_t *)CALL_MEM_ALLOC(0x400u, 0x40000000u);
    G_SET_PTR(0x0049D5A0u, dst);
    const uint32_t *src = (const uint32_t *)(uintptr_t)0x0049C610u;
    for (int i = 0; i < 0x100; ++i) {
        dst[i] = src[i & 0xFF];
    }
}
AB_WRAP_V0(0x0041EFA0u, Math_InitSinTable)

/* =========================================================================
 * @va 0x0041EFF0 @name Math_Atan2FixedUnused @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_Math_Atan2FixedUnused(int32_t dy, int32_t dx) {
    int32_t ay = (dy < 0) ? -dy : dy;
    int32_t ax = (dx < 0) ? -dx : dx;
    const int8_t *tbl = (const int8_t *)(uintptr_t)0x00460358u;
    if (ay <= ax) {
        int32_t idx = (ay << 8) / ax;
        if (dx >= 0) {
            if (dy < 0) return (0x100 - (int32_t)tbl[idx]) << 16;
            return (int32_t)tbl[idx] << 16;
        }
        if (dy < 0) return ((int32_t)tbl[idx] + 0x80) << 16;
        return (0x80 - (int32_t)tbl[idx]) << 16;
    }
    int32_t idx = (ax << 8) / ay;
    if (dx >= 0) {
        if (dy < 0) return ((int32_t)tbl[idx] + 0xC0) << 16;
        return (0x40 - (int32_t)tbl[idx]) << 16;
    }
    if (dy < 0) return (0xC0 - (int32_t)tbl[idx]) << 16;
    return ((int32_t)tbl[idx] + 0x40) << 16;
}
AB_WRAP_R2(0x0041EFF0u, Math_Atan2FixedUnused, int32_t, int32_t, int32_t)

/* =========================================================================
 * @va 0x00421BF0 @name Move_UpdateOverlappedTiles @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Move_UpdateOverlappedTiles(int32_t ent, int32_t radius, int32_t corner_radius) {
    int32_t base_ptr = *(int32_t *)(uintptr_t)(ent + 0x0C);
    uint32_t x = *(uint32_t *)(uintptr_t)(ent + 4);
    *(int32_t *)(uintptr_t)(ent + 0x10) = 0;
    *(int32_t *)(uintptr_t)(ent + 0x14) = 0;
    *(int32_t *)(uintptr_t)(ent + 0x18) = 0;

    int corner_hits = 0;
    int edge_hits = 0;
    int32_t diag_delta = 0;
    int32_t dist_x = 0;

    if ((((uint32_t)(x + (uint32_t)radius) ^ x) & 0xFFFF0000u) != 0) {
        if ((((uint32_t)(x + (uint32_t)corner_radius) ^ x) & 0xFFFF0000u) != 0) corner_hits = 1;
        diag_delta = 1;
        edge_hits = 1;
        dist_x = (int32_t)(((x & 0xFFFF0000u) - x) + 0x10000u);
        *(int32_t *)(uintptr_t)(ent + 0x10) = base_ptr + 4;
    } else if ((((uint32_t)(x - (uint32_t)radius) ^ x) & 0xFFFF0000u) != 0) {
        if ((((uint32_t)(x - (uint32_t)corner_radius) ^ x) & 0xFFFF0000u) != 0) corner_hits = 1;
        diag_delta = -1;
        edge_hits = 1;
        dist_x = (int32_t)(x - (x & 0xFFFF0000u));
        *(int32_t *)(uintptr_t)(ent + 0x10) = base_ptr - 4;
    }

    uint32_t y = *(uint32_t *)(uintptr_t)(ent + 8);
    int32_t dist_y = edge_hits;
    int32_t map_w = G_I32(0x0046050Cu);

    if ((((uint32_t)(y + (uint32_t)radius) ^ y) & 0xFFFF0000u) != 0) {
        if ((((uint32_t)(y + (uint32_t)corner_radius) ^ y) & 0xFFFF0000u) != 0) corner_hits++;
        diag_delta += map_w;
        edge_hits++;
        *(int32_t *)(uintptr_t)(ent + 0x14) = base_ptr + map_w * 4;
        dist_y = (int32_t)(((y & 0xFFFF0000u) - y) + 0x10000u);
    } else if ((((uint32_t)(y - (uint32_t)radius) ^ y) & 0xFFFF0000u) != 0) {
        if ((((uint32_t)(y - (uint32_t)corner_radius) ^ y) & 0xFFFF0000u) != 0) corner_hits++;
        diag_delta -= map_w;
        edge_hits++;
        *(int32_t *)(uintptr_t)(ent + 0x14) = base_ptr - map_w * 4;
        dist_y = (int32_t)(y - (y & 0xFFFF0000u));
    }

    if (corner_hits != 0) {
        if (corner_hits == 2) {
            *(int32_t *)(uintptr_t)(ent + 0x18) = base_ptr + diag_delta * 4;
            return;
        }
        if (corner_hits == 1 && edge_hits == 2) {
            int32_t sy = CALL_MUL16(dist_y, dist_y);
            int32_t sx = CALL_MUL16(dist_x, dist_x);
            int32_t sum = sy + sx;
            double d = sqrt((double)sum * G_F64(0x00459088u)) * G_F64(0x00459090u);
            if ((int32_t)d < radius) {
                *(int32_t *)(uintptr_t)(ent + 0x18) = base_ptr + diag_delta * 4;
            }
        }
    }
}

static AbSlot *s_ab_Move_UpdateOverlappedTiles;
static void __cdecl ab_Move_UpdateOverlappedTiles(int32_t ent, int32_t radius, int32_t corner_radius) {
    int full = 0;
    if (!ab_enter(s_ab_Move_UpdateOverlappedTiles, &full)) {
        reimpl_Move_UpdateOverlappedTiles(ent, radius, corner_radius);
        return;
    }
    ab_track_ptr((void *)(uintptr_t)ent, 0x1Cu);
    ab_before_orig(s_ab_Move_UpdateOverlappedTiles, full);
    ((void (__cdecl *)(int32_t, int32_t, int32_t))0x00421BF0u)(ent, radius, corner_radius);
    ab_after_orig(s_ab_Move_UpdateOverlappedTiles, full);
    reimpl_Move_UpdateOverlappedTiles(ent, radius, corner_radius);
    ab_after_reimpl(s_ab_Move_UpdateOverlappedTiles, full, 0, 0);
}

/* =========================================================================
 * @va 0x00429720 @name Math_InitSinCosTables @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Math_InitSinCosTables(void) {
    int32_t *cos_tbl = (int32_t *)(uintptr_t)0x0049C0C0u;
    int32_t *sin_tbl = (int32_t *)(uintptr_t)0x0049C610u;
    const double c1 = G_F64(0x00459098u);
    const double c2 = G_F64(0x004590A0u);
    const double c3 = G_F64(0x004590A8u);
    for (int i = 0; i < 0x100; ++i) {
        long double ang = ((long double)i * (long double)c1) * (long double)c2;
        long double cv, sv;
#ifdef _MSC_VER
        cv = cos((double)ang);
        sv = sin((double)ang);
#else
        __asm__ volatile ("fcos" : "=t"(cv) : "0"(ang));
        __asm__ volatile ("fsin" : "=t"(sv) : "0"(ang));
#endif
        cos_tbl[i] = (int32_t)(cv * (long double)c3);
        sin_tbl[i] = (int32_t)(sv * (long double)c3);
    }
    return 0;
}
AB_WRAP_R0(0x00429720u, Math_InitSinCosTables, uint32_t)

/* =========================================================================
 * @va 0x00439484 @name Math_RotateYAndProjectPoints @status VERIFIED_AB
 * ========================================================================= */
static inline int32_t mul_shrd16(int32_t a, int32_t b) {
    int64_t p = (int64_t)a * (int64_t)b;
    return (int32_t)((uint64_t)p >> 16);
}

static void __cdecl reimpl_Math_RotateYAndProjectPoints(
    int32_t *pts_in_out, int32_t *pts_proj_out, int32_t sinY, int32_t cosY, int32_t count)
{
    for (int32_t i = 0; i < count; ++i) {
        int32_t x = pts_in_out[0];
        int32_t y = pts_in_out[1];
        int32_t z = pts_in_out[2];

        int32_t nz = mul_shrd16(cosY, z) + mul_shrd16(sinY, x);
        int32_t nx = mul_shrd16(cosY, x) + mul_shrd16(-sinY, z);

        pts_in_out[0] = nx;
        pts_in_out[2] = nz;

        if (nz < 0 || ((uint32_t)nz & 0xFFFF0000u) == 0) {
            pts_proj_out[0] = nx;
            pts_proj_out[1] = y;
            pts_proj_out[2] = nz;
        } else {
            int32_t inv_z = (int32_t)(0x10000000000LL / (int64_t)nz);
            pts_proj_out[0] = mul_shrd16(nx, inv_z);
            pts_proj_out[1] = mul_shrd16(y, inv_z);
            pts_proj_out[2] = nz;
        }
        pts_in_out += 3;
        pts_proj_out += 3;
    }
}

static AbSlot *s_ab_Math_RotateYAndProjectPoints;
static void __cdecl ab_Math_RotateYAndProjectPoints(
    int32_t *pts_in_out, int32_t *pts_proj_out, int32_t sinY, int32_t cosY, int32_t count)
{
    int full = 0;
    if (!ab_enter(s_ab_Math_RotateYAndProjectPoints, &full)) {
        reimpl_Math_RotateYAndProjectPoints(pts_in_out, pts_proj_out, sinY, cosY, count);
        return;
    }
    size_t bytes = (count > 0) ? (size_t)count * 12u : 0u;
    ab_track_ptr(pts_in_out, bytes);
    ab_track_ptr(pts_proj_out, bytes);
    ab_before_orig(s_ab_Math_RotateYAndProjectPoints, full);
    ((void (__cdecl *)(int32_t *, int32_t *, int32_t, int32_t, int32_t))0x00439484u)(
        pts_in_out, pts_proj_out, sinY, cosY, count);
    ab_after_orig(s_ab_Math_RotateYAndProjectPoints, full);
    reimpl_Math_RotateYAndProjectPoints(pts_in_out, pts_proj_out, sinY, cosY, count);
    ab_after_reimpl(s_ab_Math_RotateYAndProjectPoints, full, 0, 0);
}

/* =========================================================================
 * @va 0x0043951A @name Math_RotateYXAndProjectPoints @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Math_RotateYXAndProjectPoints(
    int32_t *pts_in_out, int32_t *pts_proj_out,
    int32_t sinY, int32_t cosY, int32_t sinX, int32_t cosX, int32_t count)
{
    for (int32_t i = 0; i < count; ++i) {
        int32_t x = pts_in_out[0];
        int32_t y = pts_in_out[1];
        int32_t z = pts_in_out[2];

        int32_t z1 = mul_shrd16(cosY, z) + mul_shrd16(sinY, x);
        int32_t nx = mul_shrd16(cosY, x) + mul_shrd16(-sinY, z);
        pts_in_out[0] = nx;
        pts_in_out[2] = z1;

        /* Original 0x0043957A writes ny to [ESI+4] before computing nz using [ESI+4]. */
        int32_t ny = mul_shrd16(sinX, z1) + mul_shrd16(cosX, y);
        pts_in_out[1] = ny;
        int32_t nz = mul_shrd16(cosX, z1) + mul_shrd16(-sinX, ny);
        pts_in_out[2] = nz;

        if (nz < 0 || ((uint32_t)nz & 0xFFFF0000u) == 0) {
            pts_proj_out[0] = nx;
            pts_proj_out[1] = ny;
            pts_proj_out[2] = nz;
        } else {
            int32_t inv_z = (int32_t)(0x10000000000LL / (int64_t)nz);
            pts_proj_out[0] = mul_shrd16(nx, inv_z);
            pts_proj_out[1] = mul_shrd16(ny, inv_z);
            pts_proj_out[2] = nz;
        }
        pts_in_out += 3;
        pts_proj_out += 3;
    }
}

static AbSlot *s_ab_Math_RotateYXAndProjectPoints;
static void __cdecl ab_Math_RotateYXAndProjectPoints(
    int32_t *pts_in_out, int32_t *pts_proj_out,
    int32_t sinY, int32_t cosY, int32_t sinX, int32_t cosX, int32_t count)
{
    int full = 0;
    if (!ab_enter(s_ab_Math_RotateYXAndProjectPoints, &full)) {
        reimpl_Math_RotateYXAndProjectPoints(pts_in_out, pts_proj_out, sinY, cosY, sinX, cosX, count);
        return;
    }
    size_t bytes = (count > 0) ? (size_t)count * 12u : 0u;
    ab_track_ptr(pts_in_out, bytes);
    ab_track_ptr(pts_proj_out, bytes);
    ab_before_orig(s_ab_Math_RotateYXAndProjectPoints, full);
    ((void (__cdecl *)(int32_t *, int32_t *, int32_t, int32_t, int32_t, int32_t, int32_t))0x0043951Au)(
        pts_in_out, pts_proj_out, sinY, cosY, sinX, cosX, count);
    ab_after_orig(s_ab_Math_RotateYXAndProjectPoints, full);
    reimpl_Math_RotateYXAndProjectPoints(pts_in_out, pts_proj_out, sinY, cosY, sinX, cosX, count);
    ab_after_reimpl(s_ab_Math_RotateYXAndProjectPoints, full, 0, 0);
}

void reimpl_register_math_grid_b2b(void) {
    AB_REG(0x0041BE90u, Nav_AllocBuffers, 2);
    AB_REG(0x0041BEF0u, Grid_BuildMapAndNavGraph, 0);
    AB_REG(0x0041C800u, Nav_BuildWaypointEdges, 0);
    AB_REG(0x0041D430u, Nav_UpdateWaypointCosts, 0);
    AB_REG(0x0041D4E0u, Nav_SampleEdgeCost, 1);
    AB_REG(0x0041D5D0u, Nav_CanConnectWaypoints, 1);
    AB_REG(0x0041D740u, Grid_CheckEntityLOS, 0);
    AB_REG(0x0041D980u, Grid_CheckLineOfSight, 0);
    AB_REG(0x0041DC00u, Nav_FindPath, 0);
    AB_REG(0x0041DFA0u, Nav_ExpandNode, 0);
    AB_REG(0x0041EFA0u, Math_InitSinTable, 2);
    AB_REG(0x0041EFF0u, Math_Atan2FixedUnused, 1);
    AB_REG(0x00421BF0u, Move_UpdateOverlappedTiles, 1);
    AB_REG(0x00429720u, Math_InitSinCosTables, 0);
    AB_REG(0x00439484u, Math_RotateYAndProjectPoints, 1);
    AB_REG(0x0043951Au, Math_RotateYXAndProjectPoints, 1);
}
