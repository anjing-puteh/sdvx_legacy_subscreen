// Minimal Win32 shim so game.cpp / search.cpp / log.cpp can be unit-tested on Linux.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <ctime>
#include <string>
#include <chrono>
#include <thread>
#include <iconv.h>
#include <unicode/unorm2.h>
#include <unicode/ustring.h>

typedef unsigned long DWORD;
typedef unsigned long long ULONGLONG;
typedef int BOOL;
typedef void* HMODULE;
typedef void* HANDLE;
typedef void* LPVOID;
typedef const wchar_t* LPCWSTR;
#define WINAPI
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define CP_UTF8 65001
#define PAGE_EXECUTE_READWRITE 0x40
#define PAGE_READWRITE 0x04
#define MEM_RESERVE 0x2000
#define MEM_COMMIT 0x1000
#define ERROR_INSUFFICIENT_BUFFER 122

struct SYSTEMTIME { int wHour, wMinute, wSecond, wMilliseconds; };
inline void GetLocalTime(SYSTEMTIME* t) { *t = {0, 0, 0, 0}; }
inline void OutputDebugStringA(const char*) {}
inline DWORD GetModuleFileNameW(HMODULE, wchar_t* b, DWORD) { wcscpy(b, L"./x.dll"); return 7; }
inline FILE* _wfopen(const wchar_t* p, const wchar_t* m) {
    char a[512], b[16]; wcstombs(a, p, sizeof(a)); wcstombs(b, m, sizeof(b)); return fopen(a, b); }
inline int _wtoi(const wchar_t* s) { return (int)wcstol(s, nullptr, 10); }
inline ULONGLONG GetTickCount64() {
    return (ULONGLONG)std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline void Sleep(DWORD ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
static DWORD g_last_error = 0;
inline DWORD GetLastError() { return g_last_error; }

// MultiByteToWideChar for CP932 / UTF-8 via iconv. Supports the (src, -1) and (src, len) forms.
inline int MultiByteToWideChar(unsigned cp, DWORD, const char* src, int len, wchar_t* dst, int cap) {
    size_t n = len < 0 ? strlen(src) + 1 : (size_t)len;
    iconv_t cd = iconv_open("WCHAR_T", cp == 932 ? "CP932" : "UTF-8");
    std::wstring out(n + 1, L'\0');
    char* in = (char*)src; size_t inl = n;
    char* o = (char*)&out[0]; size_t ol = out.size() * sizeof(wchar_t);
    iconv(cd, &in, &inl, &o, &ol);
    iconv_close(cd);
    int count = (int)((out.size() * sizeof(wchar_t) - ol) / sizeof(wchar_t));
    if (dst && cap) { memcpy(dst, out.data(), std::min(count, cap) * sizeof(wchar_t)); }
    return count;
}

enum NORM_FORM { NormalizationC = 1, NormalizationD = 2, NormalizationKC = 5, NormalizationKD = 6 };
inline int NormalizeString(NORM_FORM f, const wchar_t* s, int len, wchar_t* dst, int cap) {
    UErrorCode e = U_ZERO_ERROR;
    const UNormalizer2* n = (f == NormalizationKC) ? unorm2_getNFKCInstance(&e) : unorm2_getNFKDInstance(&e);
    std::u16string u;
    for (int i = 0; i < len; i++) {
        uint32_t c = (uint32_t)s[i];
        if (c > 0xFFFF) { c -= 0x10000; u.push_back((char16_t)(0xD800 + (c >> 10))); u.push_back((char16_t)(0xDC00 + (c & 0x3FF))); }
        else u.push_back((char16_t)c);
    }
    std::u16string o(u.size() * 4 + 16, 0);
    int32_t ol = unorm2_normalize(n, (const UChar*)u.data(), (int32_t)u.size(), (UChar*)&o[0], (int32_t)o.size(), &e);
    std::wstring w;
    for (int i = 0; i < ol; i++) {
        uint32_t c = o[i];
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < ol) { c = 0x10000 + ((c - 0xD800) << 10) + (o[i + 1] - 0xDC00); i++; }
        w.push_back((wchar_t)c);
    }
    if (!dst || cap < (int)w.size()) { g_last_error = ERROR_INSUFFICIENT_BUFFER; return dst ? -(int)w.size() : (int)w.size(); }
    memcpy(dst, w.data(), w.size() * sizeof(wchar_t));
    return (int)w.size();
}

// Only declared so game.cpp's install() compiles; never called in the tests.
struct SYSTEM_INFO { DWORD dwAllocationGranularity; };
inline void GetSystemInfo(SYSTEM_INFO* s) { s->dwAllocationGranularity = 65536; }
inline void* VirtualAlloc(void*, size_t, DWORD, DWORD) { return nullptr; }
inline BOOL VirtualProtect(void*, size_t, DWORD, DWORD*) { return FALSE; }
inline HANDLE GetCurrentProcess() { return nullptr; }
inline BOOL FlushInstructionCache(HANDLE, const void*, size_t) { return TRUE; }
inline HMODULE GetModuleHandleW(const wchar_t*) { return nullptr; }
struct IMAGE_DOS_HEADER { long e_lfanew; };
struct IMAGE_FILE_HEADER { DWORD TimeDateStamp; };
struct IMAGE_OPTIONAL_HEADER64 { DWORD SizeOfImage; };
struct IMAGE_NT_HEADERS64 { IMAGE_FILE_HEADER FileHeader; IMAGE_OPTIONAL_HEADER64 OptionalHeader; };
#include <algorithm>
inline int WideCharToMultiByte(unsigned cp, DWORD, const wchar_t* src, int len, char* dst, int cap,
                               const char*, BOOL*) {
    size_t n = len < 0 ? wcslen(src) + 1 : (size_t)len;
    iconv_t cd = iconv_open(cp == 932 ? "CP932" : "UTF-8", "WCHAR_T");
    std::string out(n * 4 + 4, '\0');
    char* in = (char*)src; size_t inl = n * sizeof(wchar_t);
    char* o = &out[0]; size_t ol = out.size();
    iconv(cd, &in, &inl, &o, &ol);
    iconv_close(cd);
    int count = (int)(out.size() - ol);
    if (dst && cap) memcpy(dst, out.data(), std::min(count, cap));
    return count;
}
