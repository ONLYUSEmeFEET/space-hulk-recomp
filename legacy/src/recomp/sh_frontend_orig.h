/*
 * sh_frontend_orig.h – 1:1 C99 Lift of HULKW95.EXE MainGame, MissionFrameLoop & Frontend UI (R5).
 *
 * Covers:
 *   - MainGame          (0x0040ECE0)
 *   - Antechamber       (0x0040FC90)
 *   - Library / Vigil   (0x0040F140 / 0x0040F190)
 *   - MissionFrameLoop  (0x0042A830 / 0x00414E20 / 0x00415160)
 *   - Debrief & NVRAM   (0x00417FB0 / 0x0041A750)
 */

#ifndef SH_FRONTEND_ORIG_H
#define SH_FRONTEND_ORIG_H

#include "recomp/sh_globals.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Initialize frontend & load portable NVRAMData save */
void sh_orig_frontend_init(void);

/* Portable NVRAMData + BestMission save/load (`saves/campaign_nvram.bin`) */
int  sh_orig_nvram_save(const char *saves_dir);
int  sh_orig_nvram_load(const char *saves_dir);
void sh_orig_nvram_reset(void);

/* Single headless simulation step of CoreSimAndRender (0x00414E20, no rendering) */
void sh_orig_sim_step_only(const ShInputState *inp);

/* Top-level per-tick application update & software render (MainGame 0x0040ECE0 / 0x0042A830) */
void sh_orig_app_tick(const ShInputState *inp, const char *cfg_path);
void sh_orig_app_render(void);

#ifdef __cplusplus
}
#endif

#endif /* SH_FRONTEND_ORIG_H */
