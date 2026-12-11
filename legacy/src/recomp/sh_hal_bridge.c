/*
 * sh_hal_bridge.c – DirectDraw / DirectSound / File I/O HAL Bridge & Wall_Init (0x00427800).
 */

#include "recomp/sh_hal_bridge.h"
#include "recomp/sh_sprites_orig.h"

#include "platform/audio_sdl.h"
#include "platform/video_sdl_gl.h"

#include <SDL.h>
#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct WallsetDef {
    const char *pal_lbm;
    const char *brt;
    const char *blc;
    const char *luc;
    const char *scn;
    const char *wall_ccb;
    const char *door_ccb;
    const char *blood_ccb;
    int         floor_idx[2];
    int         wall_idx[8];
    int         roof_idx[2];
} WallsetDef;

/* Exact 16-entry wallset table verified against HULKW95.EXE Wall_Init jump table 0x0042867C */
static const WallsetDef k_wallsets[16] = {
    /* 1: Spaceship Pipe */
    { "PAL/PIPEPAL.LBM",  "PAL/PIPE.BRT",  "PAL/PIPE.BLC",  "PAL/PIPE.LUC",  "PAL/PIPE.SCN",
      "CCB/SPSHIPW.CCB",  "CCB/SPSHIPD.CCB", "CCB/SPSHIPB.CCB",
      {0, 0}, {1, 2, 3, 4, 5, 6, 7, 8}, {10, 10} },
    /* 2: Derelict / Rock */
    { "PAL/ROCKPAL.LBM",  "PAL/ROCK.BRT",  "PAL/ROCK.BLC",  "PAL/ROCK.LUC",  "PAL/ROCK.SCN",
      "CCB/ROCKW.CCB",    "CCB/ROCKD.CCB",   "CCB/ROCKB.CCB",
      {0, 1}, {2, 3, 4, 5, 6, 7, 8, 9}, {10, 11} },
    /* 3: Cathedral */
    { "PAL/CTHDRPAL.LBM", "PAL/CTHDR.BRT", "PAL/CTHDR.BLC", "PAL/CTHDR.LUC", "PAL/CTHDR.SCN",
      "CCB/CATHW.CCB",    "CCB/CATHD.CCB",   "CCB/CATHB.CCB",
      {0, 0}, {1, 2, 3, 4, 5, 6, 6, 6}, {15, 16} },
    /* 4: Ice */
    { "PAL/ICEPAL.LBM",   "PAL/ICE.BRT",   "PAL/ICE.BLC",   "PAL/ICE.LUC",   "PAL/ICE.SCN",
      "CCB/ICEW.CCB",     "CCB/ICED.CCB",    "CCB/ICEB.CCB",
      {0, 1}, {2, 3, 4, 5, 6, 7, 8, 9}, {11, 12} },
    /* 5: Rock Chapel */
    { "PAL/ROCKCPAL.LBM", "PAL/ROCKC.BRT", "PAL/ROCKC.BLC", "PAL/ROCKC.LUC", "PAL/ROCKC.SCN",
      "CCB/ROCKCHW.CCB",  "CCB/ROCKCHD.CCB", "CCB/ROCKCHB.CCB",
      {0, 0}, {1, 2, 3, 4, 5, 6, 7, 8}, {9, 9} },
    /* 6: Chapel */
    { "PAL/CHAPPAL.LBM",  "PAL/CHAP.BRT",  "PAL/CHAP.BLC",  "PAL/CHAP.LUC",  "PAL/CHAP.SCN",
      "CCB/CHAPELW.CCB",  "CCB/CHAPELD.CCB", "CCB/CHAPB.CCB",
      {0, 1}, {2, 3, 4, 5, 6, 7, 8, 9}, {11, 12} },
    /* 7: Sci-Fi */
    { "PAL/SCIFIPAL.LBM", "PAL/SCIFI.BRT", "PAL/SCIFI.BLC", "PAL/SCIFI.LUC", "PAL/SCIFI.SCN",
      "CCB/SCIFIW.CCB",   "CCB/SCIFID.CCB",  "CCB/SCIFIB.CCB",
      {0, 1}, {2, 3, 4, 5, 6, 7, 8, 9}, {11, 12} },
    /* 8: Cargo */
    { "PAL/CARGOPAL.LBM", "PAL/CARGO.BRT", "PAL/CARGO.BLC", "PAL/CARGO.LUC", "PAL/CARGO.SCN",
      "CCB/CARGOW.CCB",   "CCB/CARGOD.CCB",  "CCB/CARGOB.CCB",
      {0, 0}, {1, 2, 3, 4, 5, 6, 7, 7}, {12, 13} },
    /* 9: Pipe/Rock Link */
    { "PAL/ROCKPAL.LBM",  "PAL/ROCK.BRT",  "PAL/ROCK.BLC",  "PAL/ROCK.LUC",  "PAL/ROCK.SCN",
      "CCB/LRPSRKW.CCB",  "CCB/ROCKD.CCB",   "CCB/LRPSRKB.CCB",
      {0, 11}, {1, 2, 3, 4, 5, 6, 7, 12}, {8, 13} },
    /* 10: Ship/Rock Link */
    { "PAL/PIPEPAL.LBM",  "PAL/PIPE.BRT",  "PAL/PIPE.BLC",  "PAL/PIPE.LUC",  "PAL/PIPE.SCN",
      "CCB/LSPSRKW.CCB",  "CCB/SPSHIPD.CCB", "CCB/LSPSRKB.CCB",
      {0, 10}, {1, 2, 3, 4, 5, 6, 7, 11}, {9, 12} },
    /* 11: Ship/Chapel Link */
    { "PAL/PIPEPAL.LBM",  "PAL/PIPE.BRT",  "PAL/PIPE.BLC",  "PAL/PIPE.LUC",  "PAL/PIPE.SCN",
      "CCB/LSPSCPW.CCB",  "CCB/SPSHIPD.CCB", "CCB/LSPSCPB.CCB",
      {0, 10}, {1, 2, 3, 4, 5, 6, 7, 11}, {9, 12} },
    /* 12: Chapel/Rock Link */
    { "PAL/CHAPPAL.LBM",  "PAL/CHAP.BRT",  "PAL/CHAP.BLC",  "PAL/CHAP.LUC",  "PAL/CHAP.SCN",
      "CCB/LCPSRKW.CCB",  "CCB/CHAPELD.CCB", "CCB/LCPSRKB.CCB",
      {0, 10}, {1, 2, 3, 4, 5, 6, 7, 11}, {9, 12} },
    /* 13: Cargo/Rock Link */
    { "PAL/CARGOPAL.LBM", "PAL/CARGO.BRT", "PAL/CARGO.BLC", "PAL/CARGO.LUC", "PAL/CARGO.SCN",
      "CCB/LCGSRKW.CCB",  "CCB/CARGOD.CCB",  "CCB/LCGSRKB.CCB",
      {0, 12}, {1, 2, 3, 4, 5, 6, 6, 13}, {11, 14} },
    /* 14: Cargo/SciFi Link */
    { "PAL/CARGOPAL.LBM", "PAL/CARGO.BRT", "PAL/CARGO.BLC", "PAL/CARGO.LUC", "PAL/CARGO.SCN",
      "CCB/LCGSCDW.CCB",  "CCB/CARGOD.CCB",  "CCB/LCGSCDB.CCB",
      {0, 12}, {1, 2, 3, 4, 5, 6, 6, 13}, {11, 14} },
    /* 15: RockCh/Pipe Link */
    { "PAL/RCHPPPAL.LBM", "PAL/RCHPP.BRT", "PAL/RCHPP.BLC", "PAL/RCHPP.LUC", "PAL/RCHPP.SCN",
      "CCB/LRKSRPW.CCB",  "CCB/ROCKCHD.CCB", "CCB/LRKSRPB.CCB",
      {0, 9}, {1, 2, 3, 4, 5, 6, 7, 10}, {8, 11} },
    /* 16: Chapel/Ship Link */
    { "PAL/CHASPPAL.LBM", "PAL/CHASP.BRT", "PAL/CHASP.BLC", "PAL/CHASP.LUC", "PAL/CHASP.SCN",
      "CCB/LCPSSPW.CCB",  "CCB/CHAPELD.CCB", "CCB/LCPSSPB.CCB",
      {0, 10}, {1, 2, 3, 4, 5, 6, 7, 11}, {9, 12} }
};

static int load_ccb_rel(const char *rel, ShCcbSpriteBank *bank) {
    char path[512];
    if (sh_fs_resolve(&g_sh.fs, rel, path, sizeof(path)) != 0) return -1;
    return sh_ccb_load_file(path, bank);
}

static int load_lbm_rel(const char *rel, ShIndexedImage *img) {
    char path[512];
    if (sh_fs_resolve(&g_sh.fs, rel, path, sizeof(path)) != 0) return -1;
    return sh_lbm_load_file(path, img);
}

static int load_lut_rel(const char *rel, size_t expected_size, ShPalLut *lut) {
    char path[512];
    if (sh_fs_resolve(&g_sh.fs, rel, path, sizeof(path)) != 0) return -1;
    return sh_pal_lut_load_file(path, expected_size, lut);
}

int sh_hal_load_shared_assets(void) {
    ShSharedAssets *a = &g_sh.assets;
    if (a->loaded) return 0;

    (void)load_ccb_rel("CCB/TERM.CCB",     &a->term_ccb);
    (void)load_ccb_rel("CCB/STEALERS.CCB", &a->stealer_ccb);
    (void)load_ccb_rel("CCB/HYBRID.CCB",   &a->hybrid_ccb);
    (void)load_ccb_rel("CCB/MAGUS.CCB",    &a->magus_ccb);
    (void)load_ccb_rel("CCB/PATRIACH.CCB", &a->patriach_ccb);
    (void)load_ccb_rel("CCB/TRAITORS.CCB", &a->traitor_ccb);
    (void)load_ccb_rel("CCB/OBJECT.CCB",   &a->object_ccb);
    (void)load_ccb_rel("CCB/OTHRFLMS.CCB", &a->flames_ccb);
    (void)load_ccb_rel("CCB/OTHR_EX.CCB",  &a->expl_ccb);
    (void)load_ccb_rel("ART/BULLET.CEL",   &a->bullet_cel);
    (void)load_ccb_rel("CCB/GORE.CCB",     &a->gore_ccb);
    (void)load_ccb_rel("CCB/SCANNER.CCB",  &a->scanner_ccb);
    (void)load_ccb_rel("CCB/TEXT.CCB",     &a->text_ccb);
    (void)load_ccb_rel("CCB/TDEATH.CCB",   &a->tdeath_ccb);

    /* First-person weapon .CEL & multi-frame .CCB banks indexed by ShWeaponId 0..9 */
    static const char *const wpn_cel_names[10] = {
        "ART/PG.CEL", "ART/SB.CEL", "ART/AC.CEL", "ART/PS.CEL", "ART/TH.CEL",
        "ART/SS.CEL", "ART/CF.CEL", "ART/LC.CEL", "ART/HF.CEL", "ART/PG.CEL"
    };
    static const char *const wpn_cel2_names[10] = {
        "ART/PG2.CEL", "ART/SB2.CEL", "ART/AC2.CEL", "ART/PS2.CEL", "ART/TH2.CEL",
        "ART/SS2.CEL", "ART/CF2.CEL", "ART/LC2.CEL", "ART/HF2.CEL", "ART/PG2.CEL"
    };
    static const char *const wpn_ccb_names[10] = {
        "CCB/PGLOVE.CCB", "CCB/BOLTR.CCB",  "CCB/CANNON.CCB", "CCB/PSWORD.CCB", "CCB/HAMMER.CCB",
        "CCB/SHIELD.CCB", "CCB/CFIST.CCB",  "CCB/CLAWS.CCB",  "CCB/FLAMER.CCB", "CCB/PGLOVE.CCB"
    };
    for (int i = 0; i < 10; ++i) {
        (void)load_ccb_rel(wpn_cel_names[i],  &a->wpn_cel[i]);
        (void)load_ccb_rel(wpn_cel2_names[i], &a->wpn_cel2[i]);
        (void)load_ccb_rel(wpn_ccb_names[i],  &a->wpn_ccb[i]);
    }

    /* Frontend & HUD images + LUTs */
    (void)load_lbm_rel("ART/BANNER.LBM",   &a->banner_lbm);
    (void)load_lbm_rel("ART/MOODY.LBM",    &a->moody_lbm);
    (void)load_lbm_rel("ART/CHPENDFM.LBM", &a->chpend_lbm);
    (void)load_lbm_rel("ART/LIBENDFM.LBM", &a->libend_lbm);

    ShIndexedImage fpal;
    memset(&fpal, 0, sizeof(fpal));
    if (load_lbm_rel("PAL/FRONTPAL.LBM", &fpal) == 0 && fpal.has_palette) {
        a->front_pal = fpal.palette;
    } else if (a->banner_lbm.has_palette) {
        a->front_pal = a->banner_lbm.palette;
    }
    sh_indexed_image_free(&fpal);

    (void)load_lut_rel("PAL/FRONT.BRT", 8192,  &a->front_brt);
    (void)load_lut_rel("PAL/FRONT.BLC", 65536, &a->front_blc);
    (void)load_lut_rel("PAL/FRONT.LUC", 65536, &a->front_luc);
    (void)load_lut_rel("PAL/FRONT.SCN", 3584,  &a->front_scn);

    /* Audio banks (exact HULKDATA\SOUND subdirectories verified in HULKW95.EXE) */
    char path[512];
    if (sh_fs_resolve(&g_sh.fs, "SOUND/EFFECTS/HULKFX.FRM", path, sizeof(path)) == 0) {
        (void)sh_frm_load_file(path, &a->hulkfx_frm);
    }
    if (sh_fs_resolve(&g_sh.fs, "SOUND/EFFECTS/FRONTFX.FRM", path, sizeof(path)) == 0) {
        (void)sh_frm_load_file(path, &a->frontfx_frm);
    }
    if (sh_fs_resolve(&g_sh.fs, "SOUND/MUSIC/MUSIC.FF", path, sizeof(path)) == 0) {
        a->music_open = (sh_ff_open(path, &a->music_ff) == 0);
    }
    if (sh_fs_resolve(&g_sh.fs, "SOUND/ENGLISH/CAMPAIGN/CAMPAIGN.FF", path, sizeof(path)) == 0) {
        a->campaign_open = (sh_ff_open(path, &a->campaign_ff) == 0);
    }
    for (int v = 0; v < 5; ++v) {
        char rel[64];
        snprintf(rel, sizeof(rel), "SOUND/ENGLISH/VOICE%c/VOICE%c.FF", 'A' + v, 'A' + v);
        if (sh_fs_resolve(&g_sh.fs, rel, path, sizeof(path)) == 0) {
            a->voice_open[v] = (sh_ff_open(path, &a->voice_ff[v]) == 0);
        }
    }

    if (sh_fs_resolve(&g_sh.fs, "MISSIONS/MISSIONS.HUF", path, sizeof(path)) == 0) {
        a->missions_huf_open = (sh_huff_archive_load_file(path, &a->missions_huf) == 0);
    }

    a->loaded = 1;
    sh_orig_sprites_bind_banks();
    return 0;
}

void sh_hal_unload_shared_assets(void) {
    ShSharedAssets *a = &g_sh.assets;
    sh_hal_tgv_stop();
    sh_hal_wall_unload();

    sh_ccb_bank_free(&a->term_ccb);
    sh_ccb_bank_free(&a->stealer_ccb);
    sh_ccb_bank_free(&a->hybrid_ccb);
    sh_ccb_bank_free(&a->magus_ccb);
    sh_ccb_bank_free(&a->patriach_ccb);
    sh_ccb_bank_free(&a->traitor_ccb);
    sh_ccb_bank_free(&a->object_ccb);
    sh_ccb_bank_free(&a->flames_ccb);
    sh_ccb_bank_free(&a->expl_ccb);
    sh_ccb_bank_free(&a->bullet_cel);
    sh_ccb_bank_free(&a->gore_ccb);
    sh_ccb_bank_free(&a->scanner_ccb);
    sh_ccb_bank_free(&a->text_ccb);
    sh_ccb_bank_free(&a->tdeath_ccb);

    for (int i = 0; i < 10; ++i) {
        sh_ccb_bank_free(&a->wpn_cel[i]);
        sh_ccb_bank_free(&a->wpn_cel2[i]);
        sh_ccb_bank_free(&a->wpn_ccb[i]);
    }

    sh_indexed_image_free(&a->banner_lbm);
    sh_indexed_image_free(&a->moody_lbm);
    sh_indexed_image_free(&a->chpend_lbm);
    sh_indexed_image_free(&a->libend_lbm);
    sh_pal_lut_free(&a->front_brt);
    sh_pal_lut_free(&a->front_blc);
    sh_pal_lut_free(&a->front_luc);
    sh_pal_lut_free(&a->front_scn);

    sh_frm_free(&a->hulkfx_frm);
    sh_frm_free(&a->frontfx_frm);
    if (a->music_open) sh_ff_close(&a->music_ff);
    if (a->campaign_open) sh_ff_close(&a->campaign_ff);
    for (int v = 0; v < 5; ++v) {
        if (a->voice_open[v]) sh_ff_close(&a->voice_ff[v]);
    }
    if (a->missions_huf_open) sh_huff_archive_free(&a->missions_huf);

    memset(a, 0, sizeof(*a));
}

void sh_hal_wall_unload(void) {
    ShWallsetAssets *w = &g_sh.wallset;
    sh_pal_lut_free(&w->brt);
    sh_pal_lut_free(&w->blc);
    sh_pal_lut_free(&w->luc);
    sh_pal_lut_free(&w->scn);
    sh_ccb_bank_free(&w->wall_ccb);
    sh_ccb_bank_free(&w->door_ccb);
    sh_ccb_bank_free(&w->blood_ccb);
    memset(w, 0, sizeof(*w));
}

/* 1:1 lift of Wall_Init (0x00427800 + 16-case switch 0x0042867C) */
int sh_hal_wall_init(uint32_t wallset_id) {
    if (wallset_id < 1u || wallset_id > 16u) wallset_id = 1u;
    if (g_sh.wallset.loaded && g_sh.wallset.wallset_id == wallset_id) {
        sh_hal_set_palette(&g_sh.wallset.palette);
        return 0;
    }

    sh_hal_wall_unload();
    const WallsetDef *def = &k_wallsets[wallset_id - 1u];
    ShWallsetAssets *w = &g_sh.wallset;
    w->wallset_id = wallset_id;

    ShIndexedImage pal_img;
    memset(&pal_img, 0, sizeof(pal_img));
    if (load_lbm_rel(def->pal_lbm, &pal_img) == 0 && pal_img.has_palette) {
        w->palette = pal_img.palette;
        /* Exact 1:1 lift of HULKW95.EXE LoadPaletteLBM (0x004043C0 / 0x004044C0):
         * force palette entry 0 (DeluxePaint chroma-key magenta) to pure black (0,0,0)
         * so .BRT distance-shading dark ramps resolve to black instead of magenta! */
        w->palette.rgb[0][0] = 0;
        w->palette.rgb[0][1] = 0;
        w->palette.rgb[0][2] = 0;
        if (w->palette.rgb[255][0] > 240 && w->palette.rgb[255][1] < 10 && w->palette.rgb[255][2] > 240) {
            w->palette.rgb[255][0] = 0;
            w->palette.rgb[255][1] = 0;
            w->palette.rgb[255][2] = 0;
        }
    } else {
        /* Fallback grayscale ramp if data absent (headless unit tests) */
        for (int i = 0; i < 256; ++i) {
            w->palette.rgb[i][0] = (uint8_t)i;
            w->palette.rgb[i][1] = (uint8_t)i;
            w->palette.rgb[i][2] = (uint8_t)i;
        }
    }
    sh_indexed_image_free(&pal_img);

    (void)load_lut_rel(def->brt, 8192,  &w->brt);
    (void)load_lut_rel(def->blc, 65536, &w->blc);
    (void)load_lut_rel(def->luc, 65536, &w->luc);
    (void)load_lut_rel(def->scn, 3584,  &w->scn);

    (void)load_ccb_rel(def->wall_ccb,  &w->wall_ccb);
    (void)load_ccb_rel(def->door_ccb,  &w->door_ccb);
    (void)load_ccb_rel(def->blood_ccb, &w->blood_ccb);

    memcpy(w->floor_idx, def->floor_idx, sizeof(w->floor_idx));
    memcpy(w->wall_idx,  def->wall_idx,  sizeof(w->wall_idx));
    memcpy(w->roof_idx,  def->roof_idx,  sizeof(w->roof_idx));
    w->loaded = 1;
    sh_orig_wall_bind_resolved(wallset_id);

    sh_hal_set_palette(&w->palette);
    return 0;
}

void sh_hal_play_sfx(int sfx_index, float volume, float pan) {
    if (sfx_index < 0 || (size_t)sfx_index >= g_sh.assets.hulkfx_frm.entry_count) return;
    (void)sh_audio_play_wav(SH_BUS_SFX, &g_sh.assets.hulkfx_frm.entries[sfx_index].wav,
                            volume, pan, 0);
}

void sh_hal_play_front_sfx(int sfx_index) {
    if (sfx_index < 0 || (size_t)sfx_index >= g_sh.assets.frontfx_frm.entry_count) return;
    (void)sh_audio_play_wav(SH_BUS_SFX, &g_sh.assets.frontfx_frm.entries[sfx_index].wav,
                            0.85f, 0.0f, 0);
}

void sh_hal_play_music_track(int track_1based) {
    if (!g_sh.assets.music_open) return;
    char name[32];
    snprintf(name, sizeof(name), "TRACK%02d.WAV", track_1based);
    size_t idx = 0;
    if (sh_ff_find_entry(&g_sh.assets.music_ff, name, &idx) != 0) return;
    uint8_t *buf = NULL;
    size_t len = 0;
    if (sh_ff_read_entry(&g_sh.assets.music_ff, idx, &buf, &len) == 0) {
        ShWavInfo wav;
        if (sh_wav_parse_mem(buf, len, &wav) == 0) {
            sh_audio_stop_bus(SH_BUS_MUSIC);
            (void)sh_audio_play_wav(SH_BUS_MUSIC, &wav, 0.6f, 0.0f, 1);
        }
        free(buf);
    }
}

void sh_hal_play_voice_wav(int voice_bank, const char *wav_name) {
    if (voice_bank < 0 || voice_bank >= 5 || !g_sh.assets.voice_open[voice_bank] || !wav_name) return;
    size_t idx = 0;
    if (sh_ff_find_entry(&g_sh.assets.voice_ff[voice_bank], wav_name, &idx) != 0) return;
    uint8_t *buf = NULL;
    size_t len = 0;
    if (sh_ff_read_entry(&g_sh.assets.voice_ff[voice_bank], idx, &buf, &len) == 0) {
        ShWavInfo wav;
        if (sh_wav_parse_mem(buf, len, &wav) == 0) {
            sh_audio_stop_bus(SH_BUS_VOICE);
            (void)sh_audio_play_wav(SH_BUS_VOICE, &wav, 0.9f, 0.0f, 0);
        }
        free(buf);
    }
}

void sh_hal_play_campaign_wav(const char *wav_name) {
    if (!g_sh.assets.campaign_open || !wav_name) return;
    size_t idx = 0;
    if (sh_ff_find_entry(&g_sh.assets.campaign_ff, wav_name, &idx) != 0) return;
    uint8_t *buf = NULL;
    size_t len = 0;
    if (sh_ff_read_entry(&g_sh.assets.campaign_ff, idx, &buf, &len) == 0) {
        ShWavInfo wav;
        if (sh_wav_parse_mem(buf, len, &wav) == 0) {
            sh_audio_stop_bus(SH_BUS_VOICE);
            (void)sh_audio_play_wav(SH_BUS_VOICE, &wav, 0.9f, 0.0f, 0);
        }
        free(buf);
    }
}

void sh_hal_stop_music(void) {
    sh_audio_stop_bus(SH_BUS_MUSIC);
}

int sh_hal_tgv_start(const char *rel_path, ShAppScreen next_screen) {
    sh_hal_tgv_stop();
    char path[512];
    if (sh_fs_resolve(&g_sh.fs, rel_path, path, sizeof(path)) != 0) {
        g_sh.AppScreen = next_screen;
        return -1;
    }
    if (sh_tgv_open_file(path, &g_sh.tgv) != 0) {
        g_sh.AppScreen = next_screen;
        return -2;
    }

    int16_t *pcm = NULL;
    uint32_t frames = 0;
    uint32_t rate = 22050;
    if (sh_tgv_decode_all_audio(&g_sh.tgv, &pcm, &frames, &rate) == 0 && pcm && frames > 0) {
        ShWavInfo wav;
        wav.audio_format    = 1;
        wav.channels        = 2;
        wav.sample_rate     = rate;
        wav.bits_per_sample = 16;
        wav.pcm_data        = (const uint8_t *)pcm;
        wav.pcm_size        = frames * 4u;
        sh_audio_stop_bus(SH_BUS_VOICE);
        (void)sh_audio_play_wav(SH_BUS_VOICE, &wav, 0.95f, 0.0f, 0);
        free(pcm);
    }

    g_sh.tgv_active      = 1;
    g_sh.tgv_chunk_idx   = 0;
    g_sh.tgv_tick_div    = 0;
    g_sh.tgv_next_screen = next_screen;
    g_sh.AppScreen       = SH_APP_INTRO_TGV;
    (void)sh_hal_tgv_step();
    return 0;
}

void sh_hal_tgv_stop(void) {
    if (g_sh.tgv_active) {
        sh_tgv_close(&g_sh.tgv);
        g_sh.tgv_active = 0;
        sh_audio_stop_bus(SH_BUS_VOICE);
    }
}

int sh_hal_tgv_step(void) {
    if (!g_sh.tgv_active) return 0;
    /* EA TGV plays at ~15 fps (advance 1 video frame every 2 30Hz ticks) */
    if ((g_sh.tgv_tick_div++ & 1) != 0 && g_sh.tgv_chunk_idx > 0) {
        return 1;
    }
    while (g_sh.tgv_chunk_idx < g_sh.tgv.chunk_count) {
        size_t idx = g_sh.tgv_chunk_idx++;
        uint32_t tag = g_sh.tgv.chunks[idx].tag;
        if (tag == 0x5447566Bu || tag == 0x54475666u) { /* 'kVGT' or 'fVGT' */
            (void)sh_tgv_decode_video_chunk(&g_sh.tgv, idx);
            return 1;
        }
    }
    ShAppScreen next = g_sh.tgv_next_screen;
    sh_hal_tgv_stop();
    g_sh.AppScreen = next;
    return 0;
}

void sh_hal_set_palette(const ShPalette256 *pal) {
    if (!pal) return;
    g_sh.active_pal = *pal;
    g_sh.pal_dirty = 1;
}

void sh_hal_clear_fb(uint8_t color_idx) {
    memset(g_sh.fb_back, color_idx, sizeof(g_sh.fb_back));
}

void sh_hal_present(void) {
    if (g_sh.pal_dirty) {
        sh_video_set_palette(&g_sh.active_pal);
        g_sh.pal_dirty = 0;
    }
    sh_video_present_indexed(g_sh.fb_back, SH_SCREEN_W, SH_SCREEN_H);
}

/* 1:1 lift of Hal_GetTickMs (0x00416760) */
uint32_t sh_hal_get_tick_ms(void) {
    return (uint32_t)SDL_GetTicks();
}

/* Exact retail simulation step period: DAT_0045D6D0 * 18 ms (72 ms normal, 144 ms Close Assault) */
uint32_t sh_hal_get_sim_step_ms(void) {
    if (g_sh.AppScreen == SH_APP_PLAYING || g_sh.AppScreen == SH_APP_TACTICAL) {
        int ticks = g_sh.FramePaceTicks;
        if (ticks < SH_PACE_NORMAL_TICKS) ticks = SH_PACE_NORMAL_TICKS;
        if (ticks > SH_PACE_CA_TICKS)     ticks = SH_PACE_CA_TICKS;
        return (uint32_t)ticks * SH_PACE_MS_PER_TICK;
    }
    return 33u; /* ~30 Hz responsive frontend menus / TGV */
}

/* 1:1 lift of Hal_WaitFramePacing (0x004166B0): waits target_ticks * 18 ms while pumping events */
void sh_hal_wait_frame_pacing(int target_ticks) {
    if (target_ticks <= 0) target_ticks = SH_PACE_NORMAL_TICKS;
    uint32_t prev_idx = (g_sh.FrameStampIdx - 1u) & 3u;
    uint32_t target_ms = g_sh.FrameStampRing[prev_idx] + (uint32_t)target_ticks * SH_PACE_MS_PER_TICK;
    uint32_t now = sh_hal_get_tick_ms();
    while (now < target_ms) {
        SDL_Delay(1);
        now = sh_hal_get_tick_ms();
    }
    uint32_t slot = g_sh.FrameStampIdx & 3u;
    g_sh.FrameStampIdx++;
    g_sh.LastFrameDeltaMs = now - g_sh.FrameStampRing[slot];
    g_sh.FrameStampRing[slot] = now;
}

/* Portable saves/<key_name>.bin replacing Win95 Registry (0x004053D0..0x00405470) */
int sh_hal_reg_read_binary(const char *key_name, void *out_buf, size_t buf_size, size_t *out_read) {
    if (!key_name || !out_buf || buf_size == 0) return -1;
    char path[260];
    snprintf(path, sizeof(path), "saves/%s.bin", key_name);
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    size_t n = fread(out_buf, 1, buf_size, f);
    fclose(f);
    if (out_read) *out_read = n;
    return 0;
}

int sh_hal_reg_write_binary(const char *key_name, const void *data, size_t data_size) {
    if (!key_name || !data || data_size == 0) return -1;
    (void)_mkdir("saves");
    char path[260];
    snprintf(path, sizeof(path), "saves/%s.bin", key_name);
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    size_t n = fwrite(data, 1, data_size, f);
    fclose(f);
    return (n == data_size) ? 0 : -2;
}

int sh_hal_reg_delete_value(const char *key_name) {
    if (!key_name) return -1;
    char path[260];
    snprintf(path, sizeof(path), "saves/%s.bin", key_name);
    return remove(path);
}

uint32_t sh_hal_translate_input(const ShInputState *inp) {
    if (!inp) return 0;
    uint32_t bits = 0;
    uint32_t h = inp->actions_held;
    uint32_t p = inp->actions_pressed;

    if (h & SH_ACT_FIRE_PRIMARY)    bits |= SH_INP_FIRE_RIGHT;
    if (h & SH_ACT_FIRE_SECONDARY)  bits |= SH_INP_FIRE_LEFT;
    if (p & SH_ACT_USE_DOOR_ITEM)   bits |= SH_INP_USE;
    if (h & SH_ACT_FORWARD)         bits |= SH_INP_UP;
    if (h & SH_ACT_BACKWARD)        bits |= SH_INP_DOWN;
    if (h & SH_ACT_TURN_LEFT)       bits |= SH_INP_LEFT;
    if (h & SH_ACT_TURN_RIGHT)      bits |= SH_INP_RIGHT;
    if (h & SH_ACT_FINE_AIM)        bits |= SH_INP_SHIFT_MOD;
    if (h & SH_ACT_STRAFE_BURST)    bits |= SH_INP_ALT_MOD;
    if (p & SH_ACT_QUIT_MENU)       bits |= SH_INP_ESC;
    if (p & SH_ACT_TACTICAL_FREEZE) bits |= SH_INP_TAC_FREEZE;
    if (p & SH_ACT_TACTICAL_LIVE)   bits |= SH_INP_TAC_LIVE;
    if (p & SH_ACT_CYCLE_TERM)      bits |= SH_INP_CYCLE_TERM;
    if (inp->mouse_left_down && g_sh.AppScreen == SH_APP_PLAYING)  bits |= SH_INP_FIRE_RIGHT;
    if (inp->mouse_right_down && g_sh.AppScreen == SH_APP_PLAYING) bits |= SH_INP_FIRE_LEFT;

    return bits;
}
