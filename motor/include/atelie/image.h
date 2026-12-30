// SPDX-License-Identifier: MIT
// PNG and JPEG in memory.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace atelie {

struct Pixels { int width = 0, height = 0, channels = 0; std::vector<uint8_t> data; };
std::vector<uint8_t> encode_png(const uint8_t* data, int width, int height, int channels);
std::vector<uint8_t> encode_jpeg(const uint8_t* data, int width, int height, int channels, int quality);
Pixels decode_image(const uint8_t* file, size_t size, int channels);  // empty when it cannot read
bool save_file(const std::string& path, const void* data, size_t size);  // whole or nothing: writes beside and renames
std::vector<uint8_t> load_file(const std::string& path);    // empty when it cannot read

}  // namespace atelie
