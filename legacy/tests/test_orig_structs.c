/*
 * test_orig_structs.c – Milestone R0 Struct Layout & .MIS Field Offset Parity Test.
 */

#include "formats/sh_mis.h"
#include "recomp/sh_orig_structs.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    const char *data_dir = "data/HULKDATA";
    for (int i = 1; i + 1 < argc; ++i) {
        if (strcmp(argv[i], "--data-dir") == 0) {
            data_dir = argv[++i];
        }
    }

    printf("=== Space Hulk Milestone R0 Struct Layout Parity ===\n");
    printf("[PASS] All 58 Orig_* C99 _Static_assert size & offset checks compiled cleanly.\n");
    printf("[INFO] sizeof(Orig_MissionImage) = %zu B (expected 74796 = 0x1242C)\n",
           sizeof(Orig_MissionImage));

    /* Verify live .MIS binary overlay against TUT3.MIS (Escape) and CMP01.MIS (Incision) */
    const char *missions[] = { "TUT3.MIS", "TUT4.MIS", "CMP01.MIS" };
    for (size_t i = 0; i < sizeof(missions) / sizeof(missions[0]); ++i) {
        char path[512];
        snprintf(path, sizeof(path), "%s/MISSIONS/%s", data_dir, missions[i]);
        ShMissionBinary bin;
        if (sh_mis_load_file(path, &bin) != 0) {
            fprintf(stderr, "[FAIL] Could not load %s\n", path);
            return 1;
        }
        Orig_MissionImage img;
        memcpy(&img, bin.raw, sizeof(img));

        int active_terms = 0;
        int active_doors = 0;
        int active_entries = 0;
        int active_objs = 0;
        for (int t = 0; t < 10; ++t) {
            if (img.Terminators[t].Cmn.Flags & 0x80000000u) active_terms++;
        }
        for (int d = 0; d < 40; ++d) {
            if (img.Doors[d].Cmn.Flags & 0x80000000u) active_doors++;
        }
        for (int e = 0; e < 15; ++e) {
            if (img.EntryPoints[e].HulkStd.Flags & 0x80000000u) active_entries++;
        }
        for (int o = 0; o < 12; ++o) {
            if (img.Objectives[o].Flags & 0x80000000u) active_objs++;
        }

        if (img.Header[3] != bin.width || img.Header[4] != bin.height ||
            img.WallsetId != bin.wallset_id || active_terms == 0) {
            fprintf(stderr, "[FAIL] %s header/entity mismatch!\n", missions[i]);
            return 2;
        }

        printf("[PASS] %-9s: %ux%u, wallset=%u, terms=%d (t0 pos=%.1f,%.1f dir=0x%02X rw=%d lw=%d), "
               "doors=%d, entries=%d, objectives=%d, spawn_mode=%u\n",
               missions[i], img.Header[3], img.Header[4], img.WallsetId, active_terms,
               (double)img.Terminators[0].Cmn.X / 65536.0,
               (double)img.Terminators[0].Cmn.Y / 65536.0,
               (unsigned)(img.Terminators[0].Cmn.Flags & 0xFFu),
               img.Terminators[0].RightWeapon, img.Terminators[0].LeftWeapon,
               active_doors, active_entries, active_objs, img.SpawnParams[0]);
    }

    printf("=== MILESTONE R0 STRUCT PARITY PASSED (0 ERRORS) ===\n");
    return 0;
}
