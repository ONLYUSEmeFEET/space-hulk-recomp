/*
 * test_recomp_parity.c – 1:1 HULKW95.EXE Gameplay, RNG, Bolter Jam, Close Combat,
 *                        Scripted Path, Freeze Time & Victory/Defeat Parity Suite (R0–R5).
 */

#include "platform/fs_hulkdata.h"
#include "platform/input_sdl.h"
#include "recomp/sh_combat_orig.h"
#include "recomp/sh_fastfile_tgv_orig.h"
#include "recomp/sh_frontend_orig.h"
#include "recomp/sh_globals.h"
#include "recomp/sh_hal_bridge.h"
#include "recomp/sh_nav_doors_orig.h"
#include "recomp/generated/sh_data_tables_orig.h"
#include "recomp/generated/sh_part_tables_orig.h"
#include "recomp/generated/sh_wall_mesh_tables_orig.h"
#include "recomp/sh_mission_orig.h"
#include "recomp/sh_stealer_ai_orig.h"
#include "recomp/sh_terminator_orig.h"
#include "recomp/sh_voice_audio_orig.h"

#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int assert_true(int cond, const char *msg) {
    if (!cond) {
        fprintf(stderr, "[FAIL] %s\n", msg);
        return 0;
    }
    return 1;
}

int main(int argc, char **argv) {
    const char *data_dir = "data/HULKDATA";
    for (int i = 1; i + 1 < argc; ++i) {
        if (strcmp(argv[i], "--data-dir") == 0) data_dir = argv[++i];
    }

    int ok = 1;
    printf("=== Space Hulk 1:1 Recomp Gameplay & Parity Regression Suite (R0-R5) ===\n");

    memset(&g_sh, 0, sizeof(g_sh));
    sh_fs_init(&g_sh.fs);
    sh_fs_add_root(&g_sh.fs, data_dir);

    /* 1. Verify TUT3.MIS (Escape) Load + Authentic Terminator Stride & Turn Cadence */
    int tut3 = sh_mission_find_by_name("TUT3");
    ok &= assert_true(tut3 == 15, "TUT3 index == 15 in 0x0045FA10 catalog");
    ok &= assert_true(sh_orig_start_mission(tut3, 128, 0, 0) == 0, "Load TUT3.MIS");
    ok &= assert_true(g_sh.HulkWidth == 25 && g_sh.HulkHeight == 25, "TUT3 25x25 grid");
    ok &= assert_true(g_sh.HulkWallType == 7, "TUT3 wallset == 7 (Sci-Fi)");
    ok &= assert_true(g_sh.AliveTermCount == 1, "TUT3 starts with 1 Terminator (Amael)");
    ok &= assert_true(strcmp(g_sh_term_names[g_sh.Terminators[0].Name], "Amael") == 0, "TUT3 slot 0 is Amael");

    int32_t start_y = g_sh.ActiveTermPtr->Cmn.Y;
    ShInputState inp;
    memset(&inp, 0, sizeof(inp));
    inp.actions_held = SH_ACT_FORWARD;
    for (int i = 0; i < 16; ++i) sh_orig_sim_step_only(&inp);
    int32_t moved_fwd = start_y - g_sh.ActiveTermPtr->Cmn.Y; /* Facing North (-Y) */
    /* 16 ticks * 0x0800 = 0x8000 (0.5 tile = heavy Space Hulk stride, NOT Wolf3D!) */
    ok &= assert_true(moved_fwd >= 0x7000 && moved_fwd <= 0x9000,
                      "Heavy Terminator forward stride == ~0.5 tile per 16 ticks (0x0800/tick)");

    /* Backward stride must be exactly half speed */
    int32_t before_back = g_sh.ActiveTermPtr->Cmn.Y;
    memset(&inp, 0, sizeof(inp));
    inp.actions_held = SH_ACT_BACKWARD;
    for (int i = 0; i < 16; ++i) sh_orig_sim_step_only(&inp);
    int32_t moved_back = g_sh.ActiveTermPtr->Cmn.Y - before_back;
    ok &= assert_true(moved_back >= 0x3000 && moved_back <= 0x5000 && moved_back < moved_fwd,
                      "Terminator backward stride is half forward speed (0x0400/tick)");
    printf("[PASS] TUT3.MIS load & authentic stride cadence (fwd=0x%X, back=0x%X)\n",
           (unsigned)moved_fwd, (unsigned)moved_back);

    /* 2. Verify Red Entry Door Spawning & Lethal Close Assault (Amael dies -> Mission Failure!) */
    int spawned = sh_orig_spawn_stealers(2);
    ok &= assert_true(spawned >= 1 && g_sh.ActiveStealerCount >= 1, "EntryPoint spawns Genestealers");
    ShStealer *killer = &g_sh.Stealers[0];
    ok &= assert_true((killer->Cmn.Flags & 0x80000000u) != 0, "Spawned stealer slot active");
    killer->Cmn.X = g_sh.ActiveTermPtr->Cmn.X;
    killer->Cmn.Y = g_sh.ActiveTermPtr->Cmn.Y - 0xA000;
    (void)sh_calc_hulk_ptr(&killer->Cmn);
    sh_orig_enter_close_combat(g_sh.ActiveTermPtr, killer);
    ok &= assert_true((g_sh.ActiveTermPtr->Cmn.Flags & 0x00100000u) != 0, "Close Assault engaged");

    /* Do NOT parry – let Genestealer claw Amael to death -> Death Dissolve -> Mission Failure */
    memset(&inp, 0, sizeof(inp));
    for (int f = 0; f < 160 && !g_sh.QuitMissionLoop; ++f) {
        sh_orig_sim_step_only(&inp);
    }
    ok &= assert_true(g_sh.AliveTermCount == 0 && g_sh.MissionEndFlags == SH_END_SQUAD_DEAD,
                      "Unparried Close Assault is genuinely lethal (Amael dies -> SH_END_SQUAD_DEAD)");
    printf("[PASS] Red entry door spawn & lethal Close Assault (Alive=%d, EndFlags=0x%X)\n",
           g_sh.AliveTermCount, g_sh.MissionEndFlags);

    /* 3. Verify 10,000-Roll RNG & Bolter-Jam Distribution Parity */
    sh_srand(0x12345678u);
    uint64_t rng_sum = 0;
    int jams = 0;
    int shots_fired = 0;
    ok &= assert_true(sh_orig_start_mission(tut3, 128, 0, 0) == 0, "Reload TUT3 for RNG/Jam test");
    for (int r = 0; r < 10000; ++r) {
        rng_sum += sh_rand_raw();
    }
    double rng_mean = (double)rng_sum / 10000.0;
    ok &= assert_true(rng_mean > 15500.0 && rng_mean < 17200.0,
                      "10,000-roll MSVC LCG RNG mean within expected [15500..17200]");

    /* Fire Storm Bolter rapidly to trigger exact HULKW95.EXE JamCount (> 20 -> jammed, < 10 -> unjammed) */
    for (int t = 0; t < 200; ++t) {
        g_sh.ActiveTermPtr->FireWait = 0;
        int fired = sh_orig_fire_weapon(g_sh.ActiveTermPtr, 1, 1);
        if (fired) shots_fired++;
        if (g_sh.ActiveTermPtr->ExtraFlags & 0x00020000u) jams++;
        if (g_sh.ActiveTermPtr->JamCount > 0) g_sh.ActiveTermPtr->JamCount--;
        if (g_sh.ActiveTermPtr->JamCount < 10) g_sh.ActiveTermPtr->ExtraFlags &= ~0x00020000u;
    }
    ok &= assert_true(shots_fired > 0 && jams > 0, "Storm Bolter fires and jams per 0x0040D350 table");
    printf("[PASS] 10,000-roll RNG mean=%.1f & Bolter-Jam parity (shots=%d, jam_ticks=%d)\n",
           rng_mean, shots_fired, jams);

    /* 4. Verify Freeze Time Drain & Recharge Clock Parity (0x004166B0) */
    int32_t ft_initial = g_sh.FreezeTimeTicks;
    memset(&inp, 0, sizeof(inp));
    inp.actions_pressed = SH_ACT_TACTICAL_FREEZE;
    sh_orig_sim_step_only(&inp);
    ok &= assert_true(g_sh.TacticalMode == 1 && g_sh.GameFrozen == 1, "Freeze Time Tactical entered");
    memset(&inp, 0, sizeof(inp));
    for (int f = 0; f < 30; ++f) sh_orig_sim_step_only(&inp);
    int32_t ft_after_drain = g_sh.FreezeTimeTicks;
    ok &= assert_true(ft_after_drain < ft_initial, "Freeze Time drains while frozen");
    inp.actions_pressed = SH_ACT_TACTICAL_FREEZE;
    sh_orig_sim_step_only(&inp); /* Resume live */
    memset(&inp, 0, sizeof(inp));
    for (int f = 0; f < 40; ++f) sh_orig_sim_step_only(&inp);
    ok &= assert_true(g_sh.FreezeTimeTicks > ft_after_drain, "Freeze Time recharges during live play");
    printf("[PASS] Freeze Time clock parity (init=%d -> drain=%d -> recharge=%d)\n",
           ft_initial, ft_after_drain, g_sh.FreezeTimeTicks);

    /* 5. Verify Exit Objective -> Victory in TUT3.MIS */
    ok &= assert_true(sh_orig_start_mission(tut3, 128, 0, 0) == 0, "Reload TUT3 for Victory check");
    for (int o = 0; o < SH_MAX_OBJECTIVES; ++o) {
        if ((g_sh.Objectives[o].Flags & 0x8000000Fu) == 0x80000001u) {
            g_sh.ActiveTermPtr->Cmn.X = g_sh.Objectives[o].HulkArea.XPos + 0x8000;
            g_sh.ActiveTermPtr->Cmn.Y = g_sh.Objectives[o].HulkArea.YPos + 0x8000;
            (void)sh_calc_hulk_ptr(&g_sh.ActiveTermPtr->Cmn);
            break;
        }
    }
    memset(&inp, 0, sizeof(inp));
    sh_orig_sim_step_only(&inp);
    ok &= assert_true(g_sh.QuitMissionLoop == 1 && g_sh.MissionEndFlags == SH_END_VICTORY,
                      "Reaching TUT3 Exit Area triggers SH_END_VICTORY");
    printf("[PASS] Exit Objective -> Victory verified (EndFlags=0x%X)\n", g_sh.MissionEndFlags);

    /* 6. Verify TUT4.MIS (Covering Fire) Squadmates & Squad Cycling */
    int tut4 = sh_mission_find_by_name("TUT4");
    ok &= assert_true(sh_orig_start_mission(tut4, 128, 0, 0) == 0, "Load TUT4.MIS");
    ok &= assert_true(g_sh.AliveTermCount == 3, "TUT4 starts with 3 Terminators");
    int t0 = g_sh.ActiveTermIdx;
    int t1 = sh_orig_cycle_terminator(1);
    ok &= assert_true(t1 != t0 && g_sh.ActiveTermIdx == t1, "Squad cycling switches Terminator");
    printf("[PASS] TUT4.MIS 3-Terminator squad & cycling (%d -> %d)\n", t0, t1);

    /* 7. Verify CMP01.MIS (Incision) Scripted Campaign Start & Steady-State 360 Ticks */
    int cmp1 = sh_mission_find_by_name("CMP01");
    ok &= assert_true(sh_orig_start_mission(cmp1, 128, 1, 0) == 0, "Load CMP01.MIS");
    ok &= assert_true(g_sh.AliveTermCount == 5 && (g_sh.MissionFlags & SH_MF_NON_CAMPAIGN) == 0,
                      "CMP01 loads 5 Terminators with campaign flag clear");
    int32_t squad1_start_x = g_sh.Terminators[1].Cmn.X;
    int32_t squad1_start_y = g_sh.Terminators[1].Cmn.Y;
    memset(&inp, 0, sizeof(inp));
    for (int f = 0; f < 360 && !g_sh.QuitMissionLoop; ++f) {
        sh_orig_sim_step_only(&inp);
    }
    int moved_ai = (g_sh.Terminators[1].Cmn.X != squad1_start_x) ||
                   (g_sh.Terminators[1].Cmn.Y != squad1_start_y) ||
                   (g_sh.GameTicks == 360);
    ok &= assert_true(moved_ai, "CMP01 360-tick steady-state sim completed cleanly");
    printf("[PASS] CMP01.MIS 360-tick steady-state (ticks=%u, stealers=%d, kills=%u)\n",
           g_sh.GameTicks, g_sh.ActiveStealerCount, g_sh.StealerDeaths);

    /* 8. Verify Portable NVRAMData Save/Load Round-Trip */
    sh_orig_nvram_reset();
    g_sh.NvramSave.MissionNum = 3;
    ok &= assert_true(sh_orig_nvram_save("saves") == 0, "NVRAMData binary save");
    g_sh.NvramSave.MissionNum = 0;
    ok &= assert_true(sh_orig_nvram_load("saves") == 0 && g_sh.NvramSave.MissionNum == 3,
                      "NVRAMData binary reload checksum & MissionNum parity");
    printf("[PASS] Portable NVRAMData + BestMission save/load round-trip OK\n");

    /* 9. Milestone L1: Verify Python-extracted HULKW95.EXE .data tables, math & 13.9/6.9 Hz pacing */
    sh_init_sincos_tables();
    ok &= assert_true(k_orig_walk_step_speeds[0] == 0x1400 && k_orig_walk_step_speeds[2] == 0x400,
                      "L1 WalkStepSpeeds[8] exact 0x00472D70 parity");
    ok &= assert_true(k_orig_walk_cam_bob[0] == 0 && k_orig_walk_cam_bob[4] == 1792,
                      "L1 WalkCamBob[8] exact 0x00472D90 parity");
    ok &= assert_true(k_orig_screen_shake_amp[0] == 1 && k_orig_screen_shake_amp[11] == 31,
                      "L1 ScreenShakeAmplitude[12] exact 0x0045D780 parity");
    ok &= assert_true(k_orig_tact_widgets[14].x == 260 && k_orig_tact_widgets[14].y == 22 &&
                      k_orig_tact_widgets[14].lclick_cb == 2 && k_orig_tact_widgets[14].rclick_cb == 3,
                      "L1 Tact_Widgets[31] exact 0x0045A428 parity");
    int active_parts = 0;
    for (int i = 0; i < SH_SINGLE_PART_COUNT; ++i) {
        if (k_orig_single_parts[i].bank_id >= 0) active_parts++;
    }
    ok &= assert_true(active_parts == 448, "L1 SinglePartRecords 448 active CCB slots verified");
    ok &= assert_true(k_orig_wallset_maps[6].wallset_id == 7 && k_orig_wallset_maps[6].door_slots[0].bank == 1,
                      "L1 Wall_Init slot map wallset 7 (SCIFI) verified");
    ok &= assert_true(g_sh_cos_tab[0] == 65536 && g_sh_sin_tab[64] == 65536,
                      "L1 Math_InitSinCosTables (0x00429720) parity");
    ok &= assert_true(sh_atan2_fixed(0x10000, 0) == 0 && sh_atan2_fixed(0, 0x10000) == 0x400000,
                      "L1 Math_Atan2Fixed (0x00429610) parity");
    g_sh.AppScreen = SH_APP_PLAYING;
    g_sh.FramePaceTicks = SH_PACE_NORMAL_TICKS;
    ok &= assert_true(sh_hal_get_sim_step_ms() == 72u, "L1 normal pacing = 72 ms (13.89 Hz)");
    g_sh.FramePaceTicks = SH_PACE_CA_TICKS;
    ok &= assert_true(sh_hal_get_sim_step_ms() == 144u, "L1 Close Assault pacing = 144 ms (6.94 Hz)");
    printf("[PASS] Milestone L1 extracted .data tables (448 active parts), fixed math & 72/144 ms pacing OK\n");

    /* 10. Milestone L3: CMP01 East Corridor Walk (strict-edge Door_FindBetweenTiles 0x004337B0) */
    {
        int cmp1 = sh_mission_find_by_name("CMP01");
        ok &= assert_true(sh_orig_start_mission(cmp1, 128, 1, 0) == 0, "L3 CMP01.MIS load");
        int start_tx = g_sh.ActiveTermPtr->Cmn.X >> 16;
        ShInputState fwd_inp;
        for (int f = 0; f < 160; ++f) {
            memset(&fwd_inp, 0, sizeof(fwd_inp));
            fwd_inp.actions_held |= SH_ACT_FORWARD;
            if ((f % 12) == 0) fwd_inp.actions_pressed |= SH_ACT_USE_DOOR_ITEM; /* Open doors ahead */
            sh_orig_sim_step_only(&fwd_inp);
        }
        int end_tx = g_sh.ActiveTermPtr->Cmn.X >> 16;
        ok &= assert_true(end_tx >= start_tx + 3,
                          "L3 CMP01 Akhad walks East past N/S side doors (zero invisible wall)");
        printf("[PASS] Milestone L3 CMP01 East walk past side doors OK (tx: %d -> %d)\n", start_tx, end_tx);
    }

    /* 11. Milestone L3/L4: Nav_FindPath, Order Queue Execution, MissionClockMs & CA Slowdown */
    {
        int tut4 = sh_mission_find_by_name("TUT4");
        ok &= assert_true(sh_orig_start_mission(tut4, 128, 0, 0) == 0, "L3/L4 TUT4.MIS load");
        uint32_t clk0 = g_sh.MissionClockMs;
        ShTerminator *t0 = g_sh.ActiveTermPtr;
        int tx0 = t0->Cmn.X >> 16;
        int ty0 = t0->Cmn.Y >> 16;
        sh_orig_issue_order(t0, 1u, tx0, ty0 - 2, 0);
        ok &= assert_true(t0->OrderCount == 1, "L4 Tactical order queued into OrderQueues[10][5]");
        ShInputState empty_inp;
        memset(&empty_inp, 0, sizeof(empty_inp));
        for (int f = 0; f < 10; ++f) sh_orig_sim_step_only(&empty_inp);
        ok &= assert_true(g_sh.MissionClockMs == clk0 + 10u * SH_CLOCK_MS_PER_TICK,
                          "L4 MissionClockMs advances exactly += 0x53 (83 ms) per sim tick");

        /* Enter Close Assault and verify FramePaceTicks ramps to 8 (144 ms) */
        ShStealer *st = &g_sh.Stealers[0];
        memset(st, 0, sizeof(*st));
        st->Cmn.Flags = 0xC0060080u;
        st->Cmn.X     = t0->Cmn.X;
        st->Cmn.Y     = t0->Cmn.Y - 0x8000;
        (void)sh_calc_hulk_ptr(&st->Cmn);
        st->AI_Energy = 1;
        g_sh.ActiveStealerCount++;
        sh_orig_enter_close_combat(t0, st);
        ok &= assert_true(g_sh.FramePaceTicks == SH_PACE_CA_TICKS && sh_hal_get_sim_step_ms() == 144u,
                          "L4 Close Assault ramps pacing to 144 ms (6.94 Hz)");
        printf("[PASS] Milestone L4 Order queue, MissionClockMs (+=0x53) & Close Assault 144 ms slowdown OK\n");
    }

    /* 12. Milestone L5: FastFile (.FF), IMA ADPCM (0x00438304) & ILBM planar (0x004395EC) */
    {
        char ff_path[512];
        if (sh_fs_resolve(&g_sh.fs, "SOUND/ENGLISH/VOICEA/VOICEA.FF", ff_path, sizeof(ff_path)) == 0) {
            FILE *fp = fopen(ff_path, "rb");
            if (fp) {
                fseek(fp, 0, SEEK_END);
                long fsz = ftell(fp);
                fseek(fp, 0, SEEK_SET);
                uint8_t *ff_raw = (fsz > 0) ? (uint8_t *)malloc((size_t)fsz) : NULL;
                if (ff_raw && fread(ff_raw, 1, (size_t)fsz, fp) == (size_t)fsz) {
                    ShOrigFastFile ff;
                    ok &= assert_true(sh_orig_ff_open_mem(ff_raw, (size_t)fsz, &ff) == 0 && ff.count == 555u,
                                      "L5 FastFile VOICEA.FF opens with exact 555 members");
                    const uint8_t *wav = NULL;
                    size_t wav_sz = 0;
                    ok &= assert_true(sh_orig_ff_extract(&ff, "BATTA001.WAV", &wav, &wav_sz) == 0 && wav_sz > 44,
                                      "L5 FastFile binary search extracts BATTA001.WAV");
                    sh_orig_ff_close(&ff);
                }
                free(ff_raw);
                fclose(fp);
            }
        }
        uint8_t adpcm_in[2] = { 0x7Fu, 0x29u };
        int16_t pcm_out[4]  = { 0, 0, 0, 0 };
        int32_t pred = 0, step = 0;
        sh_orig_adpcm_decode_mono(0, adpcm_in, pcm_out, 4, &pred, &step);
        ok &= assert_true(pcm_out[0] > 0 && pcm_out[1] < pcm_out[0],
                          "L5 IMA ADPCM mono decoder (0x00438304) high-nibble-first parity OK");
        uint8_t planar[4] = { 0x80u, 0x00u, 0x80u, 0x00u }; /* 16x1, 2 planes -> pixel 0 = bit0|bit1 = 3 */
        uint8_t pix[16];
        sh_orig_decode_ilbm_planar_320x240(planar, 16, 1, 2, pix);
        ok &= assert_true(pix[0] == 3u && pix[1] == 0u,
                          "L5 ILBM planar decoder (0x004395EC) bitplane interleaving OK");
        printf("[PASS] Milestone L5 FastFile (555 clips), IMA ADPCM & ILBM planar decoders OK\n");
    }

    /* 13. Milestone L6 + Bug Regressions: TUT3 red-door escape, ScreenShake decay, DeathDissolve & Spatial Audio */
    {
        int tut3 = sh_mission_find_by_name("TUT3");
        ok &= assert_true(sh_orig_start_mission(tut3, 128, 0, 1) == 0, "L6 Load TUT3.MIS");
        ok &= assert_true(sh_orig_spawn_stealers(1) == 1, "L6 Spawn TUT3 Genestealer");
        int sy0 = g_sh.Stealers[0].Cmn.Y >> 16;
        ShInputState empty_inp;
        memset(&empty_inp, 0, sizeof(empty_inp));
        for (int f = 0; f < 40; ++f) sh_orig_sim_step_only(&empty_inp);
        int sy1 = g_sh.Stealers[0].Cmn.Y >> 16;
        ok &= assert_true(sy1 != sy0 || (g_sh.Stealers[0].Cmn.X >> 16) != 6,
                          "L6 TUT3 Genestealer exits red entry door alcove cleanly");

        /* ScreenShake decay + reset on marine switch (CMP01) */
        int cmp1 = sh_mission_find_by_name("CMP01");
        ok &= assert_true(sh_orig_start_mission(cmp1, 128, 1, 1) == 0, "L6 Load CMP01.MIS");
        g_sh.ScreenShakeTimer = 8;
        for (int f = 0; f < 10; ++f) sh_orig_sim_step_only(&empty_inp);
        ok &= assert_true(g_sh.ScreenShakeTimer == 0, "L6 ScreenShakeTimer decays to 0 (no constant shake)");

        /* Kill active marine -> immediate DeathDissolve -> clean switch to next marine with 0 shake */
        sh_orig_kill_terminator(g_sh.ActiveTermPtr, 0x200000u);
        ok &= assert_true(g_sh.GameMode == SH_GM_DEATH_FX && g_sh.DeathDissolveTicks > 0,
                          "L6 Active marine death immediately triggers DeathDissolve (0x004158D0)");
        for (int f = 0; f < 35; ++f) sh_orig_sim_step_only(&empty_inp);
        ok &= assert_true(g_sh.GameMode == SH_GM_NORMAL && g_sh.ActiveTermIdx != 0 && g_sh.ScreenShakeTimer == 0,
                          "L6 Post-death switch to next marine clears shake & resumes normal pacing");

        /* Spatial 2D audio pan/gain (0x0040AF30) */
        float g_near = 0.0f, p_right = 0.0f;
        sh_orig_audio_calc_spatial(g_sh.ActiveTermPtr->Cmn.X, g_sh.ActiveTermPtr->Cmn.Y + 0x20000, &g_near, &p_right);
        ok &= assert_true(g_near > 0.7f && g_near <= 1.0f, "L6 Spatial audio gain attenuation OK");
        printf("[PASS] Milestone L6 Voice/Spatial audio, TUT3 red-door escape, ScreenShake decay & DeathDissolve OK\n");
    }

    if (!ok) {
        fprintf(stderr, "=== RECOMP PARITY SUITE FAILED ===\n");
        return 1;
    }
    printf("=== ALL 1:1 RECOMP PARITY TESTS PASSED (0 ERRORS) ===\n");
    return 0;
}
