/*
 * sh_hal_bridge.h – DirectDraw / DirectSound / WinMM / File I/O HAL Bridge for HULKW95.EXE.
 *
 * Replaces HULKW95.EXE's Win95 OS calls (`0x00404540`, `0x004045C0`, `0x00419900`, `0x00429780`,
 * `0x00429940`, `0x00416760`) with native Windows 11 SDL2/OpenGL/Audio/FS shims.
 */

#ifndef SH_HAL_BRIDGE_H
#define SH_HAL_BRIDGE_H

#include "recomp/sh_globals.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Shared asset lifecycle (CCB/CEL/LBM/LUT/FRM/FF/HUF) */
int  sh_hal_load_shared_assets(void);
void sh_hal_unload_shared_assets(void);

/* 1:1 lift of Wall_Init (0x00427800 + 16-case switch 0x0042867C) */
int  sh_hal_wall_init(uint32_t wallset_id);
void sh_hal_wall_unload(void);

/* Audio shims (HULKFX.FRM, FRONTFX.FRM, MUSIC.FF, VOICEA..E.FF, CAMPAIGN.FF) */
void sh_hal_play_sfx(int sfx_index, float volume, float pan);
void sh_hal_play_front_sfx(int sfx_index);
void sh_hal_play_music_track(int track_1based);
void sh_hal_play_voice_wav(int voice_bank, const char *wav_name);
void sh_hal_play_campaign_wav(const char *wav_name);
void sh_hal_stop_music(void);

/* TGV video playback shim (0x00408B70) */
int  sh_hal_tgv_start(const char *rel_path, ShAppScreen next_screen);
void sh_hal_tgv_stop(void);
int  sh_hal_tgv_step(void); /* Returns 1 while playing, 0 when finished */

/* Framebuffer presentation (replaces DDraw Lock/Unlock/Flip 0x00404540/0x004045C0) */
void sh_hal_set_palette(const ShPalette256 *pal);
void sh_hal_clear_fb(uint8_t color_idx);
void sh_hal_present(void);

/* Exact HULKW95.EXE frame pacing & timer HAL (0x004166B0, 0x00416760) */
uint32_t sh_hal_get_tick_ms(void);
uint32_t sh_hal_get_sim_step_ms(void); /* DAT_0045D6D0 * 18 ms (72 ms normal / 144 ms Close Assault) */
void     sh_hal_wait_frame_pacing(int target_ticks);

/* Portable saves/ binary I/O replacing Win95 Registry (0x004053D0..0x00405470) */
int  sh_hal_reg_read_binary(const char *key_name, void *out_buf, size_t buf_size, size_t *out_read);
int  sh_hal_reg_write_binary(const char *key_name, const void *data, size_t data_size);
int  sh_hal_reg_delete_value(const char *key_name);

/* Input translation (maps ShInputState -> HULKW95.EXE DAT_004734b8 / DAT_0049d400) */
uint32_t sh_hal_translate_input(const ShInputState *inp);

/* HULKW95.EXE input bit constants (verified in 0x004202A0, 0x00423510, 0x00415FE0) */
#define SH_INP_FIRE_RIGHT   0x00000001u /* Right weapon / Close Combat right strike */
#define SH_INP_FIRE_LEFT    0x00000002u /* Left weapon / Close Combat left parry/strike */
#define SH_INP_USE          0x00000004u /* Open/Close door, Pick Up/Drop object */
#define SH_INP_UP           0x00000008u /* Forward / Menu Up */
#define SH_INP_DOWN         0x00000010u /* Backward / Menu Down */
#define SH_INP_LEFT         0x00000020u /* Turn Left / Menu Left */
#define SH_INP_RIGHT        0x00000040u /* Turn Right / Menu Right */
#define SH_INP_SHIFT_MOD    0x00000080u /* Shift / Fine Aim / Burst modifier */
#define SH_INP_ALT_MOD      0x00000100u /* Alt / Secondary modifier */
#define SH_INP_ESC          0x00000200u /* Escape / Quit menu */
#define SH_INP_CONFIRM      0x00000400u /* Enter / Confirm */
#define SH_INP_TAC_FREEZE   0x00000800u /* Tactical Operations (Freeze Time) */
#define SH_INP_TAC_LIVE     0x00001000u /* Tactical Operations (Live) */
#define SH_INP_CYCLE_TERM   0x00002000u /* Cycle Terminator ('C') */

#ifdef __cplusplus
}
#endif

#endif /* SH_HAL_BRIDGE_H */
