/*
 * mis_gen.h - Deterministic, guaranteed-completable Space Hulk procedural mission generator.
 */
#ifndef SH_MIS_GEN_H
#define SH_MIS_GEN_H

#include "mission/mis_format.h"
#include <stddef.h>
#include <stdint.h>

typedef enum MisGenArchetype {
    MIS_GEN_ANY = 0,
    MIS_GEN_CLEANSE,
    MIS_GEN_RETRIEVE,
    MIS_GEN_DELIVER,
    MIS_GEN_SEAL,
    MIS_GEN_SABOTAGE,
    MIS_GEN_BOSS,
    MIS_GEN_SURVIVAL,
    MIS_GEN_COOP_RAID,
    MIS_GEN_ARCH_COUNT
} MisGenArchetype;

typedef enum MisGenSize {
    MIS_GEN_SMALL  = 0, /* 32 x 24 */
    MIS_GEN_MEDIUM = 1, /* 44 x 34 */
    MIS_GEN_LARGE  = 2  /* 56 x 44 */
} MisGenSize;

typedef enum MisGenIntensity {
    MIS_GEN_SKIRMISH = 0,
    MIS_GEN_STANDARD = 1,
    MIS_GEN_SWARM    = 2
} MisGenIntensity;

typedef struct MisGenParams {
    uint32_t        seed;      /* 0 = auto-pick from clock/counter */
    MisGenArchetype archetype; /* MIS_GEN_ANY = pick from seed */
    MisGenSize      size;
    uint32_t        theme_id;  /* 0 = random valid theme (1, 3..16), else 1..16 */
    MisGenIntensity intensity;
} MisGenParams;

typedef struct MisGenResult {
    uint32_t        used_seed;
    MisGenArchetype used_archetype;
    MisGenSize      used_size;
    uint32_t        used_theme;
    int             attempts;
    char            filename[32]; /* e.g. rnd_cln_m_A7F3C2.mis (<= 24 chars) */
    char            title[48];    /* e.g. RND CLEANSE (MED) #A7F3C2 */
} MisGenResult;

/* Generate a formally verified, guaranteed-completable mission.
 * Returns 0 on success, -1 on failure. */
int mis_gen_generate(const MisGenParams *params, ShMisDoc *out_doc, MisGenResult *out_res);

/* Lookup helpers for UI labels */
const char *mis_gen_archetype_name(MisGenArchetype a);
const char *mis_gen_size_name(MisGenSize s);
const char *mis_gen_intensity_name(MisGenIntensity i);

/* Parse a compact filename like "rnd_cln_m_A7F3C2.mis" into a readable title
 * like "RND CLEANSE (MED) #A7F3C2". Returns 1 if matched, 0 otherwise. */
int mis_gen_format_title_from_filename(const char *filename, char *out, size_t out_sz);

#endif /* SH_MIS_GEN_H */
