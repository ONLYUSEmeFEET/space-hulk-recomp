/*
 * hal_audio_sfx.c - Phase 2 Batch 10A: HalInput (3), HalDDraw (1), HalSystem (1),
 * AudioSFX (6) = 11 functions.
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef uint32_t (__cdecl *fn_input_poll_t)(uint32_t prev_mask, uint8_t flag);
typedef void     (__cdecl *fn_void_t)(void);
typedef void     (__cdecl *fn_u32_t)(uint32_t a);
typedef void     (__cdecl *fn_apply_order_t)(int32_t *pkt);
typedef void     (__cdecl *fn_mem_free_t)(void *p);
typedef void     (__stdcall *fn_timer_cb_t)(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e);

typedef void     (__cdecl *fn_sfx_play_t)(int32_t id, int32_t prio, int32_t x, int32_t y, int32_t vol);
#define CALL_INPUT_POLL     ((fn_input_poll_t)SH_FN(0x00427010u))
#define CALL_NET_SYNC_RESET ((fn_void_t)SH_FN(0x00419D80u))
#define CALL_APPLY_ORDER    ((fn_apply_order_t)SH_FN(0x00403570u))
#define CALL_NET_TICK       ((fn_u32_t)SH_FN(0x00430980u))
#define CALL_MEM_FREE       ((fn_mem_free_t)SH_FN(0x00429B00u))
#define CALL_SFX_PLAY       ((fn_sfx_play_t)SH_FN(0x0040AA50u))
#define CALL_AUDIO_INIT_A   ((fn_timer_cb_t)SH_FN(0x0042B0D0u))
#define CALL_AUDIO_INIT_B   ((fn_timer_cb_t)SH_FN(0x0042B1D0u))

/* =========================================================================
 * HalInput (3/3)
 * ========================================================================= */

/* @va 0x00404BB0 @name HalInput_DrawSoftwareCursor @status VERIFIED_AB */
static void __cdecl reimpl_HalInput_DrawSoftwareCursor(
    int32_t old_x, int32_t old_y, int32_t new_x, int32_t new_y, uint8_t *fb)
{
    const uint8_t *draw_rle = NULL;
    const uint8_t *rest_rle = NULL;
    const uint8_t *rle_base = (const uint8_t *)(uintptr_t)0x0045A8B8u;
    const uint8_t *pal_base = (const uint8_t *)(uintptr_t)0x0045A8D8u;

    if (fb == NULL) return;

    int32_t y_cur, y_min, y_switch;
    if (old_y < new_y || old_y == -1) {
        y_cur = new_y + 6;
        y_min = (old_y == -1) ? new_y : old_y;
        draw_rle = rle_base;
        y_switch = old_y + 6;
    } else {
        y_cur = old_y + 6;
        y_min = new_y;
        rest_rle = rle_base;
        y_switch = new_y + 6;
        if (new_y == old_y) {
            draw_rle = rle_base;
        }
    }

    uint8_t *row_ptr = fb + y_cur * 0x140;
    uint8_t *old_98 = (uint8_t *)G_PTR(0x004A4E98u);
    uint8_t *old_9c = (uint8_t *)G_PTR(0x004A4E9Cu);
    uint8_t *restore_src = old_9c;
    uint8_t *save_dst = old_98;

    /* Original swaps DAT_004a4e98 and DAT_004a4e9c once before the loop test. */
    G_SET_PTR(0x004A4E9Cu, old_98);
    G_SET_PTR(0x004A4E98u, old_9c);

    for (; y_min <= y_cur; y_cur--) {
        if (rest_rle == NULL) {
            if (y_switch == y_cur) rest_rle = rle_base;
        } else if (y_cur < old_y) {
            rest_rle = NULL;
        }
        if (rest_rle != NULL) {
            uint8_t off = *rest_rle++;
            while (off != 0xFFu) {
                row_ptr[old_x + (int32_t)off] = *restore_src++;
                off = rest_rle[1];
                rest_rle += 2;
            }
        }

        if (draw_rle == NULL) {
            if (y_switch == y_cur) draw_rle = rle_base;
        } else if (y_cur < new_y) {
            draw_rle = NULL;
        }
        if (draw_rle != NULL) {
            uint8_t off = *draw_rle++;
            while (off != 0xFFu) {
                uint8_t *dst = row_ptr + new_x + (int32_t)off;
                *save_dst++ = *dst;
                *dst = pal_base[*draw_rle];
                off = draw_rle[1];
                draw_rle += 2;
            }
        }

        row_ptr -= 0x140;
    }
}
AB_WRAP_V5(0x00404BB0u, HalInput_DrawSoftwareCursor, int32_t, int32_t, int32_t, int32_t, uint8_t *)

/* @va 0x00404DE0 @name HalInput_HitTestScannerRegion @status VERIFIED_AB */
static int32_t __cdecl reimpl_HalInput_HitTestScannerRegion(void) {
    int32_t rad = G_I32(0x0047AFA4u) >> 16;
    const int32_t *rect = (const int32_t *)G_PTR(0x004A2728u);
    int32_t lx = (G_I32(0x0045A8DCu) >> 16) - (rect[0] >> 16);
    int32_t max_dy, dy;

    if (lx < 0 || lx > rad * 2) {
        dy = 1;
        max_dy = 0;
    } else {
        int32_t ly = (G_I32(0x0045A8E0u) >> 16) - (rect[1] >> 16);
        int32_t dx = lx - rad;
        max_dy = (int32_t)sqrt((double)(rad * rad - dx * dx));
        dy = ly - rad;
        if (dy < 0) dy = rad - ly;
    }

    if (max_dy < dy) {
        if (G_I32(0x0045A8E0u) <= 0x780000) {
            return (G_I32(0x0045A8DCu) <= 0xA00000) ? 1 : 2;
        }
        return (G_I32(0x0045A8DCu) <= 0xA00000) ? 3 : 4;
    }
    return 5;
}
AB_WRAP_R0(0x00404DE0u, HalInput_HitTestScannerRegion, int32_t)

/* @va 0x00416390 @name Mission_PollAndSyncInput @status VERIFIED_AB */
static void __cdecl reimpl_Mission_PollAndSyncInput(void) {
    uint32_t merged_mask = 0;
    uint32_t mask = CALL_INPUT_POLL(G_U32(0x004734B8u), 1u);

    if (G_U8(0x0045D4D4u) == 0) {
        uint32_t *slots = (uint32_t *)(uintptr_t)0x0049D410u;
        slots[G_I32(0x0047A98Cu)] = (G_I32(0x0047B020u) == 0) ? mask : 0u;
        G_U32(0x004734B8u) = mask;
        return;
    }

    uint32_t out_mask = mask;
    if ((G_I32(0x0047B020u) == 4 || G_I32(0x0047B020u) == 6) &&
        G_I32(0x0045D4CCu) != 1 && G_I32(0x0045D4CCu) != 5) {
        out_mask = mask & 0xFFFFFF80u;
    }
    out_mask |= G_U32(0x004734D8u);
    G_U32(0x00484238u) = out_mask;
    G_U32(0x004734D8u) = 0;

    G_U32(0x00484240u) = G_U32(0x004A4F60u);
    G_U32(0x0048423Cu) = G_U32(0x00472930u);
    G_U32(0x00484244u) = G_U32(0x004A4F64u);
    G_U32(0x00484248u) = G_U32(0x004A4F68u);
    G_U32(0x0048424Cu) = G_U32(0x004A4F6Cu);
    G_U32(0x00484250u) = G_U32(0x004A4F70u);
    G_U32(0x00484254u) = G_U32(0x0049C4E8u);
    G_U32(0x0049C4E8u) = 0;
    G_U32(0x004A4F60u) = 0xFFFFFFFFu;
    G_I32(0x004A5020u) = -1;
    G_U32(0x00472930u) = 0;

    int32_t *pkt = (int32_t *)(uintptr_t)0x00484668u;
    uint32_t *peer = (uint32_t *)(uintptr_t)0x0048485Cu;
    uint32_t *peer_end = (uint32_t *)(uintptr_t)0x004849C4u;
    int32_t local_idx = G_I32(0x004A4E04u);
    int32_t local_crc = ((const int32_t *)(uintptr_t)0x0048467Cu)[local_idx * 8];
    uint32_t local_flags = ((const uint32_t *)(uintptr_t)0x0048485Cu)[local_idx * 9];
    uint32_t *in_masks = (uint32_t *)(uintptr_t)0x0049D410u;
    int32_t *in_extra = (int32_t *)(uintptr_t)0x0049D450u;
    int32_t slot = 0;

    do {
        uint32_t flags = *peer;
        if ((flags & 0x40u) != 0) {
            int32_t extra = pkt[-1];
            uint32_t pmask = (uint32_t)pkt[-2];
            merged_mask |= pmask;
            in_masks[slot] = pmask;
            in_extra[slot] = extra;
            if (pkt[5] != local_crc && (local_flags & 0x202u) == 0 && (flags & 0x202u) == 0) {
                CALL_NET_SYNC_RESET();
                exit(0x1001);
            }
            if (pkt[0] != -1) {
                G_I32(0x004A5028u) = pkt[2];
                G_I32(0x004A502Cu) = pkt[3];
                G_I32(0x004A5024u) = pkt[1];
                G_I32(0x004A5030u) = pkt[4];
                G_I32(0x004A5020u) = pkt[0];
                CALL_APPLY_ORDER((int32_t *)(uintptr_t)0x004A5020u);
            }
        }
        pkt += 8;
        slot++;
        peer += 9;
    } while (peer < peer_end);

    CALL_NET_TICK((uint32_t)(G_U8(0x0045D4D8u) == 0));

    switch (G_I32(0x0045D4CCu)) {
    case 0: {
        const uint8_t *active = (const uint8_t *)G_PTR(0x0047A9A8u);
        uint32_t v = (mask & 0xFFFFFDFFu) | (in_masks[active[0x86]] & 0x78000000u);
        G_U32(0x004734B8u) = v | (merged_mask & 0x200u);
        break;
    }
    case 1:
    case 5:
        G_U32(0x004734B8u) = merged_mask;
        break;
    }

    uint32_t cur = G_U32(0x004734B8u);
    if ((cur & 0x78000000u) != 0) {
        CALL_NET_SYNC_RESET();
    }

    int32_t state = G_I32(0x0047B024u);
    if (state == 0) {
        if ((cur & 0x40000000u) != 0) G_I32(0x0047B024u) = 4;
        if ((cur & 0x08000000u) != 0) G_I32(0x0047B024u) = 6;
    } else if (state == 4) {
        if ((cur & 0x10000000u) != 0) G_I32(0x0047B024u) = 6;
        if ((cur & 0x20000000u) != 0) G_I32(0x0047B024u) = 0;
    } else if (state == 6) {
        if ((cur & 0x10000000u) != 0) G_I32(0x0047B024u) = 4;
        if ((cur & 0x20000000u) != 0) G_I32(0x0047B024u) = 0;
    }
}
AB_WRAP_V0(0x00416390u, Mission_PollAndSyncInput)

/* =========================================================================
 * HalDDraw (1/1)
 * ========================================================================= */

/* @va 0x00428ED0 @name Hal_InitViewportDescriptors @status VERIFIED_AB */
static int32_t __cdecl reimpl_Hal_InitViewportDescriptors(void) {
    uint8_t *lut = (uint8_t *)(uintptr_t)0x0049C500u;
    for (int32_t i = 0; i < 0x100; i++) {
        lut[i] = (uint8_t)i;
    }

    G_U32(0x0049CA20u) = 0;
    G_U32(0x0049CA24u) = 0xF0u;
    G_U32(0x0049CA28u) = 0x140u;
    G_U32(0x0049CA2Cu) = 0x4B00u;
    G_U32(0x0049CA30u) = 0x00F00000u;
    G_U32(0x0049CA34u) = 0x01400000u;
    G_U32(0x0049CA38u) = 0x140u;
    G_U32(0x0049CA3Cu) = 0;
    G_U32(0x0049CA40u) = 0;

    G_U32(0x0049BC80u) = 0;
    G_U32(0x0049BC84u) = 0xF0u;
    G_U32(0x0049BC88u) = 0x140u;
    G_U32(0x0049BC8Cu) = 0x4B00u;
    G_U32(0x0049BC90u) = 0x00F00000u;
    G_U32(0x0049BC94u) = 0x01400000u;
    G_U32(0x0049BC98u) = 0x140u;
    G_U32(0x0049BC9Cu) = 0;
    G_U32(0x0049BCA0u) = 0;

    G_U32(0x0049C4C0u) = 0;
    G_U32(0x0049C4C4u) = 0xF0u;
    G_U32(0x0049C4C8u) = 0x140u;
    G_U32(0x0049C4CCu) = 0x4B00u;
    G_U32(0x0049C4D0u) = 0x00F00000u;
    G_U32(0x0049C4D4u) = 0x01400000u;
    G_U32(0x0049C4D8u) = 0x140u;
    G_U32(0x0049C4DCu) = 0;
    G_U32(0x0049C4E0u) = 0;
    return 1;
}
AB_WRAP_R0(0x00428ED0u, Hal_InitViewportDescriptors, int32_t)

/* =========================================================================
 * HalSystem (1/1)
 * ========================================================================= */

/* @va 0x00432890 @name Mem_FreeIfNonNull @status VERIFIED_AB */
static void __cdecl reimpl_Mem_FreeIfNonNull(void *ptr) {
    if (ptr != NULL) {
        CALL_MEM_FREE(ptr);
    }
}
AB_WRAP_V1(0x00432890u, Mem_FreeIfNonNull, void *)

/* =========================================================================
 * AudioSFX (6/6)
 * ========================================================================= */

/* @va 0x0040A840 @name SFX_ParseWavChunks @status VERIFIED_AB */
static int32_t __cdecl reimpl_SFX_ParseWavChunks(
    const uint32_t *wav, uint32_t *out_fmt, uint32_t *out_data, uint32_t *out_size)
{
    if (out_fmt  != NULL) *out_fmt  = 0;
    if (out_data != NULL) *out_data = 0;
    if (out_size != NULL) *out_size = 0;

    int32_t riff_size = (int32_t)wav[1];
    const uint32_t *cur = wav + 3;
    const uint8_t *end = (const uint8_t *)wav + riff_size + 8;

    if (wav[0] == 0x46464952u && wav[2] == 0x45564157u) {
        while ((const uint8_t *)cur < end) {
            uint32_t chunk_id = cur[0];
            uint32_t chunk_sz = cur[1];
            const uint32_t *payload = cur + 2;

            if (chunk_id == 0x20746D66u) {
                if (out_fmt != NULL && *out_fmt == 0) {
                    if (chunk_sz < 0x0Eu) return 0;
                    *out_fmt = (uint32_t)(uintptr_t)payload;
                    if ((out_data == NULL || *out_data != 0) &&
                        (out_size == NULL || *out_size != 0)) {
                        return 1;
                    }
                }
            } else if (chunk_id == 0x61746164u &&
                       ((out_data != NULL && *out_data == 0) ||
                        (out_size != NULL && *out_size == 0))) {
                if (out_data != NULL) *out_data = (uint32_t)(uintptr_t)payload;
                if (out_size != NULL) *out_size = chunk_sz;
                if (out_fmt == NULL || *out_fmt != 0) {
                    return 1;
                }
            }
            cur = (const uint32_t *)((const uint8_t *)payload + ((chunk_sz + 1u) & 0xFFFFFFFEu));
        }
    }
    return 0;
}
AB_WRAP_R4(0x0040A840u, SFX_ParseWavChunks, int32_t, const uint32_t *, uint32_t *, uint32_t *, uint32_t *)

/* @va 0x0040AF30 @name SFX_CalcSpatialVolume @status VERIFIED_AB */
static uint8_t __cdecl reimpl_SFX_CalcSpatialVolume(
    int32_t x, int32_t y, int32_t base_vol, int32_t *out_left, int32_t *out_right)
{
    if (x == 0 && y == 0) {
        *out_left = base_vol;
        *out_right = base_vol;
        return 1;
    }

    const uint32_t *listener = (const uint32_t *)G_PTR(0x0047A9A4u);
    if (listener == NULL) {
        listener = (const uint32_t *)G_PTR(0x0045C9E0u);
        if ((G_U8(0x00472929u) & 0x40u) != 0) {
            listener = (const uint32_t *)G_PTR(0x0045C9DCu);
        }
    }

    int32_t lx = (int32_t)listener[1];
    int32_t ly = (int32_t)listener[2];
    int32_t fwd = 0, side = 0;

    switch (listener[0] & 0xC0u) {
    case 0x00u:
        fwd = ly - y;
        side = x - lx;
        break;
    case 0x40u:
        fwd = x - lx;
        side = y - ly;
        break;
    case 0x80u:
        fwd = y - ly;
        side = lx - x;
        break;
    case 0xC0u:
        fwd = lx - x;
        side = ly - y;
        break;
    }

    int32_t abs_side = (side < 0) ? -side : side;
    if (abs_side > 0x80000) return 0;

    int32_t abs_fwd = (fwd < 0) ? -fwd : fwd;
    if (abs_fwd > 0x80000) return 0;

    int32_t dist = (abs_fwd < abs_side) ? abs_side : abs_fwd;
    int32_t pan = side >> 4;
    int32_t atten = (0x80000 - (dist >> 1)) >> 3;
    int32_t left_g, right_g;

    if (pan < 0) {
        left_g = atten + pan;
        right_g = atten;
        if (left_g < 0) left_g = 0;
    } else {
        right_g = atten - pan;
        left_g = atten;
        if (right_g < 0) right_g = 0;
    }

    *out_left = (left_g * base_vol) >> 16;
    *out_right = (right_g * base_vol) >> 16;
    return 1;
}
AB_WRAP_R5(0x0040AF30u, SFX_CalcSpatialVolume, uint8_t, int32_t, int32_t, int32_t, int32_t *, int32_t *)

/* @va 0x0040B1E0 @name Sfx_PlayUIBeepWithDelay @status VERIFIED_AB */
static void __cdecl reimpl_Sfx_PlayUIBeepWithDelay(int32_t delay) {
    G_I32(0x0045B8E0u) = G_I32(0x0045B8E4u) + delay;
    CALL_SFX_PLAY(0x22, 100, 0, 0, 0x6C00);
}
AB_WRAP_V1(0x0040B1E0u, Sfx_PlayUIBeepWithDelay, int32_t)

/* @va 0x0042AA60 @name Audio_InitAmbientAndTimers @status VERIFIED_AB */
static void __cdecl reimpl_Audio_InitAmbientAndTimers(void) {
    G_I32(0x0049BA58u) = 1500000;
    G_I32(0x0049BA40u) = 0;
    G_I32(0x00477EF0u) = 0;
    G_I32(0x00477EF4u) = 0;
    G_I32(0x00477EF8u) = 0;
    G_I32(0x00477ED8u) = 0;
    G_I32(0x00477EE8u) = 0;
    CALL_AUDIO_INIT_A(0, 0, 0, 0, 0);
    CALL_AUDIO_INIT_B(0, 0, 0, 0, 0);
}
AB_WRAP_V0(0x0042AA60u, Audio_InitAmbientAndTimers)

/* @va 0x00438304 @name Audio_DecodeImaAdpcmMono @status VERIFIED_AB */
static void __cdecl reimpl_Audio_DecodeImaAdpcmMono(
    uint32_t sample_idx, const uint8_t *src, int16_t *dst,
    int32_t count, int32_t *pred_ptr, int32_t *step_ptr)
{
    const uint8_t *delta_tbl = (const uint8_t *)(uintptr_t)0x0047B118u;
    const int32_t *idx_tbl = (const int32_t *)(uintptr_t)0x0047C758u;
    int32_t end_idx = count + (int32_t)sample_idx;
    int32_t step = *step_ptr;
    int32_t pred = (int32_t)(int16_t)(*pred_ptr);

    do {
        uint32_t nib;
        if ((sample_idx & 1u) == 0) {
            nib = (uint32_t)(*src >> 4);
        } else {
            nib = (uint32_t)(*src & 0x0Fu);
            src++;
        }

        pred += *(const int32_t *)(delta_tbl + nib * 4u + (uint32_t)step);
        if (pred > 0x7FFF) {
            pred = 0x7FFF;
        } else if (pred < -0x8000) {
            pred = -0x8000;
        }
        *dst++ = (int16_t)pred;
        sample_idx++;

        step += idx_tbl[nib & 7u];
        if (step > 0x1600) {
            step = 0x1600;
        } else if (step < 0) {
            step = 0;
        }
    } while ((int32_t)sample_idx < end_idx);

    *pred_ptr = pred;
    *step_ptr = step;
}
AB_WRAP_V6(0x00438304u, Audio_DecodeImaAdpcmMono, uint32_t, const uint8_t *, int16_t *, int32_t, int32_t *, int32_t *)

/* @va 0x004383B5 @name Audio_DecodeImaAdpcmStereo @status VERIFIED_AB */
static void __cdecl reimpl_Audio_DecodeImaAdpcmStereo(
    uint32_t sample_idx, const uint8_t *src, int16_t *dst,
    int32_t count, uint32_t *pred_pair, uint32_t *step_pair)
{
    (void)sample_idx;
    const uint8_t *delta_tbl = (const uint8_t *)(uintptr_t)0x0047B118u;
    const int32_t *idx_tbl = (const int32_t *)(uintptr_t)0x0047C758u;

    int32_t step_l = (int32_t)(int16_t)(*step_pair & 0xFFFFu);
    int32_t step_r = (int32_t)(int16_t)(*step_pair >> 16);
    int32_t pred_l = (int32_t)(int16_t)(*pred_pair & 0xFFFFu);
    int32_t pred_r = (int32_t)(int16_t)(*pred_pair >> 16);

    G_I32(0x0047C780u) = step_l;
    G_I32(0x0047C784u) = step_r;
    G_I32(0x0047C778u) = pred_l;
    G_I32(0x0047C77Cu) = pred_r;

    int32_t i = 0;
    do {
        uint8_t b = *src++;
        uint32_t nib_l = (uint32_t)(b >> 4);
        pred_l += *(const int32_t *)(delta_tbl + nib_l * 4u + (uint32_t)step_l);
        if (pred_l > 0x7FFF) pred_l = 0x7FFF;
        else if (pred_l < -0x8000) pred_l = -0x8000;
        dst[i * 2] = (int16_t)pred_l;

        step_l += idx_tbl[nib_l & 7u];
        if (step_l > 0x1600) step_l = 0x1600;
        else if (step_l < 0) step_l = 0;

        uint32_t nib_r = (uint32_t)(b & 0x0Fu);
        pred_r += *(const int32_t *)(delta_tbl + nib_r * 4u + (uint32_t)step_r);
        if (pred_r > 0x7FFF) pred_r = 0x7FFF;
        else if (pred_r < -0x8000) pred_r = -0x8000;
        dst[i * 2 + 1] = (int16_t)pred_r;

        step_r += idx_tbl[nib_r & 7u];
        if (step_r > 0x1600) step_r = 0x1600;
        else if (step_r < 0) step_r = 0;

        i++;
    } while (i < count);

    G_I32(0x0047C778u) = pred_l;
    G_I32(0x0047C77Cu) = pred_r;
    G_I32(0x0047C780u) = step_l;
    G_I32(0x0047C784u) = step_r;

    *pred_pair = ((uint32_t)(uint16_t)(int16_t)pred_r << 16) | (uint32_t)(uint16_t)(int16_t)pred_l;
    *step_pair = ((uint32_t)(uint16_t)(int16_t)step_r << 16) | (uint32_t)(uint16_t)(int16_t)step_l;
}
AB_WRAP_V6(0x004383B5u, Audio_DecodeImaAdpcmStereo, uint32_t, const uint8_t *, int16_t *, int32_t, uint32_t *, uint32_t *)

void reimpl_register_hal_audio_sfx(void) {
    AB_REG(0x00404BB0u, HalInput_DrawSoftwareCursor, 2);
    AB_REG(0x00404DE0u, HalInput_HitTestScannerRegion, 1);
    AB_REG(0x00416390u, Mission_PollAndSyncInput, 2);
    AB_REG(0x00428ED0u, Hal_InitViewportDescriptors, 0);
    AB_REG(0x00432890u, Mem_FreeIfNonNull, 2);
    AB_REG(0x0040A840u, SFX_ParseWavChunks, 2);
    AB_REG(0x0040AF30u, SFX_CalcSpatialVolume, 2);
    AB_REG(0x0040B1E0u, Sfx_PlayUIBeepWithDelay, 2);
    AB_REG(0x0042AA60u, Audio_InitAmbientAndTimers, 2);
    AB_REG(0x00438304u, Audio_DecodeImaAdpcmMono, 2);
    AB_REG(0x004383B5u, Audio_DecodeImaAdpcmStereo, 2);
}
