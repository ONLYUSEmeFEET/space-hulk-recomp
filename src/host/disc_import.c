/*
 * disc_import.c - Clean-room pure-C PC ISO-9660 and 3DO OperaFS disc image importer.
 *
 * Supports:
 *   1. Retail 1996 PC CD images (.iso 2048-byte, .bin 2352-byte Mode1/Mode2, .cue)
 *      -> extracts HULKDATA/ cleanly into user/game_data/HULKDATA/.
 *   2. Retail 3DO US & Japan disc images (.iso, .bin, .cue)
 *      -> converts curated 3DO cut missions (74,900-byte BE -> 74,796-byte PC LE .mis)
 *      -> decodes 3DO Japan SDX2 AIFC voice clips into PC-native 22,050 Hz PCM FastFiles.
 */
#include "host/disc_import.h"

#include <windows.h>
#include <direct.h>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PC_MIS_SIZE  74796u
#define TDO_MIS_SIZE 74900u

static uint32_t rd_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |  (uint32_t)p[3];
}

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void mkdir_recursive(const char *path) {
    char tmp[MAX_PATH];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; ++p) {
        if (*p == '\\' || *p == '/') {
            if (p > tmp && *(p - 1) == ':') continue;
            char saved = *p;
            *p = '\0';
            _mkdir(tmp);
            *p = saved;
        }
    }
    _mkdir(tmp);
}

static int has_ext_ci(const char *path, const char *ext) {
    size_t lp = strlen(path), le = strlen(ext);
    return (lp >= le && _stricmp(path + lp - le, ext) == 0);
}

int sh_disc_resolve_cue(const char *path, char *out_path, size_t out_sz) {
    if (!path || !out_path || out_sz == 0) return -1;
    if (!has_ext_ci(path, ".cue")) {
        snprintf(out_path, out_sz, "%s", path);
        return 0;
    }
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        snprintf(out_path, out_sz, "%s", path);
        return -1;
    }
    char dir[MAX_PATH];
    snprintf(dir, sizeof(dir), "%s", path);
    char *slash = strrchr(dir, '\\');
    char *fslash = strrchr(dir, '/');
    if (fslash && (!slash || fslash > slash)) slash = fslash;
    if (slash) *slash = '\0';
    else dir[0] = '\0';

    char line[512];
    int found = 0;
    while (fgets(line, sizeof(line), fp)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') ++p;
        if (_strnicmp(p, "FILE", 4) == 0 && (p[4] == ' ' || p[4] == '\t')) {
            p += 4;
            while (*p == ' ' || *p == '\t') ++p;
            char target[MAX_PATH] = "";
            if (*p == '"') {
                ++p;
                char *q = strchr(p, '"');
                if (q) {
                    size_t n = (size_t)(q - p);
                    if (n >= sizeof(target)) n = sizeof(target) - 1;
                    memcpy(target, p, n);
                    target[n] = '\0';
                }
            } else {
                char *q = p;
                while (*q && *q != ' ' && *q != '\t' && *q != '\r' && *q != '\n') ++q;
                size_t n = (size_t)(q - p);
                if (n >= sizeof(target)) n = sizeof(target) - 1;
                memcpy(target, p, n);
                target[n] = '\0';
            }
            if (target[0]) {
                if ((target[0] && target[1] == ':') || target[0] == '\\' || target[0] == '/')
                    snprintf(out_path, out_sz, "%s", target);
                else if (dir[0])
                    snprintf(out_path, out_sz, "%s\\%s", dir, target);
                else
                    snprintf(out_path, out_sz, "%s", target);
                found = 1;
                break;
            }
        }
    }
    fclose(fp);
    if (!found) {
        snprintf(out_path, out_sz, "%s", path);
        return -1;
    }
    return 0;
}

typedef struct SectorReader {
    FILE    *fp;
    uint32_t stride;
    uint32_t data_off;
} SectorReader;

static int sr_read_sector(SectorReader *sr, uint32_t lba, uint8_t out[2048]) {
    int64_t off = (int64_t)lba * (int64_t)sr->stride + (int64_t)sr->data_off;
    if (_fseeki64(sr->fp, off, SEEK_SET) != 0) return -1;
    return (fread(out, 1, 2048, sr->fp) == 2048) ? 0 : -1;
}

static int detect_geometry_iso9660(FILE *fp, uint32_t *out_stride, uint32_t *out_off) {
    static const struct { uint32_t stride; uint32_t off; } cands[] = {
        { 2048u, 0u },
        { 2352u, 16u },
        { 2352u, 24u },
    };
    uint8_t sec[2048];
    for (size_t i = 0; i < sizeof(cands) / sizeof(cands[0]); ++i) {
        SectorReader sr = { fp, cands[i].stride, cands[i].off };
        if (sr_read_sector(&sr, 16u, sec) == 0 &&
            sec[0] == 1 && memcmp(sec + 1, "CD001", 5) == 0) {
            *out_stride = cands[i].stride;
            *out_off = cands[i].off;
            return 0;
        }
    }
    return -1;
}

static int detect_geometry_operafs(FILE *fp, uint32_t *out_stride, uint32_t *out_off) {
    static const uint8_t magic[7] = { 0x01, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x01 };
    static const struct { uint32_t stride; uint32_t off; } cands[] = {
        { 2352u, 16u },
        { 2352u, 24u },
        { 2048u, 0u },
    };
    uint8_t sec[2048];
    for (size_t i = 0; i < sizeof(cands) / sizeof(cands[0]); ++i) {
        SectorReader sr = { fp, cands[i].stride, cands[i].off };
        if (sr_read_sector(&sr, 0u, sec) == 0 && memcmp(sec, magic, 7) == 0) {
            *out_stride = cands[i].stride;
            *out_off = cands[i].off;
            return 0;
        }
    }
    return -1;
}

ShDiscKind sh_disc_detect(const char *image_path) {
    char resolved[MAX_PATH];
    if (sh_disc_resolve_cue(image_path, resolved, sizeof(resolved)) != 0) return SH_DISC_UNKNOWN;
    FILE *fp = fopen(resolved, "rb");
    if (!fp) return SH_DISC_UNKNOWN;
    uint32_t s = 0, o = 0;
    ShDiscKind kind = SH_DISC_UNKNOWN;
    if (detect_geometry_iso9660(fp, &s, &o) == 0) kind = SH_DISC_PC_ISO9660;
    else if (detect_geometry_operafs(fp, &s, &o) == 0) kind = SH_DISC_3DO_OPERAFS;
    fclose(fp);
    return kind;
}

/* =========================================================================
 * Part 1: PC 1996 ISO-9660 HULKDATA Extractor
 * ========================================================================= */
typedef struct IsoEntry {
    char     rel_path[MAX_PATH];
    uint32_t lba;
    uint32_t size;
} IsoEntry;

typedef struct IsoList {
    IsoEntry *items;
    int       count;
    int       cap;
} IsoList;

static void iso_list_push(IsoList *list, const char *rel, uint32_t lba, uint32_t size) {
    if (list->count >= list->cap) {
        int ncap = list->cap ? list->cap * 2 : 256;
        IsoEntry *ni = (IsoEntry *)realloc(list->items, (size_t)ncap * sizeof(IsoEntry));
        if (!ni) return;
        list->items = ni;
        list->cap = ncap;
    }
    IsoEntry *e = &list->items[list->count++];
    snprintf(e->rel_path, sizeof(e->rel_path), "%s", rel);
    e->lba = lba;
    e->size = size;
}

static int iso_walk_dir(SectorReader *sr, uint32_t dir_lba, uint32_t dir_size,
                        const char *prefix, IsoList *list, int depth) {
    if (depth > 16 || dir_size == 0) return 0;
    uint32_t nsec = (dir_size + 2047u) / 2048u;
    uint8_t *buf = (uint8_t *)malloc((size_t)nsec * 2048u);
    if (!buf) return -1;
    for (uint32_t i = 0; i < nsec; ++i) {
        if (sr_read_sector(sr, dir_lba + i, buf + (size_t)i * 2048u) != 0) {
            free(buf);
            return -1;
        }
    }
    uint32_t pos = 0;
    while (pos < dir_size) {
        uint8_t rlen = buf[pos];
        if (rlen == 0) {
            uint32_t next_sec = ((pos / 2048u) + 1u) * 2048u;
            if (next_sec <= pos) break;
            pos = next_sec;
            continue;
        }
        if (pos + rlen > dir_size || rlen < 34) break;
        uint32_t elba = rd_le32(buf + pos + 2);
        uint32_t esize = rd_le32(buf + pos + 10);
        uint8_t flags = buf[pos + 25];
        uint8_t nlen = buf[pos + 32];
        const uint8_t *nptr = buf + pos + 33;
        pos += rlen;

        /* Skip '.' (0x00) and '..' (0x01) */
        if (nlen == 1 && (nptr[0] == 0x00 || nptr[0] == 0x01)) continue;
        char name[256];
        size_t copy = nlen < sizeof(name) - 1 ? nlen : sizeof(name) - 1;
        memcpy(name, nptr, copy);
        name[copy] = '\0';
        /* Strip ISO-9660 ';1' version suffix */
        char *semi = strchr(name, ';');
        if (semi) *semi = '\0';
        size_t nl = strlen(name);
        if (nl > 0 && name[nl - 1] == '.') name[nl - 1] = '\0';
        if (!name[0]) continue;

        char full[MAX_PATH];
        if (prefix[0]) snprintf(full, sizeof(full), "%s\\%s", prefix, name);
        else snprintf(full, sizeof(full), "%s", name);

        if (flags & 0x02u) {
            if (iso_walk_dir(sr, elba, esize, full, list, depth + 1) != 0) {
                free(buf);
                return -1;
            }
        } else {
            iso_list_push(list, full, elba, esize);
        }
    }
    free(buf);
    return 0;
}

int sh_disc_extract_pc_hulkdata(const char *image_path, const char *out_root,
                                sh_disc_progress_fn progress, void *ctx,
                                char *err_buf, size_t err_sz) {
    char resolved[MAX_PATH];
    if (sh_disc_resolve_cue(image_path, resolved, sizeof(resolved)) != 0) {
        if (err_buf) snprintf(err_buf, err_sz, "Could not resolve CUE sheet: %s", image_path);
        return -1;
    }
    FILE *fp = fopen(resolved, "rb");
    if (!fp) {
        if (err_buf) snprintf(err_buf, err_sz, "Could not open disc image: %s", resolved);
        return -1;
    }
    SectorReader sr = { fp, 0, 0 };
    if (detect_geometry_iso9660(fp, &sr.stride, &sr.data_off) != 0) {
        fclose(fp);
        if (err_buf) snprintf(err_buf, err_sz, "Not a valid ISO-9660 PC disc image.");
        return -1;
    }

    uint8_t pvd[2048];
    if (sr_read_sector(&sr, 16u, pvd) != 0) {
        fclose(fp);
        if (err_buf) snprintf(err_buf, err_sz, "Failed to read ISO-9660 Primary Volume Descriptor.");
        return -1;
    }
    uint32_t root_lba = rd_le32(pvd + 156 + 2);
    uint32_t root_size = rd_le32(pvd + 156 + 10);

    if (progress) progress(0, 100, "Scanning disc directory tree...", ctx);
    IsoList all = { NULL, 0, 0 };
    if (iso_walk_dir(&sr, root_lba, root_size, "", &all, 0) != 0) {
        free(all.items);
        fclose(fp);
        if (err_buf) snprintf(err_buf, err_sz, "Failed to walk ISO-9660 directory tree.");
        return -1;
    }

    /* Count files under HULKDATA\ */
    int hulk_count = 0;
    for (int i = 0; i < all.count; ++i) {
        if (_strnicmp(all.items[i].rel_path, "HULKDATA\\", 9) == 0) ++hulk_count;
    }
    if (hulk_count == 0) {
        free(all.items);
        fclose(fp);
        if (err_buf) snprintf(err_buf, err_sz,
            "No HULKDATA folder found on this disc image. Please select the 1996 PC Space Hulk CD/ISO.");
        return -1;
    }

    mkdir_recursive(out_root);
    uint8_t sec[2048];
    int done = 0;
    for (int i = 0; i < all.count; ++i) {
        const IsoEntry *e = &all.items[i];
        if (_strnicmp(e->rel_path, "HULKDATA\\", 9) != 0) continue;

        char dst[MAX_PATH];
        snprintf(dst, sizeof(dst), "%s\\%s", out_root, e->rel_path);
        char parent[MAX_PATH];
        snprintf(parent, sizeof(parent), "%s", dst);
        char *sl = strrchr(parent, '\\');
        if (sl) { *sl = '\0'; mkdir_recursive(parent); }

        FILE *out = fopen(dst, "wb");
        if (!out) {
            free(all.items);
            fclose(fp);
            if (err_buf) snprintf(err_buf, err_sz, "Failed to create output file: %s", dst);
            return -1;
        }
        uint32_t rem = e->size;
        uint32_t cur_lba = e->lba;
        while (rem > 0) {
            if (sr_read_sector(&sr, cur_lba, sec) != 0) {
                fclose(out);
                free(all.items);
                fclose(fp);
                if (err_buf) snprintf(err_buf, err_sz, "Read error extracting %s", e->rel_path);
                return -1;
            }
            uint32_t take = rem < 2048u ? rem : 2048u;
            fwrite(sec, 1, take, out);
            rem -= take;
            ++cur_lba;
        }
        fclose(out);
        ++done;
        if (progress && ((done & 3) == 0 || done == hulk_count)) {
            char msg[160];
            snprintf(msg, sizeof(msg), "Extracting (%d / %d): %s", done, hulk_count, e->rel_path);
            progress(done, hulk_count, msg, ctx);
        }
    }

    free(all.items);
    fclose(fp);

    char exe_check[MAX_PATH];
    snprintf(exe_check, sizeof(exe_check), "%s\\HULKDATA\\BIN\\HULKW95.EXE", out_root);
    if (GetFileAttributesA(exe_check) == INVALID_FILE_ATTRIBUTES) {
        if (err_buf) snprintf(err_buf, err_sz, "Extracted HULKDATA, but HULKW95.EXE was not found.");
        return -1;
    }
    return 0;
}

/* =========================================================================
 * Part 2: 3DO OperaFS Cut Mission + Japan SDX2 Voice FastFile Importer
 * ========================================================================= */
typedef struct OperaEntry {
    char     path[256];
    uint32_t lba;
    uint32_t size;
} OperaEntry;

typedef struct OperaList {
    OperaEntry *items;
    int         count;
    int         cap;
} OperaList;

static void opera_list_push(OperaList *list, const char *path, uint32_t lba, uint32_t size) {
    if (list->count >= list->cap) {
        int ncap = list->cap ? list->cap * 2 : 512;
        OperaEntry *ni = (OperaEntry *)realloc(list->items, (size_t)ncap * sizeof(OperaEntry));
        if (!ni) return;
        list->items = ni;
        list->cap = ncap;
    }
    OperaEntry *e = &list->items[list->count++];
    snprintf(e->path, sizeof(e->path), "%s", path);
    e->lba = lba;
    e->size = size;
}

static int opera_walk(SectorReader *sr, uint32_t dir_lba, const char *prefix,
                      OperaList *list, int depth) {
    if (depth > 16) return 0;
    uint32_t cur = dir_lba;
    uint32_t guard = 0;
    uint8_t sec[2048];
    while (cur != 0xFFFFFFFFu && guard < 256u) {
        ++guard;
        if (sr_read_sector(sr, cur, sec) != 0) return -1;
        uint32_t next_blk    = rd_be32(sec + 0);
        uint32_t first_free  = rd_be32(sec + 12);
        uint32_t first_entry = rd_be32(sec + 16);
        if (first_free > 2048u) first_free = 2048u;
        uint32_t pos = first_entry;
        while (pos + 72u <= first_free) {
            uint32_t eflags    = rd_be32(sec + pos + 0);
            uint32_t etype     = rd_be32(sec + pos + 8);
            uint32_t ebytecnt  = rd_be32(sec + pos + 16);
            char name[33];
            memcpy(name, sec + pos + 32, 32);
            name[32] = '\0';
            uint32_t last_copy = rd_be32(sec + pos + 64);
            uint32_t first_lba = rd_be32(sec + pos + 68);
            uint32_t step = 68u + (last_copy + 1u) * 4u;
            if (step < 72u || pos + step > 2048u) break;
            pos += step;

            int is_dir = (etype == 0x2A646972u) || ((eflags & 0xFFu) == 7u);
            char full[256];
            if (prefix[0]) snprintf(full, sizeof(full), "%s/%s", prefix, name);
            else snprintf(full, sizeof(full), "%s", name);

            if (is_dir) {
                opera_walk(sr, first_lba, full, list, depth + 1);
            } else {
                opera_list_push(list, full, first_lba, ebytecnt);
            }
        }
        if (next_blk == 0xFFFFFFFFu || next_blk == 0u) break;
        cur = dir_lba + next_blk;
    }
    return 0;
}

static uint8_t *opera_read_file(SectorReader *sr, uint32_t start_lba, uint32_t byte_count) {
    uint8_t *buf = (uint8_t *)malloc(byte_count ? byte_count : 1u);
    if (!buf) return NULL;
    uint32_t rem = byte_count, off = 0, cur = start_lba;
    uint8_t sec[2048];
    while (rem > 0) {
        if (sr_read_sector(sr, cur, sec) != 0) {
            free(buf);
            return NULL;
        }
        uint32_t take = rem < 2048u ? rem : 2048u;
        memcpy(buf + off, sec, take);
        off += take;
        rem -= take;
        ++cur;
    }
    return buf;
}

/* Verified bit-exact 3DO BE (74,900 B) -> PC LE (74,796 B) converter. */
static void convert_3do_mis_to_pc(const uint8_t *d3do, uint8_t *out) {
    uint8_t *swapped = (uint8_t *)malloc(TDO_MIS_SIZE);
    if (!swapped) return;
    for (uint32_t i = 0; i < TDO_MIS_SIZE; i += 4) {
        swapped[i + 0] = d3do[i + 3];
        swapped[i + 1] = d3do[i + 2];
        swapped[i + 2] = d3do[i + 1];
        swapped[i + 3] = d3do[i + 0];
    }
    uint32_t w = 0;
    static const uint32_t segs[6][2] = {
        { 0x00000u, 0x00014u },
        { 0x00014u, 0x0F038u },
        { 0x0F038u, 0x0F1DCu },
        { 0x0F1DCu, 0x11AF8u },
        { 0x11AF8u, 0x123C4u },
        { 0x123C4u, 0x12410u },
    };
    for (int s = 0; s < 6; ++s) {
        uint32_t len = segs[s][1] - segs[s][0];
        memcpy(out + w, swapped + segs[s][0], len);
        w += len;
        if (s < 5) {
            memset(out + w, 0, 4);
            w += 4;
        }
    }
    memcpy(out + w, swapped + 0x1248Cu, 8u);
    free(swapped);

    /* Squad / weapon descriptors at PC 0x11278 + i*8 (shift -12 from 3DO) */
    for (uint32_t i = 0; i < 10u; ++i) {
        uint32_t pc_off = 0x11278u + i * 8u;
        uint32_t tdo_off = pc_off - 12u;
        memcpy(out + pc_off, d3do + tdo_off, 4u);
        uint32_t ptr3do = rd_be32(d3do + tdo_off + 4u);
        if (ptr3do != 0u) wr_le32(out + pc_off + 4u, 0x00414340u + i * 0x320u);
    }
    /* Objective / trigger byte fields at PC 0x12260 + j*0x28 (shift -16 from 3DO) */
    for (uint32_t j = 0; j < 10u; ++j) {
        uint32_t pc_off = 0x12260u + j * 0x28u;
        uint32_t tdo_off = pc_off - 16u;
        memcpy(out + pc_off, d3do + tdo_off, 4u);
    }
}

/* Decode 3DO mono SDX2 AIFC -> 22,050 Hz 16-bit LE PCM RIFF WAVE. */
static uint8_t *decode_aifc_sdx2_to_wav(const uint8_t *raw, uint32_t raw_len, uint32_t *out_len) {
    /* Find "SSND" chunk */
    int ssnd_idx = -1;
    for (uint32_t i = 0; i + 16u <= raw_len; ++i) {
        if (raw[i] == 'S' && raw[i + 1] == 'S' && raw[i + 2] == 'N' && raw[i + 3] == 'D') {
            ssnd_idx = (int)i;
            break;
        }
    }
    if (ssnd_idx < 0) return NULL;
    uint32_t ssnd_sz = rd_be32(raw + ssnd_idx + 4);
    uint32_t data_start = (uint32_t)ssnd_idx + 16u;
    uint32_t data_end = (uint32_t)ssnd_idx + 8u + ssnd_sz;
    if (data_end > raw_len) data_end = raw_len;
    if (data_end <= data_start) return NULL;

    uint32_t n_samples = data_end - data_start;
    uint32_t pcm_bytes = n_samples * 2u;
    uint8_t *wav = (uint8_t *)malloc(44u + pcm_bytes);
    if (!wav) return NULL;

    /* 44-byte RIFF WAVE header */
    memcpy(wav + 0, "RIFF", 4);
    wr_le32(wav + 4, 36u + pcm_bytes);
    memcpy(wav + 8, "WAVEfmt ", 8);
    wr_le32(wav + 16, 16u);
    wr_le16(wav + 20, 1u);     /* PCM */
    wr_le16(wav + 22, 1u);     /* mono */
    wr_le32(wav + 24, 22050u); /* sample rate */
    wr_le32(wav + 28, 44100u); /* byte rate */
    wr_le16(wav + 32, 2u);     /* block align */
    wr_le16(wav + 34, 16u);    /* bits per sample */
    memcpy(wav + 36, "data", 4);
    wr_le32(wav + 40, pcm_bytes);

    int32_t s = 0;
    uint8_t *dst = wav + 44;
    for (uint32_t i = 0; i < n_samples; ++i) {
        int32_t u = raw[data_start + i];
        int32_t d = (u >= 128) ? ((u - 256) * (256 - u) * 2) : (u * u * 2);
        s = (u & 1) ? (s + d) : d;
        if (s > 32767) s = 32767;
        else if (s < -32768) s = -32768;
        wr_le16(dst + i * 2u, (uint16_t)(int16_t)s);
    }
    *out_len = 44u + pcm_bytes;
    return wav;
}

typedef struct FfItem {
    char     name[13];
    uint8_t *data;
    uint32_t size;
} FfItem;

typedef struct FfBank {
    FfItem *items;
    int     count;
    int     cap;
} FfBank;

static int ff_bank_find(const FfBank *b, const char *upper_name) {
    for (int i = 0; i < b->count; ++i) {
        if (strcmp(b->items[i].name, upper_name) == 0) return i;
    }
    return -1;
}

static void ff_bank_put(FfBank *b, const char *upper_name, uint8_t *data, uint32_t size, int overwrite) {
    int idx = ff_bank_find(b, upper_name);
    if (idx >= 0) {
        if (!overwrite) { free(data); return; }
        free(b->items[idx].data);
        b->items[idx].data = data;
        b->items[idx].size = size;
        return;
    }
    if (b->count >= b->cap) {
        int ncap = b->cap ? b->cap * 2 : 128;
        FfItem *ni = (FfItem *)realloc(b->items, (size_t)ncap * sizeof(FfItem));
        if (!ni) { free(data); return; }
        b->items = ni;
        b->cap = ncap;
    }
    FfItem *it = &b->items[b->count++];
    snprintf(it->name, sizeof(it->name), "%s", upper_name);
    it->data = data;
    it->size = size;
}

static void ff_bank_free(FfBank *b) {
    for (int i = 0; i < b->count; ++i) free(b->items[i].data);
    free(b->items);
    b->items = NULL;
    b->count = b->cap = 0;
}

static int ff_item_cmp(const void *a, const void *b) {
    return strcmp(((const FfItem *)a)->name, ((const FfItem *)b)->name);
}

static void ff_bank_merge_en_fallback(FfBank *b, const char *en_ff_path) {
    FILE *fp = fopen(en_ff_path, "rb");
    if (!fp) return;
    fseek(fp, 0, SEEK_END);
    long fsz = ftell(fp);
    if (fsz < 4) { fclose(fp); return; }
    fseek(fp, 0, SEEK_SET);
    uint8_t *raw = (uint8_t *)malloc((size_t)fsz);
    if (!raw) { fclose(fp); return; }
    if (fread(raw, 1, (size_t)fsz, fp) != (size_t)fsz) { free(raw); fclose(fp); return; }
    fclose(fp);

    uint32_t count = rd_le32(raw);
    for (uint32_t i = 0; i + 1u < count; ++i) {
        uint32_t off0 = 4u + i * 17u;
        uint32_t off1 = 4u + (i + 1u) * 17u;
        if (off1 + 4u > (uint32_t)fsz) break;
        uint32_t foff = rd_le32(raw + off0);
        uint32_t next_off = rd_le32(raw + off1);
        if (next_off <= foff || next_off > (uint32_t)fsz) continue;
        char nm[13];
        memcpy(nm, raw + off0 + 4u, 12);
        nm[12] = '\0';
        for (char *p = nm; *p; ++p) *p = (char)toupper((unsigned char)*p);
        if (!nm[0] || ff_bank_find(b, nm) >= 0) continue;
        uint32_t len = next_off - foff;
        uint8_t *copy = (uint8_t *)malloc(len);
        if (!copy) continue;
        memcpy(copy, raw + foff, len);
        ff_bank_put(b, nm, copy, len, 0);
    }
    free(raw);
}

static int ff_bank_write(const FfBank *b, const char *out_path) {
    if (b->count <= 0) return 0;
    qsort(b->items, (size_t)b->count, sizeof(FfItem), ff_item_cmp);
    uint32_t count = (uint32_t)b->count + 1u;
    uint32_t cur = 4u + count * 17u;
    FILE *fp = fopen(out_path, "wb");
    if (!fp) return -1;

    uint8_t hdr4[4];
    wr_le32(hdr4, count);
    fwrite(hdr4, 1, 4, fp);
    for (int i = 0; i < b->count; ++i) {
        uint8_t rec[17];
        memset(rec, 0, sizeof(rec));
        wr_le32(rec, cur);
        size_t nl = strlen(b->items[i].name);
        if (nl > 12) nl = 12;
        memcpy(rec + 4, b->items[i].name, nl);
        fwrite(rec, 1, 17, fp);
        cur += b->items[i].size;
    }
    uint8_t sent[17];
    memset(sent, 0, sizeof(sent));
    wr_le32(sent, cur);
    fwrite(sent, 1, 17, fp);
    for (int i = 0; i < b->count; ++i) {
        fwrite(b->items[i].data, 1, b->items[i].size, fp);
    }
    fclose(fp);
    return 0;
}

int sh_disc_import_3do(const char *image_path, const char *extras_dir,
                       const char *pc_root, int include_dev_maps,
                       int *out_maps_imported, int *out_jp_clips_imported,
                       sh_disc_progress_fn progress, void *ctx,
                       char *err_buf, size_t err_sz) {
    if (out_maps_imported) *out_maps_imported = 0;
    if (out_jp_clips_imported) *out_jp_clips_imported = 0;

    char resolved[MAX_PATH];
    if (sh_disc_resolve_cue(image_path, resolved, sizeof(resolved)) != 0) {
        if (err_buf) snprintf(err_buf, err_sz, "Could not resolve CUE sheet: %s", image_path);
        return -1;
    }
    FILE *fp = fopen(resolved, "rb");
    if (!fp) {
        if (err_buf) snprintf(err_buf, err_sz, "Could not open 3DO disc image: %s", resolved);
        return -1;
    }
    SectorReader sr = { fp, 0, 0 };
    if (detect_geometry_operafs(fp, &sr.stride, &sr.data_off) != 0) {
        fclose(fp);
        if (err_buf) snprintf(err_buf, err_sz,
            "Not a valid 3DO OperaFS disc image (.iso or .bin).");
        return -1;
    }

    uint8_t vol[2048];
    if (sr_read_sector(&sr, 0u, vol) != 0) {
        fclose(fp);
        if (err_buf) snprintf(err_buf, err_sz, "Failed to read 3DO volume header.");
        return -1;
    }
    uint32_t root_lba = rd_be32(vol + 0x64);

    if (progress) progress(0, 100, "Scanning 3DO OperaFS disc...", ctx);
    OperaList files = { NULL, 0, 0 };
    if (opera_walk(&sr, root_lba, "", &files, 0) != 0) {
        free(files.items);
        fclose(fp);
        if (err_buf) snprintf(err_buf, err_sz, "Failed to scan 3DO disc directory tree.");
        return -1;
    }

    static const struct { const char *stem; const char *out_name; int is_dev; } k_maps[] = {
        { "cmp08a",    "cmp08a.mis",    0 },
        { "cmp09a",    "cmp09a.mis",    0 },
        { "cmp10a",    "cmp10a.mis",    0 },
        { "cmp02a",    "cmp02a.mis",    1 },
        { "cmp04a",    "cmp04a.mis",    1 },
        { "cmp04good", "CMP04good.mis", 1 },
        { "nicktest",  "nicktest.mis",  1 },
        { "objtest",   "OBJTEST.mis",   1 },
    };

    static const struct { const char *sub; const char *ff_name; const char *en_rel; } k_banks[6] = {
        { "a",        "VOICEA.FF",   "VOICEA\\VOICEA.FF" },
        { "b",        "VOICEB.FF",   "VOICEB\\VOICEB.FF" },
        { "c",        "VOICEC.FF",   "VOICEC\\VOICEC.FF" },
        { "d",        "VOICED.FF",   "VOICED\\VOICED.FF" },
        { "e",        "VOICEE.FF",   "VOICEE\\VOICEE.FF" },
        { "campaign", "CAMPAIGN.FF", "CAMPAIGN\\CAMPAIGN.FF" },
    };

    /* Count total work items (maps + JP clips) for smooth progress */
    int total_work = 0;
    for (int i = 0; i < files.count; ++i) {
        const OperaEntry *e = &files.items[i];
        if (e->size == TDO_MIS_SIZE) ++total_work;
        else if (strstr(e->path, "JapaneseSpeech/") || strstr(e->path, "japanesespeech/")) ++total_work;
    }
    if (total_work < 1) total_work = 1;

    char mis_dir[MAX_PATH], jp_dir[MAX_PATH];
    snprintf(mis_dir, sizeof(mis_dir), "%s\\missions", extras_dir);
    snprintf(jp_dir, sizeof(jp_dir), "%s\\voice_jp", extras_dir);

    FfBank banks[6];
    memset(banks, 0, sizeof(banks));
    int maps_done = 0, jp_done = 0, work_done = 0;

    for (int i = 0; i < files.count; ++i) {
        const OperaEntry *e = &files.items[i];
        /* 1. 3DO Cut Missions */
        if (e->size == TDO_MIS_SIZE) {
            const char *base = strrchr(e->path, '/');
            base = base ? base + 1 : e->path;
            char stem[64];
            snprintf(stem, sizeof(stem), "%s", base);
            char *dot = strrchr(stem, '.');
            if (dot) *dot = '\0';
            for (size_t m = 0; m < sizeof(k_maps) / sizeof(k_maps[0]); ++m) {
                if (k_maps[m].is_dev && !include_dev_maps) continue;
                if (_stricmp(stem, k_maps[m].stem) == 0) {
                    uint8_t *raw = opera_read_file(&sr, e->lba, e->size);
                    if (raw) {
                        uint8_t *pc = (uint8_t *)malloc(PC_MIS_SIZE);
                        if (pc) {
                            convert_3do_mis_to_pc(raw, pc);
                            mkdir_recursive(mis_dir);
                            char dst[MAX_PATH];
                            snprintf(dst, sizeof(dst), "%s\\%s", mis_dir, k_maps[m].out_name);
                            FILE *out = fopen(dst, "wb");
                            if (out) {
                                fwrite(pc, 1, PC_MIS_SIZE, out);
                                fclose(out);
                                ++maps_done;
                            }
                            free(pc);
                        }
                        free(raw);
                    }
                    break;
                }
            }
            ++work_done;
            if (progress) progress(work_done, total_work, "Converting 3DO missions...", ctx);
            continue;
        }

        /* 2. 3DO Japan SDX2 Voice Clips: SpaceHulk/Sound/JapaneseSpeech/<Bank>/<Clip> */
        const char *jp = strstr(e->path, "JapaneseSpeech/");
        if (!jp) jp = strstr(e->path, "japanesespeech/");
        if (jp) {
            const char *sub = jp + 15;
            const char *sl = strchr(sub, '/');
            if (sl) {
                char bank_name[32];
                size_t bl = (size_t)(sl - sub);
                if (bl >= sizeof(bank_name)) bl = sizeof(bank_name) - 1;
                memcpy(bank_name, sub, bl);
                bank_name[bl] = '\0';
                const char *clip = sl + 1;
                if (_stricmp(clip, "silence.aifc") != 0 && !strchr(clip, '/')) {
                    int bi = -1;
                    for (int k = 0; k < 6; ++k) {
                        if (_stricmp(bank_name, k_banks[k].sub) == 0) { bi = k; break; }
                    }
                    if (bi >= 0) {
                        uint8_t *raw = opera_read_file(&sr, e->lba, e->size);
                        if (raw) {
                            uint32_t wav_len = 0;
                            uint8_t *wav = decode_aifc_sdx2_to_wav(raw, e->size, &wav_len);
                            free(raw);
                            if (wav) {
                                char wname[13];
                                char stem[32];
                                snprintf(stem, sizeof(stem), "%s", clip);
                                char *dot = strrchr(stem, '.');
                                if (dot) *dot = '\0';
                                for (char *p = stem; *p; ++p) *p = (char)toupper((unsigned char)*p);
                                snprintf(wname, sizeof(wname), "%.8s.WAV", stem);
                                ff_bank_put(&banks[bi], wname, wav, wav_len, 1);
                                ++jp_done;
                            }
                        }
                    }
                }
            }
            ++work_done;
            if (progress && ((work_done & 15) == 0 || work_done == total_work)) {
                char msg[128];
                snprintf(msg, sizeof(msg), "Decoding 3DO Japan voice (%d clips)...", jp_done);
                progress(work_done, total_work, msg, ctx);
            }
        }
    }

    if (jp_done > 0) {
        mkdir_recursive(jp_dir);
        for (int k = 0; k < 6; ++k) {
            if (progress) {
                char msg[128];
                snprintf(msg, sizeof(msg), "Packing %s...", k_banks[k].ff_name);
                progress(total_work, total_work, msg, ctx);
            }
            if (pc_root && pc_root[0]) {
                char en_path[MAX_PATH];
                snprintf(en_path, sizeof(en_path), "%s\\HULKDATA\\SOUND\\ENGLISH\\%s",
                         pc_root, k_banks[k].en_rel);
                ff_bank_merge_en_fallback(&banks[k], en_path);
            }
            char out_ff[MAX_PATH];
            snprintf(out_ff, sizeof(out_ff), "%s\\%s", jp_dir, k_banks[k].ff_name);
            ff_bank_write(&banks[k], out_ff);
        }
    }

    for (int k = 0; k < 6; ++k) ff_bank_free(&banks[k]);
    free(files.items);
    fclose(fp);

    if (out_maps_imported) *out_maps_imported = maps_done;
    if (out_jp_clips_imported) *out_jp_clips_imported = jp_done;
    if (maps_done == 0 && jp_done == 0) {
        if (err_buf) snprintf(err_buf, err_sz,
            "No Space Hulk 3DO missions or Japanese voice clips found on this disc.");
        return -1;
    }
    return 0;
}

/* =========================================================================
 * Part 3: Lightweight Native Win32 Progress Window (Zero extra DLLs)
 * ========================================================================= */
struct ShProgressWin {
    HWND hwnd;
    int  done;
    int  total;
    char text[192];
};

static LRESULT CALLBACK sh_prog_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    ShProgressWin *pw = (ShProgressWin *)GetWindowLongPtrA(hwnd, GWLP_USERDATA);
    if (msg == WM_PAINT && pw) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        HBRUSH bg = CreateSolidBrush(RGB(18, 20, 26));
        FillRect(hdc, &rc, bg);
        DeleteObject(bg);

        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(230, 232, 238));
        HFONT fnt = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        HFONT old_fnt = (HFONT)SelectObject(hdc, fnt);
        RECT tr = { 16, 14, rc.right - 16, 38 };
        DrawTextA(hdc, pw->text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(hdc, old_fnt);

        /* Progress bar track */
        RECT bar = { 16, 46, rc.right - 16, 68 };
        HBRUSH track = CreateSolidBrush(RGB(42, 46, 58));
        FillRect(hdc, &bar, track);
        DeleteObject(track);
        int bw = bar.right - bar.left - 2;
        int pct = (pw->total > 0) ? (int)((int64_t)pw->done * bw / pw->total) : 0;
        if (pct < 0) pct = 0;
        if (pct > bw) pct = bw;
        if (pct > 0) {
            RECT fill = { bar.left + 1, bar.top + 1, bar.left + 1 + pct, bar.bottom - 1 };
            HBRUSH red = CreateSolidBrush(RGB(190, 32, 32));
            FillRect(hdc, &fill, red);
            DeleteObject(red);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

ShProgressWin *sh_progress_open(const char *title, const char *initial_text) {
    static int s_reg = 0;
    if (!s_reg) {
        WNDCLASSA wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = sh_prog_wndproc;
        wc.hInstance = GetModuleHandleA(NULL);
        wc.lpszClassName = "SHProgressWnd";
        wc.hCursor = LoadCursorA(NULL, IDC_WAIT);
        RegisterClassA(&wc);
        s_reg = 1;
    }
    ShProgressWin *pw = (ShProgressWin *)calloc(1, sizeof(ShProgressWin));
    if (!pw) return NULL;
    pw->total = 100;
    snprintf(pw->text, sizeof(pw->text), "%s", initial_text ? initial_text : "Working...");

    int w = 440, h = 115;
    int sx = GetSystemMetrics(SM_CXSCREEN);
    int sy = GetSystemMetrics(SM_CYSCREEN);
    pw->hwnd = CreateWindowExA(WS_EX_TOPMOST, "SHProgressWnd",
                               title ? title : "Space Hulk",
                               WS_CAPTION | WS_VISIBLE,
                               (sx - w) / 2, (sy - h) / 2, w, h,
                               NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (pw->hwnd) {
        SetWindowLongPtrA(pw->hwnd, GWLP_USERDATA, (LONG_PTR)pw);
        InvalidateRect(pw->hwnd, NULL, FALSE);
        UpdateWindow(pw->hwnd);
    }
    return pw;
}

void sh_progress_update(ShProgressWin *pw, int done, int total, const char *status) {
    if (!pw || !pw->hwnd) return;
    pw->done = done;
    pw->total = total;
    if (status) snprintf(pw->text, sizeof(pw->text), "%s", status);
    InvalidateRect(pw->hwnd, NULL, FALSE);
    MSG msg;
    while (PeekMessageA(&msg, pw->hwnd, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    UpdateWindow(pw->hwnd);
}

void sh_progress_close(ShProgressWin *pw) {
    if (!pw) return;
    if (pw->hwnd) DestroyWindow(pw->hwnd);
    free(pw);
}
