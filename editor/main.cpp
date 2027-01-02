// SPDX-License-Identifier: MIT
// O editor do Ateliê. É a janela com os painéis: a cena em 3D na Vista, e o mapa de azulejos no Mapa.
//   atelie                                           abre a janela; a arrumação dos painéis fica em ~/.config/atelie
//   atelie meu-jogo                                  abre a pasta de um jogo: a cena em que ele começa, as fichas e os eventos dele
//   atelie fase.mapa.toml                           abre um mapa de azulejos, para pintar: docs/montar-2d.md
//   atelie --arrumacao <pasta>                       lê e guarda a arrumação nessa pasta
//   atelie --sem-janela <foto.png> [momentos.txt]    guarda a imagem, sem janela nem mouse; com uma gravação, repete-a antes
//   atelie --fichas <pasta>                          abre as fichas do jogo dessa pasta no painel delas; cada mudança é gravada ali na hora
#include "atelie/editor_window.h"

int main(int argc, char** argv) {
    static atelie::EditorWindow window;
    return atelie::run_editor(argc, argv, window);
}
