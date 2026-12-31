/*
 * main.c - hulkhost: runs the original, unmodified HULKW95.EXE (or HULKSET.EXE) on modern
 * Windows by mapping it at its preferred base 0x00400000 and binding its imports to host
 * shims (DirectDraw/DirectSound/DirectPlay/registry) or to the real Windows exports.
 *
 * This is the Phase 1 ground-truth oracle: every instruction of game logic that executes
 * is the original 1996 code. Later phases replace original functions one at a time and
 * verify each replacement against this host.
 *
 * Usage:
 *   hulkhost.exe [--root <dir containing HULKDATA>] [--exe <path>] [--setup]
 *                [--windowed [scale]] [--log <file>] [-- <guest args>]
 */
#include "host/hostlog.h"
#include "host/ab_verify.h"
#include "host/ddshim.h"
#include "host/host_config.h"
#include "host/host_gamepad.h"
#include "host/low_alloc.h"
#include "host/oracle.h"
#include "host/script.h"
#include "host/shims.h"
#ifdef SH_ENHANCED
#include "enh/enh_config.h"
#include "enh/enh_extras.h"
#include "enh/enh_overlay.h"
#include "enh/gl_present.h"
#endif

#include <windows.h>
#include <commdlg.h>
#include "host/disc_import.h"
#include "host/sha256_pure.h"
#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

HostCtx g_host;

typedef struct KnownExe {
    const char *name;
    const char *sha256;
} KnownExe;

/* Retail 1996 PC binaries (see manifests/retail_pc_hulkdata.sha256). */
static const KnownExe k_known[] = {
    { "HULKW95.EXE", "0452557a32831006feb616b2335df6bd2619b25e7ef42b8ad98ab7eb2cdd18f8" },
    { "HULKSET.EXE", "188f06e5b4d05d59ac750ce58b06b39001573c9a9d4b9eaa8c62e7dea09fac9a" },
};

static int sha256_file(const char *path, char out_hex[65]) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return -1;
    sh_sha256_ctx ctx;
    sh_sha256_init(&ctx);
    uint8_t buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) sh_sha256_update(&ctx, buf, n);
    fclose(fp);
    uint8_t digest[32];
    sh_sha256_final(&ctx, digest);
    for (int i = 0; i < 32; ++i) sprintf(out_hex + i * 2, "%02x", digest[i]);
    return 0;
}

static int dir_has_hulkdata(const char *dir) {
    char p[MAX_PATH];
    snprintf(p, sizeof(p), "%s\\HULKDATA\\BIN", dir);
    DWORD a = GetFileAttributesA(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static void abs_path(const char *in, char *out) {
    if (!GetFullPathNameA(in, MAX_PATH, out, NULL)) snprintf(out, MAX_PATH, "%s", in);
}

static int find_root(char *out) {
    char host_dir[MAX_PATH], cand[MAX_PATH];
    snprintf(host_dir, sizeof(host_dir), "%s", g_host.host_exe);
    char *slash = strrchr(host_dir, '\\');
    if (slash) *slash = '\0';
    const char *rel[] = { ".", "data", "..\\data", "..\\..\\data" };
    for (size_t i = 0; i < sizeof(rel) / sizeof(rel[0]); ++i) {
        snprintf(cand, sizeof(cand), "%s\\%s", host_dir, rel[i]);
        if (dir_has_hulkdata(cand)) {
            abs_path(cand, out);
            return 0;
        }
    }
    GetCurrentDirectoryA(MAX_PATH, cand);
    if (dir_has_hulkdata(cand)) {
        abs_path(cand, out);
        return 0;
    }
    return -1;
}

static int normalize_root_from_path(const char *picked_path, char *out_root) {
    char cur[MAX_PATH];
    abs_path(picked_path, cur);
    DWORD attr = GetFileAttributesA(cur);
    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        char *slash = strrchr(cur, '\\');
        if (slash) *slash = '\0';
    }
    /* Walk up to 3 levels so picking HULKW95.EXE, HULKDATA\BIN, HULKDATA, or the root all work. */
    for (int depth = 0; depth < 4; ++depth) {
        if (dir_has_hulkdata(cur)) {
            abs_path(cur, out_root);
            return 0;
        }
        char *slash = strrchr(cur, '\\');
        if (!slash || (slash == cur + 2 && cur[1] == ':')) break;
        *slash = '\0';
    }
    return -1;
}

static int load_saved_root(const char *user_dir, char *out_root) {
    char p[MAX_PATH];
    snprintf(p, sizeof(p), "%s\\game_root.txt", user_dir);
    FILE *fp = fopen(p, "rb");
    if (!fp) return -1;
    char line[MAX_PATH] = "";
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return -1;
    }
    fclose(fp);
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n' || line[len - 1] == ' '))
        line[--len] = '\0';
    if (!line[0]) return -1;
    return normalize_root_from_path(line, out_root);
}

static void save_saved_root(const char *user_dir, const char *root_path) {
    char p[MAX_PATH];
    snprintf(p, sizeof(p), "%s\\game_root.txt", user_dir);
    FILE *fp = fopen(p, "wb");
    if (!fp) return;
    fprintf(fp, "%s\n", root_path);
    fclose(fp);
}

static void pc_extract_progress_cb(int done, int total, const char *status, void *ctx) {
    sh_progress_update((ShProgressWin *)ctx, done, total, status);
}

static int is_disc_image_ext(const char *path) {
    size_t n = strlen(path);
    return (n >= 4 && (_stricmp(path + n - 4, ".iso") == 0 ||
                       _stricmp(path + n - 4, ".bin") == 0 ||
                       _stricmp(path + n - 4, ".img") == 0 ||
                       _stricmp(path + n - 4, ".cue") == 0));
}

static int extract_pc_disc_to_user(const char *disc_path, const char *user_dir,
                                   int interactive, char *out_root) {
    ShDiscKind kind = sh_disc_detect(disc_path);
    if (kind == SH_DISC_3DO_OPERAFS) {
        if (interactive) {
            MessageBoxA(
                NULL,
                "That looks like a 3DO disc image!\n\n"
                "First select your 1996 PC Space Hulk disc/ISO (containing HULKW95.EXE).\n"
                "Once in-game, you can import 3DO US/Japan discs from F10 -> Extras.",
                "Space Hulk: Vengeance of the Blood Angels",
                MB_OK | MB_ICONINFORMATION);
        } else {
            fprintf(stderr, "hulkhost: %s is a 3DO disc image; pass the 1996 PC disc/folder to --root\n", disc_path);
        }
        return -1;
    }
    if (kind != SH_DISC_PC_ISO9660) {
        if (interactive) {
            MessageBoxA(
                NULL,
                "The selected disc image is not a valid 1996 PC Space Hulk ISO-9660 disc.\n\n"
                "Please select HULKW95.EXE or a 1996 PC .iso / .bin / .cue image.",
                "Space Hulk: Vengeance of the Blood Angels",
                MB_OK | MB_ICONWARNING);
        } else {
            fprintf(stderr, "hulkhost: %s is not a valid ISO-9660 disc image\n", disc_path);
        }
        return -1;
    }

    char dst_root[MAX_PATH];
    snprintf(dst_root, sizeof(dst_root), "%s\\game_data", user_dir);
    ShProgressWin *pw = interactive
        ? sh_progress_open("Space Hulk - Extracting 1996 PC Disc", "Scanning disc image...")
        : NULL;
    char err[256] = "";
    int rc = sh_disc_extract_pc_hulkdata(disc_path, dst_root,
                                         pw ? pc_extract_progress_cb : NULL, pw,
                                         err, sizeof(err));
    if (pw) sh_progress_close(pw);
    if (rc != 0) {
        if (interactive) {
            MessageBoxA(NULL, err[0] ? err : "Failed to extract HULKDATA from disc image.",
                        "Space Hulk: Vengeance of the Blood Angels", MB_OK | MB_ICONERROR);
        } else {
            fprintf(stderr, "hulkhost: %s\n", err[0] ? err : "ISO extraction failed");
        }
        return -1;
    }
    abs_path(dst_root, out_root);
    save_saved_root(user_dir, out_root);
    return 0;
}

static int pick_game_root_interactive(const char *user_dir, char *out_root) {
    int ans = MessageBoxA(
        NULL,
        "Space Hulk: Vengeance of the Blood Angels (1996 PC) game files were not found.\n\n"
        "Click OK to select your retail 1996 PC disc image (.iso / .bin / .cue)\n"
        "or your HULKW95.EXE executable (inside HULKDATA\\BIN\\HULKW95.EXE).\n\n"
        "Your selection will be saved automatically for future launches.",
        "Space Hulk: Vengeance of the Blood Angels",
        MB_OKCANCEL | MB_ICONINFORMATION);
    if (ans != IDOK) return -1;

    for (;;) {
        char file_buf[MAX_PATH] = "";
        OPENFILENAMEA ofn;
        memset(&ofn, 0, sizeof(ofn));
        ofn.lStructSize = sizeof(ofn);
        ofn.lpstrFilter =
            "Space Hulk 1996 PC (HULKW95.EXE, *.iso, *.bin, *.img, *.cue)\0HULKW95.EXE;*.iso;*.bin;*.img;*.cue\0"
            "PC Disc Images (*.iso, *.bin, *.img, *.cue)\0*.iso;*.bin;*.img;*.cue\0"
            "Retail Executable (HULKW95.EXE)\0HULKW95.EXE\0"
            "All Files (*.*)\0*.*\0";
        ofn.lpstrFile = file_buf;
        ofn.nMaxFile = sizeof(file_buf);
        ofn.lpstrTitle = "Select 1996 PC Space Hulk ISO/BIN or HULKW95.EXE";
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetOpenFileNameA(&ofn)) return -1;

        if (is_disc_image_ext(file_buf)) {
            if (extract_pc_disc_to_user(file_buf, user_dir, 1, out_root) == 0) return 0;
            continue;
        }
        if (normalize_root_from_path(file_buf, out_root) == 0) {
            save_saved_root(user_dir, out_root);
            return 0;
        }
        int retry = MessageBoxA(
            NULL,
            "The selected file is not a valid Space Hulk 1996 PC disc or HULKW95.EXE.\n\n"
            "Please select a 1996 PC .iso / .bin / .cue disc image, or HULKW95.EXE\n"
            "inside HULKDATA\\BIN\\HULKW95.EXE.",
            "Space Hulk: Vengeance of the Blood Angels",
            MB_RETRYCANCEL | MB_ICONWARNING);
        if (retry != IDRETRY) return -1;
    }
}

static char s_crash_log_path[MAX_PATH];

static LONG WINAPI crash_filter(EXCEPTION_POINTERS *ep) {
    const EXCEPTION_RECORD *er = ep->ExceptionRecord;
    const CONTEXT *c = ep->ContextRecord;
    uintptr_t img_base = (uintptr_t)GetModuleHandleA(NULL);
    SYSTEMTIME st;
    GetLocalTime(&st);
    FILE *cf = fopen(s_crash_log_path[0] ? s_crash_log_path : "crashes.log", "a");
#ifdef _WIN64
    uintptr_t rva = (c->Rip >= img_base && c->Rip < img_base + 0x02000000u) ? (uintptr_t)(c->Rip - img_base) : 0u;
    hl_log("UNHANDLED EXCEPTION 0x%08lX at RIP=0x%016llX (RVA=0x%08llX, access %s 0x%016llX)",
           (unsigned long)er->ExceptionCode, (unsigned long long)c->Rip, (unsigned long long)rva,
           er->NumberParameters >= 2 ? (er->ExceptionInformation[0] ? "write" : "read") : "?",
           er->NumberParameters >= 2 ? (unsigned long long)er->ExceptionInformation[1] : 0ull);
    hl_log("  RAX=%016llX RBX=%016llX RCX=%016llX RDX=%016llX RSI=%016llX RDI=%016llX RBP=%016llX RSP=%016llX",
           (unsigned long long)c->Rax, (unsigned long long)c->Rbx, (unsigned long long)c->Rcx,
           (unsigned long long)c->Rdx, (unsigned long long)c->Rsi, (unsigned long long)c->Rdi,
           (unsigned long long)c->Rbp, (unsigned long long)c->Rsp);
    if (cf) {
        fprintf(cf, "=== %04u-%02u-%02u %02u:%02u:%02u [x64] ===\n",
                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        fprintf(cf, "EXCEPTION 0x%08lX at RIP=0x%016llX (base=0x%016llX RVA=0x%08llX, access %s 0x%016llX)\n",
                (unsigned long)er->ExceptionCode, (unsigned long long)c->Rip, (unsigned long long)img_base,
                (unsigned long long)rva,
                er->NumberParameters >= 2 ? (er->ExceptionInformation[0] ? "write" : "read") : "?",
                er->NumberParameters >= 2 ? (unsigned long long)er->ExceptionInformation[1] : 0ull);
        fprintf(cf, "  RAX=%016llX RBX=%016llX RCX=%016llX RDX=%016llX\n",
                (unsigned long long)c->Rax, (unsigned long long)c->Rbx, (unsigned long long)c->Rcx, (unsigned long long)c->Rdx);
        fprintf(cf, "  RSI=%016llX RDI=%016llX RBP=%016llX RSP=%016llX\n",
                (unsigned long long)c->Rsi, (unsigned long long)c->Rdi, (unsigned long long)c->Rbp, (unsigned long long)c->Rsp);
        fprintf(cf, "  R8 =%016llX R9 =%016llX R10=%016llX R11=%016llX\n",
                (unsigned long long)c->R8, (unsigned long long)c->R9, (unsigned long long)c->R10, (unsigned long long)c->R11);
        fprintf(cf, "  R12=%016llX R13=%016llX R14=%016llX R15=%016llX\n",
                (unsigned long long)c->R12, (unsigned long long)c->R13, (unsigned long long)c->R14, (unsigned long long)c->R15);
        const uint64_t *sp = (const uint64_t *)(uintptr_t)c->Rsp;
        for (int i = 0; i < 32 && !IsBadReadPtr(sp + i, 8); ++i) {
            uint64_t v = sp[i];
            if (v >= img_base && v < img_base + 0x00100000u) {
                fprintf(cf, "  stack[%2d] = RVA 0x%08llX\n", i, (unsigned long long)(v - img_base));
            }
        }
        fflush(cf);
        fclose(cf);
    }
#else
    uintptr_t rva = (c->Eip >= img_base && c->Eip < img_base + 0x02000000u) ? (uintptr_t)(c->Eip - img_base) : 0u;
    hl_log("UNHANDLED EXCEPTION 0x%08lX at EIP=0x%08lX (RVA=0x%08lX, access %s 0x%08lX)",
           (unsigned long)er->ExceptionCode, (unsigned long)c->Eip, (unsigned long)rva,
           er->NumberParameters >= 2 ? (er->ExceptionInformation[0] ? "write" : "read") : "?",
           er->NumberParameters >= 2 ? (unsigned long)er->ExceptionInformation[1] : 0ul);
    hl_log("  EAX=%08lX EBX=%08lX ECX=%08lX EDX=%08lX ESI=%08lX EDI=%08lX EBP=%08lX ESP=%08lX",
           (unsigned long)c->Eax, (unsigned long)c->Ebx, (unsigned long)c->Ecx, (unsigned long)c->Edx,
           (unsigned long)c->Esi, (unsigned long)c->Edi, (unsigned long)c->Ebp, (unsigned long)c->Esp);
    const uint32_t *sp = (const uint32_t *)(uintptr_t)c->Esp;
    for (int i = 0; i < 16 && !IsBadReadPtr(sp + i, 4); ++i) {
        uint32_t v = sp[i];
        if (v >= 0x00401000u && v < 0x00459000u) hl_log("  stack[%2d] = 0x%08X (guest .text)", i, v);
    }
    if (cf) {
        fprintf(cf, "=== %04u-%02u-%02u %02u:%02u:%02u [i686] ===\n",
                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        fprintf(cf, "EXCEPTION 0x%08lX at EIP=0x%08lX (RVA=0x%08lX, access %s 0x%08lX)\n",
                (unsigned long)er->ExceptionCode, (unsigned long)c->Eip, (unsigned long)rva,
                er->NumberParameters >= 2 ? (er->ExceptionInformation[0] ? "write" : "read") : "?",
                er->NumberParameters >= 2 ? (unsigned long)er->ExceptionInformation[1] : 0ul);
        fflush(cf);
        fclose(cf);
    }
#endif
    hl_close();
    return EXCEPTION_CONTINUE_SEARCH;
}

#define GUEST_RESERVE_BASE 0x00400000u
#define GUEST_RESERVE_SIZE 0x000C0000u /* covers HULKW95.EXE (0xB3000) and HULKSET.EXE */

/* Verify that an SEH handler located in private executable memory (where the guest image
 * lives) is dispatched. With DEP enabled for the process, ntdll rejects such handlers with
 * STATUS_INVALID_EXCEPTION_HANDLER, which turns every guest __try/__except into a crash. */
#ifndef SH_STANDALONE
static volatile LONG s_seh_hit;

typedef struct SehRecord {
    struct SehRecord *prev;
    void *handler;
} SehRecord;

static int seh_selftest(void) {
    uint8_t *page = (uint8_t *)VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!page) return -1;
    uint8_t *p = page;
    uint32_t flag = (uint32_t)(uintptr_t)&s_seh_hit;
    *p++ = 0xC7; *p++ = 0x05;                       /* mov dword [flag], 1 */
    memcpy(p, &flag, 4); p += 4;
    *p++ = 0x01; *p++ = 0x00; *p++ = 0x00; *p++ = 0x00;
    *p++ = 0x31; *p++ = 0xC0;                       /* xor eax, eax  (ExceptionContinueExecution) */
    *p++ = 0xC3;                                    /* ret */
    FlushInstructionCache(GetCurrentProcess(), page, 4096);

    SehRecord rec;
    SehRecord *prev;
    __asm__ volatile("movl %%fs:0, %0" : "=r"(prev));
    rec.prev = prev;
    rec.handler = page;
    __asm__ volatile("movl %0, %%fs:0" : : "r"(&rec) : "memory");
    s_seh_hit = 0;
    RaiseException(0xE0484C4Bu /* 'HLK' */, 0, 0, NULL);
    __asm__ volatile("movl %0, %%fs:0" : : "r"(prev) : "memory");
    VirtualFree(page, 0, MEM_RELEASE);
    return s_seh_hit ? 0 : -1;
}
#endif

#ifdef SH_STANDALONE
extern uint32_t reimpl_entry_winmain(HINSTANCE hinst);

static DWORD WINAPI guest_thread(LPVOID entry) {
    (void)entry;
    g_host.guest_tid = GetCurrentThreadId();
    hl_log("hulk_standalone: entering native C reimpl_entry_winmain (zero guest .text)");
    reimpl_entry_winmain(GetModuleHandleA(NULL));
    hl_log("hulk_standalone: WinMain returned");
#ifdef SH_ENHANCED
    gl_present_shutdown();
#endif
    hl_close();
    ExitProcess(0);
    return 0;
}
#else
static DWORD WINAPI guest_thread(LPVOID entry) {
    g_host.guest_tid = GetCurrentThreadId();
    hl_log("hulkhost: entering guest CRT entry point 0x%08X", (unsigned)(uintptr_t)entry);
    ((void (*)(void))entry)(); /* the guest CRT exits via ExitProcess */
    hl_log("hulkhost: guest entry returned");
    hl_close();
    ExitProcess(0);
    return 0;
}
#endif

#ifndef _WIN64
/* Windows maps the default heap, NLS tables and activation contexts first-fit in low memory
 * while initialising a 32-bit process, which lands on 0x00400000 before main() runs. So the
 * 32-bit host re-launches itself suspended and claims the guest range in the child before it
 * starts. On 64-bit Windows with HIGH_ENTROPY_VA, system heaps/stacks live above 4 GB and
 * 0x00400000 can be reserved directly in-process without spawning a suspended child. */
static int launch_child_with_reservation(void) {
    char self[MAX_PATH];
    GetModuleFileNameA(NULL, self, MAX_PATH);
    const char *cmd = GetCommandLineA();
    char line[4096];
    snprintf(line, sizeof(line), "%s --child", cmd);

    for (int attempt = 0; attempt < 4; ++attempt) {
        STARTUPINFOA si;
        PROCESS_INFORMATION pi;
        memset(&si, 0, sizeof(si));
        si.cb = sizeof(si);
        if (!CreateProcessA(self, line, NULL, NULL, TRUE, CREATE_SUSPENDED, NULL, NULL, &si, &pi)) {
            fprintf(stderr, "hulkhost: CreateProcess(child) failed (%lu)\n", (unsigned long)GetLastError());
            return 3;
        }
        /* Attach child to a Job Object so killing the parent never leaves an orphaned --child process. */
        HANDLE job = CreateJobObjectA(NULL, NULL);
        if (job) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli;
            memset(&jeli, 0, sizeof(jeli));
            jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            if (SetInformationJobObject(job, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli))) {
                AssignProcessToJobObject(job, pi.hProcess);
            }
        }
        void *r = VirtualAllocEx(pi.hProcess, (void *)(uintptr_t)GUEST_RESERVE_BASE, GUEST_RESERVE_SIZE, MEM_RESERVE,
                                 PAGE_NOACCESS);
        if (!r) {
            DWORD err = GetLastError();
            MEMORY_BASIC_INFORMATION mbi;
            int has_mbi = VirtualQueryEx(pi.hProcess, (void *)(uintptr_t)GUEST_RESERVE_BASE, &mbi, sizeof(mbi)) != 0;
            TerminateProcess(pi.hProcess, 3);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            if (job) CloseHandle(job);
            if (attempt + 1 < 4) continue;
            fprintf(stderr, "hulkhost: cannot reserve 0x%08X in child (%lu)\n", GUEST_RESERVE_BASE, (unsigned long)err);
            if (has_mbi)
                fprintf(stderr, "  occupied by alloc=%p size=0x%lX type=0x%lX\n", mbi.AllocationBase,
                        (unsigned long)mbi.RegionSize, (unsigned long)mbi.Type);
            return 3;
        }
        ResumeThread(pi.hThread);
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 0;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        if (job) CloseHandle(job);
        return (int)code;
    }
    return 3;
}
#endif

int main(int argc, char **argv) {
#ifdef _WIN64
    /* Reserve the 32-bit guest VA range directly in-process on x64 (no child relaunch). */
    int reserved = VirtualAlloc((void *)(uintptr_t)GUEST_RESERVE_BASE, GUEST_RESERVE_SIZE,
                                MEM_RESERVE, PAGE_NOACCESS) != NULL;
    if (!reserved) {
        MEMORY_BASIC_INFORMATION mbi0;
        reserved = VirtualQuery((void *)(uintptr_t)GUEST_RESERVE_BASE, &mbi0, sizeof(mbi0)) &&
                   mbi0.State == MEM_RESERVE &&
                   mbi0.AllocationBase == (void *)(uintptr_t)GUEST_RESERVE_BASE;
    }
#else
    int is_child = 0;
    for (int i = 1; i < argc; ++i)
        if (!strcmp(argv[i], "--child")) is_child = 1;
    if (!is_child) return launch_child_with_reservation();

    /* In the child the range was reserved by the parent before the process started. */
    MEMORY_BASIC_INFORMATION mbi0;
    int reserved = VirtualQuery((void *)(uintptr_t)GUEST_RESERVE_BASE, &mbi0, sizeof(mbi0)) &&
                   mbi0.State == MEM_RESERVE && mbi0.AllocationBase == (void *)(uintptr_t)GUEST_RESERVE_BASE;
#endif
    char exe_arg[MAX_PATH] = "", root_arg[MAX_PATH] = "", log_path[MAX_PATH] = "", script_arg[MAX_PATH] = "";
    char cfg_arg[MAX_PATH] = "";
    char guest_args[512] = "";
    int cli_windowed = 0;
    int cli_netplay = 0;
    int cli_net_port = 0;
    char cli_connect[128] = "";
    char cli_player_name[20] = "";
    char cli_difficulty[32] = "";
    int cli_skip_fmv = -1;
    int cli_master_vol = -1;
    int cli_music_vol = -1;
    int cli_voice_vol = -1;
    int cli_sfx_vol = -1;
#ifdef SH_ENHANCED
    int cli_preset = -1; /* -1 = use INI, 0 = --authentic, 1 = --enhanced */
    int cli_fixed_radar = -1;
    int cli_no_auto_turn = -1;
    int cli_pip_enabled = -1;
    int cli_pip_layout = -1;
    int cli_voice_lang = -1;
    int cli_open_overlay = -2; /* -2 = closed, -1 = hub, 0..5 = tab */
    char cli_extra_mission[MAX_PATH] = "";
#endif
    memset(&g_host, 0, sizeof(g_host));
    g_host.win_scale = 3;
    g_host.gamepad_index = -1;
    g_host.rng_seed = 0x00125295u; /* original Hal_GetFixedRngSeed (0x00432880) */
    GetModuleFileNameA(NULL, g_host.host_exe, MAX_PATH);

    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--exe") && i + 1 < argc) snprintf(exe_arg, sizeof(exe_arg), "%s", argv[++i]);
        else if (!strcmp(argv[i], "--root") && i + 1 < argc) snprintf(root_arg, sizeof(root_arg), "%s", argv[++i]);
        else if (!strcmp(argv[i], "--log") && i + 1 < argc) snprintf(log_path, sizeof(log_path), "%s", argv[++i]);
        else if (!strcmp(argv[i], "--config") && i + 1 < argc) snprintf(cfg_arg, sizeof(cfg_arg), "%s", argv[++i]);
        else if (!strcmp(argv[i], "--setup")) g_host.is_setup = 1;
        else if (!strcmp(argv[i], "--child")) {}
        else if (!strcmp(argv[i], "--shot-every") && i + 1 < argc) g_host.shot_every = strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--gl-shot-every") && i + 1 < argc) g_host.gl_shot_every = strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--exit-after") && i + 1 < argc) g_host.exit_after = strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--script") && i + 1 < argc) snprintf(script_arg, sizeof(script_arg), "%s", argv[++i]);
        else if (!strcmp(argv[i], "--deterministic")) g_host.deterministic = 1;
        else if (!strcmp(argv[i], "--fast")) g_host.fast_mode = 1;
        else if (!strcmp(argv[i], "--ab-verify")) g_host.ab_verify = 1;
        else if (!strcmp(argv[i], "--no-reimpl")) g_host.no_reimpl = 1;
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc) g_host.rng_seed = (uint32_t)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--max-frames") && i + 1 < argc) g_host.max_frames = strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--mission") && i + 1 < argc) snprintf(g_host.mission, sizeof(g_host.mission), "%s", argv[++i]);
        else if (!strcmp(argv[i], "--record") && i + 1 < argc) abs_path(argv[++i], g_host.record_path);
        else if (!strcmp(argv[i], "--replay") && i + 1 < argc) abs_path(argv[++i], g_host.replay_path);
        else if (!strcmp(argv[i], "--windowed")) {
            g_host.windowed = 1;
            cli_windowed = 1;
            if (i + 1 < argc && argv[i + 1][0] >= '1' && argv[i + 1][0] <= '9') g_host.win_scale = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--fullscreen")) {
            g_host.windowed = 0;
            cli_windowed = 1;
        } else if (!strcmp(argv[i], "--netplay")) {
            cli_netplay = 1;
        } else if (!strcmp(argv[i], "--connect") && i + 1 < argc) {
            cli_netplay = 1;
            snprintf(cli_connect, sizeof(cli_connect), "%s", argv[++i]);
        } else if (!strcmp(argv[i], "--port") && i + 1 < argc) {
            cli_net_port = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--name") && i + 1 < argc) {
            snprintf(cli_player_name, sizeof(cli_player_name), "%.18s", argv[++i]);
        } else if (!strcmp(argv[i], "--difficulty") && i + 1 < argc) {
            snprintf(cli_difficulty, sizeof(cli_difficulty), "%s", argv[++i]);
        } else if (!strcmp(argv[i], "--skip-fmv") || !strcmp(argv[i], "--no-fmv") || !strcmp(argv[i], "--skip-intro")) {
            cli_skip_fmv = 1;
        } else if (!strcmp(argv[i], "--no-audio") || !strcmp(argv[i], "--mute")) {
            cli_master_vol = 0;
        } else if (!strcmp(argv[i], "--volume") && i + 1 < argc) {
            cli_master_vol = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--music-volume") && i + 1 < argc) {
            cli_music_vol = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--voice-volume") && i + 1 < argc) {
            cli_voice_vol = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--sfx-volume") && i + 1 < argc) {
            cli_sfx_vol = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--gamepad-index") && i + 1 < argc) {
            g_host.gamepad_index = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--bg-gamepad")) {
            g_host.bg_gamepad = 1;
        } else if (!strcmp(argv[i], "--window-pos") && i + 1 < argc) {
            int wx = 0, wy = 0;
            if (sscanf(argv[++i], "%d,%d", &wx, &wy) == 2) {
                g_host.has_win_pos = 1;
                g_host.win_x = wx;
                g_host.win_y = wy;
            }
        } else if (!strcmp(argv[i], "--window-size") && i + 1 < argc) {
            int ww = 0, wh = 0;
            if (sscanf(argv[++i], "%dx%d", &ww, &wh) == 2 || sscanf(argv[i], "%d,%d", &ww, &wh) == 2) {
                g_host.win_w = ww;
                g_host.win_h = wh;
            }
#ifdef SH_ENHANCED
        } else if (!strcmp(argv[i], "--authentic") || !strcmp(argv[i], "--vanilla")) {
            cli_preset = 0;
        } else if (!strcmp(argv[i], "--enhanced")) {
            cli_preset = 1;
        } else if (!strcmp(argv[i], "--fixed-radar")) {
            cli_fixed_radar = 1;
        } else if (!strcmp(argv[i], "--no-auto-turn")) {
            cli_no_auto_turn = 1;
        } else if (!strcmp(argv[i], "--no-pip")) {
            cli_pip_enabled = 0;
        } else if (!strcmp(argv[i], "--pip-layout") && i + 1 < argc) {
            const char *pl = argv[++i];
            if (!_stricmp(pl, "top")) cli_pip_layout = (int)ENH_PIP_TOP;
            else if (!_stricmp(pl, "sides")) cli_pip_layout = (int)ENH_PIP_SIDES;
            else cli_pip_layout = (int)ENH_PIP_RIGHT_GRID;
            cli_pip_enabled = 1;
        } else if (!strcmp(argv[i], "--extra-mission") && i + 1 < argc) {
            snprintf(cli_extra_mission, sizeof(cli_extra_mission), "%s", argv[++i]);
        } else if (!strcmp(argv[i], "--voice-lang") && i + 1 < argc) {
            const char *vl = argv[++i];
            cli_voice_lang = (!_stricmp(vl, "jp") || !_stricmp(vl, "ja")) ? (int)ENH_VOICE_JP : (int)ENH_VOICE_EN;
        } else if (!strcmp(argv[i], "--open-overlay") && i + 1 < argc) {
            const char *ov = argv[++i];
            if (!_stricmp(ov, "hub") || !_stricmp(ov, "options")) cli_open_overlay = -1;
            else if (!_stricmp(ov, "video"))    cli_open_overlay = 0;
            else if (!_stricmp(ov, "audio"))    cli_open_overlay = 1;
            else if (!_stricmp(ov, "hud"))      cli_open_overlay = 2;
            else if (!_stricmp(ov, "controls")) cli_open_overlay = 3;
            else if (!_stricmp(ov, "extras"))   cli_open_overlay = 4;
            else if (!_stricmp(ov, "cheats"))   cli_open_overlay = 5;
#endif
        } else if (!strcmp(argv[i], "--")) {
            for (++i; i < argc; ++i) {
                strncat(guest_args, " ", sizeof(guest_args) - strlen(guest_args) - 1);
                strncat(guest_args, argv[i], sizeof(guest_args) - strlen(guest_args) - 1);
            }
        } else {
            fprintf(stderr, "unknown argument: %s\n", argv[i]);
            return 2;
        }
    }

    char host_dir[MAX_PATH];
    snprintf(host_dir, sizeof(host_dir), "%s", g_host.host_exe);
    char *slash = strrchr(host_dir, '\\');
    if (slash) *slash = '\0';
    char user_dir[MAX_PATH];
    snprintf(user_dir, sizeof(user_dir), "%s\\user", host_dir);
    _mkdir(user_dir);

    if (root_arg[0]) {
        if (is_disc_image_ext(root_arg)) {
            int interactive = (!g_host.deterministic && !g_host.exit_after && !g_host.replay_path[0]);
            if (extract_pc_disc_to_user(root_arg, user_dir, interactive, g_host.root) != 0) return 2;
        } else if (normalize_root_from_path(root_arg, g_host.root) != 0) {
            abs_path(root_arg, g_host.root);
        }
    } else if (load_saved_root(user_dir, g_host.root) != 0 && find_root(g_host.root) != 0) {
        int allow_prompt = (!g_host.deterministic && !g_host.exit_after && !g_host.replay_path[0]);
        if (!allow_prompt || pick_game_root_interactive(user_dir, g_host.root) != 0) {
            fprintf(stderr, "hulkhost: cannot find a directory containing HULKDATA\\BIN (use --root)\n");
            return 2;
        }
    }

    snprintf(s_crash_log_path, sizeof(s_crash_log_path), "%s\\crashes.log", user_dir);
    snprintf(g_host.shot_dir, sizeof(g_host.shot_dir), "%s\\shots", user_dir);
    if (g_host.shot_every || g_host.gl_shot_every) _mkdir(g_host.shot_dir);
#ifdef SH_ENHANCED
    if (!log_path[0]) snprintf(log_path, sizeof(log_path), "%s\\%s", user_dir,
                               g_host.is_setup ? "hulk_enhanced_setup.log" : "hulk_enhanced.log");
#else
    if (!log_path[0]) snprintf(log_path, sizeof(log_path), "%s\\%s", user_dir,
                               g_host.is_setup ? "hulkhost_setup.log" : "hulkhost.log");
#endif
    hl_open(log_path);

    const char *exe_name = g_host.is_setup ? "HULKSET.EXE" : "HULKW95.EXE";
    if (exe_arg[0]) abs_path(exe_arg, g_host.exe_path);
    else snprintf(g_host.exe_path, sizeof(g_host.exe_path), "%s\\HULKDATA\\BIN\\%s", g_host.root, exe_name);

    char digest[65] = "";
    if (sha256_file(g_host.exe_path, digest) != 0) hl_fatal("cannot read %s", g_host.exe_path);
    int known = 0;
    for (size_t i = 0; i < sizeof(k_known) / sizeof(k_known[0]); ++i)
        if (!strcmp(k_known[i].sha256, digest)) known = 1;
    if (!known) hl_fatal("%s has unknown SHA-256 %s; only the retail 1996 binaries are supported",
                         g_host.exe_path, digest);
    snprintf(g_host.exe_sha256, sizeof(g_host.exe_sha256), "%s", digest);
    oracle_init();

    char cfg_path[MAX_PATH];
    if (cfg_arg[0]) abs_path(cfg_arg, cfg_path);
#ifdef SH_ENHANCED
    else snprintf(cfg_path, sizeof(cfg_path), "%s\\hulk_enhanced.ini", user_dir);
#else
    else snprintf(cfg_path, sizeof(cfg_path), "%s\\hulk.ini", user_dir);
#endif
    host_config_load(cfg_path);
#ifdef SH_ENHANCED
    enh_config_load(cfg_path);
    if (cli_preset == 0) g_enh.preset_enhanced = 0;
    else if (cli_preset == 1) g_enh.preset_enhanced = 1;
    if (cli_fixed_radar == 1) g_enh.fixed_radar = 1;
    if (cli_no_auto_turn == 1) g_enh.no_auto_turn = 1;
    if (cli_pip_enabled >= 0) g_enh.pip_enabled = cli_pip_enabled;
    if (cli_pip_layout >= 0) g_enh.pip_layout = (EnhPipLayout)cli_pip_layout;
    if (cli_voice_lang >= 0) g_enh.voice_lang = (EnhVoiceLang)cli_voice_lang;
    enh_extras_scan(g_host.root, user_dir);
    if (cli_open_overlay >= -1) {
        enh_overlay_open_tab(cli_open_overlay);
    }
    if (cli_extra_mission[0]) {
        if (enh_extras_set_cli_override(cli_extra_mission, g_host.root, user_dir) != 0) {
            hl_fatal("cannot load --extra-mission '%s' (must be a 74796-byte PC .mis file)", cli_extra_mission);
        }
        if (!g_host.mission[0]) {
            snprintf(g_host.mission, sizeof(g_host.mission), "ORIG1");
        }
    }
#endif
    if (cli_netplay) g_cfg.net_enabled = 1;
    if (cli_net_port >= 1024 && cli_net_port <= 65535) g_cfg.net_port = cli_net_port;
    if (cli_connect[0]) host_config_set_connect(cli_connect);
    if (cli_player_name[0]) snprintf(g_cfg.net_player_name, sizeof(g_cfg.net_player_name), "%.18s", cli_player_name);
    if (cli_difficulty[0]) host_config_set_difficulty(cli_difficulty);
    if (cli_skip_fmv >= 0) g_cfg.skip_fmv = cli_skip_fmv;
    {
        char hl_buf[8], ta_buf[8];
        int is_hl = (GetEnvironmentVariableA("HULKHOST_HEADLESS", hl_buf, sizeof(hl_buf)) > 0 && strcmp(hl_buf, "1") == 0);
        int test_aud = (GetEnvironmentVariableA("HULK_TEST_AUDIO", ta_buf, sizeof(ta_buf)) > 0 && strcmp(ta_buf, "1") == 0);
        if (is_hl && !test_aud && cli_master_vol < 0) cli_master_vol = 0;
    }
    if (cli_master_vol >= 0) g_cfg.master_volume = (cli_master_vol > 100) ? 100 : cli_master_vol;
    if (cli_music_vol  >= 0) g_cfg.music_volume  = (cli_music_vol  > 100) ? 100 : cli_music_vol;
    if (cli_voice_vol  >= 0) g_cfg.voice_volume  = (cli_voice_vol  > 100) ? 100 : cli_voice_vol;
    if (cli_sfx_vol    >= 0) g_cfg.sfx_volume    = (cli_sfx_vol    > 100) ? 100 : cli_sfx_vol;
    if (!cli_windowed && !g_host.deterministic && !g_host.replay_path[0]) {
        g_host.windowed = g_cfg.fullscreen ? 0 : 1;
        g_host.win_scale = g_cfg.window_scale;
    }

    if (!reserved) hl_log("hulkhost: WARNING guest range 0x%08X was not pre-reserved by the launcher",
                          GUEST_RESERVE_BASE);
    hl_log("hulkhost: root=%s", g_host.root);
    hl_log("hulkhost: exe=%s (sha256 %s)", g_host.exe_path, digest);

    char reg_path[MAX_PATH];
    snprintf(reg_path, sizeof(reg_path), "%s\\registry.ini", user_dir);
    vreg_load(reg_path);
    if (!g_host.is_setup) {
        vreg_seed_defaults_if_missing();
    }
#ifdef SH_STANDALONE
    if (g_host.is_setup) {
        vreg_seed_defaults_if_missing();
        hl_log("hulk_standalone: --setup seeded default portable config at %s (HULKSET.EXE requires hulkhost.exe)",
               reg_path);
        hl_close();
        return 0;
    }
#endif
    if (script_arg[0]) {
        char sp[MAX_PATH];
        abs_path(script_arg, sp);
        if (script_load(sp) != 0) hl_fatal("cannot load script %s", sp);
    }

    if (!SetCurrentDirectoryA(g_host.root)) hl_fatal("cannot chdir to %s", g_host.root);
    SetProcessDPIAware();
#ifndef SH_STANDALONE
    {
        /* Opt this process out of DEP if the system policy allows it (OptIn/OptOut). */
        typedef BOOL(WINAPI * SetDepFn)(DWORD);
        SetDepFn set_dep = (SetDepFn)(void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetProcessDEPPolicy");
        if (set_dep) set_dep(0);
        if (seh_selftest() != 0) {
            hl_fatal("Guest SEH handlers are blocked: DEP is enforced for this process (system DEP policy "
                     "AlwaysOn?). Original exception handling cannot work.");
        }
        hl_log("hulkhost: SEH selftest OK (handlers in guest memory are dispatched)");
    }
#else
    sh_low_alloc_init();
#endif
    SetUnhandledExceptionFilter(crash_filter);

    char err[2048];
#ifdef SH_STANDALONE
    if (pe_load_data_only(g_host.exe_path, &g_host.img, err, sizeof(err)) != 0) {
        hl_fatal("%s", err);
    }
    reimpl_register_all();
    ab_install_all();
    oracle_install_hooks();
#else
    if (pe_load(g_host.exe_path, 0, shim_resolve, NULL, &g_host.img, err, sizeof(err)) != 0) {
        hl_fatal("%s", err);
    }
    hl_log("hulkhost: mapped at 0x%08X (size 0x%X), entry 0x%08X", (unsigned)(uintptr_t)g_host.img.base,
           g_host.img.size, (unsigned)((uintptr_t)g_host.img.base + g_host.img.entry_rva));
    oracle_install_hooks();
    if (!g_host.is_setup && !g_host.no_reimpl) {
        reimpl_register_all();
        ab_install_all();
    }
#endif

    /* The guest believes it was started as <root>\HulkW95.exe from the game root. */
    char guest_exe[MAX_PATH];
    snprintf(guest_exe, sizeof(guest_exe), "%s\\%s", g_host.root, g_host.is_setup ? "HulkSet.exe" : "HulkW95.exe");
    snprintf(g_host.cmdline, sizeof(g_host.cmdline), "\"%s\"%s", guest_exe, guest_args);
    snprintf(g_host.exe_path, sizeof(g_host.exe_path), "%s", guest_exe);

    /* Run the guest on its own thread with the stack size its PE header asks for (1 MB),
     * because the host main thread stack is deliberately tiny (see Makefile). */
#ifdef SH_STANDALONE
    SIZE_T stack = 0x100000;
    void *entry = NULL;
#else
    const IMAGE_NT_HEADERS32 *nt =
        (const IMAGE_NT_HEADERS32 *)(g_host.img.base + ((const IMAGE_DOS_HEADER *)g_host.img.base)->e_lfanew);
    SIZE_T stack = nt->OptionalHeader.SizeOfStackReserve ? nt->OptionalHeader.SizeOfStackReserve : 0x100000;
    void *entry = g_host.img.base + g_host.img.entry_rva;
#endif
    HANDLE th = CreateThread(NULL, stack, guest_thread, entry, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (!th) hl_fatal("CreateThread for guest failed (err %lu)", (unsigned long)GetLastError());
    /* Watchdog: if the guest stops presenting frames, sample where its main thread is. */
    unsigned long last_flips = (unsigned long)-1;
    while (WaitForSingleObject(th, 3000) == WAIT_TIMEOUT) {
        unsigned long f = ddshim_flip_count();
        if (f == last_flips) {
#ifdef _WIN64
            hl_log("watchdog: no flip for 3 s (flips=%lu)", f);
#else
            CONTEXT c;
            memset(&c, 0, sizeof(c));
            c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
            if (SuspendThread(th) != (DWORD)-1) {
                if (GetThreadContext(th, &c)) {
                    hl_log("watchdog: no flip for 3 s (flips=%lu); guest EIP=0x%08lX ESP=0x%08lX", f,
                           (unsigned long)c.Eip, (unsigned long)c.Esp);
                    const uint32_t *sp = (const uint32_t *)(uintptr_t)c.Esp;
                    int shown = 0;
                    for (int i = 0; i < 256 && shown < 10 && !IsBadReadPtr(sp + i, 4); ++i) {
                        if (sp[i] >= 0x00401000u && sp[i] < 0x00459000u) {
                            hl_log("watchdog:   [esp+0x%03X] 0x%08X", i * 4, sp[i]);
                            ++shown;
                        }
                    }
                }
                ResumeThread(th);
            }
#endif
        }
        last_flips = f;
    }
    host_gamepad_shutdown();
    hl_close();
    return 0;
}
