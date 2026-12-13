/*
 * enh_texcache.h - OpenGL 3.3 Core cache for 1996 .CCB / .CEL 8-bit indexed textures
 *                  and per-frame 256-byte PLUT atlas.
 */
#ifndef SH_ENH_TEXCACHE_H
#define SH_ENH_TEXCACHE_H

#include "enh/gl_loader.h"
#include <stdint.h>

/* Initialize GL resources for texture cache and per-frame PLUT atlas. */
void enh_texcache_init(void);

/* Invalidate all cached cel textures (call on mission load / scene init / GL shutdown). */
void enh_texcache_clear(void);

/* Tear down all OpenGL textures owned by the cache. */
void enh_texcache_shutdown(void);

/* Look up or upload a cel pixel buffer as a GL_R8 texture.
 * Handles 8bpp and packed 1..7bpp formats cleanly. Returns GL texture handle (0 on error). */
GLuint enh_texcache_get(const uint8_t *pdat, int w, int h, int pitch, int bpp);

/* Same as enh_texcache_get, with optional force_upload=1 for dynamic per-frame buffers (TGV). */
GLuint enh_texcache_get_ex(const uint8_t *pdat, int w, int h, int pitch, int bpp, int force_upload);

/* Begin a new frame's PLUT atlas (resets row count to 0). */
void enh_plut_begin_frame(void);

/* Add a 256-byte PLUT pointer to this frame's atlas (deduplicated by VA).
 * Returns the atlas row index (0..255). */
int enh_plut_intern(const uint8_t *plut);

/* Upload the frame's PLUT atlas texture to GL_TEXTURE_2D (256 x N, GL_R8) and return its handle. */
GLuint enh_plut_upload_and_get(int *out_rows);

#endif /* SH_ENH_TEXCACHE_H */
