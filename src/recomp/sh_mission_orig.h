/*
 * sh_mission_orig.h – 1:1 C99 Lift of HULKW95.EXE Mission Loader & Initialization
 *
 * Covers:
 *   - LoadMission            (0x004154C0)
 *   - ScaleMissionDifficulty (0x00415610)
 *   - InitWeaponMasks        (0x00414CC0)
 *   - InitDoors              (0x00432DB0)
 *   - InitStealersOnGrid     (0x00432610)
 *   - InitTerminators        (0x0041F7C0 / 0x0041F9A0)
 *   - UpdateGridOccupancy    (0x0041C580)
 *   - StartMission           (0x00414930)
 */

#ifndef SH_MISSION_ORIG_H
#define SH_MISSION_ORIG_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 1:1 lift of LoadMission (0x004154C0) */
int sh_orig_load_mission(const char *mission_stem);

/* 1:1 lift of ScaleMissionDifficulty (0x00415610) */
void sh_orig_scale_mission_difficulty(int32_t diff);

/* 1:1 lift of InitWeaponMasks (0x00414CC0) */
uint32_t sh_orig_init_weapon_masks(void);

/* 1:1 lift of InitDoors (0x00432DB0) */
void sh_orig_init_doors(void);

/* 1:1 lift of InitStealersOnGrid (0x00432610) */
void sh_orig_init_stealers_on_grid(void);

/* 1:1 lift of InitTerminators (0x0041F7C0 + 0x0041F9A0) */
void sh_orig_init_terminators(void);

/* 1:1 lift of UpdateGridOccupancy (0x0041C580) + LOS casting (0x0041CC50) */
void sh_orig_update_grid_occupancy(void);

/* 1:1 lift of StartMission (0x00414930) – load_gfx=0 allows headless sim tests */
int sh_orig_start_mission(int mission_idx, int difficulty, int is_campaign, int load_gfx);

/* Lightweight preview loader for the Library / The Vigil scanner */
int sh_orig_load_mission_preview(int mission_idx);

#ifdef __cplusplus
}
#endif

#endif /* SH_MISSION_ORIG_H */
