// SPDX-License-Identifier: MIT
// O jogo rodando, sem placa nem janela: o projeto, os scripts, a câmera, os quadros, as camadas e os módulos.
//   atelie_game_test PASTA          monta nela um mundo pequeno e confere
//   atelie_game_test --novo PASTA   confere o projeto que ferramentas/novo.py criou
//   atelie_game_test --guia PASTA   confere esse projeto com o script de exemplo de docs/projeto.md
//   atelie_game_test --medir PASTA  diz quanto custa um quadro de uma cena de mil peças
#include "atelie/game.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <numbers>

#include "atelie/image.h"
#include "atelie/sound.h"

using namespace atelie;
static int errors = 0;
static void check(bool right, const std::string& what) { if (!right) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(double a, double b, double slack = .01) { return std::fabs(a - b) <= slack; }
static std::string root;
static void write(const std::string& name, const std::string& text) {
    std::filesystem::create_directories(std::filesystem::path(root + "/" + name).parent_path());
    check(save_file(root + "/" + name, text.data(), text.size()), "gravar " + name);
}
static std::string all(const std::vector<std::string>& list) { std::string s; for (const auto& one : list) s += one + "\n"; return s; }
static double x_of(Game& g, const char* id = "heroi") { return double(g.scene().place(id).at.x); }
static std::vector<Sprite> shown(const Game& g, const std::string& file) {
    std::vector<Sprite> out;
    for (const Sprite& s : g.sprites.list) if (g.pictures[size_t(s.image)].file == file) out.push_back(s);
    return out;
}

static void projects() {
    Flaws f;
    const std::string good = "# meu\n[projeto]\nformato = 1\nnome = \"Ilha\"\ncena = \"cenas/a.cena.toml\"\npontos_por_metro = 16 # um azulejo\njanela = [640, 360]\nsom.volume = 0.5\n";
    const auto p = Project::read(good, f);
    check(p && p->name == "Ilha" && p->scene == "cenas/a.cena.toml" && p->points_per_metre == 16 && p->width == 640 && p->height == 360 && p->fields.size() == 1, "o projeto se lê inteiro, com o campo de um módulo");
    const auto refused = [&](const std::string& from, const std::string& to, const std::string& why) {
        std::string t = good;
        t.replace(t.find(from), from.size(), to);
        const bool no = !Project::read(t, f);
        std::string said;
        for (const Flaw& one : f) said += one.say() + "\n";
        check(no && said.find(why) != said.npos, "recusa " + to + " com \"" + why + "\": " + said);
    };
    refused("pontos_por_metro = 16", "pontos_por_metro = 0", "linha 6, projeto, pontos_por_metro: é um número de 1 a 10000");
    refused("pontos_por_metro = 16", "", "pontos_por_metro: falta");
    refused("cenas/a", "../a", "linha 5, projeto, cena");
    refused("[640, 360]", "[640]", "linha 7, projeto, janela");
    refused("nome", "nomi", "linha 4, projeto, nomi: o projeto tem");
    refused("formato = 1", "formato = 2", "mais novo");
    refused("[projeto]", "", "antes dos campos vem a linha [projeto]");
    refused("som.volume = 0.5", "nome = \"B\"", "o campo veio duas vezes");
    namespace fs = std::filesystem;
    const fs::path top = fs::path(root).parent_path() / "raiz", deep = top / "fases" / "um";
    fs::remove_all(top), fs::create_directories(deep);
    check(project_root(deep / "a.mapa.toml") == deep, "sem projeto.toml, a pasta do projeto é a do arquivo");
    save_file((top / "projeto.toml").string(), good.data(), good.size());
    check(project_root(deep / "a.mapa.toml") == top && project_root(top / "fases" / ".." / "a.cena.toml") == top, "e, com ele, é a primeira que o tem, subindo");
    check(project_root("").empty(), "e sem arquivo nenhum, não há pasta: o editor também abre só com fichas");
    fs::remove_all(top);
}

// Um mundo pequeno: um mapa de 40 × 12 azulejos de 16 pontos, com parede nas pontas.
static void build() {
    std::filesystem::remove_all(root);
    write("projeto.toml", "[projeto]\nformato = 1\nnome = \"Mundo\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\n");
    write("a.cena.toml", R"([cena]
formato = 1
tipo = "2d"
script.arquivo = "cena.lua"

[camera]
camera.altura = 100
camera.limite = "chao"
camera.segue = "heroi"

[chao]
mapa.arquivo = "chao.mapa.toml"

[grupo]
lugar.em = [100, 0]
lugar.escala = [-1, 2]

[heroi]
imagem.apoio = [0.5, 1]
lugar.em = [100, 176]
quadros.arquivo = "heroi.quadros.toml"
script.arquivo = "heroi.lua"

[longe]
camada.ordem = -2
camada.paralaxe = [0.5, 1]
imagem.arquivo = "folha.png"
imagem.camada = "longe"
imagem.repete = true

[placa]
pai = "grupo"
imagem.apoio = [0, 0]
imagem.arquivo = "folha.png"
imagem.pedaco = [0, 0, 8, 16]
lugar.em = [10, 20]

[vizinho]
cena.arquivo = "peca.cena.toml"
lugar.em = [300, 0]
)");
    write("b.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[so]\nlugar.em = [7, 8]\n");
    write("funda.cena.toml", "[cena]\nformato = 1\ntipo = \"3d\"\n");
    write("peca.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[dentro]\nscript.arquivo = \"dentro.lua\"\n");
    std::string rows;
    for (int y = 0; y < 12; y++) for (int part = 0; part < 3; part++) {
        std::string row;
        for (int x = part * 16; x < std::min(40, part * 16 + 16); x++) row += std::string(row.empty() ? "" : ", ") + (y == 11 || x == 0 || x == 39 ? "0" : "-1");
        while (row.ends_with("-1")) row.resize(row.size() > 2 ? row.size() - 4 : 0);
        if (!row.empty()) rows += "y" + std::to_string(y) + ".x" + std::to_string(part * 16) + " = [" + row + "]\n";
    }
    write("chao.mapa.toml", "[mapa]\nformato = 1\nfolha.arquivo = \"folha.png\"\nfolha.azulejo = [16, 16]\nfolha.colunas = 2\nfolha.beira = 0\nfolha.espaco = 0\n\n[terreno.pedra]\nregra = \"um\"\nprimeiro = 0\nsolido = true\n\n[camada.chao]\nordem = 0\n" + rows);
    write("heroi.quadros.toml", "[folha]\nformato = 1\nimagem = \"heroi.png\"\ngrade.quadro = [16, 16]\ngrade.colunas = 2\n\n[anda]\nquadros = [0, 1]\ntempo = 0.1\naviso.passo = [1]\n\n[para]\nquadros = [0]\ntempo = 1\n");
    const std::vector<uint8_t> gray(32 * 16 * 4, 128);
    const auto png = encode_png(gray.data(), 32, 16, 4);
    for (const char* name : {"folha.png", "heroi.png"}) write(name, std::string(png.begin(), png.end()));
    write("heroi.lua", R"(
local eu, passos, pulos = nil, 0, 0
function comeco(quem) eu = quem; mudar(eu, "quadros.toca", "para") end
function passo(segundos)
  local lado = acao("direita") - acao("esquerda")
  local em = ler(eu, "lugar.em")
  local x = em[1] + lado * pontos(4) * segundos
  if lado ~= 0 and not solido(x + 5 * lado, em[2] - 1) then mover(eu, {x, em[2]}) end
  mudar(eu, "quadros.toca", lado ~= 0 and "anda" or "para")
  if apertou("pular") then pulos = pulos + 1; mudar(eu, "conta.pulos", pulos) end
  if apertou("agir") then criar{nome = "Filho", numero = "filho"}; mudar("filho", "script.arquivo", "filho.lua") end
  if apertou("voltar") then abrir("b.cena.toml") end
end
function aviso(nome) passos = passos + 1; mudar(eu, "conta.passos", passos) end
)");
    write("filho.lua", "function comeco(quem) mudar(quem, \"vivo.sim\", true) end\n");
    write("dentro.lua", "function comeco(quem) mudar(quem, \"conta.quem\", quem) end\n");
    write("cena.lua", "function comeco(quem) mudar(quem, \"conta.sorte\", dobro(21)) end\n");
}
// Um módulo como o som ou a física: dá uma função aos scripts e anda junto.
struct Fake : Module {
    std::vector<std::string>* log;
    explicit Fake(std::vector<std::string>* l) : log(l) {}
    void offer(Game&, std::vector<ScriptFunction>& list) override {
        list.push_back({"dobro", "Dobra.", {{"numero", "o número", Rule::Number, 0, 100}}, "o dobro", [this](const Arguments& with) { log->push_back("dobro"); return ScriptReply{Value(*with.at("numero").as<double>() * 2), ""}; }});
    }
    void open(Game& g) override { log->push_back("abriu com " + std::to_string(g.grounds().size()) + " mapa"); }
    void step(Game& g, float) override { if (log->size() < 3) log->push_back("passo com " + std::to_string(int(x_of(g)))); }
    void paint(Game&, Brush& b, const GameView&) override { b.rect({}, 0, 0, 10, 10); }
};
static std::vector<std::string> seen;
static Game make() { std::vector<std::unique_ptr<Module>> list; list.push_back(std::make_unique<Fake>(&seen)); return Game(std::move(list)); }
static bool start(Game& g) { std::string why; const bool ok = g.open(root, why); check(ok && g.troubles.empty(), "o mundo abre sem defeito: " + why + all(g.troubles)); return ok; }

static void plays() {
    Game g = make();
    if (!start(g)) return;
    check(seen.size() == 2 && seen[0] == "abriu com 1 mapa" && seen[1] == "dobro" && g.editor().scene().self.number("conta.sorte") == 42, "o módulo abre antes dos scripts, e o script da cena usa a função dele: " + all(seen));
    check(g.scene().pieces.at("vizinho/dentro").text("conta.quem") == "vizinho/dentro", "o script de dentro de uma peça pronta roda, e sabe quem é");
    g.hold("direita", 1);
    for (int i = 0; i < 60; i++) g.step();
    check(near(x_of(g), 164, .05), "quatro metros por segundo são 64 pontos num segundo, e andou de 100 a " + std::to_string(x_of(g)));
    check(seen.size() == 3 && seen[2] == "passo com 101", "o passo do módulo vem depois do script: " + all(seen));
    check(g.editor().piece("heroi")->number("conta.passos") == 5, "em um segundo, o quadro marcado avisa o script cinco vezes: " + std::to_string(g.editor().piece("heroi")->number("conta.passos")));
    check(g.editor().undo().empty(), "jogando, nada se guarda para desfazer");
    for (int i = 0; i < 600; i++) g.step();
    check(x_of(g) > 612 && x_of(g) < 619.1, "para na parede, que começa em 624, e não " + std::to_string(x_of(g)));
    g.hold("direita", 0), g.hold("pular", 1), g.hold("pular", 0), g.step(), g.step();
    check(g.editor().piece("heroi")->number("conta.pulos") == 1, "a batida mais curta que um passo vale uma vez");
    g.hold("agir", 1), g.step(), g.step();
    check(g.editor().piece("filho") && g.editor().piece("filho")->yes("vivo.sim"), "a peça que nasce no jogo ganha o script dela");
    g.hold("voltar", 1), g.step();
    check(g.scene().pieces.size() == 1 && x_of(g, "so") == 7 && g.grounds().empty() && g.troubles.empty(), "abrir troca de cena no fim do passo: " + all(g.troubles));
    g.go("nada.cena.toml"), g.step(), g.go("funda.cena.toml"), g.step();
    check(x_of(g, "so") == 7 && g.troubles.size() == 2, "cena que não abre, ou 3D, deixa a de antes: " + all(g.troubles));
}
static void keeps_time() {                                  // o mesmo segundo, cortado de três jeitos
    for (const int rate : {30, 60, 144}) {
        Game g = make();
        if (!start(g)) return;
        g.hold("direita", 1);
        for (int i = 0; i < rate; i++) g.advance(1 / float(rate));
        check(near(x_of(g), 164, 1.1), "a " + std::to_string(rate) + " quadros por segundo, um segundo leva ao mesmo lugar: " + std::to_string(x_of(g)));
    }
}
static void shows() {
    Game g = make();
    if (!start(g)) return;
    const auto look = [&](double x, int w = 400, int h = 200) { g.editor().run("mover", {{"peca", "heroi"}, {"em", Value(Value::Numbers{x, 176})}}); g.show(w, h); return g.camera.at; };
    check(look(300).x == 300 && g.camera.zoom == 2 && g.camera.points_per_metre == 16, "a câmera segue o personagem, com a altura pedida e os pontos por metro do projeto");
    check(g.camera.at.y == 142, "embaixo, ela para na beira do mapa: 192 menos meia tela, e não " + std::to_string(g.camera.at.y));
    check(look(20).x == 100 && look(620).x == 540, "nas pontas, ela para na beira do mapa");
    check(look(300, 3000, 200).x == 320, "num mapa mais estreito que a tela, ela fica no meio dele");
    look(300);
    const auto hero = shown(g, "heroi.png"), far = shown(g, "folha.png");
    check(hero.size() == 1 && hero[0].at.x == 300 && hero[0].region == Region{0, 0, 16, 16} && hero[0].anchor.y == 1, "o personagem aparece com o quadro da animação");
    g.hold("direita", 1);
    for (int i = 0; i < 8; i++) g.step();
    g.show(400, 200);
    check(shown(g, "heroi.png")[0].region.x == 16, "andando, o quadro muda");
    const int layer = g.sprites.find_layer("longe");
    check(layer > 0 && g.sprites.layers[size_t(layer)].order == -2 && g.sprites.layers[size_t(layer)].parallax.x == .5f, "a camada é a da cena");
    float from = 1e9f, to = -1e9f;
    for (const Sprite& s : far) if (s.layer == layer) from = std::min(from, s.at.x - 16), to = std::max(to, s.at.x + 16);
    check(from <= 50 && to >= 250, "a que se repete cobre a tela inteira, também com paralaxe: de " + std::to_string(from) + " a " + std::to_string(to));
    for (const Sprite& s : far) if (s.region == Region{0, 0, 8, 16}) { check(s.at.x == 90 && s.at.y == 40 && s.size.x == 8 && s.size.y == 32 && s.flip_x && s.turn == 0 && s.anchor.x == 1, "a peça dentro de outra, espelhada e esticada, cai no lugar e sem giro"); return; }
    check(false, "a placa aparece");
}
static void complains() {
    write("heroi.lua", "function passo()\n  nada.x = 1\nend\n");
    Game g = make();
    if (!start(g)) return;
    g.step(), g.step();
    check(g.troubles.size() == 1 && g.troubles[0].starts_with("heroi.lua, linha 2: "), "o erro do script aparece uma vez, com a linha, e o jogo segue: " + all(g.troubles));
    write("a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[a]\nimagem.arqivo = \"x.png\"\nimagem.arquivo = \"falta.png\"\nimagem.apoio = [1]\nimagem.opacidade = 3\nvida.maxima = 3\nimagem.camada = \"ceu\"\n\n[b]\ncamera.segue = \"c\"\n");
    Game bad;
    std::string why;
    check(bad.open(root, why), "com defeito nas peças, a cena abre");
    bad.show(400, 200);
    const std::string said = all(bad.troubles);
    for (const char* part : {"a, imagem.arqivo: o jogo não conhece", "falta.png: não consegui abrir", "a, imagem.apoio: é uma lista de 2", "a, imagem.opacidade: 3 passa do limite", "não há a camada ceu", "camera.segue: não há peça c"}) check(said.find(part) != said.npos, std::string("diz \"") + part + "\": " + said);
    check(said.find("vida") == said.npos, "campo que o jogo inventou não é defeito");
    std::filesystem::remove(root + "/projeto.toml");
    Game none;
    check(!none.open(root, why = "") && why.find("projeto.toml: não consegui ler") == 0, "sem projeto.toml, diz o que falta: " + why);
}

// Outro mundo, só com esta cena, ao lado dos arquivos do primeiro.
static bool small(Game& g, const std::string& scene) {
    write("pequeno/projeto.toml", "[projeto]\nformato = 1\nnome = \"Pequeno\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\n");
    write("pequeno/a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n" + scene);
    std::filesystem::copy_file(root + "/folha.png", root + "/pequeno/folha.png", std::filesystem::copy_options::overwrite_existing);
    std::string why;
    const bool ok = g.open(root + "/pequeno", why);
    check(ok, "o mundo pequeno abre: " + why);
    return ok;
}
// O zoom que faz caber a altura e a largura: inteiro, ou qualquer um, para arte alisada.
static void fits() {
    const auto zoom = [](const std::string& more, int w, int h) {
        Game g;
        if (!small(g, "\n[camera]\ncamera.altura = 200\n" + more)) return 0.f;
        return g.show(w, h), g.camera.zoom;
    };
    const std::string wide = "camera.largura = 200\n", loose = "camera.livre = true\n";
    check(zoom("", 300, 700) == 3, "sem largura pedida, só a altura manda");
    check(zoom(wide, 700, 700) == 3 && zoom(wide, 500, 700) == 2, "com ela, na janela em pé é a largura");
    check(near(zoom(wide + loose, 300, 700), 1.5f, .001f) && near(zoom(wide + loose, 700, 100), .5f, .001f), "livre, o zoom é o exato, também menor que um");
}
// Uma peça apagada no meio do passo não recebe mais nada: nem o passo, nem o começo, nem o aviso da animação.
static void removes() {
    write("pequeno/apaga.lua", "function comeco() apagar(\"c\") end\nfunction passo() if ler(\"b\", \"lugar.em\") then apagar(\"b\") end end\n");
    write("pequeno/vive.lua", "local eu\nfunction comeco(quem) eu = quem; mudar(eu, \"conta.vez\", 1) end\nfunction passo() mudar(eu, \"conta.vez\", 2) end\n");
    write("pequeno/avisa.lua", "function aviso() if achar(\"Dois\") then apagar(\"dois\") end; if achar(\"Um\") then apagar(\"um\") end end\n");
    write("pequeno/heroi.quadros.toml", "[folha]\nformato = 1\nimagem = \"folha.png\"\ngrade.quadro = [16, 16]\ngrade.colunas = 2\n\n[anda]\nquadros = [0, 1]\ntempo = 0.01\naviso.passo = [0, 1]\n");
    Game g;
    if (!small(g, "\n[a]\nscript.arquivo = \"apaga.lua\"\n\n[b]\nlugar.em = [1, 1]\nscript.arquivo = \"vive.lua\"\n\n[c]\nscript.arquivo = \"vive.lua\"\n")) return;
    check(!g.editor().piece("c") && g.editor().piece("b")->number("conta.vez") == 1 && g.troubles.empty(), "apagada no começo de outra, a peça não começa: " + all(g.troubles));
    g.step();
    check(!g.editor().piece("b") && g.troubles.empty(), "apagada no passo de outra, a peça não dá o dela: " + all(g.troubles));
    Game cue;
    if (!small(cue, "\n[dois]\nnome = \"Dois\"\nquadros.arquivo = \"heroi.quadros.toml\"\nscript.arquivo = \"avisa.lua\"\n\n[um]\nnome = \"Um\"\nquadros.arquivo = \"heroi.quadros.toml\"\nscript.arquivo = \"avisa.lua\"\n")) return;
    for (int i = 0; i < 3; i++) cue.step();
    check(cue.scene().pieces.empty() && cue.troubles.empty(), "apagada no aviso de outra, a peça não recebe o dela: " + all(cue.troubles));
}
// As camadas que vêm do mapa: a profundidade delas, dois mapas com camadas de mesmo nome, e o mapa que dá a volta.
static void map_layers() {
    const auto map = [](const std::string& name, const std::string& top, const std::string& layers) { write("pequeno/" + name, "[mapa]\nformato = 1\nfolha.arquivo = \"folha.png\"\nfolha.azulejo = [16, 16]\nfolha.colunas = 2\nfolha.beira = 0\nfolha.espaco = 0\n" + top + "\n" + layers); };
    map("perto.mapa.toml", "", "[camada.chao]\nordem = 3\ny0.x0 = [0]\n\n[camada.serra]\nordem = -5\nparalaxe = [0.5, 0.25]\ny0.x0 = [0]\n\n[camada.vazia]\nordem = 2\nparalaxe = [0.5, 1]\n");
    map("fundo.mapa.toml", "", "[camada.chao]\nordem = -8\nparalaxe = [0.75, 1]\ny0.x0 = [1]\n\n[camada.serra]\nordem = -5\nparalaxe = [0.5, 0.25]\ny0.x0 = [1]\n");
    Game g;
    if (!small(g, "\n[a]\nmapa.arquivo = \"perto.mapa.toml\"\n\n[b]\nmapa.arquivo = \"fundo.mapa.toml\"\n")) return;
    for (int i = 0; i < 2; i++) {                           // o segundo quadro tem de dar o mesmo
        g.show(400, 200);
        const auto of = [&](float region, int order, Vec2 parallax) { return std::any_of(g.sprites.list.begin(), g.sprites.list.end(), [&](const Sprite& s) { const Layer& l = g.sprites.layers[size_t(s.layer)]; return s.region.x == region && l.order == order && l.parallax.x == parallax.x && l.parallax.y == parallax.y; }); };
        check(of(0, -5, {.5f, .25f}) && g.sprites.layers[size_t(g.sprites.find_layer("vazia"))].parallax.x == .5f, "o fundo do mapa tem a paralaxe dele no jogo, também na camada sem azulejo");
        check(of(0, 3, {1, 1}) && of(16, -8, {.75f, 1}) && g.sprites.layers[size_t(g.sprites.find_layer("chao"))].order == 3, "dois mapas com camada de mesmo nome: cada um na ordem e na paralaxe dele, e o nome é a do primeiro");
        check(g.sprites.layers.size() == 5, "a que é igual nos dois é uma só: " + std::to_string(g.sprites.layers.size()));
    }
    g.editor().run("criar", {{"nome", "Serra"}, {"numero", "serra"}}), g.editor().run("mudar", {{"peca", "serra"}, {"campo", "camada.ordem"}, {"valor", 9}}), g.show(400, 200);
    check(g.sprites.layers[size_t(g.sprites.find_layer("serra"))].order == 9, "a peça que vira a camada no meio do jogo passa a mandar nela");
    Game mine;
    if (!small(mine, "\n[a]\nmapa.arquivo = \"perto.mapa.toml\"\n\n[serra]\ncamada.ordem = 7\ncamada.paralaxe = [0.125, 1]\n")) return;
    mine.show(400, 200);
    const Layer& said = mine.sprites.layers[size_t(mine.sprites.find_layer("serra"))];
    check(said.order == 7 && said.parallax.x == .125f, "a que a cena também diz fica como ela diz");

    const std::string top = "area = [0, 0, 9, 9]\n", ground = "[camada.chao]\ny8.x0 = [0]\n", scene = "\n[camera]\ncamera.altura = 100\ncamera.limite = \"chao\"\ncamera.segue = \"alvo\"\n\n[chao]\nmapa.arquivo = \"volta.mapa.toml\"\n\n[alvo]\nlugar.em = [1000, 1000]\n";
    for (const bool turns : {false, true}) {
        map("volta.mapa.toml", top + (turns ? "volta = [\"x\"]\n" : ""), ground);
        Game far;
        if (!small(far, scene)) return;
        far.show(200, 200);
        check(far.camera.at.x == (turns ? 1000 : 110) && far.camera.at.y == 110, std::string("o limite da câmera é o tamanho do mapa") + (turns ? ", e não vale para os lados em que ele dá a volta: " : ": ") + std::to_string(far.camera.at.x) + ", " + std::to_string(far.camera.at.y));
        check(!turns || shown(far, "folha.png").size() == 1, "e ali o mapa se repete: " + std::to_string(shown(far, "folha.png").size()));
    }
}
// Nada do que o jogo abre sai da pasta do projeto, nem por um atalho, e nem quando é o script que pede.
static void stays_inside() {
    const std::string outside = "pequeno-fora/";
    for (const char* name : {"folha.png", "chao.mapa.toml", "b.cena.toml"}) { std::filesystem::create_directories(root + "/" + outside); std::filesystem::copy_file(root + "/" + name, root + "/" + outside + name, std::filesystem::copy_options::overwrite_existing); }
    write(outside + "fala.lua", "function comeco(quem) mudar(\"cena\", \"conta.fora\", 1) end\n");
    write(outside + "q.quadros.toml", "[folha]\nformato = 1\nimagem = \"folha.png\"\ngrade.quadro = [16, 16]\ngrade.colunas = 2\n\n[anda]\nquadros = [0]\ntempo = 1\n");
    write("pequeno/folha-fora.quadros.toml", "[folha]\nformato = 1\nimagem = \"../pequeno-fora/folha.png\"\ngrade.quadro = [16, 16]\ngrade.colunas = 2\n\n[anda]\nquadros = [0]\ntempo = 1\n");
    write("pequeno/pede.lua", "function passo()\n  mudar(\"a\", \"imagem.arquivo\", \"./../pequeno-fora/folha.png\")\n  mudar(\"b\", \"script.arquivo\", \"../pequeno-fora/fala.lua\")\n  abrir(\"../pequeno-fora/b.cena.toml\")\nend\n");
    std::error_code ignored;
    std::filesystem::remove(root + "/pequeno/atalho", ignored), std::filesystem::create_directory_symlink(root + "/" + outside, root + "/pequeno/atalho");
    std::filesystem::remove(root + "/pequeno/perto.png", ignored), std::filesystem::create_symlink("folha.png", root + "/pequeno/perto.png");
    Game g;
    const std::string far = root + "/" + outside;
    if (!small(g, "\n[a]\nimagem.arquivo = \"perto.png\"\n\n[b]\nscript.arquivo = \"atalho/fala.lua\"\n\n[c]\nmapa.arquivo = \"atalho/chao.mapa.toml\"\n\n[d]\nquadros.arquivo = \"atalho/q.quadros.toml\"\n\n[e]\nquadros.arquivo = \"folha-fora.quadros.toml\"\n\n[f]\nimagem.arquivo = \"" + far + "folha.png\"\n\n[g]\nscript.arquivo = \"pede.lua\"\n")) return;
    g.step(), g.show(400, 200), g.step(), g.show(400, 200);
    const std::string said = all(g.troubles);
    for (const std::string& name : {std::string("atalho/fala.lua"), std::string("atalho/chao.mapa.toml"), std::string("atalho/q.quadros.toml"), std::string("../pequeno-fora/folha.png"), far + "folha.png", std::string("./../pequeno-fora/folha.png"), std::string("../pequeno-fora/fala.lua"), std::string("../pequeno-fora/b.cena.toml")})
        check(said.find(name + ": fica fora da pasta do projeto") != said.npos, name + " é recusado: " + said);
    for (const Game::Picture& p : g.pictures) check((p.width > 0) == (p.file == "perto.png"), p.file + ": só a de dentro abre, também por um atalho");
    check(g.grounds().empty() && !g.editor().piece("cena")->find("conta.fora") && g.editor().piece("g"), "nem mapa, nem script, nem cena de fora");
}
// O mesmo jogo, duas vezes, cria as mesmas peças na mesma ordem.
static void counts() {
    write("pequeno/cria.lua", "function passo() for i = 1, 3 do local n = criar(\"Bala\"); mudar(n, \"script.arquivo\", \"nasce.lua\") end end\n");
    write("pequeno/nasce.lua", "function comeco(quem) local c = ler(\"cena\", \"conta.ordem\") or \"\"; if #c < 400 then mudar(\"cena\", \"conta.ordem\", c .. quem .. \" \") end end\n");
    std::string first;
    for (int turn = 0; turn < 2; turn++) {
        Game g;
        if (!small(g, "\n[bala-00002]\nnome = \"da cena\"\n\n[mae]\nscript.arquivo = \"cria.lua\"\n")) return;
        for (int i = 0; i < 3; i++) g.step();
        const std::string order = g.scene().self.text("conta.ordem");
        check(order.starts_with("bala-00001 bala-00003 bala-00004 bala-00005 ") && g.editor().piece("bala-00002")->name == "da cena" && g.troubles.empty(), "os números vão em sequência, sem repetir o da cena: " + order + all(g.troubles));
        check(!turn || order == first, "duas voltas criam na mesma ordem");
        first = order;
    }
}
// A máquina que travou não faz o jogo correr atrás do tempo, e peça demais com script não leva a memória toda.
static void has_ceilings() {
    write("pequeno/conta.lua", "local n = 0\nfunction passo() n = n + 1; mudar(\"cena\", \"conta.passos\", n) end\n");
    Game g;
    if (!small(g, "\n[a]\nscript.arquivo = \"conta.lua\"\n")) return;
    g.advance(20), g.advance(-3);
    check(g.scene().self.number("conta.passos") == 5, "vinte segundos parados dão cinco passos, e não " + std::to_string(g.scene().self.number("conta.passos")));
    g.advance(Game::Step);
    check(g.scene().self.number("conta.passos") == 6, "e o resto não fica devendo: " + std::to_string(g.scene().self.number("conta.passos")));
    std::string many;
    for (int i = 0; i < 1003; i++) many += "\n[p" + std::to_string(10000 + i) + "]\nscript.arquivo = \"marca.lua\"\n";
    write("pequeno/marca.lua", "function comeco(quem) mudar(quem, \"conta.viva\", true) end\n");
    Game full;
    if (!small(full, many)) return;
    full.step();
    size_t alive = 0;
    for (const auto& [id, p] : full.scene().pieces) alive += p.yes("conta.viva");
    check(alive == 1000 && full.troubles.size() == 1 && full.troubles[0].find("passou de 1000 peças com script") != full.troubles[0].npos, "mil scripts rodam, e o aviso vem uma vez: " + std::to_string(alive) + " " + all(full.troubles));
}
// Números que um arquivo pode trazer e que não cabem na conta.
static void survives_big_numbers() {
    Game g;
    if (!small(g, "\n[camera]\ncamera.altura = 200\n\n[ceu]\nimagem.arquivo = \"folha.png\"\nimagem.repete = true\nlugar.em = [1000000000, 0]\n\n[perto]\ncamada.ordem = 1e300\n\n[longe]\ncamada.ordem = -1e300\n\n[torto]\nimagem.arquivo = \"folha.png\"\nimagem.repete = true\nlugar.em = [1e300, 0]\n")) return;
    g.show(400, 200);
    const auto sky = shown(g, "folha.png");
    float from = 1e9f, to = -1e9f;
    for (const Sprite& s : sky) from = std::min(from, s.at.x - s.size.x / 2), to = std::max(to, s.at.x + s.size.x / 2);
    check(sky.size() < 40 && from <= -200 && to >= 200, "o fundo que nasceu a um bilhão de pontos cobre a tela, e só ela: " + std::to_string(sky.size()) + " de " + std::to_string(from) + " a " + std::to_string(to));
    const auto order = [&](const char* id) { return g.sprites.layers[size_t(g.sprites.find_layer(id))].order; };
    check(order("perto") == 1000000 && order("longe") == -1000000, "camada.ordem fora do intervalo fica na ponta dele: " + std::to_string(order("perto")) + " e " + std::to_string(order("longe")));
}
// A cena com as prontas abertas é montada uma vez a cada mudança, e está sempre em dia.
static void remembers() {
    Game g = make();
    if (!start(g)) return;
    for (int i = 0; i < 3; i++) g.step();                   // o que os scripts fazem no começo já passou
    g.editor().keep = 10;                                   // o jogo não guarda nada para desfazer: aqui, guarda
    g.editor().run("mover", {{"peca", "heroi"}, {"em", Value(Value::Numbers{200, 176})}}), g.show(400, 200);
    const auto drawn = [&] { g.show(400, 200); return shown(g, "heroi.png")[0].at.x; };
    check(drawn() == 200, "mudou a peça, o desenho muda no mesmo quadro");
    g.editor().undo();
    check(drawn() == 100, "desfez, o desenho volta");
    g.editor().redo();
    check(drawn() == 200, "refez, o desenho vai de novo");
    g.editor().run("apagar", {{"peca", "heroi"}}), g.step();
    const auto inner = [&] { return &g.scene().pieces.at("vizinho/dentro"); };
    const Piece* was = inner();
    g.step(), g.show(400, 200), g.show(400, 200);
    check(inner() == was, "sem mudança, a cena inteira não se monta de novo");
    g.editor().run("mover", {{"peca", "vizinho"}, {"em", Value(Value::Numbers{5, 6})}});
    check(x_of(g, "vizinho/dentro") == 5, "mudou uma peça, a cena inteira muda junto");
    g.editor().run("mudar", {{"peca", "vizinho/dentro"}, {"campo", "conta.nova"}, {"valor", 3}});
    check(inner()->number("conta.nova") == 3, "e também a de dentro");
    g.editor().undo();
    check(!inner()->find("conta.nova"), "e com o que se desfez");
    g.editor().run("mudar", {{"peca", "chao"}, {"campo", "lugar.em"}, {"valor", Value(Value::Numbers{32, 0})}}), g.step();
    check(g.grounds().size() == 1 && g.grounds()[0].at.x == 32, "o chão anda com a peça dele");
}
// Um módulo que troca de cena de dentro de uma função de script: o script acaba de rodar antes de a cena sair.
static void leaves_later() {
    struct Door : Module {
        void offer(Game& g, std::vector<ScriptFunction>& list) override { list.push_back({"porta", "Troca de cena.", {}, "", [&g](const Arguments&) { g.go("b.cena.toml"); return ScriptReply{}; }}); }
        void step(Game& g, float) override { if (!g.editor().piece("so")) g.send("heroi", "abre"); }
    };
    write("heroi.lua", "function passo() porta(); for i = 1, 100 do mudar(\"heroi\", \"conta.depois\", i) end; dizer(ler(\"heroi\", \"conta.depois\")) end\nfunction abre() porta(); dizer(\"abriu\") end\n");
    std::vector<std::unique_ptr<Module>> list;
    list.push_back(std::make_unique<Fake>(&seen)), list.push_back(std::make_unique<Door>());
    Game g(std::move(list));
    std::string said;
    g.says = [&](const std::string& line) { said += line + " "; };
    if (!start(g)) return;
    check(g.editor().piece("heroi").has_value(), "começa na primeira cena");
    g.step();
    check(said == "100 abriu " && g.editor().piece("so") && !g.editor().piece("heroi") && g.troubles.empty(), "o script termina, e só então a cena troca: " + said + all(g.troubles));
}
// O que o sorteio e o relógio pedem: andar antes dos scripts, a semente da partida, os limites dos scripts e o erro com o nome da função uma vez só.
static void serves_match() {
    struct Clock : Module {
        int ticks = 0;
        uint64_t seed = 0;
        void offer(Game&, std::vector<ScriptFunction>& list) override {
            list.push_back({"relogio", "Diz o passo.", {}, "o passo", [this](const Arguments&) { return ScriptReply{Value(ticks), ""}; }});
            list.push_back({"sortear", "Não deixa.", {}, "", [](const Arguments&) { return ScriptReply{std::nullopt, "sortear: acabou"}; }});
            list.push_back({"jogar", "Não deixa.", {}, "", [](const Arguments&) { return ScriptReply{std::nullopt, "acabou"}; }});
        }
        void open(Game& g) override { seed = g.seed; }
        void input(Game&, GameFrame& f) override { f.held |= f.mouse.has_value(); }
        void before(Game&, float) override { ticks++; }
    };
    write("heroi.lua", "function passo() dizer(relogio()); if relogio() == 2 then sortear() end end\n");
    write("cena.lua", "function passo() if relogio() == 2 then jogar() end end\n");
    write("dentro.lua", "function passo() for i = 1, 20000 do end end\n");
    auto made = std::make_unique<Clock>();
    Clock& clock = *made;
    std::vector<std::unique_ptr<Module>> list;
    list.push_back(std::move(made));
    Game g(std::move(list)), other;
    check(g.seed != other.seed, "cada jogo que abre tem outra semente");
    std::string said;
    g.seed = 77, g.limits.steps = 10000, g.says = [&](const std::string& line) { said += line + " "; };
    if (!start(g)) return;
    check(clock.seed == 77, "a semente posta antes de abrir chega ao módulo");
    Actions none;
    GameFrame runs{none, {}, Game::Step}, waits{none, {}, Game::Step, Vec2{}};
    g.update(runs), g.update(waits), g.update(waits), g.update(runs);
    check(said == "1 2 " && clock.ticks == 2, "o relógio anda antes dos scripts, e para com o jogo à espera: " + said);
    const std::string wrong = all(g.troubles);
    check(wrong.find(": sortear: acabou") != wrong.npos && wrong.find("sortear: sortear") == wrong.npos && wrong.find(": jogar: acabou") != wrong.npos, "o erro diz o nome da função uma vez: " + wrong);
    check(wrong.find("dentro.lua") != wrong.npos && g.troubles.size() == 3, "o limite do jogo vale para o script: " + wrong);
    for (const char* name : {"cena.lua", "dentro.lua"}) write(name, "-- nada\n");  // os testes que vêm depois não têm este módulo
}
// O jogo com a entrada de verdade, sem janela: as teclas e os dedos de cada quadro passam pelos módulos.
struct Hands {
    Game& g;
    Actions actions;
    std::vector<InputEnum> keys;
    std::vector<Finger> fingers;
    explicit Hands(Game& game) : g(game) { g.bind(actions); }
    GameFrame frame() {
        Moment m;
        m.seconds = Game::Step, m.width = 400, m.height = 200, m.held = keys, m.fingers = fingers, actions.read(m);
        GameFrame f{actions, {400, 200, {}}, Game::Step};
        g.update(f);
        return f;
    }
    void tap(float x, float y) { fingers = {{1, x, y}}, frame(), fingers.clear(), frame(), frame(); }
};
static void shares_input() {
    struct Button : Module {                                // um botão na tela, como os do placar: só o dedo dele é dele
        int* hits;
        explicit Button(int* h) : hits(h) {}
        void input(Game&, GameFrame& f) override { f.actions.bind(Game::FirstFree, {Source::touch({0, 0, 100, 50})}), *hits += f.actions.pressed(Game::FirstFree); }
    };
    struct Above : Module {                                 // uma tela por cima da pausa
        bool on = false;
        void input(Game&, GameFrame& f) override { f.taken |= on, f.held |= on; }
    };
    struct Pause : Module {                                 // uma tela que prende: Esc abre, espaço fecha
        std::vector<std::string>* log;
        bool on = false;
        explicit Pause(std::vector<std::string>* l) : log(l) {}
        void input(Game&, GameFrame& f) override {
            f.actions.bind(Game::FirstFree + 1, {K_ESCAPE}), f.actions.bind(Game::FirstFree + 2, {K_SPACE});
            const bool was = on;
            if (f.actions.pressed(Game::FirstFree + 1)) on = true;
            else if (on && f.actions.pressed(Game::FirstFree + 2)) on = false;
            f.taken |= was || on, f.held |= on;  // `|=`: uma tela acima pode já ter ficado com ela
            log->push_back(on ? "espera" : "anda");
        }
        void step(Game&, float) override { log->push_back("passo"); }
    };
    write("heroi.lua", "local n = 0\nfunction passo() if apertou(\"pular\") then n = n + 1; mudar(\"heroi\", \"conta.pulos\", n) end; if acao(\"direita\") > 0 then mover(\"heroi\", {ler(\"heroi\", \"lugar.em\")[1] + 1, 176}) end end\n");
    int hits = 0;
    std::vector<std::string> log;
    std::vector<std::unique_ptr<Module>> list;
    auto made = std::make_unique<Above>();
    Above& above = *made;
    list.push_back(std::make_unique<Fake>(&seen)), list.push_back(std::make_unique<Pause>(&log)), list.push_back(std::make_unique<Button>(&hits)), list.push_back(std::move(made));
    Game g(std::move(list));
    if (!start(g)) return;
    Hands h(g);
    const auto jumps = [&] { return g.editor().piece("heroi")->number("conta.pulos"); };
    h.frame(), h.tap(50, 20);
    check(hits == 1 && jumps() == 0, "o toque no botão é do módulo, e o personagem não pula");
    h.tap(300, 100);
    check(hits == 1 && jumps() == 1, "fora dele, o toque é do jogo: " + std::to_string(jumps()));
    h.keys = {K_D}, h.frame(), h.frame();
    check(x_of(g) == 102, "a tecla anda");
    h.keys = {K_D, K_ESCAPE}, log.clear();
    const GameFrame opens = h.frame();
    h.keys = {K_D}, h.frame(), h.frame();
    check(opens.taken && opens.held && x_of(g) == 102 && std::find(log.begin(), log.end(), "passo") == log.end() && log.size() == 3, "com a pausa, nada anda, e o módulo continua a receber a entrada; quem tem a janela sabe que Esc não é para fechar");
    h.keys = {K_SPACE};
    const GameFrame shuts = h.frame();
    h.frame(), h.frame();
    check(shuts.taken && !shuts.held && jumps() == 1 && log.back() == "passo", "o espaço que fechou a pausa não faz pular, mesmo seguro");
    h.keys = {}, h.frame(), h.keys = {K_SPACE};
    const GameFrame after = h.frame();
    check(!after.taken && jumps() == 2, "solto e apertado de novo, pula");
    above.on = true, h.keys = {}, h.frame(), log.clear(), h.keys = {K_SPACE};
    const GameFrame covered = h.frame();
    check(covered.taken && covered.held && jumps() == 2 && log == std::vector<std::string>{"anda"}, "a pausa fechada não solta o que a tela de cima prendeu: " + all(log));
    check(g.troubles.empty(), all(g.troubles));
}
// Esc e Start: a pausa de quem tem uma, e o fim de quem não tem. Uma tela que ficou com a entrada fica também com eles.
static void pauses() {
    struct Above : Module {
        bool on = false;
        void input(Game&, GameFrame& f) override { f.taken |= on; }
    };
    for (const InputEnum key : {K_ESCAPE, GPAD_START}) for (const bool has : {true, false}) {
        write("pequeno/fala.lua", has ? "function pausa() dizer(\"pausa\") end\n" : "local pausa = 1\nfunction passo() end\n");
        auto made = std::make_unique<Above>();
        Above& above = *made;
        std::vector<std::unique_ptr<Module>> list;
        list.push_back(std::move(made));
        Game g(std::move(list));
        int said = 0;
        g.says = [&](const std::string&) { said++; };
        if (!small(g, "\n[a]\nscript.arquivo = \"fala.lua\"\n")) return;
        Hands h(g);
        const std::string who = std::string(key == K_ESCAPE ? "Esc" : "Start") + (has ? ", com pausa" : ", sem pausa");
        above.on = true, h.frame(), h.keys = {key}, h.frame(), h.keys = {}, h.frame();
        check(!said && !g.over, who + ": a tela que ficou com a entrada fica com ele");
        above.on = false, h.frame(), h.keys = {key}, h.frame(), h.frame(), h.keys = {}, h.frame();
        check(said == int(has) && g.over == !has, who + ": avisa uma vez quem atende, ou fecha: " + std::to_string(said));
        check(g.troubles.empty(), all(g.troubles));
    }
}
// As ações do projeto: cada uma com as suas teclas, ao lado das sete.
static void own_actions() {
    const std::string project = "[projeto]\nformato = 1\nnome = \"Dois\"\ncena = \"dois.cena.toml\"\npontos_por_metro = 16\n", kept = root;
    root += "/acoes";
    write("dois.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\nscript.arquivo = \"dois.lua\"\n\n[conta]\nlugar.em = [0, 0]\n");
    write("dois.lua", "local batidas = 0\nfunction passo()\n  if apertou('sobe_um') then batidas = batidas + 1 end\n  mover('conta', {acao('sobe_um') * 10 + acao('sobe_dois') * 100 + acao('cima') * 1000, batidas})\nend\n");
    write("projeto.toml", project + "acoes.sobe_um = [\"K_W\"]\nacoes.sobe_dois = [\"K_UPARROW\", \"GPAD_LY+\"]\n");
    Game g;
    std::string why;
    check(g.open(root, why) && g.troubles.empty(), "as ações do projeto abrem: " + why + all(g.troubles));
    Actions actions;
    g.bind(actions);
    const auto after = [&](std::vector<InputEnum> keys, std::vector<Moment::Stick> sticks, bool taken = false) {
        Moment m;
        m.seconds = Game::Step, m.width = 640, m.height = 360, m.held = std::move(keys), m.sticks = std::move(sticks);
        actions.read(m);
        GameFrame f{actions, {640, 360}, Game::Step};
        f.taken = taken, g.update(f);
        return g.scene().place("conta").at;
    };
    check(after({K_W}, {}).x == 1010, "a tecla de um lado vale só para ele, e para a ação de sempre");
    check(after({K_W, K_UPARROW}, {}).x == 1110, "as duas ao mesmo tempo, cada uma na sua");
    check(near(after({}, {{GPAD_LY, .5f}}).x, 550) && near(after({}, {{GPAD_LY, -.5f}}).x, 0), "a alavanca pela metade vale metade, e só para o lado do sinal");
    check(after({K_W}, {}).y == 2 && after({K_W}, {}).y == 2, "a batida conta uma vez");
    check(after({K_W}, {}, true).x == 0 && after({K_W}, {}).x == 0, "a tecla que foi de uma tela só vale depois de solta");

    write("projeto.toml", project + "acoes.cima = [\"K_I\"]\nacoes.nada = []\nacoes.errada = [\"K_J\", \"K_NADA\", \"GPAD_LY\", \"K_W+\", \"K_ESCAPE\"]\n");
    check(g.open(root, why), "ação com defeito não impede o jogo: " + why);
    const std::string said = all(g.troubles);
    for (const char* part : {"acoes.cima: esta ação já existe", "acoes.nada: é a lista", "\"K_NADA\" não serve", "\"GPAD_LY\" não serve", "\"K_W+\" não serve", "\"K_ESCAPE\" não serve", "não há a ação sobe_um"})
        check((g.step(), all(g.troubles)).find(part) != std::string::npos, std::string("avisa \"") + part + "\": " + said);
    check(said.find("K_J") == said.npos, "a tecla boa da mesma lista fica");
    root = kept;
}
// Um módulo que avisa um script ou todos, e percebe a peça que sumiu; e o toque numa imagem, que chega à peça da frente.
static void talks() {
    struct Bell : Module {
        std::string gone;
        void step(Game& g, float) override {
            if (gone.empty() && !g.scene().pieces.contains("b")) gone = "b sumiu", g.send("b", "sino", {"ninguém"}), g.send("a", "sino", {"só a"}), g.tell("sino", {"todos"});
        }
    };
    write("pequeno/fala.lua", "local eu\nfunction comeco(quem) eu = quem end\nfunction sino(v) dizer(eu .. \": \" .. v) end\nfunction toque(x, y) dizer(eu .. \" em \" .. math.floor(x) .. \" \" .. math.floor(y)) end\n");
    write("pequeno/tira.lua", "function passo() if achar(\"Alvo\") then apagar(\"b\") end end\n");
    auto made = std::make_unique<Bell>();
    std::vector<std::unique_ptr<Module>> list;
    list.push_back(std::move(made));
    Game g(std::move(list));
    std::string said;
    g.says = [&](const std::string& line) { said += line + "; "; };
    const auto image = [](const std::string& more) { return "imagem.arquivo = \"folha.png\"\nscript.arquivo = \"fala.lua\"\n" + more; };
    if (!small(g, "\n[a]\n" + image("lugar.em = [0, 0]\nimagem.ordem = 1\n") + "\n[b]\nnome = \"Alvo\"\n" + image("") + "\n[camera]\ncamera.altura = 200\n\n[frente]\nimagem.arquivo = \"folha.png\"\nimagem.ordem = 9\n\n[perto]\ncamada.ordem = 2\ncamada.paralaxe = [0, 0]\n\n[tira]\nscript.arquivo = \"tira.lua\"\n\n[virada]\n" + image("imagem.camada = \"perto\"\nlugar.em = [100, 0]\nlugar.giro = 90\n"))) return;
    g.step();
    check(said == "a: só a; a: todos; virada: todos; " && g.troubles.empty(), "o aviso vai à peça do número ou a todas, e a apagada não recebe: " + said + all(g.troubles));
    Hands h(g);
    const auto tapped = [&](float x, float y) { said.clear(), g.show(400, 200), h.tap(x, y); return said; };  // a câmera olha para 0 0, no meio de uma tela de 400 por 200
    check(tapped(205, 103) == "a em 5 3; ", "o toque chega à peça da imagem, com o lugar na cena: " + said);
    check(tapped(217, 103).empty() && tapped(205, 110).empty(), "fora da imagem, não chega a ninguém: " + said);
    check(tapped(303, 114) == "virada em 103 14; " && tapped(314, 103).empty(), "na girada, vale o retângulo girado: " + said);
    g.editor().run("mudar", {{"peca", "virada"}, {"campo", "lugar.em"}, {"valor", Value(Value::Numbers{0, 0})}});
    check(tapped(205, 103) == "virada em 5 3; ", "uma por cima da outra, é a da frente: " + said);
}
// A janela muda de tamanho: todos os scripts ouvem, uma vez, também com uma tela que prende.
static void turns() {
    struct Wall : Module { bool on = false; bool holds() const override { return on; } };
    write("pequeno/vira.lua", "function virou(w, h) assert(janela()[1] == w and janela()[2] == h) dizer(w .. ' por ' .. h) end\nfunction passo() dizer('passo') assert(janela()[1] > 0) end\n");
    auto made = std::make_unique<Wall>();
    Wall& wall = *made;
    std::vector<std::unique_ptr<Module>> list;
    list.push_back(std::move(made));
    Game g(std::move(list));
    std::string said;
    g.says = [&](const std::string& line) { said += line + "; "; };
    if (!small(g, "script.arquivo = \"vira.lua\"\n")) return;
    Actions actions;
    g.bind(actions);
    const auto frame = [&](int w, int h) {
        Moment m;
        m.seconds = Game::Step, m.width = w, m.height = h, actions.read(m);
        GameFrame f{actions, {w, h, {}}, Game::Step, {}};
        return said.clear(), g.update(f), said;
    };
    const auto is = [&](const std::string& got, const std::string& right, const char* what) { check(got == right, std::string(what) + ": " + got); };
    is(frame(400, 200), "passo; ", "o primeiro tamanho não é mudança");
    is(frame(200, 400), "200 por 400; passo; ", "virou, e antes do passo");
    is(frame(200, 400), "passo; ", "só uma vez");
    wall.on = true;
    is(frame(400, 200), "400 por 200; ", "com uma tela que prende não há passo, e mesmo assim virou");
    is(frame(0, 0), "", "minimizada, não");
    wall.on = false;
    is(frame(0, 0), "passo; ", "e, minimizada, `janela` diz o tamanho de antes");
    wall.on = true;
    is(frame(400, 200), "", "e de volta ao mesmo tamanho, também não");
    is(frame(401, 200), "401 por 200; ", "um ponto só já é mudança");
}
// O dedo e o mouse em qualquer lugar da cena, por número.
static void points() {
    struct Corner : Module {                                // um botão na tela, e uma tela por cima
        bool on = false;
        void input(Game&, GameFrame& f) override { f.actions.bind(Game::FirstFree, {Source::touch({0, 0, 50, 50})}), f.taken |= on; }
    };
    write("pequeno/dedos.lua", "local function diz(v) return v and math.floor(v[1] + .5) .. \",\" .. math.floor(v[2] + .5) or \"-\" end\nfunction passo() assert(janela()[1] == 400 and janela()[2] == 200, \"a janela\") dizer(diz(dedo()) .. \" \" .. diz(dedo(2)) .. \" \" .. diz(dedo(3)) .. \" \" .. diz(cursor())); for n = 1, 10 do if soltou(n) then dizer(\"solta \" .. n) end end end\n");
    auto made = std::make_unique<Corner>();
    Corner& corner = *made;
    std::vector<std::unique_ptr<Module>> list;
    list.push_back(std::move(made));
    Game g(std::move(list));
    std::string said;
    g.says = [&](const std::string& line) { said += line + "; "; };
    if (!small(g, "script.arquivo = \"dedos.lua\"\n\n[camera]\ncamera.altura = 100\nlugar.em = [1000, 500]\n")) return;
    g.show(400, 200);                                       // dois pontos da tela valem um da cena, e o meio é 1000 500
    Actions actions;
    g.bind(actions);
    std::optional<Vec2> mouse;
    bool lost = false;
    const auto frame = [&](std::vector<Finger> fingers, float seconds = Game::Step) {
        Moment m;
        m.seconds = seconds, m.width = 400, m.height = 200, m.fingers = std::move(fingers), m.cursor = mouse, m.lost = lost;
        std::vector<Moment> again;                          // pelo texto da gravação, como quem a repete
        std::string why;
        check(read_moments(MomentsHeader + write_moment(m, {}), again, why) && again.size() == 1, "a gravação volta: " + why), actions.read(again[0]);
        GameFrame f{actions, {400, 200, {}}, seconds, actions.cursor};
        said.clear(), g.update(f);
        return said;
    };
    const auto is = [&](const std::string& got, const std::string& right, const char* what) { check(got == right, std::string(what) + ": " + got); };
    is(frame({}), "- - - -; ", "sem dedo nem mouse, nada");
    is(frame({{7, 200, 100}}), "1000,500 - - 1000,500; ", "um dedo, no meio");
    is(frame({{7, 220, 100}, {9, 300, 160}}), "1010,500 1050,530 - 1010,500; ", "dois, cada um no número dele");
    is(frame({{9, 300, 120}}), "- 1050,510 - -; solta 1; ", "o primeiro solta, e o segundo continua o segundo");
    is(frame({{9, 300, 120}, {4, 100, 100}}), "950,500 1050,510 - 950,500; ", "quem encosta depois fica com o número livre");
    g.editor().run("mover peca=\"camera\" em=[1100, 500]"), g.show(400, 200);
    is(frame({{9, 300, 120}, {4, 100, 100}}), "1050,500 1150,510 - 1050,500; ", "a câmera anda, e o dedo parado está em outro lugar da cena");
    frame({});
    is(frame({{1, 20, 20}, {2, 200, 100}}), "1100,500 - - 1100,500; ", "o dedo num botão da tela não é do jogo");
    frame({});
    std::string brief = frame({{3, 200, 100}}, .001f);
    brief += frame({}, .001f), brief += frame({});
    is(brief, "1100,500 - - 1100,500; ", "o toque mais curto que um passo vale um passo");
    is(frame({}), "- - - -; solta 1; ", "e solta no outro");
    is(frame({}), "- - - -; ", "uma vez só");
    mouse = Vec2{240, 100};
    is(frame({}), "- - - 1120,500; ", "o mouse solto tem lugar, e não é dedo");
    frame({{-1, 260, 100}}), mouse = Vec2{280, 100};
    is(frame({}), "- - - 1140,500; solta 1; ", "solto o botão, o cursor é o de agora, e não o de onde soltou");
    frame({{-1, 260, 100}}), lost = true;
    is(frame({{-1, 260, 100}}), "- - - -; ", "com outra janela na frente, não há mouse, e o dedo some sem soltar");
    lost = false, mouse = Vec2{240, 100};
    corner.on = true;
    corner.on = false, frame({}), frame({{-1, 240, 100}}), corner.on = true;
    is(frame({{-1, 240, 100}}), "- - - -; ", "a tela por cima fica com o dedo e com o mouse");
    is(frame({}), "- - - -; ", "e soltar com ela aberta não é com o jogo");
    frame({{-1, 240, 100}});
    corner.on = false;
    is(frame({{-1, 240, 100}}), "- - - 1120,500; ", "fechada, o dedo que a fechou não vale até soltar");
    frame({});
    is(frame({{-1, 240, 100}}), "1120,500 - - 1120,500; ", "e apertado de novo, vale");
    check(g.troubles.empty(), all(g.troubles));
}
// Dois scripts que se trocam um pelo outro no começo, com um aviso à espera: o passo termina, com aviso, e o que se acerta em poucas trocas ouve.
static void swaps_forever() {
    struct Bell : Module { void step(Game& g, float) override { g.send("a", "sino"), g.send("b", "sino"); } };
    std::vector<std::unique_ptr<Module>> list;
    list.push_back(std::make_unique<Bell>());
    const auto swap = [](const char* to) { return "mudar(\"a\", \"script.arquivo\", \"" + std::string(to) + "\")\n"; };
    write("pequeno/um.lua", "function comeco() " + swap("dois.lua") + " end\nfunction sino() dizer(\"um\") end\n"), write("pequeno/dois.lua", swap("um.lua") + "function sino() dizer(\"dois\") end\n");  // o segundo, já ao ser lido
    write("pequeno/vai.lua", "function comeco() dizer(\"vai\"); mudar(\"b\", \"script.arquivo\", \"fica.lua\") end\n"), write("pequeno/fica.lua", "function comeco() dizer(\"fica\") end\nfunction sino() dizer(\"ouviu\") end\n");
    Game g(std::move(list));
    std::string said;
    g.says = [&](const std::string& line) { said += line + "; "; };
    if (!small(g, "\n[a]\nscript.arquivo = \"um.lua\"\n\n[b]\nscript.arquivo = \"fica.lua\"\n")) return;
    said.clear(), g.editor().run("mudar peca=\"b\" campo=\"script.arquivo\" valor=\"vai.lua\""), g.step();
    check(said == "vai; fica; ouviu; ", "a que se acerta numa troca ouve, e cada começo vem uma vez: " + said);
    write("pequeno/le.lua", "dizer(\"le\")\nmudar(\"b\", \"script.arquivo\", \"fica.lua\")\n");
    said.clear(), g.editor().run("mudar peca=\"b\" campo=\"script.arquivo\" valor=\"le.lua\""), g.step();
    check(said == "le; fica; ouviu; ", "trocado já ao ser lido, também: " + said);
    g.step(), g.step();
    check(g.troubles.size() == 1 && g.troubles[0].find("a: trocou de script mais de") != std::string::npos, "a que não se acerta avisa, e o jogo segue: " + all(g.troubles));
}
// Scripts que se avisam: o aviso espera quem está rodando voltar, chega na ordem, e quem cai ou não para não derruba o resto.
static void waits_turn() {
    struct Post : Module {
        int pings = 0;
        void offer(Game& g, std::vector<ScriptFunction>& list) override {
            list.push_back({"avisar", "Avisa uma peça.", {{"peca", "a peça", Rule::Text, 0, 100}, {"evento", "o evento", Rule::Text, 0, 100}}, "", [&g, this](const Arguments& a) { pings++, g.send(*a.at("peca").as<std::string>(), *a.at("evento").as<std::string>()); return ScriptReply{}; }});
            list.push_back({"todos", "Avisa todas.", {{"evento", "o evento", Rule::Text, 0, 100}}, "", [&g](const Arguments& a) { g.tell(*a.at("evento").as<std::string>()); return ScriptReply{}; }});
            list.push_back({"teimar", "Anda, abre e fecha o jogo de dentro de um script.", {}, "", [&g](const Arguments&) {
                Actions none;
                GameFrame f{none, {}, Game::Step};
                std::string why;
                g.step(), g.advance(1), g.update(f), g.show(400, 200), g.close();
                return ScriptReply{Value(g.open(root, why)), ""};
            }});
        }
    };
    const auto world = [](Game& g, std::string& said, const std::string& scene) { g.says = [&said](const std::string& line) { said += line + "; "; }; return small(g, scene); };
    const auto one = [](Post*& post) { auto made = std::make_unique<Post>(); post = made.get(); std::vector<std::unique_ptr<Module>> list; list.push_back(std::move(made)); return list; };
    const auto piece = [](const std::string& id) { return "\n[" + id + "]\nscript.arquivo = \"" + id + ".lua\"\n"; };
    Post* post = nullptr;
    std::string said;

    write("pequeno/a.lua", "todos(\"ouve\")\nfunction comeco() dizer(\"a começa\") end\nfunction passo() dizer(\"a1\"); todos(\"ouve\"); avisar(\"c\", \"fim\"); dizer(\"a2\") end\nfunction ouve() dizer(\"a ouve\") end\n");
    write("pequeno/b.lua", "function passo() todos(\"nada\"); dizer(\"b\") end\nfunction ouve() error(\"b caiu\") end\n");
    write("pequeno/c.lua", "function ouve() dizer(\"c ouve\"); avisar(\"a\", \"ouve\") end\nfunction fim() dizer(\"c fim\") end\n");
    write("pequeno/d.lua", "function passo() todos(\"cai\"); dizer(\"d segue\") end\nfunction cai() error(\"d caiu\") end\n");
    {
        Game g(one(post));
        if (!world(g, said, piece("a") + piece("b") + piece("c") + piece("d"))) return;
        check(said == "a começa; a ouve; " && g.troubles.empty(), "o aviso pedido ao ler o script espera o começo dele: " + said + all(g.troubles));
        said.clear(), g.step();
        check(said == "a1; a2; a ouve; c ouve; c fim; a ouve; d segue; ", "o aviso chega depois que o script volta, na ordem dos pedidos: " + said);
        check(g.troubles.size() == 2 && g.troubles[0].find("b caiu") != std::string::npos && g.troubles[1].find("d caiu") != std::string::npos, "quem erra ao ouvir para, e só ele, mesmo que seja quem avisou: " + all(g.troubles));
        said.clear(), g.step();
        check(said == "a1; a2; a ouve; c ouve; c fim; a ouve; " && g.troubles.size() == 2, "e o jogo segue: " + said + all(g.troubles));
    }
    write("pequeno/ida.lua", "function passo() avisar(\"volta\", \"vem\") end\nfunction vai() avisar(\"volta\", \"vem\") end\n");
    write("pequeno/volta.lua", "local n = 0\nfunction vem() n = n + 1; avisar(\"ida\", \"vai\") end\nfunction passo() dizer(n > 0 and \"anda\" or \"nada\") end\n");
    {
        Game g(one(post));
        if (!world(g, said, piece("ida") + piece("volta"))) return;
        said.clear(), g.step();
        check(said == "anda; " && post->pings == int(Game::MostNotices) + 1 && g.troubles.size() == 1 && g.troubles[0].find("avisos entre scripts num passo só") != std::string::npos, "duas que se avisam sem parar chegam ao teto, com aviso: " + std::to_string(post->pings) + " " + said + all(g.troubles));
        post->pings = 0, g.step();
        check(said == "anda; anda; " && post->pings == int(Game::MostNotices) + 1 && g.troubles.size() == 1, "o teto é de cada passo: " + std::to_string(post->pings) + " " + said);
    }
    write("pequeno/volta.lua", "function vem() avisar(\"ida\", \"vai\") end\nfunction passo() abrir(\"outra.cena.toml\") end\n");
    write("pequeno/nova.lua", "function comeco() avisar(\"nova\", \"ouve\") end\nfunction ouve() dizer(\"ouviu\") end\n");
    write("pequeno/outra.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n" + piece("nova"));
    {
        Game g(one(post));
        if (!world(g, said, piece("ida") + piece("volta"))) return;
        said.clear(), g.step();
        check(said == "ouviu; " && g.troubles.size() == 1, "a cena que abre não herda o teto gasto pela que saiu: " + said + all(g.troubles));
    }
    write("pequeno/teima.lua", "function passo() dizer(teimar() and \"abriu\" or \"não abriu\") end\n");
    {
        Game g(one(post));
        said.clear();
        if (!world(g, said, piece("teima"))) return;
        g.step(), g.step();
        check(said == "não abriu; não abriu; " && g.troubles.size() == 4 && g.editor().piece("teima"), "de dentro de um script, o jogo não anda, não abre e não fecha: " + said + all(g.troubles));
    }
}
// A peça pronta também é um arquivo que o jogo abre: por um atalho, de arquivo ou de pasta, a cena e o script não a tiram de fora.
static void nests_inside() {
    const std::string part = "[cena]\nformato = 1\ntipo = \"2d\"\n\n[dentro]\nimagem.arquivo = \"folha.png\"\n";
    write("pequeno-fora/fora.cena.toml", part), write("pequeno/partes/boa.cena.toml", part);
    write("pequeno/partes/leva.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[funda]\ncena.arquivo = \"atalho/fora.cena.toml\"\n");
    std::error_code ignored;
    const std::string here = root + "/pequeno/";
    for (const char* name : {"atalho", "solta.cena.toml", "certa.cena.toml"}) std::filesystem::remove(here + name, ignored);
    std::filesystem::create_directory_symlink(root + "/pequeno-fora", here + "atalho");
    std::filesystem::create_symlink(root + "/pequeno-fora/fora.cena.toml", here + "solta.cena.toml"), std::filesystem::create_symlink("partes/boa.cena.toml", here + "certa.cena.toml");
    write("pequeno/usa.lua", "local eu\nfunction comeco(quem) eu = quem; usar{arquivo = ler(eu, \"pede.este\"), numero = eu .. \"-nova\"} end\n");
    const auto asks = [](const std::string& id, const std::string& file) { return "\n[" + id + "]\nscript.arquivo = \"usa.lua\"\npede.este = \"" + file + "\"\n"; };
    Game g;
    if (!small(g, "\n[a]\ncena.arquivo = \"atalho/fora.cena.toml\"\n\n[b]\ncena.arquivo = \"solta.cena.toml\"\n\n[c]\ncena.arquivo = \"certa.cena.toml\"\n\n[d]\ncena.arquivo = \"partes/leva.cena.toml\"\n" + asks("e", "atalho/fora.cena.toml") + asks("f", "solta.cena.toml") + asks("g", "certa.cena.toml"))) return;
    const auto& pieces = g.scene().pieces;
    for (const char* id : {"a/dentro", "b/dentro", "d/funda/dentro", "e-nova", "f-nova"}) check(!pieces.contains(id), std::string(id) + " não entra");
    for (const char* id : {"c/dentro", "g-nova/dentro"}) check(pieces.contains(id), std::string(id) + ", de um atalho para dentro, entra");
    const std::string said = all(g.troubles);
    for (const char* name : {"atalho/fora.cena.toml", "solta.cena.toml"}) for (const char* who : {"a.cena.toml: ", "usa.lua, linha 2: "}) {
        bool told = false;
        for (const std::string& t : g.troubles) told |= t.starts_with(who) && t.find(std::string(name) + ": fica fora da pasta do projeto") != t.npos;
        check(told, std::string(who) + name + " é dito: " + said);
    }
}
// A batida que troca de cena é da cena que saiu, e o que se tocava nela também.
static void starts_clean() {
    struct Door : Module { void offer(Game& g, std::vector<ScriptFunction>& list) override { list.push_back({"porta", "Troca de cena.", {}, "", [&g](const Arguments&) { g.go("outra.cena.toml"); return ScriptReply{}; }}); } };
    write("pequeno/botao.lua", "function toque() porta() end\n");
    write("pequeno/conta.lua", "function passo() if apertou(\"pular\") then dizer(\"pulou\") end end\nfunction toque() dizer(\"tocou\") end\n");
    write("pequeno/outra.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[alvo]\nimagem.arquivo = \"folha.png\"\nscript.arquivo = \"conta.lua\"\n");
    std::vector<std::unique_ptr<Module>> list;
    list.push_back(std::make_unique<Door>());
    Game g(std::move(list));
    std::string said;
    g.says = [&](const std::string& line) { said += line + "; "; };
    if (!small(g, "\n[alvo]\nimagem.arquivo = \"folha.png\"\nscript.arquivo = \"botao.lua\"\n\n[camera]\ncamera.altura = 200\n")) return;
    Hands h(g);
    g.show(400, 200), h.fingers = {{1, 205, 103}}, h.frame(), h.fingers.clear(), h.frame();
    check(g.scene().pieces.size() == 1 && said.empty() && g.troubles.empty(), "o toque trocou de cena, e a nova não o vê como pulo: " + said + all(g.troubles));
    h.tap(205, 103);
    check(said == "pulou; " && g.troubles.empty(), "antes de a cena nova aparecer, não há imagem dela para tocar: " + said + all(g.troubles));
    said.clear(), g.show(400, 200), h.tap(200, 100);
    check(said == "tocou; pulou; ", "mostrada, o toque chega: " + said);
}
// Com o jogo à espera, uma tela ainda avisa os scripts, e o que eles mudam aparece sem passo nenhum.
static void shows_while_held() {
    struct Menu : Module {
        bool on = false;
        std::string say;
        void input(Game& g, GameFrame& f) override { f.held |= on; if (!say.empty()) g.tell(std::exchange(say, {})); }
    };
    write("pequeno/q.quadros.toml", "[folha]\nformato = 1\nimagem = \"folha.png\"\ngrade.quadro = [16, 16]\ngrade.colunas = 2\n\n[anda]\nquadros = [0]\ntempo = 1\n\n[para]\nquadros = [1]\ntempo = 1\naviso.chegou = [0]\n");
    write("pequeno/pronta.mapa.toml", "[mapa]\nformato = 1\nfolha.arquivo = \"folha.png\"\nfolha.azulejo = [16, 16]\nfolha.colunas = 2\nfolha.beira = 0\nfolha.espaco = 0\n\n[camada.chao]\nordem = -1\ny0.x0 = [0]\n");
    write("pequeno/muda.lua", "function some() apagar(\"mapa\"); apagar(\"peca\"); mudar(\"bicho\", \"quadros.toca\", \"para\"); mudar(\"vira\", \"quadros.arquivo\", \"q.quadros.toml\"); criar{nome = \"Nova\", numero = \"nova\"}; mudar(\"nova\", \"script.arquivo\", \"nasce.lua\") end\nfunction volta() mudar(\"vira\", \"mapa.arquivo\", \"pronta.mapa.toml\"); mover(\"vira\", {32, 0}) end\n");
    write("pequeno/nasce.lua", "function comeco(quem) dizer(quem .. \" começa\") end\nfunction aviso(nome) dizer(nome) end\n");
    auto made = std::make_unique<Menu>();
    Menu& menu = *made;
    std::vector<std::unique_ptr<Module>> list;
    list.push_back(std::move(made));
    Game g(std::move(list));
    std::string said;
    g.says = [&](const std::string& line) { said += line + "; "; };
    if (!small(g, "script.arquivo = \"muda.lua\"\n\n[bicho]\nquadros.arquivo = \"q.quadros.toml\"\nscript.arquivo = \"nasce.lua\"\n\n[mapa]\nmapa.arquivo = \"pronta.mapa.toml\"\n\n[peca]\nimagem.arquivo = \"folha.png\"\n\n[vira]\nlugar.em = [64, 0]\n")) return;
    Hands h(g);
    const auto frame = [&](const char* say) { menu.say = say, h.frame(), g.show(400, 200); return shown(g, "folha.png"); };
    check(frame("").size() == 3 && g.grounds().size() == 1 && said == "bicho começa; ", "no começo há o mapa, a peça e o bicho");
    said.clear(), menu.on = true;
    const auto after = frame("some");
    check(after.size() == 2 && g.grounds().empty() && g.troubles.empty(), "à espera, o mapa e a peça apagados somem, e a que ganhou quadros aparece: " + std::to_string(after.size()) + all(g.troubles));
    check(after.size() == 2 && after[0].region.x != after[1].region.x, "e o bicho mostra a outra animação");
    frame("volta");
    check(g.grounds().size() == 1 && g.grounds()[0].at.x == 32, "o mapa posto e movido está no lugar");
    check(said.empty(), "à espera, nada começa e nenhuma animação avisa: " + said);
    menu.on = false, frame("");
    check(said == "nova começa; chegou; ", "na volta, sim: " + said);
}
static void closes_in_order() {
    struct Part : Module {
        std::vector<std::string>* log;
        std::string name;
        Part(std::vector<std::string>* l, std::string n) : log(l), name(std::move(n)) {}
        ~Part() override { log->push_back("acaba " + name); }
        void open(Game& g) override { log->push_back("abre " + name + " " + g.scene().pieces.begin()->first); }
        void close(Game& g) override { log->push_back("fecha " + name + " " + g.scene().pieces.begin()->first), g.send("heroi", "fim"); }
    };
    write("heroi.lua", "function fim() dizer(\"o script ainda está vivo\") end\n");
    std::vector<std::string> log;
    {
        std::vector<std::unique_ptr<Module>> list;
        list.push_back(std::make_unique<Fake>(&seen)), list.push_back(std::make_unique<Part>(&log, "som")), list.push_back(std::make_unique<Part>(&log, "telas"));
        Game g(std::move(list));
        g.says = [&](const std::string& line) { log.push_back(line); };
        if (!start(g)) return;
        g.go("nada.cena.toml"), g.step(), g.go("b.cena.toml"), g.step(), g.close();
        const std::vector<std::string> want{"abre som camera", "abre telas camera", "fecha telas camera", "fecha som camera", "abre som so", "abre telas so", "fecha telas so", "fecha som so", "acaba telas", "acaba som"};
        check(log == want, "cada cena abre e fecha os módulos, o último primeiro, com a cena ainda lá e sem os scripts; a que não abre não fecha ninguém: " + all(log));
    }
    check(log.size() == 10, "fechar duas vezes não repete nada");
}
// Quanto custa um quadro de uma cena de mil peças, com uma peça pronta e um mapa grande. Não confere nada: é para medir antes e depois de uma mudança.
static void measure() {
    write("pequeno/peca.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[dentro]\nimagem.arquivo = \"folha.png\"\n");
    write("pequeno/vai.lua", "local eu, n = nil, 0\nfunction comeco(quem) eu = quem end\nfunction passo() n = n + 1; mover(eu, {n % 300, 50}) end\n");
    std::string rows;
    for (int y = 0; y < 160; y++) for (int x = 0; x < 640; x += 16) rows += "y" + std::to_string(y) + ".x" + std::to_string(x) + " = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]\n";
    write("pequeno/chao.mapa.toml", "[mapa]\nformato = 1\nfolha.arquivo = \"folha.png\"\nfolha.azulejo = [16, 16]\nfolha.colunas = 2\nfolha.beira = 0\nfolha.espaco = 0\n\n[camada.chao]\nordem = -1\n" + rows);
    for (const int movers : {0, 10}) {
        std::string scene = "\n[chao]\nmapa.arquivo = \"chao.mapa.toml\"\n";
        for (int i = 0; i < 1000; i++) {
            scene += "\n[p" + std::to_string(1000 + i) + "]\nlugar.em = [" + std::to_string(i % 40 * 16) + ", " + std::to_string(i / 40 * 16) + "]\n";
            scene += i < 10 ? std::string("cena.arquivo = \"peca.cena.toml\"\n") : "imagem.arquivo = \"folha.png\"\nimagem.ordem = 1\n" + std::string(i < 10 + movers ? "script.arquivo = \"vai.lua\"\n" : "");
        }
        Game g;
        if (!small(g, scene)) return;
        constexpr int Frames = 300;
        double step = 0, show = 0;
        for (int i = 0; i < Frames; i++) {
            const auto a = std::chrono::steady_clock::now();
            g.step();
            const auto b = std::chrono::steady_clock::now();
            g.show(1280, 720);
            step += std::chrono::duration<double, std::milli>(b - a).count(), show += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - b).count();
        }
        printf("mil peças, %d andando: passo %.3f ms, mostrar %.3f ms, quadro %.3f ms\n", movers, step / Frames, show / Frames, (step + show) / Frames);
    }
}

// O que `modules()` dá aos scripts: outros arquivos, sorteio, relógio e a partida guardada.
static void plays_a_match() {
    setenv("XDG_DATA_HOME", (root + "/dados").c_str(), 1);
    write("projeto.toml", "[projeto]\nformato = 1\nnome = \"Jogo: ../1\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\n");
    write("a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\nscript.arquivo = \"scripts/a.lua\"\n");
    write("regras/r.lua", "return function(t) t.vez = t.vez + 1 return t end");
    write("scripts/a.lua", "local soma = incluir('regras/r.lua')\nfunction comeco() dizer(sortear(1, 1000000000)) guardar(soma(recuperar() or {vez = 0, casas = {{1}}})) end\n"
                           "function passo() dizer(recuperar().vez .. ' ' .. math.floor(relogio() * 60 + .5)) pcall(sortear) sortear(2, 1) end");
    std::vector<std::string> said;
    const auto play = [&](std::optional<uint64_t> seed) {
        Sound quiet(Output::Memory);
        Game g(modules(quiet));
        std::string why;
        said.clear(), g.says = [&](const std::string& line) { said.push_back(line); };
        if (seed) g.seed = *seed;
        check(g.open(root, why) && g.troubles.empty(), "abre: " + why + all(g.troubles));
        g.step(), g.step();
        check(g.troubles == std::vector<std::string>{"scripts/a.lua, linha 3: sortear: de é maior que ate"}, "o erro diz o caminho e a função, uma vez: " + all(g.troubles));
        said.resize(2);
        return said;
    };
    const auto one = play(7), two = play(7), other = play({}), another = play({});
    check(one[0] == two[0] && one[0] != other[0] && other[0] != another[0], "a semente é a que o teste diz; sem ela, outra a cada jogo");
    check(one[1] == "1 0" && two[1] == "2 0" && other[1] == "3 0", "a partida guardada passa de um jogo para o outro, com o relógio dela: " + two[1]);
    check(std::filesystem::exists(root + "/dados/atelie/Jogo%3A-%2E%2E%2F1/automatico.partida.toml"), "na pasta de dados da pessoa, e o nome do jogo não sai dela");

    // A semente é do jogo, e não da cena: a seguinte continua os sorteios e o relógio de onde estavam.
    write("b.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\nscript.arquivo = \"scripts/b.lua\"\n");
    write("scripts/a.lua", "function comeco() dizer(sortear(1, 1000000000)) end\nfunction passo() if relogio() > .04 then abrir('b.cena.toml') end end");
    write("scripts/b.lua", "function comeco() dizer(sortear(1, 1000000000)) dizer(math.floor(relogio() * 60 + .5)) end");
    Sound quiet(Output::Memory);
    Game g(modules(quiet));
    std::string why, heard;
    g.seed = 18446744073709551615u, g.says = [&](const std::string& line) { heard += line + " "; };
    check(g.open(root, why), why);
    for (int i = 0; i < 4; i++) g.step();
    Match same(18446744073709551615u);
    const std::string first = std::to_string(same.dice().between(1, 1000000000)), second = std::to_string(same.dice().between(1, 1000000000));
    check(heard == first + " " + second + " 3 " && g.troubles.empty(), "duas cenas, uma partida só: " + heard + all(g.troubles));
}

static void deals_cards() {
    write("projeto.toml", "[projeto]\nformato = 1\nnome = \"Fichas\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\n");
    write("fichas/heroi.tipo.toml", "[tipo]\nformato = 1\nnome = \"Herói\"\n\n[campos.nome]\nnome = \"Nome\"\ntipo = \"texto\"\nate = 40\npadrao = \"\"\n\n[campos.vida]\nnome = \"Vida\"\ntipo = \"inteiro\"\nde = 1\nate = 999\npadrao = 10\n");
    write("fichas/heroi.fichas.toml", "[fichas]\nformato = 1\n\n[ana]\nnome = \"Ana\"\nvida = 30\n\n[rui]\nnome = \"Rui\"\n");
    write("a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\nscript.arquivo = \"scripts/a.lua\"\n");
    write("b.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\nscript.arquivo = \"scripts/b.lua\"\n");
    const std::string tell = "dizer(table.concat(fichas('heroi'), ',') .. ' ' .. ficha('heroi', 'ana', 'vida') .. ' ' .. ficha('heroi', 'rui', 'vida'))";
    write("scripts/a.lua", "function comeco() " + tell + " mudar_ficha('heroi', 'ana', 'vida', 7) abrir('b.cena.toml') end");
    write("scripts/b.lua", "function comeco() " + tell + " end");
    Sound quiet(Output::Memory);
    Game g(modules(quiet));
    std::string why, heard;
    g.says = [&](const std::string& line) { heard += line + "; "; };
    check(g.open(root, why), "abre: " + why);
    g.step(), g.step();
    check(heard == "ana,rui 30 10; ana,rui 7 10; " && g.troubles.empty(), "o script lê as fichas do projeto, e elas passam para a cena seguinte como estão: " + heard + all(g.troubles));
    heard.clear();
    check(g.open(root, why) && heard == "ana,rui 30 10; ", "aberto de novo, valem as da pasta: " + heard);
    write("fichas/heroi.fichas.toml", "[fichas]\nformato = 1\n\n[ana]\nvida = 5000\n");
    Game bad(modules(quiet));
    check(!bad.open(root, why) && why == "fichas/heroi.fichas.toml: linha 5, ana, vida: 5000 passa do limite, que vai de 1 a 999", "ficha com defeito não abre o jogo, e diz qual: " + why);
    std::filesystem::remove_all(root + "/fichas"), std::filesystem::create_directory_symlink(root + "/..", root + "/fichas");
    Game away(modules(quiet));
    why.clear();
    check(!away.open(root, why) && why.find("fica fora da pasta do projeto") != why.npos, "a pasta das fichas também não sai do projeto: " + why);
    std::filesystem::remove(root + "/fichas");
}

// Quanto de um tom há de um lado do que se ouviu. Só vale com um número inteiro de ondas: trechos de um décimo de segundo.
static double loud(const std::vector<float>& s, double pitch, size_t side = 0) {
    double a = 0, b = 0;
    for (size_t i = 0; i < s.size() / 2; i++) { const double at = 2 * std::numbers::pi * pitch * double(i) / Sound::Rate, v = double(s[i * 2 + side]); a += v * std::cos(at), b += v * std::sin(at); }
    return std::hypot(a, b) * 4 / double(s.size());
}
static void plays_sounds() {
    const auto tone = [](const std::string& name, double pitch) {
        std::vector<float> s(Sound::Rate);
        for (size_t i = 0; i < s.size(); i++) s[i] = .2f * float(std::sin(2 * std::numbers::pi * pitch * double(i) / Sound::Rate));
        const auto bytes = wav(s, Sound::Rate, 1);
        write(name, {bytes.begin(), bytes.end()});
    };
    tone("tema.wav", 300), tone("grilo.wav", 500), tone("sino.wav", 700), tone("longe.wav", 900);
    write("projeto.toml", "[projeto]\nformato = 1\nnome = \"Som\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\nsom.volume = 0.5\n");
    write("a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\nscript.arquivo = \"scripts/a.lua\"\n\n[camera]\ncamera.segue = \"eu\"\n\n[eu]\nlugar.em = [1600, 800]\n");
    write("b.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\nscript.arquivo = \"scripts/b.lua\"\n");
    write("scripts/a.lua", "function comeco() musica('tema.wav', 0) tocar{arquivo = 'grilo.wav', repetir = true} end\n"
                           "function passo() if apertou('agir') then tocar{arquivo = 'sino.wav', em = {1760, 800}, repetir = true} tocar{arquivo = 'longe.wav', em = {0, 800}, repetir = true} end if apertou('pular') then abrir('b.cena.toml') end end");
    write("scripts/b.lua", "function comeco() musica('tema.wav') end\nfunction passo() tocar('../fora.wav') end");
    Sound sound(Output::Memory);
    {
        Game g(modules(sound));
        std::string why;
        check(g.open(root, why) && g.troubles.empty(), "abre: " + why + all(g.troubles));
        g.show(320, 180), g.step();
        auto s = sound.mix(.1);
        check(sound.size() == 2 && near(loud(s, 300), .1, .005) && near(loud(s, 500), .1, .005), "a música e o grilo tocam, na metade do volume, que é o do projeto: " + std::to_string(loud(s, 300)) + " " + std::to_string(loud(s, 500)));
        g.hold("agir", 1), g.step(), g.step(), s = sound.mix(.1);
        check(loud(s, 700, 1) > 2 * loud(s, 700, 0) && loud(s, 700, 1) > .02 && loud(s, 900) + loud(s, 900, 1) < .001, "o sino toca dez metros à direita da câmera, e o que está a cem metros não se ouve: " + std::to_string(loud(s, 700, 0)) + " " + std::to_string(loud(s, 700, 1)) + " " + std::to_string(loud(s, 900)));
        g.hold("pular", 1), g.step(), sound.mix(.1), s = sound.mix(.1);
        check(sound.size() == 1 && near(loud(s, 300), .1, .005) && loud(s, 500) < .001 && loud(s, 700, 1) < .001, "na cena seguinte a música continua, e o resto se cala: " + std::to_string(sound.size()));
        g.step();
        check(g.troubles.size() == 1 && g.troubles[0].starts_with("scripts/b.lua, linha 2: tocar: arquivo: ../fora.wav não serve"), "o script não sai da pasta do projeto: " + all(g.troubles));
        for (int i = 0; i < 30; i++) g.step();
    }
    sound.mix(.1);
    check(sound.size() == 0, "fechado o jogo, nada mais toca");
}

static void fresh_project() {
    Sound quiet(Output::Memory);
    Game g(modules(quiet));
    std::string why;
    if (!g.open(root, why) || !g.troubles.empty()) return check(false, "o projeto novo abre sem defeito: " + why + all(g.troubles));
    check(g.project.points_per_metre > 0 && g.grounds().size() == 1, "ele diz quantos pontos valem um metro, e tem chão de azulejos");
    const auto run = [&](const char* way, int steps) { g.hold("direita", 0), g.hold("esquerda", 0), g.hold(way, 1); for (int i = 0; i < steps; i++) g.step(); g.show(1280, 720); };
    run("direita", 180);
    const double middle = x_of(g);
    check(near(middle, 120 + 4 * 3 * 16, 3) && g.camera.at.x == float(middle), "três segundos a quatro metros por segundo, menos o arranque, com a câmera atrás: " + std::to_string(middle));
    check(shown(g, "arte/heroi.png").size() == 1 && shown(g, "arte/ceu.png").size() > 1 && shown(g, "arte/serras.png").size() > 1 && shown(g, "arte/azulejos.png").size() > 60, "aparecem o personagem, o fundo e o chão");
    check(!shown(g, "arte/heroi.png")[0].flip_x && g.solid({float(middle), 209}) && !g.solid({float(middle), 207}), "ele anda virado para a frente, com os pés no chão");
    run("direita", 1200);
    const double end = x_of(g);
    check(end < 58 * 16 && end > 57 * 16 && near(g.camera.at.x, 60 * 16 - 160) && g.editor().piece("heroi")->text("quadros.toca") == "para", "na parede ele para, e a câmera não passa da beira do mapa: " + std::to_string(end));
    run("esquerda", 30);
    check(x_of(g) < end - 20 && shown(g, "arte/heroi.png")[0].flip_x, "volta virado para trás");
    const auto y = [&] { return double(g.scene().place("heroi").at.y); };
    const double floor = y();
    double top = floor;
    g.hold("pular", 1), g.hold("pular", 0);
    for (int i = 0; i < 90; i++) g.step(), top = std::min(top, y());
    check(near(floor - top, 36, 1.5) && near(y(), floor, .1), "pula a altura que a cena diz, e volta ao chão: " + std::to_string(floor - top));
    check(g.troubles.empty(), all(g.troubles));
}

// O exemplo do guia: aberto duas vezes, a segunda continua a partida da primeira.
static void guide() {
    setenv("XDG_DATA_HOME", (root + "/dados").c_str(), 1);
    Match same(7);
    int64_t has = 0;
    for (int i = 0; i < 2; i++) {
        const int64_t found = same.dice().between(1, 6);    // a partida guardada leva o sorteio: o segundo jogo continua dele
        has += found;
        Sound sound(Output::Memory);
        Game g(modules(sound));
        std::string why, heard;
        g.seed = 7, g.says = [&](const std::string& line) { heard += line; };
        check(g.open(root, why) && sound.size() == 1, "abre com a música: " + why);
        g.hold("agir", 1), g.step(), g.step();
        check(heard == "Lia achou " + std::to_string(found) + ", e tem " + std::to_string(has) && sound.size() == 2, "acha moedas, com o som: " + heard);
        check(g.troubles.empty(), all(g.troubles));
    }
}

int main(int argc, char** argv) {
    const std::string how = argc == 3 ? argv[1] : "";
    if (argc != 2 && how != "--novo" && how != "--guia" && how != "--medir") return 2;
    root = std::filesystem::absolute(argv[argc - 1]).string();
    setenv("XDG_DATA_HOME", (root + "/pessoa").c_str(), 1);  // as opções de quem usa esta máquina não entram no teste
    if (how == "--novo") fresh_project();
    else if (how == "--guia") guide();
    else if (how == "--medir") build(), measure();
    else projects(), build(), plays(), keeps_time(), fits(), shows(), removes(), map_layers(), stays_inside(), counts(), has_ceilings(), remembers(), leaves_later(), shares_input(), pauses(), own_actions(), closes_in_order(), serves_match(), talks(), turns(), points(), swaps_forever(), waits_turn(), nests_inside(), starts_clean(), shows_while_held(), survives_big_numbers(), complains(), plays_a_match(), plays_sounds(), deals_cards();
    printf(errors ? "%d erro(s)\n" : "tudo certo\n", errors);
    return errors != 0;
}
