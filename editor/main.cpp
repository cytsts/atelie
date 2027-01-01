// SPDX-License-Identifier: MIT
// O editor do Ateliê. Por enquanto é a janela com os painéis, ainda vazios: arraste uma aba para outro lugar, ou a divisória entre dois.
//   atelie                                           abre a janela; a arrumação dos painéis fica em ~/.config/atelie
//   atelie --arrumacao <pasta>                       lê e guarda a arrumação nessa pasta
//   atelie --sem-janela <foto.png> [momentos.txt]    guarda a imagem, sem janela nem mouse; com uma gravação, repete-a antes
//   atelie --fichas <pasta>                          abre as fichas do jogo dessa pasta no painel delas; cada mudança é gravada ali na hora
#include "atelie/editor_window.h"

int main(int argc, char** argv) {
    static atelie::EditorWindow window;
    return atelie::run_editor(argc, argv, window);
}
