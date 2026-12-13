/*
 * enh_pip.c - Read-only Squad PIP Helmet-Cam capture manager.
 */
#include "enh/enh_pip.h"
#include "enh/enh_config.h"

#include <windows.h>
#include <stdio.h>
#include <string.h>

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
        g_enh_pip.slots[i].count = 0;
    }
    g_enh_pip.slot_count = 0;
    g_enh_pip.capture_gen = 0;
    g_enh_pip.in_pip_capture = 0;
}

void enh_pip_capture_all(int player_idx) {
    if (!sh_enh_pip_active()) {
        g_enh_pip.slot_count = 0;
        return;
    }
    if (player_idx < 0 || player_idx >= 10) return;

    /* Lock to the other 4 marines in the player's current 5-man squad (0..4 or 5..9). */
    int base = (player_idx < 5) ? 0 : 5;
    double now = enh_pip_now_sec();
    int k = 0;

    for (int i = base; i < base + 5 && k < ENH_PIP_MAX_SLOTS; ++i) {
        if (i == player_idx) continue;
        uint32_t *t = (uint32_t *)(uintptr_t)0x00472008u + i * 0x2E;
        int is_active = ((*t & 0x80000000u) != 0u) ? 1 : 0;
        int is_kia    = ((*t & 0x800000u) != 0u) ? 1 : 0;
        if (!is_active && !is_kia) continue; /* unused roster slot */
        if (is_kia && !g_enh.pip_keep_kia) continue; /* hide dead marines when option is off */

        EnhPipSlot *slot = &g_enh_pip.slots[k++];
        int same_marine = (slot->active && slot->term_idx == i);
        slot->active = 1;
        slot->term_idx = i;

        uint8_t name_id = ((const uint8_t *)t)[0x32];
        const char *mname = (const char *)(uintptr_t)(0x0047ACD0u + (uint32_t)name_id * 10u);
        snprintf(slot->name, sizeof(slot->name), "%.10s", mname);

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
