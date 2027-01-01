// SPDX-License-Identifier: MIT
// Os painéis do que roda fora da janela: o registro do jogo e os testes do projeto. Por cima de `LogDesk` e de `TestsDesk`, só onde cada coisa fica, os
// toques e o desenho com o pincel; sem placa de vídeo nem janela. Guia em docs/jogar.md.
#pragma once
#include <functional>

#include "atelie/brush.h"
#include "atelie/dock.h"
#include "atelie/log_desk.h"
#include "atelie/tests_desk.h"

namespace atelie {
// O que os dois têm em comum: uma fila de botões em cima, as linhas no meio e, embaixo, a linha escolhida por inteiro.
class RunPanel {
public:
    struct Spot { std::string id; Rect box; std::string text; bool lit = false; };
    enum class Key { Up, Down, PageUp, PageDown, Home, End };
    // Abre um arquivo do projeto na linha; quem junta os painéis o liga. Sem ele, o clique só diz o lugar, em `notice`.
    std::function<void(const std::string& file, int line)> open_file;
    std::string notice;
    const std::vector<Spot>& spots() const { return all; }  // o que se vê, e onde se clica

protected:
    static constexpr float Line = 24, Letter = 15, Bar = 40, Edge = 10;
    void go(const std::string& file, int line);
    float buttons(Brush&, Rect body, float x);              // desenha os de `all` que não são linhas, e devolve onde acabam
    Rect rows(Rect body) const { return {body.x, body.y + Bar, body.w, std::max(0.f, body.h - Bar - Foot)}; }
    void foot(Brush&, Rect body, const std::string& place, const std::string& text, Color ink);
    const Spot* hit(float x, float y) const;
    static constexpr float Foot = 78;
    std::vector<Spot> all;
};
// Os botões, da esquerda para a direita, enquanto couberem, sem os de nome vazio; e quantas linhas anda cada tecla, com `fit` à vista.
void line_up(Brush&, std::vector<RunPanel::Spot>& all, Rect body, float x, float letter, std::initializer_list<RunPanel::Spot> buttons);
long step_of(RunPanel::Key, size_t fit);
class LogPanel : public RunPanel {
public:
    LogDesk desk;
    void place(Brush&, Rect body);                          // a cada quadro, antes dos toques
    void paint(Brush&, Rect body);
    bool tap(float x, float y);
    void write(const std::vector<char32_t>& letters);       // vai para a procura
    void press(Key);
    void cancel() { desk.search(""); }

private:
    size_t fit = 1;
};
class TestsPanel : public RunPanel {
public:
    TestsDesk desk;
    void place(Brush&, Rect body);
    void paint(Brush&, Rect body);
    bool tap(float x, float y);
    void press(Key);
    void scroll(long by);

private:
    size_t top = 0, fit = 1, chosen = size_t(-1);
};
}  // namespace atelie
