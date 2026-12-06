#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "jackets.h"
#include "ifs.h"
#include "log.h"
#include <windows.h>
#include "gdip.h"
#include <condition_variable>
#include <cstring>
#include <deque>
#include <list>
#include <map>
#include <mutex>
#include <new>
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
// BOOTH: texture packs data\graphics\psd_jacket00..09.bin (TXP2) holding jk_001_NNNN_C images
struct TxpImage { int file, tex, x, y, w, h; };
static std::vector<std::wstring> g_txp_files;
static std::map<std::pair<int, int>, TxpImage> g_txp;  // (id, chart 1-3) -> where it is
static std::wstring g_txp_dir;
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

// ---------------------------------------------------------------------------
// TXP2 (BOOTH psd_jacketNN.bin), all big-endian:
//   0x18 texture count, 0x1c texture table {name off, size, data off} x count,
//   0x24 image count, 0x28 image table {u16 texture, u16 x0, y0, x1, y1 (half-pixels)},
//   0x2c NAMP: +0x10 count, +0x18 entries {hash, image index, name off}.
//   Texture data: {u32 size, u32 compressed} + avslz -> "TXDT" header (0x40 bytes:
//   +0x10 u16 width, +0x12 u16 height, +0x17 format; 0x20 = B,G,R,A bytes) + pixels.
// ---------------------------------------------------------------------------
static uint32_t rbe32(const std::vector<uint8_t>& d, size_t o) {
    return o + 4 <= d.size() ? (uint32_t)d[o] << 24 | (uint32_t)d[o + 1] << 16 | (uint32_t)d[o + 2] << 8 | d[o + 3] : 0;
}
static int rbe16(const std::vector<uint8_t>& d, size_t o) { return o + 2 <= d.size() ? d[o] << 8 | d[o + 1] : 0; }

static bool read_file(const std::wstring& path, std::vector<uint8_t>& data, size_t limit = 0) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    uint8_t buf[65536];
    size_t got;
    while ((got = fread(buf, 1, sizeof(buf), f)) > 0) {
        data.insert(data.end(), buf, buf + got);
        if (limit && data.size() >= limit) break;
    }
    fclose(f);
    return true;
}

static void index_txp(int file, const std::wstring& path) {
    std::vector<uint8_t> d;
    if (!read_file(path, d, 1 << 16) || d.size() < 0x30 || memcmp(d.data(), "TXP2", 4) != 0) return;
    uint32_t n_img = rbe32(d, 0x24), img_tab = rbe32(d, 0x28), namp = rbe32(d, 0x2c);
    uint32_t n_names = rbe32(d, namp + 0x10), names = rbe32(d, namp + 0x18);
    if (n_img > 4096 || n_names > 4096) return;
    for (uint32_t i = 0; i < n_names; i++) {
        uint32_t idx = rbe32(d, names + 12 * i + 4), noff = rbe32(d, names + 12 * i + 8);
        if (idx >= n_img || noff >= d.size()) continue;
        std::string name((const char*)d.data() + noff, strnlen((const char*)d.data() + noff, d.size() - noff));
        int ver = 0, id = 0, chart = 0;
        if (sscanf(name.c_str(), "jk_%d_%d_%d", &ver, &id, &chart) != 3 || id <= 0 || chart < 1 || chart > 5) continue;
        size_t e = img_tab + 10 * idx;
        int tex = rbe16(d, e), x0 = rbe16(d, e + 2) / 2, y0 = rbe16(d, e + 4) / 2, x1 = rbe16(d, e + 6) / 2,
            y1 = rbe16(d, e + 8) / 2;
        if (x1 <= x0 || y1 <= y0) continue;
        g_txp[{id, chart}] = TxpImage{file, tex, x0, y0, x1 - x0, y1 - y0};
    }
}

static bool find_txp(const std::wstring& override_dir) {
    std::vector<std::wstring> cands;
    if (!override_dir.empty()) cands.push_back(override_dir);
    wchar_t buf[MAX_PATH] = {};
    HMODULE game = GetModuleHandleW(L"soundvoltex.dll");
    if (game && GetModuleFileNameW(game, buf, MAX_PATH)) {
        std::wstring mod_dir = parent(buf), root = parent(mod_dir);
        for (const wchar_t* sub : {L"\\data\\graphics", L"\\data\\graphics00", L"\\data", L"\\contents\\data\\graphics"})
            cands.push_back(root + sub);
        cands.push_back(mod_dir + L"\\data\\graphics");
    }
    if (GetCurrentDirectoryW(MAX_PATH, buf)) {
        cands.push_back(std::wstring(buf) + L"\\data\\graphics");
        cands.push_back(std::wstring(buf) + L"\\contents\\data\\graphics");
    }
    for (const auto& c : cands) {
        if (!file_exists(c + L"\\psd_jacket00.bin")) continue;
        g_txp_dir = c;
        for (int i = 0; i < 100; i++) {
            wchar_t name[32];
            swprintf(name, 32, L"\\psd_jacket%02d.bin", i);
            if (!file_exists(c + name)) break;
            g_txp_files.push_back(c + name);
            index_txp((int)g_txp_files.size() - 1, c + name);
        }
        return !g_txp.empty();
    }
    return false;
}

// Reads one jacket out of a psd_jacket texture without holding the whole file or the
// whole 2048 x 2048 texture in memory (BOOTH is 32-bit and its address space is nearly
// full; big blocks fail there). The file is read in small pieces and the avslz stream is
// unpacked through a 4 KB ring: a back-reference reaches at most 4095 bytes back (12-bit
// distance). Only the pixels inside the jacket's rectangle are kept, and unpacking stops
// once its last row is done.
class ChunkReader {
public:
    ChunkReader(FILE* f, uint32_t n) : f_(f), left_(n) {}
    bool next(uint8_t& b) {
        if (pos_ == len_) {
            if (!left_) return false;
            size_t want = left_ < sizeof(buf_) ? left_ : sizeof(buf_);
            len_ = fread(buf_, 1, want, f_);
            pos_ = 0;
            if (!len_) return false;
            left_ -= (uint32_t)len_;
        }
        b = buf_[pos_++];
        return true;
    }
private:
    FILE* f_;
    uint32_t left_;
    uint8_t buf_[32768];
    size_t len_ = 0, pos_ = 0;
};

static bool fread_be32(FILE* f, long off, uint32_t& v) {
    uint8_t b[4];
    if (fseek(f, off, SEEK_SET) != 0 || fread(b, 1, 4, f) != 4) return false;
    v = (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
    return true;
}

// Fills px (im.w * im.h words, 0xAARRGGBB) with the jacket's pixels.
static bool txp_crop(const TxpImage& im, std::vector<uint32_t>& px) {
    FILE* f = _wfopen(g_txp_files[im.file].c_str(), L"rb");
    if (!f) return false;
    struct Closer { FILE* f; ~Closer() { fclose(f); } } closer{f};
    uint32_t n_tex = 0, tab = 0, off = 0, usize = 0, csize = 0;
    if (!fread_be32(f, 0x18, n_tex) || !fread_be32(f, 0x1c, tab) || (uint32_t)im.tex >= n_tex) return false;
    if (!fread_be32(f, (long)(tab + 12 * im.tex + 8), off) || !fread_be32(f, (long)off, usize) ||
        !fread_be32(f, (long)off + 4, csize))
        return false;
    if (usize < 0x40 || usize > (64u << 20) || fseek(f, (long)off + 8, SEEK_SET) != 0) return false;

    ChunkReader in(f, csize);
    uint8_t ring[4096];
    uint8_t hdr[0x40];
    uint32_t out = 0;           // bytes unpacked so far
    int tw = 0, th = 0;         // texture size, known once the header is in
    uint32_t start = 0, end = 0;  // byte range holding the jacket's rows
    uint8_t* dst = nullptr;
    auto put = [&](uint8_t b) {
        ring[out & 4095] = b;
        if (out < 0x40) {
            hdr[out] = b;
            if (out == 0x3f) {
                if (memcmp(hdr, "TXDT", 4) != 0) return false;
                tw = hdr[0x10] << 8 | hdr[0x11];
                th = hdr[0x12] << 8 | hdr[0x13];
                int fmt = hdr[0x17];
                if (fmt != 0x20 || tw <= 0 || th <= 0 || im.x + im.w > tw || im.y + im.h > th ||
                    0x40 + (uint64_t)tw * th * 4 > usize) {
                    static int logged = 0;
                    if (logged++ < 5) logf("jackets: psd_jacket texture format %d (%dx%d) not handled", fmt, tw, th);
                    return false;
                }
                start = 0x40 + ((uint32_t)im.y * tw + im.x) * 4;
                end = 0x40 + ((uint32_t)(im.y + im.h - 1) * tw + im.x + im.w) * 4;
                px.assign((size_t)im.w * im.h, 0);
                dst = (uint8_t*)px.data();
            }
        } else if (out >= start && out < end) {
            uint32_t q = (out - 0x40) >> 2;  // pixel index in the texture
            int x = (int)(q % (uint32_t)tw) - im.x, y = (int)(q / (uint32_t)tw) - im.y;
            if (x >= 0 && x < im.w) dst[((size_t)y * im.w + x) * 4 + (out & 3)] = b;  // B,G,R,A bytes
        }
        out++;
        return true;
    };
    uint8_t flag = 0, b0 = 0, b1 = 0;
    while (out < usize && (!end || out < end)) {
        if (!in.next(flag)) break;
        for (int bit = 0; bit < 8 && out < usize && (!end || out < end); bit++, flag >>= 1) {
            if (flag & 1) {
                if (!in.next(b0) || !put(b0)) return false;
            } else {
                if (!in.next(b0) || !in.next(b1)) return false;
                unsigned w = (unsigned)b0 << 8 | b1;
                if (w == 0) return false;
                unsigned dist = w >> 4, len = (w & 0xF) + 3;
                for (unsigned k = 0; k < len; k++)
                    if (!put(dist <= out ? ring[(out - dist) & 4095] : 0)) return false;
            }
        }
    }
    if (!end || out < end) return false;  // stream ended before the jacket was complete
    for (auto& p : px) p |= 0xFF000000u;
    return true;
}

// The last few cropped jackets (each well under 1 MB): one chart is asked for at several sizes.
struct TxpCrop { int file = -1, tex = -1, x = 0, y = 0; std::vector<uint32_t> px; };
static TxpCrop g_crops[4];
static int g_crop_next = 0;

static const TxpCrop* txp_jacket(const TxpImage& im) {
    for (auto& c : g_crops)
        if (c.file == im.file && c.tex == im.tex && c.x == im.x && c.y == im.y && !c.px.empty()) return &c;
    TxpCrop& c = g_crops[g_crop_next];
    g_crop_next = (g_crop_next + 1) % 4;
    c.file = -1;
    if (!txp_crop(im, c.px)) {
        c.px.clear();
        c.px.shrink_to_fit();
        return nullptr;
    }
    c.file = im.file;
    c.tex = im.tex;
    c.x = im.x;
    c.y = im.y;
    return &c;
}

static Gdiplus::Bitmap* scale(Gdiplus::Bitmap& src, int size);

static Gdiplus::Bitmap* load_txp_scaled(int id, int slot, int size) {
    for (int n = slot + 1; n >= 1; n--) {  // a chart without its own jacket uses a lower one
        auto it = g_txp.find({id, n});
        if (it == g_txp.end()) continue;
        const TxpImage& im = it->second;
        const TxpCrop* c = txp_jacket(im);
        if (!c) continue;
        Gdiplus::Bitmap src(im.w, im.h, im.w * 4, PixelFormat32bppARGB, (BYTE*)c->px.data());
        return scale(src, size);
    }
    return nullptr;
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
    if (fseek(f, 0, SEEK_END) == 0) {  // one block of the exact size, not a growing one
        long n = ftell(f);
        if (n > 0 && n < (64L << 20)) {
            data.resize((size_t)n);
            fseek(f, 0, SEEK_SET);
            data.resize(fread(data.data(), 1, data.size(), f));
        }
    }
    fclose(f);
    if (data.empty()) return nullptr;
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
        Gdiplus::Bitmap* bmp = nullptr;
        // Out of memory (or any other C++ error) only costs this jacket: an exception left
        // to escape this thread would end the whole game.
        try {
            std::wstring path = g_dir.empty() ? L"" : pick_file(id, ascii, slot, size);
            bmp = path.empty() ? nullptr : load_scaled(path, size);
            if (!bmp && !g_txp.empty()) bmp = load_txp_scaled(id, slot, size);
            if (!bmp && !g_ifs.empty()) {
                for (const auto& p : ifs_candidates(id, slot)) {  // next one if a file can't be read
                    bmp = load_ifs_scaled(p, size);
                    if (bmp) break;
                }
            }
        } catch (const std::bad_alloc&) {
            delete bmp;
            bmp = nullptr;
            static int logged = 0;
            if (logged++ < 5) logf("jackets: out of memory loading jacket %d chart %d, skipped", id, slot + 1);
        } catch (...) {
            delete bmp;
            bmp = nullptr;
            static int logged = 0;
            if (logged++ < 5) logf("jackets: error loading jacket %d chart %d, skipped", id, slot + 1);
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
    if (g_jk_dir.empty() && find_txp(override_dir))  // BOOTH: texture packs
        logf("jackets: %zu jackets in %zu psd_jacket files (%ls)", g_txp.size(), g_txp_files.size(), g_txp_dir.c_str());
    if (g_txp.empty() && (g_jk_dir.empty() || g_jk_dir != override_dir))
        g_dir = find_music_dir(g_jk_dir.empty() ? override_dir : L"");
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
