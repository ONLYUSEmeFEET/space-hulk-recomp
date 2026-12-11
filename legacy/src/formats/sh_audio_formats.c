/*
 * sh_audio_formats.c – Readers for HULKDATA audio archives:
 *   - .FF  (CAMPAIGN.FF, VOICEA..E.FF, MUSIC.FF – 17-byte directory -> PCM WAVs)
 *   - .FRM (FRONTFX.FRM, HULKFX.FRM – back-to-back RIFF WAVE chunks)
 */

#include "sh_audio_formats.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int str_ieq(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++; b++;
    }
    return *a == '\0' && *b == '\0';
}

int sh_wav_parse_mem(const uint8_t *buf, size_t len, ShWavInfo *out_wav) {
    if (!buf || !out_wav || len < 44) return -1;
    memset(out_wav, 0, sizeof(*out_wav));

    if (memcmp(buf, "RIFF", 4) != 0 || memcmp(buf + 8, "WAVE", 4) != 0) {
        return -2;
    }

    int got_fmt = 0;
    int got_data = 0;
    size_t pos = 12;
    while (pos + 8 <= len) {
        const uint8_t *tag = buf + pos;
        uint32_t csz = rd_le32(buf + pos + 4);
        size_t data_off = pos + 8;
        if (csz > len - data_off) {
            if (memcmp(tag, "data", 4) == 0) {
                csz = (uint32_t)(len - data_off);
            } else {
                return -4;
            }
        }
        if (memcmp(tag, "fmt ", 4) == 0 && csz >= 16) {
            out_wav->audio_format    = rd_le16(buf + data_off + 0);
            out_wav->channels        = rd_le16(buf + data_off + 2);
            out_wav->sample_rate     = rd_le32(buf + data_off + 4);
            out_wav->bits_per_sample = rd_le16(buf + data_off + 14);
            got_fmt = 1;
        } else if (memcmp(tag, "data", 4) == 0) {
            out_wav->pcm_data = buf + data_off;
            out_wav->pcm_size = csz;
            got_data = 1;
        }
        pos = data_off + csz + (csz & 1u);
    }

    return (got_fmt && got_data) ? 0 : -3;
}

/* =========================================================================
 * .FF Archive (u32 count + count * { u32 offset; char name[13]; })
 * ========================================================================= */

int sh_ff_open(const char *path, ShFfArchive *out_arch) {
    if (!path || !out_arch) return -1;
    memset(out_arch, 0, sizeof(*out_arch));

    FILE *fp = fopen(path, "rb");
    if (!fp) return -2;
    if (_fseeki64(fp, 0, SEEK_END) != 0) { fclose(fp); return -3; }
    long long fsz = _ftelli64(fp);
    if (fsz < 4) { fclose(fp); return -4; }
    rewind(fp);

    uint8_t hdr[4];
    if (fread(hdr, 1, 4, fp) != 4) { fclose(fp); return -5; }
    uint32_t count = rd_le32(hdr);
    uint64_t dir_bytes64 = (uint64_t)count * 17u;
    if (count == 0 || dir_bytes64 > (uint64_t)fsz - 4u) {
        fclose(fp);
        return -6;
    }
    size_t dir_bytes = (size_t)dir_bytes64;

    uint8_t *dir_raw = (uint8_t *)malloc(dir_bytes);
    if (!dir_raw) { fclose(fp); return -7; }
    if (fread(dir_raw, 1, dir_bytes, fp) != dir_bytes) {
        free(dir_raw);
        fclose(fp);
        return -8;
    }

    ShFfEntry *entries = (ShFfEntry *)calloc(count, sizeof(ShFfEntry));
    if (!entries) {
        free(dir_raw);
        fclose(fp);
        return -9;
    }

    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *rec = dir_raw + (size_t)i * 17u;
        entries[i].offset = rd_le32(rec);
        memcpy(entries[i].name, rec + 4, 13);
        entries[i].name[13] = '\0';
    }
    free(dir_raw);

    /* Compute entry sizes and verify RIFF magic for each entry */
    for (uint32_t i = 0; i < count; ++i) {
        uint64_t start = entries[i].offset;
        uint64_t end   = (i + 1u < count) ? (uint64_t)entries[i + 1u].offset : (uint64_t)fsz;
        if (start > (uint64_t)fsz || end < start) {
            free(entries);
            fclose(fp);
            return -10;
        }
        entries[i].size = (uint32_t)(end - start);
        if (entries[i].size >= 12) {
            uint8_t magic[12];
            if (_fseeki64(fp, (long long)start, SEEK_SET) == 0 &&
                fread(magic, 1, 12, fp) == 12 &&
                memcmp(magic, "RIFF", 4) == 0 &&
                memcmp(magic + 8, "WAVE", 4) == 0) {
                entries[i].is_wav = 1;
            }
        }
    }
    fclose(fp);

    size_t plen = strlen(path) + 1u;
    out_arch->path = (char *)malloc(plen);
    if (!out_arch->path) {
        free(entries);
        return -11;
    }
    memcpy(out_arch->path, path, plen);
    out_arch->file_size   = (uint64_t)fsz;
    out_arch->entries     = entries;
    out_arch->entry_count = count;
    return 0;
}

int sh_ff_read_entry(const ShFfArchive *arch, size_t index, uint8_t **out_buf, size_t *out_len) {
    if (!arch || !out_buf || !out_len || index >= arch->entry_count) return -1;
    const ShFfEntry *e = &arch->entries[index];
    FILE *fp = fopen(arch->path, "rb");
    if (!fp) return -2;
    if (_fseeki64(fp, (long long)e->offset, SEEK_SET) != 0) {
        fclose(fp);
        return -3;
    }
    uint8_t *buf = (uint8_t *)malloc(e->size > 0 ? e->size : 1u);
    if (!buf) {
        fclose(fp);
        return -4;
    }
    if (e->size > 0 && fread(buf, 1, e->size, fp) != e->size) {
        free(buf);
        fclose(fp);
        return -5;
    }
    fclose(fp);
    *out_buf = buf;
    *out_len = e->size;
    return 0;
}

int sh_ff_find_entry(const ShFfArchive *arch, const char *name_ci, size_t *out_index) {
    if (!arch || !name_ci) return -1;
    for (size_t i = 0; i < arch->entry_count; ++i) {
        if (str_ieq(arch->entries[i].name, name_ci)) {
            if (out_index) *out_index = i;
            return 0;
        }
    }
    return -2;
}

void sh_ff_close(ShFfArchive *arch) {
    if (!arch) return;
    free(arch->path);
    free(arch->entries);
    memset(arch, 0, sizeof(*arch));
}

/* =========================================================================
 * .FRM Sound Effect Bank (Back-to-back RIFF WAVE chunks)
 * ========================================================================= */

int sh_frm_load_file(const char *path, ShFrmBank *out_bank) {
    if (!path || !out_bank) return -1;
    memset(out_bank, 0, sizeof(*out_bank));

    FILE *fp = fopen(path, "rb");
    if (!fp) return -2;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return -3; }
    long sz = ftell(fp);
    if (sz <= 0) { fclose(fp); return -4; }
    rewind(fp);

    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) { fclose(fp); return -5; }
    if (fread(buf, 1, (size_t)sz, fp) != (size_t)sz) {
        free(buf);
        fclose(fp);
        return -6;
    }
    fclose(fp);

    /* Pass 1: count RIFF chunks */
    size_t pos = 0;
    size_t cnt = 0;
    while (pos + 12 <= (size_t)sz) {
        if (memcmp(buf + pos, "RIFF", 4) != 0) break;
        uint32_t rsz = rd_le32(buf + pos + 4);
        if ((uint64_t)rsz + 8u > (uint64_t)((size_t)sz - pos)) break;
        size_t total = (size_t)rsz + 8u;
        cnt++;
        pos += total;
    }
    if (cnt == 0) {
        free(buf);
        return -7;
    }

    ShFrmEntry *entries = (ShFrmEntry *)calloc(cnt, sizeof(ShFrmEntry));
    if (!entries) {
        free(buf);
        return -8;
    }

    pos = 0;
    size_t idx = 0;
    while (pos + 12 <= (size_t)sz && idx < cnt) {
        if (memcmp(buf + pos, "RIFF", 4) != 0) break;
        uint32_t rsz = rd_le32(buf + pos + 4);
        if ((uint64_t)rsz + 8u > (uint64_t)((size_t)sz - pos)) break;
        size_t total = (size_t)rsz + 8u;

        entries[idx].offset = (uint32_t)pos;
        entries[idx].size   = (uint32_t)total;
        if (sh_wav_parse_mem(buf + pos, total, &entries[idx].wav) != 0) {
            free(entries);
            free(buf);
            return -9;
        }
        idx++;
        pos += total;
    }

    out_bank->raw_data    = buf;
    out_bank->raw_size    = (size_t)sz;
    out_bank->entries     = entries;
    out_bank->entry_count = idx;
    return 0;
}

void sh_frm_free(ShFrmBank *bank) {
    if (!bank) return;
    free(bank->entries);
    free(bank->raw_data);
    memset(bank, 0, sizeof(*bank));
}
