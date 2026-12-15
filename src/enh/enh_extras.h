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
#include "mission/mis_gen.h"

#define ENH_EXTRAS_MAX_MISSIONS 256
#define ENH_MIS_FILE_SIZE       0x1242Cu /* 74,796 bytes */

typedef struct EnhExtraMission {
    char     title[48];
    char     filename[32];
    char     path[260];
    uint8_t  sha256[32];
    uint64_t mtime;
    int      is_builtin_demo;
    int      is_random_gen;
} EnhExtraMission;

typedef struct EnhExtrasState {
    EnhExtraMission missions[ENH_EXTRAS_MAX_MISSIONS];
    int             mission_count;

    char            game_root[260];
    char            user_dir[260];
    int             mp_cache_dir_set;

    /* Active mission override path (empty = normal retail mission loading). */
    char            override_mis_path[260];
    char            active_title[48];

    /* Set to 1 when the user clicks Launch in the F10 Extras tab. */
    volatile int    launch_requested;

    /* Optional 3DO Japan voice-over pack (<user_dir>\extras\voice_jp\VOICE*.FF). */
    char            voice_jp_dir[260];
    int             has_voice_jp;
    volatile int    voice_reload_requested;
} EnhExtrasState;

extern EnhExtrasState g_enh_extras;

/* Scan `HULKDATA\Missions\DEMO.MIS` and `<user_dir>\extras\missions\*.mis`. */
void enh_extras_scan(const char *game_root, const char *user_dir);

/* Fast rescan using stored game_root/user_dir (zero SHA-256 hitch). */
void enh_extras_rescan(void);

/* Generate a guaranteed-completable random mission, save to user\extras\missions\,
 * and either launch immediately (SP) or arm for MP Host Lobby (MP).
 * Returns 1 if immediate SP launch was requested, 0 if armed/handled, -1 on error. */
int  enh_extras_generate_random(const MisGenParams *params, char *status_out, size_t status_sz);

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

/* Redirect VOICEA..E.FF / CAMPAIGN.FF to `user\extras\voice_jp\` when JP voice is active.
 * Returns 1 if `out_buf` was populated with a redirected existing path, else 0. */
int  enh_extras_redirect_voice_ff(const char *orig_path, char *out_buf, size_t out_sz);

/* Request live voice bank reload on the guest thread after toggling EN/JP in F10. */
void enh_extras_request_voice_reload(void);

/* Execute pending voice bank reload safely on the guest thread (no-op if not pending). */
void enh_extras_poll_voice_reload(void);

#endif /* SH_ENH_EXTRAS_H */
