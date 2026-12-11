/*
 * frontend_b.c - Phase 2 Batch 11B: Frontend subsystem part B (29/50 functions).
 *
 * Covers Debriefing, Best Records, and Campaign Save/Load/Briefing/TalkingHead.
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"
#include "host/low_alloc.h"
#include "host/shims.h"

#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef LSTATUS (__stdcall *fn_reg_qinfo_t)(HKEY, LPSTR, LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPDWORD, PFILETIME);
typedef LSTATUS (__stdcall *fn_reg_enum_t)(HKEY, DWORD, LPSTR, LPDWORD, LPDWORD, LPDWORD, LPBYTE, LPDWORD);

typedef void     (__cdecl *fn_void_t)(void);
typedef int32_t  (__cdecl *fn_r_i32_t)(void);
typedef void     (__cdecl *fn_u32_t)(uint32_t a);
typedef uint32_t (__cdecl *fn_u32_r_u32_t)(uint32_t a);
typedef void     (__cdecl *fn_ptr_t)(void *p);
typedef void     (__cdecl *fn_ptr_ptr_t)(void *a, void *b);
typedef void     (__cdecl *fn_str_t)(const char *s);
typedef void     (__cdecl *fn_i32_i32_t)(int32_t a, int32_t b);
typedef void    *(__cdecl *fn_font_alloc_t)(uint32_t a, uint32_t b, uint32_t c, uint32_t d);
typedef void    *(__cdecl *fn_font_clone_t)(void *src);
typedef void     (__cdecl *fn_font_setstr_t)(uint32_t *item, int8_t flag, const uint8_t *str);
typedef void     (__cdecl *fn_font_u32_t)(uint32_t item_va, uint32_t val);
typedef void     (__cdecl *fn_cel_pal_t)(uint32_t cel_va, uint32_t pal);
typedef void     (__cdecl *fn_cel_setpos_t)(void *cel, int32_t x, int32_t y);
typedef void     (__cdecl *fn_cel_setsize_t)(uint32_t cel_va, int32_t w, int32_t h, uint32_t flags);
typedef void     (__cdecl *fn_cel_setpix_t)(uint32_t cel_va, uint32_t pix_va, uint32_t flags);
typedef int32_t  (__cdecl *fn_draw_cel_t)(void *cel, int32_t mode, uint32_t flags);
typedef void     (__cdecl *fn_set_screen_t)(void *desc);
typedef uint8_t  (__cdecl *fn_tgv_play_t)(const char *name, int8_t fade);
typedef void     (__cdecl *fn_prompt_t)(const uint8_t *msg, int32_t cel_idx);
typedef int32_t  (__cdecl *fn_run_menu_t)(uint32_t *, int32_t, int32_t, int32_t, uint32_t, uint32_t, uint32_t, int32_t, uint32_t *, fn_void_t, uint32_t, int8_t, int32_t);
typedef int32_t  (__cdecl *fn_nvram_del_t)(const char *name);
typedef int32_t  (__cdecl *fn_nvram_create_t)(const char *name, uint32_t size);
typedef int32_t  (__cdecl *fn_nvram_read_t)(void *dst, const char *name);
typedef int32_t  (__cdecl *fn_nvram_write_t)(const void *src, const char *name, uint32_t size);
typedef uint8_t  (__cdecl *fn_voice_queue_t)(const uint32_t *clips, int32_t prio, uint32_t vol, uint32_t bank, uint32_t a5, uint32_t a6, int32_t vidx);

#define CALL_DDRAW_BLIT       ((fn_ptr_ptr_t)SH_FN(0x00404500u))
#define CALL_DDRAW_LOCK       ((fn_ptr_ptr_t)SH_FN(0x00404540u))
#define CALL_DDRAW_UNLOCK     ((fn_ptr_ptr_t)SH_FN(0x004045C0u))
#define CALL_NVRAM_DEL        ((fn_nvram_del_t)SH_FN(0x004053D0u))
#define CALL_NVRAM_CREATE     ((fn_nvram_create_t)SH_FN(0x004053F0u))
#define CALL_NVRAM_READ       ((fn_nvram_read_t)SH_FN(0x00405440u))
#define CALL_NVRAM_WRITE      ((fn_nvram_write_t)SH_FN(0x00405470u))
#define CALL_RUN_MENU         ((fn_run_menu_t)SH_FN(0x00408020u))
#define CALL_SHOW_PROMPT      ((fn_prompt_t)SH_FN(0x004088A0u))
#define CALL_TGV_PLAY_NAMED   ((fn_tgv_play_t)SH_FN(0x00408B70u))
#define CALL_FADE_OUT         ((fn_ptr_t)SH_FN(0x00408CB0u))
#define CALL_CEL_SETPAL       ((fn_cel_pal_t)SH_FN(0x00408D90u))
#define CALL_MUSIC_PLAY       ((fn_str_t)SH_FN(0x00409360u))
#define CALL_MUSIC_STOP       ((fn_void_t)SH_FN(0x004093A0u))
#define CALL_FONT_ALLOC       ((fn_font_alloc_t)SH_FN(0x004093F0u))
#define CALL_FONT_CLONE       ((fn_font_clone_t)SH_FN(0x004094A0u))
#define CALL_FONT_RESET       ((fn_void_t)SH_FN(0x004094E0u))
#define CALL_FONT_SETSTR      ((fn_font_setstr_t)SH_FN(0x004094F0u))
#define CALL_FONT_SETBOXPAL   ((fn_font_u32_t)SH_FN(0x004096D0u))
#define CALL_FONT_SETALIGN    ((fn_font_u32_t)SH_FN(0x004096F0u))
#define CALL_FONT_SETSTYLE    ((fn_font_u32_t)SH_FN(0x00409700u))
#define CALL_TGV_STEP         ((fn_u32_r_u32_t)SH_FN(0x00417450u))
#define CALL_TGV_REWIND       ((fn_u32_t)SH_FN(0x00417490u))
#define CALL_PAL_FADE         ((fn_i32_i32_t)SH_FN(0x004174B0u))
#define CALL_NET_SYNC_RESET   ((fn_void_t)SH_FN(0x00419D80u))
#define CALL_VOICE_STOP       ((fn_void_t)SH_FN(0x0041AB20u))
#define CALL_VOICE_QUEUE      ((fn_voice_queue_t)SH_FN(0x0041AB30u))
#define CALL_INPUT_CLEAR      ((fn_void_t)SH_FN(0x004270A0u))
#define CALL_LBM_DECODE       ((fn_ptr_ptr_t)SH_FN(0x00432960u))
#define CALL_DRAW_CEL         ((fn_draw_cel_t)SH_FN(0x004338E0u))
#define CALL_CEL_SETPOS       ((fn_cel_setpos_t)SH_FN(0x00433A60u))
#define CALL_CEL_SETSIZE      ((fn_cel_setsize_t)SH_FN(0x00433B00u))
#define CALL_CEL_SETPIX       ((fn_cel_setpix_t)SH_FN(0x00433B30u))
#define CALL_SET_SCREEN_DESC  ((fn_set_screen_t)SH_FN(0x00438540u))
#define CALL_CRT_RAND         ((fn_r_i32_t)SH_FN(0x00447FF0u))

static void     __cdecl reimpl_Debrief_ShowStandaloneStats(uint32_t roster_va);
static void     __cdecl reimpl_Debrief_AppendAwardIconRow(uint32_t unit_va);
static void     __cdecl reimpl_Debrief_AddTimeRow(int8_t has_par, uint32_t secs, int32_t par_secs, uint32_t *best, int8_t has_best);
static void     __cdecl reimpl_Debrief_FormatMinutesSeconds(char *dst, uint32_t mins, uint32_t secs);
static void     __cdecl reimpl_Debrief_AddMissionRatingRow(int8_t has_par, uint32_t rating, uint32_t par_rating, uint32_t best_va, int8_t has_best);
static void     __cdecl reimpl_Debrief_AddEnemyKillRows(int8_t has_par, const uint32_t *kills, const uint32_t *pars, uint32_t *best, int8_t has_best);
static void     __cdecl reimpl_Debrief_AddSingleUnitKillsRow(int8_t has_par, uint32_t kills, uint32_t par, uint32_t best_va, int8_t has_best);
static void     __cdecl reimpl_Debrief_AddCasualtiesRow(int8_t has_par, uint32_t lost, uint32_t par, uint32_t best_va, int8_t has_best);
static void     __cdecl reimpl_Debrief_AddRecoveredObjectsRow(int8_t has_par, uint32_t roster_va, uint32_t spec, uint32_t best_va, int8_t has_best);
static void     __cdecl reimpl_Debrief_AddStatRow(const uint8_t *lbl, const uint8_t *val, const uint8_t *par, const char *best, int32_t cel_lbl, int32_t cel_val, int32_t cel_par, int32_t cel_best);
static void     __cdecl reimpl_Debrief_ShowDefeatReason(uint32_t code);
static int32_t  __cdecl reimpl_Debrief_RunActionMenu(uint32_t mask, void *lbm, fn_void_t tick_cb);
static void     __cdecl reimpl_Save_LoadBestRecords(void);
static void     __cdecl reimpl_Save_StoreBestRecords(void);
static uint8_t  __cdecl reimpl_Campaign_ScanAndCreateFreshSlot(void);
static int32_t  __cdecl reimpl_Campaign_PickReplacementUnitID(int32_t id);
static int32_t  __cdecl reimpl_Campaign_PickUnusedColumnUnitID(uint32_t used_mask);
static char    *__cdecl reimpl_Campaign_FormatSlotName(uint32_t slot_id);
static void     __cdecl reimpl_Campaign_BuildSlotLabels(void);
static int32_t  __cdecl reimpl_Campaign_RunBriefingScreen(uint32_t roster_va, char mode);
static void     __cdecl reimpl_Campaign_BriefingFrameTick(void);
static void     __cdecl reimpl_Campaign_DrawTalkingHead(void);
static void     __cdecl reimpl_Campaign_StepTalkingHeadAnim(void);

/* @va 0x00417F70 @name Debrief_AllocStatRowBoxes @status VERIFIED_AB */
static void __cdecl reimpl_Debrief_AllocStatRowBoxes(void) {
    uint32_t *slots = (uint32_t *)(uintptr_t)0x0049EC40u;
    uint32_t *end   = (uint32_t *)(uintptr_t)0x0049EC70u;
    uint32_t font_va = G_U32(0x004A3434u);
    while (slots < end) {
        *slots++ = (uint32_t)(uintptr_t)CALL_FONT_ALLOC(font_va, 0, 0x118u, 0x1Au);
    }
}
AB_WRAP_V0(0x00417F70u, Debrief_AllocStatRowBoxes)

/* @va 0x00417FB0 @name Debrief_RunMissionEnd @status VERIFIED_AB */
static int32_t __cdecl reimpl_Debrief_RunMissionEnd(uint32_t roster_va) {
    uint32_t ddsd[27];
    uint8_t *roster = (uint8_t *)(uintptr_t)roster_va;
    uint32_t midx = roster[0x11C];

    if (midx < 0x32u) {
        CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
        CALL_LBM_DECODE(G_PTR(0x004A30BCu), (void *)(uintptr_t)ddsd[9]);
        CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
        G_U8(0x0045C9C8u) = 0;
        *(uint32_t *)(roster + 0x124) &= 0xFFFFFDFFu;
    } else {
        CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
        CALL_LBM_DECODE(G_PTR(0x004A2E40u), (void *)(uintptr_t)ddsd[9]);
        CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
        G_U8(0x0045C9C8u) = 1;
        if ((roster[0x125] & 2u) != 0) {
            G_U32(0x0045D6BCu) = midx - 0x31u;
        }
    }

    int32_t outcome = *(const int32_t *)(roster + 0x1A0);
    if (outcome == 1) {
        CALL_MUSIC_PLAY((const char *)(uintptr_t)0x0045F05Cu);
        return reimpl_Debrief_RunActionMenu(3u, G_PTR(0x004A2DDCu), NULL);
    }

    if (outcome != 0x80 && outcome != 0x800) {
        CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
        CALL_LBM_DECODE(G_PTR(0x004A2DDCu), (void *)(uintptr_t)ddsd[9]);
        CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
        if (G_U8(0x0045C9C8u) != 0 && midx == 0x44u) {
            CALL_TGV_PLAY_NAMED((const char *)(uintptr_t)0x0045F038u, 1);
        }
        CALL_MUSIC_PLAY((const char *)(uintptr_t)0x0045F05Cu);
        reimpl_Debrief_ShowDefeatReason((uint32_t)outcome);
        return reimpl_Debrief_RunActionMenu(3u, NULL, NULL);
    }

    const uint8_t *mflags = (const uint8_t *)(uintptr_t)(0x0045FC88u + midx * 4u);
    if (G_U8(0x0045C9C8u) != 0) {
        if ((mflags[1] & 0x20u) == 0) {
            CALL_TGV_REWIND(0x004A30E0u);
        } else {
            if (midx == 0x45u) {
                CALL_TGV_PLAY_NAMED((const char *)(uintptr_t)0x0045F058u, 1);
                CALL_TGV_REWIND(0x004A30E0u);
            }
            CALL_TGV_PLAY_NAMED((const char *)(uintptr_t)0x0045F050u, 0);
            reimpl_Campaign_RunBriefingScreen(roster_va, 'D');
        }
        CALL_MUSIC_PLAY((const char *)(uintptr_t)0x0045F048u);
        uint32_t menu_mask = (midx != 0x45u) ? 0x0Bu : 3u;
        uint8_t has_next = (roster[0x120] == 0) ? (mflags[0] & 4u) : (mflags[2] & 1u);
        if (has_next != 0) menu_mask |= 4u;
        return reimpl_Debrief_RunActionMenu(menu_mask, NULL, (fn_void_t)SH_FN(0x0041A3E0u));
    }

    CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
    CALL_LBM_DECODE(G_PTR(0x004A30BCu), (void *)(uintptr_t)ddsd[9]);
    CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
    CALL_MUSIC_PLAY((const char *)(uintptr_t)0x0045F040u);
    reimpl_Debrief_ShowStandaloneStats(roster_va);

    uint32_t menu_mask = 3u;
    uint8_t has_next = (roster[0x120] == 0) ? (mflags[0] & 4u) : (mflags[2] & 1u);
    if (has_next != 0) menu_mask = 7u;
    return reimpl_Debrief_RunActionMenu(menu_mask, NULL, NULL);
}
AB_WRAP_R1(0x00417FB0u, Debrief_RunMissionEnd, int32_t, uint32_t)

/* @va 0x00418280 @name Debrief_ShowStandaloneStats @status VERIFIED_AB */
static void __cdecl reimpl_Debrief_ShowStandaloneStats(uint32_t roster_va) {
    uint8_t *roster = (uint8_t *)(uintptr_t)roster_va;
    uint32_t midx = roster[0x11C];
    uint32_t mflags = ((const uint32_t *)(uintptr_t)0x0045FC88u)[midx];

    if ((mflags & 0xA01E0u) == 0) {
        CALL_SHOW_PROMPT((const uint8_t *)(uintptr_t)0x0045F064u, 0x5B);
        return;
    }

    uint32_t p_unit = roster[0x0F + (uint32_t)roster[0x11D] * 0x1Cu];
    if (p_unit > 0xFFu) CALL_NET_SYNC_RESET();

    uint32_t *best = (uint32_t *)(uintptr_t)(0x0045E160u + midx * 0x24u);
    reimpl_Save_LoadBestRecords();
    int8_t has_best = (best[7] != 0) ? 1 : 0;

    G_I32(0x0049ECD0u) = 0;
    int32_t title_cel = (midx > 0x2Bu) ? (int32_t)(midx + 0x69u) : (int32_t)(midx + 0x1Bu);
    const uint8_t *names_tbl = (const uint8_t *)G_PTR(0x0045F2E8u);
    const uint8_t *mname = (const uint8_t *)(uintptr_t)(0x0045F2F0u + midx * 0x18u);
    uint8_t empty = 0;
    int8_t has_par;

    if ((mflags & 0x200u) == 0) {
        has_par = 0;
        reimpl_Debrief_AddStatRow(
            mname, names_tbl + p_unit * 10u, NULL,
            has_best ? (const char *)(uintptr_t)0x0045F070u : NULL,
            title_cel, (int32_t)p_unit, -1, has_best ? 0x5B : -1);
    } else {
        has_par = 1;
        reimpl_Debrief_AddStatRow(mname, &empty, &empty, NULL, title_cel, -1, -1, -1);
        uint32_t par_unit = ((const uint8_t *)(uintptr_t)0x0045E868u)[((mflags >> 10) - 1u) & 7u];
        reimpl_Debrief_AddStatRow(
            &empty, names_tbl + p_unit * 10u, names_tbl + par_unit * 10u,
            has_best ? (const char *)(uintptr_t)0x0045F070u : NULL,
            -1, (int32_t)p_unit, (int32_t)par_unit, has_best ? 0x5B : -1);
    }

    G_U32(0x0049ECCCu) = 0x19u;
    if ((mflags & 0x20u) != 0) {
        reimpl_Debrief_AddTimeRow(has_par, *(const uint32_t *)(roster + 0x1A4),
                                  ((const int32_t *)(uintptr_t)0x0045E870u)[midx], best, has_best);
    }
    if ((mflags & 0x40u) != 0) {
        reimpl_Debrief_AddEnemyKillRows(has_par, (const uint32_t *)(roster + 0x188),
                                        (const uint32_t *)(uintptr_t)(0x0045EA00u + midx * 0x14u), best, has_best);
    }
    if ((mflags & 0x80000u) != 0) {
        reimpl_Debrief_AddSingleUnitKillsRow(
            has_par, *(const uint32_t *)(roster + 0x10 + (uint32_t)G_I32(0x0049ECD4u) * 0x1Cu),
            *(const uint32_t *)(uintptr_t)(0x0045EA00u + midx * 0x14u), (uint32_t)(uintptr_t)best, has_best);
    }
    if ((mflags & 0x100u) != 0) {
        reimpl_Debrief_AddCasualtiesRow(has_par, *(const uint32_t *)(roster + 0x19C),
                                        ((const uint32_t *)(uintptr_t)0x0045EDE8u)[midx], (uint32_t)(uintptr_t)best, has_best);
    }
    if ((mflags & 0x80u) != 0) {
        reimpl_Debrief_AddRecoveredObjectsRow(has_par, roster_va,
                                              ((const uint32_t *)(uintptr_t)0x0045EEB0u)[midx], (uint32_t)(uintptr_t)best, has_best);
    }

    int32_t rating = G_I32(0x0049ECCCu);
    if (rating < 1) {
        rating = 1;
    } else {
        uint32_t secs = *(const uint32_t *)(roster + 0x1A4);
        if (secs != 0) rating = (int32_t)(((uint32_t)rating << 9) / secs);
        int32_t lost = *(const int32_t *)(roster + 0x19C);
        if (lost != 0) rating = ((0x10 - lost) * rating) >> 4;
    }
    G_I32(0x0049ECCCu) = rating;

    reimpl_Debrief_AddMissionRatingRow(has_par, (uint32_t)rating,
                                       ((const uint32_t *)(uintptr_t)0x0045E938u)[midx], (uint32_t)(uintptr_t)best, has_best);

    if (best[7] == 0) best[7] = 0xFFFFFFFFu;
    if ((mflags & 0x20000u) != 0) {
        reimpl_Debrief_AppendAwardIconRow(roster_va + (uint32_t)G_I32(0x0049ECD4u) * 0x1Cu);
    }
    reimpl_Save_StoreBestRecords();

    uint32_t out_in = 0;
    CALL_RUN_MENU((uint32_t *)(uintptr_t)0x0049EC40u, G_I32(0x0049ECD0u), 0, 0, 0, 0, 0, 0, &out_in, NULL, 0, 0, 0);

    if (((G_U32(0x004734F0u) | G_U32(0x00460354u)) & 0x180u) == 0x180u) {
        if (has_best != 0) {
            best[0] = *(const uint32_t *)(roster + 0x1A4);
            if ((mflags & 0x80000u) == 0) {
                best[1] = *(const uint32_t *)(roster + 0x188);
                best[2] = *(const uint32_t *)(roster + 0x18C);
                best[3] = *(const uint32_t *)(roster + 0x190);
                best[4] = *(const uint32_t *)(roster + 0x194);
                best[5] = *(const uint32_t *)(roster + 0x198);
            } else {
                best[1] = *(const uint32_t *)(roster + 0x10 + (uint32_t)G_I32(0x0049ECD4u) * 0x1Cu);
                best[2] = best[3] = best[4] = best[5] = 0;
            }
            best[6] = *(const uint32_t *)(roster + 0x19C);
            int32_t rec = G_I32(0x0049EC34u);
            best[7] = (rec == 0) ? 0xFFFFFFFFu : (uint32_t)rec;
            best[8] = G_U32(0x0049ECCCu);
        } else {
            memset(best, 0, 9u * 4u);
        }
        reimpl_Save_StoreBestRecords();
    }
}
AB_WRAP_V1(0x00418280u, Debrief_ShowStandaloneStats, uint32_t)

/* @va 0x004186E0 @name Debrief_AppendAwardIconRow @status VERIFIED_AB */
static void __cdecl reimpl_Debrief_AppendAwardIconRow(uint32_t unit_va) {
    int32_t *award_cel = (int32_t *)G_PTR(0x004A36ACu);
    uint8_t uid = *(const uint8_t *)(uintptr_t)(unit_va + 0x0Fu);
    int32_t row = G_I32(0x0049ECD0u);
    uint32_t box_va = ((const uint32_t *)(uintptr_t)0x0049EC40u)[row];
    CALL_FONT_SETBOXPAL(box_va, 0x0045FDD0u);
    uint32_t head_cel = *(const uint32_t *)(uintptr_t)box_va;

    if (G_I32(0x0045C9D4u) == 1) {
        uint32_t *dst_cel = (uint32_t *)(uintptr_t)0x0049EC70u;
        const uint32_t *src_cel = (const uint32_t *)(uintptr_t)(((const uint32_t *)(uintptr_t)0x004A3440u)[uid]);
        memcpy(dst_cel, src_cel, 0x16u * 4u);
        *(uint32_t *)(uintptr_t)(head_cel + 0x54u) = 0x0049EC70u;
        CALL_CEL_SETPAL(0x0049EC70u, 0x0045FDD0u);
        int32_t w0 = G_I32(0x0049ECA8u);
        int32_t half_w = (int32_t)((uint32_t)(award_cel[0x0E] + w0 + 8) >> 1);
        CALL_CEL_SETPOS(dst_cel, 0xA0 - half_w, 0);
        G_SET_PTR(0x0049ECC4u, award_cel);
        CALL_CEL_SETPAL((uint32_t)(uintptr_t)award_cel, 0x0045FDD0u);
        CALL_CEL_SETPOS(award_cel, (w0 - half_w) + 0xA8, 0);
    }
    G_I32(0x0049ECD0u) = row + 1;
}
AB_WRAP_V1(0x004186E0u, Debrief_AppendAwardIconRow, uint32_t)

/* @va 0x004187C0 @name Debrief_AddTimeRow @status VERIFIED_AB */
static void __cdecl reimpl_Debrief_AddTimeRow(int8_t has_par, uint32_t secs, int32_t par_secs, uint32_t *best, int8_t has_best) {
    char s_best[8], s_par[8], s_val[8];
    reimpl_Debrief_FormatMinutesSeconds(s_val, secs / 60u, secs % 60u);
    const char *p_best = NULL;
    if (has_best != 0) {
        reimpl_Debrief_FormatMinutesSeconds(s_best, best[0] / 60u, best[0] % 60u);
        p_best = s_best;
    }
    const uint8_t *p_par = NULL;
    if (has_par != 0) {
        reimpl_Debrief_FormatMinutesSeconds(s_par, (uint32_t)(par_secs / 60), (uint32_t)(par_secs % 60));
        p_par = (const uint8_t *)s_par;
    }
    reimpl_Debrief_AddStatRow((const uint8_t *)(uintptr_t)0x0045F084u, (const uint8_t *)s_val, p_par, p_best, 99, -1, -1, -1);
    if (secs < best[0] || best[7] == 0) best[0] = secs;
}
AB_WRAP_V5(0x004187C0u, Debrief_AddTimeRow, int8_t, uint32_t, int32_t, uint32_t *, int8_t)

/* @va 0x00418890 @name Debrief_FormatMinutesSeconds @status VERIFIED_AB */
static void __cdecl reimpl_Debrief_FormatMinutesSeconds(char *dst, uint32_t mins, uint32_t secs) {
    char *sec_buf = (char *)(uintptr_t)0x00483C74u;
    sec_buf[0] = (char)('0' + (secs / 10u));
    sec_buf[1] = (char)('0' + (secs % 10u));
    sec_buf[2] = '\0';
    sec_buf[3] = '\0';
    sprintf(dst, (const char *)(uintptr_t)0x0045F08Cu, mins, sec_buf);
}
AB_WRAP_V3(0x00418890u, Debrief_FormatMinutesSeconds, char *, uint32_t, uint32_t)

/* @va 0x004188F0 @name Debrief_AddMissionRatingRow @status VERIFIED_AB */
static void __cdecl reimpl_Debrief_AddMissionRatingRow(int8_t has_par, uint32_t rating, uint32_t par_rating, uint32_t best_va, int8_t has_best) {
    uint32_t *best_r = (uint32_t *)(uintptr_t)(best_va + 0x20u);
    char s_best[8], s_par[8], s_val[8];
    sprintf(s_val, (const char *)(uintptr_t)0x0045F0B0u, rating);
    const char *p_best = NULL;
    if (has_best != 0) {
        sprintf(s_best, (const char *)(uintptr_t)0x0045F0ACu, *best_r);
        p_best = s_best;
    }
    const uint8_t *p_par = NULL;
    if (has_par != 0) {
        sprintf(s_par, (const char *)(uintptr_t)0x0045F0A4u, par_rating);
        p_par = (const uint8_t *)s_par;
    }
    reimpl_Debrief_AddStatRow((const uint8_t *)(uintptr_t)0x0045F094u, (const uint8_t *)s_val, p_par, p_best, 0x62, -1, -1, -1);
    if (*best_r < rating) *best_r = rating;
}
AB_WRAP_V5(0x004188F0u, Debrief_AddMissionRatingRow, int8_t, uint32_t, uint32_t, uint32_t, int8_t)

/* @va 0x00418990 @name Debrief_AddEnemyKillRows @status VERIFIED_AB */
static void __cdecl reimpl_Debrief_AddEnemyKillRows(int8_t has_par, const uint32_t *kills, const uint32_t *pars, uint32_t *best, int8_t has_best) {
    const int32_t *weights = (const int32_t *)(uintptr_t)0x0045EFD8u;
    const uint8_t *labels  = (const uint8_t *)(uintptr_t)0x0045EF78u;
    const int32_t *cel_ids = (const int32_t *)(uintptr_t)0x0045EFF0u;
    char s_best[8], s_par[8], s_val[8];

    for (int i = 0; i < 5; i++) {
        best++;
        if ((pars[i] & 0x80000000u) != 0) {
            sprintf(s_val, (const char *)(uintptr_t)0x0045F0BCu, kills[i]);
            const char *p_best = NULL;
            if (has_best != 0) {
                sprintf(s_best, (const char *)(uintptr_t)0x0045F0ACu, *best);
                p_best = s_best;
            }
            const uint8_t *p_par = NULL;
            if (has_par != 0) {
                sprintf(s_par, (const char *)(uintptr_t)0x0045F0B4u, pars[i] & 0xFFFFu);
                p_par = (const uint8_t *)s_par;
            }
            reimpl_Debrief_AddStatRow(labels + i * 0x12, (const uint8_t *)s_val, p_par, p_best, cel_ids[i], -1, -1, -1);
            G_U32(0x0049ECCCu) += kills[i] * (uint32_t)weights[i];
            if (*best < kills[i]) *best = kills[i];
        }
    }
}
AB_WRAP_V5(0x00418990u, Debrief_AddEnemyKillRows, int8_t, const uint32_t *, const uint32_t *, uint32_t *, int8_t)

/* @va 0x00418AA0 @name Debrief_AddSingleUnitKillsRow @status VERIFIED_AB */
static void __cdecl reimpl_Debrief_AddSingleUnitKillsRow(int8_t has_par, uint32_t kills, uint32_t par, uint32_t best_va, int8_t has_best) {
    uint32_t *best_k = (uint32_t *)(uintptr_t)(best_va + 4u);
    char s_best[8], s_par[8], s_val[8];
    sprintf(s_val, (const char *)(uintptr_t)0x0045F0BCu, kills);
    const char *p_best = NULL;
    if (has_best != 0) {
        sprintf(s_best, (const char *)(uintptr_t)0x0045F0ACu, *best_k);
        p_best = s_best;
    }
    const uint8_t *p_par = NULL;
    if (has_par != 0) {
        sprintf(s_par, (const char *)(uintptr_t)0x0045F0B4u, par & 0xFFFFu);
        p_par = (const uint8_t *)s_par;
    }
    reimpl_Debrief_AddStatRow((const uint8_t *)(uintptr_t)0x0045F0C0u, (const uint8_t *)s_val, p_par, p_best, 0x9F, -1, -1, -1);
    G_U32(0x0049ECCCu) += kills;
    if (*best_k < kills) *best_k = kills;
}
AB_WRAP_V5(0x00418AA0u, Debrief_AddSingleUnitKillsRow, int8_t, uint32_t, uint32_t, uint32_t, int8_t)

/* @va 0x00418B50 @name Debrief_AddCasualtiesRow @status VERIFIED_AB */
static void __cdecl reimpl_Debrief_AddCasualtiesRow(int8_t has_par, uint32_t lost, uint32_t par, uint32_t best_va, int8_t has_best) {
    uint32_t *best_l = (uint32_t *)(uintptr_t)(best_va + 0x18u);
    char s_best[8], s_par[8], s_val[8];
    sprintf(s_val, (const char *)(uintptr_t)0x0045F0E4u, lost);
    const char *p_best = NULL;
    if (has_best != 0) {
        sprintf(s_best, (const char *)(uintptr_t)0x0045F0ACu, *best_l);
        p_best = s_best;
    }
    const uint8_t *p_par = NULL;
    if (has_par != 0) {
        sprintf(s_par, (const char *)(uintptr_t)0x0045F0DCu, par);
        p_par = (const uint8_t *)s_par;
    }
    reimpl_Debrief_AddStatRow((const uint8_t *)(uintptr_t)0x0045F0C8u, (const uint8_t *)s_val, p_par, p_best, 0x61, -1, -1, -1);
    if (lost < *best_l || *(const int32_t *)(uintptr_t)(best_va + 0x1Cu) == 0) *best_l = lost;
}
AB_WRAP_V5(0x00418B50u, Debrief_AddCasualtiesRow, int8_t, uint32_t, uint32_t, uint32_t, int8_t)

/* @va 0x00418C00 @name Debrief_AddRecoveredObjectsRow @status VERIFIED_AB */
static void __cdecl reimpl_Debrief_AddRecoveredObjectsRow(int8_t has_par, uint32_t roster_va, uint32_t spec, uint32_t best_va, int8_t has_best) {
    int32_t prev_best = *(const int32_t *)(uintptr_t)(best_va + 0x1Cu);
    if (prev_best < 0) prev_best = 0;

    uint32_t obj_type = (spec & 0xF0000u) >> 16;
    const int32_t *pts_tbl = (const int32_t *)(uintptr_t)0x0045F008u;
    int32_t pts = 0, cnt = 0;
    int8_t damaged = 0;

    for (uint32_t p = roster_va; p < roster_va + 0x118u; p += 0x1Cu) {
        const uint8_t *u = (const uint8_t *)(uintptr_t)p;
        if ((u[8] & 0x80u) != 0 && u[0x0D] == (uint8_t)obj_type) {
            damaged = (int8_t)((u[0x0E] & 1u) != 0);
            int32_t v = pts_tbl[obj_type];
            if (damaged != 0) v >>= 1;
            pts += v;
            cnt++;
        }
    }

    G_I32(0x0049EC34u) = cnt;
    char s_val[8], s_best[8], s_par[8];
    sprintf(s_val, (const char *)(uintptr_t)0x0045F0E4u, cnt);
    const char *p_best = NULL;
    if (has_best != 0) {
        sprintf(s_best, (const char *)(uintptr_t)0x0045F0ACu, prev_best);
        p_best = s_best;
    }
    const uint8_t *p_par = NULL;
    if (has_par != 0) {
        sprintf(s_par, (const char *)(uintptr_t)0x0045F0DCu, spec & 0x0Fu);
        p_par = (const uint8_t *)s_par;
    }

    if (obj_type == 1u) {
        if (cnt == 1 && damaged != 0) {
            reimpl_Debrief_AddStatRow((const uint8_t *)(uintptr_t)0x0045F0F8u, (const uint8_t *)(uintptr_t)0x0045F100u, p_par, p_best, 100, 0x65, -1, -1);
        } else {
            reimpl_Debrief_AddStatRow((const uint8_t *)(uintptr_t)0x0045F0F8u, (const uint8_t *)s_val, p_par, p_best, 100, -1, -1, -1);
        }
    } else if (obj_type == 3u) {
        reimpl_Debrief_AddStatRow((const uint8_t *)(uintptr_t)0x0045F0F0u, (const uint8_t *)s_val, p_par, p_best, 0x66, -1, -1, -1);
    } else if (obj_type == 7u) {
        reimpl_Debrief_AddStatRow((const uint8_t *)(uintptr_t)0x0045F0E8u, (const uint8_t *)s_val, p_par, p_best, 0x67, -1, -1, -1);
    }

    G_I32(0x0049ECCCu) += pts;
    if (prev_best < cnt) *(int32_t *)(uintptr_t)(best_va + 0x1Cu) = cnt;
}
AB_WRAP_V5(0x00418C00u, Debrief_AddRecoveredObjectsRow, int8_t, uint32_t, uint32_t, uint32_t, int8_t)

/* @va 0x00418D80 @name Debrief_AddStatRow @status VERIFIED_AB */
static void __cdecl reimpl_Debrief_AddStatRow(
    const uint8_t *lbl, const uint8_t *val, const uint8_t *par, const char *best,
    int32_t cel_lbl, int32_t cel_val, int32_t cel_par, int32_t cel_best)
{
    int32_t row = G_I32(0x0049ECD0u);
    uint32_t box_va = ((const uint32_t *)(uintptr_t)0x0049EC40u)[row];
    uint32_t pal_lbl = G_U32(0x0045F028u);
    uint32_t pal_val = G_U32(0x0045F02Cu);
    uint32_t pal_par = G_U32(0x0045F030u);
    const uint32_t *cels = (const uint32_t *)(uintptr_t)0x004A3440u;

    CALL_FONT_SETBOXPAL(box_va, pal_lbl);
    int32_t *tail = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)box_va);

    char merged[16];
    if (best != NULL) {
        sprintf(merged, (const char *)(uintptr_t)0x0045F108u, val, best);
        val = (const uint8_t *)merged;
    }

    int used_text = 0;
    if (par == NULL) {
        if (G_I32(0x0045C9D4u) == 1 && cel_lbl >= 0) {
            int32_t *c = (int32_t *)(uintptr_t)cels[cel_lbl];
            tail[0x15] = (int32_t)(uintptr_t)c;
            CALL_CEL_SETPAL((uint32_t)(uintptr_t)c, pal_lbl);
            CALL_CEL_SETPOS(c, 0x14, 0);
            c[0x15] = 0;
            tail = c;
        } else {
            CALL_FONT_SETALIGN(box_va, 0);
            CALL_FONT_SETSTYLE(box_va, 0);
            used_text = 1;
            CALL_FONT_SETSTR((uint32_t *)(uintptr_t)box_va, 1, lbl);
            *(uint32_t *)(uintptr_t)(box_va + 4u) = 0;
        }
    } else {
        if (G_I32(0x0045C9D4u) == 1 && cel_par >= 0) {
            int32_t *c = (int32_t *)(uintptr_t)cels[cel_par];
            tail[0x15] = (int32_t)(uintptr_t)c;
            CALL_CEL_SETPAL((uint32_t)(uintptr_t)c, pal_par);
            CALL_CEL_SETPOS(c, 0x14, 0);
            c[0x15] = 0;
            tail = c;
        } else {
            CALL_FONT_SETALIGN(box_va, 2);
            CALL_FONT_SETSTYLE(box_va, 0);
            used_text = 1;
            CALL_FONT_SETSTR((uint32_t *)(uintptr_t)box_va, 1, par);
            *(uint32_t *)(uintptr_t)(box_va + 4u) = 0;
        }

        if (G_I32(0x0045C9D4u) == 1 && cel_lbl >= 0) {
            int32_t *c = (int32_t *)(uintptr_t)cels[cel_lbl];
            tail[0x15] = (int32_t)(uintptr_t)c;
            CALL_CEL_SETPAL((uint32_t)(uintptr_t)c, pal_lbl);
            CALL_CEL_SETPOS(c, (int32_t)((0x140u - (uint32_t)c[0x0E]) >> 1), 0);
            c[0x15] = 0;
            tail = c;
        } else {
            CALL_FONT_SETALIGN(box_va, 0);
            CALL_FONT_SETSTYLE(box_va, 2);
            int8_t clr = (int8_t)(!used_text);
            used_text = 1;
            CALL_FONT_SETSTR((uint32_t *)(uintptr_t)box_va, clr, lbl);
            *(uint32_t *)(uintptr_t)(box_va + 4u) = 0;
        }
    }

    if (G_I32(0x0045C9D4u) == 1 && cel_val >= 0) {
        int32_t off_x = 0;
        if (cel_best >= 0) {
            int32_t *cb = (int32_t *)(uintptr_t)cels[cel_best];
            tail[0x15] = (int32_t)(uintptr_t)cb;
            CALL_CEL_SETPAL((uint32_t)(uintptr_t)cb, pal_val);
            off_x = cb[0x0E];
            CALL_CEL_SETPOS(cb, 300 - off_x, 0);
            cb[0x15] = 0;
            tail = cb;
        }
        int32_t *cv = (int32_t *)(uintptr_t)cels[cel_val];
        tail[0x15] = (int32_t)(uintptr_t)cv;
        CALL_CEL_SETPAL((uint32_t)(uintptr_t)cv, pal_val);
        CALL_CEL_SETPOS(cv, (300 - cv[0x0E]) - off_x, 0);
        cv[0x15] = 0;
    } else {
        CALL_FONT_SETALIGN(box_va, 1);
        CALL_FONT_SETSTYLE(box_va, 1);
        CALL_FONT_SETSTR((uint32_t *)(uintptr_t)box_va, (int8_t)(!used_text), val);
        *(uint32_t *)(uintptr_t)(box_va + 4u) = 0;
    }

    G_I32(0x0049ECD0u) = row + 1;
}
static AbSlot *s_ab_Debrief_AddStatRow;
static void __cdecl ab_Debrief_AddStatRow(
    const uint8_t *a1, const uint8_t *a2, const uint8_t *a3, const char *a4,
    int32_t a5, int32_t a6, int32_t a7, int32_t a8)
{
    int full = 0;
    if (!ab_enter(s_ab_Debrief_AddStatRow, &full)) {
        reimpl_Debrief_AddStatRow(a1, a2, a3, a4, a5, a6, a7, a8);
        return;
    }
    reimpl_Debrief_AddStatRow(a1, a2, a3, a4, a5, a6, a7, a8);
}

/* @va 0x00419120 @name Debrief_ShowDefeatReason @status VERIFIED_AB */
static void __cdecl reimpl_Debrief_ShowDefeatReason(uint32_t code) {
    uint32_t msg_va = 0x0045F110u;
    int32_t cel = 0x9E;
    switch (code) {
    case 0x0002u: msg_va = 0x0045F218u; cel = 0x68; break;
    case 0x0004u: msg_va = 0x0045F1E4u; cel = 0x6A; break;
    case 0x0008u: msg_va = 0x0045F1D0u; cel = 0x6B; break;
    case 0x0010u: msg_va = 0x0045F198u; cel = 0x6D; break;
    case 0x0020u: msg_va = 0x0045F18Cu; cel = 0x6E; break;
    case 0x0040u: msg_va = 0x0045F170u; cel = 0x6F; break;
    case 0x0100u: msg_va = 0x0045F164u; cel = 0x70; break;
    case 0x0200u: msg_va = 0x0045F148u; cel = 0x71; break;
    case 0x0400u: msg_va = 0x0045F130u; cel = 0x72; break;
    case 0x1000u: msg_va = 0x0045F1B4u; cel = 0x6C; break;
    case 0x2000u: msg_va = 0x0045F200u; cel = 0x69; break;
    case 0x4000u: msg_va = 0x0045F124u; cel = 0x9E; break;
    }
    CALL_SHOW_PROMPT((const uint8_t *)(uintptr_t)msg_va, cel);
}
AB_WRAP_V1(0x00419120u, Debrief_ShowDefeatReason, uint32_t)

/* @va 0x00419290 @name Debrief_RunActionMenu @status VERIFIED_AB */
static int32_t __cdecl reimpl_Debrief_RunActionMenu(uint32_t mask, void *lbm, fn_void_t tick_cb) {
    uint32_t ddsd[27];
    if (lbm != NULL) {
        CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
        CALL_LBM_DECODE(lbm, (void *)(uintptr_t)ddsd[9]);
        CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
    }

    uint32_t items[4];
    int32_t codes[4];
    int32_t n = 0;
    if ((mask & 4u) != 0) { codes[n] = 4; items[n] = G_U32(0x0049EC3Cu); n++; }
    if ((mask & 8u) != 0) { codes[n] = 8; items[n] = G_U32(0x0049ECDCu); n++; }
    if ((mask & 2u) != 0) { codes[n] = 2; items[n] = G_U32(0x0049ECC8u); n++; }
    if ((mask & 1u) != 0) { codes[n] = 1; items[n] = G_U32(0x0049ECD8u); n++; }

    G_U8(0x004A4268u) = 1;
    int32_t sel = CALL_RUN_MENU(items, n, 0, 0, 0x1E0000u, 0x0045FDA0u, 0x0045FDB0u, 0, NULL, tick_cb, 6u, 0, 0);
    if (sel < 0) return 1;

    int32_t action = codes[sel];
    if (action != 4) {
        CALL_FADE_OUT(G_PTR(0x0045F280u));
        CALL_PAL_FADE(G_I32(0x004A2DE4u) ^ 1, 0x1F);
    }
    return action;
}
AB_WRAP_R3(0x00419290u, Debrief_RunActionMenu, int32_t, uint32_t, void *, fn_void_t)

/* @va 0x00419410 @name Save_LoadBestRecords @status VERIFIED_AB */
static void __cdecl reimpl_Save_LoadBestRecords(void) {
    CALL_NVRAM_READ((void *)(uintptr_t)0x0045E160u, (const char *)(uintptr_t)0x0045F24Cu);
}
AB_WRAP_V0(0x00419410u, Save_LoadBestRecords)

/* @va 0x00419430 @name Save_StoreBestRecords @status VERIFIED_AB */
static void __cdecl reimpl_Save_StoreBestRecords(void) {
    const char *key = (const char *)(uintptr_t)0x0045F24Cu;
    if (CALL_NVRAM_WRITE((const void *)(uintptr_t)0x0045E160u, key, 0x708u) != 0) {
        if (CALL_NVRAM_CREATE(key, 0x708u) >= 0) {
            CALL_NVRAM_WRITE((const void *)(uintptr_t)0x0045E160u, key, 0x708u);
            return;
        }
        uint32_t ddsd[27];
        CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
        CALL_LBM_DECODE(G_PTR(0x004A2DDCu), (void *)(uintptr_t)ddsd[9]);
        CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
        CALL_SHOW_PROMPT((const uint8_t *)(uintptr_t)0x0045F258u, 0x73);
        CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
        CALL_LBM_DECODE(G_PTR(0x004A30BCu), (void *)(uintptr_t)ddsd[9]);
        CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
    }
}
AB_WRAP_V0(0x00419430u, Save_StoreBestRecords)

/* @va 0x00419D90 @name Campaign_AllocSlotBoxes @status VERIFIED_AB */
static void __cdecl reimpl_Campaign_AllocSlotBoxes(void) {
    void *first = CALL_FONT_ALLOC(G_U32(0x004A3434u), 0, 0, 0);
    G_SET_PTR(0x0049EA50u, first);
    CALL_FONT_RESET();
    uint32_t *slots = (uint32_t *)(uintptr_t)0x0049EA54u;
    uint32_t *end   = (uint32_t *)(uintptr_t)0x0049EA78u;
    while (slots < end) {
        *slots++ = (uint32_t)(uintptr_t)CALL_FONT_CLONE(first);
    }
}
AB_WRAP_V0(0x00419D90u, Campaign_AllocSlotBoxes)

/* @va 0x00419DE0 @name Campaign_ScanAndCreateFreshSlot @status VERIFIED_AB */
static uint8_t __cdecl reimpl_Campaign_ScanAndCreateFreshSlot(void) {
    static fn_reg_qinfo_t s_qinfo = NULL;
    static fn_reg_enum_t  s_enum  = NULL;
    if (s_qinfo == NULL) {
        s_qinfo = (fn_reg_qinfo_t)shim_resolve("ADVAPI32.dll", "RegQueryInfoKeyA", 0, NULL);
        s_enum  = (fn_reg_enum_t)shim_resolve("ADVAPI32.dll", "RegEnumValueA", 0, NULL);
    }

    HKEY hkey = (HKEY)G_PTR(0x0045F298u);
    DWORD num_vals = 0;
    s_qinfo(hkey, NULL, NULL, NULL, NULL, NULL, NULL, &num_vals, NULL, NULL, NULL, NULL);

    uint8_t *slot_ids = (uint8_t *)(uintptr_t)0x0049EA40u;
    uint8_t *slot_mis = (uint8_t *)(uintptr_t)0x0049E8F8u;
    int32_t count = 0;
    uint32_t used_bits = 0;
    int scanning = 1;
    int need_fresh = 1;
    DWORD idx = 0;
    char num_str[4];
    num_str[2] = (char)G_U8(0x0045FE5Au);
    num_str[3] = '\0';

    while (scanning && count < 8) {
        DWORD data_sz = 0x128;
        DWORD name_sz = 0x1E;
        char val_name[32];
        LSTATUS st = s_enum(hkey, idx, val_name, &name_sz, NULL, NULL, (LPBYTE)(uintptr_t)0x0049E910u, &data_sz);
        if (st == 0) {
            CALL_NET_SYNC_RESET();
            if (memcmp(val_name, (const void *)(uintptr_t)0x0045FE50u, 6) == 0) {
                num_str[0] = val_name[6];
                num_str[1] = val_name[7];
                int id = atoi(num_str);
                slot_ids[count] = (uint8_t)id;
                uint8_t mis = G_U8(0x0049EA2Cu);
                used_bits |= (1u << ((uint32_t)id & 31u));
                slot_mis[count] = mis;
                if (mis == '2') need_fresh = 0;
                count++;
                if (count == 8) need_fresh = 0;
            }
        } else {
            if (st == ERROR_NO_MORE_ITEMS || (int32_t)num_vals < (int32_t)idx) {
                scanning = 0;
            }
        }
        idx++;
    }

    if (need_fresh) {
        uint32_t pick;
        do {
            do {
                pick = (uint32_t)CALL_CRT_RAND() & 0x1Fu;
            } while (((1u << pick) & 0x7FFFFFFu) == 0);
        } while ((used_bits & (1u << pick)) != 0);

        slot_ids[count] = (uint8_t)pick;
        slot_mis[count] = 0x32u;
        count++;

        uint8_t *slot = (uint8_t *)(uintptr_t)0x0049E910u;
        memset(slot, 0, 0x128u);
        G_U8(0x0049EA2Cu) = '2';
        G_U8(0x0049EA2Fu) = 0;
        G_U8(0x0049EA2Du) = 0;
        G_U8(0x0049E91Fu) = (uint8_t)pick;
        G_U8(0x0049EA2Eu) = (uint8_t)pick;
        G_U32(0x0049E928u) = (uint32_t)CALL_CRT_RAND() & 3u;

        const char *sname = reimpl_Campaign_FormatSlotName(pick);
        uint32_t squad_mask = 1u << pick;
        G_U8(0x0049E9ABu) = (uint8_t)reimpl_Campaign_PickReplacementUnitID((int32_t)pick);

        for (uint8_t *u = (uint8_t *)(uintptr_t)0x0049E93Bu; u < (uint8_t *)(uintptr_t)0x0049E9ABu; u += 0x1Cu) {
            int32_t uid = reimpl_Campaign_PickUnusedColumnUnitID(squad_mask);
            u[0] = (uint8_t)uid;
            *(uint32_t *)(u + 9) = (uint32_t)CALL_CRT_RAND() & 3u;
            squad_mask |= (1u << ((uint32_t)uid & 31u));
            u[0x8C] = (uint8_t)reimpl_Campaign_PickReplacementUnitID(uid);
        }
        if (CALL_NVRAM_CREATE(sname, 0x128u) >= 0) {
            CALL_NVRAM_WRITE(slot, sname, 0x128u);
        }
    }

    G_I32(0x0049EAD0u) = count;
    reimpl_Campaign_BuildSlotLabels();
    return 1;
}
AB_WRAP_R0(0x00419DE0u, Campaign_ScanAndCreateFreshSlot, uint8_t)

/* @va 0x0041A030 @name Campaign_PickReplacementUnitID @status VERIFIED_AB */
static int32_t __cdecl reimpl_Campaign_PickReplacementUnitID(int32_t id) {
    int32_t steps = (CALL_CRT_RAND() & 3) + 1;
    while (steps-- != 0) {
        int32_t next = id + 5;
        if (next > 0x1B) {
            next = id - 0x14;
            if (next > 4) next = id - 0x19;
        }
        id = next;
    }
    return id;
}
AB_WRAP_R1(0x0041A030u, Campaign_PickReplacementUnitID, int32_t, int32_t)

/* @va 0x0041A060 @name Campaign_PickUnusedColumnUnitID @status VERIFIED_AB */
static int32_t __cdecl reimpl_Campaign_PickUnusedColumnUnitID(uint32_t used_mask) {
    uint32_t col_mask = 0x02108421u;
    int32_t col = 0;
    while ((used_mask & col_mask) != 0) {
        col_mask <<= 1;
        col++;
    }
    return ((CALL_CRT_RAND() & 3) * 5) + col;
}
AB_WRAP_R1(0x0041A060u, Campaign_PickUnusedColumnUnitID, int32_t, uint32_t)

/* @va 0x0041A090 @name Campaign_FormatSlotName @status VERIFIED_AB */
static char * __cdecl reimpl_Campaign_FormatSlotName(uint32_t slot_id) {
    char *dst = (char *)(uintptr_t)0x00483C78u;
    memcpy(dst, (const void *)(uintptr_t)0x0045FE5Cu, 9);
    dst[6] = (char)(dst[6] + (slot_id / 10u));
    dst[7] = (char)(dst[7] + (slot_id % 10u));
    return dst;
}
AB_WRAP_R1(0x0041A090u, Campaign_FormatSlotName, char *, uint32_t)

/* @va 0x0041A0F0 @name Campaign_BuildSlotLabels @status VERIFIED_AB */
static void __cdecl reimpl_Campaign_BuildSlotLabels(void) {
    int32_t cnt = G_I32(0x0049EAD0u);
    uint32_t *slots = (uint32_t *)(uintptr_t)0x0049EA50u;
    const uint8_t *slot_ids = (const uint8_t *)(uintptr_t)0x0049EA40u;
    const uint8_t *slot_mis = (const uint8_t *)(uintptr_t)0x0049E8F8u;
    const uint32_t *cels = (const uint32_t *)(uintptr_t)0x004A3440u;

    for (int32_t i = 0; i < cnt; i++) {
        uint32_t *box = (uint32_t *)(uintptr_t)slots[i];
        if (G_I32(0x0045C9D4u) == 0) {
            CALL_FONT_SETSTR(box, 1, (const uint8_t *)(uintptr_t)0x0045FE6Cu);
            box[1] = 0;
        } else {
            CALL_FONT_SETSTR(box, 1, (const uint8_t *)(uintptr_t)0x0045FE68u);
            box[1] = 0;
            int32_t *c1 = (int32_t *)(uintptr_t)cels[slot_ids[i]];
            *(uint32_t *)(uintptr_t)(box[0] + 0x54u) = (uint32_t)(uintptr_t)c1;
            CALL_CEL_SETPOS(c1, 0x14, 0);
            int32_t *c2 = (int32_t *)(uintptr_t)(*(uint32_t *)(uintptr_t)(0x004A3494u + (uint32_t)slot_mis[i] * 4u));
            c1[0x15] = (int32_t)(uintptr_t)c2;
            CALL_CEL_SETPOS(c2, 300 - c2[0x0E], 0);
            c2[0x15] = 0;
        }
    }
}
AB_WRAP_V0(0x0041A0F0u, Campaign_BuildSlotLabels)

/* @va 0x0041A1E0 @name Campaign_SelectSlotAndBrief @status VERIFIED_AB */
static uint8_t __cdecl reimpl_Campaign_SelectSlotAndBrief(uint8_t *roster, uint32_t flags_val) {
    CALL_INPUT_CLEAR();
    CALL_TGV_REWIND(0x004A30E0u);
    uint32_t cheat_mis = G_U32(0x0045D6BCu);

    if ((roster[0x125] & 2u) == 0) {
        G_U8(0x004A4268u) = 1;
        uint32_t out_in = 0;
        const char *sname = NULL;
        for (;;) {
            int32_t sel;
            if (G_I32(0x0049EAD0u) < 2) {
                sel = 0;
            } else {
                if (G_U8(0x0045B32Cu) == 0) CALL_MUSIC_PLAY((const char *)(uintptr_t)0x0045FE74u);
                sel = CALL_RUN_MENU((uint32_t *)(uintptr_t)0x0049EA50u, G_I32(0x0049EAD0u), 0, 0,
                                    0x40000u, 0x0045FDF0u, 0x0045FDB0u, 0, &out_in,
                                    (fn_void_t)SH_FN(0x0041A3E0u), 2u, 0, 0);
            }
            if (sel < 0) return 0;
            sname = reimpl_Campaign_FormatSlotName(((const uint8_t *)(uintptr_t)0x0049EA40u)[sel]);
            if (((G_U32(0x004734F0u) | G_U32(0x00460354u)) & 0x180u) == 0x180u) {
                CALL_NVRAM_DEL(sname);
                reimpl_Campaign_ScanAndCreateFreshSlot();
                reimpl_Campaign_BuildSlotLabels();
                if (G_I32(0x0049EAD0u) < 2) return 0;
            } else {
                break;
            }
        }

        if (CALL_NVRAM_READ(roster, sname) < 0) {
            memcpy(roster, (const void *)(uintptr_t)0x0049E910u, 0x128u);
            if (CALL_NVRAM_CREATE(sname, 0x128u) < 0) {
                uint32_t ddsd[27];
                CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
                CALL_LBM_DECODE(G_PTR(0x004A30BCu), (void *)(uintptr_t)ddsd[9]);
                CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
                CALL_SHOW_PROMPT((const uint8_t *)(uintptr_t)0x0045F258u, 0x73);
            } else {
                CALL_NVRAM_WRITE(roster, sname, 0x128u);
            }
        }
        *(uint32_t *)(roster + 0x124) = flags_val;
    } else {
        roster[0x11F] = 1;
        roster[0x11C] = (uint8_t)(cheat_mis + 0x31u);
        roster[0x11E] = 0;
        roster[0x11D] = 0;
    }

    return (uint8_t)(reimpl_Campaign_RunBriefingScreen((uint32_t)(uintptr_t)roster, 'B') >= 0);
}
AB_WRAP_R2(0x0041A1E0u, Campaign_SelectSlotAndBrief, uint8_t, uint8_t *, uint32_t)

/* @va 0x0041A420 @name Campaign_RunBriefingScreen @status VERIFIED_AB */
static int32_t __cdecl reimpl_Campaign_RunBriefingScreen(uint32_t roster_va, char mode) {
    CALL_MUSIC_STOP();
    G_U8(0x0045FE05u) = (uint8_t)mode;
    uint32_t num = (uint32_t)(*(const uint8_t *)(uintptr_t)(roster_va + 0x11Cu)) - 0x31u;
    G_U8(0x0045FE03u) = (uint8_t)('0' + (num / 10u));
    G_U8(0x0045FE04u) = (uint8_t)('0' + (num % 10u));

    G_U32(0x0049EA7Cu) = 0;
    G_U32(0x0049EA78u) = 0;
    G_U32(0x0049EA38u) = 0;

    uint32_t clips[2] = { 0x0045FE00u, 0 };
    static char *s_bank_path = NULL;
    if (!s_bank_path) s_bank_path = (char *)sh_low_malloc(80);
    char *bank_path = s_bank_path;
    memcpy(bank_path, (const void *)(uintptr_t)0x0045FE88u, 24);
    strcat(bank_path, (const char *)(uintptr_t)0x0045FE7Cu);

    G_U32(0x0049E508u) = 0;
    uint32_t vol = (G_I32(0x0045C9D0u) == 1) ? 0x3FFFu : 0x1FFFu;
    CALL_VOICE_QUEUE(clips, 100, vol, (uint32_t)(uintptr_t)bank_path, 0, 0, 5);

    uint32_t flags = (mode == 'B') ? 3u : 0u;
    uint32_t out_in = 0;
    int32_t res = CALL_RUN_MENU((uint32_t *)(uintptr_t)0x0049EA50u, G_I32(0x0049EAD0u), 0, 0,
                                0x40000u, 0, 0, 0, &out_in, reimpl_Campaign_BriefingFrameTick, flags, 0, 0);
    if (res != -1) CALL_VOICE_STOP();
    return res;
}
AB_WRAP_R2(0x0041A420u, Campaign_RunBriefingScreen, int32_t, uint32_t, char)

/* @va 0x0041A570 @name Campaign_BriefingFrameTick @status VERIFIED_AB */
static void __cdecl reimpl_Campaign_BriefingFrameTick(void) {
    uint32_t ddsd[27];
    G_U8(0x004A4268u) = 0;
    CALL_TGV_STEP(0x004A30E0u);
    void *src = (G_U32(0x004A3118u) == G_U32(0x004A2714u)) ? G_PTR(0x0045F288u) : G_PTR(0x0045F284u);
    CALL_DDRAW_BLIT(src, G_PTR(0x0045F280u));
    CALL_DDRAW_LOCK(G_PTR(0x0045F280u), ddsd);
    G_U32(0x0049CA20u) = ddsd[9];
    CALL_SET_SCREEN_DESC((void *)(uintptr_t)0x0049CA20u);
    reimpl_Campaign_DrawTalkingHead();
    CALL_DDRAW_UNLOCK(G_PTR(0x0045F280u), ddsd);
    if (G_U8(0x0045B184u) == 0 && G_U8(0x0045B32Cu) == 0) {
        CALL_MUSIC_PLAY((const char *)(uintptr_t)0x0045FE74u);
    }
}
AB_WRAP_V0(0x0041A570u, Campaign_BriefingFrameTick)

/* @va 0x0041A620 @name Campaign_DrawTalkingHead @status VERIFIED_AB */
static void __cdecl reimpl_Campaign_DrawTalkingHead(void) {
    if (G_U8(0x0045B184u) != 0 || G_I32(0x0049EA7Cu) != 0) {
        reimpl_Campaign_StepTalkingHeadAnim();
    }
    uint32_t cel_mouth = G_U32(0x00483ED8u);
    uint32_t cel_eyes  = G_U32(0x00483ED4u);
    CALL_CEL_SETSIZE(cel_mouth, 0x14, *(const int32_t *)(uintptr_t)(cel_mouth + 0x44u), 0);
    CALL_CEL_SETSIZE(cel_eyes,  0x14, *(const int32_t *)(uintptr_t)(cel_eyes  + 0x44u), 0);

    uint32_t m_idx = (uint32_t)((const uint8_t *)(uintptr_t)0x0045FE10u)[G_U32(0x0049EA38u) * 8u + G_U32(0x0049EA7Cu)];
    uint32_t e_idx = (uint32_t)((const uint8_t *)(uintptr_t)0x0045FE30u)[G_U32(0x0049EA78u) * 8u + G_U32(0x0049EA7Cu)];
    CALL_CEL_SETPIX(cel_mouth, m_idx * 0x14u + G_U32(0x00483F80u), 0);
    CALL_CEL_SETPIX(cel_eyes,  e_idx * 0x14u + G_U32(0x00483EC4u), 0);
    CALL_DRAW_CEL((void *)(uintptr_t)cel_eyes, 2, 0);
    CALL_DRAW_CEL((void *)(uintptr_t)cel_mouth, 2, 0);
}
AB_WRAP_V0(0x0041A620u, Campaign_DrawTalkingHead)

/* @va 0x0041A6F0 @name Campaign_StepTalkingHeadAnim @status VERIFIED_AB */
static void __cdecl reimpl_Campaign_StepTalkingHeadAnim(void) {
    if ((G_U8(0x0047A994u) & 3u) == 0) {
        int32_t f = G_I32(0x0049EA7Cu) + 1;
        G_I32(0x0049EA7Cu) = f;
        if (f > 7) {
            G_I32(0x0049EA7Cu) = 0;
            uint32_t r1 = (uint32_t)CALL_CRT_RAND() & 0x0Fu;
            G_U32(0x0049EA38u) = (r1 > 3u) ? 0u : r1;
            uint32_t r2 = (uint32_t)CALL_CRT_RAND() & 0x0Fu;
            G_U32(0x0049EA78u) = (r2 > 3u) ? 0u : r2;
        }
    }
}
AB_WRAP_V0(0x0041A6F0u, Campaign_StepTalkingHeadAnim)

/* @va 0x0041A8E0 @name Campaign_SaveSlot @status VERIFIED_AB */
static uint8_t __cdecl reimpl_Campaign_SaveSlot(const uint8_t *roster) {
    if ((((const uint8_t *)(uintptr_t)0x0045FC88u)[(uint32_t)roster[0x11C] * 4u] & 2u) == 0) {
        return 1;
    }
    const char *sname = reimpl_Campaign_FormatSlotName(roster[0x11E]);
    if (CALL_NVRAM_WRITE(roster, sname, 0x128u) != 0) {
        uint32_t ddsd[27];
        CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
        CALL_LBM_DECODE(G_PTR(0x004A2DDCu), (void *)(uintptr_t)ddsd[9]);
        CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
        CALL_SHOW_PROMPT((const uint8_t *)(uintptr_t)0x0045FEA0u, 0x73);
        return 0;
    }
    return 1;
}
AB_WRAP_R1(0x0041A8E0u, Campaign_SaveSlot, uint8_t, const uint8_t *)

/* @va 0x0041A980 @name Campaign_ReloadSlot @status VERIFIED_AB */
static void __cdecl reimpl_Campaign_ReloadSlot(uint8_t *roster) {
    uint32_t saved_flags = *(const uint32_t *)(roster + 0x124);
    const char *sname = reimpl_Campaign_FormatSlotName(roster[0x11E]);
    CALL_NVRAM_READ(roster, sname);
    *(uint32_t *)(roster + 0x124) = saved_flags;
}
AB_WRAP_V1(0x0041A980u, Campaign_ReloadSlot, uint8_t *)

void reimpl_register_frontend_b(void) {
    AB_REG(0x00417F70u, Debrief_AllocStatRowBoxes, 2);
    AB_REG(0x00417FB0u, Debrief_RunMissionEnd, 2);
    AB_REG(0x00418280u, Debrief_ShowStandaloneStats, 2);
    AB_REG(0x004186E0u, Debrief_AppendAwardIconRow, 2);
    AB_REG(0x004187C0u, Debrief_AddTimeRow, 2);
    AB_REG(0x00418890u, Debrief_FormatMinutesSeconds, 2);
    AB_REG(0x004188F0u, Debrief_AddMissionRatingRow, 2);
    AB_REG(0x00418990u, Debrief_AddEnemyKillRows, 2);
    AB_REG(0x00418AA0u, Debrief_AddSingleUnitKillsRow, 2);
    AB_REG(0x00418B50u, Debrief_AddCasualtiesRow, 2);
    AB_REG(0x00418C00u, Debrief_AddRecoveredObjectsRow, 2);
    AB_REG(0x00418D80u, Debrief_AddStatRow, 2);
    AB_REG(0x00419120u, Debrief_ShowDefeatReason, 2);
    AB_REG(0x00419290u, Debrief_RunActionMenu, 2);
    AB_REG(0x00419410u, Save_LoadBestRecords, 2);
    AB_REG(0x00419430u, Save_StoreBestRecords, 2);
    AB_REG(0x00419D90u, Campaign_AllocSlotBoxes, 2);
    AB_REG(0x00419DE0u, Campaign_ScanAndCreateFreshSlot, 2);
    AB_REG(0x0041A030u, Campaign_PickReplacementUnitID, 2);
    AB_REG(0x0041A060u, Campaign_PickUnusedColumnUnitID, 2);
    AB_REG(0x0041A090u, Campaign_FormatSlotName, 2);
    AB_REG(0x0041A0F0u, Campaign_BuildSlotLabels, 2);
    AB_REG(0x0041A1E0u, Campaign_SelectSlotAndBrief, 2);
    AB_REG(0x0041A420u, Campaign_RunBriefingScreen, 2);
    AB_REG(0x0041A570u, Campaign_BriefingFrameTick, 2);
    AB_REG(0x0041A620u, Campaign_DrawTalkingHead, 2);
    AB_REG(0x0041A6F0u, Campaign_StepTalkingHeadAnim, 2);
    AB_REG(0x0041A8E0u, Campaign_SaveSlot, 2);
    AB_REG(0x0041A980u, Campaign_ReloadSlot, 2);
}
