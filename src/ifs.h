#pragma once
// Reads the first image out of a Konami .ifs texture archive (used for jackets by
// HEAVENLY HAVEN: data\graphics\jk\jk_VVV_NNNN_D_b.ifs).
#include <cstdint>
#include <string>
#include <vector>

namespace ifs {

// pixels: w * h values, 0xAARRGGBB (GDI+ PixelFormat32bppARGB order in memory).
// Returns false (and logs why) if the file can't be read or uses a format not handled.
bool load_image(const std::vector<uint8_t>& file, std::vector<uint32_t>& pixels, int& w, int& h,
                std::string* error = nullptr);

// avslz (LZ77, 4 KiB window) as used by IFS textures.
std::vector<uint8_t> lz_decompress(const uint8_t* src, size_t n, size_t expect);

}  // namespace ifs
