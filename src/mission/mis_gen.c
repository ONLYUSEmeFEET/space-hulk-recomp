/*
 * mis_gen.c - Quest-Graph Space Hulk Procedural Mission Generator.
 */
#include "mission/mis_gen.h"
#include "mission/mis_autowall.h"
#include "mission/mis_validate.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Deterministic SplitMix64 PRNG */
typedef struct GenRng {
    uint64_t s;
} GenRng;

static uint32_t rng_u32(GenRng *r) {
    uint64_t z = (r->s += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return (uint32_t)((z ^ (z >> 31)) & 0xFFFFFFFFu);
}

static int32_t rng_range(GenRng *r, int32_t lo, int32_t hi) {
    if (hi <= lo) return lo;
    return lo + (int32_t)(rng_u32(r) % (uint32_t)(hi - lo + 1));
}

typedef struct GenRoom {
    int32_t x, y, w, h;
    int32_t cx, cy;
    int     role; /* 0=junction, 1=deploy, 2=objective, 3=extract */
} GenRoom;

static const char *k_arch_codes[MIS_GEN_ARCH_COUNT] = {
    "any", "cln", "ret", "del", "sel", "sab", "bos", "srv", "cop"
};

static const char *k_arch_names[MIS_GEN_ARCH_COUNT] = {
    "ANY MODE", "CLEANSE", "RETRIEVE", "DELIVER", "SEAL DOORS",
    "SABOTAGE", "BOSS HUNT", "SURVIVAL", "CO-OP RAID"
};

const char *mis_gen_archetype_name(MisGenArchetype a) {
    if ((int)a >= 0 && a < MIS_GEN_ARCH_COUNT) return k_arch_names[a];
    return "ANY MODE";
}

const char *mis_gen_size_name(MisGenSize s) {
    switch (s) {
    case MIS_GEN_SMALL:  return "SMALL (32X24)";
    case MIS_GEN_MEDIUM: return "MEDIUM (44X34)";
    case MIS_GEN_LARGE:  return "LARGE (56X44)";
    default:             return "MEDIUM (44X34)";
    }
}

const char *mis_gen_intensity_name(MisGenIntensity i) {
    switch (i) {
    case MIS_GEN_SKIRMISH: return "SKIRMISH";
    case MIS_GEN_STANDARD: return "STANDARD";
    case MIS_GEN_SWARM:    return "SWARM";
    default:               return "STANDARD";
    }
}

int mis_gen_format_title_from_filename(const char *filename, char *out, size_t out_sz) {
    if (!filename || !out || out_sz == 0) return 0;
    /* Expected pattern: rnd_<3c>_<1c>_<HEX>.mis */
    if (tolower((unsigned char)filename[0]) != 'r' ||
        tolower((unsigned char)filename[1]) != 'n' ||
        tolower((unsigned char)filename[2]) != 'd' ||
        filename[3] != '_') {
        return 0;
    }
    char code[4];
    code[0] = (char)tolower((unsigned char)filename[4]);
    code[1] = (char)tolower((unsigned char)filename[5]);
    code[2] = (char)tolower((unsigned char)filename[6]);
    code[3] = '\0';
    if (filename[7] != '_' || filename[9] != '_') return 0;

    const char *aname = "MISSION";
    for (int i = 1; i < MIS_GEN_ARCH_COUNT; ++i) {
        if (strcmp(code, k_arch_codes[i]) == 0) { aname = k_arch_names[i]; break; }
    }
    char sc = (char)tolower((unsigned char)filename[8]);
    const char *sz_lbl = (sc == 's') ? "SM" : (sc == 'l' ? "LG" : "MD");

    char seed_hex[16];
    size_t k = 0;
    const char *p = filename + 10;
    while (*p && *p != '.' && k + 1 < sizeof(seed_hex)) {
        seed_hex[k++] = (char)toupper((unsigned char)*p++);
    }
    seed_hex[k] = '\0';
    snprintf(out, out_sz, "RND %s (%s) #%s", aname, sz_lbl, seed_hex);
    return 1;
}

static void carve_tile(ShMisDoc *doc, int32_t x, int32_t y) {
    if (x < 2 || y < 2 || x >= doc->map_w - 2 || y >= doc->map_h - 2) return;
    doc->grid1[y * doc->map_w + x] &= ~MIS_G1_WALL;
}

static void carve_room(ShMisDoc *doc, const GenRoom *rm, int double_height) {
    for (int32_t y = rm->y; y < rm->y + rm->h; ++y) {
        for (int32_t x = rm->x; x < rm->x + rm->w; ++x) {
            carve_tile(doc, x, y);
            if (double_height) {
                doc->grid2[y * doc->map_w + x] |= MIS_G2_DOUBLE_HEIGHT;
            }
        }
    }
    /* Ceiling lamp in room center */
    doc->grid2[rm->cy * doc->map_w + rm->cx] |= MIS_G2_CEILING_LAMP;
}

static void carve_l_corridor(ShMisDoc *doc, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int horiz_first) {
    int32_t x = x0, y = y0;
    if (horiz_first) {
        while (x != x1) { carve_tile(doc, x, y); x += (x1 > x) ? 1 : -1; }
        carve_tile(doc, x, y);
        doc->grid2[y * doc->map_w + x] |= MIS_G2_CEILING_LAMP;
        while (y != y1) { carve_tile(doc, x, y); y += (y1 > y) ? 1 : -1; }
    } else {
        while (y != y1) { carve_tile(doc, x, y); y += (y1 > y) ? 1 : -1; }
        carve_tile(doc, x, y);
        doc->grid2[y * doc->map_w + x] |= MIS_G2_CEILING_LAMP;
        while (x != x1) { carve_tile(doc, x, y); x += (x1 > x) ? 1 : -1; }
    }
    carve_tile(doc, x1, y1);
}

static int rooms_overlap(const GenRoom *a, const GenRoom *b, int32_t pad) {
    return !(a->x + a->w + pad <= b->x || b->x + b->w + pad <= a->x ||
             a->y + a->h + pad <= b->y || b->y + b->h + pad <= a->y);
}

static int has_door_near(const ShMisDoc *doc, int32_t x, int32_t y) {
    for (int i = 0; i < MIS_MAX_DOORS; ++i) {
        if ((doc->doors[i].flags & 0x80000000u) == 0u) continue;
        int32_t dx = doc->doors[i].x - x;
        int32_t dy = doc->doors[i].y - y;
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dx + dy <= 2) return 1;
    }
    return 0;
}

static int try_generate_once(uint32_t seed, MisGenArchetype arch, MisGenSize sz,
                             uint32_t theme, MisGenIntensity inten, ShMisDoc *doc) {
    GenRng rng;
    rng.s = (uint64_t)seed ^ 0x517CC1B727220A95ULL;

    int32_t mw = 44, mh = 34;
    int target_rooms = 8;
    int target_portals = 6;
    if (sz == MIS_GEN_SMALL) {
        mw = 32; mh = 24; target_rooms = 6; target_portals = 4;
    } else if (sz == MIS_GEN_LARGE) {
        mw = 56; mh = 44; target_rooms = 10; target_portals = 8;
    }
    if (inten == MIS_GEN_SKIRMISH) target_portals = (target_portals > 3) ? target_portals - 2 : 2;
    if (inten == MIS_GEN_SWARM)    target_portals += 2;
    if (target_portals > 12) target_portals = 12;

    mis_init_blank(doc, mw, mh, theme);
    const MisThemeInfo *ti = mis_theme_info(theme);

    /* Wave pacing calibrated for diff=128 (0.75x..1.25x scaling) */
    doc->wave_params[0] = 1u;
    doc->wave_params[1] = (inten == MIS_GEN_SKIRMISH) ? 110u : (inten == MIS_GEN_SWARM ? 45u : 75u);
    doc->wave_params[2] = (inten == MIS_GEN_SKIRMISH) ? 95u  : (inten == MIS_GEN_SWARM ? 45u : 65u);
    doc->wave_params[3] = 0u;
    doc->wave_params[4] = (inten == MIS_GEN_SKIRMISH) ? 2u   : (inten == MIS_GEN_SWARM ? 4u  : 3u);
    doc->wave_params[5] = 1u;

    /* 1. Place non-overlapping rooms inside a 4-tile outer margin (leaves room for portal stubs) */
    GenRoom rooms[12];
    int rcnt = 0;

    if (arch == MIS_GEN_SURVIVAL) {
        /* Central command room + 4 perimeter chambers */
        rooms[0].w = 5; rooms[0].h = 5;
        rooms[0].x = mw / 2 - 2; rooms[0].y = mh / 2 - 2;
        rooms[0].cx = rooms[0].x + 2; rooms[0].cy = rooms[0].y + 2;
        rooms[0].role = 1;
        rcnt = 1;
    }

    for (int tries = 0; tries < 220 && rcnt < target_rooms; ++tries) {
        static const int32_t k_rw[4] = { 3, 5, 3, 5 };
        static const int32_t k_rh[4] = { 3, 3, 5, 5 };
        int shape = (int)(rng_u32(&rng) & 3u);
        GenRoom cand;
        cand.w = k_rw[shape];
        cand.h = k_rh[shape];
        if (rcnt == 0) { cand.w = 5; cand.h = 5; } /* Deployment bay comfortably holds 5 Marines */
        cand.x = rng_range(&rng, 4, mw - 4 - cand.w);
        cand.y = rng_range(&rng, 4, mh - 4 - cand.h);
        cand.cx = cand.x + cand.w / 2;
        cand.cy = cand.y + cand.h / 2;
        cand.role = 0;

        int bad = 0;
        for (int i = 0; i < rcnt; ++i) {
            if (rooms_overlap(&cand, &rooms[i], 3)) { bad = 1; break; }
        }
        if (!bad) rooms[rcnt++] = cand;
    }
    if (rcnt < 4) return -1;

    /* Assign roles: room 0 = Deploy, farthest room = Extraction, intermediate = Objectives */
    rooms[0].role = 1;
    int ext_idx = 1;
    int32_t best_d = -1;
    for (int i = 1; i < rcnt; ++i) {
        int32_t d = abs(rooms[i].cx - rooms[0].cx) + abs(rooms[i].cy - rooms[0].cy);
        if (d > best_d) { best_d = d; ext_idx = i; }
    }
    rooms[ext_idx].role = 3;

    /* Carve rooms (enable double height on big chambers in supported themes) */
    for (int i = 0; i < rcnt; ++i) {
        int dh = (ti->double_height && rooms[i].w >= 5 && rooms[i].h >= 5) ? 1 : 0;
        carve_room(doc, &rooms[i], dh);
    }

    /* 2. Connect rooms via Prim's MST + 1..2 tactical flanking loops (1-tile corridors) */
    int in_tree[12];
    memset(in_tree, 0, sizeof(in_tree));
    in_tree[0] = 1;
    for (int step = 1; step < rcnt; ++step) {
        int best_u = -1, best_v = -1;
        int32_t best_cost = 999999;
        for (int u = 0; u < rcnt; ++u) {
            if (!in_tree[u]) continue;
            for (int v = 0; v < rcnt; ++v) {
                if (in_tree[v]) continue;
                int32_t cost = abs(rooms[u].cx - rooms[v].cx) + abs(rooms[u].cy - rooms[v].cy);
                if (cost < best_cost) { best_cost = cost; best_u = u; best_v = v; }
            }
        }
        if (best_u < 0 || best_v < 0) break;
        in_tree[best_v] = 1;
        carve_l_corridor(doc, rooms[best_u].cx, rooms[best_u].cy,
                         rooms[best_v].cx, rooms[best_v].cy, (int)(rng_u32(&rng) & 1u));
    }

    /* Add 1-2 flanking loops for tactical variety (2 loops for Co-op Raid) */
    int loops = (arch == MIS_GEN_COOP_RAID || sz == MIS_GEN_LARGE) ? 2 : 1;
    for (int l = 0; l < loops && rcnt >= 4; ++l) {
        int u = rng_range(&rng, 0, rcnt - 1);
        int v = rng_range(&rng, 0, rcnt - 1);
        if (u != v) {
            carve_l_corridor(doc, rooms[u].cx, rooms[u].cy,
                             rooms[v].cx, rooms[v].cy, (int)(rng_u32(&rng) & 1u));
        }
    }

    /* 3. Place Bulkhead Doors cleanly on 1-tile corridor thresholds (<= 24 doors) */
    int dcnt = 0;
    int max_doors = (sz == MIS_GEN_SMALL) ? 14 : (sz == MIS_GEN_LARGE ? 26 : 20);
    for (int i = 0; i < rcnt && dcnt < max_doors; ++i) {
        /* Scan perimeter 1 tile outside room for corridor exits */
        for (int32_t x = rooms[i].x; x < rooms[i].x + rooms[i].w && dcnt < max_doors; ++x) {
            int32_t ys[2] = { rooms[i].y - 1, rooms[i].y + rooms[i].h };
            for (int s = 0; s < 2 && dcnt < max_doors; ++s) {
                uint32_t dir = 0;
                if (mis_detect_door_dir(doc, x, ys[s], &dir) && !has_door_near(doc, x, ys[s])) {
                    int32_t nx, ny;
                    mis_step_dir(x, ys[s], dir, &nx, &ny);
                    if (mis_tile_walkable(doc, nx, ny)) {
                        int kind = (i == ext_idx) ? 1 : 0; /* Airlock on extraction, Standard elsewhere */
                        doc->doors[dcnt].flags = mis_door_flags_for_kind(kind, dir, 0);
                        doc->doors[dcnt].x = x;
                        doc->doors[dcnt].y = ys[s];
                        dcnt++;
                    }
                }
            }
        }
        for (int32_t y = rooms[i].y; y < rooms[i].y + rooms[i].h && dcnt < max_doors; ++y) {
            int32_t xs[2] = { rooms[i].x - 1, rooms[i].x + rooms[i].w };
            for (int s = 0; s < 2 && dcnt < max_doors; ++s) {
                uint32_t dir = 0;
                if (mis_detect_door_dir(doc, xs[s], y, &dir) && !has_door_near(doc, xs[s], y)) {
                    int32_t nx, ny;
                    mis_step_dir(xs[s], y, dir, &nx, &ny);
                    if (mis_tile_walkable(doc, nx, ny)) {
                        int kind = (i == ext_idx) ? 1 : 0;
                        doc->doors[dcnt].flags = mis_door_flags_for_kind(kind, dir, 0);
                        doc->doors[dcnt].x = xs[s];
                        doc->doors[dcnt].y = y;
                        dcnt++;
                    }
                }
            }
        }
    }

    /* 4. Place 5-Terminator Squad inside Deployment Bay (guaranteed valid loadouts) */
    static const int32_t sq_ox[5] = { 0, -1, 1, 0, 0 };
    static const int32_t sq_oy[5] = { 0,  0, 0,-1, 1 };
    uint32_t w1[5] = { 1, 8, 2, 1, 1 }; /* Bolter, Heavy Flamer, Assault Cannon, Bolter, Bolter */
    uint32_t w2[5] = { 0, 0, 0, 0, 6 }; /* 4 free-hand Power Fists + 1 Power Sword */
    int placed_terms = 0;
    for (int i = 0; i < 5; ++i) {
        int32_t tx = rooms[0].cx + sq_ox[i];
        int32_t ty = rooms[0].cy + sq_oy[i];
        if (mis_tile_walkable(doc, tx, ty)) {
            uint32_t tdir = mis_dir_toward_nearest_door(doc, tx, ty, MIS_DIR_E);
            doc->terms[placed_terms].flags = 0xC0000000u | tdir;
            doc->terms[placed_terms].x     = tx;
            doc->terms[placed_terms].y     = ty;
            doc->terms[placed_terms].wpn1  = w1[i];
            doc->terms[placed_terms].wpn2  = w2[i];
            mis_term_apply_default_ammo(&doc->terms[placed_terms]);
            placed_terms++;
        }
    }
    if (placed_terms < 3) return -1;

    /* Run preliminary BFS from Terminator 0 to place portals >= 10 tiles away & scale timers */
    MisValReport pre_rep;
    mis_validate(doc, &pre_rep);

    /* 5. Place Flanking Genestealer Entry Portals (BFS dist >= 10 from spawn) */
    int pcnt = 0;
    for (int tries = 0; tries < 400 && pcnt < target_portals; ++tries) {
        int32_t px = rng_range(&rng, 2, mw - 3);
        int32_t py = rng_range(&rng, 2, mh - 3);
        if (mis_tile_walkable(doc, px, py)) continue; /* Portal sits in solid wall adjacent to floor */
        uint32_t pdir = 0;
        if (!mis_detect_portal_dir(doc, px, py, &pdir)) continue;
        int32_t nx, ny;
        mis_step_dir(px, py, pdir, &nx, &ny);
        int16_t bdist = pre_rep.bfs_dist[ny * mw + nx];
        if (bdist < 10) continue;

        int dup = 0;
        for (int k = 0; k < pcnt; ++k) {
            if (abs(doc->portals[k].x - px) + abs(doc->portals[k].y - py) < 5) { dup = 1; break; }
        }
        if (dup) continue;

        doc->portals[pcnt].flags = 0xC0000000u | pdir;
        doc->portals[pcnt].x     = px;
        doc->portals[pcnt].y     = py;
        pcnt++;
    }
    if (pcnt < 2) return -1;

    /* 6. Build Quest-Graph Objectives + Matching Items / Bosses */
    int ocnt = 0;
    int icnt = 0;
    int acnt = 0;

    /* Collect non-deploy, non-extract candidate objective rooms */
    int obj_rooms[10];
    int obj_rcnt = 0;
    for (int i = 1; i < rcnt; ++i) {
        if (i != ext_idx) obj_rooms[obj_rcnt++] = i;
    }

    if (arch == MIS_GEN_CLEANSE) {
        int burns = (obj_rcnt >= 3 && sz != MIS_GEN_SMALL) ? 3 : (obj_rcnt >= 2 ? 2 : 1);
        for (int b = 0; b < burns; ++b) {
            const GenRoom *rm = &rooms[obj_rooms[b]];
            doc->objectives[ocnt].flags = 0xC0000003u;
            doc->objectives[ocnt].x = rm->x; doc->objectives[ocnt].y = rm->y;
            doc->objectives[ocnt].w = rm->w; doc->objectives[ocnt].h = rm->h;
            ocnt++;
        }
        /* Extra Flamer Fuel pickup in first objective room */
        if (obj_rcnt > 0) {
            doc->items[icnt].flags = 0x80000000u;
            doc->items[icnt].x = rooms[obj_rooms[0]].cx;
            doc->items[icnt].y = rooms[obj_rooms[0]].cy;
            doc->items[icnt].subtype = 4; /* Flamer Fuel */
            icnt++;
        }
        doc->objectives[ocnt].flags  = 0xC0000001u;
        doc->objectives[ocnt].param1 = 0x80000400u;
        doc->objectives[ocnt].x = rooms[ext_idx].x; doc->objectives[ocnt].y = rooms[ext_idx].y;
        doc->objectives[ocnt].w = rooms[ext_idx].w; doc->objectives[ocnt].h = rooms[ext_idx].h;
        ocnt++;
    } else if (arch == MIS_GEN_RETRIEVE) {
        int need = (obj_rcnt >= 2 && sz != MIS_GEN_SMALL) ? 2 : 1;
        for (int k = 0; k < need; ++k) {
            const GenRoom *rm = &rooms[obj_rooms[k]];
            doc->items[icnt].flags   = 0xC0000000u;
            doc->items[icnt].x       = rm->cx;
            doc->items[icnt].y       = rm->cy;
            doc->items[icnt].subtype = 6; /* Relic / Chalice */
            icnt++;
        }
        doc->objectives[ocnt].flags  = 0x80800009u;
        doc->objectives[ocnt].param1 = (6u << 16) | (uint32_t)need;
        ocnt++;
        doc->objectives[ocnt].flags  = 0xC0000001u;
        doc->objectives[ocnt].param1 = 0x80000400u;
        doc->objectives[ocnt].x = rooms[ext_idx].x; doc->objectives[ocnt].y = rooms[ext_idx].y;
        doc->objectives[ocnt].w = rooms[ext_idx].w; doc->objectives[ocnt].h = rooms[ext_idx].h;
        ocnt++;
    } else if (arch == MIS_GEN_DELIVER) {
        /* Place C.A.T. near Deployment, deliver to deepest objective room, then extract */
        doc->items[icnt].flags   = 0xC0000000u;
        doc->items[icnt].x       = rooms[0].x;
        doc->items[icnt].y       = rooms[0].y;
        doc->items[icnt].subtype = 7; /* C.A.T. */
        icnt++;
        const GenRoom *rm = (obj_rcnt > 0) ? &rooms[obj_rooms[0]] : &rooms[ext_idx];
        doc->objectives[ocnt].flags  = 0xC0800002u;
        doc->objectives[ocnt].param1 = 7u;
        doc->objectives[ocnt].x = rm->x; doc->objectives[ocnt].y = rm->y;
        doc->objectives[ocnt].w = rm->w; doc->objectives[ocnt].h = rm->h;
        ocnt++;
        doc->objectives[ocnt].flags  = 0xC0000001u;
        doc->objectives[ocnt].param1 = 0x80000400u;
        doc->objectives[ocnt].x = rooms[ext_idx].x; doc->objectives[ocnt].y = rooms[ext_idx].y;
        doc->objectives[ocnt].w = rooms[ext_idx].w; doc->objectives[ocnt].h = rooms[ext_idx].h;
        ocnt++;
    } else if (arch == MIS_GEN_SEAL) {
        /* Pick 2..3 doors and create exact 2x1 / 1x2 Type 4 objectives matching objectives.c:55-91 */
        int want_seals = (dcnt >= 3) ? 3 : (dcnt >= 2 ? 2 : dcnt);
        if (want_seals < 1) return -1;
        for (int s = 0; s < want_seals; ++s) {
            /* Start open so sealing them is an active objective */
            doc->doors[s].flags |= 0x03u;
            uint32_t dir = doc->doors[s].flags & 0xC0u;
            int32_t x1 = doc->doors[s].x, y1 = doc->doors[s].y;
            int32_t x2, y2;
            mis_step_dir(x1, y1, dir, &x2, &y2);
            doc->objectives[ocnt].flags = 0xC0000004u;
            doc->objectives[ocnt].x = (x1 < x2) ? x1 : x2;
            doc->objectives[ocnt].y = (y1 < y2) ? y1 : y2;
            doc->objectives[ocnt].w = (x1 != x2) ? 2 : 1;
            doc->objectives[ocnt].h = (y1 != y2) ? 2 : 1;
            ocnt++;
        }
        doc->objectives[ocnt].flags  = 0xC0000001u;
        doc->objectives[ocnt].param1 = 0x80000400u;
        doc->objectives[ocnt].x = rooms[ext_idx].x; doc->objectives[ocnt].y = rooms[ext_idx].y;
        doc->objectives[ocnt].w = rooms[ext_idx].w; doc->objectives[ocnt].h = rooms[ext_idx].h;
        ocnt++;
    } else if (arch == MIS_GEN_SABOTAGE) {
        const GenRoom *rm = (obj_rcnt > 0) ? &rooms[obj_rooms[0]] : &rooms[ext_idx];
        doc->items[icnt].flags   = 0x80000000u;
        doc->items[icnt].x       = rm->cx;
        doc->items[icnt].y       = rm->cy;
        doc->items[icnt].subtype = 2; /* Console Switch */
        icnt++;
        doc->objectives[ocnt].flags  = 0xC0000007u;
        doc->objectives[ocnt].param1 = 0x80000000u;
        doc->objectives[ocnt].x = rm->cx; doc->objectives[ocnt].y = rm->cy;
        doc->objectives[ocnt].w = 1;      doc->objectives[ocnt].h = 1;
        ocnt++;
        /* Conservative countdown timer: >= 2.5x walking time, minimum 5 minutes */
        int16_t ext_d = pre_rep.bfs_dist[rooms[ext_idx].cy * mw + rooms[ext_idx].cx];
        uint32_t mins = (ext_d > 0) ? (uint32_t)(ext_d / 8 + 4) : 6u;
        if (mins < 5u) mins = 5u;
        if (mins > 15u) mins = 15u;
        doc->objectives[ocnt].flags  = 0x80000006u;
        doc->objectives[ocnt].param1 = 0x40000000u | mins;
        ocnt++;
        doc->objectives[ocnt].flags  = 0xC0000001u;
        doc->objectives[ocnt].param1 = 0x80000400u;
        doc->objectives[ocnt].x = rooms[ext_idx].x; doc->objectives[ocnt].y = rooms[ext_idx].y;
        doc->objectives[ocnt].w = rooms[ext_idx].w; doc->objectives[ocnt].h = rooms[ext_idx].h;
        ocnt++;
    } else if (arch == MIS_GEN_BOSS) {
        /* Spawn Magus (or Patriarch on Large) + 2 Hybrid guards in deepest room */
        int use_patriarch = (sz == MIS_GEN_LARGE && (rng_u32(&rng) & 1u));
        doc->aliens[acnt].flags    = 0xC0000000u | MIS_DIR_W;
        doc->aliens[acnt].x        = rooms[ext_idx].cx;
        doc->aliens[acnt].y        = rooms[ext_idx].cy;
        doc->aliens[acnt].class_id = use_patriarch ? 0x100001u : 0x80001u;
        acnt++;
        if (obj_rcnt > 0) {
            doc->aliens[acnt].flags    = 0xC0000000u | MIS_DIR_W;
            doc->aliens[acnt].x        = rooms[obj_rooms[0]].cx;
            doc->aliens[acnt].y        = rooms[obj_rooms[0]].cy;
            doc->aliens[acnt].class_id = 0x801u; /* Hybrid Autogun */
            acnt++;
        }
        doc->objectives[ocnt].flags  = 0x80000005u;
        doc->objectives[ocnt].param1 = use_patriarch ? 0x08000000u : 0x10000000u;
        ocnt++;
    } else if (arch == MIS_GEN_SURVIVAL) {
        uint32_t mins = (inten == MIS_GEN_SKIRMISH) ? 2u : (inten == MIS_GEN_SWARM ? 4u : 3u);
        doc->objectives[ocnt].flags  = 0x80000006u;
        doc->objectives[ocnt].param1 = 0x80000000u | mins; /* Survive N minutes */
        ocnt++;
        /* Ammo pickup inside central command room */
        doc->items[icnt].flags   = 0x80000000u;
        doc->items[icnt].x       = rooms[0].x;
        doc->items[icnt].y       = rooms[0].y;
        doc->items[icnt].subtype = 5;
        icnt++;
    } else {
        /* MIS_GEN_COOP_RAID: Extract + Eliminate 15 Stealers */
        doc->objectives[ocnt].flags  = 0x80000005u;
        doc->objectives[ocnt].param1 = 0x8000000Fu; /* Kill 15 */
        ocnt++;
        doc->objectives[ocnt].flags  = 0xC0000001u;
        doc->objectives[ocnt].param1 = 0x80000400u;
        doc->objectives[ocnt].x = rooms[ext_idx].x; doc->objectives[ocnt].y = rooms[ext_idx].y;
        doc->objectives[ocnt].w = rooms[ext_idx].w; doc->objectives[ocnt].h = rooms[ext_idx].h;
        ocnt++;
    }

    /* 7. District-aware wall styling + Auto-Wall + AI Nav Waypoint synthesis */
    uint32_t corr_style = (uint32_t)rng_range(&rng, 1, 5);
    uint32_t room_style = (uint32_t)rng_range(&rng, 6, 10);
    mis_autowall_apply(doc, corr_style);

    /* Recolor room interiors to distinct wall style */
    for (int i = 0; i < rcnt; ++i) {
        uint32_t st = (rooms[i].role == 3) ? 12u : room_style;
        for (int32_t y = rooms[i].y; y < rooms[i].y + rooms[i].h; ++y) {
            for (int32_t x = rooms[i].x; x < rooms[i].x + rooms[i].w; ++x) {
                uint32_t g2 = doc->grid2[y * mw + x];
                if (g2 & MIS_G2_WALL_W_MASK) g2 = (g2 & ~MIS_G2_WALL_W_MASK) | st;
                if (g2 & MIS_G2_WALL_E_MASK) g2 = (g2 & ~MIS_G2_WALL_E_MASK) | (st << 4);
                if (g2 & MIS_G2_WALL_N_MASK) g2 = (g2 & ~MIS_G2_WALL_N_MASK) | (st << 8);
                if (g2 & MIS_G2_WALL_S_MASK) g2 = (g2 & ~MIS_G2_WALL_S_MASK) | (st << 12);
                doc->grid2[y * mw + x] = g2;
            }
        }
    }

    mis_nav_synthesize(doc);
    doc->modified = 1;
    doc->geometry_dirty = 0;

    /* 8. Formal Completability & Nav-Graph Proof */
    MisValReport rep;
    if (mis_validate(doc, &rep) != 0) return -1;
    if (!mis_validate_nav_connectivity(doc)) return -1;
    return 0;
}

int mis_gen_generate(const MisGenParams *params, ShMisDoc *out_doc, MisGenResult *out_res) {
    if (!out_doc) return -1;
    MisGenParams p;
    if (params) {
        p = *params;
    } else {
        memset(&p, 0, sizeof(p));
        p.size = MIS_GEN_MEDIUM;
        p.intensity = MIS_GEN_STANDARD;
    }

    static uint32_t s_nonce = 0;
    uint32_t base_seed = p.seed;
    if (base_seed == 0u) {
        base_seed = ((uint32_t)time(NULL) ^ (++s_nonce * 2654435761u)) & 0xFFFFFFu;
        if (base_seed == 0u) base_seed = 0xB4A101u;
    }

    /* Resolve archetype & valid theme (exclude Theme 2's rock door-mutation quirk on random) */
    static const uint32_t k_valid_themes[15] = {
        1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
    };
    GenRng pick_rng;
    pick_rng.s = (uint64_t)base_seed ^ 0xA24BAED4963EE407ULL;

    MisGenArchetype arch = p.archetype;
    if (arch == MIS_GEN_ANY || arch >= MIS_GEN_ARCH_COUNT) {
        arch = (MisGenArchetype)(1 + (int)(rng_u32(&pick_rng) % (uint32_t)(MIS_GEN_ARCH_COUNT - 1)));
    }
    uint32_t theme = p.theme_id;
    if (theme == 0u || theme > 16u) {
        theme = k_valid_themes[rng_u32(&pick_rng) % 15u];
    }

    for (int attempt = 0; attempt < 64; ++attempt) {
        uint32_t try_seed = base_seed + (uint32_t)attempt * 0x9E3779B9u;
        if (try_generate_once(try_seed, arch, p.size, theme, p.intensity, out_doc) == 0) {
            mis_pack_raw(out_doc);
            if (out_res) {
                memset(out_res, 0, sizeof(*out_res));
                out_res->used_seed      = base_seed & 0xFFFFFFu;
                out_res->used_archetype = arch;
                out_res->used_size      = p.size;
                out_res->used_theme     = theme;
                out_res->attempts       = attempt + 1;
                char sz_c = (p.size == MIS_GEN_SMALL) ? 's' : (p.size == MIS_GEN_LARGE ? 'l' : 'm');
                snprintf(out_res->filename, sizeof(out_res->filename),
                         "rnd_%s_%c_%06X.mis", k_arch_codes[arch], sz_c, out_res->used_seed);
                mis_gen_format_title_from_filename(out_res->filename, out_res->title, sizeof(out_res->title));
            }
            return 0;
        }
    }
    return -1;
}
