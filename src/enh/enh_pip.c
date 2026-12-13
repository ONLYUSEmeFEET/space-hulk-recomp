/*
 * enh_pip.c - Read-only Squad PIP Helmet-Cam capture manager.
 */
#include "enh/enh_pip.h"
#include "enh/enh_config.h"
#include "enh/enh_interp.h"
#include "host/ab_verify.h"
#include "host/hostlog.h"

#include <windows.h>
#include <stdio.h>
#include <string.h>

#define G_U8(va)  (*(volatile uint8_t  *)(uintptr_t)(va))
#define G_U32(va) (*(volatile uint32_t *)(uintptr_t)(va))
#define G_PTR(va) ((void *)(uintptr_t)(*(volatile uint32_t *)(uintptr_t)(va)))

EnhPipState g_enh_pip;

double enh_pip_now_sec(void) {
    static LARGE_INTEGER s_freq;
    if (s_freq.QuadPart == 0) QueryPerformanceFrequency(&s_freq);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (s_freq.QuadPart > 0) ? ((double)now.QuadPart / (double)s_freq.QuadPart) : 0.0;
}

void enh_pip_reset(void) {
    for (int i = 0; i < ENH_PIP_MAX_SLOTS; ++i) {
        g_enh_pip.slots[i].active = 0;
        g_enh_pip.slots[i].term_idx = -1;
        g_enh_pip.slots[i].alive = 0;
        g_enh_pip.slots[i].in_ca = 0;
        g_enh_pip.slots[i].under_attack = 0;
        g_enh_pip.slots[i].last_hp = -1;
        g_enh_pip.slots[i].dmg_alert_until = 0.0;
        g_enh_pip.slots[i].name[0] = '\0';
        g_enh_pip.slots[i].screen_x = 0.0f;
        g_enh_pip.slots[i].screen_y = 0.0f;
        g_enh_pip.slots[i].screen_w = 0.0f;
        g_enh_pip.slots[i].screen_h = 0.0f;
        g_enh_pip.slots[i].count = 0;
    }
    g_enh_pip.slot_count = 0;
    g_enh_pip.capture_gen = 0;
    g_enh_pip.in_pip_capture = 0;
    g_enh_pip.switch_req_term = -1;
}

void enh_pip_capture_all(int player_idx) {
    if (!sh_enh_pip_active()) {
        g_enh_pip.slot_count = 0;
        return;
    }
    if (player_idx < 0 || player_idx >= 10) return;

    int is_mp = (G_U8(0x0045D4D4u) != 0u) ? 1 : 0;
    uint32_t *player_t = (uint32_t *)(uintptr_t)0x00472008u + player_idx * 0x2E;
    uint32_t my_team = player_t[10] & 0x80000u;

    /* SP: lock to the other 4 marines in the player's current 5-man squad (0..4 or 5..9).
     * MP: scan all 10 slots and filter strictly to same team (Co-op teammates shown,
     * Deathmatch enemies hidden to prevent screen-peeking). */
    int scan_start = is_mp ? 0 : ((player_idx < 5) ? 0 : 5);
    int scan_end   = is_mp ? 10 : (scan_start + 5);
    double now = enh_pip_now_sec();
    int k = 0;

    for (int i = scan_start; i < scan_end && k < ENH_PIP_MAX_SLOTS; ++i) {
        if (i == player_idx) continue;
        uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u + i * 0x2E;
        int is_active = ((*t & 0x80000000u) != 0u) ? 1 : 0;
        int is_kia    = ((*t & 0x800000u) != 0u) ? 1 : 0;
        if (!is_active && !is_kia) continue; /* unused roster slot */
        if (is_kia && !g_enh.pip_keep_kia) continue; /* hide dead marines when option is off */
        if (is_mp && ((t[10] & 0x80000u) != my_team)) continue; /* Deathmatch anti-peek */

        EnhPipSlot *slot = &g_enh_pip.slots[k++];
        int same_marine = (slot->active && slot->term_idx == i);
        slot->active = 1;
        slot->term_idx = i;

        /* In MP, show real player name from NetPlayerSlot (0x00484840 + i*36) if human-occupied. */
        int used_mp_name = 0;
        if (is_mp) {
            const uint8_t *nslot = (const uint8_t *)(uintptr_t)(0x00484840u + (uint32_t)i * 36u);
            uint32_t nflags = *(const uint32_t *)(nslot + 0x1Cu);
            if ((nflags & 0x40u) != 0u && nslot[0] != '\0') {
                snprintf(slot->name, sizeof(slot->name), "%.18s", (const char *)nslot);
                used_mp_name = 1;
            }
        }
        if (!used_mp_name) {
            uint8_t name_id = ((const uint8_t *)t)[0x32];
            const char *mname = (const char *)(uintptr_t)(0x0047ACD0u + (uint32_t)name_id * 10u);
            snprintf(slot->name, sizeof(slot->name), "%.10s", mname);
        }

        int alive = (is_active && !is_kia) ? 1 : 0;
        int32_t hp = (int32_t)t[0x18];
        if (same_marine && alive && slot->last_hp > 0 && hp < slot->last_hp) {
            slot->dmg_alert_until = now + 2.0;
        }
        if (!same_marine) {
            slot->dmg_alert_until = 0.0;
        }
        slot->last_hp = hp;
        slot->alive = alive;
        slot->in_ca = (alive && (*t & 0x100000u) != 0u) ? 1 : 0;
        slot->under_attack = (alive && (slot->in_ca || now < slot->dmg_alert_until)) ? 1 : 0;

        if (alive && t[3] != 0u) {
            /* Swap g_enh_scene's quad buffer with this slot's quad buffer for read-only capture. */
            EnhQuad *saved_quads = g_enh_scene.quads;
            int      saved_count = g_enh_scene.count;
            int      saved_cap   = g_enh_scene.cap;
            int      saved_in3d  = g_enh_scene.in_3d_capture;

            g_enh_scene.quads = slot->quads;
            g_enh_scene.count = 0;
            g_enh_scene.cap   = slot->cap;
            g_enh_scene.in_3d_capture = 1;
            g_enh_pip.in_pip_capture  = 1;

            enh_renderer_capture_pip_view(t);

            g_enh_pip.in_pip_capture  = 0;
            slot->quads = g_enh_scene.quads;
            slot->count = g_enh_scene.count;
            slot->cap   = g_enh_scene.cap;

            g_enh_scene.quads = saved_quads;
            g_enh_scene.count = saved_count;
            g_enh_scene.cap   = saved_cap;
            g_enh_scene.in_3d_capture = saved_in3d;
        } else {
            slot->count = 0;
        }
    }

    for (int r = k; r < ENH_PIP_MAX_SLOTS; ++r) {
        g_enh_pip.slots[r].active = 0;
        g_enh_pip.slots[r].count = 0;
    }
    g_enh_pip.slot_count = k;
    g_enh_pip.capture_gen++;
}

int enh_pip_can_switch_sp(void) {
    if (!sh_enh_enabled()) return 0;
    if (G_U8(0x0045D4D4u) != 0u) return 0; /* single-player only */
    if (G_U8(0x0045F29Cu) != 0u) return 0; /* mission ending */
    if (G_U32(0x0045D4C8u) != 0u) return 0; /* 1st-person view only */
    if (G_PTR(0x0047A9A4u) == NULL) return 0;
    /* Respect retail Campaign suit-lock (0x4000 bit = squad switching unlocked). */
    if ((G_U32(0x00472928u) & 0x4000u) == 0u) return 0;
    return 1;
}

void enh_pip_request_switch_term(int term_idx) {
    if (!enh_pip_can_switch_sp()) return;
    if (term_idx < 0 || term_idx >= 10) return;
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u + term_idx * 0x2E;
    if ((*t & 0x80800000u) != 0x80000000u) return; /* must be active and alive */
    g_enh_pip.switch_req_term = term_idx;
}

void enh_pip_request_switch_squad_slot(int slot_0_to_4) {
    if (!enh_pip_can_switch_sp()) return;
    if (slot_0_to_4 < 0 || slot_0_to_4 >= 5) return;
    uint32_t *cur = (uint32_t *)G_PTR(0x0047A9A4u);
    int cur_idx = (int)((uintptr_t)(cur - (uint32_t *)(uintptr_t)0x00472008u) / 0x2Eu);
    int base = (cur_idx >= 5 && cur_idx < 10) ? 5 : 0;
    enh_pip_request_switch_term(base + slot_0_to_4);
}

int enh_pip_hit_test(int client_x, int client_y) {
    if (!sh_enh_pip_active() || !enh_pip_can_switch_sp()) return -1;
    if (g_enh_pip.slot_count <= 0) return -1;
    float mx = (float)client_x;
    float my = (float)client_y;
    for (int i = 0; i < g_enh_pip.slot_count && i < ENH_PIP_MAX_SLOTS; ++i) {
        const EnhPipSlot *s = &g_enh_pip.slots[i];
        if (!s->active || !s->alive || s->screen_w <= 0.0f || s->screen_h <= 0.0f) continue;
        if (mx >= s->screen_x && mx <= s->screen_x + s->screen_w &&
            my >= s->screen_y && my <= s->screen_y + s->screen_h) {
            return s->term_idx;
        }
    }
    return -1;
}

void enh_pip_poll_switch_request(void) {
    int idx = g_enh_pip.switch_req_term;
    if (idx < 0) return;
    g_enh_pip.switch_req_term = -1;
    if (!enh_pip_can_switch_sp()) return;
    if (idx >= 10) return;
    uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u + idx * 0x2E;
    if ((*t & 0x80800000u) != 0x80000000u) return;
    if (t == (uint32_t *)G_PTR(0x0047A9A4u)) return;

    ((void (__cdecl *)(uint32_t *))SH_FN(0x00426CD0u))(t); /* Term_SetPlayerControlled */
    enh_interp_reset();
    hl_log("enh_pip: direct switched to Terminator slot %d", idx);
}
