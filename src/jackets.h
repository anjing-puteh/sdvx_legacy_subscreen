// Jacket images, loaded from the game's own files (data/music/NNNN_ascii/jk_NNNN_D*.png).
#pragma once
#include <windows.h>
#include <string>

namespace Gdiplus { class Bitmap; }

namespace jackets {

// override: folder that holds the NNNN_ascii song folders ("" = find it next to the game).
void start(const std::wstring& override_dir, HWND notify, UINT notify_msg);

// Returns a bitmap scaled to size x size, or nullptr while it is loading / if there is
// none. When a requested jacket finishes loading, notify_msg is posted to the window.
// slot = 0..4 (NOV..MXM); falls back to lower slots when a chart has no jacket of its own.
Gdiplus::Bitmap* get(int music_id, const std::wstring& ascii, int slot, int size);

std::wstring music_dir();  // what start() found ("" if none)

} // namespace jackets
