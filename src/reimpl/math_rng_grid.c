/*
 * math_rng_grid.c - Phase 2 Batch 1: core fixed-point math, dual RNG, and Grid HulkPtr helpers.
 *
 * Every function here is verified against HULKW95.EXE disassembly and A/B-tested per call
 * against the hosted original executable via --ab-verify.
 */
#include "host/ab_verify.h"

#include <math.h>
#include <stdint.h>

/* Guest CRT helpers used by RNG functions. */
static uint32_t guest_crt_rand(void) {
    return ((uint32_t (__cdecl *)(void))SH_FN(0x00447FF0u))();
}
static void guest_crt_exit(int code) {
    ((void (__cdecl *)(int))SH_FN(0x00447260u))(code);
}

/* ========================================================================= */
/* 1. 0x00417150 Math_MulFixed16                                             */
/* ========================================================================= */

/* @va 0x00417150 @name Math_MulFixed16 @status REIMPL */
static int32_t __cdecl reimpl_Math_MulFixed16(int32_t a, int32_t b) {
    return (int32_t)(((int64_t)a * (int64_t)b) >> 16);
}

static AbSlot *s_slot_MulFixed16;
static int32_t __cdecl ab_Math_MulFixed16(int32_t a, int32_t b) {
    int full = 0;
    if (!ab_enter(s_slot_MulFixed16, &full)) return reimpl_Math_MulFixed16(a, b);
    ab_before_orig(s_slot_MulFixed16, full);
    int32_t r_orig = ((int32_t (__cdecl *)(int32_t, int32_t))0x00417150u)(a, b);
    ab_after_orig(s_slot_MulFixed16, full);
    int32_t r_reimpl = reimpl_Math_MulFixed16(a, b);
    ab_after_reimpl(s_slot_MulFixed16, full, (uint32_t)r_orig, (uint32_t)r_reimpl);
    return r_reimpl;
}

/* ========================================================================= */
/* 2. 0x00417170 Math_DivFixed16                                             */
/* ========================================================================= */

/* @va 0x00417170 @name Math_DivFixed16 @status REIMPL */
static int32_t __cdecl reimpl_Math_DivFixed16(int32_t a, int32_t b) {
    if (b == 0) return a;
    if (b >= 0x10000 || b < -0x10000) {
        return (int32_t)(((int64_t)a << 16) / (int64_t)b);
    }
    int32_t q = a / b;
    int32_t r = a % b;
    return (int32_t)(((uint32_t)q << 16) + (uint32_t)(((int64_t)r << 16) / (int64_t)b));
}

static AbSlot *s_slot_DivFixed16;
static int32_t __cdecl ab_Math_DivFixed16(int32_t a, int32_t b) {
    int full = 0;
    if (!ab_enter(s_slot_DivFixed16, &full)) return reimpl_Math_DivFixed16(a, b);
    ab_before_orig(s_slot_DivFixed16, full);
    int32_t r_orig = ((int32_t (__cdecl *)(int32_t, int32_t))0x00417170u)(a, b);
    ab_after_orig(s_slot_DivFixed16, full);
    int32_t r_reimpl = reimpl_Math_DivFixed16(a, b);
    ab_after_reimpl(s_slot_DivFixed16, full, (uint32_t)r_orig, (uint32_t)r_reimpl);
    return r_reimpl;
}

/* ========================================================================= */
/* 3. 0x00429610 Math_Atan2Fixed                                             */
/* ========================================================================= */

/* @va 0x00429610 @name Math_Atan2Fixed @status REIMPL */
static int32_t __cdecl reimpl_Math_Atan2Fixed(int32_t dy, int32_t dx) {
    if (dx == 0 && dy == 0) return 0;
    const int8_t *atan_tbl = (const int8_t *)0x00460358u;
    int32_t adx = (dx < 0) ? -dx : dx;
    int32_t ady = (dy < 0) ? -dy : dy;
    if (adx <= ady) {
        int32_t idx = (adx * 0x100) / ady;
        int32_t v = (int32_t)atan_tbl[idx];
        if (dy >= 0) {
            return (dx < 0) ? ((0x100 - v) << 16) : (v << 16);
        }
        return (dx < 0) ? ((v + 0x80) << 16) : ((0x80 - v) << 16);
    } else {
        int32_t idx = (ady * 0x100) / adx;
        int32_t v = (int32_t)atan_tbl[idx];
        if (dy >= 0) {
            return (dx < 0) ? ((v + 0xC0) << 16) : ((0x40 - v) << 16);
        }
        return (dx < 0) ? ((0xC0 - v) << 16) : ((v + 0x40) << 16);
    }
}

static AbSlot *s_slot_Atan2Fixed;
static int32_t __cdecl ab_Math_Atan2Fixed(int32_t dy, int32_t dx) {
    int full = 0;
    if (!ab_enter(s_slot_Atan2Fixed, &full)) return reimpl_Math_Atan2Fixed(dy, dx);
    ab_before_orig(s_slot_Atan2Fixed, full);
    int32_t r_orig = ((int32_t (__cdecl *)(int32_t, int32_t))0x00429610u)(dy, dx);
    ab_after_orig(s_slot_Atan2Fixed, full);
    int32_t r_reimpl = reimpl_Math_Atan2Fixed(dy, dx);
    ab_after_reimpl(s_slot_Atan2Fixed, full, (uint32_t)r_orig, (uint32_t)r_reimpl);
    return r_reimpl;
}

/* ========================================================================= */
/* 4. 0x00420E50 Math_FixedDistance2D                                        */
/* ========================================================================= */

/* @va 0x00420E50 @name Math_FixedDistance2D @status REIMPL */
static int32_t __cdecl reimpl_Math_FixedDistance2D(const int32_t *e1, const int32_t *e2) {
    int32_t dx = e1[1] - e2[1];
    int32_t dy = e1[2] - e2[2];
    int32_t s = reimpl_Math_MulFixed16(dx, dx) + reimpl_Math_MulFixed16(dy, dy);
    return (int32_t)(sqrt((double)s * (1.0 / 65536.0)) * 65536.0);
}

static AbSlot *s_slot_FixedDistance2D;
static int32_t __cdecl ab_Math_FixedDistance2D(const int32_t *e1, const int32_t *e2) {
    int full = 0;
    if (!ab_enter(s_slot_FixedDistance2D, &full)) return reimpl_Math_FixedDistance2D(e1, e2);
    ab_before_orig(s_slot_FixedDistance2D, full);
    int32_t r_orig = ((int32_t (__cdecl *)(const int32_t *, const int32_t *))0x00420E50u)(e1, e2);
    ab_after_orig(s_slot_FixedDistance2D, full);
    int32_t r_reimpl = reimpl_Math_FixedDistance2D(e1, e2);
    ab_after_reimpl(s_slot_FixedDistance2D, full, (uint32_t)r_orig, (uint32_t)r_reimpl);
    return r_reimpl;
}

/* ========================================================================= */
/* 5. 0x00420EB0 Math_HeadingBetweenEntities                                 */
/* ========================================================================= */

/* @va 0x00420EB0 @name Math_HeadingBetweenEntities @status REIMPL */
static uint32_t __cdecl reimpl_Math_HeadingBetweenEntities(const int32_t *e1, const int32_t *e2) {
    uint32_t a = (uint32_t)reimpl_Math_Atan2Fixed(e1[2] - e2[2], e2[1] - e1[1]);
    return (a >> 16) & 0xFFu;
}

static AbSlot *s_slot_HeadingBetweenEntities;
static uint32_t __cdecl ab_Math_HeadingBetweenEntities(const int32_t *e1, const int32_t *e2) {
    int full = 0;
    if (!ab_enter(s_slot_HeadingBetweenEntities, &full)) return reimpl_Math_HeadingBetweenEntities(e1, e2);
    ab_before_orig(s_slot_HeadingBetweenEntities, full);
    uint32_t r_orig = ((uint32_t (__cdecl *)(const int32_t *, const int32_t *))0x00420EB0u)(e1, e2);
    ab_after_orig(s_slot_HeadingBetweenEntities, full);
    uint32_t r_reimpl = reimpl_Math_HeadingBetweenEntities(e1, e2);
    ab_after_reimpl(s_slot_HeadingBetweenEntities, full, r_orig, r_reimpl);
    return r_reimpl;
}

/* ========================================================================= */
/* 6. 0x00429C10 Math_RandCustom                                             */
/* ========================================================================= */

/* @va 0x00429C10 @name Math_RandCustom @status REIMPL */
static uint32_t __cdecl reimpl_Math_RandCustom(void) {
    if (*(const uint8_t *)0x0045D4D4u == 0) {
        return guest_crt_rand();
    }
    int32_t s = (int32_t)(*(uint32_t *)0x00477CD8u + 0x084120A5u);
    uint32_t next = ((uint32_t)s << 13) ^ (uint32_t)(s >> 3);
    *(uint32_t *)0x00477CD8u = next;
    return next;
}

static AbSlot *s_slot_RandCustom;
static uint32_t __cdecl ab_Math_RandCustom(void) {
    int full = 0;
    if (!ab_enter(s_slot_RandCustom, &full)) return reimpl_Math_RandCustom();
    ab_before_orig(s_slot_RandCustom, full);
    uint32_t r_orig = ((uint32_t (__cdecl *)(void))0x00429C10u)();
    ab_after_orig(s_slot_RandCustom, full);
    uint32_t r_reimpl = reimpl_Math_RandCustom();
    ab_after_reimpl(s_slot_RandCustom, full, r_orig, r_reimpl);
    return r_reimpl;
}

/* ========================================================================= */
/* 7. 0x00429BD0 Math_RandTracked                                            */
/* ========================================================================= */

/* @va 0x00429BD0 @name Math_RandTracked @status REIMPL */
static uint32_t __cdecl reimpl_Math_RandTracked(int32_t tag) {
    if (*(const uint8_t *)0x0045D4D4u == 0) {
        return guest_crt_rand();
    }
    if (tag > 0x3F) {
        guest_crt_exit(0x100D);
    }
    ((uint32_t *)0x00477BD8u)[tag] += 1u;
    *(uint32_t *)0x0049C4E8u += 1u;
    uint32_t r = guest_crt_rand();
    *(uint32_t *)0x00477CD8u = r;
    return r;
}

static AbSlot *s_slot_RandTracked;
static uint32_t __cdecl ab_Math_RandTracked(int32_t tag) {
    int full = 0;
    if (!ab_enter(s_slot_RandTracked, &full)) return reimpl_Math_RandTracked(tag);
    ab_before_orig(s_slot_RandTracked, full);
    uint32_t r_orig = ((uint32_t (__cdecl *)(int32_t))0x00429BD0u)(tag);
    ab_after_orig(s_slot_RandTracked, full);
    uint32_t r_reimpl = reimpl_Math_RandTracked(tag);
    ab_after_reimpl(s_slot_RandTracked, full, r_orig, r_reimpl);
    return r_reimpl;
}

/* ========================================================================= */
/* 8. 0x0041C6E0 Grid_SetEntityHulkPtr                                       */
/* ========================================================================= */

/* @va 0x0041C6E0 @name Grid_SetEntityHulkPtr @status REIMPL */
static void __cdecl reimpl_Grid_SetEntityHulkPtr(uint32_t *entity) {
    int32_t x = (int32_t)entity[1] >> 16;
    int32_t y = (int32_t)entity[2] >> 16;
    int32_t width = *(const int32_t *)0x0046050Cu;
    uint32_t ptr = 0x00460518u + (uint32_t)((y * width + x) * 4);
    entity[3] = ptr;
}

static AbSlot *s_slot_SetEntityHulkPtr;
static void __cdecl ab_Grid_SetEntityHulkPtr(uint32_t *entity) {
    int full = 0;
    if (!ab_enter(s_slot_SetEntityHulkPtr, &full)) {
        reimpl_Grid_SetEntityHulkPtr(entity);
        return;
    }
    ab_before_orig(s_slot_SetEntityHulkPtr, full);
    ((void (__cdecl *)(uint32_t *))0x0041C6E0u)(entity);
    ab_after_orig(s_slot_SetEntityHulkPtr, full);
    reimpl_Grid_SetEntityHulkPtr(entity);
    ab_after_reimpl(s_slot_SetEntityHulkPtr, full, 0, 0);
}

/* ========================================================================= */
/* Registration                                                              */
/* ========================================================================= */

void reimpl_register_math_rng_grid(void) {
    s_slot_MulFixed16            = ab_register(0x00417150u, "Math_MulFixed16",             (void *)reimpl_Math_MulFixed16,            (void *)ab_Math_MulFixed16,            1);
    s_slot_DivFixed16            = ab_register(0x00417170u, "Math_DivFixed16",             (void *)reimpl_Math_DivFixed16,            (void *)ab_Math_DivFixed16,            1);
    s_slot_Atan2Fixed            = ab_register(0x00429610u, "Math_Atan2Fixed",             (void *)reimpl_Math_Atan2Fixed,            (void *)ab_Math_Atan2Fixed,            1);
    s_slot_FixedDistance2D       = ab_register(0x00420E50u, "Math_FixedDistance2D",        (void *)reimpl_Math_FixedDistance2D,       (void *)ab_Math_FixedDistance2D,       1);
    s_slot_HeadingBetweenEntities = ab_register(0x00420EB0u, "Math_HeadingBetweenEntities", (void *)reimpl_Math_HeadingBetweenEntities, (void *)ab_Math_HeadingBetweenEntities, 1);
    s_slot_RandCustom            = ab_register(0x00429C10u, "Math_RandCustom",             (void *)reimpl_Math_RandCustom,            (void *)ab_Math_RandCustom,            0);
    s_slot_RandTracked           = ab_register(0x00429BD0u, "Math_RandTracked",            (void *)reimpl_Math_RandTracked,           (void *)ab_Math_RandTracked,           0);
    s_slot_SetEntityHulkPtr      = ab_register(0x0041C6E0u, "Grid_SetEntityHulkPtr",       (void *)reimpl_Grid_SetEntityHulkPtr,      (void *)ab_Grid_SetEntityHulkPtr,      0);
}
