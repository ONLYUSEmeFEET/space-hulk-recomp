/*
 * script.c - see script.h.
 */
#include "host/script.h"
#include "host/ddshim.h"
#include "host/hostlog.h"
#include "host/shims.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { OP_DOWN, OP_UP, OP_CLICK, OP_RCLICK, OP_MOVE, OP_SHOT, OP_QUIT } OpKind;

typedef struct ScriptOp {
    unsigned long flip;
    OpKind        op;
    int           a, b;
    char          name[64];
} ScriptOp;

static ScriptOp *s_ops;
static int s_count, s_cap, s_next;

static int parse_vk(const char *s) {
    static const struct { const char *n; int vk; } k[] = {
        { "ESCAPE", VK_ESCAPE }, { "ESC", VK_ESCAPE }, { "RETURN", VK_RETURN }, { "ENTER", VK_RETURN },
        { "SPACE", VK_SPACE },   { "UP", VK_UP },      { "DOWN", VK_DOWN },     { "LEFT", VK_LEFT },
        { "RIGHT", VK_RIGHT },   { "TAB", VK_TAB },    { "BACK", VK_BACK },     { "BACKSPACE", VK_BACK },
        { "SHIFT", VK_SHIFT },   { "CONTROL", VK_CONTROL }, { "CTRL", VK_CONTROL }, { "ALT", VK_MENU },
    };
    for (size_t i = 0; i < sizeof(k) / sizeof(k[0]); ++i)
        if (_stricmp(s, k[i].n) == 0) return k[i].vk;
    if ((s[0] == 'F' || s[0] == 'f') && isdigit((unsigned char)s[1])) return VK_F1 + atoi(s + 1) - 1;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) return (int)strtol(s, NULL, 16);
    if (s[1] == '\0' && isalnum((unsigned char)s[0])) return toupper((unsigned char)s[0]);
    return -1;
}

static void push(ScriptOp op) {
    if (s_count == s_cap) {
        s_cap = s_cap ? s_cap * 2 : 64;
        s_ops = (ScriptOp *)realloc(s_ops, (size_t)s_cap * sizeof(ScriptOp));
    }
    s_ops[s_count++] = op;
}

static int cmp_op(const void *a, const void *b) {
    const ScriptOp *x = (const ScriptOp *)a, *y = (const ScriptOp *)b;
    return (x->flip > y->flip) - (x->flip < y->flip);
}

int script_load(const char *path) {
    FILE *fp = fopen(path, "r");
    if (!fp) return -1;
    char line[256];
    int ln = 0;
    while (fgets(line, sizeof(line), fp)) {
        ++ln;
        char *hash = strchr(line, '#');
        if (hash) *hash = '\0';
        unsigned long flip;
        char cmd[32] = "", a1[64] = "", a2[64] = "";
        int n = sscanf(line, "%lu %31s %63s %63s", &flip, cmd, a1, a2);
        if (n < 2) continue;
        ScriptOp op;
        memset(&op, 0, sizeof(op));
        op.flip = flip;
        if (!_stricmp(cmd, "key") || !_stricmp(cmd, "down") || !_stricmp(cmd, "up")) {
            int vk = parse_vk(a1);
            if (vk < 0) hl_fatal("script %s:%d: unknown key '%s'", path, ln, a1);
            op.a = vk;
            op.op = !_stricmp(cmd, "up") ? OP_UP : OP_DOWN;
            push(op);
            if (!_stricmp(cmd, "key")) {
                op.op = OP_UP;
                op.flip = flip + 2;
                push(op);
            }
        } else if (!_stricmp(cmd, "click") || !_stricmp(cmd, "rclick") || !_stricmp(cmd, "move")) {
            op.op = !_stricmp(cmd, "click") ? OP_CLICK : (!_stricmp(cmd, "rclick") ? OP_RCLICK : OP_MOVE);
            op.a = atoi(a1);
            op.b = atoi(a2);
            push(op);
        } else if (!_stricmp(cmd, "shot")) {
            op.op = OP_SHOT;
            snprintf(op.name, sizeof(op.name), "%s", a1[0] ? a1 : "shot");
            push(op);
        } else if (!_stricmp(cmd, "quit")) {
            op.op = OP_QUIT;
            push(op);
        } else {
            hl_fatal("script %s:%d: unknown command '%s'", path, ln, cmd);
        }
    }
    fclose(fp);
    qsort(s_ops, (size_t)s_count, sizeof(ScriptOp), cmp_op);
    hl_log("script: loaded %d operations from %s", s_count, path);
    return 0;
}

static void post_key(int vk, int down) {
    UINT sc = MapVirtualKeyA((UINT)vk, 0);
    LPARAM lp = 1 | ((LPARAM)sc << 16);
    if (!down) lp |= (1u << 30) | (1u << 31);
    PostMessageA(g_host.game_hwnd, down ? WM_KEYDOWN : WM_KEYUP, (WPARAM)vk, lp);
}

static void post_click(int fx, int fy, int right) {
    int cx = 0, cy = 0;
    ddshim_map_fb_to_client(fx, fy, &cx, &cy);
    LPARAM lp = MAKELPARAM((WORD)cx, (WORD)cy);
    PostMessageA(g_host.game_hwnd, WM_MOUSEMOVE, 0, lp);
    PostMessageA(g_host.game_hwnd, right ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, right ? MK_RBUTTON : MK_LBUTTON, lp);
    PostMessageA(g_host.game_hwnd, right ? WM_RBUTTONUP : WM_LBUTTONUP, 0, lp);
}

void script_on_flip(unsigned long flip) {
    while (s_next < s_count && s_ops[s_next].flip <= flip) {
        ScriptOp *op = &s_ops[s_next++];
        switch (op->op) {
        case OP_DOWN: post_key(op->a, 1); hl_log("script[%lu]: keydown 0x%02X", flip, op->a); break;
        case OP_UP: post_key(op->a, 0); hl_log("script[%lu]: keyup 0x%02X", flip, op->a); break;
        case OP_CLICK:
        case OP_RCLICK:
            post_click(op->a, op->b, op->op == OP_RCLICK);
            hl_log("script[%lu]: %s %d,%d", flip, op->op == OP_RCLICK ? "rclick" : "click", op->a, op->b);
            break;
        case OP_MOVE: {
            int cx = 0, cy = 0;
            ddshim_map_fb_to_client(op->a, op->b, &cx, &cy);
            PostMessageA(g_host.game_hwnd, WM_MOUSEMOVE, 0, MAKELPARAM((WORD)cx, (WORD)cy));
            break;
        }
        case OP_SHOT: {
            char path[MAX_PATH];
            CreateDirectoryA(g_host.shot_dir, NULL);
            snprintf(path, sizeof(path), "%s\\%s.bmp", g_host.shot_dir, op->name);
            ddshim_save_front_bmp(path);
            hl_log("script[%lu]: shot %s", flip, path);
            break;
        }
        case OP_QUIT:
            hl_log("script[%lu]: quit", flip);
            hl_close();
            TerminateProcess(GetCurrentProcess(), 0);
            break;
        }
    }
}
