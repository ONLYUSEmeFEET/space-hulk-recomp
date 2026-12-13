/*
 * enh_interp.h - Phase 4 M2: 60/120+ FPS Camera & Tactical Cursor Interpolation.
 *
 * Interpolates the player's first-person camera (position, yaw, pitch, head-bob)
 * and tactical map cursor across the ~72 ms (13.9 Hz) retail simulation pacing
 * window at monitor refresh / configured fps_cap. Never mutates simulation state,
 * RNG, or packet timing – 100% vanilla multiplayer lockstep compatible and
 * completely bypassed in Authentic / deterministic / replay modes.
 */
#ifndef SH_ENH_INTERP_H
#define SH_ENH_INTERP_H

#include <stdint.h>

/* Reset interpolation history (on mission start, shutdown, or 2D mode). */
void enh_interp_reset(void);

/* Record the exact camera pose used to capture the current EnhScene geometry
 * (called inside Draw_Hulk at 0x0042B430). */
void enh_interp_record_scene_cam(const uint32_t *cam, int tidx);

/* Reset the active GL camera delta matrix to identity (for sim-tick presents). */
void enh_interp_set_identity(void);

/* Copy the active column-major 4x4 camera delta matrix for gl_world_render_frame. */
void enh_interp_get_mat4(float out_m16[16]);

/* Current sub-frame interpolation fraction in [0..1] (0.0 on sim-tick presents). */
float enh_interp_get_alpha(void);

/* Rotate a world-space displacement vector into the recorded EnhScene camera space. */
void enh_interp_world_delta_to_scene(const float d_world[3], float out_scene[3]);

/* Compute camera delta from the recorded EnhScene pose (C_{N-1}) toward live
 * target_cam (C_N) at fraction alpha in [0..1]. Returns 1 if non-trivial motion
 * was computed, 0 if static or snapped (Terminator switch / teleport / large turn). */
int enh_interp_update_alpha(const uint32_t *target_cam, int target_tidx, float alpha);

/* Run the high-refresh sub-frame presentation loop inside Hal_WaitFramePacing
 * (0x004166B0) from start_ms until target_ms. */
void enh_interp_wait_loop(uint32_t start_ms, uint32_t target_ms,
                          void (*pump_msgs_fn)(void),
                          void (*update_cursor_fn)(void),
                          uint32_t (*get_time_ms_fn)(void));

/* Record one presented frame for live FPS telemetry (called by gl_present). */
void enh_interp_note_present(void);

/* Live smoothed presentation FPS (for diagnostics & M5 overlay). */
float enh_interp_get_fps(void);

/* Total interpolated sub-frames presented since startup (for test telemetry). */
uint64_t enh_interp_get_subframe_count(void);

#endif /* SH_ENH_INTERP_H */
