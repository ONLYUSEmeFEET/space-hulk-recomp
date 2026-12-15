/*
 * mis_format.h - Pure-C11 Space Hulk (1996 PC) 74,796-byte .MIS binary codec,
 *                lookup tables, starter templates, and standing-order helpers.
 *
 * Strictly ISO C11 (MinGW GCC + MSVC /std:c11 compatible), zero SDL/GL deps.
 */
#ifndef SH_MIS_FORMAT_H
#define SH_MIS_FORMAT_H

#include <stddef.h>
#include <stdint.h>

#define MIS_FILE_SIZE        0x1242Cu /* 74,796 bytes */
#define MIS_MAX_TILES        7500u
#define MIS_MIN_DIM          16
#define MIS_MAX_DIM          150

#define MIS_MAX_DOORS        41
#define MIS_SAFE_MAX_DOORS   40
#define MIS_MAX_PORTALS      15
#define MIS_MAX_OBJECTIVES   12
#define MIS_MAX_ORDER_TRACKS 10
#define MIS_MAX_ORDER_STEPS  50
#define MIS_SAFE_ORDER_STEPS 49
#define MIS_MAX_ALIENS       20
#define MIS_MAX_TERMINATORS  10
#define MIS_MAX_ITEMS        10
#define MIS_MAX_RAND_SPAWNS  8

/* Verified binary section offsets inside the 74,796-byte .MIS file */
#define MIS_OFF_HEADER        0x00000u
#define MIS_OFF_GRID1         0x00018u
#define MIS_OFF_GRID2         0x07548u
#define MIS_OFF_DOORS         0x0EA78u
#define MIS_OFF_DOORS_PAD     0x0F03Cu
#define MIS_OFF_PORTALS       0x0F040u
#define MIS_OFF_PORTALS_PAD   0x0F1E4u
#define MIS_OFF_OBJECTIVES    0x0F1E8u
#define MIS_OFF_ORDER_QUEUES  0x0F338u
#define MIS_OFF_ORDER_HDRS    0x11278u
#define MIS_OFF_WAVE_PARAMS   0x112C8u
#define MIS_OFF_ALIENS        0x112E0u
#define MIS_OFF_SQUAD_HDR     0x11B00u
#define MIS_OFF_TERMINATORS   0x11B08u
#define MIS_OFF_OBJ_HDR       0x12238u
#define MIS_OFF_ITEMS         0x12240u
#define MIS_OFF_REINF_HDR     0x123D0u
#define MIS_OFF_RAND_SPAWNS   0x123D8u
#define MIS_OFF_TAIL          0x12418u

/* Runtime guest VA base of mission buffer */
#define MIS_GUEST_VA_BASE     0x00460500u
#define MIS_GUEST_ORDER_VA    (MIS_GUEST_VA_BASE + MIS_OFF_ORDER_QUEUES)

/* Grid1 bits stored on disk */
#define MIS_G1_WALL           0x00000001u
#define MIS_G1_HAZARD         0x00100000u
#define MIS_G1_TRIGGER        0x00400000u
#define MIS_G1_NAV_WAYPOINT   0x00800000u

/* Grid2 bits stored on disk */
#define MIS_G2_WALL_W_MASK    0x0000000Fu
#define MIS_G2_WALL_E_MASK    0x000000F0u
#define MIS_G2_WALL_N_MASK    0x00000F00u
#define MIS_G2_WALL_S_MASK    0x0000F000u
#define MIS_G2_DOUBLE_HEIGHT  0x00200000u
#define MIS_G2_CEILING_LAMP   0x00400000u
#define MIS_G2_FLOOR_DECAL    0x00800000u

/* Cardinal facings (8-bit angle in low byte) */
#define MIS_DIR_N             0x00u
#define MIS_DIR_E             0x40u
#define MIS_DIR_S             0x80u
#define MIS_DIR_W             0xC0u

/* Mission flags (+0x12428) */
#define MIS_FLAG_HAS_ORDERS   0x00000001u
#define MIS_FLAG_NON_CAMPAIGN 0x00004000u
#define MIS_FLAG_MP_SLOTS     0x00020000u
#define MIS_FLAG_MP_COOP      0x00120000u
#define MIS_FLAG_MP_DM        0x002A0000u

typedef struct MisDoor {
    uint32_t flags; /* bit 31 = active, low byte = dir, 0x03 = open, 0xF00 = kind */
    int32_t  x;     /* tile x (stored as x << 16 on disk) */
    int32_t  y;     /* tile y (stored as y << 16 on disk) */
} MisDoor;

typedef struct MisPortal {
    uint32_t flags; /* 0xC0000000 | facing */
    int32_t  x;
    int32_t  y;
} MisPortal;

typedef struct MisObjective {
    uint32_t flags; /* bit 31 = active, bit 30 = has map focus, low nibble 1..9 = type */
    uint32_t param1;
    uint32_t param2;
    int32_t  x;     /* tile rect (stored as << 16) */
    int32_t  y;
    int32_t  w;
    int32_t  h;
} MisObjective;

typedef struct MisOrderStep {
    uint32_t opcode;
    uint32_t x_fp;  /* 16.16 fixed point or param */
    uint32_t y_fp;
    uint32_t param;
} MisOrderStep;

typedef struct MisOrderTrack {
    uint8_t      hdr[4]; /* hdr[2] bit 0x40 = inactive */
    uint32_t     ptr;    /* base guest VA (0x0046F838 + i*0x320) */
    int          step_count;
    MisOrderStep steps[MIS_MAX_ORDER_STEPS];
} MisOrderTrack;

typedef struct MisAlien {
    uint32_t flags;    /* 0xC0000000 | facing */
    int32_t  x;        /* tile x (stored as (x<<16)|0x8000) */
    int32_t  y;        /* tile y */
    uint32_t class_id; /* rec[11]: 0x401, 0x801, 0x1001, 0x80001, 0x100001 */
} MisAlien;

typedef struct MisTerminator {
    uint32_t flags;    /* 0xC0000000 | facing */
    int32_t  x;        /* tile x (stored as (x<<16)|0x8000) */
    int32_t  y;        /* tile y */
    uint32_t wpn1;     /* rec[8]: primary weapon (1,2,3,4,8) */
    uint32_t wpn2;     /* rec[9]: secondary weapon (0,3,5,6,7,9) */
    uint32_t ammo1;    /* rec[14] (+0x38): primary ammo (Flamer=6, Assault Cannon=50) */
    uint32_t ammo2;    /* rec[15] (+0x3C): secondary ammo (Cyclone=10) */
    uint32_t reserve1; /* rec[27] (+0x6C): primary reserve canisters/drums (0..3) */
    uint32_t reserve2; /* rec[26] (+0x68): secondary reserve racks (0..2) */
} MisTerminator;

typedef struct MisItem {
    uint32_t flags;   /* 0x80000000 / 0xC0000000 / 0x80001000 */
    int32_t  x;       /* tile x (stored as (x<<16)|0x8000) */
    int32_t  y;       /* tile y */
    uint8_t  subtype; /* byte +0x21 (1..10) */
} MisItem;

typedef struct ShMisDoc {
    /* Authoritative 74,796-byte backing buffer for bit-exact reserved/padding preservation */
    uint8_t       raw[MIS_FILE_SIZE];

    /* Parsed high-level fields */
    uint32_t      scale_ambient;
    uint32_t      scale_marine;
    uint32_t      scale_stealer;
    int32_t       map_w;
    int32_t       map_h;

    uint32_t      grid1[MIS_MAX_TILES];
    uint32_t      grid2[MIS_MAX_TILES];
    /* Editor-only per-tile 4-bit mask: bit 0=W, 1=E, 2=N, 3=S explicitly painted by user */
    uint8_t       custom_wall_mask[MIS_MAX_TILES];

    MisDoor       doors[MIS_MAX_DOORS];
    MisPortal     portals[MIS_MAX_PORTALS];
    MisObjective  objectives[MIS_MAX_OBJECTIVES];
    MisOrderTrack orders[MIS_MAX_ORDER_TRACKS];

    uint32_t      wave_params[6]; /* [0]=mode(1), [1]=init_delay, [2]=interval, [3]=accel, [4]=wave_size, [5]=mult */
    MisAlien      aliens[MIS_MAX_ALIENS];
    MisTerminator terms[MIS_MAX_TERMINATORS];
    MisItem       items[MIS_MAX_ITEMS];

    int32_t       rand_spawn_x[MIS_MAX_RAND_SPAWNS]; /* 0 = unused, else tile x */
    int32_t       rand_spawn_y[MIS_MAX_RAND_SPAWNS];
    uint8_t       rand_spawn_used[MIS_MAX_RAND_SPAWNS];

    uint32_t      freeze_cap;
    uint32_t      theme_id;      /* 1..16 */
    uint32_t      lighting;      /* default 64 */
    uint32_t      mission_flags;

    /* Set to 1 if user edited any field (triggers structured repack on save; 0 = lossless raw) */
    int           modified;
    /* Set to 1 if grid geometry changed (triggers nav-waypoint synthesis on save) */
    int           geometry_dirty;
} ShMisDoc;

typedef struct MisThemeInfo {
    uint32_t    id;
    const char *name;
    uint8_t     double_height;
    uint8_t     floor_rgb[3];
    uint8_t     wall_rgb[3];
    uint8_t     accent_rgb[3];
} MisThemeInfo;

typedef enum MisTemplateKind {
    MIS_TMPL_STARTER = 0,
    MIS_TMPL_CLEANSE,
    MIS_TMPL_RETRIEVE,
    MIS_TMPL_SURVIVAL,
    MIS_TMPL_COOP,
    MIS_TMPL_DEATHMATCH,
    MIS_TMPL_COUNT
} MisTemplateKind;

/* Little-endian serialization helpers */
uint32_t mis_rd_u32(const uint8_t *p);
void     mis_wr_u32(uint8_t *p, uint32_t v);

/* Deserialize/serialize between doc->raw[74796] and typed fields */
void mis_unpack_raw(ShMisDoc *doc);
void mis_pack_raw(ShMisDoc *doc);

/* Compact active doors contiguously into 0..N-1 and zero N..40 */
int  mis_compact_doors(ShMisDoc *doc);

/* File I/O (atomic temp-file rename on save) */
int  mis_load_file(const char *path, ShMisDoc *doc, char *err, size_t err_sz);
int  mis_save_file(const char *path, ShMisDoc *doc, char *err, size_t err_sz);

/* Initialize blank map, resize grid, or build one of the 6 starter templates */
void mis_term_apply_default_ammo(MisTerminator *tm);
void mis_init_blank(ShMisDoc *doc, int32_t w, int32_t h, uint32_t theme_id);
int  mis_resize_grid(ShMisDoc *doc, int32_t new_w, int32_t new_h);
void mis_init_template(ShMisDoc *doc, MisTemplateKind kind);

/* Lookup tables & human-readable names */
const MisThemeInfo *mis_theme_info(uint32_t theme_id);
const char         *mis_dir_name(uint32_t dir);
const char         *mis_door_kind_name(uint32_t flags);
uint32_t            mis_door_flags_for_kind(int kind_idx, uint32_t dir, int start_open);
int                 mis_door_kind_index(uint32_t flags);
const char         *mis_weapon_name(uint32_t wpn_id);
const char         *mis_alien_class_name(uint32_t class_id);
const char         *mis_item_subtype_name(uint8_t subtype);
const char         *mis_obj_type_name(uint32_t type);
const char         *mis_order_opcode_name(uint32_t op);
const char         *mis_template_name(MisTemplateKind kind);

/* Helper: step tile (x,y) one cell in cardinal direction */
void     mis_step_dir(int32_t x, int32_t y, uint32_t dir, int32_t *ox, int32_t *oy);
uint32_t mis_dir_toward_nearest_door(const ShMisDoc *doc, int32_t x, int32_t y, uint32_t fallback_dir);

/* Helper: check if tile (x,y) is in bounds and walkable */
int  mis_tile_walkable(const ShMisDoc *doc, int32_t x, int32_t y);

#endif /* SH_MIS_FORMAT_H */
