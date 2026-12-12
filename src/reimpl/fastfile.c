/*
 * fastfile.c - Phase 2 Batch 10C: FastFile subsystem (36/36 functions).
 *
 * Includes FastFile archive reader, EA Codex/Huff/BTree/Delta/RLE/RefPack
 * decompressors, CCB/IFF chunk loaders, and LZHUF decompressor.
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"
#include "host/low_alloc.h"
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

typedef HANDLE  (__stdcall *fn_create_file_a_t)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef void   *(__cdecl *fn_bsearch_t)(const void *key, const void *base, size_t num, size_t width, const void *cmp);
typedef void    (__cdecl *fn_void_t)(void);
typedef void    (__cdecl *fn_mem_free_t)(void *p);
typedef void   *(__cdecl *fn_mem_alloc_t)(size_t sz, uint32_t flags);
typedef uint32_t (__cdecl *fn_bswap32_t)(uint32_t v);
typedef void   *(__cdecl *fn_get_scratch_t)(uint32_t handle);
typedef int32_t (__cdecl *fn_crt_open_t)(const char *path, int32_t flags, int32_t mode);
typedef int32_t (__cdecl *fn_crt_close_t)(int32_t fd);
typedef int32_t (__cdecl *fn_crt_lseek_t)(int32_t fd, int32_t offset, int32_t origin);
typedef int32_t (__cdecl *fn_crt_read_t)(int32_t fd, void *buf, uint32_t count);

#define CALL_BSEARCH        ((fn_bsearch_t)SH_FN(0x004474F0u))
#define CALL_NET_SYNC_RESET ((fn_void_t)SH_FN(0x00419D80u))
#define CALL_MEM_ALLOC      ((fn_mem_alloc_t)SH_FN(0x004299E0u))
#define CALL_MEM_FREE       ((fn_mem_free_t)SH_FN(0x00429B00u))
#define CALL_BSWAP32        ((fn_bswap32_t)SH_FN(0x00429950u))
#define CALL_GET_SCRATCH    ((fn_get_scratch_t)SH_FN(0x004045E0u))
#define CALL_CRT_OPEN       ((fn_crt_open_t)SH_FN(0x00457080u))
#define CALL_CRT_CLOSE      ((fn_crt_close_t)SH_FN(0x00455F30u))
#define CALL_CRT_LSEEK      ((fn_crt_lseek_t)SH_FN(0x00451E40u))
#define CALL_CRT_READ       ((fn_crt_read_t)SH_FN(0x00457710u))

static void     __cdecl reimpl_FastFile_Fini(uint32_t *ff);
static uint32_t __cdecl reimpl_Codex_HuffDecode(const uint8_t *src, uint8_t *dst, int32_t do_decode);
static int32_t  __cdecl reimpl_FastFile_DecompressBTree(const uint8_t *src, uint8_t *dst);
static void     __cdecl reimpl_FastFile_BTreeEmitByte(uint8_t sym);
static uint32_t __cdecl reimpl_FastFile_DecompressDelta(const uint8_t *src, uint8_t *dst);
static int32_t  __cdecl reimpl_FastFile_DecompressRLE(const uint8_t *src, uint8_t *dst);
static int32_t  __cdecl reimpl_FastFile_DecompressRefPack(const uint8_t *src, uint8_t *dst, int32_t do_decode);
static const char *__cdecl reimpl_FastFile_SkipCopyrightHeader(const char *src);
static uint32_t __cdecl reimpl_FastFile_ReadBE32(const uint8_t *p);
static uint32_t __cdecl reimpl_FastFile_ReadLE32(const uint32_t *p);
static void    *__cdecl reimpl_FastFile_LoadFileAlloc(const char *path, uint32_t *out_size, uint32_t flags);
static uint32_t __cdecl reimpl_FastFile_LoadFileIntoBuffer(const char *path, uint32_t *out_size, char *buf, uint32_t max_size);
static void     __cdecl reimpl_Lzh_StartHuff(void);
static void     __cdecl reimpl_Lzh_Reconst(void);
static void     __cdecl reimpl_Lzh_UpdateTree(int32_t c);
static uint32_t __cdecl reimpl_Lzh_GetBit(void);
static uint32_t __cdecl reimpl_Lzh_GetByte(void);
static int32_t  __cdecl reimpl_Lzh_DecodeChar(void);
static uint32_t __cdecl reimpl_Lzh_DecodePosition(void);
static void     __cdecl reimpl_Lzh_Decode(void);
static int32_t  __cdecl reimpl_Lzh_ReadHeaderBE(uint8_t *dst, int32_t count);
static uint8_t  __cdecl reimpl_Lzh_ReadInByte(void);
static void     __cdecl reimpl_Lzh_WriteOutByte(uint8_t b);

/* =========================================================================
 * FastFile Archive Reader (5)
 * ========================================================================= */

/* @va 0x00401FE0 @name FastFile_Init @status VERIFIED_AB */
static uint32_t * __cdecl reimpl_FastFile_Init(const char *path, int32_t max_handles) {
    static fn_create_file_a_t s_create_file = NULL;
    if (s_create_file == NULL) {
        s_create_file = (fn_create_file_a_t)shim_resolve("KERNEL32.dll", "CreateFileA", 0, NULL);
    }

    HANDLE h = s_create_file(path, 0x80000000u, 1u, NULL, 3u, 0x10000000u, NULL);
    if (h == NULL || h == INVALID_HANDLE_VALUE) {
        OutputDebugStringA((const char *)(uintptr_t)0x0045A15Cu);
        OutputDebugStringA(path);
        OutputDebugStringA((const char *)(uintptr_t)0x0045A158u);
        return NULL;
    }

    int32_t count = 0;
    DWORD nread = 0;
    if (!ReadFile(h, &count, 4, &nread, NULL) || nread != 4) {
        OutputDebugStringA((const char *)(uintptr_t)0x0045A13Cu);
        CloseHandle(h);
        return NULL;
    }

    uint32_t *ff = (uint32_t *)sh_low_calloc(1, (size_t)(max_handles * 0x10 + count * 0x11 + 0x18));
    if (ff == NULL) {
        CloseHandle(h);
        return NULL;
    }

    memset(ff, 0, (size_t)(max_handles * 0x10 + 0x18));
    ff[0] = (uint32_t)(uintptr_t)h;
    ff[3] = (uint32_t)(uintptr_t)(ff + 6);
    ff[1] = (uint32_t)(uintptr_t)(ff + 6 + max_handles * 4);
    ff[4] = (uint32_t)max_handles;
    ff[2] = (uint32_t)count;

    if (!ReadFile(h, (LPVOID)(uintptr_t)ff[1], (DWORD)(count * 0x11), &nread, NULL) ||
        nread != (DWORD)(count * 0x11)) {
        OutputDebugStringA((const char *)(uintptr_t)0x0045A13Cu);
        reimpl_FastFile_Fini(ff);
        return NULL;
    }

    ff[5] = *(const uint32_t *)(uintptr_t)(ff[1] + (uint32_t)(count * 0x11 - 0x11));
    return ff;
}
AB_WRAP_R2(0x00401FE0u, FastFile_Init, uint32_t *, const char *, int32_t)

/* @va 0x00402160 @name FastFile_Fini @status VERIFIED_AB */
static void __cdecl reimpl_FastFile_Fini(uint32_t *ff) {
    if (ff != NULL) {
        if (ff[0] != 0) {
            CloseHandle((HANDLE)(uintptr_t)ff[0]);
            ff[0] = 0;
        }
        sh_low_free(ff);
    }
}
AB_WRAP_V1(0x00402160u, FastFile_Fini, uint32_t *)

/* @va 0x00402190 @name FastFile_Open @status VERIFIED_AB */
static uint32_t __cdecl reimpl_FastFile_Open(const uint32_t *ff, const char *name) {
    if (ff == NULL || ff[1] == 0) {
        OutputDebugStringA((const char *)(uintptr_t)0x0045A1E4u);
        return 0;
    }
    if (name == NULL || name[0] == '\0') {
        OutputDebugStringA((const char *)(uintptr_t)0x0045A1C4u);
        return 0;
    }

    struct {
        uint32_t pad;
        char name[16];
    } key;
    strcpy(key.name, name);

    const uint8_t *entry = (const uint8_t *)CALL_BSEARCH(
        &key, (const void *)(uintptr_t)ff[1], (size_t)ff[2], 0x11u, (const void *)SH_FN(0x00401FC0u));
    if (entry != NULL) {
        uint32_t max_h = ff[4];
        int32_t *slots = (int32_t *)(uintptr_t)ff[3];
        for (uint32_t i = 0; i < max_h; i++) {
            int32_t *s = slots + i * 4;
            if (s[0] == 0) {
                int32_t off = *(const int32_t *)entry;
                int32_t next_off = *(const int32_t *)(entry + 0x11);
                s[0] = 1;
                s[1] = off;
                s[2] = next_off - off;
                s[3] = (int32_t)(uintptr_t)entry;
                return (uint32_t)(uintptr_t)s;
            }
        }
        OutputDebugStringA((const char *)(uintptr_t)0x0045A1A0u);
        return 0;
    }

    OutputDebugStringA((const char *)(uintptr_t)0x0045A188u);
    OutputDebugStringA(name);
    OutputDebugStringA((const char *)(uintptr_t)0x0045A178u);
    return 0;
}
AB_WRAP_R2(0x00402190u, FastFile_Open, uint32_t, const uint32_t *, const char *)

/* @va 0x004022C0 @name FastFile_Close @status VERIFIED_AB */
static int32_t __cdecl reimpl_FastFile_Close(int32_t *fh) {
    if (fh != NULL && fh[0] == 1) {
        fh[0] = 0;
        return 1;
    }
    OutputDebugStringA((const char *)(uintptr_t)0x0045A204u);
    return 0;
}
AB_WRAP_R1(0x004022C0u, FastFile_Close, int32_t, int32_t *)

/* @va 0x004022F0 @name FastFile_Read @status VERIFIED_AB */
static uint8_t __cdecl reimpl_FastFile_Read(const uint32_t *ff, int32_t *fh, void *buf, DWORD size) {
    if (ff == NULL) {
        OutputDebugStringA((const char *)(uintptr_t)0x0045A28Cu);
        return 0;
    }
    if (fh == NULL || fh[0] != 1) {
        OutputDebugStringA((const char *)(uintptr_t)0x0045A26Cu);
        return 0;
    }
    if ((int32_t)size < 0) {
        OutputDebugStringA((const char *)(uintptr_t)0x0045A24Cu);
        return 0;
    }
    int32_t end_off = *(const int32_t *)(uintptr_t)((uint32_t)fh[3] + 0x11u);
    if (end_off < (int32_t)((uint32_t)fh[1] + size)) {
        OutputDebugStringA((const char *)(uintptr_t)0x0045A224u);
        return 0;
    }
    DWORD nread = 0;
    SetFilePointer((HANDLE)(uintptr_t)ff[0], fh[1], NULL, FILE_BEGIN);
    ReadFile((HANDLE)(uintptr_t)ff[0], buf, size, &nread, NULL);
    fh[1] += (int32_t)nread;
    return (uint8_t)(nread == size);
}
AB_WRAP_R4(0x004022F0u, FastFile_Read, uint8_t, const uint32_t *, int32_t *, void *, DWORD)

/* =========================================================================
 * EA Codex / Huff / BTree / Delta / RLE / RefPack Decompressors (9)
 * ========================================================================= */

/* @va 0x004054A0 @name Codex_Decompress @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Codex_Decompress(const char *src, uint8_t *dst, int32_t abort_on_err) {
    uint8_t *p = (uint8_t *)(uintptr_t)reimpl_FastFile_SkipCopyrightHeader(src);
    uint8_t b4 = p[4];
    uint32_t sz = ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 8) | (uint32_t)b4;

    if (p[1] == 0xFBu) {
        switch (p[0] & 0xFEu) {
        case 0x10u:
            return (uint32_t)reimpl_FastFile_DecompressRefPack(p, dst, 1);
        case 0x30u:
        case 0x32u:
        case 0x34u:
            return reimpl_Codex_HuffDecode(p, dst, 1);
        case 0x46u:
            return (uint32_t)reimpl_FastFile_DecompressBTree(p, dst);
        case 0x60u:
        case 0x62u:
        case 0x66u:
        case 0x72u:
            return reimpl_FastFile_DecompressDelta(p, dst);
        case 0x6Au:
        case 0x6Eu:
            memcpy(p + 5, dst, sz);
            return sz;
        case 0x7Au:
            reimpl_FastFile_DecompressRLE(p, dst);
            break;
        default:
            if (abort_on_err != 0) {
                CALL_NET_SYNC_RESET();
                return 0;
            }
            break;
        }
    }
    return 0;
}
AB_WRAP_R3(0x004054A0u, Codex_Decompress, uint32_t, const char *, uint8_t *, int32_t)

/* Helper for Codex_HuffDecode variable-length integer decoding */
static int32_t huff_read_varint(const uint8_t **pp, uint32_t *pbits, uint32_t *pbuf, int32_t *pavail) {
    const uint8_t *src = *pp;
    uint32_t bits = *pbits;
    uint32_t buf = *pbuf;
    int32_t avail = *pavail;
    int32_t val;

    if ((int32_t)bits < 0) {
        uint32_t top = bits >> 29;
        bits <<= 3;
        avail -= 3;
        if (avail < 0) {
            buf = (uint32_t)src[1] | (((uint32_t)src[0] | (buf << 8)) << 8);
            bits = buf << ((uint32_t)(-avail) & 31u);
            avail += 16;
            src += 2;
        }
        val = (int32_t)(top - 4u);
    } else {
        int32_t n = 2;
        uint32_t cur;
        if ((bits & 0xFFFF0000u) == 0) {
            int neg;
            do {
                n++;
                uint32_t next = bits << 1;
                avail--;
                if (avail < 0) {
                    buf = (uint32_t)src[1] | (((uint32_t)src[0] | (buf << 8)) << 8);
                    next = buf << ((uint32_t)(-avail) & 31u);
                    avail += 16;
                    src += 2;
                }
                neg = ((int32_t)bits >= 0);
                bits = next;
            } while (neg);
            cur = bits;
        } else {
            do {
                cur = bits;
                bits = cur << 1;
                n++;
            } while ((int32_t)bits >= 0);
            cur <<= 2;
            avail = avail - n + 1;
            if (avail < 0) {
                buf = (uint32_t)src[1] | (((uint32_t)src[0] | (buf << 8)) << 8);
                cur = buf << ((uint32_t)(-avail) & 31u);
                avail += 16;
                src += 2;
            }
        }
        if (n < 17) {
            bits = cur << ((uint32_t)n & 31u);
            avail -= n;
            if (avail < 0) {
                buf = (uint32_t)src[1] | (((uint32_t)src[0] | (buf << 8)) << 8);
                bits = buf << ((uint32_t)(-avail) & 31u);
                avail += 16;
                src += 2;
            }
            val = (int32_t)((cur >> ((uint32_t)(32 - n) & 31u)) + (1u << ((uint32_t)n & 31u)) - 4u);
        } else {
            uint32_t hi = cur << ((uint32_t)(n - 16) & 31u);
            avail = avail - n + 16;
            if (avail < 0) {
                buf = (uint32_t)src[1] | (((uint32_t)src[0] | (buf << 8)) << 8);
                hi = buf << ((uint32_t)(-avail) & 31u);
                avail += 16;
                src += 2;
            }
            bits = hi << 16;
            avail -= 16;
            if (avail < 0) {
                buf = (uint32_t)src[1] | (((uint32_t)src[0] | (buf << 8)) << 8);
                bits = buf << ((uint32_t)(-avail) & 31u);
                avail += 16;
                src += 2;
            }
            val = (int32_t)((((cur >> ((uint32_t)(48 - n) & 31u)) << 16) | (hi >> 16)) - 4u + (1u << ((uint32_t)n & 31u)));
        }
    }

    *pp = src;
    *pbits = bits;
    *pbuf = buf;
    *pavail = avail;
    return val;
}

/* @va 0x00405650 @name Codex_HuffDecode @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Codex_HuffDecode(const uint8_t *src, uint8_t *dst, int32_t do_decode) {
    if (src == NULL) return 0;

    uint16_t hdr = (uint16_t)(((uint16_t)src[0] << 8) | src[1]);
    const uint8_t *p = src + 4;
    uint32_t buf = ((uint32_t)hdr << 16) | ((uint32_t)src[2] << 8) | src[3];
    int32_t avail = 0;
    uint32_t bits = buf << 16;

    if ((src[0] & 1u) != 0) {
        p = src + 8;
        avail = 8;
        buf = ((uint32_t)src[5] << 16) | ((uint32_t)src[6] << 8) | src[7];
        bits = buf << 8;
    }

    hdr &= 0xFEFFu;
    uint32_t hi8 = bits >> 24;
    bits <<= 8;
    avail -= 8;
    if (avail < 0) {
        buf = (uint32_t)p[1] | (((uint32_t)p[0] | (buf << 8)) << 8);
        bits = buf << ((uint32_t)(-avail) & 31u);
        avail += 16;
        p += 2;
    }

    uint32_t lo16 = bits >> 16;
    bits <<= 16;
    avail -= 16;
    if (avail < 0) {
        buf = (uint32_t)p[1] | (((uint32_t)p[0] | (buf << 8)) << 8);
        bits = buf << ((uint32_t)(-avail) & 31u);
        avail += 16;
        p += 2;
    }

    uint32_t unpacked_size = (hi8 << 16) | lo16;
    if (do_decode == 0) return unpacked_size;

    uint8_t esc_sym = (uint8_t)(bits >> 24);
    bits <<= 8;
    avail -= 8;
    if (avail < 0) {
        buf = (uint32_t)p[1] | (((uint32_t)p[0] | (buf << 8)) << 8);
        bits = buf << ((uint32_t)(-avail) & 31u);
        avail += 16;
        p += 2;
    }

    int32_t len_counts[16];
    uint32_t max_code[16];
    int32_t base_off[16];
    uint8_t used_sym[256];
    uint8_t sym_order[256];
    uint8_t fast_sym[256];
    uint8_t fast_len[256];

    int32_t bitlen = 1;
    int32_t total_syms = 0;
    int32_t code_acc = 0;
    int32_t max_bitlen;
    for (;;) {
        base_off[bitlen] = code_acc * 2 - total_syms;
        int32_t cnt = huff_read_varint(&p, &bits, &buf, &avail);
        total_syms += cnt;
        code_acc = code_acc * 2 + cnt;
        len_counts[bitlen] = cnt;
        uint32_t lim = 0;
        if (cnt != 0) {
            lim = ((uint32_t)code_acc << ((uint32_t)(16 - bitlen) & 31u)) & 0xFFFFu;
        }
        max_code[bitlen] = lim;
        max_bitlen = bitlen;
        bitlen++;
        if (cnt != 0 && lim == 0) break;
    }
    max_code[max_bitlen] = 0xFFFFFFFFu;

    memset(used_sym, 0, sizeof(used_sym));
    uint8_t cur_sym = 0xFFu;
    for (int32_t i = 0; i < total_syms; i++) {
        int32_t skip = huff_read_varint(&p, &bits, &buf, &avail) + 1;
        do {
            cur_sym = (uint8_t)(cur_sym + 1u);
            if (used_sym[cur_sym] == 0) skip--;
        } while (skip != 0);
        sym_order[i] = cur_sym;
        used_sym[cur_sym] = 1;
    }

    memset(fast_len, 0x40, sizeof(fast_len));
    const uint8_t *sp = sym_order;
    uint8_t *fs = fast_sym;
    uint8_t *fl = fast_len;
    int32_t esc_len = 0;

    for (int32_t bl = 1; bl <= max_bitlen && bl <= 8; bl++) {
        int32_t rep = 1 << (8 - bl);
        int32_t cnt = len_counts[bl];
        while (cnt > 0) {
            cnt--;
            uint8_t sym = *sp++;
            int32_t clen = bl;
            if (sym == esc_sym) {
                esc_len = bl;
                clen = 0x60;
            }
            for (int32_t r = 0; r < rep; r++) {
                *fs++ = sym;
                *fl++ = (uint8_t)clen;
            }
        }
    }

    uint8_t *out = dst;
    for (;;) {
        uint32_t flen = fast_len[bits >> 24];
        avail -= (int32_t)flen;
        while (avail >= 0) {
            uint32_t idx = bits >> 24;
            bits <<= (flen & 31u);
            *out++ = fast_sym[idx];
            flen = fast_len[bits >> 24];
            avail -= (int32_t)flen;
        }
        avail += 16;
        if (avail >= 0) {
            *out++ = fast_sym[bits >> 24];
            buf = (uint32_t)p[1] | (((uint32_t)p[0] | (buf << 8)) << 8);
            bits = buf << ((uint32_t)(16 - avail) & 31u);
            p += 2;
            continue;
        }

        int32_t bl;
        if (flen == 0x60u) {
            bl = esc_len;
        } else {
            bl = 8;
            do {
                bl++;
            } while (max_code[bl] <= (bits >> 16));
        }

        uint32_t code = bits >> ((uint32_t)(32 - bl) & 31u);
        avail = (int32_t)flen - 16 + avail - bl;
        bits <<= ((uint32_t)bl & 31u);
        uint8_t sym = sym_order[(int32_t)code - base_off[bl]];

        if (sym != esc_sym) {
            if (avail < 0) {
                buf = (uint32_t)p[1] | (((uint32_t)p[0] | (buf << 8)) << 8);
                bits = buf << ((uint32_t)(-avail) & 31u);
                avail += 16;
                p += 2;
            }
            *out++ = sym;
            continue;
        }

        if (avail < 0) {
            buf = (uint32_t)p[1] | (((uint32_t)p[0] | (buf << 8)) << 8);
            bits = buf << ((uint32_t)(-avail) & 31u);
            avail += 16;
            p += 2;
        }

        int32_t run = huff_read_varint(&p, &bits, &buf, &avail);
        if (run != 0) {
            uint8_t prev = out[-1];
            for (int32_t r = 0; r < run; r++) *out++ = prev;
            continue;
        }

        uint32_t next_bits = bits << 1;
        avail--;
        if (avail < 0) {
            buf = (uint32_t)p[1] | (((uint32_t)p[0] | (buf << 8)) << 8);
            next_bits = buf << ((uint32_t)(-avail) & 31u);
            avail += 16;
            p += 2;
        }
        if ((int32_t)bits >= 0) {
            uint8_t lit = (uint8_t)(next_bits >> 24);
            bits = next_bits << 8;
            avail -= 8;
            if (avail < 0) {
                buf = (uint32_t)p[1] | (((uint32_t)p[0] | (buf << 8)) << 8);
                bits = buf << ((uint32_t)(-avail) & 31u);
                avail += 16;
                p += 2;
            }
            *out++ = lit;
            continue;
        }
        break;
    }

    if (hdr == 0x32FBu) {
        uint8_t acc = 0;
        for (uint32_t i = 0; i < unpacked_size; i++) {
            acc = (uint8_t)(acc + dst[i]);
            dst[i] = acc;
        }
    } else if (hdr == 0x34FBu) {
        uint8_t d1 = 0, d2 = 0;
        for (uint32_t i = 0; i < unpacked_size; i++) {
            d1 = (uint8_t)(d1 + dst[i]);
            d2 = (uint8_t)(d2 + d1);
            dst[i] = d2;
        }
    }
    return unpacked_size;
}
AB_WRAP_R3(0x00405650u, Codex_HuffDecode, uint32_t, const uint8_t *, uint8_t *, int32_t)

/* @va 0x00406330 @name FastFile_DecompressBTree @status VERIFIED_AB */
static int32_t __cdecl reimpl_FastFile_DecompressBTree(const uint8_t *src, uint8_t *dst) {
    if (src == NULL) return 0;

    /* Allocate the three 256-byte BTree tables in the low-4GB arena so 32-bit guest
     * globals 0x004836B0/B4/B8 never truncate x64 stack addresses. */
    uint8_t *tbl_buf = (uint8_t *)sh_low_malloc(768u);
    if (!tbl_buf) return 0;
    uint8_t *flag_tbl  = tbl_buf;
    uint8_t *left_tbl  = tbl_buf + 256u;
    uint8_t *right_tbl = tbl_buf + 512u;

    G_SET_PTR(0x004836C0u, (void *)(uintptr_t)src);
    G_SET_PTR(0x004836BCu, dst);
    G_SET_PTR(0x004836B0u, flag_tbl);
    G_SET_PTR(0x004836B8u, left_tbl);
    G_SET_PTR(0x004836B4u, right_tbl);

    const uint8_t *p = src + 2;
    if (((uint32_t)src[0] << 8) + (uint32_t)src[1] == 0x47FBu) {
        p = src + 5;
    }
    int32_t unpacked = ((int32_t)p[0] << 16) | ((int32_t)p[1] << 8) | (int32_t)p[2];
    p += 3;

    memset(flag_tbl, 0, 256u);
    uint8_t esc = *p++;
    flag_tbl[esc] = 1;
    uint32_t nodes = *p++;
    while (nodes != 0) {
        uint8_t sym = *p++;
        left_tbl[sym] = *p++;
        right_tbl[sym] = *p++;
        flag_tbl[sym] = 0xFFu;
        nodes--;
    }

    G_SET_PTR(0x004836C0u, (void *)(uintptr_t)p);
    for (;;) {
        const uint8_t *cur = (const uint8_t *)G_PTR(0x004836C0u);
        uint8_t b = *cur++;
        G_SET_PTR(0x004836C0u, (void *)(uintptr_t)cur);
        if (flag_tbl[b] == 0) {
            uint8_t *out = (uint8_t *)G_PTR(0x004836BCu);
            *out++ = b;
            G_SET_PTR(0x004836BCu, out);
        } else if ((int8_t)flag_tbl[b] < 0) {
            reimpl_FastFile_BTreeEmitByte(left_tbl[b]);
            reimpl_FastFile_BTreeEmitByte(right_tbl[b]);
        } else {
            uint8_t lit = *cur++;
            G_SET_PTR(0x004836C0u, (void *)(uintptr_t)cur);
            if (lit == 0) break;
            uint8_t *out = (uint8_t *)G_PTR(0x004836BCu);
            *out++ = lit;
            G_SET_PTR(0x004836BCu, out);
        }
    }
    sh_low_free(tbl_buf);
    return unpacked;
}
AB_WRAP_R2(0x00406330u, FastFile_DecompressBTree, int32_t, const uint8_t *, uint8_t *)

/* @va 0x004064F0 @name FastFile_BTreeEmitByte @status VERIFIED_AB */
static void __cdecl reimpl_FastFile_BTreeEmitByte(uint8_t sym) {
    const uint8_t *flags = (const uint8_t *)G_PTR(0x004836B0u);
    const uint8_t *left  = (const uint8_t *)G_PTR(0x004836B8u);
    const uint8_t *right = (const uint8_t *)G_PTR(0x004836B4u);
    while (flags[sym] != 0) {
        reimpl_FastFile_BTreeEmitByte(left[sym]);
        sym = right[sym];
    }
    uint8_t *out = (uint8_t *)G_PTR(0x004836BCu);
    *out++ = sym;
    G_SET_PTR(0x004836BCu, out);
}
AB_WRAP_V1(0x004064F0u, FastFile_BTreeEmitByte, uint8_t)

/* @va 0x00406540 @name FastFile_DecompressDelta @status VERIFIED_AB */
static uint32_t __cdecl reimpl_FastFile_DecompressDelta(const uint8_t *src, uint8_t *dst) {
    if (src == NULL) return 0;
    const uint8_t *p = src + 2;
    uint32_t hdr = ((uint32_t)src[0] << 8) + (uint32_t)src[1];
    if (hdr == 0x62FBu) p = src + 5;
    else if (hdr == 0x66FBu) p = src + 6;

    uint32_t sz = (((uint32_t)p[0] << 8) + (uint32_t)p[1]) * 0x100u + (uint32_t)p[2];
    p += 3;
    uint8_t acc = 0;
    for (uint32_t i = 0; i < sz; i++) {
        acc = (uint8_t)(acc + *p++);
        dst[i] = acc;
    }
    return sz;
}
AB_WRAP_R2(0x00406540u, FastFile_DecompressDelta, uint32_t, const uint8_t *, uint8_t *)

/* @va 0x004065C0 @name FastFile_DecompressRLE @status VERIFIED_AB */
static int32_t __cdecl reimpl_FastFile_DecompressRLE(const uint8_t *src, uint8_t *dst) {
    if (src == NULL) return 0;
    const uint8_t *p = src + 2;
    if (((uint32_t)src[0] << 8) + (uint32_t)src[1] == 0x7BFBu) {
        p = src + 5;
    }
    int32_t sz = (int32_t)((((uint32_t)p[0] << 8) + (uint32_t)p[1]) * 0x100u + (uint32_t)p[2]);
    uint32_t unit = p[3];
    uint8_t cnt_bytes = p[4];
    p += 5;

    int32_t run;
    do {
        run = (int32_t)(int8_t)(*p++);
        for (int32_t k = (int32_t)cnt_bytes - 1; k > 0; k--) {
            run = run * 0x100 + (int32_t)(*p++);
        }
        if (run < 0) {
            int32_t n = -(run * (int32_t)unit);
            for (int32_t i = 0; i < n; i++) *dst++ = *p++;
        } else if (run != 0) {
            int32_t rep = run + 1;
            for (int32_t r = 0; r < rep; r++) {
                for (uint32_t u = 0; u < unit; u++) *dst++ = p[u];
            }
            p += unit;
        }
    } while (run != 0);
    return sz;
}
AB_WRAP_R2(0x004065C0u, FastFile_DecompressRLE, int32_t, const uint8_t *, uint8_t *)

/* @va 0x00406690 @name FastFile_DecompressRefPack @status VERIFIED_AB */
static int32_t __cdecl reimpl_FastFile_DecompressRefPack(const uint8_t *src, uint8_t *dst, int32_t do_decode) {
    if (src == NULL) return 0;
    const uint8_t *p = src + 2;
    if (((((uint32_t)src[0] << 8) + (uint32_t)src[1]) & 0x100u) != 0) {
        p = src + 5;
    }
    int32_t sz = (int32_t)((((uint32_t)p[0] << 8) + (uint32_t)p[1]) * 0x100u + (uint32_t)p[2]);
    p += 3;
    if (do_decode == 0) return sz;

    for (;;) {
        uint8_t b0 = *p++;
        if ((b0 & 0x80u) == 0) {
            uint8_t b1 = *p++;
            uint32_t lit = b0 & 3u;
            while (lit-- != 0) *dst++ = *p++;
            uint8_t *ref = dst - (int32_t)(((uint32_t)(b0 & 0x60u) << 3) + (uint32_t)b1) - 1;
            int32_t len = (int32_t)((b0 & 0x1Cu) >> 2) + 3;
            while (len-- != 0) *dst++ = *ref++;
        } else if ((b0 & 0x40u) == 0) {
            uint8_t b1 = *p++;
            uint8_t b2 = *p++;
            uint32_t lit = (uint32_t)(b1 >> 6);
            while (lit-- != 0) *dst++ = *p++;
            uint8_t *ref = dst - (int32_t)(((uint32_t)(b1 & 0x3Fu) << 8) + (uint32_t)b2) - 1;
            int32_t len = (int32_t)(b0 & 0x3Fu) + 4;
            while (len-- != 0) *dst++ = *ref++;
        } else if ((b0 & 0x20u) == 0) {
            uint8_t b1 = *p++;
            uint8_t b2 = *p++;
            uint8_t b3 = *p++;
            uint32_t lit = b0 & 3u;
            while (lit-- != 0) *dst++ = *p++;
            uint8_t *ref = dst - (int32_t)((((uint32_t)(b0 & 0x10u) >> 4) << 16) + ((uint32_t)b1 << 8) + (uint32_t)b2) - 1;
            int32_t len = (int32_t)(((uint32_t)(b0 & 0x0Cu) << 6) + (uint32_t)b3) + 5;
            while (len-- != 0) *dst++ = *ref++;
        } else if (b0 <= 0xFBu) {
            int32_t quads = (int32_t)(b0 & 0x1Fu) + 1;
            while (quads-- != 0) {
                *dst++ = *p++;
                *dst++ = *p++;
                *dst++ = *p++;
                *dst++ = *p++;
            }
        } else {
            uint32_t lit = b0 & 3u;
            while (lit-- != 0) *dst++ = *p++;
            break;
        }
    }
    return sz;
}
AB_WRAP_R3(0x00406690u, FastFile_DecompressRefPack, int32_t, const uint8_t *, uint8_t *, int32_t)

/* @va 0x00406880 @name FastFile_SkipCopyrightHeader @status VERIFIED_AB */
static const char * __cdecl reimpl_FastFile_SkipCopyrightHeader(const char *src) {
    if (strncmp(src, (const char *)(uintptr_t)0x0045B0BCu, 9) != 0) {
        return src;
    }
    return src + strlen(src) + 1;
}
AB_WRAP_R1(0x00406880u, FastFile_SkipCopyrightHeader, const char *, const char *)

/* @va 0x004068C0 @name FastFile_Decompress @status VERIFIED_AB */
static uint32_t __cdecl reimpl_FastFile_Decompress(const char *src, uint8_t *dst) {
    return reimpl_Codex_Decompress(src, dst, 1);
}
AB_WRAP_R2(0x004068C0u, FastFile_Decompress, uint32_t, const char *, uint8_t *)

/* =========================================================================
 * CCB / Chunk / File Loaders (10)
 * ========================================================================= */

/* @va 0x00416D60 @name FastFile_FreeLoadedBuffer @status VERIFIED_AB */
static int32_t __cdecl reimpl_FastFile_FreeLoadedBuffer(void *ptr) {
    CALL_MEM_FREE(ptr);
    return 0;
}
AB_WRAP_R1(0x00416D60u, FastFile_FreeLoadedBuffer, int32_t, void *)

/* @va 0x00416D70 @name FastFile_LoadCCBFile @status VERIFIED_AB */
static int32_t __cdecl reimpl_FastFile_LoadCCBFile(const char *name, uint32_t *out_ptrs, uint32_t unused, uint32_t flags) {
    (void)unused;
    char path[80];
    memcpy(path, (const void *)(uintptr_t)0x0045DD90u, 14);
    strcat(path, name);
    strcat(path, (const char *)(uintptr_t)0x0045DD88u);

    uint32_t *buf = (uint32_t *)reimpl_FastFile_LoadFileAlloc(path, (uint32_t *)(uintptr_t)0x004A2730u, flags);
    G_SET_PTR(0x004A272Cu, buf);
    if (buf == NULL) return 0;

    uint32_t *cur = buf;
    uint32_t *end = (uint32_t *)((uint8_t *)buf + G_U32(0x004A2730u));
    uint32_t *slot = out_ptrs - 1;
    int32_t count = 0;
    uint8_t has_pdat = 0;
    uint8_t has_plut = (uint8_t)path[0];

    while (cur < end) {
        uint32_t tag = cur[0];
        if (tag == 0x20424343u) { /* "CCB " */
            slot++;
            has_plut = 0;
            has_pdat = 0;
            count++;
            *(uint32_t *)(uintptr_t)(*slot) = (uint32_t)(uintptr_t)(cur + 2);
        } else if (tag == 0x54414450u) { /* "PDAT" */
            if (has_pdat != 0) return 0;
            has_pdat = 1;
            uint8_t *cel = (uint8_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(*slot));
            uint32_t pdat_va = (uint32_t)(uintptr_t)(cur + 2);
            int32_t stride = *(const int32_t *)(cel + 0x38);
            int32_t height = *(const int32_t *)(cel + 0x44);
            *(uint32_t *)(cel + 0x24) = pdat_va;
            *(uint32_t *)(cel + 0x28) = (uint32_t)(uintptr_t)cur + (uint32_t)stride + 7u;
            *(uint32_t *)(cel + 0x2C) = (uint32_t)(uintptr_t)cur + (uint32_t)(height * stride) + 7u;
            *(uint32_t *)(cel + 0x30) = (uint32_t)(uintptr_t)cur + (uint32_t)((height - 1) * stride) + 8u;
        } else if (tag == 0x54554C50u) { /* "PLUT" */
            if (has_plut != 0) return 0;
            has_plut = 1;
            uint8_t *cel = (uint8_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(*slot));
            *(uint32_t *)(cel + 0x20) = (uint32_t)(uintptr_t)(cur + 2);
        }
        uint32_t chunk_sz = CALL_BSWAP32(cur[1]);
        cur = (uint32_t *)((uint8_t *)cur + chunk_sz + 8u);
    }
    return count;
}
AB_WRAP_R4(0x00416D70u, FastFile_LoadCCBFile, int32_t, const char *, uint32_t *, uint32_t, uint32_t)

/* @va 0x00416F30 @name FastFile_LoadChunkedFileBE @status VERIFIED_AB */
static uint8_t __cdecl reimpl_FastFile_LoadChunkedFileBE(const char *path, uint32_t *out_ptrs, uint32_t expect_tag, uint32_t flags) {
    uint8_t *buf = (uint8_t *)reimpl_FastFile_LoadFileAlloc(path, (uint32_t *)(uintptr_t)0x004A2730u, flags);
    G_SET_PTR(0x004A272Cu, buf);
    if (buf == NULL) return 3;

    uint8_t *end = buf + G_U32(0x004A2730u);
    uint8_t *cur = buf;
    while (cur < end) {
        if (reimpl_FastFile_ReadBE32(cur) == expect_tag) {
            *out_ptrs++ = (uint32_t)(uintptr_t)cur;
        } else {
            CALL_NET_SYNC_RESET();
        }
        cur += reimpl_FastFile_ReadBE32(cur + 4);
    }
    return 0;
}
AB_WRAP_R4(0x00416F30u, FastFile_LoadChunkedFileBE, uint8_t, const char *, uint32_t *, uint32_t, uint32_t)

/* @va 0x00416FB0 @name FastFile_LoadChunkedFileLE @status VERIFIED_AB */
static uint8_t __cdecl reimpl_FastFile_LoadChunkedFileLE(const char *path, uint32_t *out_ptrs, uint32_t expect_tag, uint32_t flags) {
    uint8_t *buf;
    if (flags == 0) {
        char *scratch = (char *)CALL_GET_SCRATCH(G_U32(0x0045F288u));
        buf = (uint8_t *)(uintptr_t)reimpl_FastFile_LoadFileIntoBuffer(
            path, (uint32_t *)(uintptr_t)0x004A2730u, scratch, 0x12C00u);
        G_SET_PTR(0x004A272Cu, buf);
        if (G_I32(0x004A2730u) < 0) return 3;
    } else {
        buf = (uint8_t *)reimpl_FastFile_LoadFileAlloc(path, (uint32_t *)(uintptr_t)0x004A2730u, flags);
        G_SET_PTR(0x004A272Cu, buf);
        if (buf == NULL) return 3;
    }

    uint8_t *end = buf + G_U32(0x004A2730u);
    uint8_t *cur = buf;
    G_SET_PTR(0x004A272Cu, buf);
    while (cur < end) {
        if (reimpl_FastFile_ReadBE32(cur) == expect_tag) {
            *out_ptrs++ = (uint32_t)(uintptr_t)cur;
        } else {
            CALL_NET_SYNC_RESET();
        }
        cur += reimpl_FastFile_ReadLE32((const uint32_t *)(cur + 4)) + 8u;
    }
    return 0;
}
AB_WRAP_R4(0x00416FB0u, FastFile_LoadChunkedFileLE, uint8_t, const char *, uint32_t *, uint32_t, uint32_t)

/* @va 0x00417070 @name FastFile_ReadBE32 @status VERIFIED_AB */
static uint32_t __cdecl reimpl_FastFile_ReadBE32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
AB_WRAP_R1(0x00417070u, FastFile_ReadBE32, uint32_t, const uint8_t *)

/* @va 0x004170B0 @name FastFile_ReadLE32 @status VERIFIED_AB */
static uint32_t __cdecl reimpl_FastFile_ReadLE32(const uint32_t *p) {
    return *p;
}
AB_WRAP_R1(0x004170B0u, FastFile_ReadLE32, uint32_t, const uint32_t *)

/* @va 0x004289E0 @name FastFile_FindIffChunk @status VERIFIED_AB */
static uint8_t __cdecl reimpl_FastFile_FindIffChunk(int32_t fd, const char *target_tag) {
    char tag[8];
    uint32_t raw_sz = 0;
    tag[4] = '\0';
    for (;;) {
        if (CALL_CRT_READ(fd, tag, 4u) != 4) return 0;
        if (strcmp(tag, target_tag) == 0) return 1;
        if (CALL_CRT_READ(fd, &raw_sz, 4u) != 4) return 0;
        uint32_t skip = (CALL_BSWAP32(raw_sz) + 1u) & 0xFFFFFFFEu;
        if (CALL_CRT_LSEEK(fd, (int32_t)skip, 1) == -1) return 0;
    }
}
AB_WRAP_R2(0x004289E0u, FastFile_FindIffChunk, uint8_t, int32_t, const char *)

/* @va 0x00429780 @name FastFile_LoadFileAlloc @status VERIFIED_AB */
static void * __cdecl reimpl_FastFile_LoadFileAlloc(const char *path, uint32_t *out_size, uint32_t flags) {
    int32_t fd = CALL_CRT_OPEN(path, 0x8000, 0);
    if (fd == -1) return NULL;

    int32_t fsz = CALL_CRT_LSEEK(fd, 0, 2);
    void *buf = CALL_MEM_ALLOC((size_t)fsz, flags);
    if (buf == NULL) {
        CALL_CRT_CLOSE(fd);
        return NULL;
    }

    CALL_CRT_LSEEK(fd, 0, 0);
    int32_t nread = CALL_CRT_READ(fd, buf, (uint32_t)fsz);
    *out_size = (uint32_t)nread;
    CALL_CRT_CLOSE(fd);
    if (*out_size != (uint32_t)fsz) {
        CALL_MEM_FREE(buf);
        return NULL;
    }
    return buf;
}
AB_WRAP_R3(0x00429780u, FastFile_LoadFileAlloc, void *, const char *, uint32_t *, uint32_t)

/* @va 0x00429820 @name FastFile_LoadFileIntoBuffer @status VERIFIED_AB */
static uint32_t __cdecl reimpl_FastFile_LoadFileIntoBuffer(const char *path, uint32_t *out_size, char *buf, uint32_t max_size) {
    int32_t fd = CALL_CRT_OPEN(path, 0x8000, 0);
    if (fd == -1) return 0;

    uint32_t fsz = (uint32_t)CALL_CRT_LSEEK(fd, 0, 2);
    if (max_size < fsz) {
        CALL_CRT_CLOSE(fd);
        return 0;
    }

    CALL_CRT_LSEEK(fd, 0, 0);
    uint32_t nread = (uint32_t)CALL_CRT_READ(fd, buf, fsz);
    *out_size = nread;
    CALL_CRT_CLOSE(fd);
    return (nread == fsz) ? (uint32_t)(uintptr_t)buf : 0u;
}
AB_WRAP_R4(0x00429820u, FastFile_LoadFileIntoBuffer, uint32_t, const char *, uint32_t *, char *, uint32_t)

/* @va 0x004328B0 @name Lbm_LoadArtFile @status VERIFIED_AB */
static void * __cdecl reimpl_Lbm_LoadArtFile(const char *name) {
    char path[84];
    uint32_t sz = 0;
    memcpy(path, (const void *)(uintptr_t)0x0047A968u, 14);
    strcat(path, name);
    strcat(path, (const char *)(uintptr_t)0x0047A960u);
    return reimpl_FastFile_LoadFileAlloc(path, &sz, 0x80000000u);
}
AB_WRAP_R1(0x004328B0u, Lbm_LoadArtFile, void *, const char *)

/* =========================================================================
 * LZHUF Decompressor (12)
 * ========================================================================= */

/* @va 0x004179B0 @name Lzh_StartHuff @status VERIFIED_AB */
static void __cdecl reimpl_Lzh_StartHuff(void) {
    uint32_t *freq = (uint32_t *)(uintptr_t)0x004A15D0u;
    int32_t  *son  = (int32_t  *)(uintptr_t)0x0049ECF0u;
    int32_t  *prnt = (int32_t  *)(uintptr_t)0x0049F6C0u;

    for (int32_t i = 0; i < 0x13A; i++) {
        freq[i] = 1u;
        son[i]  = i + 0x273;
        prnt[i + 0x273] = i;
    }

    int32_t i = 0;
    for (int32_t j = 0x13A; j < 0x273; j++, i += 2) {
        freq[j] = freq[i] + freq[i + 1];
        son[j]  = i;
        prnt[i] = j;
        prnt[i + 1] = j;
    }

    freq[0x273] = 0xFFFFFFFFu;
    prnt[0x272] = 0;
}
AB_WRAP_V0(0x004179B0u, Lzh_StartHuff)

/* @va 0x00417A40 @name Lzh_Reconst @status VERIFIED_AB */
static void __cdecl reimpl_Lzh_Reconst(void) {
    uint32_t *freq = (uint32_t *)(uintptr_t)0x004A15D0u;
    int32_t  *son  = (int32_t  *)(uintptr_t)0x0049ECF0u;
    int32_t  *prnt = (int32_t  *)(uintptr_t)0x0049F6C0u;

    int32_t j = 0;
    for (int32_t i = 0; i < 0x273; i++) {
        if (son[i] >= 0x273) {
            son[j] = son[i];
            freq[j] = (freq[i] + 1u) >> 1;
            j++;
        }
    }

    int32_t i = 0;
    for (j = 0x13A; j < 0x273; j++, i += 2) {
        uint32_t f = freq[i] + freq[i + 1];
        freq[j] = f;
        int32_t k = j - 1;
        while (f < freq[k]) k--;
        k++;
        /* Original uses forward REP MOVSD (memcpy semantics). */
        uint32_t cnt = (uint32_t)(j - k);
        for (uint32_t m = 0; m < cnt; m++) freq[k + 1 + (int32_t)m] = freq[k + (int32_t)m];
        freq[k] = f;
        for (uint32_t m = 0; m < cnt; m++) son[k + 1 + (int32_t)m] = son[k + (int32_t)m];
        son[k] = i;
    }

    for (i = 0; i < 0x273; i++) {
        int32_t k = son[i];
        if (k < 0x273) {
            prnt[k + 1] = i;
            prnt[k] = i;
        } else {
            prnt[k] = i;
        }
    }
}
AB_WRAP_V0(0x00417A40u, Lzh_Reconst)

/* @va 0x00417B70 @name Lzh_UpdateTree @status VERIFIED_AB */
static void __cdecl reimpl_Lzh_UpdateTree(int32_t c) {
    uint32_t *freq = (uint32_t *)(uintptr_t)0x004A15D0u;
    int32_t  *son  = (int32_t  *)(uintptr_t)0x0049ECF0u;
    int32_t  *prnt = (int32_t  *)(uintptr_t)0x0049F6C0u;

    if (freq[0x272] == 0x8000u) {
        reimpl_Lzh_Reconst();
    }

    int32_t cur = prnt[c + 0x273];
    do {
        uint32_t f = freq[cur] + 1u;
        freq[cur] = f;
        int32_t k = cur;
        if (freq[cur + 1] < f) {
            int32_t next = cur + 1;
            do {
                k = next;
                next++;
            } while (freq[next] < f);
            freq[cur] = freq[k];
            freq[k] = f;

            int32_t i = son[cur];
            prnt[i] = k;
            if (i < 0x273) prnt[i + 1] = k;

            int32_t j = son[k];
            son[k] = i;
            prnt[j] = cur;
            if (j < 0x273) prnt[j + 1] = cur;
            son[cur] = j;
        }
        cur = prnt[k];
    } while (cur != 0);
}
AB_WRAP_V1(0x00417B70u, Lzh_UpdateTree, int32_t)

/* @va 0x00417C40 @name Lzh_GetBit @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Lzh_GetBit(void) {
    while (G_I32(0x0045E15Cu) < 9) {
        uint32_t b = (uint32_t)reimpl_Lzh_ReadInByte();
        G_U32(0x0045E158u) |= b << ((uint32_t)(8 - G_I32(0x0045E15Cu)) & 31u);
        G_I32(0x0045E15Cu) += 8;
    }
    uint32_t bit = G_U32(0x0045E158u) & 0x8000u;
    G_U32(0x0045E158u) <<= 1;
    G_I32(0x0045E15Cu) -= 1;
    return bit >> 15;
}
AB_WRAP_R0(0x00417C40u, Lzh_GetBit, uint32_t)

/* @va 0x00417CB0 @name Lzh_GetByte @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Lzh_GetByte(void) {
    while (G_I32(0x0045E15Cu) < 9) {
        uint32_t b = (uint32_t)reimpl_Lzh_ReadInByte();
        G_U32(0x0045E158u) |= b << ((uint32_t)(8 - G_I32(0x0045E15Cu)) & 31u);
        G_I32(0x0045E15Cu) += 8;
    }
    uint32_t v = (G_U32(0x0045E158u) >> 8) & 0xFFu;
    G_U32(0x0045E158u) <<= 8;
    G_I32(0x0045E15Cu) -= 8;
    return v;
}
AB_WRAP_R0(0x00417CB0u, Lzh_GetByte, uint32_t)

/* @va 0x00417D20 @name Lzh_DecodeChar @status VERIFIED_AB */
static int32_t __cdecl reimpl_Lzh_DecodeChar(void) {
    const uint32_t *son = (const uint32_t *)(uintptr_t)0x0049ECF0u;
    uint32_t c = G_U32(0x0049F6B8u);
    while (c < 0x273u) {
        c = son[c + reimpl_Lzh_GetBit()];
    }
    int32_t sym = (int32_t)(c - 0x273u);
    reimpl_Lzh_UpdateTree(sym);
    return sym;
}
AB_WRAP_R0(0x00417D20u, Lzh_DecodeChar, int32_t)

/* @va 0x00417D60 @name Lzh_DecodePosition @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Lzh_DecodePosition(void) {
    uint32_t i = reimpl_Lzh_GetByte();
    uint8_t hi = ((const uint8_t *)(uintptr_t)0x0045DF58u)[i];
    uint8_t len = ((const uint8_t *)(uintptr_t)0x0045E058u)[i];
    for (int32_t k = (int32_t)len - 2; k > 0; k--) {
        i = (i << 1) + reimpl_Lzh_GetBit();
    }
    return (i & 0x3Fu) | ((uint32_t)hi << 6);
}
AB_WRAP_R0(0x00417D60u, Lzh_DecodePosition, uint32_t)

/* @va 0x00417DB0 @name Lzh_Decode @status VERIFIED_AB */
static void __cdecl reimpl_Lzh_Decode(void) {
    reimpl_Lzh_ReadHeaderBE((uint8_t *)(uintptr_t)0x004A1FA8u, 4);
    uint32_t text_size = G_U32(0x004A1FA8u);
    if (text_size == 0) return;

    reimpl_Lzh_StartHuff();
    uint8_t *ring = (uint8_t *)(uintptr_t)0x004A0580u;
    memset(ring, 0x20, 0x3F1u * 4u);

    G_U32(0x0049ECE4u) = 0;
    uint32_t r = 0xFC4u;
    do {
        int32_t c = reimpl_Lzh_DecodeChar();
        if (c < 0x100) {
            reimpl_Lzh_WriteOutByte((uint8_t)c);
            G_U32(0x0049ECE4u) += 1u;
            ring[r] = (uint8_t)c;
            r = (r + 1u) & 0xFFFu;
        } else {
            uint32_t pos = reimpl_Lzh_DecodePosition();
            uint32_t base = (r - pos - 1u) & 0xFFFu;
            int32_t len = c - 0xFD;
            for (int32_t k = 0; k < len; k++) {
                uint8_t b = ring[(base + (uint32_t)k) & 0xFFFu];
                reimpl_Lzh_WriteOutByte(b);
                G_U32(0x0049ECE4u) += 1u;
                ring[r] = b;
                r = (r + 1u) & 0xFFFu;
            }
        }
    } while (G_U32(0x0049ECE4u) < text_size);
}
AB_WRAP_V0(0x00417DB0u, Lzh_Decode)

/* @va 0x00417EB0 @name Lzh_ReadHeaderBE @status VERIFIED_AB */
static int32_t __cdecl reimpl_Lzh_ReadHeaderBE(uint8_t *dst, int32_t count) {
    for (int32_t i = count; i != 0; i--) {
        dst[i - 1] = reimpl_Lzh_ReadInByte();
    }
    return count;
}
AB_WRAP_R2(0x00417EB0u, Lzh_ReadHeaderBE, int32_t, uint8_t *, int32_t)

/* @va 0x00417EE0 @name Lzh_ReadInByte @status VERIFIED_AB */
static uint8_t __cdecl reimpl_Lzh_ReadInByte(void) {
    uint32_t pos = G_U32(0x004A15C4u);
    G_U32(0x004A15C4u) = pos + 1u;
    const uint8_t *in_buf = (const uint8_t *)G_PTR(0x004A15C0u);
    return in_buf[pos];
}
AB_WRAP_R0(0x00417EE0u, Lzh_ReadInByte, uint8_t)

/* @va 0x00417F00 @name Lzh_WriteOutByte @status VERIFIED_AB */
static void __cdecl reimpl_Lzh_WriteOutByte(uint8_t b) {
    uint8_t *out_buf = (uint8_t *)G_PTR(0x004A1FA4u);
    uint32_t pos = G_U32(0x004A1FACu);
    out_buf[pos] = b;
    G_U32(0x004A1FACu) = pos + 1u;
}
AB_WRAP_V1(0x00417F00u, Lzh_WriteOutByte, uint8_t)

/* @va 0x00417F20 @name Lzh_DecompressMem @status VERIFIED_AB */
static void __cdecl reimpl_Lzh_DecompressMem(uint32_t src_va, uint32_t dst_va) {
    G_U32(0x004A15C0u) = src_va;
    G_U32(0x004A0574u) = 0;
    G_U32(0x004A15C8u) = 0;
    G_U32(0x004A15C4u) = 0;
    G_U32(0x004A1FA4u) = dst_va;
    G_U32(0x004A1FB0u) = 0;
    G_U32(0x004A1FACu) = 0;
    G_U32(0x0045E15Cu) = 0;
    G_U32(0x0045E158u) = 0;
    reimpl_Lzh_Decode();
}
AB_WRAP_V2(0x00417F20u, Lzh_DecompressMem, uint32_t, uint32_t)

void reimpl_register_fastfile(void) {
    AB_REG(0x00401FE0u, FastFile_Init, 2);
    AB_REG(0x00402160u, FastFile_Fini, 2);
    AB_REG(0x00402190u, FastFile_Open, 2);
    AB_REG(0x004022C0u, FastFile_Close, 2);
    AB_REG(0x004022F0u, FastFile_Read, 2);
    AB_REG(0x004054A0u, Codex_Decompress, 2);
    AB_REG(0x00405650u, Codex_HuffDecode, 2);
    AB_REG(0x00406330u, FastFile_DecompressBTree, 2);
    AB_REG(0x004064F0u, FastFile_BTreeEmitByte, 2);
    AB_REG(0x00406540u, FastFile_DecompressDelta, 2);
    AB_REG(0x004065C0u, FastFile_DecompressRLE, 2);
    AB_REG(0x00406690u, FastFile_DecompressRefPack, 2);
    AB_REG(0x00406880u, FastFile_SkipCopyrightHeader, 1);
    AB_REG(0x004068C0u, FastFile_Decompress, 2);
    AB_REG(0x00416D60u, FastFile_FreeLoadedBuffer, 2);
    AB_REG(0x00416D70u, FastFile_LoadCCBFile, 2);
    AB_REG(0x00416F30u, FastFile_LoadChunkedFileBE, 2);
    AB_REG(0x00416FB0u, FastFile_LoadChunkedFileLE, 2);
    AB_REG(0x00417070u, FastFile_ReadBE32, 1);
    AB_REG(0x004170B0u, FastFile_ReadLE32, 1);
    AB_REG(0x004179B0u, Lzh_StartHuff, 0);
    AB_REG(0x00417A40u, Lzh_Reconst, 0);
    AB_REG(0x00417B70u, Lzh_UpdateTree, 0);
    AB_REG(0x00417C40u, Lzh_GetBit, 2);
    AB_REG(0x00417CB0u, Lzh_GetByte, 2);
    AB_REG(0x00417D20u, Lzh_DecodeChar, 2);
    AB_REG(0x00417D60u, Lzh_DecodePosition, 2);
    AB_REG(0x00417DB0u, Lzh_Decode, 2);
    AB_REG(0x00417EB0u, Lzh_ReadHeaderBE, 2);
    AB_REG(0x00417EE0u, Lzh_ReadInByte, 2);
    AB_REG(0x00417F00u, Lzh_WriteOutByte, 2);
    AB_REG(0x00417F20u, Lzh_DecompressMem, 2);
    AB_REG(0x004289E0u, FastFile_FindIffChunk, 2);
    AB_REG(0x00429780u, FastFile_LoadFileAlloc, 2);
    AB_REG(0x00429820u, FastFile_LoadFileIntoBuffer, 2);
    AB_REG(0x004328B0u, Lbm_LoadArtFile, 2);
}
