// SPDX-License-Identifier: MIT
#include "atelie/tilemap_commands.h"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "map_words.h"

namespace atelie {
TileMap& Stroke::outline() {
    if (!before) before = map.outline();
    return map;
}

// ---- os que já vêm ----
static std::string text(const Arguments& a, std::string_view name) { const auto i = a.find(name); const auto* t = i == a.end() ? nullptr : i->second.as<std::string>(); return t ? *t : ""; }
static const double* number(const Arguments& a, std::string_view name) { const auto i = a.find(name); return i == a.end() ? nullptr : i->second.as<double>(); }
static bool pair(const Arguments& a, std::string_view name, int& x, int& y) {  // de [x, y], com números inteiros
    const auto* list = a.find(name)->second.as<Value::Numbers>();
    if (!list || list->size() != 2 || (*list)[0] != std::floor((*list)[0]) || (*list)[1] != std::floor((*list)[1])) return false;
    x = int((*list)[0]), y = int((*list)[1]);
    return true;
}
constexpr const char* NotPlace = ": é [x, y], o lugar na grade, com números inteiros";
static std::string too_many(size_t count) { return "são " + std::to_string(count) + " lugares, e cabem " + std::to_string(MostAtOnce) + " de uma vez"; }
// De `em` a `ate`, em qualquer ordem; sem `ate`, um lugar só.
static std::string corners(const Arguments& a, Cells& area) {
    if (!pair(a, "em", area.x0, area.y0)) return std::string("em") + NotPlace;
    area.x1 = area.x0, area.y1 = area.y0;
    if (a.contains("ate") && !pair(a, "ate", area.x1, area.y1)) return std::string("ate") + NotPlace;
    area = {std::min(area.x0, area.x1), std::min(area.y0, area.y1), std::max(area.x0, area.x1), std::max(area.y0, area.y1)};
    return "";
}
// Pintar, apagar e preencher: a camada, o lugar e a tinta, conferidos antes de mexer.
static std::string ink(Stroke& s, const Arguments& a, bool erasing, bool bucket) {
    const std::string layer = text(a, "camada"), land = text(a, "terreno");
    if (!s.map.layers.contains(layer)) return "camada: não há a camada " + layer;
    if (!erasing && a.contains("azulejo") == a.contains("terreno")) return "diga azulejo ou terreno, um dos dois";
    if (a.contains("terreno") && !s.map.terrains.contains(land)) return "terreno: não há o terreno " + land;
    const double* chosen = number(a, "azulejo");
    const int tile = chosen ? int(*chosen) : NoTile;
    Cells area;
    if (std::string wrong = corners(a, area); !wrong.empty()) return wrong;
    if (bucket) {
        const Cells all = s.map.bounds();
        s.map.wrap(area.x0, area.y0);
        if (!all.has(area.x0, area.y0)) return "em: fica fora do mapa, e o balde não teria onde parar: pinte antes um retângulo";
        if (all.count() > MostAtOnce) return "o mapa é grande demais para o balde: " + too_many(all.count());
        if (a.contains("terreno")) s.map.fill_terrain(layer, area.x0, area.y0, land, &s.cells);
        else s.map.fill(layer, area.x0, area.y0, tile, &s.cells);
        return "";
    }
    if (area.count() > MostAtOnce) return "o retângulo é grande demais: " + too_many(area.count());
    if (a.contains("terreno")) s.map.paint_terrain(layer, area, land, &s.cells);
    else s.map.paint(layer, area, tile, &s.cells);
    return "";
}
static std::string set_layer(Stroke& s, const Arguments& a) {
    TileLayer& l = s.outline().layers[text(a, "numero")];
    if (a.contains("nome")) l.name = text(a, "nome");
    if (const double* order = number(a, "ordem")) l.order = int(*order);
    if (const auto seen = a.find("visivel"); seen != a.end()) l.visible = *seen->second.as<bool>();
    if (const auto depth = a.find("paralaxe"); depth != a.end()) {
        const auto* both = depth->second.as<Value::Numbers>();
        if (!both || both->size() != 2) return "paralaxe: é [para os lados, para cima e para baixo]: 1 anda com o mundo, 0.5 a metade, 0 fica parada na tela";
        l.parallax = {(*both)[0], (*both)[1]};
    }
    return "";
}
static std::string set_terrain(Stroke& s, const Arguments& a) {
    const std::string id = text(a, "numero");
    const auto rule = std::find(std::begin(RuleNames), std::end(RuleNames), text(a, "regra"));
    if (!s.map.terrains.contains(id) && !(a.contains("regra") && a.contains("primeiro"))) return "um terreno novo pede regra e primeiro";
    if (a.contains("regra") && rule == std::end(RuleNames)) return "regra: é \"um\", \"lados\" ou \"vizinhos\"";
    Terrain& t = s.outline().terrains[id];
    if (a.contains("regra")) t.rule = Terrain::Rule(rule - std::begin(RuleNames));
    if (const double* first = number(a, "primeiro")) t.first = int(*first);
    if (a.contains("nome")) t.name = text(a, "nome");
    if (const auto solid = a.find("solido"); solid != a.end()) t.solid = *solid->second.as<bool>();
    return "";
}
static std::string set_sheet(Stroke& s, const Arguments& a) {
    if (a.empty()) return "diga o que muda: arquivo, azulejo, colunas, beira ou espaco";
    int w = 0, h = 0;
    if (a.contains("azulejo") && !pair(a, "azulejo", w, h)) return "azulejo: é [largura, altura] de um azulejo, em pontos, com números inteiros";
    Tileset& t = s.outline().tiles;
    if (a.contains("arquivo")) t.file = text(a, "arquivo");
    if (a.contains("azulejo")) t.width = w, t.height = h;
    for (const auto& [name, to] : {std::pair{"colunas", &t.columns}, {"beira", &t.margin}, {"espaco", &t.gap}}) if (const double* n = number(a, name)) *to = int(*n);
    return "";
}
// ---- o que o jogo entende ----
static std::string set_rules(Stroke& s, const Arguments& a) {
    if (a.contains("azulejo") == a.contains("terreno")) return "diga azulejo ou terreno, um dos dois";
    const std::string land = text(a, "terreno");
    if (a.contains("terreno") && !s.map.terrains.contains(land)) return "terreno: não há o terreno " + land;
    TileMap& m = s.outline();
    const int tile = a.contains("azulejo") ? int(*number(a, "azulejo")) : NoTile;
    TileRules& r = tile == NoTile ? m.terrains.at(land).rules : m.rules[tile];
    if (const auto shut = a.find("fecha"); shut != a.end()) { if (const auto sides = words::sides(shut->second)) r.shut = *sides; else return std::string("fecha: ") + words::SideList; }
    if (const double* harm = number(a, "dano")) r.harm = int(*harm);
    for (const auto& [name, to] : {std::pair{"balcao", &r.counter}, {"escada", &r.ladder}}) if (const auto yes = a.find(name); yes != a.end()) *to = *yes->second.as<bool>();
    if (a.contains("marca")) r.mark = text(a, "marca");
    if (tile != NoTile && r == TileRules{}) m.rules.erase(tile);  // o azulejo que não diz nada não fica
    return "";
}
static std::string set_zone(Stroke& s, const Arguments& a) {
    Zone& z = s.outline().zones[int(*number(a, "numero"))];
    if (a.contains("nome")) z.name = text(a, "nome");
    if (const auto who = a.find("encontros"); who != a.end()) { if (const auto* names = words::list(who->second)) z.encounters = *names; else return "encontros: é uma lista de nomes, como [\"lobo\", \"morcego\"]"; }
    return "";
}
static std::string mark_zone(Stroke& s, const Arguments& a) {
    const int zone = int(*number(a, "regiao"));
    const auto bucket = a.find("balde");
    Cells area;
    if (zone && !s.map.zones.contains(zone)) return "regiao: não há a região " + std::to_string(zone) + ": crie antes, com regiao numero=" + std::to_string(zone);
    if (std::string wrong = corners(a, area); !wrong.empty()) return wrong;
    if (bucket != a.end() && *bucket->second.as<bool>()) {
        const Cells all = s.map.bounds();
        s.map.wrap(area.x0, area.y0);
        if (!all.has(area.x0, area.y0)) return "em: fica fora do mapa, e o balde não teria onde parar";
        if (all.count() > MostAtOnce) return "o mapa é grande demais para o balde: " + too_many(all.count());
        s.map.fill_zone(area.x0, area.y0, zone, &s.cells);
        return "";
    }
    if (area.count() > MostAtOnce) return "o retângulo é grande demais: " + too_many(area.count());
    s.map.paint_zone(area, zone, &s.cells);
    return "";
}
static std::string set_limits(Stroke& s, const Arguments& a) {
    if (a.empty()) return "diga o que muda: area ou volta";
    TileMap& m = s.outline();
    if (const auto area = a.find("area"); area != a.end()) {
        const auto* n = area->second.as<Value::Numbers>();
        if (!n || (n->size() != 4 && !n->empty()) || std::any_of(n->begin(), n->end(), [](double v) { return v != std::floor(v); })) return "area: é [x, y, x, y], com números inteiros: o canto de cima à esquerda e o de baixo à direita, que entram junto. Vazia, [], tira a beira";
        m.area = n->empty() ? Cells{} : Cells{int((*n)[0]), int((*n)[1]), int((*n)[2]), int((*n)[3])};
        if (!n->empty() && m.area.empty()) return "area: o segundo canto fica embaixo e à direita do primeiro";
    }
    if (const auto turns = a.find("volta"); turns != a.end()) { if (const auto both = words::loops(turns->second)) std::tie(m.loops_x, m.loops_y) = *both; else return std::string("volta: ") + words::LoopList; }
    return "";
}
static std::string set_passage(Stroke& s, const Arguments& a) {
    const std::string id = text(a, "numero");
    if (!s.map.passages.contains(id) && !(a.contains("em") && a.contains("chega"))) return "uma passagem nova pede em e chega";
    if (a.contains("ate") && !a.contains("em")) return "ate: vem junto com em";
    Passage& p = s.outline().passages[id];
    if (a.contains("em")) if (std::string wrong = corners(a, p.from); !wrong.empty()) return wrong;
    if (a.contains("para")) p.to = text(a, "para");
    if (a.contains("chega") && !pair(a, "chega", p.x, p.y)) return std::string("chega") + NotPlace;
    if (a.contains("olha") && (p.facing = side_named(text(a, "olha"))) < 0 && !text(a, "olha").empty()) return std::string("olha: ") + words::OneSide + ", ou vazio, para chegar como estava";
    return "";
}

MapEditor::MapEditor(TileMap map) : live(std::move(map)) {
    const Rule on{"camada", "a camada, pelo número fixo dela", Rule::Text, 0, 80}, id{"numero", "o número fixo: minúsculas sem acento, algarismos, - e _", Rule::Text, 0, 80};
    const Rule at{"em", "o lugar na grade: [x, y], com y para baixo", Rule::Any, -MapReach, MapReach - 1}, to{"ate", "o outro canto do retângulo, que entra junto", Rule::Any, -MapReach, MapReach - 1, false};
    const Rule tile{"azulejo", "o número do azulejo na folha, a partir de zero", Rule::Whole, 0, MostTile, false}, land{"terreno", "o tipo de terreno, pelo número fixo dele: a borda se acerta sozinha", Rule::Text, 0, 80, false};
    const Rule name{"nome", "como a pessoa chama", Rule::Text, 0, 200, false};
    teach({"pintar", "Põe um azulejo, ou um terreno, num lugar ou num retângulo, e acerta a borda dos vizinhos.", {on, at, to, tile, land}, [](Stroke& s, const Arguments& a) { return ink(s, a, false, false); }});
    teach({"apagar", "Esvazia um lugar ou um retângulo, e acerta a borda dos vizinhos.", {on, at, to}, [](Stroke& s, const Arguments& a) { return ink(s, a, true, false); }});
    teach({"preencher", "O balde: troca o lugar e todos os que encostam nele e são iguais a ele, sem sair do mapa.", {on, at, tile, land}, [](Stroke& s, const Arguments& a) { return ink(s, a, false, true); }});
    teach({"camada", "Cria uma camada, ou muda o nome, a ordem, se ela aparece e a profundidade.", {id, name, {"ordem", "a maior fica na frente", Rule::Whole, -MapReach, MapReach, false}, {"visivel", "false esconde", Rule::Yes, 0, 0, false},
           {"paralaxe", "[x, y], quanto da câmera ela acompanha: 1 é o mundo, 0.5 anda a metade, 0 fica parada na tela", Rule::Any, 0, MostParallax, false}}, set_layer});
    teach({"terreno", "Cria um tipo de terreno, ou muda um: um grupo de azulejos seguidos na folha.",
           {id, {"regra", "\"um\", \"lados\", com 16 azulejos, ou \"vizinhos\", com 47", Rule::Text, 0, 20, false}, {"primeiro", "o primeiro azulejo do grupo", Rule::Whole, 0, MostTile, false}, name, {"solido", "true: quem anda não passa", Rule::Yes, 0, 0, false}}, set_terrain});
    teach({"folha", "Diz qual é a folha de azulejos e como ela é cortada.",
           {{"arquivo", "a imagem, como \"arte/chao.png\"", Rule::Text, 0, 1000, false}, {"azulejo", "[largura, altura] de um azulejo, em pontos", Rule::Any, 1, 4096, false}, {"colunas", "quantos azulejos por fileira", Rule::Whole, 1, MostTile + 1, false},
            {"beira", "a beira da folha, em pontos", Rule::Whole, 0, 4096, false}, {"espaco", "o espaço entre dois vizinhos, em pontos", Rule::Whole, 0, 4096, false}}, set_sheet});
    teach({"nomear", "Muda o nome do mapa.", {{"nome", "como a pessoa o chama", Rule::Text, 0, 200}}, [](Stroke& s, const Arguments& a) { s.outline().name = text(a, "nome"); return std::string(); }});
    teach({"anotar", "Deixa um recado no mapa. Vazio tira o que havia.", {{"nota", "o recado", Rule::Text, 0, 10000}}, [](Stroke& s, const Arguments& a) { s.outline().note = text(a, "nota"); return std::string(); }});
    teach({"propriedade", "Diz o que um azulejo da folha, ou um terreno inteiro, quer dizer para o jogo. Muda só o que vier.",
           {tile, land, {"fecha", "os lados que não se atravessam, como [\"cima\", \"direita\"]; [] abre todos", Rule::Any, -1e6, 1e6, false}, {"dano", "quanto machuca; 0 não machuca", Rule::Whole, 0, MostHarm, false},
            {"balcao", "true: fala-se por cima dele", Rule::Yes, 0, 0, false}, {"escada", "true: nele se sobe e desce", Rule::Yes, 0, 0, false}, {"marca", "uma palavra livre, para o jogo; vazia tira", Rule::Text, 0, 80, false}}, set_rules});
    const Rule zone{"regiao", "o número da região; 0 tira", Rule::Whole, 0, MostZone};
    teach({"regiao", "Cria uma região, ou muda o nome dela e quem aparece nela.", {{"numero", "o número da região", Rule::Whole, 1, MostZone}, name, {"encontros", "os nomes de quem aparece, como [\"lobo\", \"lobo\", \"morcego\"]: o repetido sai mais", Rule::Any, -1e6, 1e6, false}}, set_zone});
    teach({"marcar", "Pinta uma região por cima do mapa, num lugar, num retângulo ou, com balde, na área ligada.", {at, to, zone, {"balde", "true enche a partir de em", Rule::Yes, 0, 0, false}}, mark_zone});
    teach({"limites", "Diz o tamanho do mapa, e se ele dá a volta.", {{"area", "[x, y, x, y], os dois cantos, que entram junto; [] tira a beira", Rule::Any, -MapReach, MapReach - 1, false}, {"volta", "[\"x\"] para os lados, [\"y\"] para cima e para baixo, os dois, ou [] para nenhum", Rule::Any, -1e6, 1e6, false}}, set_limits});
    teach({"passagem", "Cria uma passagem para outro lugar, ou muda uma. A nova pede em e chega.",
           {id, {at.name, "o lugar dela na grade: [x, y]", at.kind, at.least, at.most, false}, to, {"para", "o mapa aonde leva, como \"casa.mapa.toml\"; vazio é este mesmo", Rule::Text, 0, 1000, false}, {"chega", "[x, y], onde se chega nele", Rule::Any, -MapReach, MapReach - 1, false}, {"olha", "para que lado se chega olhando: \"cima\", \"direita\", \"baixo\" ou \"esquerda\"; vazio, como estava", Rule::Text, 0, 20, false}}, set_passage});
    teach({"tirar", "Tira uma passagem.", {{"passagem", "o número fixo dela", Rule::Text, 0, 80}}, [](Stroke& s, const Arguments& a) { return s.map.passages.contains(text(a, "passagem")) ? (s.outline().passages.erase(text(a, "passagem")), std::string()) : "não há a passagem " + text(a, "passagem"); }});
    teach({"pai", "Diz que mapa fica por cima deste na árvore do projeto. Vazio o deixa solto.", {{"mapa", "o outro, como \"vila.mapa.toml\"", Rule::Text, 0, 1000}}, [](Stroke& s, const Arguments& a) { s.outline().parent = text(a, "mapa"); return std::string(); }});
}
void MapEditor::teach(MapCommand c) {
    const auto same = std::find_if(known.begin(), known.end(), [&](const MapCommand& k) { return k.name == c.name; });
    if (same == known.end()) known.push_back(std::move(c)); else *same = std::move(c);
}

// ---- conferir e rodar ----
std::string MapEditor::apply(Stroke& stroke, std::string_view line) const {
    std::string name;
    Arguments with;
    if (std::string wrong = read_command(line, name, with); !wrong.empty()) return wrong;
    const auto c = std::find_if(known.begin(), known.end(), [&](const MapCommand& k) { return k.name == name; });
    if (c == known.end()) {
        std::string all;
        for (const MapCommand& k : known) all += (all.empty() ? "" : ", ") + k.name;
        return "não há o comando " + name + ". Há " + all;
    }
    const std::string at = c->name + ": ";
    for (const auto& [given, v] : with) if (std::none_of(c->rules.begin(), c->rules.end(), [&](const Rule& r) { return r.name == given; })) return at + "não usa " + given;
    for (const Rule& r : c->rules) {
        const auto given = with.find(r.name);
        if (given == with.end()) { if (r.needed) return at + "falta " + r.name + ", " + r.about; continue; }
        if (const std::string wrong = fits(r, given->second); !wrong.empty()) return at + r.name + ": " + wrong;
    }
    if (const std::string wrong = c->run(stroke, with); !wrong.empty()) return at + wrong;
    if (stroke.before) if (const Flaws flaws = live.flaws(); !flaws.empty()) return at + flaws[0].say();
    return "";
}
Answer MapEditor::run(std::string_view line) { return run(std::vector<std::string>{std::string(line)}); }
Answer MapEditor::run(const std::vector<std::string>& lines) {
    Stroke stroke{live};
    std::string wrong, what;
    for (size_t i = 0; i < lines.size() && wrong.empty(); i++) {
        wrong = apply(stroke, lines[i]), what += (i ? "; " : "") + lines[i];
        if (!wrong.empty() && lines.size() > 1) wrong = "comando " + std::to_string(i + 1) + ", " + wrong;
    }
    if (!wrong.empty()) {                                   // primeiro as camadas, depois os azulejos: a camada que o comando criou some com os dela
        if (stroke.before) live.set_outline(*stroke.before);
        live.replay(stroke.cells, true);
        return {false, std::move(wrong)};
    }
    Step step{std::move(what), std::move(stroke.cells), {}};
    std::erase_if(step.cells, [](const auto& layer) { return layer.second.empty(); });
    size_t changed = 0;
    for (const auto& [id, list] : step.cells) changed += list.size();
    if (stroke.before) if (TileMap after = live.outline(); !(after == *stroke.before)) step.outline.emplace(std::move(*stroke.before), std::move(after));
    if (!step.cells.empty() || step.outline) steps.resize(now), steps.push_back(std::move(step)), now++;  // o que não mudou nada não vira passo
    return {true, std::to_string(changed)};
}

// ---- desfazer ----
std::string MapEditor::undo() {
    if (!now) return "";
    const Step& s = steps[--now];
    if (s.outline) live.set_outline(s.outline->first);
    live.replay(s.cells, true);
    return s.what;
}
std::string MapEditor::redo() {
    if (now == steps.size()) return "";
    const Step& s = steps[now++];
    if (s.outline) live.set_outline(s.outline->second);
    live.replay(s.cells, false);
    return s.what;
}
}  // namespace atelie
