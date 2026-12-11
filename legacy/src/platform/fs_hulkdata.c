/*
 * fs_hulkdata.c – Portable case-insensitive HULKDATA & optional packs/ overlay resolver.
 *                 Eliminates all legacy Win95 CD-ROM drive checks and registry path lookups.
 */

#include "fs_hulkdata.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdio.h>
#include <string.h>

void sh_fs_init(ShFileSystem *fs) {
    if (!fs) return;
    memset(fs, 0, sizeof(*fs));
}

int sh_fs_add_root(ShFileSystem *fs, const char *root_dir) {
    if (!fs || !root_dir || !*root_dir || fs->root_count >= SH_FS_MAX_ROOTS) {
        return -1;
    }
    int n = snprintf(fs->roots[fs->root_count], sizeof(fs->roots[0]), "%s", root_dir);
    if (n < 0 || (size_t)n >= sizeof(fs->roots[0])) {
        return -2;
    }
    /* Strip trailing slashes (never leave empty string) */
    size_t len = (size_t)n;
    while (len > 1 && (fs->roots[fs->root_count][len - 1] == '/' ||
                       fs->roots[fs->root_count][len - 1] == '\\')) {
        fs->roots[fs->root_count][--len] = '\0';
    }
    fs->root_count++;
    return 0;
}

int sh_fs_resolve(const ShFileSystem *fs, const char *rel_path, char *out_path, size_t out_cap) {
    if (!fs || !rel_path || !out_path || out_cap == 0) return -1;
    /* Reject drive letters and parent-directory traversal */
    if (strchr(rel_path, ':') != NULL || strstr(rel_path, "..") != NULL) {
        return -3;
    }

    char clean[512];
    size_t j = 0;
    for (size_t i = 0; rel_path[i]; ++i) {
        if (j + 1 >= sizeof(clean)) return -4;
        char c = rel_path[i];
        if (c == '/') c = '\\';
        if (j == 0 && c == '\\') continue;
        clean[j++] = c;
    }
    clean[j] = '\0';

    const char *sub = clean;
    if (_strnicmp(sub, "HULKDATA\\", 9) == 0) {
        sub += 9;
    }

    for (size_t i = 0; i < fs->root_count; ++i) {
        char cand[1024];
        int n = snprintf(cand, sizeof(cand), "%s\\%s", fs->roots[i], sub);
        if (n < 0 || (size_t)n >= sizeof(cand)) continue;
        DWORD attr = GetFileAttributesA(cand);
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            int wn = snprintf(out_path, out_cap, "%s", cand);
            if (wn < 0 || (size_t)wn >= out_cap) return -5;
            return 0;
        }
    }
    return -2;
}
