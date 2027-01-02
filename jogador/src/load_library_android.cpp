// SPDX-License-Identifier: MIT
// No Android o jogo só traz código dentro do APK, e a extensão em C++ é compilada para Linux. A ferramentas/apk.py já a recusa.
#include "load_library.h"

namespace atelie {
void* load_library(const std::string&, const std::string&, std::string& why) {
    why = "no Android não há extensão em C++";
    return nullptr;
}
}  // namespace atelie
