// SPDX-License-Identifier: MIT
// Block compression of texture maps for the graphics card, with every smaller size.
#pragma once
#include "atelie/image.h"

namespace atelie {

struct Packed { int width = 0, height = 0, mips = 0; std::vector<uint8_t> data; };
Packed pack_color(const Pixels& p);                         // BC7, sRGB: smaller sizes are averaged as light
Packed pack_channel(const Pixels& p, int channel);          // BC4: one channel alone
Packed pack_plain(const Pixels& p);                         // RGBA as it is, for small maps with transparency
Packed pack_normals(const Pixels& p);                       // BC5: x and y of the normal; smaller sizes are averaged as directions

}  // namespace atelie
