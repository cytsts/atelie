// SPDX-License-Identifier: MIT
// O mapa de azulejos, só com números: a grade que cresce para qualquer lado, pintar, apagar, o balde, a borda que se acerta sozinha, o desfazer
// de cada operação, o arquivo em que um azulejo é uma linha, e o que a câmera vê de um mapa grande.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <random>
#include <set>
#include <tuple>

#include "atelie/image.h"
#include "atelie/tilemap_commands.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static double now_ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static std::vector<std::string> lines(const std::string& s) {
    std::vector<std::string> v;
    for (size_t at = 0; at < s.size();) { const size_t end = std::min(s.find('\n', at), s.size()); v.push_back(s.substr(at, end - at)), at = end + 1; }
    return v;
}
// As linhas que só um dos dois textos tem, como o git as mostraria: as que saíram e as que entraram.
static std::pair<std::vector<std::string>, std::vector<std::string>> changed(const std::string& a, const std::string& b) {
    const auto x = lines(a), y = lines(b);
    const std::multiset<std::string> before(x.begin(), x.end()), after(y.begin(), y.end());
    std::pair<std::vector<std::string>, std::vector<std::string>> out;
    std::set_difference(before.begin(), before.end(), after.begin(), after.end(), std::back_inserter(out.first));
    std::set_difference(after.begin(), after.end(), before.begin(), before.end(), std::back_inserter(out.second));
    return out;
}

// Grama com a regra dos 8 vizinhos, muro com a dos 4 lados, e uma pedra solta. O azulejo 70 não é de terreno nenhum.
constexpr int Grass = 1, Wall = 48, Rock = 64, Plain = 70;
static TileMap fresh() {
    TileMap m;
    m.tiles = {"arte/chao.png", 16, 16, 16, 0, 0};
    m.terrains["grama"] = {"Grama", Terrain::Around, Grass};
    m.terrains["muro"] = {"Muro", Terrain::Sides, Wall, true};
    m.terrains["pedra"] = {"", Terrain::One, Rock};
    m.layers["chao"].name = "Chão";
    m.layers["cima"].order = 1;
    return m;
}
// A conta da borda feita do jeito mais simples, lugar por lugar, para comparar: cada azulejo de terreno é o que os vizinhos dele pedem.
static bool mended(const TileMap& m, const std::string& id) {
    const TileLayer& layer = m.layers.at(id);
    const Cells all = m.bounds();
    constexpr int around[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
    for (int y = all.y0; y <= all.y1; y++) for (int x = all.x0; x <= all.x1; x++) {
        const Terrain* t = m.terrain_of(layer.at(x, y));
        if (!t) continue;
        bool same[8];
        for (int k = 0; k < 8; k++) same[k] = t->has(layer.at(x + around[k][0], y + around[k][1]));
        int want = t->first;
        if (t->rule == Terrain::Sides) want += same[0] + 2 * same[2] + 4 * same[4] + 8 * same[6];
        if (t->rule == Terrain::Around) {
            unsigned mask = 0;
            for (int k = 0; k < 8; k++) if (same[k] && (k % 2 == 0 || (same[k - 1] && same[(k + 1) % 8]))) mask |= 1u << k;
            want += around_index(mask);
        }
        if (layer.at(x, y) != want) return false;
    }
    return true;
}

static void grid() {
    TileLayer a, b;
    check(a.at(0, 0) == NoTile && a.at(-500, 900) == NoTile && a.chunks().empty(), "a camada nova é vazia em todo lugar");
    const std::pair<int, int> places[] = {{0, 0}, {15, 15}, {16, 0}, {-1, -1}, {-16, -17}, {-17, 40}, {1000, -1000}, {-999999, 999999}, {-MapReach, MapReach - 1}};
    int k = 0;
    for (const auto& [x, y] : places) check(a.set(x, y, k++) && a.at(x, y) == k - 1, "o lugar " + std::to_string(x) + " " + std::to_string(y) + " guarda o azulejo");
    k = 0;
    bool kept = true;
    for (const auto& [x, y] : places) kept = kept && a.at(x, y) == k++;
    check(kept && a.at(-2, -1) == NoTile && a.at(16, 1) == NoTile && a.at(-15, -17) == NoTile, "crescer para um lado não mexe no que já estava, nem nos vizinhos");
    check(a.chunks().size() == 7, "só existem os pedaços que têm azulejo: " + std::to_string(a.chunks().size()));
    check(!a.set(MapReach, 0, 1) && !a.set(0, -MapReach - 1, 1) && !a.set(0, 0, MostTile + 1) && !a.set(0, 0, -2) && a.at(0, 0) == 0, "lugar e azulejo fora do alcance são recusados");
    int was = 0;
    check(!a.set(5, 5, NoTile) && !a.set(0, 0, 0) && a.set(0, 0, 9, &was) && was == 0, "escrever o que já está não conta como mudança");
    for (auto i = std::rbegin(places); i != std::rend(places); ++i) b.set(i->first, i->second, int(std::rend(places) - i) - 1);
    b.set(0, 0, 9), b.set(300, 300, 4), b.set(300, 300, NoTile);
    check(a == b && b.chunks().size() == 7, "dois mapas com os mesmos azulejos são iguais, em qualquer ordem de pintura, e o pedaço esvaziado some");

    TileMap m = fresh();
    check(m.bounds().empty() && m.bounds().count() == 0, "o mapa vazio não tem tamanho");
    m.paint("chao", {-3, 7, -3, 7}, Plain), m.paint("cima", {40, -20, 41, -20}, Plain);
    check(m.bounds() == Cells{-3, -20, 41, 7}, "o tamanho do mapa é o menor retângulo que guarda todas as camadas");
}

static void borders() {
    std::set<int> seen;
    bool back = true, corners = true;
    for (unsigned n = 0; n < 256; n++) seen.insert(around_index(n)), back = back && around_index(around_mask(around_index(n))) == around_index(n);
    for (unsigned n = 0; n < 256; n++) if (!(n & 1) || !(n & 4)) corners = corners && around_index(n) == around_index(n & ~2u);
    check(seen.size() == 47 && *seen.begin() == 0 && *seen.rbegin() == 46 && back, "os 256 jeitos de ter vizinhos dão 47 azulejos diferentes");
    check(corners && around_index(1 | 4) != around_index(1 | 2 | 4), "o canto só conta quando os dois lados dele são do terreno");
    check(around_index(0) == 0 && around_index(255) == 46 && around_mask(46) == 255 && around_mask(0) == 0, "sozinho é o primeiro do grupo, e cercado, o último");
    check(sides_index(1) == 1 && sides_index(4) == 2 && sides_index(16) == 4 && sides_index(64) == 8 && sides_index(255) == 15 && sides_index(2 | 8 | 32 | 128) == 0, "na regra dos lados, em cima vale 1, à direita 2, embaixo 4 e à esquerda 8");

    TileMap m = fresh();
    const TileLayer& up = m.layers.at("cima");
    const TileLayer& ground = m.layers.at("chao");
    check(m.paint_terrain("cima", {0, 0, 0, 0}, "muro") == 1 && up.at(0, 0) == Wall, "um muro sozinho é o azulejo sem vizinho");
    check(m.paint_terrain("cima", {1, 0, 1, 0}, "muro") == 2 && up.at(0, 0) == Wall + 2 && up.at(1, 0) == Wall + 8, "pintar ao lado reacerta o vizinho");
    m.paint_terrain("cima", {2, 0, 2, 0}, "muro"), m.paint_terrain("cima", {1, 1, 1, 1}, "muro");
    check(up.at(0, 0) == Wall + 2 && up.at(1, 0) == Wall + 2 + 4 + 8 && up.at(2, 0) == Wall + 8 && up.at(1, 1) == Wall + 1, "cada muro liga para os lados em que há outro");
    check(m.erase("cima", {1, 0, 1, 0}) == 4 && up.at(1, 0) == NoTile && up.at(0, 0) == Wall && up.at(2, 0) == Wall && up.at(1, 1) == Wall, "apagar o do meio solta os três em volta");
    m.paint_terrain("cima", {1, 0, 1, 0}, "muro");
    check(m.paint("cima", {1, 0, 1, 0}, Plain) == 4 && up.at(1, 0) == Plain && up.at(0, 0) == Wall && up.at(1, 1) == Wall, "pôr outro azulejo no lugar também");

    check(m.paint_terrain("chao", {2, 2, 4, 4}, "grama") == 9 && mended(m, "chao"), "um retângulo de grama sai com a borda certa");
    check(ground.at(3, 3) == Grass + 46 && ground.at(2, 2) == Grass + around_index(4 | 8 | 16) && ground.at(3, 2) == Grass + around_index(4 | 8 | 16 | 32 | 64) && ground.at(4, 4) == Grass + around_index(1 | 64 | 128), "o meio é o cercado, e cada beira olha os vizinhos que tem");
    m.paint_terrain("chao", {5, 5, 5, 5}, "grama");
    check(ground.at(4, 4) == Grass + around_index(1 | 64 | 128) && ground.at(5, 5) == Grass, "quem só encosta pelo canto não muda a borda");
    m.paint_terrain("chao", {5, 4, 5, 4}, "grama");
    check(mended(m, "chao") && ground.at(4, 4) == Grass + around_index(1 | 4 | 64 | 128) && ground.at(5, 5) == Grass + around_index(1), "pintar um lugar reacerta os oito vizinhos");
    m.erase("chao", {3, 3, 3, 3});
    check(mended(m, "chao") && ground.at(3, 3) == NoTile && ground.at(2, 2) == Grass + around_index(4 | 16), "um buraco no meio acerta a borda de dentro");

    m.paint_terrain("chao", {6, 4, 7, 4}, "muro");
    check(mended(m, "chao") && ground.at(6, 4) == Wall + 2 && ground.at(5, 4) == Grass + around_index(16 | 64), "terrenos diferentes não se ligam um ao outro");
    check(m.paint_terrain("chao", {9, 9, 10, 9}, "pedra") == 2 && ground.at(9, 9) == Rock && ground.at(10, 9) == Rock, "o terreno de um azulejo só é sempre o mesmo");

    // O que a pessoa pôs à mão, longe do que foi pintado, fica como ela deixou.
    m.paint("chao", {20, 20, 20, 20}, Grass + 46), m.paint("chao", {30, 2, 30, 2}, Wall + 15);
    m.paint_terrain("chao", {22, 20, 22, 20}, "grama"), m.paint("chao", {2, 2, 2, 2}, Plain);
    check(ground.at(20, 20) == Grass + 46 && ground.at(30, 2) == Wall + 15, "o azulejo posto à mão só muda quando se pinta ao lado dele");
    m.paint_terrain("chao", {21, 20, 21, 20}, "grama");
    check(ground.at(20, 20) == Grass + around_index(4), "e então ele entra na conta");

    TileMap other = fresh();
    check(other.paint_terrain("nada", {0, 0, 1, 1}, "grama") == 0 && other.paint_terrain("chao", {0, 0, 1, 1}, "areia") == 0 && other.paint("chao", {0, 0, 3000, 3000}, 1) == 0 && other.paint("chao", {5, 5, 4, 4}, 1) == 0 && other == fresh(),
          "camada ou terreno que não há, retângulo vazio e retângulo grande demais não mudam nada");
    check(m.terrain_of(Grass + 46) == &m.terrains.at("grama") && m.terrain_of(Wall) == &m.terrains.at("muro") && !m.terrain_of(Plain) && !m.terrain_of(NoTile) && !m.terrain_of(0), "cada azulejo sabe de que terreno é");
}

static void bucket() {
    TileMap m = fresh();
    struct { const TileMap& map; int at(int x, int y) const { return map.layers.at("chao").at(x, y); } } ground{m};
    // Um cercado de muro de 7 × 5, com 5 × 3 lugares vazios dentro, num mapa que vai além dele.
    m.paint("chao", {-4, -4, 12, 10}, Plain), m.erase("chao", {-3, -3, 11, 9});
    m.paint_terrain("chao", {0, 0, 6, 4}, "muro"), m.erase("chao", {1, 1, 5, 3});
    const TileMap fenced = m;
    check(m.fill("chao", 3, 2, 80) == 15, "o balde troca a área fechada inteira");
    bool inside = true, outside = true;
    for (int y = -4; y <= 10; y++) for (int x = -4; x <= 12; x++) {
        if (x >= 1 && x <= 5 && y >= 1 && y <= 3) inside = inside && ground.at(x, y) == 80;
        else outside = outside && ground.at(x, y) == fenced.layers.at("chao").at(x, y);
    }
    check(inside && outside, "e não passa do muro");
    check(m.fill("chao", 3, 2, 80) == 0 && m.fill("chao", 40, 40, 80) == 0 && m.fill("nada", 3, 2, 80) == 0, "a mesma tinta, fora do mapa ou numa camada que não há: nada muda");

    m = fenced;
    check(m.fill_terrain("chao", 1, 1, "grama") == 15 && mended(m, "chao") && ground.at(3, 2) == Grass + 46 && ground.at(1, 1) == Grass + around_index(4 | 8 | 16), "com terreno, o balde já deixa a borda certa");
    check(m.fill("chao", 5, 3, Plain) == 15 && ground.at(1, 1) == Plain && ground.at(3, 2) == Plain, "numa área de terreno, o balde leva todas as bordas dele");
    check(m.fill_terrain("chao", 0, 0, "grama") == 20 && mended(m, "chao") && ground.at(3, 2) == Plain && ground.at(3, 0) == Grass + around_index(4 | 64), "e troca um muro inteiro por outro terreno");
    check(m.fill_terrain("chao", 0, 0, "areia") == 0, "com um terreno que não há, nada");

    // O balde anda só pelos lados: dois quartos que se tocam pelo canto não vazam um no outro.
    m = fresh();
    m.paint("chao", {0, 0, 3, 3}, Plain), m.erase("chao", {0, 0, 1, 1}), m.erase("chao", {2, 2, 3, 3});
    check(m.fill("chao", 0, 0, 81) == 4 && ground.at(1, 1) == 81 && ground.at(2, 2) == NoTile, "pelo canto o balde não passa");
    // Do lado de fora do cercado, o vazio vai até a beira do mapa, e para nela.
    m = fenced;
    check(m.fill("chao", -3, -3, 82) == 15 * 13 - 35 && ground.at(11, 9) == 82 && ground.at(12, 10) == Plain && ground.at(3, 2) == NoTile && m.bounds() == fenced.bounds(), "solto no vazio, o balde enche até a beira do mapa e para");
}

static void commands() {
    MapEditor e;
    const auto does = [&](const std::string& line) { const Answer a = e.run(line); if (!a.ok) check(false, line + " → " + a.said); return a.said; };
    does("folha arquivo=\"arte/chao.png\" colunas=16"), does("terreno numero=\"grama\" regra=\"vizinhos\" primeiro=1 nome=\"Grama\""), does("terreno numero=\"muro\" regra=\"lados\" primeiro=48 nome=\"Muro\" solido=true");
    does("terreno numero=\"pedra\" regra=\"um\" primeiro=64"), does("camada numero=\"chao\" nome=\"Chão\""), does("camada numero=\"cima\" ordem=1");
    check(e.map() == fresh(), "a folha, os terrenos e as camadas se fazem por comando");
    check(e.undo() == "camada numero=\"cima\" ordem=1" && !e.map().layers.contains("cima") && e.redo() == "camada numero=\"cima\" ordem=1" && e.map() == fresh(), "e se desfazem");

    // Cada operação, desfeita, devolve o mapa idêntico; refeita, também.
    const std::pair<const char*, const char*> steps[] = {
        {"pintar camada=\"chao\" em=[-4, -4] ate=[12, 10] azulejo=70", "255"},
        {"apagar camada=\"chao\" em=[11, 9] ate=[-3, -3]", "195"},
        {"pintar camada=\"chao\" em=[0, 0] ate=[6, 4] terreno=\"muro\"", "35"},
        {"apagar camada=\"chao\" em=[1, 1] ate=[5, 3]", "31"},
        {"preencher camada=\"chao\" em=[3, 2] terreno=\"grama\"", "15"},
        {"pintar camada=\"chao\" em=[3, 2] azulejo=70", "9"},
        {"apagar camada=\"chao\" em=[6, 2]", "3"},
        {"preencher camada=\"chao\" em=[-3, -3] azulejo=80", "161"},
        {"pintar camada=\"cima\" em=[-40, 33] terreno=\"pedra\"", "1"},
        {"terreno numero=\"muro\" solido=false", "0"},
        {"camada numero=\"cima\" visivel=false nome=\"Por cima\"", "0"},
        {"folha azulejo=[32, 24] beira=1 espaco=2", "0"},
        {"nomear nome=\"Cercado\"", "0"},
        {"anotar nota=\"o portão fica\\nà direita\"", "0"},
    };
    std::vector<TileMap> was{e.map()};
    for (const auto& [line, said] : steps) check(does(line) == said, std::string(line) + " diz quantos lugares mudaram: " + said), was.push_back(e.map());
    check(mended(e.map(), "chao") && e.map().layers.at("chao").at(6, 2) == 80 && e.map().layers.at("chao").at(6, 1) == Wall + 1 && e.map().name == "Cercado" && e.map().tiles.height == 24 && !e.map().terrains.at("muro").solid, "os comandos fazem o mesmo que as funções");
    bool undone = true, redone = true;
    for (size_t i = std::size(steps); i-- > 0;) undone = undone && e.undo() == steps[i].first && e.map() == was[i] && e.map().write() == was[i].write();
    check(undone && e.map() == fresh(), "desfazer devolve o mapa idêntico, passo por passo");
    for (size_t i = 0; i < std::size(steps); i++) redone = redone && e.redo() == steps[i].first && e.map() == was[i + 1];
    check(redone && e.redo().empty(), "e refazer também");

    // Vários de uma vez valem todos ou nenhum, e um desfazer tira todos.
    const TileMap before = e.map();
    check(e.run(std::vector<std::string>{"camada numero=\"flores\" ordem=2", "pintar camada=\"flores\" em=[0, 0] ate=[3, 0] azulejo=80", "pintar camada=\"chao\" em=[8, 8] terreno=\"grama\""}).said == "5" && e.map().layers.at("flores").at(3, 0) == 80, "vários comandos juntos");
    const TileMap many = e.map();
    check(!e.undo().empty() && e.map() == before && !e.redo().empty() && e.map() == many && !e.undo().empty(), "um desfazer tira todos, com a camada que eles criaram");
    const Answer half = e.run(std::vector<std::string>{"camada numero=\"flores\"", "pintar camada=\"flores\" em=[0, 0] azulejo=80", "pintar camada=\"chao\" em=[8, 8] ate=[9, 9] terreno=\"grama\"", "pintar camada=\"ceu\" em=[0, 0] azulejo=1"});
    check(!half.ok && half.said == "comando 4, pintar: camada: não há a camada ceu" && e.map() == before, "se um falha, nenhum vale: " + half.said);
    check(e.run("pintar camada=\"chao\" em=[3, 2] azulejo=70").said == "0" && e.run("camada numero=\"chao\" nome=\"Chão\"").ok && e.undo() == steps[std::size(steps) - 1].first, "o que não muda nada não vira passo");
    check(e.run("apagar camada=\"chao\" em=[0, 0]").ok && e.redo().empty(), "um comando novo depois de desfazer toma o lugar do que se podia refazer");

    const TileMap kept = e.map();
    const std::pair<const char*, const char*> refused[] = {
        {"voar camada=\"chao\"", "não há o comando voar. Há pintar, apagar, preencher, camada, terreno, folha, nomear, anotar"},
        {"pintar em=[0, 0] azulejo=1", "pintar: falta camada, a camada, pelo número fixo dela"},
        {"pintar camada=\"chao\" azulejo=1", "pintar: falta em, o lugar na grade"},
        {"pintar camada=\"chao\" em=[0, 0]", "pintar: diga azulejo ou terreno, um dos dois"},
        {"pintar camada=\"chao\" em=[0, 0] azulejo=1 terreno=\"grama\"", "pintar: diga azulejo ou terreno, um dos dois"},
        {"pintar camada=\"chao\" em=[0, 0] azulejo=1 forte=true", "pintar: não usa forte"},
        {"pintar camada=\"ceu\" em=[0, 0] azulejo=1", "pintar: camada: não há a camada ceu"},
        {"pintar camada=\"chao\" em=[0, 0] terreno=\"areia\"", "pintar: terreno: não há o terreno areia"},
        {"pintar camada=\"chao\" em=[0, 0] azulejo=1.5", "pintar: azulejo: é um número inteiro, sem vírgula"},
        {"pintar camada=\"chao\" em=[0, 0] azulejo=-1", "pintar: azulejo: -1 passa do limite, que vai de 0 a 999999"},
        {"pintar camada=\"chao\" em=[0, 0] azulejo=1000000", "pintar: azulejo: 1000000 passa do limite"},
        {"pintar camada=\"chao\" em=[0, 0.5] azulejo=1", "pintar: em: é [x, y], o lugar na grade, com números inteiros"},
        {"pintar camada=\"chao\" em=[0, 0, 0] azulejo=1", "pintar: em: é [x, y]"},
        {"pintar camada=\"chao\" em=3 azulejo=1", "pintar: em: é [x, y]"},
        {"pintar camada=\"chao\" em=[0, 1000000] azulejo=1", "pintar: em: 1000000 passa do limite, que vai de -1000000 a 999999"},
        {"pintar camada=\"chao\" em=[0, 0] ate=[true] azulejo=1", "pintar: ate: "},
        {"pintar camada=\"chao\" em=[0, 0] ate=[1999, 2000] azulejo=1", "pintar: o retângulo é grande demais: são 4002000 lugares, e cabem 4000000 de uma vez"},
        {"apagar camada=\"chao\" em=[0, 0] azulejo=1", "apagar: não usa azulejo"},
        {"preencher camada=\"chao\" em=[500, 0] azulejo=1", "preencher: em: fica fora do mapa, e o balde não teria onde parar"},
        {"preencher camada=\"chao\" em=[0, 0]", "preencher: diga azulejo ou terreno, um dos dois"},
        {"camada numero=\"Chão\"", "camada: camada.Chão: o número tem só minúsculas sem acento"},
        {"camada numero=\"cima\" ordem=1.5", "camada: ordem: é um número inteiro, sem vírgula"},
        {"camada numero=\"cima\" visivel=1", "camada: visivel: é true ou false"},
        {"terreno numero=\"areia\" regra=\"lados\"", "terreno: um terreno novo pede regra e primeiro"},
        {"terreno numero=\"areia\" regra=\"cantos\" primeiro=100", "terreno: regra: é \"um\", \"lados\" ou \"vizinhos\""},
        {"terreno numero=\"areia\" regra=\"lados\" primeiro=40", "terreno: terreno.areia, primeiro: os azulejos de 1 a 47 já são do terreno grama"},
        {"terreno numero=\"grama\" primeiro=20", "terreno: terreno.muro, primeiro: os azulejos de 20 a 66 já são do terreno grama"},
        {"terreno numero=\"areia\" regra=\"vizinhos\" primeiro=999990", "terreno: terreno.areia, primeiro: vai de 0 a 999953: o grupo tem 47 azulejos seguidos"},
        {"folha", "folha: diga o que muda"},
        {"folha azulejo=[16]", "folha: azulejo: é [largura, altura]"},
        {"folha azulejo=[16, 0]", "folha: azulejo: 0 passa do limite, que vai de 1 a 4096"},
        {"folha arquivo=\"../fora.png\"", "folha: mapa, folha.arquivo: é o caminho da folha a partir da pasta do projeto"},
        {"folha colunas=0", "folha: colunas: 0 passa do limite"},
        {"nomear nome=3", "nomear: nome: é um \"texto\""},
        {"pintar camada=\"chao\" em=[0, 0] azulejo=", "pintar: azulejo: "},
        {"pintar camada=\"chao\" camada=\"cima\" em=[0, 0] azulejo=1", "pintar: camada veio duas vezes"},
    };
    for (const auto& [line, why] : refused) {
        const Answer a = e.run(line);
        check(!a.ok && a.said.starts_with(why), std::string(line) + " → " + a.said);
    }
    check(e.map() == kept && e.map().write() == kept.write() && e.undo() == "apagar camada=\"chao\" em=[0, 0]", "o que é recusado não muda nada, nem vira passo");

    // Muitas pinturas ao acaso: a borda fica sempre certa, e desfazer tudo volta ao começo.
    MapEditor wild(fresh());
    std::mt19937 dice(7);
    const auto roll = [&](int least, int most) { return std::uniform_int_distribution<int>(least, most)(dice); };
    std::vector<TileMap> passed{wild.map()};
    bool right = true;
    for (int i = 0; i < 400; i++) {
        const int x = roll(-20, 20), y = roll(-20, 20), kind = roll(0, 9);
        const std::string at = " camada=\"chao\" em=[" + std::to_string(x) + ", " + std::to_string(y) + "]", to = " ate=[" + std::to_string(x + roll(-5, 5)) + ", " + std::to_string(y + roll(-5, 5)) + "]";
        const char* land = kind % 3 == 0 ? "grama" : kind % 3 == 1 ? "muro" : "pedra";
        const Answer a = wild.run(kind < 5 ? "pintar" + at + to + " terreno=\"" + land + "\"" : kind < 7 ? "apagar" + at + to : kind == 7 ? "pintar" + at + to + " azulejo=" + std::to_string(roll(70, 90)) : kind == 8 ? "preencher" + at + " terreno=\"" + land + "\"" : "preencher" + at + " azulejo=" + std::to_string(roll(70, 90)));
        right = right && mended(wild.map(), "chao") && (a.ok || a.said.starts_with("preencher: em: fica fora do mapa"));
        if (a.ok && a.said != "0") passed.push_back(wild.map());
    }
    check(right && passed.size() > 200, "em 400 pinturas ao acaso a borda fica sempre certa");
    bool home = true;
    for (size_t i = passed.size() - 1; i-- > 0;) home = home && !wild.undo().empty() && wild.map() == passed[i];
    check(home && wild.map() == fresh() && wild.undo().empty(), "e desfazer todas volta ao mapa do começo, passo por passo");
}

static void solid() {
    TileMap m = fresh();
    m.paint_terrain("chao", {0, 0, 5, 5}, "grama"), m.paint_terrain("cima", {2, 2, 3, 2}, "muro"), m.paint("cima", {5, 5, 5, 5}, Plain);
    check(m.solid(2, 2) && m.solid(3, 2) && !m.solid(1, 2) && !m.solid(4, 2) && !m.solid(5, 5) && !m.solid(40, 40), "o lugar é sólido quando alguma camada tem ali um terreno sólido");
    m.terrains.at("muro").solid = false;
    check(!m.solid(2, 2), "e quem diz é o tipo de terreno");
    check(m.solid_blocks().empty(), "sem nada sólido, não há retângulo");

    // Juntar: um poço, que é duas paredes sobre um chão largo, passando de um pedaço para outro e por lugares negativos.
    TileMap well = fresh();
    well.paint_terrain("chao", {-20, 5, 20, 6}, "muro"), well.paint_terrain("cima", {-20, 0, -20, 5}, "muro"), well.paint_terrain("chao", {20, 0, 20, 4}, "muro");
    well.paint_terrain("chao", {0, 0, 3, 0}, "grama");
    check(well.solid_blocks() == std::vector<Cells>{{-20, 0, -20, 4}, {20, 0, 20, 4}, {-20, 5, 20, 6}}, "duas paredes e um chão são três retângulos, e a grama não entra");

    // Ao acaso, contra a conta lugar por lugar: cada sólido num retângulo só, nada a mais, e o vizinho do lado sempre no mesmo.
    std::mt19937 dice(7);
    bool whole = true, seamless = true, same = true;
    for (int round = 0; round < 40; round++) {
        TileMap r = fresh();
        for (int i = 0; i < 60; i++) {
            const int x = int(dice() % 40) - 20, y = int(dice() % 40) - 20;
            r.paint_terrain(i % 2 ? "chao" : "cima", {x, y, x + int(dice() % 8), y + int(dice() % 4)}, i % 5 ? "muro" : "grama");
        }
        const auto blocks = r.solid_blocks();
        std::map<std::pair<int, int>, size_t> in;
        for (size_t b = 0; b < blocks.size(); b++) for (int y = blocks[b].y0; y <= blocks[b].y1; y++) for (int x = blocks[b].x0; x <= blocks[b].x1; x++) whole = in.try_emplace({x, y}, b).second && whole;
        for (int y = -25; y < 35; y++) for (int x = -25; x < 35; x++) {
            whole = whole && r.solid(x, y) == in.contains({x, y});
            if (r.solid(x, y) && r.solid(x + 1, y)) seamless = seamless && in[{x, y}] == in[{x + 1, y}];
        }
        Flaws f;
        const auto back = TileMap::read(r.write(), f);
        same = same && back && back->solid_blocks() == blocks;
    }
    check(whole, "os retângulos cobrem os lugares sólidos, só eles e uma vez cada");
    check(seamless, "dois sólidos lado a lado ficam no mesmo retângulo: o chão não tem emenda");
    check(same, "o mapa lido do arquivo dá os mesmos retângulos, na mesma ordem");
}

static void file(const std::string& folder) {
    TileMap m = fresh();
    m.heading = "# SPDX-License-Identifier: MIT\n# Um mapa de teste.\n\n", m.name = "Cercado \"do\" teste", m.note = "o portão fica\nà direita", m.tiles.margin = 1, m.tiles.gap = 2;
    m.layers.at("cima").visible = false;
    m.paint_terrain("chao", {-20, -3, 20, 6}, "grama"), m.paint_terrain("cima", {0, 0, 6, 4}, "muro"), m.erase("cima", {1, 1, 5, 3}), m.paint("chao", {18, 1, 18, 1}, Plain), m.paint("cima", {-1000, 999, -1000, 999}, 3);
    const std::string text = m.write();
    Flaws f;
    const auto back = TileMap::read(text, f);
    check(back && f.empty() && *back == m, "o mapa gravado e lido é o mesmo" + (f.empty() ? std::string() : ": " + f[0].say()));
    check(back && back->write() == text, "e gravar de novo dá o mesmo arquivo, letra por letra");
    const auto all = lines(text);
    const auto has = [&](const std::string& line) { return std::find(all.begin(), all.end(), line) != all.end(); };
    check(text.starts_with("# SPDX-License-Identifier: MIT\n# Um mapa de teste.\n\n[mapa]\nformato = 1\nnome = \"Cercado \\\"do\\\" teste\"\nnota = \"o portão fica\\nà direita\"\nfolha.arquivo = \"arte/chao.png\"\nfolha.azulejo = [16, 16]\nfolha.colunas = 16\nfolha.beira = 1\nfolha.espaco = 2\n\n[terreno.grama]\nnome = \"Grama\"\nregra = \"vizinhos\"\nprimeiro = 1\n\n[terreno.muro]\nnome = \"Muro\"\nregra = \"lados\"\nprimeiro = 48\nsolido = true\n\n[terreno.pedra]\nregra = \"um\"\nprimeiro = 64\n\n[camada.chao]\nnome = \"Chão\"\nordem = 0\ny-3.x-32 = ["), "o arquivo começa pelo mapa, os terrenos e as camadas, em ordem");
    check(has("y0.x0 = [54, 58, 58, 58, 58, 58, 60]") && has("y1.x0 = [53, -1, -1, -1, -1, -1, 53]") && has("y999.x-1008 = [-1, -1, -1, -1, -1, -1, -1, -1, 3]") && has("visivel = false") && has("ordem = 1"), "cada linha é uma fileira de um pedaço de 16, sem o vazio do fim");
    size_t rows = 0, longest = 0;
    for (const std::string& line : all) if (line.starts_with("y")) rows++, longest = std::max(longest, size_t(std::count(line.begin(), line.end(), ',')) + 1);
    check(rows == 10 * 4 + 5 + 1 && longest == 16, "nenhuma linha passa de 16 azulejos: " + std::to_string(rows) + " linhas, a maior com " + std::to_string(longest));

    // O pronto quando: mudar um azulejo muda só a linha dele.
    TileMap one = m;
    one.paint("chao", {18, 1, 18, 1}, Plain + 1);
    auto [gone, came] = changed(text, one.write());
    const auto swapped = [](std::string line, const std::string& from, const std::string& to) { const size_t at = line.find(from); return at == line.npos ? line : line.replace(at, from.size(), to); };
    check(lines(one.write()).size() == all.size() && gone.size() == 1 && came.size() == 1 && gone[0].starts_with("y1.x16 = [") && came[0] != gone[0] && came[0] == swapped(gone[0], ", 70, ", ", 71, "), "mudar um azulejo muda só a linha dele: " + (came.empty() ? "" : gone[0] + " → " + came[0]));
    one = m, one.paint("chao", {-7, 40, -7, 40}, Plain);
    std::tie(gone, came) = changed(text, one.write());
    check(gone.empty() && came.size() == 1 && came[0] == "y40.x-16 = [-1, -1, -1, -1, -1, -1, -1, -1, -1, 70]", "um azulejo num lugar novo põe uma linha, e não mexe nas outras");
    one = m, one.erase("cima", {-1000, 999, -1000, 999});
    std::tie(gone, came) = changed(text, one.write());
    check(gone.size() == 1 && came.empty() && gone[0].starts_with("y999.x-1008 = "), "apagar o único azulejo de uma fileira tira a linha dela");
    one = m, one.paint_terrain("cima", {3, 2, 3, 2}, "muro");
    std::tie(gone, came) = changed(text, one.write());
    check(gone.size() == 1 && came.size() == 1 && came[0] == "y2.x0 = [53, -1, -1, 48, -1, -1, 53]", "um terreno novo longe dos outros também é uma linha só");
    one = m, one.erase("chao", {16, 2, 16, 2});
    std::tie(gone, came) = changed(text, one.write());
    check(gone.size() == 6 && came.size() == 6 && std::all_of(came.begin(), came.end(), [](const std::string& line) { return line.starts_with("y1.x") || line.starts_with("y2.x") || line.starts_with("y3.x"); }), "com a borda acertada, mudam só as linhas do lugar e dos vizinhos dele: " + std::to_string(came.size()));
    one = m, one.layers.at("chao").name = "Gramado";
    std::tie(gone, came) = changed(text, one.write());
    check(gone.size() == 1 && came.size() == 1 && came[0] == "nome = \"Gramado\"", "mudar o nome de uma camada muda uma linha");

    // Escrito à mão: em outra ordem, com espaços, com fileira curta e com vazio sobrando. Lê igual, e grava do jeito de sempre.
    const auto loose = TileMap::read("[camada.b]\n  y0.x0 = [1, 2,  3, -1, -1]\r\nordem=2\ny-1.x-16 = []\n\n[mapa]\nfolha.colunas = 4\n\tformato = 1\n[terreno.t]\nprimeiro = 8\nregra = \"lados\"\n[camada.a]\ny1.x16 = [ 7 ]\ny1.x0 = [6]\n", f);
    check(loose && loose->write() == "[mapa]\nformato = 1\nfolha.azulejo = [16, 16]\nfolha.colunas = 4\nfolha.beira = 0\nfolha.espaco = 0\n\n[terreno.t]\nregra = \"lados\"\nprimeiro = 8\n\n[camada.a]\nordem = 0\ny1.x0 = [6]\ny1.x16 = [7]\n\n[camada.b]\nordem = 2\ny0.x0 = [1, 2, 3]\n", "o arquivo escrito à mão é lido, e gravado do jeito de sempre" + (f.empty() ? std::string() : ": " + f[0].say()));
    check(TileMap::read(TileMap().write(), f) && TileMap().write() == "[mapa]\nformato = 1\nfolha.azulejo = [16, 16]\nfolha.colunas = 1\nfolha.beira = 0\nfolha.espaco = 0\n", "o mapa vazio também se grava e se lê");

    const auto file = load_file(folder + "/ilha.mapa.toml");
    const auto island = TileMap::load(folder + "/ilha.mapa.toml", f);
    check(island && f.empty() && island->write() == std::string(file.begin(), file.end()) && mended(*island, "chao") && island->solid(3, 2) && !island->solid(4, 2), "ilha.mapa.toml volta igual, letra por letra" + (f.empty() ? std::string() : ": " + f[0].say()));

    const std::string tmp = (std::filesystem::temp_directory_path() / ("atelie-mapa-" + std::to_string(std::random_device{}()))).string();
    std::filesystem::create_directories(tmp);
    check(m.save(tmp + "/a.mapa.toml", f) && TileMap::load(tmp + "/a.mapa.toml", f) == m, "gravar e ler do disco");
    TileMap bad = m;
    bad.terrains.at("pedra").first = 50;
    check(!bad.save(tmp + "/a.mapa.toml", f) && f.size() == 1 && f[0].say() == "terreno.pedra, primeiro: os azulejos de 48 a 63 já são do terreno muro" && TileMap::load(tmp + "/a.mapa.toml", f) == m, "mapa com defeito não se grava, e o arquivo de antes fica");
    check(!TileMap::load(tmp + "/nada.mapa.toml", f) && f.size() == 1 && f[0].what.starts_with("não consegui ler"), "arquivo que não há dá erro, e não um mapa vazio");
    std::filesystem::remove_all(tmp);
}

// Arquivo estragado: recusado com a linha e com o que fazer.
static void damaged() {
    const std::string top = "[mapa]\nformato = 1\nfolha.colunas = 4\n\n[terreno.muro]\nregra = \"lados\"\nprimeiro = 8\n\n[camada.chao]\nordem = 0\n";  // dez linhas
    struct Case { std::string text; int line; const char* says; };
    const Case cases[] = {
        {"", 0, "falta a linha [mapa], com formato = 1"},
        {"[camada.chao]\ny0.x0 = [1]\n", 0, "falta a linha [mapa]"},
        {"[mapa]\nfolha.colunas = 4\n", 1, "mapa, formato: falta formato = 1"},
        {"[mapa]\nformato = 2\nnovidade = [[1]]\n", 2, "mapa, formato: foi gravado por um Ateliê mais novo do que este, que lê até o formato 1"},
        {"formato = 1\n[mapa]\n", 1, "formato: antes dos campos vem a linha [mapa]"},
        {"\xEF\xBB\xBF[mapa]\nformato = 1\n", 1, "o arquivo começa com uma marca invisível"},
        {top + "y0.x0 = [1, 2\n", 11, "camada.chao, y0.x0: falta o ] da lista"},
        {top + "y0.x0 = [1, 2]\ny1.x5 = [3]\n", 12, "camada.chao, y1.x5: a fileira se escreve y0.x16 = [1, 2, 3]"},
        {top + "y0.x0 = [1, 2]\ny1.x0 = [3]\ny0.x0 = [4]\n", 13, "camada.chao, y0.x0: o campo já está na linha 11"},
        {top + "y01.x0 = [1]\n", 11, "camada.chao, y01.x0: a fileira se escreve"},
        {top + "y-0.x0 = [1]\n", 11, "camada.chao, y-0.x0: a fileira se escreve"},
        {top + "y0 = [1]\n", 11, "camada.chao, y0: a fileira se escreve"},
        {top + "y0.x0.z = [1]\n", 11, "camada.chao, y0.x0.z: a fileira se escreve"},
        {top + "y0.x1000000 = [1]\n", 11, "camada.chao, y0.x1000000: fica fora do alcance do mapa, que vai de -1000000 a 999999"},
        {top + "y0.x0 = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16]\n", 11, "camada.chao, y0.x0: é uma lista de até 16 azulejos"},
        {top + "y0.x0 = [1, -2]\n", 11, "camada.chao, y0.x0: é uma lista de até 16 azulejos: números inteiros de 0 a 999999, e -1 onde não há nada"},
        {top + "y0.x0 = [1]\ny1.x0 = [1.5]\n", 12, "camada.chao, y1.x0: é uma lista de até 16 azulejos"},
        {top + "y0.x0 = [\"a\"]\n", 11, "camada.chao, y0.x0: é uma lista de até 16 azulejos"},
        {top + "y0.x0 = 3\n", 11, "camada.chao, y0.x0: é uma lista de até 16 azulejos"},
        {top + "y0.x0 = [1] # o canto\n", 11, "camada.chao, y0.x0: comentário aqui se perderia ao gravar"},
        {top + "# o canto\ny0.x0 = [1]\n", 11, "camada.chao: comentário aqui se perderia ao gravar"},
        {top + "<<<<<<< HEAD\ny0.x0 = [1]\n=======\ny0.x0 = [2]\n>>>>>>> outro\n", 11, "camada.chao: sobrou aqui uma briga do git: escolha um dos lados"},
        {top + "cor = \"azul\"\n", 11, "camada.chao, cor: a camada tem nome, ordem, visivel e as fileiras"},
        {top + "ordem = 1\n", 11, "camada.chao, ordem: o campo já está na linha 10"},
        {top + "visivel = 0\n", 11, "camada.chao, visivel: é true ou false"},
        {top + "nome = \"\"\n", 11, "camada.chao, nome: está vazio: tire a linha"},
        {top + "y0.x0 = [1]\nsolto\n", 12, "camada.chao: não entendi a linha"},
        {top + "\n[camada.chao]\ny0.x0 = [1]\n", 12, "camada.chao: já está na linha 9"},
        {top + "\n[camada.Chão]\ny0.x0 = [1]\n", 12, "aqui vai uma linha só com [mapa], [terreno.numero-dele] ou [camada.numero-dela]"},
        {top + "\n[objetos]\n", 12, "aqui vai uma linha só com [mapa]"},
        {top + "\n[camada.cima\n", 12, "aqui vai uma linha só com [mapa]"},
        {top + "\n[terreno.areia]\nprimeiro = 30\n", 12, "terreno.areia, regra: falta regra = \"um\", \"lados\" ou \"vizinhos\""},
        {top + "\n[terreno.areia]\nregra = \"cantos\"\nprimeiro = 30\n", 13, "terreno.areia, regra: é \"um\", \"lados\" ou \"vizinhos\""},
        {top + "\n[terreno.areia]\nregra = \"vizinhos\"\n", 12, "terreno.areia, primeiro: falta primeiro"},
        {top + "\n[terreno.areia]\nregra = \"lados\"\nprimeiro = 20\n", 14, "terreno.areia, primeiro: os azulejos de 8 a 23 já são do terreno muro"},
        {top + "\n[terreno.areia]\nregra = \"lados\"\nprimeiro = 2.5\n", 14, "terreno.areia, primeiro: é um número inteiro, sem vírgula"},
        {top + "\n[terreno.areia]\nregra = \"lados\"\nprimeiro = 30\nsolido = \"sim\"\n", 15, "terreno.areia, solido: é true ou false"},
        {"[mapa]\nformato = 1\nfolha.colunas = 0\n", 3, "mapa, folha.colunas: vai de 1 a 1000000"},
        {"[mapa]\nformato = 1\nfolha.azulejo = [16]\n", 3, "mapa, folha.azulejo: é [largura, altura] de um azulejo"},
        {"[mapa]\nformato = 1\nfolha.azulejo = [16, 5000]\n", 3, "mapa, folha.azulejo: a largura e a altura vão de 1 a 4096 pontos"},
        {"[mapa]\nformato = 1\nfolha.arquivo = \"/etc/chao.png\"\n", 3, "mapa, folha.arquivo: é o caminho da folha a partir da pasta do projeto"},
        {"[mapa]\nformato = 1\nfolha.espaco = -1\n", 3, "mapa, folha.espaco: vai de 0 a 4096 pontos"},
        {"[mapa]\nformato = 1\ntipo = \"2d\"\n", 3, "mapa, tipo: o mapa tem formato, nome, nota, folha.arquivo"},
        {"[mapa]\nformato = 1\nnome = \"caf\xE9\"\n", 3, "mapa: a linha não é UTF-8"},
        {"[mapa]\nformato = 1\nnome = 'Ilha'\n", 3, "mapa, nome: não entendi o valor"},
    };
    for (const Case& c : cases) {
        Flaws f;
        const auto m = TileMap::read(c.text, f);
        const std::string said = f.empty() ? "aceito" : f[0].say(), where = c.line ? "linha " + std::to_string(c.line) : "";
        check(!m && !f.empty() && f[0].line == c.line && said.starts_with(where) && said.find(c.says) <= where.size() + 2, std::string(c.says) + " → " + said);
    }
    Flaws f;
    std::string many = top;
    for (int i = 0; i < 30; i++) many += "y" + std::to_string(i) + ".x3 = [1]\n";
    check(!TileMap::read(many, f) && f.size() == 21 && f[20].what == "e mais 10" && f[0].line == 11 && f[19].line == 30, "de muitos defeitos, mostra os vinte primeiros, em ordem de linha");
    check(!TileMap::read(top + "y0.x0 = [1]\ny1.x3 = [1]\nsolto\n[camada.chao]\n", f) && f.size() == 3, "e diz todos de uma vez");
}

// O desenho: vai para a lista só o que a câmera vê, com lugares inteiros e apoio no canto.
// Um azulejo de 16 pontos com o canto em `x` `y` aparece na tela? Dois retângulos se cruzam quando se cruzam vistos dos eixos de um e dos do outro.
static bool crosses(const Camera2D& c, const Layer& l, int w, int h, float x, float y) {
    float left = 1e30f, top = 1e30f, right = -1e30f, bottom = -1e30f;
    const auto grow = [&](Vec2 p) { left = std::min(left, p.x), right = std::max(right, p.x), top = std::min(top, p.y), bottom = std::max(bottom, p.y); };
    for (const Vec2 p : {Vec2{x, y}, Vec2{x + 16, y}, Vec2{x, y + 16}, Vec2{x + 16, y + 16}}) grow(c.to_screen(p, l, w, h));
    if (right <= 0 || left >= float(w) || bottom <= 0 || top >= float(h)) return false;
    left = top = 1e30f, right = bottom = -1e30f;
    for (const Vec2 p : {Vec2{0, 0}, Vec2{float(w), 0}, Vec2{0, float(h)}, Vec2{float(w), float(h)}}) grow(c.to_scene(p, l, w, h));
    return right > x && left < x + 16 && bottom > y && top < y + 16;
}

static void view() {
    const std::vector<Sheet> sheets{{256, 80, Filter::Point}};
    TileMap small = fresh(), big = fresh();
    small.tiles.margin = 1, small.tiles.gap = 2;
    small.paint_terrain("chao", {-50, -50, 49, 49}, "grama"), small.paint_terrain("cima", {-50, -50, 49, 49}, "muro");
    const double start = now_ms();
    const size_t painted = big.paint_terrain("chao", {-500, -500, 499, 499}, "grama");
    const double painting = now_ms() - start;
    check(painted == 1000000 && mended(big, "chao"), "um milhão de lugares pintados de uma vez, com a borda certa");

    // Tudo o que a câmera vê está na lista: comparado com a lista do mapa inteiro, posta lugar por lugar.
    const auto whole = [&](const TileMap& m, Sprites& s) {
        for (const auto& [id, layer] : m.layers) {
            if (!layer.visible) continue;
            const int to = s.find_layer(id);
            for (int y = -50; y < 50; y++) for (int x = -50; x < 50; x++) if (layer.at(x, y) != NoTile) s.list.push_back({.image = 0, .layer = to, .region = m.tiles.region(layer.at(x, y)), .at = {float(x * 16) + 8, float(y * 16) - 24}, .anchor = {0, 0}});
        }
    };
    const Camera2D cameras[] = {{}, {.at = {37.5f, -12.25f}, .zoom = 3}, {.at = {-790, 700}, .zoom = 2}, {.at = {100, 50}, .zoom = 2.5f, .turn = 30}, {.at = {0, 0}, .zoom = .5f, .turn = 200}, {.at = {5000, 0}}, {.at = {-3, 4}, .zoom = 1, .snap = false}};
    bool none_missing = true, only_near = true, placed = true;
    size_t at_most = 0;
    for (const Camera2D& camera : cameras) for (const auto& [w, h] : {std::pair{640, 360}, {641, 359}}) {
        Sprites mine, all;
        const size_t shown = show(small, mine, camera, w, h, 0, {8, -24});
        all.layers = mine.layers, whole(small, all);
        mine.arrange(camera, sheets, w, h), all.arrange(camera, sheets, w, h);
        // Sem giro, a conta de `arrange` é exata, e serve de prova. Girada, ela deixa passar o azulejo que só encosta no retângulo reto em volta
        // da tela; aí vale a conta de `crosses`, lugar por lugar.
        none_missing = none_missing && shown == mine.list.size() && (camera.turn == 0 ? mine.count.seen == all.count.seen : mine.count.seen <= all.count.seen);
        if (camera.turn != 0) {
            std::set<std::tuple<int, float, float>> listed;
            for (const Sprite& s : mine.list) listed.insert({s.layer, s.at.x, s.at.y});
            size_t crossing = 0;
            for (const Sprite& s : all.list) if (crosses(camera, all.layers[size_t(s.layer)], w, h, s.at.x, s.at.y)) crossing++, none_missing = none_missing && listed.contains({s.layer, s.at.x, s.at.y});
            none_missing = none_missing && crossing > 100 && crossing <= mine.count.seen;
        }
        // Sem giro, sobra no máximo uma beira. Girada, a câmera vê um retângulo torto, e a lista cobre o reto em volta dele: até o triplo.
        const size_t fits = size_t((float(w) / camera.zoom / 16 + 2) * (float(h) / camera.zoom / 16 + 2)) * 2;
        only_near = only_near && shown <= (camera.turn == 0 ? mine.count.seen + 2 * size_t(float(w + h) / camera.zoom / 16 + 4) * 2 : fits * 3);
        at_most = std::max(at_most, shown);
        for (const Sprite& s : mine.list) placed = placed && s.at.x == std::floor(s.at.x) && s.at.y == std::floor(s.at.y) && s.anchor.x == 0 && s.anchor.y == 0 && s.size.x == 0 && s.region.w == 16 && s.image == 0;
    }
    check(none_missing, "nenhum azulejo que a câmera vê fica de fora");
    check(only_near && at_most < 20000, "e o que ela não vê não vai para a lista: no máximo " + std::to_string(at_most) + " de 20000");
    check(placed, "cada azulejo vai com lugar inteiro e apoio no canto");

    Sprites s;
    const int ground = s.add_layer({.name = "chao", .order = -5, .parallax = {.5f, .5f}});
    size_t shown = show(small, s, {.zoom = 4}, 640, 360, 3, {});
    const int up = s.find_layer("cima");
    check(s.layers.size() == 3 && up == 2 && s.layers[size_t(up)].order == 1 && s.layers[size_t(ground)].order == -5, "a camada do mapa vai para a de mesmo nome, e a que falta é criada com a ordem dela");
    const auto one = std::find_if(s.list.begin(), s.list.end(), [&](const Sprite& p) { return p.layer == up && p.at.x == 32 && p.at.y == -16; });
    const Region want = cell(Wall + 15, 16, 16, 16, 1, 2);
    check(shown == 2 * 11 * 6 && one != s.list.end() && one->image == 3 && one->region.x == want.x && one->region.y == want.y && want.x == 1 + 15 * 18 && want.y == 1 + 3 * 18, "o pedaço da folha sai do número do azulejo, com a beira e o espaço");
    s.list.clear(), small.layers.at("cima").visible = false;
    shown = show(small, s, {.zoom = 4}, 640, 360, 3, {});
    check(shown == 11 * 6 && s.layers.size() == 3 && std::all_of(s.list.begin(), s.list.end(), [&](const Sprite& p) { return p.layer == ground; }), "camada escondida não é desenhada, e as camadas não se repetem a cada quadro");

    // Sem costura: com zoom quebrado e câmera girada, dois vizinhos chegam à placa com o mesmo canto, bit a bit.
    Sprites seam;
    const Camera2D tilted{.at = {3.3f, -7.1f}, .zoom = 2.37f, .turn = 17};
    show(small, seam, tilted, 640, 360, 0, {8, -24});
    seam.list.erase(std::remove_if(seam.list.begin(), seam.list.end(), [](const Sprite& p) { return p.at.y != -24 || p.at.x < -56 || p.at.x > 40; }), seam.list.end());
    std::sort(seam.list.begin(), seam.list.end(), [](const Sprite& a, const Sprite& b) { return a.at.x < b.at.x; });
    seam.arrange(tilted, sheets, 640, 360);
    bool joined = seam.quads.size() == 7;
    for (size_t i = 1; i < seam.quads.size(); i++) joined = joined && seam.quads[i].corners[0] == seam.quads[i - 1].corners[2] && seam.quads[i].corners[1] == seam.quads[i - 1].corners[3] && seam.quads[i].corners[4] == seam.quads[i - 1].corners[6] && seam.quads[i].corners[5] == seam.quads[i - 1].corners[7];
    check(joined, "vizinhos dividem o mesmo canto, e não abre fresta");

    // O mapa grande: vendo uma tela, o custo é o da tela. E de muito longe, a lista não passa do que há no mapa.
    const Camera2D screen{.at = {120, -80}};
    Sprites near, far;
    const size_t in_small = show(small, near, screen, 640, 360, 0), in_big = show(big, far, screen, 640, 360, 0);
    check(in_small == in_big && in_big == 41 * 24, "de um mapa de um milhão de lugares vai para a lista a mesma tela do pequeno: " + std::to_string(in_big));
    double best = 1e9;
    for (int i = 0; i < 30; i++) {
        far.list.clear();
        const double from = now_ms();
        shown = show(big, far, screen, 1920, 1080, 0);
        best = std::min(best, now_ms() - from);
    }
    constexpr double Ceiling = 1.0;                         // milissegundos: é o teto escrito em docs/mapa-de-azulejos.md
    check(shown == 121 * 68 && best < Ceiling, "escolher uma tela de 1920 × 1080 de um mapa de 1000 × 1000 leva " + std::to_string(best) + " ms, e o teto é " + std::to_string(Ceiling));
    near.list.clear();
    check(show(small, near, {.zoom = .001f}, 640, 360, 0) == 10000, "de muito longe, a lista tem o mapa inteiro, e não mais");

    double from = now_ms();
    const size_t filled = big.fill("chao", 0, 0, Plain);
    const double filling = now_ms() - from;
    from = now_ms();
    const std::string text = big.write();
    const double writing = now_ms() - from;
    from = now_ms();
    Flaws f;
    const auto back = TileMap::read(text, f);
    const double reading = now_ms() - from;
    check(filled == 1000000 && back && *back == big, "um milhão de lugares enchidos pelo balde, gravados e lidos de volta");
    printf("mapa de 1000 × 1000: pintar o terreno %.0f ms, o balde %.0f ms, gravar %.0f ms (%.1f MB, %zu linhas), ler %.0f ms, escolher uma tela de 1920 × 1080 (%zu azulejos) %.3f ms\n", painting, filling, writing, double(text.size()) / 1e6, lines(text).size(), reading, shown, best);
}

int main(int argc, char** argv) {
    if (argc < 2) return fprintf(stderr, "uso: atelie_tilemap_test <pasta dos testes>\n"), 2;
    grid(), borders(), bucket(), commands(), solid(), file(argv[1]), damaged(), view();
    printf("%d conferências, %d erro(s)\n", done, errors);
    return errors ? 1 : 0;
}
