/*
 * shim_winmm.c - deterministic timer and joystick shims for WINMM.DLL.
 *
 * In deterministic / replay mode:
 *   - timeSetEvent / timeKillEvent virtualize the mission clock (0x00404810) and motion
 *     tracker (0x0042B0D0) timers onto the guest main thread's virtual clock so they never
 *     race asynchronously.
 *   - joyGetPosEx / joyGetDevCapsA report no joystick in replay mode so a connected host
 *     controller cannot perturb a replay.
 */
#include "host/shims.h"
#include "host/oracle.h"

#include <mmsystem.h>

static MMRESULT WINAPI sh_timeSetEvent(UINT delay, UINT res, LPTIMECALLBACK proc, DWORD_PTR user, UINT ev) {
    if (g_host.deterministic) {
        UINT id = oracle_timer_set(delay, (void *)proc, user, ev);
        if (id != 0) return id;
    }
    return timeSetEvent(delay, res, proc, user, ev);
}

static MMRESULT WINAPI sh_timeKillEvent(UINT id) {
    if (g_host.deterministic && oracle_timer_kill(id)) return TIMERR_NOERROR;
    return timeKillEvent(id);
}

static MMRESULT WINAPI sh_joyGetPosEx(UINT id, LPJOYINFOEX info) {
    if (g_host.replay_path[0] || g_host.deterministic) return JOYERR_UNPLUGGED;
    return joyGetPosEx(id, info);
}

static MMRESULT WINAPI sh_joyGetDevCapsA(UINT_PTR id, LPJOYCAPSA caps, UINT cb) {
    if (g_host.replay_path[0] || g_host.deterministic) return JOYERR_UNPLUGGED;
    return joyGetDevCapsA(id, caps, cb);
}

const ShimEntry g_shims_winmm[] = {
    { "WINMM.DLL", "timeSetEvent",   0, (void *)sh_timeSetEvent },
    { "WINMM.DLL", "timeKillEvent",  0, (void *)sh_timeKillEvent },
    { "WINMM.DLL", "joyGetPosEx",    0, (void *)sh_joyGetPosEx },
    { "WINMM.DLL", "joyGetDevCapsA", 0, (void *)sh_joyGetDevCapsA },
    { NULL, NULL, 0, NULL }
};
