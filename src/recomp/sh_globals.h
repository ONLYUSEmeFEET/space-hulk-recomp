/*
 * sh_globals.h – Exact HULKW95.EXE Global State (`0x0045A000..0x004A6254`).
 *
 * Mirrors every verified global variable, mission workspace array, wallset cel table,
 * palette/LUT buffer, and runtime timer from `HULKW95.EXE`, annotated with its original VA.
 */

#ifndef SH_GLOBALS_H
#define SH_GLOBALS_H

#include "formats/sh_audio_formats.h"
#include "formats/sh_gfx_formats.h"
#include "formats/sh_huff.h"
#include "platform/config_ini.h"
#include "platform/fs_hulkdata.h"
#include "platform/input_sdl.h"
#include "recomp/sh_orig_structs.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SH_MAX_DOORS        41
#define SH_MAX_ENTRY_POINTS 15
#define SH_MAX_OBJECTIVES   12
#define SH_MAX_SCRIPTS      10
#define SH_MAX_ORDERS_BUF   50
#define SH_MAX_STEALERS     32
#define SH_ORIG_MIS_STEALERS 20
#define SH_MAX_TERMINATORS  10
#define SH_MAX_OBJECTS      10
#define SH_MAX_FLAMES       30
#define SH_GRID_CELLS       7500
#define SH_MISSION_COUNT    70
#define SH_TERM_NAME_COUNT  28

/* Screen resolution (exact 1996 PC retail 320x240) */
#define SH_SCREEN_W         320
#define SH_SCREEN_H         240

/* Exact retail simulation pacing (CoreSimAndRender 0x00414E20 & Hal_WaitFramePacing 0x004166B0):
 * Waits DAT_0045D6D0 * 18 ms per sim tick (4*18 = 72 ms normal ~13.89 Hz, ramps to 8*18 = 144 ms
 * ~6.94 Hz during Close Assault). MissionClockMs advances by 0x53 (83 ms) per sim tick. */
#define SH_PACE_MS_PER_TICK   18u
#define SH_PACE_NORMAL_TICKS  4
#define SH_PACE_CA_TICKS      8
#define SH_CLOCK_MS_PER_TICK  0x53u
#define SH_SIM_HZ             30 /* UI/Frontend menu polling rate */

/* Weapon IDs (verified in InitWeaponMasks 0x00414CC0 & Terminator.RightWeapon/LeftWeapon) */
typedef enum ShWeaponId {
    SH_WPN_POWER_GLOVE     = 0,
    SH_WPN_STORM_BOLTER    = 1,
    SH_WPN_ASSAULT_CANNON  = 2,
    SH_WPN_POWER_SWORD     = 3,
    SH_WPN_THUNDER_HAMMER  = 4,
    SH_WPN_STORM_SHIELD    = 5,
    SH_WPN_CHAIN_FIST      = 6,
    SH_WPN_LIGHTNING_CLAW  = 7,
    SH_WPN_HEAVY_FLAMER    = 8,
    SH_WPN_POWER_FIST_ALT  = 9
} ShWeaponId;

/* Mission end flags (DAT_0045d6e4) */
#define SH_END_NONE          0x0000u
#define SH_END_ABORT         0x0001u
#define SH_END_VICTORY       0x0002u
#define SH_END_FAIL_OBJ      0x0100u
#define SH_END_SQUAD_DEAD    0x0400u
#define SH_END_QUIT_TRAINING 0x0800u

/* MissionFlags bits (0x00472928) */
#define SH_MF_HAS_SCRIPTS    0x00000001u
#define SH_MF_START_TACTICAL 0x00000004u
#define SH_MF_NON_CAMPAIGN   0x00004000u
#define SH_MF_MULTIPLAYER    0x00020000u
#define SH_MF_BULKHEAD_UPG   0x00040000u
#define SH_MF_NOMAP          0x00000010u
#define SH_MF_PFG            0x00000020u
#define SH_MF_FALSE_BLIPS    0x00000040u
#define SH_MF_NOSCAN         0x00000080u
#define SH_MF_RELOAD         0x00000200u

/* Objective types (verified against all 69 retail .MIS files & HULKW95.EXE 0x00405060) */
typedef enum ShObjType {
    SH_OBJ_AREA  = 1,  /* Reach exit/extraction area */
    SH_OBJ_KILL  = 2,  /* Kill target/aliens */
    SH_OBJ_FLAME = 3,  /* Cleanse room with Heavy Flamer */
    SH_OBJ_SURV  = 4,  /* Survive / hold area / waypoint */
    SH_OBJ_RELIC = 5,  /* Retrieve relic/artifact */
    SH_OBJ_POWER = 6,  /* Activate/destroy power generator */
    SH_OBJ_EXPL  = 7,  /* Plant explosives / detonate */
    SH_OBJ_SWCH  = 8,  /* Flip switch / control panel */
    SH_OBJ_SEAL  = 9,  /* Seal doors / hull breach */
    SH_OBJ_CAT   = 10, /* Retrieve / escort C.A.T. unit */
    SH_OBJ_CNTCT = 11  /* Make contact / rescue */
} ShObjType;

/* Frontend / App Mode (MainGame 0x0040ECE0) */
typedef enum ShAppScreen {
    SH_APP_INTRO_TGV = 0,
    SH_APP_TITLE,
    SH_APP_ANTECHAMBER,
    SH_APP_CHAPEL_CAMPAIGN,
    SH_APP_LIBRARY_VIGIL,
    SH_APP_OPTIONS,
    SH_APP_KEYBINDS,
    SH_APP_PLAYING,
    SH_APP_TACTICAL,
    SH_APP_PAUSE,
    SH_APP_BRIEFING,
    SH_APP_CHEAT_MENU,
    SH_APP_DEBRIEF,
    SH_APP_QUIT
} ShAppScreen;

/* INEEDHELP cheat bitmask (0x0040FD40) */
#define SH_CHEAT_GODMODE    0x0001u
#define SH_CHEAT_INF_AMMO   0x0002u
#define SH_CHEAT_INF_FREEZE 0x0004u

typedef struct ShMissionCatalogInfo {
    const char *file_stem;   /* Exact 0x0045FA10 stem (e.g. "TUT3", "CMP01") */
    const char *title;       /* Display name */
    uint8_t     category;    /* 0=Training, 1=Historical, 2=Deathwing/Orig, 3=Standalone, 4=Campaign */
    uint8_t     is_campaign; /* 1 for CMP01..CMP20 */
} ShMissionCatalogInfo;

typedef struct ShWallsetAssets {
    uint32_t        wallset_id;
    ShPalette256    palette;
    ShPalLut        brt;         /* 32 x 256 brightness/distance LUT */
    ShPalLut        blc;         /* 256 x 256 blend/blood LUT */
    ShPalLut        luc;         /* 256 x 256 translucency LUT */
    ShPalLut        scn;         /* 14 x 256 scanner LUT */
    ShCcbSpriteBank wall_ccb;    /* *W.CCB (floors, walls, ceilings) */
    ShCcbSpriteBank door_ccb;    /* *D.CCB (doors) */
    ShCcbSpriteBank blood_ccb;   /* *B.CCB (blood overlays) */
    int             floor_idx[2];
    int             wall_idx[8];
    int             roof_idx[2];
    int             loaded;
} ShWallsetAssets;

typedef struct ShSharedAssets {
    /* Character & sprite banks (Wall_Init 0x00427800) */
    ShCcbSpriteBank term_ccb;      /* TERM.CCB */
    ShCcbSpriteBank stealer_ccb;   /* STEALERS.CCB */
    ShCcbSpriteBank hybrid_ccb;    /* HYBRID.CCB */
    ShCcbSpriteBank magus_ccb;     /* MAGUS.CCB */
    ShCcbSpriteBank patriach_ccb;  /* PATRIACH.CCB */
    ShCcbSpriteBank traitor_ccb;   /* TRAITORS.CCB */
    ShCcbSpriteBank object_ccb;    /* OBJECT.CCB */
    ShCcbSpriteBank flames_ccb;    /* OTHRFLMS.CCB */
    ShCcbSpriteBank expl_ccb;      /* OTHR_EX.CCB */
    ShCcbSpriteBank bullet_cel;    /* ART/BULLET.CEL (3D bolt tracer) */
    ShCcbSpriteBank gore_ccb;      /* GORE.CCB */
    ShCcbSpriteBank scanner_ccb;   /* SCANNER.CCB */
    ShCcbSpriteBank text_ccb;      /* TEXT.CCB */
    ShCcbSpriteBank tdeath_ccb;    /* TDEATH.CCB */

    /* First-person weapon banks (indexed by ShWeaponId 0..9) */
    ShCcbSpriteBank wpn_cel[10];   /* ART/SB.CEL, HF.CEL, AC.CEL, PS.CEL, TH.CEL, SS.CEL, CF.CEL, LC.CEL, PG.CEL */
    ShCcbSpriteBank wpn_cel2[10];  /* ART/SB2.CEL etc. */
    ShCcbSpriteBank wpn_ccb[10];   /* CCB/BOLTR.CCB, FLAMER.CCB, CANNON.CCB, etc. */

    /* Frontend & HUD images/LUTs */
    ShIndexedImage  banner_lbm;    /* ART/BANNER.LBM */
    ShIndexedImage  moody_lbm;     /* ART/MOODY.LBM */
    ShIndexedImage  chpend_lbm;    /* ART/CHPENDFM.LBM */
    ShIndexedImage  libend_lbm;    /* ART/LIBENDFM.LBM */
    ShPalette256    front_pal;     /* PAL/FRONTPAL.LBM */
    ShPalLut        front_brt;     /* PAL/FRONT.BRT */
    ShPalLut        front_blc;     /* PAL/FRONT.BLC */
    ShPalLut        front_luc;     /* PAL/FRONT.LUC */
    ShPalLut        front_scn;     /* PAL/FRONT.SCN */

    /* Audio banks */
    ShFrmBank       hulkfx_frm;    /* SOUND/HULKFX.FRM (44 SFX clips) */
    ShFrmBank       frontfx_frm;   /* SOUND/FRONTFX.FRM (1 SFX clip) */
    ShFfArchive     music_ff;      /* SOUND/MUSIC.FF */
    ShFfArchive     campaign_ff;   /* SOUND/CAMPAIGN.FF */
    ShFfArchive     voice_ff[5];   /* SOUND/VOICEA.FF..VOICEE.FF */
    int             voice_open[5];
    int             music_open;
    int             campaign_open;

    /* Compressed missions archive (MISSIONS/MISSIONS.HUF) */
    ShHuffArchive   missions_huf;
    int             missions_huf_open;

    int             loaded;
} ShSharedAssets;

typedef struct ShGlobals {
    /* Platform & HAL handles */
    ShConfig        cfg;
    ShFileSystem    fs;
    ShSharedAssets  assets;
    ShWallsetAssets wallset;

    /* Active 8-bit 320x240 software surfaces (replaces lpDDSBack 0x0045F280, PauseSurf 0x0045F284, Work 0x0045F288) */
    uint8_t         fb_back[SH_SCREEN_W * SH_SCREEN_H];
    uint8_t         fb_pause[SH_SCREEN_W * SH_SCREEN_H];
    uint8_t         fb_work[SH_SCREEN_W * SH_SCREEN_H];
    ShPalette256    active_pal;
    int             pal_dirty;

    /* Exact HULKW95.EXE 13.9 Hz / 6.9 Hz simulation clock & adaptive pacing (0x0045D6C4, 0x0045D6D0, 0x0049D4F0) */
    uint32_t        MissionClockMs;                   /* DAT_0045D6C4 (+= 0x53 per sim tick) */
    int32_t         FramePaceTicks;                   /* DAT_0045D6D0 (4 normal = 72ms, 8 Close Assault = 144ms) */
    int32_t         CloseAssaultActive;               /* DAT_0049D4F0 (nonzero during Close Assault) */
    uint32_t        FrameStampRing[4];                /* DAT_004A2820[4] (Hal_WaitFramePacing 0x004166B0) */
    uint32_t        FrameStampIdx;                    /* DAT_00483C6C */
    uint32_t        LastFrameDeltaMs;                 /* DAT_004A27E4 */
    int32_t         CursorX_F16;                      /* DAT_0045A8DC (16.16 fixed software cursor X) */
    int32_t         CursorY_F16;                      /* DAT_0045A8E0 (16.16 fixed software cursor Y) */
    int32_t         CamBobOffset;                     /* DAT_0048F274 (WalkCamBob[frame] << 8) */

    /* Active TGV player state (0x00408B70) */
    ShTgvStream     tgv;
    int             tgv_active;
    size_t          tgv_chunk_idx;
    int             tgv_tick_div;
    ShAppScreen     tgv_next_screen;

    /* ========================================================================
     * Raw Loaded .MIS Binary Image (`0x00460500..0x0047292C`, 74,796 B)
     * ======================================================================== */
    Orig_MissionImage mis_raw;

    /* Contiguous Grid1 + Grid2 so `*(HulkPtr + 7500)` matches `HULKW95.EXE` (`DAT_0049dbb4 = 7500`)! */
    uint32_t        Grid1[SH_GRID_CELLS];             /* 0x00460518 */
    uint32_t        Grid2[SH_GRID_CELLS];             /* 0x00467A48 (= Grid1 + 7500) */
    uint32_t        Grid1Orig[SH_GRID_CELLS];         /* Snapshot of static bits from .MIS */
    uint32_t        Grid2Orig[SH_GRID_CELLS];

    /* Mission Header & Dimensions (`0x00460500..0x00460517`) */
    int32_t         AmbientConst;                     /* 0x00460500 */
    int32_t         MarineScale;                      /* 0x00460504 */
    int32_t         StealerScale;                     /* 0x00460508 */
    int32_t         HulkWidth;                        /* 0x0046050C */
    int32_t         HulkHeight;                       /* 0x00460510 */

    /* Runtime Entity Tables (`0x0046EF78..0x0047292C`) */
    ShHulkDoor         Doors[SH_MAX_DOORS];           /* 0x0046EF78 */
    ShEntryPoint       EntryPoints[SH_MAX_ENTRY_POINTS]; /* 0x0046F540 */
    ShObjective        Objectives[SH_MAX_OBJECTIVES]; /* 0x0046F6E8 */
    Orig_Order         OrderScripts[SH_MAX_SCRIPTS][SH_MAX_ORDERS_BUF]; /* 0x0046F838 */
    ShTerminatorScript Scripts[SH_MAX_SCRIPTS];       /* 0x00471778 */

    /* Spawn & Wave Timing Parameters (`0x004717C8..0x004717DF`) */
    int32_t         SpawnMode;                        /* 0x004717C8 */
    int32_t         SpawnTimer;                       /* 0x004717CC */
    int32_t         SpawnDelay;                       /* 0x004717D0 */
    int32_t         SpawnDecrement;                   /* 0x004717D4 */
    int32_t         SpawnBatchSize;                   /* 0x004717D8 */
    int32_t         SpawnMaxActive;                   /* 0x004717DC */

    /* Difficulty-scaled combat thresholds (`0x00415610`: `0x004A3DFC`, `0x004A3DAC`, `0x004A3DEC`) */
    int32_t         DiffThresholdA;                   /* 0x004A3DFC = (0x280 - diff) * 0xC80 >> 16 */
    int32_t         DiffThresholdB;                   /* 0x004A3DAC = (0x280 - diff) * 0xA00 >> 16 */
    int32_t         DiffThresholdC;                   /* 0x004A3DEC = (0x280 - diff) * 0x500 >> 16 */

    /* Active Entities */
    ShStealer       Stealers[SH_MAX_STEALERS];        /* 0x004717E0 (20 initial + up to 32 runtime) */
    uint8_t         SquadHeaderFlags[8];              /* 0x00472000 */
    ShTerminator    Terminators[SH_MAX_TERMINATORS];  /* 0x00472008 */
    ShObject        Objects[SH_MAX_OBJECTS];          /* 0x00472740 */
    ShFlame         Flames[SH_MAX_FLAMES];            /* 0x0045C190 (Projectiles[30] / Flames) */
    int32_t         ProjVX[SH_MAX_FLAMES];            /* Active 3D bolt velocity X (16.16) */
    int32_t         ProjVY[SH_MAX_FLAMES];            /* Active 3D bolt velocity Y (16.16) */
    int32_t         ProjH[SH_MAX_FLAMES];             /* Active 3D bolt height (16.16) */
    uint8_t         ProjType[SH_MAX_FLAMES];          /* 0=flame, 1=bolt tracer (BULLET.CEL), 2=explosion (OTHR_EX.CCB) */

    /* Tail Metadata (`0x00472918..0x0047292B`) */
    uint32_t        FreezeTimeCap;                    /* 0x00472918 */
    uint32_t        HulkWallType;                     /* 0x00472920 */
    uint32_t        LightingScale;                    /* 0x00472924 */
    uint32_t        MissionFlags;                     /* 0x00472928 */

    /* ========================================================================
     * Core Simulation & Mission Runtime Counters (`0x0045D4C0..0x004A5058`)
     * ======================================================================== */
    int32_t         ActiveMissionIdx;                 /* DAT_004a2f6c (0..69) */
    char            ActiveMissionStem[16];            /* e.g. "TUT3" */
    int32_t         Difficulty;                       /* DAT_004a27e8 (0..256, default 128 = Normal) */
    uint32_t        WeaponMask;                       /* DAT_004a2850 from 0x00414CC0 */
    uint32_t        GameMode;                         /* DAT_0045d4cc (ShGameMode) */
    int32_t         GameFrozen;                       /* DAT_0045d4c4 (1 = Freeze Time active) */
    int32_t         TacticalMode;                     /* 1 = Tactical Operations view open */
    int32_t         TacticalIsFreeze;                 /* 1 = Freeze Time tactical, 0 = Live tactical */
    int32_t         FreezeTimeTicks;                  /* Current freeze pool (0..FreezeTimeMax) */
    int32_t         FreezeTimeMax;                    /* Scaled from FreezeTimeCap */
    uint32_t        MissionEndFlags;                  /* DAT_0045d6e4 */
    uint8_t         QuitMissionLoop;                  /* DAT_0045f29c */
    int32_t         ScreenShakeTimer;                 /* DAT_0045d6d8 (0..11) */
    int32_t         DeathDissolveTicks;               /* DAT_004a2818 countdown */

    /* Sub-tick phase flags (`CoreSimAndRender 0x00414E20`: GameTicks & 3) */
    uint32_t        GameTicks;                        /* DAT_0047a994 */
    uint8_t         PhaseFlagA;                       /* DAT_004a27dc */
    uint8_t         PhaseFlagB;                       /* DAT_004a284c */
    uint8_t         PhaseFlagC;                       /* DAT_004a2814 */

    /* Squad & Kill Counters (`0x00472D44..0x00472D50`) */
    int32_t         ActiveTermIdx;                    /* DAT_0047a98c (0..9) */
    ShTerminator   *ActiveTermPtr;                    /* PTR_DAT_0047a9a4 */
    int32_t         AliveTermCount;                   /* DAT_00472d44 */
    int32_t         DeadTermCount;                    /* DAT_00472d48 */
    int32_t         ActiveStealerCount;               /* DAT_0045d18c */
    int32_t         TotalStealersSpawned;             /* DAT_0045d10c */
    int32_t         StealerSpawnCap;                  /* DAT_0045d190 */
    int32_t         PendingSpawnBatch;                /* DAT_0045d188 */
    uint32_t        StealerDeaths;
    uint32_t        HybridDeaths;
    uint32_t        ChaosDeaths;
    uint32_t        MagusDeaths;
    uint32_t        PatriarchDeaths;
    int32_t         ObjectivesCompleted;
    int32_t         ObjectivesTotal;

    /* Per-Terminator input word (`0x0049D410[10]`, `DAT_004734b8`) */
    uint32_t        TermInputBits[SH_MAX_TERMINATORS];
    uint32_t        CurrentInputBits;
    ShInputState    CurInput;

    /* Active MSVC LCG RNG state (`0x00429BD0` / `_rand`) */
    uint32_t        RngState;
    uint32_t        RngCalls;

    /* Tactical Operations cursor & order selection */
    int32_t         TacCursorX;
    int32_t         TacCursorY;
    int32_t         TacSelectedTerm;
    int32_t         TacOrderMode;                     /* 0=Move, 1=Overwatch, 2=Guard, 3=OpenDoor, 4=Flame */
    int32_t         TacZoom;

    /* Frontend & Campaign persistent state (`Orig_NVRAMData` + `Orig_BestMission`) */
    ShAppScreen     AppScreen;
    int32_t         QuitApp;
    int32_t         UiTicks;
    int32_t         AntechamberDoor;                  /* 0 = Left (Chapel), 1 = Right (Vigil Library) */
    int32_t         MenuCursor;
    int32_t         PauseCursor;
    int32_t         VigilCategory;                    /* 0=Training, 1=Historical, 2=Orig, 3=Standalone */
    int32_t         VigilMissionSel;
    int32_t         KeybindCursor;
    int32_t         KeybindWaiting;
    int32_t         ReturnToPause;
    int32_t         IsCampaignRun;
    Orig_NVRAMData  NvramSave;
    Orig_BestMission BestRecords[SH_MISSION_COUNT];
    Orig_DataTransfer LastDebrief;

    /* Library mission scanner preview (lightweight parsed .MIS for Library UI) */
    int32_t         PreviewLoadedIdx;
    int32_t         PreviewWidth;
    int32_t         PreviewHeight;
    uint32_t        PreviewGrid1[SH_GRID_CELLS];
    int32_t         PreviewTermX[SH_MAX_TERMINATORS];
    int32_t         PreviewTermY[SH_MAX_TERMINATORS];
    int32_t         PreviewTermCount;
    int32_t         PreviewEntryX[SH_MAX_ENTRY_POINTS];
    int32_t         PreviewEntryY[SH_MAX_ENTRY_POINTS];
    int32_t         PreviewEntryCount;

    /* Status toast message & INEEDHELP cheat state (0x0040FD40) */
    char            StatusMsg[96];
    int32_t         StatusMsgTicks;
    uint32_t        CheatFlags;
    int32_t         CheatCursor;
    char            CheatRingBuf[12];
} ShGlobals;

extern ShGlobals g_sh;

/* Exact HULKW95.EXE static tables (`0x0045FA10`, `0x0047ACD0`, `0x0047ADE8`) */
extern const ShMissionCatalogInfo g_sh_mission_catalog[SH_MISSION_COUNT];
extern const char                *g_sh_term_names[SH_TERM_NAME_COUNT];
extern const uint8_t              g_sh_term_voices[SH_TERM_NAME_COUNT];

/* Exact 1:1 lifted fixed-point & trig math (`0x00417130`, `0x00429610`, `0x00429720`, `0x00429950`, `0x00447020`) */
extern int32_t g_sh_cos_tab[256]; /* DAT_0049C0C0 */
extern int32_t g_sh_sin_tab[256]; /* DAT_0049C610 */
void     sh_init_sincos_tables(void);                   /* 0x00429720 */
int32_t  sh_mul_f16(int32_t a, int32_t b);              /* 0x00417130 */
uint32_t sh_umul_f16(uint32_t a, uint32_t b);           /* 0x00417130 unsigned */
uint32_t sh_udiv_f16(uint32_t num, uint32_t den);       /* 0x00447020 */
int32_t  sh_sdiv_f16(int32_t num, int32_t den);         /* 0x00447056 */
int32_t  sh_atan2_fixed(int32_t dx, int32_t dy);        /* 0x00429610 */
uint32_t sh_bswap32(uint32_t v);                        /* 0x00429950 */

/* Exact MSVC 4.x LCG RNG (`0x00429BD0` / `0x00447FF0`) */
void     sh_srand(uint32_t seed);
uint32_t sh_rand_raw(void);
uint32_t sh_rand_tag(int tag); /* Matches FUN_00429bd0(tag) */

/* Exact Grid1/Grid2 helpers (`0x0041C6E0`, `0x0041E200`) */
uint32_t *sh_calc_hulk_ptr(ShCommon *cmn);
uint32_t *sh_step_hulk_ptr(uint32_t *ptr, int angle8);
int       sh_ptr_to_tile_xy(const uint32_t *ptr, int *out_x, int *out_y);
uint32_t *sh_grid2_from_grid1(uint32_t *g1_ptr);

/* Catalog lookup helpers */
int         sh_mission_find_by_name(const char *name);
const char *sh_weapon_name(int weapon_id);
void        sh_set_status_msg(const char *msg, int ticks);

#ifdef __cplusplus
}
#endif

#endif /* SH_GLOBALS_H */
