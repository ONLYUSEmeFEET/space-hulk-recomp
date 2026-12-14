/*
 * tgv_video.c - Phase 2 Batch 10D: TGVVideo subsystem (27/27 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"
#include "host/host_config.h"
#include "host/shims.h"

#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void    (__stdcall *fn_sleep_t)(DWORD ms);
typedef void    (__cdecl *fn_void_t)(void);
typedef void   *(__cdecl *fn_mem_alloc_t)(size_t sz, uint32_t flags);
typedef void    (__cdecl *fn_mem_free_t)(void *p);
typedef void    (__cdecl *fn_audio_push_t)(const void *buf, uint32_t size);
typedef void    (__cdecl *fn_adpcm_mono_t)(uint32_t idx, const uint8_t *src, int16_t *dst, int32_t count, int32_t *pred, int32_t *step);
typedef void    (__cdecl *fn_adpcm_stereo_t)(uint32_t idx, const uint8_t *src, int16_t *dst, int32_t count, uint32_t *pred, uint32_t *step);
typedef int32_t (__cdecl *fn_sfx_play_t)(int32_t id, int32_t prio, int32_t x, int32_t y, int32_t vol, int32_t group_id);
typedef void    (__cdecl *fn_str_t)(const char *s);
typedef uint32_t (__cdecl *fn_str_r_u32_t)(const char *s);
typedef void    (__cdecl *fn_ptr_t)(void *p);
typedef void    (__cdecl *fn_i32_t)(int32_t a);
typedef void    (__cdecl *fn_i32_i32_t)(int32_t a, int32_t b);
typedef uint32_t (__cdecl *fn_decomp_t)(const char *src, uint8_t *dst);
typedef void   *(__cdecl *fn_load_alloc_t)(const char *path, uint32_t *out_sz, uint32_t flags);

#define CALL_NET_SYNC_RESET ((fn_void_t)SH_FN(0x00419D80u))
#define CALL_MEM_ALLOC      ((fn_mem_alloc_t)SH_FN(0x004299E0u))
#define CALL_MEM_FREE       ((fn_mem_free_t)SH_FN(0x00429B00u))
#define CALL_AUDIO_PUSH     ((fn_audio_push_t)SH_FN(0x004018B0u))
#define CALL_ADPCM_MONO     ((fn_adpcm_mono_t)SH_FN(0x00438304u))
#define CALL_ADPCM_STEREO   ((fn_adpcm_stereo_t)SH_FN(0x004383B5u))
#define CALL_INPUT_FLUSH    ((fn_void_t)SH_FN(0x00427090u))
#define CALL_SFX_PLAY       ((fn_sfx_play_t)SH_FN(0x0040AA50u))
#define CALL_TGV_PRELOAD    ((fn_str_t)SH_FN(0x004076D0u))
#define CALL_TGV_PLAY_PRE   ((fn_void_t)SH_FN(0x00407780u))
#define CALL_TGV_PLAY_PATH  ((fn_str_r_u32_t)SH_FN(0x00407650u))
#define CALL_TGV_BLIT_SURF  ((fn_ptr_t)SH_FN(0x00408CB0u))
#define CALL_DDRAW_FLIP     ((fn_void_t)SH_FN(0x00404300u))
#define CALL_PAL_FADE       ((fn_i32_i32_t)SH_FN(0x004174B0u))
#define CALL_TGV_PRESENT    ((fn_i32_t)SH_FN(0x00408E50u))
#define CALL_DECOMPRESS     ((fn_decomp_t)SH_FN(0x004068C0u))
#define CALL_LOAD_ALLOC     ((fn_load_alloc_t)SH_FN(0x00429780u))

static void tgv_sleep(DWORD ms) {
    static fn_sleep_t s_sleep = NULL;
    if (s_sleep == NULL) {
        s_sleep = (fn_sleep_t)shim_resolve("KERNEL32.dll", "Sleep", 0, NULL);
    }
    s_sleep(ms);
}

static uint32_t *__cdecl reimpl_TGV_GetNextVideoChunk(void);
static char     *__cdecl reimpl_TGV_GetNextAudioChunk(void);
static void      __cdecl reimpl_TGV_AdvanceVideoCursor(void);
static void      __cdecl reimpl_TGV_AdvanceAudioCursor(void);
static uint8_t   __cdecl reimpl_TGV_CheckSkipInput(void);
static uint32_t  __cdecl reimpl_TGV_ReadLittleEndianUInt(const uint32_t *p, int32_t nbytes);
static uint32_t  __cdecl reimpl_TGV_DecodeFrame(uint32_t *ctx, const uint32_t *chunk);
static uint8_t   __cdecl reimpl_TGV_DecodeInterFrame(int32_t *ctx, const uint8_t *chunk);
static void      __cdecl reimpl_TGV_UnpackSignedBits(int32_t *dst, const uint8_t *src, int32_t count, int32_t bits);
static void      __cdecl reimpl_TGV_UnpackUnsignedBits(uint32_t *dst, const uint8_t *src, int32_t count, int32_t bits);
static void      __cdecl reimpl_TGV_ExpandPackedCodebook(const uint8_t *src, uint8_t *dst, int32_t count);
static void      __cdecl reimpl_TGV_ReconstructBlocks4x4(int32_t *ctx);
static uint32_t  __cdecl reimpl_TGV_DecodeKeyFrame(uint32_t *ctx, const uint8_t *chunk);
static void      __cdecl reimpl_TGV_Rewind(uint32_t *player);

/* @va 0x00401000 @name TGV_InitStreamBuffer @status VERIFIED_AB */
static void __cdecl reimpl_TGV_InitStreamBuffer(void) {
    uint8_t *buf = (uint8_t *)CALL_MEM_ALLOC(0x59000u, 0x80000000u);
    G_SET_PTR(0x004A50A8u, buf);
    if (buf == NULL) {
        CALL_NET_SYNC_RESET();
    }
    G_SET_PTR(0x004A5118u, buf + 0x40000);
    G_SET_PTR(0x004A50B8u, buf);
    G_SET_PTR(0x004A50B0u, buf);
    G_SET_PTR(0x004A50E4u, buf);
    G_U32(0x004A508Cu) = 0;
    G_U32(0x004A50BCu) = 0;
    G_U32(0x004A5088u) = 0;
    G_U8(0x004A5115u) = 0;
    G_U32(0x004A511Cu) = 0;
}
AB_WRAP_V0(0x00401000u, TGV_InitStreamBuffer)

/* @va 0x00401200 @name TGV_PrebufferChunks @status VERIFIED_AB */
static int8_t __cdecl reimpl_TGV_PrebufferChunks(int32_t min_chunks) {
    for (;;) {
        if (reimpl_TGV_CheckSkipInput() != 0) {
            G_U32(0x004A4290u) = 2;
            return 0;
        }
        int32_t aud_cnt = 0;
        int32_t vid_cnt = 0;
        const char *p = (const char *)G_PTR(0x004A50E4u);
        const char *wr = (const char *)G_PTR(0x004A50B8u);
        while (p + 8 < wr) {
            if (p[0] == '1') aud_cnt++;
            if (p[3] == 'T') vid_cnt++;
            p += *(const int32_t *)(p + 4);
        }
        if (aud_cnt >= min_chunks || vid_cnt >= min_chunks) {
            return (int8_t)(aud_cnt != 0 ? 1 : 0);
        }
        tgv_sleep(200);
    }
}
AB_WRAP_R1(0x00401200u, TGV_PrebufferChunks, int8_t, int32_t)

/* @va 0x00401780 @name TGV_DecodeNextAudioChunk @status VERIFIED_AB */
static int8_t __cdecl reimpl_TGV_DecodeNextAudioChunk(void) {
    if (G_U8(0x004A5100u) != 0) return (int8_t)G_U8(0x004A5100u);

    char *chunk = reimpl_TGV_GetNextAudioChunk();
    if (chunk == (char *)(uintptr_t)0xFFFFFFFFu) return 1;

    uint32_t shift = G_U32(0x004A50C0u);
    uint8_t *raw = (uint8_t *)G_PTR(0x004A5080u);
    uint32_t len = G_U32(0x004A510Cu);

    if (shift == 0) {
        if (G_U8(0x004A5108u) != 0 && len != 0) {
            for (uint32_t i = 0; i < len; i++) {
                raw[i] = (uint8_t)(0x80u - raw[i]);
            }
        }
        if (G_U8(0x004A50F8u) != 0 && len != 0) {
            for (uint32_t i = 0; i < len; i += 2) {
                uint8_t tmp = raw[i];
                raw[i] = raw[i + 1];
                raw[i + 1] = tmp;
            }
        }
        CALL_AUDIO_PUSH(raw, len);
    } else {
        size_t pcm_sz = (size_t)(len << (shift & 31u));
        int16_t *pcm = (int16_t *)CALL_MEM_ALLOC(pcm_sz, 0x80000000u);
        if (G_I32(0x004A507Cu) == 0) {
            CALL_ADPCM_MONO(0u, raw, pcm, (int32_t)len,
                            (int32_t *)(uintptr_t)0x004A50C4u,
                            (int32_t *)(uintptr_t)0x004A50F4u);
        } else {
            CALL_ADPCM_STEREO(0u, raw, pcm, (int32_t)len,
                              (uint32_t *)(uintptr_t)0x004A50C4u,
                              (uint32_t *)(uintptr_t)0x004A50F4u);
        }
        CALL_AUDIO_PUSH(pcm, (uint32_t)pcm_sz);
        CALL_MEM_FREE(pcm);
    }

    reimpl_TGV_AdvanceAudioCursor();
    G_U32(0x004A5088u) += 1u;
    return 0;
}
AB_WRAP_R0(0x00401780u, TGV_DecodeNextAudioChunk, int8_t)

/* @va 0x00401BD0 @name TGV_GetNextVideoChunk @status VERIFIED_AB */
static uint32_t * __cdecl reimpl_TGV_GetNextVideoChunk(void) {
    for (;;) {
        uint8_t *wr  = (uint8_t *)G_PTR(0x004A50B8u);
        uint8_t *cur = (uint8_t *)G_PTR(0x004A50B0u);
        uint8_t *end = (uint8_t *)G_PTR(0x004A5118u);
        uint8_t *base = (uint8_t *)G_PTR(0x004A50A8u);
        int ready = 0;

        if (wr < cur || cur + 8 < wr) {
            uint8_t *next = cur + *(const int32_t *)(cur + 4);
            if (next < end) {
                if (wr < cur || next < wr) ready = 1;
            } else if (next - 0x40000 < wr && wr < cur) {
                size_t wrap_sz = (size_t)((next - 0x40000) - base);
                memcpy(end, base, wrap_sz);
                ready = 1;
            }
        }

        if (ready) {
            if (cur[3] == 'T') return (uint32_t *)cur;
            cur += *(const int32_t *)(cur + 4);
            if (cur >= end) cur -= 0x40000;
            G_SET_PTR(0x004A50B0u, cur);
        } else {
            if (G_U8(0x004A5114u) != 0) return (uint32_t *)(uintptr_t)0xFFFFFFFFu;
            tgv_sleep(3);
        }
    }
}
AB_WRAP_R0(0x00401BD0u, TGV_GetNextVideoChunk, uint32_t *)

/* @va 0x00401CD0 @name TGV_GetNextAudioChunk @status VERIFIED_AB */
static char * __cdecl reimpl_TGV_GetNextAudioChunk(void) {
    for (;;) {
        while (G_I32(0x0049EB88u) == 0 && G_U8(0x0045B104u) == 0) {
            tgv_sleep(1000);
        }
        if (G_U8(0x004A511Du) != 0) return (char *)(uintptr_t)0xFFFFFFFFu;

        uint8_t *wr   = (uint8_t *)G_PTR(0x004A50B8u);
        uint8_t *cur  = (uint8_t *)G_PTR(0x004A50E4u);
        uint8_t *end  = (uint8_t *)G_PTR(0x004A5118u);
        uint8_t *base = (uint8_t *)G_PTR(0x004A50A8u);
        int ready = 0;

        if (wr < cur || cur + 8 < wr) {
            uint8_t *next = cur + *(const int32_t *)(cur + 4);
            if (next < end) {
                if (wr < cur || next < wr) ready = 1;
            } else if (next - 0x40000 < wr && wr < cur) {
                size_t wrap_sz = (size_t)((next - 0x40000) - base);
                memcpy(end, base, wrap_sz);
                ready = 1;
            }
        }

        if (ready) {
            if (cur[0] == '1') {
                if (cur[3] != 'd' && cur[3] != 'h') {
                    return (char *)(uintptr_t)0xFFFFFFFFu;
                }
                G_SET_PTR(0x004A5080u, cur + 8);
                G_I32(0x004A510Cu) = *(const int32_t *)(cur + 4) - 8;
                return (char *)cur;
            }
            cur += *(const int32_t *)(cur + 4);
            if (cur >= end) cur -= 0x40000;
            G_SET_PTR(0x004A50E4u, cur);
        } else {
            if (G_U8(0x004A5114u) != 0) return (char *)(uintptr_t)0xFFFFFFFFu;
            tgv_sleep(3);
        }
    }
}
AB_WRAP_R0(0x00401CD0u, TGV_GetNextAudioChunk, char *)

/* @va 0x00401E50 @name TGV_AdvanceVideoCursor @status VERIFIED_AB */
static void __cdecl reimpl_TGV_AdvanceVideoCursor(void) {
    uint8_t *cur = (uint8_t *)G_PTR(0x004A50B0u);
    cur += *(const int32_t *)(cur + 4);
    if (cur >= (uint8_t *)G_PTR(0x004A5118u)) {
        cur -= 0x40000;
    }
    G_SET_PTR(0x004A50B0u, cur);
    if (G_U8(0x004A428Cu) == 0) {
        G_SET_PTR(0x004A50E4u, cur);
    }
}
AB_WRAP_V0(0x00401E50u, TGV_AdvanceVideoCursor)

/* @va 0x00401E90 @name TGV_AdvanceAudioCursor @status VERIFIED_AB */
static void __cdecl reimpl_TGV_AdvanceAudioCursor(void) {
    uint8_t *cur = (uint8_t *)G_PTR(0x004A50E4u);
    cur += *(const int32_t *)(cur + 4);
    if (cur >= (uint8_t *)G_PTR(0x004A5118u)) {
        cur -= 0x40000;
    }
    G_SET_PTR(0x004A50E4u, cur);
}
AB_WRAP_V0(0x00401E90u, TGV_AdvanceAudioCursor)

/* @va 0x004079A0 @name TGV_CheckSkipInput @status VERIFIED_AB */
static uint8_t __cdecl reimpl_TGV_CheckSkipInput(void) {
    if (!g_host.deterministic && !g_host.replay_path[0] && g_cfg.skip_fmv) {
        G_U32(0x004A4264u) = 0x200u;
        G_U32(0x0045B1E4u) = 1;
        return 1;
    }
    if (G_U32(0x0045B1E4u) != 0) return 1;
    uint32_t in_mask = G_U32(0x004734B8u);
    if ((in_mask & 0x601u) != 0) {
        G_U32(0x004A4264u) = in_mask;
        CALL_INPUT_FLUSH();
        CALL_SFX_PLAY(0x22, 100, 0, 0, 0x6000, 0);
        G_U32(0x0045B1E4u) = 1;
        return 1;
    }
    return 0;
}
AB_WRAP_R0(0x004079A0u, TGV_CheckSkipInput, uint8_t)

/* @va 0x004079F0 @name TGV_InitDecoderContext @status VERIFIED_AB */
static uint8_t __cdecl reimpl_TGV_InitDecoderContext(void) {
    uint32_t *ctx = (uint32_t *)(uintptr_t)0x004A42A0u;
    G_SET_PTR(0x004A45E4u, ctx);
    memset(ctx, 0, 0xD1u * 4u);
    ctx[10] = G_U32(0x004A23F8u);
    ctx[11] = G_U32(0x004A23FCu);
    ctx[13] = G_U32(0x004A2404u);
    ctx[12] = G_U32(0x004A2400u);
    if (ctx[10] != 0 && ctx[11] != 0 && ctx[13] != 0 && ctx[12] != 0) {
        return 1;
    }
    CALL_NET_SYNC_RESET();
    return 0;
}
AB_WRAP_R0(0x004079F0u, TGV_InitDecoderContext, uint8_t)

/* @va 0x00407A80 @name TGV_DecodeNextFrame @status VERIFIED_AB */
static int32_t __cdecl reimpl_TGV_DecodeNextFrame(int32_t skip_cnt) {
    int32_t decoded = 0;
    G_U32(0x00483BB8u) = 0;
    do {
        uint32_t *chunk = reimpl_TGV_GetNextVideoChunk();
        if (chunk == (uint32_t *)(uintptr_t)0xFFFFFFFFu) {
            G_U8(0x004A506Cu) = 1;
        } else if (chunk != NULL) {
            uint32_t tag = reimpl_TGV_ReadLittleEndianUInt(chunk, 4);
            if (tag == 0x54475666u) { /* fVGT */
                if (skip_cnt == 0) {
                    decoded++;
                    G_U32(0x00483BB8u) = reimpl_TGV_DecodeFrame((uint32_t *)G_PTR(0x004A45E4u), chunk);
                } else {
                    skip_cnt--;
                    decoded++;
                }
            } else if (tag == 0x5447566Bu) { /* kVGT */
                decoded++;
                skip_cnt = 0;
                G_U32(0x004838A8u) = 1;
                G_U32(0x00483BB8u) = reimpl_TGV_DecodeFrame((uint32_t *)G_PTR(0x004A45E4u), chunk);
            }
            reimpl_TGV_AdvanceVideoCursor();
        }
    } while (G_U32(0x00483BB8u) == 0 && G_U8(0x004A506Cu) == 0 && skip_cnt != 0);
    return decoded;
}
AB_WRAP_R1(0x00407A80u, TGV_DecodeNextFrame, int32_t, int32_t)

/* @va 0x00408A60 @name TGV_PreloadNamedMovie @status VERIFIED_AB */
static void __cdecl reimpl_TGV_PreloadNamedMovie(const char *name) {
    G_U32(0x0045B1E4u) = 0;
    char *dst = (char *)(uintptr_t)0x00483BC8u;
    if (G_U8(0x004A309Eu) == 0) {
        memcpy(dst, (const void *)(uintptr_t)0x0045B2F8u, 18);
    } else {
        memcpy(dst, (const void *)(uintptr_t)0x0045B30Cu, 14);
    }
    strcat(dst, name);
    strcat(dst, (const char *)(uintptr_t)0x0045B2F0u);
    G_U32(0x004A4264u) = 0;
    CALL_TGV_PRELOAD(dst);
}
AB_WRAP_V1(0x00408A60u, TGV_PreloadNamedMovie, const char *)

/* @va 0x00408B50 @name TGV_PlayPreloadedMovie @status VERIFIED_AB */
static uint8_t __cdecl reimpl_TGV_PlayPreloadedMovie(void) {
    CALL_TGV_PLAY_PRE();
    return G_U8(0x0045B1E4u);
}
AB_WRAP_R0(0x00408B50u, TGV_PlayPreloadedMovie, uint8_t)

/* @va 0x00408B60 @name TGV_GetLoadState @status VERIFIED_AB */
static uint8_t __cdecl reimpl_TGV_GetLoadState(void) {
    return (uint8_t)G_U32(0x004A4290u);
}
AB_WRAP_R0(0x00408B60u, TGV_GetLoadState, uint8_t)

/* @va 0x00408B70 @name TGV_PlayNamedMovie @status VERIFIED_AB */
static uint8_t __cdecl reimpl_TGV_PlayNamedMovie(const char *name, int8_t fade_out) {
    if (!g_host.deterministic && !g_host.replay_path[0] && g_cfg.skip_fmv) {
        G_U32(0x0045B1E4u) = 1;
        G_U8(0x0045D4A4u) = 1;
        G_U32(0x004A4264u) = 0x200u;
        return 1;
    }
    G_U32(0x0045B1E4u) = 0;
    G_U8(0x0045D4A4u) = 1;
    char *dst = (char *)(uintptr_t)0x00483C18u;
    if (G_U8(0x004A309Eu) == 0) {
        memcpy(dst, (const void *)(uintptr_t)0x0045B2F8u, 18);
    } else {
        memcpy(dst, (const void *)(uintptr_t)0x0045B30Cu, 14);
    }
    strcat(dst, name);
    strcat(dst, (const char *)(uintptr_t)0x0045B2F0u);
    CALL_TGV_PLAY_PATH(dst);

    if (fade_out != 0) {
        const uint32_t *ctx = (const uint32_t *)G_PTR(0x004A45E4u);
        void *surf = (ctx[10] == G_U32(0x004A2714u)) ? G_PTR(0x0045F288u) : G_PTR(0x0045F284u);
        CALL_TGV_BLIT_SURF(surf);
        CALL_DDRAW_FLIP();
        CALL_PAL_FADE(0, 0x1F);
        CALL_TGV_PRESENT(0);
    }
    uint8_t skipped = G_U8(0x0045B1E4u);
    G_U8(0x0045D4A4u) = 1;
    return skipped;
}
AB_WRAP_R2(0x00408B70u, TGV_PlayNamedMovie, uint8_t, const char *, int8_t)

/* @va 0x00413DD0 @name TGV_ReadLittleEndianUInt @status VERIFIED_AB */
static uint32_t __cdecl reimpl_TGV_ReadLittleEndianUInt(const uint32_t *p, int32_t nbytes) {
    uint32_t v = *p;
    if (nbytes == 1) v &= 0xFFu;
    if (nbytes == 2) v &= 0xFFFFu;
    if (nbytes == 3) v &= 0xFFFFFFu;
    return v;
}
AB_WRAP_R2(0x00413DD0u, TGV_ReadLittleEndianUInt, uint32_t, const uint32_t *, int32_t)

/* @va 0x00413E30 @name TGV_DecodeFrame @status VERIFIED_AB */
static uint32_t __cdecl reimpl_TGV_DecodeFrame(uint32_t *ctx, const uint32_t *chunk) {
    uint32_t tag = reimpl_TGV_ReadLittleEndianUInt(chunk, 4);
    if (tag == 0x54475666u) {
        reimpl_TGV_DecodeInterFrame((int32_t *)ctx, (const uint8_t *)chunk);
    } else if (tag == 0x5447566Bu) {
        reimpl_TGV_DecodeKeyFrame(ctx, (const uint8_t *)chunk);
    }
    return ctx[10];
}
AB_WRAP_R2(0x00413E30u, TGV_DecodeFrame, uint32_t, uint32_t *, const uint32_t *)

/* @va 0x00413E80 @name TGV_DecodeInterFrame @status VERIFIED_AB */
static uint8_t __cdecl reimpl_TGV_DecodeInterFrame(int32_t *ctx, const uint8_t *chunk) {
    uint8_t ok = 1;
    int32_t w = ctx[0];
    int32_t h = ctx[1];
    int32_t tmp = ctx[11];
    ctx[11] = ctx[10];
    ctx[10] = tmp;

    uint32_t num_mvs   = reimpl_TGV_ReadLittleEndianUInt((const uint32_t *)(chunk + 8), 2);
    uint32_t num_raw   = reimpl_TGV_ReadLittleEndianUInt((const uint32_t *)(chunk + 10), 2);
    uint32_t num_pack  = reimpl_TGV_ReadLittleEndianUInt((const uint32_t *)(chunk + 12), 2);
    uint32_t idx_bits  = reimpl_TGV_ReadLittleEndianUInt((const uint32_t *)(chunk + 14), 2);
    ctx[4] = (int32_t)num_mvs;
    ctx[5] = (int32_t)num_raw;
    ctx[6] = (int32_t)num_pack;
    ctx[7] = (int32_t)idx_bits;

    if (num_mvs != 0) {
        if (ctx[8] < (int32_t)num_mvs) {
            if (ctx[15] != 0) { CALL_MEM_FREE((void *)(uintptr_t)ctx[15]); ctx[15] = 0; ctx[8] = 0; }
            if (ctx[16] != 0) { CALL_MEM_FREE((void *)(uintptr_t)ctx[16]); ctx[16] = 0; }
        }
        if (ctx[15] == 0) {
            ctx[15] = (int32_t)(uintptr_t)CALL_MEM_ALLOC(num_mvs * 8u, 0x80000000u);
            ctx[8] = (int32_t)num_mvs;
        }
        if (ctx[16] == 0) {
            ctx[16] = (int32_t)(uintptr_t)CALL_MEM_ALLOC(num_mvs * 4u, 0x80000000u);
            ctx[8] = (int32_t)num_mvs;
        }
        ok = (uint8_t)(ctx[15] != 0 && ctx[16] != 0);
    }

    int32_t total_cb = (int32_t)(num_pack + num_raw);
    if (total_cb != 0) {
        if (ctx[9] < total_cb && ctx[14] != 0) {
            CALL_MEM_FREE((void *)(uintptr_t)ctx[14]);
            ctx[14] = 0;
        }
        if (ctx[14] == 0) {
            ctx[14] = (int32_t)(uintptr_t)CALL_MEM_ALLOC((size_t)total_cb * 16u, 0x80000000u);
            ctx[9] = total_cb;
            if (ctx[14] == 0) ok = 0;
        }
    }

    if (ok) {
        int32_t mv_bits = (int32_t)(num_mvs * 20u);
        reimpl_TGV_UnpackSignedBits((int32_t *)(uintptr_t)ctx[15], chunk + 0x14, (int32_t)(num_mvs * 2u), 10);
        const int32_t *row_tbl = (const int32_t *)(uintptr_t)ctx[13];
        const int32_t *mvs = (const int32_t *)(uintptr_t)ctx[15];
        int32_t *mv_offs = (int32_t *)(uintptr_t)ctx[16];
        for (uint32_t i = 0; i < num_mvs; i++) {
            mv_offs[i] = row_tbl[h + mvs[i * 2 + 1]] + mvs[i * 2];
        }

        const uint8_t *p = chunk + 0x14 + (((mv_bits + 31) & ~24) >> 3);
        if (num_raw != 0) {
            memcpy((void *)(uintptr_t)ctx[14], p, (size_t)num_raw * 16u);
        }
        p += num_raw * 16u;
        if ((num_pack & 0x1FFFFFFFu) != 0) {
            reimpl_TGV_ExpandPackedCodebook(p, (uint8_t *)(uintptr_t)ctx[14] + num_raw * 16u, (int32_t)num_pack);
        }
        int32_t nblocks = (w * h) >> 4;
        if (((nblocks * (int32_t)idx_bits + 31) & ~24) >> 3 != 0) {
            reimpl_TGV_UnpackUnsignedBits((uint32_t *)(uintptr_t)ctx[12], p + num_pack * 8u, nblocks, (int32_t)idx_bits);
        }
        reimpl_TGV_ReconstructBlocks4x4(ctx);
    }
    return ok;
}
AB_WRAP_R2(0x00413E80u, TGV_DecodeInterFrame, uint8_t, int32_t *, const uint8_t *)

/* @va 0x00414110 @name TGV_UnpackSignedBits @status VERIFIED_AB */
static void __cdecl reimpl_TGV_UnpackSignedBits(int32_t *dst, const uint8_t *src, int32_t count, int32_t bits) {
    if (count <= 0) return;
    int32_t *out = dst + count;
    int32_t bitpos = (count - 1) * bits;
    uint32_t mask = (1u << ((uint32_t)bits & 31u)) - 1u;
    uint32_t sign_bit = 1u << ((uint32_t)(bits - 1) & 31u);
    uint32_t sign_ext = (~0u) << ((uint32_t)bits & 31u);

    do {
        const uint8_t *p = src + (bitpos >> 3);
        uint32_t raw = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
        uint32_t v = (raw >> ((uint32_t)bitpos & 7u)) & mask;
        if ((v & sign_bit) != 0) v |= sign_ext;
        *--out = (int32_t)v;
        bitpos -= bits;
        count--;
    } while (count != 0);
}
AB_WRAP_V4(0x00414110u, TGV_UnpackSignedBits, int32_t *, const uint8_t *, int32_t, int32_t)

/* @va 0x004141B0 @name TGV_UnpackUnsignedBits @status VERIFIED_AB */
static void __cdecl reimpl_TGV_UnpackUnsignedBits(uint32_t *dst, const uint8_t *src, int32_t count, int32_t bits) {
    if (count <= 0) return;
    uint32_t *out = dst + count;
    int32_t bitpos = (count - 1) * bits;
    uint32_t mask = (1u << ((uint32_t)bits & 31u)) - 1u;

    do {
        const uint8_t *p = src + (bitpos >> 3);
        uint32_t raw = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
        *--out = (raw >> ((uint32_t)bitpos & 7u)) & mask;
        bitpos -= bits;
        count--;
    } while (count != 0);
}
AB_WRAP_V4(0x004141B0u, TGV_UnpackUnsignedBits, uint32_t *, const uint8_t *, int32_t, int32_t)

/* @va 0x00414230 @name TGV_ExpandPackedCodebook @status VERIFIED_AB */
static void __cdecl reimpl_TGV_ExpandPackedCodebook(const uint8_t *src, uint8_t *dst, int32_t count) {
    while (count > 0) {
        uint8_t b7 = src[7], b6 = src[6], b5 = src[5], b4 = src[4];
        dst[0]  = src[(b7 >> 6) & 3u];
        dst[1]  = src[(b7 >> 4) & 3u];
        dst[2]  = src[(b7 >> 2) & 3u];
        dst[3]  = src[b7 & 3u];
        dst[4]  = src[(b6 >> 6) & 3u];
        dst[5]  = src[(b6 >> 4) & 3u];
        dst[6]  = src[(b6 >> 2) & 3u];
        dst[7]  = src[b6 & 3u];
        dst[8]  = src[(b5 >> 6) & 3u];
        dst[9]  = src[(b5 >> 4) & 3u];
        dst[10] = src[(b5 >> 2) & 3u];
        dst[11] = src[b5 & 3u];
        dst[12] = src[(b4 >> 6) & 3u];
        dst[13] = src[(b4 >> 4) & 3u];
        dst[14] = src[(b4 >> 2) & 3u];
        dst[15] = src[b4 & 3u];
        src += 8;
        dst += 16;
        count--;
    }
}
AB_WRAP_V3(0x00414230u, TGV_ExpandPackedCodebook, const uint8_t *, uint8_t *, int32_t)

/* @va 0x00414380 @name TGV_ReconstructBlocks4x4 @status VERIFIED_AB */
static void __cdecl reimpl_TGV_ReconstructBlocks4x4(int32_t *ctx) {
    int32_t w = ctx[0];
    int32_t h = ctx[1];
    int32_t num_mvs = ctx[4];
    const int32_t *idx = (const int32_t *)(uintptr_t)ctx[12];
    const int32_t *mv_offs = (const int32_t *)(uintptr_t)ctx[16];
    const uint8_t *cb_base = (const uint8_t *)(uintptr_t)ctx[14];
    int32_t prev_base = ctx[11];
    int32_t cur_base  = ctx[10];
    uint8_t *dst = (uint8_t *)(uintptr_t)(cur_base + 0x10);

    for (int32_t y = 0; y < h; y += 4) {
        uint8_t *row_end = dst + w;
        while (dst < row_end) {
            int32_t code = *idx++;
            if (code < num_mvs) {
                const uint8_t *src = dst + (prev_base - cur_base) + mv_offs[code];
                *(uint32_t *)(dst)         = *(const uint32_t *)(src);
                *(uint32_t *)(dst + w)     = *(const uint32_t *)(src + w);
                *(uint32_t *)(dst + w * 2) = *(const uint32_t *)(src + w * 2);
                *(uint32_t *)(dst + w * 3) = *(const uint32_t *)(src + w * 3);
            } else {
                const uint32_t *cb = (const uint32_t *)(cb_base + (code - num_mvs) * 16);
                *(uint32_t *)(dst)         = cb[0];
                *(uint32_t *)(dst + w)     = cb[1];
                *(uint32_t *)(dst + w * 2) = cb[2];
                *(uint32_t *)(dst + w * 3) = cb[3];
            }
            dst += 4;
        }
        dst += w * 3;
    }
}
AB_WRAP_V1(0x00414380u, TGV_ReconstructBlocks4x4, int32_t *)

/* @va 0x00414430 @name TGV_DecodeKeyFrame @status VERIFIED_AB */
static uint32_t __cdecl reimpl_TGV_DecodeKeyFrame(uint32_t *ctx, const uint8_t *chunk) {
    uint32_t ok = 0;
    uint32_t w = reimpl_TGV_ReadLittleEndianUInt((const uint32_t *)(chunk + 8), 2);
    uint32_t h = reimpl_TGV_ReadLittleEndianUInt((const uint32_t *)(chunk + 10), 2);
    uint32_t f2 = reimpl_TGV_ReadLittleEndianUInt((const uint32_t *)(chunk + 12), 2);
    uint32_t ncolors = reimpl_TGV_ReadLittleEndianUInt((const uint32_t *)(chunk + 14), 2);
    ctx[0] = w;
    ctx[1] = h;
    ctx[2] = f2;
    ctx[3] = ncolors;

    if (G_U8(0x0045D4A4u) != 0) {
        if ((int32_t)ncolors > 0) {
            const uint8_t *pal_in = chunk + 0x14;
            uint8_t *p1 = (uint8_t *)(uintptr_t)0x0049BCB0u;
            uint8_t *p2 = (uint8_t *)(uintptr_t)0x004A1FD0u;
            for (uint32_t i = 0; i < ncolors; i++) {
                p1[i * 4 + 0] = p2[i * 4 + 0] = pal_in[i * 3 + 0];
                p1[i * 4 + 1] = p2[i * 4 + 1] = pal_in[i * 3 + 1];
                p1[i * 4 + 2] = p2[i * 4 + 2] = pal_in[i * 3 + 2];
            }
        }
        G_U8(0x004A23CEu) = 0xFFu;
        G_U8(0x004A23CDu) = 0xFFu;
        G_U8(0x004A23CCu) = 0xFFu;
        G_U8(0x0049C0AEu) = 0xFFu;
        G_U8(0x0049C0ADu) = 0xFFu;
        G_U8(0x0049C0ACu) = 0xFFu;
        G_U32(0x0045DF50u) = 1;
        G_U32(0x0045DF54u) = 0;
        G_U8(0x0045D4A4u) = 0;
    }

    if (ctx[10] != 0 && ctx[11] != 0 && ctx[13] != 0 && ctx[12] != 0) {
        int32_t *row_tbl = (int32_t *)(uintptr_t)ctx[13];
        int32_t off = -(int32_t)(h * w);
        int32_t cnt = (int32_t)(h * 2u);
        for (int32_t i = 0; i < cnt; i++) {
            row_tbl[i] = off;
            off += (int32_t)w;
        }
        G_U32(0x004A2C5Cu) = CALL_DECOMPRESS(
            (const char *)(chunk + 0x14 + ncolors * 3u),
            (uint8_t *)(uintptr_t)(ctx[10] + 0x10u));
        ok = 1;
    }
    return ok;
}
AB_WRAP_R2(0x00414430u, TGV_DecodeKeyFrame, uint32_t, uint32_t *, const uint8_t *)

/* @va 0x00414590 @name TGV_DestroyDecoder @status VERIFIED_AB */
static void __cdecl reimpl_TGV_DestroyDecoder(uint32_t *ctx) {
    if (ctx == NULL) return;
    if (ctx[14] != 0) CALL_MEM_FREE((void *)(uintptr_t)ctx[14]);
    if (ctx[15] != 0) CALL_MEM_FREE((void *)(uintptr_t)ctx[15]);
    if (ctx[16] != 0) CALL_MEM_FREE((void *)(uintptr_t)ctx[16]);
    if (ctx[10] != 0) CALL_MEM_FREE((void *)(uintptr_t)ctx[10]);
    if (ctx[11] != 0) CALL_MEM_FREE((void *)(uintptr_t)ctx[11]);
    if (ctx[13] != 0) CALL_MEM_FREE((void *)(uintptr_t)ctx[13]);
    if (ctx[12] != 0) CALL_MEM_FREE((void *)(uintptr_t)ctx[12]);
    CALL_MEM_FREE(ctx);
}
AB_WRAP_V1(0x00414590u, TGV_DestroyDecoder, uint32_t *)

/* @va 0x00417300 @name TGV_LoadFile @status VERIFIED_AB */
static int8_t __cdecl reimpl_TGV_LoadFile(const char *name, uint32_t *out_buf) {
    char path[64];
    uint32_t sz = 0;
    if (G_U8(0x004A309Eu) == 0) {
        memcpy(path, (const void *)(uintptr_t)0x0045B2F8u, 18);
    } else {
        memcpy(path, (const void *)(uintptr_t)0x0045B30Cu, 14);
    }
    strcat(path, name);
    strcat(path, (const char *)(uintptr_t)0x0045B2F0u);
    void *buf = CALL_LOAD_ALLOC(path, &sz, 0x80000000u);
    *out_buf = (uint32_t)(uintptr_t)buf;
    return (int8_t)(buf != NULL ? 1 : 0);
}
AB_WRAP_R2(0x00417300u, TGV_LoadFile, int8_t, const char *, uint32_t *)

/* @va 0x004173F0 @name TGV_InitPlayer @status VERIFIED_AB */
static uint8_t __cdecl reimpl_TGV_InitPlayer(uint32_t *player) {
    G_U8(0x0045D4A4u) = 1;
    if (player[0] == 0) return 0;
    player[2] = 5;
    player[3] = 0;
    player[1] = player[0];
    memset(player + 4, 0, 0xD1u * 4u);
    player[14] = G_U32(0x004A23F8u);
    player[15] = G_U32(0x004A23FCu);
    player[17] = G_U32(0x004A2404u);
    player[16] = G_U32(0x004A2400u);
    return 1;
}
AB_WRAP_R1(0x004173F0u, TGV_InitPlayer, uint8_t, uint32_t *)

/* @va 0x00417450 @name TGV_StepFrame @status VERIFIED_AB */
static uint8_t __cdecl reimpl_TGV_StepFrame(uint32_t *player) {
    reimpl_TGV_DecodeFrame(player + 4, (const uint32_t *)(uintptr_t)player[1]);
    player[3] += 1u;
    if (player[2] == player[3]) {
        reimpl_TGV_Rewind(player);
        return 1;
    }
    uint32_t cur = player[1];
    player[1] = cur + *(const uint32_t *)(uintptr_t)(cur + 4u);
    return 0;
}
AB_WRAP_R1(0x00417450u, TGV_StepFrame, uint8_t, uint32_t *)

/* @va 0x00417490 @name TGV_Rewind @status VERIFIED_AB */
static void __cdecl reimpl_TGV_Rewind(uint32_t *player) {
    player[3] = 0;
    player[1] = player[0];
}
AB_WRAP_V1(0x00417490u, TGV_Rewind, uint32_t *)

void reimpl_register_tgv_video(void) {
    AB_REG(0x00401000u, TGV_InitStreamBuffer, 2);
    AB_REG(0x00401200u, TGV_PrebufferChunks, 2);
    AB_REG(0x00401780u, TGV_DecodeNextAudioChunk, 2);
    AB_REG(0x00401BD0u, TGV_GetNextVideoChunk, 2);
    AB_REG(0x00401CD0u, TGV_GetNextAudioChunk, 2);
    AB_REG(0x00401E50u, TGV_AdvanceVideoCursor, 0);
    AB_REG(0x00401E90u, TGV_AdvanceAudioCursor, 0);
    AB_REG(0x004079A0u, TGV_CheckSkipInput, 2);
    AB_REG(0x004079F0u, TGV_InitDecoderContext, 2);
    AB_REG(0x00407A80u, TGV_DecodeNextFrame, 2);
    AB_REG(0x00408A60u, TGV_PreloadNamedMovie, 2);
    AB_REG(0x00408B50u, TGV_PlayPreloadedMovie, 2);
    AB_REG(0x00408B60u, TGV_GetLoadState, 1);
    AB_REG(0x00408B70u, TGV_PlayNamedMovie, 2);
    AB_REG(0x00413DD0u, TGV_ReadLittleEndianUInt, 1);
    AB_REG(0x00413E30u, TGV_DecodeFrame, 2);
    AB_REG(0x00413E80u, TGV_DecodeInterFrame, 2);
    AB_REG(0x00414110u, TGV_UnpackSignedBits, 2);
    AB_REG(0x004141B0u, TGV_UnpackUnsignedBits, 2);
    AB_REG(0x00414230u, TGV_ExpandPackedCodebook, 2);
    AB_REG(0x00414380u, TGV_ReconstructBlocks4x4, 2);
    AB_REG(0x00414430u, TGV_DecodeKeyFrame, 2);
    AB_REG(0x00414590u, TGV_DestroyDecoder, 2);
    AB_REG(0x00417300u, TGV_LoadFile, 2);
    AB_REG(0x004173F0u, TGV_InitPlayer, 2);
    AB_REG(0x00417450u, TGV_StepFrame, 2);
    AB_REG(0x00417490u, TGV_Rewind, 2);
}
