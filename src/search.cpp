#ifndef NOMINMAX
#define NOMINMAX  // windows.h must not define min/max macros (breaks std::min/std::max on MSVC)
#endif
#include "search.h"
#include <windows.h>
#include <algorithm>
#include <cwctype>
#include <unordered_map>

namespace search {

static std::wstring nf(NORM_FORM form, const std::wstring& s) {
    if (s.empty()) return s;
    int n = NormalizeString(form, s.c_str(), (int)s.size(), nullptr, 0);
    for (int tries = 0; tries < 3 && n > 0; tries++) {
        std::wstring out(n, L'\0');
        int r = NormalizeString(form, s.c_str(), (int)s.size(), &out[0], n);
        if (r > 0) {
            out.resize(r);
            return out;
        }
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) break;
        n = -r;
    }
    return s;
}

std::wstring normalize(const std::wstring& in) {
    std::wstring s = nf(NormalizationKD, in);
    std::wstring t;
    t.reserve(s.size());
    for (wchar_t c : s) {
        if (c >= 0x0300 && c <= 0x036F) continue;  // accents
        t.push_back(c);
    }
    t = nf(NormalizationKC, t);  // recompose kana with dakuten, fold width
    std::wstring out;
    out.reserve(t.size());
    for (wchar_t c : t) {
        if (c >= 0x3041 && c <= 0x3096) c = (wchar_t)(c + 0x60);  // hiragana -> katakana
        if (c < 0x80) {
            if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
            if ((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9')) out.push_back(c);
            continue;
        }
        if (c >= 0x3000 && c <= 0x303F) continue;  // CJK punctuation
        if (c == 0x30FB) continue;                 // katakana middle dot
        if (c >= 0x2000 && c <= 0x206F) continue;  // general punctuation
        if (c >= 0x2190 && c <= 0x27BF) continue;  // arrows, symbols, dingbats
        if (iswalpha(c) || (c >= 0x3040 && c <= 0x9FFF) || c >= 0xAC00) {
            out.push_back((wchar_t)towlower(c));
        }
    }
    return out;
}

// --- romaji ---------------------------------------------------------------

static const std::unordered_map<std::wstring, std::wstring>& romaji_table() {
    static std::unordered_map<std::wstring, std::wstring> t;
    if (!t.empty()) return t;
    struct P { const wchar_t* r; const wchar_t* k; };
    static const P pairs[] = {
        {L"a", L"ア"}, {L"i", L"イ"}, {L"u", L"ウ"}, {L"e", L"エ"}, {L"o", L"オ"},
        {L"ka", L"カ"}, {L"ki", L"キ"}, {L"ku", L"ク"}, {L"ke", L"ケ"}, {L"ko", L"コ"},
        {L"ga", L"ガ"}, {L"gi", L"ギ"}, {L"gu", L"グ"}, {L"ge", L"ゲ"}, {L"go", L"ゴ"},
        {L"sa", L"サ"}, {L"si", L"シ"}, {L"shi", L"シ"}, {L"su", L"ス"}, {L"se", L"セ"},
        {L"so", L"ソ"}, {L"za", L"ザ"}, {L"zi", L"ジ"}, {L"ji", L"ジ"}, {L"zu", L"ズ"},
        {L"ze", L"ゼ"}, {L"zo", L"ゾ"}, {L"ta", L"タ"}, {L"ti", L"チ"}, {L"chi", L"チ"},
        {L"tu", L"ツ"}, {L"tsu", L"ツ"}, {L"te", L"テ"}, {L"to", L"ト"}, {L"da", L"ダ"},
        {L"di", L"ヂ"}, {L"du", L"ヅ"}, {L"de", L"デ"}, {L"do", L"ド"}, {L"na", L"ナ"},
        {L"ni", L"ニ"}, {L"nu", L"ヌ"}, {L"ne", L"ネ"}, {L"no", L"ノ"}, {L"ha", L"ハ"},
        {L"hi", L"ヒ"}, {L"hu", L"フ"}, {L"fu", L"フ"}, {L"he", L"ヘ"}, {L"ho", L"ホ"},
        {L"ba", L"バ"}, {L"bi", L"ビ"}, {L"bu", L"ブ"}, {L"be", L"ベ"}, {L"bo", L"ボ"},
        {L"pa", L"パ"}, {L"pi", L"ピ"}, {L"pu", L"プ"}, {L"pe", L"ペ"}, {L"po", L"ポ"},
        {L"ma", L"マ"}, {L"mi", L"ミ"}, {L"mu", L"ム"}, {L"me", L"メ"}, {L"mo", L"モ"},
        {L"ya", L"ヤ"}, {L"yu", L"ユ"}, {L"yo", L"ヨ"}, {L"ra", L"ラ"}, {L"ri", L"リ"},
        {L"ru", L"ル"}, {L"re", L"レ"}, {L"ro", L"ロ"}, {L"la", L"ラ"}, {L"li", L"リ"},
        {L"lu", L"ル"}, {L"le", L"レ"}, {L"lo", L"ロ"}, {L"wa", L"ワ"}, {L"wo", L"ヲ"},
        {L"wi", L"ウィ"}, {L"we", L"ウェ"}, {L"va", L"ヴァ"}, {L"vi", L"ヴィ"},
        {L"vu", L"ヴ"}, {L"ve", L"ヴェ"}, {L"vo", L"ヴォ"},
        {L"kya", L"キャ"}, {L"kyu", L"キュ"}, {L"kyo", L"キョ"}, {L"gya", L"ギャ"},
        {L"gyu", L"ギュ"}, {L"gyo", L"ギョ"}, {L"sha", L"シャ"}, {L"shu", L"シュ"},
        {L"sho", L"ショ"}, {L"she", L"シェ"}, {L"sya", L"シャ"}, {L"syu", L"シュ"},
        {L"syo", L"ショ"}, {L"ja", L"ジャ"}, {L"ju", L"ジュ"}, {L"jo", L"ジョ"},
        {L"je", L"ジェ"}, {L"jya", L"ジャ"}, {L"jyu", L"ジュ"}, {L"jyo", L"ジョ"},
        {L"zya", L"ジャ"}, {L"zyu", L"ジュ"}, {L"zyo", L"ジョ"}, {L"cha", L"チャ"},
        {L"chu", L"チュ"}, {L"cho", L"チョ"}, {L"che", L"チェ"}, {L"tya", L"チャ"},
        {L"tyu", L"チュ"}, {L"tyo", L"チョ"}, {L"nya", L"ニャ"}, {L"nyu", L"ニュ"},
        {L"nyo", L"ニョ"}, {L"hya", L"ヒャ"}, {L"hyu", L"ヒュ"}, {L"hyo", L"ヒョ"},
        {L"bya", L"ビャ"}, {L"byu", L"ビュ"}, {L"byo", L"ビョ"}, {L"pya", L"ピャ"},
        {L"pyu", L"ピュ"}, {L"pyo", L"ピョ"}, {L"mya", L"ミャ"}, {L"myu", L"ミュ"},
        {L"myo", L"ミョ"}, {L"rya", L"リャ"}, {L"ryu", L"リュ"}, {L"ryo", L"リョ"},
        {L"fa", L"ファ"}, {L"fi", L"フィ"}, {L"fe", L"フェ"}, {L"fo", L"フォ"},
        {L"ti", L"ティ"}, {L"di", L"ディ"}, {L"thi", L"ティ"}, {L"dhi", L"ディ"},
        {L"tu", L"トゥ"}, {L"du", L"ドゥ"}, {L"xa", L"ァ"}, {L"xi", L"ィ"}, {L"xu", L"ゥ"},
        {L"xe", L"ェ"}, {L"xo", L"ォ"}, {L"xtu", L"ッ"}, {L"xya", L"ャ"}, {L"xyu", L"ュ"},
        {L"xyo", L"ョ"},
    };
    for (const auto& p : pairs) t.emplace(p.r, p.k);  // first entry wins (ti -> チ)
    return t;
}

static bool is_vowel(wchar_t c) {
    return c == L'a' || c == L'i' || c == L'u' || c == L'e' || c == L'o';
}

std::wstring romaji_to_kana(const std::wstring& in) {
    std::wstring s;
    for (wchar_t c : in) {
        if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
        if (c == L' ') continue;
        if (!((c >= L'a' && c <= L'z') || c == L'-' || c == L'\'')) return L"";
        s.push_back(c);
    }
    if (s.empty()) return L"";
    const auto& t = romaji_table();
    std::wstring out;
    size_t i = 0;
    while (i < s.size()) {
        wchar_t c = s[i];
        if (c == L'-') { out += L"ー"; i++; continue; }
        if (c == L'\'') { i++; continue; }
        if (c == L'n') {
            wchar_t nx = i + 1 < s.size() ? s[i + 1] : 0;
            if (nx == L'n') { out += L"ン"; i += 2; continue; }
            if (nx == 0 || (!is_vowel(nx) && nx != L'y')) { out += L"ン"; i++; continue; }
        }
        if (i + 1 < s.size() && s[i + 1] == c && !is_vowel(c) && c != L'n') {
            out += L"ッ";
            i++;
            continue;
        }
        bool matched = false;
        for (size_t len = 3; len >= 1; len--) {
            if (i + len > s.size()) continue;
            auto it = t.find(s.substr(i, len));
            if (it != t.end()) {
                out += it->second;
                i += len;
                matched = true;
                break;
            }
        }
        if (!matched) {
            // A trailing consonant while typing ("kan" + "a" not typed yet): ignore it.
            if (i == s.size() - 1) break;
            return L"";
        }
    }
    return out;
}

// --- search ---------------------------------------------------------------

static int field_score(const std::wstring& field, const std::wstring& q, int prefix_pts,
                       int contains_pts) {
    if (q.empty() || field.empty()) return 0;
    size_t p = field.find(q);
    if (p == std::wstring::npos) return 0;
    if (p == 0) return field.size() == q.size() ? prefix_pts + 20 : prefix_pts;
    return contains_pts;
}

std::vector<int> run(const std::vector<game::Song>& songs, const std::wstring& query,
                     size_t limit) {
    std::vector<int> res;
    std::wstring q = normalize(query);
    if (q.empty()) return res;
    std::wstring qk = normalize(romaji_to_kana(query));
    if (qk.size() < 2) qk.clear();  // one kana matches too much

    bool all_digits = std::all_of(query.begin(), query.end(),
                                  [](wchar_t c) { return c >= L'0' && c <= L'9'; });
    int id_query = (all_digits && !query.empty() && query.size() <= 5) ? _wtoi(query.c_str()) : -1;

    std::vector<std::pair<int, int>> scored;
    for (size_t i = 0; i < songs.size(); i++) {
        const auto& s = songs[i];
        int sc = 0;
        if (id_query >= 0 && s.id == id_query) sc = 300;
        sc = std::max(sc, field_score(s.n_title, q, 120, 70));
        sc = std::max(sc, field_score(s.n_ascii, q, 90, 50));
        sc = std::max(sc, field_score(s.n_artist, q, 60, 35));
        sc = std::max(sc, field_score(s.n_yomi, q, 110, 60));  // kana typed directly
        if (!qk.empty()) {
            sc = std::max(sc, field_score(s.n_yomi, qk, 110, 60));
            sc = std::max(sc, field_score(s.n_title, qk, 110, 60));
            sc = std::max(sc, field_score(s.n_artist, qk, 55, 30));
        }
        if (sc > 0) scored.emplace_back(sc, (int)i);
    }
    std::stable_sort(scored.begin(), scored.end(), [&](const auto& a, const auto& b) {
        if (a.first != b.first) return a.first > b.first;
        return songs[a.second].n_title < songs[b.second].n_title;
    });
    for (size_t i = 0; i < scored.size() && i < limit; i++) res.push_back(scored[i].second);
    return res;
}

} // namespace search
