#ifndef SH_FS_HULKDATA_H
#define SH_FS_HULKDATA_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SH_FS_MAX_ROOTS 16

typedef struct ShFileSystem {
    char   roots[SH_FS_MAX_ROOTS][512]; /* Searched in order (packs/ overlays first, then data/HULKDATA) */
    size_t root_count;
} ShFileSystem;

void sh_fs_init(ShFileSystem *fs);
int  sh_fs_add_root(ShFileSystem *fs, const char *root_dir);

/* Resolve a relative HULKDATA path (e.g., "ART/BANNER.LBM" or "MISSIONS/TUT1.MIS")
 * case-insensitively across configured overlay roots. Returns 0 if found. */
int  sh_fs_resolve(const ShFileSystem *fs, const char *rel_path, char *out_path, size_t out_cap);

#ifdef __cplusplus
}
#endif

#endif /* SH_FS_HULKDATA_H */
