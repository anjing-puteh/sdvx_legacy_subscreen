#pragma once
#include <string>
#include <vector>
#include "game.h"

namespace search {

// Folds text for matching: NFKC, accents removed, hiragana -> katakana,
// lower case, spaces and punctuation dropped.
std::wstring normalize(const std::wstring& s);

// "kanade" -> "カナデ". Returns empty if the text isn't plain romaji.
std::wstring romaji_to_kana(const std::wstring& s);

// Returns indexes into `songs`, best match first.
std::vector<int> run(const std::vector<game::Song>& songs, const std::wstring& query,
                     size_t limit);

} // namespace search
