/*
 * hostlog.c - thread-safe diagnostic log for hulkhost.
 */
#include "host/hostlog.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static CRITICAL_SECTION s_cs;
static FILE *s_fp;
static int s_init;
static LARGE_INTEGER s_t0, s_freq;

void hl_open(const char *path) {
    if (!s_init) {
        InitializeCriticalSection(&s_cs);
        QueryPerformanceFrequency(&s_freq);
        QueryPerformanceCounter(&s_t0);
        s_init = 1;
    }
    s_fp = fopen(path, "w");
}

void hl_close(void) {
    if (!s_init) return;
    EnterCriticalSection(&s_cs);
    if (s_fp) {
        fflush(s_fp);
        fclose(s_fp);
        s_fp = NULL;
    }
    LeaveCriticalSection(&s_cs);
}

void hl_vlog(const char *fmt, va_list ap) {
    if (!s_init) return;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    /* Integer math only: shims run on guest threads whose x87 control word belongs to the guest. */
    long long us = (long long)((now.QuadPart - s_t0.QuadPart) * 1000000LL / s_freq.QuadPart);
    char buf[2048];
    vsnprintf(buf, sizeof(buf), fmt, ap);
    EnterCriticalSection(&s_cs);
    if (s_fp) {
        fprintf(s_fp, "[%7lld.%06lld][t%05lu] %s\n", us / 1000000LL, us % 1000000LL,
                (unsigned long)GetCurrentThreadId(), buf);
        fflush(s_fp);
    }
    fprintf(stderr, "[%7lld.%06lld] %s\n", us / 1000000LL, us % 1000000LL, buf);
    LeaveCriticalSection(&s_cs);
}

void hl_log(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    hl_vlog(fmt, ap);
    va_end(ap);
}

void hl_fatal(const char *fmt, ...) {
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    hl_log("FATAL: %s", buf);
    hl_close();
    if (GetEnvironmentVariableA("HULKHOST_HEADLESS", NULL, 0) == 0) {
        MessageBoxA(NULL, buf, "hulkhost fatal error", MB_OK | MB_ICONERROR);
    }
    TerminateProcess(GetCurrentProcess(), 0xDEAD);
    for (;;) {}
}
