// SPDX-License-Identifier: MIT
// Os módulos de verdade, na ordem do jogador: o que um decide para o outro. Sem placa nem janela, e com o som na memória.
//   atelie_together_test PASTA LETRA.ttf
//   atelie_together_test --percurso JOGO LETRA.ttf PERCURSO PASTA   joga o que o jogador gravou, duas vezes, e depois começa o mesmo jogo pelo dedo
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <numbers>
#include <set>

#include "atelie/game_effects.h"
#include "atelie/game_options.h"
#include "atelie/image.h"
#include "atelie/sound.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0;
static void check(bool right, const std::string& what) { if (!right) errors++, printf("ERRO: %s\n", what.c_str()); }
static std::string all(const std::vector<std::string>& list) { std::string s; for (const auto& one : list) s += one + "\n"; return s; }
static void write(const fs::path& p, const std::string& text) { fs::create_directories(p.parent_path()); check(save_file(p.string(), text.data(), text.size()), "gravar " + p.string()); }
static fs::path root;
static Brush brush;

// Um módulo no lugar em que entram os efeitos: diz o que chegou até ele.
struct Below : Module {
    bool taken = false;
    std::optional<Vec2> mouse;
    void input(Game&, GameFrame& f) override { taken = f.taken, mouse = f.mouse; }
};
struct Person {
    Sound sound{Output::Memory};
    Below* below = nullptr;
    GameScreens* screens = nullptr;
    std::unique_ptr<Game> g;
    Actions actions;
    std::vector<InputEnum> keys;
    std::vector<Finger> fingers;
    std::optional<Vec2> cursor;
    std::vector<std::string> said;
    explicit Person(const fs::path& folder, std::optional<uint64_t> seed = {}) {
        auto list = modules(sound);
        size_t at = 0;
        for (size_t i = 0; i < list.size(); i++) if (auto* s = dynamic_cast<GameScreens*>(list[i].get())) screens = s, at = i;
        auto one = std::make_unique<Below>();
        below = one.get();
        list.insert(list.begin() + std::ptrdiff_t(at), std::move(one));
        g = std::make_unique<Game>(std::move(list)), g->says = [this](const std::string& s) { said.push_back(s); };
        if (seed) g->seed = *seed;
        std::string why;
        check(g->open(folder.string(), why), "o jogo abre: " + why);
        g->bind(actions);
    }
    GameFrame frame(float seconds = Game::Step) {
        Moment m;
        m.seconds = seconds, m.width = 1280, m.height = 720, m.held = keys, m.fingers = fingers, m.cursor = cursor;
        return play(m);
    }
    GameFrame play(const Moment& m) {
        actions.read(m);
        GameFrame f{actions, {m.width, m.height, {}, m.mm, &brush}, m.step(), actions.cursor};
        if (!g->over) g->update(f);
        return f;
    }
    void tap(InputEnum k) { keys = {k}, frame(), keys = {}, frame(), frame(); }
    Region seen(const std::string& id) { for (const auto& s : screens->screens.shown()) if (const auto* p = s.find(id); p && p->seen.w > 0) return p->seen; check(false, "não aparece " + id); return {}; }
    Vec2 middle(const Region& r) { const float s = screens->screens.space.scale; return {(r.x + r.w / 2) * s, (r.y + r.h / 2) * s}; }
    void press(Vec2 p) { fingers = {{1, p.x, p.y}}, frame(), frame(), fingers = {}, frame(), frame(); }
    double number(const std::string& piece, const char* field, size_t i = 0) {
        const Value* v = g->scene().pieces.at(piece).find(field);
        if (!v) return NAN;
        if (const auto* list = v->as<Value::Numbers>()) return list->at(i);
        return *v->as<double>();
    }
    float loud() { sound.mix(.1); float most = 0; for (const float s : sound.mix(.1)) most = std::max(most, std::fabs(s)); return most; }
};

static fs::path field(const std::string& name) {
    const fs::path game = root / "jogo";
    fs::remove_all(game), fs::remove_all(root / "pessoa");
    write(game / "projeto.toml", "[projeto]\nformato = 1\nnome = \"" + name + "\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\n");
    write(game / "a.cena.toml", R"([cena]
formato = 1
tipo = "2d"
script.arquivo = "cena.lua"

[caixa]
corpo.medida = [16, 16]
corpo.tipo = "solto"
lugar.em = [0, -4000]

[heroi]
corpo.medida = [10, 28]
corpo.tipo = "personagem"
lugar.em = [400, -4000]
personagem.velocidade = 80
script.arquivo = "heroi.lua"
)");
    write(game / "telas/menu.tela.toml", "[tela]\nformato = 1\n\n[quadro]\ntipo = \"caixa\"\n\n[seguir]\ntipo = \"botao\"\nem = \"quadro\"\ntexto = \"Seguir\"\n");
    write(game / "telas/placar.tela.toml", "[tela]\nformato = 1\nprende = false\n\n[canto]\ntipo = \"caixa\"\nancora = \"cima-esquerda\"\nlargura = 300\n\n[parar]\ntipo = \"botao\"\nem = \"canto\"\ntexto = \"Parar\"\n");
    write(game / "cena.lua", R"(
function comeco() tocar("tom.wav") end
function acionou(nome)
  dizer("acionou " .. nome)
  if nome == "seguir" then fechar_tela() end
end
)");
    write(game / "heroi.lua", R"(
local passos = 0
function passo()
  passos = passos + 1
  mudar("heroi", "conta.passos", passos)
  mudar("heroi", "conta.relogio", relogio())
  andar("heroi", acao("direita"))
  if dedo() then dizer("dedo") end
  if soltou() then dizer("soltou") end
  if cursor() then dizer("cursor") end
  if apertou("pular") then dizer("pular") end
  if apertou("agir") then abrir_tela("menu") end
  if apertou("cima") then abrir_tela("placar") end
  if apertou("baixo") then abrir_opcoes() end
  if apertou("voltar") then guardar({moedas = 3}) mudar_opcao("som.geral", 40) end
end
)");
    std::vector<float> wave;
    for (int i = 0; i < 48000 * 8; i++) wave.push_back(.5f * std::sin(float(i) * 2 * std::numbers::pi_v<float> * 300 / 48000));
    const auto bytes = wav(wave, 48000, 1);
    check(save_file((game / "tom.wav").string(), bytes.data(), bytes.size()), "o som de prova");
    return game;
}
static bool near(double a, double b, double by = .006) { return std::fabs(a - b) < by; }

// O volume da pessoa: ao abrir, antes do primeiro quadro, e na hora em que ela o muda na tela, com o jogo à espera.
static void hears_the_person() {
    const fs::path game = field("junto");
    {
        Person p(game);
        check(near(p.loud(), .5), "sem opções, o som do começo toca inteiro: " + std::to_string(p.loud()) + all(p.g->troubles));
    }
    write(root / "pessoa/atelie/junto/opcoes.toml", "[opcoes]\nformato = 1\nsom.geral = 50\n");
    Person p(game);
    check(near(p.loud(), .25), "o som que um script toca ao abrir já sai no volume da pessoa: " + std::to_string(p.loud()));
    p.frame(), p.tap(K_S);
    check(p.screens->screens.top() == "opcoes", "as opções abrem");
    const auto tabs = p.screens->screens.shown()[0].find("partes")->tabs;
    for (const auto& [name, r] : tabs) if (name == "som") p.press(p.middle(r));
    p.press(p.middle(p.seen("som-geral")));
    const double before = p.g->settings.number("som.geral");
    p.keys = {K_LEFTARROW};
    const GameFrame f = p.frame();                          // um quadro só, com o jogo à espera
    const double after = p.g->settings.number("som.geral");
    check(f.held && after < before, "a seta muda o volume na tela: " + std::to_string(before) + " e " + std::to_string(after));
    const float now = p.loud();
    check(near(now, .5 * after / 100, .002), "e o som muda no mesmo quadro: " + std::to_string(now) + " em " + std::to_string(after));
}

// As partidas e as opções da pessoa ficam numa pasta só, e dois jogos de nome parecido não dividem a deles.
static void keeps_one_folder() {
    Person p(field("Ação & mar"));
    p.frame(), p.tap(K_BACKSPACE);
    for (int i = 0; i < 70; i++) p.frame();
    std::set<std::string> found;
    for (const auto& f : fs::recursive_directory_iterator(root / "pessoa")) if (f.is_regular_file()) found.insert(f.path().lexically_relative(root / "pessoa").string());
    std::string list;
    for (const auto& f : found) list += f + "\n";
    check(found == std::set<std::string>{"atelie/Ação-%26-mar/automatico.partida.toml", "atelie/Ação-%26-mar/opcoes.toml"}, "uma pasta só, com as duas coisas:\n" + list + all(p.g->troubles));
    std::set<std::string> apart;
    for (const char* name : {"a b", "a-b", "a_b", "a/b", "a%2Db", "a.b", "a..b"}) apart.insert(person_folder(name));
    check(apart.size() == 7, "cada nome tem a sua pasta");
    for (const auto& one : apart) check(fs::path(one).parent_path() == root / "pessoa/atelie" && one == fs::path(one).lexically_normal(), "dentro da do Ateliê: " + one);
}

// O que está sobre um botão do placar é dele. O resto é do jogo.
static void shares_the_finger() {
    Person p(field("junto"));
    p.frame(), p.tap(K_W), p.frame();
    check(p.screens->screens.is_open("placar") && !p.screens->screens.grabs(), "o placar abre, e não prende: " + all(p.g->troubles));
    const Vec2 button = p.middle(p.seen("parar")), away{900, 500};
    using Said = std::set<std::string>;
    const auto heard = [&](auto act) { p.said.clear(), act(); return Said(p.said.begin(), p.said.end()); };
    const auto show = [&] { return ": " + all(p.said); };
    check(heard([&] { p.press(button); }) == Said{"acionou parar"}, "o dedo no botão só o aciona: nem dedo(), nem soltou(), nem cursor(), nem pular" + show());
    check(heard([&] { p.press(away); }) == Said{"dedo", "soltou", "cursor", "pular"}, "fora dele, chega tudo ao jogo" + show());
    check(heard([&] { p.fingers = {{1, button.x, button.y}}, p.frame(), p.fingers = {{1, away.x, away.y}}, p.frame(), p.frame(), p.fingers = {}, p.frame(), p.frame(); }).empty(), "o que começou no botão e saiu dele continua não sendo do jogo" + show());
    check(heard([&] { p.fingers = {{1, button.x, button.y}, {2, away.x, away.y}}, p.frame(), p.frame(); }).contains("dedo"), "com um no botão, o outro é do jogo" + show());
    p.fingers = {}, p.frame(), p.frame();
    // o mouse, sem apertar e apertado
    check(heard([&] { p.cursor = button, p.frame(), p.frame(); }).empty() && !p.below->mouse, "o cursor sobre o botão é dele" + show());
    check(heard([&] { p.cursor = away, p.frame(), p.frame(); }) == Said{"cursor"} && p.below->mouse, "fora, é do jogo" + show());
    check(heard([&] { p.cursor = button, p.press(button); }) == Said{"acionou parar"}, "o clique no botão só o aciona" + show());
    p.cursor.reset();

    // Uma que prende fica com tudo, e o dedo que já estava na tela some sem soltar.
    p.fingers = {{7, away.x, away.y}}, p.frame(), p.keys = {K_E}, p.frame();
    check(p.screens->screens.grabs(), "o menu abre");
    check(heard([&] { p.keys = {}, p.cursor = away, p.frame(), p.fingers = {}, p.frame(), p.press(away); }).empty(), "com o menu, nada chega ao jogo" + show());
    p.cursor.reset(), p.screens->screens.close("menu"), p.said.clear(), p.frame(), p.frame();
    check(p.said.empty(), "nem quando ele fecha" + show());
}

// A tela que um script abre no meio de um quadro de vários passos para o jogo ali, com o relógio e a física.
static void waits() {
    Person p(field("junto"));
    p.frame(), p.frame();
    const double steps = p.number("heroi", "conta.passos");
    p.keys = {K_E}, p.frame(Game::Step * 4);
    check(p.screens->screens.grabs() && p.number("heroi", "conta.passos") == steps + 1, "o passo que abriu a tela é o último: andou " + std::to_string(p.number("heroi", "conta.passos") - steps));
    const double clock = p.number("heroi", "conta.relogio"), fell = p.number("caixa", "lugar.em", 1);
    p.keys = {};
    for (int i = 0; i < 30; i++) p.frame(Game::Step * 2);
    check(p.number("heroi", "conta.passos") == steps + 1 && p.number("caixa", "lugar.em", 1) == fell, "com a tela aberta, ninguém anda nem cai");
    p.press(p.middle(p.seen("seguir"))), p.frame();
    const double passed = p.number("heroi", "conta.passos") - steps - 1;
    check(passed >= 1 && passed < 6 && near(p.number("heroi", "conta.relogio") - clock, passed * double(Game::Step), 1e-4) && p.number("caixa", "lugar.em", 1) > fell, "fechada, o relógio e a queda seguem de onde estavam, sem recuperar a espera: " + std::to_string(passed) + " passos");
}

// O que a ordem da lista e a do passo decidem.
static void keeps_the_order() {
    Person p(field("junto"));
    p.frame();
    const double x = p.number("heroi", "lugar.em");
    p.keys = {K_D}, p.frame();
    check(p.number("heroi", "lugar.em") > x + .01, "a física anda depois do script: o que ele pediu já move a peça no mesmo passo");
    p.keys = {}, p.frame(), p.tap(K_E);
    p.said.clear(), p.keys = {K_SPACE}, p.frame();
    check(p.below->taken, "a tela pega a entrada antes de quem está por baixo");
    p.frame(), p.keys = {}, p.frame(), p.frame();
    check(all(p.said) == "acionou seguir\n", "o espaço aciona o botão, e o jogo não pula: " + all(p.said));
    p.tap(K_SPACE);
    check(all(p.said) == "acionou seguir\npular\n", "o seguinte já é do jogo: " + all(p.said));
}

// Os movimentos dos efeitos em cada tipo de corpo, ligados e desligados: onde a peça fica, e o que o corpo dela conta aos scripts. O guia diz a mesma coisa, em
// docs/movimentos-e-efeitos.md.
static void moves_bodies() {
    const std::string box = "corpo.medida = [16, 16]\n", hero = "corpo.medida = [10, 28]\npersonagem.velocidade = 80\n";
    for (const std::string kind : {"parado", "levado", "solto", "personagem"}) for (const std::string effect : {"deslizar", "rodar", "virar"}) for (const bool on : {true, false}) {
        const std::string what = effect + " em " + kind + (on ? "" : ", desligado") + ": ", call = effect == "deslizar" ? "deslizar('p', {60, ler('p', 'lugar.em')[2]}, .3, 'reta', 'fim')" : effect == "rodar" ? "rodar('p', 90, .3, 'reta', 'fim')" : "virar{peca = 'p', segundos = .4, aviso = 'fim'}";
        const fs::path game = field("corpos");
        write(game / "a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[chao]\ncorpo.medida = [800, 20]\ncorpo.tipo = \"parado\"\nlugar.em = [0, 10]\n\n[outra]\ncorpo.medida = [16, 16]\ncorpo.tipo = \"solto\"\nlugar.em = [30, -8]\n\n[p]\nscript.arquivo = \"p.lua\"\ncorpo.tipo = \"" + kind + "\"\nlugar.em = [0, " + (kind == "personagem" ? "-14]\n" + hero : "-8]\n" + box));
        write(game / "p.lua", "function passo()\n  if acao('direita') > 0 then andar('p', 1) end\n  if apertou('agir') then " + call + " end\n  velocidade('p')\nend\nfunction fim() dizer('fim') end\nfunction largou(q) dizer('largou ' .. q) end\nfunction encostou(q) dizer('encostou ' .. q) end\n");
        if (effect != "deslizar") {                         // a outra só serve para ser empurrada
            std::string text = "";
            for (const auto b : load_file((game / "a.cena.toml").string())) text += char(b);
            const size_t from = text.find("[outra]");
            write(game / "a.cena.toml", text.erase(from, text.find("[p]") - from));
        }
        Person p(game);
        for (const auto& o : GameEffects().options()) if (o.otherwise) p.g->settings.set(o.field, on);
        for (int i = 0; i < 30; i++) p.frame();             // assenta
        check(p.g->troubles.empty(), what + "a cena abre: " + all(p.g->troubles));
        const bool walks = kind == "personagem" && effect == "virar";  // este vira andando
        if (walks) p.keys = {K_D}, p.frame(), p.frame(), p.frame(), p.frame(), p.frame(), p.frame(), p.frame(), p.frame(), p.frame(), p.frame();
        const double low = p.number("p", "lugar.em", 1), crate = effect == "deslizar" ? p.number("outra", "lugar.em") : 0;
        p.said.clear(), p.keys = {K_E};
        if (walks) p.keys.push_back(K_D);
        p.frame(), p.keys = walks ? std::vector<InputEnum>{K_D} : std::vector<InputEnum>{};
        double least = 1, slowest = 1e9, last = p.number("p", "lugar.em"), sunk = 0;
        for (int i = 0; i < 40; i++) {
            p.frame();
            const double x = p.number("p", "lugar.em"), wide = p.number("p", "lugar.escala");
            if (!std::isnan(wide)) least = std::min(least, wide);
            slowest = std::min(slowest, x - last), last = x, sunk = std::max(sunk, std::fabs(p.number("p", "lugar.em", 1) - low));
        }
        const std::string heard = all(p.said);
        const bool ends = heard.find("fim\n") != heard.npos, floor = heard.find("largou chao") == heard.npos;
        check(ends && p.g->troubles.empty(), what + "acaba, com o aviso, e o corpo continua valendo: " + all(p.g->troubles));
        check(effect != "rodar" || (kind == "solto" ? p.number("p", "lugar.giro") > 45 : p.number("p", "lugar.giro") == 90), what + "chega ao ângulo");
        if (effect == "virar") {
            check((least < .02) == on && p.g->scene().pieces.at("p").find("lugar.escala"), what + "a imagem estreita só com o efeito ligado: " + std::to_string(least));
            check(floor && sunk < .5, what + "quem está no chão continua nele, sem soltar nem afundar: " + std::to_string(sunk) + "\n" + heard);
            check(!walks || slowest > 1, what + "e não perde velocidade: " + std::to_string(slowest) + " no passo mais curto");
        }
        if (effect == "deslizar") {
            const double pushed = p.number("outra", "lugar.em") - crate;
            check(near(p.number("p", "lugar.em"), 60, .01), what + "chega ao lugar: " + std::to_string(p.number("p", "lugar.em")));
            check(!on ? pushed == 0 : kind == "levado" ? pushed > 30 : pushed < 2, what + "só o levado empurra quem encontra, e só com o efeito ligado: " + std::to_string(pushed));
            check((heard.find("encostou outra") != heard.npos) == on, what + "e desligado passa sem encostar:\n" + heard);
        }
        if (effect == "rodar") check(floor || (kind == "solto" && on), what + "só o solto levanta do chão com as próprias quinas:\n" + heard);
    }
}

// Abrir outro projeto com os mesmos módulos é começar do zero; e um caminho relativo vale como o inteiro.
// Quanto do escuro cobre a tela, e se a cena está com outro tom.
static float darkness(Person& p) {
    p.g->show(1280, 720);
    const int layer = p.g->sprites.find_layer("#escuro");
    for (const Sprite& s : p.g->sprites.list) if (s.layer == layer) return s.color.a;
    return 0;
}
static bool tinted(Person& p) {
    p.g->show(1280, 720);
    const int layer = p.g->sprites.find_layer("#escuro");
    for (const Sprite& s : p.g->sprites.list) if (s.layer != layer && s.color.r < .9f) return true;
    return false;
}

static void opens_another() {
    const fs::path first = field("primeiro"), second = root / "outro";
    fs::remove_all(second), fs::create_directories(second);
    write(first / "projeto.toml", "[projeto]\nformato = 1\nnome = \"primeiro\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\nsom.volume = 0.5\n");
    for (const char* name : {"a.cena.toml", "heroi.lua", "tom.wav"}) fs::copy_file(first / name, second / name);
    write(second / "projeto.toml", "[projeto]\nformato = 1\nnome = \"segundo\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\n");
    write(second / "cena.lua", "function comeco() tocar('tom.wav') dizer('sorte ' .. sortear(1, 1000000000)) end");
    write(first / "cena.lua", "function comeco() sortear(1, 6) end");
    Person p(first);
    for (int i = 0; i < 30; i++) p.frame();
    p.g->settings.set("som.geral", 50);
    const uint64_t seed = p.g->seed;
    std::string why;
    fs::current_path(root);
    check(!p.g->open("nada", why) && !why.empty() && p.g->project.name == "primeiro", "projeto que não abre não derruba o que está aberto");
    p.frame(), why.clear(), p.said.clear();
    const bool second_opens = p.g->open("outro", why);
    check(second_opens && p.g->path("x") == (second / "x").string(), "o segundo abre, por um caminho relativo: " + why);
    check(near(p.loud(), .5), "e não herda o volume do projeto nem o da pessoa no outro: " + std::to_string(p.loud()));
    p.frame();
    check(near(p.number("heroi", "conta.relogio"), double(Game::Step), 1e-6), "nem o relógio: " + std::to_string(p.number("heroi", "conta.relogio")));
    Person alone(second);
    const std::string luck = p.said.empty() ? "" : p.said[0];
    check(p.g->seed != seed && luck.starts_with("sorte "), "nem a semente");
    std::vector<std::string> heard;
    Sound quiet{Output::Memory};
    Game same(modules(quiet));
    same.seed = p.g->seed, same.says = [&](const std::string& s) { heard.push_back(s); };
    check(same.open(second.string(), why) && !heard.empty() && heard[0] == luck, "os sorteios são os da semente nova, do começo: " + luck);
    p.tap(K_BACKSPACE), p.frame();
    check(fs::exists(root / "pessoa/atelie/segundo/automatico.partida.toml") && !fs::exists(root / "pessoa/atelie/primeiro/automatico.partida.toml") && fs::exists(root / "pessoa/atelie/primeiro/opcoes.toml"), "e cada um guarda na pasta dele");

    // as fichas de um caminho relativo, e o atalho para fora
    write(second / "fichas/heroi.tipo.toml", "[tipo]\nformato = 1\nnome = \"Herói\"\n\n[campos.vida]\nnome = \"Vida\"\ntipo = \"inteiro\"\nde = 1\nate = 999\npadrao = 10\n");
    write(root / "fora.fichas.toml", "[fichas]\nformato = 1\n\n[ana]\nvida = 30\n");
    write(second / "cena.lua", "function comeco() dizer('fichas ' .. #fichas('heroi')) end");
    fs::copy_file(root / "fora.fichas.toml", second / "fichas/heroi.fichas.toml");
    p.said.clear(), why.clear();
    const bool cards = p.g->open("outro", why);
    check(cards && all(p.said) == "fichas 1\n", "as fichas abrem por um caminho relativo: " + why + all(p.said) + all(p.g->troubles));
    fs::remove(second / "fichas/heroi.fichas.toml"), fs::create_symlink(root / "fora.fichas.toml", second / "fichas/heroi.fichas.toml"), why.clear();
    const bool link = p.g->open("outro", why);
    check(!link && why.find("fica fora da pasta do projeto") != why.npos, "e o atalho que leva para fora é recusado também assim: " + why);

    // o escuro e o tom de um não ficam por cima do menu do outro, que segura o jogo e não deixa vir o primeiro passo
    fs::remove_all(second / "fichas"), fs::create_directories(second / "telas");
    const std::string seen = "mudar(criar{nome = 'Figura', em = {0, 0}}, 'imagem.arquivo', 'figura.png')";  // em que o tom aparece
    write(second / "telas/menu.tela.toml", "[tela]\nformato = 1\n\n[ir]\ntipo = \"botao\"\ntexto = \"Ir\"\n");
    write(second / "cena.lua", "function comeco() " + seen + " abrir_tela('menu') end");
    write(first / "cena.lua", "function comeco() " + seen + " escurecer(1, 0) tom({.2, .2, .2}, 0) end"), why.clear();
    Person night(first);
    for (int i = 0; i < 5; i++) night.frame();
    check(darkness(night) == 1 && tinted(night), "o primeiro está escuro");
    const bool menu = night.g->open("outro", why);
    check(menu && darkness(night) == 0 && !tinted(night), "e o segundo abre claro, já no primeiro quadro: " + why + std::to_string(darkness(night)));
    night.frame();
    check(darkness(night) == 0 && !tinted(night), "e continua claro, com o menu aberto");
}

// O que o script pede já, no começo, está na tela antes do primeiro passo.
static void opens_dark() {
    const fs::path game = field("escuro");
    write(game / "cena.lua", "function comeco() local f = escurecer(1, 0) escurecer{quanto = 0, segundos = .5, depois = f} abrir_tela('menu') end");
    Person p(game);
    const auto dark = [&] { return darkness(p); };
    check(dark() == 1, "a cena que abre escurecida não aparece clara antes do primeiro passo: " + std::to_string(dark()));
    p.frame(), p.frame();
    for (int i = 0; i < 20; i++) p.frame();
    check(dark() == 0, "e clareia também com um menu que segura o jogo: " + std::to_string(dark()));
    p.screens->screens.close("menu");
    for (int i = 0; i < 40; i++) p.frame();
    check(dark() == 0, "e fica clara: " + std::to_string(dark()));

    // o preto pedido no passo em que a tela abre, ou no de antes, fica atrás dela
    for (const int after : {0, 1, 3}) {
        write(game / "cena.lua", "local n = 0 function passo() n = n + 1 if n == 30 then escurecer(1, 0) end if n == " + std::to_string(30 + after) + " then abrir_tela('menu') end end");
        Person black(game);
        for (int i = 0; i < 60; i++) black.frame();
        check(darkness(black) == 1, "o escuro de zero segundo vale já, com a tela aberta " + std::to_string(after) + " passos depois: " + std::to_string(darkness(black)));
    }

    // a cena que saiu no escuro leva a um menu que não pede escuro: ele clareia com o relógio do quadro, sem dar passo
    const auto bytes = load_file((game / "a.cena.toml").string());
    std::string other(bytes.begin(), bytes.end());
    other.replace(other.find("cena.lua"), 8, "menu.lua"), write(game / "b.cena.toml", other);
    write(game / "menu.lua", "function comeco() abrir_tela('menu') end");
    write(game / "cena.lua", "local n = 0 function comeco() escurecer(1, 0) end function passo() n = n + 1 if n == 5 then abrir('b.cena.toml') end end");
    Person out(game);
    for (int i = 0; i < 6; i++) out.frame();
    check(out.g->playing() == "b.cena.toml" && darkness(out) > .5f, "a troca para o menu não dá clarão: " + out.g->playing() + std::to_string(darkness(out)));
    const std::string still = out.g->scene().write();
    for (int i = 0; i < 20; i++) out.frame();
    check(darkness(out) == 0, "e o menu não fica preto: " + std::to_string(darkness(out)));
    check(out.g->scene().write() == still, "sem que a cena ande");
}
// O tom da figura, no canal vermelho.
static float shade(Person& p) {
    p.g->show(1280, 720);
    const int layer = p.g->sprites.find_layer("#escuro");
    for (const Sprite& s : p.g->sprites.list) if (s.layer != layer) return s.color.r;
    return -1;
}
// Todo par de escuro e tom pedidos no começo de uma cena, venha ela de onde vier, com uma tela que prende e sem ela. Um canal não mexe no outro.
static void opens_every_way() {
    struct Ask { const char* lua; float held, free; };      // o pedido; o que se vê com a tela aberta; e o que se vê depois
    const Ask veils[] = {{"", 0, 0}, {"escurecer(0, 0)", 0, 0}, {"escurecer(1, 0)", 1, 1}, {"escurecer(0, .3)", 0, 0}, {"escurecer(1, .3)", 0, 1},
        {"escurecer{quanto = 0, segundos = .3, depois = escurecer(1, 0)}", 0, 0}, {"escurecer{quanto = 1, segundos = .3, depois = escurecer(0, .1)}", 0, 1}};
    const Ask tones[] = {{"", 1, 1}, {"tom({1, 1, 1}, 0)", 1, 1}, {"tom({.4, 1, 1}, 0)", .4f, .4f}, {"tom({1, 1, 1}, .3)", 1, 1}, {"tom({.4, 1, 1}, .3)", 1, .4f}, {"tom{cor = {1, 1, 1}, segundos = .3, depois = tom({.4, 1, 1}, 0)}", 1, 1}};
    const fs::path game = field("pares"), other = root / "outro";
    const std::string figure = "mudar(criar{nome = 'Figura', em = {0, 0}}, 'imagem.arquivo', 'figura.png') ";
    const auto bytes = load_file((game / "a.cena.toml").string());
    std::string next(bytes.begin(), bytes.end());
    next.replace(next.find("cena.lua"), 8, "b.lua"), write(game / "b.cena.toml", next);
    fs::remove_all(other), fs::copy(game, other, fs::copy_options::recursive);
    write(other / "projeto.toml", "[projeto]\nformato = 1\nnome = \"outro\"\ncena = \"b.cena.toml\"\npontos_por_metro = 16\n");
    enum { First, Calm, Hurried, Project };                 // a primeira; troca com a tela calma; troca logo depois de outra; e outro projeto
    const char* ways[] = {"a primeira cena", "a troca de cena", "a troca logo depois de outra", "outro projeto"};
    for (const int way : {First, Calm, Hurried, Project}) for (const Ask& v : veils) for (const Ask& t : tones) for (const bool held : {true, false}) {
        const std::string begins = "function comeco() " + figure + v.lua + " " + t.lua + (held ? " abrir_tela('menu')" : "") + " end";
        write(game / "b.lua", begins), write(other / "b.lua", begins);
        write(game / "cena.lua", way == First ? begins : "local n = 0 function comeco() " + figure + "escurecer(1, 0) tom({.2, 1, 1}, 0) end function passo() n = n + 1 if n == " +
            std::string(way == Calm ? "60" : way == Hurried ? "2" : "0") + " then abrir('b.cena.toml') end end");
        Person p(game);
        const std::string what = std::string(ways[way]) + ", '" + v.lua + "' e '" + t.lua + (held ? "', com a tela que prende" : "', sem tela") + ": ";
        if (way != First) for (int i = 0; i < (way == Calm ? 61 : 3); i++) p.frame();
        std::string why;
        if (way == Project) check(darkness(p) == 1 && p.g->open("outro", why), what + "o outro abre: " + why);
        const auto sees = [&](float dark, float tone, const char* when) {
            check(near(darkness(p), double(dark), .01) && near(shade(p), double(tone), .01), what + when + ", escuro " + std::to_string(darkness(p)) + " e tom " + std::to_string(shade(p)));
        };
        for (int i = 0; i < 40; i++) p.frame();
        if (held) {
            sees(v.held, t.held, "com ela aberta"), p.screens->screens.close("menu");
            for (int i = 0; i < 40; i++) p.frame();
        }
        sees(v.free, t.free, "no fim");
    }
}
// Uma tela que prende abre no meio do caminho. Na tela, o que clareia acaba e o que escurece espera; e ao soltar nada volta a escurecer. A cena anda como se nada fosse.
static void pauses_halfway() {
    struct Way { const char* name; const char* lua; bool clears; const char* at_20 = nullptr; const char* at_24 = ""; };  // o que se pede pouco antes da pausa, e no passo dela; com `at_20`, a tela está toda escura
    const Way ways[] = {
        {"clareia", "escurecer{quanto = 0, segundos = 1, aviso = 'acabou', depois = escurecer(1, 0)} tom{cor = {1, 1, 1}, segundos = 1, depois = tom({.4, 1, 1}, 0)}", true},
        {"escurece", "escurecer{quanto = 1, segundos = 1, aviso = 'acabou'} tom({.4, 1, 1}, 1)", false},
        {"escurece e depois clareia", "escurecer{quanto = 0, segundos = .5, aviso = 'acabou', depois = escurecer(1, .8)} tom{cor = {1, 1, 1}, segundos = .5, depois = tom({.4, 1, 1}, .8)}", false},
        {"clarear na fila, superado por um escuro mais novo", "escurecer(1, 0) tom({.4, 1, 1}, 0) local f = escurecer(1, 1) escurecer{quanto = 0, segundos = .5, depois = f, aviso = 'acabou'} tom{cor = {1, 1, 1}, segundos = .5, depois = f}", false, "escurecer(1, 0) tom({.4, 1, 1}, 0)"},
        {"clarear superado, e quem ele espera apressado na hora", "escurecer(1, 0) tom({.4, 1, 1}, 0) f = escurecer(1, 1) escurecer{quanto = 0, segundos = .5, depois = f, aviso = 'acabou'} tom{cor = {1, 1, 1}, segundos = .5, depois = f}", false, "escurecer(1, 0) tom({.4, 1, 1}, 0)", "apressar_movimento(f)"},
        {"clarear depois de quem já acabou", "f = escurecer(1, 0) tom({.4, 1, 1}, 0)", true, "", "escurecer{quanto = 0, segundos = .5, depois = f, aviso = 'acabou'} tom{cor = {1, 1, 1}, segundos = .5, depois = f}"},
        {"dois na fila do mesmo, e o último escurece", "escurecer(1, 0) tom({.4, 1, 1}, 0) local f = escurecer(1, 1) escurecer{quanto = 0, segundos = .5, depois = f} escurecer{quanto = 1, segundos = .5, depois = f, aviso = 'acabou'} "
            "tom{cor = {1, 1, 1}, segundos = .5, depois = f} tom{cor = {.4, 1, 1}, segundos = .5, depois = f}", false, ""},
        {"clarear na fila de um que leva tempo", "escurecer(1, 0) tom({.4, 1, 1}, 0) local f = escurecer(1, 1) escurecer{quanto = 0, segundos = .5, depois = f, aviso = 'acabou'} tom{cor = {1, 1, 1}, segundos = .5, depois = f}", false, ""}};
    for (const Way& way : ways) {
        const fs::path game = field("meio");
        const auto script = [&](const char* at_24) { write(game / "cena.lua", "local n = 0 function comeco() mudar(criar{nome = 'Figura', em = {0, 0}}, 'imagem.arquivo', 'figura.png') " + std::string(way.lua) +
            " end function passo() n = n + 1 if n == 20 then " + (way.at_20 ? way.at_20 : "") + " end if n == 24 then " + way.at_24 + " " + at_24 + " end end function acabou() dizer('acabou no passo ' .. n) end"); };
        const std::string what = std::string(way.name) + ": ";
        script("");
        Person straight(game);
        script("abrir_tela('menu')");
        Person paused(game);
        for (int i = 0; i < 24; i++) paused.frame(), straight.frame();
        const float dark = darkness(paused), tone = shade(paused);
        check(way.at_20 ? near(dark, 1) && near(tone, .4) : dark > .1f && dark < .95f && tone > .41f && tone < .99f, what + "a pausa é onde devia: " + std::to_string(dark) + " " + std::to_string(tone));
        const std::string still = paused.g->scene().write();
        for (int i = 0; i < 40; i++) paused.frame();
        check(near(darkness(paused), way.clears ? 0 : double(dark), .03) && near(shade(paused), way.clears ? 1 : double(tone), .03), what + "com a tela aberta, " + std::to_string(darkness(paused)) + " e " + std::to_string(shade(paused)));
        check(paused.g->scene().write() == still && paused.said.empty(), what + "sem passo nem aviso");
        paused.screens->screens.close("menu");
        float most = darkness(paused), least = shade(paused), apart = 0;
        for (int i = 0; i < 100; i++) {
            paused.frame(), straight.frame();
            most = std::max(most, darkness(paused)), least = std::min(least, shade(paused));
            apart = std::max({apart, std::fabs(darkness(paused) - darkness(straight)), std::fabs(shade(paused) - shade(straight))});
        }
        check(!way.clears || (most == 0 && least == 1), what + "ao soltar não escurece de novo: " + std::to_string(most) + " " + std::to_string(least));
        check(way.clears || apart < .03f, what + "ao soltar, cada quadro é o de quem não parou: " + std::to_string(apart));
        check(near(darkness(paused), darkness(straight)) && near(shade(paused), shade(straight)), what + "e acaba como quem não parou");
        check(all(paused.said) == all(straight.said) && paused.said.size() == 1, what + "com o aviso no mesmo passo: " + all(paused.said) + all(straight.said));
    }
}

// O jogo de exemplos/moedas, do menu ao fim.
static void route(const fs::path& game, const char* file) {
    const auto bytes = load_file(file);
    std::vector<Moment> list;
    std::string why;
    check(read_moments({bytes.begin(), bytes.end()}, list, why) && list.size() > 300, "o percurso se lê: " + why);
    std::vector<std::string> laps;
    for (int lap = 0; lap < 2; lap++) {
        fs::remove_all(root / "pessoa");
        Person p(game, 7);
        bool won = false;
        for (const Moment& m : list) p.play(m), won |= p.screens->screens.is_open("vitoria");
        std::string end = all(p.said) + p.g->playing() + "\n" + p.g->scene().write();
        for (const char* name : {"automatico.partida.toml", "opcoes.toml"}) for (const auto b : load_file((root / "pessoa/atelie/Três-moedas" / name).string())) end += char(b);
        check(won && p.g->over && p.said.size() == 3 && p.g->troubles.empty(), "vai do menu à vitória, e sai pelo menu: " + all(p.said) + all(p.g->troubles));
        laps.push_back(end);
    }
    check(laps[0] == laps[1] && laps[0].find("moeda-3") != laps[0].npos, "e termina igual duas vezes:\n" + laps[0] + "---\n" + laps[1]);

    fs::remove_all(root / "pessoa");
    Person p(game, 7);
    p.frame(), p.press(p.middle(p.seen("jogar"))), p.frame();
    check(p.g->playing() == "cenas/fase.cena.toml", "pelo dedo, o menu também começa o jogo");
    for (int i = 0; i < 40; i++) p.frame();
    p.press(p.middle(p.seen("pausar")));
    check(p.screens->screens.top() == "pausa", "e o botão do placar pausa");
    const double y = p.number("heroi", "lugar.em", 1);
    for (int i = 0; i < 10; i++) p.frame();
    check(p.number("heroi", "lugar.em", 1) == y && p.g->troubles.empty(), "sem que o herói pule: " + all(p.g->troubles));
}

int main(int argc, char** argv) {
    const bool play = argc == 6 && std::string(argv[1]) == "--percurso";
    if (argc != 3 && !play) return 2;
    root = fs::absolute(argv[play ? 5 : 1]);
    setenv("XDG_DATA_HOME", (root / "pessoa").c_str(), 1), setenv("LC_ALL", "pt_BR.UTF-8", 1);
    check(brush.open({argv[play ? 3 : 2]}), "a letra abre");
    if (play) return route(fs::absolute(argv[2]), argv[4]), printf(errors ? "%d erro(s)\n" : "tudo certo\n", errors), errors != 0;
    hears_the_person(), keeps_one_folder(), shares_the_finger(), waits(), keeps_the_order(), moves_bodies(), opens_another(), opens_dark(), opens_every_way(), pauses_halfway();
    printf(errors ? "%d erro(s)\n" : "tudo certo\n", errors);
    return errors != 0;
}
