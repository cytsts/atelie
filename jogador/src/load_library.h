// SPDX-License-Identifier: MIT
// Carrega uma biblioteca que já está na memória. Cada sistema tem o seu: load_library_linux.cpp e load_library_android.cpp.
#pragma once
#include <string>

namespace atelie {
// Nulo se não deu, com o motivo em `why`.
void* load_library(const std::string& name, const std::string& bytes, std::string& why);
}  // namespace atelie
