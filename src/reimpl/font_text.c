/*
 * font_text.c - Phase 2 Batch 9A: FontText subsystem (22/22 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void   *(__cdecl *fn_mem_alloc_t)(size_t sz, uint32_t flags);
typedef void    (__cdecl *fn_mem_free_t)(void *ptr);
typedef int32_t (__cdecl *fn_draw_cel_t)(uint32_t *cel, int32_t mode, uint32_t flags);
typedef void    (__cdecl *fn_cel_shade8_t)(uint32_t cel_va, int32_t lvl);
typedef void    (__cdecl *fn_cel_setpos_t)(int32_t *cel, int32_t x, int32_t y);
typedef void    (__cdecl *fn_cel_setw_t)(uint32_t cel_va, int32_t w);
typedef void    (__cdecl *fn_cel_setpix_t)(uint32_t cel_va, uint32_t pix_va, uint32_t flags);

#define CALL_MEM_ALLOC      ((fn_mem_alloc_t)SH_FN(0x004299E0u))
#define CALL_MEM_FREE       ((fn_mem_free_t)SH_FN(0x00429B00u))
#define CALL_DRAW_CEL       ((fn_draw_cel_t)SH_FN(0x004338E0u))
#define CALL_CEL_SHADE8     ((fn_cel_shade8_t)SH_FN(0x004339C0u))
#define CALL_CEL_SETPOS     ((fn_cel_setpos_t)SH_FN(0x00433A60u))
#define CALL_CEL_SETW       ((fn_cel_setw_t)SH_FN(0x00433AA0u))
#define CALL_CEL_SETPIX     ((fn_cel_setpix_t)SH_FN(0x00433B30u))

static void __cdecl reimpl_FontCel_SetPalette(uint32_t *fc, uint32_t pal);
static void __cdecl reimpl_FontCel_SetPaletteAlt(uint32_t *fc, uint32_t pal);
static void __cdecl reimpl_FontCel_SetPosFixed(uint32_t *fc, uint32_t x, uint32_t y);
static void __cdecl reimpl_FontCel_GetSize(uint32_t *fc, uint32_t *out_w, uint32_t *out_h);
static void __cdecl reimpl_FontCel_GetPalette(uint32_t *fc, uint32_t *out_pal);
static void __cdecl reimpl_Font_SetupMetrics(uint32_t *font, uint32_t tbl_va);
static void __cdecl reimpl_Font_DrawGlyph(int32_t x, int32_t y, uint32_t ch, uint32_t *font);
static void __cdecl reimpl_Font_SetShade(uint32_t *font, int32_t shade);

/* @va 0x00408D50 @name FontItem_SetPalette @status VERIFIED_AB */
static void __cdecl reimpl_FontItem_SetPalette(uint32_t *item, uint32_t pal) {
    if (item[1] != 0) { *(uint32_t *)(uintptr_t)(item[1] + 0x20u) = pal; return; }
    reimpl_FontCel_SetPalette(item, pal);
}
AB_WRAP_V2(0x00408D50u, FontItem_SetPalette, uint32_t *, uint32_t)

/* @va 0x00408D70 @name FontItem_SetPaletteAlt @status VERIFIED_AB */
static void __cdecl reimpl_FontItem_SetPaletteAlt(uint32_t *item, uint32_t pal) {
    if (item[1] != 0) { *(uint32_t *)(uintptr_t)(item[1] + 0x20u) = pal; return; }
    reimpl_FontCel_SetPaletteAlt(item, pal);
}
AB_WRAP_V2(0x00408D70u, FontItem_SetPaletteAlt, uint32_t *, uint32_t)

/* @va 0x00408D90 @name Cel_SetPalette @status VERIFIED_AB */
static void __cdecl reimpl_Cel_SetPalette(uint32_t cel_va, uint32_t pal) {
    *(uint32_t *)(uintptr_t)(cel_va + 0x20u) = pal;
}
AB_WRAP_V2(0x00408D90u, Cel_SetPalette, uint32_t, uint32_t)

/* @va 0x00408DA0 @name FontItem_SetPos @status VERIFIED_AB */
static void __cdecl reimpl_FontItem_SetPos(uint32_t *item, int32_t x, int32_t y) {
    if (item[1] != 0) { CALL_CEL_SETPOS((int32_t *)(uintptr_t)item[1], x >> 16, y >> 16); return; }
    reimpl_FontCel_SetPosFixed(item, (uint32_t)x, (uint32_t)y);
}
AB_WRAP_V3(0x00408DA0u, FontItem_SetPos, uint32_t *, int32_t, int32_t)

/* @va 0x00408DE0 @name FontItem_GetSize @status VERIFIED_AB */
static void __cdecl reimpl_FontItem_GetSize(uint32_t *item, uint32_t *out_w, uint32_t *out_h) {
    if (item[1] != 0) {
        *out_w = *(uint32_t *)(uintptr_t)(item[1] + 0x38u);
        *out_h = *(uint32_t *)(uintptr_t)(item[1] + 0x44u);
        return;
    }
    reimpl_FontCel_GetSize(item, out_w, out_h);
}
AB_WRAP_V3(0x00408DE0u, FontItem_GetSize, uint32_t *, uint32_t *, uint32_t *)

/* @va 0x00408E20 @name FontItem_GetPalette @status VERIFIED_AB */
static void __cdecl reimpl_FontItem_GetPalette(uint32_t *item, uint32_t *out_pal) {
    if (item[1] != 0) { *out_pal = *(uint32_t *)(uintptr_t)(item[1] + 0x20u); return; }
    reimpl_FontCel_GetPalette(item, out_pal);
}
AB_WRAP_V2(0x00408E20u, FontItem_GetPalette, uint32_t *, uint32_t *)

/* @va 0x004093F0 @name FontCel_Create @status VERIFIED_AB */
static uint32_t * __cdecl reimpl_FontCel_Create(uint32_t unused_a, uint32_t align, int32_t w, int32_t h) {
    (void)unused_a;
    uint32_t *fc = (uint32_t *)CALL_MEM_ALLOC(0x6Cu, 0x80000000u);
    if (!fc) return NULL;
    memset(fc, 0, 0x6Cu);
    fc[5] = align;
    if (w != 0 && h != 0) {
        uint32_t sz = (uint32_t)(w * 0x0F + 0x158);
        uint32_t *cel = (uint32_t *)CALL_MEM_ALLOC(sz, 0x80000000u);
        fc[0] = (uint32_t)(uintptr_t)cel;
        memset(cel, 0, sz);
        cel[8]    = (uint32_t)(uintptr_t)(cel + 0x16);
        cel[9]    = (uint32_t)(uintptr_t)(cel + 0x56);
        cel[0x0E] = (uint32_t)w;
        cel[0x10] = (uint32_t)w;
        cel[0x0F] = (uint32_t)(w * 0x10000 - 1);
        cel[0x11] = 0x0Fu;
        cel[0x12] = 0x0EFFFFu;
        cel[0x0D] = 0x0Fu;
        fc[0x0D]  = (uint32_t)w;
    }
    return fc;
}
AB_WRAP_R4(0x004093F0u, FontCel_Create, uint32_t *, uint32_t, uint32_t, int32_t, int32_t)

/* @va 0x004094A0 @name FontCel_Clone @status VERIFIED_AB */
static uint32_t * __cdecl reimpl_FontCel_Clone(uint32_t *fc) {
    uint32_t cel_va = fc[0];
    if (cel_va != 0) {
        return reimpl_FontCel_Create(0, fc[5],
            *(int32_t *)(uintptr_t)(cel_va + 0x38u),
            *(int32_t *)(uintptr_t)(cel_va + 0x44u));
    }
    return reimpl_FontCel_Create(0, fc[5], 0, 0);
}
AB_WRAP_R1(0x004094A0u, FontCel_Clone, uint32_t *, uint32_t *)

/* @va 0x004094E0 @name FontCel_StubNoOp @status VERIFIED_AB */
static void __cdecl reimpl_FontCel_StubNoOp(void) {
}
AB_WRAP_V0(0x004094E0u, FontCel_StubNoOp)

/* @va 0x004094F0 @name FontCel_RenderString @status VERIFIED_AB */
static void __cdecl reimpl_FontCel_RenderString(uint32_t *fc, int8_t clear_flag, const uint8_t *str) {
    if (!str) return;
    const uint8_t *char_map = (const uint8_t *)0x0045B398u;
    const uint8_t *char_w   = (const uint8_t *)0x0045B418u;

    int32_t total_w = 0;
    for (const uint8_t *p = str; *p != 0; ++p) {
        if (*p < 0x80u) total_w += char_w[char_map[*p]];
    }

    uint32_t *cel = (uint32_t *)(uintptr_t)fc[0];
    if (cel != NULL) {
        if (fc[0x0D] == 0) {
            CALL_MEM_FREE(cel);
            cel = NULL;
        } else if (clear_flag != 0) {
            memset((void *)(uintptr_t)cel[9], 0, cel[0x11] * fc[0x0D]);
        }
    }
    if (cel == NULL) {
        uint32_t sz = (uint32_t)(total_w * 0x0F + 0x158);
        cel = (uint32_t *)CALL_MEM_ALLOC(sz, 0x80000000u);
        fc[0] = (uint32_t)(uintptr_t)cel;
        memset(cel, 0, sz);
        cel[8]    = (uint32_t)(uintptr_t)(cel + 0x16);
        cel[9]    = (uint32_t)(uintptr_t)(cel + 0x56);
        cel[0x0E] = (uint32_t)total_w;
        cel[0x10] = (uint32_t)total_w;
        cel[0x0F] = (uint32_t)(total_w * 0x10000 - 1);
        cel[0x11] = 0x0Fu;
        cel[0x12] = 0x0EFFFFu;
        cel[0x0D] = 0x0Fu;
    }

    uint8_t *dst_base = (uint8_t *)(uintptr_t)cel[9];
    int32_t  dst_pitch = (int32_t)cel[0x10];
    if (fc[5] == 1u)      dst_base += (int32_t)cel[0x0E] - total_w;
    else if (fc[5] == 2u) dst_base += (cel[0x0E] - (uint32_t)total_w) >> 1;

    uint32_t font_cel_va = G_U32(0x004A4050u);
    const uint8_t *src_pix = (const uint8_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(font_cel_va + 0x24u));
    int32_t src_pitch      = *(int32_t *)(uintptr_t)(font_cel_va + 0x38u);
    uint8_t bank_off       = (uint8_t)fc[0x0C];

    for (const uint8_t *p = str; *p != 0; ++p) {
        if (*p < 0x80u) {
            uint32_t gidx = char_map[*p];
            uint32_t gw   = char_w[gidx];
            const uint8_t *s = src_pix + gidx * 14u;
            uint8_t *d = dst_base;
            for (int r = 0; r < 15; ++r) {
                for (uint32_t c = 0; c < gw; ++c) {
                    uint8_t px = s[c];
                    if (fc[0x0C] == 0) d[c] = px;
                    else               d[c] = (px != 0) ? (uint8_t)(px + bank_off) : 0u;
                }
                d += dst_pitch;
                s += src_pitch;
            }
            dst_base += gw;
        }
    }
}
AB_WRAP_V3(0x004094F0u, FontCel_RenderString, uint32_t *, int8_t, const uint8_t *)

/* @va 0x004096D0 @name FontCel_SetPalette @status VERIFIED_AB */
static void __cdecl reimpl_FontCel_SetPalette(uint32_t *fc, uint32_t pal) {
    if (fc[0] != 0) *(uint32_t *)(uintptr_t)(fc[0] + 0x20u) = pal;
}
AB_WRAP_V2(0x004096D0u, FontCel_SetPalette, uint32_t *, uint32_t)

/* @va 0x004096F0 @name FontCel_SetColorBank @status VERIFIED_AB */
static void __cdecl reimpl_FontCel_SetColorBank(uint32_t *fc, int32_t bank) {
    fc[0x0C] = (uint32_t)(bank << 4);
}
AB_WRAP_V2(0x004096F0u, FontCel_SetColorBank, uint32_t *, int32_t)

/* @va 0x00409700 @name FontCel_SetAlignment @status VERIFIED_AB */
static void __cdecl reimpl_FontCel_SetAlignment(uint32_t *fc, uint32_t align) {
    fc[5] = align;
}
AB_WRAP_V2(0x00409700u, FontCel_SetAlignment, uint32_t *, uint32_t)

/* @va 0x00409710 @name FontCel_GetSize @status VERIFIED_AB */
static void __cdecl reimpl_FontCel_GetSize(uint32_t *fc, uint32_t *out_w, uint32_t *out_h) {
    if (fc[0] == 0) { *out_w = 0; *out_h = 0; return; }
    *out_w = *(uint32_t *)(uintptr_t)(fc[0] + 0x38u);
    *out_h = *(uint32_t *)(uintptr_t)(fc[0] + 0x44u);
}
AB_WRAP_V3(0x00409710u, FontCel_GetSize, uint32_t *, uint32_t *, uint32_t *)

/* @va 0x00409750 @name FontCel_GetPalette @status VERIFIED_AB */
static void __cdecl reimpl_FontCel_GetPalette(uint32_t *fc, uint32_t *out_pal) {
    if (fc[0] == 0) { *out_pal = 0; return; }
    *out_pal = *(uint32_t *)(uintptr_t)(fc[0] + 0x20u);
}
AB_WRAP_V2(0x00409750u, FontCel_GetPalette, uint32_t *, uint32_t *)

/* @va 0x00409770 @name FontCel_SetPosFixed @status VERIFIED_AB */
static void __cdecl reimpl_FontCel_SetPosFixed(uint32_t *fc, uint32_t x, uint32_t y) {
    if (fc[0] != 0) {
        uint32_t *cel = (uint32_t *)(uintptr_t)fc[0];
        cel[0] = x;
        cel[1] = y;
    }
}
AB_WRAP_V3(0x00409770u, FontCel_SetPosFixed, uint32_t *, uint32_t, uint32_t)

/* @va 0x00409790 @name FontCel_SetPaletteAlt @status VERIFIED_AB */
static void __cdecl reimpl_FontCel_SetPaletteAlt(uint32_t *fc, uint32_t pal) {
    if (fc[0] != 0) *(uint32_t *)(uintptr_t)(fc[0] + 0x20u) = pal;
}
AB_WRAP_V2(0x00409790u, FontCel_SetPaletteAlt, uint32_t *, uint32_t)

/* @va 0x0041F390 @name Font_InitDefault @status VERIFIED_AB */
static void __cdecl reimpl_Font_InitDefault(void) {
    reimpl_Font_SetupMetrics((uint32_t *)0x004604D8u, 0x00460470u);
}
AB_WRAP_V0(0x0041F390u, Font_InitDefault)

/* @va 0x0041F3B0 @name Font_SetupMetrics @status VERIFIED_AB */
static void __cdecl reimpl_Font_SetupMetrics(uint32_t *font, uint32_t tbl_va) {
    font[2] = tbl_va;
    font[1] = *(uint32_t *)(uintptr_t)(font[0] + 0x24u);
    CALL_CEL_SETW(font[0], (int32_t)font[3]);
}
AB_WRAP_V2(0x0041F3B0u, Font_SetupMetrics, uint32_t *, uint32_t)

/* @va 0x0041F3E0 @name Font_DrawGlyph @status VERIFIED_AB */
static void __cdecl reimpl_Font_DrawGlyph(int32_t x, int32_t y, uint32_t ch, uint32_t *font) {
    int32_t idx = (int32_t)(ch & 0x7Fu) - 0x20;
    if (idx >= 0 && idx < 0x60) {
        uint8_t g = *(const uint8_t *)(uintptr_t)(font[2] + (uint32_t)idx);
        if (g != 0) {
            CALL_CEL_SETPIX(font[0], font[1] + (uint32_t)g * 8u - 8u, 0);
            CALL_CEL_SETPOS((int32_t *)(uintptr_t)font[0], x, y);
            CALL_DRAW_CEL((uint32_t *)(uintptr_t)font[0], 2, 0);
        }
    }
}
AB_WRAP_V4(0x0041F3E0u, Font_DrawGlyph, int32_t, int32_t, uint32_t, uint32_t *)

/* @va 0x0041F440 @name Font_DrawFormattedText @status VERIFIED_AB */
static void __cdecl reimpl_Font_DrawFormattedText(uint32_t x, uint32_t y, const uint8_t *str, uint32_t unused_a, uint32_t *font) {
    (void)unused_a;
    G_U32(0x0049D598u) = x;
    G_U32(0x0049D59Cu) = y;
    const uint8_t *stack[6];
    int sp = 0;
    char num_buf[8];
    const uint8_t *p = str;
    uint32_t ch = *p++;

    for (;;) {
        while (ch >= 0x21u && ch <= 0x7Fu) {
            reimpl_Font_DrawGlyph(G_I32(0x0049D598u), G_I32(0x0049D59Cu), ch, font);
            G_U32(0x0049D598u) = G_U32(0x0049D598u) + font[3] + 1u;
            ch = *p++;
        }
        if (ch == 0 && sp == 0) return;

        switch (ch) {
        case 0x00u:
            p = stack[sp--];
            ch = *p++;
            continue;
        case 0x0Du:
            G_U32(0x0049D59Cu) = G_U32(0x0049D59Cu) + font[6];
            G_U32(0x0049D598u) = G_U32(0x0049D590u);
            ch = *p++;
            continue;
        case 0x20u:
            G_U32(0x0049D598u) = G_U32(0x0049D598u) + font[7];
            ch = *p++;
            continue;
        case 0x80u:
            G_U32(0x0049D598u) = *p++;
            ch = *p++;
            continue;
        case 0x81u:
            G_U32(0x0049D59Cu) = *p++;
            ch = *p++;
            continue;
        case 0x82u:
            G_U32(0x0049D598u) = p[0];
            G_U32(0x0049D59Cu) = p[1];
            ch = p[2]; p += 3;
            continue;
        case 0x83u:
            G_U32(0x0049D598u) = G_U32(0x0049D598u) + *p++;
            ch = *p++;
            continue;
        case 0x84u:
            G_U32(0x0049D59Cu) = G_U32(0x0049D59Cu) + *p++;
            ch = *p++;
            continue;
        case 0x85u:
            G_U32(0x0049D598u) = G_U32(0x0049D598u) + p[0];
            G_U32(0x0049D59Cu) = G_U32(0x0049D59Cu) + p[1];
            ch = p[2]; p += 3;
            continue;
        case 0x86u:
            G_U32(0x0049D588u) = *p++;
            ch = *p++;
            continue;
        case 0x87u:
            G_U32(0x0049D590u) = *p++;
            ch = *p++;
            continue;
        case 0x88u:
            G_U32(0x0049D59Cu) = G_U32(0x0049D59Cu) + font[6];
            ch = *p++;
            continue;
        case 0x89u: {
            uint8_t idx = *p++;
            const uint8_t *sub = (const uint8_t *)(uintptr_t)(*(const uint32_t *)(uintptr_t)(G_U32(0x0049D58Cu) + (uint32_t)idx * 4u));
            if (sub != NULL && sp < 5) {
                stack[++sp] = p;
                p = sub;
                ch = *p++;
                continue;
            }
            break;
        }
        case 0x8Au: {
            uint8_t idx = *p++;
            int32_t val = *(const int32_t *)(uintptr_t)(G_U32(0x0049D594u) + (uint32_t)idx * 4u);
            snprintf(num_buf, sizeof(num_buf), (const char *)0x004604F8u, val);
            if (sp < 5) {
                stack[++sp] = p;
                p = (const uint8_t *)num_buf;
                ch = *p++;
                continue;
            }
            break;
        }
        case 0x8Bu: {
            uint8_t fl = *p++;
            if (fl == 0) {
                reimpl_Font_SetShade(font, G_I32(0x004604D0u));
                break;
            }
            uint32_t t = G_U32(0x0047A994u) & 7u;
            if (t > 3u) t = 7u - t;
            reimpl_Font_SetShade(font, (int32_t)((t * G_U32(0x004604D0u) | 4u) >> 2));
            ch = *p++;
            continue;
        }
        default:
            break;
        }
        ch = *p++;
    }
}
AB_WRAP_V5(0x0041F440u, Font_DrawFormattedText, uint32_t, uint32_t, const uint8_t *, uint32_t, uint32_t *)

/* @va 0x0041F7A0 @name Font_SetShade @status VERIFIED_AB */
static void __cdecl reimpl_Font_SetShade(uint32_t *font, int32_t shade) {
    CALL_CEL_SHADE8(font[0], shade);
}
AB_WRAP_V2(0x0041F7A0u, Font_SetShade, uint32_t *, int32_t)

void reimpl_register_font_text(void) {
    AB_REG(0x00408D50u, FontItem_SetPalette, 2);
    AB_REG(0x00408D70u, FontItem_SetPaletteAlt, 2);
    AB_REG(0x00408D90u, Cel_SetPalette, 2);
    AB_REG(0x00408DA0u, FontItem_SetPos, 2);
    AB_REG(0x00408DE0u, FontItem_GetSize, 2);
    AB_REG(0x00408E20u, FontItem_GetPalette, 2);
    AB_REG(0x004093F0u, FontCel_Create, 2);
    AB_REG(0x004094A0u, FontCel_Clone, 2);
    AB_REG(0x004094E0u, FontCel_StubNoOp, 0);
    AB_REG(0x004094F0u, FontCel_RenderString, 2);
    AB_REG(0x004096D0u, FontCel_SetPalette, 2);
    AB_REG(0x004096F0u, FontCel_SetColorBank, 2);
    AB_REG(0x00409700u, FontCel_SetAlignment, 2);
    AB_REG(0x00409710u, FontCel_GetSize, 2);
    AB_REG(0x00409750u, FontCel_GetPalette, 2);
    AB_REG(0x00409770u, FontCel_SetPosFixed, 2);
    AB_REG(0x00409790u, FontCel_SetPaletteAlt, 2);
    AB_REG(0x0041F390u, Font_InitDefault, 0);
    AB_REG(0x0041F3B0u, Font_SetupMetrics, 2);
    AB_REG(0x0041F3E0u, Font_DrawGlyph, 2);
    AB_REG(0x0041F440u, Font_DrawFormattedText, 2);
    AB_REG(0x0041F7A0u, Font_SetShade, 2);
}
