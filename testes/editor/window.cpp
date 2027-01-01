// SPDX-License-Identifier: MIT
// A janela do editor, contando na saída onde está cada painel, o que o mouse está levando e, da cena, onde cada peça e cada alça aparecem, qual é a
// escolhida e em que lugar ela está, o que o painel das peças oferece e lista, e quantos passos há para desfazer, para `window.py`, `assemble.py` e
// `undo.py` conferirem; do mapa de azulejos, onde ele aparece, o que está escolhido e onde clicar, para `paint.py`; e, com o painel das fichas à
// frente, onde está cada coisa da tabela e o que ela mostra, para `cards.py`. `teclado` diz qual mesa recebe as teclas.
//   atelie_editor_window [--foto <arquivo.png>] [--limite <segundos>] [as opções do editor]     F10 guarda a foto da janela, se foi pedida, e fecha
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>

#include "atelie/editor_window.h"
#include "seen.h"

using namespace atelie;
class Watched : public EditorWindow {
public:
    std::string shot;
    float limit = 200;                                      // segundos; o teste comprido pede mais com --limite

    void update(float dt) override {
        if ((elapsed += dt) > limit) quit();                // se o teste morrer, o programa não fica aberto
        EditorWindow::update(dt);
        fields = number_fields(front_body("propriedades")), list = piece_list(front_body("pecas"));  // o que se conta é o que o próximo quadro vai achar no clique
        const float s = brush.scale;                        // tudo em pontos da janela, que é onde o teste põe o mouse
        say("teclado ", focus.owner(dock));
        map.place(front_body("mapa"), s), tell_map(s);
        tell_scene(s);                                      // também sem janela: o roteiro escrito se confere pelas mesmas linhas
        if (!has_window()) return;
        char line[200];
        tell_files(s);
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
            for (const CardTable::Type& t : cards->types()) say("tipo " + t.id + " ", middle(t.rect) + (t.chosen ? " escolhido " : " - ") + std::to_string(t.count));
            say("nova ", middle(cards->add()));
            say("linhas ", std::to_string(cards->first()) + " " + std::to_string(cards->rows().size()) + " " + std::to_string(cards->total()));
            for (const CardTable::Row& r : cards->rows()) say("apaga " + std::to_string(r.row - cards->first()) + " ", middle(r.remove) + " " + r.card);
            for (const CardTable::Cell& c : cards->cells()) say("celula " + std::to_string(c.row - cards->first()) + " " + (c.field.empty() ? "ficha" : c.field) + " ", middle(c.rect) + (c.open ? " aberta " : " fechada ") + c.text);
            say("digita ", cards->editing() ? cards->typing() : "-");
            say("recado ", (cards->refused ? "recusa " : "") + cards->message);
            say("falta gravar ", cards->unsaved().empty() ? "-" : cards->unsaved());
            say("desenhou ", std::to_string(brush.quads.size()));
        }
        if (in_front("eventos") && events) {                // cada coisa que se vê no painel dos eventos, com o meio dela, para `events.py`
            std::string all;
            for (const EventPanel::Spot& o : events->spots()) {
                snprintf(line, sizeof line, " %.0f %.0f", double((o.box.x + o.box.w / 2) * s), double((o.box.y + o.box.h / 2) * s));
                all += o.id + line + (o.lit ? " * " : " - ") + o.text + "\t";
            }
            std::replace(all.begin(), all.end(), '\n', ' ');
            say("eventos ", all), say("evento aberto ", events->event() + "/" + events->page() + " " + std::to_string(events->at())), say("recado dos eventos ", (events->refused ? "recusa " : "") + events->message);
        }
        for (const auto& [name, panel] : {std::pair<const char*, const RunPanel*>{"registro", &log}, {"testes", &tests}, {"depurar", &debug}, {"exportar", &package}}) if (in_front(name)) {  // para `run.py` e `debug.py`
            std::string all;
            for (const RunPanel::Spot& o : panel->spots()) {
                snprintf(line, sizeof line, " %.0f %.0f", double((o.box.x + o.box.w / 2) * s), double((o.box.y + o.box.h / 2) * s));
                all += o.id + line + (o.lit ? " * " : " - ") + o.text + "\t";
            }
            say(std::string(name) + " ", all), say(std::string(name) + " abre ", panel->notice);
        }
        std::string states;
        for (const TestsDesk::Test& t : tests.desk.tests) states += std::string(1, "-rcX"[t.state]) + t.name + " ";
        say("provas ", states + (tests.desk.busy() ? "rodando" : "parado")), say("fora ", outside ? "jogando" : "-"), say("registro tem ", std::to_string(log.desk.total()));
        say("depurador ", std::string(debug.desk.state() == DebugDesk::Paused ? "parado " : debug.desk.state() == DebugDesk::Running ? "rodando " : "fora ") + (debug.desk.calls.empty() ? "-" : debug.desk.calls[0].file + ":" + std::to_string(debug.desk.calls[0].line)) + " " + debug.desk.message);
        say("pacote ", (package.desk.busy() ? "fazendo " : package.desk.refused ? "recusa " : "") + package.desk.message);
        if (!ready && elapsed > .3f) ready = true, puts("PRONTO");
        if (keyboard.pressed(K_F10) && !leaving) {
            if (!shot.empty()) photograph_window(shot);
            leaving = 3;                                    // a foto é do próximo quadro
        }
        if (leaving && !--leaving) puts("sai"), quit();
        seen.end_of_frame();
    }

private:
    // Os arquivos: cada botão e cada linha, com o meio dela, o aviso e a pergunta, para `files.py`.
    void tell_files(float s) {
        char line[40];
        const auto middle = [&](Rect r) { snprintf(line, sizeof line, "%.0f %.0f", double((r.x + r.w / 2) * s), double((r.y + r.h / 2) * s)); return std::string(line); };
        std::string all;
        if (in_front("arquivos")) for (const auto& o : files.spots()) say("lugar de " + o.id + " ", middle(o.box)), all += o.id.starts_with("arquivo ") ? o.id.substr(8) + "\t" : "";
        say("arquivos ", all), say("recado dos arquivos ", (files.refused ? "recusa " : "") + files.message), say("cena aberta ", scene_path.string());
        std::string asks = "-";
        if (ask.open()) {
            asks = ask.question().text + " [" + ask.question().field + "] " + ask.question().why;
            for (size_t i = 0; i < ask.boxes().size(); i++) say("resposta " + ask.question().buttons[i].id + " ", middle(ask.boxes()[i]));
            if (ask.boxes().empty()) return;               // os botões ainda não têm lugar: só no próximo quadro
        }
        say("pergunta ", asks);
    }
    // O mapa de azulejos: onde fica o canto do lugar 0 0 e quantos pontos da janela mede um azulejo, o que se escolheu, e o meio de cada botão.
    void tell_map(float s) {
        if (!map.desk) return;
        const MapDesk& d = *map.desk;
        const Vec2 corner = d.camera.to_screen({0, 0}, d.sight(), d.width, d.height);
        const Rect c = map.canvas_pixels();
        char line[200];
        snprintf(line, sizeof line, "%.0f %.0f %.2f", double(c.x + corner.x), double(c.y + corner.y), double(d.camera.zoom * float(d.map().tiles.width)));
        say("mapa canto ", line);
        static const char* const Tools[] = {"pincel", "apagar", "balde", "grade"};
        say("mapa escolha ", (d.layer().empty() ? "-" : d.layer()) + " " + Tools[int(d.tool)] + " " + (d.ink.terrain.empty() ? std::to_string(d.ink.tile) : d.ink.terrain) + (d.grid() ? " com grade" : " sem grade"));
        say("mapa passos ", std::to_string(d.undoable()) + " " + std::to_string(d.redoable()));
        say("mapa aviso ", d.notice.empty() ? "-" : d.notice);
        const auto middle = [&](Rect r) { snprintf(line, sizeof line, "%.0f %.0f", double((r.x + r.w / 2) * s), double((r.y + r.h / 2) * s)); return std::string(line); };
        const MapDesk::Tray& t = map.tray();
        for (size_t i = 0; i < 4; i++) say(std::string("mapa botão ") + Tools[i] + " ", middle(t.tools[i]));
        std::string all;
        for (const auto& r : t.layers) all += r.id + (d.map().layers.at(r.id).visible ? " " : "(escondida) "), say("mapa linha " + r.id + " ", middle({r.box.x, r.box.y, r.box.w / 2, r.box.h})), say("mapa olho " + r.id + " ", middle(r.eye));
        say("mapa camadas ", all), say("mapa botão nova ", middle(t.add));
        static const char* const Pages[] = {"azulejos", "regras", "regioes", "mapas"};
        for (size_t i = 0; i < 4; i++) say(std::string("mapa botão ") + Pages[i] + " ", middle(t.pages[i]));
        std::string changed;
        for (const auto& r : t.files) if (map.changed(r.id)) changed += " " + r.id;
        say("mapa mudados", changed.empty() ? " -" : changed), say("mapa defeito ", d.trouble());  // antes da página: quem espera por ela já tem isto
        say("mapa página ", std::string(Pages[int(d.page())]) + " " + map.path.filename().string());
        say("mapa longe ", map.only_middle() ? "só o meio" : "inteiro");
        say("mapa campo ", d.writing.empty() ? "-" : d.writing + " [" + d.written + "]");
        for (const auto* rows : {&t.buttons, &t.fields, &t.zones, &t.doors, &t.files}) for (const auto& r : *rows) say("mapa item " + r.id + " ", middle(r.box));
        for (const auto& r : t.buttons) say("mapa diz " + r.id + " ", d.caption(r.id));
        for (const auto& r : t.lands) say("mapa terreno " + r.id + " ", middle(r.box));
        for (const auto& r : t.tiles) say("mapa azulejo " + std::to_string(r.tile) + " ", middle(r.box));
    }
    // A cena: tudo o que é lugar na janela vem em pontos dela; o que é lugar na cena, em metros, com todos os algarismos.
    void tell_scene(float s) {
        const Arrange& a = *arrange;
        const Rect view = front_body("vista");
        char line[200];
        const auto on_screen = [&](Vec3 p) { const auto q = a.sight.project(p, view); snprintf(line, sizeof line, "%.0f %.0f", double(q ? q->x * s : -1), double(q ? q->y * s : -1)); return std::string(line); };
        say("escolhida ", a.chosen.empty() ? "-" : a.chosen);
        for (const Target& t : a.targets()) {
            say("peça " + t.id + " ", on_screen(t.place.apply((t.low + t.high) * .5f)) + (t.mesh ? " malha" : " caixa"));
            const Vec3 at = t.place.at;
            snprintf(line, sizeof line, "%.9g %.9g %.9g", double(at.x), double(at.y), double(at.z));
            say("lugar " + t.id + " ", line);
        }
        if (!a.chosen.empty()) {
            const auto turn = a.numbers("giro");
            snprintf(line, sizeof line, "%.9g %.9g %.9g", turn[0], turn[1], turn[2]);
            say("giro ", line);
        }
        static const char* const Names[] = {"mover-x", "mover-y", "mover-z", "girar-x", "girar-y", "girar-z"};
        if (const auto h = a.handles(view)) for (int k = 0; k < 3; k++) {
            say(std::string("alça ") + Names[k] + " ", on_screen(h->origin + h->move[k] * (h->reach * .6f)) + " ponta " + on_screen(h->tip(k)));
            say(std::string("alça ") + Names[3 + k] + " ", on_screen(h->arc(k, a.sight.eye())[6]) + " fim " + on_screen(h->arc(k, a.sight.eye())[10]));
            if (!k) snprintf(line, sizeof line, "%.2f", double(a.sight.per_metre(h->origin, view) * s)), say("metro ", line);  // quantos pontos da janela vale um metro, ali
        }
        if (flat.desk) tell_flat();
        // O jogo: se anda, onde está cada peça da cópia, onde fica cada botão e por que parou.
        say("jogando ", play ? "sim" : "não");
        if (play) for (const Target& t : stage) {
            snprintf(line, sizeof line, "%.4f %.4f %.4f", double(t.place.at.x), double(t.place.at.y), double(t.place.at.z));
            say("jogo " + t.id + " ", line);
        }
        if (play && !play->said().empty()) say("diz ", play->said().back());
        say("parou ", broken.empty() ? "-" : broken);
        const PlayButtons go = play_buttons(play_corner());
        for (const auto& [r, name] : {std::pair<Rect, const char*>{go.play, "botão jogar "}, {go.here, "botão daqui "}}) snprintf(line, sizeof line, "%.0f %.0f", double((r.x + r.w / 2) * s), double((r.y + r.h / 2) * s)), say(name, r.w > 0 ? line : "-");
        say("gruda ", a.joined() ? a.owner(a.joined()->other.piece) + " " + a.joined()->other.name : "-");
        for (size_t i = 0; i < fields.size(); i++) {
            snprintf(line, sizeof line, "%.0f %.0f", double((fields[i].box.x + fields[i].box.w / 2) * s), double((fields[i].box.y + fields[i].box.h / 2) * s));
            say(std::string("campo ") + fields[i].part + " " + std::to_string(fields[i].axis) + " ", line);
        }
        say("escreve ", editing < 0 ? "-" : std::string(fields[size_t(editing)].part) + " " + std::to_string(fields[size_t(editing)].axis) + " [" + typing + "]");
        // O painel das peças: onde clicar para criar cada coisa, os dois botões, e a lista, com o lugar de cada linha.
        const auto middle = [&](Rect r) { snprintf(line, sizeof line, "%.0f %.0f", double((r.x + r.w / 2) * s), double((r.y + r.h / 2) * s)); return std::string(line); };
        for (size_t i = 0; i < list.offers.size(); i++) say("oferta " + a.offers()[i].label + " ", middle(list.offers[i]));
        if (list.copy.w > 0) say("botão duplicar ", middle(list.copy)), say("botão apagar ", middle(list.erase));
        std::string tree;
        for (const PieceList::Line& row : list.lines) tree += std::string(size_t(row.depth), '>') + row.id + " ", say("linha " + row.id + " ", middle(row.box));
        say("lista ", tree + "de " + std::to_string(list.total));
        say("pondo ", placing < 0 ? "-" : a.offers()[size_t(placing)].label);
        say("passos ", std::to_string(a.undoable()) + " " + std::to_string(a.redoable()));
        snprintf(line, sizeof line, "%.2f %.2f %.3f alvo %.3f %.3f %.3f", double(a.sight.yaw), double(a.sight.pitch), double(a.sight.distance), double(a.sight.target.x), double(a.sight.target.y), double(a.sight.target.z));
        say("câmera ", line);
        say("aviso ", notice.empty() ? "-" : notice);
        say("mudanças ", std::to_string(a.changes));
    }
    // A cena 2D: o quanto se aproxima, o retângulo da câmera do jogo, o meio de cada peça que se vê, de cada marca e do botão de girar.
    void tell_flat() {
        const FlatDesk& d = *flat.desk;
        const Rect c = flat.canvas_pixels();
        char line[200];
        const auto at = [&](Vec2 p) { snprintf(line, sizeof line, "%.0f %.0f", double(c.x + p.x), double(c.y + p.y)); return std::string(line); };
        snprintf(line, sizeof line, "%.5f", double(d.stage.camera.zoom));
        say("plana zoom ", line);
        const auto frame = d.game_frame();
        const std::string low = at(frame[0]);
        say("plana quadro ", low + " " + at(frame[1]));
        for (const auto& [id, p] : arrange->shown().pieces) if (const auto all = d.outlines(id); !all.empty()) say("plana peça " + id + " ", at({(all[0][0].x + all[0][2].x) / 2, (all[0][0].y + all[0][2].y) / 2}));
        for (const FlatDesk::Mark& m : d.marks()) say("plana marca " + m.id + " ", at({m.box.x + m.box.w / 2, m.box.y + m.box.h / 2}));
        const auto k = d.knob();
        say("plana girar ", k ? at(*k) : "-"), say("plana lugar ", at(d.pivot()));
        say("plana defeitos ", d.stage.troubles.empty() ? "-" : d.stage.troubles[0]);
    }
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
    window.mute = true;                                     // o jogo que um teste abre não faz som
    std::vector<char*> rest;
    for (int i = 0; i < argc; i++) {
        if (std::string(argv[i]) == "--foto" && i + 1 < argc) window.shot = std::filesystem::absolute(argv[++i]).string();
        else if (std::string(argv[i]) == "--limite" && i + 1 < argc) window.limit = float(atof(argv[++i]));
        else rest.push_back(argv[i]);
    }
    return run_editor(int(rest.size()), rest.data(), window);
}
