#ifndef SH_GFX_FORMATS_H
#define SH_GFX_FORMATS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ShPalette256 {
    uint8_t rgb[256][3];
} ShPalette256;

typedef struct ShIndexedImage {
    uint32_t     width;
    uint32_t     height;
    uint8_t     *pixels; /* width * height 8-bit indices */
    ShPalette256 palette;
    int          has_palette;
} ShIndexedImage;

typedef struct ShCcbFrame {
    uint32_t width;
    uint32_t height;
    uint32_t flags;
    uint8_t  plut[256];
    uint8_t *pixels; /* width * height 8-bit indices */
} ShCcbFrame;

typedef struct ShCcbSpriteBank {
    ShCcbFrame *frames;
    size_t      frame_count;
    int         is_tgv_stream; /* Set to 1 for files like CA/CLOSEA.CCB starting with 'kVGT' */
} ShCcbSpriteBank;

typedef struct ShPalLut {
    uint8_t *data;
    size_t   size; /* 65536 (.BLC/.LUC), 8192 (.BRT/.WHT), or 3584 (.SCN) */
} ShPalLut;

typedef struct ShTgvChunkInfo {
    uint32_t tag;    /* LE FourCC: '1SNh', '1SNd', 'kVGT', 'fVGT' */
    size_t   offset;
    uint32_t size;
} ShTgvChunkInfo;

typedef struct ShTgvStream {
    uint8_t        *raw_data;
    size_t          raw_size;
    ShTgvChunkInfo *chunks;
    size_t          chunk_count;
    uint16_t        width;
    uint16_t        height;
    int             has_audio;
    uint32_t        audio_rate;
    uint8_t         audio_channels;
    uint8_t         audio_bits_bytes;
    uint8_t         audio_compression;
    uint32_t        audio_total_samples;
    /* Current decoded frame buffer (width * height) + active palette */
    uint8_t        *frame_cur;
    uint8_t        *frame_prev;
    ShPalette256    palette;
    /* EACS IMA ADPCM decoder state (left/right predictors & step indices) */
    int32_t         adpcm_pred[2];
    int32_t         adpcm_step[2];
} ShTgvStream;

/* Decode an EA IFF ILBM (.LBM) image from disk or memory. */
int  sh_lbm_decode_mem(const uint8_t *buf, size_t len, ShIndexedImage *out_img);
int  sh_lbm_load_file(const char *path, ShIndexedImage *out_img);
void sh_indexed_image_free(ShIndexedImage *img);

/* Decode a PC .CCB / .CEL multi-frame sprite bank (handles 0-byte stubs & flags 'kVGT'). */
int  sh_ccb_decode_mem(const uint8_t *buf, size_t len, ShCcbSpriteBank *out_bank);
int  sh_ccb_load_file(const char *path, ShCcbSpriteBank *out_bank);
void sh_ccb_bank_free(ShCcbSpriteBank *bank);

/* Load a palette/lighting lookup table (.BLC, .LUC, .BRT, .WHT, .SCN). */
int  sh_pal_lut_load_file(const char *path, size_t expected_size, ShPalLut *out_lut);
void sh_pal_lut_free(ShPalLut *lut);

/* Open and decode EA .TGV streams (including CA/CLOSEA.CCB and Saturn CREDITS.TGV). */
int  sh_tgv_open_file(const char *path, ShTgvStream *out_tgv);
int  sh_tgv_decode_video_chunk(ShTgvStream *tgv, size_t chunk_index);
/* Decode all 1SNd audio chunks in a .TGV into a contiguous stereo S16 PCM buffer (caller frees *out_pcm). */
int  sh_tgv_decode_all_audio(ShTgvStream *tgv, int16_t **out_pcm, uint32_t *out_frames, uint32_t *out_rate);
void sh_tgv_close(ShTgvStream *tgv);

#ifdef __cplusplus
}
#endif

#endif /* SH_GFX_FORMATS_H */
