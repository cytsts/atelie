// SPDX-License-Identifier: MIT
// Uma pergunta por cima da janela do editor: um texto, às vezes um campo de escrever, e os botões. Enquanto ela está aberta, nada mais recebe clique nem
// tecla. Enter é o primeiro botão, e Esc o último, que é sempre o de desistir. Não conhece janela nem placa de vídeo.
//     ask.show({"Falta gravar a cena.", {{"gravar", "Gravar", salva}, {"ficar", "Ficar", {}}}});
#pragma once
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "atelie/brush.h"
#include "atelie/dock.h"

namespace atelie {
class Ask {
public:
    struct Button { std::string id, text; std::function<void()> act; };
    struct Question {
        std::string text;
        std::vector<Button> buttons;
        std::function<std::string(const std::string&)> given = {};  // há um campo, e o primeiro botão o entrega: por que não serve, ou nada
        std::string field = {};                             // o que já vem escrito nele
        std::string why = {};                               // por que o que se escreveu não serviu
    };
    void show(Question q) { now = std::move(q), spots.clear(), marked = false; }
    void drop() { now.reset(), spots.clear(); }
    bool open() const { return now.has_value(); }
    const Question& question() const { return *now; }
    const std::vector<Rect>& boxes() const { return spots; }  // de cada botão, como se viu no último quadro

    void write(const std::vector<char32_t>& typed);         // 8 apaga a última letra
    void paste(const std::string& text);
    void mark_all() { marked = open(); }                    // Ctrl+A: o que se escrever toma o lugar de tudo
    void press(size_t button);                              // por dentro, a pergunta já fechou: o que o botão faz pode abrir outra
    void enter() { press(0); }
    void escape() { if (now) press(now->buttons.size() - 1); }
    void tap(float x, float y);
    void paint(Brush&, Rect window);

private:
    std::optional<Question> now;
    std::vector<Rect> spots;
    bool marked = false;
};
std::vector<std::string> wrap_text(Brush&, const std::string& text, float height, float width);
}  // namespace atelie
