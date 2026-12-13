/*
 * shim_ddraw.c - DirectDraw 1/2 emulation for the hosted HULKW95.EXE.
 *
 * Ground truth for the interface usage (all confirmed in Ghidra):
 *   0x00403EE0  DirectDrawCreate, SetCooperativeLevel(hwnd, 0x53), SetDisplayMode(320,240,8)
 *               or (640,480,16), GetCaps(dwSize 0xAC)
 *   0x004040B0  CreateSurface primary (DDSD_CAPS|DDSD_BACKBUFFERCOUNT, caps 0x200218, 1 back),
 *               GetCaps, GetAttachedSurface(DDSCAPS_BACKBUFFER), GetPixelFormat
 *   0x00404240  CreateSurface offscreen (DDSD_CAPS|HEIGHT|WIDTH, caps 0x40 or 0x840)
 *   0x00404330  Blt(COLORFILL|WAIT) + GetBltStatus
 *   0x00404540 / 0x004045C0  Lock(NULL rect, flags 0) / Unlock
 *   0x00404500, 0x0042A830   BltFast(dst, 0, 0, src, NULL, 0)
 *   0x0041BE30  Flip(NULL, 0)
 *   0x004166B0  GetFlipStatus(DDGFS_ISFLIPDONE) busy-wait
 *   0x00429090  CreatePalette(0x44) / SetEntries(0, 0, 256) / SetPalette
 *
 * All surfaces live in system memory. Flip swaps the primary/back memory exactly like
 * a hardware flip chain (pointers handed out by Lock stay valid). Presentation scales
 * the front buffer with nearest-neighbour GDI StretchDIBits, preserving 4:3, and maps
 * 8-bit pixels through the current palette at present time (no palette baking).
 * Any interface method the original never calls aborts with a diagnostic instead of
 * silently returning success.
 */
#include "host/ddshim.h"
#include "host/host_config.h"
#include "host/low_alloc.h"
#include "host/oracle.h"
#include "host/script.h"
#include "host/shims.h"
#include "host/hostlog.h"
#ifdef SH_ENHANCED
#include "enh/enh_config.h"
#include "enh/gl_present.h"
#endif

#include <ddraw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DDERR_SURFACELOST_     ((HRESULT)0x887601C2)
#define DDERR_WASSTILLDRAWING_ ((HRESULT)0x8876021C)

typedef struct DDPal {
    void       **vtbl;
    LONG         ref;
    PALETTEENTRY e[256];
} DDPal;

typedef struct DDSurf {
    void         **vtbl;
    LONG           ref;
    int            w, h, bpp, pitch;
    uint8_t       *mem;
    DWORD          caps;
    struct DDSurf *back;   /* primary only */
    DDPal         *pal;
    int            is_primary;
} DDSurf;

typedef struct DDraw {
    void **vtbl;
    LONG   ref;
    HWND   hwnd;
    DWORD  coop;
    int    mode_w, mode_h, mode_bpp;
} DDraw;

static DDraw  *s_dd;
static DDSurf *s_primary;
static CRITICAL_SECTION s_present_cs;
static int     s_cs_init;
static RECT    s_dst;             /* last letterboxed destination in client coords */
static unsigned long s_flips;
static LARGE_INTEGER s_qpf;

/* ------------------------------------------------------------------------- */
/* Presentation                                                               */
/* ------------------------------------------------------------------------- */

static void compute_dst(HWND hwnd, int fbw, int fbh, RECT *out) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
    int dw, dh;
    if (g_cfg.integer_scale && !g_host.deterministic && !g_host.replay_path[0]) {
        int bw = fbw > 0 ? fbw : 320;
        int bh = fbh > 0 ? fbh : 240;
        int sx = cw / bw;
        int sy = ch / bh;
        int s = sx < sy ? sx : sy;
        if (s >= 1) {
            dw = bw * s;
            dh = bh * s;
            out->left = (cw - dw) / 2;
            out->top = (ch - dh) / 2;
            out->right = out->left + dw;
            out->bottom = out->top + dh;
            return;
        }
    }
    /* 4:3 display aspect regardless of mode (320x240 and 640x480 are both 4:3). */
    dw = cw;
    dh = cw * 3 / 4;
    if (dh > ch) {
        dh = ch;
        dw = ch * 4 / 3;
    }
    out->left = (cw - dw) / 2;
    out->top = (ch - dh) / 2;
    out->right = out->left + dw;
    out->bottom = out->top + dh;
}

static void present_locked(void) {
    DDSurf *p = s_primary;
    if (!p || !s_dd || !s_dd->hwnd) return;
    HWND hwnd = s_dd->hwnd;

    RECT dst;
    compute_dst(hwnd, p->w, p->h, &dst);
    RECT rc;
    GetClientRect(hwnd, &rc);
#ifdef SH_ENHANCED
    if (sh_enh_gl_present_active()) {
        int cw = rc.right - rc.left;
        int ch = rc.bottom - rc.top;
        if (gl_present_surface(hwnd, p->mem, p->w, p->h, p->bpp, p->pitch,
                               p->pal ? p->pal->e : NULL, &dst, cw, ch)) {
            s_dst = dst;
            return;
        }
    }
#endif
    HDC dc = GetDC(hwnd);
    if (!dc) return;

    struct {
        BITMAPINFOHEADER h;
        RGBQUAD          c[256];
    } bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.h.biSize = sizeof(BITMAPINFOHEADER);
    bmi.h.biWidth = p->w;
    bmi.h.biHeight = -p->h; /* top-down */
    bmi.h.biPlanes = 1;
    bmi.h.biBitCount = (WORD)p->bpp;
    if (p->bpp == 8) {
        bmi.h.biCompression = BI_RGB;
        bmi.h.biClrUsed = 256;
        if (p->pal) {
            for (int i = 0; i < 256; ++i) {
                bmi.c[i].rgbRed = p->pal->e[i].peRed;
                bmi.c[i].rgbGreen = p->pal->e[i].peGreen;
                bmi.c[i].rgbBlue = p->pal->e[i].peBlue;
            }
        }
    } else {
        DWORD *masks = (DWORD *)bmi.c;
        bmi.h.biCompression = BI_BITFIELDS;
        masks[0] = 0xF800;
        masks[1] = 0x07E0;
        masks[2] = 0x001F;
    }

    HBRUSH black = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RECT bar;
    if (dst.top > 0) { SetRect(&bar, 0, 0, rc.right, dst.top); FillRect(dc, &bar, black); }
    if (dst.bottom < rc.bottom) { SetRect(&bar, 0, dst.bottom, rc.right, rc.bottom); FillRect(dc, &bar, black); }
    if (dst.left > 0) { SetRect(&bar, 0, dst.top, dst.left, dst.bottom); FillRect(dc, &bar, black); }
    if (dst.right < rc.right) { SetRect(&bar, dst.right, dst.top, rc.right, dst.bottom); FillRect(dc, &bar, black); }

    SetStretchBltMode(dc, COLORONCOLOR);
    StretchDIBits(dc, dst.left, dst.top, dst.right - dst.left, dst.bottom - dst.top, 0, 0, p->w, p->h,
                  p->mem, (BITMAPINFO *)&bmi, DIB_RGB_COLORS, SRCCOPY);
    ReleaseDC(hwnd, dc);
    s_dst = dst;
}

static void present(void) {
    if (!s_cs_init) return;
    EnterCriticalSection(&s_present_cs);
    present_locked();
    LeaveCriticalSection(&s_present_cs);
}

void ddshim_repaint(void) { present(); }

unsigned long ddshim_flip_count(void) { return s_flips; }

int ddshim_mode_size(int *w, int *h) {
    if (!s_dd || s_dd->mode_w == 0) return -1;
    *w = s_dd->mode_w;
    *h = s_dd->mode_h;
    return 0;
}

uint64_t ddshim_hash_front(void) {
    DDSurf *p = s_primary;
    if (!p || !p->mem) return 0;
    uint64_t h = FNV1A_OFFSET;
    if (s_cs_init) EnterCriticalSection(&s_present_cs);
    size_t row_bytes = (size_t)p->w * (size_t)(p->bpp / 8);
    for (int y = 0; y < p->h; ++y) {
        h = fnv1a_update(h, p->mem + (size_t)y * (size_t)p->pitch, row_bytes);
    }
    if (p->bpp == 8 && p->pal) {
        uint8_t pal_rgb[256 * 3];
        for (int i = 0; i < 256; ++i) {
            pal_rgb[i * 3 + 0] = p->pal->e[i].peRed;
            pal_rgb[i * 3 + 1] = p->pal->e[i].peGreen;
            pal_rgb[i * 3 + 2] = p->pal->e[i].peBlue;
        }
        h = fnv1a_update(h, pal_rgb, sizeof(pal_rgb));
    }
    if (s_cs_init) LeaveCriticalSection(&s_present_cs);
    return h;
}

void ddshim_map_client_to_fb(int cx, int cy, int *fx, int *fy) {
    int fbw = s_primary ? s_primary->w : 320, fbh = s_primary ? s_primary->h : 240;
    int dw = s_dst.right - s_dst.left, dh = s_dst.bottom - s_dst.top;
    if (dw <= 0 || dh <= 0) {
        *fx = cx;
        *fy = cy;
        return;
    }
    int x = (cx - s_dst.left) * fbw / dw;
    int y = (cy - s_dst.top) * fbh / dh;
    *fx = x < 0 ? 0 : (x >= fbw ? fbw - 1 : x);
    *fy = y < 0 ? 0 : (y >= fbh ? fbh - 1 : y);
}

void ddshim_map_fb_to_client(int fx, int fy, int *cx, int *cy) {
    int fbw = s_primary ? s_primary->w : 320, fbh = s_primary ? s_primary->h : 240;
    int dw = s_dst.right - s_dst.left, dh = s_dst.bottom - s_dst.top;
    if (dw <= 0 || dh <= 0) {
        *cx = fx;
        *cy = fy;
        return;
    }
    *cx = s_dst.left + fx * dw / fbw + dw / (2 * fbw);
    *cy = s_dst.top + fy * dh / fbh + dh / (2 * fbh);
}

int ddshim_save_front_bmp(const char *path) {
    DDSurf *p = s_primary;
    if (!p) return -1;
    FILE *fp = fopen(path, "wb");
    if (!fp) return -1;
    EnterCriticalSection(&s_present_cs);
    int w = p->w, h = p->h;
    int row = (w * 3 + 3) & ~3;
    BITMAPFILEHEADER fh;
    BITMAPINFOHEADER ih;
    memset(&fh, 0, sizeof(fh));
    memset(&ih, 0, sizeof(ih));
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof(fh) + sizeof(ih);
    fh.bfSize = fh.bfOffBits + (DWORD)(row * h);
    ih.biSize = sizeof(ih);
    ih.biWidth = w;
    ih.biHeight = h;
    ih.biPlanes = 1;
    ih.biBitCount = 24;
    fwrite(&fh, sizeof(fh), 1, fp);
    fwrite(&ih, sizeof(ih), 1, fp);
    uint8_t *line = (uint8_t *)calloc(1, (size_t)row);
    for (int y = h - 1; y >= 0; --y) {
        for (int x = 0; x < w; ++x) {
            uint8_t r = 0, g = 0, b = 0;
            if (p->bpp == 8) {
                uint8_t i = p->mem[y * p->pitch + x];
                if (p->pal) { r = p->pal->e[i].peRed; g = p->pal->e[i].peGreen; b = p->pal->e[i].peBlue; }
            } else {
                uint16_t v = *(uint16_t *)(p->mem + y * p->pitch + x * 2);
                r = (uint8_t)(((v >> 11) & 31) * 255 / 31);
                g = (uint8_t)(((v >> 5) & 63) * 255 / 63);
                b = (uint8_t)((v & 31) * 255 / 31);
            }
            line[x * 3 + 0] = b;
            line[x * 3 + 1] = g;
            line[x * 3 + 2] = r;
        }
        fwrite(line, 1, (size_t)row, fp);
    }
    free(line);
    LeaveCriticalSection(&s_present_cs);
    fclose(fp);
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Unimplemented slot trap                                                    */
/* ------------------------------------------------------------------------- */

#define UNIMPL(iface, idx, mname)                                                      \
    static HRESULT WINAPI iface##_unimpl_##idx(void *self) {                           \
        (void)self;                                                                    \
        hl_fatal("Unimplemented %s::%s (vtable slot %d, offset 0x%X) called by guest", \
                 #iface, mname, idx, (idx) * 4);                                       \
    }

/* ------------------------------------------------------------------------- */
/* IDirectDrawPalette                                                         */
/* ------------------------------------------------------------------------- */

static HRESULT WINAPI pal_QueryInterface(DDPal *self, REFIID riid, void **out) {
    (void)self; (void)riid;
    *out = NULL;
    hl_log("IDirectDrawPalette::QueryInterface -> E_NOINTERFACE");
    return E_NOINTERFACE;
}
static ULONG WINAPI pal_AddRef(DDPal *self) { return (ULONG)InterlockedIncrement(&self->ref); }
static ULONG WINAPI pal_Release(DDPal *self) {
    LONG r = InterlockedDecrement(&self->ref);
    return (ULONG)(r < 0 ? 0 : r); /* palettes are never freed: the guest may keep stale pointers */
}
static HRESULT WINAPI pal_GetCaps(DDPal *self, DWORD *caps) {
    (void)self;
    *caps = DDPCAPS_8BIT | DDPCAPS_ALLOW256;
    return DD_OK;
}
static HRESULT WINAPI pal_GetEntries(DDPal *self, DWORD flags, DWORD start, DWORD count, PALETTEENTRY *e) {
    (void)flags;
    if (start + count > 256) return DDERR_INVALIDPARAMS;
    memcpy(e, &self->e[start], count * sizeof(PALETTEENTRY));
    return DD_OK;
}
UNIMPL(pal, 5, "Initialize")
static HRESULT WINAPI pal_SetEntries(DDPal *self, DWORD flags, DWORD start, DWORD count, PALETTEENTRY *e) {
    (void)flags;
    if (start + count > 256) return DDERR_INVALIDPARAMS;
    if (s_cs_init) EnterCriticalSection(&s_present_cs);
    memcpy(&self->e[start], e, count * sizeof(PALETTEENTRY));
    if (s_cs_init) LeaveCriticalSection(&s_present_cs);
    /* A real palette change is visible immediately on the scanned-out front buffer. */
    if (s_primary && s_primary->pal == self) present();
    return DD_OK;
}

static void *s_pal_vtbl[] = {
    (void *)pal_QueryInterface, (void *)pal_AddRef, (void *)pal_Release, (void *)pal_GetCaps,
    (void *)pal_GetEntries, (void *)pal_unimpl_5, (void *)pal_SetEntries,
};

/* ------------------------------------------------------------------------- */
/* IDirectDrawSurface                                                         */
/* ------------------------------------------------------------------------- */

static void fill_pixel_format(int bpp, DDPIXELFORMAT *pf) {
    DWORD size = pf->dwSize ? pf->dwSize : sizeof(*pf);
    memset(pf, 0, sizeof(*pf));
    pf->dwSize = size;
    pf->dwFlags = DDPF_RGB;
    if (bpp == 8) {
        pf->dwFlags |= DDPF_PALETTEINDEXED8;
        pf->dwRGBBitCount = 8;
    } else {
        pf->dwRGBBitCount = 16;
        pf->dwRBitMask = 0xF800;
        pf->dwGBitMask = 0x07E0;
        pf->dwBBitMask = 0x001F;
    }
}

static void fill_desc(DDSurf *s, DDSURFACEDESC *d, int with_ptr) {
#ifdef _WIN64
    uint32_t *u = (uint32_t *)d;
    uint32_t size = u[0];
    memset(u, 0, size < 0x6Cu ? size : 0x6Cu);
    u[0] = size;
    u[1] = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT;
    u[2] = (uint32_t)s->h;
    u[3] = (uint32_t)s->w;
    u[4] = (uint32_t)s->pitch;
    u[26] = (uint32_t)s->caps;
    DDPIXELFORMAT *pf = (DDPIXELFORMAT *)(u + 18);
    pf->dwSize = sizeof(DDPIXELFORMAT);
    fill_pixel_format(s->bpp, pf);
    if (with_ptr) {
        u[1] |= DDSD_LPSURFACE;
        u[9] = (uint32_t)(uintptr_t)s->mem;
    }
#else
    DWORD size = d->dwSize;
    memset(d, 0, size < sizeof(*d) ? size : sizeof(*d));
    d->dwSize = size;
    d->dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT;
    d->dwWidth = (DWORD)s->w;
    d->dwHeight = (DWORD)s->h;
    d->lPitch = s->pitch;
    d->ddsCaps.dwCaps = s->caps;
    d->ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
    fill_pixel_format(s->bpp, &d->ddpfPixelFormat);
    if (with_ptr) {
        d->dwFlags |= DDSD_LPSURFACE;
        d->lpSurface = s->mem;
    }
#endif
}

static HRESULT WINAPI surf_QueryInterface(DDSurf *self, REFIID riid, void **out) {
    (void)self; (void)riid;
    *out = NULL;
    hl_log("IDirectDrawSurface::QueryInterface -> E_NOINTERFACE");
    return E_NOINTERFACE;
}
static ULONG WINAPI surf_AddRef(DDSurf *self) { return (ULONG)InterlockedIncrement(&self->ref); }
static ULONG WINAPI surf_Release(DDSurf *self) {
    LONG r = InterlockedDecrement(&self->ref);
    return (ULONG)(r < 0 ? 0 : r); /* memory is never freed: Lock pointers may be retained */
}
UNIMPL(surf, 3, "AddAttachedSurface")
UNIMPL(surf, 4, "AddOverlayDirtyRect")

static void rect_or_full(const RECT *r, const DDSurf *s, RECT *out) {
    if (r) *out = *r;
    else SetRect(out, 0, 0, s->w, s->h);
}

static void copy_rect(DDSurf *dst, int dx, int dy, DDSurf *src, const RECT *sr) {
    int bpp = dst->bpp / 8;
    int w = sr->right - sr->left, h = sr->bottom - sr->top;
    if (dx < 0) { w += dx; dx = 0; }
    if (dy < 0) { h += dy; dy = 0; }
    if (dx + w > dst->w) w = dst->w - dx;
    if (dy + h > dst->h) h = dst->h - dy;
    if (w <= 0 || h <= 0) return;
    for (int y = 0; y < h; ++y) {
        memmove(dst->mem + (dy + y) * dst->pitch + dx * bpp,
                src->mem + (sr->top + y) * src->pitch + sr->left * bpp, (size_t)(w * bpp));
    }
}

static HRESULT WINAPI surf_Blt(DDSurf *self, RECT *dr, DDSurf *src, RECT *sr, DWORD flags, DDBLTFX *fx) {
    RECT d;
    rect_or_full(dr, self, &d);
    if (flags & DDBLT_COLORFILL) {
        if (!fx) return DDERR_INVALIDPARAMS;
#ifdef _WIN64
        uint32_t fill_col = ((const uint32_t *)fx)[20];
#else
        uint32_t fill_col = (uint32_t)fx->dwFillColor;
#endif
        int bpp = self->bpp / 8;
        for (int y = d.top; y < d.bottom && y < self->h; ++y) {
            uint8_t *row = self->mem + y * self->pitch;
            for (int x = d.left; x < d.right && x < self->w; ++x) {
                if (bpp == 1) row[x] = (uint8_t)fill_col;
                else ((uint16_t *)row)[x] = (uint16_t)fill_col;
            }
        }
    } else if (src) {
        RECT s;
        rect_or_full(sr, src, &s);
        if ((d.right - d.left) != (s.right - s.left) || (d.bottom - d.top) != (s.bottom - s.top)) {
            hl_fatal("IDirectDrawSurface::Blt with scaling (%ldx%ld -> %ldx%ld) not implemented",
                     s.right - s.left, s.bottom - s.top, d.right - d.left, d.bottom - d.top);
        }
        if (flags & ~(DWORD)(DDBLT_WAIT)) hl_fatal("IDirectDrawSurface::Blt flags 0x%08lX not implemented",
                                                   (unsigned long)flags);
        copy_rect(self, d.left, d.top, src, &s);
    } else {
        hl_fatal("IDirectDrawSurface::Blt flags 0x%08lX without source not implemented", (unsigned long)flags);
    }
    if (self->is_primary) present();
    return DD_OK;
}
UNIMPL(surf, 6, "BltBatch")
static HRESULT WINAPI surf_BltFast(DDSurf *self, DWORD x, DWORD y, DDSurf *src, RECT *sr, DWORD flags) {
    if (flags & ~(DWORD)(DDBLTFAST_WAIT)) {
        hl_fatal("IDirectDrawSurface::BltFast flags 0x%08lX not implemented", (unsigned long)flags);
    }
    if (!src) return DDERR_INVALIDPARAMS;
    RECT s;
    rect_or_full(sr, src, &s);
    copy_rect(self, (int)x, (int)y, src, &s);
    if (self->is_primary) present();
    return DD_OK;
}
UNIMPL(surf, 8, "DeleteAttachedSurface")
UNIMPL(surf, 9, "EnumAttachedSurfaces")
UNIMPL(surf, 10, "EnumOverlayZOrders")
static HRESULT WINAPI surf_Flip(DDSurf *self, DDSurf *target, DWORD flags) {
    (void)target; (void)flags;
    if (!self->is_primary || !self->back) return DDERR_NOTFLIPPABLE;
    if (s_cs_init) EnterCriticalSection(&s_present_cs);
    uint8_t *t = self->mem;
    self->mem = self->back->mem;
    self->back->mem = t;
    ++s_flips;
#ifdef SH_ENHANCED
    if (g_host.gl_shot_every && (s_flips % g_host.gl_shot_every) == 0) {
        char gl_path[MAX_PATH];
        snprintf(gl_path, sizeof(gl_path), "%s\\gl_flip_%06lu.bmp", g_host.shot_dir, s_flips);
        gl_present_request_shot(gl_path);
    }
#endif
    present_locked();
    if (s_cs_init) LeaveCriticalSection(&s_present_cs);
    if (g_host.shot_every && (s_flips % g_host.shot_every) == 0) {
        char path[MAX_PATH];
        snprintf(path, sizeof(path), "%s\\flip_%06lu.bmp", g_host.shot_dir, s_flips);
        ddshim_save_front_bmp(path);
    }
    if (g_host.exit_after && s_flips >= g_host.exit_after) {
        hl_log("hulkhost: --exit-after %lu flips reached", g_host.exit_after);
        hl_close();
        TerminateProcess(GetCurrentProcess(), 0);
    }
    script_on_flip(s_flips);
    return DD_OK;
}
static HRESULT WINAPI surf_GetAttachedSurface(DDSurf *self, DDSCAPS *caps, DDSurf **out) {
    if (self->is_primary && self->back && caps && (caps->dwCaps & DDSCAPS_BACKBUFFER)) {
        surf_AddRef(self->back);
        *out = self->back;
        return DD_OK;
    }
    hl_log("IDirectDrawSurface::GetAttachedSurface(caps=0x%08lX) -> NOTFOUND",
           caps ? (unsigned long)caps->dwCaps : 0ul);
    return DDERR_NOTFOUND;
}
static HRESULT WINAPI surf_GetBltStatus(DDSurf *self, DWORD flags) { (void)self; (void)flags; return DD_OK; }
static HRESULT WINAPI surf_GetCaps(DDSurf *self, DDSCAPS *caps) {
    caps->dwCaps = self->caps;
    return DD_OK;
}
UNIMPL(surf, 15, "GetClipper")
UNIMPL(surf, 16, "GetColorKey")
UNIMPL(surf, 17, "GetDC")
static HRESULT WINAPI surf_GetFlipStatus(DDSurf *self, DWORD flags) { (void)self; (void)flags; return DD_OK; }
UNIMPL(surf, 19, "GetOverlayPosition")
static HRESULT WINAPI surf_GetPalette(DDSurf *self, DDPal **out) {
    if (!self->pal) return DDERR_NOPALETTEATTACHED;
    pal_AddRef(self->pal);
    *out = self->pal;
    return DD_OK;
}
static HRESULT WINAPI surf_GetPixelFormat(DDSurf *self, DDPIXELFORMAT *pf) {
    fill_pixel_format(self->bpp, pf);
    return DD_OK;
}
static HRESULT WINAPI surf_GetSurfaceDesc(DDSurf *self, DDSURFACEDESC *d) {
    fill_desc(self, d, 0);
    return DD_OK;
}
UNIMPL(surf, 23, "Initialize")
static HRESULT WINAPI surf_IsLost(DDSurf *self) { (void)self; return DD_OK; }
static HRESULT WINAPI surf_Lock(DDSurf *self, RECT *r, DDSURFACEDESC *d, DWORD flags, HANDLE ev) {
    (void)flags; (void)ev;
    if (r) hl_fatal("IDirectDrawSurface::Lock with a sub-rectangle not implemented");
    fill_desc(self, d, 1);
    return DD_OK;
}
UNIMPL(surf, 26, "ReleaseDC")
static HRESULT WINAPI surf_Restore(DDSurf *self) { (void)self; return DD_OK; }
UNIMPL(surf, 28, "SetClipper")
UNIMPL(surf, 29, "SetColorKey")
UNIMPL(surf, 30, "SetOverlayPosition")
static HRESULT WINAPI surf_SetPalette(DDSurf *self, DDPal *pal) {
    if (pal) pal_AddRef(pal);
    self->pal = pal;
    if (self->back) self->back->pal = pal;
    if (self->is_primary) present();
    return DD_OK;
}
static HRESULT WINAPI surf_Unlock(DDSurf *self, void *p) {
    (void)p;
    if (self->is_primary) present();
    return DD_OK;
}
UNIMPL(surf, 33, "UpdateOverlay")
UNIMPL(surf, 34, "UpdateOverlayDisplay")
UNIMPL(surf, 35, "UpdateOverlayZOrder")

static void *s_surf_vtbl[] = {
    (void *)surf_QueryInterface, (void *)surf_AddRef, (void *)surf_Release, (void *)surf_unimpl_3,
    (void *)surf_unimpl_4, (void *)surf_Blt, (void *)surf_unimpl_6, (void *)surf_BltFast,
    (void *)surf_unimpl_8, (void *)surf_unimpl_9, (void *)surf_unimpl_10, (void *)surf_Flip,
    (void *)surf_GetAttachedSurface, (void *)surf_GetBltStatus, (void *)surf_GetCaps, (void *)surf_unimpl_15,
    (void *)surf_unimpl_16, (void *)surf_unimpl_17, (void *)surf_GetFlipStatus, (void *)surf_unimpl_19,
    (void *)surf_GetPalette, (void *)surf_GetPixelFormat, (void *)surf_GetSurfaceDesc, (void *)surf_unimpl_23,
    (void *)surf_IsLost, (void *)surf_Lock, (void *)surf_unimpl_26, (void *)surf_Restore,
    (void *)surf_unimpl_28, (void *)surf_unimpl_29, (void *)surf_unimpl_30, (void *)surf_SetPalette,
    (void *)surf_Unlock, (void *)surf_unimpl_33, (void *)surf_unimpl_34, (void *)surf_unimpl_35,
};

static DDSurf *new_surface(int w, int h, int bpp, DWORD caps) {
    DDSurf *s = (DDSurf *)sh_low_calloc(1, sizeof(*s));
    s->vtbl = s_surf_vtbl;
    s->ref = 1;
    s->w = w;
    s->h = h;
    s->bpp = bpp;
    s->pitch = ((w * bpp / 8) + 3) & ~3;
    size_t mem_sz = ((size_t)(s->pitch * h) + 4095u) & ~(size_t)4095u;
    s->mem = (uint8_t *)sh_low_calloc(1, mem_sz);
    s->caps = caps;
    return s;
}

/* ------------------------------------------------------------------------- */
/* IDirectDraw                                                                */
/* ------------------------------------------------------------------------- */

static HRESULT WINAPI dd_QueryInterface(DDraw *self, REFIID riid, void **out) {
    (void)self; (void)riid;
    *out = NULL;
    hl_log("IDirectDraw::QueryInterface -> E_NOINTERFACE");
    return E_NOINTERFACE;
}
static ULONG WINAPI dd_AddRef(DDraw *self) { return (ULONG)InterlockedIncrement(&self->ref); }
static ULONG WINAPI dd_Release(DDraw *self) {
    LONG r = InterlockedDecrement(&self->ref);
    return (ULONG)(r < 0 ? 0 : r);
}
UNIMPL(dd, 3, "Compact")
UNIMPL(dd, 4, "CreateClipper")
static HRESULT WINAPI dd_CreatePalette(DDraw *self, DWORD flags, PALETTEENTRY *e, DDPal **out, IUnknown *unk) {
    (void)self; (void)unk;
    if (!(flags & DDPCAPS_8BIT)) hl_fatal("IDirectDraw::CreatePalette flags 0x%08lX not implemented",
                                          (unsigned long)flags);
    DDPal *p = (DDPal *)sh_low_calloc(1, sizeof(*p));
    p->vtbl = s_pal_vtbl;
    p->ref = 1;
    if (e) memcpy(p->e, e, sizeof(p->e));
    *out = p;
    hl_log("IDirectDraw::CreatePalette(flags=0x%08lX) -> %p", (unsigned long)flags, (void *)p);
    return DD_OK;
}
static HRESULT WINAPI dd_CreateSurface(DDraw *self, DDSURFACEDESC *d, DDSurf **out, IUnknown *unk) {
    (void)unk;
    /* 0x004040B0 passes dwFlags = DDSD_BACKBUFFERCOUNT (0x20) only, yet fills ddsCaps with
     * 0x200218 (PRIMARY|FLIP|COMPLEX|MODEX); real DirectDraw honoured the caps anyway. */
#ifdef _WIN64
    const uint32_t *u = (const uint32_t *)d;
    DWORD dflags = u[1];
    DWORD dheight = u[2];
    DWORD dwidth = u[3];
    DWORD dbacks = u[5];
    DWORD caps = u[26];
#else
    DWORD dflags = d->dwFlags;
    DWORD dheight = d->dwHeight;
    DWORD dwidth = d->dwWidth;
    DWORD dbacks = d->dwBackBufferCount;
    DWORD caps = d->ddsCaps.dwCaps;
#endif
    if (caps & DDSCAPS_PRIMARYSURFACE) {
        if (s_primary) hl_fatal("second primary surface requested");
        int backs = (dflags & DDSD_BACKBUFFERCOUNT) ? (int)dbacks : 0;
        if (backs > 1) hl_fatal("primary with %d back buffers not implemented", backs);
        DDSurf *p = new_surface(self->mode_w, self->mode_h, self->mode_bpp,
                                caps | DDSCAPS_FRONTBUFFER | DDSCAPS_VISIBLE | DDSCAPS_VIDEOMEMORY);
        p->is_primary = 1;
        if (backs == 1) {
            p->back = new_surface(self->mode_w, self->mode_h, self->mode_bpp,
                                  (caps & ~(DWORD)(DDSCAPS_PRIMARYSURFACE)) | DDSCAPS_BACKBUFFER |
                                      DDSCAPS_VIDEOMEMORY);
        }
        s_primary = p;
        *out = p;
        hl_log("IDirectDraw::CreateSurface(primary %dx%dx%d, caps=0x%08lX, backs=%d) -> %p", p->w, p->h, p->bpp,
               (unsigned long)caps, backs, (void *)p);
        return DD_OK;
    }
    if (!(dflags & DDSD_WIDTH) || !(dflags & DDSD_HEIGHT)) {
        hl_fatal("IDirectDraw::CreateSurface without size (flags 0x%08lX)", (unsigned long)dflags);
    }
    if (dflags & DDSD_PIXELFORMAT) hl_fatal("IDirectDraw::CreateSurface with explicit pixel format");
    DDSurf *s = new_surface((int)dwidth, (int)dheight, self->mode_bpp,
                            caps | ((caps & DDSCAPS_SYSTEMMEMORY) ? 0 : DDSCAPS_VIDEOMEMORY));
    *out = s;
    hl_log("IDirectDraw::CreateSurface(offscreen %dx%dx%d, caps=0x%08lX) -> %p", s->w, s->h, s->bpp,
           (unsigned long)caps, (void *)s);
    return DD_OK;
}
UNIMPL(dd, 7, "DuplicateSurface")
UNIMPL(dd, 8, "EnumDisplayModes")
UNIMPL(dd, 9, "EnumSurfaces")
static HRESULT WINAPI dd_FlipToGDISurface(DDraw *self) { (void)self; return DD_OK; }
static HRESULT WINAPI dd_GetCaps(DDraw *self, DDCAPS *drv, DDCAPS *hel) {
    (void)self;
    DDCAPS *c[2] = { drv, hel };
    for (int i = 0; i < 2; ++i) {
        if (!c[i]) continue;
        DWORD size = c[i]->dwSize;
        if (size < 8) return DDERR_INVALIDPARAMS;
        memset(c[i], 0, size);
        c[i]->dwSize = size;
        c[i]->dwCaps = DDCAPS_BLT | DDCAPS_BLTCOLORFILL | DDCAPS_PALETTE;
    }
    return DD_OK;
}
static HRESULT WINAPI dd_GetDisplayMode(DDraw *self, DDSURFACEDESC *d) {
    DWORD size = d->dwSize;
    memset(d, 0, size < sizeof(*d) ? size : sizeof(*d));
    d->dwSize = size;
    d->dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    d->dwWidth = (DWORD)self->mode_w;
    d->dwHeight = (DWORD)self->mode_h;
    d->ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
    fill_pixel_format(self->mode_bpp, &d->ddpfPixelFormat);
    return DD_OK;
}
UNIMPL(dd, 13, "GetFourCCCodes")
UNIMPL(dd, 14, "GetGDISurface")
UNIMPL(dd, 15, "GetMonitorFrequency")
UNIMPL(dd, 16, "GetScanLine")
UNIMPL(dd, 17, "GetVerticalBlankStatus")
UNIMPL(dd, 18, "Initialize")
static HRESULT WINAPI dd_RestoreDisplayMode(DDraw *self) { (void)self; return DD_OK; }
static HRESULT WINAPI dd_SetCooperativeLevel(DDraw *self, HWND hwnd, DWORD flags) {
    self->hwnd = hwnd;
    self->coop = flags;
    hl_log("IDirectDraw::SetCooperativeLevel(hwnd=%p, flags=0x%08lX)", (void *)hwnd, (unsigned long)flags);
    return DD_OK;
}
static HRESULT WINAPI dd_SetDisplayMode(DDraw *self, DWORD w, DWORD h, DWORD bpp) {
    hl_log("IDirectDraw::SetDisplayMode(%lu, %lu, %lu)", (unsigned long)w, (unsigned long)h, (unsigned long)bpp);
    if (!((w == 320 && h == 240 && bpp == 8) || (w == 640 && h == 480 && bpp == 16))) {
        return DDERR_INVALIDMODE;
    }
    if (s_primary && (s_primary->w != (int)w || s_primary->h != (int)h || s_primary->bpp != (int)bpp)) {
        hl_fatal("display mode change after primary surface creation not implemented");
    }
    self->mode_w = (int)w;
    self->mode_h = (int)h;
    self->mode_bpp = (int)bpp;
    return DD_OK;
}
static HRESULT WINAPI dd_WaitForVerticalBlank(DDraw *self, DWORD flags, HANDLE ev) {
    (void)self; (void)ev;
    if (g_host.fast_mode) return DD_OK;
    /* Emulate a 60 Hz retrace: block until the next 1/60 s boundary. */
    if (flags == DDWAITVB_BLOCKBEGIN || flags == DDWAITVB_BLOCKEND) {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        LONGLONG period = s_qpf.QuadPart / 60;
        LONGLONG target = (now.QuadPart / period + 1) * period;
        do {
            Sleep(0);
            QueryPerformanceCounter(&now);
        } while (now.QuadPart < target);
    }
    return DD_OK;
}

static void *s_dd_vtbl[] = {
    (void *)dd_QueryInterface, (void *)dd_AddRef, (void *)dd_Release, (void *)dd_unimpl_3,
    (void *)dd_unimpl_4, (void *)dd_CreatePalette, (void *)dd_CreateSurface, (void *)dd_unimpl_7,
    (void *)dd_unimpl_8, (void *)dd_unimpl_9, (void *)dd_FlipToGDISurface, (void *)dd_GetCaps,
    (void *)dd_GetDisplayMode, (void *)dd_unimpl_13, (void *)dd_unimpl_14, (void *)dd_unimpl_15,
    (void *)dd_unimpl_16, (void *)dd_unimpl_17, (void *)dd_unimpl_18, (void *)dd_RestoreDisplayMode,
    (void *)dd_SetCooperativeLevel, (void *)dd_SetDisplayMode, (void *)dd_WaitForVerticalBlank,
};

static HRESULT WINAPI sh_DirectDrawCreate(GUID *guid, DDraw **out, IUnknown *unk) {
    (void)guid; (void)unk;
    if (!s_cs_init) {
        InitializeCriticalSection(&s_present_cs);
        QueryPerformanceFrequency(&s_qpf);
        s_cs_init = 1;
    }
    if (!s_dd) {
        s_dd = (DDraw *)sh_low_calloc(1, sizeof(*s_dd));
        s_dd->vtbl = s_dd_vtbl;
        s_dd->ref = 1;
    } else {
        dd_AddRef(s_dd);
    }
    *out = s_dd;
    hl_log("DirectDrawCreate -> %p", (void *)s_dd);
    return DD_OK;
}

const ShimEntry g_shims_ddraw[] = {
    { "DDRAW.DLL", "DirectDrawCreate", 0, (void *)sh_DirectDrawCreate },
    { NULL, NULL, 0, NULL }
};
