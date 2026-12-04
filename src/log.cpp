#ifndef NOMINMAX
#define NOMINMAX  // windows.h must not define min/max macros (breaks std::min/std::max on MSVC)
#endif
#include "log.h"
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <mutex>

static std::mutex g_log_mutex;
static FILE* g_log = nullptr;

extern HMODULE g_self;

std::wstring module_dir() {
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(g_self, buf, MAX_PATH);
    std::wstring p(buf);
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? L"" : p.substr(0, s + 1);
}

void log_init(const std::wstring& path) {
    std::lock_guard<std::mutex> lk(g_log_mutex);
    if (!g_log) {
        g_log = _wfopen(path.c_str(), L"w");
    }
}

void logf(const char* fmt, ...) {
    char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    SYSTEMTIME t;
    GetLocalTime(&t);
    std::lock_guard<std::mutex> lk(g_log_mutex);
    if (g_log) {
        fprintf(g_log, "[%02d:%02d:%02d.%03d] %s\n", t.wHour, t.wMinute, t.wSecond,
                t.wMilliseconds, msg);
        fflush(g_log);
    }
    char dbg[1100];
    snprintf(dbg, sizeof(dbg), "[sdvx_legacy_subscreen] %s\n", msg);
    OutputDebugStringA(dbg);
}
