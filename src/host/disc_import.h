#ifndef SH_DISC_IMPORT_H
#define SH_DISC_IMPORT_H

#include <stddef.h>

typedef enum ShDiscKind {
    SH_DISC_UNKNOWN = 0,
    SH_DISC_PC_ISO9660,
    SH_DISC_3DO_OPERAFS
} ShDiscKind;

typedef void (*sh_disc_progress_fn)(int done, int total, const char *status, void *ctx);

/* If path ends in .cue, resolves the companion .bin/.iso path into out_path.
 * Otherwise copies path into out_path. Returns 0 on success. */
int sh_disc_resolve_cue(const char *path, char *out_path, size_t out_sz);

/* Detect whether a file is a PC ISO-9660 disc image or a 3DO OperaFS disc image. */
ShDiscKind sh_disc_detect(const char *image_path);

/* Extract HULKDATA/ from a 1996 PC ISO-9660 (.iso/.bin/.cue) into <out_root>/HULKDATA/.
 * Returns 0 on success, -1 on error (with human-readable err_buf filled). */
int sh_disc_extract_pc_hulkdata(const char *image_path, const char *out_root,
                                sh_disc_progress_fn progress, void *ctx,
                                char *err_buf, size_t err_sz);

/* Import curated 3DO cut missions (and optional dev maps) + 3DO Japan SDX2 voice FastFiles
 * from a 3DO US or Japan (.iso/.bin/.cue) into <extras_dir>/{missions,voice_jp}.
 * pc_root is optional (used to fill PC-only voice lines with English fallback).
 * Returns 0 on success, -1 on error. */
int sh_disc_import_3do(const char *image_path, const char *extras_dir,
                       const char *pc_root, int include_dev_maps,
                       int *out_maps_imported, int *out_jp_clips_imported,
                       sh_disc_progress_fn progress, void *ctx,
                       char *err_buf, size_t err_sz);

/* Lightweight native Win32 progress window helpers for interactive extraction. */
typedef struct ShProgressWin ShProgressWin;
ShProgressWin *sh_progress_open(const char *title, const char *initial_text);
void           sh_progress_update(ShProgressWin *pw, int done, int total, const char *status);
void           sh_progress_close(ShProgressWin *pw);

#endif
