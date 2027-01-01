// SPDX-License-Identifier: MIT
// Os módulos de verdade, na ordem do jogador: o que um decide para o outro. Sem placa nem janela, e com o som na memória.
//   atelie_together_test PASTA LETRA.ttf
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <numbers>
#include <set>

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
    explicit Person(const fs::path& folder) {
        auto list = modules(sound);
        size_t at = 0;
        for (size_t i = 0; i < list.size(); i++) if (auto* s = dynamic_cast<GameScreens*>(list[i].get())) screens = s, at = i;
        auto one = std::make_unique<Below>();
        below = one.get();
        list.insert(list.begin() + std::ptrdiff_t(at), std::move(one));
        g = std::make_unique<Game>(std::move(list)), g->says = [this](const std::string& s) { said.push_back(s); };
        std::string why;
        check(g->open(folder.string(), why), "o jogo abre: " + why);
        g->bind(actions);
    }
    GameFrame frame(float seconds = Game::Step) {
        Moment m;
        m.seconds = seconds, m.width = 1280, m.height = 720, m.held = keys, m.fingers = fingers, m.cursor = cursor, actions.read(m);
        GameFrame f{actions, {1280, 720, {}, m.mm, &brush}, seconds, actions.cursor};
        g->update(f);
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

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    root = fs::absolute(argv[1]);
    setenv("XDG_DATA_HOME", (root / "pessoa").c_str(), 1), setenv("LC_ALL", "pt_BR.UTF-8", 1);
    check(brush.open({argv[2]}), "a letra abre");
    hears_the_person(), keeps_one_folder(), shares_the_finger(), waits(), keeps_the_order();
    printf(errors ? "%d erro(s)\n" : "tudo certo\n", errors);
    return errors != 0;
}
