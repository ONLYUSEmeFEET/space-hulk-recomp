/*
 * sh_globals.c – Exact HULKW95.EXE Global State & Static Tables (`0x0045FA10`, `0x0047ACD0`).
 */

#include "recomp/sh_globals.h"
#include "recomp/generated/sh_data_tables_orig.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

ShGlobals g_sh;
int32_t   g_sh_cos_tab[256]; /* DAT_0049C0C0 */
int32_t   g_sh_sin_tab[256]; /* DAT_0049C610 */

/* 1:1 lift of Math_InitSinCosTables (0x00429720) */
void sh_init_sincos_tables(void) {
    const double pi = 3.14159265358979323846;
    for (int i = 0; i < 256; ++i) {
        double rad = (double)i * pi / 128.0;
        g_sh_cos_tab[i] = (int32_t)(cos(rad) * 65536.0);
        g_sh_sin_tab[i] = (int32_t)(sin(rad) * 65536.0);
    }
}

/* 1:1 lift of FUN_00417130 (16.16 fixed multiply) */
int32_t sh_mul_f16(int32_t a, int32_t b) {
    return (int32_t)(((int64_t)a * (int64_t)b) >> 16);
}

uint32_t sh_umul_f16(uint32_t a, uint32_t b) {
    return (uint32_t)(((uint64_t)a * (uint64_t)b) >> 16);
}

/* 1:1 lift of 0x00447020 (unsigned 16.16 fixed divide: (num << 16) / den) */
uint32_t sh_udiv_f16(uint32_t num, uint32_t den) {
    if (den == 0u) return num;
    return (uint32_t)(((uint64_t)num << 16) / (uint64_t)den);
}

/* 1:1 lift of 0x00447056 (signed 16.16 fixed divide) */
int32_t sh_sdiv_f16(int32_t num, int32_t den) {
    if (den == 0) return num;
    return (int32_t)(((int64_t)num << 16) / (int64_t)den);
}

/* 1:1 lift of Math_Atan2Fixed (0x00429610) using extracted Atan2OctantLUT[256] (0x00460358) */
int32_t sh_atan2_fixed(int32_t dx, int32_t dy) {
    if (dy == 0 && dx == 0) return 0;
    int32_t abs_y = dy < 0 ? -dy : dy;
    int32_t abs_x = dx < 0 ? -dx : dx;
    if (abs_y <= abs_x) {
        int32_t idx = (int32_t)(((int64_t)abs_y * 256) / abs_x);
        if (idx < 0) idx = 0;
        if (idx > 255) idx = 255;
        int32_t a = (int32_t)k_orig_atan2_octant_lut[idx];
        if (dx >= 0) {
            return (dy < 0) ? ((0x100 - a) << 16) : (a << 16);
        }
        return (dy < 0) ? ((a + 0x80) << 16) : ((0x80 - a) << 16);
    } else {
        int32_t idx = (int32_t)(((int64_t)abs_x * 256) / abs_y);
        if (idx < 0) idx = 0;
        if (idx > 255) idx = 255;
        int32_t a = (int32_t)k_orig_atan2_octant_lut[idx];
        if (dx >= 0) {
            return (dy < 0) ? ((a + 0xC0) << 16) : ((0x40 - a) << 16);
        }
        return (dy < 0) ? ((0xC0 - a) << 16) : ((a + 0x40) << 16);
    }
}

/* 1:1 lift of FUN_00429950 (big-endian dword byte-swap) */
uint32_t sh_bswap32(uint32_t v) {
    return ((v & 0x000000FFu) << 24) |
           ((v & 0x0000FF00u) << 8)  |
           ((v & 0x00FF0000u) >> 8)  |
           ((v & 0xFF000000u) >> 24);
}

/* Exact 70-entry mission table verified at HULKW95.EXE VA 0x0045FA10 (stride 9 B) */
const ShMissionCatalogInfo g_sh_mission_catalog[SH_MISSION_COUNT] = {
    /* 0: Demo */
    { "DEMO",     "Demo",                    3, 0 },
    /* 1..6: Standalone M1..M6 */
    { "M1",       "Suicide Mission",         3, 0 },
    { "M2",       "Exterminate",             3, 0 },
    { "M3",       "Rescue",                  3, 0 },
    { "M4",       "Cleanse and Burn",        3, 0 },
    { "M5",       "Decoy",                   3, 0 },
    { "M6",       "Defend",                  3, 0 },
    /* 7..12: Original Board Game Missions */
    { "ORIG1",    "Suicide Mission (Orig)",  2, 0 },
    { "ORIG2",    "Exterminate (Orig)",      2, 0 },
    { "ORIG3",    "Rescue (Orig)",           2, 0 },
    { "ORIG4",    "Cleanse and Burn (Orig)", 2, 0 },
    { "ORIG5",    "Decoy (Orig)",            2, 0 },
    { "ORIG6",    "Defend (Orig)",           2, 0 },
    /* 13..16: Training (The Vigil -> Training) */
    { "TUT1",     "Purge and Retrieve",      0, 0 },
    { "TUT2",     "Search and Destroy",      0, 0 },
    { "TUT3",     "Escape",                  0, 0 },
    { "TUT4",     "Covering Fire",           0, 0 },
    /* 17..32: Historical Battles */
    { "HIST1_1",  "Duty of the Fallen I",    1, 0 },
    { "HIST1_2",  "Duty of the Fallen II",   1, 0 },
    { "HIST1_3",  "Duty of the Fallen III",  1, 0 },
    { "HIST1_4",  "Duty of the Fallen IV",   1, 0 },
    { "HIST2_1",  "Desperate Measures I",    1, 0 },
    { "HIST2_2",  "Desperate Measures II",   1, 0 },
    { "HIST2_3",  "Desperate Measures III",  1, 0 },
    { "HIST2_4",  "Desperate Measures IV",   1, 0 },
    { "HIST3_1",  "Darkness Falls I",        1, 0 },
    { "HIST3_2",  "Darkness Falls II",       1, 0 },
    { "HIST3_3",  "Darkness Falls III",      1, 0 },
    { "HIST3_4",  "Darkness Falls IV",       1, 0 },
    { "HIST4_1",  "Vengeance I",             1, 0 },
    { "HIST4_2",  "Vengeance II",            1, 0 },
    { "HIST4_3",  "Vengeance III",           1, 0 },
    { "HIST4_4",  "Vengeance IV",            1, 0 },
    /* 33..49: Standalone / Multiplayer Missions */
    { "CM1",      "Co-Op Mission 1",         3, 0 },
    { "CM2",      "Co-Op Mission 2",         3, 0 },
    { "CM3",      "Co-Op Mission 3",         3, 0 },
    { "CM4",      "Co-Op Mission 4",         3, 0 },
    { "CM5",      "Co-Op Mission 5",         3, 0 },
    { "GRNDHALL", "Grand Hall",              3, 0 },
    { "CJP1",     "Sector CJP-1",            3, 0 },
    { "MIKE",     "Mike's Gauntlet",         3, 0 },
    { "BEN",      "Ben's Crucible",          3, 0 },
    { "HLR1",     "Hall of the Lost",        3, 0 },
    { "NICK1",    "Nick's Citadel",          3, 0 },
    { "SFICE",    "Frozen Sector",           3, 0 },
    { "BAPTISM",  "Baptism of Fire",         3, 0 },
    { "HUNT",     "The Hunt",                3, 0 },
    { "MAYHEM",   "Mayhem",                  3, 0 },
    { "CHAOS",    "Heart of Chaos",          3, 0 },
    { "PUNISH",   "Punishment",              3, 0 },
    /* 50..69: Blood Angels Campaign (CMP01..CMP20) */
    { "CMP01",    "Incision",                4, 1 },
    { "CMP02",    "Strike Force",            4, 1 },
    { "CMP03",    "Blood and Fire",          4, 1 },
    { "CMP04",    "The Dark",                4, 1 },
    { "CMP05",    "Deep Recon",              4, 1 },
    { "CMP06",    "Relic Hunt",              4, 1 },
    { "CMP07",    "Cathedral of Bone",       4, 1 },
    { "CMP08",    "Broken Seal",             4, 1 },
    { "CMP09",    "Dead Zone",               4, 1 },
    { "CMP10",    "Purge Deck",              4, 1 },
    { "CMP11",    "Ice Vault",               4, 1 },
    { "CMP12",    "Crossfire",               4, 1 },
    { "CMP13",    "Inferno",                 4, 1 },
    { "CMP14",    "Iron Corridor",           4, 1 },
    { "CMP15",    "Brood Nest",              4, 1 },
    { "CMP16",    "Sanctum",                 4, 1 },
    { "CMP17",    "The Gauntlet",            4, 1 },
    { "CMP18",    "Betrayal",                4, 1 },
    { "CMP19",    "Inner Sanctum",           4, 1 },
    { "CMP20",    "Vengeance of the Angels", 4, 1 }
};

/* Exact 28-entry Terminator name table verified at HULKW95.EXE VA 0x0047ACD0 (stride 10 B) */
const char *g_sh_term_names[SH_TERM_NAME_COUNT] = {
    "Akhad",     "Ezeekiel",  "Azrael",    "Sergio",    "Aradiel",
    "Conrad",    "Lionus",    "Gabriel",   "Gideon",    "Marcus",
    "Lucius",    "Matthius",  "Raphael",   "Nathaniel", "Pluvius",
    "Octavius",  "Antonius",  "Caliban",   "Claudius",  "Adonai",
    "Uriel",     "Sammael",   "Vicconius", "Saphon",    "Malloc",
    "Amael",     "Bethor",    "Sabathius"
};

/* Exact 28-byte voice index table verified at HULKW95.EXE VA 0x0047ADE8 */
const uint8_t g_sh_term_voices[SH_TERM_NAME_COUNT] = {
    0, 1, 2, 3, 4,
    0, 1, 2, 3, 4,
    0, 1, 2, 3, 4,
    0, 1, 2, 3, 4,
    0, 1, 2, 3, 4,
    0, 1, 2
};

/* Exact MSVC 4.x CRT _srand / _rand (HULKW95.EXE 0x00447FD0 / 0x00447FF0 / 0x00429BD0) */
void sh_srand(uint32_t seed) {
    g_sh.RngState = seed;
}

uint32_t sh_rand_raw(void) {
    g_sh.RngState = g_sh.RngState * 214013u + 2531011u;
    g_sh.RngCalls++;
    return (g_sh.RngState >> 16) & 0x7FFFu;
}

uint32_t sh_rand_tag(int tag) {
    (void)tag;
    return sh_rand_raw();
}

/* 1:1 lift of FUN_0041c6e0 (CalcHulkPtr) */
uint32_t *sh_calc_hulk_ptr(ShCommon *cmn) {
    int tx = cmn->X >> 16;
    int ty = cmn->Y >> 16;
    if (g_sh.HulkWidth <= 0 || g_sh.HulkHeight <= 0) {
        cmn->HulkPtr = &g_sh.Grid1[0];
        return cmn->HulkPtr;
    }
    if (tx < 0) tx = 0;
    if (ty < 0) ty = 0;
    if (tx >= g_sh.HulkWidth) tx = g_sh.HulkWidth - 1;
    if (ty >= g_sh.HulkHeight) ty = g_sh.HulkHeight - 1;
    int idx = ty * g_sh.HulkWidth + tx;
    if (idx < 0 || idx >= SH_GRID_CELLS) idx = 0;
    cmn->HulkPtr = &g_sh.Grid1[idx];
    return cmn->HulkPtr;
}

/* 1:1 lift of FUN_0041e200 (StepHulkPtrInDir) */
uint32_t *sh_step_hulk_ptr(uint32_t *ptr, int angle8) {
    if (!ptr) return &g_sh.Grid1[0];
    ptrdiff_t idx = ptr - &g_sh.Grid1[0];
    int w = g_sh.HulkWidth > 0 ? g_sh.HulkWidth : 1;
    uint32_t dir = ((uint32_t)(angle8 + 0x20)) & 0xC0u;
    switch (dir) {
        case 0x00u: idx -= w; break; /* North (-Y) */
        case 0x40u: idx += 1; break; /* East  (+X) */
        case 0x80u: idx += w; break; /* South (+Y) */
        case 0xC0u: idx -= 1; break; /* West  (-X) */
    }
    if (idx < 0) idx = 0;
    if (idx >= SH_GRID_CELLS) idx = SH_GRID_CELLS - 1;
    return &g_sh.Grid1[idx];
}

int sh_ptr_to_tile_xy(const uint32_t *ptr, int *out_x, int *out_y) {
    if (!ptr || g_sh.HulkWidth <= 0) return -1;
    ptrdiff_t idx = ptr - &g_sh.Grid1[0];
    if (idx < 0 || idx >= SH_GRID_CELLS) return -1;
    if (out_x) *out_x = (int)(idx % g_sh.HulkWidth);
    if (out_y) *out_y = (int)(idx / g_sh.HulkWidth);
    return (int)idx;
}

/* Matches `*(HulkPtr + DAT_0049dbb4)` where DAT_0049dbb4 = 7500 */
uint32_t *sh_grid2_from_grid1(uint32_t *g1_ptr) {
    if (!g1_ptr) return &g_sh.Grid2[0];
    ptrdiff_t idx = g1_ptr - &g_sh.Grid1[0];
    if (idx < 0 || idx >= SH_GRID_CELLS) idx = 0;
    return &g_sh.Grid2[idx];
}

static int ci_eq_stem(const char *a, const char *b) {
    while (*a && *b) {
        if (*a == '.' && *b == '\0') break;
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        ++a;
        ++b;
    }
    if (*a == '.' && *b == '\0') return 1;
    return (*a == '\0' && *b == '\0');
}

int sh_mission_find_by_name(const char *name) {
    if (!name || !name[0]) return -1;
    for (int i = 0; i < SH_MISSION_COUNT; ++i) {
        if (ci_eq_stem(name, g_sh_mission_catalog[i].file_stem)) {
            return i;
        }
    }
    return -1;
}

const char *sh_weapon_name(int weapon_id) {
    switch (weapon_id) {
        case SH_WPN_POWER_GLOVE:    return "Power Glove";
        case SH_WPN_STORM_BOLTER:   return "Storm Bolter";
        case SH_WPN_ASSAULT_CANNON: return "Assault Cannon";
        case SH_WPN_POWER_SWORD:    return "Power Sword";
        case SH_WPN_THUNDER_HAMMER: return "Thunder Hammer";
        case SH_WPN_STORM_SHIELD:   return "Storm Shield";
        case SH_WPN_CHAIN_FIST:     return "Chain Fist";
        case SH_WPN_LIGHTNING_CLAW: return "Lightning Claw";
        case SH_WPN_HEAVY_FLAMER:   return "Heavy Flamer";
        case SH_WPN_POWER_FIST_ALT: return "Power Fist";
        default:                    return "None";
    }
}

void sh_set_status_msg(const char *msg, int ticks) {
    if (!msg) return;
    snprintf(g_sh.StatusMsg, sizeof(g_sh.StatusMsg), "%s", msg);
    g_sh.StatusMsgTicks = ticks;
}
