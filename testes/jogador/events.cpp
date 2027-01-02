// SPDX-License-Identifier: MIT
// Os eventos sem código dentro do jogador, com os módulos de verdade, sem placa nem janela e com o som na memória: a conversa pelo teclado, pelo dedo, pelo mouse e pelo
// controle, a loja, as rotas, os gatilhos, a partida, a batalha, e a vila do exemplo jogada do começo ao fim nos dois idiomas.
//   atelie_game_events_test PASTA LETRA.ttf VILA PERCURSOS RPG [--gravar]
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "atelie/game_events.h"
#include "atelie/game_maps.h"
#include "atelie/game_trial.h"
#include "atelie/image.h"
#include "atelie/sound.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool right, const std::string& what) { done++; if (!right) errors++, printf("ERRO: %s\n", what.c_str()); }
static std::string all(const std::vector<std::string>& list) { std::string s; for (const auto& one : list) s += one + "\n"; return s; }
static bool has(const std::string& text, std::string_view part) { return text.find(part) != text.npos; }
static std::string slurp(const fs::path& p) { const auto b = load_file(p.string()); return {b.begin(), b.end()}; }
static void write(const fs::path& p, const std::string& text) { fs::create_directories(p.parent_path()); check(save_file(p.string(), text.data(), text.size()), "gravar " + p.string()); }
static fs::path root;
static Brush brush;

struct Person {
    Sound sound{Output::Memory};
    GameScreens* screens = nullptr;
    GameEvents* events = nullptr;
    GameMaps* maps = nullptr;
    std::unique_ptr<Game> g;
    std::optional<GameTrial> trial;                         // a tela de provas, ligada como o programa a liga
    Actions actions;
    std::vector<InputEnum> keys;
    std::vector<Finger> fingers;
    std::vector<Moment::Stick> sticks;
    std::vector<std::string> said;
    std::string tape = MomentsHeader;
    Moment last;
    int frames = 0;                                         // e quantos momentos tem
    std::map<std::string, int> marks;                       // em que momento se vê o que vai para a foto
    bool typed = true;                                      // letra a letra
    explicit Person(const fs::path& folder, bool letters = true) : typed(letters) {
        auto list = modules(sound);
        for (auto& m : list) { if (auto* s = dynamic_cast<GameScreens*>(m.get())) screens = s; if (auto* e = dynamic_cast<GameEvents*>(m.get())) events = e; if (auto* e = dynamic_cast<GameMaps*>(m.get())) maps = e; }
        g = std::make_unique<Game>(std::move(list)), g->says = [this](const std::string& s) { said.push_back(s); }, g->seed = 7;  // a mesma sorte toda vez
        std::string why;
        check(g->open(folder.string(), why), "o jogo abre: " + why);
        g->bind(actions);
        if (!typed) g->settings.set(Conversation::Letters, false);
    }
    void play(const Moment& m) {
        const GameView v{m.width, m.height, {}, m.mm, &brush};
        if (trial && trial->open()) return actions.read(m), trial->update(actions, v, m.seconds);
        tape += write_moment(m, last), last = m, frames++, actions.read(m);
        GameFrame f{actions, v, m.seconds, actions.cursor};
        g->update(f);
        if (trial) trial->watch(actions);
    }
    void frame(int times = 1) {
        for (int i = 0; i < times; i++) {
            Moment m;
            m.seconds = Game::Step, m.width = 1280, m.height = 720, m.held = keys, m.fingers = fingers, m.sticks = sticks, play(m);
        }
    }
    void tap(InputEnum k) { keys = {k}, frame(), keys = {}, frame(); }
    void push(InputEnum axis, float v) { sticks = {{axis, v}}, frame(2), sticks.clear(), frame(2); }
    void touch(Vec2 p) { fingers = {{1, p.x, p.y}}, frame(2), fingers = {}, frame(2); }
    std::string written(const char* screen, const char* id) { const auto v = screens->screens.find(screen)->read(id, "texto"); return v && v->as<std::string>() ? screens->screens.say(*v->as<std::string>()) : ""; }
    std::string flat() { std::string s = written("conversa", "texto"); for (char& c : s) if (c == '\n') c = ' '; while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }
    bool talks() { return screens->screens.is_open("conversa"); }
    Vec2 row(const char* screen, const char* list, int n) {
        for (const auto& s : screens->screens.shown()) if (s.name == screen) if (const auto* p = s.find(list)) { const float k = screens->screens.space.scale; return {(p->view.x + 20) * k, (p->view.y + p->row * (float(n) - .5f)) * k}; }
        check(false, std::string("não aparece ") + list);
        return {};
    }
    Vec2 middle(const char* screen, const char* id) {
        for (const auto& s : screens->screens.shown()) if (s.name == screen) if (const auto* p = s.find(id)) { const float k = screens->screens.space.scale; return {(p->seen.x + p->seen.w / 2) * k, (p->seen.y + p->seen.h / 2) * k}; }
        check(false, std::string("não aparece ") + id);
        return {};
    }
    Vec2 at(const char* piece = "heroi") { const Vec3 p = g->scene().place(piece).at; return {p.x, p.y}; }
    bool seen(const char* piece) { const auto i = g->scene().pieces.find(piece); return i != g->scene().pieces.end() && i->second.yes("imagem.visivel", true); }
    bool gone(const char* piece) { return g->scene().pieces.contains(piece) && !seen(piece); }
    GameState& state() { return events->story.state; }
    // Quem joga vai até lá, um lado de cada vez, e para se não sai do lugar.
    void walk(float x, float y) {
        for (const bool across : {true, false}) {
            for (int i = 0, still = 0; i < 900 && still < 5; i++) {
                const Vec2 now = at();
                const float left = across ? x - now.x : y - now.y;
                if (std::fabs(left) < 2 || events->story.busy()) break;
                keys = {across ? left < 0 ? K_LEFTARROW : K_RIGHTARROW : left < 0 ? K_UPARROW : K_DOWNARROW}, frame();
                const Vec2 then = at();
                still = now.x == then.x && now.y == then.y ? still + 1 : 0;
            }
            keys = {}, frame();
        }
    }
    // Lê até a conversa acabar, ou pedir uma escolha.
    std::vector<std::string> read() {
        std::vector<std::string> pages;
        for (int i = 0; i < 100 && talks(); i++) {
            const auto v = screens->screens.find("conversa")->read("opcoes", "visivel");
            if (v == Value(true)) { frame(60); if (pages.empty() || pages.back() != flat()) pages.push_back(flat()); return pages; }
            tap(K_ENTER);                                   // completa a página
            if (!talks()) break;
            if (screens->screens.find("conversa")->read("opcoes", "visivel") == Value(true)) continue;
            if (pages.empty() || pages.back() != flat()) pages.push_back(flat());
            tap(K_ENTER), frame(3);
        }
        return pages;
    }
};
static void clean() { fs::remove_all(root / "pessoa"); }

// ---- a vila ----
static std::string plays(Person& p, bool english) {
    const auto say = [&](const char* key) { return p.g->languages.text(key); };
    p.frame(60);
    check(p.talks() && !p.events->story.state.on("nada"), "a chegada começa sozinha");
    const Vec2 first = p.at();
    p.keys = {K_RIGHTARROW}, p.frame(20), p.keys = {}, p.frame();
    check(p.at().x == first.x, "e prende quem joga");
    p.read(), check(!p.talks(), "a fala acaba");

    // a porta trancada e a loja sem dinheiro para a chave
    p.walk(400, 400), p.walk(896, 330), p.walk(896, 200), p.tap(K_E);
    check(p.talks() && p.written("conversa", "texto").size() < 60, "a porta fala");
    auto pages = p.read();
    check(pages.size() == 1 && pages[0] == say("porta.trancada"), "está trancada: " + all(pages));
    p.walk(896, 340), p.walk(640, 340), p.walk(640, 200), p.tap(K_E), pages = p.read(), p.frame(5);
    check(p.screens->screens.is_open("loja"), "seu Nilo fala e abre a loja: " + all(pages));
    check(has(p.written("loja", "dinheiro"), "20"), "a loja diz o dinheiro: " + p.written("loja", "dinheiro"));
    p.marks["loja"] = p.frames;
    const long long before = p.state().money;
    p.touch(p.row("loja", "compra", 1)), check(p.state().money == before && has(p.written("loja", "sobre"), english ? "Choose again" : "Escolha de novo"), "a primeira vez só mostra o que é: " + p.written("loja", "sobre"));
    p.touch(p.row("loja", "compra", 1)), check(p.state().money == before - 12 && p.events->story.count("caldo") == 2, "a segunda compra");
    p.touch(p.row("loja", "compra", 2)), p.touch(p.row("loja", "compra", 2)), check(p.written("loja", "sobre") == say("loja.caro") && !p.events->story.count("chave-da-adega"), "a chave é cara: " + p.written("loja", "sobre"));
    p.touch(p.middle("loja", "sair")), p.frame(3), p.read(), p.frame(5), check(!p.talks() && !p.screens->screens.is_open("loja") && !p.events->story.busy(), "e se despede");

    // a missão
    p.walk(640, 400), p.walk(288, 400), p.walk(288, 300), p.tap(K_E), pages = p.read();
    check(p.talks() && p.at().y - p.at("rosa").y > 44, "quem joga fala com ela sem ficar por cima: " + std::to_string(p.at().y - p.at("rosa").y));
    p.marks["conversa"] = p.frames;
    check(pages.size() >= 2, "a fala comprida vem em páginas: " + std::to_string(pages.size()));
    std::string joined;
    for (size_t i = 0; i < pages.size(); i++) joined += (i ? " " : "") + pages[i];
    check(joined == say("rosa.pede"), "nenhuma letra se perde entre elas:\n" + all(pages));
    p.touch(p.row("conversa", "opcoes", 1)), p.frame(3), p.read(), check(p.state().on("limoes-pedidos"), "aceita a missão");
    p.walk(224, 400), p.walk(224, 500), p.tap(K_E), p.read();
    check(p.events->story.count("limao") == 1, "um limão");
    p.walk(224, 480), p.walk(352, 480), p.walk(352, 570), p.tap(K_E), p.read(), p.walk(352, 420), p.walk(736, 420), p.walk(736, 560), p.tap(K_E), p.read();
    check(p.events->story.count("limao") == 3 && p.state().number("colhidos") == 3, "três limões");
    check(p.gone("limao-1"), "o colhido some");
    p.walk(736, 420), p.walk(288, 420), p.walk(288, 360), p.tap(K_E), p.read(), p.frame(5);
    check(p.state().on("limoes-entregues") && !p.events->story.count("limao") && p.state().money == 38, "entrega, e recebe: " + std::to_string(p.state().money));

    // a chave, a porta, a adega
    p.walk(288, 400), p.walk(640, 400), p.walk(640, 200), p.tap(K_E), p.read(), p.frame(5), p.touch(p.row("loja", "compra", 2)), p.touch(p.row("loja", "compra", 2));
    check(p.state().money == 23 && p.events->story.count("chave-da-adega"), "agora dá para a chave");
    p.tap(K_ESCAPE), p.frame(3), p.read(), p.frame(5), check(!p.screens->screens.is_open("loja"), "voltar sai da loja");
    p.walk(640, 340), p.walk(896, 340), p.walk(896, 200), p.tap(K_E), p.read(), p.frame(5);
    check(p.state().on("adega-aberta"), "a porta abre");
    p.walk(896, 200), p.frame(60);
    check(p.g->playing() == "cenas/adega.cena.toml" && std::fabs(p.at().x - 352) < 1, "entrar na adega: " + p.g->playing());
    p.walk(352, 200), p.tap(K_E), p.read(), p.frame(5), check(p.events->story.count("caldo") == 4, "o baú de lá: " + std::to_string(p.events->story.count("caldo")));
    p.tap(K_E), p.frame(5), check(!p.talks() && p.g->editor().piece("bau-3") && p.g->editor().piece("bau-3")->find("imagem.pedaco")->write() == "[48, 0, 48, 48]", "aberto, não dá mais nada, e a figura mudou");
    p.walk(352, 460), p.frame(60);
    check(p.g->playing() == "cenas/vila.cena.toml" && p.gone("limao-2"), "de volta, o que se colheu continua colhido: " + p.g->playing());
    p.walk(896, 400), p.walk(160, 400), p.walk(160, 260), p.tap(K_E), p.read(), p.frame(5);
    check(p.g->troubles.empty(), "nada reclamou: " + all(p.g->troubles));
    std::string why;
    return p.state().write(why) + "\n" + p.g->playing() + "\n";
}
static void village(const fs::path& folder, const fs::path& tapes, bool record) {
    std::string ends[2], marks;
    for (const bool english : {false, true}) {
        setenv("LC_ALL", english ? "en_US.UTF-8" : "pt_BR.UTF-8", 1), clean();
        const fs::path tape = tapes / (english ? "vila-en.momentos" : "vila-pt.momentos");
        {
            Person p(folder);
            ends[english] = plays(p, english);
            if (record) write(tape, p.tape);
            for (const auto& [what, n] : p.marks) marks += what + (english ? "-en " : "-pt ") + std::to_string(n) + "\n";
        }
        clean();                                            // o mesmo percurso, gravado, tem de terminar igual
        Person again(folder);
        std::vector<Moment> moments;
        std::string why;
        check(read_moments(slurp(tape), moments, why) && moments.size() > 1000, "o percurso gravado se lê: " + why);
        for (const Moment& m : moments) again.play(m);
        check(again.state().write(why) + "\n" + again.g->playing() + "\n" == ends[english], tape.filename().string() + " não termina igual:\n" + again.state().write(why) + "\n" + ends[english]);
        check(again.g->troubles.empty(), all(again.g->troubles));

        // a partida guardada na placa, num jogo aberto de novo
        const Vec2 there = again.at();
        Person third(folder);
        check(!third.state().on("limoes-entregues"), "jogo novo começa do começo");
        bool found = false;
        third.frame(), why = third.events->resume_from(1, found), third.frame(5);
        check(found && why.empty() && third.state().on("limoes-entregues") && third.state().money == 23 && std::hypot(third.at().x - there.x, third.at().y - there.y) < 1, "a partida volta com o estado e o lugar: " + why);
        check(third.gone("limao-1") && !third.talks(), "e a cena já vem como estava");
        third.g->editor().run("mudar", {{"peca", "rosa"}, {"campo", "evento.alcance"}, {"valor", .2}}), third.walk(160, 400), third.walk(288, 400), third.walk(288, 300), third.tap(K_E);
        check(third.talks(), "encostado de baixo, até quem alcança pouco conversa");
    }
    if (record) write(tapes / "marcas.txt", marks);
    check(ends[0] == ends[1], "o idioma não muda a história:\n" + ends[0] + ends[1]);
}

// ---- um jogo de quadrados ----
static std::string event(const std::string& commands, const std::string& more = "") { return "[evento]\nformato = 1\n\n[pagina.uma]\n" + more + "faz = '''\n" + commands + "\n'''\n"; }
static fs::path field(const std::map<std::string, std::string>& files) {
    const fs::path game = root / "jogo";
    fs::remove_all(game), clean();
    write(game / "projeto.toml", "[projeto]\nformato = 1\nnome = \"Quadrados\"\ncena = \"a.cena.toml\"\npontos_por_metro = 20\n");
    write(game / "eventos/estado.toml", "[estado]\nformato = 1\npasso = 4\nbatalha = \"luta.lua\"\n\n[chaves]\na = \"\"\nb = \"\"\nc = \"\"\n\n[variaveis]\nn = \"\"\nm = \"\"\n");
    write(game / "fichas/grupo.tipo.toml", "[tipo]\nformato = 1\nnome = \"Grupos\"\n\n[campos.nome]\nnome = \"Nome\"\ntipo = \"texto\"\nate = 40\npadrao = \"\"\n"), write(game / "fichas/grupo.fichas.toml", "[fichas]\nformato = 1\n\n[ratos]\n");
    write(game / "luta.lua", "function batalha(nome, semente) dizer(nome .. ' ' .. math.type(semente)) end\nlocal n = 0\nfunction passo() n = n + 1 if n == 30 then local g = grupo() g.money = 77 fim_da_batalha('derrota', g) end end\n");
    for (const auto& [name, text] : files) write(game / name, text);
    return game;
}
static std::string scene(const std::string& pieces) { return "[cena]\nformato = 1\ntipo = \"2d\"\n\n[camera]\ncamera.altura = 360\nlugar.em = [0, 0]\n\n[heroi]\nevento.tamanho = [10, 10]\nlugar.em = [0, 0]\n" + pieces; }
static std::string piece(const char* id, const char* event, const char* at, const char* size = "[20, 20]") { return std::string("\n[") + id + "]\nevento.nome = \"" + event + "\"\nevento.tamanho = " + size + "\nlugar.em = " + at + "\n"; }

static void talks() {                                       // a mesma conversa, por quatro caminhos
    const fs::path game = field({{"a.cena.toml", scene(piece("p", "fala", "[0, -25]"))},
        {"eventos/fala.evento.toml", event("fala \"Um texto de umas quarenta letras, mais ou menos.\" quem=\"Alguém\"\nescolha\nopcao \"um\"\nvariavel \"n\" poe=1\nopcao \"dois\"\nvariavel \"n\" poe=2\nfim\nnumero \"quantos?\" em=\"m\" de=0 ate=5\nfala \"fim\"")}});
    struct Way { const char* name; InputEnum act, go, down; };
    for (const Way w : {Way{"teclado", K_E, K_ENTER, K_DOWNARROW}, Way{"espaço", K_ENTER, K_SPACE, K_S}, Way{"controle", GPAD_X, GPAD_A, GPAD_DOWN}}) {
        Person p(game);
        p.frame(3), p.keys = {K_UPARROW}, p.frame(4), p.keys = {}, p.frame(), p.tap(w.act), p.frame(6);
        check(p.talks() && p.flat().size() > 2 && p.flat().size() < 40 && p.written("conversa", "quem") == "Alguém", std::string(w.name) + ": a fala vem letra a letra: " + p.flat());
        const Vec2 still = p.at();
        p.tap(w.go), check(has(p.flat(), "mais ou menos."), std::string(w.name) + ": apertar completa: " + p.flat());
        p.frame(20), p.tap(w.down), p.frame(20), p.tap(w.go), p.frame(5);
        check(p.state().number("n") == 2, std::string(w.name) + ": escolhe a segunda: " + Value(p.state().number("n")).write());
        p.tap(w.down), p.frame(20), p.tap(w.go), p.frame(5);
        check(p.events->story.busy() && p.flat() != "quantos?", std::string(w.name) + ": e confirma o número: " + p.flat());
        p.frame(10), p.tap(w.go), p.frame(5);
        check(!p.talks() && !p.events->story.busy() && p.at().x == still.x && p.at().y == still.y, std::string(w.name) + ": acaba, e ninguém andou");
        check(p.g->troubles.empty(), all(p.g->troubles));
    }
    Person p(game, false);                                  // o dedo; o mouse apertado chega por aqui também
    p.frame(3);
    const Vec2 spot = p.g->camera.to_screen(p.at("p"), {}, 1280, 720);
    p.touch(spot), check(p.talks() && has(p.flat(), "mais ou menos."), "o dedo na peça começa, e sem letra a letra vem inteira: " + p.flat());
    p.frame(5), p.touch(p.row("conversa", "opcoes", 1)), check(p.state().number("n") == 1, "o dedo escolhe"), p.frame(3);
    p.touch(p.middle("conversa", "numero")), p.touch(p.middle("conversa", "certo")), check(p.state().number("m") >= 1 && p.state().number("m") <= 4, "e diz o número pelo meio da barra: " + Value(p.state().number("m")).write());
    check(p.flat() == "fim", "a última fala"), p.touch({640, 100}), p.frame(3), check(!p.talks(), "o dedo em qualquer lugar fecha");
    p.touch({1200, 60}), check(!p.talks(), "e longe da peça não começa nada");
}
static void nothing_lost() {                                // textos compridos, e textos que começam por @
    const auto many = [](const char* what, int n) { std::string s; for (int i = 1; i <= n; i++) s += (i > 1 ? " " : "") + std::string(what) + std::to_string(i); return s; };
    const auto joined = [](const std::vector<std::string>& pages) { std::string s; for (const std::string& p : pages) s += (s.empty() ? "" : " ") + p; return s; };
    const std::string question = many("pergunta", 90), option = many("resposta", 12), arrobas = many("@x", 220), phrase = "Esta frase tem um pouco mais de setenta letras, e por isso nunca enche uma linha, mais ou menos.";
    std::string speech;
    for (int i = 0; i < 9; i++) speech += (i ? " " : "") + phrase;
    Person p(field({{"a.cena.toml", scene(piece("p", "fala", "[0, -25]"))}, {"fichas/item.tipo.toml", "[tipo]\nformato = 1\nnome = \"I\"\n\n[campos.nome]\nnome = \"N\"\ntipo = \"texto\"\nate = 40\npadrao = \"\"\n\n[campos.preco]\nnome = \"P\"\ntipo = \"inteiro\"\nde = 0\nate = 9\npadrao = 0\n"}, {"fichas/item.fichas.toml", "[fichas]\nformato = 1\n\n[fita]\nnome = \"@@fita\"\n"},
        {"eventos/fala.evento.toml", event("numero \"" + question + "\" em=\"n\" de=3 ate=9\nescolha\nopcao \"" + option + "\"\nvariavel \"m\" poe=1\nopcao \"@@dois\"\nvariavel \"m\" poe=2\nfim\nfala \"@" + arrobas + "\" quem=\"@@ana\"\nfala \"" + speech + "\"\nloja [\"fita\"]")}}), false);
    const auto shows = [&](const char* id) { return p.screens->screens.find("conversa")->read(id, "visivel") == Value(true); };
    p.frame(3), p.tap(K_UPARROW), p.tap(K_E), p.frame(3);
    std::vector<std::string> pages{p.flat()};
    check(!shows("numero") && !shows("certo"), "enquanto se lê a pergunta, o número espera");
    for (int i = 0; i < 20 && !shows("certo"); i++) { p.tap(K_ENTER), p.frame(2); if (p.flat() != pages.back()) pages.push_back(p.flat()); }
    check(pages.size() > 1 && joined(pages) == question, "a pergunta comprida vem em páginas, e nenhuma letra se perde: " + std::to_string(pages.size()) + "\n" + all(pages));
    const Vec2 sure = p.middle("conversa", "certo");
    check(sure.y > 0 && sure.y < 710, "e o botão do número fica na tela: " + std::to_string(sure.y)), p.touch(sure), p.frame(3);
    check(p.state().number("n") == 3, "que se confirma");
    for (const auto& s : p.screens->screens.shown()) if (s.name == "conversa") if (const auto* list = s.find("opcoes")) {
        std::string first = list->lines.empty() ? "" : list->lines[0];
        const size_t breaks = size_t(std::count(first.begin(), first.end(), '\n'));
        for (char& c : first) if (c == '\n') c = ' ';
        check(breaks > 0 && first == option && list->lines.size() == 2 && list->lines[1] == "@dois" && list->row > p.screens->screens.theme.row * p.screens->screens.unit() + float(breaks) * list->letter && list->view.h >= list->row, "a opção comprida quebra inteira, e a que começa por @ aparece como está: " + first);
    }
    p.touch(p.row("conversa", "opcoes", 2)), p.frame(3), check(p.state().number("m") == 2, "a linha mais alta também se toca no lugar certo");
    check(p.written("conversa", "quem") == "@ana", "o nome que começa por @ não é uma chave: " + p.written("conversa", "quem"));
    pages.clear();
    for (int i = 0; i < 20 && p.flat().starts_with("@x"); i++) pages.push_back(p.flat()), p.tap(K_ENTER), p.frame(2);
    check(pages.size() > 1 && joined(pages) == arrobas, "nem a página que começa por @:\n" + all(pages));
    pages.clear();
    for (int i = 0; i < 20 && p.talks(); i++) pages.push_back(p.flat()), p.tap(K_ENTER), p.frame(2);
    check(pages.size() > 1 && joined(pages) == speech && std::all_of(pages.begin(), pages.end(), [](const std::string& s) { return s.ends_with("menos."); }), "a fala comprida parte no fim de uma frase:\n" + all(pages));
    const auto items = p.screens->screens.find("loja")->read("compra", "itens");
    check(items && items->as<Value::Texts>() && p.screens->screens.say((*items->as<Value::Texts>())[0]).starts_with("@fita"), "nem o nome do item, na loja");
    check(p.g->troubles.empty(), all(p.g->troubles));
}
static void triggers() {
    Person p(field({{"a.cena.toml", scene(piece("parede", "bate", "[60, 0]") + piece("vem", "pega", "[-200, 0]") + piece("solo", "anda", "[0, 300]") + piece("chao", "chao", "[0, 60]"))},
        {"eventos/bate.evento.toml", event("variavel \"n\" soma=1", "gatilho = \"encostar\"\n")}, {"eventos/pega.evento.toml", event("variavel \"m\" soma=1", "gatilho = \"encostado\"\nchave = \"a\"\n")},
        {"eventos/chao.evento.toml", event("ligar \"b\"", "gatilho = \"encostar\"\npassa = true\n")},
        {"eventos/anda.evento.toml", event("mover \"eu\" [\"direita 1\", \"espera 0.1\", \"esquerda 1\", \"olha cima\"] velocidade=5 espera=true\nligar \"c\"\nesperar 100", "gatilho = \"paralelo\"\n")}}));
    p.frame(3), p.keys = {K_RIGHTARROW}, p.frame(60);
    check(p.state().number("n") == 1 && std::fabs(p.at().x - 45) < 3, "encostar começa uma vez só, e a peça segura: " + Value(p.state().number("n")).write() + ", " + std::to_string(p.at().x));
    p.keys = {K_LEFTARROW}, p.frame(10), p.keys = {K_RIGHTARROW}, p.frame(20), check(p.state().number("n") == 2, "sair e voltar começa de novo");
    check(p.state().on("c") && std::fabs(p.at("solo").x) < .01f, "a rota acaba no lugar certo: " + std::to_string(p.at("solo").x));
    p.keys = {}, p.walk(0, 0), p.keys = {}, p.frame(2), p.state().turn("a", true), p.frame(2);
    p.g->editor().run("mudar", {{"peca", "vem"}, {"campo", "lugar.em"}, {"valor", Value::Numbers{-10, 0}}}), p.frame(3);
    check(p.state().number("m") == 1, "ser encostado começa com quem joga parado: " + Value(p.state().number("m")).write());
    p.g->editor().run("mudar", {{"peca", "vem"}, {"campo", "lugar.em"}, {"valor", Value::Numbers{-200, 0}}}), p.walk(0, 80);
    check(p.state().on("b") && p.at().y > 75, "a que passa não segura: " + std::to_string(p.at().y));
    check(p.g->troubles.empty(), all(p.g->troubles));
}
static void routes() {
    Person p(field({{"a.cena.toml", scene(piece("p", "leva", "[0, -25]") + piece("muro", "nada", "[65, -100]"))}, {"eventos/nada.evento.toml", event("parar")},
        {"eventos/leva.evento.toml", event("mover \"quem_joga\" [\"baixo 2\", \"direita 1\"] velocidade=4 espera=true\nligar \"a\"\nmover \"eu\" [\"cima 3.75\", \"direita 3\"] espera=true\nligar \"b\"\nmover \"eu\" [\"direita 3\"] atravessa=true espera=true\nligar \"c\"")}}));
    p.frame(3), p.tap(K_UPARROW), p.tap(K_E), p.keys = {K_LEFTARROW}, p.frame(60), p.keys = {};
    check(p.state().on("a") && std::fabs(p.at().x - 20) < 1 && std::fabs(p.at().y - 40) < 2, "a rota leva quem joga, e as teclas não atrapalham: " + std::to_string(p.at().x) + ", " + std::to_string(p.at().y));
    p.frame(120), check(!p.state().on("b") || p.at("p").x < 50, "o muro barra");
    p.frame(200), check(p.state().on("b") && p.state().on("c") && p.at("p").x > 60, "quem espera desiste do passo barrado em um segundo, e atravessar passa: " + std::to_string(p.at("p").x));
    check(p.g->troubles.empty(), all(p.g->troubles));
}
// ---- o mapa ----
static std::string map(const std::string& more = "", const std::string& rows = "", const std::string& head = "") {  // azulejos de 20, um metro; o 0 é fechado dos quatro lados
    return "[mapa]\nformato = 1\n" + head + "folha.arquivo = \"folha.png\"\nfolha.azulejo = [20, 20]\nfolha.colunas = 8\n\n[azulejo.0]\nfecha = [\"cima\", \"direita\", \"baixo\", \"esquerda\"]\n\n" + more + "\n[camada.chao]\nordem = 0\n" + (rows.empty() ? "y9.x0 = [0]\n" : rows);
}
static std::string holds(const char* file) { return std::string("\n[chao]\nmapa.arquivo = \"") + file + "\"\n"; }
static std::string sheet() { const std::vector<uint8_t> gray(size_t(160 * 20 * 4), 128); const auto png = encode_png(gray.data(), 160, 20, 4); return {png.begin(), png.end()}; }
static void travels() {                                     // o evento que leva a outro mapa segue do outro lado, e a partida guarda o mapa
    const fs::path game = field({{"folha.png", sheet()}, {"a.cena.toml", scene(piece("p", "leva", "[0, -25]") + holds("mapas/a.mapa.toml"))}, {"cenas/b.cena.toml", scene(piece("volta", "conta", "[130, 55]") + holds("mapas/b.mapa.toml"))},
        {"mapas/a.mapa.toml", map()}, {"mapas/b.mapa.toml", map()}, {"mapas/c.mapa.toml", map()}, {"eventos/conta.evento.toml", event("variavel \"n\" soma=1", "gatilho = \"encostar\"\npassa = true\n")},
        {"eventos/leva.evento.toml", event("ir mapa=\"mapas/b.mapa.toml\" lugar=[3, 4] olha=\"esquerda\"\nligar \"a\"\nesperar 0.5\nir mapa=\"mapas/c.mapa.toml\" lugar=[6, 2] olha=\"cima\"\nligar \"b\"\nguardar espaco=2\nir lugar=[1, 1]\nligar \"c\"")}});
    Person p(game);
    p.frame(3), p.tap(K_UPARROW), p.tap(K_E), p.frame(6);
    check(p.g->playing() == "cenas/b.cena.toml" && p.maps->file() == "mapas/b.mapa.toml" && std::fabs(p.at().x - 70) < .1f && std::fabs(p.at().y - 95) < .1f && p.events->side() == "esquerda", "só com o mapa, abre-se a cena dele, com os pés no lugar: " + p.g->playing() + " " + std::to_string(p.at().x) + ", " + std::to_string(p.at().y));
    check(p.state().on("a") && p.events->story.busy(), "e o evento segue do outro lado, prendendo quem joga");
    p.frame(40);
    check(p.g->playing() == "cenas/b.cena.toml" && p.maps->file() == "mapas/c.mapa.toml" && p.state().on("b") && p.state().on("c") && std::fabs(p.at().x - 30) < .1f && std::fabs(p.at().y - 35) < .1f && p.events->side() == "cima", "o mapa sem cena entra na de agora, e o lugar sozinho é no mesmo: " + p.maps->file() + " " + std::to_string(p.at().x) + ", " + std::to_string(p.at().y));
    check(p.state().number("n") == 0 && p.g->troubles.empty(), "quem chega em cima de uma porta não a abre: " + all(p.g->troubles));

    Person q(game);
    bool found = false;
    q.frame(3);
    std::string why = q.events->resume_from(2, found);
    q.frame(5);
    check(found && why.empty() && q.g->playing() == "cenas/b.cena.toml" && q.maps->file() == "mapas/c.mapa.toml" && std::fabs(q.at().x - 130) < .1f && std::fabs(q.at().y - 55) < .1f && q.events->side() == "cima" && q.state().on("b") && !q.state().on("c"), "a partida volta ao mapa em que estava, e não ao da cena: " + why + " " + q.maps->file());
    q.keys = {K_LEFTARROW}, q.frame(3), q.keys = {}, check(q.at().x < 130 && q.state().number("n") == 0, "e a porta em que ela o deixou só vale depois que se sai dela");
    fs::remove(game / "mapas/c.mapa.toml");
    Person r(game);
    r.frame(3), r.state().turn("c", true), why = r.events->resume_from(2, found = false), r.frame(5);
    check(!found && has(why, "mapas/c.mapa.toml") && r.g->playing() == "a.cena.toml" && r.state().on("c") && !r.state().on("b"), "a de um mapa que o jogo não tem mais não abre, e o de agora fica: " + why);

    Person s(field({{"folha.png", sheet()}, {"a.cena.toml", scene(piece("p", "puxa", "[0, -60]") + holds("mapas/a.mapa.toml") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"mapas/a.mapa.toml", map()}, {"s.lua", "local n = 0\nfunction passo() n = n + 1 if n == 5 then ir{lugar = {2, 2}, quem = 'heroi'} end end\n"},
        {"eventos/puxa.evento.toml", event("esperar 0.15\nir em=[40, 60]\nligar \"a\"\nesperar 100", "gatilho = \"paralelo\"\n")}}));
    s.frame(90), s.g->show(1280, 720);
    check(s.state().on("a") && s.at().x == 40 && s.at().y == 60 && std::none_of(s.g->sprites.list.begin(), s.g->sprites.list.end(), [](const Sprite& one) { return one.size.x >= 300 && one.color.a > .02f; }), "o evento que muda o destino de uma viagem do script chega ao lugar dele, e a tela clareia: " + std::to_string(s.at().x));
    check(s.g->troubles.empty(), all(s.g->troubles));
}
static void dark() {                                       // na viagem de um script, com a tela escura, quem joga não anda, não encosta, nem na porta que vem até ele, e não age
    const auto game = [](const char* trip) {
        return field({{"a.cena.toml", scene(piece("porta", "porta", "[40, 0]") + piece("gente", "gente", "[0, 22]") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"b.cena.toml", scene("")},
            {"eventos/porta.evento.toml", event("variavel \"n\" soma=1\nir em=[500, 0]", "gatilho = \"encostar\"\npassa = true\n")}, {"eventos/gente.evento.toml", event("variavel \"m\" soma=1")},
            {"s.lua", std::string("local n = 0\nfunction passo() n = n + 1 if n == 5 then ir{") + trip + ", quem = 'heroi', segundos = 1} end if n == 20 then mover('porta', {8, 0}) end end\n"}});
    };
    const auto spot = [](Person& who) { return who.g->camera.to_screen(who.at("gente"), {}, 1280, 720); };
    Person p(game("cena = 'b.cena.toml', em = {7, 9}"));
    p.frame(8), check(p.maps->going(), "a viagem começa");
    p.tap(K_E), p.touch(spot(p)), p.keys = {K_RIGHTARROW}, p.frame(40);
    check(p.maps->going() && p.at().x == 0 && p.state().number("n") == 0 && p.state().number("m") == 0, "no escuro, quem joga espera: " + std::to_string(p.at().x) + ", " + Value(p.state().number("n")).write() + ", " + Value(p.state().number("m")).write());
    p.keys = {}, p.frame(40), check(p.g->playing() == "b.cena.toml" && p.at().x == 7 && p.at().y == 9, "e chega aonde o script disse: " + p.g->playing() + " " + std::to_string(p.at().x));
    p.keys = {K_RIGHTARROW}, p.frame(10), check(p.at().x > 15, "e volta a andar: " + std::to_string(p.at().x));
    Person q(game("em = {0, 0}"));
    q.frame(8), q.touch(spot(q)), q.frame(80), check(!q.maps->going() && q.state().number("m") == 0, "o toque dado no escuro não vale na chegada");
    q.touch(spot(q)), check(q.state().number("m") == 1, "e o de depois vale");
    Person r(field({{"a.cena.toml", scene(piece("porta", "porta", "[40, 0]") + piece("outra", "porta", "[0, 200]") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"eventos/porta.evento.toml", event("variavel \"n\" soma=1", "gatilho = \"encostar\"\npassa = true\n")},
        {"s.lua", "local n = 0\nfunction passo() n = n + 1 ir{em = {n, 200}, quem = 'outra', segundos = 0} end\n"}}));
    r.frame(3), r.keys = {K_RIGHTARROW}, r.frame(20), check(r.at().x > 20 && r.at("outra").x > 20 && r.state().number("n") == 1, "a viagem de outra peça, sem escuro, não o prende: " + std::to_string(r.at().x) + ", " + std::to_string(r.at("outra").x));
    Person s(field({{"a.cena.toml", scene(piece("outra", "nada", "[0, 200]") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"eventos/nada.evento.toml", event("parar")}, {"s.lua", "local n = 0\nfunction passo() n = n + 1 if n == 5 then ir{em = {9, 200}, quem = 'outra', segundos = 0.5} end end\n"}}));
    s.frame(8), s.keys = {K_RIGHTARROW}, s.frame(20), check(s.maps->going() && s.at().x == 0, "mas com a tela escurecendo ele espera: " + std::to_string(s.at().x));
    check(p.g->troubles.empty() && q.g->troubles.empty() && r.g->troubles.empty(), all(p.g->troubles) + all(q.g->troubles) + all(r.g->troubles));
}
static void beside() {                                     // o paralelo que pede a viagem segue do outro lado, como o que prende
    const std::string Side = "gatilho = \"paralelo\"\n";
    Person p(field({{"a.cena.toml", scene(piece("p", "leva", "[100, 0]"))}, {"b.cena.toml", scene("")}, {"eventos/leva.evento.toml", event("variavel \"n\" soma=1\nir \"b.cena.toml\" em=[10, 20]\nesperar 0.2\nvariavel \"m\" soma=1", Side)}}));
    p.frame(60), check(p.g->playing() == "b.cena.toml" && p.at().y == 20 && p.state().number("n") == 1 && p.state().number("m") == 1, "o de uma peça acaba na outra cena, uma vez só: " + Value(p.state().number("n")).write() + ", " + Value(p.state().number("m")).write());
    const std::string state = "[estado]\nformato = 1\nem_toda_cena = [\"leva\"]\n\n[chaves]\na = \"\"\n\n[variaveis]\nn = \"\"\nm = \"\"\n";
    Person q(field({{"a.cena.toml", scene("")}, {"b.cena.toml", scene("")}, {"eventos/estado.toml", state}, {"eventos/leva.evento.toml", event("variavel \"n\" soma=1\nir \"b.cena.toml\"\nesperar 0.2\nvariavel \"m\" soma=1\nligar \"a\"", Side + "sem_chave = \"a\"\n")}}));
    q.frame(90), check(q.g->playing() == "b.cena.toml" && q.state().number("n") == 1 && q.state().number("m") == 1 && q.state().on("a"), "o de toda cena também, e não viaja sem fim: " + Value(q.state().number("n")).write() + ", " + Value(q.state().number("m")).write());
    Person r(field({{"a.cena.toml", scene(piece("p", "leva", "[100, 0]"))}, {"b.cena.toml", scene("")}, {"eventos/leva.evento.toml", event("variavel \"n\" soma=1\nrepetir\nir \"b.cena.toml\"\nesperar 0.1\nir \"a.cena.toml\"\nesperar 0.1\nvariavel \"m\" soma=1\nfim", Side)}}));
    r.frame(120), check(r.state().number("m") >= 3 && r.state().number("n") == 1, "e o que volta à cena dele é o mesmo, e não mais um: " + Value(r.state().number("n")).write() + ", " + Value(r.state().number("m")).write());
    check(p.g->troubles.empty() && q.g->troubles.empty() && r.g->troubles.empty(), all(p.g->troubles) + all(q.g->troubles) + all(r.g->troubles));
}
static void halts() {                                      // a chegada acaba com a rota de quem viajou: ela não o leva de volta
    Person p(field({{"a.cena.toml", scene(piece("p", "leva", "[-100, -100]") + piece("q", "anda", "[0, 200]") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"eventos/leva.evento.toml", event("ligar \"a\"\nmover \"quem_joga\" [\"direita 5\"]\nesperar 0.2\nir em=[0, 100]", "gatilho = \"sozinho\"\nsem_chave = \"a\"\n")},
        {"eventos/anda.evento.toml", event("mover \"eu\" [\"direita 5\"] espera=true\nligar \"b\"\nesperar 100", "gatilho = \"paralelo\"\n")}, {"s.lua", "local n = 0\nfunction passo() n = n + 1 if n == 40 then ir{em = {0, 300}, quem = 'q', segundos = 0} end end\n"}}));
    p.frame(10), check(p.at().x > 0, "a rota leva quem joga"), p.frame(20);
    check(p.at().x == 0 && p.at().y == 100, "quem joga fica onde chegou: " + std::to_string(p.at().x) + ", " + std::to_string(p.at().y));
    p.frame(200), check(p.at().x == 0 && p.at().y == 100 && p.at("q").x == 0 && p.at("q").y == 300 && p.state().on("b"), "e continua lá, como a outra peça que viajou, e quem esperava a rota segue: " + std::to_string(p.at().x) + ", " + std::to_string(p.at("q").x));
    check(p.g->troubles.empty(), all(p.g->troubles));
}
static void curtain() {                                    // quem sai com a tela coberta chega com ela coberta, e assim fica até alguém clarear
    const std::string Once = "gatilho = \"sozinho\"\nsem_chave = \"a\"\n", Dark = "ligar \"a\"\nesperar 0.8\nefeito \"escurecer\" quanto=1 segundos=0.3 espera=true\n", Clear = "\nefeito \"escurecer\" quanto=0 segundos=0.3";
    const auto play = [&](const std::string& commands, const std::string& script, const std::string& there, int frames, int shade = 0) {  // quanto da tela está coberto a cada quadro, e em que quadro se chega
        std::map<std::string, std::string> files{{"folha.png", sheet()}, {"mapas/a.mapa.toml", map()}, {"mapas/c.mapa.toml", map()}, {"a.cena.toml", scene(holds("mapas/a.mapa.toml") + (commands.empty() ? "" : piece("p", "leva", "[-100, -100]")) + (script.empty() ? "" : "\n[s]\nscript.arquivo = \"s.lua\"\n"))},
            {"b.cena.toml", scene(holds("mapas/c.mapa.toml") + (there.empty() ? "" : "\n[t]\nscript.arquivo = \"t.lua\"\n"))}, {"s.lua", "local n = 0\n" + script}, {"t.lua", "local n = 0\n" + there}};
        if (!commands.empty()) files["eventos/leva.evento.toml"] = event(commands, Once);
        Person p(field(files));
        std::pair<std::vector<float>, size_t> seen{{}, 0};
        bool tinted = true;
        for (int i = 0; i < frames; i++) {
            p.frame(), p.g->show(1280, 720);
            float a = 0;
            for (const Sprite& one : p.g->sprites.list) if (one.size.x >= 300) { a = std::max(a, one.color.a); if (one.color.r != float(shade)) tinted = false; }
            seen.first.push_back(a);
            if (!seen.second && p.maps->file() == "mapas/c.mapa.toml") seen.second = seen.first.size() - 1;
        }
        check(tinted && seen.second, "a cor é a de quem escureceu, e se chega");
        check(p.g->troubles.empty(), all(p.g->troubles));
        return seen;
    };
    const auto smooth = [](const char* what, const std::pair<std::vector<float>, size_t>& seen, size_t least, size_t most) {  // escurece, fica, e só então clareia, sem voltar atrás nem de uma vez; `least` e `most`: quantos quadros fica coberta depois de chegar
        const auto& [a, arrived] = seen;
        size_t first = 0, last = 0;
        for (size_t i = 0; i < a.size(); i++) if (a[i] >= .999f) { if (!first) first = i; last = i; }
        bool good = first > 0 && arrived >= first && arrived <= last && a.back() == 0;
        for (size_t i = 1; i < a.size(); i++) good = good && (i <= first ? a[i] >= a[i - 1] : i <= last ? a[i] >= .999f : a[i] <= a[i - 1] && a[i] > a[i - 1] - .2f);
        std::string told;
        for (size_t i = arrived > 3 ? arrived - 3 : 0; i < std::min(a.size(), arrived + 6); i++) told += " " + std::to_string(a[i]);
        check(good && last - arrived >= least && last - arrived <= most, std::string(what) + ": coberta do quadro " + std::to_string(first) + " ao " + std::to_string(last) + ", e chegou no " + std::to_string(arrived) + ":" + told);
    };
    for (const auto& [where, to] : {std::pair{"ir \"b.cena.toml\"", "cena = 'b.cena.toml'"}, std::pair{"ir mapa=\"mapas/c.mapa.toml\"", "mapa = 'mapas/c.mapa.toml'"}}) {
        const bool other = std::string(to).starts_with("cena");
        const std::string leaves = std::string("function passo() n = n + 1 if n == 50 then escurecer(1, 0.3) end if n == 75 then ir{") + to + ", segundos = 0} end", opens = "function comeco() escurecer(0, 0.3) end";
        smooth(where, play(Dark + where + Clear, "", "", 150), 0, 3);
        smooth("a viagem logo depois de o jogo abrir", play(std::string(Dark).replace(Dark.find("0.8"), 3, "0.1") + where + Clear, "", "", 110), 0, 3);
        smooth(to, play("", leaves + (other ? " end" : " if n == 76 then escurecer(0, 0.3) end end"), other ? opens : "", 150), 0, 3);
        smooth("o evento que espera no escuro", play(Dark + where + "\nesperar 2" + Clear, "", "", 300), 115, 125);
        smooth("o evento que não clareia", play(Dark + where, "", "", 200), 55, 65);
        smooth("o script que não clareia", play("", leaves + " end", "", 200), 55, 65);
        smooth("o script que pede o escuro de novo", play("", leaves + (other ? " end" : " if n == 76 then escurecer(1, 0) end if n == 196 then escurecer(0, 0.3) end end"), other ? "function passo() n = n + 1 if n == 1 then escurecer(1, 0) end if n == 121 then escurecer(0, 0.3) end end" : "", 300), 115, 125);
        smooth("o escuro pedido de novo fica quanto se quer", play(Dark + where + "\nefeito \"escurecer\" quanto=1 segundos=0\nesperar 2" + Clear, "", "", 300), 115, 125);
    }
    const std::string white = std::string(Dark).replace(Dark.find("quanto=1"), 8, "quanto=1 cor=[1, 1, 1]");
    smooth("o branco continua branco", play(white + "ir \"b.cena.toml\"" + Clear, "", "", 150, 1), 0, 3);
    const auto half = play(std::string(Dark).replace(Dark.find("quanto=1"), 8, "quanto=0.5") + "ir \"b.cena.toml\"", "", "", 120);
    check(std::fabs(half.first[half.second - 1] - .5f) < .02f && half.first[half.second + 2] == 0, "e a meia luz não passa para a outra cena");
}
static void rules() {                                       // o que o mapa diz vale para quem anda por evento: lado fechado, balcão e região
    const std::string tiles = "[azulejo.3]\nfecha = [\"direita\"]\n\n[azulejo.4]\nbalcao = true\nfecha = [\"cima\", \"direita\", \"baixo\", \"esquerda\"]\n\n[azulejo.5]\nfecha = [\"baixo\"]\n\n";
    Person p(field({{"folha.png", sheet()}, {"a.cena.toml", scene(piece("p", "vai", "[70, 50]", "[16, 16]") + piece("loja", "vende", "[70, 110]", "[10, 10]") + holds("a.mapa.toml"))},
        {"a.mapa.toml", map(tiles, "y0.x0 = [-1, -1, -1, 3]\ny2.x0 = [-1, -1, -1, 3]\ny3.x0 = [-1, -1, -1, -1, -1, -1, 5, 5, 5]\ny6.x0 = [-1, -1, -1, 4]\n")},
        {"eventos/vende.evento.toml", event("variavel \"n\" soma=1")}, {"eventos/vai.evento.toml", event("esperar 0.5\nmover \"eu\" [\"direita 3\"] espera=true\nligar \"a\"\nmover \"eu\" [\"direita 3\"] atravessa=true espera=true\nligar \"b\"\nesperar 1000", "gatilho = \"paralelo\"\n")}}));
    const auto put = [&](float x, float y) { p.g->editor().run("mudar", {{"peca", "heroi"}, {"campo", "lugar.em"}, {"valor", Value::Numbers{double(x), double(y)}}}), p.frame(2); };
    const auto push = [&](InputEnum key, int frames = 40) { p.keys = {key}, p.frame(frames), p.keys = {}, p.frame(); };
    put(70, 10), push(K_RIGHTARROW), check(p.at().x <= 75.1f && p.at().x > 73, "o lado fechado segura quem sai: " + std::to_string(p.at().x));
    put(100, 10), push(K_LEFTARROW), check(p.at().x >= 84.9f && p.at().x < 87, "e quem entra: " + std::to_string(p.at().x));
    put(70, -20), push(K_DOWNARROW, 20), check(p.at().y > 5, "pelos outros lados se passa: " + std::to_string(p.at().y));
    put(100, 80), push(K_RIGHTARROW), check(p.at().x <= 115.1f && p.at().x > 113, "com um pé de cada lado de uma beira fechada não se entra: " + std::to_string(p.at().x));
    put(100, 90), push(K_RIGHTARROW), p.keys = {K_UPARROW}, p.frame(40), p.keys = {}, check(p.at().x > 130 && p.at().y >= 84.9f && p.at().y < 87, "e por baixo dela se anda, sem subir: " + std::to_string(p.at().x) + ", " + std::to_string(p.at().y));
    check(p.state().on("a") && p.at("p").x > 100 && p.state().on("b"), "a rota também para na beira, e atravessa=true passa: " + std::to_string(p.at("p").x));
    put(70, 155), p.keys = {K_UPARROW}, p.frame(20), p.keys = {}, p.tap(K_E), p.frame(3);
    check(p.at().y > 144 && p.state().number("n") == 1, "por cima do balcão se fala, sem dizer o alcance: " + std::to_string(p.at().y) + ", " + Value(p.state().number("n")).write());
    put(70, 180), p.tap(K_E), p.frame(3), check(p.state().number("n") == 1, "mas de longe dele, não");
    check(p.g->troubles.empty(), all(p.g->troubles));

    const auto state = [](const char* more) { return std::string("[estado]\nformato = 1\npasso = 10\nbatalha = \"luta.lua\"\nencontro = \"acha\"\n") + more + "\n[chaves]\na = \"\"\n\n[variaveis]\nn = \"\"\n"; };
    const auto ones = [](int n) { std::string row = "[1"; while (--n) row += ", 1"; return row + "]\n"; };
    const std::string woods = map("", "y9.x0 = [0]\n", "area = [0, 0, 39, 9]\nvolta = [\"x\"]\n") + "\n[regiao.1]\nnome = \"Mata\"\nencontros = [\"ratos\"]\n\n[regioes]\ny0.x16 = " + ones(16) + "y0.x32 = " + ones(8);
    const auto walks = [&](const char* more, const std::string& commands, int frames) {  // para a direita, por um mapa que dá a volta, com a mata de 16 a 39
        auto q = std::make_unique<Person>(field({{"folha.png", sheet()}, {"a.cena.toml", scene(holds("a.mapa.toml"))}, {"a.mapa.toml", woods}, {"eventos/estado.toml", state(more)}, {"eventos/acha.evento.toml", event(commands, "sem_chave = \"a\"\n")}}));
        q->g->editor().run("mudar", {{"peca", "heroi"}, {"campo", "lugar.em"}, {"valor", Value::Numbers{10, 10}}}), q->keys = {K_RIGHTARROW}, q->frame(frames), q->keys = {};
        return q;
    };
    auto q = walks("encontro_a_cada = 1\n", "variavel \"n\" soma=1", 90);
    check(q->at().x > 300 && q->at().x < 320 && q->state().number("n") == 0, "fora da região não há encontro: " + std::to_string(q->at().x));
    q->keys = {K_RIGHTARROW}, q->frame(30), q->keys = {};
    const double met = q->state().number("n"), cells = std::floor(q->at().x / 20) - 15;
    check(met == cells && met > 3, "com um, cada lugar novo dela é um: " + Value(met).write() + " em " + Value(cells).write());
    q->frame(60), check(q->state().number("n") == met, "e parado não conta");
    q->state().turn("a", true), q->keys = {K_RIGHTARROW}, q->frame(30), q->keys = {}, check(q->state().number("n") == met, "a página que não serve deixa passar");
    check(q->g->troubles.empty(), all(q->g->troubles));
    q = walks("encontro_a_cada = 10\n", "variavel \"n\" soma=1", 2400 * 2);
    const double many = q->state().number("n"), walked = (q->at().x - 10) / 20 * 24 / 40;
    check(std::fabs(many - walked / 10) < walked / 40, "em média, um a cada dez lugares: " + Value(many).write() + " em " + Value(walked).write());
    auto one = walks("encontro_a_cada = 5\n", "batalha \"eu.encontro\"\nderrota\nvariavel \"n\" soma=1\nfim", 300), two = walks("encontro_a_cada = 5\n", "batalha \"eu.encontro\"\nderrota\nvariavel \"n\" soma=1\nfim", 300);
    check(!one->said.empty() && one->said[0] == "ratos integer" && one->state().number("n") >= 1, "o nome da região é o da batalha: " + all(one->said) + all(one->g->troubles));
    check(one->at().x == two->at().x && one->state().number("n") == two->state().number("n"), "e a mesma semente dá os mesmos encontros");
}
static void fights() {
    Person p(field({{"a.cena.toml", scene(piece("p", "luta", "[0, -25]"))}, {"eventos/luta.evento.toml", event("batalha \"ratos\"\nvitoria\nligar \"a\"\nderrota\nligar \"b\"\nfuga\nligar \"c\"\nfim\nvariavel \"n\" poe=1")}}));
    p.frame(3), p.tap(K_UPARROW), p.tap(K_E), p.frame(10);
    check(p.said == std::vector<std::string>{"ratos integer"} && p.events->story.busy() && p.g->scene().pieces.size() == 4, "a batalha recebe o nome e a semente: " + all(p.said));
    const Vec2 still = p.at();
    p.keys = {K_LEFTARROW}, p.frame(10), p.keys = {}, check(p.at().x == still.x, "durante ela as teclas são do script, e quem joga não anda");
    p.frame(40), check(p.state().on("b") && !p.state().on("a") && !p.state().on("c") && p.state().number("n") == 1 && p.state().money == 77 && p.g->scene().pieces.size() == 3, "a derrota segue o caminho dela, o grupo volta, e a peça sai: " + std::to_string(p.g->scene().pieces.size()));
    check(p.g->troubles.empty(), all(p.g->troubles));
    write(root / "jogo/eventos/estado.toml", "[estado]\nformato = 1\n\n[chaves]\na = \"\"\nb = \"\"\nc = \"\"\n\n[variaveis]\nn = \"\"\n");
    Person q(root / "jogo");
    q.frame(3), q.tap(K_UPARROW), q.tap(K_E), q.frame(5), check(q.state().on("a") && q.g->troubles.size() == 1 && has(q.g->troubles[0], "não há quem faça a batalha ratos"), "sem quem a faça, avisa e segue: " + all(q.g->troubles));
}
// A batalha de demos/rpg-pequeno, com as regras e as fichas dela: aqui um script joga pelos heróis, porque a tela dela ainda não existe.
static void real_fight(const fs::path& demo) {
    const fs::path game = root / "rpg";
    fs::create_directories(game);
    for (const char* part : {"batalha", "fichas"}) fs::copy(demo / part, game / part, fs::copy_options::recursive);
    write(game / "projeto.toml", "[projeto]\nformato = 1\nnome = \"Luta\"\ncena = \"a.cena.toml\"\npontos_por_metro = 20\n");
    write(game / "a.cena.toml", scene(piece("p", "luta", "[0, -25]")));
    write(game / "regras.lua", "local cards, party = incluir('batalha/cards.lua'), incluir('batalha/party.lua')\nlocal all = assert(cards.load(ficha, fichas))\nreturn {novo = function(nome, nivel) return party.new(all, {nome}, nivel).heroes[1] end, cheio = function(heroi) return party.stats(all, heroi) end}\n");
    write(game / "luta.lua", R"(local cards, rules = incluir('batalha/cards.lua'), incluir('batalha/rules.lua')
local all, luta
local fins = {won = 'vitoria', lost = 'derrota', fled = 'fuga'}
function batalha(nome, semente)
  all = assert(cards.load(ficha, fichas))
  luta = assert(rules.start(all, grupo(), nome, semente))
end
local function pedido()
  local caldo
  for _, o in ipairs(rules.options(all, luta)) do if o.item == 'caldo' and not o.why then caldo = o end end
  if caldo and caldo.many == 3 then return {kind = 'item', item = 'caldo', target = caldo.targets[1]} end
  if variavel('fugir') == 1 then return {kind = 'flee'} end
  return {kind = 'attack', target = rules.options(all, luta)[1].targets[1]}
end
function passo()
  if not luta then return end
  for _ = 1, 10 do
    if fins[luta.stage] then
      local p, s = luta.party, {}
      for _, h in ipairs(p.heroes) do s[#s + 1] = h.card .. ' ' .. h.level .. ' ' .. h.xp .. ' ' .. h.hp .. ' ' .. h.energy .. ' ' .. h.gear.arma end
      dizer(table.concat(s, ', ') .. ' | ' .. p.money .. ' ' .. (p.bag.caldo or 0))
      fim_da_batalha(fins[luta.stage], p)
      luta = nil
      return
    end
    assert(luta.stage == 'auto' and rules.advance(all, luta) or rules.act(all, luta, pedido()))
  end
end
)");
    const auto now = [](Person& p) {                        // o grupo de agora, escrito como o script o escreve
        const auto show = [](const Data& d) { if (const auto* n = std::get_if<long long>(&d.one)) return std::to_string(*n); const auto* t = std::get_if<std::string>(&d.one); return t ? *t : std::string("?"); };
        std::string s;
        for (Data& h : p.state().heroes) { s += s.empty() ? "" : ", "; for (const char* f : {"card", "level", "xp", "hp", "energy"}) s += show(*h.find(f)) + " "; s += show(*h.find("gear")->find("arma")); }
        return s + " | " + std::to_string(p.state().money) + " " + std::to_string(p.events->story.count("caldo"));
    };
    struct Way { const char *foes, *key; int flee; };
    for (const Way w : {Way{"ratos", "venceu", 0}, Way{"farol-de-dentro", "perdeu", 0}, Way{"ratos", "fugiu", 1}}) {
        write(game / "eventos/estado.toml", "[estado]\nformato = 1\ngrupo = [\"dalva\", \"tiao\", \"nara\"]\nbolsa = [\"caldo\", \"caldo\", \"caldo\"]\ndinheiro = 5\nitens = [\"item\", \"equipamento\"]\nregras = \"regras.lua\"\nbatalha = \"luta.lua\"\n\n[chaves]\nvenceu = \"\"\nperdeu = \"\"\nfugiu = \"\"\n\n[variaveis]\nfugir = \"\"\nvezes = \"\"\n");
        write(game / "eventos/luta.evento.toml", event("variavel \"fugir\" poe=" + std::to_string(w.flee) + "\nbatalha \"" + w.foes + "\"\nvitoria\nligar \"venceu\"\nderrota\nligar \"perdeu\"\nfuga\nligar \"fugiu\"\nfim\nvariavel \"vezes\" soma=1\nesperar 1\ncura"));
        clean();
        Person p(game);
        const std::string first = now(p);
        check(has(first, "dalva 1 0 26 12 vara-de-acender, tiao 1 0 40 6 ") && has(first, " | 5 3"), "o grupo começa com as regras dela: " + first);
        p.frame(3), p.tap(K_UPARROW), p.tap(K_E);
        for (int i = 0; i < 3000 && p.state().number("vezes") < 1; i++) p.frame();
        const std::string after = now(p), what = std::string(w.key) + ": ";
        check(p.said.size() == 1 && p.said[0] == after, what + "o grupo volta inteiro, como a luta o deixou: " + after + "\n" + all(p.said));
        for (const char* key : {"venceu", "perdeu", "fugiu"}) check(p.state().on(key) == (std::string(key) == w.key), what + "só este caminho: " + key);
        check(after != first && p.state().heroes.size() == 3, what + "a luta mudou o grupo: " + after);
        const auto sum = [&](const char* f) { long long n = 0; for (Data& h : p.state().heroes) n += std::get<long long>(h.find(f)->one); return n; };
        if (w.key == std::string("venceu")) check(sum("xp") > 0 && p.state().money > 5, "a vitória dá experiência e dinheiro: " + after);
        if (w.key == std::string("perdeu")) check(sum("hp") == 0 && p.state().money == 5 && p.events->story.count("caldo") == 2, "na derrota, todos caíram, e o caldo foi bebido: " + after);
        if (w.flee) check(p.state().money == 5 && sum("xp") == 0 && p.events->story.count("caldo") == 2, "quem foge não ganha nada, e o caldo foi bebido: " + after);
        p.frame(80), check(!p.events->story.busy() && has(now(p), "dalva 1 ") && sum("hp") >= 98, what + "e `cura` levanta todos: " + now(p));
        p.tap(K_E);
        for (int i = 0; i < 3000 && p.state().number("vezes") < 2; i++) p.frame();
        check(p.said.size() == 2 && p.state().number("vezes") == 2 && p.g->troubles.empty(), what + "o grupo que voltou serve para outra luta: " + all(p.g->troubles));
    }
}
static void others() {                                      // chama os outros módulos, e diz o que está errado
    Person p(field({{"a.cena.toml", scene(piece("p", "tudo", "[0, -25]") + piece("q", "nao-ha", "[90, 90]") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"s.lua", "function abre(a, b) dizer('abre ' .. a .. ' ' .. tostring(chave('a'))) mudar_chave('b', true) end\n"},
        {"telas/t.tela.toml", "[tela]\nformato = 1\nvolta = \"x\"\n\n[q]\ntipo = \"caixa\"\n\n[x]\ntipo = \"botao\"\nem = \"q\"\ntexto = \"Sair\"\n"},
        {"eventos/tudo.evento.toml", event("ligar \"a\"\nscript \"abre\" com=[\"x\"]\nefeito \"chuva\" quanto=0.5 segundos=1\nefeito \"tom\" cor=[1, 0, 0]\ntela \"t\"\nligar \"c\"")}}));
    check(p.g->troubles.size() == 1 && has(p.g->troubles[0], "q, evento.nome: não há o evento nao-ha"), "o evento que não há é dito ao abrir: " + all(p.g->troubles));
    p.frame(3), p.tap(K_UPARROW), p.tap(K_E), p.frame(5);
    check(p.said == std::vector<std::string>{"abre x true"} && p.state().on("b"), "o script é chamado, lê e muda o estado: " + all(p.said));
    check(p.screens->screens.is_open("t") && !p.state().on("c"), "a tela abre, e o evento espera");
    p.tap(K_ESCAPE), p.frame(5), check(p.state().on("c") && p.g->troubles.size() == 1, "fechou, segue: " + all(p.g->troubles));

    std::string why;                                        // outro projeto no mesmo jogo, com um evento ainda aberto: começa limpo
    p.tap(K_E), p.frame(3), check(p.events->story.busy() && p.g->open(field({{"a.cena.toml", scene(piece("p", "um", "[0, -25]"))}, {"eventos/um.evento.toml", event("variavel \"n\" soma=1")}}).string(), why), "abre outro: " + why);
    p.frame(3), check(!p.events->story.busy() && !p.state().on("a") && !p.events->tales.events.contains("tudo") && p.events->tales.events.contains("um"), "nada do anterior fica");
    p.tap(K_UPARROW), p.tap(K_E), p.frame(3), check(p.state().number("n") == 1 && p.g->troubles.empty(), "e os eventos dele funcionam: " + all(p.g->troubles));

    fs::remove_all(root / "jogo/eventos");
    Person q(root / "jogo");
    q.keys = {K_RIGHTARROW}, q.frame(30), check(!q.events->tales.any && q.at().x == 0, "sem a pasta eventos/, o módulo não mexe em nada");
}

static void by_script() {                                   // o que fala da peça começa pela que está na cena, e sem ela não começa: a chave própria iria para a partida sem dono
    for (const char* when : {"comeco", "passo"}) for (const bool there : {true, false}) for (const char* name : {"bau", "chama", "fala", "comum"}) {
        const bool own = name != std::string("comum"), key = own && name != std::string("fala");
        Person p(field({{"a.cena.toml", scene((there ? piece("p", name, "[90, 90]") + "valor.nome = \"Bia\"\n" : "") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"eventos/bau.evento.toml", event("ligar \"eu.aberto\"\nligar \"b\"\nguardar")},
            {"eventos/chama.evento.toml", event("chamar \"bau\"")}, {"eventos/comum.evento.toml", event("ligar \"b\"\nguardar")},
            {"eventos/fala.evento.toml", event("ligar \"b\"\nguardar\nfala \"@a.ola\"")}, {"idiomas/pt-BR.idioma.toml", "[idioma]\nformato = 1\nnome = \"P\"\na.ola = \"oi, {eu.nome}\"\n"}, {"s.lua", "local foi = false\nfunction " + std::string(when) + "() if not foi then foi = true dizer(tostring(comecar_evento('" + name + "'))) end end\n"}}));
        p.frame(5);
        const std::string what = std::string(name) + " em " + when + (there ? ", com a peça" : ", sem a peça");
        std::string kept;
        if (fs::exists(root / "pessoa")) for (const auto& f : fs::recursive_directory_iterator(root / "pessoa")) if (f.is_regular_file()) kept += slurp(f.path());
        const bool starts = there || !own;
        check(p.state().on("b") == starts && p.state().on("a.cena.toml#p.aberto") == (there && key) && p.state().switches.size() == size_t(starts) + size_t(there && key) && !has(kept, "#."), what + ": " + all({p.state().switches.begin(), p.state().switches.end()}) + all(p.said) + all(p.g->troubles));
        check(starts ? p.g->troubles.empty() && p.said == std::vector<std::string>{"true"} : p.g->troubles.size() == 1 && has(p.g->troubles[0], "s.lua, linha 2") && has(p.g->troubles[0], "o evento " + std::string(name) + " fala da peça dele"), what + ", o que se diz: " + all(p.said) + all(p.g->troubles));
    }
}
static void just_given() {                                  // a peça que o script acabou de criar, de trocar de evento ou de apagar já vale no mesmo passo
    const std::string bau = "[evento]\nformato = 1\n\n[pagina.a]\nimagem.cor = [0, 1, 0]\nfaz = '''\nligar \"eu.aberto\"\n'''\n", tinge = "[evento]\nformato = 1\n\n[pagina.a]\nimagem.cor = [1, 0, 0]\nimagem.visivel = false\nfaz = '''\nligar \"b\"\n'''\n";
    for (const char* when : {"comeco", "passo"}) for (const auto& [what, lua, owner] : std::vector<std::array<std::string, 3>>{
        {"criada", "local n = criar('Nova') mudar(n, 'evento.nome', 'bau') dizer(n)", "?"}, {"trocada", "mudar('p', 'evento.nome', 'bau') dizer('p')", "p"}, {"apagada", "apagar('q') dizer('q')", ""}, {"tirada", "mudar('q', 'evento.nome', 'tinge') dizer('q')", ""}}) {
        const bool has_q = owner.empty();
        Person p(field({{"a.cena.toml", scene(piece("p", "tinge", "[90, 90]") + (has_q ? piece("q", "bau", "[90, 60]") : "") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"eventos/bau.evento.toml", bau}, {"eventos/tinge.evento.toml", tinge},
            {"s.lua", "local n = 0\nfunction " + std::string(when) + "() n = n + 1 if n == " + (when == std::string("passo") ? "3" : "1") + " then " + lua + " dizer(tostring(comecar_evento('bau'))) end end\n"}}));
        p.frame(8);
        const std::string name = p.said.empty() ? "" : p.said[0], told = what + " em " + when + ": " + all(p.said) + all(p.g->troubles) + all({p.state().switches.begin(), p.state().switches.end()});
        if (owner.empty()) { check(p.said.size() == 1 && p.state().switches.empty() && p.g->troubles.size() == 1 && has(p.g->troubles[0], "o evento bau fala da peça dele"), told); continue; }
        check(p.g->troubles.empty() && p.said.size() == 2 && p.said[1] == "true" && p.state().switches.size() == 1 && p.state().on("a.cena.toml#" + name + ".aberto"), told);
        const Piece& now = p.g->scene().pieces.at(name);
        const auto* color = now.find("imagem.cor") ? now.find("imagem.cor")->as<Value::Numbers>() : nullptr;
        check(color && (*color)[1] == 1 && !now.find("imagem.visivel"), told + ", e veste só a página do evento novo");
    }
}
static void changed_by_hand() {                             // a cena que muda de evento, e a peça que fica sem o dela
    const auto side = [](const std::string& line) { return event(line, "gatilho = \"paralelo\"\n"); };
    const std::string bound = std::string(scene("")).insert(scene("").find("\n[camera]"), "evento.nome = \"um\"\n");
    Person p(field({{"a.cena.toml", bound + piece("p", "tinge", "[90, 90]") + "\n[s]\nscript.arquivo = \"s.lua\"\n"}, {"eventos/um.evento.toml", side("ligar \"a\"")}, {"eventos/dois.evento.toml", side("ligar \"b\"")},
        {"eventos/tinge.evento.toml", "[evento]\nformato = 1\n\n[pagina.a]\nimagem.cor = [1, 0, 0]\n"}, {"s.lua", "local n = 0\nfunction passo() n = n + 1 if n == 20 then mudar('cena', 'evento.nome', 'dois') elseif n == 40 then tirar('p', 'evento.nome') end end\n"}}));
    p.frame(10), check(p.state().on("a") && !p.state().on("b") && p.g->scene().pieces.at("p").find("imagem.cor"), "antes, vale o evento de cada um" + all(p.g->troubles));
    p.frame(20), check(p.state().on("b"), "a cena que muda de evento passa a fazer o novo" + all(p.g->troubles)), p.frame(20);
    check(!p.g->scene().pieces.at("p").find("imagem.cor"), "e a peça sem evento perde a aparência que ele dava" + all(p.g->troubles));
}
static void broken() {                                      // o que some, falha ou não abre no meio de um evento não prende o jogo
    {
        Person p(field({{"a.cena.toml", scene(piece("p", "pede", "[0, -25]") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"s.lua", "local n = 0\nfunction passo() n = n + 1 if n == 40 and chave('a') then apagar('p') end end\n"},
            {"eventos/pede.evento.toml", "[evento]\nformato = 1\n\n[pagina.a]\ngatilho = \"paralelo\"\nfaz = '''\nligar \"a\"\nfala \"oi\"\nligar \"b\"\n'''\n"}}));
        p.frame(20), check(p.talks(), "o paralelo fala");
        p.frame(40), check(!p.g->scene().pieces.contains("p") && !p.talks() && !p.state().on("b"), "a peça que falava foi apagada, e a caixa fecha");
        check(p.g->troubles.empty(), all(p.g->troubles));
    }
    {
        Person p(field({{"a.cena.toml", scene(piece("p", "vai", "[0, -60]") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"s.lua", "function some() apagar('p') end\n"},
            {"eventos/vai.evento.toml", event("script \"some\"\nir em=[40, 40]\nligar \"a\"\nligar \"b\"", "gatilho = \"paralelo\"\n")}}));
        p.frame(10), check(!p.g->scene().pieces.contains("p") && p.at().x == 40 && !p.state().on("a"), "o paralelo que apaga a própria peça para no comando seguinte que volta ao jogo: " + std::to_string(p.at().x));
        check(p.g->troubles.empty(), all(p.g->troubles));
    }
    const std::string fight = event("batalha \"ratos\"\nvitoria\nligar \"a\"\nderrota\nligar \"b\"\nfuga\nligar \"c\"\nfim\nvariavel \"n\" poe=1");
    for (const auto& [script, said] : {std::pair{"function outra() end\n", "luta.lua: falta a função batalha(nome, semente)"}, std::pair{"function batalha() error('caiu') end\n", "o script da batalha parou"}, std::pair{"local n = 0\nfunction batalha() end\nfunction passo() n = n + 1 if n == 9 then error('caiu') end end\n", "o script da batalha parou"}, std::pair{"function batalha(\n", "o script da batalha parou"}}) {
        Person p(field({{"a.cena.toml", scene(piece("p", "luta", "[0, -25]"))}, {"eventos/luta.evento.toml", fight}, {"luta.lua", script}}));
        p.frame(3), p.tap(K_UPARROW), p.tap(K_E), p.frame(20);
        check(!p.events->story.busy() && p.state().on("c") && p.state().number("n") == 1 && p.g->scene().pieces.size() == 3 && has(all(p.g->troubles), said), std::string("a batalha que não anda acaba em fuga, com o aviso \"") + said + "\": " + all(p.g->troubles));
    }
    {
        Person p(field({{"a.cena.toml", scene(piece("p", "vai", "[0, -25]") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"b.cena.toml", scene("")}, {"s.lua", "function outra() abrir('b.cena.toml') end\n"},
            {"eventos/vai.evento.toml", event("ir \"nada.cena.toml\" em=[77, 77]\nligar \"a\"\nscript \"outra\"")}}));
        p.frame(3), p.tap(K_UPARROW), p.tap(K_E), p.frame(10);
        check(p.state().on("a") && p.g->playing() == "b.cena.toml" && p.at().x == 0, "a cena que não abre não deixa o lugar dela para a seguinte: " + std::to_string(p.at().x));
    }
    {
        Person p(field({{"a.cena.toml", scene(piece("p", "fala", "[0, -25]") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"b.cena.toml", scene("")}, {"s.lua", "local n = 0\nfunction passo() if em_evento() then n = n + 1 end if n == 30 then abrir('b.cena.toml') end end\n"}, {"eventos/fala.evento.toml", event("fala \"oi\"\nligar \"a\"")}}));
        p.frame(3), p.tap(K_UPARROW), p.tap(K_E), p.frame(40);
        check(p.g->playing() == "b.cena.toml" && p.talks() && !p.state().on("a"), "a cena troca no meio da fala, e a caixa volta na outra"), p.tap(K_ENTER), p.tap(K_ENTER), p.frame(3), check(p.state().on("a") && !p.events->story.busy(), "e o evento não fica preso");
    }
    {                                                       // o script recupera com um evento no meio: ele era do jogo de antes
        Person p(field({{"a.cena.toml", scene(piece("p", "fala", "[0, -25]") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"s.lua", "local n = 0\nfunction passo() n = n + 1 if n == 5 then guardar({x = 1}) end if chave('a') and n > 40 then recuperar() end end\n"}, {"eventos/fala.evento.toml", event("ligar \"a\"\nmover \"p\" [\"cima 50\"]\nfala \"oi\"\nligar \"b\"")}}));
        p.frame(10), p.tap(K_UPARROW), p.tap(K_E), p.frame(5), check(p.talks() && p.state().on("a"), "o evento fala");
        p.frame(50);
        const float y = p.at("p").y;
        p.frame(20), check(!p.talks() && !p.events->story.busy() && !p.state().on("a") && !p.state().on("b") && p.at("p").y == y && p.g->troubles.empty(), "recuperar acaba com ele, com a caixa e com quem andava: " + all(p.g->troubles));
    }
    {                                                       // o menu sabe se há o que continuar: nada, e uma guardada
        const fs::path game = field({{"a.cena.toml", scene(piece("p", "liga", "[0, -25]"))}, {"eventos/liga.evento.toml", event("se partida=true\nligar \"a\"\nfim\nse partida=false\nligar \"b\"\nfim\nguardar")}});
        { Person p(game); p.frame(3), p.tap(K_UPARROW), p.tap(K_E), p.frame(3), check(!p.state().on("a") && p.state().on("b") && p.g->troubles.empty(), "sem partida: " + all(p.g->troubles)); }
        { Person p(game); p.frame(3), p.tap(K_UPARROW), p.tap(K_E), p.frame(3), check(p.state().on("a") && !p.state().on("b"), "com uma guardada"); }
    }
    {                                                       // a partida de antes de o jogo ter eventos
        const std::string lua = "function passo() if apertou('agir') then guardar({x = 1}) end if apertou('pular') then recuperar() end end\n";
        const fs::path game = field({{"a.cena.toml", scene(piece("p", "liga", "[0, -25]") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"s.lua", lua}, {"eventos/liga.evento.toml", event("ligar \"a\"\ncontinuar\nligar \"b\"")}});
        fs::rename(game / "eventos", root / "eventos-fora");
        { Person old(game); old.frame(3), old.tap(K_E); check(old.g->troubles.empty(), all(old.g->troubles)); }
        fs::rename(root / "eventos-fora", game / "eventos");
        fs::remove(game / "s.lua"), write(game / "s.lua", "function passo() if apertou('pular') then recuperar() end end\n");
        Person p(game);
        p.frame(3), p.tap(K_UPARROW), p.tap(K_E), p.frame(3);
        check(p.state().on("a") && p.state().on("b") && has(all(p.g->troubles), "não foi guardada com os eventos"), "continuar uma partida sem os eventos avisa, o jogo de agora fica como estava, e o evento segue: " + all(p.g->troubles));
        p.tap(K_SPACE), p.frame(3), check(!p.state().on("a"), "recuperar essa partida, pelo script, começa os eventos do começo");
    }
}

// ---- a tela de provas ----
static std::string shown(Person& p, const char* id, const char* field = "texto") { const auto v = p.trial->screens.find(GameTrial::Name)->read(id, field); const auto* rows = v ? v->as<Value::Texts>() : nullptr; return rows ? all({rows->begin(), rows->end()}) : v ? v->write() : ""; }
static void type(Person& p, std::string_view words) { for (const char c : words) p.tap(c == ' ' ? K_SPACE : c == '-' ? K_MINUS : c == '.' ? K_PERIOD : c >= '0' && c <= '9' ? InputEnum(K_0 + (c - '0')) : InputEnum(K_A + (c - 'a'))); }
static void trials() {
    const std::string door = "[evento]\nformato = 1\n\n[pagina.fechada]\nfaz = '''\nligar \"eu.batida\"\n'''\n\n[pagina.aberta]\nchave = \"b\"\nimagem.visivel = false\n";
    const std::map<std::string, std::string> files{{"a.cena.toml", scene(piece("p", "porta", "[0, -25]") + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"eventos/porta.evento.toml", door},
        {"eventos/comum.evento.toml", event("variavel \"m\" soma=5\nfala \"oi\"")}, {"s.lua", "local n = 0\nfunction passo() n = n + 1 if apertou('pular') then dizer('pulou') end if n == 200 then guardar({x = 1}) end end\n"},
        {"eventos/estado.toml", "[estado]\nformato = 1\npasso = 4\n\n[chaves]\na = \"A ponte já caiu\"\nb = \"\"\nporta-da-adega = \"Abriu o porão\"\n\n[variaveis]\nn = \"Quantos limões\"\nm = \"\"\n"}};
    {
        Person p(field(files));
        p.trial.emplace(*p.g, *p.events), p.frame(5);
        const Vec2 before = p.at();
        p.keys = {K_LEFTARROW}, p.frame(5), p.keys = {K_LEFTARROW, K_F9}, p.frame(), p.keys = {}, p.frame(2);
        const Vec2 still = p.at();
        const int frames = p.frames;
        check(p.trial->open() && still.x < before.x, "F9 abre a tela, também com quem joga andando");
        check(has(shown(p, "chave", "itens"), "p · batida: desligada") && has(shown(p, "chave", "itens"), "a: desligada · A ponte já caiu"), "as chaves do jogo e as próprias da peça: " + shown(p, "chave", "itens"));
        p.keys = {K_RIGHTARROW}, p.frame(20), p.keys = {}, p.frame(), check(p.at().x == still.x && p.frames == frames, "o jogo está parado, e a gravação também");
        type(p, "adega porta"), check(has(shown(p, "chave", "itens"), "porta-da-adega") && !has(shown(p, "chave", "itens"), "ponte"), "acha pelo nome, em qualquer ordem: " + shown(p, "chave", "itens"));
        for (int i = 0; i < 11; i++) p.tap(K_BACKSPACE);
        type(p, "ponte ja"), p.tap(K_ENTER), check(p.state().on("a") && has(shown(p, "chave", "itens"), "a: ligada"), "acha pela frase, sem acento, e Enter liga");
        p.tap(K_ENTER), check(!p.state().on("a"), "de novo, desliga");
        for (int i = 0; i < 8; i++) p.tap(K_BACKSPACE);
        type(p, "b"), p.tap(K_BACKSPACE), p.tap(K_DOWNARROW), p.tap(K_DOWNARROW), p.tap(K_ENTER), check(p.state().on("b") && p.seen("p"), "as setas andam na lista, e a página da peça ainda não mudou");

        p.tap(K_TAB), type(p, "limoes"), check(has(shown(p, "variavel", "itens"), "n: 0 · Quantos limões"), "a aba das variáveis: " + shown(p, "variavel", "itens"));
        p.tap(K_ENTER), type(p, "-12.5"), p.tap(K_ENTER), check(p.state().number("n") == -12.5, "muda o número: " + Value(p.state().number("n")).write());
        type(p, "-"), p.tap(K_ENTER), check(p.state().number("n") == -12.5 && has(shown(p, "aviso"), "não é um número"), "o que não é número não muda nada: " + shown(p, "aviso"));
        p.tap(K_ESCAPE), check(p.trial->open() && shown(p, "numero", "visivel") == "false", "Esc desiste do número, e a tela fica");
        p.tap(K_ENTER);
        const auto press = [&](const char* id) { for (const auto& s : p.trial->screens.shown()) if (const auto* at = s.find(id)) { const float k = p.trial->screens.space.scale; p.touch({(at->seen.x + at->seen.w / 2) * k, (at->seen.y + at->seen.h / 2) * k}); return; } check(false, std::string("não aparece ") + id); };
        press("mais-10"), press("mais-1"), check(p.state().number("n") == -1.5, "os botões somam, com o dedo: " + Value(p.state().number("n")).write());
        p.tap(K_KP_MINUS), p.tap(K_KP_END), p.tap(K_KP_INS), p.tap(K_KP_DEL), p.tap(K_KP_NUMPAD_5), check(has(shown(p, "numero"), "n: -1,5. Novo número: -10,5_"), "o teclado numérico escreve, com a vírgula do idioma: " + shown(p, "numero"));
        p.tap(K_KP_ENTER), check(p.state().number("n") == -10.5 && shown(p, "fundo", "visivel") == "true", "e o Enter dele muda, com os botões ainda lá");
        press("mais-10"), check(p.state().number("n") == -.5, "que somam depois do Enter");
        p.tap(K_ESCAPE), check(!p.trial->open(), "depois de mudar o número, um Esc só volta ao jogo");
        check(p.g->troubles.empty() && p.said.empty(), "o jogo não ouviu nada do que se escreveu: " + all(p.said) + all(p.g->troubles));
        p.frame(3), check(p.gone("p"), "ao fechar, a página da peça se confere");

        p.tap(K_F9), check(p.trial->open() && !has(shown(p, "procura"), "limoes"), "abre de novo, com a procura vazia");
        while (!has(shown(p, "partes", "escolhida"), "eventos")) p.tap(K_TAB);
        type(p, "comum"), p.tap(K_ENTER), p.frame(3), check(!p.trial->open() && p.state().number("m") == 5 && p.talks() && p.events->story.busy(), "começa um evento, e volta ao jogo");
        p.tap(K_F9), check(p.trial->open() && p.talks(), "abre por cima da conversa"), type(p, "comum"), p.tap(K_ENTER), check(p.trial->open() && has(shown(p, "aviso"), "Já há um evento"), "com outro no meio, diz: " + shown(p, "aviso"));
        p.tap(K_F9), check(!p.trial->open() && p.talks(), "F9 também fecha, e a conversa continua"), p.tap(K_ENTER), p.tap(K_ENTER), p.frame(3), check(!p.talks(), "e acaba");
    }
    {
        Person p(field({{"a.cena.toml", scene("")}, {"eventos/estado.toml", "[estado]\nformato = 1\n\n[chaves]\na1 = \"\"\n"}}));
        p.trial.emplace(*p.g, *p.events), p.frame(3), p.tap(K_F9), p.tap(K_A), p.tap(K_KP_END), check(has(shown(p, "chave", "itens"), "a1"), "o teclado numérico também procura");
        p.tap(K_TAB), check(has(shown(p, "aviso"), "não tem nenhuma variável"), "projeto sem variável diz isso: " + shown(p, "aviso"));
        p.tap(K_TAB), check(has(shown(p, "aviso"), "não tem nenhum evento"), "e sem evento: " + shown(p, "aviso"));
        p.tap(K_TAB), p.tap(K_Z), check(has(shown(p, "aviso"), "Nada com este nome"), "o que não se acha é outra coisa: " + shown(p, "aviso"));
    }
    {                                                       // quem só olha não muda nada: nem a partida, nem o percurso
        const fs::path game = field(files);
        const auto plays = [&](bool looks, const std::string& tape) {
            clean();
            Person p(game);
            if (looks) p.trial.emplace(*p.g, *p.events);
            std::vector<Moment> list;
            std::string why;
            if (!tape.empty()) { check(read_moments(tape, list, why), why); for (const Moment& m : list) p.play(m); }
            else {
                p.frame(5), p.keys = {K_LEFTARROW}, p.frame(30), p.keys = {}, p.frame();
                p.tap(K_F9);
                if (looks) { type(p, "porta"), p.tap(K_TAB), type(p, "limoes"), p.frame(60), p.tap(K_ESCAPE), check(!p.trial->open(), "fecha"); }
                p.keys = {K_DOWNARROW}, p.frame(20), p.keys = {}, p.frame(200);
            }
            std::string kept;
            for (const auto& f : fs::recursive_directory_iterator(root / "pessoa")) if (f.is_regular_file()) kept += f.path().filename().string() + "\n" + slurp(f.path());
            return std::pair{p.tape, kept + Value(p.at()).write()};
        };
        const auto plain = plays(false, ""), looked = plays(true, ""), again = plays(false, looked.first);
        check(has(plain.second, "partida.toml"), "o jogo guardou: " + plain.second);
        check(looked.second == plain.second, "abrir, procurar e fechar não muda a partida, nem grava nada");
        check(again.second == looked.second, "o percurso gravado com ela aberta no meio, sem ela, acaba igual");
    }
    {                                                       // evento de peça que não está na cena: começado sem ela, a chave própria iria para a partida sem dono
        const std::string calls = event("chamar \"bau\""), own = event("ligar \"eu.aberto\"\nligar \"b\""), talk = event("fala \"eu\"");
        for (const bool there : {false, true}) {
            Person p(field({{"a.cena.toml", scene(there ? piece("p", "bau", "[90, 90]") : "")}, {"eventos/bau.evento.toml", own}, {"eventos/chama.evento.toml", calls}, {"eventos/fala.evento.toml", talk}}));
            p.trial.emplace(*p.g, *p.events), p.frame(3);
            for (const char* name : {"chama", "bau"}) {
                if (there && name[0] == 'c') continue;
                if (!p.trial->open()) p.tap(K_F9);
                while (!has(shown(p, "partes", "escolhida"), "eventos")) p.tap(K_TAB);
                for (int i = 0; i < 10; i++) p.tap(K_BACKSPACE);
                type(p, name), p.tap(K_ENTER), p.frame(3);
                check(p.trial->open() != there && p.state().on("b") == there && p.state().on("a.cena.toml#p.aberto") == there && p.state().switches.size() == (there ? 2u : 0u), std::string(name) + (there ? ": com a peça, começa" : ": sem a peça, não começa nem cria chave"));
                if (!there) check(has(shown(p, "aviso"), "não está nesta cena"), "e diz por quê: " + shown(p, "aviso"));
            }
            if (there) continue;
            for (int i = 0; i < 10; i++) p.tap(K_BACKSPACE);
            type(p, "fala"), p.tap(K_ENTER), p.frame(3), check(!p.trial->open() && p.talks(), "a fala \"eu\" não é da peça, e começa");
        }
    }
    {                                                       // a pessoa deu o F9 a uma ação
        Person p(field(files));
        p.trial.emplace(*p.g, *p.events), p.g->settings.set("teclas.pular", "K_F9"), p.frame(3), p.tap(K_F9), p.frame(2);
        check(!p.trial->open() && !p.said.empty(), "o F9 que a pessoa escolheu é do jogo");
    }
    {                                                       // seis mil chaves, seis mil variáveis
        std::string state = "[estado]\nformato = 1\n\n[chaves]\n", variables = "\n[variaveis]\n";
        for (int i = 0; i < 6000; i++) state += "chave-" + std::to_string(i) + " = \"A chave de número " + std::to_string(i) + "\"\n", variables += "v" + std::to_string(i) + " = \"\"\n";
        Person p(field({{"a.cena.toml", scene("")}, {"eventos/estado.toml", state + variables}}));
        p.trial.emplace(*p.g, *p.events), p.frame(3);
        double worst = 0;
        const auto timed = [&](InputEnum k) { for (const bool down : {true, false}) { p.keys = down ? std::vector{k} : std::vector<InputEnum>{}; const auto a = std::chrono::steady_clock::now(); p.frame(); worst = std::max(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count()); } };
        for (const InputEnum k : {K_F9, K_5, K_9, K_9, K_9, K_ENTER, K_TAB, K_TAB, K_TAB, K_DOWNARROW, K_BACKSPACE}) timed(k);
        check(p.state().on("chave-5999"), "acha e liga a última");
        printf("seis mil chaves e seis mil variáveis na tela de provas: o pior quadro, sem desenhar, em %.1f ms\n", worst);
        check(worst < 100, "e a tela não trava");
    }
}

// Abre a tela de provas, muda uma chave e volta.
static void turns(Person& p, std::string_view name, InputEnum leave = K_F9) { p.tap(K_F9), check(p.trial->open(), "abre"), type(p, name), p.tap(K_ENTER), p.tap(leave), check(!p.trial->open(), "fecha"); }
static void trials_by_pad() {                               // só com o controle, e o que ele larga ao fechar
    Person p(field({{"a.cena.toml", scene("")}}));
    p.trial.emplace(*p.g, *p.events), p.frame(3), p.tap(K_F9);
    p.push(GPAD_LY, -1), p.tap(GPAD_A), check(p.state().on("b") && !p.state().on("a"), "a alavanca desce na lista: " + shown(p, "chave", "itens"));
    p.push(GPAD_LY, 1), p.tap(GPAD_A), check(p.state().on("a"), "e sobe");
    p.tap(GPAD_R1), p.push(GPAD_LY, -1), p.tap(GPAD_A), check(shown(p, "numero", "visivel") == "true", "R1 troca de aba, e A escolhe a variável");
    p.tap(GPAD_B), check(p.trial->open() && shown(p, "numero", "visivel") == "false", "B desiste do número, e a tela fica");
    p.tap(GPAD_A), check(shown(p, "numero", "visivel") == "true", "A abre o número outra vez"), p.tap(GPAD_START), check(p.trial->open() && shown(p, "numero", "visivel") == "false", "Start também só desiste do número");
    p.tap(GPAD_B), check(!p.trial->open(), "de novo, volta ao jogo");
    const Vec2 was = p.at();
    p.sticks = {{GPAD_LX, 1}}, p.frame(10), p.sticks.clear(), p.frame(), check(p.at().x > was.x, "e a alavanca é do jogo outra vez");
    p.fingers = {{1, 640, 360}}, p.frame(2), check(p.actions.fingers().size() == 1, "o dedo também"), p.fingers.clear(), p.frame();
}
static void trials_in_between() {                           // aberta no meio de outra coisa, ela não trava nem perde nada, e o que mudou vale assim que fecha
    const std::string other = piece("q", "some", "[90, 90]"), gone = "[evento]\nformato = 1\n\n[pagina.aqui]\n\n[pagina.sumiu]\nchave = \"a\"\nimagem.visivel = false\n";
    const auto starts = [](Person& p) { p.trial.emplace(*p.g, *p.events), p.frame(3), p.tap(K_UPARROW), p.tap(K_E); };
    {                                                       // conversa, com aspas e acento
        const std::string state = "[estado]\nformato = 1\n\n[chaves]\na = \"O \\\"João\\\" disse: é d'água\"\nb = \"\"\nc = \"\"\n";
        Person p(field({{"a.cena.toml", scene(piece("p", "fala", "[0, -25]") + other)}, {"eventos/some.evento.toml", gone}, {"eventos/estado.toml", state},
            {"eventos/fala.evento.toml", "[evento]\nformato = 1\nnome = \"O \\\"baú\\\" d'água\"\n\n[pagina.uma]\nfaz = \'\'\'\n" + std::string("fala \"Ele disse: \\\"É água\\\", e não ouvi mais nada.\"\nfala \"dois\"\nse chave=\"a\"\nligar \"b\"\nsenao\nligar \"c\"\nfim\n\'\'\'\n")}}));
        starts(p), p.frame(4);
        const std::string before = p.flat();
        check(p.talks() && p.seen("q"), "a conversa começou: " + before);
        p.tap(K_F9), type(p, "joao agua"), check(has(shown(p, "chave", "itens"), "a: desligada · O \"João\" disse: é d'água"), "aspas e acento na lista: " + shown(p, "chave", "itens"));
        p.frame(60), p.tap(K_ENTER), check(p.flat() == before, "a fala parou onde estava: " + p.flat()), p.tap(K_F9), p.frame();
        check(p.gone("q"), "a página já mudou, com a conversa aberta");
        const auto pages = p.read();
        check(pages == std::vector<std::string>{"Ele disse: \"É água\", e não ouvi mais nada.", "dois"}, "nenhuma fala se perdeu: " + all(pages));
        p.frame(3), check(p.state().on("b") && !p.state().on("c") && !p.events->story.busy() && p.g->troubles.empty(), "e o evento segue pela chave mudada: " + all(p.g->troubles));
        p.tap(K_F9), p.tap(K_TAB), p.tap(K_TAB), type(p, "bau agua"), check(has(shown(p, "evento", "itens"), "O \"baú\" d'água"), "e no nome do evento: " + shown(p, "evento", "itens")), p.tap(K_ENTER), p.frame(3), check(p.talks(), "que começa");
    }
    {                                                       // luta
        Person p(field({{"a.cena.toml", scene(piece("p", "luta", "[0, -25]") + other)}, {"eventos/some.evento.toml", gone}, {"eventos/luta.evento.toml", event("batalha \"ratos\"\nvitoria\nligar \"c\"\nderrota\nligar \"b\"\nfuga\nligar \"c\"\nfim\nvariavel \"n\" poe=1")}}));
        starts(p), p.frame(10), check(p.events->story.busy() && p.said.size() == 1, "a luta começou");
        turns(p, "a"), p.frame(60);
        check(p.state().on("a") && p.state().on("b") && !p.state().on("c") && p.state().number("n") == 1 && p.state().money == 77 && p.said.size() == 1, "a luta acaba pelo caminho dela, o grupo volta, e a chave fica");
        check(!p.events->story.busy() && p.gone("q") && p.g->troubles.empty(), "e o jogo segue: " + all(p.g->troubles));
    }
    for (int wait = 0; wait < 60; wait += 4) {              // viagem: antes, no meio e depois de a cena trocar
        Person p(field({{"a.cena.toml", scene(piece("p", "vai", "[0, -25]") + other)}, {"b.cena.toml", scene(other)}, {"eventos/some.evento.toml", gone}, {"eventos/vai.evento.toml", event("efeito \"escurecer\" quanto=1 segundos=0.3 espera=true\nir cena=\"b.cena.toml\" em=[100, 0]\nefeito \"escurecer\" quanto=0 segundos=0.3 espera=true\nligar \"b\"")}}));
        const std::string when = " (" + std::to_string(wait) + " passos depois)";
        starts(p), p.frame(wait), turns(p, "a"), p.frame(120);
        check(p.g->playing() == "b.cena.toml" && std::fabs(p.at().x - 100) < 1 && p.state().on("a") && p.state().on("b") && p.gone("q"), "a viagem chega, e a chave vai junto" + when + ": " + p.g->playing());
        check(!p.events->story.busy() && p.g->troubles.empty(), "sem aviso" + when + ": " + all(p.g->troubles));
    }
    {                                                       // outra tela que prende: do evento, e de um script
        const std::string screen = "[tela]\nformato = 1\nvolta = \"x\"\n\n[q]\ntipo = \"caixa\"\n\n[x]\ntipo = \"botao\"\nem = \"q\"\ntexto = \"Sair\"\n";
        Person p(field({{"a.cena.toml", scene(piece("p", "abre", "[0, -25]") + other + "\n[s]\nscript.arquivo = \"s.lua\"\n")}, {"telas/t.tela.toml", screen}, {"eventos/some.evento.toml", gone}, {"eventos/abre.evento.toml", event("tela \"t\"\nligar \"b\"")},
            {"eventos/comum.evento.toml", event("fala \"oi\"\nligar \"c\"")}, {"s.lua", "function passo() if apertou('pular') then abrir_tela('t') end end\nfunction acionou(nome) dizer('acionou ' .. nome) end\n"}}));
        starts(p), p.frame(5), check(p.screens->screens.is_open("t"), "a tela do evento abriu");
        turns(p, "a", K_ESCAPE), p.frame(5), check(p.screens->screens.is_open("t") && !p.state().on("b") && p.said.empty(), "Enter e Esc ficaram na de provas: " + all(p.said));
        p.tap(K_ESCAPE), p.frame(5), check(!p.screens->screens.is_open("t") && p.state().on("b") && p.gone("q"), "a do evento fecha com o Esc dela, e ele segue");
        p.said.clear(), p.tap(K_SPACE), p.frame(3), check(p.screens->screens.is_open("t"), "a do script abriu");
        p.tap(K_F9), p.tap(K_TAB), p.tap(K_TAB), type(p, "comum"), p.tap(K_ENTER), p.frame(5), check(!p.trial->open(), "um evento começa com ela aberta");
        for (int i = 0; i < 20 && !p.state().on("c"); i++) p.tap(i % 2 ? K_ENTER : K_ESCAPE), p.frame(20);
        check(p.state().on("c") && !p.screens->screens.is_open("t") && !p.events->story.busy() && p.g->troubles.empty(), "e os dois acabam: " + all(p.g->troubles));
    }
}

static void hundred() {                                     // cem moradores que andam sem parar, cada um com o seu evento em paralelo: quanto um passo custa no jogo
    std::string pieces;
    for (int i = 0; i < 100; i++) pieces += piece(("p" + std::to_string(i)).c_str(), "vai", ("[" + std::to_string(i % 10 * 120 + 200) + ", " + std::to_string(i / 10 * 60 + 100) + "]").c_str());
    Person p(field({{"a.cena.toml", scene(pieces)}, {"eventos/vai.evento.toml", event("mover \"eu\" [\"direita 2\", \"esquerda 2\"] espera=true", "gatilho = \"paralelo\"\n")}}));
    p.frame(30);
    check(p.at("p0").x > 205, "eles andam");
    std::vector<double> each;
    for (int i = 0; i < 600; i++) { const auto a = std::chrono::steady_clock::now(); p.frame(); each.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count()); }
    std::sort(each.begin(), each.end());
    printf("cem peças andando, com evento em paralelo: metade dos quadros do jogo inteiro, sem desenhar, em até %.2f ms, 99 em cada 100 em até %.2f ms\n", each[300], each[594]);
    check(each[300] < 8, "e cabem em meio passo");
}

int main(int argc, char** argv) {
    if (argc < 6) return 2;
    setvbuf(stdout, nullptr, _IONBF, 0);
    root = fs::absolute(argv[1]);
    fs::remove_all(root), fs::create_directories(root);
    setenv("XDG_DATA_HOME", (root / "pessoa").c_str(), 1), setenv("LC_ALL", "pt_BR.UTF-8", 1);
    check(brush.open({argv[2]}), "a letra abre");
    talks(), nothing_lost(), triggers(), routes(), travels(), curtain(), halts(), beside(), dark(), rules(), fights(), real_fight(argv[5]), others(), by_script(), just_given(), changed_by_hand(), broken(), trials(), trials_by_pad(), trials_in_between(), hundred(), village(argv[3], argv[4], argc > 6 && std::string(argv[6]) == "--gravar");
    printf("%d conferências, %d erros\n", done, errors);
    return errors != 0;
}
