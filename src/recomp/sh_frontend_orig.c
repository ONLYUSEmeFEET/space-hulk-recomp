/*
 * sh_frontend_orig.c – 1:1 C99 Lift of HULKW95.EXE MainGame, MissionFrameLoop & Frontend Menus (R5).
 */

#include "recomp/sh_frontend_orig.h"

#include "platform/config_ini.h"
#include "recomp/sh_combat_orig.h"
#include "recomp/sh_hal_bridge.h"
#include "recomp/sh_mission_orig.h"
#include "recomp/sh_scanner_ui_orig.h"
#include "recomp/sh_sprites_orig.h"
#include "recomp/sh_stealer_ai_orig.h"
#include "recomp/sh_terminator_orig.h"
#include "recomp/sh_vectorview_orig.h"
#include "recomp/sh_voice_audio_orig.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define sh_mkdir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define sh_mkdir(p) mkdir(p, 0755)
#endif

static uint32_t calc_nvram_checksum(const Orig_NVRAMData *nv) {
    const uint8_t *p = (const uint8_t *)nv;
    size_t len = offsetof(Orig_NVRAMData, CheckSum);
    uint32_t sum = 0x53485642u;
    for (size_t i = 0; i < len; ++i) {
        sum = (sum * 33u) ^ p[i];
    }
    return sum;
}

void sh_orig_nvram_reset(void) {
    memset(&g_sh.NvramSave, 0, sizeof(g_sh.NvramSave));
    g_sh.NvramSave.MissionNum  = 0; /* CMP01 */
    g_sh.NvramSave.XDifficulty = 128; /* Normal 1.0x */
    g_sh.NvramSave.XVolume_SFX = 80;
    g_sh.NvramSave.XVolume_MUS = 70;
    g_sh.NvramSave.XVolume_SPC = 90;
    for (int i = 0; i < 10; ++i) {
        g_sh.NvramSave.Terminators[i].Name      = (uint8_t)i;
        g_sh.NvramSave.Terminators[i].Attrition = 0x7F;
    }
    g_sh.NvramSave.CheckSum = calc_nvram_checksum(&g_sh.NvramSave);
}

int sh_orig_nvram_save(const char *saves_dir) {
    if (!saves_dir || !saves_dir[0]) saves_dir = "saves";
    (void)sh_mkdir(saves_dir);
    char path[512];
    snprintf(path, sizeof(path), "%s/campaign_nvram.bin", saves_dir);
    g_sh.NvramSave.CheckSum = calc_nvram_checksum(&g_sh.NvramSave);
    FILE *fp = fopen(path, "wb");
    if (!fp) return -1;
    size_t w1 = fwrite(&g_sh.NvramSave, sizeof(g_sh.NvramSave), 1, fp);
    size_t w2 = fwrite(g_sh.BestRecords, sizeof(g_sh.BestRecords), 1, fp);
    fclose(fp);
    return (w1 == 1 && w2 == 1) ? 0 : -2;
}

int sh_orig_nvram_load(const char *saves_dir) {
    if (!saves_dir || !saves_dir[0]) saves_dir = "saves";
    char path[512];
    snprintf(path, sizeof(path), "%s/campaign_nvram.bin", saves_dir);
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        sh_orig_nvram_reset();
        return -1;
    }
    Orig_NVRAMData tmp;
    Orig_BestMission recs[SH_MISSION_COUNT];
    size_t r1 = fread(&tmp, sizeof(tmp), 1, fp);
    size_t r2 = fread(recs, sizeof(recs), 1, fp);
    fclose(fp);
    if (r1 != 1 || tmp.CheckSum != calc_nvram_checksum(&tmp)) {
        sh_orig_nvram_reset();
        return -2;
    }
    g_sh.NvramSave = tmp;
    if (r2 == 1) memcpy(g_sh.BestRecords, recs, sizeof(g_sh.BestRecords));
    return 0;
}

/* Helper to list missions belonging to a Vigil Library category (0=Training, 1=Hist, 2=Orig, 3=Standalone) */
static int get_vigil_category_missions(int cat, int *out_indices, int cap) {
    int count = 0;
    for (int i = 1; i < 50 && count < cap; ++i) { /* 1..49 are non-campaign missions */
        if (g_sh_mission_catalog[i].category == (uint8_t)cat) {
            out_indices[count++] = i;
        }
    }
    return count;
}

void sh_orig_frontend_init(void) {
    g_sh.AppScreen       = SH_APP_ANTECHAMBER;
    g_sh.AntechamberDoor = 0;
    g_sh.MenuCursor      = 0;
    g_sh.PauseCursor     = 0;
    g_sh.VigilCategory   = 0; /* Training */
    g_sh.VigilMissionSel = 2; /* Escape (TUT3.MIS) */
    g_sh.PreviewLoadedIdx = -1;
    g_sh.Difficulty      = 128; /* Normal 1.0x */
    (void)sh_orig_nvram_load(g_sh.cfg.saves_dir);
    (void)sh_orig_load_mission_preview(15); /* Preload TUT3.MIS */
}

static void record_debrief_and_finish(void) {
    Orig_DataTransfer *dt = &g_sh.LastDebrief;
    memset(dt, 0, sizeof(*dt));
    dt->StealerDeaths    = g_sh.StealerDeaths;
    dt->HybridDeaths     = g_sh.HybridDeaths;
    dt->ChaosDeaths      = g_sh.ChaosDeaths;
    dt->MagusDeaths      = g_sh.MagusDeaths;
    dt->PatriarchDeaths  = g_sh.PatriarchDeaths;
    dt->TerminatorDeaths = (uint32_t)g_sh.DeadTermCount;
    dt->GameEndType      = g_sh.MissionEndFlags;
    dt->GameEndTime      = g_sh.GameTicks / SH_SIM_HZ;

    if (g_sh.MissionEndFlags == SH_END_VICTORY) {
        int m = g_sh.ActiveMissionIdx;
        if (m >= 0 && m < SH_MISSION_COUNT) {
            Orig_BestMission *bm = &g_sh.BestRecords[m];
            if (bm->Time == 0 || dt->GameEndTime < bm->Time) {
                bm->Time             = dt->GameEndTime;
                bm->StealerDeaths    = dt->StealerDeaths;
                bm->HybridDeaths     = dt->HybridDeaths;
                bm->ChaosDeaths      = dt->ChaosDeaths;
                bm->MagusDeaths      = dt->MagusDeaths;
                bm->PatriarchDeaths  = dt->PatriarchDeaths;
                bm->TerminatorDeaths = dt->TerminatorDeaths;
                bm->Rating           = (dt->TerminatorDeaths == 0) ? 100u : 75u;
            }
        }
        if (g_sh.IsCampaignRun && g_sh.NvramSave.MissionNum < 19) {
            g_sh.NvramSave.MissionNum++;
            for (int i = 0; i < 10; ++i) {
                g_sh.NvramSave.Terminators[i].Kills     += g_sh.Terminators[i].Kills;
                g_sh.NvramSave.Terminators[i].Combat     = g_sh.Terminators[i].Combat;
                g_sh.NvramSave.Terminators[i].Attrition  = g_sh.Terminators[i].Attrition;
            }
        }
        (void)sh_orig_nvram_save(g_sh.cfg.saves_dir);
    }

    sh_hal_stop_music();
    sh_orig_voice_queue((g_sh.LastDebrief.GameEndType == SH_END_VICTORY) ? SH_VOICE_VICTORY : SH_VOICE_DEFEAT, 0, 10);
    sh_orig_voice_tick();
    g_sh.AppScreen = SH_APP_DEBRIEF;
}

/* 1:1 lift of CoreSimAndRender (0x00414E20) + PostFrameChecks (0x00415160) – headless-safe sim step */
void sh_orig_sim_step_only(const ShInputState *inp) {
    uint32_t bits = sh_hal_translate_input(inp);
    g_sh.CurrentInputBits = bits;
    if (g_sh.ActiveTermIdx >= 0 && g_sh.ActiveTermIdx < SH_MAX_TERMINATORS) {
        memset(g_sh.TermInputBits, 0, sizeof(g_sh.TermInputBits));
        g_sh.TermInputBits[g_sh.ActiveTermIdx] = bits;
    }

    /* Handle Terminator Death Dissolve mode (`case 2: DeathDissolveTick 0x004158D0`) */
    if (g_sh.GameMode == SH_GM_DEATH_FX) {
        if (g_sh.ScreenShakeTimer > 0) g_sh.ScreenShakeTimer--;
        if (g_sh.DeathDissolveTicks > 0) {
            g_sh.DeathDissolveTicks--;
            return;
        }
        /* Switch to next surviving Terminator (`0x00426C80`) or end mission */
        g_sh.ScreenShakeTimer   = 0;
        g_sh.CloseAssaultActive = 0;
        g_sh.FramePaceTicks     = SH_PACE_NORMAL_TICKS;
        int found_next = 0;
        for (int i = 0; i < SH_MAX_TERMINATORS; ++i) {
            if (sh_orig_select_terminator(i)) {
                found_next = 1;
                break;
            }
        }
        if (!found_next) {
            g_sh.QuitMissionLoop = 1;
            g_sh.MissionEndFlags = SH_END_SQUAD_DEAD;
            g_sh.GameMode        = SH_GM_NOVIEW;
            record_debrief_and_finish();
            return;
        }
        g_sh.GameMode = SH_GM_NORMAL;
        return;
    }

    /* Decrement ScreenShakeTimer once per sim tick (0x00415C90) */
    if (g_sh.ScreenShakeTimer > 0) {
        g_sh.ScreenShakeTimer--;
    }

    /* Cycle Terminator ('C' / RShift+C / LShift+C) */
    if (bits & SH_INP_CYCLE_TERM) {
        int dir = (bits & SH_INP_SHIFT_MOD) ? -1 : 1;
        (void)sh_orig_cycle_terminator(dir);
    }

    /* Toggle Tactical Operations (Freeze Time vs Live) */
    if (bits & SH_INP_TAC_FREEZE) {
        if (g_sh.TacticalMode) {
            g_sh.TacticalMode     = 0;
            g_sh.GameFrozen       = 0;
            g_sh.TacticalIsFreeze = 0;
            g_sh.AppScreen        = SH_APP_PLAYING;
        } else {
            g_sh.TacticalMode     = 1;
            g_sh.TacticalIsFreeze = (g_sh.FreezeTimeTicks > 0) ? 1 : 0;
            g_sh.GameFrozen       = g_sh.TacticalIsFreeze;
            g_sh.AppScreen        = SH_APP_TACTICAL;
            if (g_sh.ActiveTermPtr) {
                g_sh.TacCursorX      = g_sh.ActiveTermPtr->Cmn.X >> 16;
                g_sh.TacCursorY      = g_sh.ActiveTermPtr->Cmn.Y >> 16;
                g_sh.TacSelectedTerm = g_sh.ActiveTermIdx;
            }
        }
        return;
    }
    if (bits & SH_INP_TAC_LIVE) {
        if (g_sh.TacticalMode) {
            g_sh.TacticalMode     = 0;
            g_sh.GameFrozen       = 0;
            g_sh.TacticalIsFreeze = 0;
            g_sh.AppScreen        = SH_APP_PLAYING;
        } else {
            g_sh.TacticalMode     = 1;
            g_sh.TacticalIsFreeze = 0;
            g_sh.GameFrozen       = 0;
            g_sh.AppScreen        = SH_APP_TACTICAL;
            if (g_sh.ActiveTermPtr) {
                g_sh.TacCursorX      = g_sh.ActiveTermPtr->Cmn.X >> 16;
                g_sh.TacCursorY      = g_sh.ActiveTermPtr->Cmn.Y >> 16;
                g_sh.TacSelectedTerm = g_sh.ActiveTermIdx;
            }
        }
        return;
    }

    if (g_sh.TacticalMode) {
        sh_orig_tactical_tick(inp);
    }

    /* Update Freeze Time clock (0x004166B0) */
    if (g_sh.CheatFlags & SH_CHEAT_INF_FREEZE) {
        g_sh.FreezeTimeTicks = g_sh.FreezeTimeMax;
    } else {
        sh_orig_update_freeze_time();
    }

    /* Core simulation step when NOT frozen (`DAT_0045d4c4 == 0` in 0x00414E20) */
    if (!g_sh.GameFrozen) {
        /* 4-phase cadence flags (`DAT_0047a994 & 3`) */
        switch (g_sh.GameTicks & 3u) {
            case 0: g_sh.PhaseFlagA = 1; g_sh.PhaseFlagB = 1; g_sh.PhaseFlagC = 0; break;
            case 1: g_sh.PhaseFlagA = 1; g_sh.PhaseFlagB = 0; g_sh.PhaseFlagC = 0; break;
            case 2: g_sh.PhaseFlagA = 0; g_sh.PhaseFlagB = 1; g_sh.PhaseFlagC = 1; break;
            case 3: g_sh.PhaseFlagA = 0; g_sh.PhaseFlagB = 0; g_sh.PhaseFlagC = 1; break;
        }

        sh_orig_update_grid_occupancy();
        sh_orig_handle_flames();
        sh_orig_handle_doors();
        sh_orig_handle_terminators();
        sh_orig_handle_stealers_and_spawns();
        sh_orig_handle_objects();
        sh_orig_corpse_part_tick_all();
        sh_orig_update_grid_occupancy();
        sh_orig_voice_tick();
        sh_orig_audio_ambient_tick();

        /* Exact CoreSimAndRender (0x00414E20) clock & adaptive Close Assault slowdown */
        g_sh.MissionClockMs += SH_CLOCK_MS_PER_TICK; /* += 0x53 (83 ms) per sim tick */
        g_sh.CloseAssaultActive = (g_sh.ActiveTermPtr &&
                                   (g_sh.ActiveTermPtr->Cmn.Flags & 0x00100000u) != 0) ? 1 : 0;
        if (g_sh.CloseAssaultActive && !g_sh.TacticalMode) {
            if (g_sh.FramePaceTicks < SH_PACE_CA_TICKS) g_sh.FramePaceTicks++;
        } else {
            if (g_sh.FramePaceTicks > SH_PACE_NORMAL_TICKS) g_sh.FramePaceTicks--;
            if (g_sh.FramePaceTicks < SH_PACE_NORMAL_TICKS) g_sh.FramePaceTicks = SH_PACE_NORMAL_TICKS;
        }

        if (sh_orig_check_objectives() || g_sh.QuitMissionLoop) {
            record_debrief_and_finish();
            return;
        }
    } else {
        g_sh.FramePaceTicks = SH_PACE_NORMAL_TICKS;
    }

    g_sh.GameTicks++;
}

static void tick_antechamber(const ShInputState *inp) {
    if (inp->actions_pressed & (SH_ACT_TURN_LEFT | SH_ACT_TURN_RIGHT)) {
        g_sh.AntechamberDoor ^= 1;
        sh_hal_play_front_sfx(0);
    }
    if (inp->actions_pressed & SH_ACT_FORWARD) {
        g_sh.MenuCursor = (g_sh.MenuCursor + 3) % 4;
        if (g_sh.MenuCursor == 0) g_sh.AntechamberDoor = 0;
        if (g_sh.MenuCursor == 1) g_sh.AntechamberDoor = 1;
        sh_hal_play_front_sfx(0);
    }
    if (inp->actions_pressed & SH_ACT_BACKWARD) {
        g_sh.MenuCursor = (g_sh.MenuCursor + 1) % 4;
        if (g_sh.MenuCursor == 0) g_sh.AntechamberDoor = 0;
        if (g_sh.MenuCursor == 1) g_sh.AntechamberDoor = 1;
        sh_hal_play_front_sfx(0);
    }
    if ((inp->actions_pressed & (SH_ACT_FIRE_PRIMARY | SH_ACT_USE_DOOR_ITEM)) || inp->mouse_left_clicked) {
        sh_hal_play_front_sfx(0);
        if (g_sh.MenuCursor == 0) {
            g_sh.AppScreen = SH_APP_CHAPEL_CAMPAIGN;
            g_sh.MenuCursor = 0;
        } else if (g_sh.MenuCursor == 1) {
            g_sh.AppScreen = SH_APP_LIBRARY_VIGIL;
            g_sh.VigilCategory = 0;
            g_sh.VigilMissionSel = 2; /* Escape */
            (void)sh_orig_load_mission_preview(15);
        } else if (g_sh.MenuCursor == 2) {
            g_sh.ReturnToPause = 0;
            g_sh.AppScreen = SH_APP_KEYBINDS;
            g_sh.KeybindCursor = 0;
            g_sh.KeybindWaiting = 0;
        } else {
            g_sh.QuitApp = 1;
            g_sh.AppScreen = SH_APP_QUIT;
        }
    }
    if (inp->actions_pressed & SH_ACT_QUIT_MENU) {
        g_sh.QuitApp = 1;
        g_sh.AppScreen = SH_APP_QUIT;
    }
}

static void tick_chapel(const ShInputState *inp) {
    if (inp->actions_pressed & SH_ACT_FORWARD)  { g_sh.MenuCursor = (g_sh.MenuCursor + 3) % 4; sh_hal_play_front_sfx(0); }
    if (inp->actions_pressed & SH_ACT_BACKWARD) { g_sh.MenuCursor = (g_sh.MenuCursor + 1) % 4; sh_hal_play_front_sfx(0); }
    if (inp->actions_pressed & (SH_ACT_TURN_LEFT | SH_ACT_TURN_RIGHT)) {
        if (g_sh.MenuCursor == 2) {
            g_sh.Difficulty = (g_sh.Difficulty == 64) ? 128 : ((g_sh.Difficulty == 128) ? 192 : 64);
            sh_hal_play_front_sfx(0);
        }
    }
    if (inp->actions_pressed & SH_ACT_QUIT_MENU) {
        g_sh.AppScreen = SH_APP_ANTECHAMBER;
        g_sh.MenuCursor = 0;
        return;
    }
    if ((inp->actions_pressed & (SH_ACT_FIRE_PRIMARY | SH_ACT_USE_DOOR_ITEM)) || inp->mouse_left_clicked) {
        sh_hal_play_front_sfx(0);
        if (g_sh.MenuCursor == 0) {
            /* Continue Campaign -> show Mission Briefing */
            int cmp_idx = 50 + (g_sh.NvramSave.MissionNum % 20);
            if (sh_orig_start_mission(cmp_idx, g_sh.Difficulty, 1, 1) == 0) {
                g_sh.AppScreen = SH_APP_BRIEFING;
            }
        } else if (g_sh.MenuCursor == 1) {
            /* New Campaign (CMP01 Incision) -> show Mission Briefing */
            sh_orig_nvram_reset();
            if (sh_orig_start_mission(50, g_sh.Difficulty, 1, 1) == 0) {
                g_sh.AppScreen = SH_APP_BRIEFING;
            }
        } else if (g_sh.MenuCursor == 2) {
            g_sh.Difficulty = (g_sh.Difficulty == 64) ? 128 : ((g_sh.Difficulty == 128) ? 192 : 64);
        } else {
            g_sh.AppScreen = SH_APP_ANTECHAMBER;
            g_sh.MenuCursor = 0;
        }
    }
}

static void tick_library_vigil(const ShInputState *inp) {
    int list[64];
    int count = get_vigil_category_missions(g_sh.VigilCategory, list, 64);
    if (count <= 0) count = 1;
    if (g_sh.VigilMissionSel >= count) g_sh.VigilMissionSel = 0;

    int changed = 0;
    if (inp->actions_pressed & SH_ACT_TURN_LEFT)  { g_sh.VigilCategory = (g_sh.VigilCategory + 3) % 4; g_sh.VigilMissionSel = 0; changed = 1; }
    if (inp->actions_pressed & SH_ACT_TURN_RIGHT) { g_sh.VigilCategory = (g_sh.VigilCategory + 1) % 4; g_sh.VigilMissionSel = 0; changed = 1; }
    if (inp->actions_pressed & SH_ACT_FORWARD)    { g_sh.VigilMissionSel = (g_sh.VigilMissionSel + count - 1) % count; changed = 1; }
    if (inp->actions_pressed & SH_ACT_BACKWARD)   { g_sh.VigilMissionSel = (g_sh.VigilMissionSel + 1) % count; changed = 1; }

    if (changed) {
        sh_hal_play_front_sfx(0);
        count = get_vigil_category_missions(g_sh.VigilCategory, list, 64);
        if (count > 0) (void)sh_orig_load_mission_preview(list[g_sh.VigilMissionSel % count]);
    }
    if (inp->actions_pressed & SH_ACT_QUIT_MENU) {
        g_sh.AppScreen = SH_APP_ANTECHAMBER;
        g_sh.MenuCursor = 1;
        return;
    }
    if ((inp->actions_pressed & (SH_ACT_FIRE_PRIMARY | SH_ACT_USE_DOOR_ITEM)) || inp->mouse_left_clicked) {
        count = get_vigil_category_missions(g_sh.VigilCategory, list, 64);
        if (count > 0) {
            sh_hal_play_front_sfx(0);
            if (sh_orig_start_mission(list[g_sh.VigilMissionSel % count], g_sh.Difficulty, 0, 1) == 0) {
                g_sh.AppScreen = SH_APP_BRIEFING;
            }
        }
    }
}

static void tick_keybinds(const ShInputState *inp, const char *cfg_path) {
    if (g_sh.KeybindWaiting) {
        if (inp->last_key_name[0] != '\0') {
            if (strcmp(inp->last_key_name, "Escape") != 0) {
                snprintf(g_sh.cfg.key_binds[g_sh.KeybindCursor],
                         sizeof(g_sh.cfg.key_binds[g_sh.KeybindCursor]), "%s", inp->last_key_name);
                if (cfg_path) (void)sh_config_save(cfg_path, &g_sh.cfg);
            }
            g_sh.KeybindWaiting = 0;
        }
        return;
    }
    if (inp->actions_pressed & SH_ACT_FORWARD)  g_sh.KeybindCursor = (g_sh.KeybindCursor + SH_BIND_COUNT - 1) % SH_BIND_COUNT;
    if (inp->actions_pressed & SH_ACT_BACKWARD) g_sh.KeybindCursor = (g_sh.KeybindCursor + 1) % SH_BIND_COUNT;
    if (inp->actions_pressed & (SH_ACT_FIRE_PRIMARY | SH_ACT_USE_DOOR_ITEM)) {
        g_sh.KeybindWaiting = 1;
    }
    if (inp->actions_pressed & SH_ACT_QUIT_MENU) {
        g_sh.AppScreen = g_sh.ReturnToPause ? SH_APP_PAUSE : SH_APP_ANTECHAMBER;
    }
}

static void tick_pause(const ShInputState *inp) {
    if (inp->actions_pressed & SH_ACT_FORWARD)  g_sh.PauseCursor = (g_sh.PauseCursor + 3) % 4;
    if (inp->actions_pressed & SH_ACT_BACKWARD) g_sh.PauseCursor = (g_sh.PauseCursor + 1) % 4;
    if (inp->actions_pressed & SH_ACT_QUIT_MENU) {
        g_sh.AppScreen = g_sh.TacticalMode ? SH_APP_TACTICAL : SH_APP_PLAYING;
        return;
    }
    if ((inp->actions_pressed & (SH_ACT_FIRE_PRIMARY | SH_ACT_USE_DOOR_ITEM)) || inp->mouse_left_clicked) {
        if (g_sh.PauseCursor == 0) {
            g_sh.AppScreen = g_sh.TacticalMode ? SH_APP_TACTICAL : SH_APP_PLAYING;
        } else if (g_sh.PauseCursor == 1) {
            (void)sh_orig_start_mission(g_sh.ActiveMissionIdx, g_sh.Difficulty, g_sh.IsCampaignRun, 1);
        } else if (g_sh.PauseCursor == 2) {
            g_sh.ReturnToPause = 1;
            g_sh.AppScreen = SH_APP_KEYBINDS;
            g_sh.KeybindCursor = 0;
            g_sh.KeybindWaiting = 0;
        } else {
            sh_hal_stop_music();
            g_sh.AppScreen = SH_APP_ANTECHAMBER;
            g_sh.MenuCursor = 0;
        }
    }
}

/* 1:1 lift of INEEDHELP cheat code detector & CheatMenu_Run (0x0040FD40) */
static void check_ineedhelp_typing(const ShInputState *inp) {
    if (!inp || inp->last_key_name[0] == '\0' || inp->last_key_name[1] != '\0') return;
    char ch = (char)toupper((unsigned char)inp->last_key_name[0]);
    if (ch < 'A' || ch > 'Z') return;
    memmove(g_sh.CheatRingBuf, g_sh.CheatRingBuf + 1, 8);
    g_sh.CheatRingBuf[8] = ch;
    g_sh.CheatRingBuf[9] = '\0';
    if (strcmp(g_sh.CheatRingBuf, "INEEDHELP") == 0) {
        memset(g_sh.CheatRingBuf, 0, sizeof(g_sh.CheatRingBuf));
        g_sh.CheatCursor = 0;
        g_sh.AppScreen   = SH_APP_CHEAT_MENU;
        sh_hal_play_front_sfx(0);
    }
}

static void tick_cheat_menu(const ShInputState *inp) {
    if (inp->actions_pressed & SH_ACT_FORWARD)  g_sh.CheatCursor = (g_sh.CheatCursor + 5) % 6;
    if (inp->actions_pressed & SH_ACT_BACKWARD) g_sh.CheatCursor = (g_sh.CheatCursor + 1) % 6;
    if (inp->actions_pressed & SH_ACT_QUIT_MENU) {
        g_sh.AppScreen = g_sh.TacticalMode ? SH_APP_TACTICAL : SH_APP_PLAYING;
        return;
    }
    if ((inp->actions_pressed & (SH_ACT_FIRE_PRIMARY | SH_ACT_USE_DOOR_ITEM)) || inp->mouse_left_clicked) {
        sh_hal_play_front_sfx(0);
        if (g_sh.CheatCursor == 0)      g_sh.CheatFlags ^= SH_CHEAT_GODMODE;
        else if (g_sh.CheatCursor == 1) g_sh.CheatFlags ^= SH_CHEAT_INF_AMMO;
        else if (g_sh.CheatCursor == 2) g_sh.CheatFlags ^= SH_CHEAT_INF_FREEZE;
        else if (g_sh.CheatCursor == 3) {
            for (int i = 0; i < SH_MAX_STEALERS; ++i) {
                if ((g_sh.Stealers[i].Cmn.Flags & 0x80800000u) == 0x80000000u) {
                    sh_orig_kill_stealer(&g_sh.Stealers[i], 0x100000u, 0);
                }
            }
            sh_set_status_msg("ALL STEALERS PURGED", 45);
        } else if (g_sh.CheatCursor == 4) {
            g_sh.MissionEndFlags = SH_END_VICTORY;
            g_sh.QuitMissionLoop = 1;
            record_debrief_and_finish();
            return;
        } else {
            g_sh.AppScreen = g_sh.TacticalMode ? SH_APP_TACTICAL : SH_APP_PLAYING;
        }
    }
}

void sh_orig_app_tick(const ShInputState *inp, const char *cfg_path) {
    g_sh.UiTicks++;
    if (inp) g_sh.CurInput = *inp;

    switch (g_sh.AppScreen) {
        case SH_APP_INTRO_TGV:
            if (inp && ((inp->actions_pressed & (SH_ACT_FIRE_PRIMARY | SH_ACT_USE_DOOR_ITEM | SH_ACT_QUIT_MENU)) ||
                        inp->mouse_left_clicked)) {
                ShAppScreen next = g_sh.tgv_next_screen;
                sh_hal_tgv_stop();
                g_sh.AppScreen = next;
                break;
            }
            (void)sh_hal_tgv_step();
            break;
        case SH_APP_TITLE:
            if (inp && ((inp->actions_pressed != 0) || inp->mouse_left_clicked)) {
                g_sh.AppScreen = SH_APP_ANTECHAMBER;
            }
            break;
        case SH_APP_ANTECHAMBER:
            tick_antechamber(inp);
            break;
        case SH_APP_CHAPEL_CAMPAIGN:
            tick_chapel(inp);
            break;
        case SH_APP_LIBRARY_VIGIL:
            tick_library_vigil(inp);
            break;
        case SH_APP_KEYBINDS:
            tick_keybinds(inp, cfg_path);
            break;
        case SH_APP_PLAYING:
        case SH_APP_TACTICAL:
            check_ineedhelp_typing(inp);
            if (g_sh.AppScreen == SH_APP_CHEAT_MENU) break;
            if (inp && (inp->actions_pressed & SH_ACT_QUIT_MENU)) {
                g_sh.PauseCursor = 0;
                g_sh.AppScreen   = SH_APP_PAUSE;
                break;
            }
            sh_orig_sim_step_only(inp);
            break;
        case SH_APP_BRIEFING:
            if (inp && (inp->actions_pressed & SH_ACT_QUIT_MENU)) {
                sh_hal_stop_music();
                g_sh.AppScreen = g_sh.IsCampaignRun ? SH_APP_CHAPEL_CAMPAIGN : SH_APP_LIBRARY_VIGIL;
                break;
            }
            if (inp && ((inp->actions_pressed & (SH_ACT_FIRE_PRIMARY | SH_ACT_USE_DOOR_ITEM)) ||
                        inp->mouse_left_clicked)) {
                sh_hal_play_front_sfx(0);
                g_sh.AppScreen = SH_APP_PLAYING;
            }
            break;
        case SH_APP_CHEAT_MENU:
            tick_cheat_menu(inp);
            break;
        case SH_APP_PAUSE:
            check_ineedhelp_typing(inp);
            if (g_sh.AppScreen == SH_APP_CHEAT_MENU) break;
            tick_pause(inp);
            break;
        case SH_APP_DEBRIEF:
            if (inp && ((inp->actions_pressed & (SH_ACT_FIRE_PRIMARY | SH_ACT_USE_DOOR_ITEM | SH_ACT_QUIT_MENU)) ||
                        inp->mouse_left_clicked)) {
                g_sh.AppScreen = g_sh.IsCampaignRun ? SH_APP_CHAPEL_CAMPAIGN : SH_APP_LIBRARY_VIGIL;
                g_sh.MenuCursor = 0;
            }
            break;
        default:
            break;
    }
}

static void render_frontend_menu_frame(const ShIndexedImage *bg) {
    if (bg && bg->has_palette) {
        sh_hal_set_palette(&bg->palette);
    } else {
        sh_hal_set_palette(&g_sh.assets.front_pal);
    }
    sh_blit_lbm_fullscreen(bg);
}

void sh_orig_app_render(void) {
    switch (g_sh.AppScreen) {
        case SH_APP_INTRO_TGV:
            if (g_sh.tgv_active && g_sh.tgv.frame_cur) {
                sh_hal_set_palette(&g_sh.tgv.palette);
                memset(g_sh.fb_back, 0, sizeof(g_sh.fb_back));
                int ox = (SH_SCREEN_W - (int)g_sh.tgv.width) / 2;
                int oy = (SH_SCREEN_H - (int)g_sh.tgv.height) / 2;
                for (int y = 0; y < (int)g_sh.tgv.height; ++y) {
                    int dy = oy + y;
                    if (dy < 0 || dy >= SH_SCREEN_H) continue;
                    for (int x = 0; x < (int)g_sh.tgv.width; ++x) {
                        int dx = ox + x;
                        if (dx >= 0 && dx < SH_SCREEN_W) {
                            g_sh.fb_back[dy * SH_SCREEN_W + dx] =
                                g_sh.tgv.frame_cur[(size_t)y * g_sh.tgv.width + (size_t)x];
                        }
                    }
                }
            }
            break;

        case SH_APP_TITLE:
            render_frontend_menu_frame(&g_sh.assets.banner_lbm);
            sh_draw_text_8(76, 218, "PRESS ANY KEY TO ENTER",
                           sh_find_nearest_pal_color(&g_sh.active_pal, 240, 210, 80), 1);
            break;

        case SH_APP_ANTECHAMBER: {
            render_frontend_menu_frame(&g_sh.assets.moody_lbm);
            uint8_t gold  = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 210, 60);
            uint8_t white = sh_find_nearest_pal_color(&g_sh.active_pal, 225, 230, 235);
            uint8_t cyan  = sh_find_nearest_pal_color(&g_sh.active_pal, 90, 200, 255);
            sh_draw_text_8(28, 14, "SPACE HULK: VENGEANCE OF THE BLOOD ANGELS", gold, 1);
            static const char *const items[4] = {
                "LEFT DOOR:  THE CHAPEL (CAMPAIGN)",
                "RIGHT DOOR: THE VIGIL (LIBRARY)",
                "OPTIONS / KEYBINDS",
                "EXIT TO WINDOWS"
            };
            for (int i = 0; i < 4; ++i) {
                char line[64];
                snprintf(line, sizeof(line), "%c %s", (g_sh.MenuCursor == i) ? '>' : ' ', items[i]);
                sh_draw_text_8(48, 166 + i * 14, line, (g_sh.MenuCursor == i) ? gold : white, 1);
            }
            sh_draw_text_8(62, 226, g_sh.AntechamberDoor == 0 ? "[CHAPEL SELECTED]" : "[LIBRARY SELECTED]", cyan, 1);
            break;
        }

        case SH_APP_CHAPEL_CAMPAIGN: {
            render_frontend_menu_frame(&g_sh.assets.chpend_lbm);
            uint8_t gold  = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 210, 60);
            uint8_t white = sh_find_nearest_pal_color(&g_sh.active_pal, 235, 235, 240);
            sh_draw_text_8(72, 16, "THE CHAPEL - BLOOD ANGELS", gold, 1);
            const char *dname = (g_sh.Difficulty <= 64) ? "EASY" : ((g_sh.Difficulty <= 128) ? "NORMAL" : "HARD");
            char l0[48], l2[48];
            int next_m = 50 + (g_sh.NvramSave.MissionNum % 20);
            snprintf(l0, sizeof(l0), "CONTINUE (%s)", g_sh_mission_catalog[next_m].title);
            snprintf(l2, sizeof(l2), "DIFFICULTY: %s", dname);
            const char *items[4] = { l0, "NEW CAMPAIGN (INCISION)", l2, "RETURN TO ANTECHAMBER" };
            for (int i = 0; i < 4; ++i) {
                char line[64];
                snprintf(line, sizeof(line), "%c %s", (g_sh.MenuCursor == i) ? '>' : ' ', items[i]);
                sh_draw_text_8(62, 166 + i * 14, line, (g_sh.MenuCursor == i) ? gold : white, 1);
            }
            break;
        }

        case SH_APP_LIBRARY_VIGIL: {
            sh_hal_set_palette(&g_sh.assets.front_pal);
            sh_blit_lbm_fullscreen(&g_sh.assets.libend_lbm);
            sh_orig_draw_library_scanner();

            uint8_t gold  = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 215, 65);
            uint8_t green = sh_find_nearest_pal_color(&g_sh.active_pal, 45, 240, 80);
            uint8_t white = sh_find_nearest_pal_color(&g_sh.active_pal, 235, 240, 245);
            static const char *const cats[4] = { "TRAINING", "HISTORICAL", "ORIGINAL", "STANDALONE" };
            char hdr[64];
            snprintf(hdr, sizeof(hdr), "THE VIGIL  <%s>", cats[g_sh.VigilCategory % 4]);
            sh_draw_text_8(76, 4, hdr, gold, 1);

            int list[64];
            int count = get_vigil_category_missions(g_sh.VigilCategory, list, 64);
            if (count > 0) {
                int midx = list[g_sh.VigilMissionSel % count];
                char mline[80];
                snprintf(mline, sizeof(mline), "%s (%s)",
                         g_sh_mission_catalog[midx].title, g_sh_mission_catalog[midx].file_stem);
                int mx = (SH_SCREEN_W - (int)strlen(mline) * 6) / 2;
                sh_draw_text_8(mx, 214, mline, green, 1);
            }
            sh_draw_text_8(42, 227, "UP/DN: MISSION  L/R: ARCHIVE  ENTER: LAUNCH", white, 1);
            break;
        }

        case SH_APP_KEYBINDS: {
            render_frontend_menu_frame(&g_sh.assets.moody_lbm);
            uint8_t gold  = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 210, 60);
            uint8_t white = sh_find_nearest_pal_color(&g_sh.active_pal, 235, 240, 245);
            uint8_t cyan  = sh_find_nearest_pal_color(&g_sh.active_pal, 90, 210, 255);
            sh_draw_text_8(82, 12, "KEY BINDINGS (ESC TO BACK)", gold, 1);
            for (int i = 0; i < SH_BIND_COUNT; ++i) {
                char line[64];
                snprintf(line, sizeof(line), "%c %-16s : %s",
                         (i == g_sh.KeybindCursor) ? '>' : ' ',
                         sh_config_bind_label(i),
                         (i == g_sh.KeybindCursor && g_sh.KeybindWaiting) ? "<PRESS KEY>" : g_sh.cfg.key_binds[i]);
                sh_draw_text_8(38, 32 + i * 14, line, (i == g_sh.KeybindCursor) ? cyan : white, 1);
            }
            break;
        }

        case SH_APP_PLAYING:
        case SH_APP_TACTICAL:
        case SH_APP_PAUSE: {
            sh_hal_set_palette(&g_sh.wallset.palette);
            sh_orig_draw_main_view();
            sh_orig_apply_screen_shake();

            if (g_sh.GameMode == SH_GM_DEATH_FX) {
                sh_orig_draw_death_dissolve();
            } else if (g_sh.TacticalMode || g_sh.AppScreen == SH_APP_TACTICAL) {
                sh_orig_draw_tactical_overlay();
            } else {
                sh_orig_draw_miniscanner();
                sh_orig_draw_mission_hud();
            }

            if (g_sh.AppScreen == SH_APP_PAUSE) {
                uint8_t gold  = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 215, 65);
                uint8_t white = sh_find_nearest_pal_color(&g_sh.active_pal, 240, 240, 245);
                uint8_t dark  = sh_find_nearest_pal_color(&g_sh.active_pal, 8, 12, 18);
                for (int y = 68; y < 164; ++y) {
                    memset(g_sh.fb_back + y * SH_SCREEN_W + 76, dark, 168);
                }
                sh_draw_text_8(116, 76, "MISSION PAUSED", gold, 1);
                static const char *const pitems[4] = { "RESUME MISSION", "RESTART MISSION", "KEY BINDINGS", "ABORT TO MENU" };
                for (int i = 0; i < 4; ++i) {
                    char line[48];
                    snprintf(line, sizeof(line), "%c %s", (g_sh.PauseCursor == i) ? '>' : ' ', pitems[i]);
                    sh_draw_text_8(96, 98 + i * 15, line, (g_sh.PauseCursor == i) ? gold : white, 1);
                }
            }
            break;
        }

        case SH_APP_BRIEFING: {
            render_frontend_menu_frame(&g_sh.assets.chpend_lbm);
            uint8_t gold  = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 215, 65);
            uint8_t green = sh_find_nearest_pal_color(&g_sh.active_pal, 50, 240, 85);
            uint8_t white = sh_find_nearest_pal_color(&g_sh.active_pal, 235, 240, 245);
            uint8_t cyan  = sh_find_nearest_pal_color(&g_sh.active_pal, 85, 210, 255);
            uint8_t dark  = sh_find_nearest_pal_color(&g_sh.active_pal, 8, 12, 18);
            for (int y = 26; y < 208; ++y) {
                memset(g_sh.fb_back + y * SH_SCREEN_W + 22, dark, SH_SCREEN_W - 44);
            }
            char hdr[80];
            snprintf(hdr, sizeof(hdr), "BRIEFING: %s (%s)",
                     g_sh_mission_catalog[g_sh.ActiveMissionIdx].title,
                     g_sh_mission_catalog[g_sh.ActiveMissionIdx].file_stem);
            sh_draw_text_8((SH_SCREEN_W - (int)strlen(hdr) * 6) / 2, 10, hdr, gold, 1);
            sh_draw_text_8(32, 36, g_sh.StatusMsg[0] ? g_sh.StatusMsg : "OBJECTIVE: PURGE THE HULK", green, 1);
            sh_draw_text_8(32, 56, "DEPLOYED BLOOD ANGELS SQUAD:", cyan, 1);
            int row = 0;
            for (int i = 0; i < SH_MAX_TERMINATORS && row < 8; ++i) {
                const ShTerminator *tm = &g_sh.Terminators[i];
                if ((tm->Cmn.Flags & 0x80000000u) == 0) continue;
                char sline[80];
                snprintf(sline, sizeof(sline), "  %-10s  %s / %s",
                         g_sh_term_names[tm->Name % SH_TERM_NAME_COUNT],
                         sh_weapon_name(tm->RightWeapon),
                         sh_weapon_name(tm->LeftWeapon));
                sh_draw_text_8(32, 72 + row * 13, sline, white, 1);
                row++;
            }
            sh_draw_text_8(46, 218, "ENTER/SPACE: DEPLOY   ESC: ABORT", gold, 1);
            break;
        }

        case SH_APP_CHEAT_MENU: {
            render_frontend_menu_frame(&g_sh.assets.moody_lbm);
            uint8_t gold  = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 215, 65);
            uint8_t white = sh_find_nearest_pal_color(&g_sh.active_pal, 235, 240, 245);
            uint8_t green = sh_find_nearest_pal_color(&g_sh.active_pal, 50, 240, 85);
            uint8_t dark  = sh_find_nearest_pal_color(&g_sh.active_pal, 8, 12, 18);
            for (int y = 44; y < 188; ++y) {
                memset(g_sh.fb_back + y * SH_SCREEN_W + 46, dark, SH_SCREEN_W - 92);
            }
            sh_draw_text_8(76, 54, "INEEDHELP - CHEAT MENU", gold, 1);
            char items[6][48];
            snprintf(items[0], sizeof(items[0]), "INVULNERABLE      : %s", (g_sh.CheatFlags & SH_CHEAT_GODMODE) ? "ON" : "OFF");
            snprintf(items[1], sizeof(items[1]), "INF AMMO / NO JAM : %s", (g_sh.CheatFlags & SH_CHEAT_INF_AMMO) ? "ON" : "OFF");
            snprintf(items[2], sizeof(items[2]), "INF FREEZE TIME   : %s", (g_sh.CheatFlags & SH_CHEAT_INF_FREEZE) ? "ON" : "OFF");
            snprintf(items[3], sizeof(items[3]), "PURGE ALL STEALERS");
            snprintf(items[4], sizeof(items[4]), "INSTANT MISSION VICTORY");
            snprintf(items[5], sizeof(items[5]), "RETURN TO MISSION");
            for (int i = 0; i < 6; ++i) {
                char line[64];
                snprintf(line, sizeof(line), "%c %.48s", (g_sh.CheatCursor == i) ? '>' : ' ', items[i]);
                sh_draw_text_8(62, 78 + i * 16, line, (g_sh.CheatCursor == i) ? green : white, 1);
            }
            break;
        }

        case SH_APP_DEBRIEF: {
            render_frontend_menu_frame(&g_sh.assets.chpend_lbm);
            uint8_t gold  = sh_find_nearest_pal_color(&g_sh.active_pal, 245, 210, 60);
            uint8_t green = sh_find_nearest_pal_color(&g_sh.active_pal, 45, 240, 80);
            uint8_t red   = sh_find_nearest_pal_color(&g_sh.active_pal, 240, 45, 45);
            uint8_t white = sh_find_nearest_pal_color(&g_sh.active_pal, 235, 240, 245);
            int won = (g_sh.LastDebrief.GameEndType == SH_END_VICTORY);
            sh_draw_text_8(94, 24, won ? "MISSION ACCOMPLISHED" : "MISSION FAILED", won ? green : red, 1);
            char buf[64];
            snprintf(buf, sizeof(buf), "MISSION: %s", g_sh_mission_catalog[g_sh.ActiveMissionIdx].title);
            sh_draw_text_8(56, 56, buf, gold, 1);
            snprintf(buf, sizeof(buf), "GENESTEALERS SLAIN : %u", g_sh.LastDebrief.StealerDeaths);
            sh_draw_text_8(56, 82, buf, white, 1);
            snprintf(buf, sizeof(buf), "HYBRIDS/CHAOS SLAIN: %u",
                     g_sh.LastDebrief.HybridDeaths + g_sh.LastDebrief.ChaosDeaths);
            sh_draw_text_8(56, 98, buf, white, 1);
            snprintf(buf, sizeof(buf), "BROTHERS LOST      : %u", g_sh.LastDebrief.TerminatorDeaths);
            sh_draw_text_8(56, 114, buf, white, 1);
            snprintf(buf, sizeof(buf), "TIME ELAPSED       : %u SEC", g_sh.LastDebrief.GameEndTime);
            sh_draw_text_8(56, 130, buf, white, 1);
            sh_draw_text_8(76, 214, "PRESS ENTER TO CONTINUE", gold, 1);
            break;
        }

        default:
            break;
    }
}
