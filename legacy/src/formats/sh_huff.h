#ifndef SH_HUFF_H
#define SH_HUFF_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ShHuffChunk {
    const uint8_t *compressed;   /* Points right after 8-byte "HUFF" + size header */
    size_t         compressed_size;
    uint32_t       unpacked_size;
} ShHuffChunk;

typedef struct ShHuffArchive {
    uint8_t     *raw_data;
    size_t       raw_size;
    ShHuffChunk *chunks;
    size_t       chunk_count;
} ShHuffArchive;

/* Decompress a single LZHUF payload (starting at 4-byte BE unpacked size).
 * Matches HULKW95.EXE 0x00417F20 / 0x00417DB0.
 * Returns 0 on success and sets *out_size. */
int sh_huff_decompress(const uint8_t *src, size_t src_len,
                       uint8_t *dst, size_t dst_cap, size_t *out_size);

/* Parse a MISSIONS.HUF archive buffer (matches HULKW95.EXE 0x00416F30).
 * Copies nothing if loaded via sh_huff_archive_load_file (owns buffer). */
int  sh_huff_archive_load_file(const char *path, ShHuffArchive *out_arch);
void sh_huff_archive_free(ShHuffArchive *arch);

#ifdef __cplusplus
}
#endif

#endif /* SH_HUFF_H */
