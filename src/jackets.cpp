#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "jackets.h"
#include "ifs.h"
#include "log.h"
#include <windows.h>
#include "gdip.h"
#include <condition_variable>
#include <deque>
#include <list>
#include <map>
#include <mutex>
#include <thread>
#include <tuple>
#include <vector>

namespace jackets {

using Key = std::tuple<int, int, int>;  // id, slot, size

struct Entry {
    Gdiplus::Bitmap* bmp = nullptr;  // null = loaded but no file
    bool done = false;
};

static std::wstring g_dir;     // VIVID WAVE: data\music (PNG jackets in song folders)
static std::wstring g_jk_dir;  // HEAVENLY HAVEN: data\graphics\jk (.ifs archives)
// (id, chart number 1-5, suffix 0 = none / 1 = _b / 2 = _s) -> .ifs path
static std::map<std::tuple<int, int, int>, std::wstring> g_ifs;
static HWND g_notify = nullptr;
static UINT g_msg = 0;
static std::mutex g_mtx;
static std::condition_variable g_cv;
static std::map<Key, Entry> g_cache;
static std::list<Key> g_lru;  // front = most recent
static std::deque<std::tuple<Key, std::wstring>> g_queue;
static const size_t kMaxEntries = 400;

static bool dir_exists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static bool file_exists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static std::wstring parent(const std::wstring& p) {
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? L"" : p.substr(0, s);
}

static std::wstring find_music_dir(const std::wstring& override_dir) {
    std::vector<std::wstring> cands;
    if (!override_dir.empty()) cands.push_back(override_dir);
    wchar_t buf[MAX_PATH] = {};
    HMODULE game = GetModuleHandleW(L"soundvoltex.dll");
    if (game && GetModuleFileNameW(game, buf, MAX_PATH)) {
        std::wstring mod_dir = parent(buf);              // ...\contents\modules
        cands.push_back(parent(mod_dir) + L"\\data\\music");  // ...\contents\data\music
        cands.push_back(mod_dir + L"\\data\\music");
    }
    if (GetCurrentDirectoryW(MAX_PATH, buf)) cands.push_back(std::wstring(buf) + L"\\data\\music");
    for (const auto& c : cands) {
        if (dir_exists(c)) return c;
    }
    logf("jackets: no data\\music folder found; set [paths] music= in the ini");
    return L"";
}

static bool has_ifs(const std::wstring& dir) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\jk_*.ifs").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    FindClose(h);
    return true;
}

static std::wstring find_jk_dir(const std::wstring& override_dir) {
    std::vector<std::wstring> cands;
    if (!override_dir.empty()) cands.push_back(override_dir);
    wchar_t buf[MAX_PATH] = {};
    HMODULE game = GetModuleHandleW(L"soundvoltex.dll");
    if (game && GetModuleFileNameW(game, buf, MAX_PATH)) {
        std::wstring mod_dir = parent(buf);
        cands.push_back(parent(mod_dir) + L"\\data\\graphics\\jk");
        cands.push_back(mod_dir + L"\\data\\graphics\\jk");
        cands.push_back(parent(mod_dir) + L"\\contents\\data\\graphics\\jk");
    }
    if (GetCurrentDirectoryW(MAX_PATH, buf)) {
        cands.push_back(std::wstring(buf) + L"\\data\\graphics\\jk");
        cands.push_back(std::wstring(buf) + L"\\contents\\data\\graphics\\jk");
    }
    for (const auto& c : cands)
        if (dir_exists(c) && has_ifs(c)) return c;
    return L"";
}

// jk_VVV_NNNN_D.ifs / jk_VVV_NNNN_D_b.ifs / jk_VVV_NNNN_D_s.ifs
static void index_ifs(const std::wstring& dir) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\jk_*.ifs").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        int ver = 0, id = 0, n = 0;
        wchar_t suffix[8] = {};
        int got = swscanf(fd.cFileName, L"jk_%d_%d_%d_%1[bs].ifs", &ver, &id, &n, suffix);
        if (got < 3 || id <= 0 || n < 1 || n > 5) continue;
        int sfx = got == 4 ? (suffix[0] == L'b' ? 1 : 2) : 0;
        g_ifs[std::make_tuple(id, n, sfx)] = dir + L"\\" + fd.cFileName;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

// Every .ifs that could stand for this chart, best first. The big (_b) archive is
// preferred at every size: it is scaled down anyway, and the plain / _s archives may
// store their texture in another way.
static std::vector<std::wstring> ifs_candidates(int id, int slot) {
    std::vector<std::wstring> out;
    const int order[] = {1, 0, 2};
    for (int n = slot + 1; n >= 1; n--)
        for (int k : order) {
            auto it = g_ifs.find(std::make_tuple(id, n, k));
            if (it != g_ifs.end()) out.push_back(it->second);
        }
    return out;
}

// Picks the best existing file for this chart. Big sizes prefer the _b file.
static std::wstring pick_file(int id, const std::wstring& ascii, int slot, int size) {
    wchar_t folder[400];
    swprintf(folder, 400, L"%ls\\%04d_%ls\\", g_dir.c_str(), id, ascii.c_str());
    const wchar_t* order_big[] = {L"_b", L"", L"_s"};
    const wchar_t* order_small[] = {L"", L"_s", L"_b"};
    const wchar_t** order = size > 200 ? order_big : order_small;
    for (int n = slot + 1; n >= 1; n--) {
        for (int k = 0; k < 3; k++) {
            wchar_t name[64];
            swprintf(name, 64, L"jk_%04d_%d%ls.png", id, n, order[k]);
            std::wstring p = std::wstring(folder) + name;
            if (file_exists(p)) return p;
        }
    }
    return L"";
}

static Gdiplus::Bitmap* scale(Gdiplus::Bitmap& src, int size) {
    auto* out = new Gdiplus::Bitmap(size, size, PixelFormat32bppPARGB);
    Gdiplus::Graphics g(out);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    g.DrawImage(&src, Gdiplus::Rect(0, 0, size, size));
    return out;
}

static Gdiplus::Bitmap* load_ifs_scaled(const std::wstring& path, int size) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return nullptr;
    std::vector<uint8_t> data;
    uint8_t buf[65536];
    size_t got;
    while ((got = fread(buf, 1, sizeof(buf), f)) > 0) data.insert(data.end(), buf, buf + got);
    fclose(f);
    std::vector<uint32_t> px;
    int w = 0, h = 0;
    std::string err;
    if (!ifs::load_image(data, px, w, h, &err)) {
        static int logged = 0;
        if (logged++ < 20) logf("jackets: can't read %ls: %s", path.c_str(), err.c_str());
        return nullptr;
    }
    Gdiplus::Bitmap src(w, h, w * 4, PixelFormat32bppARGB, (BYTE*)px.data());
    return scale(src, size);
}

static Gdiplus::Bitmap* load_scaled(const std::wstring& path, int size) {
    if (path.size() > 4 && _wcsicmp(path.c_str() + path.size() - 4, L".ifs") == 0) return load_ifs_scaled(path, size);
    Gdiplus::Bitmap src(path.c_str());
    if (src.GetLastStatus() != Gdiplus::Ok || src.GetWidth() == 0) return nullptr;
    return scale(src, size);
}

static void worker() {
    for (;;) {
        Key key;
        std::wstring ascii;
        {
            std::unique_lock<std::mutex> lk(g_mtx);
            g_cv.wait(lk, [] { return !g_queue.empty(); });
            // newest request first: that's what's on screen now
            std::tie(key, ascii) = g_queue.back();
            g_queue.pop_back();
        }
        int id = std::get<0>(key), slot = std::get<1>(key), size = std::get<2>(key);
        std::wstring path = g_dir.empty() ? L"" : pick_file(id, ascii, slot, size);
        Gdiplus::Bitmap* bmp = path.empty() ? nullptr : load_scaled(path, size);
        if (!bmp && !g_ifs.empty()) {
            for (const auto& p : ifs_candidates(id, slot)) {  // next one if a file can't be read
                bmp = load_ifs_scaled(p, size);
                if (bmp) break;
            }
        }
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            auto it = g_cache.find(key);
            if (it != g_cache.end()) {
                it->second.bmp = bmp;
                it->second.done = true;
            } else {
                delete bmp;
            }
        }
        if (g_notify) PostMessageW(g_notify, g_msg, 0, 0);
    }
}

void start(const std::wstring& override_dir, HWND notify, UINT notify_msg) {
    g_notify = notify;
    g_msg = notify_msg;
    g_jk_dir = find_jk_dir(override_dir);  // older games: .ifs archives in data\graphics\jk
    if (!g_jk_dir.empty()) {
        index_ifs(g_jk_dir);
        logf("jackets: %zu .ifs files in %ls", g_ifs.size(), g_jk_dir.c_str());
    }
    if (g_jk_dir.empty() || g_jk_dir != override_dir) g_dir = find_music_dir(g_jk_dir.empty() ? override_dir : L"");
    if (!g_dir.empty()) logf("jackets: using %ls", g_dir.c_str());
    std::thread(worker).detach();
}

std::wstring music_dir() { return g_dir; }

// UI thread only (the bitmaps are only drawn there).
Gdiplus::Bitmap* get(int id, const std::wstring& ascii, int slot, int size) {
    if (id <= 0) return nullptr;
    Key key{id, slot, size};
    std::lock_guard<std::mutex> lk(g_mtx);
    auto it = g_cache.find(key);
    if (it != g_cache.end()) {
        g_lru.remove(key);
        g_lru.push_front(key);
        return it->second.done ? it->second.bmp : nullptr;
    }
    g_cache[key] = Entry{};
    g_lru.push_front(key);
    g_queue.emplace_back(key, ascii);
    if (g_queue.size() > 64) {
        // Scrolled past: drop the oldest request and forget it, so it's asked for again
        // if it comes back on screen.
        Key old = std::get<0>(g_queue.front());
        g_queue.pop_front();
        g_cache.erase(old);
        g_lru.remove(old);
    }
    while (g_cache.size() > kMaxEntries) {
        Key old = g_lru.back();
        g_lru.pop_back();
        auto o = g_cache.find(old);
        if (o != g_cache.end() && o->second.done) {
            delete o->second.bmp;
            g_cache.erase(o);
        } else {
            g_lru.push_front(old);  // still loading; keep it
            break;
        }
    }
    g_cv.notify_one();
    return nullptr;
}

} // namespace jackets
