#ifndef SH_MIS_H
#define SH_MIS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SH_MIS_PC_SIZE        74796u /* 0x1242C: PC Win95 retail .MIS size */
#define SH_MIS_CONSOLE_SIZE   74900u /* 0x12494: 3DO / Saturn / PS1 retail .MIS size */
#define SH_MIS_GRID_MAX_CELLS 7500u  /* 30,000 B / 4 B = 7,500 u32 cells per grid plane */

/* Exact byte offsets verified in docs/reverse_engineering/03_hulkdata_mission_format.md
 * and 07_engine_subsystems_and_renderer.md against HULKW95.EXE 0x00460500..0x0047292C. */
#define SH_MIS_OFF_WIDTH      0x0000Cu
#define SH_MIS_OFF_HEIGHT     0x00010u
#define SH_MIS_OFF_GRID1      0x00018u /* Primary tile & passability plane (u32[7500]) */
#define SH_MIS_OFF_GRID2      0x07548u /* Wall-face texture nibbles & lighting plane (u32[7500]) */
#define SH_MIS_OFF_DOORS      0x0EA78u /* HulkDoor[40] (36 B each) */
#define SH_MIS_OFF_ENTRIES    0x0F040u /* EntryPoint[15] (28 B each) */
#define SH_MIS_OFF_OBJECTIVES 0x0F1E8u /* Objective[12] (28 B each) */
#define SH_MIS_OFF_TERMS      0x11B08u /* Terminator[10] (184 B each) */
#define SH_MIS_OFF_OBJECTS    0x12240u /* Object[10] (40 B each) */
#define SH_MIS_OFF_WALLSET    0x12420u /* Wallset ID (1..16) */
#define SH_MIS_OFF_FLAGS      0x12428u /* Tail mission metadata flags */

typedef struct ShMissionBinary {
    uint32_t width;
    uint32_t height;
    uint32_t wallset_id;
    uint32_t mission_flags;
    uint8_t  raw[SH_MIS_PC_SIZE]; /* Lossless 74,796-byte canonical PC representation */
} ShMissionBinary;

/* Load a PC Win95 74,796-byte .MIS file from disk or memory buffer. */
int sh_mis_parse_pc(const uint8_t *buf, size_t len, ShMissionBinary *out_mis);
int sh_mis_load_file(const char *path, ShMissionBinary *out_mis);

/* Serialize back to canonical 74,796-byte PC .MIS buffer (round-trip lossless). */
int sh_mis_serialize_pc(const ShMissionBinary *mis, uint8_t *out_buf, size_t out_cap);

#ifdef __cplusplus
}
#endif

#endif /* SH_MIS_H */
