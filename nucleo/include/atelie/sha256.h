// SPDX-License-Identifier: MIT
// A soma SHA-256 de um arquivo, em 64 letras: é por ela que se sabe que um arquivo é o mesmo de antes.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace atelie {
std::string sha256(const std::vector<uint8_t>& bytes);
}  // namespace atelie
