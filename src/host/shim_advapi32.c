/*
 * shim_advapi32.c - portable virtual registry.
 *
 * HULKW95.EXE keeps its configuration ("Setup" blobs written by HULKSET.EXE, key
 * bindings, saves) under HKLM/HKCU\Software\Electronic Arts\Key Game\Space Hulk - VOTBA\1.4.
 * These shims keep the same API semantics but store everything in a text file next
 * to hulkhost.exe (user\registry.ini), so nothing touches the Windows registry.
 * File format, one value per line:
 *   <ROOT>\<subkey path>|<value name>|<REG type>|<hex bytes>
 *   <ROOT>\<subkey path>|                         (key with no values)
 */
#include "host/shims.h"
#include "host/host_config.h"
#include "host/hostlog.h"
#include "host/low_alloc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VKEY_MAGIC 0x56524547u /* 'VREG' */
#define MAX_KEYS   64
#define MAX_VALUES 256

typedef struct VKeyHandle {
    uint32_t magic;
    char     path[512];
} VKeyHandle;

typedef struct VValue {
    int      used;
    char     key[512];
    char     name[256];
    DWORD    type;
    uint8_t *data;
    DWORD    len;
} VValue;

static CRITICAL_SECTION s_cs;
static int s_cs_init;
static char s_path[MAX_PATH];
static FILETIME s_loaded_time;
static char s_keys[MAX_KEYS][512];
static int s_key_count;
static VValue s_vals[MAX_VALUES];

static void lock(void) {
    if (!s_cs_init) {
        InitializeCriticalSection(&s_cs);
        s_cs_init = 1;
    }
    EnterCriticalSection(&s_cs);
}
static void unlock(void) { LeaveCriticalSection(&s_cs); }

static int key_exists(const char *path) {
    for (int i = 0; i < s_key_count; ++i)
        if (_stricmp(s_keys[i], path) == 0) return 1;
    return 0;
}

static void key_add(const char *path) {
    if (key_exists(path) || s_key_count >= MAX_KEYS) return;
    snprintf(s_keys[s_key_count++], sizeof(s_keys[0]), "%s", path);
}

static VValue *val_find(const char *key, const char *name) {
    for (int i = 0; i < MAX_VALUES; ++i)
        if (s_vals[i].used && _stricmp(s_vals[i].key, key) == 0 && _stricmp(s_vals[i].name, name) == 0)
            return &s_vals[i];
    return NULL;
}

static void val_set(const char *key, const char *name, DWORD type, const uint8_t *data, DWORD len) {
    VValue *v = val_find(key, name);
    if (!v) {
        for (int i = 0; i < MAX_VALUES && !v; ++i)
            if (!s_vals[i].used) v = &s_vals[i];
        if (!v) return;
        memset(v, 0, sizeof(*v));
        v->used = 1;
        snprintf(v->key, sizeof(v->key), "%s", key);
        snprintf(v->name, sizeof(v->name), "%s", name);
    }
    free(v->data);
    v->data = (uint8_t *)malloc(len ? len : 1);
    if (len) memcpy(v->data, data, len);
    v->len = len;
    v->type = type;
}

static void persist(void) {
    if (!s_path[0]) return;
    FILE *fp = fopen(s_path, "w");
    if (!fp) {
        hl_log("vreg: cannot write %s", s_path);
        return;
    }
    for (int k = 0; k < s_key_count; ++k) {
        int any = 0;
        for (int i = 0; i < MAX_VALUES; ++i) {
            VValue *v = &s_vals[i];
            if (!v->used || _stricmp(v->key, s_keys[k]) != 0) continue;
            any = 1;
            fprintf(fp, "%s|%s|%lu|", v->key, v->name, (unsigned long)v->type);
            for (DWORD b = 0; b < v->len; ++b) fprintf(fp, "%02x", v->data[b]);
            fputc('\n', fp);
        }
        if (!any) fprintf(fp, "%s|\n", s_keys[k]);
    }
    fclose(fp);
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (GetFileAttributesExA(s_path, GetFileExInfoStandard, &fa)) s_loaded_time = fa.ftLastWriteTime;
}

static void reload_if_changed(void) {
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!s_path[0] || !GetFileAttributesExA(s_path, GetFileExInfoStandard, &fa)) return;
    if (CompareFileTime(&fa.ftLastWriteTime, &s_loaded_time) == 0) return;
    for (int i = 0; i < MAX_VALUES; ++i) {
        free(s_vals[i].data);
        memset(&s_vals[i], 0, sizeof(s_vals[i]));
    }
    s_key_count = 0;
    FILE *fp = fopen(s_path, "r");
    if (!fp) return;
    char line[4096];
    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\r\n")] = '\0';
        char *p1 = strchr(line, '|');
        if (!p1) continue;
        *p1++ = '\0';
        key_add(line);
        if (*p1 == '\0') continue;
        char *p2 = strchr(p1, '|');
        if (!p2) continue;
        *p2++ = '\0';
        char *p3 = strchr(p2, '|');
        if (!p3) continue;
        *p3++ = '\0';
        size_t hex = strlen(p3) / 2;
        uint8_t *buf = (uint8_t *)malloc(hex ? hex : 1);
        for (size_t b = 0; b < hex; ++b) {
            unsigned int x = 0;
            sscanf(p3 + 2 * b, "%2x", &x);
            buf[b] = (uint8_t)x;
        }
        val_set(line, p1, (DWORD)strtoul(p2, NULL, 10), buf, (DWORD)hex);
        free(buf);
    }
    fclose(fp);
    s_loaded_time = fa.ftLastWriteTime;
    hl_log("vreg: loaded %s (%d keys)", s_path, s_key_count);
}

void vreg_load(const char *path) {
    lock();
    snprintf(s_path, sizeof(s_path), "%s", path);
    memset(&s_loaded_time, 0, sizeof(s_loaded_time));
    reload_if_changed();
    unlock();
}

void vreg_seed_defaults_if_missing(void) {
    /* Retail 1996 HULKSET.EXE default Setup blobs (0x68-byte HKLM + 0x30-byte HKCU)
     * so standalone/x64 builds boot cleanly on first run without executing HULKSET.EXE. */
    static const char k_lm_key[] = "HKLM\\Software\\Electronic Arts\\Key Game\\Space Hulk - VOTBA\\1.4";
    static const char k_cu_key[] = "HKCU\\Software\\Electronic Arts\\Key Game\\Space Hulk - VOTBA\\1.4";
    static const uint8_t k_default_lm[0x68] = {
        0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 'C',  ':',  '\\', 'S',  'p',  'a',  'c',  'e',  'H',  'u',  'l',  'k'
    };
    static const uint8_t k_default_cu[0x30] = {
        0x80, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x26, 0x28, 0x25, 0x27, 0x20, 0x09, 0x08, 0x0D, 0x1B, 0x10, 0x11, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    lock();
    reload_if_changed();
    int changed = 0;
    if (!val_find(k_lm_key, "Setup")) {
        key_add(k_lm_key);
        val_set(k_lm_key, "Setup", REG_BINARY, k_default_lm, (DWORD)sizeof(k_default_lm));
        changed = 1;
    }
    if (!val_find(k_cu_key, "Setup")) {
        key_add(k_cu_key);
        val_set(k_cu_key, "Setup", REG_BINARY, k_default_cu, (DWORD)sizeof(k_default_cu));
        changed = 1;
    }
    if (changed) {
        persist();
        hl_log("vreg: seeded default retail Setup keys into %s", s_path);
    }
    unlock();
}

/* Resolve a handle + subkey into a full path; returns 0 on success. */
static int resolve_path(HKEY h, const char *sub, char *out, size_t outlen) {
    const char *root = NULL;
    if (h == HKEY_LOCAL_MACHINE) root = "HKLM";
    else if (h == HKEY_CURRENT_USER) root = "HKCU";
    if (root) {
        snprintf(out, outlen, "%s%s%s", root, (sub && *sub) ? "\\" : "", sub ? sub : "");
        return 0;
    }
    VKeyHandle *vk = (VKeyHandle *)h;
    if (!vk || IsBadReadPtr(vk, sizeof(*vk)) || vk->magic != VKEY_MAGIC) return -1;
    snprintf(out, outlen, "%s%s%s", vk->path, (sub && *sub) ? "\\" : "", sub ? sub : "");
    return 0;
}

static VKeyHandle *new_handle(const char *path) {
    VKeyHandle *vk = (VKeyHandle *)sh_low_calloc(1, sizeof(*vk));
    vk->magic = VKEY_MAGIC;
    snprintf(vk->path, sizeof(vk->path), "%s", path);
    return vk;
}

static LONG WINAPI sh_RegOpenKeyExA(HKEY h, LPCSTR sub, DWORD opt, REGSAM sam, PHKEY out) {
    (void)opt; (void)sam;
    char path[512] = "";
    lock();
    reload_if_changed();
    LONG rc = ERROR_FILE_NOT_FOUND;
    if (resolve_path(h, sub, path, sizeof(path)) == 0 && key_exists(path)) {
        *out = (HKEY)new_handle(path);
        rc = ERROR_SUCCESS;
    }
    unlock();
    hl_log("RegOpenKeyExA(%s) -> %ld", path, (long)rc);
    return rc;
}

static LONG WINAPI sh_RegCreateKeyExA(HKEY h, LPCSTR sub, DWORD res, LPSTR cls, DWORD opt, REGSAM sam,
                                      LPSECURITY_ATTRIBUTES sa, PHKEY out, LPDWORD disp) {
    (void)res; (void)cls; (void)opt; (void)sam; (void)sa;
    char path[512] = "";
    lock();
    reload_if_changed();
    LONG rc = ERROR_ACCESS_DENIED;
    if (resolve_path(h, sub, path, sizeof(path)) == 0) {
        int existed = key_exists(path);
        key_add(path);
        persist();
        if (disp) *disp = existed ? REG_OPENED_EXISTING_KEY : REG_CREATED_NEW_KEY;
        *out = (HKEY)new_handle(path);
        rc = ERROR_SUCCESS;
    }
    unlock();
    hl_log("RegCreateKeyExA(%s) -> %ld", path, (long)rc);
    return rc;
}

static LONG WINAPI sh_RegCloseKey(HKEY h) {
    if (h == HKEY_LOCAL_MACHINE || h == HKEY_CURRENT_USER) return ERROR_SUCCESS;
    VKeyHandle *vk = (VKeyHandle *)h;
    if (vk && vk->magic == VKEY_MAGIC) {
        vk->magic = 0;
        sh_low_free(vk);
        return ERROR_SUCCESS;
    }
    return ERROR_INVALID_HANDLE;
}

static LONG WINAPI sh_RegQueryValueExA(HKEY h, LPCSTR name, LPDWORD res, LPDWORD type, LPBYTE data,
                                       LPDWORD cb) {
    (void)res;
    char path[512] = "";
    LONG rc;
    lock();
    if (resolve_path(h, NULL, path, sizeof(path)) != 0) {
        unlock();
        return ERROR_INVALID_HANDLE;
    }
    VValue *v = val_find(path, name ? name : "");
    if (!v) {
        rc = ERROR_FILE_NOT_FOUND;
    } else {
        if (type) *type = v->type;
        if (!data) {
            if (cb) *cb = v->len;
            rc = ERROR_SUCCESS;
        } else if (!cb || *cb < v->len) {
            if (cb) *cb = v->len;
            rc = ERROR_MORE_DATA;
        } else {
            memcpy(data, v->data, v->len);
            if (name && _stricmp(name, "Setup") == 0) {
                if (v->len == 0x30u && _strnicmp(path, "HKCU\\", 5) == 0) {
                    host_config_apply_keyboard_to_setup(data);
                    host_config_apply_gameplay_to_setup(data);
                } else if (v->len == 0x68u && _strnicmp(path, "HKLM\\", 5) == 0) {
                    host_config_apply_network_to_setup(data);
                }
            }
            *cb = v->len;
            rc = ERROR_SUCCESS;
        }
    }
    unlock();
    hl_log("RegQueryValueExA(%s|%s) -> %ld (len %lu)", path, name ? name : "", (long)rc,
           (unsigned long)(v ? v->len : 0));
    return rc;
}

static LONG WINAPI sh_RegSetValueExA(HKEY h, LPCSTR name, DWORD res, DWORD type, const BYTE *data,
                                     DWORD cb) {
    (void)res;
    char path[512] = "";
    lock();
    if (resolve_path(h, NULL, path, sizeof(path)) != 0) {
        unlock();
        return ERROR_INVALID_HANDLE;
    }
    key_add(path);
    val_set(path, name ? name : "", type, data, cb);
    persist();
    unlock();
    hl_log("RegSetValueExA(%s|%s, type %lu, %lu bytes)", path, name ? name : "", (unsigned long)type,
           (unsigned long)cb);
    return ERROR_SUCCESS;
}

static LONG WINAPI sh_RegDeleteValueA(HKEY h, LPCSTR name) {
    char path[512] = "";
    LONG rc = ERROR_FILE_NOT_FOUND;
    lock();
    if (resolve_path(h, NULL, path, sizeof(path)) == 0) {
        VValue *v = val_find(path, name ? name : "");
        if (v) {
            free(v->data);
            memset(v, 0, sizeof(*v));
            persist();
            rc = ERROR_SUCCESS;
        }
    }
    unlock();
    hl_log("RegDeleteValueA(%s|%s) -> %ld", path, name ? name : "", (long)rc);
    return rc;
}

static LONG WINAPI sh_RegEnumValueA(HKEY h, DWORD index, LPSTR name, LPDWORD cch, LPDWORD res,
                                    LPDWORD type, LPBYTE data, LPDWORD cb) {
    (void)res;
    char path[512] = "";
    LONG rc = ERROR_NO_MORE_ITEMS;
    lock();
    if (resolve_path(h, NULL, path, sizeof(path)) != 0) {
        unlock();
        return ERROR_INVALID_HANDLE;
    }
    DWORD n = 0;
    for (int i = 0; i < MAX_VALUES; ++i) {
        VValue *v = &s_vals[i];
        if (!v->used || _stricmp(v->key, path) != 0) continue;
        if (n++ != index) continue;
        size_t nl = strlen(v->name);
        if (!cch || *cch <= nl) {
            rc = ERROR_MORE_DATA;
            break;
        }
        memcpy(name, v->name, nl + 1);
        *cch = (DWORD)nl;
        if (type) *type = v->type;
        rc = ERROR_SUCCESS;
        if (data) {
            if (!cb || *cb < v->len) rc = ERROR_MORE_DATA;
            else memcpy(data, v->data, v->len);
        }
        if (cb) *cb = v->len;
        break;
    }
    unlock();
    return rc;
}

static LONG WINAPI sh_RegQueryInfoKeyA(HKEY h, LPSTR cls, LPDWORD ccls, LPDWORD res, LPDWORD subkeys,
                                       LPDWORD maxsub, LPDWORD maxcls, LPDWORD values, LPDWORD maxname,
                                       LPDWORD maxval, LPDWORD secdesc, PFILETIME lastwrite) {
    (void)res;
    char path[512] = "";
    lock();
    if (resolve_path(h, NULL, path, sizeof(path)) != 0) {
        unlock();
        return ERROR_INVALID_HANDLE;
    }
    DWORD nv = 0, mn = 0, mv = 0;
    for (int i = 0; i < MAX_VALUES; ++i) {
        VValue *v = &s_vals[i];
        if (!v->used || _stricmp(v->key, path) != 0) continue;
        ++nv;
        if (strlen(v->name) > mn) mn = (DWORD)strlen(v->name);
        if (v->len > mv) mv = v->len;
    }
    unlock();
    if (cls && ccls && *ccls) cls[0] = '\0';
    if (ccls) *ccls = 0;
    if (subkeys) *subkeys = 0;
    if (maxsub) *maxsub = 0;
    if (maxcls) *maxcls = 0;
    if (values) *values = nv;
    if (maxname) *maxname = mn;
    if (maxval) *maxval = mv;
    if (secdesc) *secdesc = 0;
    if (lastwrite) memset(lastwrite, 0, sizeof(*lastwrite));
    hl_log("RegQueryInfoKeyA(%s) -> %lu values", path, (unsigned long)nv);
    return ERROR_SUCCESS;
}

const ShimEntry g_shims_advapi32[] = {
    { "ADVAPI32.DLL", "RegOpenKeyExA",    0, (void *)sh_RegOpenKeyExA },
    { "ADVAPI32.DLL", "RegCreateKeyExA",  0, (void *)sh_RegCreateKeyExA },
    { "ADVAPI32.DLL", "RegCloseKey",      0, (void *)sh_RegCloseKey },
    { "ADVAPI32.DLL", "RegQueryValueExA", 0, (void *)sh_RegQueryValueExA },
    { "ADVAPI32.DLL", "RegSetValueExA",   0, (void *)sh_RegSetValueExA },
    { "ADVAPI32.DLL", "RegDeleteValueA",  0, (void *)sh_RegDeleteValueA },
    { "ADVAPI32.DLL", "RegEnumValueA",    0, (void *)sh_RegEnumValueA },
    { "ADVAPI32.DLL", "RegQueryInfoKeyA", 0, (void *)sh_RegQueryInfoKeyA },
    { NULL, NULL, 0, NULL }
};
