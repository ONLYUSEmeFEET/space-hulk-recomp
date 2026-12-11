/*
 * sh_sprites_orig.c – Exact 1:1 Lift of HULKW95.EXE Sprites_LoadPartCCBs (0x004270D0),
 *                     Construct_Object (0x00428700), Wall_BindTilesetStyleTable (0x004305B0),
 *                     and CorpsePart Particle Pool (0x00404EB0..0x00405060).
 */

#include "recomp/sh_sprites_orig.h"

#include "recomp/sh_raster_orig.h"
#include "recomp/generated/sh_data_tables_orig.h"
#include "recomp/generated/sh_part_tables_orig.h"

#include <string.h>

ShResolvedWallset g_sh_ws_resolved;
ShCorpsePart      g_sh_corpse_parts[SH_MAX_CORPSE_PARTS];

static const ShCcbSpriteBank *s_part_banks[SH_PART_BANK_COUNT];
static int                    s_part_banks_bound = 0;

/* 1:1 lift of Sprites_LoadPartCCBs (0x004270D0) bank table binding */
void sh_orig_sprites_bind_banks(void) {
    ShSharedAssets *a = &g_sh.assets;
    /* Exact order of k_orig_part_bank_names[21] from tools/extract_hulkw95_tables.py */
    s_part_banks[0]  = &a->wpn_ccb[SH_WPN_POWER_GLOVE];    /* pglove */
    s_part_banks[1]  = &a->wpn_ccb[SH_WPN_STORM_BOLTER];   /* boltr */
    s_part_banks[2]  = &a->wpn_ccb[SH_WPN_HEAVY_FLAMER];   /* flamer */
    s_part_banks[3]  = &a->wpn_ccb[SH_WPN_ASSAULT_CANNON]; /* cannon */
    s_part_banks[4]  = &a->wpn_ccb[SH_WPN_LIGHTNING_CLAW]; /* claws */
    s_part_banks[5]  = &a->wpn_ccb[SH_WPN_THUNDER_HAMMER]; /* hammer */
    s_part_banks[6]  = &a->wpn_ccb[SH_WPN_POWER_SWORD];    /* psword */
    s_part_banks[7]  = &a->wpn_ccb[SH_WPN_CHAIN_FIST];     /* cfist */
    s_part_banks[8]  = &a->wpn_ccb[SH_WPN_STORM_SHIELD];   /* shield */
    s_part_banks[9]  = &a->stealer_ccb;                    /* stealers */
    s_part_banks[10] = &a->hybrid_ccb;                     /* hybrid */
    s_part_banks[11] = &a->patriach_ccb;                   /* patriach */
    s_part_banks[12] = &a->magus_ccb;                      /* magus */
    s_part_banks[13] = &a->traitor_ccb;                    /* traitors */
    s_part_banks[14] = &a->flames_ccb;                     /* othrflms */
    s_part_banks[15] = &a->expl_ccb;                       /* othr_ex */
    s_part_banks[16] = &a->expl_ccb;                       /* othrstex (fallback to expl_ccb) */
    s_part_banks[17] = &a->term_ccb;                       /* term */
    s_part_banks[18] = &a->tdeath_ccb;                     /* tdeath */
    s_part_banks[19] = &a->gore_ccb;                       /* gore */
    s_part_banks[20] = &a->object_ccb;                     /* object */
    s_part_banks_bound = 1;
}

const ShCcbFrame *sh_orig_get_part_frame(int bank_id, int frame_idx) {
    if (!s_part_banks_bound) sh_orig_sprites_bind_banks();
    if (bank_id < 0 || bank_id >= SH_PART_BANK_COUNT) return NULL;
    const ShCcbSpriteBank *bank = s_part_banks[bank_id];
    if (!bank || !bank->frames || frame_idx < 0 || (size_t)frame_idx >= bank->frame_count) {
        return NULL;
    }
    return &bank->frames[frame_idx];
}

/* 1:1 lift of Construct_Object (0x00428700) */
void sh_orig_construct_object(uint8_t *dst_fb,
                              int      is_stealer,
                              int      octant,
                              uint32_t anim_frame,
                              int      right_wpn,
                              int      left_wpn,
                              int32_t  scale_f16,
                              int32_t  anchor_x_f16,
                              int32_t  anchor_y_f16,
                              int32_t  z_fixed,
                              int      fullbright) {
    if (!dst_fb || scale_f16 <= 0) return;
    if (!s_part_banks_bound) sh_orig_sprites_bind_banks();

    /* Exact 0x00428700 weapon 9/19 remap */
    if (right_wpn == 9 || right_wpn == 19) right_wpn -= 9;
    if (left_wpn  == 9 || left_wpn  == 19) left_wpn  -= 9;

    uint32_t alt_bit = anim_frame & 0x8000u;
    uint32_t alt_idx = 0;
    uint32_t walk_idx = 0;
    if (alt_bit == 0) {
        walk_idx = anim_frame & 0xFFu;
    } else {
        alt_idx  = anim_frame & 0xFFu;
    }

    const OrigPartSlot *slots = NULL;
    int max_slots = 0;
    if (!is_stealer) {
        if (octant < 0 || octant >= 8) octant &= 7;
        slots = k_orig_term_part_layouts[octant];
        max_slots = 6;
    } else {
        if (octant < 0 || octant >= 12) octant %= 12;
        if (octant < 0) octant = 0;
        slots = k_orig_stealer_part_layouts[octant];
        max_slots = 3;
    }

    const uint8_t *shade = sh_orig_apply_distance_light(z_fixed, fullbright, 0, 0);
    int32_t bob_delta = 0;
    int32_t base_bob_ref = 0;

    for (int s = 0; s < max_slots; ++s) {
        int base_idx = slots[s].part_index;
        if (base_idx < 0 || base_idx >= SH_SINGLE_PART_COUNT) break;

        if (s == 0) {
            base_bob_ref = k_orig_single_parts[base_idx].y_bob_ref;
        }

        uint32_t pf = slots[s].part_flags;
        int idx = base_idx;
        if ((pf & 0x10u) && alt_bit != 0) idx += (int)alt_idx;
        if (pf & 0x01u)                   idx += (int)walk_idx;
        if (pf & 0x02u)                   idx += right_wpn;
        if (pf & 0x04u)                   idx += left_wpn;

        if (idx < 0 || idx >= SH_SINGLE_PART_COUNT) continue;
        const OrigSinglePart *part = &k_orig_single_parts[idx];
        if (s == 0) {
            bob_delta = base_bob_ref - part->y_bob_ref;
        }
        if (pf & 0x20u) continue;

        const ShCcbFrame *frame = sh_orig_get_part_frame(part->bank_id, part->frame_idx);
        if (!frame || !frame->pixels) continue;

        ShOrigCel cel;
        sh_orig_cel_from_frame(&cel, frame);
        cel.plut = shade;

        int32_t px = part->x;
        int32_t py = part->y;
        int32_t flip_dir = 1;
        if ((part->flip_flags & 1u) != 0) {
            cel.flags |= SH_CEL_FLAG_HFLIP;
            flip_dir = -1;
            px = 160 - px;
        }

        int32_t x0 = (px - 80) * scale_f16 + ((anchor_x_f16 >> 16) << 16);
        int32_t y0 = (py + bob_delta - 110) * scale_f16 + ((anchor_y_f16 >> 16) << 16);
        int32_t sw = (int32_t)(((int64_t)frame->width  * (int64_t)scale_f16) >> 16);
        int32_t sh = (int32_t)(((int64_t)frame->height * (int64_t)scale_f16) >> 16);

        if (flip_dir < 0) {
            /* H-flipped parts in HULKW95.EXE extend left from x0 (x0 - sw .. x0) */
            cel.x0 = x0 - (sw << 16);
            cel.x1 = x0;
        } else {
            cel.x0 = x0;
            cel.x1 = x0 + (sw << 16);
        }
        cel.y0 = y0;
        cel.y1 = y0;
        cel.x2 = cel.x1;
        cel.y2 = y0 + (sh << 16);
        cel.x3 = cel.x0;
        cel.y3 = cel.y2;

        sh_orig_draw_cel(dst_fb, &cel, 1, 0);
    }
}

/* ============================================================================
 * Wall_Init Slot Resolver (0x00427800) & Wall_BindTilesetStyleTable (0x004305B0)
 * ============================================================================ */

static const ShCcbFrame *resolve_ws_ref(OrigTexRef ref) {
    const ShCcbSpriteBank *b = NULL;
    if (ref.bank == 0)      b = &g_sh.wallset.wall_ccb;
    else if (ref.bank == 1) b = &g_sh.wallset.door_ccb;
    else if (ref.bank == 2) b = &g_sh.wallset.blood_ccb;
    if (!b || !b->frames || ref.frame < 0 || (size_t)ref.frame >= b->frame_count) {
        return NULL;
    }
    return &b->frames[ref.frame];
}

void sh_orig_wall_bind_resolved(uint32_t wallset_id) {
    if (wallset_id < 1u || wallset_id > 16u) wallset_id = 1u;
    const OrigWallsetSlotMap *m = &k_orig_wallset_maps[wallset_id - 1u];
    memset(&g_sh_ws_resolved, 0, sizeof(g_sh_ws_resolved));
    g_sh_ws_resolved.wallset_id = wallset_id;

    for (int i = 0; i < 24; ++i) g_sh_ws_resolved.wall_slots[i] = resolve_ws_ref(m->wall_slots[i]);
    for (int i = 0; i < 10; ++i) g_sh_ws_resolved.door_slots[i] = resolve_ws_ref(m->door_slots[i]);
    /* Verified in SCIFIW/ROCKW patch tables:
     *   0x0049CB70[8] (m->blood_a) = FLOOR textures (indexed by Grid2 floor nibble)
     *   0x0049D360[8] (m->blood_b) = CEILING textures (indexed by Grid2 ceiling nibble)
     *   m->floor_slot / m->ceil_slot = special/blood overlay slots */
    for (int i = 0; i < 8;  ++i) g_sh_ws_resolved.blood_a[i]    = resolve_ws_ref(m->blood_a[i]);
    for (int i = 0; i < 8;  ++i) g_sh_ws_resolved.blood_b[i]    = resolve_ws_ref(m->blood_b[i]);
    for (int i = 0; i < 4;  ++i) g_sh_ws_resolved.anim_slots[i] = resolve_ws_ref(m->anim_slots[i]);
    g_sh_ws_resolved.floor_tex = g_sh_ws_resolved.blood_a[0];
    g_sh_ws_resolved.ceil_tex  = g_sh_ws_resolved.blood_b[0];
    if (!g_sh_ws_resolved.floor_tex && g_sh.wallset.wall_ccb.frame_count > 0) {
        g_sh_ws_resolved.floor_tex = &g_sh.wallset.wall_ccb.frames[0];
    }
    if (!g_sh_ws_resolved.ceil_tex) {
        g_sh_ws_resolved.ceil_tex = g_sh_ws_resolved.floor_tex;
    }

    /* Exact Wall_BindTilesetStyleTable (0x004305B0) */
    const uint8_t *sty_a = k_orig_style_ws_02;
    const uint8_t *sty_b = k_orig_style_ws_def_b;
    g_sh_ws_resolved.anim_seq = k_orig_wall_anim_seq_def;

    switch (wallset_id) {
        case 1: case 10: case 11: sty_a = k_orig_style_ws_01_10_11; break;
        case 2:                   sty_a = k_orig_style_ws_02; g_sh_ws_resolved.anim_seq = k_orig_wall_anim_seq_rock; break;
        case 3:                   sty_a = k_orig_style_ws_03_a; sty_b = k_orig_style_ws_03_b; break;
        case 4:                   sty_a = k_orig_style_ws_04; break;
        case 5:                   sty_a = k_orig_style_ws_05; break;
        case 6:                   sty_a = k_orig_style_ws_06; break;
        case 7:                   sty_a = k_orig_style_ws_07; break;
        case 8:                   sty_a = k_orig_style_ws_08; break;
        case 9:                   sty_a = k_orig_style_ws_09; g_sh_ws_resolved.anim_seq = k_orig_wall_anim_seq_rock; break;
        case 12: case 16:         sty_a = k_orig_style_ws_12_16; break;
        case 13: case 14:         sty_a = k_orig_style_ws_13_14; break;
        case 15:                  sty_a = k_orig_style_ws_15; break;
        default:                  break;
    }

    for (int i = 0; i < 16; ++i) {
        ShWallStyleDesc *d = &g_sh_ws_resolved.styles[i];
        int ga = (sty_a[i] & 7) * 3;
        int gb = (sty_b[i] & 7) * 3;
        d->tex_top = g_sh_ws_resolved.wall_slots[ga + 0];
        d->tex_mid = g_sh_ws_resolved.wall_slots[gb + 1];
        d->tex_bot = g_sh_ws_resolved.wall_slots[ga + 2];
        if (!d->tex_top) d->tex_top = g_sh_ws_resolved.wall_slots[0];
        if (!d->tex_mid) d->tex_mid = d->tex_top;
        if (!d->tex_bot) d->tex_bot = d->tex_top;

        d->cols  = 2;
        d->rows  = 2;
        d->flags = 0;
        d->verts = ((sty_a[i] & 8) || (sty_b[i] & 8)) ? k_orig_verts_alt : k_orig_verts_flat;
        d->is_animated = (((sty_a[i] & 0x10) != 0) || ((sty_b[i] & 0x10) != 0)) ? 1 : 0;
        if (((sty_a[i] & 0x20) != 0) || ((sty_b[i] & 0x20) != 0)) {
            d->rows  = 4;
            d->verts = k_orig_verts_curved;
            d->flags = 0x400000u;
        }
    }
}

void sh_orig_wall_tick_animated(void) {
    if ((g_sh.GameTicks & 3u) == 0u) {
        g_sh_ws_resolved.anim_idx = (g_sh_ws_resolved.anim_idx + 1) % 6;
    }
}

/* ============================================================================
 * CorpsePart Particle Pool (0x00404EB0..0x00405060)
 * ============================================================================ */

void sh_orig_corpse_part_clear_pool(void) {
    memset(g_sh_corpse_parts, 0, sizeof(g_sh_corpse_parts));
}

void sh_orig_corpse_part_spawn(int32_t x, int32_t y, int is_stealer) {
    for (int k = 0; k < 4; ++k) {
        for (int i = 0; i < SH_MAX_CORPSE_PARTS; ++i) {
            if (!g_sh_corpse_parts[i].active) {
                ShCorpsePart *p = &g_sh_corpse_parts[i];
                p->active    = 1;
                p->x         = x;
                p->y         = y;
                p->height    = 0x6000;
                int j        = (int)(sh_rand_raw() & 31u);
                p->vx        = k_orig_corpse_jitter_x[j] >> 3;
                p->vy        = k_orig_corpse_jitter_y[j] >> 3;
                p->vz        = 0x1200 + (int32_t)(sh_rand_raw() & 0x0FFFu);
                p->frame_idx = is_stealer ? (int)(sh_rand_raw() & 7u) : (8 + (int)(sh_rand_raw() & 3u));
                p->timer     = 14 + (int)(sh_rand_raw() & 7u);
                break;
            }
        }
    }
}

void sh_orig_corpse_part_tick_all(void) {
    for (int i = 0; i < SH_MAX_CORPSE_PARTS; ++i) {
        ShCorpsePart *p = &g_sh_corpse_parts[i];
        if (!p->active) continue;
        p->x      += p->vx;
        p->y      += p->vy;
        p->height += p->vz;
        p->vz     -= 0x0400;
        if (p->height < 0) {
            p->height = 0;
            p->vx = 0;
            p->vy = 0;
            p->vz = 0;
        }
        if (--p->timer <= 0) {
            p->active = 0;
        }
    }
}
