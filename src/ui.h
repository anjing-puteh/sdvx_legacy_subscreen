#pragma once
#include <string>

namespace ui {

struct Config {
    std::wstring ini_path;           // settings changed on the Option screen are saved here
    std::wstring monitor = L"auto";  // auto | window | 1..N
    bool tenkey_visible = false;     // tenkey popup open at start
    bool tenkey_left = true;         // popup on the left (or right)
    bool kana_keyboard = false;      // start the search keyboard in kana mode
    std::wstring music_dir;          // override for data\music ("" = find it)
};

void start(const Config& cfg);

} // namespace ui
