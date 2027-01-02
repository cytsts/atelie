// SPDX-License-Identifier: MIT
// O que um script pergunta e pede à física em 2D: some à lista de `script_functions(editor)`. Guia em docs/fisica-2d.md.
#pragma once
#include "atelie/physics2d.h"
#include "atelie/script.h"

namespace atelie {
// corpo_em, corpo_velocidade, corpo_empurrar e raio. O corpo é o número dele, `double(body.id)`, que o jogo manda num evento ou deixa num
// campo da peça. O mundo vive mais que a lista. No CMake: atelie::physics2d_script.
std::vector<ScriptFunction> script_functions(World2D& world);
}  // namespace atelie
