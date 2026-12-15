/*
 * ed_state.h - Shared editor state & UI geometry constants for hulk_editor_x64.exe.
 */
#ifndef SH_ED_STATE_H
#define SH_ED_STATE_H

#include "editor/ed_history.h"
#include "mission/mis_format.h"
#include "mission/mis_gen.h"
#include "mission/mis_validate.h"

#include <stdint.h>

#ifdef _WIN32
#include <windows.h>
#endif

/* Layout constants sized for crisp 2.0f text with zero clipped labels at 1280x720+ */
#define ED_TOPBAR_H   42
#define ED_STATUS_H   30
#define ED_LEFT_W     276
#define ED_RIGHT_W    368

typedef enum EdTool {
    ED_TOOL_SELECT = 0,
    ED_TOOL_CARVE,
    ED_TOOL_ROOM,
    ED_TOOL_WALLFACE,
    ED_TOOL_ERASE,
    ED_TOOL_DOOR,
    ED_TOOL_TERM,
    ED_TOOL_ORDER,
    ED_TOOL_PORTAL,
    ED_TOOL_ALIEN,
    ED_TOOL_ITEM,
    ED_TOOL_OBJZONE,
    ED_TOOL_COUNT
} EdTool;

typedef enum EdSelKind {
    ED_SEL_NONE = 0,
    ED_SEL_DOOR,
    ED_SEL_TERM,
    ED_SEL_PORTAL,
    ED_SEL_ALIEN,
    ED_SEL_ITEM,
    ED_SEL_OBJ
} EdSelKind;

typedef enum EdModalKind {
    ED_MODAL_NONE = 0,
    ED_MODAL_NEW_TMPL,
    ED_MODAL_RANDOM,
    ED_MODAL_RESIZE,
    ED_MODAL_PLAYTEST_ERR,
    ED_MODAL_CONFIRM_DIRTY
} EdModalKind;

typedef enum EdPendingAction {
    ED_ACT_NONE = 0,
    ED_ACT_NEW,
    ED_ACT_OPEN,
    ED_ACT_RANDOM,
    ED_ACT_QUIT
} EdPendingAction;

typedef struct EdApp {
    ShMisDoc     doc;
    MisValReport val;
    EdHistory    hist;

    char         exe_dir[260];
    char         user_missions_dir[260];
    char         current_path[260];
    int          is_readonly_retail;
    int          dirty;

    int          win_w;
    int          win_h;
    float        cam_x;      /* world tile x at canvas center */
    float        cam_y;      /* world tile y at canvas center */
    float        tile_px;    /* zoom: 8..64 px per tile */

    EdTool       tool;
    int          right_tab;  /* 0=SEL, 1=MAP, 2=OBJ, 3=VAL */
    int          show_grid;
    int          show_walls;
    int          show_zones;
    int          show_orders;
    int          show_reach;
    int          show_lamps;
    int          show_quickstart;
    int          right_scroll;

    /* Tool options */
    uint32_t     paint_wall_style; /* 1..15 */
    int          flag_lamp;
    int          flag_dbl_height;
    int          flag_hazard;
    uint32_t     place_dir;        /* MIS_DIR_N/E/S/W */
    int          place_door_kind;  /* 0..4 */
    uint32_t     place_alien_cls;  /* 0x401..0x100001 */
    uint8_t      place_item_sub;   /* 1..10 */
    int          order_term_slot;  /* 0..9 active terminator for standing orders */

    /* Selection */
    EdSelKind    sel_kind;
    int          sel_idx;
    int          sel_order_step;   /* selected step in order track */

    /* Pick-on-map objective linking */
    int          pick_obj_idx;     /* >= 0 when picking target on canvas for objective */

    /* Canvas drag state */
    int          hover_tx, hover_ty;
    int          hover_in_canvas;
    int          lmb_down;
    int          lmb_drag_x0, lmb_drag_y0;
    int          lmb_axis_lock;    /* 0=none, 1=horiz, 2=vert (Shift-drag) */
    int          dragging_wp_step; /* >= 0 when dragging an existing order waypoint */
    int          rmb_down;
    int          rmb_is_pan;
    int          rmb_start_mx, rmb_start_my;
    int          mmb_down;
    int          mmb_panning;
    int          mmb_start_mx, mmb_start_my;
    int          pan_last_mx, pan_last_my;

    /* Pulsing focus highlight (from clicking a Validator issue) */
    int32_t      pulse_tx, pulse_ty;
    float        pulse_timer;

    /* Modals & dialogs */
    EdModalKind     modal;
    EdPendingAction pending_act;
    MisGenParams    rand_params;
    char            rand_seed_hex[12];
    int             rand_seed_editing;
    int             resize_w, resize_h;
    char            toast[120];
    float           toast_timer;

    /* Active mouse state for immediate-mode UI */
    int          mx, my;
    int          mouse_clicked;
    int          mouse_rclicked;
    int          mouse_held;
    int          wheel_y;
    int          shift_held;
    int          ctrl_held;
    int          quit_requested;

#ifdef _WIN32
    HANDLE       playtest_proc;
    uint32_t     playtest_launch_ms;
#endif
} EdApp;

/* Common UI/canvas actions implemented in ed_main.c */
void ed_revalidate(EdApp *app);
void ed_fit_camera(EdApp *app);
void ed_focus_tile(EdApp *app, int32_t tx, int32_t ty);
void ed_set_toast(EdApp *app, const char *msg);
void ed_action_new_template(EdApp *app, MisTemplateKind kind);
void ed_action_open_dialog(EdApp *app);
void ed_action_save(EdApp *app, int force_save_as);
void ed_action_roll_random(EdApp *app, int new_seed);
void ed_action_playtest(EdApp *app);
void ed_request_guarded_action(EdApp *app, EdPendingAction act);

#endif /* SH_ED_STATE_H */
