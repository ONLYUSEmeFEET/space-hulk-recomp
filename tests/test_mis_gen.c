/*
 * test_mis_gen.c - Automated Space Hulk Mission Generator & Official-Spec Audit Suite.
 *
 * Verifies:
 *   1. All 6 editor starter templates pass mis_validate() with 0 errors.
 *   2. 24 canonical maps (8 archetypes x 3 sizes: Small, Medium, Large) + multi-seed
 *      sweep (144 maps across all intensities) satisfy all 70-official-mission invariants:
 *        - Terminator BFS completability (respecting 0x400 impassable vent doors)
 *        - Nav-waypoint graph connectivity
 *        - Zero 2-wide accidental corridor blobs (authentic 1-wide board-game corridors)
 *        - 100% of portals in 1-wide dead-end stubs (degree 1), never in open/obj/extract rooms
 *        - 100% of portals paired with a 0x400 Stealer Vent door; 0 stray 0x400 doors
 *        - 100% of extraction rooms guarded by at least one 0x200 Marine Airlock
 *        - 100% valid official Terminator weapon pairs, ammo/reserves, and archetype gear
 *        - Official item/objective flag parity (Sabotage switches visible, Deliver Power Cell)
 */
#include "mission/mis_format.h"
#include "mission/mis_autowall.h"
#include "mission/mis_validate.h"
#include "mission/mis_gen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int is_in_2x2_open(const ShMisDoc *doc, int32_t x, int32_t y) {
    for (int ox = -1; ox <= 0; ++ox) {
        for (int oy = -1; oy <= 0; ++oy) {
            if (mis_tile_walkable(doc, x + ox,     y + oy) &&
                mis_tile_walkable(doc, x + ox + 1, y + oy) &&
                mis_tile_walkable(doc, x + ox,     y + oy + 1) &&
                mis_tile_walkable(doc, x + ox + 1, y + oy + 1)) {
                return 1;
            }
        }
    }
    return 0;
}

static int is_in_3x3_open(const ShMisDoc *doc, int32_t x, int32_t y) {
    for (int ox = -2; ox <= 0; ++ox) {
        for (int oy = -2; oy <= 0; ++oy) {
            int ok = 1;
            for (int dy = 0; dy < 3 && ok; ++dy) {
                for (int dx = 0; dx < 3 && ok; ++dx) {
                    if (!mis_tile_walkable(doc, x + ox + dx, y + oy + dy)) ok = 0;
                }
            }
            if (ok) return 1;
        }
    }
    return 0;
}

static int is_official_weapon_pair(uint32_t w1, uint32_t w2) {
    static const uint32_t k_pairs[][2] = {
        { 1, 0 }, { 8, 0 }, { 2, 0 }, { 1, 6 }, { 1, 7 }, { 1, 9 },
        { 3, 3 }, { 4, 5 }, { 8, 9 }, { 2, 6 }, { 2, 7 }, { 8, 7 }
    };
    for (size_t i = 0; i < sizeof(k_pairs) / sizeof(k_pairs[0]); ++i) {
        if (k_pairs[i][0] == w1 && k_pairs[i][1] == w2) return 1;
    }
    return 0;
}

static int tile_in_obj(int32_t x, int32_t y, const MisObjective *o) {
    return o->w > 0 && o->h > 0 &&
           x >= o->x && x < o->x + o->w &&
           y >= o->y && y < o->y + o->h;
}

static int audit_generated_map(const ShMisDoc *doc, MisGenArchetype arch, MisGenSize sz,
                               const char *label, int verbose) {
    MisValReport rep;
    int errs = mis_validate(doc, &rep);
    if (errs != 0) {
        fprintf(stderr, "FAIL [%s]: mis_validate returned %d errors (first: %s)\n",
                label, errs, rep.issue_count > 0 ? rep.issues[0].msg : "?");
        return 1;
    }
    if (!mis_validate_nav_connectivity(doc)) {
        fprintf(stderr, "FAIL [%s]: mis_validate_nav_connectivity failed\n", label);
        return 1;
    }

    /* 1. Zero 2-wide accidental corridor blobs (board-game 1-tile corridor authenticity) */
    int corridor_2w = 0;
    for (int32_t y = 1; y < doc->map_h - 1; ++y) {
        for (int32_t x = 1; x < doc->map_w - 1; ++x) {
            if (!mis_tile_walkable(doc, x, y)) continue;
            if (is_in_2x2_open(doc, x, y) && !is_in_3x3_open(doc, x, y)) {
                corridor_2w++;
            }
        }
    }
    if (corridor_2w > 0) {
        fprintf(stderr, "FAIL [%s]: found %d tiles in 2-wide corridor blobs\n", label, corridor_2w);
        return 1;
    }

    /* 2. Portals & 0x400 Stealer Vent Door parity */
    int portal_count = 0;
    int door400_count = 0;
    for (int d = 0; d < MIS_MAX_DOORS; ++d) {
        if ((doc->doors[d].flags & 0x80000000u) == 0u) continue;
        if ((doc->doors[d].flags & 0x0F00u) == 0x0400u) door400_count++;
    }
    for (int p = 0; p < MIS_MAX_PORTALS; ++p) {
        if ((doc->portals[p].flags & 0x80000000u) == 0u) continue;
        portal_count++;
        uint32_t pdir = doc->portals[p].flags & 0xC0u;
        int32_t ex, ey;
        mis_step_dir(doc->portals[p].x, doc->portals[p].y, pdir, &ex, &ey);

        if (mis_tile_walkable(doc, doc->portals[p].x, doc->portals[p].y) ||
            !mis_tile_walkable(doc, ex, ey)) {
            fprintf(stderr, "FAIL [%s]: portal #%d bad wall/exit\n", label, p);
            return 1;
        }
        int deg = mis_tile_walkable(doc, ex, ey - 1) + mis_tile_walkable(doc, ex, ey + 1) +
                  mis_tile_walkable(doc, ex + 1, ey) + mis_tile_walkable(doc, ex - 1, ey);
        if (deg != 1) {
            fprintf(stderr, "FAIL [%s]: portal #%d exit (%d,%d) deg=%d (expected 1 dead-end stub)\n",
                    label, p, ex, ey, deg);
            return 1;
        }
        for (int o = 0; o < MIS_MAX_OBJECTIVES; ++o) {
            if ((doc->objectives[o].flags & 0x80000000u) == 0u) continue;
            if (tile_in_obj(ex, ey, &doc->objectives[o])) {
                fprintf(stderr, "FAIL [%s]: portal #%d exit inside objective #%d\n", label, p, o);
                return 1;
            }
        }
        int found_vent = 0;
        for (int d = 0; d < MIS_MAX_DOORS; ++d) {
            uint32_t dfl = doc->doors[d].flags;
            if ((dfl & 0x80000000u) == 0u) continue;
            if ((dfl & 0x0F00u) == 0x0400u &&
                doc->doors[d].x == ex && doc->doors[d].y == ey &&
                (dfl & 0xC0u) == pdir) {
                found_vent = 1;
                break;
            }
        }
        if (!found_vent) {
            fprintf(stderr, "FAIL [%s]: portal #%d missing paired 0x400 vent door\n", label, p);
            return 1;
        }
    }
    if (portal_count < 2 || door400_count != portal_count) {
        fprintf(stderr, "FAIL [%s]: portals=%d door400=%d mismatch\n", label, portal_count, door400_count);
        return 1;
    }

    /* 2b. No item on top of any Terminator or Door tile */
    for (int i = 0; i < MIS_MAX_ITEMS; ++i) {
        if ((doc->items[i].flags & 0x80000000u) == 0u) continue;
        int32_t ix = doc->items[i].x, iy = doc->items[i].y;
        for (int t = 0; t < MIS_MAX_TERMINATORS; ++t) {
            if ((doc->terms[t].flags & 0x80000000u) == 0u) continue;
            if (doc->terms[t].x == ix && doc->terms[t].y == iy) {
                fprintf(stderr, "FAIL [%s]: item #%d overlaps Terminator #%d at (%d,%d)\n",
                        label, i, t, ix, iy);
                return 1;
            }
        }
        for (int d = 0; d < MIS_MAX_DOORS; ++d) {
            if ((doc->doors[d].flags & 0x80000000u) == 0u) continue;
            int32_t nx, ny;
            mis_step_dir(doc->doors[d].x, doc->doors[d].y, doc->doors[d].flags & 0xC0u, &nx, &ny);
            if ((doc->doors[d].x == ix && doc->doors[d].y == iy) || (nx == ix && ny == iy)) {
                fprintf(stderr, "FAIL [%s]: item #%d overlaps Door #%d at (%d,%d)\n",
                        label, i, d, ix, iy);
                return 1;
            }
        }
    }

    /* 3. Extraction room must have at least one 0x200 Marine Airlock */
    for (int o = 0; o < MIS_MAX_OBJECTIVES; ++o) {
        const MisObjective *obj = &doc->objectives[o];
        if ((obj->flags & 0x8000000Fu) != 0x80000001u || obj->w <= 0) continue;
        int ext_airlocks = 0;
        for (int d = 0; d < MIS_MAX_DOORS; ++d) {
            uint32_t dfl = doc->doors[d].flags;
            if ((dfl & 0x80000000u) == 0u) continue;
            int32_t nx, ny;
            mis_step_dir(doc->doors[d].x, doc->doors[d].y, dfl & 0xC0u, &nx, &ny);
            int in1 = tile_in_obj(doc->doors[d].x, doc->doors[d].y, obj);
            int in2 = tile_in_obj(nx, ny, obj);
            if (in1 != in2) {
                if ((dfl & 0x0F00u) == 0x0200u) ext_airlocks++;
            }
        }
        if (ext_airlocks < 1) {
            fprintf(stderr, "FAIL [%s]: extraction room has no 0x200 Marine Airlock door\n", label);
            return 1;
        }
    }

    /* 4. Loadout & Squad Authenticity */
    int terms = 0, flamers = 0, free_hands = 0, librarians = 0, melee_specs = 0;
    for (int i = 0; i < MIS_MAX_TERMINATORS; ++i) {
        const MisTerminator *tm = &doc->terms[i];
        if ((tm->flags & 0x80000000u) == 0u) continue;
        terms++;
        if (!is_official_weapon_pair(tm->wpn1, tm->wpn2)) {
            fprintf(stderr, "FAIL [%s]: Term #%d illegal weapon pair (%u,%u)\n",
                    label, i + 1, tm->wpn1, tm->wpn2);
            return 1;
        }
        if (tm->wpn1 == 8u) {
            flamers++;
            if (tm->ammo1 < 6u) {
                fprintf(stderr, "FAIL [%s]: Term #%d flamer ammo=%u < 6\n", label, i + 1, tm->ammo1);
                return 1;
            }
        }
        if (tm->wpn1 == 2u && tm->ammo1 < 50u) {
            fprintf(stderr, "FAIL [%s]: Term #%d assault cannon ammo=%u < 50\n", label, i + 1, tm->ammo1);
            return 1;
        }
        if (tm->wpn2 == 0u || tm->wpn2 == 9u) free_hands++;
        if (tm->wpn2 == 9u) {
            librarians++;
            if (tm->ammo2 == 0u) {
                fprintf(stderr, "FAIL [%s]: Term #%d librarian has 0 psychic points\n", label, i + 1);
                return 1;
            }
        }
        if ((tm->wpn1 == 3u && tm->wpn2 == 3u) || (tm->wpn1 == 4u && tm->wpn2 == 5u)) {
            melee_specs++;
        }
    }
    int want_terms = (sz == MIS_GEN_LARGE || (arch == MIS_GEN_COOP_RAID && sz != MIS_GEN_SMALL)) ? 10 : 5;
    if (terms != want_terms) {
        fprintf(stderr, "FAIL [%s]: terms=%d expected=%d\n", label, terms, want_terms);
        return 1;
    }
    if (arch == MIS_GEN_CLEANSE && flamers < (sz == MIS_GEN_SMALL ? 1 : 2)) {
        fprintf(stderr, "FAIL [%s]: Cleanse has only %d flamer(s)\n", label, flamers);
        return 1;
    }
    if (arch == MIS_GEN_BOSS && (librarians < 1 || melee_specs < 1)) {
        fprintf(stderr, "FAIL [%s]: Boss Hunt missing Librarian (%d) or Assault Spec (%d)\n",
                label, librarians, melee_specs);
        return 1;
    }
    if ((arch == MIS_GEN_RETRIEVE || arch == MIS_GEN_DELIVER || arch == MIS_GEN_SABOTAGE) && free_hands < 3) {
        fprintf(stderr, "FAIL [%s]: Objective mode has only %d free-hand Marines\n", label, free_hands);
        return 1;
    }

    /* 5. Official Item / Objective Flag Parity */
    if (arch == MIS_GEN_SABOTAGE) {
        int found_sw = 0;
        for (int i = 0; i < MIS_MAX_ITEMS; ++i) {
            if ((doc->items[i].flags & 0x80000000u) == 0u) continue;
            if (doc->items[i].subtype == 2u) {
                found_sw = 1;
                if ((doc->items[i].flags & 0xC0000000u) != 0xC0000000u) {
                    fprintf(stderr, "FAIL [%s]: Sabotage switch missing 0x40000000 scanner-visible bit\n", label);
                    return 1;
                }
            }
        }
        if (!found_sw) { fprintf(stderr, "FAIL [%s]: Sabotage missing console switch\n", label); return 1; }
    }
    if (arch == MIS_GEN_DELIVER) {
        int found_cell = 0;
        for (int i = 0; i < MIS_MAX_ITEMS; ++i) {
            if ((doc->items[i].flags & 0x80000000u) == 0u) continue;
            if (doc->items[i].subtype == 8u) found_cell = 1;
        }
        if (!found_cell) { fprintf(stderr, "FAIL [%s]: Deliver missing Power Cell (sub=8)\n", label); return 1; }
    }

    if (verbose) {
        printf("  PASS %-16s %dx%d  T=%2d  D=%2d  P=%2d (400=%2d)  2w=0  fl=%d lib=%d fh=%d\n",
               label, doc->map_w, doc->map_h, terms, rep.stats.door_count,
               portal_count, door400_count, flamers, librarians, free_hands);
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *dump_dir = NULL;
    uint32_t seed_base = 0x202600u;
    for (int i = 1; i + 1 < argc; ++i) {
        if (strcmp(argv[i], "--dump-dir") == 0) dump_dir = argv[i + 1];
        else if (strcmp(argv[i], "--seed") == 0) seed_base = (uint32_t)strtoul(argv[i + 1], NULL, 0);
    }

    ShMisDoc *doc = (ShMisDoc *)calloc(1, sizeof(ShMisDoc));
    if (!doc) return 1;

    /* 1. Starter Templates */
    for (int k = 0; k < MIS_TMPL_COUNT; ++k) {
        mis_init_template(doc, (MisTemplateKind)k);
        MisValReport rep;
        if (mis_validate(doc, &rep) != 0) {
            fprintf(stderr, "FAIL [template %s]: %s\n",
                    mis_template_name((MisTemplateKind)k),
                    rep.issue_count > 0 ? rep.issues[0].msg : "?");
            free(doc);
            return 1;
        }
    }
    printf("[1/3] Starter templates: %d/%d PASS\n", MIS_TMPL_COUNT, MIS_TMPL_COUNT);

    /* 2. Canonical 24 Maps (8 archetypes x 3 sizes: Small, Medium, Large) */
    static const char *k_arch[MIS_GEN_ARCH_COUNT] = {
        "any", "cln", "ret", "del", "sel", "sab", "bos", "srv", "cop"
    };
    static const char *k_sz[3] = { "sm", "md", "lg" };
    int fail24 = 0;
    printf("[2/3] Canonical 24 maps (8 archetypes x 3 sizes):\n");
    for (int a = 1; a < MIS_GEN_ARCH_COUNT; ++a) {
        for (int s = 0; s < 3; ++s) {
            MisGenParams p;
            memset(&p, 0, sizeof(p));
            p.seed      = (seed_base + (uint32_t)(a * 0x100 + s * 0x11)) & 0xFFFFFFu;
            if (p.seed == 0u) p.seed = 1u;
            p.archetype = (MisGenArchetype)a;
            p.size      = (MisGenSize)s;
            p.intensity = MIS_GEN_STANDARD;
            MisGenResult res;
            char lbl[64];
            snprintf(lbl, sizeof(lbl), "%s_%s", k_arch[a], k_sz[s]);
            if (mis_gen_generate(&p, doc, &res) != 0) {
                fprintf(stderr, "FAIL [%s]: mis_gen_generate returned -1\n", lbl);
                fail24++;
                continue;
            }
            if (audit_generated_map(doc, (MisGenArchetype)a, (MisGenSize)s, lbl, 1) != 0) {
                fail24++;
                continue;
            }
            if (dump_dir) {
                char path[512], err[256];
                snprintf(path, sizeof(path), "%s\\%s", dump_dir, res.filename);
                if (mis_save_file(path, doc, err, sizeof(err)) != 0) {
                    fprintf(stderr, "WARN: save %s failed: %s\n", path, err);
                }
            }
        }
    }
    if (fail24 > 0) {
        fprintf(stderr, "Canonical 24-map audit failed (%d failures).\n", fail24);
        free(doc);
        return 1;
    }

    /* 3. Multi-Seed Stress Sweep (144 maps: 8 modes x 3 sizes x 3 intensities x 2 seeds) */
    int total = 0, failed = 0;
    uint32_t seeds[2] = { (seed_base ^ 0x49D2FAu) & 0xFFFFFFu, (seed_base ^ 0x1067CAu) & 0xFFFFFFu };
    for (int a = 1; a < MIS_GEN_ARCH_COUNT; ++a) {
        for (int s = 0; s < 3; ++s) {
            for (int it = 0; it < 3; ++it) {
                for (int si = 0; si < 2; ++si) {
                    MisGenParams p;
                    memset(&p, 0, sizeof(p));
                    p.seed      = seeds[si] + (uint32_t)(a * 131 + s * 17 + it * 7);
                    p.archetype = (MisGenArchetype)a;
                    p.size      = (MisGenSize)s;
                    p.intensity = (MisGenIntensity)it;
                    MisGenResult res;
                    char lbl[64];
                    snprintf(lbl, sizeof(lbl), "%s_%s_i%d_%06X", k_arch[a], k_sz[s], it, p.seed);
                    total++;
                    if (mis_gen_generate(&p, doc, &res) != 0 ||
                        audit_generated_map(doc, (MisGenArchetype)a, (MisGenSize)s, lbl, 0) != 0) {
                        failed++;
                    }
                }
            }
        }
    }
    printf("[3/3] Stress sweep: %d/%d PASS (failed=%d)\n", total - failed, total, failed);
    free(doc);
    return failed ? 1 : 0;
}
