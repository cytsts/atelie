// SPDX-License-Identifier: MIT
// O que o motor pergunta ao Android. Só existe quando se compila para ele.
#pragma once
#include <vector>

#include "atelie/actions.h"

class IApp;
namespace atelie::android {
int run(IApp*);                                             // o laço do The Forge; não volta: ele encerra o processo
bool has_vulkan();                                          // 1.1 ou mais novo, segundo o sistema
std::vector<Finger> take_fingers(bool& lost);               // os deste quadro; `lost`: o sistema tomou o gesto para ele
}  // namespace atelie::android
