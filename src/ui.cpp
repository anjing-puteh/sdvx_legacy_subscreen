// Touch panel window, styled after the cabinet subscreen: top bar with the tenkey button
// (top left) and HOME / OPTION / SONG SEARCH tabs, a home screen with two big round
// buttons, the song search screen (current song on the left, results on the right,
// hideable ABC / kana keyboard) and an option screen for the panel's own settings.
// Never takes focus from the game (WS_EX_NOACTIVATE, MA_NOACTIVATE, PA_NOACTIVATE).
#include "gdip.h"
#include "ui.h"
#include "fps.h"
#include "game.h"
#include "timing.h"
#include "jackets.h"
#include "log.h"
#include "search.h"
#include "spiceapi.h"
#include "theme.h"
#include <windowsx.h>
#include <cmath>
#include <cwctype>
#include <map>
#include <memory>
#include <thread>
#include <vector>

using namespace Gdiplus;

namespace ui {

static const int STAGE_W = 1920, STAGE_H = 1080;
static const UINT WM_JACKET = WM_APP + 1;

// ---------------------------------------------------------------------------
// Colours
// ---------------------------------------------------------------------------
static Color rgba(int r, int g, int b, int a = 255) { return Color((BYTE)a, (BYTE)r, (BYTE)g, (BYTE)b); }
// Theme colours (set by apply_theme). LIME = accent, GOLD = highlight; the names are
// from the original lime look.
static Color LIME, LIME_DIM, GOLD, BG_TOP, BG_BOTTOM, LATTICE, GLOW_L, GLOW_R, GLOW_C;

static Color from_rgb(uint32_t c, int a = 255) {
    return Color((BYTE)a, (BYTE)theme::r_of(c), (BYTE)theme::g_of(c), (BYTE)theme::b_of(c));
}
static Color alpha(const Color& c, int a) { return Color((BYTE)a, c.GetR(), c.GetG(), c.GetB()); }
// t = 0 -> a, t = 1 -> b
static Color mix(const Color& a, const Color& b, float t) {
    auto m = [t](BYTE x, BYTE y) { return (BYTE)std::lround(x + (y - x) * t); };
    return Color(m(a.GetA(), b.GetA()), m(a.GetR(), b.GetR()), m(a.GetG(), b.GetG()), m(a.GetB(), b.GetB()));
}
static Color darker(const Color& c, float t) { return mix(c, Color(255, 0, 0, 0), t); }
// Black or white, whichever reads better on c.
static Color on_color(const Color& c) {
    float lum = 0.299f * c.GetR() + 0.587f * c.GetG() + 0.114f * c.GetB();
    return lum > 150 ? Color(255, 10, 12, 10) : Color(255, 255, 255, 255);
}
// Text colours of the current UI style (set_skin_colors): on panels, on the background, dimmed.
static Color INK = rgba(255, 255, 255), INK_BG = rgba(255, 255, 255), INK_DIM = rgba(150, 160, 150);

static Color diff_color(int slot, int inf_ver) {
    switch (slot) {
        case 0: return rgba(96, 86, 255);
        case 1: return rgba(245, 196, 66);
        case 2: return rgba(255, 64, 96);
        case 4: return rgba(220, 220, 220);
    }
    switch (inf_ver) {
        case 3: return rgba(255, 140, 26);   // GRV
        case 4: return rgba(41, 200, 255);   // HVN
        case 5: return rgba(255, 102, 221);  // VVD
    }
    return rgba(255, 56, 200);  // INF
}

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
enum Screen { SCR_HOME, SCR_SEARCH, SCR_OPTION /* MISC */, SCR_GAMEOPT };

enum Kind {
    B_TENKEY_TOGGLE, B_TAB_HOME, B_TAB_OPTION, B_TAB_SEARCH, B_TAB_MISC, B_BIG_OPTION, B_BIG_SEARCH,
    B_CHAR, B_BKSP, B_SPACE, B_MODE, B_SMALL, B_DAKU, B_HANDAKU, B_KB_TOGGLE, B_PAD,
    B_OPT_TENKEY_SIDE, B_OPT_TENKEY_START, B_OPT_KEYBOARD, B_OPT_RECONNECT,
    B_OPT_PAGE_PANEL, B_OPT_PAGE_THEME, B_THEME_PRESET, B_THEME_CUSTOM, B_THEME_LOAD, B_THEME_SLOT,
    B_THEME_SWATCH, B_THEME_SLIDER,
    B_GO_ELPOS, B_GO_NOTES, B_GO_RATE, B_GO_ARS, B_GO_COLOR_L, B_GO_COLOR_R, B_GO_TIMING, B_GO_GUEST, B_GO_SLIDER, B_GO_STEP, B_GO_SET, B_DD_ITEM, B_CARD_DIFF,
    B_UI_STYLE, B_THEME_STYLEDEF,
    B_NONE
};

struct Button {
    Kind kind;
    RectF r;  // stage coordinates
    std::wstring label;
    wchar_t ch = 0;  // B_CHAR
    char pad = 0;    // B_PAD (0 = blank key)
    int idx = 0;     // theme buttons: preset / custom / slot / swatch / slider number
};

struct State {
    Config cfg;
    HWND hwnd = nullptr;
    bool windowed = false;
    float scale = 1.0f;
    float ox = 0, oy = 0;
    // back buffer
    HDC mem = nullptr;
    HBITMAP dib = nullptr;
    int bw = 0, bh = 0;
    std::unique_ptr<Bitmap> bg;  // background at client size
    // data
    bool songs_loaded = false;
    std::vector<game::Song> songs;
    std::map<int, int> by_id;
    std::wstring query;
    std::vector<int> results;
    // ui state
    Screen screen = SCR_HOME;
    bool kb_visible = true;
    bool kana = false;
    bool tenkey_open = false;
    std::vector<Button> buttons;
    int pressed = -1;
    // list interaction
    RectF list_rect;
    bool down_in_list = false, dragging = false;
    float down_x = 0, down_y = 0, scroll = 0, scroll_at_down = 0;
    bool moving_window = false;
    POINT move_origin{};
    RECT win_origin{};
    // status
    int jump_id = -1;
    game::JumpResult jump_state = game::JumpResult::None;
    ULONGLONG jump_shown_at = 0;
    int last_cur_id = -2, last_cur_diff = -2;
    game::PlayStats last_stats;
    bool last_in_select = false, last_api = false;
    uint32_t last_timing_rev = 0;
    // option screen / themes
    int opt_page = 0;        // 0 = panel settings, 1 = theme
    int theme_active = -1;   // -1 = the style's own colours, 0..preset count-1, or 100 + custom slot
    int style = -1;          // UI style: -1 = auto (the game version), else enum Skin
    int last_preset = 0;     // what "load from preset" copies
    uint32_t custom[theme::kCustomCount][theme::SLOT_COUNT] = {};
    bool custom_set[theme::kCustomCount] = {};
    int edit_slot = 0;       // colour being edited
    float hsv[3] = {0, 0, 0};
    int drag_slider = -1;
    bool bg_dirty = true;
    // game options screen
    game::GameOptions opts;
    int go_drag = -1;  // vertical slider being dragged
    Kind dropdown = B_NONE;  // option button whose list is open
};

static State S;
static const float ROW_H = 152;

// ---------------------------------------------------------------------------
// Fonts
// ---------------------------------------------------------------------------
static int SK = 0;  // UI style in use (enum Skin in skin.inc)
static const wchar_t* const* skin_latin();  // the style's fonts for ASCII text
static bool skin_italic();
static const wchar_t* jp_family() {
    static const wchar_t* fam = nullptr;
    if (!fam) {
        const wchar_t* cands[] = {L"Meiryo UI", L"Meiryo", L"Yu Gothic UI", L"MS UI Gothic",
                                  L"Noto Sans CJK JP", L"Segoe UI", L"Arial", L"DejaVu Sans"};
        for (auto c : cands) {
            FontFamily f(c);
            if (f.IsAvailable()) { fam = c; break; }
        }
        if (!fam) fam = L"";  // GenericSansSerif below
    }
    return fam;
}

static const wchar_t* latin_family() {
    static std::map<int, const wchar_t*> fams;
    auto it = fams.find(SK);
    if (it != fams.end()) return it->second;
    const wchar_t* fam = nullptr;
    const wchar_t* const* own = skin_latin();
    for (int i = 0; i < 3 && !fam; i++) {
        if (!own[i]) continue;
        FontFamily f(own[i]);
        if (f.IsAvailable()) fam = own[i];
    }
    const wchar_t* cands[] = {L"Bahnschrift", L"Segoe UI Semibold", L"Segoe UI", L"Arial", L"Liberation Sans", L"DejaVu Sans"};
    for (auto c : cands) {
        if (fam) break;
        FontFamily f(c);
        if (f.IsAvailable()) fam = c;
    }
    if (!fam) fam = jp_family();  // never pick a font that isn't installed
    fams[SK] = fam;
    return fam;
}

// Fonts are in stage pixels; the Graphics transform scales them.
static Font* font(bool latin, float px, bool bold) {
    static std::map<std::tuple<bool, int, bool, int>, std::unique_ptr<Font>> cache;
    auto key = std::make_tuple(latin, (int)(px * 10), bold, latin ? SK : -1);
    auto it = cache.find(key);
    if (it != cache.end()) return it->second.get();
    const wchar_t* name = latin ? latin_family() : jp_family();
    Font* f;
    INT style = (bold ? FontStyleBold : FontStyleRegular) | (latin && skin_italic() ? FontStyleItalic : 0);
    if (name[0]) {
        FontFamily fam(name);
        f = new Font(&fam, px, style, UnitPixel);
    } else {
        f = new Font(FontFamily::GenericSansSerif(), px, style, UnitPixel);
    }
    cache[key].reset(f);
    return f;
}

static bool is_ascii(const std::wstring& s) {
    for (wchar_t c : s) {
        if (c >= 0x80) return false;
    }
    return true;
}

// Latin font for plain ASCII, the Japanese font for anything else (GDI+ has no fallback).
static Font* text_font(const std::wstring& s, float px, bool bold) {
    return font(is_ascii(s), px, bold);
}

// ---------------------------------------------------------------------------
// Drawing helpers
// ---------------------------------------------------------------------------
static void round_rect_path(GraphicsPath& p, const RectF& r, float rad) {
    float d = rad * 2;
    if (d > r.Width) d = r.Width;
    if (d > r.Height) d = r.Height;
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    p.CloseFigure();
}

static void fill_round(Graphics& g, const RectF& r, float rad, const Brush& b) {
    GraphicsPath p;
    round_rect_path(p, r, rad);
    g.FillPath(&b, &p);
}

static void stroke_round(Graphics& g, const RectF& r, float rad, const Color& c, float w) {
    GraphicsPath p;
    round_rect_path(p, r, rad);
    Pen pen(c, w);
    g.DrawPath(&pen, &p);
}

static void draw_text(Graphics& g, const std::wstring& t, const RectF& r, Font* f, const Color& c,
                      StringAlignment h = StringAlignmentCenter,
                      StringAlignment v = StringAlignmentCenter) {
    StringFormat sf;
    sf.SetAlignment(h);
    sf.SetLineAlignment(v);
    sf.SetTrimming(StringTrimmingEllipsisCharacter);
    sf.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush b(c);
    g.DrawString(t.c_str(), (INT)t.size(), f, r, &sf, &b);
}

// Text with a dark outline (values drawn straight on a busy background). Shrinks to fit the width.
static void outline_text(Graphics& g, const std::wstring& t, const RectF& r, Font* f, const Color& fill,
                         const Color& line, float lw, StringAlignment h = StringAlignmentCenter) {
    FontFamily fam;
    f->GetFamily(&fam);
    float em = f->GetSize();
    StringFormat sf;
    sf.SetAlignment(h);
    sf.SetLineAlignment(StringAlignmentCenter);
    sf.SetFormatFlags(StringFormatFlagsNoWrap);
    RectF box;
    g.MeasureString(t.c_str(), (INT)t.size(), f, PointF(0, 0), &box);
    if (box.Width > r.Width - lw && box.Width > 0) em *= (r.Width - lw) / box.Width;
    GraphicsPath path;
    path.AddString(t.c_str(), (INT)t.size(), &fam, f->GetStyle(), em, r, &sf);
    SmoothingMode sm = g.GetSmoothingMode();
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    Pen p(line, lw);
    p.SetLineJoin(LineJoinRound);
    g.DrawPath(&p, &path);
    SolidBrush b(fill);
    g.FillPath(&b, &path);
    g.SetSmoothingMode(sm);
}

// Text with a soft glow behind it (for the lime headings).
static void glow_text(Graphics& g, const std::wstring& t, const RectF& r, Font* f, const Color& c,
                      StringAlignment h = StringAlignmentCenter) {
    Color halo(60, c.GetR(), c.GetG(), c.GetB());
    for (int dx = -2; dx <= 2; dx += 2) {
        for (int dy = -2; dy <= 2; dy += 2) {
            RectF rr(r.X + dx, r.Y + dy, r.Width, r.Height);
            draw_text(g, t, rr, f, halo, h);
        }
    }
    draw_text(g, t, r, f, c, h);
}

// Brushed-metal key: dark vertical gradient, light rim.
static void metal_key(Graphics& g, const RectF& r, bool down, bool lit = false) {
    LinearGradientBrush b(PointF(0, r.Y), PointF(0, r.Y + r.Height),
                          down ? darker(LIME, 0.3f) : rgba(78, 80, 82), down ? darker(LIME, 0.75f) : rgba(12, 12, 14));
    g.FillRectangle(&b, r);
    SolidBrush shine(rgba(255, 255, 255, down ? 20 : 28));
    g.FillRectangle(&shine, RectF(r.X + 3, r.Y + 3, r.Width - 6, r.Height * 0.42f));
    Pen rim(lit ? LIME : rgba(190, 194, 198), 2.5f);
    g.DrawRectangle(&rim, r);
}

// Simple vector icons.
static void icon_home(Graphics& g, float cx, float cy, float s, const Color& c) {
    SolidBrush b(c);
    PointF roof[3] = {PointF(cx - s, cy), PointF(cx, cy - s), PointF(cx + s, cy)};
    g.FillPolygon(&b, roof, 3);
    g.FillRectangle(&b, RectF(cx - s * 0.65f, cy, s * 1.3f, s * 0.8f));
    SolidBrush door(rgba(20, 20, 20));
    g.FillRectangle(&door, RectF(cx - s * 0.18f, cy + s * 0.3f, s * 0.36f, s * 0.5f));
}

static void icon_gear(Graphics& g, float cx, float cy, float s, const Color& c) {
    // teeth + ring as one path; the centre hole is a second figure, so with the
    // alternate fill mode it stays see-through (whatever is behind shows)
    GraphicsPath p(FillModeAlternate);
    const int n = 8;
    std::vector<PointF> pts;
    for (int i = 0; i < n; i++) {
        float a0 = 6.2831853f * i / n;
        const float da[4] = {-0.22f, -0.16f, 0.16f, 0.22f}, rr[4] = {0.78f, 1.0f, 1.0f, 0.78f};
        for (int j = 0; j < 4; j++) pts.push_back(PointF(cx + s * rr[j] * std::cos(a0 + da[j]), cy + s * rr[j] * std::sin(a0 + da[j])));
    }
    p.AddPolygon(pts.data(), (INT)pts.size());
    p.AddEllipse(cx - s * 0.33f, cy - s * 0.33f, s * 0.66f, s * 0.66f);
    SolidBrush b(c);
    g.FillPath(&b, &p);
}

static void icon_search(Graphics& g, float cx, float cy, float s, const Color& c) {
    Pen p(c, s * 0.22f);
    p.SetStartCap(LineCapRound);
    p.SetEndCap(LineCapRound);
    g.DrawEllipse(&p, RectF(cx - s * 0.75f, cy - s * 0.75f, s * 1.1f, s * 1.1f));
    g.DrawLine(&p, PointF(cx + s * 0.2f, cy + s * 0.2f), PointF(cx + s * 0.8f, cy + s * 0.8f));
}

static void icon_backspace(Graphics& g, const RectF& r, const Color& c) {
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2, w = 44, h = 28;
    PointF pts[5] = {PointF(cx - w / 2, cy), PointF(cx - w / 2 + 12, cy - h / 2), PointF(cx + w / 2, cy - h / 2),
                     PointF(cx + w / 2, cy + h / 2), PointF(cx - w / 2 + 12, cy + h / 2)};
    Pen p(c, 3.5f);
    p.SetLineJoin(LineJoinRound);
    g.DrawPolygon(&p, pts, 5);
    g.DrawLine(&p, PointF(cx - 2, cy - 7), PointF(cx + 12, cy + 7));
    g.DrawLine(&p, PointF(cx + 12, cy - 7), PointF(cx - 2, cy + 7));
}

static void icon_space(Graphics& g, const RectF& r, const Color& c) {
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2 + 6;
    Pen p(c, 4);
    PointF pts[4] = {PointF(cx - 24, cy - 10), PointF(cx - 24, cy), PointF(cx + 24, cy), PointF(cx + 24, cy - 10)};
    g.DrawLines(&p, pts, 4);
}

static void icon_grid(Graphics& g, const RectF& r, const Color& c) {
    SolidBrush b(c);
    float cell = r.Width / 3.6f, gap = cell * 0.3f;
    float x0 = r.X + (r.Width - (3 * cell + 2 * gap)) / 2, y0 = r.Y + (r.Height - (3 * cell + 2 * gap)) / 2;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) g.FillRectangle(&b, RectF(x0 + j * (cell + gap), y0 + i * (cell + gap), cell, cell));
}

#include "skin.inc"

// ---------------------------------------------------------------------------
// Background (cached at the window size)
// ---------------------------------------------------------------------------
static void build_background(int w, int h) {
    S.bg.reset(new Bitmap(w, h, PixelFormat32bppPARGB));
    Graphics g(S.bg.get());
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    LinearGradientBrush base(PointF(0, 0), PointF(0, (REAL)h), BG_TOP, BG_BOTTOM);
    g.FillRectangle(&base, 0, 0, w, h);
    g.TranslateTransform(S.ox, S.oy);
    g.ScaleTransform(S.scale, S.scale);
    skin_background(g);
}

// ---------------------------------------------------------------------------
// Data helpers
// ---------------------------------------------------------------------------
static const game::Song* song_by_id(int id) {
    auto it = S.by_id.find(id);
    return it == S.by_id.end() ? nullptr : &S.songs[it->second];
}

static void run_search() {
    S.results = S.songs_loaded ? search::run(S.songs, S.query, 2000) : std::vector<int>{};
    S.scroll = 0;
}

static float max_scroll() {
    float content = S.results.size() * ROW_H;
    return std::max(0.0f, content - S.list_rect.Height);
}

static void save_setting(const wchar_t* key, const wchar_t* value) {
    if (!S.cfg.ini_path.empty()) WritePrivateProfileStringW(L"panel", key, value, S.cfg.ini_path.c_str());
}

// ---------------------------------------------------------------------------
// Themes
// ---------------------------------------------------------------------------
static bool custom_active() { return S.theme_active >= 100; }
static int custom_index() { return S.theme_active - 100; }

static bool style_colors() { return S.theme_active < 0; }

static const uint32_t* active_colors() {
    if (style_colors()) return theme::kPresets[0].c;  // NABLA's background with the style's accents
    return custom_active() ? S.custom[custom_index()] : theme::kPresets[S.theme_active].c;
}

static void apply_theme() {
    const uint32_t* c = active_colors();
    LIME = from_rgb(c[theme::ACCENT]);
    LIME_DIM = darker(LIME, 0.4f);
    GOLD = from_rgb(c[theme::HIGHLIGHT]);
    BG_TOP = from_rgb(c[theme::BG_TOP]);
    BG_BOTTOM = from_rgb(c[theme::BG_BOTTOM]);
    LATTICE = from_rgb(c[theme::LATTICE]);
    GLOW_L = from_rgb(c[theme::GLOW_L]);
    GLOW_R = from_rgb(c[theme::GLOW_R]);
    GLOW_C = from_rgb(c[theme::GLOW_C]);
    if (style_colors()) {
        LIME = from_rgb(SP().acc);
        LIME_DIM = darker(LIME, 0.4f);
        GOLD = from_rgb(SP().acc2);
    }
    S.bg_dirty = true;
}

// UI style: -1 = auto. Sets the style's text colours and repaints.
static void set_skin() {
    SK = S.style < 0 ? auto_skin() : std::clamp(S.style, 0, SK_COUNT - 1);
    set_skin_colors();
    apply_theme();
}

static void sync_hsv() {
    if (!custom_active()) return;
    theme::to_hsv(S.custom[custom_index()][S.edit_slot], S.hsv[0], S.hsv[1], S.hsv[2]);
}

static std::wstring theme_key() {
    if (style_colors()) return L"style";
    if (custom_active()) return L"custom" + std::to_wstring(custom_index() + 1);
    return theme::kPresets[S.theme_active].key;
}

static void save_theme() {
    if (S.cfg.ini_path.empty()) return;
    const wchar_t* ini = S.cfg.ini_path.c_str();
    WritePrivateProfileStringW(L"theme", L"active", theme_key().c_str(), ini);
    WritePrivateProfileStringW(L"theme", L"last_preset", theme::kPresets[S.last_preset].key, ini);
    for (int i = 0; i < theme::kCustomCount; i++) {
        if (!S.custom_set[i]) continue;
        std::wstring k = L"custom" + std::to_wstring(i + 1);
        WritePrivateProfileStringW(L"theme", k.c_str(), theme::format_list(S.custom[i]).c_str(), ini);
    }
}

static int preset_by_key(const std::wstring& k) {
    for (int i = 0; i < theme::kPresetCount; i++)
        if (_wcsicmp(k.c_str(), theme::kPresets[i].key) == 0) return i;
    return -1;
}

static void load_theme() {
    S.theme_active = -1;
    S.last_preset = 0;
    S.style = -1;
    if (S.cfg.ini_path.empty()) return;
    const wchar_t* ini = S.cfg.ini_path.c_str();
    wchar_t buf[512];
    for (int i = 0; i < theme::kCustomCount; i++) {
        std::wstring k = L"custom" + std::to_wstring(i + 1);
        GetPrivateProfileStringW(L"theme", k.c_str(), L"", buf, 512, ini);
        S.custom_set[i] = buf[0] && theme::parse_list(buf, S.custom[i]);
        if (buf[0] && !S.custom_set[i]) logf("theme: %ls in the ini isn't 8 #RRGGBB colours; ignored", k.c_str());
    }
    GetPrivateProfileStringW(L"theme", L"last_preset", L"lime", buf, 512, ini);
    S.last_preset = std::max(0, preset_by_key(buf));
    GetPrivateProfileStringW(L"panel", L"style", L"auto", buf, 512, ini);
    for (int i = 0; i < SK_COUNT; i++)
        if (_wcsicmp(buf, kSkins[i].key) == 0) S.style = i;
    GetPrivateProfileStringW(L"theme", L"active", L"style", buf, 512, ini);
    std::wstring a = buf;
    int p = preset_by_key(a);
    if (_wcsicmp(a.c_str(), L"style") == 0) {
        S.theme_active = -1;
    } else if (p >= 0) {
        S.theme_active = p;
    } else if (a.size() == 7 && a.compare(0, 6, L"custom") == 0 && a[6] >= L'1' && a[6] < L'1' + theme::kCustomCount &&
               S.custom_set[a[6] - L'1']) {
        S.theme_active = 100 + (a[6] - L'1');
    } else {
        S.theme_active = S.last_preset;
    }
    sync_hsv();
}

static RectF slider_rect(int k) { return RectF(1240, 548 + k * 66, 600, 40); }

static void slider_update(int k, float x) {
    if (!custom_active()) return;
    RectF r = slider_rect(k);
    float t = std::clamp((x - r.X) / r.Width, 0.0f, 1.0f);
    S.hsv[k] = k == 0 ? t * 359.9f : t;
    S.custom[custom_index()][S.edit_slot] = theme::from_hsv(S.hsv[0], S.hsv[1], S.hsv[2]);
    apply_theme();
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------
static void add(Kind k, RectF r, const std::wstring& label = L"", wchar_t ch = 0, char pad = 0) {
    Button b;
    b.kind = k;
    b.r = r;
    b.label = label;
    b.ch = ch;
    b.pad = pad;
    S.buttons.push_back(b);
}

static void layout_keyboard() {
    if (!S.kana) {
        const float kw = 93, kh = 74, px = 103.5f, py = 82, y0 = 664;
        const wchar_t* rows[] = {L"1234567890", L"QWERTYUIOP", L"ASDFGHJKL", L"ZXCVBNM"};
        const float x0[] = {383, 383, 436, 488};
        for (int r = 0; r < 4; r++)
            for (int c = 0; rows[r][c]; c++)
                add(B_CHAR, RectF(x0[r] + c * px, y0 + r * py, kw, kh), std::wstring(1, rows[r][c]),
                    (wchar_t)towlower(rows[r][c]));
        add(B_BKSP, RectF(1422, y0, 98, kh), L"⌫");
        add(B_CHAR, RectF(1422, y0 + py, 98, kh), L"-", L'-');
        add(B_SPACE, RectF(1422, y0 + 2 * py, 98, kh), L"␣");
        add(B_MODE, RectF(1422, y0 + 3 * py, 98, kh), L"あ");
        return;
    }
    // kana: modifier column, then わ..あ columns right to left like the cabinet
    const float kw = 79, kh = 60, px = 83.7f, py = 64.5f, y0 = 654, x0 = 578;
    const wchar_t* grid[5] = {
        L"わらやまはなたさかあ",
        L"\0り\0みひにちしきい",
        L"をるゆむふぬつすくう",
        L"\0れ\0めへねてせけえ",
        L"んろよもほのとそこお",
    };
    for (int r = 0; r < 5; r++) {
        for (int c = 0; c < 10; c++) {
            wchar_t ch = grid[r][c];
            if (!ch) continue;
            add(B_CHAR, RectF(x0 + c * px, y0 + r * py, kw, kh), std::wstring(1, ch), ch);
        }
    }
    add(B_SMALL, RectF(465, y0, 98, kh), L"小");
    add(B_DAKU, RectF(465, y0 + py, 98, kh), L"゛");
    add(B_HANDAKU, RectF(465, y0 + 2 * py, 98, kh), L"゜");
    add(B_CHAR, RectF(465, y0 + 3 * py, 98, kh), L"ー", L'ー');
    add(B_BKSP, RectF(1425, y0, 100, kh), L"⌫");
    add(B_SPACE, RectF(1425, y0 + 3 * py, 100, kh), L"␣");
    add(B_MODE, RectF(1425, y0 + 4 * py, 100, kh), L"ABC");
}

// MISC list order: auto, then the versions oldest first, NABLA last.
static const int kStyleOrder[SK_COUNT] = {SK_BOOTH, SK_II, SK_GW, SK_HH, SK_VW, SK_EG, SK_NABLA};
static std::wstring style_name(int i) {  // i = list index
    if (i <= 0) return L"自動 (ゲームに合わせる)";
    return kSkins[kStyleOrder[i - 1]].label;
}
// Choices shown in the option dropdowns (defined with the option screen below).
static int dd_count(Kind k);
static bool timing_on();
static std::wstring dd_label(Kind k, int i);
static int dd_current(Kind k);

// Where each card sits: search screen (left) and option screen (under the tiles).
static RectF card_rect(Screen scr) {
    if (scr == SCR_GAMEOPT && !S.opts.supported) return RectF(501, 330, 918, 400);  // card only, centred
    if (scr == SCR_GAMEOPT && S.opts.hs_only) return RectF(120, 330, 918, 400);  // card + hi-speed slider
    return scr == SCR_GAMEOPT ? RectF(120, 572, 918, 400) : RectF(20, 206, 836, 362);
}

// Difficulty badges of the track card: one per existing chart, along the bottom right.
// Returns the drawn rects; the tap rects are the same, a little taller.
struct CardBadge { int slot; RectF r; };
static std::vector<CardBadge> card_badges(const RectF& card, const game::Song& s) {
    std::vector<CardBadge> out;
    float J = card.Height - 82;
    float rx = card.X + 18 + J + 22, rw = card.X + card.Width - 16 - rx;
    float bh = card.Height >= 380 ? 40 : 30;
    int n = 0;
    for (int d = 0; d < 5; d++) n += s.level[d] > 0;
    if (!n) return out;
    float bw = std::min(card.Height >= 380 ? 136.0f : 116.0f, (rw - (n - 1) * 8) / n);
    float x = rx, y = card.Y + card.Height - bh - 22;
    for (int d = 0; d < 5; d++) {
        if (s.level[d] <= 0) continue;
        out.push_back({d, RectF(x, y, bw, bh)});
        x += bw + 8;
    }
    return out;
}

static RectF tenkey_rect() {
    float w = 372, h = 600;
    float x = S.cfg.tenkey_left ? 40 : STAGE_W - 40 - w;
    return RectF(x, 450, w, h);
}

static void layout() {
    S.buttons.clear();
    // top bar
    add(B_TENKEY_TOGGLE, RectF(10, 10, 100, 100));
    add(B_TAB_HOME, RectF(130, 26, 238, 72), L"HOME");
    add(B_TAB_OPTION, RectF(382, 26, 238, 72), L"オプション");
    add(B_TAB_SEARCH, RectF(634, 26, 238, 72), L"楽曲検索");
    add(B_TAB_MISC, RectF(886, 26, 238, 72), L"MISC");

    if (S.screen == SCR_HOME) {
        add(B_BIG_OPTION, RectF(643 - 215, 525 - 215, 430, 430), L"オプション");
        add(B_BIG_SEARCH, RectF(1257 - 215, 525 - 215, 430, 430), L"楽曲検索");
    } else if (S.screen == SCR_SEARCH) {
        if (S.kb_visible) {
            S.list_rect = RectF(876, 212, 985, 360);
            add(B_KB_TOGGLE, RectF(1548, 548, 98, 82), L"v");
            layout_keyboard();
        } else {
            S.list_rect = RectF(876, 212, 985, 755);
            add(B_KB_TOGGLE, RectF(1548, 955, 98, 82), L"^");
        }
    } else if (S.screen == SCR_GAMEOPT && S.opts.hs_only) {  // II / BOOTH: in-song hi-speed (+ ms timing)
        for (int k = timing_on() ? 0 : 2; k < 3; k++) {
            float cx = 1235 + k * 230;
            add(B_GO_SLIDER, RectF(cx - 70, 260, 140, 560));
            S.buttons.back().idx = k;
            add(B_GO_STEP, RectF(cx + 56, 864, 48, 44), L"+");
            S.buttons.back().idx = k * 2 + 1;
            add(B_GO_STEP, RectF(cx + 56, 910, 48, 44), L"-");
            S.buttons.back().idx = k * 2;
        }
        if (timing_on()) add(B_GO_TIMING, RectF(140, 195 + 66, 200, 50));
    } else if (S.screen == SCR_GAMEOPT && S.opts.supported) {
        const float x0 = 120, y0 = 230, w = 240, h = 150, gap = 10;
        auto val = [&](Kind k, int col, int row) {
            add(k, RectF(x0 + col * (w + gap) + 20, y0 + row * (h + gap) + 72, w - 40, 50));
        };
        val(B_GO_ELPOS, 0, 0);
        if (S.opts.notes_available) val(B_GO_NOTES, 1, 0);
        val(B_GO_RATE, 2, 0);
        if (S.opts.ars_available) val(B_GO_ARS, 3, 0);
        // line colour tile: two buttons
        add(B_GO_COLOR_L, RectF(x0 + 20, y0 + (h + gap) + 72, (w - 50) / 2, 50), L"L");
        add(B_GO_COLOR_R, RectF(x0 + 30 + (w - 50) / 2, y0 + (h + gap) + 72, (w - 50) / 2, 50), L"R");
        if (timing_on()) val(B_GO_TIMING, 3, 1);
        for (int k = 0; k < 3; k++) {
            float cx = 1235 + k * 230;
            add(B_GO_SLIDER, RectF(cx - 70, 260, 140, 560));
            S.buttons.back().idx = k;
            // arrows sit under the column, inside its width (tap areas a bit larger)
            add(B_GO_STEP, RectF(cx + 56, 864, 48, 44), L"+");
            S.buttons.back().idx = k * 2 + 1;
            add(B_GO_STEP, RectF(cx + 56, 910, 48, 44), L"-");
            S.buttons.back().idx = k * 2;
        }
        add(B_GO_SET, RectF(1235 + 2 * 230 - 70, 972, 140, 48), L"SET");
    } else if (S.screen == SCR_OPTION && S.opt_page == 1) {
        add(B_OPT_PAGE_PANEL, RectF(606, 136, 300, 52), L"パネル設定");
        add(B_OPT_PAGE_THEME, RectF(1014, 136, 300, 52), L"スタイル・テーマ");
        add(B_UI_STYLE, RectF(1340, 136, 540, 52));
        add(B_THEME_STYLEDEF, RectF(420, 206, 330, 50), L"スタイル既定の色");
        for (int i = 0; i < theme::kPresetCount; i++) {
            add(B_THEME_PRESET, RectF(160 + (i % 4) * 242, 262 + (i / 4) * 130, 232, 120), theme::kPresets[i].label);
            S.buttons.back().idx = i;
        }
        for (int i = 0; i < theme::kCustomCount; i++) {
            add(B_THEME_CUSTOM, RectF(160 + i * 242, 584, 232, 120), L"CUSTOM " + std::to_wstring(i + 1));
            S.buttons.back().idx = i;
        }
        if (custom_active()) {
            add(B_THEME_LOAD, RectF(160 + 3 * 242 + 16, 624, 200, 56), L"プリセットから読込");
            for (int i = 0; i < theme::SLOT_COUNT; i++) {
                add(B_THEME_SLOT, RectF(1180 + (i % 2) * 345, 262 + (i / 2) * 66, 335, 58), theme::slot_label(i));
                S.buttons.back().idx = i;
            }
            for (int k = 0; k < 3; k++) {
                add(B_THEME_SLIDER, slider_rect(k));
                S.buttons.back().idx = k;
            }
            for (int i = 0; i < theme::kSwatchCount; i++) {
                add(B_THEME_SWATCH, RectF(1180 + i * 56, 820, 48, 48));
                S.buttons.back().idx = i;
            }
        }
    } else if (S.screen == SCR_OPTION) {
        add(B_OPT_PAGE_PANEL, RectF(606, 136, 300, 52), L"パネル設定");
        add(B_OPT_PAGE_THEME, RectF(1014, 136, 300, 52), L"スタイル・テーマ");
        const float x0 = 160, y0 = 240, w = 232, gap = 10;
        add(B_OPT_TENKEY_SIDE, RectF(x0 + 18, y0 + 70, w - 36, 44), S.cfg.tenkey_left ? L"LEFT" : L"RIGHT");
        add(B_OPT_TENKEY_START, RectF(x0 + (w + gap) + 18, y0 + 70, w - 36, 44),
            S.cfg.tenkey_visible ? L"ON" : L"OFF");
        add(B_OPT_KEYBOARD, RectF(x0 + 2 * (w + gap) + 18, y0 + 70, w - 36, 44),
            S.cfg.kana_keyboard ? L"かな" : L"ABC");
        add(B_OPT_RECONNECT, RectF(x0 + 18, y0 + 210, w - 36, 44), L"RECONNECT");
    }
    // tappable charts on the track card (track select only)
    if ((S.screen == SCR_SEARCH || S.screen == SCR_GAMEOPT) && game::in_music_select()) {
        if (const game::Song* s = song_by_id(game::current_music_id())) {
            for (const auto& b : card_badges(card_rect(S.screen), *s)) {
                add(B_CARD_DIFF, RectF(b.r.X - 4, b.r.Y - 10, b.r.Width + 8, b.r.Height + 20));
                S.buttons.back().idx = b.slot;
            }
        }
    }
    // tenkey popup last = on top
    if (S.tenkey_open) {
        RectF p = tenkey_rect();
        const float kw = 106, kh = 96, px = 116, py = 106;
        float x0 = p.X + 22, y0 = p.Y + 22;
        // traditional numpad: 7-8-9 on top
        const char codes[12] = {'7', '8', '9', '4', '5', '6', '1', '2', '3', '0', 'A', 0};
        const wchar_t* labels[12] = {L"7", L"8", L"9", L"4", L"5", L"6", L"1", L"2", L"3", L"0", L"00", L""};
        for (int i = 0; i < 12; i++)
            add(B_PAD, RectF(x0 + (i % 3) * px, y0 + (i / 3) * py, kw, kh), labels[i], 0, codes[i]);
        add(B_PAD, RectF(x0 + px, y0 + 4 * py, kw + px, kh), L"訂正", 0, 'D');
    }
    // open dropdown list last = on top of everything
    if ((S.screen == SCR_GAMEOPT || S.screen == SCR_OPTION) && S.dropdown != B_NONE) {
        RectF anchor;
        bool found = false;
        for (const auto& b : S.buttons)
            if (b.kind == S.dropdown) { anchor = b.r; found = true; }
        if (!found) {
            S.dropdown = B_NONE;
            return;
        }
        int n = dd_count(S.dropdown);
        const float ih = 58;
        float w = std::max(anchor.Width, 260.0f);
        float y = anchor.Y + anchor.Height + 6;
        if (y + n * ih > STAGE_H - 10) y = anchor.Y - 6 - n * ih;  // open upwards if needed
        for (int i = 0; i < n; i++) {
            add(B_DD_ITEM, RectF(anchor.X, y + i * ih, w, ih - 4), dd_label(S.dropdown, i));
            S.buttons.back().idx = i;
        }
    }
}

// ---------------------------------------------------------------------------
// Screens
// ---------------------------------------------------------------------------
static void draw_topbar(Graphics& g) {
    skin_bar(g);

    for (size_t i = 0; i < S.buttons.size(); i++) {
        const Button& b = S.buttons[i];
        bool down = (int)i == S.pressed;
        if (b.kind == B_TENKEY_TOGGLE && SK != SK_NABLA) {
            Color f = down || S.tenkey_open ? LIME : btn_fill();
            skin_box(g, b.r, f.GetA() ? f : rgba(20, 20, 20), S.tenkey_open ? LIME : btn_line());
            icon_grid(g, RectF(b.r.X + 18, b.r.Y + 18, b.r.Width - 36, b.r.Height - 36),
                      down || S.tenkey_open ? on_color(LIME) : btn_ink());
        } else if (b.kind == B_TENKEY_TOGGLE) {
            SolidBrush bg(down || S.tenkey_open ? darker(LIME, 0.65f) : rgba(28, 30, 28));
            g.FillRectangle(&bg, b.r);
            Pen p(S.tenkey_open ? LIME : rgba(120, 140, 110), 3);
            g.DrawRectangle(&p, b.r);
            icon_grid(g, RectF(b.r.X + 18, b.r.Y + 18, b.r.Width - 36, b.r.Height - 36), INK);
        } else if (b.kind == B_TAB_HOME || b.kind == B_TAB_OPTION || b.kind == B_TAB_SEARCH || b.kind == B_TAB_MISC) {
            bool active = (b.kind == B_TAB_HOME && S.screen == SCR_HOME) ||
                          (b.kind == B_TAB_OPTION && S.screen == SCR_GAMEOPT) ||
                          (b.kind == B_TAB_SEARCH && S.screen == SCR_SEARCH) ||
                          (b.kind == B_TAB_MISC && S.screen == SCR_OPTION);
            if (SK != SK_NABLA) {
                Color ic = skin_tab(g, b.r, active, down);
                float cx = b.r.X + 48, cy = b.r.Y + b.r.Height / 2;
                if (b.kind == B_TAB_HOME) icon_home(g, cx, cy + 4, 18, ic);
                if (b.kind == B_TAB_OPTION) icon_gear(g, cx, cy, 18, ic);
                if (b.kind == B_TAB_SEARCH) icon_search(g, cx, cy, 20, ic);
                if (b.kind == B_TAB_MISC) icon_grid(g, RectF(cx - 17, cy - 17, 34, 34), ic);
                bool latin = b.kind == B_TAB_HOME || b.kind == B_TAB_MISC;
                draw_text(g, b.label, RectF(b.r.X + 72, b.r.Y, b.r.Width - 86, b.r.Height),
                          text_font(b.label, latin ? 30 : 27, true), ic, StringAlignmentNear);
                continue;
            }
            float rad = b.r.Height / 2;
            SolidBrush fill(down ? darker(LIME, 0.6f) : rgba(16, 18, 16));
            fill_round(g, b.r, rad, fill);
            stroke_round(g, b.r, rad, active ? rgba(230, 235, 230) : rgba(120, 125, 120), 4);
            RectF inner(b.r.X + 6, b.r.Y + 6, b.r.Width - 12, b.r.Height - 12);
            stroke_round(g, inner, rad - 6, active ? LIME_DIM : rgba(60, 64, 60), 2);
            // lime accents on top and bottom
            Pen acc(active ? LIME : LIME_DIM, 3);
            g.DrawLine(&acc, PointF(b.r.X + rad, b.r.Y + 1), PointF(b.r.X + rad + 50, b.r.Y + 1));
            g.DrawLine(&acc, PointF(b.r.X + b.r.Width - rad - 50, b.r.Y + b.r.Height - 1),
                       PointF(b.r.X + b.r.Width - rad, b.r.Y + b.r.Height - 1));
            Color ic = active ? INK : rgba(170, 175, 170);
            float cx = b.r.X + 42, cy = b.r.Y + b.r.Height / 2;
            if (b.kind == B_TAB_HOME) icon_home(g, cx, cy + 4, 18, ic);
            if (b.kind == B_TAB_OPTION) icon_gear(g, cx, cy, 18, ic);
            if (b.kind == B_TAB_SEARCH) icon_search(g, cx, cy, 20, ic);
            if (b.kind == B_TAB_MISC) icon_grid(g, RectF(cx - 17, cy - 17, 34, 34), ic);
            bool latin = b.kind == B_TAB_HOME || b.kind == B_TAB_MISC;
            draw_text(g, b.label, RectF(b.r.X + 66, b.r.Y, b.r.Width - 80, b.r.Height),
                      text_font(b.label, latin ? 30 : 27, true), ic, StringAlignmentNear);
        }
    }
    // right side: state of the game
    bool sel = game::in_music_select();
    game::GameOptions go = game::options();
    draw_text(g, L"STATUS", RectF(1290, 14, 300, 30), font(true, 26, true), SK == SK_II ? rgba(255, 255, 255) : INK_BG,
              StringAlignmentFar);
    bool res = !go.in_play && !sel && game::in_result();
    const wchar_t* st = go.in_play ? L"PLAYING" : sel ? L"TRACK SELECT" : res ? L"RESULT" : L"STANDBY";
    skin_status(g, st, sel || go.in_play || res);
}

static void draw_home(Graphics& g) {
    for (const auto& b : S.buttons) {
        if (b.kind != B_BIG_OPTION && b.kind != B_BIG_SEARCH) continue;
        bool down = &b - &S.buttons[0] == S.pressed;
        if (SK != SK_NABLA) {
            skin_orb(g, b.r, b.label, b.kind == B_BIG_OPTION, down);
            continue;
        }
        float cx = b.r.X + b.r.Width / 2, cy = b.r.Y + b.r.Height / 2, R = b.r.Width / 2;
        // outer silver ring
        SolidBrush halo(rgba(255, 255, 255, 40));
        g.FillEllipse(&halo, RectF(cx - R - 12, cy - R - 12, 2 * R + 24, 2 * R + 24));
        LinearGradientBrush ring(PointF(0, cy - R), PointF(0, cy + R), rgba(250, 250, 250), rgba(150, 155, 160));
        g.FillEllipse(&ring, RectF(cx - R, cy - R, 2 * R, 2 * R));
        // dark inner, then green face
        SolidBrush dark(rgba(14, 16, 14));
        float r1 = R - 18;
        g.FillEllipse(&dark, RectF(cx - r1, cy - r1, 2 * r1, 2 * r1));
        float r2 = r1 - 22;
        GraphicsPath face;
        face.AddEllipse(cx - r2, cy - r2, 2 * r2, 2 * r2);
        PathGradientBrush fb(&face);
        fb.SetCenterColor(down ? darker(LIME, 0.12f) : darker(LIME, 0.35f));
        Color edge = darker(LIME, 0.82f);
        INT n = 1;
        fb.SetSurroundColors(&edge, &n);
        g.FillPath(&fb, &face);
        Pen lime(LIME, 4);
        g.DrawEllipse(&lime, RectF(cx - r2, cy - r2, 2 * r2, 2 * r2));
        // grid lines on the face
        Pen grid(rgba(255, 255, 255, 30), 1.5f);
        GraphicsState st = g.Save();
        g.SetClip(&face);
        for (float x = cx - r2; x < cx + r2; x += 34) g.DrawLine(&grid, PointF(x, cy - r2), PointF(x, cy + r2));
        for (float y = cy - r2; y < cy + r2; y += 34) g.DrawLine(&grid, PointF(cx - r2, y), PointF(cx + r2, y));
        // label band
        SolidBrush band(LIME);
        g.FillRectangle(&band, RectF(cx - r2, cy + r2 * 0.42f, 2 * r2, 64));
        g.Restore(st);
        draw_text(g, b.label, RectF(cx - r2, cy + r2 * 0.42f, 2 * r2, 64), font(false, 36, true), on_color(LIME));
        // small arrow marks
        SolidBrush mark(INK);
        PointF top[3] = {PointF(cx - 9, cy - r2 + 12), PointF(cx + 9, cy - r2 + 12), PointF(cx, cy - r2 + 26)};
        g.FillPolygon(&mark, top, 3);
        if (b.kind == B_BIG_OPTION) icon_gear(g, cx, cy - 30, 62, INK);
        else icon_search(g, cx, cy - 26, 72, INK);
    }
}

// Songs and charts this player has locked: not on the wheel, so not selectable.
static bool song_locked(int id) { return game::playable_charts(id) == 0; }
static bool chart_locked(int id, int slot) {
    int m = game::playable_charts(id);
    return m >= 0 && !(m & (1 << slot));
}

// Drawn with a lock: those, and charts the wheel shows with a lock of its own (still selectable).
static bool chart_lock_shown(int id, int slot) {
    return chart_locked(id, slot) || (game::lock_marked_charts(id) & (1 << slot));
}

static void icon_lock(Graphics& g, float cx, float cy, float w, Color c) {
    float bh = w * 0.72f, top = cy - bh * 0.18f;
    Pen shackle(c, w * 0.15f);
    float r = w * 0.29f;
    GraphicsPath p;
    p.AddLine(cx - r, top + 2, cx - r, top - w * 0.12f);
    p.AddArc(cx - r, top - w * 0.12f - r, 2 * r, 2 * r, 180, 180);
    p.AddLine(cx + r, top - w * 0.12f, cx + r, top + 2);
    g.DrawPath(&shackle, &p);
    SolidBrush b(c), hole(rgba(20, 22, 28));
    fill_round(g, RectF(cx - w / 2, top, w, bh), w * 0.12f, b);
    g.FillEllipse(&hole, RectF(cx - w * 0.09f, top + bh * 0.3f, w * 0.18f, w * 0.18f));
    g.FillRectangle(&hole, RectF(cx - w * 0.04f, top + bh * 0.42f, w * 0.08f, bh * 0.3f));
}

// A locked chart's badge: dark see-through cover and a small lock.
static void badge_lock(Graphics& g, const RectF& r) {
    SolidBrush d(rgba(8, 9, 14, 175));
    // the badge's own shape in each style (see skin_badge)
    Shape sh = SH_SLANT;
    float k = r.Height * 0.35f;
    switch (SK) {
        case SK_BOOTH: sh = SH_ROUND; k = r.Height * 0.18f; break;
        case SK_II: k = r.Height * 0.3f; break;
        case SK_GW: sh = SH_CUT; k = r.Height * 0.22f; break;
        case SK_HH: sh = SH_PILL; break;
        case SK_VW: sh = SH_HEX; break;
        case SK_EG: sh = SH_RECT; break;
        default: break;
    }
    fill_shape(g, RectF(r.X - 1, r.Y - 1, r.Width + 2, r.Height + 2), sh, k, d);
    icon_lock(g, r.X + r.Width / 2 + 2, r.Y + r.Height / 2 + 2, r.Height * 0.52f, rgba(235, 238, 245));
}

static void card_frame(Graphics& g, const RectF& card) { skin_panel(g, card); }

// Track card: title, jacket and credits of the song under the game's cursor, with its
// charts (tap one to switch to it). During a song: what's being played and the
// judgement counts so far.
static void draw_track_card(Graphics& g, const RectF& card) {
    card_frame(g, card);
    int id = game::current_music_id();
    int cur_diff = game::current_difficulty();
    const game::Song* s = song_by_id(id);
    game::PlayStats st = game::play_stats();
    if (!s) {
        std::wstring msg = !game::in_music_select() ? L"Track select only" : L"Pick a song on the game screen";
        draw_text(g, msg, card, font(true, 30, false), INK_DIM);
        return;
    }
    const float X = card.X, Y = card.Y, W = card.Width, H = card.Height;
    draw_text(g, s->title, RectF(X + 16, Y + 6, W - 32, 56), text_font(s->title, 38, false), INK);
    Pen rule(alpha(INK, 160), 2);
    g.DrawLine(&rule, PointF(X + 16, Y + 64), PointF(X + W - 16, Y + 64));

    int slot = cur_diff >= 0 ? cur_diff : 0;
    float J = H - 82;
    Bitmap* jk = jackets::get(s->id, s->ascii, slot, (int)J + 10);
    RectF jr(X + 18, Y + 74, J, J);
    if (jk) {
        g.DrawImage(jk, jr);
    } else {
        SolidBrush ph(rgba(40, 44, 40));
        g.FillRectangle(&ph, jr);
        icon_search(g, jr.X + J / 2, jr.Y + J / 2, 50, rgba(90, 95, 90));
    }
    float rx = X + 18 + J + 22, rw = X + W - 16 - rx;
    auto row = [&](const wchar_t* label, const std::wstring& value, float y) {
        draw_text(g, label, RectF(rx, y, rw, 24), font(true, 18, true), INK_DIM, StringAlignmentNear);
        draw_text(g, value, RectF(rx + 20, y + 22, rw - 20, 38), text_font(value, 26, false), INK);
    };
    if (st.valid) {
        // during a song: artist, the chart being played and the judgement counts
        row(L"ARTIST", s->artist, Y + 80);
        const float top = Y + 150, lh = std::min(52.0f, (Y + H - 70 - top) / 3);
        struct Line { const wchar_t* label; int value; Color c; } lines[] = {
            {L"CRITICAL", st.critical, light_panels() ? rgba(196, 140, 0) : rgba(255, 214, 64)},
            {L"NEAR", st.nears, light_panels() ? rgba(20, 130, 200) : rgba(90, 200, 255)},
            {L"ERROR", st.errors, light_panels() ? rgba(210, 30, 50) : rgba(255, 80, 90)},
        };
        float lw = rw * 0.56f;
        for (int i = 0; i < 3; i++) {
            float y = top + i * lh;
            draw_text(g, lines[i].label, RectF(rx, y, lw * 0.5f, lh), font(true, 24, true), lines[i].c,
                      StringAlignmentNear);
            draw_text(g, std::to_wstring(lines[i].value), RectF(rx + lw * 0.45f, y, lw * 0.55f, lh),
                      font(true, 34, true), INK, StringAlignmentFar);
        }
        // EARLY / LATE under NEAR's line, on the right
        float sx = rx + lw + 14, sw = rw - lw - 14;
        wchar_t buf[64];
        if (st.has_early_late) {
            swprintf(buf, 64, L"EARLY %d", st.early);
            draw_text(g, buf, RectF(sx, top + lh * 1, sw, lh / 2), font(true, 20, true), rgba(255, 90, 200),
                      StringAlignmentNear);
            swprintf(buf, 64, L"LATE %d", st.late);
            draw_text(g, buf, RectF(sx, top + lh * 1.5f, sw, lh / 2), font(true, 20, true), rgba(60, 210, 255),
                      StringAlignmentNear);
        }
        swprintf(buf, 64, L"CHAIN %d", st.chain);
        draw_text(g, buf, RectF(sx, top, sw, lh), font(true, 22, true), INK, StringAlignmentNear);
        swprintf(buf, 64, L"%08d", st.score);
        float by = Y + H - 62;
        draw_text(g, L"SCORE", RectF(rx, by, 110, 44), font(true, 20, true), INK_DIM, StringAlignmentNear);
        draw_text(g, buf, RectF(rx + 96, by - 4, rw * 0.6f, 50), font(true, 40, true), LIME, StringAlignmentNear);
        // the chart being played
        if (cur_diff >= 0 && s->level[cur_diff] > 0) {
            float bw = card.Height >= 380 ? 136.0f : 116.0f, bh = card.Height >= 380 ? 40.0f : 30.0f;
            skin_badge(g, X + W - 16 - bw, by + 2, bw, bh, cur_diff, s->inf_ver, s->level[cur_diff], true);
        }
        return;
    }
    float step = H >= 380 ? 72 : 65;
    row(L"ARTIST", s->artist, Y + 86);
    row(L"EFFECTED BY", s->effector[slot].empty() ? s->effector[0] : s->effector[slot], Y + 86 + step);
    row(L"ILLUSTRATED BY", s->illustrator[slot].empty() ? s->illustrator[0] : s->illustrator[slot],
        Y + 86 + 2 * step);
    bool tappable = game::in_music_select();
    for (const auto& b : card_badges(card, *s)) {
        bool down = false;
        for (size_t i = 0; i < S.buttons.size(); i++)
            if (S.buttons[i].kind == B_CARD_DIFF && S.buttons[i].idx == b.slot && (int)i == S.pressed) down = true;
        skin_badge(g, b.r.X, b.r.Y, b.r.Width, b.r.Height, b.slot, s->inf_ver, s->level[b.slot],
                   b.slot == cur_diff || down);
        if (chart_lock_shown(s->id, b.slot)) badge_lock(g, b.r);
        if (chart_locked(s->id, b.slot)) continue;
        if (tappable && b.slot != cur_diff) {  // a hint that the others can be tapped
            Pen u(alpha(INK, 70), 2);
            g.DrawLine(&u, PointF(b.r.X + 8, b.r.Y + b.r.Height + 6), PointF(b.r.X + b.r.Width - 8, b.r.Y + b.r.Height + 6));
        }
    }
}

static void draw_results(Graphics& g) {
    const RectF& lr = S.list_rect;
    GraphicsState st = g.Save();
    g.SetClip(lr);
    int cur = game::current_music_id();
    if (S.results.empty()) {
        std::wstring msg = !S.songs_loaded ? L"Open track select once to load the song list"
                           : S.query.empty() ? L"キーワードを入力してください" : L"見つかりませんでした";
        draw_text(g, msg, RectF(lr.X, lr.Y, lr.Width, std::min(lr.Height, 300.0f)), text_font(msg, 28, false), INK_DIM);
    }
    int first = std::max(0, (int)(S.scroll / ROW_H));
    for (int i = first; i < (int)S.results.size(); i++) {
        float y = lr.Y + i * ROW_H - S.scroll;
        if (y > lr.Y + lr.Height) break;
        const game::Song& s = S.songs[S.results[i]];
        RectF row(lr.X, y + 4, lr.Width - 10, ROW_H - 8);
        bool is_cur = s.id == cur;
        bool is_jump = s.id == S.jump_id && S.jump_state == game::JumpResult::Pending;
        if (SK == SK_NABLA) {
            LinearGradientBrush rb(PointF(row.X, 0), PointF(row.X + row.Width, 0), rgba(0, 0, 0, 200), rgba(20, 24, 20, 150));
            g.FillRectangle(&rb, row);
        } else {
            SolidBrush rb(from_rgb(SP().row, SP().row_a));
            Shape rs = SK == SK_HH || SK == SK_VW ? SH_ROUND : SK == SK_GW ? SH_CUT : SH_RECT;
            fill_shape(g, row, rs, 12, rb);
            if (light_panels()) stroke_shape(g, row, rs, 12, SK == SK_II ? alpha(GOLD, 120) : rgba(185, 203, 219), 1.5f);
        }
        if (is_cur || is_jump) {
            Pen p(is_jump ? LIME : GOLD, 4);
            g.DrawRectangle(&p, row);
            SolidBrush bar(is_jump ? LIME : GOLD);
            g.FillRectangle(&bar, RectF(row.X, row.Y, 12, row.Height));
        }
        Bitmap* jk = jackets::get(s.id, s.ascii, 0, 108);
        RectF jr(row.X + 30, row.Y + 18, 108, 108);
        if (jk) g.DrawImage(jk, jr);
        else {
            SolidBrush ph(rgba(40, 44, 40));
            g.FillRectangle(&ph, jr);
        }
        draw_text(g, s.title, RectF(row.X + 150, row.Y + 16, 520, 62), text_font(s.title, 36, false), INK);
        draw_text(g, s.artist, RectF(row.X + 150, row.Y + 80, 520, 40), text_font(s.artist, 24, false), INK_DIM);
        // 2 x 2 badges: NOV ADV / EXH 4th-or-MXM (+ MXM in the 4th spot when both exist)
        int slots[4] = {0, 1, 2, s.level[3] > 0 ? 3 : 4};
        if (s.level[3] > 0 && s.level[4] > 0) slots[3] = 4;  // show MXM; 4th chart is in the card
        for (int k = 0; k < 4; k++) {
            float bx = row.X + 680 + (k % 2) * 142, by = row.Y + 34 + (k / 2) * 40;
            skin_badge(g, bx, by, 130, 28, slots[k], s.inf_ver, s.level[slots[k]], false);
            if (s.level[slots[k]] > 0 && !song_locked(s.id) && chart_lock_shown(s.id, slots[k]))
                badge_lock(g, RectF(bx, by, 130, 28));
        }
        if (song_locked(s.id)) {  // can't be picked (see on_up)
            SolidBrush cover(rgba(8, 9, 14, 155));
            Shape rs = SK == SK_HH || SK == SK_VW ? SH_ROUND : SK == SK_GW ? SH_CUT : SH_RECT;
            fill_shape(g, row, rs, 12, cover);
            icon_lock(g, jr.X + jr.Width / 2, jr.Y + jr.Height / 2 + 6, 46, rgba(240, 242, 248));
        }
    }
    g.Restore(st);
    // scrollbar
    float ms = max_scroll();
    Pen track(alpha(INK_BG, 140), 2);
    float tx = lr.X + lr.Width + 6;
    g.DrawLine(&track, PointF(tx, lr.Y + 10), PointF(tx, lr.Y + lr.Height - 10));
    if (ms > 0) {
        float view = lr.Height - 20;
        float bar = std::max(40.0f, view * lr.Height / (S.results.size() * ROW_H));
        float by = lr.Y + 10 + (view - bar) * (S.scroll / ms);
        SolidBrush thumb(LIME);
        fill_round(g, RectF(tx - 5, by, 10, bar), 5, thumb);
    }
}

static void draw_search_bar(Graphics& g) {
    float band_y = S.kb_visible ? 572 : 975;
    Color bandc = SK == SK_II ? rgba(36, 20, 47, 240) : SK == SK_HH ? rgba(14, 36, 56, 235)
                  : SK == SK_VW ? rgba(29, 27, 32, 245) : SK == SK_BOOTH ? rgba(6, 18, 46, 240)
                  : SK == SK_GW ? rgba(22, 24, 28, 240) : SK == SK_EG ? rgba(17, 22, 26, 240) : rgba(70, 70, 70, 235);
    SolidBrush band(bandc);
    g.FillRectangle(&band, RectF(0, band_y, STAGE_W, 70));
    RectF field(478, band_y + 8, 1034, 54);
    bool white_field = light_panels() || SK == SK_VW;
    Color fink = white_field ? from_rgb(SP().ink == 0xFFFFFF ? 0x1D1B20 : SP().ink) : rgba(255, 255, 255);
    if (SK == SK_NABLA) {
        SolidBrush black(rgba(0, 0, 0));
        g.FillRectangle(&black, field);
    } else {
        Shape fs = SK == SK_HH || SK == SK_VW ? SH_PILL : SK == SK_GW ? SH_CUT : SK == SK_EG ? SH_ROUND : SH_RECT;
        SolidBrush fb(white_field ? rgba(255, 255, 255) : rgba(0, 0, 0));
        fill_shape(g, field, fs, 6, fb);
        stroke_shape(g, field, fs, 6, SK == SK_II ? GOLD : LIME, SK == SK_VW ? 4.0f : 2.5f);
    }
    icon_search(g, field.X + 34, field.Y + 25, 18, fink);
    std::wstring q = S.query;
    std::wstring kana = search::romaji_to_kana(S.query);
    draw_text(g, q + L"|", RectF(field.X + 80, field.Y, 640, field.Height), text_font(q, 36, false), fink,
              StringAlignmentNear);
    wchar_t cnt[32];
    swprintf(cnt, 32, L"%zu 件", S.results.size());
    std::wstring right = S.query.empty() ? L"" : std::wstring(cnt);
    if (!kana.empty() && kana != S.query) right = kana + L"   " + right;
    draw_text(g, right, RectF(field.X + 600, field.Y, 410, field.Height), font(false, 34, false), fink,
              StringAlignmentFar);
}

static void draw_keyboard(Graphics& g) {
    if (!S.kb_visible) return;
    SolidBrush dim(from_rgb(SP().dim, SP().dim_a));
    g.FillRectangle(&dim, RectF(0, 642, STAGE_W, STAGE_H - 642));
    for (size_t i = 0; i < S.buttons.size(); i++) {
        const Button& b = S.buttons[i];
        if (b.kind < B_CHAR || b.kind > B_HANDAKU) continue;
        Color ki = skin_key(g, b.r, (int)i == S.pressed);
        if (b.kind == B_BKSP) { icon_backspace(g, b.r, ki); continue; }
        if (b.kind == B_SPACE) { icon_space(g, b.r, ki); continue; }
        float px = S.kana ? 36 : 42;
        if (b.kind == B_MODE) px = S.kana ? 32 : 36;
        draw_text(g, b.label, b.r, text_font(b.label, px, false), ki);
    }
}

static void draw_kb_toggle(Graphics& g) {
    for (size_t i = 0; i < S.buttons.size(); i++) {
        const Button& b = S.buttons[i];
        if (b.kind != B_KB_TOGGLE) continue;
        Color ki = skin_key(g, b.r, (int)i == S.pressed);
        Pen chev(ki, 4);
        float cx = b.r.X + b.r.Width / 2, cy = b.r.Y + b.r.Height / 2;
        float d = S.kb_visible ? 10 : -10;
        g.DrawLine(&chev, PointF(cx - 16, cy - d * 0.6f), PointF(cx, cy + d * 0.6f));
        g.DrawLine(&chev, PointF(cx, cy + d * 0.6f), PointF(cx + 16, cy - d * 0.6f));
    }
}

static void draw_search(Graphics& g) {
    // tab label
    RectF tab(806, 136, 300, 52);
    if (SK == SK_NABLA) {
        SolidBrush tb(rgba(0, 0, 0, 200));
        g.FillRectangle(&tb, tab);
        Pen tp(INK, 2.5f);
        g.DrawRectangle(&tp, tab);
    } else {
        skin_box(g, tab, btn_fill(), btn_line());
    }
    draw_text(g, L"キーワードで探す", tab, font(false, 24, false), SK == SK_NABLA ? INK : btn_ink());
    // jump status toast
    ULONGLONG now = GetTickCount64();
    if (S.jump_state == game::JumpResult::Pending ||
        (S.jump_state != game::JumpResult::None && now - S.jump_shown_at < 3500)) {
        const game::Song* js = song_by_id(S.jump_id);
        std::wstring msg = game::jump_result_text(S.jump_state);
        if (js) msg += L"  " + js->title;
        Color c = S.jump_state == game::JumpResult::Ok ? LIME
                  : S.jump_state == game::JumpResult::Pending ? INK_BG : GOLD;
        draw_text(g, msg, RectF(1130, 136, 760, 52), text_font(msg, 24, false), c, StringAlignmentNear);
    }
    draw_track_card(g, card_rect(SCR_SEARCH));
    draw_results(g);
    draw_search_bar(g);
    draw_keyboard(g);
    draw_kb_toggle(g);
}

// ---------------------------------------------------------------------------
// Game options screen (オプション)
// ---------------------------------------------------------------------------
static const wchar_t* kElPos[5] = {L"STANDARD", L"UPPER", L"UPPER+", L"OFF", L"LOWER"};
static const wchar_t* kNotes[4] = {L"OFF", L"MIRROR", L"RANDOM", L"MIRROR+RANDOM"};
static const wchar_t* kRate[2] = {L"EFFECTIVE", L"EXCESSIVE"};
static const wchar_t* kLineColor[4] = {L"BLUE", L"PINK", L"GREEN", L"YELLOW"};
static Color line_color(int i) {
    static const Color c[4] = {rgba(0, 200, 255), rgba(255, 70, 160), rgba(80, 230, 100), rgba(255, 220, 40)};
    return c[std::clamp(i, 0, 3)];
}

static int dd_count(Kind k) {
    switch (k) {
        case B_GO_ELPOS: return 5;
        case B_GO_NOTES: return 4;
        case B_GO_RATE: case B_GO_ARS: return 2;
        case B_GO_COLOR_L: case B_GO_COLOR_R: return 4;
        case B_GO_TIMING: return 2;
        case B_UI_STYLE: return 1 + SK_COUNT;
        default: return 0;
    }
}

static std::wstring dd_label(Kind k, int i) {
    switch (k) {
        case B_GO_ELPOS: return kElPos[i];
        case B_GO_NOTES: return kNotes[i];
        case B_GO_RATE: return std::wstring(kRate[i]) + L" RATE";
        case B_GO_ARS: return i ? L"ON" : L"OFF";
        case B_GO_COLOR_L: case B_GO_COLOR_R: return kLineColor[i];
        case B_GO_TIMING: return i ? L"カスタム (ms)" : L"ゲーム設定";
        case B_UI_STYLE: return style_name(i);
        default: return L"";
    }
}

static int dd_current(Kind k) {
    const auto& o = S.opts;
    switch (k) {
        case B_GO_ELPOS: return o.el_pos;
        case B_GO_NOTES: return o.notes;
        case B_GO_RATE: return o.rate;
        case B_GO_ARS: return o.ars;
        case B_GO_COLOR_L: return o.color_l;
        case B_GO_COLOR_R: return o.color_r;
        case B_GO_TIMING: return timing::get().custom ? 1 : 0;
        case B_UI_STYLE:
            if (S.style < 0) return 0;
            for (int i = 0; i < SK_COUNT; i++)
                if (kStyleOrder[i] == S.style) return i + 1;
            return 0;
        default: return -1;
    }
}

static void dd_select(Kind k, int i) {
    if (k == B_UI_STYLE) {
        S.style = i <= 0 ? -1 : kStyleOrder[i - 1];
        save_setting(L"style", S.style < 0 ? L"auto" : kSkins[S.style].key);
        set_skin();
        return;
    }
    if (k == B_GO_TIMING) {
        timing::Values t = timing::get();
        t.custom = i == 1;
        timing::set(t);
        return;
    }
    game::Opt o;
    switch (k) {
        case B_GO_ELPOS: o = game::Opt::ElPos; break;
        case B_GO_NOTES: o = game::Opt::Notes; break;
        case B_GO_RATE: o = game::Opt::Rate; break;
        case B_GO_ARS: o = game::Opt::Ars; break;
        case B_GO_COLOR_L: o = game::Opt::ColorL; break;
        case B_GO_COLOR_R: o = game::Opt::ColorR; break;
        default: return;
    }
    game::set_option(o, i);
    S.opts = game::options();
}

static void draw_dropdown(Graphics& g) {
    if (S.dropdown == B_NONE) return;
    int cur = dd_current(S.dropdown);
    bool colours = S.dropdown == B_GO_COLOR_L || S.dropdown == B_GO_COLOR_R;
    RectF all;
    bool first = true;
    for (const auto& b : S.buttons) {
        if (b.kind != B_DD_ITEM) continue;
        if (first) { all = b.r; first = false; }
        else RectF::Union(all, all, b.r);
    }
    if (first) return;
    SolidBrush shadow(rgba(0, 0, 0, 150));
    g.FillRectangle(&shadow, RectF(all.X + 8, all.Y + 8, all.Width, all.Height));
    bool lightdd = light_panels() || SK == SK_VW;
    SolidBrush bg(lightdd ? rgba(255, 255, 255, 250) : SK == SK_NABLA ? rgba(12, 12, 14, 245) : from_rgb(SP().panel_fill, 250));
    g.FillRectangle(&bg, RectF(all.X - 4, all.Y - 4, all.Width + 8, all.Height + 8));
    Pen frame(SK == SK_NABLA ? GOLD : SK == SK_VW ? rgba(29, 27, 32) : LIME, SK == SK_VW ? 4.0f : 3.0f);
    g.DrawRectangle(&frame, RectF(all.X - 4, all.Y - 4, all.Width + 8, all.Height + 8));
    Color dink = lightdd ? from_rgb(SK == SK_VW ? 0x1D1B20 : SP().ink) : rgba(255, 255, 255);
    for (size_t i = 0; i < S.buttons.size(); i++) {
        const Button& b = S.buttons[i];
        if (b.kind != B_DD_ITEM) continue;
        bool sel = b.idx == cur, down = (int)i == S.pressed;
        SolidBrush ib(lightdd ? (down ? mix(LIME, rgba(255, 255, 255), 0.4f) : sel ? mix(LIME, rgba(255, 255, 255), 0.78f) : rgba(255, 255, 255))
                              : (down ? darker(GOLD, 0.5f) : sel ? darker(GOLD, 0.72f) : rgba(30, 30, 34)));
        g.FillRectangle(&ib, b.r);
        RectF tr = b.r;
        if (colours) {
            SolidBrush sw(line_color(b.idx));
            g.FillRectangle(&sw, RectF(b.r.X + 12, b.r.Y + 10, 60, b.r.Height - 20));
            tr.X += 80;
            tr.Width -= 80;
        }
        bool jp = !is_ascii(b.label);
        draw_text(g, b.label, tr, jp ? text_font(b.label, 22, false) : font(true, b.label.size() > 12 ? 20 : 24, true), dink,
                  colours ? StringAlignmentNear : StringAlignmentCenter);
        if (lightdd) {
            Pen sep(rgba(0, 0, 0, 30), 1);
            g.DrawLine(&sep, PointF(b.r.X, b.r.Y + b.r.Height + 1), PointF(b.r.X + b.r.Width, b.r.Y + b.r.Height + 1));
        }
        if (sel) {
            Pen ck(lightdd ? LIME : dink, 4);
            float cx = b.r.X + b.r.Width - 30, cy = b.r.Y + b.r.Height / 2;
            g.DrawLine(&ck, PointF(cx - 10, cy), PointF(cx - 3, cy + 8));
            g.DrawLine(&ck, PointF(cx - 3, cy + 8), PointF(cx + 11, cy - 9));
        }
    }
}

// Local ms timing (HH / GW: game / custom dropdown; II / BOOTH: custom on/off).
static bool timing_on() { return game::timing_kind() != game::TimingKind::None; }
static bool ms_mode() {
    auto k = game::timing_kind();
    return k == game::TimingKind::Toggle || (k == game::TimingKind::Dropdown && timing::get().custom);
}
static bool ms_slider(int k) { return k < 2 && timing_on() && ms_mode(); }
static bool slider_enabled(int k) {
    if (ms_slider(k)) return timing::get().custom;
    return S.opts.valid && (k != 0 || S.opts.sound_valid);
}

struct GoSlider { const wchar_t* title; int lo, hi; };
// Timing ranges come from the game build (+-16 on VIVID WAVE, +-8 draw timing on HEAVENLY HAVEN).
static GoSlider go_slider(int k) {
    int r = S.opts.draw_range > 0 ? S.opts.draw_range : 16;
    if (ms_slider(k)) return {k == 0 ? L"音タイミング (ms)" : L"描画タイミング (ms)", timing::kMinMs, timing::kMaxMs};
    switch (k) {
        case 0: return {L"判定タイミング(音)", -16, 16};
        case 1: return {L"判定タイミング(描画)", -r, r};
        default: return {L"ハイスピード", S.opts.hs_only ? S.opts.hs_lo : 5, S.opts.hs_only ? S.opts.hs_hi : 80};
    }
}

static int go_value(int k) {
    if (ms_slider(k)) {
        timing::Values v = timing::get();
        return k == 0 ? v.audio_ms : v.draw_ms;
    }
    const auto& o = S.opts;
    return k == 0 ? o.sound : k == 1 ? o.draw : o.hispeed_x10;
}

static std::wstring go_text(int k) {
    wchar_t buf[32];
    int v = go_value(k);
    if (k == 2) swprintf(buf, 32, L"x%d.%d", v / 10, v % 10);
    else if (ms_slider(k)) swprintf(buf, 32, v == 0 ? L"\u00b10ms" : L"%+dms", v);
    else if (v == 0) swprintf(buf, 32, L"\u00b10");
    else swprintf(buf, 32, L"%+d", v);
    return buf;
}

static void go_set(int k, int v) {
    const GoSlider& sl = go_slider(k);
    v = std::clamp(v, sl.lo, sl.hi);
    if (ms_slider(k)) {
        timing::Values t = timing::get();
        (k == 0 ? t.audio_ms : t.draw_ms) = v;
        timing::set(t);
        return;
    }
    game::set_option(k == 0 ? game::Opt::Sound : k == 1 ? game::Opt::Draw : game::Opt::HiSpeed, v);
    S.opts = game::options();
}

static RectF go_track(int k) {
    float cx = 1235 + k * 230;
    return RectF(cx - 18, 290, 36, 500);
}

static void go_slider_from_y(int k, float y) {
    RectF t = go_track(k);
    const GoSlider& sl = go_slider(k);
    float f = std::clamp((t.Y + t.Height - y) / t.Height, 0.0f, 1.0f);
    go_set(k, sl.lo + (int)std::lround(f * (sl.hi - sl.lo)));
}

static void draw_gameopt(Graphics& g) {
    bool ok = S.opts.valid;
    RectF tab(606, 136, 300, 52);
    if (SK == SK_NABLA) {
        SolidBrush tb(rgba(0, 0, 0, 200));
        g.FillRectangle(&tb, tab);
        Pen tp(GOLD, 3);
        g.DrawRectangle(&tp, tab);
    } else {
        skin_box(g, tab, btn_fill(), btn_line());
    }
    draw_text(g, L"各種設定", tab, font(false, 26, false), SK == SK_NABLA ? INK : btn_ink());
    if (S.opts.hs_only) {
        draw_text(g, ok ? (timing_on() ? L"演奏中: ハイスピードとタイミングを変更できます" : L"演奏中: ハイスピードを変更できます")
                        : L"演奏中のみハイスピードを変更できます",
                  RectF(930, 136, 900, 52), font(false, 24, false), ok ? LIME : GOLD, StringAlignmentNear);
    } else if (!ok) {
        draw_text(g, S.opts.supported ? L"トラックセレクト中・演奏中のみ変更できます" : L"このバージョンではオプション変更に対応していません",
                  RectF(930, 136, 900, 52), font(false, 24, false), GOLD,
                  StringAlignmentNear);
    } else if (S.opts.in_play) {
        draw_text(g, game::laser_colors_in_play() ? L"演奏中: ハイスピード・タイミング・ラインカラーを変更できます"
                                                  : L"演奏中: ハイスピードとタイミングを変更できます",
                  RectF(930, 136, 900, 52), font(false, 24, false), LIME, StringAlignmentNear);
    }
    if (timing_on()) {  // whose timings these are: the player's name, or GUEST without a card
        std::wstring who = timing::label();
        bool card = timing::card_active();
        Font* wf = text_font(who, 24, true);
        RectF m;
        g.MeasureString(who.c_str(), (INT)who.size(), wf, PointF(0, 0), &m);
        RectF box(120, 140, std::min(460.0f, std::max(150.0f, m.Width + 44)), 44);
        Color fillc = card ? LIME : (SK == SK_NABLA ? rgba(0, 0, 0, 200) : btn_fill());
        if (SK == SK_NABLA) {
            SolidBrush fb(fillc);
            g.FillRectangle(&fb, box);
            Pen p(card ? LIME : GOLD, 2);
            g.DrawRectangle(&p, box);
        } else {
            skin_box(g, box, fillc, btn_line());
        }
        draw_text(g, who, box, wf, card ? on_color(LIME) : SK == SK_NABLA ? GOLD : btn_ink());
    }
    if (!S.opts.supported) {
        draw_track_card(g, card_rect(SCR_GAMEOPT));
        return;
    }
    if (S.opts.hs_only && timing_on()) {  // II / BOOTH timing tile
        RectF r(120, 195, 240, 128);
        skin_tile(g, r);
        draw_text(g, L"カスタムタイミング", RectF(r.X, r.Y + 10, r.Width, 44), font(false, 22, false), INK);
    }
    // tiles
    const float x0 = 120, y0 = 230, w = 240, h = 150, gap = 10;
    struct Tile { int col, row; const wchar_t* title; };
    Tile tiles[] = {{0, 0, L"判定表示位置"}, {1, 0, L"ランダム・ミラー"}, {2, 0, L"レートスタイル"}, {3, 0, L"ARS"},
                    {0, 1, L"ラインカラー"}, {1, 1, L"BPM × ハイスピード"}, {3, 1, L"タイミング"}};
    for (auto& t : (S.opts.hs_only ? std::vector<Tile>{} : std::vector<Tile>(std::begin(tiles), std::end(tiles)))) {
        if (t.col == 3 && t.row == 1 && !timing_on()) continue;
        if (t.col == 3 && t.row == 0 && !S.opts.ars_available) continue;  // no ARS in this mode
        if (t.col == 1 && t.row == 0 && !S.opts.notes_available) continue;  // GW: no random/mirror
        RectF r(x0 + t.col * (w + gap), y0 + t.row * (h + gap), w, h);
        if (t.col == 1 && t.row == 1) r.Width = 2 * w + gap;
        skin_tile(g, r);
        draw_text(g, t.title, RectF(r.X, r.Y + 12, r.Width, 44), text_font(t.title, 24, false), INK);
        if (t.col == 0 && t.row == 1) {
            draw_text(g, L"L", RectF(r.X + 20, r.Y + 46, (w - 50) / 2, 26), font(true, 20, true), INK);
            draw_text(g, L"R", RectF(r.X + 30 + (w - 50) / 2, r.Y + 46, (w - 50) / 2, 26), font(true, 20, true), INK);
        }
    }
    // BPM x hi-speed for the song under the cursor
    if (!S.opts.hs_only) {
        RectF r(x0 + (w + gap), y0 + (h + gap) + 60, 2 * w + gap, 70);
        const game::Song* s = song_by_id(game::current_music_id());
        std::wstring t = L"-";
        if (s && s->bpm_max > 0 && ok) {
            wchar_t buf[96];
            float hs = S.opts.hispeed_x10 / 10.0f;
            if (s->bpm_min > 0 && s->bpm_min != s->bpm_max)
                swprintf(buf, 96, L"BPM %.0f-%.0f  x%.1f  =  %.0f-%.0f", s->bpm_min, s->bpm_max, hs, s->bpm_min * hs,
                         s->bpm_max * hs);
            else
                swprintf(buf, 96, L"BPM %.0f  x%.1f  =  %.0f", s->bpm_max, hs, s->bpm_max * hs);
            t = buf;
        }
        draw_text(g, t, r, font(true, 30, true), ok ? LIME : INK_DIM);
    }
    draw_track_card(g, card_rect(SCR_GAMEOPT));
    // value buttons
    for (size_t i = 0; i < S.buttons.size(); i++) {
        const Button& b = S.buttons[i];
        if (b.kind < B_GO_ELPOS || b.kind > B_GO_TIMING) continue;
        bool down = (int)i == S.pressed;
        std::wstring label;
        Color fill = SK == SK_NABLA ? rgba(0, 0, 0, 0) : btn_fill(), border = SK == SK_NABLA ? GOLD : btn_line(),
              tc = SK == SK_NABLA ? INK : btn_ink();
        bool is_color = b.kind == B_GO_COLOR_L || b.kind == B_GO_COLOR_R;
        bool enabled = ok && (!S.opts.in_play || (is_color && game::laser_colors_in_play()));
        bool is_timing = b.kind == B_GO_TIMING;
        bool toggle = is_timing && game::timing_kind() == game::TimingKind::Toggle;
        switch (b.kind) {
            case B_GO_ELPOS: label = kElPos[std::clamp(S.opts.el_pos, 0, 4)]; break;
            case B_GO_NOTES: label = kNotes[std::clamp(S.opts.notes, 0, 3)]; break;
            case B_GO_RATE: label = kRate[std::clamp(S.opts.rate, 0, 1)] + std::wstring(L" RATE"); break;
            case B_GO_ARS:
                label = S.opts.ars ? L"ON" : L"OFF";
                enabled = enabled && S.opts.rate == 1;
                break;
            case B_GO_COLOR_L:
            case B_GO_COLOR_R: {
                int c = b.kind == B_GO_COLOR_L ? S.opts.color_l : S.opts.color_r;
                label = kLineColor[std::clamp(c, 0, 3)];
                fill = darker(line_color(c), 0.15f);
                tc = on_color(fill);
                break;
            }
            case B_GO_TIMING: {
                bool on = timing::get().custom;
                enabled = true;
                label = toggle ? (on ? L"ON" : L"OFF") : dd_label(B_GO_TIMING, on ? 1 : 0);
                if (on) {
                    fill = SK == SK_NABLA ? darker(LIME, 0.35f) : LIME;
                    tc = SK == SK_NABLA ? INK : on_color(LIME);
                }
                break;
            }
            default: break;
        }
        if (down && enabled) { fill = darker(GOLD, 0.55f); tc = on_color(fill); }
        if (!enabled) { border = rgba(110, 110, 110); tc = light_panels() || SK == SK_VW ? rgba(140, 140, 150) : INK_DIM; }
        if (!ok && !is_timing) label = L"-";
        if (S.dropdown == b.kind) border = SK == SK_NABLA ? INK : LIME;
        if (SK == SK_NABLA) {
            SolidBrush fb(fill);
            g.FillRectangle(&fb, b.r);
            Pen p(border, 3);
            g.DrawRectangle(&p, b.r);
        } else {
            skin_box(g, b.r, fill, border);
        }
        RectF lr(b.r.X, b.r.Y, b.r.Width - (toggle ? 0 : 22), b.r.Height);
        draw_text(g, label, lr, is_timing ? text_font(label, 21, false) : font(true, label.size() > 10 ? 17 : 21, true), tc);
        if (toggle) continue;
        // dropdown arrow
        SolidBrush ab(enabled ? tc : INK_DIM);
        float ax = b.r.X + b.r.Width - 18, ay = b.r.Y + b.r.Height / 2;
        PointF tri[3] = {PointF(ax - 7, ay - 4), PointF(ax + 7, ay - 4), PointF(ax, ay + 5)};
        g.FillPolygon(&ab, tri, 3);
    }
    // vertical sliders
    for (int k = (S.opts.hs_only && !timing_on()) ? 2 : 0; k < 3; k++) {
        float cx = 1235 + k * 230;
        RectF col(cx - 105, 220, 210, 640);
        skin_tile(g, col);
        draw_text(g, go_slider(k).title, RectF(cx - 115, 222, 230, 40), font(false, 20, false), INK);
        RectF t = go_track(k);
        const GoSlider& sl = go_slider(k);
        bool ms = ms_slider(k);
        bool shown = ms || ok;  // the ms values are the panel's own: always shown
        bool unsupported = !ms && k == 0 && ok && !S.opts.sound_valid && S.opts.draw_range < 16;  // HH: no such option
        if (!unsupported) {
            float f = shown ? (go_value(k) - sl.lo) / (float)(sl.hi - sl.lo) : 0;
            skin_slider(g, t, f, shown);
        }
        bool disabled = !slider_enabled(k);
        std::wstring vt = shown && !unsupported ? go_text(k) : L"-";
        if (SK == SK_VW)  // drawn on the colourful background: smaller, with a black outline
            outline_text(g, vt, RectF(cx - 105, 862, 160, 94), font(true, ms ? 32 : 38, true),
                         disabled ? rgba(200, 200, 205) : GOLD, rgba(20, 18, 24), 7);
        else
            draw_text(g, vt, RectF(cx - 105, 862, 160, 94), font(true, ms ? 40 : 50, false),
                      disabled ? INK_DIM : SK == SK_NABLA ? INK : SK == SK_II ? LIME : INK);
        // speed anchor: a marker beside the hi-speed bar at the speed it holds (the BPM x speed value)
        if (k == 2 && ok && S.opts.anchor > 0 && !unsupported) {
            float f = (go_value(k) - sl.lo) / (float)(sl.hi - sl.lo);
            f = std::clamp(f, 0.0f, 1.0f);
            float ky = t.Y + t.Height - f * t.Height;
            wchar_t ab[16];
            swprintf(ab, 16, L"%d", S.opts.anchor);
            RectF tag(cx + 58, ky - 16, 46, 32);
            SolidBrush tb(GOLD);
            PointF ptr[3] = {PointF(tag.X + 1, ky - 7), PointF(tag.X + 1, ky + 7), PointF(tag.X - 8, ky)};
            g.FillPolygon(&tb, ptr, 3);
            g.FillRectangle(&tb, tag);
            Pen tp(SK == SK_NABLA ? rgba(0, 0, 0) : rgba(20, 18, 24), 2);
            g.DrawRectangle(&tp, tag);
            draw_text(g, ab, tag, font(true, wcslen(ab) > 3 ? 15 : 19, true), on_color(GOLD));
        }
        if (unsupported) {
            draw_text(g, L"このバージョンでは", RectF(cx - 100, 490, 200, 36), font(false, 20, false), INK_DIM);
            draw_text(g, L"非対応", RectF(cx - 100, 526, 200, 40), font(false, 26, false), INK_DIM);
        }
    }
    for (size_t i = 0; i < S.buttons.size(); i++) {
        const Button& b = S.buttons[i];
        if (b.kind != B_GO_STEP) continue;
        skin_step(g, b.r, b.idx % 2 == 1, !slider_enabled(b.idx / 2), (int)i == S.pressed);
    }
    // SET: speed anchor (the game's button 6 on the hi-speed page), track select only
    for (size_t i = 0; i < S.buttons.size(); i++) {
        const Button& b = S.buttons[i];
        if (b.kind != B_GO_SET) continue;
        bool enabled = ok && !S.opts.in_play;
        bool on = ok && S.opts.anchor > 0;
        Color border = enabled ? (SK == SK_NABLA ? GOLD : btn_line()) : rgba(110, 110, 110);
        Color fillc = (int)i == S.pressed && enabled ? darker(GOLD, 0.55f) : on ? GOLD : SK == SK_NABLA ? rgba(0, 0, 0, 200) : btn_fill();
        if (SK == SK_NABLA) {
            SolidBrush fb(fillc);
            g.FillRectangle(&fb, b.r);
            Pen p(border, 3);
            g.DrawRectangle(&p, b.r);
        } else {
            skin_box(g, b.r, fillc, border);
        }
        Color stc = on ? on_color(GOLD) : !enabled ? INK_DIM : SK == SK_NABLA ? GOLD : btn_ink();
        draw_text(g, b.label, b.r, font(true, 26, true), stc);
    }
}

// Small preview of a theme: accent / highlight / background with lattice.
static void theme_tile(Graphics& g, const RectF& r, const std::wstring& name, const uint32_t* c, bool active,
                       bool down) {
    if (SK == SK_NABLA) {
        SolidBrush bg(down ? rgba(40, 40, 40, 220) : rgba(0, 0, 0, 200));
        g.FillRectangle(&bg, r);
    } else {
        skin_tile(g, r);
    }
    draw_text(g, name, RectF(r.X, r.Y + 6, r.Width, 40), text_font(name, 24, true), INK);
    if (c) {
        RectF sw(r.X + 14, r.Y + 54, r.Width - 28, 50);
        LinearGradientBrush bgb(PointF(0, sw.Y), PointF(0, sw.Y + sw.Height), from_rgb(c[theme::BG_TOP]),
                                from_rgb(c[theme::BG_BOTTOM]));
        g.FillRectangle(&bgb, sw);
        Pen lat(from_rgb(c[theme::LATTICE], 140), 2);
        for (float x = sw.X; x < sw.X + sw.Width; x += 24) g.DrawLine(&lat, PointF(x, sw.Y + sw.Height), PointF(x + 12, sw.Y));
        SolidBrush a(from_rgb(c[theme::ACCENT]));
        g.FillRectangle(&a, RectF(sw.X, sw.Y, sw.Width * 0.38f, sw.Height));
        SolidBrush h(from_rgb(c[theme::HIGHLIGHT]));
        g.FillRectangle(&h, RectF(sw.X + sw.Width * 0.38f, sw.Y, sw.Width * 0.14f, sw.Height));
        float gx = sw.X + sw.Width * 0.6f;
        int glows[3] = {theme::GLOW_L, theme::GLOW_C, theme::GLOW_R};
        for (int i = 0; i < 3; i++) {
            SolidBrush gb(from_rgb(c[glows[i]], 200));
            g.FillEllipse(&gb, RectF(gx + i * 28, sw.Y + 13, 24, 24));
        }
    } else {
        draw_text(g, L"(空き)", RectF(r.X, r.Y + 54, r.Width, 50), font(false, 22, false), INK_DIM);
    }
    if (SK == SK_NABLA || active) {
        Pen p(active ? LIME : rgba(110, 110, 110), active ? 5.0f : 2.0f);
        g.DrawRectangle(&p, active && SK != SK_NABLA ? inset(r, -6) : r);
    }
}

static void draw_slider(Graphics& g, int k) {
    RectF r = slider_rect(k);
    const wchar_t* names[3] = {L"H", L"S", L"V"};
    draw_text(g, names[k], RectF(1180, r.Y, 50, r.Height), font(true, 28, true), INK_BG);
    if (k == 0) {
        for (int i = 0; i < 60; i++) {
            SolidBrush b(from_rgb(theme::from_hsv(i * 6.0f, 1, 1)));
            g.FillRectangle(&b, RectF(r.X + r.Width * i / 60, r.Y, r.Width / 60 + 1, r.Height));
        }
    } else {
        Color a = from_rgb(k == 1 ? theme::from_hsv(S.hsv[0], 0, S.hsv[2]) : theme::from_hsv(S.hsv[0], S.hsv[1], 0));
        Color b = from_rgb(k == 1 ? theme::from_hsv(S.hsv[0], 1, S.hsv[2]) : theme::from_hsv(S.hsv[0], S.hsv[1], 1));
        LinearGradientBrush lb(PointF(r.X - 1, 0), PointF(r.X + r.Width + 1, 0), a, b);
        g.FillRectangle(&lb, r);
    }
    Pen rim(rgba(200, 200, 200), 2);
    g.DrawRectangle(&rim, r);
    float t = k == 0 ? S.hsv[0] / 360.0f : S.hsv[k];
    RectF knob(r.X + t * r.Width - 7, r.Y - 8, 14, r.Height + 16);
    SolidBrush kb(rgba(255, 255, 255));
    g.FillRectangle(&kb, knob);
    Pen kp(rgba(0, 0, 0), 2);
    g.DrawRectangle(&kp, knob);
}

static void draw_theme_page(Graphics& g) {
    draw_text(g, L"カラーテーマ", RectF(160, 214, 400, 40), font(false, 26, true), INK_BG, StringAlignmentNear);
    draw_text(g, L"カスタム", RectF(160, 536, 400, 40), font(false, 26, true), INK_BG, StringAlignmentNear);
    draw_text(g, L"カラー編集", RectF(1180, 214, 400, 40), font(false, 26, true), INK_BG, StringAlignmentNear);
    for (size_t i = 0; i < S.buttons.size(); i++) {
        const Button& b = S.buttons[i];
        bool down = (int)i == S.pressed;
        if (b.kind == B_UI_STYLE) {
            if (SK == SK_NABLA) {
                SolidBrush bg(down ? darker(GOLD, 0.6f) : rgba(0, 0, 0, 200));
                g.FillRectangle(&bg, b.r);
                Pen p(S.dropdown == B_UI_STYLE ? INK : GOLD, 3);
                g.DrawRectangle(&p, b.r);
            } else {
                skin_box(g, b.r, down ? LIME : btn_fill(), S.dropdown == B_UI_STYLE ? LIME : btn_line());
            }
            Color tc = SK == SK_NABLA ? INK : down ? on_color(LIME) : btn_ink();
            std::wstring name = style_name(dd_current(B_UI_STYLE));
            if (S.style < 0) name = std::wstring(L"自動 → ") + kSkins[SK].label;
            draw_text(g, L"UIスタイル  " + name, RectF(b.r.X + 18, b.r.Y, b.r.Width - 60, b.r.Height), font(false, 22, true), tc,
                      StringAlignmentNear);
            SolidBrush ab(tc);
            float ax = b.r.X + b.r.Width - 28, ay = b.r.Y + b.r.Height / 2;
            PointF tri[3] = {PointF(ax - 8, ay - 4), PointF(ax + 8, ay - 4), PointF(ax, ay + 6)};
            g.FillPolygon(&ab, tri, 3);
        } else if (b.kind == B_THEME_STYLEDEF) {
            bool act = S.theme_active < 0;
            if (SK == SK_NABLA) {
                SolidBrush bg(down ? rgba(40, 40, 40, 220) : rgba(0, 0, 0, 200));
                g.FillRectangle(&bg, b.r);
                Pen p(act ? LIME : rgba(110, 110, 110), act ? 4.0f : 2.0f);
                g.DrawRectangle(&p, b.r);
            } else {
                skin_box(g, b.r, down ? alpha(LIME, 200) : btn_fill(), act ? LIME : btn_line(), act ? 4.0f : 2.0f);
            }
            SolidBrush a(from_rgb(SP().acc)), h(from_rgb(SP().acc2));
            g.FillRectangle(&a, RectF(b.r.X + 16, b.r.Y + 13, 30, 24));
            g.FillRectangle(&h, RectF(b.r.X + 46, b.r.Y + 13, 14, 24));
            draw_text(g, b.label, RectF(b.r.X + 70, b.r.Y, b.r.Width - 80, b.r.Height), font(false, 22, true),
                      SK == SK_NABLA ? INK : btn_ink(), StringAlignmentNear);
        } else if (b.kind == B_THEME_PRESET) {
            theme_tile(g, b.r, b.label, theme::kPresets[b.idx].c, S.theme_active == b.idx, down);
        } else if (b.kind == B_THEME_CUSTOM) {
            theme_tile(g, b.r, b.label, S.custom_set[b.idx] ? S.custom[b.idx] : nullptr,
                       S.theme_active == 100 + b.idx, down);
        } else if (b.kind == B_THEME_LOAD) {
            if (SK == SK_NABLA) {
                SolidBrush bg(down ? darker(GOLD, 0.6f) : rgba(0, 0, 0, 200));
                g.FillRectangle(&bg, b.r);
                Pen p(GOLD, 3);
                g.DrawRectangle(&p, b.r);
            } else {
                skin_box(g, b.r, down ? LIME : btn_fill(), btn_line());
            }
            draw_text(g, b.label, b.r, font(false, 20, true), SK == SK_NABLA ? INK : btn_ink());
            std::wstring from = std::wstring(L"← ") + theme::kPresets[S.last_preset].label;
            draw_text(g, from, RectF(b.r.X, b.r.Y + b.r.Height + 4, b.r.Width, 30), font(true, 20, false), INK_BG);
        } else if (b.kind == B_THEME_SLOT) {
            bool sel = b.idx == S.edit_slot;
            if (SK == SK_NABLA) {
                SolidBrush bg(rgba(0, 0, 0, 200));
                g.FillRectangle(&bg, b.r);
            } else {
                skin_tile(g, b.r);
            }
            SolidBrush sw(from_rgb(S.custom[custom_index()][b.idx]));
            g.FillRectangle(&sw, RectF(b.r.X + 10, b.r.Y + 9, 40, 40));
            Pen swp(rgba(220, 220, 220), 1.5f);
            g.DrawRectangle(&swp, RectF(b.r.X + 10, b.r.Y + 9, 40, 40));
            draw_text(g, b.label, RectF(b.r.X + 62, b.r.Y, 160, b.r.Height), font(false, 22, false), INK,
                      StringAlignmentNear);
            draw_text(g, theme::to_hex(S.custom[custom_index()][b.idx]), RectF(b.r.X + 200, b.r.Y, 125, b.r.Height),
                      font(true, 20, false), INK_DIM, StringAlignmentFar);
            Pen p(sel ? LIME : rgba(90, 90, 90), sel ? 4.0f : 2.0f);
            g.DrawRectangle(&p, b.r);
        } else if (b.kind == B_THEME_SLIDER) {
            draw_slider(g, b.idx);
        } else if (b.kind == B_THEME_SWATCH) {
            SolidBrush sw(from_rgb(theme::kSwatches[b.idx]));
            g.FillRectangle(&sw, b.r);
            Pen p(down ? LIME : rgba(200, 200, 200), down ? 4.0f : 2.0f);
            g.DrawRectangle(&p, b.r);
        }
    }
    if (custom_active()) {
        draw_text(g, std::wstring(theme::slot_label(S.edit_slot)) + L"  " +
                         theme::to_hex(S.custom[custom_index()][S.edit_slot]),
                  RectF(1180, 758, 660, 44), font(false, 24, false), INK_BG, StringAlignmentNear);
    } else {
        std::wstring hint = L"CUSTOM を選ぶと色を編集できます";
        draw_text(g, hint, RectF(1180, 262, 680, 60), font(false, 24, false), INK_BG, StringAlignmentNear);
        std::wstring hint2 = L"(空きの CUSTOM には今のプリセットがコピーされます)";
        draw_text(g, hint2, RectF(1180, 312, 680, 50), font(false, 20, false), INK_BG, StringAlignmentNear);
    }
}

static void draw_option(Graphics& g) {
    for (const auto& b : S.buttons) {
        if (b.kind != B_OPT_PAGE_PANEL && b.kind != B_OPT_PAGE_THEME) continue;
        bool active = (b.kind == B_OPT_PAGE_PANEL) == (S.opt_page == 0);
        if (SK == SK_NABLA) {
            SolidBrush tb(rgba(0, 0, 0, 200));
            g.FillRectangle(&tb, b.r);
            Pen tp(active ? GOLD : rgba(230, 230, 230), active ? 3.0f : 2.0f);
            g.DrawRectangle(&tp, b.r);
            draw_text(g, b.label, b.r, font(false, 26, false), INK);
        } else {
            Color ic = skin_tab(g, b.r, active, false);
            draw_text(g, b.label, b.r, font(false, 26, false), ic);
        }
    }
    if (S.opt_page == 1) {
        draw_theme_page(g);
        return;
    }

    const float x0 = 160, y0 = 240, w = 232, h = 132, gap = 10;
    struct Tile { int col, row; const wchar_t* title; std::wstring info; };
    std::wstring api = !spiceapi::enabled() ? L"OFF (ini)" : spiceapi::connected() ? L"CONNECTED" : L"RETRYING...";
    std::wstring jdir = jackets::music_dir().empty() ? L"NOT FOUND" : L"FOUND";
    Tile tiles[] = {
        {0, 0, L"テンキー位置", L""}, {1, 0, L"テンキー起動時表示", L""}, {2, 0, L"キーボード初期", L""},
        {3, 0, L"表示切替", L"Ctrl + Alt + S"},
        {0, 1, L"SpiceAPI", L""}, {1, 1, L"SpiceAPI 状態", api}, {2, 1, L"ジャケット", jdir},
        {3, 1, L"バージョン", SDVX_LS_VERSION_W},
    };
    for (auto& t : tiles) {
        RectF r(x0 + t.col * (w + gap), y0 + t.row * (h + 8), w, h);
        skin_tile(g, r);
        draw_text(g, t.title, RectF(r.X, r.Y + 10, r.Width, 44), text_font(t.title, 22, false), INK);
        if (!t.info.empty()) {
            RectF v(r.X + 18, r.Y + 70, r.Width - 36, 44);
            Pen p(alpha(INK_DIM, 200), 2.5f);
            g.DrawRectangle(&p, v);
            Color c = t.info == L"CONNECTED" || t.info == L"FOUND" ? LIME : INK;
            draw_text(g, t.info, v, text_font(t.info, 20, true), c);
        }
    }
    for (size_t i = 0; i < S.buttons.size(); i++) {
        const Button& b = S.buttons[i];
        if (b.kind < B_OPT_TENKEY_SIDE || b.kind > B_OPT_RECONNECT) continue;
        if (SK == SK_NABLA) {
            SolidBrush bg((int)i == S.pressed ? rgba(90, 70, 10) : rgba(0, 0, 0, 0));
            g.FillRectangle(&bg, b.r);
            Pen p(GOLD, 3);
            g.DrawRectangle(&p, b.r);
            draw_text(g, b.label, b.r, text_font(b.label, 22, true), INK);
        } else {
            skin_box(g, b.r, (int)i == S.pressed ? LIME : btn_fill(), btn_line());
            draw_text(g, b.label, b.r, text_font(b.label, 22, true), (int)i == S.pressed ? on_color(LIME) : btn_ink());
        }
    }
    std::wstring note = L"ゲームのオプション (ハイスピード・タイミングなど) は「オプション」タブで変更できます";
    draw_text(g, note, RectF(160, 560, 1300, 40), font(false, 22, false), INK_BG, StringAlignmentNear);
}

static void draw_tenkey(Graphics& g) {
    if (!S.tenkey_open) return;
    RectF p = tenkey_rect();
    if (SK == SK_NABLA) {
        SolidBrush bg(rgba(6, 8, 8, 235));
        g.FillRectangle(&bg, p);
        Pen rim(rgba(60, 64, 60), 2);
        g.DrawRectangle(&rim, p);
    } else {
        skin_panel(g, p);
    }
    for (size_t i = 0; i < S.buttons.size(); i++) {
        const Button& b = S.buttons[i];
        if (b.kind != B_PAD) continue;
        Color ki = skin_key(g, b.r, (int)i == S.pressed && b.pad);
        if (!b.label.empty()) {
            bool jp = !is_ascii(b.label);
            draw_text(g, b.label, b.r, jp ? font(false, 40, false) : font(true, 52, false), ki);
        }
    }
    draw_text(g, L"10KEY", RectF(p.X + 138, p.Y + p.Height - 34, 120, 26), font(true, 16, false), INK_DIM);
    std::wstring st = !spiceapi::enabled() ? L"API OFF" : spiceapi::connected() ? L"" : L"API RETRYING";
    if (!st.empty()) draw_text(g, st, RectF(p.X, p.Y + p.Height - 34, 130, 26), font(true, 16, true), GOLD);
}

static void paint(HDC out) {
    RECT cr;
    GetClientRect(S.hwnd, &cr);
    int w = cr.right, h = cr.bottom;
    if (w <= 0 || h <= 0) return;
    if (!S.mem || S.bw != w || S.bh != h) {
        if (S.dib) DeleteObject(S.dib);
        if (!S.mem) S.mem = CreateCompatibleDC(out);
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        S.dib = CreateDIBSection(out, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        SelectObject(S.mem, S.dib);
        S.bw = w;
        S.bh = h;
        S.scale = std::min(w / (float)STAGE_W, h / (float)STAGE_H);
        S.ox = (w - STAGE_W * S.scale) / 2;
        S.oy = (h - STAGE_H * S.scale) / 2;
        S.bg_dirty = true;
    }
    if (S.bg_dirty) {
        build_background(w, h);
        S.bg_dirty = false;
    }
    Graphics g(S.mem);
    g.DrawImage(S.bg.get(), 0, 0, w, h);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetInterpolationMode(InterpolationModeBilinear);
    g.TranslateTransform(S.ox, S.oy);
    g.ScaleTransform(S.scale, S.scale);

    if (S.screen == SCR_HOME) draw_home(g);
    else if (S.screen == SCR_SEARCH) draw_search(g);
    else if (S.screen == SCR_GAMEOPT) draw_gameopt(g);
    else draw_option(g);
    draw_topbar(g);
    draw_tenkey(g);
    if (S.screen == SCR_GAMEOPT || S.screen == SCR_OPTION) draw_dropdown(g);
    BitBlt(out, 0, 0, w, h, S.mem, 0, 0, SRCCOPY);
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
static void stage_pt(LPARAM lp, float& x, float& y) {
    x = (GET_X_LPARAM(lp) - S.ox) / S.scale;
    y = (GET_Y_LPARAM(lp) - S.oy) / S.scale;
}

static bool replace_last(const wchar_t* from, const wchar_t* to) {
    if (S.query.empty()) return false;
    wchar_t& c = S.query.back();
    for (int i = 0; from[i]; i++) {
        if (c == from[i]) { c = to[i]; return true; }
        if (c == to[i]) { c = from[i]; return true; }
    }
    return false;
}

static void type_char(wchar_t c) {
    if (S.query.size() >= 40) return;
    S.query.push_back(c);
    run_search();
}

static void open_screen(Screen s) {
    S.screen = s;
    S.dropdown = B_NONE;
    layout();
}

static void press_button(int idx) {
    Button& b = S.buttons[idx];
    switch (b.kind) {
        case B_TENKEY_TOGGLE: S.tenkey_open = !S.tenkey_open; layout(); break;
        case B_TAB_HOME: open_screen(SCR_HOME); break;
        case B_TAB_OPTION: case B_BIG_OPTION: S.opts = game::options(); open_screen(SCR_GAMEOPT); break;
        case B_TAB_MISC: open_screen(SCR_OPTION); break;
        case B_TAB_SEARCH: case B_BIG_SEARCH: open_screen(SCR_SEARCH); break;
        case B_CHAR: type_char(b.ch); break;
        case B_SPACE: type_char(L' '); break;
        case B_BKSP:
            if (!S.query.empty()) { S.query.pop_back(); run_search(); }
            break;
        case B_MODE: S.kana = !S.kana; layout(); break;
        case B_SMALL:
            if (replace_last(L"あいうえおつやゆよわかけ", L"ぁぃぅぇぉっゃゅょゎゕゖ")) run_search();
            break;
        case B_DAKU:
            if (replace_last(L"かきくけこさしすせそたちつてとはひふへほう",
                             L"がぎぐげござじずぜぞだぢづでどばびぶべぼゔ")) run_search();
            break;
        case B_HANDAKU:
            if (replace_last(L"はひふへほ", L"ぱぴぷぺぽ")) run_search();
            break;
        case B_KB_TOGGLE: S.kb_visible = !S.kb_visible; layout(); S.scroll = std::min(S.scroll, max_scroll()); break;
        case B_PAD:
            if (b.pad) spiceapi::key_down(b.pad);
            break;
        case B_OPT_TENKEY_SIDE:
            S.cfg.tenkey_left = !S.cfg.tenkey_left;
            save_setting(L"tenkey_side", S.cfg.tenkey_left ? L"left" : L"right");
            layout();
            break;
        case B_OPT_TENKEY_START:
            S.cfg.tenkey_visible = !S.cfg.tenkey_visible;
            save_setting(L"tenkey", S.cfg.tenkey_visible ? L"1" : L"0");
            layout();
            break;
        case B_OPT_KEYBOARD:
            S.cfg.kana_keyboard = !S.cfg.kana_keyboard;
            S.kana = S.cfg.kana_keyboard;
            save_setting(L"keyboard", S.cfg.kana_keyboard ? L"kana" : L"abc");
            layout();
            break;
        case B_OPT_RECONNECT: spiceapi::reconnect(); break;
        case B_OPT_PAGE_PANEL: S.opt_page = 0; layout(); break;
        case B_OPT_PAGE_THEME: S.opt_page = 1; sync_hsv(); layout(); break;
        case B_THEME_PRESET:
            S.theme_active = b.idx;
            S.last_preset = b.idx;
            apply_theme();
            save_theme();
            layout();
            break;
        case B_THEME_CUSTOM: {
            int i = b.idx;
            if (!S.custom_set[i]) {
                // empty slot: start from the preset that was used last
                std::copy(theme::kPresets[S.last_preset].c, theme::kPresets[S.last_preset].c + theme::SLOT_COUNT,
                          S.custom[i]);
                S.custom_set[i] = true;
            }
            S.theme_active = 100 + i;
            sync_hsv();
            apply_theme();
            save_theme();
            layout();
            break;
        }
        case B_THEME_LOAD:
            if (custom_active()) {
                std::copy(theme::kPresets[S.last_preset].c, theme::kPresets[S.last_preset].c + theme::SLOT_COUNT,
                          S.custom[custom_index()]);
                sync_hsv();
                apply_theme();
                save_theme();
            }
            break;
        case B_THEME_SLOT: S.edit_slot = b.idx; sync_hsv(); break;
        case B_THEME_SWATCH:
            if (custom_active()) {
                S.custom[custom_index()][S.edit_slot] = theme::kSwatches[b.idx];
                sync_hsv();
                apply_theme();
                save_theme();
            }
            break;
        case B_THEME_SLIDER: break;  // handled in on_down / on_move (needs the x position)
        case B_GO_ELPOS: case B_GO_NOTES: case B_GO_RATE: case B_GO_ARS: case B_GO_COLOR_L: case B_GO_COLOR_R: {
            bool color = b.kind == B_GO_COLOR_L || b.kind == B_GO_COLOR_R;
            bool enabled = S.opts.valid && (!S.opts.in_play || (color && game::laser_colors_in_play())) &&
                           (b.kind != B_GO_ARS || S.opts.rate == 1);
            Kind k = b.kind;
            S.dropdown = (enabled && S.dropdown != k) ? k : B_NONE;
            layout();
            break;
        }
        case B_GO_TIMING:
            if (game::timing_kind() == game::TimingKind::Toggle) {
                timing::Values t = timing::get();
                t.custom = !t.custom;
                timing::set(t);
                S.dropdown = B_NONE;
            } else {
                S.dropdown = S.dropdown != B_GO_TIMING ? B_GO_TIMING : B_NONE;
            }
            layout();
            break;
        case B_DD_ITEM: {
            Kind k = S.dropdown;
            int i = b.idx;
            S.dropdown = B_NONE;
            dd_select(k, i);
            layout();
            break;
        }
        case B_GO_STEP:
            if (slider_enabled(b.idx / 2)) go_set(b.idx / 2, go_value(b.idx / 2) + (b.idx % 2 ? 1 : -1));
            break;
        case B_GO_SLIDER: break;  // on_down / on_move
        case B_GO_SET:
            if (S.opts.valid && !S.opts.in_play) {
                game::set_option(game::Opt::Anchor, S.opts.anchor > 0 ? 0 : 1);
                S.opts = game::options();
            }
            break;
        case B_CARD_DIFF:
            if (b.idx != game::current_difficulty() && !chart_locked(game::current_music_id(), b.idx)) game::request_difficulty(b.idx);
            break;
        case B_UI_STYLE:
            S.dropdown = S.dropdown != B_UI_STYLE ? B_UI_STYLE : B_NONE;
            layout();
            break;
        case B_THEME_STYLEDEF:
            S.theme_active = -1;
            apply_theme();
            save_theme();
            layout();
            break;
        default: break;
    }
}

static void release_pressed() {
    if (S.pressed >= 0 && S.pressed < (int)S.buttons.size()) {
        const Button& b = S.buttons[S.pressed];
        if (b.kind == B_PAD && b.pad) spiceapi::key_up();
    }
    S.pressed = -1;
}

static void on_down(HWND hwnd, LPARAM lp) {
    float x, y;
    stage_pt(lp, x, y);
    SetCapture(hwnd);
    S.down_x = x;
    S.down_y = y;
    if (S.dropdown != B_NONE) {
        bool on_item = false;
        for (const auto& b : S.buttons)
            if (b.kind == B_DD_ITEM && b.r.Contains(x, y)) on_item = true;
        bool on_owner = false;
        for (const auto& b : S.buttons)
            if (b.kind == S.dropdown && b.r.Contains(x, y)) on_owner = true;
        if (!on_item && !on_owner) {
            S.dropdown = B_NONE;  // tap outside: close, nothing else
            layout();
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }
    }
    // topmost first (tenkey popup is added last)
    for (int i = (int)S.buttons.size() - 1; i >= 0; i--) {
        if (S.buttons[i].r.Contains(x, y)) {
            S.pressed = i;
            Kind k = S.buttons[i].kind;
            press_button(i);  // may rebuild the button list
            if (k == B_GO_SLIDER && slider_enabled(S.buttons[i].idx)) {
                S.go_drag = S.buttons[i].idx;
                go_slider_from_y(S.go_drag, y);
            }
            if (k == B_THEME_SLIDER) {
                S.drag_slider = S.buttons[i].idx;
                slider_update(S.drag_slider, x);
            }
            if (S.pressed >= (int)S.buttons.size() || S.buttons[S.pressed].kind != k) S.pressed = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }
    }
    if (S.tenkey_open && tenkey_rect().Contains(x, y)) return;  // panel background
    if (S.screen == SCR_SEARCH && S.list_rect.Contains(x, y)) {
        S.down_in_list = true;
        S.dragging = false;
        S.scroll_at_down = S.scroll;
        return;
    }
    if (S.windowed && y < 120) {
        S.moving_window = true;
        GetCursorPos(&S.move_origin);
        GetWindowRect(hwnd, &S.win_origin);
    }
}

static void on_move(HWND hwnd, LPARAM lp) {
    float x, y;
    stage_pt(lp, x, y);
    if (S.moving_window) {
        POINT p;
        GetCursorPos(&p);
        SetWindowPos(hwnd, nullptr, S.win_origin.left + p.x - S.move_origin.x,
                     S.win_origin.top + p.y - S.move_origin.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        return;
    }
    if (S.go_drag >= 0) {
        go_slider_from_y(S.go_drag, y);
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (S.drag_slider >= 0) {
        slider_update(S.drag_slider, x);
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (S.down_in_list) {
        float dy = y - S.down_y;
        if (!S.dragging && std::fabs(dy) > 14) S.dragging = true;
        if (S.dragging) {
            S.scroll = std::clamp(S.scroll_at_down - dy, 0.0f, max_scroll());
            InvalidateRect(hwnd, nullptr, FALSE);
        }
    }
}

static void on_up(HWND hwnd, LPARAM lp) {
    float x, y;
    stage_pt(lp, x, y);
    if (S.down_in_list && !S.dragging && S.list_rect.Contains(x, y)) {
        int i = (int)((y - S.list_rect.Y + S.scroll) / ROW_H);
        if (i >= 0 && i < (int)S.results.size()) {
            const game::Song& s = S.songs[S.results[i]];
            if (!song_locked(s.id)) {
                S.jump_id = s.id;
                S.jump_state = game::JumpResult::Pending;
                S.jump_shown_at = GetTickCount64();
                game::request_jump(s.id);
            }
        }
    }
    S.go_drag = -1;
    if (S.drag_slider >= 0) {
        save_theme();  // once per drag, not on every move
        S.drag_slider = -1;
    }
    S.down_in_list = false;
    S.dragging = false;
    S.moving_window = false;
    release_pressed();
    ReleaseCapture();
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void on_timer(HWND hwnd) {
    bool dirty = false;
    game::session_poll();
    fps::log_state();
    if (!S.songs_loaded && game::songs_ready()) {
        S.songs = game::songs_copy();
        S.by_id.clear();
        for (size_t i = 0; i < S.songs.size(); i++) S.by_id[S.songs[i].id] = (int)i;
        S.songs_loaded = true;
        run_search();
        dirty = true;
    }
    static int s_playable_rev = 0;
    if (game::playable_revision() != s_playable_rev) {  // another player: other songs are locked
        s_playable_rev = game::playable_revision();
        dirty = true;
    }
    if (S.jump_state == game::JumpResult::Pending) {
        game::JumpResult r = game::jump_result();
        if (r != game::JumpResult::Pending) {
            S.jump_state = r;
            S.jump_shown_at = GetTickCount64();
            dirty = true;
        }
    }
    if (timing_on() && timing::revision() != S.last_timing_rev) {  // card read / values changed
        S.last_timing_rev = timing::revision();
        if (S.screen == SCR_GAMEOPT) {
            if (S.pressed < 0 && S.go_drag < 0) layout();
            dirty = true;
        }
    }
    if (S.screen == SCR_GAMEOPT && S.go_drag < 0) {
        game::GameOptions o = game::options();
        if (memcmp(&o, &S.opts, sizeof(o)) != 0) {
            bool relayout = o.ars_available != S.opts.ars_available || o.notes_available != S.opts.notes_available ||
                            o.supported != S.opts.supported || o.hs_only != S.opts.hs_only ||
                            o.in_play != S.opts.in_play ||
                            o.valid != S.opts.valid;
            S.opts = o;
            if (relayout) {
                if (o.in_play || !o.valid) S.dropdown = B_NONE;
                layout();
            }
            dirty = true;
        }
    }
    bool in_sel = game::in_music_select();
    int cur = game::current_music_id(), cd = game::current_difficulty();
    bool api = spiceapi::connected();
    if (in_sel != S.last_in_select || cur != S.last_cur_id || cd != S.last_cur_diff || api != S.last_api)
        dirty = true;
    if ((in_sel != S.last_in_select || cur != S.last_cur_id) && (S.screen == SCR_SEARCH || S.screen == SCR_GAMEOPT)) {
        // the card's chart buttons follow the song; not while a finger is down (indices shift)
        if (S.pressed < 0) layout();
        else in_sel = S.last_in_select, cur = S.last_cur_id;  // try again next tick
    }
    game::PlayStats st = game::play_stats();
    if (memcmp(&st, &S.last_stats, sizeof(st)) != 0) {
        S.last_stats = st;
        dirty = true;
    }
    S.last_in_select = in_sel;
    S.last_cur_id = cur;
    S.last_cur_diff = cd;
    S.last_api = api;
    if (S.jump_state != game::JumpResult::None && GetTickCount64() - S.jump_shown_at < 4000) dirty = true;
    if (dirty) InvalidateRect(hwnd, nullptr, FALSE);
}

static LRESULT CALLBACK wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case 0x024B: return 3;  // WM_POINTERACTIVATE -> PA_NOACTIVATE
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            paint(dc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_SIZE: S.bw = 0; InvalidateRect(hwnd, nullptr, FALSE); return 0;
        case WM_LBUTTONDOWN: on_down(hwnd, lp); return 0;
        case WM_MOUSEMOVE: if (wp & MK_LBUTTON) on_move(hwnd, lp); return 0;
        case WM_LBUTTONUP: on_up(hwnd, lp); return 0;
        case WM_CAPTURECHANGED:
            if (S.pressed >= 0) { release_pressed(); InvalidateRect(hwnd, nullptr, FALSE); }
            return 0;
        case WM_MOUSEWHEEL: {
            if (S.screen == SCR_SEARCH) {
                int d = GET_WHEEL_DELTA_WPARAM(wp);
                S.scroll = std::clamp(S.scroll - d * ROW_H / 120.0f, 0.0f, max_scroll());
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_TIMER: on_timer(hwnd); return 0;
        case WM_JACKET: InvalidateRect(hwnd, nullptr, FALSE); return 0;
        case WM_APP + 2:  // switch the UI style (wParam = list index, 0 = auto); used by the test harness
            dd_select(B_UI_STYLE, (int)wp);
            layout();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_HOTKEY: ShowWindow(hwnd, IsWindowVisible(hwnd) ? SW_HIDE : SW_SHOWNOACTIVATE); return 0;
        case WM_CLOSE: ShowWindow(hwnd, SW_HIDE); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// Window
// ---------------------------------------------------------------------------
struct Mon { RECT r; bool primary; };

static BOOL CALLBACK enum_mon(HMONITOR m, HDC, LPRECT, LPARAM lp) {
    MONITORINFO mi = {sizeof(mi)};
    if (GetMonitorInfoW(m, &mi))
        ((std::vector<Mon>*)lp)->push_back({mi.rcMonitor, (mi.dwFlags & MONITORINFOF_PRIMARY) != 0});
    return TRUE;
}

static void set_dpi_awareness() {
    using Fn = void*(WINAPI*)(void*);
    auto fn = (Fn)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext");
    if (fn) fn((void*)-4);  // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
}

static void ui_thread() {
    set_dpi_awareness();
    GdiplusStartupInput gsi;
    ULONG_PTR token;
    if (GdiplusStartup(&token, &gsi, nullptr) != Ok) {
        logf("ui: GDI+ failed to start");
        return;
    }
    S.tenkey_open = S.cfg.tenkey_visible;
    S.kana = S.cfg.kana_keyboard;
    load_theme();
    set_skin();

    WNDCLASSW wc = {};
    wc.lpfnWndProc = wndproc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"SdvxLegacySubscreenPanel";
    RegisterClassW(&wc);

    std::vector<Mon> mons;
    EnumDisplayMonitors(nullptr, nullptr, enum_mon, (LPARAM)&mons);
    RECT target{0, 0, 1280, 720};
    S.windowed = true;
    const std::wstring& m = S.cfg.monitor;
    if (m != L"window") {
        int want = (m == L"auto" || m.empty()) ? -1 : _wtoi(m.c_str()) - 1;
        if (want >= 0 && want < (int)mons.size()) {
            target = mons[want].r;
            S.windowed = false;
        } else if (want < 0) {
            for (const auto& mon : mons) {
                if (!mon.primary) { target = mon.r; S.windowed = false; break; }
            }
        }
    }
    logf("ui: %zu monitor(s), panel %s at %ld,%ld %ldx%ld", mons.size(), S.windowed ? "windowed" : "fullscreen",
         target.left, target.top, target.right - target.left, target.bottom - target.top);

    layout();
    HWND hwnd = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, wc.lpszClassName,
                                L"SDVX Legacy Subscreen", WS_POPUP, target.left, target.top,
                                target.right - target.left, target.bottom - target.top, nullptr, nullptr,
                                wc.hInstance, nullptr);
    if (!hwnd) {
        logf("ui: CreateWindowEx failed (%lu)", GetLastError());
        return;
    }
    S.hwnd = hwnd;
    jackets::start(S.cfg.music_dir, hwnd, WM_JACKET);
    SetPropW(hwnd, L"MicrosoftTabletPenServiceProperty", (HANDLE)(uintptr_t)0x00010019);
    if (!RegisterHotKey(hwnd, 1, MOD_CONTROL | MOD_ALT | 0x4000 /*MOD_NOREPEAT*/, 'S'))
        logf("ui: Ctrl+Alt+S hotkey not available");
    SetTimer(hwnd, 1, 100, nullptr);
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

void start(const Config& cfg) {
    S.cfg = cfg;
    std::thread(ui_thread).detach();
}

} // namespace ui
