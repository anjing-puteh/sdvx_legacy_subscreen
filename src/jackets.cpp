#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "jackets.h"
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

static std::wstring g_dir;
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

static Gdiplus::Bitmap* load_scaled(const std::wstring& path, int size) {
    Gdiplus::Bitmap src(path.c_str());
    if (src.GetLastStatus() != Gdiplus::Ok || src.GetWidth() == 0) return nullptr;
    auto* out = new Gdiplus::Bitmap(size, size, PixelFormat32bppPARGB);
    Gdiplus::Graphics g(out);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    g.DrawImage(&src, Gdiplus::Rect(0, 0, size, size));
    return out;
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
    g_dir = find_music_dir(override_dir);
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
