/*
 * mis_format.c - Space Hulk (1996 PC) 74,796-byte .MIS binary codec & templates.
 */
#include "mission/mis_format.h"
#include "mission/mis_autowall.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Compile-time verification of verified .MIS binary section boundaries */
_Static_assert(MIS_OFF_GRID1        == 0x00018u, "grid1 offset mismatch");
_Static_assert(MIS_OFF_GRID2        == 0x07548u, "grid2 offset mismatch");
_Static_assert(MIS_OFF_DOORS        == 0x0EA78u, "doors offset mismatch");
_Static_assert(MIS_OFF_DOORS_PAD    == 0x0F03Cu, "doors pad offset mismatch");
_Static_assert(MIS_OFF_PORTALS      == 0x0F040u, "portals offset mismatch");
_Static_assert(MIS_OFF_OBJECTIVES   == 0x0F1E8u, "objectives offset mismatch");
_Static_assert(MIS_OFF_ORDER_QUEUES == 0x0F338u, "order queues offset mismatch");
_Static_assert(MIS_OFF_ORDER_HDRS   == 0x11278u, "order headers offset mismatch");
_Static_assert(MIS_OFF_WAVE_PARAMS  == 0x112C8u, "wave params offset mismatch");
_Static_assert(MIS_OFF_ALIENS       == 0x112E0u, "aliens offset mismatch");
_Static_assert(MIS_OFF_SQUAD_HDR    == 0x11B00u, "squad hdr offset mismatch");
_Static_assert(MIS_OFF_TERMINATORS  == 0x11B08u, "terminators offset mismatch");
_Static_assert(MIS_OFF_ITEMS        == 0x12240u, "items offset mismatch");
_Static_assert(MIS_OFF_RAND_SPAWNS  == 0x123D8u, "rand spawns offset mismatch");
_Static_assert(MIS_OFF_TAIL         == 0x12418u, "tail offset mismatch");
_Static_assert(MIS_OFF_TAIL + 20u   == MIS_FILE_SIZE, "total MIS size mismatch");

uint32_t mis_rd_u32(const uint8_t *p) {
    return ((uint32_t)p[0]) |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

void mis_wr_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static const MisThemeInfo k_themes[17] = {
    {  0, "00 ROCK DEFAULT",     0, { 42, 38, 36 }, { 112,  96,  86 }, { 196, 152,  92 } },
    {  1, "01 SPACE SHIP",       0, { 34, 42, 50 }, {  92, 114, 134 }, { 120, 192, 224 } },
    {  2, "02 ROCK (ALT DOORS)", 0, { 46, 38, 34 }, { 120,  94,  80 }, { 210, 148,  84 } },
    {  3, "03 CATHEDRAL",        1, { 48, 36, 40 }, { 132,  94, 102 }, { 220, 180,  96 } },
    {  4, "04 ICE CAVERN",       0, { 44, 58, 68 }, { 136, 178, 204 }, { 210, 240, 255 } },
    {  5, "05 ROCK CHAMBER",     0, { 46, 40, 34 }, { 122, 102,  82 }, { 206, 162,  96 } },
    {  6, "06 CHAPEL",           0, { 50, 34, 34 }, { 138,  86,  82 }, { 226, 184,  88 } },
    {  7, "07 SCI-FI DECK",      0, { 30, 44, 46 }, {  82, 126, 130 }, { 112, 220, 198 } },
    {  8, "08 CARGO HOLD",       1, { 44, 42, 34 }, { 120, 112,  84 }, { 224, 178,  72 } },
    {  9, "09 PIPE CORRIDOR",    0, { 38, 42, 36 }, { 104, 116,  92 }, { 184, 196,  98 } },
    { 10, "10 SHIP + ROCK",      0, { 38, 42, 46 }, { 104, 110, 120 }, { 156, 186, 212 } },
    { 11, "11 SHIP + CHAPEL",    0, { 42, 38, 44 }, { 116,  96, 112 }, { 196, 168, 138 } },
    { 12, "12 CHAPEL + ROCK",    0, { 48, 36, 34 }, { 130,  92,  82 }, { 214, 170,  92 } },
    { 13, "13 CARGO + ROCK",     1, { 46, 42, 36 }, { 122, 108,  86 }, { 216, 172,  80 } },
    { 14, "14 CARGO + CATH",     1, { 46, 38, 38 }, { 126, 102,  94 }, { 224, 180,  86 } },
    { 15, "15 ROCKCH + PIPE",    0, { 42, 42, 36 }, { 112, 110,  88 }, { 192, 178,  94 } },
    { 16, "16 CHAPEL + SHIP",    0, { 44, 38, 44 }, { 120,  94, 108 }, { 212, 178, 120 } },
};

const MisThemeInfo *mis_theme_info(uint32_t theme_id) {
    if (theme_id <= 16u) return &k_themes[theme_id];
    return &k_themes[6];
}

const char *mis_dir_name(uint32_t dir) {
    switch (dir & 0xC0u) {
    case MIS_DIR_N: return "NORTH";
    case MIS_DIR_E: return "EAST";
    case MIS_DIR_S: return "SOUTH";
    case MIS_DIR_W: return "WEST";
    default:        return "NORTH";
    }
}

int mis_door_kind_index(uint32_t flags) {
    uint32_t dt = flags & 0x0F00u;
    if (dt == 0x0200u) return 1; /* Marine Airlock (Terminators pass, Stealers blocked) */
    if (dt == 0x0300u) return 2; /* Heavy Blast */
    if (dt == 0x0500u) return 3; /* Armored / Sealed */
    if (dt == 0x0700u) return 4; /* Welded / Reinforced */
    if (dt == 0x0400u) return 5; /* Genestealer Portal Vent (Stealers only) */
    return 0;                    /* Standard Bulkhead (0x0100) */
}

const char *mis_door_kind_name(uint32_t flags) {
    switch (mis_door_kind_index(flags)) {
    case 0:  return "STANDARD";
    case 1:  return "AIRLOCK";
    case 2:  return "BLAST";
    case 3:  return "ARMORED";
    case 4:  return "REINFORCED";
    case 5:  return "STEALER VENT";
    default: return "STANDARD";
    }
}

uint32_t mis_door_flags_for_kind(int kind_idx, uint32_t dir, int start_open) {
    uint32_t base = 0xC000A100u; /* Standard bulkhead */
    switch (kind_idx) {
    case 1: base = 0xC0000200u; break; /* Marine airlock (Stealers blocked) */
    case 2: base = 0xC0008300u; break; /* Heavy blast */
    case 3: base = 0xC0000500u; break; /* Armored */
    case 4: base = 0xC0004700u; break; /* Reinforced */
    case 5: base = 0xC0004400u; break; /* Genestealer-only portal vent */
    default: base = 0xC000A100u; break;
    }
    base |= (dir & 0xC0u);
    if (start_open) base |= 0x03u;
    return base;
}

const char *mis_weapon_name(uint32_t wpn_id) {
    switch (wpn_id) {
    case 0: return "POWER FIST";
    case 1: return "STORM BOLTER";
    case 2: return "ASSAULT CANNON";
    case 3: return "LIGHTNING CLAW";
    case 4: return "THUNDER HAMMER";
    case 5: return "STORM SHIELD";
    case 6: return "POWER SWORD";
    case 7: return "CHAINFIST";
    case 8: return "HEAVY FLAMER";
    case 9: return "FORCE AXE";
    default: return "UNKNOWN";
    }
}

const char *mis_alien_class_name(uint32_t class_id) {
    if (class_id & 0x100000u) return "PATRIARCH";
    if (class_id & 0x080000u) return "MAGUS PSYKER";
    if (class_id & 0x001000u) return "HYBRID HEAVY";
    if (class_id & 0x000800u) return "HYBRID AUTOGUN";
    return "PURESTRAIN";
}

const char *mis_item_subtype_name(uint8_t subtype) {
    switch (subtype) {
    case 1:  return "MEDKIT";
    case 2:  return "CONSOLE SWITCH";
    case 3:  return "ARTIFACT / BOMB";
    case 4:  return "FLAMER FUEL";
    case 5:  return "AMMO CLIP";
    case 6:  return "CHALICE / RELIC";
    case 7:  return "C.A.T. UNIT";
    case 8:  return "POWER CELL";
    case 10: return "DATA SLATE";
    default: return "OBJECT";
    }
}

const char *mis_obj_type_name(uint32_t type) {
    switch (type & 0x0Fu) {
    case 1: return "REACH / SURVIVE";
    case 2: return "DELIVER ITEM";
    case 3: return "CLEANSE ROOM";
    case 4: return "SEAL DOOR";
    case 5: return "ELIMINATE";
    case 6: return "TIMER";
    case 7: return "TOGGLE SWITCH";
    case 8: return "DEFEND ZONE";
    case 9: return "RETRIEVE ITEM";
    default: return "NONE";
    }
}

const char *mis_order_opcode_name(uint32_t op) {
    switch (op) {
    case 0x00: return "HOLD";
    case 0x01: return "WAIT EV";
    case 0x02: return "MOVE";
    case 0x03: return "GUARD";
    case 0x04: return "FIRE/BURN";
    case 0x06: return "OPEN DOOR";
    case 0x07: return "CLOSE DOOR";
    case 0x08: return "OVERWATCH";
    case 0x0B: return "PICKUP";
    case 0x0C: return "DROP ITEM";
    case 0x0D: return "SEEK ITEM";
    case 0x0E: return "ESCORT";
    case 0x11: return "SIGNAL";
    case 0x14: return "WAIT";
    default:   return "SCRIPT";
    }
}

const char *mis_template_name(MisTemplateKind kind) {
    switch (kind) {
    case MIS_TMPL_STARTER:    return "STARTER SECTOR";
    case MIS_TMPL_CLEANSE:    return "CLEANSE THE NEST";
    case MIS_TMPL_RETRIEVE:   return "ARTIFACT RETRIEVAL";
    case MIS_TMPL_SURVIVAL:   return "HOLD THE LINE";
    case MIS_TMPL_COOP:       return "CO-OP ASSAULT";
    case MIS_TMPL_DEATHMATCH: return "DEATHMATCH ARENA";
    default:                  return "STARTER SECTOR";
    }
}

void mis_step_dir(int32_t x, int32_t y, uint32_t dir, int32_t *ox, int32_t *oy) {
    int32_t nx = x, ny = y;
    switch (dir & 0xC0u) {
    case MIS_DIR_N: ny -= 1; break;
    case MIS_DIR_E: nx += 1; break;
    case MIS_DIR_S: ny += 1; break;
    case MIS_DIR_W: nx -= 1; break;
    }
    if (ox) *ox = nx;
    if (oy) *oy = ny;
}

uint32_t mis_dir_toward_nearest_door(const ShMisDoc *doc, int32_t x, int32_t y, uint32_t fallback_dir) {
    if (!doc) return fallback_dir & 0xC0u;
    int best_d2 = 0x7FFFFFFF;
    int32_t best_dx = 0, best_dy = 0;
    int found = 0;
    for (int i = 0; i < MIS_MAX_DOORS; ++i) {
        if ((doc->doors[i].flags & 0x80000000u) == 0u) continue;
        int32_t dx = doc->doors[i].x - x;
        int32_t dy = doc->doors[i].y - y;
        if (dx == 0 && dy == 0) continue;
        int d2 = dx * dx + dy * dy;
        if (d2 < best_d2) {
            best_d2 = d2;
            best_dx = dx;
            best_dy = dy;
            found = 1;
        }
    }
    if (!found) return fallback_dir & 0xC0u;
    int ax = (best_dx < 0) ? -best_dx : best_dx;
    int ay = (best_dy < 0) ? -best_dy : best_dy;
    if (ax >= ay) {
        return (best_dx >= 0) ? MIS_DIR_E : MIS_DIR_W;
    }
    return (best_dy >= 0) ? MIS_DIR_S : MIS_DIR_N;
}

int mis_tile_walkable(const ShMisDoc *doc, int32_t x, int32_t y) {
    if (!doc) return 0;
    if (x < 0 || y < 0 || x >= doc->map_w || y >= doc->map_h) return 0;
    int32_t idx = y * doc->map_w + x;
    if (idx < 0 || (uint32_t)idx >= MIS_MAX_TILES) return 0;
    return (doc->grid1[idx] & MIS_G1_WALL) == 0u;
}

void mis_unpack_raw(ShMisDoc *doc) {
    const uint8_t *r = doc->raw;

    doc->scale_ambient = mis_rd_u32(r + MIS_OFF_HEADER + 0);
    doc->scale_marine  = mis_rd_u32(r + MIS_OFF_HEADER + 4);
    doc->scale_stealer = mis_rd_u32(r + MIS_OFF_HEADER + 8);
    doc->map_w         = (int32_t)mis_rd_u32(r + MIS_OFF_HEADER + 12);
    doc->map_h         = (int32_t)mis_rd_u32(r + MIS_OFF_HEADER + 16);

    for (uint32_t i = 0; i < MIS_MAX_TILES; ++i) {
        doc->grid1[i] = mis_rd_u32(r + MIS_OFF_GRID1 + i * 4u);
        doc->grid2[i] = mis_rd_u32(r + MIS_OFF_GRID2 + i * 4u);
        doc->custom_wall_mask[i] = 0;
    }

    for (int i = 0; i < MIS_MAX_DOORS; ++i) {
        const uint8_t *p = r + MIS_OFF_DOORS + (uint32_t)i * 36u;
        doc->doors[i].flags = mis_rd_u32(p + 0);
        doc->doors[i].x     = (int32_t)mis_rd_u32(p + 4) >> 16;
        doc->doors[i].y     = (int32_t)mis_rd_u32(p + 8) >> 16;
    }

    for (int i = 0; i < MIS_MAX_PORTALS; ++i) {
        const uint8_t *p = r + MIS_OFF_PORTALS + (uint32_t)i * 28u;
        doc->portals[i].flags = mis_rd_u32(p + 0);
        doc->portals[i].x     = (int32_t)mis_rd_u32(p + 4) >> 16;
        doc->portals[i].y     = (int32_t)mis_rd_u32(p + 8) >> 16;
    }

    for (int i = 0; i < MIS_MAX_OBJECTIVES; ++i) {
        const uint8_t *p = r + MIS_OFF_OBJECTIVES + (uint32_t)i * 28u;
        doc->objectives[i].flags  = mis_rd_u32(p + 0);
        doc->objectives[i].param1 = mis_rd_u32(p + 4);
        doc->objectives[i].param2 = mis_rd_u32(p + 8);
        doc->objectives[i].x      = (int32_t)mis_rd_u32(p + 12) >> 16;
        doc->objectives[i].y      = (int32_t)mis_rd_u32(p + 16) >> 16;
        doc->objectives[i].w      = (int32_t)mis_rd_u32(p + 20) >> 16;
        doc->objectives[i].h      = (int32_t)mis_rd_u32(p + 24) >> 16;
    }

    for (int i = 0; i < MIS_MAX_ORDER_TRACKS; ++i) {
        const uint8_t *hp = r + MIS_OFF_ORDER_HDRS + (uint32_t)i * 8u;
        memcpy(doc->orders[i].hdr, hp, 4);
        doc->orders[i].ptr = mis_rd_u32(hp + 4);
        const uint8_t *qp = r + MIS_OFF_ORDER_QUEUES + (uint32_t)i * 800u;
        int cnt = 0;
        for (int k = 0; k < MIS_MAX_ORDER_STEPS; ++k) {
            const uint8_t *sp = qp + (uint32_t)k * 16u;
            doc->orders[i].steps[k].opcode = mis_rd_u32(sp + 0);
            doc->orders[i].steps[k].x_fp   = mis_rd_u32(sp + 4);
            doc->orders[i].steps[k].y_fp   = mis_rd_u32(sp + 8);
            doc->orders[i].steps[k].param  = mis_rd_u32(sp + 12);
            if (doc->orders[i].steps[k].opcode != 0u) cnt = k + 1;
        }
        doc->orders[i].step_count = cnt;
    }

    for (int i = 0; i < 6; ++i) {
        doc->wave_params[i] = mis_rd_u32(r + MIS_OFF_WAVE_PARAMS + (uint32_t)i * 4u);
    }

    for (int i = 0; i < MIS_MAX_ALIENS; ++i) {
        const uint8_t *p = r + MIS_OFF_ALIENS + (uint32_t)i * 104u;
        doc->aliens[i].flags    = mis_rd_u32(p + 0);
        doc->aliens[i].x        = (int32_t)mis_rd_u32(p + 4) >> 16;
        doc->aliens[i].y        = (int32_t)mis_rd_u32(p + 8) >> 16;
        doc->aliens[i].class_id = mis_rd_u32(p + 44);
    }

    for (int i = 0; i < MIS_MAX_TERMINATORS; ++i) {
        const uint8_t *p = r + MIS_OFF_TERMINATORS + (uint32_t)i * 184u;
        doc->terms[i].flags    = mis_rd_u32(p + 0);
        doc->terms[i].x        = (int32_t)mis_rd_u32(p + 4) >> 16;
        doc->terms[i].y        = (int32_t)mis_rd_u32(p + 8) >> 16;
        doc->terms[i].wpn1     = mis_rd_u32(p + 32);
        doc->terms[i].wpn2     = mis_rd_u32(p + 36);
        doc->terms[i].ammo1    = mis_rd_u32(p + 56);
        doc->terms[i].ammo2    = mis_rd_u32(p + 60);
        doc->terms[i].reserve2 = mis_rd_u32(p + 104);
        doc->terms[i].reserve1 = mis_rd_u32(p + 108);
    }

    for (int i = 0; i < MIS_MAX_ITEMS; ++i) {
        const uint8_t *p = r + MIS_OFF_ITEMS + (uint32_t)i * 40u;
        doc->items[i].flags   = mis_rd_u32(p + 0);
        doc->items[i].x       = (int32_t)mis_rd_u32(p + 4) >> 16;
        doc->items[i].y       = (int32_t)mis_rd_u32(p + 8) >> 16;
        doc->items[i].subtype = p[0x21];
    }

    for (int i = 0; i < MIS_MAX_RAND_SPAWNS; ++i) {
        uint32_t rx = mis_rd_u32(r + MIS_OFF_RAND_SPAWNS + (uint32_t)i * 4u);
        uint32_t ry = mis_rd_u32(r + MIS_OFF_RAND_SPAWNS + 32u + (uint32_t)i * 4u);
        doc->rand_spawn_used[i] = (rx != 0u) ? 1u : 0u;
        doc->rand_spawn_x[i]    = (int32_t)rx >> 16;
        doc->rand_spawn_y[i]    = (int32_t)ry >> 16;
    }

    doc->freeze_cap    = mis_rd_u32(r + MIS_OFF_TAIL + 0);
    doc->theme_id      = mis_rd_u32(r + MIS_OFF_TAIL + 8);
    doc->lighting      = mis_rd_u32(r + MIS_OFF_TAIL + 12);
    doc->mission_flags = mis_rd_u32(r + MIS_OFF_TAIL + 16);
    doc->modified       = 0;
    doc->geometry_dirty = 0;
}

int mis_compact_doors(ShMisDoc *doc) {
    MisDoor tmp[MIS_MAX_DOORS];
    memset(tmp, 0, sizeof(tmp));
    int n = 0;
    for (int i = 0; i < MIS_MAX_DOORS; ++i) {
        if ((doc->doors[i].flags & 0x80000000u) != 0u && n < MIS_SAFE_MAX_DOORS) {
            tmp[n++] = doc->doors[i];
        }
    }
    memcpy(doc->doors, tmp, sizeof(tmp));
    return n;
}

void mis_pack_raw(ShMisDoc *doc) {
    /* If nothing was edited since mis_unpack_raw(), doc->raw is already bit-exact. */
    if (!doc->modified) return;

    if (doc->geometry_dirty) {
        mis_nav_synthesize(doc);
        doc->geometry_dirty = 0;
    }

    mis_compact_doors(doc);

    uint8_t *r = doc->raw;
    mis_wr_u32(r + MIS_OFF_HEADER + 0, doc->scale_ambient);
    mis_wr_u32(r + MIS_OFF_HEADER + 4, doc->scale_marine);
    mis_wr_u32(r + MIS_OFF_HEADER + 8, doc->scale_stealer);
    mis_wr_u32(r + MIS_OFF_HEADER + 12, (uint32_t)doc->map_w);
    mis_wr_u32(r + MIS_OFF_HEADER + 16, (uint32_t)doc->map_h);
    mis_wr_u32(r + MIS_OFF_HEADER + 20, 0u);

    for (uint32_t i = 0; i < MIS_MAX_TILES; ++i) {
        mis_wr_u32(r + MIS_OFF_GRID1 + i * 4u, doc->grid1[i]);
        mis_wr_u32(r + MIS_OFF_GRID2 + i * 4u, doc->grid2[i]);
    }

    /* Doors: contiguous 0..N-1, zero N..40 and sentinel pad +0x0F03C */
    for (int i = 0; i < MIS_MAX_DOORS; ++i) {
        uint8_t *p = r + MIS_OFF_DOORS + (uint32_t)i * 36u;
        memset(p, 0, 36);
        if (doc->doors[i].flags & 0x80000000u) {
            mis_wr_u32(p + 0, doc->doors[i].flags);
            mis_wr_u32(p + 4, (uint32_t)(doc->doors[i].x << 16));
            mis_wr_u32(p + 8, (uint32_t)(doc->doors[i].y << 16));
        }
    }
    mis_wr_u32(r + MIS_OFF_DOORS_PAD, 0u);

    /* Entry portals */
    int has_portals = 0;
    for (int i = 0; i < MIS_MAX_PORTALS; ++i) {
        uint8_t *p = r + MIS_OFF_PORTALS + (uint32_t)i * 28u;
        memset(p, 0, 28);
        if (doc->portals[i].flags & 0x80000000u) {
            has_portals = 1;
            mis_wr_u32(p + 0, doc->portals[i].flags);
            mis_wr_u32(p + 4, (uint32_t)(doc->portals[i].x << 16));
            mis_wr_u32(p + 8, (uint32_t)(doc->portals[i].y << 16));
        }
    }
    mis_wr_u32(r + MIS_OFF_PORTALS_PAD, 0u);

    /* Objectives */
    for (int i = 0; i < MIS_MAX_OBJECTIVES; ++i) {
        uint8_t *p = r + MIS_OFF_OBJECTIVES + (uint32_t)i * 28u;
        memset(p, 0, 28);
        if (doc->objectives[i].flags & 0x80000000u) {
            mis_wr_u32(p + 0,  doc->objectives[i].flags);
            mis_wr_u32(p + 4,  doc->objectives[i].param1);
            mis_wr_u32(p + 8,  doc->objectives[i].param2);
            mis_wr_u32(p + 12, (uint32_t)(doc->objectives[i].x << 16));
            mis_wr_u32(p + 16, (uint32_t)(doc->objectives[i].y << 16));
            mis_wr_u32(p + 20, (uint32_t)(doc->objectives[i].w << 16));
            mis_wr_u32(p + 24, (uint32_t)(doc->objectives[i].h << 16));
        }
    }

    /* Standing-order queues: cap at 49 steps + 0x00 sentinel at step[cnt] and step[49] */
    int any_active_track = 0;
    for (int i = 0; i < MIS_MAX_ORDER_TRACKS; ++i) {
        MisOrderTrack *tr = &doc->orders[i];
        int cnt = tr->step_count;
        if (cnt < 0) cnt = 0;
        if (cnt > MIS_SAFE_ORDER_STEPS) cnt = MIS_SAFE_ORDER_STEPS;
        tr->step_count = cnt;

        int is_active = (cnt > 0) && ((tr->hdr[2] & 0x40u) == 0u);
        if (is_active) any_active_track = 1;

        uint8_t *qp = r + MIS_OFF_ORDER_QUEUES + (uint32_t)i * 800u;
        memset(qp, 0, 800);
        for (int k = 0; k < cnt; ++k) {
            uint8_t *sp = qp + (uint32_t)k * 16u;
            mis_wr_u32(sp + 0,  tr->steps[k].opcode);
            mis_wr_u32(sp + 4,  tr->steps[k].x_fp);
            mis_wr_u32(sp + 8,  tr->steps[k].y_fp);
            mis_wr_u32(sp + 12, tr->steps[k].param);
        }
        /* Always write 0x00 Hold sentinel at [cnt] and [49] (already zeroed by memset) */

        uint8_t *hp = r + MIS_OFF_ORDER_HDRS + (uint32_t)i * 8u;
        if (is_active) {
            hp[0] = tr->hdr[0] ? tr->hdr[0] : 1u;
            hp[1] = tr->hdr[1] ? tr->hdr[1] : 1u;
            hp[2] = (uint8_t)(tr->hdr[2] & ~0x40u);
            hp[3] = tr->hdr[3];
            mis_wr_u32(hp + 4, MIS_GUEST_ORDER_VA + (uint32_t)i * 0x320u);
        } else {
            hp[0] = 0u;
            hp[1] = 0u;
            hp[2] = 0x40u; /* inactive bit */
            hp[3] = 0u;
            mis_wr_u32(hp + 4, MIS_GUEST_ORDER_VA + (uint32_t)i * 0x320u);
        }
    }
    if (any_active_track) doc->mission_flags |= MIS_FLAG_HAS_ORDERS;
    else                  doc->mission_flags &= ~MIS_FLAG_HAS_ORDERS;

    /* Wave parameters */
    if (doc->wave_params[0] == 0u) doc->wave_params[0] = 1u;
    for (int i = 0; i < 6; ++i) {
        mis_wr_u32(r + MIS_OFF_WAVE_PARAMS + (uint32_t)i * 4u, doc->wave_params[i]);
    }

    /* Aliens + squad_hdr asset-load mask (+0x11B00..+0x11B07) */
    uint8_t sh1 = has_portals ? 0x04u : 0x00u;
    uint8_t sh2 = 0x00u;
    for (int i = 0; i < MIS_MAX_ALIENS; ++i) {
        uint8_t *p = r + MIS_OFF_ALIENS + (uint32_t)i * 104u;
        memset(p, 0, 104);
        if (doc->aliens[i].flags & 0x80000000u) {
            uint32_t cid = doc->aliens[i].class_id ? doc->aliens[i].class_id : 0x401u;
            mis_wr_u32(p + 0,  doc->aliens[i].flags);
            mis_wr_u32(p + 4,  ((uint32_t)doc->aliens[i].x << 16) | 0x8000u);
            mis_wr_u32(p + 8,  ((uint32_t)doc->aliens[i].y << 16) | 0x8000u);
            mis_wr_u32(p + 40, 1u);
            mis_wr_u32(p + 44, cid);
            if (cid & 0x180000u) mis_wr_u32(p + 60, 0x40u);
            if (cid & 0x000400u) sh1 |= 0x04u;
            if (cid & 0x001800u) sh1 |= 0x08u;
            if (cid & 0x100000u) sh1 |= 0x10u;
            if (cid & 0x080000u) sh2 |= 0x08u;
        }
    }
    if (sh1 == 0u && sh2 == 0u) sh1 = 0x04u; /* always load purestrain CCB safely */
    memset(r + MIS_OFF_SQUAD_HDR, 0, 8);
    r[MIS_OFF_SQUAD_HDR + 1] = sh1;
    r[MIS_OFF_SQUAD_HDR + 2] = sh2;

    /* Terminators */
    for (int i = 0; i < MIS_MAX_TERMINATORS; ++i) {
        uint8_t *p = r + MIS_OFF_TERMINATORS + (uint32_t)i * 184u;
        memset(p, 0, 184);
        if (doc->terms[i].flags & 0x80000000u) {
            mis_wr_u32(p + 0,  doc->terms[i].flags);
            mis_wr_u32(p + 4,  ((uint32_t)doc->terms[i].x << 16) | 0x8000u);
            mis_wr_u32(p + 8,  ((uint32_t)doc->terms[i].y << 16) | 0x8000u);
            mis_wr_u32(p + 28, 0x80000000u >> (uint32_t)i);
            mis_wr_u32(p + 32, doc->terms[i].wpn1);
            mis_wr_u32(p + 36, doc->terms[i].wpn2);
            if (i == 0) mis_wr_u32(p + 40, 0x02000000u);
            mis_wr_u32(p + 44, 0xFFFFFFFFu); /* carried_obj_idx = -1 */
            mis_wr_u32(p + 52, 0xFFFFFFFFu); /* script_slot = -1 */
            mis_wr_u32(p + 56, doc->terms[i].ammo1);
            mis_wr_u32(p + 60, doc->terms[i].ammo2);
            mis_wr_u32(p + 104, doc->terms[i].reserve2);
            mis_wr_u32(p + 108, doc->terms[i].reserve1);
        }
    }

    /* Interactive items */
    mis_wr_u32(r + MIS_OFF_OBJ_HDR + 0, 0u);
    mis_wr_u32(r + MIS_OFF_OBJ_HDR + 4, 0u);
    for (int i = 0; i < MIS_MAX_ITEMS; ++i) {
        uint8_t *p = r + MIS_OFF_ITEMS + (uint32_t)i * 40u;
        memset(p, 0, 40);
        if (doc->items[i].flags & 0x80000000u) {
            mis_wr_u32(p + 0, doc->items[i].flags);
            mis_wr_u32(p + 4, ((uint32_t)doc->items[i].x << 16) | 0x8000u);
            mis_wr_u32(p + 8, ((uint32_t)doc->items[i].y << 16) | 0x8000u);
            p[0x21] = doc->items[i].subtype;
        }
    }

    /* Reinforcement header & random spawn coords */
    mis_wr_u32(r + MIS_OFF_REINF_HDR + 0, 96u);
    mis_wr_u32(r + MIS_OFF_REINF_HDR + 4, 0u);
    for (int i = 0; i < MIS_MAX_RAND_SPAWNS; ++i) {
        uint32_t rx = doc->rand_spawn_used[i] ? (((uint32_t)doc->rand_spawn_x[i] << 16) | 0x8000u) : 0u;
        uint32_t ry = doc->rand_spawn_used[i] ? (((uint32_t)doc->rand_spawn_y[i] << 16) | 0x8000u) : 0u;
        mis_wr_u32(r + MIS_OFF_RAND_SPAWNS + (uint32_t)i * 4u, rx);
        mis_wr_u32(r + MIS_OFF_RAND_SPAWNS + 32u + (uint32_t)i * 4u, ry);
    }

    /* Tail metadata */
    mis_wr_u32(r + MIS_OFF_TAIL + 0,  doc->freeze_cap);
    mis_wr_u32(r + MIS_OFF_TAIL + 4,  0u);
    mis_wr_u32(r + MIS_OFF_TAIL + 8,  doc->theme_id);
    mis_wr_u32(r + MIS_OFF_TAIL + 12, doc->lighting ? doc->lighting : 64u);
    mis_wr_u32(r + MIS_OFF_TAIL + 16, doc->mission_flags);
}

int mis_load_file(const char *path, ShMisDoc *doc, char *err, size_t err_sz) {
    if (!path || !doc) return -1;
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        if (err && err_sz) snprintf(err, err_sz, "Cannot open file: %s", path);
        return -1;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        if (err && err_sz) snprintf(err, err_sz, "Failed to seek file");
        return -1;
    }
    long sz = ftell(fp);
    if (sz != (long)MIS_FILE_SIZE) {
        fclose(fp);
        if (err && err_sz) snprintf(err, err_sz, "Invalid .MIS size %ld (expected %u)", sz, (unsigned)MIS_FILE_SIZE);
        return -1;
    }
    fseek(fp, 0, SEEK_SET);
    memset(doc, 0, sizeof(*doc));
    size_t got = fread(doc->raw, 1, MIS_FILE_SIZE, fp);
    fclose(fp);
    if (got != MIS_FILE_SIZE) {
        if (err && err_sz) snprintf(err, err_sz, "Short read (%u bytes)", (unsigned)got);
        return -1;
    }
    mis_unpack_raw(doc);
    return 0;
}

int mis_save_file(const char *path, ShMisDoc *doc, char *err, size_t err_sz) {
    if (!path || !doc) return -1;
    mis_pack_raw(doc);

    char tmp_path[520];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
    FILE *fp = fopen(tmp_path, "wb");
    if (!fp) {
        if (err && err_sz) snprintf(err, err_sz, "Cannot write temp file: %s", tmp_path);
        return -1;
    }
    size_t wrote = fwrite(doc->raw, 1, MIS_FILE_SIZE, fp);
    int flush_ok = (fflush(fp) == 0);
    fclose(fp);
    if (wrote != MIS_FILE_SIZE || !flush_ok) {
        remove(tmp_path);
        if (err && err_sz) snprintf(err, err_sz, "Write error (%u bytes)", (unsigned)wrote);
        return -1;
    }
#ifdef _WIN32
    if (!MoveFileExA(tmp_path, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        remove(tmp_path);
        if (err && err_sz) snprintf(err, err_sz, "Atomic rename failed (err %lu)", (unsigned long)GetLastError());
        return -1;
    }
#else
    if (rename(tmp_path, path) != 0) {
        remove(tmp_path);
        if (err && err_sz) snprintf(err, err_sz, "Atomic rename failed");
        return -1;
    }
#endif
    return 0;
}

void mis_init_blank(ShMisDoc *doc, int32_t w, int32_t h, uint32_t theme_id) {
    memset(doc, 0, sizeof(*doc));
    if (w < MIS_MIN_DIM) w = MIS_MIN_DIM;
    if (h < MIS_MIN_DIM) h = MIS_MIN_DIM;
    if (w > MIS_MAX_DIM) w = MIS_MAX_DIM;
    if (h > MIS_MAX_DIM) h = MIS_MAX_DIM;
    while (w * h > (int32_t)MIS_MAX_TILES) {
        if (w >= h) w--; else h--;
    }

    doc->scale_ambient = 128u;
    doc->scale_marine  = 128u;
    doc->scale_stealer = 128u;
    doc->map_w         = w;
    doc->map_h         = h;
    doc->theme_id      = (theme_id >= 1u && theme_id <= 16u) ? theme_id : 6u;
    doc->freeze_cap    = 127u;
    doc->lighting      = 64u;
    doc->mission_flags = MIS_FLAG_NON_CAMPAIGN;

    doc->wave_params[0] = 1u;
    doc->wave_params[1] = 80u;
    doc->wave_params[2] = 70u;
    doc->wave_params[3] = 0u;
    doc->wave_params[4] = 3u;
    doc->wave_params[5] = 1u;

    for (uint32_t i = 0; i < MIS_MAX_TILES; ++i) {
        doc->grid1[i] = MIS_G1_WALL;
        doc->grid2[i] = 0u;
    }
    for (int i = 0; i < MIS_MAX_ORDER_TRACKS; ++i) {
        doc->orders[i].hdr[2] = 0x40u;
        doc->orders[i].ptr    = MIS_GUEST_ORDER_VA + (uint32_t)i * 0x320u;
    }

    doc->modified       = 1;
    doc->geometry_dirty = 1;
}

int mis_resize_grid(ShMisDoc *doc, int32_t new_w, int32_t new_h) {
    if (!doc) return -1;
    if (new_w < MIS_MIN_DIM || new_h < MIS_MIN_DIM ||
        new_w > MIS_MAX_DIM || new_h > MIS_MAX_DIM ||
        (uint32_t)(new_w * new_h) > MIS_MAX_TILES) {
        return -1;
    }
    uint32_t old_g1[MIS_MAX_TILES];
    uint32_t old_g2[MIS_MAX_TILES];
    uint8_t  old_cm[MIS_MAX_TILES];
    memcpy(old_g1, doc->grid1, sizeof(old_g1));
    memcpy(old_g2, doc->grid2, sizeof(old_g2));
    memcpy(old_cm, doc->custom_wall_mask, sizeof(old_cm));
    int32_t ow = doc->map_w, oh = doc->map_h;

    for (uint32_t i = 0; i < MIS_MAX_TILES; ++i) {
        doc->grid1[i] = MIS_G1_WALL;
        doc->grid2[i] = 0u;
        doc->custom_wall_mask[i] = 0u;
    }
    int32_t cw = (ow < new_w) ? ow : new_w;
    int32_t ch = (oh < new_h) ? oh : new_h;
    for (int32_t y = 0; y < ch; ++y) {
        for (int32_t x = 0; x < cw; ++x) {
            doc->grid1[y * new_w + x] = old_g1[y * ow + x];
            doc->grid2[y * new_w + x] = old_g2[y * ow + x];
            doc->custom_wall_mask[y * new_w + x] = old_cm[y * ow + x];
        }
    }
    /* Keep outer 2-tile ring solid */
    for (int32_t y = 0; y < new_h; ++y) {
        for (int32_t x = 0; x < new_w; ++x) {
            if (x < 2 || y < 2 || x >= new_w - 2 || y >= new_h - 2) {
                doc->grid1[y * new_w + x] = MIS_G1_WALL;
                doc->grid2[y * new_w + x] = 0u;
            }
        }
    }
    doc->map_w = new_w;
    doc->map_h = new_h;
    doc->modified = 1;
    doc->geometry_dirty = 1;
    mis_autowall_apply(doc, 1u);
    return 0;
}

/* Carve a rectangular room onto grid1 */
static void tmpl_carve_rect(ShMisDoc *doc, int32_t x0, int32_t y0, int32_t w, int32_t h) {
    for (int32_t y = y0; y < y0 + h; ++y) {
        for (int32_t x = x0; x < x0 + w; ++x) {
            if (x >= 2 && y >= 2 && x < doc->map_w - 2 && y < doc->map_h - 2) {
                doc->grid1[y * doc->map_w + x] &= ~MIS_G1_WALL;
            }
        }
    }
}

void mis_term_apply_default_ammo(MisTerminator *tm) {
    if (!tm) return;
    if (tm->wpn1 == 8u) {
        tm->ammo1    = 6u;
        tm->reserve1 = 1u;
    } else if (tm->wpn1 == 2u) {
        tm->ammo1    = 50u;
        tm->reserve1 = 2u;
    } else {
        tm->ammo1    = 0u;
        tm->reserve1 = 0u;
    }

    if (tm->wpn2 == 9u) {
        tm->ammo2    = 10u;
        tm->reserve2 = 1u;
    } else {
        tm->ammo2    = 0u;
        tm->reserve2 = 0u;
    }
}

static void tmpl_add_term(ShMisDoc *doc, int slot, int32_t x, int32_t y, uint32_t dir, uint32_t w1, uint32_t w2) {
    doc->terms[slot].flags = 0xC0000000u | (dir & 0xC0u);
    doc->terms[slot].x     = x;
    doc->terms[slot].y     = y;
    doc->terms[slot].wpn1  = w1;
    doc->terms[slot].wpn2  = w2;
    mis_term_apply_default_ammo(&doc->terms[slot]);
}

static void tmpl_add_door(ShMisDoc *doc, int idx, int32_t x, int32_t y, uint32_t dir, int kind) {
    doc->doors[idx].flags = mis_door_flags_for_kind(kind, dir, 0);
    doc->doors[idx].x     = x;
    doc->doors[idx].y     = y;
}

static void tmpl_add_portal(ShMisDoc *doc, int idx, int32_t x, int32_t y, uint32_t dir) {
    doc->portals[idx].flags = 0xC0000000u | (dir & 0xC0u);
    doc->portals[idx].x     = x;
    doc->portals[idx].y     = y;
}

void mis_init_template(ShMisDoc *doc, MisTemplateKind kind) {
    if (kind == MIS_TMPL_STARTER || kind == MIS_TMPL_CLEANSE) {
        mis_init_blank(doc, 32, 24, (kind == MIS_TMPL_CLEANSE) ? 6u : 1u);
        /* Deployment bay (left), central corridor, North & South burn rooms, Extraction bay (right) */
        tmpl_carve_rect(doc, 3, 9, 4, 5);    /* Deploy room */
        tmpl_carve_rect(doc, 7, 11, 18, 1);  /* Main E-W spine */
        tmpl_carve_rect(doc, 13, 4, 1, 15);  /* Cross corridor */
        tmpl_carve_rect(doc, 11, 3, 5, 3);   /* North nest room */
        tmpl_carve_rect(doc, 11, 18, 5, 3);  /* South nest room */
        tmpl_carve_rect(doc, 25, 9, 4, 5);   /* Extraction bay */
        /* Flanking portal stubs */
        tmpl_carve_rect(doc, 20, 4, 1, 7);   /* North-East spur */
        tmpl_carve_rect(doc, 20, 12, 1, 7);  /* South-East spur */

        tmpl_add_door(doc, 0, 7, 11, MIS_DIR_E, 0);
        tmpl_add_door(doc, 1, 13, 6, MIS_DIR_N, 0);
        tmpl_add_door(doc, 2, 13, 17, MIS_DIR_S, 0);
        tmpl_add_door(doc, 3, 24, 11, MIS_DIR_E, 1);
        tmpl_add_door(doc, 4, 20, 4, MIS_DIR_S, 5);
        tmpl_add_door(doc, 5, 20, 18, MIS_DIR_N, 5);

        tmpl_add_portal(doc, 0, 20, 3, MIS_DIR_S);
        tmpl_add_portal(doc, 1, 20, 19, MIS_DIR_N);

        tmpl_add_term(doc, 0, 5, 11, MIS_DIR_E, 1, 0);
        tmpl_add_term(doc, 1, 4, 11, MIS_DIR_E, 8, 0); /* Heavy Flamer */
        tmpl_add_term(doc, 2, 4, 10, MIS_DIR_E, 2, 0); /* Assault Cannon */
        tmpl_add_term(doc, 3, 4, 12, MIS_DIR_E, 1, 7); /* Storm Bolter + Chainfist */
        tmpl_add_term(doc, 4, 3, 11, MIS_DIR_E, 1, 0);

        /* Scripted standing order on Slot 1 (Flamer advances down corridor) */
        doc->orders[1].hdr[0] = 1;
        doc->orders[1].hdr[1] = 1;
        doc->orders[1].hdr[2] = 0x00u; /* active */
        doc->orders[1].step_count = 2;
        doc->orders[1].steps[0].opcode = 0x02u; /* Move */
        doc->orders[1].steps[0].x_fp   = (10u << 16) | 0x8000u;
        doc->orders[1].steps[0].y_fp   = (11u << 16) | 0x8000u;
        doc->orders[1].steps[1].opcode = 0x03u; /* Guard East */
        doc->orders[1].steps[1].x_fp   = (10u << 16) | 0x8000u;
        doc->orders[1].steps[1].y_fp   = (11u << 16) | 0x8000u;
        doc->orders[1].steps[1].param  = MIS_DIR_E;

        /* Flamer fuel pickup along corridor */
        doc->items[0].flags   = 0x80000000u;
        doc->items[0].x       = 13;
        doc->items[0].y       = 11;
        doc->items[0].subtype = 4;

        /* Objectives: Burn North + South rooms, reach Extraction */
        doc->objectives[0].flags = 0xC0000003u;
        doc->objectives[0].x = 11; doc->objectives[0].y = 3; doc->objectives[0].w = 5; doc->objectives[0].h = 3;
        doc->objectives[1].flags = 0xC0000003u;
        doc->objectives[1].x = 11; doc->objectives[1].y = 18; doc->objectives[1].w = 5; doc->objectives[1].h = 3;
        doc->objectives[2].flags  = 0xC0000001u;
        doc->objectives[2].param1 = 0x80000400u; /* All surviving Terminators */
        doc->objectives[2].x = 25; doc->objectives[2].y = 9; doc->objectives[2].w = 4; doc->objectives[2].h = 5;
    } else if (kind == MIS_TMPL_RETRIEVE) {
        mis_init_blank(doc, 32, 24, 3u); /* Cathedral */
        tmpl_carve_rect(doc, 3, 9, 4, 5);
        tmpl_carve_rect(doc, 7, 11, 18, 1);
        tmpl_carve_rect(doc, 25, 9, 4, 5); /* Vault room */
        tmpl_carve_rect(doc, 16, 4, 1, 15);
        tmpl_carve_rect(doc, 14, 3, 5, 3); /* Extraction room (north) */
        tmpl_carve_rect(doc, 14, 18, 5, 3);

        tmpl_add_door(doc, 0, 7, 11, MIS_DIR_E, 0);
        tmpl_add_door(doc, 1, 24, 11, MIS_DIR_E, 0);
        tmpl_add_door(doc, 2, 16, 6, MIS_DIR_N, 1);
        tmpl_add_door(doc, 3, 16, 17, MIS_DIR_S, 0);

        tmpl_add_portal(doc, 0, 16, 21, MIS_DIR_N);
        tmpl_add_portal(doc, 1, 29, 11, MIS_DIR_W);

        tmpl_add_term(doc, 0, 5, 11, MIS_DIR_E, 1, 0);
        tmpl_add_term(doc, 1, 4, 11, MIS_DIR_E, 1, 0);
        tmpl_add_term(doc, 2, 4, 10, MIS_DIR_E, 2, 0);
        tmpl_add_term(doc, 3, 4, 12, MIS_DIR_E, 1, 0);
        tmpl_add_term(doc, 4, 3, 11, MIS_DIR_E, 8, 0);

        doc->items[0].flags   = 0xC0000000u;
        doc->items[0].x       = 27;
        doc->items[0].y       = 11;
        doc->items[0].subtype = 6; /* Chalice / Relic */

        /* Objective 0: Retrieve 1 Relic into extraction zone */
        doc->objectives[0].flags  = 0x80800009u;
        doc->objectives[0].param1 = (6u << 16) | 1u;
        /* Objective 1: Extraction zone */
        doc->objectives[1].flags  = 0xC0000001u;
        doc->objectives[1].param1 = 0x80000400u;
        doc->objectives[1].x = 14; doc->objectives[1].y = 3; doc->objectives[1].w = 5; doc->objectives[1].h = 3;
    } else if (kind == MIS_TMPL_SURVIVAL) {
        mis_init_blank(doc, 28, 28, 7u); /* Sci-Fi Deck */
        tmpl_carve_rect(doc, 11, 11, 6, 6); /* Central command room */
        tmpl_carve_rect(doc, 13, 3, 1, 22); /* N-S corridor */
        tmpl_carve_rect(doc, 3, 13, 22, 1); /* E-W corridor */

        tmpl_add_door(doc, 0, 13, 10, MIS_DIR_N, 0);
        tmpl_add_door(doc, 1, 13, 17, MIS_DIR_S, 0);
        tmpl_add_door(doc, 2, 10, 13, MIS_DIR_W, 0);
        tmpl_add_door(doc, 3, 17, 13, MIS_DIR_E, 0);

        tmpl_add_portal(doc, 0, 13, 2, MIS_DIR_S);
        tmpl_add_portal(doc, 1, 13, 25, MIS_DIR_N);
        tmpl_add_portal(doc, 2, 2, 13, MIS_DIR_E);
        tmpl_add_portal(doc, 3, 25, 13, MIS_DIR_W);

        tmpl_add_term(doc, 0, 13, 12, MIS_DIR_N, 1, 0);
        tmpl_add_term(doc, 1, 13, 15, MIS_DIR_S, 1, 0);
        tmpl_add_term(doc, 2, 12, 13, MIS_DIR_W, 2, 0);
        tmpl_add_term(doc, 3, 15, 13, MIS_DIR_E, 8, 0);
        tmpl_add_term(doc, 4, 14, 14, MIS_DIR_N, 1, 6);

        doc->wave_params[1] = 45u;
        doc->wave_params[2] = 45u;
        doc->wave_params[4] = 4u;

        /* Survive 3 minutes */
        doc->objectives[0].flags  = 0x80000006u;
        doc->objectives[0].param1 = 0x80000003u;
    } else {
        /* Co-op Assault or Deathmatch Arena */
        int is_dm = (kind == MIS_TMPL_DEATHMATCH);
        mis_init_blank(doc, 32, 28, is_dm ? 8u : 14u);
        tmpl_carve_rect(doc, 3, 3, 5, 5);
        tmpl_carve_rect(doc, 24, 20, 5, 5);
        tmpl_carve_rect(doc, 13, 11, 6, 6);
        tmpl_carve_rect(doc, 8, 5, 18, 1);
        tmpl_carve_rect(doc, 5, 8, 1, 15);
        tmpl_carve_rect(doc, 26, 6, 1, 14);
        tmpl_carve_rect(doc, 6, 22, 18, 1);
        tmpl_carve_rect(doc, 15, 6, 1, 16);
        tmpl_carve_rect(doc, 6, 13, 20, 1);

        tmpl_add_door(doc, 0, 15, 10, MIS_DIR_N, 0);
        tmpl_add_door(doc, 1, 15, 17, MIS_DIR_S, 0);
        tmpl_add_door(doc, 2, 12, 13, MIS_DIR_W, 0);
        tmpl_add_door(doc, 3, 19, 13, MIS_DIR_E, 0);

        tmpl_add_portal(doc, 0, 26, 5, MIS_DIR_S);
        tmpl_add_portal(doc, 1, 5, 23, MIS_DIR_N);

        tmpl_add_term(doc, 0, 5, 5, MIS_DIR_E, 1, 0);
        tmpl_add_term(doc, 1, 4, 5, MIS_DIR_E, 2, 0);
        tmpl_add_term(doc, 2, 5, 4, MIS_DIR_S, 8, 0);
        tmpl_add_term(doc, 3, 26, 22, MIS_DIR_W, 1, 0);
        tmpl_add_term(doc, 4, 25, 22, MIS_DIR_W, 2, 0);

        if (is_dm) {
            doc->mission_flags = MIS_FLAG_NON_CAMPAIGN | MIS_FLAG_MP_DM;
            doc->objectives[0].flags  = 0x80000005u;
            doc->objectives[0].param1 = 0x80000014u; /* Kill 20 */
        } else {
            doc->mission_flags = MIS_FLAG_NON_CAMPAIGN;
            doc->objectives[0].flags  = 0xC0000001u;
            doc->objectives[0].param1 = 0x80000400u;
            doc->objectives[0].x = 24; doc->objectives[0].y = 20; doc->objectives[0].w = 5; doc->objectives[0].h = 5;
        }
    }

    mis_autowall_apply(doc, 1u);
    mis_nav_synthesize(doc);
    doc->modified = 1;
    doc->geometry_dirty = 0;
}
