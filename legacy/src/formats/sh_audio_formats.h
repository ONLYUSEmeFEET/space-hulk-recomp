#ifndef SH_AUDIO_FORMATS_H
#define SH_AUDIO_FORMATS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ShWavInfo {
    uint16_t       audio_format; /* 1 = PCM */
    uint16_t       channels;
    uint32_t       sample_rate;
    uint16_t       bits_per_sample;
    const uint8_t *pcm_data;
    uint32_t       pcm_size;
} ShWavInfo;

typedef struct ShFfEntry {
    char     name[16];
    uint32_t offset;
    uint32_t size;
    int      is_wav;
} ShFfEntry;

typedef struct ShFfArchive {
    char      *path;
    uint64_t   file_size;
    ShFfEntry *entries;
    size_t     entry_count;
} ShFfArchive;

typedef struct ShFrmEntry {
    uint32_t  offset;
    uint32_t  size;
    ShWavInfo wav;
} ShFrmEntry;

typedef struct ShFrmBank {
    uint8_t    *raw_data;
    size_t      raw_size;
    ShFrmEntry *entries;
    size_t      entry_count;
} ShFrmBank;

/* Parse an in-memory RIFF WAVE header and locate its PCM data chunk. */
int sh_wav_parse_mem(const uint8_t *buf, size_t len, ShWavInfo *out_wav);

/* Open a .FF archive (reads only directory index, does not load 181 MB MUSIC.FF into RAM). */
int  sh_ff_open(const char *path, ShFfArchive *out_arch);
int  sh_ff_read_entry(const ShFfArchive *arch, size_t index, uint8_t **out_buf, size_t *out_len);
int  sh_ff_find_entry(const ShFfArchive *arch, const char *name_ci, size_t *out_index);
void sh_ff_close(ShFfArchive *arch);

/* Load a .FRM concatenated RIFF WAVE SFX bank (FRONTFX.FRM / HULKFX.FRM). */
int  sh_frm_load_file(const char *path, ShFrmBank *out_bank);
void sh_frm_free(ShFrmBank *bank);

#ifdef __cplusplus
}
#endif

#endif /* SH_AUDIO_FORMATS_H */
