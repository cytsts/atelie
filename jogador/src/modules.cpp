// SPDX-License-Identifier: MIT
#include "atelie/game_options.h"

namespace atelie {
// Cada módulo entra aqui com uma linha, como `list.push_back(std::make_unique<Sound>());`, e com a biblioteca dele no CMakeLists.txt desta pasta.
// A ordem é a dos passos e a do desenho: o de baixo anda depois, pinta por cima e recebe a entrada antes.
std::vector<std::unique_ptr<Module>> modules() {
    std::vector<std::unique_ptr<Module>> list;
    auto screens = std::make_unique<GameScreens>();
    auto options = std::make_unique<GameOptions>(*screens);
    list.push_back(std::move(screens)), list.push_back(std::move(options));  // por último, que pintam por cima de tudo e recebem a entrada primeiro
    return list;
}
}  // namespace atelie
