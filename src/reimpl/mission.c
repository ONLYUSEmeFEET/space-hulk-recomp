/*
 * mission.c - Phase 2 Batch 5C: Mission subsystem (22/22 functions).
 *
 * All addresses and behaviors verified against HULKW95.EXE via Ghidra MCP.
 */
#include "host/ab_verify.h"
#include "host/oracle.h"
#include "host/shims.h"
#ifdef SH_ENHANCED
#include "enh/enh_config.h"
#include "enh/enh_extras.h"
#include "enh/enh_pip.h"
#include "enh/enh_scene.h"
#endif

#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define G_U8(va)   (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_I32(va)  (*(volatile int32_t  *)(uintptr_t)(va))
#define G_U32(va)  (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va)  ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))
#define G_SET_PTR(va, v) (*(volatile uint32_t *)(uintptr_t)(va) = (uint32_t)(uintptr_t)(v))

typedef void      (__cdecl *fn_void_t)(void);
typedef void      (__cdecl *fn_wait_pace_t)(int32_t pace);
typedef uint8_t   (__cdecl *fn_u8_void_t)(void);
typedef int32_t   (__cdecl *fn_i32_void_t)(void);
typedef uint32_t  (__cdecl *fn_u32_void_t)(void);
typedef void      (__cdecl *fn_load_huf_t)(const char *path, uint32_t *out, uint32_t tag, uint32_t flags);
typedef void      (__cdecl *fn_srand_t)(uint32_t seed);
typedef int32_t   (__cdecl *fn_rand_t)(void);
typedef void     *(__cdecl *fn_ff_load_t)(const char *path, uint32_t *out_sz, uint32_t flags);
typedef void      (__cdecl *fn_mem_free_t)(void *ptr);
typedef void      (__cdecl *fn_dd_clear_t)(void *surf, uint32_t col);
typedef void      (__cdecl *fn_dd_blt_t)(void *src, void *dst);
typedef int32_t   (__cdecl *fn_dd_lock_t)(void *surf, void *desc);
typedef void      (__cdecl *fn_dd_unlock_t)(void *surf, void *desc);
typedef void      (__cdecl *fn_dd_copy_scr_t)(void *dst);
typedef void      (__cdecl *fn_raster_desc_t)(void *desc);
typedef void      (__cdecl *fn_draw_main_t)(void *desc);
typedef void      (__cdecl *fn_draw_cel_t)(void *cel, int32_t mode, int32_t arg3);
typedef void      (__cdecl *fn_cel_shade_t)(void *cel, int32_t level);
typedef void      (__cdecl *fn_cel_plut_t)(void *cel, int32_t idx, uint8_t val);
typedef void      (__cdecl *fn_cel_pix_t)(void *cel, uint32_t pix, int32_t arg3);
typedef void      (__cdecl *fn_cel_blend_t)(void *cel);
typedef void      (__cdecl *fn_map_quad_t)(void *cel, int32_t *quad);
typedef void      (__cdecl *fn_draw_cursor_t)(int32_t a1, int32_t a2, int32_t x, int32_t y, uint8_t *fb);
typedef uint8_t   (__cdecl *fn_term_kill_t)(uint32_t *term, uint32_t cause);
typedef int32_t   (__cdecl *fn_audio_play3d_t)(int32_t id, int32_t prio, int32_t x, int32_t y, int32_t vol, int32_t group_id);
typedef void      (__cdecl *fn_grid_setbits_t)(void *grid, uint32_t bits);
typedef void      (__cdecl *fn_voice_debrief_t)(uint32_t reason);
typedef uint8_t   (__cdecl *fn_camp_save_t)(void *buf);
typedef void      (__cdecl *fn_dplay_begin_t)(uint32_t tick);
typedef int32_t   (__cdecl *fn_dplay_wait_t)(int32_t a1, int32_t a2);
typedef void      (__cdecl *fn_upscale_t)(void *src, void *dst, void *pal, int32_t mode);

#define CALL_FF_LOAD_CHUNKED    ((fn_load_huf_t)SH_FN(0x00416F30u))
#define CALL_SRAND              ((fn_srand_t)SH_FN(0x00447FD0u))
#define CALL_RAND               ((fn_rand_t)SH_FN(0x00447FF0u))
#define CALL_RAND_FAST          ((fn_u32_void_t)SH_FN(0x00429C10u))
#define CALL_DEBUG_BREAK        ((fn_void_t)SH_FN(0x00419D80u))
#define CALL_WALL_INIT          ((fn_i32_void_t)SH_FN(0x00427800u))
#define CALL_GRID_BUILD         ((fn_u8_void_t)SH_FN(0x0041BEF0u))
#define CALL_FREEZE_INIT        ((fn_u32_void_t)SH_FN(0x004307C0u))
#define CALL_DOOR_INIT          ((fn_void_t)SH_FN(0x00432DB0u))
#define CALL_STEALER_INIT       ((fn_void_t)SH_FN(0x00432610u))
#define CALL_OBJECTS_INIT       ((fn_void_t)SH_FN(0x004097B0u))
#define CALL_TERM_INIT          ((fn_void_t)SH_FN(0x0041F7C0u))
#define CALL_CA_RESET           ((fn_void_t)SH_FN(0x00424AA0u))
#define CALL_AUDIO_INIT_AMB     ((fn_void_t)SH_FN(0x0042AA60u))
#define CALL_GRID_OCC           ((fn_void_t)SH_FN(0x0041C580u))
#define CALL_SCANNER_INIT       ((fn_void_t)SH_FN(0x00433E80u))
#define CALL_PAD_INIT           ((fn_void_t)SH_FN(0x00404750u))
#define CALL_PAD_SHUTDOWN       ((fn_void_t)SH_FN(0x00404800u))
#define CALL_SYS_NOP            ((fn_void_t)SH_FN(0x004299D0u))
#define CALL_DPLAY_HOST_SLOT    ((fn_u32_void_t)SH_FN(0x004325C0u))
#define CALL_DPLAY_CALIBRATE    ((fn_i32_void_t)SH_FN(0x00431B30u))
#define CALL_DPLAY_SHUTDOWN     ((fn_void_t)SH_FN(0x00432490u))
#define CALL_DPLAY_BEGIN_TICK   ((fn_dplay_begin_t)SH_FN(0x004310C0u))
#define CALL_DPLAY_WAIT         ((fn_dplay_wait_t)SH_FN(0x00431020u))
#define CALL_RESET_INPUT        ((fn_void_t)SH_FN(0x004270A0u))
#define CALL_INPUT_NOP          ((fn_void_t)SH_FN(0x00427090u))
#define CALL_GET_TIME_MS        ((fn_u32_void_t)SH_FN(0x00416760u))
#define CALL_WAIT_PACE          ((fn_wait_pace_t)SH_FN(0x004166B0u))
#define CALL_POLL_FRAME         ((fn_void_t)SH_FN(0x00404870u))
#define CALL_SFX_UPDATE3D       ((fn_void_t)SH_FN(0x0040B130u))
#define CALL_SFX_STOP_ALL       ((fn_void_t)SH_FN(0x0040AEC0u))
#define CALL_VOICE_TICK         ((fn_void_t)SH_FN(0x0041ACD0u))
#define CALL_AUDIO_AMB_MON      ((fn_void_t)SH_FN(0x0042AAD0u))
#define CALL_AUDIO_KILL_AMB     ((fn_void_t)SH_FN(0x0042AAB0u))
#define CALL_HANDLE_FLAMES      ((fn_void_t)SH_FN(0x0040C550u))
#define CALL_DOOR_HANDLE        ((fn_void_t)SH_FN(0x00432F80u))
#define CALL_HANDLE_TERMS       ((fn_void_t)SH_FN(0x00420100u))
#define CALL_STEALER_FLOW       ((fn_void_t)SH_FN(0x004327E0u))
#define CALL_HANDLE_STEALERS    ((fn_void_t)SH_FN(0x00410600u))
#define CALL_HANDLE_OBJECTS     ((fn_void_t)SH_FN(0x004099E0u))
#define CALL_FLAME_TICK         ((fn_void_t)SH_FN(0x0040C0D0u))
#define CALL_OBJECTS_HAZARD     ((fn_void_t)SH_FN(0x0040A1F0u))
#define CALL_CORPSE_TICK        ((fn_void_t)SH_FN(0x00405060u))
#define CALL_DD_CLEAR           ((fn_dd_clear_t)SH_FN(0x00404330u))
#define CALL_DD_BLT             ((fn_dd_blt_t)SH_FN(0x00404500u))
#define CALL_DD_LOCK            ((fn_dd_lock_t)SH_FN(0x00404540u))
#define CALL_DD_UNLOCK          ((fn_dd_unlock_t)SH_FN(0x004045C0u))
#define CALL_DD_COPY_SCR        ((fn_dd_copy_scr_t)SH_FN(0x00404700u))
#define CALL_DD_FLIP            ((fn_u32_void_t)SH_FN(0x0041BE30u))
#define CALL_RASTER_DESC        ((fn_raster_desc_t)SH_FN(0x00438540u))
#define CALL_DRAW_MAIN          ((fn_draw_main_t)SH_FN(0x00428900u))
#define CALL_DRAW_FP_WEAPONS    ((fn_void_t)SH_FN(0x00424790u))
#define CALL_OBJ_EVAL           ((fn_u8_void_t)SH_FN(0x0040BAF0u))
#define CALL_TACT_SCANNER       ((fn_void_t)SH_FN(0x00433F70u))
#define CALL_FREEZE_DRAW        ((fn_void_t)SH_FN(0x00430830u))
#define CALL_TERM_KILL          ((fn_term_kill_t)SH_FN(0x0041FE40u))
#define CALL_DRAW_CURSOR        ((fn_draw_cursor_t)SH_FN(0x00404BB0u))
#define CALL_DEBUG_HUD          ((fn_void_t)SH_FN(0x004153E0u))
#define CALL_ORDERS_INIT_ALL    ((fn_void_t)SH_FN(0x00423170u))
#define CALL_TACT_OPEN          ((fn_void_t)SH_FN(0x00402490u))
#define CALL_TACT_HELP          ((fn_void_t)SH_FN(0x00403EB0u))
#define CALL_SHOW_CURSOR        ((fn_void_t)SH_FN(0x00404B50u))
#define CALL_DRAW_CEL           ((fn_draw_cel_t)SH_FN(0x004338E0u))
#define CALL_CEL_SHADE8         ((fn_cel_shade_t)SH_FN(0x004339C0u))
#define CALL_CEL_SHADE32        ((fn_cel_shade_t)SH_FN(0x004339F0u))
#define CALL_CEL_PLUT           ((fn_cel_plut_t)SH_FN(0x00433BE0u))
#define CALL_CEL_PIX            ((fn_cel_pix_t)SH_FN(0x00433B30u))
#define CALL_CEL_NOP1           ((fn_void_t)SH_FN(0x00433B80u))
#define CALL_CEL_BLEND18        ((fn_cel_blend_t)SH_FN(0x00433C90u))
#define CALL_MAP_QUAD           ((fn_map_quad_t)SH_FN(0x00428CB0u))
#define CALL_CA_END             ((fn_void_t)SH_FN(0x00424F70u))
#define CALL_TGV_STOP           ((fn_void_t)SH_FN(0x00407950u))
#define CALL_VOICE_DEBRIEF      ((fn_voice_debrief_t)SH_FN(0x00415E90u))
#define CALL_FF_LOAD            ((fn_ff_load_t)SH_FN(0x00429780u))
#define CALL_MEM_FREE           ((fn_mem_free_t)SH_FN(0x00429940u))
#define CALL_AUDIO_PLAY3D       ((fn_audio_play3d_t)SH_FN(0x0040AA50u))
#define CALL_TERM_SWITCH_ALIVE  ((fn_u8_void_t)SH_FN(0x00426C80u))
#define CALL_GRID_SETBITS       ((fn_grid_setbits_t)SH_FN(0x0041C7C0u))
#define CALL_TERM_SERIALIZE     ((fn_dd_copy_scr_t)SH_FN(0x0041FAC0u))
#define CALL_OBJ_SAVE_STATE     ((fn_dplay_begin_t)SH_FN(0x0040BE80u))
#define CALL_CAMP_SAVE          ((fn_camp_save_t)SH_FN(0x0041A8E0u))
#define CALL_NET_ENTER_WAIT     ((fn_u32_void_t)SH_FN(0x00416110u))
#define CALL_NET_UPDATE_WAIT    ((fn_void_t)SH_FN(0x00416150u))
#define CALL_UPSCALE_2X         ((fn_upscale_t)SH_FN(0x00438F0Cu))

static uint32_t __cdecl reimpl_Mission_BuildAssetLoadMask(void);
static int32_t  __cdecl reimpl_LoadMission(char *name);
static void     __cdecl reimpl_ScaleMissionDifficulty(int32_t diff);
static uint32_t __cdecl reimpl_CoreSimAndRender(void);
static uint32_t __cdecl reimpl_Mission_PostFrameAndModeCheck(void);
static void     __cdecl reimpl_Mission_StartDeathStaticEffect(void);
static void     __cdecl reimpl_Mission_UpdateDeathStaticEffect(void);
static void     __cdecl reimpl_Mission_DistortScanlineStatic(int32_t src_y, int32_t dst_y, int32_t gap, int32_t dst_fb, int32_t src_fb);
static void     __cdecl reimpl_Mission_UpdateSelfDestructBlast(uint32_t step);
static void     __cdecl reimpl_Mission_ApplyScreenShake(void);
static void     __cdecl reimpl_Mission_RecordDebriefStats(void);
static void     __cdecl reimpl_Mission_EnterPauseMenu(void);
static void     __cdecl reimpl_Mission_UpdatePauseMenu(void);
static void     __cdecl reimpl_Mission_StartFadeOut(void);
static void     __cdecl reimpl_Mission_UpdateFadeOut(void);

/* =========================================================================
 * @va 0x0040F640 @name Mission_LoadHufArchive @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_LoadHufArchive(void) {
    CALL_FF_LOAD_CHUNKED((const char *)(uintptr_t)0x0045CE6Cu,
                         (uint32_t *)(uintptr_t)0x0049E7E4u, 0x48554646u, 0x80000000u);
}
AB_WRAP_V0(0x0040F640u, Mission_LoadHufArchive)

/* =========================================================================
 * @va 0x00413D90 @name Mission_AssignTerminatorSquadNames @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_AssignTerminatorSquadNames(int32_t term_base, uint8_t squad_idx) {
    uint32_t exp_val = (uint32_t)squad_idx + 0x15u;
    uint8_t name_id = (uint8_t)(squad_idx * 5u);
    for (int i = 0; i < 5; ++i) {
        *(uint8_t *)(uintptr_t)(term_base + 0x32) = name_id++;
        *(uint32_t *)(uintptr_t)(term_base + 0x64) = exp_val & 0x0Fu;
        exp_val = exp_val + (uint32_t)((int32_t)exp_val >> 2) + 0x15u;
        term_base += 0xB8;
    }
}

static AbSlot *s_ab_Mission_AssignTerminatorSquadNames;
static void __cdecl ab_Mission_AssignTerminatorSquadNames(int32_t term_base, uint8_t squad_idx) {
    int full = 0;
    if (!ab_enter(s_ab_Mission_AssignTerminatorSquadNames, &full)) {
        reimpl_Mission_AssignTerminatorSquadNames(term_base, squad_idx);
        return;
    }
    ab_track_ptr((void *)(uintptr_t)term_base, 5u * 0xB8u);
    ab_before_orig(s_ab_Mission_AssignTerminatorSquadNames, full);
    ((void (__cdecl *)(int32_t, uint8_t))0x00413D90u)(term_base, squad_idx);
    ab_after_orig(s_ab_Mission_AssignTerminatorSquadNames, full);
    reimpl_Mission_AssignTerminatorSquadNames(term_base, squad_idx);
    ab_after_reimpl(s_ab_Mission_AssignTerminatorSquadNames, full, 0, 0);
}

/* =========================================================================
 * @va 0x00414930 @name StartMission @status VERIFIED_AB
 * ========================================================================= */
static void mission_sleep(DWORD ms) {
    typedef VOID (WINAPI *fn_sleep_t)(DWORD);
    static fn_sleep_t s_sleep = NULL;
    if (!s_sleep) s_sleep = (fn_sleep_t)shim_resolve("KERNEL32.dll", "Sleep", 0, NULL);
    s_sleep(ms);
}

static uint32_t __cdecl reimpl_StartMission(void) {
    while (G_U8(0x0045B184u) != 0 || G_U8(0x0045B32Cu) != 0) {
        mission_sleep(0);
    }
    G_U32(0x0045D6E4u) = 0;
    G_U32(0x0045D4E0u) = 0;
    G_U32(0x0045D6D8u) = 0;
    G_U8(0x0045D4D4u) = G_U8(0x004A2F70u);

    if (G_U8(0x004A2F70u) == 0) {
        G_U32(0x004A27E8u) = G_U32(0x004A308Cu);
        G_U32(0x004A2848u) = G_U32(0x004A2F74u);
    } else {
        CALL_SRAND(G_U32(0x004A4DFCu));
        uint32_t *p = (uint32_t *)(uintptr_t)0x00477BD8u;
        for (int i = 0; i < 0x3F; ++i) p[i] = 0;
        G_U32(0x004A27E8u) = G_U32(0x004A4DBCu);
        G_U32(0x004A2848u) = G_U32(0x004A45E8u);
    }

    char *mname = (char *)(uintptr_t)(0x0045FA10u + (uint32_t)G_U8(0x004A2F6Cu) * 9u);
    int32_t rc = reimpl_LoadMission(mname);
    G_I32(0x004A27E0u) = rc;
    if (rc < 0) {
        CALL_DEBUG_BREAK();
        return 0;
    }

    G_U32(0x004A2854u) = 0;
    G_U32(0x004A2800u) = 0;
    if ((G_U32(0x00472928u) & 0x20000u) != 0) {
        uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
        uint8_t *slot = (uint8_t *)(uintptr_t)0x0048485Cu;
        while (t < (uint32_t *)(uintptr_t)0x00472738u) {
            if ((*t & 0x80000000u) != 0) {
                G_U32(0x004A2800u) = G_U32(0x004A2800u) + 1u;
                if ((*slot & 0x40u) == 0) *t &= 0x7FFFFFFFu;
                else G_U32(0x004A2854u) = G_U32(0x004A2854u) + 1u;
            }
            t += 0x2E;
            slot += 0x24;
        }
    }

    if (CALL_WALL_INIT() != 0) CALL_DEBUG_BREAK();

    G_SET_PTR(0x004A27FCu, mname);
    G_U32(0x0047A98Cu) = G_U8(0x004A2F6Du);
    G_U32(0x0047A988u) = G_U32(0x004A2F68u);
    G_U32(0x0047A990u) = G_U8(0x004A2F6Eu);

    if (CALL_GRID_BUILD() == 0) return 0;

    G_U32(0x004A27E0u) = CALL_FREEZE_INIT() & 0xFFu;
    CALL_DOOR_INIT();
    CALL_STEALER_INIT();
    CALL_OBJECTS_INIT();
    CALL_TERM_INIT();
    CALL_CA_RESET();
    CALL_AUDIO_INIT_AMB();

    for (int i = 0; i < 0x168; ++i) ((uint32_t *)(uintptr_t)0x0045BBF0u)[i] = 0;
    for (int i = 0; i < 0x186; ++i) ((uint32_t *)(uintptr_t)0x0045C190u)[i] = 0;

    G_U32(0x004A2808u) = (G_U8(0x00477CD4u) != 0) ? 1u : 0u;
    CALL_GRID_OCC();
    CALL_SCANNER_INIT();
    CALL_PAD_INIT();

    G_U8(0x0045F29Cu) = 0;
    G_U32(0x0045D4CCu) = 0;
    G_U32(0x0045D4C4u) = 0;
    G_U32(0x0045D4C8u) = 0;
    G_U8(0x004A27F4u) = 1;
    G_U32(0x0045D4C0u) = 0;
    G_U32(0x004A2850u) = reimpl_Mission_BuildAssetLoadMask();

    CALL_SYS_NOP(); CALL_DEBUG_BREAK();
    CALL_SYS_NOP(); CALL_DEBUG_BREAK();
    CALL_SYS_NOP(); CALL_DEBUG_BREAK();

    G_U32(0x0047A994u) = 0;
    G_U8(0x0045D4DCu) = 0;

    if (G_U8(0x0045D4D4u) != 0) {
        G_U32(0x00472928u) &= 0xFFFFBFFFu;
        uint32_t *f10 = (uint32_t *)(uintptr_t)0x00472030u;
        while (f10 < (uint32_t *)(uintptr_t)0x00472760u) {
            *f10 &= 0xFDFFFFFFu;
            f10 += 0x2E;
        }
        G_U32(0x004A4E04u) = G_U32(0x0047A98Cu);
        uint32_t host_slot = CALL_DPLAY_HOST_SLOT();
        ((uint32_t *)(uintptr_t)0x00472030u)[host_slot * 0x2Eu] |= 0x2000000u;
        G_SET_PTR(0x0047A9A8u, (uint32_t *)(uintptr_t)0x00472008u + host_slot * 0x2Eu);
        if (G_U32(0x004A4E04u) != host_slot) G_U8(0x0045D4DCu) = 1;

        f10 = (uint32_t *)(uintptr_t)0x00472030u;
        uint8_t *slot = (uint8_t *)(uintptr_t)0x0048485Cu;
        while (slot < (uint8_t *)(uintptr_t)0x004849C4u) {
            if ((*slot & 0x40u) != 0) {
                *f10 |= 0x30u;
                ((uint8_t *)f10)[0x5F] = 1;
                ((uint8_t *)f10)[0x60] = 1;
            }
            f10 += 0x2E;
            slot += 0x24;
        }
        if (CALL_DPLAY_CALIBRATE() != 0) return 0;
        G_U8(0x0045D4D8u) = 0;
        G_U32(0x0049C4E8u) = 0;
    }

    CALL_RESET_INPUT();
    uint32_t now = CALL_GET_TIME_MS();
    G_U32(0x0045D6C4u) = 0;
    G_U32(0x0045D6C8u) = 0;
    /* Retail 0x00414C77 stores 256 Hz Hal_GetTimeMs() in 0x0045D6C0u, while
     * HalInput_TimerCallback (0x00404810) diffs 0x0045D6C0u against 1000 Hz CRT_clock().
     * After ~7 min of play, a timer tick before Tick 1 jumps 0x0045D6C4u by minutes,
     * causing timed missions (e.g. M6) to auto-win/lose on replay. Sync to CRT_clock()
     * before arming 0x004A281Cu in live play; keep deterministic/replay bit-exact. */
    if (!g_host.deterministic && !g_host.replay_path[0]) {
        G_U32(0x0045D6C0u) = (uint32_t)((int32_t (__cdecl *)(void))SH_FN(0x00447610u))();
    } else {
        G_U32(0x0045D6C0u) = now;
    }
    G_U8(0x004A281Cu) = 1;
    G_U32(0x004A27F8u) = now;
    G_U32(0x004A282Cu) = now;
    G_U32(0x004A2820u) = now - 0xD8u;
    G_U32(0x004A27E4u) = 0x120u;
    G_U32(0x004A2824u) = now - 0x90u;
    G_U32(0x004A2828u) = now - 0x48u;
    return 1;
}
AB_WRAP_R0(0x00414930u, StartMission, uint32_t)

/* =========================================================================
 * @va 0x00414CC0 @name Mission_BuildAssetLoadMask @status VERIFIED_AB
 * ========================================================================= */
static uint32_t weapon_mask_bit(uint32_t w) {
    switch (w) {
    case 0: case 9: return 0x1000000u;
    case 1: return 0x800000u;
    case 2: return 0x200000u;
    case 3: return 0x100000u;
    case 4: return 0x80000u;
    case 5: return 0x10000u;
    case 6: return 0x20000u;
    case 7: return 0x40000u;
    case 8: return 0x400000u;
    default: return 0u;
    }
}

static uint32_t __cdecl reimpl_Mission_BuildAssetLoadMask(void) {
    uint32_t mask = 0x40000000u;
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((((uint8_t *)t)[3] & 0x80u) != 0) {
            mask |= weapon_mask_bit(t[9]);
            mask |= weapon_mask_bit(t[8]);
        }
        t += 0x2E;
    }
    uint8_t b1 = G_U8(0x00472001u);
    uint8_t b2 = G_U8(0x00472002u);
    if ((b1 & 4u) != 0)    mask |= 0x20000000u;
    if ((b1 & 8u) != 0)    mask |= 0x08000000u;
    if ((b2 & 8u) != 0)    mask |= 0x04000000u;
    if ((b2 & 0x10u) != 0) mask |= 0x02000000u;
    if ((b1 & 0x10u) != 0) mask |= 0x10000000u;
    return mask;
}
AB_WRAP_R0(0x00414CC0u, Mission_BuildAssetLoadMask, uint32_t)

/* =========================================================================
 * @va 0x00414E20 @name CoreSimAndRender @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_CoreSimAndRender(void) {
    CALL_POLL_FRAME();
    CALL_SYS_NOP();
    if (G_U32(0x0047A9A0u) != 0 && G_U8(0x0047A99Cu) == 0) {
        G_U32(0x0047A9A0u) = G_U32(0x0047A9A0u) - 1u;
    }
    CALL_SFX_UPDATE3D();
    CALL_VOICE_TICK();

    if (G_U32(0x0045D4C4u) == 0) {
        if (G_U8(0x004A281Cu) == 0) G_U32(0x0045D6C4u) += 0x53u;
        switch (G_U32(0x0047A994u) & 3u) {
        case 0: G_U8(0x004A2814u) = 0; G_U8(0x004A284Cu) = 1; G_U8(0x004A27DCu) = 1; break;
        case 1: G_U8(0x004A27DCu) = 1; G_U8(0x004A284Cu) = 0; G_U8(0x004A2814u) = 0; break;
        case 2: G_U8(0x004A27DCu) = 0; G_U8(0x004A284Cu) = 1; G_U8(0x004A2814u) = 1; break;
        case 3: G_U8(0x004A2814u) = 1; G_U8(0x004A284Cu) = 0; G_U8(0x004A27DCu) = 0; break;
        }
        CALL_AUDIO_AMB_MON();
        CALL_GRID_OCC();
        CALL_HANDLE_FLAMES();
        CALL_DOOR_HANDLE();
        CALL_POLL_FRAME();
#ifdef SH_ENHANCED
        enh_pip_poll_switch_request();
#endif
        CALL_HANDLE_TERMS();
        CALL_POLL_FRAME();
        CALL_STEALER_FLOW();
        CALL_POLL_FRAME();
        CALL_HANDLE_STEALERS();
        CALL_HANDLE_OBJECTS();
        CALL_FLAME_TICK();
        if ((G_U8(0x00472929u) & 1u) != 0) CALL_OBJECTS_HAZARD();
        CALL_WAIT_PACE(G_I32(0x0045D6D0u));
        if (G_U32(0x0049D4F0u) == 0 || G_U8(0x0047A998u) != 0) {
            if (G_I32(0x0045D6D0u) > 4) G_I32(0x0045D6D0u) = G_I32(0x0045D6D0u) - 1;
        } else if (G_U8(0x0045D4D4u) == 0 && G_I32(0x0045D6D0u) < 8) {
            G_I32(0x0045D6D0u) = G_I32(0x0045D6D0u) + 1;
        }
        CALL_CORPSE_TICK();
        CALL_GRID_OCC();
        CALL_POLL_FRAME();
        if (G_U32(0x0045D4C8u) != 4u) {
#ifdef SH_ENHANCED
            if (sh_enh_gpu_3d_active()) {
                CALL_DD_CLEAR(G_PTR(0x0045F280u), 0u);
                enh_scene_begin_hud();
                g_enh_scene.clear_color_idx = (uint8_t)G_U32(0x004A2808u);
                g_enh_scene.is_tactical_or_ca = (G_U32(0x0045D4C8u) != 0u) ? 1 : 0;
            } else {
                CALL_DD_CLEAR(G_PTR(0x0045F280u), G_U32(0x004A2808u));
            }
#else
            CALL_DD_CLEAR(G_PTR(0x0045F280u), G_U32(0x004A2808u));
#endif
            CALL_DD_LOCK(G_PTR(0x0045F280u), (void *)0x0049EAE0u);
            G_U32(0x0049CA20u) = G_U32(0x0049EB04u);
            CALL_RASTER_DESC((void *)0x0049CA20u);
            CALL_DRAW_MAIN((void *)0x0049CA20u);
            CALL_DRAW_FP_WEAPONS();
            CALL_DD_UNLOCK(G_PTR(0x0045F280u), (void *)0x0049EAE0u);
        }
        CALL_OBJ_EVAL();
    } else {
        CALL_WAIT_PACE(G_I32(0x0045D6D0u));
        if (G_U32(0x0049D4F0u) == 0 || G_U8(0x0047A998u) != 0) {
            if (G_U8(0x0045D4D4u) == 0 && G_I32(0x0045D6D0u) > 4) G_I32(0x0045D6D0u) = G_I32(0x0045D6D0u) - 1;
        } else if (G_U8(0x0045D4D4u) == 0 && G_I32(0x0045D6D0u) < 7) {
            G_I32(0x0045D6D0u) = G_I32(0x0045D6D0u) + 1;
        }
    }

    if (G_U8(0x004A27F4u) != 0) {
        CALL_DD_BLT(G_PTR(0x0045F280u), G_PTR(0x0045F288u));
    }
    CALL_TACT_SCANNER();
    CALL_FREEZE_DRAW();
    CALL_POLL_FRAME();

    if ((G_U8(0x0047292Bu) & 0x80u) != 0) {
        reimpl_Mission_UpdateSelfDestructBlast(G_U32(0x0045D4E0u));
        G_U32(0x0045D4E0u) = G_U32(0x0045D4E0u) + 1u;
        if (G_U32(0x0045D4E0u) == 7u && G_PTR(0x0047A9A4u) != NULL) {
            CALL_TERM_KILL((uint32_t *)G_PTR(0x0047A9A4u), 0);
        }
    }

    if (G_U8(0x004A4F34u) != 0 || G_U8(0x004A4E90u) != 0) {
        WaitForSingleObject((HANDLE)G_PTR(0x004A4EA4u), INFINITE);
        if (G_U8(0x004A4E90u) != 0) {
            G_U8(0x004A4E90u) = 0;
            G_U8(0x004A4F34u) = 1;
        }
        CALL_DD_LOCK(G_PTR(0x0045F280u), (void *)0x0049EAE0u);
        CALL_DRAW_CURSOR(-1, -1, (G_I32(0x0045A8DCu) >> 16) - 3, (G_I32(0x0045A8E0u) >> 16) - 3, (uint8_t *)G_PTR(0x0049EB04u));
        CALL_DD_UNLOCK(G_PTR(0x0045F280u), (void *)0x0049EAE0u);
    }
    CALL_DEBUG_HUD();
    return 1;
}
AB_WRAP_R0(0x00414E20u, CoreSimAndRender, uint32_t)

/* =========================================================================
 * @va 0x00415160 @name Mission_PostFrameAndModeCheck @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_Mission_PostFrameAndModeCheck(void) {
    uint32_t ddsd[27];
    if (G_U8(0x004A4F34u) != 0) {
        ReleaseSemaphore((HANDLE)G_PTR(0x004A4EA4u), 1, NULL);
    }
    if ((G_U8(0x004734B9u) & 2u) != 0) {
        reimpl_Mission_EnterPauseMenu();
        return 1;
    }

    if (G_U8(0x004A27F4u) != 0) {
        if ((G_U8(0x00472928u) & 4u) == 0) {
            CALL_ORDERS_INIT_ALL();
        } else {
            G_U32(0x0045A318u) = 5u;
            G_U32(0x004604D0u) = 7u;
            G_U32(0x0047B020u) = 4u;
            G_U32(0x0045D4C8u) = 2u;
            G_U32(0x00483EA8u) = 7u;
            G_U32(0x0047AFA4u) = 0x600000u;
            G_U32(0x0047AF84u) = 0;
            G_U8(0x0047A998u) = 1;
            G_U32(0x0045A31Cu) = 1u;
            G_U32(0x0045D4C0u) = 1u;
            G_U32(0x0045D4C4u) = 1u;
            CALL_TACT_OPEN();
            G_U32(0x004604D0u) = 7u;
            CALL_SHOW_CURSOR();
            CALL_TACT_HELP();
        }
        G_U8(0x004A27F4u) = 0;
    }

    if (G_U32(0x0045D4C8u) != 0) {
        uint32_t shade = G_U32(0x00483EA8u);
#ifdef SH_ENHANCED
        if (sh_enh_gpu_3d_active() && g_enh_scene.has_3d_frame) {
            g_enh_scene.dim_factor = (float)shade / 7.0f;
            g_enh_scene.is_tactical_or_ca = 1;
            CALL_DD_CLEAR(G_PTR(0x0045F280u), 0u);
            enh_scene_begin_hud();
        } else
#endif
        if (shade == 7u) {
            CALL_DD_BLT(G_PTR(0x0045F288u), G_PTR(0x0045F280u));
        } else if (shade == 0) {
            CALL_DD_CLEAR(G_PTR(0x0045F280u), 0);
        } else {
            CALL_DD_LOCK(G_PTR(0x0045F288u), ddsd);
            CALL_DD_LOCK(G_PTR(0x0045F280u), (void *)0x0049EAE0u);
            G_U32(0x0049CA20u) = G_U32(0x0049EB04u);
            CALL_RASTER_DESC((void *)0x0049CA20u);
            uint8_t *cel = (uint8_t *)G_PTR(0x004A271Cu);
            *(uint32_t *)(cel + 0x24) = ddsd[9];
            CALL_CEL_SHADE8(cel, (int32_t)shade);
            CALL_DRAW_CEL(cel, 2, 0);
            CALL_DD_UNLOCK(G_PTR(0x0045F280u), (void *)0x0049EAE0u);
            CALL_DD_UNLOCK(G_PTR(0x0045F288u), ddsd);
        }
    }

    uint8_t *player = (uint8_t *)G_PTR(0x0047A9A4u);
    if (player != NULL && (player[2] & 0x80u) != 0) {
        player[0x30] = 7;
        reimpl_Mission_StartDeathStaticEffect();
    }
    if (G_U32(0x00472D44u) == 0) {
        G_U8(0x0045F29Cu) = 1;
        G_U32(0x0045D6E4u) = 0x400u;
    }
    if (G_U8(0x0045F29Cu) != 0) {
        reimpl_Mission_StartFadeOut();
        G_U8(0x0045F29Cu) = 0;
    }
    return 1;
}
AB_WRAP_R0(0x00415160u, Mission_PostFrameAndModeCheck, uint32_t)

/* =========================================================================
 * @va 0x00415370 @name Mission_ShutdownAndDebrief @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_ShutdownAndDebrief(void) {
#ifdef SH_ENHANCED
    enh_scene_clear_3d();
#endif
    G_U8(0x0045F29Cu) = 1;
    if (G_U8(0x0047A99Cu) != 0) CALL_CA_END();
    CALL_SFX_STOP_ALL();
    CALL_VOICE_DEBRIEF(G_U32(0x0045D6E4u));
    while (G_U8(0x0045B184u) != 0) mission_sleep(0);
    reimpl_Mission_RecordDebriefStats();
    CALL_PAD_SHUTDOWN();
    CALL_AUDIO_KILL_AMB();
    CALL_TGV_STOP();
    if (G_U8(0x0045D4D4u) != 0) CALL_DPLAY_SHUTDOWN();
}
AB_WRAP_V0(0x00415370u, Mission_ShutdownAndDebrief)

/* =========================================================================
 * @va 0x004154C0 @name LoadMission @status VERIFIED_AB
 * ========================================================================= */
static int32_t __cdecl reimpl_LoadMission(char *name) {
#ifdef SH_ENHANCED
    if (sh_enh_enabled() && enh_extras_has_override()) {
        int ov = enh_extras_load_override((void *)(uintptr_t)0x00460500u);
        if (ov < 0) return -1;
        if (ov > 0) {
            /* Unlock squad switching on hidden/cut/custom maps so all Terminators are playable. */
            G_U32(0x00472928u) |= 0x4000u;
            /* When playtesting an MP Co-op/Deathmatch custom map solo, clear the MP lobby-slot
             * filter bit (0x20000) so StartMission does not deactivate every Terminator. */
            if (G_U8(0x0045D4D4u) == 0u) {
                G_U32(0x00472928u) &= ~0x00020000u;
            }
            reimpl_ScaleMissionDifficulty(G_I32(0x004A27E8u));
            return 0;
        }
    }
#endif
    char path[80];
    snprintf(path, sizeof(path), "%s%s%s",
             (const char *)(uintptr_t)0x0045D82Cu, name, (const char *)(uintptr_t)0x0045D824u);
    uint32_t sz = 0;
    void *buf = CALL_FF_LOAD(path, &sz, 0x40000000u);
    if (!buf || sz != 0x1242Cu) return -1;
    memcpy((void *)(uintptr_t)0x00460500u, buf, 0x1242Cu);
    CALL_MEM_FREE(buf);
    if (name[0] == 'C' && name[1] == 'M' && name[2] == 'P') {
        G_U32(0x00472928u) &= 0xFFFFBFFFu;
    } else {
        G_U32(0x00472928u) |= 0x4000u;
    }
    reimpl_ScaleMissionDifficulty(G_I32(0x004A27E8u));
    return 0;
}
AB_WRAP_R1(0x004154C0u, LoadMission, int32_t, char *)

/* =========================================================================
 * @va 0x00415610 @name ScaleMissionDifficulty @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_ScaleMissionDifficulty(int32_t diff) {
    int32_t inv = 0x280 - diff;
    int32_t fwd = (diff + 0x180) * 0x80;
    G_I32(0x004717D0u) = (G_I32(0x004717D0u) * inv * 0x80 + 0x8000) >> 16;
    G_I32(0x004717D4u) = (G_I32(0x004717D4u) * fwd + 0x8000) >> 16;
    G_I32(0x004717DCu) = (G_I32(0x004717DCu) * fwd + 0x8000) >> 16;
    G_I32(0x004717D8u) = (G_I32(0x004717D8u) * fwd + 0x8000) >> 16;
    G_I32(0x00460504u) = (G_I32(0x00460504u) * inv * 0x80 + 0x8000) >> 16;
    G_I32(0x00460508u) = (G_I32(0x00460508u) * fwd + 0x8000) >> 16;
    G_I32(0x004A3DFCu) = (inv * 0xC80) >> 16;
    G_I32(0x004A3DACu) = (inv * 0xA00) >> 16;
    G_I32(0x004A3DECu) = (inv * 0x500) >> 16;
}
AB_WRAP_V1(0x00415610u, ScaleMissionDifficulty, int32_t)

/* =========================================================================
 * @va 0x00415760 @name Mission_StartDeathStaticEffect @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_StartDeathStaticEffect(void) {
#ifdef SH_ENHANCED
    int enh_death = (sh_enh_gpu_3d_active() && g_enh_scene.has_3d_frame) ? 1 : 0;
    if (!enh_death) {
        enh_scene_clear_3d();
    }
#endif
    CALL_AUDIO_PLAY3D(0x21, 0x78, 0, 0, 0x7200, 0);
    G_U32(0x0049BA4Cu) = 0;
    CALL_CEL_NOP1();
    CALL_DD_BLT(G_PTR(0x0045F280u), G_PTR(0x0045F288u));

    int32_t bands = (int32_t)((CALL_RAND_FAST() & 3u) + 3u);
    G_I32(0x004A2818u) = bands;
    int32_t *base = (int32_t *)(uintptr_t)0x004A2760u;
    int32_t *end = base + bands * 5;
    G_SET_PTR(0x004A2838u, end);
    G_I32(0x004A2830u) = 0;
    G_SET_PTR(0x004A2750u, base);
    int32_t bh = 0xF0 / bands;
    G_I32(0x004A280Cu) = bh;
    G_I32(0x004A2834u) = bh >> 1;

    int32_t *p = base;
    while (p < end) {
        p[0] = G_I32(0x004A2830u);
        G_I32(0x004A2830u) += bh;
        p[1] = G_I32(0x004A2830u) - 1;
        int32_t cy = (int32_t)(CALL_RAND_FAST() & 7u) + G_I32(0x004A2834u) - 4;
        if (cy < (bh >> 1)) cy = bh >> 1;
        if (cy > 0xEF - (bh >> 1)) cy = 0xEF - (bh >> 1);
        p[2] = cy;
        G_I32(0x004A2834u) += bh;
        int32_t vel = (int32_t)(CALL_RAND_FAST() & 7u) - 4;
        if (vel >= 0) vel += 1;
        p[3] = vel;
        p[4] = (int32_t)((CALL_RAND_FAST() & 1u) + 1u);
        p += 5;
        G_SET_PTR(0x004A2750u, p);
    }
#ifdef SH_ENHANCED
    if (enh_death) {
        g_enh_scene.death_static_active = 1;
        g_enh_scene.death_static_need_snap = 1;
        g_enh_scene.death_static_tick = 0;
        g_enh_scene.death_band_count = (bands > ENH_MAX_DEATH_BANDS) ? ENH_MAX_DEATH_BANDS : bands;
        g_enh_scene.death_band_height = bh;
        for (int bi = 0; bi < g_enh_scene.death_band_count; ++bi) {
            g_enh_scene.death_bands[bi].y_start  = base[bi * 5 + 0];
            g_enh_scene.death_bands[bi].y_end    = base[bi * 5 + 1];
            g_enh_scene.death_bands[bi].center_y = base[bi * 5 + 2];
            g_enh_scene.death_bands[bi].step     = base[bi * 5 + 4];
        }
    }
#endif
    G_U32(0x0045D4CCu) = 2u;
}
AB_WRAP_V0(0x00415760u, Mission_StartDeathStaticEffect)

/* =========================================================================
 * @va 0x004158D0 @name Mission_UpdateDeathStaticEffect @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_UpdateDeathStaticEffect(void) {
    uint32_t ddsd_dst[27], ddsd_src[27];
#ifdef SH_ENHANCED
    g_enh_scene.shake_x = 0.0f;
    g_enh_scene.shake_y = 0.0f;
#endif
    if (G_I32(0x004A2818u) != 0) {
        CALL_DD_LOCK(G_PTR(0x0045F280u), ddsd_dst);
        CALL_DD_LOCK(G_PTR(0x0045F288u), ddsd_src);
        int32_t *p = (int32_t *)(uintptr_t)0x004A2760u;
        int32_t *end = (int32_t *)G_PTR(0x004A2838u);
        G_SET_PTR(0x004A2750u, p);
        int32_t bh = G_I32(0x004A280Cu);
        while (p < end) {
            int32_t step = p[4];
            if (step != 0) {
                if (step < bh) {
                    int32_t sy = (step >> 1) + p[0];
                    int32_t dy = p[2] - ((bh / step) >> 1);
                    while (sy <= p[1]) {
                        reimpl_Mission_DistortScanlineStatic(sy, dy, step >> 2, (int32_t)ddsd_dst[9], (int32_t)ddsd_src[9]);
                        dy++;
                        sy += step;
                    }
                    G_I32(0x004A2830u) = sy;
                    G_I32(0x004A2834u) = dy;
                    p[2] += p[3];
                    p[4] = step + 1;
                } else {
                    p[4] = 0;
                    G_I32(0x004A2818u) = G_I32(0x004A2818u) - 1;
                }
            }
            p += 5;
            G_SET_PTR(0x004A2750u, p);
        }
#ifdef SH_ENHANCED
        if (g_enh_scene.death_static_active) {
            int32_t *base = (int32_t *)(uintptr_t)0x004A2760u;
            g_enh_scene.death_static_tick++;
            for (int bi = 0; bi < g_enh_scene.death_band_count; ++bi) {
                g_enh_scene.death_bands[bi].y_start  = base[bi * 5 + 0];
                g_enh_scene.death_bands[bi].y_end    = base[bi * 5 + 1];
                g_enh_scene.death_bands[bi].center_y = base[bi * 5 + 2];
                g_enh_scene.death_bands[bi].step     = base[bi * 5 + 4];
            }
        }
#endif
        CALL_DD_UNLOCK(G_PTR(0x0045F288u), ddsd_src);
        CALL_DD_UNLOCK(G_PTR(0x0045F280u), ddsd_dst);
        reimpl_Mission_ApplyScreenShake();
        CALL_WAIT_PACE(3);
        return;
    }

#ifdef SH_ENHANCED
    g_enh_scene.death_static_active = 0;
#endif
    if (CALL_TERM_SWITCH_ALIVE() == 0) {
#ifdef SH_ENHANCED
        enh_scene_clear_3d();
#endif
        G_U8(0x0045F29Cu) = 1;
        G_U32(0x0045D4CCu) = 4u;
        G_U32(0x0045D6E4u) = ((G_U8(0x00472929u) & 0x40u) != 0 && G_I32(0x00472D48u) > 1) ? 0x400u : 0x100u;
    } else {
        G_U32(0x0047AF78u) = 0;
        G_U32(0x0045D4CCu) = 0;
    }
}
AB_WRAP_V0(0x004158D0u, Mission_UpdateDeathStaticEffect)

/* =========================================================================
 * @va 0x00415AB0 @name Mission_DistortScanlineStatic @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_DistortScanlineStatic(
    int32_t src_y, int32_t dst_y, int32_t gap, int32_t dst_fb, int32_t src_fb)
{
    if (src_y < 0 || src_y >= 0xF0 || dst_y < 0 || dst_y >= 0xF0) return;
    uint8_t *src = (uint8_t *)(uintptr_t)(src_fb + src_y * 0x140);
    uint8_t *dst = (uint8_t *)(uintptr_t)(dst_fb + dst_y * 0x140);
    int32_t rem = 0x140;
    while (rem != 0) {
        int32_t run = (int32_t)((CALL_RAND_FAST() & 0x1Fu) + 0x10u);
        if (run > rem) run = rem;
        rem -= run;
        for (int32_t i = 0; i < run; ++i) {
            dst[0] = src[0];
            dst[1] = src[1];
            src += 2;
            dst += 2;
        }
        int32_t g = (gap > 0x10) ? 0x10 : gap;
        if (g > rem) g = rem;
        rem -= g;
        if (g != 0) {
            src += g * 2;
            for (int32_t i = 0; i < g; ++i) {
                dst[0] = 1;
                dst[1] = 1;
                dst += 2;
            }
        }
    }
}
AB_WRAP_V5(0x00415AB0u, Mission_DistortScanlineStatic, int32_t, int32_t, int32_t, int32_t, int32_t)

/* =========================================================================
 * @va 0x00415B60 @name Mission_UpdateSelfDestructBlast @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_UpdateSelfDestructBlast(uint32_t step) {
    uint32_t frame_idx;
    if (step == 0) {
        CALL_CEL_NOP1();
        CALL_GRID_SETBITS((void *)0x00460518u, 2u);
        CALL_DD_CLEAR(G_PTR(0x0045F280u), 1u);
        CALL_AUDIO_PLAY3D(0, 200, 0, 0, 0x7C00, 0);
        CALL_AUDIO_PLAY3D(9, 200, 0, 0, 0x7C00, 0);
        frame_idx = 0;
    } else {
        frame_idx = step & 7u;
    }

    uint32_t *victim = NULL;
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u;
    while (t < (uint32_t *)(uintptr_t)0x00472738u) {
        if ((*t & 0x80800000u) == 0x80000000u &&
            (G_U8(0x0045D4D4u) != 0 || t != (uint32_t *)G_PTR(0x0047A9A4u))) {
            victim = t;
        }
        t += 0x2E;
    }
    if (victim != NULL) CALL_TERM_KILL(victim, 0);

    CALL_DD_LOCK(G_PTR(0x0045F280u), (void *)0x0049EAE0u);
    G_U32(0x0049CA20u) = G_U32(0x0049EB04u);
    CALL_RASTER_DESC((void *)0x0049CA20u);

    int32_t *quad = (int32_t *)(uintptr_t)0x0045D700u;
    while (quad < (int32_t *)(uintptr_t)0x0045D780u) {
        void *cel = (void *)(uintptr_t)((const uint32_t *)(uintptr_t)0x0049CB40u)[(frame_idx & 3u) * 2u];
        frame_idx = (frame_idx & 3u) + 1u;
        CALL_MAP_QUAD(cel, quad);
#ifdef SH_ENHANCED
        if (sh_enh_gpu_3d_active() && g_enh_scene.has_3d_frame) {
            enh_scene_push_overlay((const uint32_t *)cel,
                                   (float)quad[0], (float)quad[1],
                                   (float)quad[4], (float)quad[5],
                                   0, ENH_OV_FULL_STRETCH, 0);
        } else {
            CALL_DRAW_CEL(cel, 1, 0);
        }
#else
        CALL_DRAW_CEL(cel, 1, 0);
#endif
        quad += 8;
    }
    CALL_DD_UNLOCK(G_PTR(0x0045F280u), (void *)0x0049EAE0u);
}
AB_WRAP_V1(0x00415B60u, Mission_UpdateSelfDestructBlast, uint32_t)

/* =========================================================================
 * @va 0x00415C90 @name Mission_ApplyScreenShake @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_ApplyScreenShake(void) {
    if (G_I32(0x0045D6D8u) == 0) return;
    if (G_U32(0x0047B020u) != 0) {
        G_I32(0x0045D6D8u) = 0;
        return;
    }
    int32_t idx = G_I32(0x0045D6D8u) - 1;
    G_I32(0x0045D6D8u) = (idx > 0x0B) ? 0x0B : idx;

    uint32_t amp = ((const uint32_t *)(uintptr_t)0x0045D780u)[idx];
    uint32_t half = amp >> 1;
    int32_t quad[8];
    quad[0] = (int32_t)(half - (CALL_RAND_FAST() & amp));
    quad[1] = (int32_t)(half - (CALL_RAND_FAST() & amp));
    quad[2] = (int32_t)(half - (CALL_RAND_FAST() & amp)) + 0x13F;
    quad[3] = (int32_t)(half - (CALL_RAND_FAST() & amp));
    quad[4] = (int32_t)(half - (CALL_RAND_FAST() & amp)) + 0x13F;
    quad[5] = (int32_t)(half - (CALL_RAND_FAST() & amp)) + 0xEF;
    quad[6] = (int32_t)(half - (CALL_RAND_FAST() & amp));
    quad[7] = (int32_t)(half - (CALL_RAND_FAST() & amp)) + 0xEF;

#ifdef SH_ENHANCED
    if (sh_enh_gpu_3d_active() && (g_enh_scene.has_3d_frame || g_enh_scene.death_static_active)) {
        float avg_dx = 0.25f * (float)(quad[0] + (quad[2] - 0x13F) + (quad[4] - 0x13F) + quad[6]);
        float avg_dy = 0.25f * (float)(quad[1] + quad[3] + (quad[5] - 0xEF) + (quad[7] - 0xEF));
        g_enh_scene.shake_x = avg_dx / 160.0f;
        g_enh_scene.shake_y = -avg_dy / 120.0f;
        CALL_CEL_NOP1();
        return;
    }
#endif

    uint32_t ddsd[27];
    CALL_DD_LOCK(G_PTR(0x0045F280u), ddsd);
    G_U32(0x0049CA20u) = ddsd[9];
    CALL_RASTER_DESC((void *)0x0049CA20u);
    void *cel = G_PTR(0x004A2724u);
    CALL_CEL_PIX(cel, ddsd[9], 0);
    CALL_MAP_QUAD(cel, quad);
    CALL_CEL_BLEND18(cel);
    CALL_DRAW_CEL(cel, 0, 0);
    CALL_DD_UNLOCK(G_PTR(0x0045F280u), ddsd);
    CALL_CEL_NOP1();
}
AB_WRAP_V0(0x00415C90u, Mission_ApplyScreenShake)

/* =========================================================================
 * @va 0x00415E10 @name Mission_RecordDebriefStats @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_RecordDebriefStats(void) {
    CALL_TERM_SERIALIZE((void *)0x004A2E50u);
    CALL_OBJ_SAVE_STATE(0x004A2E50u);
    G_U32(0x004A2FF0u) = G_U32(0x0045D6E4u);
    G_U32(0x004A2FF4u) = G_U32(0x0045D6C4u) / 1000u;
    G_U32(0x004A2FD8u) = G_U32(0x0045D110u);
    G_U32(0x004A2FDCu) = G_U32(0x0045D114u);
    G_U32(0x004A2FE0u) = G_U32(0x0045D118u);
    G_U32(0x004A2FE4u) = G_U32(0x0045D11Cu);
    G_U32(0x004A2FE8u) = G_U32(0x0045D120u);
    G_U32(0x004A2FECu) = G_U32(0x00472D48u);
}
AB_WRAP_V0(0x00415E10u, Mission_RecordDebriefStats)

/* =========================================================================
 * @va 0x00415FA0 @name Mission_EnterPauseMenu @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_EnterPauseMenu(void) {
    CALL_INPUT_NOP();
    CALL_DD_COPY_SCR(G_PTR(0x0045F284u));
    G_U8(0x0045D4D0u) = 0;
    G_U32(0x004A27ECu) = G_U32(0x0045D4C4u);
    G_U32(0x0045D4C4u) = 1u;
    G_U32(0x0045D4CCu) = 1u;
}
AB_WRAP_V0(0x00415FA0u, Mission_EnterPauseMenu)

/* =========================================================================
 * @va 0x00415FE0 @name Mission_UpdatePauseMenu @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_UpdatePauseMenu(void) {
    uint32_t ddsd[27];
#ifdef SH_ENHANCED
    if (sh_enh_gpu_3d_active() && g_enh_scene.has_3d_frame) {
        g_enh_scene.dim_factor = 0.50f;
        g_enh_scene.hud_dim = 1.0f;
        g_enh_scene.is_tactical_or_ca = 1;
        CALL_DD_CLEAR(G_PTR(0x0045F280u), 0u);
        enh_scene_begin_hud();
    } else {
        CALL_DD_BLT(G_PTR(0x0045F284u), G_PTR(0x0045F280u));
    }
#else
    CALL_DD_BLT(G_PTR(0x0045F284u), G_PTR(0x0045F280u));
#endif
#ifdef SH_ENHANCED
    if (sh_enh_enabled() && G_U8(0x0045D4D4u) == 0 && (G_U32(0x004734B8u) & 0x200u) != 0) {
        /* Pressing Pause/Back again cleanly resumes the mission. */
        CALL_INPUT_NOP();
        G_U32(0x0045D4C4u) = G_U32(0x004A27ECu);
        G_U32(0x0047AF78u) = 0;
        G_U32(0x0045D4CCu) = 0;
        return;
    }
#endif
    if ((G_U32(0x004734B8u) & 0x400u) == 0) {
        uint8_t sel = ((G_U32(0x004734B8u) & 0x88u) != 0) ? 0u : G_U8(0x0045D4D0u);
        if ((G_U32(0x004734B8u) & 0x110u) != 0) sel = 1u;
        G_U8(0x0045D4D0u) = sel;
        void *cel = G_PTR(0x00483EB8u);
        if (sel == 0) {
            CALL_CEL_PLUT(cel, 2, 0x75u);
            CALL_CEL_PLUT(cel, 0x0E, 0x0Eu);
        } else {
            CALL_CEL_PLUT(cel, 2, 2u);
            CALL_CEL_PLUT(cel, 0x0E, 0x75u);
        }
        CALL_DD_LOCK(G_PTR(0x0045F280u), ddsd);
        G_U32(0x0049CA20u) = ddsd[9];
        CALL_RASTER_DESC((void *)0x0049CA20u);
        CALL_DRAW_CEL(cel, 2, 0);
        CALL_DD_UNLOCK(G_PTR(0x0045F280u), ddsd);
        return;
    }

    CALL_INPUT_NOP();
    if (G_U8(0x0045D4D0u) != 0) {
        reimpl_Mission_StartFadeOut();
        G_U32(0x0045D6E4u) = ((G_U8(0x004A2848u) & 8u) != 0) ? 0x800u : 1u;
    } else {
        G_U32(0x0045D4C4u) = G_U32(0x004A27ECu);
        G_U32(0x0047AF78u) = 0;
        G_U32(0x0045D4CCu) = 0;
    }
}
AB_WRAP_V0(0x00415FE0u, Mission_UpdatePauseMenu)

/* =========================================================================
 * @va 0x00416280 @name Mission_StartFadeOut @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_StartFadeOut(void) {
#ifdef SH_ENHANCED
    g_enh_scene.death_static_active = 0;
    if (sh_enh_gpu_3d_active() && g_enh_scene.has_3d_frame) {
        g_enh_scene.fade_out_active = 1;
    }
#endif
    G_U32(0x0045D4CCu) = 3u;
    G_U32(0x004A2804u) = 0x1Fu;
    CALL_DD_BLT(G_PTR(0x0045F280u), G_PTR(0x0045F288u));
}
AB_WRAP_V0(0x00416280u, Mission_StartFadeOut)

/* =========================================================================
 * @va 0x004162B0 @name Mission_UpdateFadeOut @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_UpdateFadeOut(void) {
#ifdef SH_ENHANCED
    if (sh_enh_gpu_3d_active() && g_enh_scene.has_3d_frame) {
        float f = (float)G_U32(0x004A2804u) / 31.0f;
        g_enh_scene.dim_factor = f;
        g_enh_scene.hud_dim = f;
        g_enh_scene.fade_out_active = 1;
    } else
#endif
    {
        uint32_t ddsd_src[27], ddsd_dst[27];
        CALL_DD_LOCK(G_PTR(0x0045F288u), ddsd_src);
        CALL_DD_LOCK(G_PTR(0x0045F280u), ddsd_dst);
        G_U32(0x0049CA20u) = ddsd_dst[9];
        CALL_RASTER_DESC((void *)0x0049CA20u);
        uint8_t *cel = (uint8_t *)G_PTR(0x004A271Cu);
        *(uint32_t *)(cel + 0x24) = ddsd_src[9];
        CALL_CEL_SHADE32(cel, G_I32(0x004A2804u));
        CALL_DRAW_CEL(cel, 2, 0);
        CALL_DD_UNLOCK(G_PTR(0x0045F280u), ddsd_dst);
        CALL_DD_UNLOCK(G_PTR(0x0045F288u), ddsd_src);
    }

    if (G_U32(0x004A2804u) == 0) {
        G_U8(0x0045F29Cu) = 1;
        G_U32(0x0045D4CCu) = 4u;
    } else {
        G_U32(0x004A2804u) = G_U32(0x004A2804u) - 1u;
    }
}
AB_WRAP_V0(0x004162B0u, Mission_UpdateFadeOut)

/* =========================================================================
 * @va 0x0041A750 @name Campaign_AdvanceMissionAndRoster @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Campaign_AdvanceMissionAndRoster(uint32_t *camp, uint32_t flags, int8_t skip_opt) {
    uint32_t cur_m = camp[0x47] & 0xFFu;
    const uint32_t *mtbl = (const uint32_t *)(uintptr_t)0x0045FC88u;
    if ((mtbl[cur_m] & 1u) != 0 && (flags & 8u) == 0) {
        uint32_t *dead_mask = camp + 0x46;
        for (uint32_t *e = camp; e < dead_mask; e += 7) {
            if ((e[2] & 0xC0u) == 0) {
                uint8_t nid = ((uint8_t *)e)[0x0F];
                *dead_mask |= (1u << (nid & 0x1Fu));
                e[6] = (uint32_t)CALL_RAND() & 3u;
                uint8_t next_id = (uint8_t)(nid + 5u);
                if (next_id > 0x1Bu) {
                    next_id = (uint8_t)(nid - 0x14u);
                    if (next_id > 4u) next_id = (uint8_t)(nid - 0x19u);
                }
                ((uint8_t *)e)[0x0F] = next_id;
                for (uint32_t *p = camp; p < dead_mask; p += 7) {
                    if (p != e && ((uint8_t *)p)[0x0F] == ((uint8_t *)e)[0x0F]) {
                        uint8_t c = ((uint8_t *)e)[0x0F];
                        uint8_t n2 = (uint8_t)(c + 5u);
                        if (n2 > 0x1Bu) {
                            n2 = (uint8_t)(c - 0x14u);
                            if (n2 > 4u) n2 = (uint8_t)(c - 0x19u);
                        }
                        ((uint8_t *)e)[0x0F] = n2;
                    }
                }
            } else {
                int32_t xp = ((int32_t)e[4] >> 4) + 1 + (int32_t)e[6];
                if (xp > 0x1F) xp = 0x1F;
                e[6] = (uint32_t)xp;
            }
        }
    }

    uint8_t next_m = (uint8_t)((camp[0x47] & 0xFFu) + 1u);
    ((uint8_t *)(camp + 0x47))[0] = next_m;
    if (skip_opt != 0) {
        while ((mtbl[next_m] & 0x8000u) != 0) {
            next_m = (uint8_t)(next_m + 1u);
            ((uint8_t *)(camp + 0x47))[0] = next_m;
        }
    }
    if ((mtbl[next_m] & 0x4000u) != 0) {
        for (uint32_t *e = camp + 0x23; e < camp + 0x46; e += 7) {
            ((uint8_t *)(e + 2))[0] |= 0xA0u;
        }
    }
    if ((flags & 8u) != 0) camp[0x49] |= 0x800u;
    if ((mtbl[cur_m] & 0x10u) != 0 && CALL_CAMP_SAVE(camp) == 0) {
        camp[0x49] |= 0x800u;
    }
}

static AbSlot *s_ab_Campaign_AdvanceMissionAndRoster;
static void __cdecl ab_Campaign_AdvanceMissionAndRoster(uint32_t *camp, uint32_t flags, int8_t skip_opt) {
    int full = 0;
    if (!ab_enter(s_ab_Campaign_AdvanceMissionAndRoster, &full)) {
        reimpl_Campaign_AdvanceMissionAndRoster(camp, flags, skip_opt);
        return;
    }
    ab_track_ptr(camp, 0x130u);
    ab_before_orig(s_ab_Campaign_AdvanceMissionAndRoster, full);
    ((void (__cdecl *)(uint32_t *, uint32_t, int8_t))0x0041A750u)(camp, flags, skip_opt);
    ab_after_orig(s_ab_Campaign_AdvanceMissionAndRoster, full);
    reimpl_Campaign_AdvanceMissionAndRoster(camp, flags, skip_opt);
    ab_after_reimpl(s_ab_Campaign_AdvanceMissionAndRoster, full, 0, 0);
}

/* =========================================================================
 * @va 0x0041A9C0 @name Mission_FormatLaunchArgs @status VERIFIED_AB
 * ========================================================================= */
static void __cdecl reimpl_Mission_FormatLaunchArgs(int32_t camp) {
    char mode_str[2];
    mode_str[0] = (char)G_U8(0x0045FE68u);
    mode_str[1] = (char)G_U8(0x0045FE69u);
    const char *mname = (const char *)(uintptr_t)(0x0045FA10u + (uint32_t)*(uint8_t *)(uintptr_t)(camp + 0x11C) * 9u);
    uint32_t p_term = *(uint8_t *)(uintptr_t)(camp + 0x11D);
    uint32_t p_grp  = *(uint8_t *)(uintptr_t)(camp + 0x11E);
    uint32_t alive  = (~*(uint32_t *)(uintptr_t)(camp + 0x118)) & 0x7FFFFFFu;
    int32_t  diff   = *(int32_t *)(uintptr_t)(camp + 0x124);
    char *dst = (char *)(uintptr_t)(camp + 0x1A8);
    if (*(uint8_t *)(uintptr_t)(camp + 0x120) != 0) {
        if (*(uint8_t *)(uintptr_t)(camp + 0x121) != 0) mode_str[0] = 'S';
        sprintf(dst, (const char *)(uintptr_t)0x0045FEC0u,
                mname, p_term, p_grp, alive, diff, mode_str, (uint32_t)*(uint8_t *)(uintptr_t)(camp + 0x122));
    } else {
        sprintf(dst, (const char *)(uintptr_t)0x0045FEB0u,
                mname, p_term, p_grp, alive, diff);
    }
}

static AbSlot *s_ab_Mission_FormatLaunchArgs;
static void __cdecl ab_Mission_FormatLaunchArgs(int32_t camp) {
    int full = 0;
    if (!ab_enter(s_ab_Mission_FormatLaunchArgs, &full)) {
        reimpl_Mission_FormatLaunchArgs(camp);
        return;
    }
    ab_track_ptr((void *)(uintptr_t)(camp + 0x1A8), 0x80u);
    ab_before_orig(s_ab_Mission_FormatLaunchArgs, full);
    ((void (__cdecl *)(int32_t))0x0041A9C0u)(camp);
    ab_after_orig(s_ab_Mission_FormatLaunchArgs, full);
    reimpl_Mission_FormatLaunchArgs(camp);
    ab_after_reimpl(s_ab_Mission_FormatLaunchArgs, full, 0, 0);
}

/* =========================================================================
 * @va 0x0042A830 @name MissionFrameLoop @status VERIFIED_AB
 * ========================================================================= */
static uint32_t __cdecl reimpl_MissionFrameLoop(void) {
    uint32_t ddsd_prim[27], ddsd_back[27], ddsd_prim2[27];
    if (G_U8(0x0045D4D4u) != 0 && G_U8(0x0045D4D8u) == 0) {
        CALL_DPLAY_BEGIN_TICK(G_U32(0x0047A994u));
    }
    oracle_sample_input();

    switch (G_U32(0x0045D4CCu)) {
    case 0:
        reimpl_CoreSimAndRender();
        reimpl_Mission_ApplyScreenShake();
        break;
    case 1:
        reimpl_Mission_UpdatePauseMenu();
        break;
    case 2:
        CALL_DD_CLEAR(G_PTR(0x0045F280u), 0);
        reimpl_Mission_UpdateDeathStaticEffect();
        break;
    case 3:
        reimpl_Mission_UpdateFadeOut();
        break;
    case 5:
        CALL_NET_UPDATE_WAIT();
        break;
    }

    int32_t locked = CALL_DD_LOCK(G_PTR(0x0045F27Cu), ddsd_prim);
    uint32_t prim_ptr = (locked == 0) ? 0u : ddsd_prim[9];
    CALL_DD_UNLOCK(G_PTR(0x0045F27Cu), ddsd_prim);

    if (G_U32(0x004A4F4Cu) != 0) {
        if (G_U32(0x0045A6FCu) == 0) {
            void *prim = G_PTR(0x0045F27Cu);
            typedef HRESULT (__stdcall *fn_bltfast_t)(void *, DWORD, DWORD, void *, void *, DWORD);
            fn_bltfast_t bltfast = (fn_bltfast_t)(*(void ** const *)prim)[0x1C / 4];
            if (bltfast(prim, 0, 0, G_PTR(0x0045F280u), NULL, 0) != 0) {
                CALL_DEBUG_BREAK();
            }
        } else {
            CALL_DD_LOCK(G_PTR(0x0045F27Cu), ddsd_prim2);
            CALL_DD_LOCK(G_PTR(0x0045F280u), ddsd_back);
            int32_t p4 = (G_U8(0x0045DF54u) == 0) ? 0 : G_I32(0x0049C600u);
            CALL_UPSCALE_2X((void *)(uintptr_t)ddsd_back[9], (void *)(uintptr_t)prim_ptr,
                            G_PTR(0x0049CA18u), p4);
            CALL_DD_UNLOCK(G_PTR(0x0045F280u), ddsd_back);
            CALL_DD_UNLOCK(G_PTR(0x0045F27Cu), ddsd_prim2);
        }
    }

    CALL_DD_FLIP();
    if (G_U32(0x0045D4CCu) == 0) {
        G_U32(0x0049EAD8u) = prim_ptr;
        reimpl_Mission_PostFrameAndModeCheck();
    }

    if (G_U8(0x0045D4D4u) != 0 && G_U8(0x0045D4D8u) == 0) {
        uint8_t *player = (uint8_t *)G_PTR(0x0047A9A4u);
        if (player != NULL && (player[2] & 0x80u) != 0) G_U8(0x0045D4D8u) = 1;
        if (CALL_DPLAY_WAIT(3, 6) != 0) CALL_NET_ENTER_WAIT();
    }

    if (G_U32(0x0045D4CCu) != 5u) {
        G_U32(0x0047A994u) = G_U32(0x0047A994u) + 1u;
    }
    return 1;
}
AB_WRAP_R0(0x0042A830u, MissionFrameLoop, uint32_t)

void reimpl_register_mission(void) {
    AB_REG(0x0040F640u, Mission_LoadHufArchive, 2);
    AB_REG(0x00413D90u, Mission_AssignTerminatorSquadNames, 1);
    AB_REG(0x00414930u, StartMission, 2);
    AB_REG(0x00414CC0u, Mission_BuildAssetLoadMask, 1);
    AB_REG(0x00414E20u, CoreSimAndRender, 2);
    AB_REG(0x00415160u, Mission_PostFrameAndModeCheck, 2);
    AB_REG(0x00415370u, Mission_ShutdownAndDebrief, 2);
    AB_REG(0x004154C0u, LoadMission, 2);
    AB_REG(0x00415610u, ScaleMissionDifficulty, 0);
    AB_REG(0x00415760u, Mission_StartDeathStaticEffect, 2);
    AB_REG(0x004158D0u, Mission_UpdateDeathStaticEffect, 2);
    AB_REG(0x00415AB0u, Mission_DistortScanlineStatic, 2);
    AB_REG(0x00415B60u, Mission_UpdateSelfDestructBlast, 2);
    AB_REG(0x00415C90u, Mission_ApplyScreenShake, 2);
    AB_REG(0x00415E10u, Mission_RecordDebriefStats, 0);
    AB_REG(0x00415FA0u, Mission_EnterPauseMenu, 2);
    AB_REG(0x00415FE0u, Mission_UpdatePauseMenu, 2);
    AB_REG(0x00416280u, Mission_StartFadeOut, 2);
    AB_REG(0x004162B0u, Mission_UpdateFadeOut, 2);
    AB_REG(0x0041A750u, Campaign_AdvanceMissionAndRoster, 1);
    AB_REG(0x0041A9C0u, Mission_FormatLaunchArgs, 1);
    AB_REG(0x0042A830u, MissionFrameLoop, 2);
}
