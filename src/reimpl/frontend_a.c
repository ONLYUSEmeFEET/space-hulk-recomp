/*
 * frontend_a.c - Phase 2 Batch 11A: Frontend subsystem part A (21/50 functions).
 *
 * Covers Menus, Hall, MainGame, Game_InitSubsystems, Mission Select, Briefing,
 * and Credits. All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"
#include "host/host_config.h"
#include "host/oracle.h"
#include "host/shims.h"
#ifdef SH_ENHANCED
#include "enh/enh_config.h"
#include "enh/enh_extras.h"
#endif

#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void     (__stdcall *fn_sleep_t)(DWORD ms);
typedef void     (__cdecl *fn_void_t)(void);
typedef int32_t  (__cdecl *fn_r_i32_t)(void);
typedef uint32_t (__cdecl *fn_r_u32_t)(void);
typedef uint8_t  (__cdecl *fn_r_u8_t)(void);
typedef void     (__cdecl *fn_u32_t)(uint32_t a);
typedef void     (__cdecl *fn_ptr_t)(void *p);
typedef void     (__cdecl *fn_ptr_u32_t)(void *p, uint32_t v);
typedef void     (__cdecl *fn_ptr_ptr_t)(void *a, void *b);
typedef void     (__cdecl *fn_i32_i32_t)(int32_t a, int32_t b);
typedef void     (__cdecl *fn_u32_u32_t)(uint32_t a, uint32_t b);
typedef int32_t  (__cdecl *fn_u32_r_i32_t)(uint32_t a);
typedef uint32_t (__cdecl *fn_u32_r_u32_t)(uint32_t a);
typedef void     (__cdecl *fn_str_t)(const char *s);
typedef void    *(__cdecl *fn_str_r_ptr_t)(const char *s);
typedef uint32_t (__cdecl *fn_str_r_u32_t)(const char *s);
typedef int32_t  (__cdecl *fn_draw_cel_t)(void *cel, int32_t mode, uint32_t flags);
typedef void     (__cdecl *fn_set_screen_t)(void *desc);
typedef void     (__cdecl *fn_item_pal_t)(uint32_t *item, uint32_t pal);
typedef void     (__cdecl *fn_cel_pal_t)(uint32_t cel_va, uint32_t pal);
typedef void     (__cdecl *fn_item_pos_t)(uint32_t *item, int32_t x, int32_t y);
typedef void     (__cdecl *fn_item_sz_t)(uint32_t *item, int32_t *w, int32_t *h);
typedef void     (__cdecl *fn_item_getpal_t)(uint32_t *item, uint32_t *out_pal);
typedef int32_t  (__cdecl *fn_sfx_play_t)(int32_t id, int32_t prio, int32_t x, int32_t y, int32_t vol, int32_t group_id);
typedef void    *(__cdecl *fn_font_alloc_t)(uint32_t a, uint32_t b, uint32_t c, uint32_t d);
typedef void     (__cdecl *fn_font_setstr_t)(uint32_t *item, int8_t flag, const uint8_t *str);
typedef void    *(__cdecl *fn_mem_alloc_t)(size_t sz, uint32_t flags);
typedef int32_t  (__cdecl *fn_load_ccb_t)(const char *name, uint32_t out_va, uint32_t unused, uint32_t flags);
typedef uint8_t  (__cdecl *fn_net_lobby_t)(uint32_t mission, void *host_flag, int8_t flag, int32_t term);
typedef void     (__cdecl *fn_camp_update_t)(void *roster, uint32_t a2, uint8_t a3);
typedef int32_t  (__cdecl *fn_camp_brief_t)(uint32_t roster_va, char mode);
typedef uint8_t  (__cdecl *fn_camp_sel_t)(void *roster, uint32_t a2);
typedef uint8_t  (__cdecl *fn_tgv_play_t)(const char *name, int8_t fade);
typedef uint8_t  (__cdecl *fn_tgv_load_t)(const char *name, uint32_t *out_buf);
typedef uint32_t (__cdecl *fn_input_poll_t)(uint32_t prev, uint8_t flag);
typedef void     (__cdecl *fn_sfx_init_t)(int32_t a, void *tbl, int32_t cnt, const char *path, int32_t vol);
typedef uint8_t  (__cdecl *fn_voice_init_t)(uint32_t a, uint32_t b, int32_t lang, uint32_t vol);
typedef void     (__cdecl *fn_cel_setpos_t)(void *cel, int32_t x, int32_t y);
typedef void     (__cdecl *fn_cel_shade8_t)(void *cel, int32_t lvl);
typedef void     (__cdecl *fn_cel_patch_t)(uint32_t cel_va, int32_t idx, uint8_t val);
typedef uint32_t (__stdcall *fn_dd_create_pal_t)(void *dd, uint32_t flags, void *entries, void *out_pal, void *outer);

#define CALL_DDRAW_FLIP       ((fn_void_t)SH_FN(0x00404300u))
#define CALL_DDRAW_FILL       ((fn_ptr_u32_t)SH_FN(0x00404330u))
#define CALL_DDRAW_BLIT       ((fn_ptr_ptr_t)SH_FN(0x00404500u))
#define CALL_DDRAW_LOCK       ((fn_ptr_ptr_t)SH_FN(0x00404540u))
#define CALL_DDRAW_UNLOCK     ((fn_ptr_ptr_t)SH_FN(0x004045C0u))
#define CALL_DDRAW_PRESENT    ((fn_ptr_t)SH_FN(0x00404610u))
#define CALL_DDRAW_COPY_PRIM  ((fn_ptr_t)SH_FN(0x00404700u))
#define CALL_CURSOR_HIDE      ((fn_void_t)SH_FN(0x00404BA0u))
#define CALL_TACT_INIT        ((fn_void_t)SH_FN(0x00402470u))
#define CALL_NET_INIT         ((fn_void_t)SH_FN(0x00406C20u))
#define CALL_NET_LOBBY        ((fn_net_lobby_t)SH_FN(0x00406DD0u))
#define CALL_NET_SCAN_SESS    ((fn_void_t)SH_FN(0x00407510u))
#define CALL_NET_LEAVE        ((fn_void_t)SH_FN(0x00407560u))
#define CALL_VOICE_DRV_STOP   ((fn_void_t)SH_FN(0x00407FE0u))
#define CALL_TGV_PRELOAD      ((fn_str_t)SH_FN(0x00408A60u))
#define CALL_TGV_PLAY_PRE     ((fn_r_u8_t)SH_FN(0x00408B50u))
#define CALL_TGV_GET_STATE    ((fn_r_u8_t)SH_FN(0x00408B60u))
#define CALL_TGV_PLAY_NAMED   ((fn_tgv_play_t)SH_FN(0x00408B70u))
#define CALL_FONT_SETPAL      ((fn_item_pal_t)SH_FN(0x00408D50u))
#define CALL_FONT_SETPAL_ALT  ((fn_item_pal_t)SH_FN(0x00408D70u))
#define CALL_CEL_SETPAL       ((fn_cel_pal_t)SH_FN(0x00408D90u))
#define CALL_FONT_SETPOS      ((fn_item_pos_t)SH_FN(0x00408DA0u))
#define CALL_FONT_GETSIZE     ((fn_item_sz_t)SH_FN(0x00408DE0u))
#define CALL_FONT_GETPAL      ((fn_item_getpal_t)SH_FN(0x00408E20u))
#define CALL_DDRAW_SYNC       ((fn_u32_t)SH_FN(0x00408E50u))
#define CALL_MUSIC_INIT       ((fn_u32_t)SH_FN(0x00408F60u))
#define CALL_MUSIC_PLAY       ((fn_str_t)SH_FN(0x00409360u))
#define CALL_MUSIC_STOP       ((fn_void_t)SH_FN(0x004093A0u))
#define CALL_FONT_ALLOC       ((fn_font_alloc_t)SH_FN(0x004093F0u))
#define CALL_FONT_RESET       ((fn_void_t)SH_FN(0x004094E0u))
#define CALL_FONT_SETSTR      ((fn_font_setstr_t)SH_FN(0x004094F0u))
#define CALL_SFX_INIT         ((fn_sfx_init_t)SH_FN(0x0040A3D0u))
#define CALL_SFX_PLAY         ((fn_sfx_play_t)SH_FN(0x0040AA50u))
#define CALL_INPUT_INIT       ((fn_r_i32_t)SH_FN(0x0040BF90u))
#define CALL_SHUTDOWN_ALL     ((fn_void_t)SH_FN(0x0040F140u))
#define CALL_FONT_INIT_POOL   ((fn_void_t)SH_FN(0x0040F640u))
#define CALL_CHEAT_NEXT       ((fn_u32_r_u32_t)SH_FN(0x0040FD40u))
#define CALL_LIST_NET_SESS    ((fn_i32_i32_t)SH_FN(0x00413A90u))
#define CALL_END_MISSION      ((fn_void_t)SH_FN(0x00415370u))
#define CALL_BRIEF_STOP       ((fn_void_t)SH_FN(0x00416AC0u))
#define CALL_LOAD_CCB         ((fn_load_ccb_t)SH_FN(0x00416D70u))
#define CALL_LOAD_MISSIONS    ((fn_void_t)SH_FN(0x004170C0u))
#define CALL_TGV_LOAD         ((fn_tgv_load_t)SH_FN(0x00417300u))
#define CALL_TGV_STEP         ((fn_u32_r_u32_t)SH_FN(0x00417450u))
#define CALL_TGV_REWIND       ((fn_u32_t)SH_FN(0x00417490u))
#define CALL_PAL_FADE         ((fn_i32_i32_t)SH_FN(0x004174B0u))
#define CALL_DEBRIEF_ALLOC    ((fn_void_t)SH_FN(0x00417F70u))
#define CALL_DEBRIEF_RUN      ((fn_u32_r_i32_t)SH_FN(0x00417FB0u))
#define CALL_CREDITS_PUMP     ((fn_void_t)SH_FN(0x00419880u))
#define CALL_NET_SYNC_RESET   ((fn_void_t)SH_FN(0x00419D80u))
#define CALL_CAMP_ALLOC       ((fn_void_t)SH_FN(0x00419D90u))
#define CALL_CAMP_SCAN        ((fn_void_t)SH_FN(0x00419DE0u))
#define CALL_CAMP_SELECT      ((fn_camp_sel_t)SH_FN(0x0041A1E0u))
#define CALL_CAMP_BRIEF       ((fn_camp_brief_t)SH_FN(0x0041A420u))
#define CALL_CAMP_UPDATE      ((fn_camp_update_t)SH_FN(0x0041A750u))
#define CALL_CAMP_RELOAD      ((fn_ptr_t)SH_FN(0x0041A980u))
#define CALL_CAMP_PREPARE     ((fn_u32_t)SH_FN(0x0041A9C0u))
#define CALL_VOICE_INIT       ((fn_voice_init_t)SH_FN(0x0041AAA0u))
#define CALL_VOICE_STOP       ((fn_void_t)SH_FN(0x0041AB20u))
#define CALL_CA_INIT          ((fn_void_t)SH_FN(0x0041E9D0u))
#define CALL_ALLOC_BUFFERS    ((fn_r_u8_t)SH_FN(0x0041BE90u))
#define CALL_SPRITES_INIT     ((fn_void_t)SH_FN(0x0041EFA0u))
#define CALL_INPUT_SETMODE    ((fn_u32_u32_t)SH_FN(0x00426FE0u))
#define CALL_INPUT_POLL       ((fn_input_poll_t)SH_FN(0x00427010u))
#define CALL_INPUT_FLUSH      ((fn_void_t)SH_FN(0x00427090u))
#define CALL_INPUT_CLEAR      ((fn_void_t)SH_FN(0x004270A0u))
#define CALL_SPRITES_LOAD     ((fn_r_i32_t)SH_FN(0x004270D0u))
#define CALL_HAL_INIT_VP      ((fn_r_i32_t)SH_FN(0x00428ED0u))
#define CALL_WALL_LOAD_PAL    ((fn_str_r_u32_t)SH_FN(0x00429090u))
#define CALL_HAL_INIT_DDRAW   ((fn_r_i32_t)SH_FN(0x00429720u))
#define CALL_HAL_INIT_DSOUND  ((fn_u32_r_i32_t)SH_FN(0x004298B0u))
#define CALL_MEM_RESET_POOL   ((fn_u32_t)SH_FN(0x004299D0u))
#define CALL_MEM_ALLOC        ((fn_mem_alloc_t)SH_FN(0x004299E0u))
#define CALL_MEM_FREE         ((fn_ptr_t)SH_FN(0x00429B00u))
#define CALL_NET_CONNECT      ((fn_ptr_t)SH_FN(0x00431170u))
#define CALL_NET_SHUTDOWN     ((fn_void_t)SH_FN(0x00432350u))
#define CALL_TIMER_WAIT       ((fn_u32_u32_t)SH_FN(0x00432850u))
#define CALL_GET_SEED         ((fn_r_u32_t)SH_FN(0x00432880u))
#define CALL_MEM_FREE_NZ      ((fn_ptr_t)SH_FN(0x00432890u))
#define CALL_LBM_LOAD         ((fn_str_r_ptr_t)SH_FN(0x004328B0u))
#define CALL_LBM_DECODE       ((fn_ptr_ptr_t)SH_FN(0x00432960u))
#define CALL_HALL_PAL_ON      ((fn_void_t)SH_FN(0x00432D70u))
#define CALL_HALL_PAL_OFF     ((fn_void_t)SH_FN(0x00432D80u))
#define CALL_DRAW_CEL         ((fn_draw_cel_t)SH_FN(0x004338E0u))
#define CALL_CEL_SHADE8       ((fn_cel_shade8_t)SH_FN(0x004339C0u))
#define CALL_CEL_SETPOS       ((fn_cel_setpos_t)SH_FN(0x00433A60u))
#define CALL_CEL_PATCH        ((fn_cel_patch_t)SH_FN(0x00433BE0u))
#define CALL_PAL_CLEAR        ((fn_void_t)SH_FN(0x00433E00u))
#define CALL_SCANNER_INIT     ((fn_void_t)SH_FN(0x00434790u))
#define CALL_SCANNER_RESET_BR ((fn_void_t)SH_FN(0x004382B0u))
#define CALL_SET_SCREEN_DESC  ((fn_set_screen_t)SH_FN(0x00438540u))
#define CALL_RASTER_INIT_WALL ((fn_void_t)SH_FN(0x004396D8u))
#define CALL_CRT_SRAND        ((fn_u32_t)SH_FN(0x00447FD0u))

static void fe_sleep(DWORD ms) {
    static fn_sleep_t s_sleep = NULL;
    if (s_sleep == NULL) {
        s_sleep = (fn_sleep_t)shim_resolve("KERNEL32.dll", "Sleep", 0, NULL);
    }
    s_sleep(ms);
}

static void     __cdecl reimpl_Frontend_DrawMenuItemShadowed(uint32_t *item);
static void     __cdecl reimpl_Frontend_FadeOutScreen(void *surf);
static uint8_t  __cdecl reimpl_Frontend_EnterHall(void);
static uint32_t __cdecl reimpl_Frontend_HallLoop(void);
static uint8_t  __cdecl reimpl_Frontend_DispatchHallSelection(void);
static uint32_t __cdecl reimpl_Frontend_RunMissionSelectMenu(uint8_t *roster);
static void     __cdecl reimpl_Frontend_InitMissionSquadRoster(uint8_t *roster);
static void     __cdecl reimpl_Frontend_BuildMenuPage(uint32_t page);
static void     __cdecl reimpl_Frontend_PopulateMissionRange(int32_t start, int32_t count);
static void     __cdecl reimpl_Frontend_SetMenuSlotLabel(uint32_t *item, const uint8_t *str, int32_t cel_idx);
static void     __cdecl reimpl_Frontend_StoryDatabaseStub(void);
static int32_t  __cdecl reimpl_Frontend_RunBriefingScreen(int8_t is_net);
static void     __cdecl reimpl_Frontend_AssignRosterSquadNames(uint8_t *squad, uint8_t base_id);
static void     __cdecl reimpl_Frontend_PlayCreditsSlideshow(void);
static void     __cdecl reimpl_Frontend_ShowCreditsSlide(uint32_t unused, uint32_t *cel);
static void     __cdecl reimpl_Frontend_CreditsWaitTicks(int32_t ticks);

/* @va 0x00408020 @name Frontend_RunMenu @status VERIFIED_AB */
static int32_t __cdecl reimpl_Frontend_RunMenu(
    uint32_t *items, int32_t count, int32_t x_fixed, int32_t y_fixed,
    uint32_t spacing, uint32_t pal_norm, uint32_t pal_sel, int32_t timeout,
    uint32_t *out_input, fn_void_t tick_cb, uint32_t flags, int8_t single_sel_mode,
    int32_t init_sel)
{
    G_U8(0x004A4268u) = 1;
    G_U8(0x0047AF70u) = (uint8_t)single_sel_mode;
    G_U8(0x004A4269u) = (uint8_t)flags;

    int fading = 0;
    int32_t min_sel = 0;
    int32_t fade_lvl = 0x20;
    if (init_sel >= count) init_sel = 0;
    uint32_t has_title = flags & 8u;
    if (has_title != 0) {
        min_sel = 1;
        if (init_sel == 0) init_sel = 1;
    }
    G_I32(0x0049E7D8u) = init_sel;
    G_I32(0x0049E900u) = init_sel;

    if (pal_norm != 0) {
        for (int32_t i = min_sel; i < count; i++) {
            uint32_t *it = (uint32_t *)(uintptr_t)items[i];
            uint32_t cel = it[1] ? it[1] : it[0];
            uint32_t pal = (G_I32(0x0049E7D8u) == i && pal_sel != 0) ? pal_sel : pal_norm;
            CALL_FONT_SETPAL(it, pal);
            if ((flags & 0x10u) == 0) {
                for (uint32_t n = *(const uint32_t *)(uintptr_t)(cel + 0x54u); n != 0;
                     n = *(const uint32_t *)(uintptr_t)(n + 0x54u)) {
                    CALL_CEL_SETPAL(n, pal);
                }
            }
        }
    }

    if (spacing == 0) {
        spacing = (uint32_t)((count * -0x14 + 0xBE) / (count + 1)) << 16;
    }
    if (y_fixed == 0) {
        int32_t h = (single_sel_mode != 0) ? 0xC0 : 0xF0;
        y_fixed = ((int32_t)(spacing & 0xFFFF0001u) >> 1) +
                  ((-0x14 - ((int32_t)spacing >> 16)) * count + h) * 0x8000;
    }

    int32_t screen_w = (single_sel_mode != 0) ? 0xC0 : 0x140;
    int32_t cur_y = y_fixed;
    for (int32_t i = 0; i < count; i++) {
        uint32_t *it = (uint32_t *)(uintptr_t)items[i];
        uint32_t cel = it[1] ? it[1] : it[0];
        uint32_t next_cel = *(const uint32_t *)(uintptr_t)(cel + 0x54u);
        int32_t cur_x = x_fixed;
        if (x_fixed == 0 || (i == 0 && has_title != 0)) {
            int32_t w = 0, h = 0;
            CALL_FONT_GETSIZE(it, &w, &h);
            cur_x = (screen_w - w) * 0x8000;
        }
        CALL_FONT_SETPOS(it, cur_x, cur_y);
        for (uint32_t n = next_cel; n != 0; n = *(const uint32_t *)(uintptr_t)(n + 0x54u)) {
            *(int32_t *)(uintptr_t)(n + 4u) = cur_y;
        }
        cur_y += (int32_t)spacing + 0x140000;
    }

    int running = 1;
    uint32_t ddsd[27];
    do {
        if (fading) {
            if ((flags & 0x20u) == 0) {
                fade_lvl -= 4;
                if (fade_lvl < 0) fade_lvl = 0;
                CALL_PAL_FADE(G_I32(0x004A2DE4u), fade_lvl);
                if (fade_lvl == 0) {
                    CALL_DDRAW_FILL(G_PTR(0x0045F280u), 0);
                    CALL_DDRAW_FLIP();
                    running = 0;
                }
            } else {
                int32_t v1 = G_I32(0x00483F0Cu) - 2;
                if (v1 < 0) v1 = 0;
                G_I32(0x00483F0Cu) = v1;
                int32_t v2 = G_I32(0x00483E9Cu) - 2;
                if (v2 < 0) v2 = 0;
                G_I32(0x00483E9Cu) = v2;
                if (v1 == 0 && v2 == 0) running = 0;
            }
        } else {
            CALL_PAL_FADE(G_I32(0x004A2DE4u), 0x1F);
            if ((G_U32(0x004734B8u) & 0x20u) != 0) {
                CALL_INPUT_FLUSH();
                if (G_U8(0x004A4268u) != 0 && pal_sel != 0 &&
                    ((G_U32(0x004734F0u) | G_U32(0x00460354u)) & 0x180u) == 0) {
                    if (G_I32(0x0049E7D8u) > min_sel) G_I32(0x0049E7D8u) -= 1;
                    CALL_SFX_PLAY(0x22, 100, 0, 0, 0x6000, 0);
                }
            }
            if ((G_U32(0x004734B8u) & 0x40u) != 0) {
                CALL_INPUT_FLUSH();
                if (G_U8(0x004A4268u) != 0 && pal_sel != 0 &&
                    ((G_U32(0x004734F0u) | G_U32(0x00460354u)) & 0x180u) == 0) {
                    if (G_I32(0x0049E7D8u) < count - 1) G_I32(0x0049E7D8u) += 1;
                    CALL_SFX_PLAY(0x22, 100, 0, 0, 0x6000, 0);
                }
            }

            if (G_I32(0x0049E7D8u) != G_I32(0x0049E900u)) {
                int32_t old_s = G_I32(0x0049E900u);
                int32_t new_s = G_I32(0x0049E7D8u);
                uint32_t *it_old = (uint32_t *)(uintptr_t)items[old_s];
                CALL_FONT_SETPAL(it_old, pal_norm);
                if ((flags & 0x10u) == 0) {
                    uint32_t c = it_old[1] ? it_old[1] : it_old[0];
                    for (uint32_t n = *(const uint32_t *)(uintptr_t)(c + 0x54u); n != 0;
                         n = *(const uint32_t *)(uintptr_t)(n + 0x54u)) {
                        CALL_CEL_SETPAL(n, pal_norm);
                    }
                }
                uint32_t *it_new = (uint32_t *)(uintptr_t)items[new_s];
                CALL_FONT_SETPAL(it_new, pal_sel);
                if ((flags & 0x10u) == 0) {
                    uint32_t c = it_new[1] ? it_new[1] : it_new[0];
                    for (uint32_t n = *(const uint32_t *)(uintptr_t)(c + 0x54u); n != 0;
                         n = *(const uint32_t *)(uintptr_t)(n + 0x54u)) {
                        CALL_CEL_SETPAL(n, pal_sel);
                    }
                }
                G_I32(0x0049E900u) = new_s;
            }

            if ((G_U32(0x004734B8u) & 0x407u) != 0) {
                if ((G_U8(0x004A4269u) & 1u) == 0) running = 0;
                else fading = 1;
                CALL_SFX_PLAY(0x22, 100, 0, 0, 0x6000, 0);
                if (out_input != NULL) *out_input = G_U32(0x004734B8u);
                CALL_INPUT_FLUSH();
            }
            if ((G_U32(0x004734B8u) & 0x200u) != 0) {
                CALL_SFX_PLAY(0x22, 100, 0, 0, 0x6000, 0);
                if (out_input != NULL) *out_input = G_U32(0x004734B8u);
                CALL_INPUT_FLUSH();
                if ((G_U8(0x004A4269u) & 2u) == 0) running = 0;
                else fading = 1;
                G_I32(0x0049E7D8u) = -2;
            }
            if (timeout != 0) {
                timeout--;
                if (timeout == 0) {
                    if ((G_U8(0x004A4269u) & 4u) == 0) running = 0;
                    else fading = 1;
                    G_I32(0x0049E7D8u) = -1;
                }
            }
        }

        if (tick_cb == NULL) {
            CALL_DDRAW_BLIT(G_PTR(0x0045F288u), G_PTR(0x0045F280u));
        } else if (G_I32(0x0049E7D8u) < 0) {
            tick_cb();
        } else {
            tick_cb();
            if (G_I32(0x0049E7D8u) < 0) running = 0;
        }

        if (G_U8(0x004A4268u) != 0) {
            CALL_DDRAW_LOCK(G_PTR(0x0045F280u), ddsd);
            G_U32(0x0049CA20u) = ddsd[9];
            CALL_SET_SCREEN_DESC((void *)(uintptr_t)0x0049CA20u);

            if (single_sel_mode == 0) {
                int32_t dy = y_fixed;
                for (int32_t i = 0; i < count; i++) {
                    uint32_t *it = (uint32_t *)(uintptr_t)items[i];
                    uint32_t c = it[1] ? it[1] : it[0];
                    uint32_t n = *(const uint32_t *)(uintptr_t)(c + 0x54u);
                    while (n != 0 && pal_sel != 0) {
                        if ((flags & 0x10u) == 0) {
                            CALL_CEL_SETPAL(n, (G_I32(0x0049E7D8u) == i) ? pal_sel : pal_norm);
                        }
                        *(int32_t *)(uintptr_t)(n + 4u) = dy;
                        n = *(const uint32_t *)(uintptr_t)(n + 0x54u);
                    }
                    dy += (int32_t)spacing + 0x140000;
                    reimpl_Frontend_DrawMenuItemShadowed(it);
                }
            } else if (G_I32(0x0049E7D8u) >= 0) {
                uint32_t *it = (uint32_t *)(uintptr_t)items[G_I32(0x0049E7D8u)];
                int32_t *cel = (int32_t *)(uintptr_t)(it[1] ? it[1] : it[0]);
                cel[0] += 0x400000;
                cel[1] += 0x180000;
                reimpl_Frontend_DrawMenuItemShadowed(it);
                cel[0] -= 0x400000;
                cel[1] -= 0x180000;
            }
            CALL_DDRAW_UNLOCK(G_PTR(0x0045F280u), ddsd);
        }

        CALL_DDRAW_PRESENT(G_PTR(0x0045F280u));
        CALL_DDRAW_SYNC(4);
        G_U32(0x0047A994u) += 1u;
    } while (running);

    G_U8(0x0045D4A4u) = 1;
    return G_I32(0x0049E7D8u);
}
static AbSlot *s_ab_Frontend_RunMenu;
static int32_t __cdecl ab_Frontend_RunMenu(
    uint32_t *a1, int32_t a2, int32_t a3, int32_t a4, uint32_t a5, uint32_t a6,
    uint32_t a7, int32_t a8, uint32_t *a9, fn_void_t a10, uint32_t a11, int8_t a12, int32_t a13)
{
    int full = 0;
    if (!ab_enter(s_ab_Frontend_RunMenu, &full))
        return reimpl_Frontend_RunMenu(a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13);
    return reimpl_Frontend_RunMenu(a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13);
}

/* @va 0x004087D0 @name Frontend_DrawMenuItemShadowed @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_DrawMenuItemShadowed(uint32_t *item) {
    uint32_t *cel = (uint32_t *)(uintptr_t)item[1];
    if (cel == NULL) {
        uint32_t saved_pal = 0;
        cel = (uint32_t *)(uintptr_t)item[0];
        CALL_FONT_GETPAL(item, &saved_pal);
        CALL_FONT_SETPAL(item, 0x0045B1F0u);
        cel[0] -= 0x10000u;
        cel[1] += 0x10000u;
        CALL_DRAW_CEL(cel, 2, 0);
        cel[0] += 0x10000u;
        cel[1] -= 0x10000u;
        CALL_FONT_SETPAL(item, saved_pal);
        CALL_DRAW_CEL(cel, 2, 0);
        cel = (uint32_t *)(uintptr_t)cel[0x15];
        if (cel == NULL) return;
    }
    do {
        uint32_t saved_pal = cel[8];
        cel[8] = 0x0045B1F0u;
        cel[0] -= 0x10000u;
        cel[1] += 0x10000u;
        CALL_DRAW_CEL(cel, 2, 0);
        cel[8] = saved_pal;
        cel[0] += 0x10000u;
        cel[1] -= 0x10000u;
        CALL_DRAW_CEL(cel, 2, 0);
        cel = (uint32_t *)(uintptr_t)cel[0x15];
    } while (cel != NULL);
}
AB_WRAP_V1(0x004087D0u, Frontend_DrawMenuItemShadowed, uint32_t *)

/* @va 0x004088A0 @name Frontend_ShowPromptAndWait @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_ShowPromptAndWait(const uint8_t *msg, int32_t cel_idx) {
    uint32_t ddsd[27];
    uint32_t *item = NULL;
    int32_t w = 0, h = 0;

    CALL_DDRAW_BLIT(G_PTR(0x0045F288u), G_PTR(0x0045F284u));
    if (G_I32(0x0045C9D4u) == 0) {
        CALL_FONT_RESET();
        uint32_t *box = (uint32_t *)G_PTR(0x0049EC38u);
        CALL_FONT_SETSTR(box, 1, msg);
        box[1] = 0;
        item = box;
    } else if (G_I32(0x0045C9D4u) == 1) {
        uint32_t *box = (uint32_t *)G_PTR(0x0049ECE0u);
        uint32_t cel = ((const uint32_t *)(uintptr_t)0x004A3440u)[cel_idx];
        box[1] = cel;
        *(uint32_t *)(uintptr_t)(cel + 0x54u) = 0;
        item = box;
    }

    CALL_DDRAW_LOCK(G_PTR(0x0045F284u), ddsd);
    G_U32(0x0049CA20u) = ddsd[9];
    CALL_SET_SCREEN_DESC((void *)(uintptr_t)0x0049CA20u);
    CALL_FONT_SETPAL_ALT(item, 0x0045FDA0u);
    CALL_FONT_GETSIZE(item, &w, &h);
    CALL_FONT_SETPOS(item, (0x140 - w) * 0x8000, 0x00B40000);
    void *cel = (void *)(uintptr_t)(item[1] ? item[1] : item[0]);
    CALL_DRAW_CEL(cel, 2, 0);
    CALL_DDRAW_UNLOCK(G_PTR(0x0045F284u), ddsd);

    do {
        CALL_DDRAW_PRESENT(G_PTR(0x0045F284u));
        CALL_DDRAW_SYNC(2);
    } while (G_U32(0x004734B8u) == 0);
    CALL_INPUT_CLEAR();
}
AB_WRAP_V2(0x004088A0u, Frontend_ShowPromptAndWait, const uint8_t *, int32_t)

/* @va 0x00408CB0 @name Frontend_FadeOutScreen @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_FadeOutScreen(void *surf) {
    if (surf == G_PTR(0x0045F27Cu)) {
        CALL_DDRAW_COPY_PRIM(G_PTR(0x0045F288u));
        surf = G_PTR(0x0045F288u);
    }
    for (int32_t lvl = 0x1E; lvl >= 0; lvl -= 2) {
        CALL_PAL_FADE(0, lvl);
        CALL_DDRAW_PRESENT(surf);
        CALL_DDRAW_SYNC(1);
    }
    CALL_DDRAW_FLIP();
}
AB_WRAP_V1(0x00408CB0u, Frontend_FadeOutScreen, void *)

/* @va 0x0040EC50 @name Frontend_EnterHall @status VERIFIED_AB */
static uint8_t __cdecl reimpl_Frontend_EnterHall(void) {
    CALL_INPUT_SETMODE(0x7FFu, 0x004A2E50u);
    CALL_CURSOR_HIDE();
    CALL_PAL_CLEAR();
    G_U8(0x0045D4A4u) = 1;

    if (CALL_WALL_LOAD_PAL((const char *)(uintptr_t)0x0045CD1Cu) == 0) {
        return 0;
    }

    void *dd = G_PTR(0x0045F28Cu);
    void **vtbl = *(void ***)dd;
    fn_dd_create_pal_t create_pal = (fn_dd_create_pal_t)vtbl[5];
    create_pal(dd, 0x44u, (void *)(uintptr_t)0x0049BCB0u, (void *)(uintptr_t)0x0045C9CCu, NULL);
    if (G_U32(0x0045C9CCu) == 0) return 0;

    CALL_MEM_RESET_POOL(0x80000000u);
    if (G_U8(0x004A3088u) != 0) {
        CALL_NET_SHUTDOWN();
    }
    G_U32(0x0045B8E0u) = G_U32(0x0045B8E4u);
    CALL_INPUT_CLEAR();
    return 1;
}
AB_WRAP_R0(0x0040EC50u, Frontend_EnterHall, uint8_t)

/* @va 0x0040ECE0 @name MainGame @status VERIFIED_AB */
static uint32_t __cdecl reimpl_MainGame(void) {
    MSG msg;
    uint32_t ddsd[27];

    reimpl_Frontend_FadeOutScreen(G_PTR(0x0045F280u));
    CALL_DDRAW_FLIP();
    reimpl_Frontend_EnterHall();

    if (g_host.deterministic || g_host.replay_path[0] || !g_cfg.skip_fmv) {
        oracle_play_intro_tgv((const char *)(uintptr_t)0x0045CD3Cu, 1);
        if ((G_U32(0x004A4264u) & 0x201u) == 0) {
            fe_sleep(500);
            CALL_TGV_PLAY_NAMED((const char *)(uintptr_t)0x0045CD34u, 1);
            if ((G_U32(0x004A4264u) & 0x201u) == 0) {
                fe_sleep(500);
                CALL_TGV_PLAY_NAMED((const char *)(uintptr_t)0x0045CD2Cu, 1);
                if ((G_U32(0x004A4264u) & 0x201u) == 0) {
                    fe_sleep(500);
                    CALL_TGV_PLAY_NAMED((const char *)(uintptr_t)0x0045CD24u, 1);
                }
            }
        }
        fe_sleep(500);
    }
    G_U32(0x004A4264u) = 0;
    G_U32(0x004A2F74u) = 0;
    int32_t state = 1;
    G_U8(0x0045C9C8u) = 0;
    G_U8(0x0045D4A4u) = 1;

    for (;;) {
        CALL_INPUT_CLEAR();
        G_U32(0x004A3E00u) = 0xFFFFFFFFu;
        G_U32(0x004A3E08u) = 0xFFFFFFFFu;

        int go_hall = 0;
        switch (state) {
        case 2:
            if (G_U8(0x0045C9C8u) == 0) {
                reimpl_Frontend_InitMissionSquadRoster((uint8_t *)(uintptr_t)0x004A2E50u);
                if (G_U8(0x004A2F70u) != 0) {
                    CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
                    CALL_LBM_DECODE(G_PTR(0x004A30BCu), (void *)(uintptr_t)ddsd[9]);
                    CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
                    if (CALL_NET_LOBBY((uint32_t)G_U8(0x004A2F6Cu), (void *)(uintptr_t)0x004A2F71u,
                                       1, (int32_t)G_U8(0x004A2F6Du)) == 0) {
                        go_hall = 1;
                        break;
                    }
                    G_U8(0x004A2F72u) = (uint8_t)G_U32(0x004A4DC0u);
                    G_U8(0x004A2F6Du) = (uint8_t)G_U32(0x004A4E04u);
                }
            } else {
                CALL_CAMP_RELOAD((void *)(uintptr_t)0x004A2E50u);
            }
            break;

        case 4:
            CALL_CAMP_UPDATE((void *)(uintptr_t)0x004A2E50u, G_U32(0x004A2F74u), G_U8(0x004A2F70u));
            if (G_U8(0x004A2F6Cu) < 0x32u) {
                G_I32(0x00483F0Cu) = 0;
                G_I32(0x00483EF0u) = 0;
                G_I32(0x00483E9Cu) = 0;
                G_U32(0x004A2D14u) = (uint32_t)G_U8(0x004A2F6Cu);
                G_I32(0x004A2C8Cu) = 0;
                G_U8(0x004A2CFAu) = 0;
                G_U8(0x004A2CF0u) = 1;
                G_U32(0x004A3E08u) = G_U32(0x004A2D14u);
                SetEvent((HANDLE)G_PTR(0x004A3E0Cu));
                if (G_U8(0x004A2F70u) == 0) {
                    state = reimpl_Frontend_RunBriefingScreen(0);
                } else {
                    state = reimpl_Frontend_RunBriefingScreen(1);
                    if (state >= 0) {
                        CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
                        CALL_LBM_DECODE(G_PTR(0x004A30BCu), (void *)(uintptr_t)ddsd[9]);
                        CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
                        if (CALL_NET_LOBBY(G_U32(0x004A2D14u), (void *)(uintptr_t)0x004A2F71u, 1, -1) != 0) {
                            G_U8(0x004A2F72u) = (uint8_t)G_U32(0x004A4DC0u);
                            G_U8(0x004A2F6Du) = (uint8_t)G_U32(0x004A4E04u);
                        } else {
                            state = -2;
                        }
                    }
                }
            } else {
                state = CALL_CAMP_BRIEF(0x004A2E50u, 'B');
            }
            if (state < 0) go_hall = 1;
            break;

        case 8:
            CALL_CAMP_UPDATE((void *)(uintptr_t)0x004A2E50u, G_U32(0x004A2F74u), G_U8(0x004A2F70u));
            /* fallthrough */
        case 1:
            go_hall = 1;
            break;
        }

        if (go_hall) {
            G_U8(0x004A2F6Cu) = 0;
            G_U8(0x004A2F70u) = 0;
            G_U32(0x004A3E00u) = 0xFFFFFFFFu;
            G_U32(0x004A3E08u) = 0xFFFFFFFFu;
            G_U8(0x004A2F6Du) = 0;
            while (G_U8(0x004A2F6Cu) == 0) {
                if ((uint8_t)oracle_hall_menu() == 0) {
                    CALL_SHUTDOWN_ALL();
                    return 0x1000u;
                }
            }
        }

        CALL_MUSIC_STOP();
        CALL_VOICE_DRV_STOP();
        CALL_DDRAW_FLIP();
        CALL_DDRAW_FILL(G_PTR(0x0045F280u), 0);
        CALL_CAMP_PREPARE(0x004A2E50u);
        while (G_U32(0x004A3E14u) != 0) {
            fe_sleep(100);
        }

        if (oracle_start_mission() != 0) {
            while (G_U8(0x0045F29Cu) == 0) {
#ifdef SH_ENHANCED
                if (sh_enh_enabled()) {
                    enh_extras_poll_voice_reload();
                    if (g_enh_extras.launch_requested) {
                        G_U8(0x0045F29Cu) = 1u;
                        break;
                    }
                }
#endif
                while (G_I32(0x0049EB88u) == 0 || PeekMessageA(&msg, NULL, 0, 0, PM_NOREMOVE) != 0) {
                    if (GetMessageA(&msg, NULL, 0, 0) == 0) {
                        G_U8(0x0045F29Cu) = 1;
                    } else {
                        TranslateMessage(&msg);
                        DispatchMessageA(&msg);
                    }
                }
                oracle_mission_frame_loop();
            }
        }

        CALL_END_MISSION();
        G_U8(0x0045F29Cu) = 0;
#ifdef SH_ENHANCED
        if (sh_enh_enabled() && g_enh_extras.launch_requested) {
            g_enh_extras.launch_requested = 0;
            G_U8(0x004A2F6Cu) = 1u;
            G_U8(0x004A2F6Du) = 0u;
            G_U8(0x004A2F6Eu) = 0u;
            G_U8(0x004A2F70u) = 0u;
            G_U32(0x004A2F68u) = 0u;
            reimpl_Frontend_InitMissionSquadRoster((uint8_t *)(uintptr_t)0x004A2E50u);
            state = 0;
            continue;
        }
#endif
        reimpl_Frontend_EnterHall();
        state = CALL_DEBRIEF_RUN(0x004A2E50u);
#ifdef SH_ENHANCED
        /* Only clear the extra-mission override when returning to the Hall Menu (state == 1),
         * so clicking Replay in Debrief replays the same demo/3DO mission instead of M1.mis. */
        if (state == 1 && sh_enh_enabled() && enh_extras_has_override() && !g_host.mission[0]) {
            enh_extras_clear_override();
        }
#endif
    }
}
AB_WRAP_R0(0x0040ECE0u, MainGame, uint32_t)

/* @va 0x0040F190 @name Game_InitSubsystems @status VERIFIED_AB */
static int32_t __cdecl reimpl_Game_InitSubsystems(void) {
    CALL_CRT_SRAND(CALL_GET_SEED());
    G_U32(0x004A2DE0u) = 4;
    G_U32(0x004A2DE4u) = 0;

    CALL_TGV_LOAD((const char *)(uintptr_t)0x0045CE68u, (uint32_t *)(uintptr_t)0x004A36D0u);
    CALL_TGV_LOAD((const char *)(uintptr_t)0x0045CE64u, (uint32_t *)(uintptr_t)0x004A3A24u);
    CALL_TGV_LOAD((const char *)(uintptr_t)0x0045CE58u, (uint32_t *)(uintptr_t)0x004A30E0u);
    G_SET_PTR(0x004A30BCu, CALL_LBM_LOAD((const char *)(uintptr_t)0x0045CE4Cu));
    G_SET_PTR(0x004A2E40u, CALL_LBM_LOAD((const char *)(uintptr_t)0x0045CE40u));
    G_SET_PTR(0x004A2DDCu, CALL_LBM_LOAD((const char *)(uintptr_t)0x0045CE38u));

    if (CALL_HAL_INIT_VP() < 0) {
        CALL_NET_SYNC_RESET();
        return -1;
    }
    if (CALL_HAL_INIT_DDRAW() < 0) {
        CALL_NET_SYNC_RESET();
        return -1;
    }
    CALL_SPRITES_INIT();
    if (CALL_HAL_INIT_DSOUND(G_U32(0x0049EB90u)) < 0) {
        CALL_NET_SYNC_RESET();
        return -1;
    }
    if (CALL_INPUT_INIT() < 0) {
        CALL_NET_SYNC_RESET();
        return -1;
    }

    if (CALL_LOAD_CCB((const char *)(uintptr_t)0x0045CDF4u, 0x0045C9F8u, 0, 0x80000000u) == 0) {
        return -1;
    }
    if (G_U8(0x004A3088u) != 0) {
        CALL_NET_SHUTDOWN();
        CALL_NET_CONNECT((void *)(uintptr_t)0x004A3028u);
    }
    if (CALL_LOAD_CCB((const char *)(uintptr_t)0x0045CDECu, 0x0045CC18u, 0, 0x80000000u) == 0) {
        return -1;
    }

    uint32_t *cels = (uint32_t *)(uintptr_t)0x004A3440u;
    uint32_t *cels_end = (uint32_t *)(uintptr_t)0x004A36C0u;
    while (cels < cels_end) {
        *(uint32_t *)(uintptr_t)(*cels + 0x54u) = 0;
        cels++;
    }
    G_U32(0x004A4050u) = G_U32(0x004A365Cu);
    CALL_MUSIC_INIT((G_U32(0x004A3094u) << 7) | 0x7Fu);
    CALL_CAMP_ALLOC();

    uint32_t font_va = G_U32(0x004A3434u);
    G_SET_PTR(0x0049EC3Cu, CALL_FONT_ALLOC(font_va, 0, 0, 0));
    G_SET_PTR(0x0049ECC8u, CALL_FONT_ALLOC(font_va, 0, 0, 0));
    G_SET_PTR(0x0049ECD8u, CALL_FONT_ALLOC(font_va, 0, 0, 0));
    G_SET_PTR(0x0049ECDCu, CALL_FONT_ALLOC(font_va, 0, 0, 0));
    G_SET_PTR(0x0049EC38u, CALL_FONT_ALLOC(font_va, 0, 0, 0));
    G_SET_PTR(0x0049ECE0u, CALL_FONT_ALLOC(font_va, 0, 0, 0));

    if (G_I32(0x0045C9D4u) == 0) {
        CALL_FONT_SETSTR((uint32_t *)G_PTR(0x0049EC3Cu), 1, (const uint8_t *)(uintptr_t)0x0045CDD8u);
        CALL_FONT_SETSTR((uint32_t *)G_PTR(0x0049ECC8u), 1, (const uint8_t *)(uintptr_t)0x0045CDC4u);
        CALL_FONT_SETSTR((uint32_t *)G_PTR(0x0049ECD8u), 1, (const uint8_t *)(uintptr_t)0x0045CDB0u);
        CALL_FONT_SETSTR((uint32_t *)G_PTR(0x0049ECDCu), 1, (const uint8_t *)(uintptr_t)0x0045CD98u);
    } else {
        ((uint32_t *)G_PTR(0x0049EC3Cu))[1] = G_U32(0x004A3620u);
        ((uint32_t *)G_PTR(0x0049ECC8u))[1] = G_U32(0x004A3624u);
        ((uint32_t *)G_PTR(0x0049ECD8u))[1] = G_U32(0x004A3628u);
        ((uint32_t *)G_PTR(0x0049ECDCu))[1] = G_U32(0x004A362Cu);
    }

    uint32_t *copy_box = (uint32_t *)CALL_FONT_ALLOC(font_va, 0, 0, 0);
    G_SET_PTR(0x004A30C4u, copy_box);
    CALL_FONT_SETSTR(copy_box, 1, (const uint8_t *)(uintptr_t)0x0045CD94u);
    int32_t *cel1 = (int32_t *)G_PTR(0x004A36B4u);
    int32_t *cel0 = (int32_t *)(uintptr_t)copy_box[0];
    cel0[0x15] = (int32_t)(uintptr_t)cel1;
    CALL_CEL_SETPAL((uint32_t)(uintptr_t)cel0, 0x0045FDD0u);
    int32_t half_w = (int32_t)((uint32_t)(cel0[0x0E] + cel1[0x0E] + 8) >> 1);
    CALL_CEL_SETPOS(cel0, 0xA0 - half_w, 0xD7);
    cel0[0x15] = (int32_t)(uintptr_t)cel1;
    CALL_CEL_SETPAL((uint32_t)(uintptr_t)cel1, 0x0045FDD0u);
    CALL_CEL_SETPOS(cel1, (cel0[0x0E] - half_w) + 0xA8, 0xD7);

    CALL_DEBRIEF_ALLOC();
    CALL_FONT_INIT_POOL();
    G_U32(0x004A30D0u) = 0;

    if (CALL_ALLOC_BUFFERS() == 0) return -1;
    CALL_LOAD_MISSIONS();
    CALL_SCANNER_INIT();
    if (G_U8(0x004A3088u) != 0) {
        CALL_NET_INIT();
    }
    CALL_SFX_INIT(5, (void *)(uintptr_t)0x0045B630u, 0x39,
                  (const char *)(uintptr_t)0x0045CD70u, (G_I32(0x004A3098u) + 1) * 0x100);
    CALL_VOICE_INIT(0x1000u, 8u, (G_I32(0x0045C9D0u) != 0) ? 1 : 0, (G_U32(0x004A3090u) << 7) | 0x7Fu);
    CALL_CA_INIT();
    CALL_RASTER_INIT_WALL();
    CALL_TACT_INIT();
    CALL_SPRITES_INIT();
    if (CALL_SPRITES_LOAD() != 0) {
        CALL_NET_SYNC_RESET();
    }
    return 0;
}
AB_WRAP_R0(0x0040F190u, Game_InitSubsystems, int32_t)

/* @va 0x0040F660 @name Frontend_HallLoop @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Frontend_HallLoop(void) {
    int32_t idle_cnt = 1000;
    uint32_t attract_idx = 0;
    CALL_TGV_REWIND(0x004A36D0u);
    CALL_TGV_REWIND(0x004A3A24u);

    int quit_prompt = 0;
    int quitting = 0;
    int play_trans = 0;
    int32_t enter_stage = 0;
    int32_t wait_stage = 1;
    uint32_t anim_idx = (G_U8(0x0045C9C8u) != 0) ? 1u : 0u;
    int32_t fade_lvl = 0;
    int32_t fade_dir = 1;
    int8_t quit_yes = 0;
    uint32_t ddsd[27];

    CALL_PAL_FADE(G_I32(0x004A2DE4u), 0);

    for (;;) {
#ifdef SH_ENHANCED
        if (sh_enh_enabled()) {
            enh_extras_poll_voice_reload();
            if (g_enh_extras.launch_requested) {
                CALL_VOICE_STOP();
                CALL_MUSIC_STOP();
                return 0xEEu;
            }
        }
#endif
        if (G_U8(0x0045B32Cu) == 0 && G_U8(0x0045B184u) == 0 && enter_stage == 0) {
            CALL_MUSIC_PLAY((const char *)(uintptr_t)0x0045B390u);
        }

        if (memcmp((const void *)(uintptr_t)0x0045C9EEu, (const void *)(uintptr_t)0x0045CE9Cu, 10) == 0) {
            uint32_t v = CALL_CHEAT_NEXT(G_U32(0x004A2F74u));
            G_U32(0x004A2F74u) = v;
            G_U8(0x0045C9F6u) = 0;
            G_U32(0x004A3020u) = v;
        }

        if (enter_stage == 0 && idle_cnt != 0) {
            if (quit_prompt) {
                if ((G_U32(0x004734B8u) & 0x88u) != 0) {
                    CALL_INPUT_FLUSH();
                    quit_yes = 0;
                }
                if ((G_U32(0x004734B8u) & 0x110u) != 0) {
                    CALL_INPUT_FLUSH();
                    quit_yes = 1;
                }
            } else {
                if ((G_U32(0x004734B8u) & 0x88u) != 0) {
                    CALL_INPUT_FLUSH();
                    if (G_U8(0x0045C9C8u) == 0) {
                        CALL_SFX_PLAY(0x22, 100, 0, 0, 0x6000, 0);
                        G_U8(0x0045C9C8u) = 1;
                    }
                }
                if ((G_U32(0x004734B8u) & 0x110u) != 0) {
                    CALL_INPUT_FLUSH();
                    if (G_U8(0x0045C9C8u) != 0) {
                        CALL_SFX_PLAY(0x22, 100, 0, 0, 0x6000, 0);
                        G_U8(0x0045C9C8u) = 0;
                    }
                }
                idle_cnt--;
                if (idle_cnt == 0) fade_dir = -1;
            }
        }

        uint32_t looped = CALL_TGV_STEP(0x004A36D0u + anim_idx * 0x354u);
        void *surf = (*(const uint32_t *)(uintptr_t)(anim_idx * 0x354u + 0x004A3708u) == G_U32(0x004A2714u))
                         ? G_PTR(0x0045F288u) : G_PTR(0x0045F284u);

        if (quit_prompt) {
            uint32_t cel_va = G_U32(0x00483EB8u);
            if (quit_yes == 0) {
                CALL_CEL_PATCH(cel_va, 2, 0x75u);
                CALL_CEL_PATCH(cel_va, 0x0E, 0x0Eu);
            } else {
                CALL_CEL_PATCH(cel_va, 2, 2u);
                CALL_CEL_PATCH(cel_va, 0x0E, 0x75u);
            }
            CALL_DDRAW_LOCK(surf, ddsd);
            G_U32(0x0049CA20u) = ddsd[9];
            CALL_SET_SCREEN_DESC((void *)(uintptr_t)0x0049CA20u);
            CALL_DRAW_CEL((void *)(uintptr_t)cel_va, 2, 0);
            CALL_DDRAW_UNLOCK(surf, ddsd);
        }

        if ((uint8_t)looped != 0) {
            if (enter_stage != 0) {
                if (enter_stage == 1) {
                    if (G_U8(0x0045B32Cu) == 0) {
                        enter_stage = 2;
                        CALL_TGV_PRELOAD((const char *)(uintptr_t)(G_U8(0x0045C9C8u) == 0 ? 0x0045CE8Cu : 0x0045CE94u));
                    }
                } else if (wait_stage == 1) {
                    if (CALL_TGV_GET_STATE() != 0) wait_stage = 0;
                } else if (wait_stage == 0) {
                    if (G_U8(0x0045B32Cu) == 0) play_trans = 1;
                } else {
                    wait_stage--;
                }
            }
            anim_idx = (G_U8(0x0045C9C8u) != 0) ? 1u : 0u;
        }

        if (fade_dir != 0) {
            if (fade_dir < 1) {
                fade_lvl -= 4;
                if (fade_lvl < 0) { fade_lvl = 0; fade_dir = 0; }
            } else {
                fade_lvl += 4;
                if (fade_lvl > 0x1E) { fade_lvl = 0x1F; fade_dir = 0; }
            }
        }

        CALL_PAL_FADE(G_I32(0x004A2DE4u), fade_lvl);
        CALL_DDRAW_PRESENT(surf);
        G_U32(0x0045DF54u) = 1;
        CALL_DDRAW_SYNC(3);

        if (idle_cnt == 0 && fade_lvl == 0) {
            CALL_MUSIC_STOP();
            if (quitting) return 0xFFFFFFFEu;

            CALL_DDRAW_FLIP();
            CALL_DDRAW_FILL(G_PTR(0x0045F280u), 0);
            CALL_DDRAW_FILL(G_PTR(0x0045F288u), 0);
            CALL_HALL_PAL_OFF();
            attract_idx++;
            switch (attract_idx & 3u) {
            case 0: CALL_TGV_PLAY_NAMED((const char *)(uintptr_t)0x0045CD24u, 1); break;
            case 1: reimpl_Frontend_PlayCreditsSlideshow(); break;
            case 2: CALL_TGV_PLAY_NAMED((const char *)(uintptr_t)0x0045CD34u, 1); break;
            case 3: CALL_TGV_PLAY_NAMED((const char *)(uintptr_t)0x0045CD2Cu, 1); break;
            }
            CALL_PAL_FADE(0, 0);
            CALL_PAL_FADE(1, 0);
            CALL_HALL_PAL_ON();
            idle_cnt = 1000;
            fade_dir = 1;
            CALL_INPUT_FLUSH();
            CALL_TGV_REWIND(0x004A36D0u + anim_idx * 0x354u);
            CALL_MUSIC_PLAY((const char *)(uintptr_t)0x0045B390u);
        }

        if (G_U32(0x004A30D0u) != 0) G_U32(0x004A30D0u) -= 1u;
        if (G_U32(0x004A30D0u) == 0 && (G_U32(0x004734B8u) & 0x607u) != 0) {
            CALL_INPUT_FLUSH();
            if ((G_U32(0x004734C0u) & 0x180u) == 0) {
                if (enter_stage == 0) {
                    if ((G_U32(0x004734C0u) & 0x200u) == 0) {
                        if (quit_prompt) {
                            if (quit_yes == 0) {
                                quit_prompt = 0;
                            } else {
                                quitting = 1;
                                fade_dir = -1;
                                idle_cnt = 0;
                            }
                        } else {
                            CALL_VOICE_STOP();
                            CALL_MUSIC_STOP();
                            CALL_SFX_PLAY(0x22, 100, 0, 0, 0x6000, 0);
                            enter_stage = 1;
                        }
                    } else if (quit_prompt) {
                        quit_prompt = 0;
                    } else {
                        quit_prompt = 1;
                        quit_yes = 0;
                    }
                } else {
                    G_U32(0x0045B1E4u) = 1;
                    CALL_SFX_PLAY(0x22, 100, 0, 0, 0x2000, 0);
                }
            }
        }

        if (play_trans) {
            uint8_t skipped = CALL_TGV_PLAY_PRE();
            if (skipped != 0 && G_U8(0x0045C9C8u) == 0) {
                CALL_DDRAW_LOCK(G_PTR(0x0045F288u), ddsd);
                CALL_LBM_DECODE(G_PTR(0x004A30BCu), (void *)(uintptr_t)ddsd[9]);
                CALL_DDRAW_UNLOCK(G_PTR(0x0045F288u), ddsd);
                CALL_DDRAW_PRESENT(G_PTR(0x0045F288u));
                CALL_DDRAW_SYNC(0);
                CALL_PAL_FADE(G_I32(0x004A2DE4u), 0x1F);
            }
            return (uint32_t)G_U8(0x0045C9C8u);
        }
    }
}
AB_WRAP_R0(0x0040F660u, Frontend_HallLoop, uint32_t)

/* @va 0x0040FC90 @name Frontend_DispatchHallSelection @status VERIFIED_AB */
static uint8_t __cdecl reimpl_Frontend_DispatchHallSelection(void) {
    CALL_HALL_PAL_ON();
    uint32_t sel = reimpl_Frontend_HallLoop();
#ifdef SH_ENHANCED
    if (sel == 0xEEu && sh_enh_enabled() && g_enh_extras.launch_requested) {
        g_enh_extras.launch_requested = 0;
        G_U8(0x004A2F6Cu) = 1u;
        G_U8(0x004A2F6Du) = 0u;
        G_U8(0x004A2F6Eu) = 0u;
        G_U8(0x004A2F70u) = 0u;
        G_U32(0x004A2F68u) = 0u;
        reimpl_Frontend_InitMissionSquadRoster((uint8_t *)(uintptr_t)0x004A2E50u);
        return 1;
    }
#endif
    if (sel == 0) {
        fe_sleep(0);
        CALL_PAL_FADE(G_I32(0x004A2DE4u), 0x1F);
        CALL_PAL_FADE(G_I32(0x004A2DE4u) ^ 1, 0x1F);
        reimpl_Frontend_RunMissionSelectMenu((uint8_t *)(uintptr_t)0x004A2E50u);
        reimpl_Frontend_InitMissionSquadRoster((uint8_t *)(uintptr_t)0x004A2E50u);
        return 1;
    }
    if (sel != 1) return 0;

    CALL_PAL_FADE(0, 0x1F);
    CALL_PAL_FADE(1, 0x1F);
    CALL_CAMP_SCAN();
    if (CALL_CAMP_SELECT((void *)(uintptr_t)0x004A2E50u, G_U32(0x004A3020u)) == 0) {
        G_U8(0x004A2F6Cu) = 0;
    }
    return 1;
}
AB_WRAP_R0(0x0040FC90u, Frontend_DispatchHallSelection, uint8_t)

/* @va 0x00413060 @name Frontend_RunMissionSelectMenu @status VERIFIED_AB */
static uint32_t __cdecl reimpl_Frontend_RunMissionSelectMenu(uint8_t *roster) {
    G_U32(0x0045DF54u) = 1;
    G_U32(0x004A2D20u) = 1;
    uint32_t sel = 0;
    G_I32(0x0049E7D8u) = 0;
    G_I32(0x0049E900u) = 0;

    if (roster[0x238] != 0) {
        G_U32(0x004A2D20u) = 0x0Du;
        G_U8(0x0045D321u) = 0x0Du;
    }
    reimpl_Frontend_BuildMenuPage(G_U32(0x004A2D20u));
    G_U8(0x004A2D1Cu) = 0;
    G_U8(0x004A2CF8u) = 0;
    G_I32(0x00483F0Cu) = 0;
    G_I32(0x00483EF0u) = 0;
    G_I32(0x00483E9Cu) = 0;
    G_I32(0x004A2C8Cu) = 0;
    G_U8(0x004A2CFAu) = 0;

    uint32_t out_in = 0;
    for (;;) {
        int32_t brief_res;
        do {
            int in_menu = 1;
            if (G_U8(0x0045B32Cu) == 0) {
                CALL_MUSIC_PLAY((const char *)(uintptr_t)0x0045D34Cu);
            }
            do {
                G_U8(0x004A2CF0u) = 1;
                uint32_t page = G_U32(0x004A2D20u);
                reimpl_Frontend_BuildMenuPage(page);
                uint32_t pal_sel = (G_U8(0x004A2D1Cu) == 0) ? 0x0045FDB0u : 0x0045FDC0u;
                uint32_t pal_nrm = (G_U8(0x004A2D1Cu) == 0) ? 0x0045FDF0u : 0x0045FDE0u;
                uint32_t flags = ((const uint32_t *)(uintptr_t)0x0045D2D8u)[page];

                int32_t r = reimpl_Frontend_RunMenu(
                    (uint32_t *)(uintptr_t)0x0049EA50u, G_I32(0x004A2CF4u), 0, 0,
                    0x80000u, pal_nrm, pal_sel, 0, &out_in,
                    (fn_void_t)SH_FN(0x00413370u), flags, 1, (int32_t)sel);
                if (r < 0) {
                    if (r == -3) {
                        sel = 0;
                    } else if (r != -2) {
                        return (uint32_t)r;
                    } else {
                        uint32_t prev = ((const uint8_t *)(uintptr_t)0x0045D320u)[G_U32(0x004A2D20u)];
                        G_U32(0x004A2D20u) = prev;
                        if (prev == 0x0Du) {
                            G_U8(0x004A2D1Cu) = 0;
                            CALL_NET_LEAVE();
                        }
                        if (prev == 0) return 0xFFFFFFFEu;
                        sel = ((const uint8_t *)(uintptr_t)0x0045D338u)[prev];
                    }
                } else {
                    sel = (uint32_t)r;
                    ((uint8_t *)(uintptr_t)0x0045D338u)[G_U32(0x004A2D20u)] = (uint8_t)sel;
                    int stay = 0;
                    if (G_U8(0x004A2CF9u) != 0 || G_U8(0x004A2CF1u) != 0 || G_U8(0x004A2D40u) != 0) {
                        if (G_U8(0x004A2CF1u) != 0) reimpl_Frontend_StoryDatabaseStub();
                        if (G_U8(0x004A2D40u) != 0) {
                            in_menu = 0;
                            G_U32(0x004A2D14u) = ((const uint32_t *)(uintptr_t)0x004A2C60u)[sel];
                        }
                        if (G_U8(0x004A2CF9u) == 0) {
                            stay = 1;
                        } else {
                            if (sel == 1) {
                                G_U8(0x004A2CF8u) = 1;
                                G_U8(0x004A2D1Cu) = 1;
                            } else if (sel == 2) {
                                G_U8(0x004A2CF8u) = 0;
                                G_U8(0x004A2D1Cu) = 1;
                            } else {
                                G_U8(0x004A2CF8u) = 0;
                                G_U8(0x004A2D1Cu) = 0;
                            }
                        }
                    }
                    if (!stay) {
                        G_U32(0x004A2D20u) = ((const uint8_t *)(uintptr_t)0x004A2D00u)[sel];
                        sel = 0;
                    }
                }
            } while (in_menu);

            brief_res = reimpl_Frontend_RunBriefingScreen((int8_t)G_U8(0x004A2D1Cu));
        } while (brief_res == -2);

        if (G_U8(0x004A2D1Cu) == 0) break;
        if (CALL_NET_LOBBY(G_U32(0x004A2D14u), (void *)(uintptr_t)0x004A2CF8u, 0, -1) != 0) break;
    }

    roster[0x11C] = (uint8_t)G_U32(0x004A2D14u);
    roster[0x120] = G_U8(0x004A2D1Cu);
    roster[0x121] = G_U8(0x004A2CF8u);
    uint8_t ret = (uint8_t)G_U32(0x004A4DC0u);
    roster[0x11D] = 0;
    roster[0x122] = ret;
    if (G_U8(0x004A2D1Cu) != 0) {
        ret = (uint8_t)G_U32(0x004A4E04u);
        roster[0x11D] = ret;
    }
    return (uint32_t)ret;
}
AB_WRAP_R1(0x00413060u, Frontend_RunMissionSelectMenu, uint32_t, uint8_t *)

/* @va 0x00413310 @name Frontend_InitMissionSquadRoster @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_InitMissionSquadRoster(uint8_t *roster) {
    roster[0x11F] = 1;
    uint8_t midx = roster[0x11C];
    reimpl_Frontend_AssignRosterSquadNames(roster, ((const uint8_t *)(uintptr_t)0x0045F980u)[midx]);
    reimpl_Frontend_AssignRosterSquadNames(roster + 0x8C, ((const uint8_t *)(uintptr_t)0x0045F9C8u)[midx]);
    roster[0x11E] = roster[0x0F + (uint32_t)roster[0x11D] * 0x1Cu];
}
AB_WRAP_V1(0x00413310u, Frontend_InitMissionSquadRoster, uint8_t *)

/* @va 0x004134C0 @name Frontend_DrawMenuItemCels @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_DrawMenuItemCels(uint32_t unused, uint8_t draw_selected) {
    (void)unused;
    if (G_U8(0x004A4268u) == 0) return;
    int32_t cnt = G_I32(0x004A2CF4u);
    const uint32_t *items = (const uint32_t *)(uintptr_t)0x0049EA50u;
    int32_t sel = G_I32(0x0049E7D8u);
    for (int32_t i = 0; i < cnt; i++) {
        if ((i == sel) != ((draw_selected ^ 1u) != 0)) {
            const uint32_t *it = (const uint32_t *)(uintptr_t)items[i];
            void *cel = (void *)(uintptr_t)(it[1] ? it[1] : it[0]);
            CALL_DRAW_CEL(cel, 2, 0);
        }
    }
}
AB_WRAP_V2(0x004134C0u, Frontend_DrawMenuItemCels, uint32_t, uint8_t)

/* @va 0x00413520 @name Frontend_BuildMenuPage @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_BuildMenuPage(uint32_t page) {
    G_U8(0x004A2D40u) = 0;
    G_U8(0x004A2CF1u) = 0;
    G_U8(0x004A2CF9u) = 0;
    uint32_t *slots = (uint32_t *)(uintptr_t)0x0049EA50u;
    uint8_t *next_pg = (uint8_t *)(uintptr_t)0x004A2D00u;

    switch (page) {
    case 0:
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[0], (const uint8_t *)(uintptr_t)0x0045D47Cu, 0);
        next_pg[0] = 1;
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[1], (const uint8_t *)(uintptr_t)0x0045D46Cu, 0);
        next_pg[1] = 10;
        G_I32(0x004A2CF4u) = 2;
        return;
    case 1:
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[0], (const uint8_t *)(uintptr_t)0x0045D460u, 0x74);
        next_pg[0] = 5;
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[1], (const uint8_t *)(uintptr_t)0x0045D448u, 0x75);
        next_pg[1] = 2;
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[2], (const uint8_t *)(uintptr_t)0x0045D434u, 0x76);
        next_pg[2] = 3;
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[3], (const uint8_t *)(uintptr_t)0x0045D424u, 0x77);
        next_pg[3] = 4;
        if (G_U8(0x004A2D1Cu) == 0) {
            G_I32(0x004A2CF4u) = 4;
            return;
        }
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[4], (const uint8_t *)(uintptr_t)0x0045D410u, 0x92);
        next_pg[4] = 0x0F;
        G_I32(0x004A2CF4u) = 5;
        return;
    case 2: reimpl_Frontend_PopulateMissionRange(1, 6); return;
    case 3: reimpl_Frontend_PopulateMissionRange(7, 6); return;
    case 4: {
        const uint8_t *names = (const uint8_t *)G_PTR(0x0045F2E8u);
        const uint8_t *ids = (const uint8_t *)(uintptr_t)0x0045E868u;
        uint32_t idx = 0;
        if (G_U8(0x004A2D1Cu) == 0) {
            reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[0], names + (uint32_t)ids[0] * 10u, (int32_t)ids[0]);
            next_pg[0] = 6;
            idx = 1;
        }
        static const uint8_t k_pg[5] = { 7, 8, 9, 0x0B, 0x0C };
        for (uint32_t k = 0; k < 5; k++) {
            uint8_t id = ids[k + 1];
            reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[idx + k], names + (uint32_t)id * 10u, (int32_t)id);
            next_pg[idx + k] = k_pg[k];
        }
        G_I32(0x004A2CF4u) = (int32_t)(idx + 5u);
        return;
    }
    case 5: reimpl_Frontend_PopulateMissionRange(0x0D, 4); return;
    case 6: reimpl_Frontend_PopulateMissionRange(0x11, 4); return;
    case 7: reimpl_Frontend_PopulateMissionRange(0x15, 4); return;
    case 8: reimpl_Frontend_PopulateMissionRange(0x19, 4); return;
    case 9: reimpl_Frontend_PopulateMissionRange(0x1D, 4); return;
    case 10:
        G_U8(0x004A2CF1u) = 1;
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[0], (const uint8_t *)(uintptr_t)0x0045D400u, 0);
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[1], (const uint8_t *)(uintptr_t)0x0045D3F0u, 0);
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[2], (const uint8_t *)(uintptr_t)0x0045D3E4u, 0);
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[3], (const uint8_t *)(uintptr_t)0x0045D3D4u, 0);
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[4], (const uint8_t *)(uintptr_t)0x0045D3C4u, 0);
        G_I32(0x004A2CF4u) = 5;
        return;
    case 0x0B: reimpl_Frontend_PopulateMissionRange(0x21, 5); return;
    case 0x0C: reimpl_Frontend_PopulateMissionRange(0x26, 6); return;
    case 0x0D:
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[0], (const uint8_t *)(uintptr_t)0x0045D3B0u, 0x89);
        next_pg[0] = 1;
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[1], (const uint8_t *)(uintptr_t)0x0045D398u, 0x8B);
        next_pg[1] = 1;
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[2], (const uint8_t *)(uintptr_t)0x0045D380u, 0x8D);
        G_U8(0x004A2CF9u) = 1;
        next_pg[2] = 0x0E;
        G_I32(0x004A2CF4u) = 3;
        return;
    case 0x0E:
        CALL_NET_SCAN_SESS();
        CALL_LIST_NET_SESS(1, 0x31);
        return;
    case 0x0F:
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[0], (const uint8_t *)(uintptr_t)0x0045D368u, 0x93);
        next_pg[0] = 0x10;
        reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[1], (const uint8_t *)(uintptr_t)0x0045D354u, 0x94);
        next_pg[1] = 0x11;
        G_I32(0x004A2CF4u) = 2;
        return;
    case 0x10: reimpl_Frontend_PopulateMissionRange(0x2C, 2); return;
    case 0x11: reimpl_Frontend_PopulateMissionRange(0x2E, 4); return;
    }
}
AB_WRAP_V1(0x00413520u, Frontend_BuildMenuPage, uint32_t)

/* @va 0x004139A0 @name Frontend_PopulateMissionRange @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_PopulateMissionRange(int32_t start, int32_t count) {
    G_U8(0x004A2D40u) = 1;
    int32_t n = 0;
    const uint8_t *flags_p = (const uint8_t *)(uintptr_t)(0x0045FC88u + (uint32_t)start * 4u);
    const uint8_t *names_p = (const uint8_t *)(uintptr_t)(0x0045F2F0u + (uint32_t)start * 0x18u);
    uint32_t *out_ids = (uint32_t *)(uintptr_t)0x004A2C60u;
    uint32_t *slots = (uint32_t *)(uintptr_t)0x0049EA50u;

    for (int32_t k = 0; k < count; k++) {
        if (G_U8(0x004A2D1Cu) == 0 || (flags_p[1] & 0x80u) == 0) {
            out_ids[n] = (uint32_t)start;
            int32_t cel_idx = ((uintptr_t)flags_p < 0x0045FD38u) ? (start + 0x1B) : (start + 0x69);
            reimpl_Frontend_SetMenuSlotLabel((uint32_t *)(uintptr_t)slots[n], names_p, cel_idx);
            n++;
        }
        names_p += 0x18;
        flags_p += 4;
        start++;
    }
    G_I32(0x004A2CF4u) = n;
}
AB_WRAP_V2(0x004139A0u, Frontend_PopulateMissionRange, int32_t, int32_t)

/* @va 0x00413B50 @name Frontend_SetMenuSlotLabel @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_SetMenuSlotLabel(uint32_t *item, const uint8_t *str, int32_t cel_idx) {
    if (G_I32(0x0045C9D4u) == 0) {
        CALL_FONT_SETSTR(item, 1, str);
        item[1] = 0;
        return;
    }
    if (G_I32(0x0045C9D4u) == 1) {
        uint32_t cel = ((const uint32_t *)(uintptr_t)0x004A3440u)[cel_idx];
        item[1] = cel;
        *(uint32_t *)(uintptr_t)(cel + 0x54u) = 0;
    }
}
AB_WRAP_V3(0x00413B50u, Frontend_SetMenuSlotLabel, uint32_t *, const uint8_t *, int32_t)

/* @va 0x00413BA0 @name Frontend_StoryDatabaseStub @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_StoryDatabaseStub(void) {
}
AB_WRAP_V0(0x00413BA0u, Frontend_StoryDatabaseStub)

/* @va 0x00413BB0 @name Frontend_RunBriefingScreen @status VERIFIED_AB */
static int32_t __cdecl reimpl_Frontend_RunBriefingScreen(int8_t is_net) {
    G_U8(0x004A4268u) = 0;
    uint32_t out_in = 0;
    int32_t res;
    do {
        uint32_t flags = (is_net != 0) ? 0x25u : 5u;
        G_I32(0x004A2D18u) = 0;
        CALL_MUSIC_STOP();
        res = reimpl_Frontend_RunMenu(
            (uint32_t *)(uintptr_t)0x0049EA50u, 0, 0, 0, 0x80000u,
            0x0045FDF0u, 0x0045FDB0u, 0, &out_in,
            (fn_void_t)SH_FN(0x00413C50u), flags, 1, 0);
        if (G_I32(0x004A2D18u) == 1) {
            CALL_BRIEF_STOP();
        }
    } while (res == -2 && G_I32(0x004A2D18u) == 2);
    CALL_SCANNER_RESET_BR();
    return res;
}
AB_WRAP_R1(0x00413BB0u, Frontend_RunBriefingScreen, int32_t, int8_t)

/* @va 0x00413D50 @name Frontend_AssignRosterSquadNames @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_AssignRosterSquadNames(uint8_t *squad, uint8_t base_id) {
    uint32_t h = (uint32_t)base_id + 0x15u;
    uint8_t id = (uint8_t)(base_id * 5u);
    for (int i = 0; i < 5; i++) {
        squad[0x0F] = id++;
        *(uint32_t *)(squad + 0x18) = h & 0x0Fu;
        h = h + ((uint32_t)((int32_t)h >> 2)) + 0x15u;
        squad += 0x1C;
    }
}
AB_WRAP_V2(0x00413D50u, Frontend_AssignRosterSquadNames, uint8_t *, uint8_t)

/* @va 0x00414620 @name Frontend_PlayCreditsSlideshow @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_PlayCreditsSlideshow(void) {
    char name_buf[8];
    memcpy(name_buf, (const void *)(uintptr_t)0x0045D4B8u, 8);

    uint32_t *pix_ptrs = (uint32_t *)(uintptr_t)0x004A2C30u;
    uint32_t *cel_ptrs = (uint32_t *)(uintptr_t)0x004A2860u;
    uint32_t *cel_pool = (uint32_t *)(uintptr_t)0x004A2890u;

    for (int i = 0; i < 9; i++) {
        void *buf = CALL_MEM_ALLOC(0x12C00u, 0);
        pix_ptrs[i] = (uint32_t)(uintptr_t)buf;
        name_buf[4] = (char)('0' + i);
        void *lbm = CALL_LBM_LOAD(name_buf);
        CALL_LBM_DECODE(lbm, buf);
        CALL_MEM_FREE_NZ(lbm);
        cel_ptrs[i] = (uint32_t)(uintptr_t)(cel_pool + i * 0x15);
    }

    G_U32(0x004A2884u) = cel_ptrs[1];
    for (int i = 0; i < 9; i++) {
        uint32_t *c = cel_pool + i * 0x15;
        c[0] = 0;
        c[1] = 0;
        c[2] = 0x013FFFFFu;
        c[9] = pix_ptrs[i];
        c[13] = 7u;
        c[14] = 0x140u;
        c[15] = 0x013FFFFFu;
        c[16] = 0x140u;
        c[17] = 0xF0u;
        c[18] = 0x00EFFFFFu;
    }

    G_U32(0x004A2C2Cu) = 0;
    G_U32(0x00477CD4u) = 0;
    if (CALL_WALL_LOAD_PAL((const char *)(uintptr_t)0x0045D4B0u) == 0) {
        exit(0x1002);
    }

    CALL_MUSIC_PLAY((const char *)(uintptr_t)0x0045D4A8u);
    reimpl_Frontend_ShowCreditsSlide(cel_ptrs[0], (uint32_t *)(uintptr_t)cel_ptrs[1]);
    reimpl_Frontend_CreditsWaitTicks(400);

    while (G_U8(0x0045B32Cu) != 0 && G_I32(0x004A2C2Cu) == 0) {
        for (int i = 2; i < 10; i++) {
            if (G_I32(0x004A2C2Cu) != 0 || G_U8(0x0045B32Cu) == 0) break;
            reimpl_Frontend_ShowCreditsSlide(cel_ptrs[i - 1], (uint32_t *)(uintptr_t)cel_ptrs[i]);
            reimpl_Frontend_CreditsWaitTicks(400);
        }
    }

    CALL_MUSIC_STOP();
    reimpl_Frontend_FadeOutScreen(G_PTR(0x0045F280u));
    CALL_DDRAW_FLIP();
    CALL_PAL_FADE(0, 0x1F);
    if (CALL_WALL_LOAD_PAL((const char *)(uintptr_t)0x0045CD1Cu) == 0) {
        exit(0x1002);
    }
    for (int i = 0; i < 9; i++) {
        CALL_MEM_FREE((void *)(uintptr_t)pix_ptrs[i]);
    }
}
AB_WRAP_V0(0x00414620u, Frontend_PlayCreditsSlideshow)

/* @va 0x00414810 @name Frontend_ShowCreditsSlide @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_ShowCreditsSlide(uint32_t unused, uint32_t *cel) {
    (void)unused;
    uint32_t ddsd[27];
    reimpl_Frontend_CreditsWaitTicks(4);
    CALL_DDRAW_LOCK(G_PTR(0x0045F280u), ddsd);
    G_U32(0x0049CA20u) = ddsd[9];
    CALL_SET_SCREEN_DESC((void *)(uintptr_t)0x0049CA20u);
    CALL_CEL_SHADE8(cel, 7);
    CALL_DRAW_CEL(cel, 2, 0);
    CALL_DDRAW_UNLOCK(G_PTR(0x0045F280u), ddsd);
    CALL_DDRAW_PRESENT(G_PTR(0x0045F280u));
    CALL_DDRAW_SYNC(0);
    CALL_TIMER_WAIT(G_U32(0x004A36C0u), 1u);
}
AB_WRAP_V2(0x00414810u, Frontend_ShowCreditsSlide, uint32_t, uint32_t *)

/* @va 0x004148C0 @name Frontend_CreditsWaitTicks @status VERIFIED_AB */
static void __cdecl reimpl_Frontend_CreditsWaitTicks(int32_t ticks) {
    while (ticks != 0 && G_I32(0x004A2C2Cu) == 0) {
        fe_sleep(0x14);
        CALL_CREDITS_PUMP();
        uint32_t mask = CALL_INPUT_POLL(G_U32(0x004734B8u), 1u);
        G_U32(0x004734B8u) = mask;
        if (mask != 0) {
            G_I32(0x004A2C2Cu) = 1;
            CALL_INPUT_FLUSH();
            CALL_SFX_PLAY(0x22, 100, 0, 0, 0x6000, 0);
        }
        ticks--;
    }
}
AB_WRAP_V1(0x004148C0u, Frontend_CreditsWaitTicks, int32_t)

void reimpl_register_frontend_a(void) {
    AB_REG(0x00408020u, Frontend_RunMenu, 2);
    AB_REG(0x004087D0u, Frontend_DrawMenuItemShadowed, 2);
    AB_REG(0x004088A0u, Frontend_ShowPromptAndWait, 2);
    AB_REG(0x00408CB0u, Frontend_FadeOutScreen, 2);
    AB_REG(0x0040EC50u, Frontend_EnterHall, 2);
    AB_REG(0x0040ECE0u, MainGame, 2);
    AB_REG(0x0040F190u, Game_InitSubsystems, 2);
    AB_REG(0x0040F660u, Frontend_HallLoop, 2);
    AB_REG(0x0040FC90u, Frontend_DispatchHallSelection, 2);
    AB_REG(0x00413060u, Frontend_RunMissionSelectMenu, 2);
    AB_REG(0x00413310u, Frontend_InitMissionSquadRoster, 2);
    AB_REG(0x004134C0u, Frontend_DrawMenuItemCels, 2);
    AB_REG(0x00413520u, Frontend_BuildMenuPage, 2);
    AB_REG(0x004139A0u, Frontend_PopulateMissionRange, 2);
    AB_REG(0x00413B50u, Frontend_SetMenuSlotLabel, 2);
    AB_REG(0x00413BA0u, Frontend_StoryDatabaseStub, 1);
    AB_REG(0x00413BB0u, Frontend_RunBriefingScreen, 2);
    AB_REG(0x00413D50u, Frontend_AssignRosterSquadNames, 2);
    AB_REG(0x00414620u, Frontend_PlayCreditsSlideshow, 2);
    AB_REG(0x00414810u, Frontend_ShowCreditsSlide, 2);
    AB_REG(0x004148C0u, Frontend_CreditsWaitTicks, 2);
}
