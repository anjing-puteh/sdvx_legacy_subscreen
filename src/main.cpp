#ifndef NOMINMAX
#define NOMINMAX  // windows.h must not define min/max macros (breaks std::min/std::max on MSVC)
#endif
// sdvx_legacy_subscreen.dll — load with spice64: spice64.exe -k sdvx_legacy_subscreen.dll
#include <windows.h>
#include <string>
#include "fps.h"
#include "game.h"
#include "log.h"
#include "spiceapi.h"
#include "ui.h"

HMODULE g_self = nullptr;

static std::wstring ini_str(const std::wstring& ini, const wchar_t* sec, const wchar_t* key,
                            const wchar_t* def) {
    wchar_t buf[512];
    GetPrivateProfileStringW(sec, key, def, buf, 512, ini.c_str());
    return buf;
}

static std::string narrow(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    return s;
}

static fps::Mode fps_mode() {
    wchar_t buf[16];
    std::wstring ini = module_dir() + L"sdvx_legacy_subscreen.ini";
    GetPrivateProfileStringW(L"graphics", L"fps_limit", L"auto", buf, 16, ini.c_str());
    std::wstring v = buf;
    if (v == L"off" || v == L"0") return fps::Mode::Off;
    if (v == L"on" || v == L"1") return fps::Mode::On;
    return fps::Mode::Auto;
}

static DWORD WINAPI init_thread(LPVOID) {
    // the game creates its Direct3D device early: catch its d3d9 import as soon as it's loaded
    if (!fps::hooked()) {
        fps::Mode m = fps_mode();
        for (int i = 0; i < 30000 && m != fps::Mode::Off; i++) {
            HMODULE g = GetModuleHandleW(L"soundvoltex.dll");
            if (g) { fps::hook_module(g, m); break; }
            Sleep(1);
        }
    }
    std::wstring dir = module_dir();
    log_init(dir + L"sdvx_legacy_subscreen.log");
    logf("sdvx_legacy_subscreen " SDVX_LS_VERSION " starting (pid %lu)", GetCurrentProcessId());
    fps::log_state();
    std::wstring ini = dir + L"sdvx_legacy_subscreen.ini";
    // Renamed from "SDVX Song Search" in v0.9: carry the old settings and character
    // table over once if only the old files are there.
    const wchar_t* pairs[][2] = {{L"sdvx_song_search.ini", L"sdvx_legacy_subscreen.ini"},
                                 {L"sdvx_song_search_chars.txt", L"sdvx_legacy_subscreen_chars.txt"}};
    for (auto& p : pairs) {
        std::wstring from = dir + p[0], to = dir + p[1];
        if (GetFileAttributesW(to.c_str()) == INVALID_FILE_ATTRIBUTES &&
            GetFileAttributesW(from.c_str()) != INVALID_FILE_ATTRIBUTES && CopyFileW(from.c_str(), to.c_str(), TRUE))
            logf("copied old %ls to %ls", p[0], p[1]);
    }

    ui::Config cfg;
    cfg.ini_path = ini;
    cfg.monitor = ini_str(ini, L"panel", L"monitor", L"auto");
    cfg.tenkey_visible = GetPrivateProfileIntW(L"panel", L"tenkey", 0, ini.c_str()) != 0;
    cfg.tenkey_left = ini_str(ini, L"panel", L"tenkey_side", L"left") != L"right";
    cfg.kana_keyboard = ini_str(ini, L"panel", L"keyboard", L"abc") == L"kana";
    cfg.music_dir = ini_str(ini, L"paths", L"music", L"");

    std::string host = narrow(ini_str(ini, L"api", L"host", L"127.0.0.1"));
    int port = GetPrivateProfileIntW(L"api", L"port", 1337, ini.c_str());
    std::string pass = narrow(ini_str(ini, L"api", L"password", L""));
    int unit = GetPrivateProfileIntW(L"api", L"keypad_unit", 0, ini.c_str());

    spiceapi::start(host, port, pass, unit);
    ui::start(cfg);
    if (!game::install()) {
        logf("running without game hooks: the panel can't load songs or jump");
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = inst;
        DisableThreadLibraryCalls(inst);
        // spice loads -k DLLs after the game DLL: hook its d3d9 import before it makes a device
        // (only memory writes here, nothing that would need the loader lock)
        if (HMODULE g = GetModuleHandleW(L"soundvoltex.dll")) fps::hook_module(g, fps_mode());
        // Only run inside the game process (spice loads -k DLLs there).
        HANDLE t = CreateThread(nullptr, 0, init_thread, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
