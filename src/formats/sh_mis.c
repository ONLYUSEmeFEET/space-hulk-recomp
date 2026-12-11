/*
 * sh_mis.c – Canonical 74,796-byte (0x1242C) PC Win95 .MIS loader & serializer
 *            matching HULKW95.EXE 0x004154C0 and global buffer 0x00460500..0x0047292C.
 */

#include "sh_mis.h"

#include <stdio.h>
#include <string.h>

static uint32_t read_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void write_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

int sh_mis_parse_pc(const uint8_t *buf, size_t len, ShMissionBinary *out_mis) {
    if (!buf || !out_mis || len != SH_MIS_PC_SIZE) {
        return -1;
    }
    uint32_t w = read_le32(buf + SH_MIS_OFF_WIDTH);
    uint32_t h = read_le32(buf + SH_MIS_OFF_HEIGHT);
    if (w == 0 || h == 0 || (uint64_t)w * (uint64_t)h > (uint64_t)SH_MIS_GRID_MAX_CELLS) {
        return -2;
    }
    if (out_mis->raw != buf) {
        memcpy(out_mis->raw, buf, SH_MIS_PC_SIZE);
    }
    out_mis->width         = w;
    out_mis->height        = h;
    out_mis->wallset_id    = read_le32(out_mis->raw + SH_MIS_OFF_WALLSET);
    out_mis->mission_flags = read_le32(out_mis->raw + SH_MIS_OFF_FLAGS);
    return 0;
}

int sh_mis_load_file(const char *path, ShMissionBinary *out_mis) {
    if (!path || !out_mis) {
        return -1;
    }
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return -2;
    }
    size_t got = fread(out_mis->raw, 1, SH_MIS_PC_SIZE, fp);
    int extra = fgetc(fp);
    fclose(fp);
    if (got != SH_MIS_PC_SIZE || extra != EOF) {
        return -3;
    }
    return sh_mis_parse_pc(out_mis->raw, SH_MIS_PC_SIZE, out_mis);
}

int sh_mis_serialize_pc(const ShMissionBinary *mis, uint8_t *out_buf, size_t out_cap) {
    if (!mis || !out_buf || out_cap < SH_MIS_PC_SIZE) {
        return -1;
    }
    memcpy(out_buf, mis->raw, SH_MIS_PC_SIZE);
    write_le32(out_buf + SH_MIS_OFF_WIDTH,   mis->width);
    write_le32(out_buf + SH_MIS_OFF_HEIGHT,  mis->height);
    write_le32(out_buf + SH_MIS_OFF_WALLSET, mis->wallset_id);
    write_le32(out_buf + SH_MIS_OFF_FLAGS,   mis->mission_flags);
    return 0;
}
