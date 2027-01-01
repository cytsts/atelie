// SPDX-License-Identifier: MIT
// A janela do editor, contando na saída onde está cada painel e o que o mouse está levando, para `window.py` conferir; e, com o painel das fichas à
// frente, onde está cada coisa da tabela e o que ela mostra, para `cards.py`.
//   atelie_editor_window [--foto <arquivo.png>] [as opções do editor]     F10 guarda a foto da janela, se foi pedida, e fecha
#include <cstdio>
#include <map>

#include "atelie/editor_window.h"
#include "seen.h"

using namespace atelie;
class Watched : public EditorWindow {
public:
    std::string shot;

    void update(float dt) override {
        if ((elapsed += dt) > 200) quit();                  // se o teste morrer, o programa não fica aberto
        EditorWindow::update(dt);
        if (!has_window()) return;
        const float s = brush.scale;                        // tudo em pontos da janela, que é onde o teste põe o mouse
        char line[200];
        for (const Dock::Pane& p : dock.panes()) for (int i = 0; i < int(p.tabs.size()); i++) {
            const Rect tab = p.tab(i);
            snprintf(line, sizeof line, "%.0f %.0f %.0f %.0f aba %.0f %.0f %s", double(p.all.x * s), double(p.all.y * s), double(p.all.w * s), double(p.all.h * s),
                     double((tab.x + tab.w / 2) * s), double((tab.y + tab.h / 2) * s), i == p.active ? "frente" : "atrás");
            say("painel " + p.tabs[size_t(i)] + " ", line);
        }
        for (size_t i = 0; i < dock.dividers().size(); i++) {
            const Rect r = dock.dividers()[i].rect;
            snprintf(line, sizeof line, "%.0f %.0f %s", double((r.x + r.w / 2) * s), double((r.y + r.h / 2) * s), dock.dividers()[i].stacked ? "deitada" : "em pé");
            say("divisória " + std::to_string(i) + " ", line);
        }
        static const char* const Sides[] = {"esquerda", "direita", "cima", "baixo", "meio"};
        const Dock::Drop& to = dock.aim();
        say("leva ", dock.carried().empty() ? "-" : dock.carried());
        say("cai ", to.valid ? std::string(Sides[int(to.side)]) + " " + (to.beside.empty() ? "janela" : to.beside) : "-");
        say("mouse ", std::to_string(int(Mouse::x())) + " " + std::to_string(int(Mouse::y())));
        if (const Dock::Pane* pane = dock.pane("fichas"); pane && pane->tabs[size_t(pane->active)] == "fichas") {
            const auto middle = [&](Rect r) { snprintf(line, sizeof line, "%.0f %.0f", double((r.x + r.w / 2) * s), double((r.y + r.h / 2) * s)); return std::string(line); };
            for (const CardTable::Type& t : cards.types()) say("tipo " + t.id + " ", middle(t.rect) + (t.chosen ? " escolhido " : " - ") + std::to_string(t.count));
            say("nova ", middle(cards.add()));
            say("linhas ", std::to_string(cards.first()) + " " + std::to_string(cards.rows().size()) + " " + std::to_string(cards.total()));
            for (const CardTable::Row& r : cards.rows()) say("apaga " + std::to_string(r.row - cards.first()) + " ", middle(r.remove) + " " + r.card);
            for (const CardTable::Cell& c : cards.cells()) say("celula " + std::to_string(c.row - cards.first()) + " " + (c.field.empty() ? "ficha" : c.field) + " ", middle(c.rect) + (c.open ? " aberta " : " fechada ") + c.text);
            say("escreve ", cards.editing() ? cards.typing() : "-");
            say("recado ", (cards.refused ? "recusa " : "") + cards.message);
            say("desenhou ", std::to_string(brush.quads.size()));
        }
        if (!ready && elapsed > .3f) ready = true, puts("PRONTO");
        if (keyboard.pressed(K_F10) && !leaving) {
            if (!shot.empty()) photograph_window(shot);
            leaving = 3;                                    // a foto é do próximo quadro
        }
        if (leaving && !--leaving) puts("sai"), quit();
        seen.end_of_frame();
    }

private:
    void say(const std::string& what, const std::string& now) { if (std::string& before = said[what]; before != now || !told.count(what)) before = now, told[what] = true, printf("%s%s\n", what.c_str(), now.c_str()); }
    std::map<std::string, std::string> said;
    std::map<std::string, bool> told;
    Seen seen;
    float elapsed = 0;
    int leaving = 0;
    bool ready = false;
};

int main(int argc, char** argv) {
    static Watched window;
    std::vector<char*> rest;
    for (int i = 0; i < argc; i++) {
        if (std::string(argv[i]) == "--foto" && i + 1 < argc) window.shot = std::filesystem::absolute(argv[++i]).string();
        else rest.push_back(argv[i]);
    }
    return run_editor(int(rest.size()), rest.data(), window);
}
