#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <atomic>
#include <mutex>
#include "timing.h"
#include "log.h"

namespace timing {

static std::mutex g_mutex;
static std::wstring g_path, g_section;
static std::string g_card;  // hash of the active card, empty = guest
static std::wstring g_name;  // the active card's player name ("" = not known yet)
static std::string g_name_before;  // profile name in the game when the card was read
static bool g_name_pending = false;
static std::string g_last_card;   // the last card read (hash)
static std::string g_accepted;    // the game's profile name taken for this session
static std::string g_stale;       // the game's profile name when this session started
static ULONGLONG g_card_tick = 0, g_entry_tick = 0;
static ULONGLONG (*g_now)() = []() -> ULONGLONG { return GetTickCount64(); };
void test_clock(unsigned long long (*now)()) { g_now = now ? now : []() -> ULONGLONG { return GetTickCount64(); }; }
static Values g_values;
static std::atomic<uint32_t> g_rev{0};
static std::atomic<bool> g_ready{false};

static std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }

std::string hash_uid(const uint8_t* uid, size_t n) {
    // SHA-256("sdvx_legacy_subscreen:" + uid); only the first 8 bytes are kept.
    static const char salt[] = "sdvx_legacy_subscreen:";
    uint8_t digest[32] = {};
    BCRYPT_ALG_HANDLE alg = nullptr;
    bool ok = false;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0) {
        BCRYPT_HASH_HANDLE h = nullptr;
        if (BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0) {
            ok = BCryptHashData(h, (PUCHAR)salt, (ULONG)(sizeof(salt) - 1), 0) == 0 &&
                 BCryptHashData(h, (PUCHAR)uid, (ULONG)n, 0) == 0 && BCryptFinishHash(h, digest, 32, 0) == 0;
            BCryptDestroyHash(h);
        }
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    if (!ok) {  // FNV-1a 64 as a fallback (still not the card number)
        uint64_t x = 1469598103934665603ull;
        for (size_t i = 0; i < sizeof(salt) - 1; i++) x = (x ^ (uint8_t)salt[i]) * 1099511628211ull;
        for (size_t i = 0; i < n; i++) x = (x ^ uid[i]) * 1099511628211ull;
        for (int i = 0; i < 8; i++) digest[i] = (uint8_t)(x >> (56 - 8 * i));
    }
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (int i = 0; i < 8; i++) {
        out += hex[digest[i] >> 4];
        out += hex[digest[i] & 15];
    }
    return out;
}

// "1,-12,5" = custom on, audio -12 ms, draw +5 ms
static Values parse(const wchar_t* s) {
    Values v;
    int c = 0, a = 0, d = 0;
    if (swscanf(s, L"%d,%d,%d", &c, &a, &d) == 3) {
        v.custom = c != 0;
        v.audio_ms = std::clamp(a, kMinMs, kMaxMs);
        v.draw_ms = std::clamp(d, kMinMs, kMaxMs);
    }
    return v;
}

static bool load(const std::string& key, Values& out) {  // g_mutex held
    wchar_t buf[64] = {};
    GetPrivateProfileStringW(g_section.c_str(), widen(key).c_str(), L"", buf, 64, g_path.c_str());
    if (!buf[0]) return false;
    out = parse(buf);
    return true;
}

static void save(const std::string& key, const Values& v) {  // g_mutex held
    wchar_t buf[64];
    swprintf(buf, 64, L"%d,%d,%d", v.custom ? 1 : 0, v.audio_ms, v.draw_ms);
    WritePrivateProfileStringW(g_section.c_str(), widen(key).c_str(), buf, g_path.c_str());
}

void init(const char* section, const std::wstring& path) {
    std::lock_guard<std::mutex> lk(g_mutex);
    g_section = widen(section);
    g_path = path.empty() ? module_dir() + L"sdvx_legacy_subscreen_timing.ini" : path;
    g_card.clear();
    g_values = Values();
    load("guest", g_values);
    g_ready = true;
    g_rev++;
}

bool ready() { return g_ready.load(); }

static std::wstring load_name(const std::string& h) {  // g_mutex held
    wchar_t buf[64] = {};
    GetPrivateProfileStringW(g_section.c_str(), widen("name_" + h).c_str(), L"", buf, 64, g_path.c_str());
    return buf;
}

// The game's name bytes (Shift-JIS / ASCII) as text.
static std::wstring decode_name(const char* s) {
    wchar_t w[32] = {};
    int n = MultiByteToWideChar(932, 0, s, -1, w, 32);
    if (n <= 0) return L"";
    std::wstring r(w);
    while (!r.empty() && r.back() == L' ') r.pop_back();
    return r;
}

void on_card(const uint8_t* uid, size_t n, const char* name_before) {
    if (!g_ready.load() || !uid || !n) return;
    bool any = false;
    for (size_t i = 0; i < n; i++) any |= uid[i] != 0;
    if (!any) return;
    std::string h = hash_uid(uid, n);
    std::lock_guard<std::mutex> lk(g_mutex);
    g_card_tick = g_now();
    g_name_before = name_before ? name_before : "";
    g_name_pending = true;
    g_last_card = h;
    if (h == g_card) return;
    g_card = h;
    g_name = load_name(h);
    Values v;
    if (!load("card_" + h, v)) load("guest", v);  // a new card starts from the guest values
    g_values = v;
    g_rev++;
    logf("timing: card %s (custom %d, audio %+d ms, draw %+d ms)", h.substr(0, 6).c_str(), v.custom, v.audio_ms,
         v.draw_ms);
}

void use_guest() {
    std::lock_guard<std::mutex> lk(g_mutex);
    g_name_pending = false;
    if (g_card.empty() && g_name.empty()) return;
    g_card.clear();
    g_name.clear();
    g_values = Values();
    load("guest", g_values);
    g_rev++;
}

bool card_active() {
    std::lock_guard<std::mutex> lk(g_mutex);
    return !g_card.empty();
}

void poll(bool entry, const char* name, bool live_name) {
    ULONGLONG now = g_now();
    std::string n = name ? name : "";
    bool to_guest = false;
    {
        std::lock_guard<std::mutex> lk(g_mutex);
        if (entry) {
            if (now - g_entry_tick > 5000) {  // a new entry screen: a new session
                g_stale = n;  // whatever profile is in the game now is the previous session's
                // (VW / HH: the game clears its profile copy itself, so the name decides)
                if (!live_name && !g_card.empty() && now - g_card_tick > 20000) to_guest = true;
            }
            g_entry_tick = now;
        }
        if (live_name && n.empty() && !g_accepted.empty()) {  // the game cleared the profile
            g_accepted.clear();
            if (!g_card.empty() && now - g_card_tick > 20000) to_guest = true;  // session over
        }
        // a profile the game has just loaded (not the previous session's, not the one before the card)
        bool fresh = !n.empty() && n != g_accepted && n != g_stale && !(g_name_pending && n == g_name_before);
        if (!to_guest && fresh) {
            g_accepted = n;
            g_name_pending = false;
            if (g_card.empty() && !g_last_card.empty() && g_card_tick + 20000 >= g_entry_tick) {
                // a profile came in for the card read this session: use that card's timings
                g_card = g_last_card;
                Values v;
                if (!load("card_" + g_card, v)) load("guest", v);
                g_values = v;
                logf("timing: profile loaded, card %s restored", g_card.substr(0, 6).c_str());
            }
            std::wstring w = decode_name(n.c_str());
            if (!w.empty()) {
                g_name = w;
                if (g_ready.load() && !g_card.empty())
                    WritePrivateProfileStringW(g_section.c_str(), widen("name_" + g_card).c_str(), w.c_str(),
                                               g_path.c_str());
                logf("timing: player name loaded%s", g_card.empty() ? " (no card read)" : "");
            }
            g_rev++;
        }
    }
    if (to_guest) {
        use_guest();
        logf("timing: new session (guest until a card is read)");
    }
}

std::wstring label() {
    std::lock_guard<std::mutex> lk(g_mutex);
    if (!g_name.empty()) return g_name;  // the profile the game has loaded
    return g_card.empty() ? L"GUEST" : L"PLAYER";
}

Values get() {
    std::lock_guard<std::mutex> lk(g_mutex);
    return g_values;
}

void set(const Values& in) {
    Values v = in;
    v.audio_ms = std::clamp(v.audio_ms, kMinMs, kMaxMs);
    v.draw_ms = std::clamp(v.draw_ms, kMinMs, kMaxMs);
    std::lock_guard<std::mutex> lk(g_mutex);
    g_values = v;
    if (g_ready.load()) save(g_card.empty() ? "guest" : "card_" + g_card, v);
    g_rev++;
}

uint32_t revision() { return g_rev.load(); }

} // namespace timing
