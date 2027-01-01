// SPDX-License-Identifier: MIT
// Trazer um modelo de fora para o projeto e dar material a uma peça, por comandos do editor: `trazer` e `revestir`. O guia é docs/materiais.md.
#pragma once
#include <cstdint>

#include "atelie/commands.h"

namespace atelie {

// Ensina os dois comandos ao editor. `folder` é a pasta do projeto: é nela que o modelo entra e é dela que os caminhos contam.
// `most` é quanto pesam, juntos, o modelo e o que vai ao lado dele, em bytes: acima disso, não entra.
void teach_models(Editor& editor, std::string folder, uintmax_t most = uintmax_t(1) << 30);

}  // namespace atelie
