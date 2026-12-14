#ifndef SH_HOST_GAMEPAD_H
#define SH_HOST_GAMEPAD_H

#include "host/host_config.h"
#include <stdint.h>

/* Initialize SDL2 GameController subsystem (no-op in deterministic/replay mode). */
void host_gamepad_init(void);

/* Close active controller on shutdown. */
void host_gamepad_shutdown(void);

/* Non-zero if an SDL2 GameController is currently connected and active. */
int host_gamepad_is_active(void);

/* Poll active controller, update Right Stick virtual mouse cursor if enabled,
 * and return the 11-bit retail Space Hulk digital input mask. Returns 0 in
 * deterministic/replay mode or when disabled. */
uint32_t host_gamepad_poll_bits(void);

/* Snapshot currently held buttons before starting live gamepad rebind capture. */
void host_gamepad_begin_capture(void);

/* Returns a newly pressed gamepad button/trigger (edge-detected for F10 live rebinding), or GP_NONE. */
HostGpButton host_gamepad_poll_any_button(void);

#endif /* SH_HOST_GAMEPAD_H */
