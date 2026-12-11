/*
 * sh_stealer_ai_orig.h – 1:1 C99 Lift of HULKW95.EXE Genestealer / Blip Spawning & AI (R3).
 *
 * Covers:
 *   - Handle_EntryPoints_And_Stealers (0x00410600)
 *   - SpawnStealers                   (0x00410740)
 *   - Handle_All_Stealers             (0x00411180)
 *   - Handle_Single_Stealer           (0x00411200)
 */

#ifndef SH_STEALER_AI_ORIG_H
#define SH_STEALER_AI_ORIG_H

#include "recomp/sh_globals.h"

#ifdef __cplusplus
extern "C" {
#endif

int  sh_orig_spawn_stealers(int count);
void sh_orig_handle_stealers_and_spawns(void);

#ifdef __cplusplus
}
#endif

#endif /* SH_STEALER_AI_ORIG_H */
