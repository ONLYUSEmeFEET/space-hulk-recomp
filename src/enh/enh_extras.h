/*
 * enh_extras.h - Phase 5 cross-port & custom mission loader (Enhanced build only).
 *
 * Discovers the hidden retail PC mission `DEMO.MIS` plus any validated 74,796-byte
 * PC-format `.mis` files in `user\extras\missions\` (e.g., 3DO cut/alternate maps
 * imported via `tools/import_crossport.py` or community custom missions).
 */
#ifndef SH_ENH_EXTRAS_H
#define SH_ENH_EXTRAS_H

#include <stdint.h>

#define ENH_EXTRAS_MAX_MISSIONS 64
#define ENH_MIS_FILE_SIZE       0x1242Cu /* 74,796 bytes */

typedef struct EnhExtraMission {
    char    title[48];
    char    filename[32];
    char    path[260];
    uint8_t sha256[32];
    int     is_builtin_demo;
} EnhExtraMission;

typedef struct EnhExtrasState {
    EnhExtraMission missions[ENH_EXTRAS_MAX_MISSIONS];
    int             mission_count;

    /* Active mission override path (empty = normal retail mission loading). */
    char            override_mis_path[260];
    char            active_title[48];

    /* Set to 1 when the user clicks Launch in the F10 Extras tab. */
    volatile int    launch_requested;
} EnhExtrasState;

extern EnhExtrasState g_enh_extras;

/* Scan `HULKDATA\Missions\DEMO.MIS` and `<user_dir>\extras\missions\*.mis`. */
void enh_extras_scan(const char *game_root, const char *user_dir);

/* Resolve and arm a CLI `--extra-mission <arg>` override. Returns 0 on success. */
int  enh_extras_set_cli_override(const char *arg, const char *game_root, const char *user_dir);

/* Request launching mission `index` from the F10 overlay (works from Hall Menu or in-game). */
int  enh_extras_request_launch(int index);

/* Clear any active override path (called when returning to the Hall Menu normally). */
void enh_extras_clear_override(void);

/* Returns 1 if an override `.mis` path is currently armed. */
int  enh_extras_has_override(void);

/* Load the armed override `.mis` directly into `dst` (74,796 bytes).
 * Returns 1 if loaded, 0 if no override is active, -1 on I/O or size error. */
int  enh_extras_load_override(void *dst);

#endif /* SH_ENH_EXTRAS_H */
