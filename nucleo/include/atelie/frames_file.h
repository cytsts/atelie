// SPDX-License-Identifier: MIT
// A folha de quadros num arquivo de texto, no jeito do arquivo de cena: acaba em `.quadros.toml`. O formato está em docs/animacao-em-quadros.md.
#pragma once
#include <optional>

#include "atelie/frames.h"
#include "atelie/scene.h"

namespace atelie {
constexpr int FramesFormat = 1;                             // a versão do arquivo que este Ateliê grava. Só sobe em mudança que quebra, e o leitor segue lendo as anteriores: docs/formatos.md
// Em `Flaw`, `piece` é a animação, ou "folha" para o que é da folha inteira.
Flaws frame_flaws(const FrameSheet&);                       // vazio quando a folha pode ser gravada
std::string write_frames(const FrameSheet&);                // gravar, ler e gravar de novo dá o mesmo texto
std::optional<FrameSheet> read_frames(std::string_view text, Flaws&);
bool save_frames(const FrameSheet&, const std::string& path, Flaws&);  // recusa a folha com defeito; o arquivo de antes fica
std::optional<FrameSheet> load_frames(const std::string& path, Flaws&);
}  // namespace atelie
