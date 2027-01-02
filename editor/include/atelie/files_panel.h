// SPDX-License-Identifier: MIT
// O painel Arquivos: a árvore do projeto, os botões e o último aviso. Aqui estão o desenho, com o pincel, e o que um clique e uma tecla pedem; quem abre e
// quem pergunta é a janela, por `does` e `open`. As contas são de `FilesDesk`. Não conhece janela nem placa de vídeo.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "atelie/brush.h"
#include "atelie/dock.h"
#include "atelie/files_desk.h"

namespace atelie {
class FilesPanel {
public:
    enum class Key { Enter, Up, Down, PageUp, PageDown, F2, Delete };
    struct Spot { std::string id; Rect box; };              // de um botão, o que ele pede; de uma linha, "arquivo " e o caminho
    FilesDesk desk;
    std::function<void(const std::string& file)> open;      // um clique num arquivo, ou Enter nele
    std::function<void(const std::string& id)> does;        // um botão: criar, nome, lixeira, projeto, guardar, texto
    std::string message;
    bool refused = false;
    void say(const std::string& what, bool bad = false) { message = what, refused = bad; }

    void update(float seconds);                             // olha o disco uma vez por segundo
    void paint(Brush&, Rect body);
    const std::vector<Spot>& spots() const { return shown; }
    void tap(float x, float y);
    void press(Key);
    void scroll(int lines);                                 // positivo desce

private:
    void use(const std::string& file), keep_in_sight();
    std::vector<Spot> shown;
    size_t first = 0, fit = 1;
    float since = 0;
};
}  // namespace atelie
