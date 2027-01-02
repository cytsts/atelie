// SPDX-License-Identifier: MIT
// A caixa da conversa: a tela pronta dela, e onde a fala comprida se parte. O jogo e a janela do editor usam o mesmo, e por isso o que se vê ao escrever é o que
// aparece ao jogar. O guia é docs/eventos.md.
#pragma once
#include "atelie/screens.h"

namespace atelie {
inline constexpr const char* TalkScreen = "conversa";
inline constexpr int TalkLines = 4;                         // de uma página da fala
GameScreen talk_screen();                                   // a que vale quando o projeto não tem telas/conversa.tela.toml
std::string talk_plain(std::string);                        // um texto já pronto para ler, que a tela não deve procurar nos idiomas: uma página que começa por @

struct TalkPage { std::vector<std::string> lines; size_t used = 0, letters = 0; };  // as linhas desta página, e até onde ela vai: em bytes do texto, e em letras
TalkPage talk_page(std::vector<std::string> lines, const std::string& rest);  // `lines`: `rest` inteiro, já quebrado na largura da caixa
std::vector<TalkPage> talk_pages(Screens&, const std::string& text);  // todas, na tela `conversa` que está aberta em `Screens`
}  // namespace atelie
