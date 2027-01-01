// SPDX-License-Identifier: MIT
// A física ligada à cena e ao script, sem placa nem janela.
//   atelie_game_physics_test PASTA                    monta nela cenas pequenas e confere
//   atelie_game_physics_test --exemplos PASTA         joga as duas cenas de exemplos/fisica, que criar.py pôs lá
//   atelie_game_physics_test --guia ARQUIVO.md PASTA  roda o que o guia mostra
//   atelie_game_physics_test --medir PASTA            diz quanto custa um passo com mil peças soltas
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>

#include "atelie/game.h"
#include "atelie/image.h"
#include "atelie/sound.h"

using namespace atelie;
static int errors = 0;
static void check(bool right, const std::string& what) { if (!right) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(double a, double b, double slack) { return std::fabs(a - b) <= slack; }
static std::string root;
static void write(const std::string& name, const std::string& text) {
    std::filesystem::create_directories(std::filesystem::path(root + "/" + name).parent_path());
    check(save_file(root + "/" + name, text.data(), text.size()), "gravar " + name);
}
static std::string all(const std::vector<std::string>& list) { std::string s; for (const auto& one : list) s += one + "\n"; return s; }
static std::string num(double v) { return std::to_string(v); }
static void picture(const std::string& name, int w, int h) {
    const std::vector<uint8_t> gray(size_t(w * h * 4), 128);
    const auto png = encode_png(gray.data(), w, h, 4);
    write(name, std::string(png.begin(), png.end()));
}

// Um mapa de 40 × 12 azulejos de 16 pontos, com chão na fileira 10 e parede nas pontas; a ponte na fileira 7, de 10 a 14; e uma subida de dois azulejos em 20.
static void build(const std::string& settings = "") {
    std::filesystem::remove_all(root);
    write("projeto.toml", "[projeto]\nformato = 1\nnome = \"Mundo\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\n" + settings);
    picture("folha.png", 64, 16), picture("quadro.png", 16, 16);
    std::string rows;
    for (int y = 0; y < 12; y++) for (int part = 0; part < 3; part++) {
        std::vector<int> row;
        for (int x = part * 16; x < std::min(40, part * 16 + 16); x++) row.push_back(y >= 10 || x == 0 || x == 39 || (y == 9 && x == 21) || (x == 22 && y >= 8) ? 0 : y == 7 && x >= 10 && x <= 14 ? 1 : (y == 9 && x == 20) || (y == 8 && x == 21) ? 2 : -1);
        while (!row.empty() && row.back() < 0) row.pop_back();
        std::string text;
        for (const int t : row) text += (text.empty() ? "" : ", ") + std::to_string(t);
        if (!row.empty()) rows += "y" + std::to_string(y) + ".x" + std::to_string(part * 16) + " = [" + text + "]\n";
    }
    const auto terrain = [](const char* id, int first, const char* more) { return "[terreno." + std::string(id) + "]\nregra = \"um\"\nprimeiro = " + std::to_string(first) + "\n" + more + "\n"; };
    write("chao.mapa.toml", "[mapa]\nformato = 1\nfolha.arquivo = \"folha.png\"\nfolha.azulejo = [16, 16]\nfolha.colunas = 4\nfolha.beira = 0\nfolha.espaco = 0\n\n" + terrain("pedra", 0, "solido = true\n") + terrain("ponte", 1, "") + terrain("subida", 2, "") + "[camada.chao]\nordem = 0\n" + rows);
}
static const std::string Map = "[chao]\ncorpo.rampa = [\"subida\"]\ncorpo.um_lado = [\"ponte\"]\nmapa.arquivo = \"chao.mapa.toml\"\n\n";
static const std::string Hero = "corpo.medida = [10, 28]\ncorpo.tipo = \"personagem\"\nimagem.apoio = [0.5, 1]\n";
static void scene(const std::string& pieces, const std::string& own = "") { write("a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n" + own + "\n" + pieces); }

struct Played {                                             // uma cena aberta, com o que os scripts disseram
    std::vector<std::string> said;
    Sound quiet{Output::Memory};
    Game g;
    static std::vector<std::unique_ptr<Module>> with(Sound& sound, std::unique_ptr<Module> more) { auto all = modules(sound); if (more) all.push_back(std::move(more)); return all; }
    bool good;
    explicit Played(bool clean = true, std::unique_ptr<Module> more = nullptr) : g(with(quiet, std::move(more))) {
        g.says = [this](const std::string& s) { said.push_back(s); };
        std::string why;
        good = g.open(root, why);
        check(good && (!clean || g.troubles.empty()), "a cena abre: " + why + all(g.troubles));
    }
    void steps(int n) { while (n-- > 0) g.step(); }
    Vec2 at(const char* id) { const Vec3 v = g.scene().place(id).at; return {v.x, v.y}; }
    double number(const char* id, const char* field) { const auto p = g.editor().piece(id); return p ? p->number(field, -1) : -1; }
    std::string text(const char* id, const char* field) { const auto p = g.editor().piece(id); return p ? p->text(field) : "sem peça"; }
    void clean(const char* where) { check(g.troubles.empty(), std::string(where) + ": " + all(g.troubles)); }
};

// ---- os corpos seguem a cena, e a cena os corpos ----
static void falls() {
    build();
    scene(Map + R"([bola]
corpo.forma = "bola"
corpo.tipo = "solto"
imagem.arquivo = "quadro.png"
lugar.em = [100, 60]

[caixa]
corpo.tipo = "solto"
imagem.apoio = [0.5, 1]
imagem.arquivo = "quadro.png"
lugar.em = [60, 100]

[grupo]
lugar.em = [400, 20]
lugar.escala = [-2, 2]
lugar.giro = 90

[grande]
pai = "grupo"
corpo.tipo = "solto"
imagem.apoio = [0, 0]
imagem.arquivo = "quadro.png"
lugar.em = [5, 6]
lugar.giro = 10

[fixa]
corpo.medida = [40, 8]
corpo.tipo = "parado"
lugar.em = [500, 100]

[sobre]
corpo.tipo = "solto"
imagem.arquivo = "quadro.png"
lugar.em = [500, 80]
)");
    Played p;
    if (!p.good) return;
    const size_t changes = p.g.editor().changes();
    p.steps(1);
    check(p.g.editor().changes() == changes + 1, "tudo o que cai num passo é uma mudança só da cena: " + std::to_string(p.g.editor().changes() - changes));
    check(near(p.at("bola").y, 60, .1) && p.at("bola").y > 60, "em um passo a bola cai um fio: " + num(p.at("bola").y));
    p.steps(29);
    check(near(p.at("bola").y, 60 + 157 * .25 / 2, 1), "em meio segundo cai um metro e um quarto, que são 20 pontos: " + num(p.at("bola").y));
    p.steps(300);
    check(near(p.at("bola").y, 160 - 8, .3) && near(p.at("bola").x, 100, .2), "a bola para no chão do mapa, com o raio da imagem: " + num(p.at("bola").y));
    check(near(p.at("caixa").y, 160, .3) && near(p.at("caixa").x, 60, .3), "a caixa apoiada no pé para com o pé no chão: " + num(p.at("caixa").x) + ", " + num(p.at("caixa").y));
    check(near(p.at("sobre").y, 96 - 8, .3), "sem imagem, vale a medida dita: " + num(p.at("sobre").y));
    // A de dentro de um pai virado, maior e espelhado: 32 pontos de lado, e o canto dela fica num canto da caixa deitada.
    const Affine big = p.g.scene().place("grande");
    const double corner = double(std::max({big.at.y, big.at.y + big.x.y * 16, big.at.y + big.y.y * 16, big.at.y + big.x.y * 16 + big.y.y * 16}));
    check(near(corner, 160, .5) && near(double(length(big.x)), 2, .001), "a que tem pai cai do tamanho dela, e para no chão: o canto de baixo em " + num(corner));
    check(p.g.editor().piece("grande")->parent == "grupo" && p.number("grupo", "lugar.giro") == 90, "o pai fica onde estava");

    // Alguém muda a peça: o corpo vai junto.
    check(p.g.editor().run("mover peca=\"bola\" em=[200, 50]").ok, "mover a bola");
    p.steps(1);
    check(near(p.at("bola").y, 50, .5) && p.at("bola").x == 200, "mudou de lugar, e cai dali: " + num(p.at("bola").y));
    p.steps(200);
    check(near(p.at("bola").y, 112 - 8, .3), "e para em cima da ponte: " + num(p.at("bola").y));
    check(p.g.editor().run("mover peca=\"fixa\" em=[300, 100]").ok, "tirar o apoio");
    p.steps(120);
    check(near(p.at("sobre").y, 160 - 8, .3), "o que estava em cima da parada cai quando ela sai: " + num(p.at("sobre").y));
    check(p.g.editor().run("escalar peca=\"bola\" escala=2").ok && p.g.editor().run("mover peca=\"bola\" em=[200, 60]").ok, "crescer");
    p.steps(200);
    check(near(p.at("bola").y, 112 - 16, .3), "a que cresceu tem corpo maior: " + num(p.at("bola").y));
    check(p.g.editor().run("apagar peca=\"caixa\"").ok && p.g.editor().run("criar nome=\"Nova\" numero=\"nova\" em=[60, 120]").ok && p.g.editor().run("mudar peca=\"nova\" campo=\"imagem.arquivo\" valor=\"quadro.png\"").ok
              && p.g.editor().run("mudar peca=\"nova\" campo=\"corpo.tipo\" valor=\"solto\"").ok, "trocar a caixa por outra");
    p.steps(120);
    check(near(p.at("nova").y, 152, .3), "a apagada não fica no caminho, e a nova cai: " + num(p.at("nova").y));
    check(p.g.editor().run("tirar peca=\"nova\" campo=\"corpo.tipo\"").ok && p.g.editor().run("tirar peca=\"bola\" campo=\"corpo.tipo\"").ok && p.g.editor().run("tirar peca=\"bola\" campo=\"corpo.forma\"").ok && p.g.editor().run("mover peca=\"nova\" em=[60, 40]").ok, "tirar o corpo");
    p.steps(60);
    check(p.at("nova").y == 40, "sem corpo.tipo, ela não cai mais");
    p.clean("cair");
}

static const char* Walk = R"(
local eu
function comeco(quem) eu = quem end
function passo()
  andar(eu, acao("direita") - acao("esquerda"))
  if apertou("pular") then pular(eu) end
  if acao("pular") == 0 and ler(eu, "pulo.corta") then pular(eu, false) end
  if apertou("baixo") then descer(eu) end
  if apertou("agir") then arrancar(eu, {160, 0}, 0.25) end
  mudar(eu, "diz.chao", no_chao(eu))
  mudar(eu, "diz.parede", na_parede(eu))
  mudar(eu, "diz.pisa", pisa(eu) or "nada")
  mudar(eu, "diz.velocidade", velocidade(eu))
end
function encostou(outra) dizer("encostou " .. outra) end
function largou(outra) dizer("largou " .. outra) end
)";
static void walks() {
    build();
    write("heroi.lua", Walk);
    scene(Map + "[heroi]\n" + Hero + "lugar.em = [60, 160]\npersonagem.pulo = 56\npersonagem.velocidade = 80\nscript.arquivo = \"heroi.lua\"\n");
    Played p;
    if (!p.good) return;
    p.steps(2);
    check(p.text("heroi", "diz.pisa") == "chao" && p.g.editor().piece("heroi")->yes("diz.chao"), "parado, pisa no mapa");
    check(p.said == std::vector<std::string>{"encostou chao"}, "o personagem sabe que encostou no chão parado: " + all(p.said));
    const auto peak = [&](int steps) { double top = 1e9; for (int i = 0; i < steps; i++) p.steps(1), top = std::min(top, double(p.at("heroi").y)); return top; };
    p.g.hold("pular", 1);
    check(near(peak(130), 160 - 56, 2) && near(p.at("heroi").y, 160, .2), "pula a altura que a cena diz");
    p.steps(100);
    check(near(p.at("heroi").y, 160, .2), "com o botão preso, não pula de novo");
    p.g.hold("pular", 0), p.g.hold("pular", 1), p.g.hold("pular", 0);
    check(near(peak(130), 160 - 56, 2), "uma batida que começa e acaba num passo também pula inteiro");
    check(p.g.editor().run("mudar peca=\"heroi\" campo=\"pulo.corta\" valor=true").ok, "cortar o pulo");
    p.g.hold("pular", 1), p.steps(6), p.g.hold("pular", 0);
    const double low = peak(100);
    check(low > 160 - 40 && low < 160 - 8, "solto no começo, sobe menos: " + num(160 - low));
    p.g.editor().run("tirar peca=\"heroi\" campo=\"pulo.corta\"");

    // O pulo duplo.
    const auto twice = [&] { p.g.hold("pular", 1), p.steps(1), p.g.hold("pular", 0); const double first = peak(38); p.g.hold("pular", 1), p.steps(1), p.g.hold("pular", 0); const double second = peak(220); return std::min(first, second); };
    check(near(twice(), 160 - 56, 2), "sem o segundo pulo, apertar no ar não sobe mais");
    check(p.g.editor().run("mudar peca=\"heroi\" campo=\"personagem.pulos\" valor=2").ok, "ganhar o pulo duplo");
    const double high = twice();
    check(high < 160 - 100 && high > 160 - 2 * 56 - 2, "com dois, sobe quase o dobro: " + num(160 - high));
    p.g.hold("pular", 1), p.steps(1), p.g.hold("pular", 0), p.steps(30), p.g.hold("pular", 1), p.steps(1), p.g.hold("pular", 0), p.steps(45);
    const double before = p.at("heroi").y;
    p.g.hold("pular", 1), p.steps(1), p.g.hold("pular", 0);
    check(peak(60) > before - 8, "e não há um terceiro");

    // Andar, a ponte, a subida, a parede e o arranco.
    check(p.g.editor().run("mudar peca=\"heroi\" campo=\"personagem.pulos\" valor=1").ok && p.g.editor().run("mover peca=\"heroi\" em=[60, 160]").ok, "voltar ao começo");
    p.steps(2), p.g.hold("direita", 1), p.steps(60);
    check(near(p.at("heroi").x, 60 + 80, 4) && near(p.g.editor().piece("heroi")->find("diz.velocidade")->as<Value::Numbers>()->at(0), 80, .1), "anda cinco metros por segundo: " + num(p.at("heroi").x));
    p.g.hold("direita", 0), p.g.editor().run("mover peca=\"heroi\" em=[200, 160]"), p.steps(3), p.g.hold("pular", 1), p.g.hold("pular", 0), p.steps(100);
    check(near(p.at("heroi").y, 112, .2) && p.text("heroi", "diz.pisa") == "chao", "sobe pela ponte por baixo, e para nela: " + num(p.at("heroi").y));
    p.g.hold("baixo", 1), p.steps(60), p.g.hold("baixo", 0);
    check(near(p.at("heroi").y, 160, .2), "desce da ponte quando manda: " + num(p.at("heroi").y));
    p.g.hold("agir", 1), p.g.hold("agir", 0), p.steps(15);
    const double dashed = p.at("heroi").x;
    check(near(dashed - 200, 40, 3), "o arranco anda a velocidade vezes o tempo: " + num(dashed - 200));
    p.steps(30), p.g.hold("direita", 1), p.steps(90);
    check(p.at("heroi").x > 342 && p.at("heroi").y < 129, "sobe a rampa do mapa até o alto: " + num(p.at("heroi").x) + ", " + num(p.at("heroi").y));
    p.steps(300);
    check(near(p.at("heroi").x, 39 * 16 - 5, .5) && p.number("heroi", "diz.parede") == 1, "para na parede, e sabe de que lado ela está: " + num(p.at("heroi").x));
    check(near(p.at("heroi").y, 160, .2), "depois de descer do outro lado");
    p.clean("andar");

    // Rampa íngreme demais é parede.
    check(p.g.editor().run("mudar peca=\"heroi\" campo=\"personagem.inclinacao\" valor=30").ok && p.g.editor().run("mover peca=\"heroi\" em=[280, 160]").ok, "não subir a 45 graus");
    p.steps(120);
    check(p.at("heroi").x < 322, "com inclinação de 30, a rampa de 45 graus o para: " + num(p.at("heroi").x));
}

static void rides_and_pushes() {
    build();
    write("heroi.lua", Walk);
    write("elevador.lua", "local eu\nfunction comeco(quem) eu = quem end\nfunction passo(s) local em = ler(eu, \"lugar.em\"); mover(eu, {em[1], em[2] - 32 * s}); mudar(eu, \"diz.sobe\", velocidade(eu)[2]) end\n");
    const std::string hero = "[heroi]\n" + Hero + "lugar.em = [60, 160]\nscript.arquivo = \"heroi.lua\"\n\n";
    scene(Map + hero + "[caixa]\ncorpo.medida = [14, 14]\ncorpo.tipo = \"solto\"\nlugar.em = [90, 153]\n\n[elevador]\ncorpo.medida = [48, 8]\ncorpo.tipo = \"levado\"\nlugar.em = [500, 164]\nscript.arquivo = \"elevador.lua\"\n");
    Played p;
    if (!p.good) return;
    p.g.hold("direita", 1), p.steps(60);
    check(p.at("caixa").x > 100 && near(p.at("caixa").y, 153, .5) && p.at("heroi").x < p.at("caixa").x, "empurra a caixa: " + num(p.at("caixa").x));
    check(std::find(p.said.begin(), p.said.end(), "encostou caixa") != p.said.end(), "e sabe em que encostou: " + all(p.said));
    p.g.hold("direita", 0);
    p.g.editor().run("mover peca=\"elevador\" em=[500, 164]"), p.g.editor().run("mover peca=\"heroi\" em=[500, 158]"), p.steps(10);
    const double y = p.at("heroi").y, lift = p.at("elevador").y;
    p.steps(60);
    check(near(lift - p.at("elevador").y, 32, .1) && near(y - p.at("heroi").y, 32, .7) && near(p.at("elevador").y - p.at("heroi").y, 4, .3) && p.text("heroi", "diz.pisa") == "elevador", "o elevador leva o personagem, sem folga: " + num(p.at("elevador").y - p.at("heroi").y));
    check(near(p.number("elevador", "diz.sobe"), -32, .1), "o levado tem velocidade: é ela que empurra e leva quem ele encontra: " + num(p.number("elevador", "diz.sobe")));
    p.clean("elevador");
}

// ---- os avisos e as perguntas ----
static void tells() {
    build();
    write("heroi.lua", Walk);
    write("sensor.lua", "local eu\nfunction comeco(quem) eu = quem end\nfunction entrou(quem) dizer(eu .. \" entrou \" .. quem); dizer(eu .. \" tem \" .. table.concat(encostadas(eu), \" \")); dizer(quem .. \" toca \" .. table.concat(encostadas(quem), \" \")) end\nfunction saiu(quem) dizer(eu .. \" saiu \" .. quem) end\n");
    write("caixa.lua", "local eu\nfunction comeco(quem) eu = quem end\nfunction encostou(outra) dizer(eu .. \" encostou \" .. outra) end\nfunction largou(outra) dizer(eu .. \" largou \" .. outra) end\n");
    write("moeda.lua", "local eu\nfunction comeco(quem) eu = quem end\nfunction entrou(quem) apagar(eu) end\n");
    const auto box = [](const char* id, const char* kind, double x, double y, const char* script, const char* more) { return "[" + std::string(id) + "]\ncorpo.medida = [16, 16]\n" + more + "corpo.tipo = \"" + kind + "\"\nlugar.em = [" + num(x) + ", " + num(y) + "]\n" + (*script ? "script.arquivo = \"" + std::string(script) + "\"\n" : "") + "\n"; };
    scene(Map + "[heroi]\n" + Hero + "lugar.em = [60, 160]\npersonagem.velocidade = 80\nscript.arquivo = \"heroi.lua\"\n\n" + box("caixa", "solto", 300, 100, "caixa.lua", "") + box("moeda", "parado", 120, 150, "moeda.lua", "corpo.sensor = true\n")
          + box("porta", "parado", 180, 150, "sensor.lua", "corpo.sensor = true\n") + box("inimigo", "personagem", 460, 158, "", ""));
    Played p;
    if (!p.good) return;
    p.steps(60);
    const auto count = [&](const std::string& what) { return std::count(p.said.begin(), p.said.end(), what); };
    check(count("caixa encostou chao") == 1, "a caixa solta avisa uma vez que encostou no chão: " + all(p.said));
    p.said.clear(), p.g.hold("direita", 1), p.steps(130), p.g.hold("direita", 0), p.steps(2);
    check(!p.g.scene().pieces.contains("moeda") && count("encostou moeda") == 0, "a moeda some quando entram nela, e o sensor não é coisa em que se encosta");
    check(count("porta entrou heroi") == 1 && count("porta tem heroi") == 1 && count("porta saiu heroi") == 1, "o sensor avisa quem entrou e quem saiu, e diz quem está nele: " + all(p.said));
    check(count("heroi toca chao porta") == 1, "e quem entrou também sabe em que está: " + all(p.said));
    check(count("largou chao") == 0 && count("encostou chao") == 0, "andar de um azulejo a outro não é largar o chão");
    p.g.editor().run("mover peca=\"heroi\" em=[430, 160]"), p.said.clear(), p.g.hold("direita", 1), p.steps(40), p.g.hold("direita", 0);
    check(count("encostou inimigo") == 1, "dois personagens que se encostam se avisam: " + all(p.said));
    p.said.clear(), p.g.editor().run("apagar peca=\"inimigo\""), p.steps(2);
    check(count("largou inimigo") == 1, "a peça apagada larga quem ela tocava: " + all(p.said));
    p.said.clear(), p.g.editor().run("apagar peca=\"caixa\""), p.g.editor().run("apagar peca=\"chao\""), p.steps(3);
    check(count("largou chao") == 1 && p.at("heroi").y > 160, "apagado o mapa, o chão some: " + all(p.said));
    p.clean("avisos");
}

static void asks() {
    build();
    write("mede.lua", R"(
local n = 0
function passo()
  n = n + 1
  if n == 1 then
    local bala = criar{nome = "Bala", numero = "bala", em = {100, 60}}
    mudar(bala, "corpo.medida", {4, 4})
    mudar(bala, "corpo.forma", "bola")
    mudar(bala, "corpo.tipo", "solto")
    lancar(bala, {320, 0})                                 -- no mesmo passo em que nasceu
    empurrar("caixa", {16 * 100, 0})
    dizer(raio({60, 60}, {0, 500}))
    local onde = raio_ate({60, 60}, {0, 500})
    dizer(math.floor(onde[1] + 0.5) .. " " .. math.floor(onde[2] + 0.5) .. " " .. math.floor(onde[3] + 0.5))
    dizer(raio({60, 60}, {0, 20}) == nil)
    dizer(raio({300, 90}, {0, 500}))                       -- começa dentro da caixa
    for _, tenta in ipairs{{andar, "caixa", 1}, {lancar, "chao", {1, 1}}, {lancar, "caixa", {1}}, {empurrar, "heroi", {1, 1}}, {velocidade, "nada"}, {velocidade, "solta"}, {andar, "heroi", 2}, {raio, {1, 2}, 3}, {mudar, "caixa", "corpo.atrito", 7}} do
      local ok, erro = pcall(table.unpack(tenta))
      dizer(tostring(ok) .. ": " .. tostring(erro))
    end
  end
  if n == 2 then
    mudar("cena", "diz.caixa", velocidade("caixa"))
    mudar("cena", "diz.bala", velocidade("bala"))
  end
end
)");
    scene(Map + "[caixa]\ncorpo.amortecimento = 0\ncorpo.medida = [16, 16]\ncorpo.tipo = \"solto\"\nlugar.em = [300, 90]\n\n[heroi]\n" + Hero + "lugar.em = [500, 160]\n\n[solta]\n", "script.arquivo = \"mede.lua\"\n");
    Played p;
    if (!p.good) return;
    p.steps(2);
    const std::vector<std::string> right = {"chao", "60 160 100", "true", "chao",
        "false: andar: peca: caixa não é personagem", "false: lancar: peca: chao não tem corpo", "false: lancar: velocidade: são dois números", "false: empurrar: peca: é um personagem", "false: velocidade: peca: não há peça nada",
        "false: velocidade: peca: solta não tem corpo", "false: andar: lado: 2 passa do limite", "false: raio: por: são dois números", "false: mudar: corpo.atrito: 7 passa do limite"};
    check(p.said.size() == right.size(), "as perguntas respondem todas: " + all(p.said));
    for (size_t i = 0; i < std::min(right.size(), p.said.size()); i++) check(p.said[i].find(right[i]) != std::string::npos, "esperava \"" + right[i] + "\", e veio \"" + p.said[i] + "\"");
    const auto speed = [&](const char* field) { const auto* v = p.g.scene().self.find(field); const auto* n = v ? v->as<Value::Numbers>() : nullptr; return n ? *n : Value::Numbers{0, 0}; };
    check(near(speed("diz.bala")[0], 320, .5) && near(speed("diz.bala")[1], 157 / 60., .1), "a bala sai com a velocidade pedida: " + num(speed("diz.bala")[0]));
    check(near(speed("diz.caixa")[0], 16, .1), "cem quilos empurrados com mil e seiscentos saem a dezesseis pontos por segundo: " + num(speed("diz.caixa")[0]));
    check(near(p.at("bala").x, 100 + 320 / 30., .5), "e a peça anda: " + num(p.at("bala").x));
    p.clean("perguntas");
}

// Um sensor preso numa peça que se mexe vai com ela, sem nenhum script: é o golpe de uma espada, ou o que o inimigo enxerga. E a rampa, para os dois lados.
static void carries() {
    build();
    write("sensor.lua", "local eu\nfunction comeco(quem) eu = quem end\nfunction entrou(quem) dizer(eu .. \" entrou \" .. quem) end\n");
    const auto ramp = [](const char* id, int x, const char* more) { return "[" + std::string(id) + "]\ncorpo.forma = \"rampa\"\ncorpo.tipo = \"parado\"\nimagem.arquivo = \"quadro.png\"\n" + more + "lugar.em = [" + std::to_string(x) + ", 152]\n\n[b" + id + "]\ncorpo.forma = \"bola\"\ncorpo.medida = [6, 6]\ncorpo.tipo = \"solto\"\nlugar.em = [" + std::to_string(x) + ", 130]\n\n"; };
    scene(Map + "[caixa]\ncorpo.medida = [16, 16]\ncorpo.tipo = \"solto\"\nlugar.em = [100, 20]\n\n[faro]\npai = \"caixa\"\ncorpo.medida = [8, 8]\ncorpo.sensor = true\ncorpo.tipo = \"parado\"\nlugar.em = [30, 0]\nscript.arquivo = \"sensor.lua\"\n\n[heroi]\n" + Hero + "lugar.em = [130, 160]\n\n"
          + ramp("sobe", 250, "") + ramp("desce", 450, "imagem.espelhada = true\n"));
    Played p;
    if (!p.good) return;
    p.steps(5);
    check(p.said.empty(), "de longe, o sensor preso na caixa não vê o personagem: " + all(p.said));
    p.steps(115);
    check(p.said == std::vector<std::string>{"faro entrou heroi"}, "a caixa cai, e o sensor desce com ela até o personagem: " + all(p.said));
    check(p.at("bsobe").x < 240 && p.at("bdesce").x > 460, "a rampa sobe para a direita, e espelhada para a esquerda: " + num(p.at("bsobe").x) + ", " + num(p.at("bdesce").x));
    p.clean("presos");
}

// Quem acaba de nascer também ouve: o golpe de espada posto com o inimigo já dentro, a peça criada no meio de um aviso e o script trocado com o contato feito.
static void hears() {
    build();
    const std::string says = "local eu\nfunction comeco(quem) eu = quem; dizer(eu .. \" começa\") end\nfunction passo() if not andou then andou = true; dizer(eu .. \" anda\") end end\n";
    const auto event = [](const char* name) { return "function " + std::string(name) + "(quem) dizer(eu .. \" " + name + " \" .. quem) end\n"; };
    write("sensor.lua", says + event("entrou") + event("saiu"));
    write("troca.lua", says + event("encostou") + event("largou"));
    write("velho.lua", "local eu\nfunction comeco(quem) eu = quem end\nfunction encostou(outra) dizer(\"o velho encostou \" .. outra) end\nfunction largou(outra) dizer(\"o velho largou \" .. outra) end\n");
    write("bola.lua", "function encostou(outra) if outra == \"chao\" then poe(\"faisca\", ler(\"bola\", \"lugar.em\")) end end\n" + std::string("function poe(numero, em) criar{nome = numero, numero = numero, em = em}; mudar(numero, \"corpo.medida\", {20, 20}); mudar(numero, \"corpo.sensor\", true); mudar(numero, \"corpo.tipo\", \"parado\"); mudar(numero, \"script.arquivo\", \"sensor.lua\") end\n"));
    write("mestre.lua", "local n = 0\nfunction passo()\n  n = n + 1\n  if n == 3 then criar{nome = \"golpe\", numero = \"golpe\", em = {60, 150}}; mudar(\"golpe\", \"corpo.medida\", {20, 20}); mudar(\"golpe\", \"corpo.sensor\", true); mudar(\"golpe\", \"corpo.tipo\", \"parado\"); mudar(\"golpe\", \"script.arquivo\", \"sensor.lua\") end\n"
                        "  if n == 20 then mudar(\"caixa\", \"script.arquivo\", \"troca.lua\"); mudar(\"zona\", \"script.arquivo\", \"troca.lua\") end\n  if n == 30 then mover(\"caixa\", {500, 60}); mover(\"heroi\", {200, 160}) end\nend\n");
    scene(Map + "[bola]\ncorpo.forma = \"bola\"\ncorpo.medida = [8, 8]\ncorpo.tipo = \"solto\"\nlugar.em = [300, 150]\nscript.arquivo = \"bola.lua\"\n\n[caixa]\ncorpo.medida = [16, 16]\ncorpo.tipo = \"solto\"\nlugar.em = [500, 152]\nscript.arquivo = \"velho.lua\"\n\n[heroi]\n" + Hero + "lugar.em = [60, 160]\n\n[zona]\nscript.arquivo = \"velho.lua\"\n", "script.arquivo = \"mestre.lua\"\n");
    Played p;
    if (!p.good) return;
    const auto about = [&](const char* who) { std::string s; for (const std::string& line : p.said) if (line.starts_with(who)) s += line + "; "; return s; };
    p.steps(3);
    check(about("golpe") == "golpe começa; golpe entrou heroi; ", "o sensor criado com alguém dentro começa e avisa no mesmo passo: " + all(p.said));
    p.steps(16);
    check(about("golpe") == "golpe começa; golpe entrou heroi; golpe anda; ", "e anda a partir do outro: " + all(p.said));
    check(about("faisca").find("faisca começa; faisca entrou bola; ") == 0 || about("faisca") == "faisca começa; faisca anda; faisca entrou bola; ", "a peça criada dentro de um aviso também ouve: " + all(p.said));
    p.steps(1);
    check(about("zona").empty(), "o script trocado no meio do passo só anda no outro: " + all(p.said));
    p.steps(4);
    check(about("caixa") == "caixa começa; caixa anda; caixa encostou chao; " && about("o velho") == "o velho encostou chao; ", "o script trocado ouve de novo o que já encostava: " + all(p.said));
    p.steps(8);
    check(about("caixa").ends_with("caixa largou chao; ") && about("o velho") == "o velho encostou chao; " && about("golpe").ends_with("golpe saiu heroi; "), "todo largou e todo saiu tem o par dele: " + all(p.said));
    p.clean("quem nasce");
}

// O script trocado de dentro de um aviso, com outros avisos ainda na fila: cada script ouve o começo uma vez, e só o fim do que ouviu começar.
static const std::string Pairs = R"(
local eu
local tem = {}                                              -- quem este script sabe que encosta
local function abre(nome, outra) if not eu then dizer("ERRO: " .. nome .. " antes do comeco") end; if tem[nome .. outra] then dizer("ERRO: " .. eu .. " ouviu " .. nome .. " " .. outra .. " em dobro") end; tem[nome .. outra] = true end
local function fecha(nome, outra) if not tem[nome .. outra] then dizer("ERRO: " .. tostring(eu) .. " ouviu o fim de " .. nome .. " " .. outra .. " sem par") end; tem[nome .. outra] = nil end
)";
static void swaps() {
    build("fisica.gravidade = 0\n");
    const std::string plain = Pairs + R"(
function comeco(quem) eu = quem; dizer(eu .. " novo") end
function encostou(outra) abre("encosta", outra); dizer(eu .. " encostou " .. outra) end
function entrou(outra) abre("dentro", outra); dizer(eu .. " entrou " .. outra) end
function largou(outra) fecha("encosta", outra); dizer(eu .. " largou " .. outra) end
function saiu(outra) fecha("dentro", outra); dizer(eu .. " saiu " .. outra) end
)";
    write("novo.lua", plain);
    // No começo de qualquer aviso de `eu`, troca o script de `troca.quem`, se o aviso é `troca.em`.
    write("troca.lua", Pairs + R"(
local function vez(nome) if ler("cena", "troca.em") == nome then mudar(ler("cena", "troca.quem"), "script.arquivo", "novo.lua") end end
function comeco(quem) eu = quem end
function encostou(outra) abre("encosta", outra); vez("encostou") end
function entrou(outra) abre("dentro", outra); vez("entrou") end
function largou(outra) fecha("encosta", outra); vez("largou") end
function saiu(outra) fecha("dentro", outra); vez("saiu") end
)");
    const auto box = [](const std::string& id, int x, const char* more) { return "[" + id + "]\ncorpo.amortecimento = 5\ncorpo.medida = [16, 16]\ncorpo.tipo = \"solto\"\n" + more + "lugar.em = [" + std::to_string(x) + ", 60]\nscript.arquivo = \"troca.lua\"\n\n"; };
    const auto play = [&](const std::string& event, const std::string& whom, const char* more, const std::string& right) {
        scene(box("a", 100, more) + box("b", 300, "") + box("c", 400, ""), "troca.em = \"" + event + "\"\ntroca.quem = \"" + whom + "\"\n");
        Played p;
        if (!p.good) return;
        const auto move = [&](const char* id, int x) { p.g.editor().run("mover peca=\"" + std::string(id) + "\" em=[" + std::to_string(x) + ", 60]"), p.g.editor().run("girar peca=\"" + std::string(id) + "\" giro=0"); };
        p.steps(3), move("b", 85), move("c", 115), p.steps(4), move("a", 700), p.steps(4);
        std::string mine;
        for (const std::string& s : p.said) { check(!s.starts_with("ERRO"), event + " troca " + whom + ": " + s); if (s.starts_with(whom + " ")) mine += s + "; "; }
        check(mine == right, event + " troca " + whom + ": " + mine);
        p.clean("trocas");
    };
    play("encostou", "a", "", "a novo; a encostou c; a encostou b; a largou b; a largou c; ");  // o próprio, com outro aviso na fila
    play("encostou", "b", "", "b novo; b encostou a; b largou a; ");  // a outra, que ainda ia ouvir
    play("encostou", "c", "", "c novo; c encostou a; c largou a; ");
    play("largou", "a", "", "a novo; "), play("largou", "b", "", "b novo; "), play("largou", "c", "", "c novo; ");
    play("entrou", "a", "corpo.sensor = true\n", "a novo; a entrou c; a entrou b; a saiu b; a saiu c; ");  // o sensor troca o próprio, com outro aviso na fila
    play("saiu", "a", "corpo.sensor = true\n", "a novo; ");

    // Apagada num passo e posta de novo no outro, igual: o script é outro, e não sabe de nada.
    write("volta.lua", "local n = 0\nfunction passo() n = n + 1; if n == 5 then mover(\"gatilho\", {315, 60}) end; if not ler(\"cena\", \"x.foi\") then return end; tirar(\"cena\", \"x.foi\"); criar{nome = \"x\", numero = \"x\", em = {100, 60}}; mudar(\"x\", \"corpo.medida\", {16, 16}); mudar(\"x\", \"corpo.tipo\", \"levado\"); mudar(\"x\", \"script.arquivo\", \"novo.lua\") end\n");
    write("gatilho.lua", "function encostou() apagar(\"x\"); mudar(\"cena\", \"x.foi\", true) end\n");
    const auto body = [](const char* id, const char* kind, int x, const char* script) { return "[" + std::string(id) + "]\nnome = \"" + id + "\"\ncorpo.medida = [16, 16]\ncorpo.tipo = \"" + kind + "\"\nlugar.em = [" + std::to_string(x) + ", 60]\n" + (*script ? "script.arquivo = \"" + std::string(script) + "\"\n\n" : "\n"); };
    scene(body("alvo", "parado", 300, "") + body("base", "solto", 115, "") + body("gatilho", "solto", 500, "gatilho.lua") + body("x", "levado", 100, "novo.lua"), "script.arquivo = \"volta.lua\"\n");
    Played p;
    p.steps(12), p.g.editor().run("mover peca=\"base\" em=[200, 60]"), p.steps(3);
    check(all(p.said) == "x novo\nx encostou base\nx novo\nx encostou base\nx largou base\n", "a peça refeita ouve tudo de novo: " + all(p.said));
}
// O mesmo, sorteado: de dentro dos avisos, os scripts criam, apagam, refazem, trocam script e corpo, mudam de lugar e trocam de cena. Cada um confere os próprios
// pares; no fim, parados, o que cada um sabe é o que encosta nele. Quem não termina cai pelo tempo do teste.
static void survives_chaos() {
    struct Dice : Module {
        std::mt19937 roll;
        explicit Dice(unsigned seed) : roll(seed) {}
        void offer(Game&, std::vector<ScriptFunction>& list) override { list.push_back({"dado", "De 1 a tanto.", {{"lados", "quantos", Rule::Whole, 1, 1e6}}, "o número", [this](const Arguments& a) { return ScriptReply{Value(double(1 + roll() % unsigned(*a.at("lados").as<double>()))), ""}; }}); }
    };
    build("fisica.gravidade = 0\n");
    const std::string wild = Pairs + R"(
local parar = false
local function script() return "s" .. dado(4) .. ".lua" end
local function poe(id)
  criar{nome = id, numero = id, em = {40 + dado(60), 40 + dado(60)}}
  mudar(id, "corpo.medida", {18, 18})
  if dado(3) == 1 then mudar(id, "corpo.sensor", true) end
  mudar(id, "corpo.tipo", ({"solto", "solto", "levado", "parado", "personagem"})[dado(5)])
  mudar(id, "script.arquivo", script())
end
local function apronta()
  if parar or ler("cena", "caos.fim") or dado(3) > 1 then return end
  local id, o = "p" .. dado(9), dado(23)
  if o <= 3 then pcall(poe, id)
  elseif o <= 5 then pcall(apagar, id)
  elseif o <= 7 then local antes = ler(eu, "script.arquivo"); if pcall(apagar, id) then pcall(poe, id); if dado(2) == 1 then pcall(mudar, id, "script.arquivo", antes) end end
  elseif o <= 11 then pcall(mudar, id, "script.arquivo", script())
  elseif o == 12 then pcall(mudar, eu, "script.arquivo", script())
  elseif o == 13 then pcall(mudar, "chao", "script.arquivo", script())
  elseif o == 14 then pcall(tirar, id, dado(2) == 1 and "script.arquivo" or "corpo.tipo")
  elseif o <= 16 then pcall(mudar, id, "corpo.tipo", ({"solto", "levado", "parado", "personagem"})[dado(4)])
  elseif o == 17 then pcall(mudar, id, "corpo.sensor", dado(2) == 1)
  elseif o == 18 then pcall(escalar, id, 0.5 + dado(10) / 10)
  elseif o <= 22 then pcall(mover, id, {40 + dado(60), 40 + dado(60)})
  elseif dado(6) == 1 then abrir(dado(2) == 1 and "a.cena.toml" or "b.cena.toml") end
end
function encostou(outra) abre("encosta", outra); apronta() end
function entrou(outra) abre("dentro", outra); apronta() end
function largou(outra) fecha("encosta", outra); apronta() end
function saiu(outra) fecha("dentro", outra); apronta() end
function passo()
  parar = ler("cena", "caos.fim")
  if dado(8) == 1 then pcall(apronta) end
  if parar ~= 2 or not ler(eu, "corpo.tipo") then return end
  local certo, meu = {}, {}                                 -- o que encosta agora, e o que este script sabe
  local sensor = ler(eu, "corpo.sensor") and ler(eu, "corpo.tipo") ~= "personagem"
  for _, o in ipairs(encostadas(eu)) do
    if sensor then certo[#certo + 1] = "dentro" .. o
    elseif not (ler(o, "corpo.sensor") and ler(o, "corpo.tipo") ~= "personagem") then certo[#certo + 1] = "encosta" .. o end
  end
  for nome in pairs(tem) do meu[#meu + 1] = nome end
  table.sort(certo) table.sort(meu)
  if table.concat(certo, " ") ~= table.concat(meu, " ") then dizer("ERRO: " .. eu .. " sabe de [" .. table.concat(meu, " ") .. "], e encosta em [" .. table.concat(certo, " ") .. "]") end
  dizer("conferido")
end
)";
    write("s1.lua", wild + "function comeco(quem) eu = quem end\n"), write("s2.lua", wild + "function comeco(quem) eu = quem; apronta() end\n");
    write("s3.lua", wild + "function comeco(quem) eu = quem; if not ler(\"cena\", \"caos.fim\") then mudar(eu, \"script.arquivo\", \"s4.lua\") end end\n"), write("s4.lua", wild + "function comeco(quem) eu = quem; if not ler(\"cena\", \"caos.fim\") and dado(2) == 1 then mudar(eu, \"script.arquivo\", \"s3.lua\") end end\n");
    std::string pieces;
    for (int i = 1; i <= 9; i++) pieces += "[p" + std::to_string(i) + "]\ncorpo.medida = [18, 18]\ncorpo.tipo = \"" + (i % 3 == 0 ? "personagem" : i % 3 == 1 ? "solto" : "levado") + "\"\nlugar.em = [" + std::to_string(40 + i * 7) + ", " + std::to_string(40 + i * i % 50) + "]\nscript.arquivo = \"s" + std::to_string(1 + i % 4) + ".lua\"\n\n";
    scene(Map + pieces), std::filesystem::copy_file(root + "/a.cena.toml", root + "/b.cena.toml");
    size_t checked = 0, wrong = 0;
    const unsigned Seeds = getenv("SORTEIOS") ? unsigned(atoi(getenv("SORTEIOS"))) : 40;  // mais, à mão, para procurar
    for (unsigned seed = 1; seed <= Seeds; seed++) {
        Played p(false, std::make_unique<Dice>(seed));
        if (!p.good) return;
        p.steps(250), p.g.editor().run("mudar peca=\"cena\" campo=\"caos.fim\" valor=1");
        p.steps(5), p.g.editor().run("mudar peca=\"cena\" campo=\"caos.fim\" valor=2"), p.steps(3);
        for (const std::string& s : p.said) if (s == "conferido") checked++; else if (++wrong <= 5) check(false, "sorteio " + std::to_string(seed) + ": " + s);
        for (const std::string& s : p.g.troubles) if (s.find(", linha ") != s.npos && ++wrong <= 5) check(false, "sorteio " + std::to_string(seed) + ": " + s);
    }
    check(!wrong, "erros nos sorteios: " + std::to_string(wrong)), check(checked > 7 * Seeds, "os sorteios acabam com scripts que conferem: " + std::to_string(checked));
}
// Crescer e encolher a cada passo refaz o corpo, e isso não é sair: de quem está no sensor, do sensor e de quem encosta.
static void breathes() {
    build("fisica.gravidade = 0\n");
    write("sensor.lua", "local eu\nfunction comeco(quem) eu = quem end\nfunction entrou(quem) dizer(eu .. \" entrou \" .. quem) end\nfunction saiu(quem) dizer(eu .. \" saiu \" .. quem) end\n");
    std::string pieces = "[zona]\ncorpo.medida = [300, 100]\ncorpo.sensor = true\ncorpo.tipo = \"parado\"\nlugar.em = [200, 60]\nscript.arquivo = \"sensor.lua\"\n\n";
    int x = 100;
    for (const char* kind : {"solto", "levado", "personagem"}) pieces += "[" + std::string(kind) + "]\ncorpo.medida = [16, 20]\ncorpo.tipo = \"" + kind + "\"\nlugar.em = [" + std::to_string(x += 50) + ", 60]\n\n";
    for (const char* who : {"zona", "solto", "levado", "personagem"}) for (const char* field : {"parado", "levado"}) {
        scene(pieces);
        Played p;
        if (!p.good) return;
        p.g.editor().run("mudar peca=\"zona\" campo=\"corpo.tipo\" valor=\"" + std::string(field) + "\"");
        for (int i = 0; i < 60; i++) p.g.editor().run("escalar peca=\"" + std::string(who) + "\" escala=" + num(1 + .3 * std::sin(i * .4))), p.steps(1);
        std::sort(p.said.begin(), p.said.end());
        check(p.said == std::vector<std::string>{"zona entrou levado", "zona entrou personagem", "zona entrou solto"}, std::string(who) + " que respira, sensor " + field + ": " + all(p.said));
        p.clean("respirar");
    }
}

// Virar, crescer, girar e ser levado pelo pai não param o personagem; só o `mover` para. Cada conta é contra outro que não muda nada.
static void keeps_going() {
    build();
    write("heroi.lua", Walk);
    const auto hero = [](const std::string& id, const std::string& more) { return "[" + id + "]\n" + Hero + "corpo.encontra = [0]\ncorpo.grupo = 1\npersonagem.velocidade = 80\nscript.arquivo = \"heroi.lua\"\n" + more + "\n"; };
    scene("[chao]\ncorpo.encontra = [0, 1]\nmapa.arquivo = \"chao.mapa.toml\"\n\n" + hero("livre", "lugar.em = [30, 160]\n") + hero("muda", "lugar.em = [30, 160]\n") + "[carro]\nlugar.em = [20, 100]\nlugar.giro = 90\n\n" + hero("preso", "pai = \"carro\"\nlugar.em = [60, -10]\nlugar.giro = -90\n")
          + "[zona]\ncorpo.medida = [600, 300]\ncorpo.encontra = [1]\ncorpo.sensor = true\ncorpo.tipo = \"parado\"\nlugar.em = [320, 50]\nscript.arquivo = \"zona.lua\"\n");
    write("zona.lua", "function saiu(quem) dizer(\"saiu \" .. quem) end\n");
    Played p;
    if (!p.good) return;
    const auto run = [&](const std::string& command) { check(p.g.editor().run(command).ok, command); };
    const auto together = [&](int steps, const std::function<void(int)>& change, const char* what, double slack) {
        double most = 0;
        bool ground = true;
        for (int i = 0; i < steps; i++) {
            change(i), p.steps(1);
            most = std::max({most, std::fabs(double(p.at("muda").x - p.at("livre").x)), std::fabs(double(p.at("muda").y - p.at("livre").y))});
            ground &= p.g.editor().piece("muda")->yes("diz.chao") == p.g.editor().piece("livre")->yes("diz.chao");
        }
        check(most <= slack && ground, std::string(what) + " não muda o passo dele nem o tira do chão: " + num(most) + (ground ? "" : ", fora do chão"));
    };
    const auto flip = [&](int i) { run("escalar peca=\"muda\" escala=[" + std::string(i % 2 ? "1" : "-1") + ", 1]"); };
    const auto spin = [&](int i) { run("girar peca=\"muda\" giro=" + std::to_string(i * 7 % 360)); };
    const auto grow = [&](int i) { run("escalar peca=\"muda\" escala=" + num(1 + .25 * std::sin(i * .3))); };
    p.steps(3);
    const double side = p.at("preso").y - p.at("preso").x;  // o preso anda no mundo, e a cena guarda o lugar dele a partir do carro
    check(near(p.at("preso").x, 30, .01) && near(p.at("preso").y, 160, .1) && side > 0, "o preso num pai girado fica em pé no chão: " + num(p.at("preso").x) + ", " + num(p.at("preso").y));
    p.g.hold("direita", 1);
    together(20, flip, "virar, andando,", .01), together(20, spin, "girar, andando,", .01), together(20, grow, "crescer e encolher, andando,", .15);
    check(near(p.at("livre").x - 30, 80, 5) && near(p.at("preso").x, p.at("livre").x, .1), "o preso anda igual aos outros: " + num(p.at("preso").x) + " e " + num(p.at("livre").x));
    run("girar peca=\"muda\" giro=0"), run("escalar peca=\"muda\" escala=1"), p.g.hold("direita", 0), p.steps(30);
    const auto jumping = [&](const std::function<void(int)>& change, const char* what, double slack) { p.g.hold("direita", 1), p.g.hold("pular", 1), together(12, change, what, slack), p.g.hold("pular", 0), p.g.hold("direita", 0), together(60, [](int) {}, what, slack); };
    jumping(flip, "virar, no meio do pulo,", .01), jumping(spin, "girar, no meio do pulo,", .01), jumping(grow, "crescer e encolher, no meio do pulo,", .15);
    check(p.said.end() == std::find(p.said.begin(), p.said.end(), "saiu muda"), "e mudar de tamanho não é sair do sensor em que está: " + all(p.said));

    // O pai anda, e ele vai junto com a velocidade que tinha.
    p.g.hold("direita", 1), p.steps(10);
    const double apart = p.at("preso").x - p.at("livre").x;
    for (int i = 1; i <= 20; i++) run("mover peca=\"carro\" em=[" + std::to_string(20 + i) + ", 100]"), p.steps(1);
    check(near(p.at("preso").x - p.at("livre").x - apart, 20, .5) && p.g.editor().piece("preso")->yes("diz.chao"), "com o pai que anda, soma os dois passos: " + num(p.at("preso").x - p.at("livre").x - apart));
    // Só quem é posto em outro lugar para.
    const auto speed = [&] { return p.g.editor().piece("muda")->find("diz.velocidade")->as<Value::Numbers>()->at(0); };
    p.steps(5), p.g.hold("direita", 0);
    Value::Numbers here = *p.g.editor().piece("muda")->find("lugar.em")->as<Value::Numbers>();
    here[0] += .0005;                                       // o script fez a conta em metros e voltou
    check(p.g.editor().run("mover", {{"peca", "muda"}, {"em", Value(here)}}).ok, "mover para onde já está"), p.steps(1);
    check(speed() > 50, "posto onde já estava, ele segue: " + num(speed()));
    run("mover peca=\"muda\" em=[100, 160]"), p.steps(1);
    check(speed() == 0 && near(p.at("muda").x, 100, .01), "posto em outro lugar, para: " + num(speed()));
    // Apoiado no meio, quem cresce sobe do chão em que entrou; e de lado, o corpo vai com a imagem.
    run("mudar peca=\"muda\" campo=\"imagem.apoio\" valor=[0.5, 0.5]"), run("mover peca=\"muda\" em=[100, 146]"), p.steps(5);
    for (int i = 1; i <= 20; i++) run("escalar peca=\"muda\" escala=" + num(1 + i * .05)), p.steps(1);
    check(near(p.at("muda").y, 160 - 28, .3) && p.g.editor().piece("muda")->yes("diz.chao"), "apoiado no meio, cresce para cima: " + num(p.at("muda").y));
    run("escalar peca=\"muda\" escala=0.0001"), p.steps(2);
    check(!p.g.troubles.empty() && p.g.troubles[0].find("muda, corpo.tipo: não deu para fazer o corpo") != std::string::npos, "pequeno demais, fica sem corpo e avisa: " + all(p.g.troubles));
}

// As peças de dentro de uma peça pronta, `a/b`: a física escreve nelas o que muda, e a original fica como era.
static void nests() {
    build();
    write("heroi.lua", Walk), write("sensor.lua", "local eu\nfunction comeco(quem) eu = quem end\nfunction entrou(quem) dizer(eu .. \" entrou \" .. quem) end\n");
    write("time.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[caixa]\ncorpo.medida = [16, 16]\ncorpo.tipo = \"solto\"\nlugar.em = [0, 0]\nlugar.giro = 20\n\n[heroi]\n" + Hero + "lugar.em = [40, 0]\nscript.arquivo = \"heroi.lua\"\n\n[zona]\npai = \"heroi\"\ncorpo.medida = [8, 8]\ncorpo.sensor = true\ncorpo.tipo = \"parado\"\nlugar.em = [60, -10]\nscript.arquivo = \"sensor.lua\"\n");
    scene(Map + "[a]\ncena.arquivo = \"time.cena.toml\"\nlugar.em = [60, 100]\n\n[b]\ncena.arquivo = \"time.cena.toml\"\nlugar.em = [400, 60]\n\n[muro]\ncorpo.medida = [8, 16]\ncorpo.tipo = \"solto\"\nlugar.em = [192, 152]\n");
    Played p;
    if (!p.good) return;
    p.steps(120);
    check(near(p.at("a/caixa").y, 152, .3) && near(p.at("b/caixa").y, 152, .3) && near(p.at("a/caixa").x, 60, 6), "a caixa de cada uma cai até o chão: " + num(p.at("a/caixa").x) + ", " + num(p.at("a/caixa").y));
    const double giro = std::fabs(p.number("a/caixa", "lugar.giro"));
    check(near(std::fmod(giro, 90), 0, .5) || near(std::fmod(giro, 90), 90, .5), "e assenta de lado: " + num(giro));
    check(near(p.at("a/heroi").x, 100, .01) && near(p.at("a/heroi").y, 160, .2) && p.g.editor().piece("a/heroi")->yes("diz.chao"), "o personagem de dentro para em pé: " + num(p.at("a/heroi").y));
    p.said.clear(), p.g.hold("direita", 1), p.steps(20), p.g.hold("direita", 0);
    check(near(p.at("a/heroi").x - 100, p.at("b/heroi").x - 440, .1) && p.at("a/heroi").x > 110, "anda: " + num(p.at("a/heroi").x));
    check(std::count(p.said.begin(), p.said.end(), "a/zona entrou muro") == 1, "e o sensor preso nele vai junto e avisa: " + all(p.said));
    check(p.g.editor().piece("a")->find("lugar.em")->as<Value::Numbers>()->at(0) == 60, "a peça pronta fica onde estava");
    p.clean("peça pronta");
}

// ---- o que se ajusta ----
static void adjusts() {
    build("fisica.gravidade = 0\n");
    const auto ball = [](const char* id, double x, double y, const char* more) { return "[" + std::string(id) + "]\ncorpo.medida = [8, 8]\n" + more + "corpo.forma = \"bola\"\ncorpo.tipo = \"solto\"\nlugar.em = [" + num(x) + ", " + num(y) + "]\n\n"; };
    write("lanca.lua", "function passo() if not foi then foi = true; lancar(\"lisa\", {160, 0}); lancar(\"freada\", {160, 0}); lancar(\"passa\", {160, 0}) end end\n");
    scene("[chao]\ncorpo.quique = 1\nmapa.arquivo = \"chao.mapa.toml\"\n\n[muro]\ncorpo.grupo = 3\ncorpo.medida = [8, 16]\ncorpo.tipo = \"parado\"\nlugar.em = [150, 80]\n\n" + ball("lisa", 60, 40, "") + ball("freada", 60, 60, "corpo.amortecimento = 2\n") + ball("passa", 60, 80, "corpo.encontra = [0, 1]\n"), "script.arquivo = \"lanca.lua\"\n");
    Played p;
    if (!p.good) return;
    p.steps(60);
    check(near(p.at("lisa").x, 220, 1) && p.at("lisa").y == 40, "com gravidade zero, a bola anda reto e não cai: " + num(p.at("lisa").x));
    check(near(p.at("passa").x, 220, 1), "quem não encontra o grupo 3 passa pelo muro: " + num(p.at("passa").x));
    p.steps(400);
    const Vec2 rest = p.at("freada");
    check(near(rest.x, 60 + 160 / 2., 3), "com amortecimento 2, ela anda metade da velocidade e para: " + num(rest.x));
    p.steps(60);
    check(p.at("freada").x == rest.x, "parada de verdade");
    check(p.at("lisa").x < 620 && p.at("lisa").x > 20, "e a outra bate na tabela e volta: " + num(p.at("lisa").x));
    p.clean("ajustes");

    scene(Map + ball("cai", 60, 40, ""), "fisica.gravidade = 320\n");  // a cena manda mais que o projeto
    Played q;
    q.steps(30);
    check(near(q.at("cai").y, 40 + 320 * .125, 1.5), "a gravidade da cena vale no lugar da do projeto: " + num(q.at("cai").y));
}

static void complains() {
    build("fisica.gravidade = -3\nfisica.vento = 1\n");
    scene(R"([a]
corpo.tipo = "solta"

[b]
corpo.medida = [4, 4]
corpo.forma = "quadrada"
corpo.tipo = "solto"
corpo.cor = "azul"

[c]
corpo.tipo = "parado"

[d]
corpo.atrito = 3
corpo.encontra = 2
corpo.medida = [1, 2, 3]
corpo.tipo = "personagem"
imagem.arquivo = "quadro.png"
personagem.pulo = "alto"

[e]
corpo.forma = "bola"

[f]
corpo.amortecimento = 1
corpo.medida = [4, 4]
corpo.tipo = "parado"
personagem.pulo = 3

[g]
corpo.tipo = "solto"
corpo.um_lado = ["ponte"]
mapa.arquivo = "chao.mapa.toml"
corpo.rampa = ["gelo"]

[h]
personagem.pulo = 3
)");
    Played p(false);
    p.steps(3);
    const std::string said = all(p.g.troubles);
    for (const char* why : {"projeto.toml, fisica.gravidade: -3 passa do limite", "projeto.toml, fisica.vento: o jogo não conhece este campo", "a, corpo.tipo: é parado, levado, solto ou personagem, e não solta", "b, corpo.forma: é caixa, bola, capsula ou rampa, e não quadrada",
                            "b, corpo.cor: o jogo não conhece este campo", "c, corpo.medida: falta", "d, corpo.atrito: não vale no personagem", "d, corpo.encontra: é uma lista de grupos", "d, corpo.medida: é uma lista de 2 números", "d, personagem.pulo: é um número",
                            "e, corpo.tipo: falta", "f, corpo.amortecimento: não vale no parado", "f, personagem.pulo: não vale no parado", "g, corpo.tipo: não vale numa peça com mapa", "g, corpo.rampa: o mapa não tem o terreno gelo", "h, corpo.tipo: falta"})
        check(said.find(why) != said.npos, std::string("avisa \"") + why + "\", e não:\n" + said);
    check(p.g.troubles.size() == 16, "cada defeito uma vez só, e nenhum a mais: " + std::to_string(p.g.troubles.size()) + "\n" + said);
}

// Uma cena abre a outra, muitas vezes: cada mundo acaba com a cena dele. Cabem 128 de uma vez.
static void lets_go() {
    build();
    write("b.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[so]\ncorpo.medida = [8, 8]\ncorpo.tipo = \"solto\"\nlugar.em = [7, 8]\n");
    scene(Map + "[heroi]\n" + Hero + "lugar.em = [60, 160]\n");
    Played p;
    for (int i = 0; i < 300; i++) p.g.go(i % 2 ? "a.cena.toml" : "b.cena.toml"), p.steps(2);
    check(p.g.scene().pieces.contains("heroi") && near(p.at("heroi").y, 160, .2), "trezentas trocas de cena depois, o chão ainda segura");
    p.clean("trocar de cena");
    // Quem cai para fora do alcance da cena perde o corpo, e o jogo segue.
    p.g.go("b.cena.toml"), p.steps(2), p.g.editor().run("mover peca=\"so\" em=[0, 999990]"), p.steps(120);
    const double end = p.at("so").y;
    p.steps(10);
    check(end > 999990 && end <= 1e6 && p.at("so").y == end, "quem cai para fora do alcance da cena para na beira dele: " + num(end));
    check(p.g.troubles.size() == 1 && p.g.troubles[0].starts_with("b.cena.toml: so, lugar.em: ela saiu do alcance da cena"), "com um aviso só: " + all(p.g.troubles));
    p.g.editor().run("mover peca=\"so\" em=[0, 0]"), p.steps(30);
    check(p.at("so").y > 10, "e trazida de volta, cai outra vez");
}
// Sem peso enquanto o script quer: sobe, fica parado e desce a escada; larga, e cai; e dali pula com `lancar`.
static void climbs() {
    build();
    for (const char* name : {"heroi.lua", "heroi2.lua"}) write(name, R"(
local eu, escada
function comeco(quem) eu = quem end
function passo()
  local lado = acao("direita") - acao("esquerda")
  escada = false
  for _, outra in ipairs(encostadas(eu)) do escada = escada or outra == "escada" end
  if escada and apertou("pular") then solta = true; lancar(eu, {0, -100}) end
  if escada and not solta then voar(eu, {lado * 40, (acao("baixo") - acao("cima")) * 50}) else andar(eu, lado) end
  mudar(eu, "diz.chao", no_chao(eu))
end
)");
    scene(Map + "[escada]\ncorpo.medida = [16, 120]\ncorpo.sensor = true\ncorpo.tipo = \"parado\"\nlugar.em = [60, 100]\n\n[heroi]\n" + Hero + "lugar.em = [60, 160]\npersonagem.velocidade = 80\nscript.arquivo = \"heroi.lua\"\n");
    Played p;
    if (!p.good) return;
    p.steps(3), p.g.hold("cima", 1), p.steps(60), p.g.hold("cima", 0);
    const double high = p.at("heroi").y;
    check(near(high, 110, 2), "sobe a escada na velocidade pedida: " + num(high));
    p.steps(60);
    check(near(p.at("heroi").y, high, 1), "e fica parado nela, sem cair: " + num(p.at("heroi").y));
    p.g.hold("baixo", 1), p.steps(30);
    check(near(p.at("heroi").y, high + 25, 2), "desce: " + num(p.at("heroi").y));
    p.steps(60), p.g.hold("baixo", 0);
    check(near(p.at("heroi").y, 160, .2) && p.g.editor().piece("heroi")->yes("diz.chao"), "e embaixo pisa no chão: " + num(p.at("heroi").y));
    p.g.hold("cima", 1), p.steps(60), p.g.hold("cima", 0), p.g.hold("pular", 1), p.g.hold("pular", 0), p.steps(10);
    const double top = p.at("heroi").y;
    check(top < high - 8, "pula dali: " + num(top));
    p.steps(120);
    check(near(p.at("heroi").y, 160, .2), "e, sem voar, volta a ter peso: " + num(p.at("heroi").y));
    p.g.editor().run("mudar peca=\"heroi\" campo=\"script.arquivo\" valor=\"heroi2.lua\""), p.g.editor().run("mover peca=\"heroi\" em=[60, 120]"), p.g.hold("cima", 1), p.steps(10);
    const double held = p.at("heroi").y;
    p.g.editor().run("apagar peca=\"escada\""), p.steps(12);
    check(held < 116 && p.at("heroi").y > held + 1.5, "o peso volta no passo em que o script não chama: " + num(held) + ", " + num(p.at("heroi").y));
    p.clean("escada");
}
// Cada azulejo de rampa é um corpo: há um teto, com aviso.
static void too_many_ramps() {
    build();
    std::string rows, row;
    for (int i = 0; i < 16; i++) row += i ? ", 2" : "2";
    for (int y = 0; y < 80; y++) for (int x = 0; x < 80; x += 16) rows += "y" + std::to_string(y) + ".x" + std::to_string(x) + " = [" + row + "]\n";
    write("rampas.mapa.toml", "[mapa]\nformato = 1\nfolha.arquivo = \"folha.png\"\nfolha.azulejo = [16, 16]\nfolha.colunas = 4\nfolha.beira = 0\nfolha.espaco = 0\n\n[terreno.subida]\nregra = \"um\"\nprimeiro = 2\n\n[camada.chao]\nordem = 0\n" + rows);
    const auto ball = [](const char* id, int y) { return "[" + std::string(id) + "]\ncorpo.forma = \"bola\"\ncorpo.medida = [4, 4]\ncorpo.tipo = \"solto\"\nlugar.em = [1272, " + std::to_string(y) + "]\n\n"; };
    scene("[morro]\ncorpo.rampa = [\"subida\"]\nmapa.arquivo = \"rampas.mapa.toml\"\n\n" + ball("alta", -10) + ball("baixa", 1186));
    Played p(false);
    p.steps(60);
    check(p.g.troubles.size() == 1 && p.g.troubles[0] == "a.cena.toml: morro, mapa.arquivo: passou de 5000 azulejos de rampa, e os outros não seguram ninguém", "o teto de rampas avisa uma vez: " + all(p.g.troubles));
    check(p.at("alta").y < 20 && p.at("baixa").y > 1230, "as primeiras seguram, e as que passam do teto não: " + num(p.at("alta").y) + ", " + num(p.at("baixa").y));
}
// O que a cena escreve fora do alcance, ou de um tamanho sem sentido, não entra no mundo: uma peça dessas estragaria a conta das outras.
static void refuses() {
    build();
    const auto one = [](const char* id, const char* more) { return "[" + std::string(id) + "]\ncorpo.tipo = \"solto\"\n" + more + "\n"; };
    scene("[chao]\nlugar.em = [999990, 0]\nmapa.arquivo = \"chao.mapa.toml\"\n\n" + one("longe", "corpo.medida = [8, 8]\nlugar.em = [1e7, 0]\n") + one("imensa", "corpo.medida = [1000, 1000]\nlugar.escala = 5000\n") + one("infinita", "corpo.medida = [8, 8]\nlugar.em = [1e300, 1e300]\n")
          + one("nada", "corpo.medida = [8, 8]\nlugar.escala = 0\n") + "[pai]\nlugar.em = [900000, 0]\n\n" + one("filha", "pai = \"pai\"\ncorpo.medida = [8, 8]\nlugar.em = [900000, 0]\n") + one("boa", "corpo.medida = [8, 8]\nlugar.em = [7, 8]\n"));
    Played p(false);
    p.steps(30);
    const std::string said = all(p.g.troubles);
    for (const char* why : {"chao, lugar.em: o mapa passa de um milhão de pontos", "longe, lugar.em: fica a mais de um milhão", "imensa, corpo.medida: com a escala, passa de um milhão", "infinita, lugar.em: fica a mais de um milhão", "nada, corpo.tipo: não deu para fazer o corpo", "filha, lugar.em: fica a mais de um milhão"})
        check(said.find(why) != said.npos, std::string("avisa \"") + why + "\", e não:\n" + said);
    check(p.g.troubles.size() == 6, "um aviso de cada: " + said);
    check(p.at("boa").y > 20 && p.number("imensa", "lugar.em") == -1, "e a boa cai como sempre: " + num(p.at("boa").y));
}

// A mesma entrada dá o mesmo fim: tudo o que se mexe, escrito inteiro, duas vezes.
static std::string match(const std::function<void(Played&, int)>& play, int steps) {
    Played p;
    std::string all;
    for (int i = 0; i < steps && p.good; i++) { play(p, i), p.steps(1); if (i % 60 == 0) all += p.g.scene().write(); }
    p.clean("partida");
    return all + p.g.scene().write();
}
static void repeats() {
    build();
    write("heroi.lua", Walk), write("elevador.lua", "local eu, t = nil, 0\nfunction comeco(quem) eu = quem end\nfunction passo(s) t = t + s; mover(eu, {520 + 40 * math.sin(t), 120 + 30 * math.cos(t * 1.7)}); girar(eu, 20 * math.sin(t)) end\n");
    std::string boxes;
    for (int i = 0; i < 40; i++) boxes += "[c" + std::to_string(i) + "]\ncorpo.forma = \"" + (i % 3 == 0 ? "bola" : i % 3 == 1 ? "caixa" : "capsula") + "\"\ncorpo.medida = [" + std::to_string(6 + i % 5) + ", " + std::to_string(12 + i % 4) + "]\ncorpo.quique = 0.3\ncorpo.tipo = \"solto\"\nlugar.em = [" + std::to_string(100 + i * 11) + ", " + std::to_string(-i * 7) + "]\nlugar.giro = " + std::to_string(i * 13) + "\n\n";
    scene(Map + "[elevador]\ncorpo.medida = [48, 8]\ncorpo.tipo = \"levado\"\nscript.arquivo = \"elevador.lua\"\n\n[heroi]\n" + Hero + "lugar.em = [60, 160]\npersonagem.pulos = 2\nscript.arquivo = \"heroi.lua\"\n\n" + boxes);
    const auto keys = [](Played& p, int i) { p.g.hold("direita", i % 400 < 260), p.g.hold("esquerda", i % 400 >= 300), p.g.hold("pular", i % 47 < 9), p.g.hold("agir", i % 211 == 0), p.g.hold("baixo", i % 131 == 0); };
    const std::string one = match(keys, 1500), two = match(keys, 1500);
    check(one == two && one.size() > 10000, "a mesma entrada dá a mesma partida, com corpos, mapa e personagem");
    const std::string other = match([&](Played& p, int i) { keys(p, i); if (i == 100) p.g.hold("esquerda", 1); }, 1500);
    check(one != other, "e uma tecla a mais, outra: a conta olha mesmo a partida");
}

// ---- os exemplos e o guia ----
static std::string parts;
static void examples() {
    const auto go = [&](const char* name) { root = parts + "/" + name; };
    go("plataforma");
    {
        Played p;
        if (!p.good) return;
        const Vec2 crate = p.at("caixa");
        p.g.hold("direita", 1);
        for (int i = 0; i < 900 && p.at("heroi").x < 528; i++) p.g.hold("pular", i > 120 && i % 60 < 30), p.steps(1);
        check(p.at("heroi").x >= 528 && p.at("caixa").x > crate.x + 8, "anda, empurra a caixa e passa a subida: " + num(p.at("heroi").x) + ", " + num(p.at("caixa").x));
        check(p.number("heroi", "conta.moedas") >= 1, "pega uma moeda no caminho: " + num(p.number("heroi", "conta.moedas")));
        p.g.hold("direita", 0), p.g.hold("pular", 0);
        p.g.editor().run("mover peca=\"heroi\" em=[536, 190]");
        double top = 1e9;
        for (int i = 0; i < 400; i++) p.steps(1), top = std::min(top, double(p.at("heroi").y));
        check(near(top, 128, 1), "o elevador o leva ao alto: " + num(top));
        for (int i = 0; i < 400 && p.at("elevador").y > 128; i++) p.steps(1);
        p.g.hold("direita", 1), p.steps(100), p.g.hold("direita", 0);
        check(near(p.at("heroi").y, 128, .3) && !p.g.scene().pieces.contains("moeda-3"), "e dali se chega à última moeda: " + num(p.at("heroi").x) + ", " + num(p.at("heroi").y));
        p.g.editor().run("mover peca=\"heroi\" em=[264, 208]"), p.steps(2), p.g.hold("pular", 1), p.steps(100), p.g.hold("pular", 0);
        check(near(p.at("heroi").y, 176, .3) && !p.g.scene().pieces.contains("moeda-2"), "sobe na ponte por baixo, e pega a moeda dela: " + num(p.at("heroi").y));
        p.g.hold("baixo", 1), p.steps(60);
        check(near(p.at("heroi").y, 208, .3), "e desce dela: " + num(p.at("heroi").y));
        p.clean("plataforma");
    }
    go("minigolfe");
    {
        Played p;
        if (!p.good) return;
        const auto hit = [&] { p.g.hold("pular", 1), p.g.hold("pular", 0), p.steps(1); };
        hit();
        p.steps(24);
        check(!p.g.editor().piece("mira")->yes("imagem.visivel", true) && p.at("bola").x > 110, "a tacada sai, e a mira some: " + num(p.at("bola").x));
        p.steps(600);
        const Vec2 rest = p.at("bola");
        p.steps(30);
        check(p.at("bola").x == rest.x && p.g.editor().piece("mira")->yes("imagem.visivel") && near(p.at("mira").x, rest.x, .01), "ela para sozinha, e a mira volta nela: " + num(rest.x));
        check(near(rest.y, 88, .5) && rest.x > 20 && rest.x < 300, "sem queda, e dentro da tabela: " + num(rest.y));
        // A bola veloz passa pelo buraco, e a devagar cai.
        p.g.editor().run("mover peca=\"bola\" em=[264, 120]"), p.g.editor().run("tirar peca=\"bola\" campo=\"conta.tacadas\"");
        p.g.hold("esquerda", 1), p.steps(60), p.g.hold("esquerda", 0), p.steps(1), hit();
        for (int i = 0; i < 300 && p.g.scene().pieces.contains("bola"); i++) p.steps(1);
        check(!p.g.scene().pieces.contains("bola") && !p.g.scene().pieces.contains("mira") && p.g.scene().self.number("jogo.tacadas") == 1, "a tacada para cima acaba no buraco, com uma tacada na conta");
        p.clean("minigolfe");
    }
    {                                                       // com o dedo: puxa para trás e solta. A mira vira, e a força vai com a distância
        Played p;
        if (!p.good) return;
        Actions actions;
        p.g.bind(actions);
        const auto frame = [&](std::vector<Finger> fingers, bool lost = false) {
            Moment m;
            m.lost = lost;
            m.seconds = Game::Step, m.width = 640, m.height = 360, m.fingers = std::move(fingers), actions.read(m);
            GameFrame f{actions, {640, 360, {}}, Game::Step};
            p.g.show(640, 360), p.g.update(f);
        };
        const auto drag = [&](float x, float y) {           // em pontos da tela, que são dois por ponto da cena; devolve quanto a bola andou
            p.g.editor().run("mover peca=\"bola\" em=[60, 88]"), p.steps(2);
            for (int i = 0; i <= 10; i++) frame({{1, 400 + x * float(i) / 10, 200 + y * float(i) / 10}});
            check(p.at("bola").x == 60, "enquanto puxa, ela espera");
            frame({}), frame({});
            const Vec2 from = p.at("bola");
            for (int i = 0; i < 12; i++) frame({});
            return Vec2{p.at("bola").x - from.x, p.at("bola").y - from.y};
        };
        const Vec2 strong = drag(-120, 0);
        check(strong.x > 35 && near(strong.y, 0, .1), "puxada para a esquerda, vai para a direita: " + num(strong.x));
        p.steps(600);
        const Vec2 weak = drag(0, 60);
        check(near(weak.y, -strong.x / 2, 1) && near(weak.x, 0, .1) && near(p.number("mira", "lugar.giro"), -90, 1), "puxada a metade, para baixo, vai para cima com metade da força: " + num(weak.y));
        p.steps(600);
        const Vec2 tap = drag(2, 0);
        check(tap.x == 0 && p.number("bola", "conta.tacadas") == 2, "um toque não dá tacada: " + num(p.number("bola", "conta.tacadas")));
        p.g.editor().run("mover peca=\"bola\" em=[60, 88]"), p.steps(2);
        for (int i = 0; i <= 10; i++) frame({{1, 400 - float(i) * 12, 200}});
        frame({}, true), frame({}), p.steps(20);
        check(p.at("bola").x == 60 && p.number("bola", "conta.tacadas") == 2, "a janela que perde a vez no meio da mira não dá tacada: " + num(p.at("bola").x));
        p.clean("minigolfe com o dedo");
    }
}
// Cada pedaço de código do guia que começa com o nome de um arquivo, num comentário, vira esse arquivo. Roda-se o que ele mostra.
static void guide(const std::string& file) {
    std::filesystem::remove_all(root);
    std::ifstream in(file);
    std::string line, name, text, loose;
    bool open = false, lua = false;
    std::vector<std::string> made;
    while (std::getline(in, line)) {
        if (line.starts_with("```")) {
            if (open && !name.empty()) write(name, text), made.push_back(name);
            else if (open && lua) loose += text;            // sem nome de arquivo: são linhas de dentro de passo()
            if (!open) lua = line == "```lua";
            open = !open && line.size() > 3, name.clear(), text.clear();
            continue;
        }
        if (!open) continue;
        if (text.empty() && name.empty() && (line.starts_with("# ") || line.starts_with("-- ")) && (line.ends_with(".toml") || line.ends_with(".lua"))) { name = line.substr(line.find(' ') + 1); continue; }
        text += line + "\n";
    }
    check(made.size() >= 5, "o guia tem os arquivos de um jogo: " + all(made));
    picture("arte/azulejos.png", 64, 16), picture("arte/heroi.png", 12, 28), picture("arte/moeda.png", 10, 10), picture("arte/caixa.png", 14, 14);
    Played p;
    if (!p.good) return;
    p.g.hold("direita", 1);
    for (int i = 0; i < 400; i++) p.g.hold("pular", i > 60 && i % 60 == 30), p.steps(1);
    check(p.number("heroi", "conta.moedas") == 1, "no jogo do guia, a moeda se pega: " + num(p.number("heroi", "conta.moedas")));
    check(p.at("heroi").x > 250, "e o personagem atravessa a fase: " + num(p.at("heroi").x));
    p.clean("guia");

    write("scripts/heroi.lua", "local eu\nlocal olhando = 1\nfunction comeco(quem) eu = quem end\nfunction passo()\n  andar(eu, acao(\"direita\"))\n  if apertou(\"pular\") and no_chao(eu) then pular(eu) end\n" + loose + "end\n");
    Played q;
    q.g.editor().run("mover peca=\"heroi\" em=[480, 160]"), q.g.hold("direita", 1), q.steps(30), q.g.hold("pular", 1), q.g.hold("pular", 0), q.steps(12);
    const Vec2 wall = q.at("heroi");
    q.g.hold("pular", 1), q.g.hold("pular", 0), q.steps(6);
    check(wall.y < 155 && q.at("heroi").x < wall.x - 2 && q.at("heroi").y < wall.y - 8, "o pulo na parede do guia sobe para longe dela: " + num(wall.y) + " a " + num(q.at("heroi").y));
    q.g.hold("direita", 0), q.g.editor().run("mover peca=\"heroi\" em=[300, 160]"), q.steps(2), q.g.hold("agir", 1), q.g.hold("agir", 0), q.steps(12);
    check(near(q.at("heroi").x, 340, 4) && q.number("heroi", "personagem.pulos") == 2, "e o arranco anda o que ele diz: " + num(q.at("heroi").x));
    q.g.editor().run("criar nome=\"escada\" numero=\"escada\" em=[300, 100]"), q.g.editor().run("mudar peca=\"escada\" campo=\"corpo.medida\" valor=[16, 120]"), q.g.editor().run("mudar peca=\"escada\" campo=\"corpo.sensor\" valor=true"), q.g.editor().run("mudar peca=\"escada\" campo=\"corpo.tipo\" valor=\"parado\"");
    q.g.editor().run("mover peca=\"heroi\" em=[300, 160]"), q.g.hold("cima", 1), q.steps(60);
    check(near(q.at("heroi").y, 110, 3), "a escada do guia se sobe: " + num(q.at("heroi").y));
    q.clean("habilidades do guia");

    // O espinho do guia, com uma armadilha no mesmo lugar que apaga quem entra antes de ele ouvir.
    const auto zone = [](const char* id, int x, int wide) { return "[" + std::string(id) + "]\ncorpo.medida = [" + std::to_string(wide) + ", 20]\ncorpo.sensor = true\ncorpo.tipo = \"parado\"\nlugar.em = [" + std::to_string(x) + ", 0]\nscript.arquivo = \"scripts/" + id + ".lua\"\n\n"; };
    const auto box = [](const char* id, int x) { return "[" + std::string(id) + "]\ncorpo.medida = [8, 8]\ncorpo.tipo = \"solto\"\nlugar.em = [" + std::to_string(x) + ", 0]\n\n"; };
    write("scripts/armadilha.lua", "function entrou(quem) apagar(quem) end\n");
    write("cenas/fase.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\nfisica.gravidade = 0\n\n" + zone("armadilha", 0, 20) + box("fica", 100) + box("some", 0) + zone("espinho", 50, 200));
    Played r;
    r.steps(3);
    check(!r.g.scene().pieces.contains("some") && r.number("fica", "conta.vida") == 2, "o espinho do guia machuca quem ficou, e não para por quem saiu: " + num(r.number("fica", "conta.vida")));
    r.clean("espinho do guia");
}
static void measure() {
    using Clock = std::chrono::steady_clock;
    for (const int kind : {0, 1, 2}) {                      // o último: um script muda a cena a cada passo, e a ligação olha todas as peças de novo
        const bool empty = kind == 0;
        build();
        write("conta.lua", "local n = 0\nfunction passo() n = n + 1; mudar(\"cena\", \"conta.n\", n) end\n");
        std::string boxes;
        for (int i = 0; i < 1000; i++) boxes += "[c" + std::to_string(i) + "]\n" + (empty ? "" : "corpo.medida = [8, 8]\ncorpo.tipo = \"solto\"\n") + "lugar.em = [" + std::to_string(30 + i % 60 * 9) + ", " + std::to_string(150 - i / 60 * 10) + "]\n\n";
        scene(Map + boxes + "[heroi]\n" + Hero + "lugar.em = [60, -100]\n", kind == 2 ? "script.arquivo = \"conta.lua\"\n" : "");
        Played p;
        double sum = 0, worst = 0;
        for (int i = 0; i < 300; i++) {
            const auto a = Clock::now();
            p.steps(1);
            const double ms = std::chrono::duration<double, std::milli>(Clock::now() - a).count();
            sum += ms, worst = std::max(worst, ms);
        }
        printf("mil peças %s: passo de %.2f ms na média, %.2f ms no pior\n", empty ? "sem corpo" : kind == 1 ? "soltas" : "soltas, com um script que muda a cena", sum / 300, worst);
    }
}

int main(int argc, char** argv) {
    const std::string how = argc > 2 ? argv[1] : "";
    if (argc < 2) return 2;
    setenv("XDG_DATA_HOME", (std::filesystem::absolute(argv[argc - 1]).string() + "/pessoa").c_str(), 1);  // as opções de quem usa esta máquina não entram no teste
    root = std::filesystem::absolute(argv[argc - 1]).string();
    if (how == "--exemplos") parts = root, examples();
    else if (how == "--guia" && argc == 4) guide(argv[2]);
    else if (how == "--medir") measure();
    else if (argc != 2) return 2;
    else falls(), walks(), rides_and_pushes(), tells(), asks(), carries(), hears(), swaps(), breathes(), survives_chaos(), keeps_going(), nests(), climbs(), adjusts(), complains(), too_many_ramps(), refuses(), lets_go(), repeats();
    printf(errors ? "%d erro(s)\n" : "tudo certo\n", errors);
    return errors != 0;
}
