// SPDX-License-Identifier: MIT
#include "atelie/game.h"

namespace atelie {
// Cada módulo entra aqui com uma linha, como `list.push_back(std::make_unique<Sound>());`, e com a biblioteca dele no CMakeLists.txt desta pasta.
// A ordem é a dos passos e a do desenho: o de baixo anda depois, pinta por cima e recebe a entrada antes.
std::vector<std::unique_ptr<Module>> modules() {
    std::vector<std::unique_ptr<Module>> list;
    list.push_back(physics());
    return list;
}
}  // namespace atelie
