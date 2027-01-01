// SPDX-License-Identifier: MIT
// O mapa que o jogo entende: a passagem por lado, o que machuca, o balcão e a escada, as regiões, o fundo que anda mais devagar, o mapa que dá a volta,
// as passagens e a árvore dos mapas. Cada um por comando, com desfazer, no arquivo, e respondendo ao jogo e ao script.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>

#include <sys/stat.h>

#include "atelie/map_tree.h"
#include "atelie/script.h"
#include "atelie/tilemap_commands.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static constexpr int Up = 0, Right = 1, Down = 2, Left = 3;

// Uma sala de 8 × 6: chão, um muro em (3, 1), lava em (5, 1), uma mureta que só fecha em cima em (1, 3), balcão em (4, 3) e escada em (6, 3).
static MapEditor room() {
    MapEditor e;
    const Answer a = e.run({"folha colunas=16", "terreno numero=\"muro\" regra=\"lados\" primeiro=16 solido=true", "terreno numero=\"lava\" regra=\"lados\" primeiro=32",
                            "camada numero=\"chao\" ordem=0", "camada numero=\"cima\" ordem=1", "pintar camada=\"chao\" em=[0, 0] ate=[7, 5] azulejo=1",
                            "pintar camada=\"cima\" em=[3, 1] terreno=\"muro\"", "pintar camada=\"chao\" em=[5, 1] terreno=\"lava\"",
                            "pintar camada=\"cima\" em=[1, 3] azulejo=2", "pintar camada=\"cima\" em=[4, 3] azulejo=3", "pintar camada=\"cima\" em=[6, 3] azulejo=4",
                            "propriedade terreno=\"lava\" dano=10 marca=\"quente\"", "propriedade azulejo=2 fecha=[\"cima\"]", "propriedade azulejo=3 fecha=[\"cima\", \"direita\", \"baixo\", \"esquerda\"] balcao=true", "propriedade azulejo=4 escada=true"});
    check(a.ok, "a sala se monta por comandos: " + a.said);
    return e;
}
static std::string again(const TileMap& m) {                // o arquivo, lido e gravado de novo
    Flaws f;
    const auto back = TileMap::read(m.write(), f);
    return !back ? f[0].say() : !(*back == m) ? "o mapa lido é outro" : back->write() == m.write() ? "" : "o arquivo gravado de novo é outro";
}

static void walking() {
    MapEditor e = room();
    const TileMap& m = e.map();
    check(m.can_go(0, 0, 1, 0) && m.can_go(0, 0, 0, 0) && !m.can_go(0, 0, 2, 0), "anda-se para um vizinho livre, e só para um vizinho");
    check(!m.can_go(2, 1, 3, 1) && !m.can_go(3, 0, 3, 1) && !m.can_go(3, 1, 4, 1) && m.solid(3, 1) && !m.solid(2, 1), "parede barra de todos os lados");
    check(!m.can_go(1, 2, 1, 3) && !m.can_go(1, 3, 1, 2), "o lado fechado não se atravessa, nem para entrar nem para sair");
    check(m.can_go(0, 3, 1, 3) && m.can_go(1, 3, 2, 3) && m.can_go(1, 4, 1, 3) && !m.solid(1, 3), "e os outros três continuam abertos");
    check(!m.can_go(2, 0, 3, 1) && !m.can_go(2, 1, 3, 2) && !m.can_go(0, 2, 1, 3) && m.can_go(6, 0, 7, 1), "na diagonal não se corta canto de parede");
    check(m.can_go(0, 0, -1, 0), "sem tamanho dito, o mapa não tem beira");
    check(e.run("limites area=[0, 0, 7, 5]").ok && !m.can_go(0, 0, -1, 0) && !m.can_go(7, 5, 7, 6) && m.can_go(6, 5, 7, 5), "com tamanho, não se sai dele");

    check(m.here(5, 1).harm == 10 && m.here(5, 1).mark == "quente" && m.can_go(4, 1, 5, 1) && m.here(0, 0) == TileRules{}, "a lava machuca, e não barra");
    check(m.here(4, 3).counter && m.here(6, 3).ladder && !m.here(6, 3).counter, "o balcão e a escada se dizem");
    const auto over = m.ahead(4, 4, Up), near = m.ahead(1, 1, Right), edge = m.ahead(3, 3, Right);
    check(over == std::array{4, 2} && near == std::array{2, 1} && edge == std::array{5, 3}, "fala-se por cima do balcão, e, sem ele, com quem está na frente");

    // O azulejo soma com o terreno dele, e as camadas somam entre si; a marca é a da frente.
    check(e.run({"propriedade azulejo=32 fecha=[\"baixo\"] dano=3", "pintar camada=\"cima\" em=[5, 1] azulejo=5", "propriedade azulejo=5 dano=25 marca=\"espinho\""}).ok, "mais regras");
    const TileRules both = m.here(5, 1);
    check(both.harm == 25 && both.mark == "espinho" && both.shut == 1 << Down, "vale o maior dano, fecha o que qualquer um fecha, e a marca é a da camada da frente");
    check(e.run("camada numero=\"cima\" visivel=false").ok && m.here(5, 1) == both, "camada escondida continua valendo");
    check(e.run("camada numero=\"cima\" paralaxe=[0.5, 1]").ok && m.here(5, 1).harm == 10 && !m.solid(3, 1), "a de fundo, não: ela não está no lugar em que aparece");
}
static void undoing() {
    MapEditor e = room();
    const std::string start = e.map().write();
    const size_t steps = e.undoable();
    const std::vector<std::string> lines{
        "propriedade azulejo=2 fecha=[] escada=true", "propriedade terreno=\"muro\" marca=\"pedra\"", "regiao numero=3 nome=\"Mata\" encontros=[\"lobo\", \"lobo\", \"morcego\"]",
        "marcar em=[0, 0] ate=[2, 2] regiao=3", "marcar em=[7, 5] regiao=3 balde=true", "marcar em=[1, 1] regiao=0", "camada numero=\"cima\" paralaxe=[0.25, 0]", "limites area=[0, 0, 7, 5] volta=[\"x\"]",
        "passagem numero=\"porta\" em=[2, 0] ate=[1, 0] para=\"casa.mapa.toml\" chega=[5, 9] olha=\"cima\"", "passagem numero=\"porta\" para=\"\" olha=\"\"", "pai mapa=\"vila.mapa.toml\"", "tirar passagem=\"porta\""};
    std::vector<std::string> files{start};
    for (const std::string& line : lines) {
        const Answer a = e.run(line);
        check(a.ok, line + ": " + a.said), files.push_back(e.map().write());
        check(files.back() != files[files.size() - 2], line + ": muda o arquivo");
        if (const std::string wrong = again(e.map()); !wrong.empty()) check(false, line + ": " + wrong);
    }
    check(e.undoable() == steps + lines.size(), "cada comando é um passo");
    bool back = true, forth = true;
    for (size_t i = lines.size(); i-- > 0;) e.undo(), back &= e.map().write() == files[i];
    for (size_t i = 0; i < lines.size(); i++) e.redo(), forth &= e.map().write() == files[i + 1];
    check(back && forth, "e cada um se desfaz e se refaz, com o arquivo igual, letra por letra");

    struct Case { const char *line, *says; };
    const std::string before = e.map().write();
    const Case cases[] = {{"propriedade dano=3", "diga azulejo ou terreno"}, {"propriedade azulejo=1 fecha=[\"norte\"]", "fecha: é uma lista com os lados fechados"}, {"propriedade terreno=\"gelo\" dano=1", "não há o terreno gelo"},
                          {"propriedade azulejo=1 dano=-1", "passa do limite"}, {"marcar em=[0, 0] regiao=9", "não há a região 9"}, {"regiao numero=4 encontros=[1, 2]", "encontros: é uma lista de nomes"}, {"regiao numero=4 encontros=[\"\"]", "nenhum vazio"},
                          {"limites area=[3, 3, 1, 1]", "area: o segundo canto"}, {"limites area=[]", "precisa dizer o tamanho"}, {"limites volta=[\"z\"]", "volta: é uma lista"}, {"passagem numero=\"p\" em=[0, 0]", "pede em e chega"},
                          {"passagem numero=\"p\" em=[0, 0] chega=[1, 1] para=\"/etc/casa.mapa.toml\"", "para: é o caminho de um mapa"}, {"passagem numero=\"p\" em=[0, 0] chega=[1, 1] olha=\"norte\"", "olha: é \"cima\""}, {"tirar passagem=\"p\"", "não há a passagem p"},
                          {"pai mapa=\"vila.txt\"", "pai: é o caminho de um mapa"}, {"camada numero=\"cima\" paralaxe=[1]", "paralaxe: é [para os lados"}};
    for (const Case& c : cases) {
        const Answer a = e.run(c.line);
        check(!a.ok && a.said.find(c.says) != std::string::npos && e.map().write() == before, std::string(c.line) + " é recusado, e nada muda: " + a.said);
    }
}
static void zones() {
    MapEditor e = room();
    const TileMap& m = e.map();
    check(e.run({"regiao numero=1 encontros=[\"slime\"]", "regiao numero=2", "marcar em=[2, 0] ate=[2, 5] regiao=1"}).ok && m.zone_at(2, 4) == 1 && m.zone_at(3, 4) == 0 && m.zones.at(1).encounters == Value::Texts{"slime"}, "uma região se pinta por cima do mapa, e diz quem aparece nela");
    const Answer a = e.run("marcar em=[7, 0] regiao=2 balde=true");
    check(a.ok && a.said == "30" && m.zone_at(3, 5) == 2 && m.zone_at(1, 0) == 0 && m.zone_at(2, 2) == 1, "o balde enche até a outra região e até a beira do mapa: " + a.said);
    check(m.layers.at("chao").at(7, 0) == 1, "e os azulejos de baixo ficam como estavam");
}
static void around() {
    MapEditor e = room();
    const TileMap& m = e.map();
    check(!e.run("limites volta=[\"x\"]").ok && e.run("limites area=[0, 0, 7, 5] volta=[\"x\"]").ok, "para dar a volta, o mapa precisa de tamanho");
    check(m.can_go(0, 0, -1, 0) && m.can_go(0, 0, 7, 0) && m.can_go(7, 2, 8, 2) && !m.can_go(0, 0, 0, -1) && !m.can_go(0, 0, 6, 0), "nos lados ele dá a volta; em cima e embaixo, acaba");
    check(m.here(5 + 8, 1).harm == 10 && m.here(5 - 16, 1).harm == 10 && !m.can_go(2 + 8, 1, 3 + 8, 1), "o que vale num lugar vale em cada volta dele");
    int x = -1, y = -1;
    m.wrap(x, y);
    check(x == 7 && y == -1, "o lugar de fora vira o de dentro, só no sentido que dá a volta");

    // O desenho: a câmera na beira vê o outro lado do mapa, sem falha, e cada azulejo é o do lugar depois da volta.
    const auto seen = [&](bool turn) {
        Sprites s;
        show(m, s, {.at = {0, 48}}, 320, 96, 0, {}, turn);
        size_t right = 0, ground = 0;
        for (const Sprite& p : s.list) if (s.layers[size_t(p.layer)].name == "chao") {
            const int tx = int(p.at.x) / 16, ty = int(p.at.y) / 16;
            const Region want = m.tiles.region(m.layers.at("chao").at(((tx % 8) + 8) % 8, ty));
            ground++, right += p.region == want;
        }
        return std::pair{ground, right};
    };
    // Sem a volta, aparecem as oito colunas do mapa. Com ela, da -10 à 10, que só encosta na beira da tela.
    check(seen(false) == std::pair<size_t, size_t>{8 * 6, 8 * 6}, "sem a volta, o mapa aparece uma vez só");
    check(seen(true) == std::pair<size_t, size_t>{21 * 6, 21 * 6}, "com ela, ele se repete até encher a tela, com o azulejo certo em cada lugar");
    check(e.run("limites volta=[\"x\", \"y\"]").ok && m.can_go(0, 0, 0, -1) && m.can_go(0, 0, -1, -1) && seen(true).first == 21 * 7, "nos dois sentidos, também para cima e na quina");

    // Um mapa de um lugar só, e a câmera quase no infinito: sem teto, seriam trilhões de voltas.
    const auto far = [&](const char* line) {
        Sprites s;
        const bool ok = e.run(line).ok;
        const size_t put = show(m, s, {.at = {8, 8}, .zoom = 1e-6f}, 1280, 720, 0);
        return std::pair{put, ok && std::any_of(s.list.begin(), s.list.end(), [](const Sprite& p) { return p.at.x == 0 && p.at.y == 0; })};
    };
    size_t wide = 0;                                        // uma tela 4K, com cada azulejo em dois pontos: nenhum canto fica vazio
    {
        Sprites s;
        show(m, s, {.at = {8, 8}, .zoom = .125f}, 3840, 16, 0);
        std::vector<float> across;
        for (const Sprite& p : s.list) across.push_back(p.at.x);
        std::sort(across.begin(), across.end()), across.erase(std::unique(across.begin(), across.end()), across.end());
        wide = across.size();
    }
    check(wide >= 3840 / 2, "de longe, a volta ainda enche uma tela 4K: " + std::to_string(wide) + " lugares");
    const auto one = far("limites area=[1, 0, 1, 0]");
    check(one.second && one.first > MostTiles / 3 && one.first <= MostTiles, "de muito longe, a volta enche só o meio da tela: " + std::to_string(one.first));
    check(far("limites volta=[\"x\"]").second && far("limites volta=[\"y\"]").first < 20 * size_t(MostAround), "e num sentido só, também");
}
// O teto de um quadro soma as camadas e os mapas: passou dele, todas mostram o mesmo meio da tela.
static void ceiling() {
    MapEditor e;
    std::vector<std::string> lines{"folha colunas=16"};
    for (const char* layer : {"a", "b", "c"}) lines.push_back(std::string("camada numero=\"") + layer + "\""), lines.push_back(std::string("pintar camada=\"") + layer + "\" em=[0, 0] ate=[999, 999] azulejo=1");
    check(e.run(lines).ok, "três camadas de um milhão de azulejos");
    const Camera2D camera{.at = {8000, 8000}, .zoom = .125f};
    Sprites s;
    check(show(e.map(), s, camera, 1280, 720, 0) == 3 * 641 * 361 && !s.only_middle, "o que cabe aparece inteiro: " + std::to_string(s.list.size()));
    s.list.clear();
    const size_t put = show(e.map(), s, {.at = {8000, 8000}, .zoom = .01f}, 1280, 720, 0);
    size_t each[3] = {};
    float from = 1e9f, to = 0;
    for (const Sprite& p : s.list) each[p.layer - 1]++, from = std::min(from, p.at.x), to = std::max(to, p.at.x);
    check(put == s.list.size() && put <= MostTiles && put > MostTiles * 9 / 10 && s.only_middle, "o que não cabe fica no teto, e isso se diz: " + std::to_string(put));
    check(each[0] == each[1] && each[1] == each[2] && std::fabs(from + to + 16 - 16000) < 64, "as três camadas mostram o mesmo pedaço, no meio da tela");
    const size_t more = show(e.map(), s, {.at = {8000, 8000}, .zoom = .01f}, 1280, 720, 0);
    check(s.list.size() <= MostTiles && more == s.list.size() - put, "o segundo mapa do quadro conta com o primeiro");
}
// A emenda do mapa que dá a volta: o que passa dela continua do outro lado, e nada fica escrito onde ninguém chega.
static void seam() {
    for (const bool across : {true, false}) {               // o mesmo nos dois sentidos, com x e y trocados
        const auto at = [&](int along, int other) { return across ? std::array{along, other} : std::array{other, along}; };
        const auto said = [&](const char* field, int along, int other) { const auto p = at(along, other); return std::string(" ") + field + "=[" + std::to_string(p[0]) + ", " + std::to_string(p[1]) + "]"; };
        const std::string where = across ? " (x)" : " (y)";
        MapEditor e;
        const TileMap& m = e.map();
        const auto door = [&](int along, int other) { const auto p = at(along, other); const Passage* d = m.passage_at(p[0], p[1]); return d ? d->x : -1; };
        check(e.run({std::string("limites area=[0, 0, 15, 15] volta=[\"") + (across ? "x" : "y") + "\"]", "passagem numero=\"beira\"" + said("em", 14, 2) + said("ate", 17, 3) + " chega=[1, 1]", "passagem numero=\"longe\"" + said("em", 20, 2) + " chega=[2, 2]"}).ok, "passagens na emenda e além dela" + where);
        bool whole = true;
        for (const int i : {14, 15, 16, 17, 0, 1, -2, -1, 30, 33}) whole &= door(i, 2) == 1 && door(i, 3) == 1;
        check(whole && door(2, 2) == -1 && door(13, 2) == -1 && door(18, 2) == -1 && door(0, 4) == -1, "a que passa da emenda vale inteira, dos dois lados dela" + where);
        check(door(20, 2) == 2 && door(4, 2) == 2 && door(5, 2) == -1, "e a que está além dela vale no lugar depois da volta" + where);
        check(door(14, 18) == -1, "no sentido que não dá a volta, nada se repete" + where);
        for (const auto& [line, free] : {std::pair{said("em", 1, 2), false}, {said("em", 31, 3), false}, {said("em", 2, 2) + said("ate", 4, 2), false}, {said("em", -3, 0) + said("ate", 40, 2), false}, {said("em", 2, 2) + said("ate", 3, 3), true}, {said("em", 0, 4), true}}) {
            const Answer a = e.run("passagem numero=\"outra\"" + line + " chega=[0, 0]");
            check(a.ok == free && (free || a.said.find("já é da passagem") != a.said.npos), "duas passagens não dividem lugar, contando a volta" + where + line + ": " + a.said);
            if (a.ok) e.undo();
        }
    }
    // Pintar por comando além da emenda é pintar do outro lado: nem azulejo nem região fica onde o jogo não pergunta.
    MapEditor e = room();
    const TileMap& m = e.map();
    check(e.run({"limites area=[0, 0, 7, 5] volta=[\"x\", \"y\"]", "regiao numero=1", "regiao numero=2"}).ok, "a sala dá a volta nos dois sentidos");
    const std::string before = m.write();
    const Answer marked = e.run("marcar em=[6, 4] ate=[9, 7] regiao=1"), painted = e.run("pintar camada=\"cima\" em=[-1, 5] ate=[0, 6] azulejo=9");
    const TileLayer& front = m.layers.at("cima");
    size_t zoned = 0, tiles = 0;
    for (int y = 0; y < 6; y++) for (int x = 0; x < 8; x++) {
        const bool in = (x > 5 || x < 2) && (y > 3 || y < 2), corner = (x == 7 || x == 0) && (y == 5 || y == 0);
        zoned += (m.zone_at(x, y) == 1) == in, tiles += (front.at(x, y) == 9) == corner;
    }
    check(marked.ok && marked.said == "16" && zoned == 48 && m.zoned.at(8, 4) == NoTile && m.zoned.at(6, 6) == NoTile, "a região que passa da emenda fica inteira, nas quatro quinas: " + marked.said);
    check(painted.ok && painted.said == "4" && tiles == 48 && front.at(-1, 5) == NoTile, "e o azulejo também: " + painted.said);
    check(e.run("marcar em=[-50, 2] ate=[50, 2] regiao=2").said == "8" && m.zone_at(3, 2) == 2, "maior do que o mapa, pinta cada lugar uma vez");
    check(e.run("marcar em=[11, 3] regiao=2 balde=true").ok && m.zone_at(3, 3) == 2 && e.run("preencher camada=\"chao\" em=[8, 6] azulejo=7").ok && m.layers.at("chao").at(0, 0) == 7, "o balde começa no lugar depois da volta");
    check(e.run("pintar camada=\"cima\" em=[7, 2] ate=[8, 2] terreno=\"muro\"").said == "2" && m.solid(7, 2) && m.solid(0, 2), "e o terreno também se pinta dos dois lados");
    for (int i = 0; i < 6; i++) e.undo();
    check(m.write() == before, "e tudo se desfaz");

    MapTree t;
    t.maps["a"].passages["porta"] = {{0, 0, 0, 0}, "b", 17, 0, -1}, t.maps["b"].area = {0, 0, 15, 9};
    const size_t out = t.flaws().size();
    t.maps["b"].loops_x = true;
    check(out == 1 && t.flaws().empty(), "chegar além da emenda é chegar no lugar depois da volta, e não fora do mapa");
}
static void depth() {
    MapEditor e = room();
    check(e.run(std::vector<std::string>{"camada numero=\"serra\" ordem=-5 paralaxe=[0.5, 0.25]", "pintar camada=\"serra\" em=[0, 0] ate=[40, 20] azulejo=9"}).ok && again(e.map()).empty(), "o fundo é uma camada que anda menos");
    Sprites s;
    show(e.map(), s, {}, 320, 200, 0);
    const Layer& back = s.layers[size_t(s.find_layer("serra"))];
    const Camera2D a{.at = {0, 0}}, b{.at = {100, 40}};
    const auto moved = [&](const Layer& l) { const Vec2 p = a.to_screen({50, 50}, l, 320, 200), q = b.to_screen({50, 50}, l, 320, 200); return std::array{p.x - q.x, p.y - q.y}; };
    check(moved(back) == std::array{50.f, 10.f} && moved(s.layers[size_t(s.find_layer("chao"))]) == std::array{100.f, 40.f}, "a câmera anda 100, e ele anda 50: cada camada na velocidade dela");

    // Outro mapa, com uma camada de mesmo nome e outra profundidade, nos mesmos `Sprites`.
    MapEditor other;
    check(other.run({"camada numero=\"serra\" ordem=3", "pintar camada=\"serra\" em=[0, 0] azulejo=1", "camada numero=\"chao\" ordem=8 paralaxe=[0, 0]", "pintar camada=\"chao\" em=[0, 0] azulejo=1"}).ok, "o outro mapa");
    Sprites own;
    own.add_layer({.name = "chao", .order = -7, .parallax = {.5f, 1}});
    show(e.map(), own, {}, 320, 200, 0), show(other.map(), own, {}, 320, 200, 0);
    const Layer &now = own.layers[size_t(own.find_layer("serra"))], &mine = own.layers[size_t(own.find_layer("chao"))];
    check(now.order == 3 && now.parallax.x == 1 && now.parallax.y == 1, "trocado o mapa, a camada que `show` criou segue o mapa novo");
    check(mine.order == -7 && mine.parallax.x == .5f && mine.parallax.y == 1, "e a que o jogo criou fica como ele quis");
}

// Três mapas que se ligam, no disco, e a árvore deles.
static void tree() {
    const auto folder = std::filesystem::temp_directory_path() / ("atelie-arvore-" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(folder / "casas"), std::filesystem::create_directories(folder / ".git");
    const auto make = [&](const char* file, const std::vector<std::string>& lines) { MapEditor e; const Answer a = e.run(lines); Flaws f; check(a.ok && e.map().save((folder / file).string(), f), std::string(file) + ": " + a.said); };
    make("vila.mapa.toml", {"nomear nome=\"Vila\"", "passagem numero=\"porta\" em=[3, 4] para=\"casas/ferreiro.mapa.toml\" chega=[2, 7] olha=\"cima\""});
    make("casas/ferreiro.mapa.toml", {"pai mapa=\"vila.mapa.toml\"", "limites area=[0, 0, 9, 7]", "passagem numero=\"saida\" em=[2, 8] para=\"vila.mapa.toml\" chega=[3, 5] olha=\"baixo\""});
    make("porao.mapa.toml", {"pai mapa=\"casas/ferreiro.mapa.toml\""});
    make(".git/velho.mapa.toml", {"nomear nome=\"Não conta\""});
    MapTree t = MapTree::load(folder.string());
    const std::vector<MapTree::Line> want{{"vila.mapa.toml", 0}, {"casas/ferreiro.mapa.toml", 1}, {"porao.mapa.toml", 2}};
    check(t.lines() == want && t.flaws().empty(), "a árvore sai do pai que cada mapa diz, e as passagens conferem");
    const Passage* door = t.maps.at("vila.mapa.toml").passage_at(3, 4);
    check(door && door->to == "casas/ferreiro.mapa.toml" && door->x == 2 && door->y == 7 && door->facing == Up && !t.maps.at("vila.mapa.toml").passage_at(3, 5), "a passagem diz o mapa, o lugar e para onde se chega olhando");

    t.maps.at("vila.mapa.toml").passages.at("porta").y = 8, t.maps.at("porao.mapa.toml").passages["alçapao"] = {{0, 0, 0, 0}, "torre.mapa.toml", 0, 0, -1}, t.maps.at("vila.mapa.toml").parent = "porao.mapa.toml";
    const auto wrong = t.flaws();
    const auto says = [&](const char* what) { return std::any_of(wrong.begin(), wrong.end(), [&](const std::string& w) { return w.find(what) != w.npos; }); };
    check(says("chega em [2, 8], fora do tamanho de casas/ferreiro.mapa.toml") && says("leva a torre.mapa.toml, que não está no projeto") && says("vila.mapa.toml: ele fica dentro de si mesmo") && t.lines().size() == 3, "passagem para fora, mapa que não há e círculo na árvore são ditos, e todos os mapas aparecem");

    // O que tem nome de mapa e não é um: uma fila, que ninguém escreve e se leria para sempre, e um arquivo enorme.
    check(mkfifo((folder / "fila.mapa.toml").c_str(), 0600) == 0, "a fila de prova");
    std::ofstream(folder / "enorme.mapa.toml").put(' '), std::filesystem::resize_file(folder / "enorme.mapa.toml", MapTree::MostBytes + 1);
    t = MapTree::load(folder.string());
    std::sort(t.unread.begin(), t.unread.end());
    check(t.maps.size() == 3 && t.unread == std::vector<std::string>{"enorme.mapa.toml: passa de 64 MB, e a árvore não o leu", "fila.mapa.toml: não é um arquivo comum"}, "fila e arquivo enorme são ditos, e não travam a árvore");
    t.maps.at("porao.mapa.toml").passages["escada"] = {{0, 0, 0, 0}, "enorme.mapa.toml", 0, 0, -1}, t.maps.at("casas/ferreiro.mapa.toml").parent = "enorme.mapa.toml";
    const auto big = t.flaws();
    const auto told = [&](const std::string& what) { return std::find(big.begin(), big.end(), what) != big.end(); };
    check(told("porao.mapa.toml, passagem.escada: leva a enorme.mapa.toml, que não foi lido: passa de 64 MB, e a árvore não o leu") && told("casas/ferreiro.mapa.toml: o pai, enorme.mapa.toml, não foi lido: passa de 64 MB, e a árvore não o leu"), "de quem aponta para um mapa que não se leu, diz por que não se leu");

    // Um mapa que é atalho: para dentro do projeto, serve; para fora dele, não.
    const auto away = std::filesystem::path(folder.string() + "-fora.mapa.toml");
    std::filesystem::copy_file(folder / "vila.mapa.toml", away), std::filesystem::create_symlink(away, folder / "fora.mapa.toml"), std::filesystem::create_symlink("vila.mapa.toml", folder / "perto.mapa.toml");
    t = MapTree::load(folder.string());
    check(t.maps.contains("perto.mapa.toml") && !t.maps.contains("fora.mapa.toml") && std::find(t.unread.begin(), t.unread.end(), "fora.mapa.toml: é um atalho para fora da pasta do projeto") != t.unread.end(), "o mapa que é atalho para fora da pasta não se lê, e a árvore diz");
    std::filesystem::remove(away);
    std::filesystem::remove_all(folder);

    TileMap crowd;
    for (size_t i = 0; i < MostPassages; i++) crowd.passages["p" + std::to_string(i)].from = {0, 0, 0, 0};
    const size_t clashes = crowd.flaws().size();
    crowd.passages["demais"].from = {5, 5, 5, 5};
    check(clashes == MostPassages - 1 && crowd.flaws().size() == 1 && crowd.flaws()[0].say().find("1001 passagens, e cabem 1000") != std::string::npos, "passagens têm teto, e cada uma se queixa de uma só: " + std::to_string(clashes));

    MapTree ring;                                           // a e b em círculo, e c pendurado nele, por fora
    ring.maps["a"].parent = "b", ring.maps["b"].parent = "a", ring.maps["c"].parent = "a";
    check(ring.flaws().size() == 2 && ring.lines().size() == 3 && ring.within("c", "b") && ring.within("a", "a") && !ring.within("a", "c") && !ring.within("nenhum", "a"), "quem anda pela árvore não fica preso num círculo de que não faz parte");
}
static void file() {
    const std::string top = "[mapa]\nformato = 1\n\n";       // três linhas
    struct Case { std::string text; int line; const char* says; };
    const Case cases[] = {{top + "[azulejo.3]\nfecha = [\"norte\"]\n", 5, "azulejo.3, fecha: é uma lista com os lados fechados"}, {top + "[azulejo.03]\ndano = 1\n", 4, "aqui vai uma linha só com"}, {top + "[azulejo.3]\nsolido = true\n", 5, "o azulejo tem fecha, dano"},
                          {top + "[azulejo.3]\ndano = -2\n", 5, "azulejo.3, dano: vai de 0 a 999999"}, {top + "[regiao.0]\n", 4, "aqui vai uma linha só com"}, {top + "[regiao.2]\nencontros = [1]\n", 5, "é uma lista de nomes"}, {top + "[regioes]\ny0.x0 = [5]\n", 4, "há lugares da região 5, e não há [regiao.5]"},
                          {top + "[regiao.5]\n[regioes]\ny0.x0 = [0, 5]\n", 6, "números inteiros de 1 a 999"}, {top + "[regioes]\nnome = \"x\"\n", 5, "aqui só vão as fileiras das regiões"}, {top + "[passagem.a]\nem = [1, 1]\n", 4, "passagem.a, chega: falta chega"}, {top + "[passagem.a]\nem = [1, 1]\nate = [0, 1]\nchega = [0, 0]\n", 5, "passagem.a, em: é [x, y], e ate é o outro canto"},
                          {top + "[passagem.a]\nem = [1, 1]\nchega = [0, 0]\n[passagem.b]\nem = [0, 1]\nate = [2, 1]\nchega = [0, 0]\n", 8, "passagem.b, em: um lugar dela já é da passagem a"}, {"[mapa]\nformato = 1\nvolta = [\"x\"]\n", 3, "precisa dizer o tamanho"}, {"[mapa]\nformato = 1\narea = [0, 0, 3]\n", 3, "mapa, area: é [x, y, x, y]"},
                          {"[mapa]\nformato = 1\npai = \"../x.mapa.toml\"\n", 3, "mapa, pai: é o caminho de um mapa"}, {top + "[camada.a]\nparalaxe = [1, 11]\n", 5, "camada.a, paralaxe: cada número vai de 0 a 10"}};
    for (const Case& c : cases) {
        Flaws f;
        const auto m = TileMap::read(c.text, f);
        const std::string said = f.empty() ? "aceito" : f[0].say();
        check(!m && f[0].line == c.line && said.find(c.says) != std::string::npos, std::string(c.says) + " → " + said);
    }
}
static void script() {
    TileMap m = room().map();
    MapEditor e(m);
    check(e.run({"regiao numero=2 encontros=[\"lobo\"]", "marcar em=[0, 5] regiao=2", "passagem numero=\"porta\" em=[7, 0] para=\"casa.mapa.toml\" chega=[5, 9] olha=\"cima\"", "passagem numero=\"furo\" em=[7, 1] chega=[0, 0]"}).ok, "o mapa do script");
    m = e.map();
    const auto s = lua_script(map_questions(m));
    const char* text = R"(assert(posso_ir({0, 0}, {1, 0}) and not posso_ir({2, 1}, {3, 1}) and not posso_ir{de = {1, 2}, ate = {1, 3}})
assert(no_lugar({5, 1}, "dano") == 10 and no_lugar({5, 1}, "marca") == "quente" and no_lugar({0, 0}, "marca") == nil)
assert(no_lugar({4, 3}, "balcao") and no_lugar({6, 3}, "escada") and no_lugar({1, 3}, "fecha")[1] == "cima")
assert(a_frente({4, 4}, "cima")[2] == 2)
assert(regiao_em({0, 5}) == 2 and regiao_em({1, 5}) == nil and encontros(2)[1] == "lobo" and #encontros(7) == 0)
assert(passagem_em({7, 0}, "para") == "casa.mapa.toml" and passagem_em({7, 0}, "chega")[2] == 9 and passagem_em({7, 0}, "olha") == "cima")
assert(passagem_em({6, 0}, "para") == nil and passagem_em({7, 1}, "para") == "" and passagem_em({7, 1}, "olha") == nil)
local ok, why = pcall(posso_ir, {0, 0}, {1.5, 0})
assert(not ok and why:find("posso_ir: ate: é {x, y}", 1, true), why)
ok, why = pcall(no_lugar, {0, 0}, "cor")
assert(not ok and why:find("no_lugar: campo: é", 1, true), why)
function trocou() return assert(not posso_ir({0, 0}, {1, 0})) end
)";
    check(s->load(text, "andar.lua"), "o script pergunta ao mapa" + (s->error() ? ": " + s->error()->say() : ""));
    e.run("propriedade azulejo=1 fecha=[\"direita\"]"), m = e.map();
    check(s->send("trocou"), "e a resposta é a do mapa de agora" + (s->error() ? ": " + s->error()->say() : ""));
}

// O que a física recebe: os mesmos lugares que `solid` responde, e os que o jogo escolher.
static void blocks() {
    MapEditor e;
    const Answer a = e.run({"folha colunas=16", "terreno numero=\"muro\" regra=\"um\" primeiro=16 solido=true", "camada numero=\"chao\"", "camada numero=\"cima\"", "camada numero=\"fundo\" paralaxe=[0.5, 1]",
                            "propriedade azulejo=1 fecha=[\"cima\", \"direita\", \"baixo\", \"esquerda\"]", "propriedade azulejo=2 fecha=[\"cima\", \"baixo\"]", "propriedade azulejo=3 fecha=[\"direita\", \"esquerda\"]", "propriedade azulejo=4 fecha=[\"cima\"]",
                            "pintar camada=\"chao\" em=[0, 0] terreno=\"muro\"", "pintar camada=\"chao\" em=[1, 0] azulejo=1", "pintar camada=\"chao\" em=[2, 0] azulejo=2", "pintar camada=\"cima\" em=[2, 0] azulejo=3", "pintar camada=\"chao\" em=[3, 0] azulejo=2",
                            "pintar camada=\"chao\" em=[4, 0] azulejo=4", "pintar camada=\"fundo\" em=[5, 0] terreno=\"muro\"", "pintar camada=\"chao\" em=[0, 9] terreno=\"muro\""});
    check(a.ok, "o mapa dos retângulos: " + a.said);
    const TileMap& m = e.map();
    const auto some = m.solid_blocks();
    check(some == std::vector<Cells>{{0, 0, 2, 0}, {0, 9, 0, 9}}, "entram o terreno sólido, o azulejo fechado dos quatro e o que duas camadas fecham juntas; o fundo e o meio fechado, não: " + std::to_string(some.size()));
    check(m.blocks([&](int tile) { return unsigned(m.rules_of(tile).shut); }, [](unsigned shut) { return shut == 1; }) == std::vector<Cells>{{4, 0, 4, 0}}, "e quem chama escolhe outros lados");
    TileMap round = m;
    round.area = {0, 0, 4, 4}, round.loops_y = true;
    check(round.solid_blocks() == std::vector<Cells>{{0, 0, 2, 0}} && !round.solid(0, 9), "no mapa que dá a volta, o que ficou fora do tamanho não conta, como nas perguntas");
}

int main() {
    walking(), blocks(), undoing(), zones(), around(), ceiling(), seam(), depth(), tree(), file(), script();
    printf("%d conferências, %d erro(s)\n", done, errors);
    return errors ? 1 : 0;
}
