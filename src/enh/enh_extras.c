/*
 * enh_extras.c - Phase 5 cross-port & custom mission discovery and loader.
 */
#include "enh/enh_extras.h"
#include "enh/enh_config.h"
#include "host/ab_verify.h"
#include "host/dplay_shim.h"
#include "host/host_config.h"
#include "host/hostlog.h"

#include <windows.h>
#include "host/sha256_pure.h"
#include <ctype.h>
#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

EnhExtrasState g_enh_extras;

typedef struct KnownExtraTitle {
    const char *stem;
    const char *title;
} KnownExtraTitle;

static const KnownExtraTitle k_known_titles[] = {
    { "demo",      "PC HIDDEN: DEMO MISSION" },
    { "cmp02a",    "3DO CUT: CAMPAIGN 02 ALT" },
    { "cmp04a",    "3DO CUT: CAMPAIGN 04 ALT" },
    { "cmp04good", "3DO CUT: CAMPAIGN 04 GOOD" },
    { "cmp08a",    "3DO CUT: CAMPAIGN 08 ALT" },
    { "cmp09a",    "3DO CUT: CAMPAIGN 09 ALT" },
    { "cmp10a",    "3DO CUT: CAMPAIGN 10 ALT" },
    { "nicktest",  "3DO CUT: NICK'S TEST MAP" },
    { "objtest",   "3DO CUT: OBJECTIVE TEST" },
};

static int compute_sha256_and_check_size(const char *path, uint8_t out_hash[32]) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return -1;
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return -1;
    }
    long sz = ftell(fp);
    if (sz != (long)ENH_MIS_FILE_SIZE) {
        fclose(fp);
        return -1;
    }
    fseek(fp, 0, SEEK_SET);

    sh_sha256_ctx ctx;
    sh_sha256_init(&ctx);
    uint8_t buf[16384];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) {
        sh_sha256_update(&ctx, buf, n);
    }
    fclose(fp);
    sh_sha256_final(&ctx, out_hash);
    return 0;
}

static int check_mis_size_fast(const char *path, uint64_t *out_mtime) {
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fad)) return -1;
    if (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return -1;
    if (fad.nFileSizeHigh != 0u || fad.nFileSizeLow != ENH_MIS_FILE_SIZE) return -1;
    if (out_mtime) {
        *out_mtime = ((uint64_t)fad.ftLastWriteTime.dwHighDateTime << 32) |
                     (uint64_t)fad.ftLastWriteTime.dwLowDateTime;
    }
    return 0;
}

static void format_mission_title(const char *filename, char *out, size_t out_sz, int *out_is_rand) {
    if (out_is_rand) *out_is_rand = 0;
    if (mis_gen_format_title_from_filename(filename, out, out_sz)) {
        if (out_is_rand) *out_is_rand = 1;
        return;
    }
    char stem[64];
    snprintf(stem, sizeof(stem), "%s", filename);
    char *dot = strrchr(stem, '.');
    if (dot) *dot = '\0';

    for (size_t i = 0; i < sizeof(k_known_titles) / sizeof(k_known_titles[0]); ++i) {
        if (_stricmp(stem, k_known_titles[i].stem) == 0) {
            snprintf(out, out_sz, "%s", k_known_titles[i].title);
            return;
        }
    }

    char upper[40];
    size_t k = 0;
    for (; stem[k] && k + 1 < sizeof(upper); ++k) {
        upper[k] = (char)toupper((unsigned char)stem[k]);
    }
    upper[k] = '\0';
    snprintf(out, out_sz, "CUSTOM: %s", upper);
}

static void try_add_mission(const char *full_path, const char *filename, int is_demo) {
    if (g_enh_extras.mission_count >= ENH_EXTRAS_MAX_MISSIONS) return;
    uint64_t mtime = 0;
    if (check_mis_size_fast(full_path, &mtime) != 0) return;

    EnhExtraMission *m = &g_enh_extras.missions[g_enh_extras.mission_count++];
    memset(m, 0, sizeof(*m));
    snprintf(m->path, sizeof(m->path), "%s", full_path);
    snprintf(m->filename, sizeof(m->filename), "%s", filename);
    format_mission_title(filename, m->title, sizeof(m->title), &m->is_random_gen);
    m->mtime = mtime;
    m->is_builtin_demo = is_demo;
}

static int cmp_extra_missions(const void *a, const void *b) {
    const EnhExtraMission *ma = (const EnhExtraMission *)a;
    const EnhExtraMission *mb = (const EnhExtraMission *)b;
    /* Keep builtin DEMO first, then curated/custom maps, then random maps newest-first */
    int ga = ma->is_builtin_demo ? 0 : (ma->is_random_gen ? 2 : 1);
    int gb = mb->is_builtin_demo ? 0 : (mb->is_random_gen ? 2 : 1);
    if (ga != gb) return ga - gb;
    if (ga == 2) {
        if (ma->mtime > mb->mtime) return -1;
        if (ma->mtime < mb->mtime) return 1;
    }
    return _stricmp(ma->filename, mb->filename);
}

void enh_extras_scan(const char *game_root, const char *user_dir) {
    g_enh_extras.mission_count = 0;
    if (game_root && game_root[0]) {
        snprintf(g_enh_extras.game_root, sizeof(g_enh_extras.game_root), "%s", game_root);
    }
    if (user_dir && user_dir[0]) {
        snprintf(g_enh_extras.user_dir, sizeof(g_enh_extras.user_dir), "%s", user_dir);
    }

    if (g_enh_extras.game_root[0]) {
        char demo_path[MAX_PATH];
        snprintf(demo_path, sizeof(demo_path), "%s\\HULKDATA\\Missions\\DEMO.MIS", g_enh_extras.game_root);
        try_add_mission(demo_path, "DEMO.MIS", 1);
    }

    if (g_enh_extras.user_dir[0]) {
        char pattern[MAX_PATH];
        snprintf(pattern, sizeof(pattern), "%s\\extras\\missions\\*.mis", g_enh_extras.user_dir);
        WIN32_FIND_DATAA fd;
        HANDLE hf = FindFirstFileA(pattern, &fd);
        if (hf != INVALID_HANDLE_VALUE) {
            do {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                char full[MAX_PATH];
                snprintf(full, sizeof(full), "%s\\extras\\missions\\%s", g_enh_extras.user_dir, fd.cFileName);
                try_add_mission(full, fd.cFileName, 0);
            } while (FindNextFileA(hf, &fd));
            FindClose(hf);
        }

        snprintf(g_enh_extras.voice_jp_dir, sizeof(g_enh_extras.voice_jp_dir),
                 "%s\\extras\\voice_jp", g_enh_extras.user_dir);
        char probe[MAX_PATH];
        snprintf(probe, sizeof(probe), "%s\\VOICEA.FF", g_enh_extras.voice_jp_dir);
        DWORD attr = GetFileAttributesA(probe);
        g_enh_extras.has_voice_jp = (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) ? 1 : 0;

        if (!g_enh_extras.mp_cache_dir_set) {
            char cache_dir[MAX_PATH];
            snprintf(cache_dir, sizeof(cache_dir), "%s\\extras\\missions\\mp_cache", g_enh_extras.user_dir);
            dplay_set_mp_cache_dir(cache_dir);
            g_enh_extras.mp_cache_dir_set = 1;
        }
    }

    if (g_enh_extras.mission_count > 1) {
        qsort(g_enh_extras.missions, (size_t)g_enh_extras.mission_count,
              sizeof(EnhExtraMission), cmp_extra_missions);
    }

    hl_log("enh_extras: discovered %d extra mission(s), jp_voice=%d",
           g_enh_extras.mission_count, g_enh_extras.has_voice_jp);
}

void enh_extras_rescan(void) {
    enh_extras_scan(g_enh_extras.game_root, g_enh_extras.user_dir);
}

static void extras_ensure_dir(const char *dir) {
    char tmp[MAX_PATH];
    snprintf(tmp, sizeof(tmp), "%s", dir);
    for (char *p = tmp + 1; *p; ++p) {
        if (*p == '\\' || *p == '/') {
            if (p > tmp && p[-1] == ':') continue;
            char c = *p; *p = '\0';
            CreateDirectoryA(tmp, NULL);
            *p = c;
        }
    }
    CreateDirectoryA(tmp, NULL);
}

int enh_extras_generate_random(const MisGenParams *params, char *status_out, size_t status_sz) {
    if (!sh_enh_enabled()) {
        if (status_out && status_sz) snprintf(status_out, status_sz, "LOCKED (F8: ENHANCED)");
        return -1;
    }
    ShdpNetSnapshot ns;
    dplay_get_net_snapshot(&ns);
    if (ns.active) {
        if (status_out && status_sz) {
            snprintf(status_out, status_sz, ns.is_host ? "EXIT TO HALL TO ROLL MP" : "HOST ONLY");
        }
        return -1;
    }

    ShMisDoc *doc = (ShMisDoc *)calloc(1, sizeof(ShMisDoc));
    if (!doc) return -1;

    MisGenResult res;
    if (mis_gen_generate(params, doc, &res) != 0) {
        free(doc);
        if (status_out && status_sz) snprintf(status_out, status_sz, "GENERATION FAILED");
        return -1;
    }

    char mdir[MAX_PATH], full[MAX_PATH], err[128] = "";
    snprintf(mdir, sizeof(mdir), "%s\\extras\\missions",
             g_enh_extras.user_dir[0] ? g_enh_extras.user_dir : "user");
    extras_ensure_dir(mdir);
    snprintf(full, sizeof(full), "%s\\%s", mdir, res.filename);

    if (mis_save_file(full, doc, err, sizeof(err)) != 0) {
        free(doc);
        if (status_out && status_sz) snprintf(status_out, status_sz, "SAVE FAILED");
        return -1;
    }
    free(doc);

    enh_extras_rescan();
    snprintf(g_enh_extras.override_mis_path, sizeof(g_enh_extras.override_mis_path), "%s", full);
    snprintf(g_enh_extras.active_title, sizeof(g_enh_extras.active_title), "%s", res.title);

    if (g_cfg.net_enabled) {
        /* MP Host Prep: arm without forcing SP so starting MP Host Lobby streams via SHDP v2 */
        if (status_out && status_sz) snprintf(status_out, status_sz, "ARMED FOR MP HOST");
        hl_log("enh_extras: random mission armed for MP host -> %s (%s)", full, res.title);
        return 0;
    }

    g_enh_extras.launch_requested = 1;
    if (status_out && status_sz) snprintf(status_out, status_sz, "%s", res.title);
    hl_log("enh_extras: random mission launch -> %s (%s)", full, res.title);
    return 1;
}

int enh_extras_set_cli_override(const char *arg, const char *game_root, const char *user_dir) {
    if (!arg || !arg[0]) return -1;

    char candidates[5][MAX_PATH];
    int n = 0;
    if (GetFullPathNameA(arg, MAX_PATH, candidates[n], NULL)) ++n;
    if (user_dir && user_dir[0]) {
        snprintf(candidates[n++], MAX_PATH, "%s\\extras\\missions\\%s", user_dir, arg);
        snprintf(candidates[n++], MAX_PATH, "%s\\extras\\missions\\%s.mis", user_dir, arg);
    }
    if (game_root && game_root[0]) {
        snprintf(candidates[n++], MAX_PATH, "%s\\HULKDATA\\Missions\\%s", game_root, arg);
        snprintf(candidates[n++], MAX_PATH, "%s\\HULKDATA\\Missions\\%s.mis", game_root, arg);
    }

    uint8_t hash[32];
    for (int i = 0; i < n; ++i) {
        if (compute_sha256_and_check_size(candidates[i], hash) == 0) {
            snprintf(g_enh_extras.override_mis_path, sizeof(g_enh_extras.override_mis_path),
                     "%s", candidates[i]);
            const char *base = strrchr(candidates[i], '\\');
            base = base ? base + 1 : candidates[i];
            format_mission_title(base, g_enh_extras.active_title, sizeof(g_enh_extras.active_title), NULL);
            hl_log("enh_extras: CLI override armed -> %s (%s)",
                   g_enh_extras.override_mis_path, g_enh_extras.active_title);
            return 0;
        }
    }

    hl_log("enh_extras: ERROR could not resolve valid 74796-byte .mis for '%s'", arg);
    return -1;
}

int enh_extras_request_launch(int index) {
    if (index < 0 || index >= g_enh_extras.mission_count) return -1;
    const EnhExtraMission *m = &g_enh_extras.missions[index];
    snprintf(g_enh_extras.override_mis_path, sizeof(g_enh_extras.override_mis_path), "%s", m->path);
    snprintf(g_enh_extras.active_title, sizeof(g_enh_extras.active_title), "%s", m->title);
    g_enh_extras.launch_requested = 1;
    hl_log("enh_extras: launch requested -> [%d] %s (%s)", index, m->title, m->path);
    return 0;
}

void enh_extras_clear_override(void) {
    g_enh_extras.override_mis_path[0] = '\0';
    g_enh_extras.active_title[0] = '\0';
}

int enh_extras_has_override(void) {
    if (g_enh_extras.override_mis_path[0] != '\0') return 1;
    char synced[MAX_PATH];
    if (dplay_client_get_synced_mission(synced, sizeof(synced))) return 1;
    return 0;
}

int enh_extras_load_override(void *dst) {
    if (!dst) return 0;
    char path_to_load[MAX_PATH];
    path_to_load[0] = '\0';
    int from_mp_sync = 0;
    if (dplay_client_get_synced_mission(path_to_load, sizeof(path_to_load))) {
        from_mp_sync = 1;
    } else if (g_enh_extras.override_mis_path[0]) {
        snprintf(path_to_load, sizeof(path_to_load), "%s", g_enh_extras.override_mis_path);
    } else {
        return 0;
    }
    FILE *fp = fopen(path_to_load, "rb");
    if (!fp) {
        hl_log("enh_extras: failed to open override '%s'", path_to_load);
        return -1;
    }
    size_t got = fread(dst, 1, ENH_MIS_FILE_SIZE, fp);
    fclose(fp);
    if (got != ENH_MIS_FILE_SIZE) {
        hl_log("enh_extras: short read %lu != %u for '%s'",
               (unsigned long)got, (unsigned)ENH_MIS_FILE_SIZE, path_to_load);
        return -1;
    }
    /* Sanitize stale 1995 editor order-script pointers (e.g. 0x00414340+i*0x320 inside .text)
     * on inactive tracks (such as 3DO cut map cmp02a.mis) so CALL_SCRIPT_FF reads the real
     * mission order buffer at 0x0046F838 + i*800 instead of faulting on PAGE_NOACCESS .text. */
    {
        uint8_t *base = (uint8_t *)dst;
        for (uint32_t i = 0; i < 10u; ++i) {
            uint32_t *ptr_slot = (uint32_t *)(base + 0x1127Cu + i * 8u);
            if (*ptr_slot != 0u && *ptr_slot < 0x00460500u) {
                *ptr_slot = 0x0046F838u + i * 0x320u;
            }
        }
    }
    if (!from_mp_sync) {
        ShdpNetSnapshot ns;
        dplay_get_net_snapshot(&ns);
        if (ns.active && ns.is_host) {
            uint8_t hash[32];
            if (compute_sha256_and_check_size(path_to_load, hash) == 0) {
                const char *bn = strrchr(path_to_load, '\\');
                bn = bn ? bn + 1 : path_to_load;
                dplay_host_offer_mission(bn, hash, (const uint8_t *)dst, ENH_MIS_FILE_SIZE);
            }
        }
    }
    hl_log("enh_extras: loaded %u bytes from '%s'%s",
           (unsigned)got, path_to_load, from_mp_sync ? " (MP synced)" : "");
    return 1;
}

int enh_extras_redirect_voice_ff(const char *orig_path, char *out_buf, size_t out_sz) {
    if (!orig_path || !out_buf || out_sz == 0) return 0;
    if (!sh_enh_enabled() || g_enh.voice_lang != ENH_VOICE_JP || !g_enh_extras.has_voice_jp) return 0;

    const char *base = strrchr(orig_path, '\\');
    const char *base2 = strrchr(orig_path, '/');
    if (base2 && (!base || base2 > base)) base = base2;
    base = base ? base + 1 : orig_path;

    if (_stricmp(base, "VOICEA.FF") != 0 && _stricmp(base, "VOICEB.FF") != 0 &&
        _stricmp(base, "VOICEC.FF") != 0 && _stricmp(base, "VOICED.FF") != 0 &&
        _stricmp(base, "VOICEE.FF") != 0 && _stricmp(base, "CAMPAIGN.FF") != 0) {
        return 0;
    }

    snprintf(out_buf, out_sz, "%s\\%s", g_enh_extras.voice_jp_dir, base);
    DWORD attr = GetFileAttributesA(out_buf);
    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        return 1;
    }
    return 0;
}

void enh_extras_request_voice_reload(void) {
    g_enh_extras.voice_reload_requested = 1;
}

void enh_extras_poll_voice_reload(void) {
    if (!g_enh_extras.voice_reload_requested) return;
    g_enh_extras.voice_reload_requested = 0;

    /* Stop active voice playback, close all 6 FastFile handles, and reopen via Voice_InitFastFiles. */
    ((void (__cdecl *)(void))SH_FN(0x00407FE0u))(); /* VoiceDrv_Stop */
    void (__cdecl *ff_fini)(uint32_t *) = (void (__cdecl *)(uint32_t *))SH_FN(0x00402160u);
    uint32_t *ff_handles = (uint32_t *)(uintptr_t)0x0045FEE8u;
    for (int i = 0; i < 6; ++i) {
        if (ff_handles[i] != 0u) {
            ff_fini((uint32_t *)(uintptr_t)ff_handles[i]);
            ff_handles[i] = 0u;
        }
    }
    ((void (__cdecl *)(int32_t))SH_FN(0x0041B5E0u))(0); /* Voice_InitFastFiles(0) */
    hl_log("enh_extras: reloaded voice banks (%s)", g_enh.voice_lang == ENH_VOICE_JP ? "JP" : "EN");
}
