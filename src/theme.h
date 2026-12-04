// Panel colour themes: built-in presets, custom themes, HSV and hex helpers.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace theme {

enum Slot { ACCENT, HIGHLIGHT, BG_TOP, BG_BOTTOM, LATTICE, GLOW_L, GLOW_R, GLOW_C, SLOT_COUNT };

// Labels shown in the editor.
inline const wchar_t* slot_label(int s) {
    static const wchar_t* names[SLOT_COUNT] = {L"アクセント", L"ハイライト", L"背景 (上)", L"背景 (下)",
                                               L"背景ライン", L"光 (左)", L"光 (右)", L"光 (中央)"};
    return names[s];
}

struct Preset {
    const wchar_t* label;  // shown on the tile
    const wchar_t* key;    // saved in the ini
    uint32_t c[SLOT_COUNT];  // 0xRRGGBB
};

static const Preset kPresets[] = {
    {L"LIME", L"lime", {0xB2EC40, 0xF2C440, 0x0E1410, 0x040606, 0x46786E, 0xFF8C28, 0x3C78FF, 0x78DC3C}},
    {L"PINK", L"pink", {0xFF4FA3, 0x5BE6FF, 0x1A0E18, 0x060408, 0x7A4670, 0x8A3CFF, 0xFF5AA0, 0xFF4FA3}},
    {L"CYAN", L"cyan", {0x3AD8FF, 0xFFD34A, 0x0A1420, 0x03060A, 0x3E6A8C, 0x2A6BFF, 0x3AD8FF, 0x7AE0FF}},
    {L"ORANGE", L"orange", {0xFF8A1E, 0xFFE14A, 0x1A100A, 0x060404, 0x7A5A3A, 0xFF3C28, 0xFFB43C, 0xFF8A1E}},
    {L"PURPLE", L"purple", {0xB47CFF, 0xFF7AD9, 0x120C1E, 0x05040A, 0x5E4A8C, 0xFF4FA3, 0x5A6BFF, 0xB47CFF}},
    {L"RED", L"red", {0xFF3B4E, 0xFFC24A, 0x1A080A, 0x060304, 0x7A3A40, 0xFF7A28, 0xB43CFF, 0xFF3B4E}},
    {L"GOLD", L"gold", {0xFFC83C, 0xFFFFFF, 0x16120A, 0x060504, 0x7A6A3E, 0xFF8C28, 0xFFE08A, 0xFFC83C}},
    {L"MONO", L"mono", {0xE8ECF2, 0x7AD0FF, 0x101214, 0x040506, 0x5A6066, 0x7A8A9A, 0x5A6A8A, 0xC0C8D0}},
};
static const int kPresetCount = sizeof(kPresets) / sizeof(kPresets[0]);
static const int kCustomCount = 3;

// Quick colours for the editor.
static const uint32_t kSwatches[] = {0xFFFFFF, 0xB2EC40, 0x3AD8FF, 0x2A6BFF, 0xB47CFF, 0xFF4FA3,
                                     0xFF3B4E, 0xFF8A1E, 0xFFC83C, 0x46786E, 0x202020, 0x000000};
static const int kSwatchCount = sizeof(kSwatches) / sizeof(kSwatches[0]);

inline int r_of(uint32_t c) { return (c >> 16) & 0xFF; }
inline int g_of(uint32_t c) { return (c >> 8) & 0xFF; }
inline int b_of(uint32_t c) { return c & 0xFF; }
inline uint32_t rgb(int r, int g, int b) { return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b; }

// h 0..360, s and v 0..1
inline uint32_t from_hsv(float h, float s, float v) {
    h = std::fmod(std::fmax(h, 0.0f), 360.0f);
    float c = v * s, x = c * (1 - std::fabs(std::fmod(h / 60.0f, 2.0f) - 1)), m = v - c;
    float r = 0, g = 0, b = 0;
    if (h < 60) { r = c; g = x; }
    else if (h < 120) { r = x; g = c; }
    else if (h < 180) { g = c; b = x; }
    else if (h < 240) { g = x; b = c; }
    else if (h < 300) { r = x; b = c; }
    else { r = c; b = x; }
    auto to8 = [](float f) { return (int)std::lround(std::fmin(std::fmax(f, 0.0f), 1.0f) * 255); };
    return rgb(to8(r + m), to8(g + m), to8(b + m));
}

inline void to_hsv(uint32_t c, float& h, float& s, float& v) {
    float r = r_of(c) / 255.0f, g = g_of(c) / 255.0f, b = b_of(c) / 255.0f;
    float mx = std::fmax(r, std::fmax(g, b)), mn = std::fmin(r, std::fmin(g, b)), d = mx - mn;
    v = mx;
    s = mx > 0 ? d / mx : 0;
    if (d <= 0) h = 0;
    else if (mx == r) h = 60 * std::fmod((g - b) / d + 6, 6.0f);
    else if (mx == g) h = 60 * ((b - r) / d + 2);
    else h = 60 * ((r - g) / d + 4);
}

inline std::wstring to_hex(uint32_t c) {
    wchar_t buf[8];
    swprintf(buf, 8, L"#%06X", c & 0xFFFFFF);
    return buf;
}

// "#RRGGBB,#RRGGBB,..." <-> colours. Returns false if it doesn't hold 8 valid colours.
inline bool parse_list(const std::wstring& s, uint32_t out[SLOT_COUNT]) {
    int n = 0;
    size_t i = 0;
    while (i < s.size() && n < SLOT_COUNT) {
        while (i < s.size() && (s[i] == L' ' || s[i] == L',' || s[i] == L'#')) i++;
        size_t j = i;
        while (j < s.size() && iswxdigit(s[j])) j++;
        if (j - i != 6) return false;
        out[n++] = (uint32_t)std::wcstoul(s.substr(i, 6).c_str(), nullptr, 16);
        i = j;
    }
    return n == SLOT_COUNT;
}

inline std::wstring format_list(const uint32_t c[SLOT_COUNT]) {
    std::wstring s;
    for (int i = 0; i < SLOT_COUNT; i++) {
        if (i) s += L",";
        s += to_hex(c[i]);
    }
    return s;
}

} // namespace theme
