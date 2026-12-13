/*
 * shim_kernel32.c - process/module identity and diagnostic wrappers.
 *
 * The guest must believe it is HulkW95.exe loaded at 0x00400000, started from the
 * game root. Everything else in KERNEL32 is passed through to Windows unchanged.
 */
#include "host/shims.h"
#include "host/hostlog.h"
#include "host/oracle.h"
#ifdef SH_ENHANCED
#include "enh/enh_extras.h"
#endif

#include <stdio.h>
#include <string.h>

static HMODULE WINAPI sh_GetModuleHandleA(LPCSTR name) {
    if (name == NULL) return (HMODULE)g_host.img.base;
    const char *base = strrchr(g_host.exe_path, '\\');
    base = base ? base + 1 : g_host.exe_path;
    if (_stricmp(name, base) == 0) return (HMODULE)g_host.img.base;
    return GetModuleHandleA(name);
}

static DWORD WINAPI sh_GetModuleFileNameA(HMODULE mod, LPSTR buf, DWORD size) {
    if (mod == NULL || mod == (HMODULE)g_host.img.base) {
        size_t len = strlen(g_host.exe_path);
        if (size == 0) return 0;
        if (len >= size) len = size - 1;
        memcpy(buf, g_host.exe_path, len);
        buf[len] = '\0';
        hl_log("GetModuleFileNameA(self) -> %s", buf);
        return (DWORD)len;
    }
    return GetModuleFileNameA(mod, buf, size);
}

static LPSTR WINAPI sh_GetCommandLineA(void) {
    return g_host.cmdline;
}

static BOOL WINAPI sh_CreateProcessA(LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES pa,
                                     LPSECURITY_ATTRIBUTES ta, BOOL inherit, DWORD flags, LPVOID env,
                                     LPCSTR cwd, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi) {
    hl_log("CreateProcessA(app=%s, cmd=%s, cwd=%s)", app ? app : "(null)", cmd ? cmd : "(null)",
           cwd ? cwd : "(null)");
#ifdef SH_STANDALONE
    (void)pa; (void)ta; (void)inherit; (void)flags; (void)env; (void)si; (void)pi;
    hl_log("  -> disabled in standalone x64 build");
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
#else
    const char *probe = app ? app : (cmd ? cmd : "");
    if (strstr(probe, "HulkSet") || strstr(probe, "HULKSET") || strstr(probe, "hulkset")) {
        /* Run the original HULKSET.EXE under this host so its registry writes land in
         * the portable virtual registry instead of the Windows registry. */
        char line[2 * MAX_PATH + 64];
        snprintf(line, sizeof(line), "\"%s\" --setup --root \"%s\"", g_host.host_exe, g_host.root);
        hl_log("  -> redirected to: %s", line);
        return CreateProcessA(g_host.host_exe, line, pa, ta, inherit, flags, env, g_host.root, si, pi);
    }
    return CreateProcessA(app, cmd, pa, ta, inherit, flags, env, cwd, si, pi);
#endif
}

static HANDLE WINAPI sh_CreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                                    DWORD disp, DWORD flags, HANDLE tmpl) {
#ifdef SH_ENHANCED
    char redir[MAX_PATH];
    if (name && enh_extras_redirect_voice_ff(name, redir, sizeof(redir))) {
        HANDLE hr = CreateFileA(redir, access, share, sa, disp, flags, tmpl);
        if (hr != INVALID_HANDLE_VALUE) {
            hl_log("CreateFileA(\"%s\") -> JP VOICE \"%s\"", name, redir);
            return hr;
        }
    }
#endif
    HANDLE h = CreateFileA(name, access, share, sa, disp, flags, tmpl);
    hl_log("CreateFileA(\"%s\", acc=0x%08lX, disp=%lu) -> %s", name ? name : "(null)",
           (unsigned long)access, (unsigned long)disp, h == INVALID_HANDLE_VALUE ? "FAILED" : "ok");
    return h;
}

static DWORD WINAPI sh_GetTickCount(void) {
    if (g_host.deterministic) return (DWORD)oracle_vclock_ms();
    return GetTickCount();
}

static BOOL WINAPI sh_QueryPerformanceFrequency(LARGE_INTEGER *freq) {
    if (g_host.deterministic) {
        freq->QuadPart = 1000000LL; /* 1 MHz -> 1000 ticks per ms */
        return TRUE;
    }
    return QueryPerformanceFrequency(freq);
}

static BOOL WINAPI sh_QueryPerformanceCounter(LARGE_INTEGER *cnt) {
    if (g_host.deterministic) {
        cnt->QuadPart = (LONGLONG)(oracle_vclock_ms() * 1000ULL);
        return TRUE;
    }
    return QueryPerformanceCounter(cnt);
}

static VOID WINAPI sh_GetLocalTime(LPSYSTEMTIME st) {
    if (g_host.deterministic) {
        oracle_get_local_time(st);
        return;
    }
    GetLocalTime(st);
}

static VOID WINAPI sh_Sleep(DWORD ms) {
    if (g_host.deterministic && GetCurrentThreadId() == g_host.guest_tid) {
        uint32_t adv = (ms == 0) ? 1u : (uint32_t)ms;
        oracle_vclock_advance(adv);
        if (!g_host.fast_mode) {
            Sleep(ms ? ms : 1);
        }
        return;
    }
    Sleep(ms);
}

static HANDLE WINAPI sh_CreateThread(LPSECURITY_ATTRIBUTES sa, SIZE_T stack_size,
                                     LPTHREAD_START_ROUTINE start_addr, LPVOID param,
                                     DWORD flags, LPDWORD tid_out) {
    if (g_host.deterministic && oracle_voice_virtualize_thread((void *)start_addr)) {
        if (tid_out) *tid_out = 0x7777u;
        return CreateEventA(NULL, TRUE, TRUE, NULL);
    }
    return CreateThread(sa, stack_size, start_addr, param, flags, tid_out);
}

static BOOL WINAPI sh_SetEvent(HANDLE h) {
    if (g_host.deterministic && oracle_voice_on_set_event(h)) {
        return TRUE;
    }
    return SetEvent(h);
}

static VOID WINAPI sh_ExitProcess(UINT code) {
    hl_log("ExitProcess(%u)", code);
    hl_close();
    ExitProcess(code);
}

const ShimEntry g_shims_kernel32[] = {
    { "KERNEL32.DLL", "GetModuleHandleA",          0, (void *)sh_GetModuleHandleA },
    { "KERNEL32.DLL", "GetModuleFileNameA",        0, (void *)sh_GetModuleFileNameA },
    { "KERNEL32.DLL", "GetCommandLineA",           0, (void *)sh_GetCommandLineA },
    { "KERNEL32.DLL", "CreateProcessA",            0, (void *)sh_CreateProcessA },
    { "KERNEL32.DLL", "CreateFileA",               0, (void *)sh_CreateFileA },
    { "KERNEL32.DLL", "CreateThread",              0, (void *)sh_CreateThread },
    { "KERNEL32.DLL", "SetEvent",                  0, (void *)sh_SetEvent },
    { "KERNEL32.DLL", "GetTickCount",              0, (void *)sh_GetTickCount },
    { "KERNEL32.DLL", "QueryPerformanceFrequency", 0, (void *)sh_QueryPerformanceFrequency },
    { "KERNEL32.DLL", "QueryPerformanceCounter",   0, (void *)sh_QueryPerformanceCounter },
    { "KERNEL32.DLL", "GetLocalTime",              0, (void *)sh_GetLocalTime },
    { "KERNEL32.DLL", "Sleep",                     0, (void *)sh_Sleep },
    { "KERNEL32.DLL", "ExitProcess",               0, (void *)sh_ExitProcess },
    { NULL, NULL, 0, NULL }
};
