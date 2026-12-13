/*
 * hostlog.h - thread-safe diagnostic log for hulkhost.
 */
#ifndef HOSTLOG_H
#define HOSTLOG_H

#include <stdarg.h>

void hl_open(const char *path);
void hl_close(void);
#ifdef __GNUC__
void hl_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#else
void hl_log(const char *fmt, ...);
#endif
void hl_vlog(const char *fmt, va_list ap);
/* Logs, flushes and terminates the process with a message box (fatal shim misuse). */
#ifdef __GNUC__
void hl_fatal(const char *fmt, ...) __attribute__((format(printf, 1, 2), noreturn));
#elif defined(_MSC_VER)
__declspec(noreturn) void hl_fatal(const char *fmt, ...);
#else
void hl_fatal(const char *fmt, ...);
#endif

#endif
