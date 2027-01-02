// SPDX-License-Identifier: MIT
// O que os campos de escrever dos painéis têm em comum.
#pragma once
#include <cstdint>
#include <string>

namespace atelie {
inline void put_letter(std::string& s, char32_t u) {        // a letra, em UTF-8
    if (u < 0x80) s += char(u);
    else if (u < 0x800) s += char(0xC0 | u >> 6), s += char(0x80 | (u & 0x3F));
    else if (u < 0x10000) s += char(0xE0 | u >> 12), s += char(0x80 | (u >> 6 & 0x3F)), s += char(0x80 | (u & 0x3F));
    else s += char(0xF0 | u >> 18), s += char(0x80 | (u >> 12 & 0x3F)), s += char(0x80 | (u >> 6 & 0x3F)), s += char(0x80 | (u & 0x3F));
}
}  // namespace atelie
