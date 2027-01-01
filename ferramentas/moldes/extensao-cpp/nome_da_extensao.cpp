// SPDX-License-Identifier: MIT
// Compile com: python3 ferramentas/extensao.py compilar PASTA-DESTA-EXTENSÃO --aceitar
// As funções de um módulo, e quando cada uma é chamada, estão em docs/projeto.md, "Ligar um módulo".
#include <atelie/native.h>

using namespace atelie;

struct Counter : Module {
    enum { Hide = Game::FirstFree + 1000 };                 // números de ação só desta extensão
    double number = 0, seconds = 0;
    bool shown = true;

    // O que está em `oferece`, no extensao.toml. O script chama nome_da_extensao.mostrar(10)
    void offer(Game&, std::vector<ScriptFunction>& list) override {
        list.push_back({"mostrar", "Diz que número aparece.", {{"numero", "o número", Rule::Number}}, "os segundos desde que o jogo abriu", [this](const Arguments& with) {
                            number = *with.find("numero")->second.as<double>();
                            return ScriptReply{Value(seconds), ""};
                        }});
    }
    void input(Game&, GameFrame& frame) override {
        frame.actions.bind(Hide, {K_TAB});
        if (frame.actions.pressed(Hide)) shown = !shown;
    }
    void step(Game&, float passed) override { seconds += double(passed); }
    void paint(Game&, Brush& brush, const GameView&) override {
        if (shown) brush.text(std::to_string(int(number)), hex(0xFFFFFF), 40, 40, 40, Face::Body, Align::Left);
    }
};

ATELIE_EXTENSION(list) { list.push_back(std::make_unique<Counter>()); }
