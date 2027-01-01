// SPDX-License-Identifier: MIT
// O jogador que usa as regras do mapa: o script pergunta, a física segura, e a viagem leva de um mapa a outro. Sem placa nem janela.
//   atelie_game_maps_test PASTA                                   monta nela mapas pequenos e confere
//   atelie_game_maps_test --percurso JOGO PERCURSO PASTA          joga duas vezes o que está gravado, no jogo que exemplos/mapas/criar.py pôs em JOGO
//   atelie_game_maps_test --refazer JOGO PERCURSO PASTA           joga a história daqui e a grava em PERCURSO
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "atelie/game_effects.h"
#include "atelie/game_maps.h"
#include "atelie/image.h"
#include "atelie/sound.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0;
static void check(bool right, const std::string& what) { if (!right) errors++, printf("ERRO: %s\n", what.c_str()); }
static std::string all(const std::vector<std::string>& list) { std::string s; for (const auto& one : list) s += one + "\n"; return s; }
static fs::path root, game;
static void write(const std::string& name, const std::string& text) {
    fs::create_directories((game / name).parent_path());
    check(save_file((game / name).string(), text.data(), text.size()), "gravar " + name);
}
static bool near(double a, double b, double by = .1) { return std::fabs(a - b) < by; }

struct Person {
    Sound quiet{Output::Memory};
    GameMaps* maps = nullptr;
    std::unique_ptr<Game> g;
    Actions actions;
    std::vector<std::string> said;
    std::vector<InputEnum> keys;
    std::string tape = MomentsHeader;
    Moment last;
    explicit Person(const fs::path& folder = game, uint64_t seed = 7, bool clean = true) {
        auto list = modules(quiet);
        for (auto& m : list) if (auto* one = dynamic_cast<GameMaps*>(m.get())) maps = one;
        g = std::make_unique<Game>(std::move(list)), g->says = [this](const std::string& s) { said.push_back(s); }, g->seed = seed;
        std::string why;
        const bool good = g->open(folder.string(), why);
        check(good && (!clean || g->troubles.empty()), "o jogo abre: " + why + all(g->troubles));
        g->bind(actions);
    }
    void frame() {
        Moment m;
        m.seconds = Game::Step, m.width = 1280, m.height = 720, m.held = keys;
        tape += write_moment(m, last), last = m, play(m);
    }
    void play(const Moment& m) { actions.read(m); GameFrame f{actions, {m.width, m.height, {}, m.mm}, m.step(), {}}; if (!g->over) g->update(f); }
    void frames(int n) { while (n-- > 0) frame(); }
    void tap(InputEnum k) { keys = {k}, frame(), keys = {}, frame(); }
    template <class F> bool until(F done, int most = 600) { while (most-- > 0) { if (done()) return true; frame(); } return done(); }
    Vec2 at(const char* id = "heroi") { const Vec3 v = g->scene().place(id).at; return {v.x, v.y}; }
    std::string map(const char* id = "mapa") { const auto p = g->editor().piece(id); return p ? p->text("mapa.arquivo") : ""; }
    std::string told() { std::string s; for (const auto& one : std::exchange(said, {})) s += (s.empty() ? "" : " / ") + one; return s; }
    void clean(const std::string& where) { check(g->troubles.empty(), where + ": " + all(g->troubles)); }
};

// Uma sala de 10 × 6 azulejos de 16 pontos, com chão na fileira 5; `more` são as regras, e `rows`, mais fileiras.
static std::string room(const std::string& more = "", const std::string& rows = "") {
    return "[mapa]\nformato = 1\nfolha.arquivo = \"folha.png\"\nfolha.azulejo = [16, 16]\nfolha.colunas = 8\n\n[terreno.pedra]\nregra = \"um\"\nprimeiro = 0\nsolido = true\n\n" + more +
           "\n[camada.chao]\nordem = 0\n" + rows + "y5.x0 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0]\n";
}
static std::string door(const char* id, int x, const char* to, int at, const char* side = "") {
    return "[passagem." + std::string(id) + "]\nem = [" + std::to_string(x) + ", 4]\n" + (*to ? "para = \"" + std::string(to) + "\"\n" : "") + "chega = [" + std::to_string(at) + ", 4]\n" + (*side ? "olha = \"" + std::string(side) + "\"\n" : "") + "\n";
}
static const std::string Hero = "[heroi]\ncorpo.medida = [10, 28]\ncorpo.tipo = \"personagem\"\nimagem.apoio = [0.5, 1]\nlugar.em = [40, 80]\npersonagem.velocidade = 160\nscript.arquivo = \"heroi.lua\"\n\n";
static void scene(const std::string& name, const std::string& pieces, const std::string& own = "") { write(name, "[cena]\nformato = 1\ntipo = \"2d\"\n" + own + "\n" + pieces); }
static std::string holds(const std::string& file) { return "[mapa]\nmapa.arquivo = \"" + file + "\"\n\n"; }
static void build(const std::string& hero, const std::string& first = "a.cena.toml") {
    fs::remove_all(game), fs::remove_all(root / "pessoa");
    write("projeto.toml", "[projeto]\nformato = 1\nnome = \"Mapas\"\ncena = \"" + first + "\"\npontos_por_metro = 16\n");
    const std::vector<uint8_t> gray(size_t(128 * 16 * 4), 128);
    const auto png = encode_png(gray.data(), 128, 16, 4);
    write("folha.png", std::string(png.begin(), png.end()));
    write("heroi.lua", hero);
}

// ---- as perguntas ----
static void asks() {
    build(R"(
function comeco()
  dizer(tostring(posso_ir({2, 4}, {3, 4})) .. " " .. tostring(posso_ir({2, 4}, {2, 5})) .. " " .. no_lugar({3, 4}, "dano") .. " " .. regiao_em({3, 4}) .. " " .. table.concat(encontros(1), ","))
  local aqui, meio, pe = lugar_de("heroi"), ponto_de({3, 4}), ponto_de({3, 4}, "heroi")
  dizer(aqui[1] .. "," .. aqui[2] .. " " .. meio[1] .. "," .. meio[2] .. " " .. pe[1] .. "," .. pe[2])
  local la = lugar_de({-1, 20})
  dizer(la[1] .. "," .. la[2] .. " " .. tostring(solido(8, 88)) .. " " .. tostring(solido(8, 70)))
end
)");
    write("a.mapa.toml", room("[azulejo.3]\ndano = 7\n\n[regiao.1]\nencontros = [\"lobo\", \"lobo\", \"rato\"]\n\n", "y4.x0 = [-1, -1, -1, 3]\n") + "\n[regioes]\ny4.x0 = [-1, -1, -1, 1]\n");
    scene("a.cena.toml", holds("a.mapa.toml") + Hero);
    Person p;
    const std::string told = p.told();
    check(told == "true false 7 1 lobo,lobo,rato / 2,4 56,72 56,80 / -1,1 true false", "o script pergunta ao mapa da cena, e troca grade por pontos: " + told);
    p.clean("perguntas");

    // No mapa que dá a volta, o lugar guardado é o de dentro do tamanho dele.
    write("heroi.lua", "function comeco() dizer(lugar_de(\"heroi\")[1] .. \" \" .. onde().lugar[1]) end\n");
    write("a.mapa.toml", std::string(room()).replace(0, 18, "[mapa]\nformato = 1\narea = [0, 0, 9, 5]\nvolta = [\"x\"]"));
    scene("a.cena.toml", holds("a.mapa.toml") + std::string(Hero).replace(Hero.find("[40, 80]"), 8, "[-8, 80]"));
    Person turn;
    check(turn.told() == "-1 9", "na volta, onde traz o lugar para dentro");

    scene("a.cena.toml", Hero);
    write("heroi.lua", "function passo() posso_ir({0, 0}, {1, 0}) end\n");
    Person q;
    q.frame();
    check(q.g->troubles.size() == 1 && q.g->troubles[0].find("posso_ir: a cena não tem peça com mapa.arquivo") != std::string::npos, "sem mapa na cena, o script para e diz por quê: " + all(q.g->troubles));
}
static void picks_the_map() {                               // com dois mapas, responde o que limita a câmera
    build("function comeco() dizer(tostring((no_lugar({1, 1}, \"marca\")))) end\n");
    write("a.mapa.toml", room()), write("b.mapa.toml", room("[azulejo.3]\nmarca = \"b\"\n\n", "y1.x0 = [-1, 3]\n"));
    const std::string both = "[alto]\nmapa.arquivo = \"a.mapa.toml\"\n\n[baixo]\nmapa.arquivo = \"b.mapa.toml\"\n\n";
    scene("a.cena.toml", both + Hero);
    Person p;
    scene("a.cena.toml", both + Hero + "[olho]\ncamera.limite = \"baixo\"\n");
    Person q;
    check(p.told() == "nil" && q.told() == "b", "com dois mapas, responde o de camera.limite; sem ele, o primeiro");
}
static void meets() {
    build("function comeco()\n  local t = {}\n  for i = 1, 3000 do local q = encontrar(1); t[q] = (t[q] or 0) + 1; if i <= 20 then t.s = (t.s or \"\") .. q:sub(1, 1) end end\n  dizer(t.s) dizer(t.lobo) dizer(tostring((encontrar(2)))) \nend\n");
    write("a.mapa.toml", room("[regiao.1]\nencontros = [\"lobo\", \"lobo\", \"rato\"]\n\n")), scene("a.cena.toml", holds("a.mapa.toml") + Hero);
    Person p(game, 5), again(game, 5), other(game, 6);
    check(p.said.size() == 3 && p.said == again.said && p.said[0] != other.said[0], "o encontro se repete com a mesma semente, e muda com outra: " + all(p.said));
    const int wolves = p.said.size() == 3 ? std::stoi(p.said[1]) : 0;
    check(wolves > 1850 && wolves < 2150 && p.said[2] == "nil", "quem está duas vezes na lista sai o dobro, e região sem ninguém dá nada: " + all(p.said));
}

// ---- a viagem ----
static const std::string Walks = R"(
local eu
function comeco(quem) eu = quem end
function chegou(quem, olha, mapa) dizer(quem .. ";" .. olha .. ";" .. mapa) end
function passo()
  andar(eu, acao("direita") - acao("esquerda"))
  if apertou("agir") then ir("b.mapa.toml", {1, 4}, "cima") end
  if apertou("pular") then dizer("pulo") end
  if atravessar(eu) then dizer("vai") end
end
)";
// De sala em sala, na mesma cena.
static void crosses_rooms() {
    build(Walks);
    write("a.mapa.toml", room(door("beira", 9, "b.mapa.toml", 1, "direita"))), write("b.mapa.toml", room(door("volta", 1, "a.mapa.toml", 8, "esquerda") + door("dentro", 6, "", 3)));
    scene("a.cena.toml", holds("a.mapa.toml") + Hero + "[olho]\ncamera.segue = \"heroi\"\ncamera.limite = \"mapa\"\n");
    Person p;
    p.keys = {K_D};
    check(p.until([&] { return !p.said.empty(); }) && p.told() == "vai" && p.maps->going(), "quem pisa na beira vai");
    const float left = p.at().x;
    p.keys = {K_D, K_SPACE}, p.frames(3), p.keys = {K_D}, p.frames(7);
    check(p.map() == "a.mapa.toml" && p.at().x < left + 12, "enquanto escurece, o mapa é o mesmo, e ninguém anda: " + std::to_string(p.at().x - left));
    p.g->show(1280, 720);
    check(std::any_of(p.g->sprites.list.begin(), p.g->sprites.list.end(), [](const Sprite& s) { return s.size.x >= 300 && s.color.r == 0 && s.color.a > .2f; }), "e a tela vai ficando escura");
    check(p.until([&] { return !p.maps->going(); }, 30) && p.map() == "b.mapa.toml" && near(p.at().x, 24) && near(p.at().y, 80), "depois é o outro, com os pés no lugar que a passagem diz: " + std::to_string(p.at().x) + ", " + std::to_string(p.at().y));
    p.frame();
    const std::string told = p.told();
    check(told == "heroi;direita;b.mapa.toml", "os scripts ouvem quem chegou, para que lado e em que mapa, e o botão apertado no escuro não vale: " + told);
    p.keys = {}, p.frames(40);
    check(p.map() == "b.mapa.toml" && p.told().empty(), "quem chega numa passagem não volta por ela sozinho");
    p.keys = {K_D}, p.frames(25);
    check(p.at().x > 50, "a tecla que seguia apertada vale na chegada, e o chão de lá segura: " + std::to_string(p.at().x));
    check(p.until([&] { return !p.said.empty(); }) && p.until([&] { return p.said.size() > 1; }) && p.told() == "vai / heroi;;b.mapa.toml" && near(p.at().x, 56, 4), "passagem sem mapa leva a outro lugar deste: " + std::to_string(p.at().x));
    p.keys = {K_A};
    check(p.until([&] { return p.map() == "a.mapa.toml"; }) && near(p.at().x, 136), "e, tendo saído dela, a da chegada vale de novo");
    p.keys = {}, p.frames(3);
    check(p.told() == "vai / heroi;esquerda;a.mapa.toml", "e a volta também se ouve");
    p.keys = {K_E}, p.frame(), p.keys = {};
    check(p.until([&] { return p.map() == "b.mapa.toml"; }, 40) && near(p.at().x, 24), "ir leva de qualquer lugar");
    p.clean("de sala em sala");
}
static const std::string Scenes = "function comeco(quem) dizer(\"comeco \" .. lugar_de(quem)[1]) end\n" + std::string("function chegou(quem, olha, mapa) dizer(olha .. \";\" .. mapa) end\n");
// De cena em cena: o mapa de outra cena a abre.
static void crosses_scenes() {
    build(Scenes + "function passo() atravessar() end\n", "cenas/vila.cena.toml");
    write("mapas/vila.mapa.toml", room(door("porta", 2, "mapas/casa.mapa.toml", 7, "cima"))), write("mapas/casa.mapa.toml", room(door("saida", 7, "mapas/vila.mapa.toml", 2, "baixo") + door("alcapao", 3, "mapas/porao.mapa.toml", 4))), write("mapas/porao.mapa.toml", room());
    scene("cenas/vila.cena.toml", holds("mapas/vila.mapa.toml") + Hero), scene("cenas/casa.cena.toml", holds("mapas/casa.mapa.toml") + Hero);
    Person p;
    check(p.until([&] { return p.g->playing() == "cenas/casa.cena.toml"; }, 40) && near(p.at().x, 120), "o mapa casa é o da cena casa, e ela abre com a pessoa no lugar");
    p.g->show(1280, 720);
    check(std::any_of(p.g->sprites.list.begin(), p.g->sprites.list.end(), [](const Sprite& s) { return s.size.x >= 300 && s.color.r == 0 && s.color.a > .95f; }), "a cena nova aparece escura");
    p.frames(40), p.g->show(1280, 720);
    check(std::none_of(p.g->sprites.list.begin(), p.g->sprites.list.end(), [](const Sprite& s) { return s.size.x >= 300 && s.color.r == 0 && s.color.a > .01f; }), "e clareia");
    const std::string told = p.told();
    check(told == "comeco 2 / comeco 7 / cima;mapas/casa.mapa.toml" && p.g->playing() == "cenas/casa.cena.toml", "o começo já a vê no lugar, a chegada vem depois, e ninguém volta sozinho: " + told);
    p.g->editor().run("mover", {{"peca", "heroi"}, {"em", Value::Numbers{56, 80}}});
    check(p.until([&] { return p.map() == "mapas/porao.mapa.toml"; }, 60) && p.g->playing() == "cenas/casa.cena.toml", "mapa sem cena própria troca na cena de agora");
    p.clean("de cena em cena");
}
// O caminho de quem não é script, como os eventos: a cena, e uma peça dela ou um lugar em pontos.
static void follows_over() {                                // quem a câmera segue pode ter outro número na outra cena
    const std::string script = "function passo() if acao(\"direita\") > 0 then atravessar() end end\n", look = "[olho]\ncamera.segue = \"";
    build(script);
    write("mapas/a.mapa.toml", room(door("sai", 2, "mapas/b.mapa.toml", 6))), write("mapas/b.mapa.toml", room());
    std::string other = Hero;
    other.replace(0, 7, "[bia]");
    scene("a.cena.toml", holds("mapas/a.mapa.toml") + Hero + look + "heroi\"\n"), scene("cenas/b.cena.toml", holds("mapas/b.mapa.toml") + other + look + "bia\"\n");
    Person p;
    p.keys = {K_D};
    check(p.until([&] { return p.g->playing() == "cenas/b.cena.toml" && !p.maps->going(); }, 90) && near(p.at("bia").x, 104, 1), "atravessar sem quem leva quem a câmera segue em cada cena: " + std::to_string(p.at("bia").x));
    p.clean("outro número");
}
static void inside_others() {                               // quem viaja, e o mapa, dentro de peças prontas
    build("function passo() if acao(\"direita\") > 0 then atravessar(\"gente/corpo\") end end\nfunction chegou() local o = onde(\"gente/corpo\") dizer(o.mapa .. \" \" .. o.lugar[1] .. \",\" .. o.lugar[2]) end\n");
    write("a.mapa.toml", room(door("sai", 2, "b.mapa.toml", 6))), write("b.mapa.toml", room());
    write("prontas/casa.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[mapa]\nmapa.arquivo = \"a.mapa.toml\"\n");
    write("prontas/gente.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[corpo]\ncorpo.medida = [10, 28]\ncorpo.tipo = \"levado\"\nlugar.em = [0, -14]\n");
    scene("a.cena.toml", "[casa]\ncena.arquivo = \"prontas/casa.cena.toml\"\n\n[gente]\ncena.arquivo = \"prontas/gente.cena.toml\"\nlugar.em = [40, 80]\nlugar.escala = [2, 1]\n\n[regra]\nscript.arquivo = \"heroi.lua\"\n");
    Person p;
    p.frames(3), p.keys = {K_D};
    check(p.until([&] { return !p.said.empty(); }, 90) && p.told() == "b.mapa.toml 6,4" && near(p.at("gente/corpo").x, 104) && near(p.at("gente/corpo").y, 66), "a peça de dentro chega ao lugar, e o mapa de dentro troca: " + std::to_string(p.at("gente/corpo").x) + ", " + std::to_string(p.at("gente/corpo").y) + all(p.g->troubles));
    p.clean("dentro");
}
static void serves_others() {
    build(Scenes, "a.cena.toml");
    write("a.mapa.toml", room());
    scene("a.cena.toml", holds("a.mapa.toml") + Hero), scene("b.cena.toml", Hero + "[cama]\nlugar.em = [77, 33]\n");
    write("mapas/falta.mapa.toml", room()), write("cenas/falta.cena.toml", "[cena]\nformato = 1\ntipo = \"3d\"\n");
    Person p;
    check(p.maps->go({.scene = "nada.cena.toml"}) == "cena: não há o arquivo nada.cena.toml" && p.maps->go({.map = "nada.mapa.toml"}) == "mapa: não há o arquivo nada.mapa.toml" && !p.maps->go({.at = Value("x"), .who = "ninguem"}).empty() && !p.maps->go({.side = "norte"}).empty() && !p.maps->going(), "o que não dá é dito na hora, e nada começa");
    check(p.maps->go({.at = Value(Value::Numbers{100, 80}), .seconds = 0}).empty(), "só de lugar, e já");
    p.frame();
    check(near(p.at().x, 100) && !p.maps->going(), "sem segundos, é no mesmo passo");
    p.frames(2), p.told(), p.maps->go({.scene = "a.cena.toml", .seconds = 0}), p.frames(2);
    std::string told = p.told();
    check(told == ";a.mapa.toml", "a cena de agora não abre outra vez: " + told);
    p.maps->go({.scene = "a.cena.toml", .seconds = 0, .again = true}), p.frames(2);
    check(p.told() == "comeco 2 / ;a.mapa.toml", "a não ser que se peça");

    p.maps->go({.scene = "a.cena.toml", .seconds = .1, .again = true}), p.frame(), p.maps->go({.scene = "b.cena.toml", .at = Value("cama"), .side = "baixo"});
    write("heroi.lua", "function chegou(quem, olha, mapa) dizer(olha .. \"[\" .. mapa .. \"]\" .. onde().em[1]) end\n");
    check(p.until([&] { return p.g->playing() == "b.cena.toml"; }, 20) && near(p.at().x, 77) && near(p.at().y, 33), "o último pedido é que vale, e a peça dá o lugar");
    p.frame();
    told = p.told();
    check(told == "baixo[]77.0", "numa cena sem mapa, onde diz os pontos: " + told);
    p.clean("outros");

    p.maps->go({.scene = "cenas/falta.cena.toml", .seconds = .1}), p.frames(60);
    check(p.g->playing() == "b.cena.toml" && !p.maps->going() && !p.g->still && p.g->troubles.size() == 1, "a cena que não abre avisa, e a de antes continua: " + all(p.g->troubles));
    p.g->show(1280, 720);
    check(std::none_of(p.g->sprites.list.begin(), p.g->sprites.list.end(), [](const Sprite& s) { return s.size.x >= 300 && s.color.r == 0 && s.color.a > .01f; }), "e volta a clarear");
}
static void keeps_the_map() {                               // mapa com defeito: o de agora continua, e ninguém sai do lugar
    build(Walks);
    write("a.mapa.toml", room()), write("b.mapa.toml", "[mapa]\nformato = 1\nvolta = 3\n"), scene("a.cena.toml", holds("a.mapa.toml") + Hero);
    Person p;
    p.tap(K_E), p.frames(60);
    check(p.map() == "a.mapa.toml" && near(p.at().x, 40) && p.told().empty() && !p.g->still && all(p.g->troubles).find("não deu para abrir b.mapa.toml") != std::string::npos, "mapa com defeito não leva a lugar nenhum: " + std::to_string(p.at().x) + all(p.g->troubles));
}
static void keeps_the_scenes_map() {                        // e, quando a cena já trocou, o aviso não diz que nada mudou
    build("");
    write("a.mapa.toml", room()), write("b.mapa.toml", "[mapa]\nformato = 1\nvolta = 3\n"), scene("a.cena.toml", Hero), scene("b.cena.toml", holds("a.mapa.toml") + Hero);
    Person p;
    p.maps->go({.scene = "b.cena.toml", .map = "b.mapa.toml", .seconds = 0}), p.frames(3);
    const std::string said = all(p.g->troubles);
    check(p.g->playing() == "b.cena.toml" && p.map() == "a.mapa.toml" && said.find("a cena fica com o mapa dela") != std::string::npos && said.find("como estava") == std::string::npos, "o mapa com defeito numa cena nova: " + said);
}
static void yields() {                                      // um script que troca de cena no mesmo passo ganha, e o lugar da viagem não serve a ela
    build("function passo()\n  if not feito then feito = true ir{em = {9, 9}, cena = \"b.cena.toml\", segundos = 0} end\nend\n");
    scene("a.cena.toml", Hero), scene("b.cena.toml", Hero), scene("c.cena.toml", Hero);
    struct Late : Module { bool done = false; void step(Game& g, float) override { if (g.still && !std::exchange(done, true)) g.go("c.cena.toml"); } };
    Sound quiet{Output::Memory};
    auto list = modules(quiet);
    auto* maps = static_cast<GameMaps*>(nullptr);
    for (auto& m : list) if (auto* one = dynamic_cast<GameMaps*>(m.get())) maps = one;
    list.push_back(std::make_unique<Late>());
    Game g(std::move(list));
    std::string why;
    check(g.open(game.string(), why), "abre: " + why);
    g.step();
    check(g.playing() == "c.cena.toml" && !maps->going() && !g.still && near(g.scene().place("heroi").at.x, 40), "a cena que outro pediu por cima fica com o lugar dela: " + g.playing());
}
static void remembers() {
    build("local eu\nfunction comeco(quem) eu = quem end\nfunction chegou() dizer(onde().mapa .. \" \" .. onde().lugar[1] .. \",\" .. onde().lugar[2]) end\nfunction passo()\n  if apertou(\"agir\") then guardar({ onde = onde(), moedas = 3 }) end\n  if apertou(\"pular\") then ir(recuperar().onde) end\n  if apertou(\"cima\") then ir(\"mapas/b.mapa.toml\", {8, 4}) end\nend\n");
    write("mapas/a.mapa.toml", room()), write("mapas/b.mapa.toml", room());
    scene("a.cena.toml", holds("mapas/a.mapa.toml") + Hero);
    {
        Person p;
        p.tap(K_W), p.frames(40), p.tap(K_E);
        check(p.told() == "mapas/b.mapa.toml 8,4", "foi, antes de guardar");
        p.clean("guardar");
    }
    Person p;
    p.tap(K_SPACE), p.frames(40);
    check(p.told() == "mapas/b.mapa.toml 8,4" && p.map() == "mapas/b.mapa.toml" && near(p.at().x, 136), "a partida guardada leva o mapa e o lugar, e ir a põe de volta: " + std::to_string(p.at().x));
    p.clean("recuperar");
}
static void refuses() {
    for (const auto& [call, why] : std::initializer_list<std::pair<const char*, const char*>>{{"ir(\"x.mapa.toml\")", "ir: mapa: não há o arquivo"}, {"ir{lugar = {1.5, 2}}", "ir: lugar: é {x, y}"}, {"ir{lugar = {1, 2}, em = {3, 4}}", "é lugar ou em, e não os dois"}, {"ir{olha = \"norte\"}", "olha: é cima, direita, baixo ou esquerda"},
                                     {"ir{cena = \"../fora.cena.toml\"}", "ir: cena: não há o arquivo"}, {"ir{lugar = {1, 2}, quem = \"ze\"}", "quem: não há peça ze"}, {"lugar_de(3)", "de: é uma peça, ou {x, y}"}, {"ponto_de({1, 2}, \"ze\")", "quem: não há peça ze"}, {"onde(\"ze\")", "quem: não há peça ze"}, {"atravessar(\"ze\")", "quem: não há peça ze"}}) {
        build("function comeco() " + std::string(call) + " end\n");
        write("a.mapa.toml", room()), scene("a.cena.toml", holds("a.mapa.toml") + Hero);
        Person p(game, 7, false);
        check(!p.g->troubles.empty() && all(p.g->troubles).find(why) != std::string::npos && !p.maps->going(), std::string(call) + ": " + all(p.g->troubles));
    }
}

// ---- a física segue a mesma regra ----
static void holds_up() {
    build("local eu\nfunction comeco(quem) eu = quem end\nfunction passo() andar(eu, acao(\"direita\")) if apertou(\"pular\") then pular(eu) end if apertou(\"baixo\") then descer(eu) end end\n");
    const auto stands = [](const std::string& tile, const std::string& more, const std::string& rows, int y = 2) {
        write("a.mapa.toml", room("[azulejo.3]\n" + tile + "\n\n" + more, rows)), scene("a.cena.toml", holds("a.mapa.toml") + "[heroi]\ncorpo.medida = [10, 28]\ncorpo.tipo = \"personagem\"\nimagem.apoio = [0.5, 1]\nlugar.em = [72, " + std::to_string(y * 16) + "]\npersonagem.pulo = 60\nscript.arquivo = \"heroi.lua\"\n");
        auto p = std::make_unique<Person>();
        p->frames(60);
        return p;
    };
    const std::string Here = "y3.x0 = [-1, -1, -1, 3, 3, 3]\n";
    auto wall = stands("fecha = [\"cima\", \"direita\", \"baixo\", \"esquerda\"]", "", Here);
    check(near(wall->at().y, 48, .5), "azulejo fechado dos quatro lados segura, mesmo fora de terreno: " + std::to_string(wall->at().y));
    wall->tap(K_S), wall->frames(40);
    check(near(wall->at().y, 48, .5), "e dele não se desce");
    auto shelf = stands("fecha = [\"cima\"]", "", Here);
    check(near(shelf->at().y, 48, .5), "o que só fecha em cima segura quem vem por cima: " + std::to_string(shelf->at().y));
    for (const char* more : {"direita", "baixo"}) check(near(stands(std::string("fecha = [\"cima\", \"") + more + "\"]", "", Here)->at().y, 48, .5), std::string("o que fecha em cima e de outro lado também: ") + more);
    shelf->tap(K_S), shelf->frames(40);
    check(near(shelf->at().y, 80, .5), "dele se desce: " + std::to_string(shelf->at().y));
    shelf->keys = {K_SPACE}, shelf->frames(150), shelf->keys = {};
    check(near(shelf->at().y, 48, .5), "e se sobe por baixo: " + std::to_string(shelf->at().y));
    check(near(stands("fecha = [\"direita\"]", "", Here)->at().y, 80, .5), "um lado que não é o de cima não segura na física");
    check(near(stands("dano = 1", "", Here)->at().y, 80, .5), "azulejo livre também não");
    const std::string Back = "\n[camada.fundo]\nordem = -1\nparalaxe = [0.5, 1]\n";
    check(near(stands("fecha = [\"cima\", \"direita\", \"baixo\", \"esquerda\"]", Back + Here, "")->at().y, 80, .5), "camada com paralaxe não segura");
    check(near(stands("dano = 1", Back + "y3.x0 = [0, 0, 0, 0, 0, 0]\n", "")->at().y, 80, .5), "nem com terreno sólido");
    write("a.mapa.toml", room("[camada.meia]\nordem = 1\ny3.x0 = [-1, -1, -1, 4, 4, 4]\n\n[azulejo.3]\nfecha = [\"cima\", \"baixo\"]\n\n[azulejo.4]\nfecha = [\"direita\", \"esquerda\"]\n", Here));
    Person half;
    half.frames(60);
    check(near(half.at().y, 48, .5), "os lados de duas camadas se somam, como nas perguntas: " + std::to_string(half.at().y));
}

// O mapa que dá a volta se repete também na física: quem passa da emenda segue no chão, e a parede, a plataforma e a rampa estão em todas as voltas.
static void goes_round() {
    const std::string Walks = "local eu\nfunction comeco(quem) eu = quem end\nfunction passo() andar(eu, acao(\"direita\") - acao(\"esquerda\")) end\n";
    const auto round = [&](const char* loops, const std::string& rows, const std::string& more = "") {  // 10 por 10 lugares de 16: uma volta é 160
        build(Walks);
        std::string text = room("[azulejo.3]\nfecha = [\"cima\"]\n\n[terreno.ladeira]\nregra = \"um\"\nprimeiro = 5\n\n", rows);
        text.insert(text.find("folha.arquivo"), std::string("area = [0, 0, 9, 9]\nvolta = ") + loops + "\n");
        write("a.mapa.toml", text);
        scene("a.cena.toml", "[mapa]\nmapa.arquivo = \"a.mapa.toml\"\ncorpo.rampa = [\"ladeira\"]\n\n" + Hero + more);
    };
    const auto put = [](Person& p, const char* id, double x, double y) { check(p.g->editor().run("mudar", {{"peca", id}, {"campo", "lugar.em"}, {"valor", Value::Numbers{x, y}}}).ok, "põe a peça"); };
    const std::string Loose = "[caixa]\ncorpo.medida = [10, 10]\ncorpo.tipo = \"solto\"\nlugar.em = [-6330, 60]\n\n";
    round("[\"x\"]", "", Loose);
    {
        Person p;
        p.frames(60), p.keys = {K_D};
        float low = 0, slow = 1e9f, x = p.at().x;
        p.frames(10), x = p.at().x;
        for (int i = 0; i < 360; i++) { p.frame(); const float now = p.at().x; low = std::max(low, p.at().y), slow = std::min(slow, now - x), x = now; }
        check(x > 5 * 160 && near(low, 80, .5) && slow > 2, "cinco voltas para a direita, e ele segue no chão, sem tropeçar na emenda: " + std::to_string(x) + ", " + std::to_string(low) + ", o passo menor " + std::to_string(slow));
        p.keys = {K_A}, p.frames(900);
        check(p.at().x < -5 * 160 && near(p.at().y, 80, .5), "e para a esquerda também: " + std::to_string(p.at().x) + ", " + std::to_string(p.at().y));
        check(near(p.at("caixa").y, 75, .5), "e a caixa, quarenta voltas longe, está no chão dela: " + std::to_string(p.at("caixa").y));
        check(p.g->troubles.empty(), all(p.g->troubles));
    }
    round("[\"x\"]", "y0.x0 = [0]\ny1.x0 = [0]\ny2.x0 = [0]\ny3.x0 = [0]\ny4.x0 = [0]\n", "[caixa]\ncorpo.medida = [10, 10]\ncorpo.tipo = \"solto\"\nlugar.em = [4728, 40]\nscript.arquivo = \"joga.lua\"\n\n");
    write("joga.lua", "local n = 0\nfunction passo() n = n + 1 if n == 2 then lancar('caixa', {5120, 0}) end end\n");
    {
        Person p;
        p.frames(20), check(p.at("caixa").x > 4728 && p.at("caixa").x < 30 * 160, "a que anda mais num passo do que o chão repetido alcança também bate na parede da outra volta: " + std::to_string(p.at("caixa").x));
        p.clean("a caixa lançada");
    }
    round("[\"x\", \"y\"]", "y4.x0 = [-1, -1, -1, -1, -1, -1, -1, 0]\ny3.x0 = [-1, 5, -1, 3, 3, -1, -1, 0]\n");
    {
        Person p;
        p.frames(30), put(p, "heroi", 3 * 160 + 90, 2 * 160 + 80), p.keys = {K_D}, p.frames(90);
        check(near(p.at().x, 3 * 160 + 107, .6) && near(p.at().y, 2 * 160 + 80, .5), "a parede barra três voltas ao lado e duas abaixo: " + std::to_string(p.at().x) + ", " + std::to_string(p.at().y));
        p.keys = {}, put(p, "heroi", -2 * 160 + 64, -160 + 20), p.frames(90);
        check(near(p.at().y, -160 + 48, .5), "a plataforma segura uma volta acima: " + std::to_string(p.at().y));
        put(p, "heroi", -2 * 160 + 24, -160 + 20), p.frames(90);
        const float ramp = p.at().y;
        check(ramp > -160 + 48 && ramp < -160 + 64, "e a rampa também: " + std::to_string(ramp));
        check(p.g->troubles.empty(), all(p.g->troubles));
    }
}

// ---- o jogo de exemplo ----
constexpr const char* Cave = "mapas/gruta.mapa.toml";
static const std::vector<std::string> Told{"chegou em mapas/campo.mapa.toml", "chegou em mapas/casa.mapa.toml", "ferreiro: o cristal está na gruta, depois do campo", "chegou em mapas/campo.mapa.toml", "chegou em mapas/gruta.mapa.toml", "achou o cristal", "chegou em mapas/campo.mapa.toml"};
static std::string story(const fs::path& folder) {          // do começo à volta da gruta, e o que ela grava
    Person p(folder);
    const auto lands = [&](const char* map) { check(p.until([&] { return p.map() == map && !p.maps->going(); }), std::string("chega em ") + map + all(p.g->troubles)), p.frames(5); };
    lands("mapas/campo.mapa.toml");
    p.keys = {K_D}, check(p.until([&] { return p.at().x > 166; }), "chega à porta"), p.keys = {}, p.frames(8), p.tap(K_W);
    lands("mapas/casa.mapa.toml");
    p.keys = {K_W}, p.frames(50), p.keys = {}, p.frames(2), p.tap(K_E), p.keys = {K_S};
    lands("mapas/campo.mapa.toml");
    p.keys = {K_D}, check(p.until([&] { return p.at().x > 440; }), "chega à pedra");
    p.keys = {K_D, K_SPACE}, p.frames(12), p.keys = {K_D};
    lands(Cave);
    float before = 0;
    const auto runs = [&](InputEnum way, auto done) {       // quem parou numa pedra a pula
        return p.until([&] { const bool stuck = std::fabs(p.at().x - std::exchange(before, p.at().x)) < .2f; if (stuck) p.keys = p.keys.size() == 1 ? std::vector{way, K_SPACE} : std::vector{way}; return done(); }, 1500);
    };
    p.keys = {K_D}, check(runs(K_D, [&] { return std::find(p.said.begin(), p.said.end(), "achou o cristal") != p.said.end(); }), "acha o cristal: " + std::to_string(p.at().x));
    p.keys = {K_A}, check(runs(K_A, [&] { return p.maps->going(); }), "e volta à boca: " + std::to_string(p.at().x));
    lands("mapas/campo.mapa.toml");
    p.keys = {}, p.frames(20), p.clean("a história");
    return p.tape;
}
static void route(const fs::path& folder, const char* file) {
    const auto bytes = load_file(file);
    std::vector<Moment> list;
    std::string why;
    check(read_moments({bytes.begin(), bytes.end()}, list, why) && list.size() > 500, "o percurso se lê: " + why);
    const auto saved = [] { const auto b = load_file((root / "pessoa/atelie/Três-mapas/automatico.partida.toml").string()); return std::string(b.begin(), b.end()); };
    std::vector<std::string> laps;
    std::vector<double> steps;
    double enters = 0;
    for (int lap = 0; lap < 2; lap++) {
        fs::remove_all(root / "pessoa");
        Person p(folder);
        for (const Moment& m : list) {
            const std::string before = p.map();
            const auto a = std::chrono::steady_clock::now();
            p.play(m);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
            if (p.map() == Cave) (before == Cave ? steps.push_back(ms) : void(enters = std::max(enters, ms)));
        }
        std::vector<std::string> heard, met;
        for (const auto& s : p.said) (s.starts_with("apareceu: ") ? met : heard).push_back(s);
        check(heard == Told && !met.empty() && std::all_of(met.begin(), met.end(), [](const std::string& s) { return s == "apareceu: morcego" || s == "apareceu: aranha"; }), "passa pelos três mapas, acha o cristal e encontra quem mora na gruta:\n" + all(p.said));
        p.clean("o percurso"), laps.push_back(all(p.said) + p.g->playing() + "\n" + p.g->scene().write() + saved());
    }
    check(laps[0] == laps[1] && laps[0].find("mapas/campo.mapa.toml") != std::string::npos && !saved().empty(), "e termina igual duas vezes:\n" + laps[0] + "---\n" + laps[1]);
    // O teto: um quadro a 60 por segundo são 16,7 ms, e o jogo ainda tem de desenhar.
    std::sort(steps.begin(), steps.end());
    printf("gruta de 256 por 256: entrar, %.1f ms; um passo, %.2f ms no meio, %.2f ms em 99 de 100\n", enters, steps[steps.size() / 2], steps[steps.size() * 99 / 100]);
    check(steps[steps.size() / 2] < 4, "o passo na gruta cabe no quadro");

    Person p(folder);                                         // quem volta outro dia continua de onde parou
    check(p.until([&] { return p.map() == "mapas/campo.mapa.toml" && !p.maps->going(); }, 60) && near(p.at().x, 37.5 * 16, 3) && near(p.at().y, 160, .5), "a partida guardada continua no mapa e no lugar: " + std::to_string(p.at().x));

    fs::remove_all(root / "pessoa");                          // e a de um mapa que o jogo não tem mais começa do começo, com o que tinha
    {
        Person in(folder);
        for (size_t i = 0, after = 0; i < list.size() && after < 30; i++) in.play(list[i]), after += in.map() == Cave && !in.maps->going();
        check(in.map() == Cave, "para na gruta");
    }
    fs::remove(folder / Cave);
    Person q(folder);
    check(q.until([&] { return q.map() == "mapas/campo.mapa.toml" && !q.maps->going(); }, 60) && !q.said.empty() && q.said[0].starts_with("a partida volta ao começo: ") && q.said[0].find(Cave) != std::string::npos, "a partida de um mapa que sumiu avisa e volta ao começo:\n" + all(q.said) + all(q.g->troubles));
}

int main(int argc, char** argv) {
    const std::string how = argc == 5 ? argv[1] : "";
    if (argc != 2 && how != "--percurso" && how != "--refazer") return 2;
    root = fs::absolute(argv[argc - 1]), game = root / "jogo";
    setenv("XDG_DATA_HOME", (root / "pessoa").c_str(), 1), setenv("LC_ALL", "pt_BR.UTF-8", 1);  // as opções e as partidas de quem usa esta máquina não entram no teste
    if (how == "--percurso") route(fs::absolute(argv[2]), argv[3]);
    else if (how == "--refazer") { const std::string tape = story(fs::absolute(argv[2])); if (!errors) check(save_file(argv[3], tape.data(), tape.size()), "gravar o percurso"); }
    else asks(), picks_the_map(), meets(), crosses_rooms(), crosses_scenes(), follows_over(), inside_others(), serves_others(), keeps_the_map(), keeps_the_scenes_map(), yields(), remembers(), refuses(), holds_up(), goes_round();
    printf(errors ? "%d erro(s)\n" : "tudo certo\n", errors);
    return errors != 0;
}
