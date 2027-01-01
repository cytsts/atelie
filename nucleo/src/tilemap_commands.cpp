// SPDX-License-Identifier: MIT
#include "atelie/tilemap_commands.h"

#include <algorithm>
#include <cmath>

namespace atelie {
// O mapa sem os azulejos: a folha, os terrenos e o que cada camada diz de si. É pequeno, e por isso se guarda inteiro a cada passo.
static TileMap outline_of(const TileMap& m) {
    TileMap o;
    o.heading = m.heading, o.name = m.name, o.note = m.note, o.tiles = m.tiles, o.terrains = m.terrains;
    for (const auto& [id, layer] : m.layers) { TileLayer& l = o.layers[id]; l.name = layer.name, l.order = layer.order, l.visible = layer.visible; }
    return o;
}
// A camada que não estava some, com os azulejos dela; a que estava fica com os que tem.
static void restore(TileMap& m, const TileMap& o) {
    m.heading = o.heading, m.name = o.name, m.note = o.note, m.tiles = o.tiles, m.terrains = o.terrains;
    std::erase_if(m.layers, [&](const auto& layer) { return !o.layers.contains(layer.first); });
    for (const auto& [id, layer] : o.layers) { TileLayer& l = m.layers[id]; l.name = layer.name, l.order = layer.order, l.visible = layer.visible; }
}
TileMap& Stroke::outline() {
    if (!before) before = outline_of(map);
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
// Pintar, apagar e preencher: a camada, o lugar e a tinta, conferidos antes de mexer.
static std::string ink(Stroke& s, const Arguments& a, bool erasing, bool bucket) {
    const std::string layer = text(a, "camada"), land = text(a, "terreno");
    if (!s.map.layers.contains(layer)) return "camada: não há a camada " + layer;
    if (!erasing && a.contains("azulejo") == a.contains("terreno")) return "diga azulejo ou terreno, um dos dois";
    if (a.contains("terreno") && !s.map.terrains.contains(land)) return "terreno: não há o terreno " + land;
    const double* chosen = number(a, "azulejo");
    const int tile = chosen ? int(*chosen) : NoTile;
    Cells area;
    if (!pair(a, "em", area.x0, area.y0)) return std::string("em") + NotPlace;
    area.x1 = area.x0, area.y1 = area.y0;
    if (a.contains("ate") && !pair(a, "ate", area.x1, area.y1)) return std::string("ate") + NotPlace;
    area = {std::min(area.x0, area.x1), std::min(area.y0, area.y1), std::max(area.x0, area.x1), std::max(area.y0, area.y1)};
    if (bucket) {
        const Cells all = s.map.bounds();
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

MapEditor::MapEditor(TileMap map) : live(std::move(map)) {
    const Rule on{"camada", "a camada, pelo número fixo dela", Rule::Text, 0, 80}, id{"numero", "o número fixo: minúsculas sem acento, algarismos, - e _", Rule::Text, 0, 80};
    const Rule at{"em", "o lugar na grade: [x, y], com y para baixo", Rule::Any, -MapReach, MapReach - 1}, to{"ate", "o outro canto do retângulo, que entra junto", Rule::Any, -MapReach, MapReach - 1, false};
    const Rule tile{"azulejo", "o número do azulejo na folha, a partir de zero", Rule::Whole, 0, MostTile, false}, land{"terreno", "o tipo de terreno, pelo número fixo dele: a borda se acerta sozinha", Rule::Text, 0, 80, false};
    const Rule name{"nome", "como a pessoa chama", Rule::Text, 0, 200, false};
    teach({"pintar", "Põe um azulejo, ou um terreno, num lugar ou num retângulo, e acerta a borda dos vizinhos.", {on, at, to, tile, land}, [](Stroke& s, const Arguments& a) { return ink(s, a, false, false); }});
    teach({"apagar", "Esvazia um lugar ou um retângulo, e acerta a borda dos vizinhos.", {on, at, to}, [](Stroke& s, const Arguments& a) { return ink(s, a, true, false); }});
    teach({"preencher", "O balde: troca o lugar e todos os que encostam nele e são iguais a ele, sem sair do mapa.", {on, at, tile, land}, [](Stroke& s, const Arguments& a) { return ink(s, a, false, true); }});
    teach({"camada", "Cria uma camada, ou muda o nome, a ordem e se ela aparece.", {id, name, {"ordem", "a maior fica na frente", Rule::Whole, -MapReach, MapReach, false}, {"visivel", "false esconde", Rule::Yes, 0, 0, false}}, set_layer});
    teach({"terreno", "Cria um tipo de terreno, ou muda um: um grupo de azulejos seguidos na folha.",
           {id, {"regra", "\"um\", \"lados\", com 16 azulejos, ou \"vizinhos\", com 47", Rule::Text, 0, 20, false}, {"primeiro", "o primeiro azulejo do grupo", Rule::Whole, 0, MostTile, false}, name, {"solido", "true: quem anda não passa", Rule::Yes, 0, 0, false}}, set_terrain});
    teach({"folha", "Diz qual é a folha de azulejos e como ela é cortada.",
           {{"arquivo", "a imagem, como \"arte/chao.png\"", Rule::Text, 0, 1000, false}, {"azulejo", "[largura, altura] de um azulejo, em pontos", Rule::Any, 1, 4096, false}, {"colunas", "quantos azulejos por fileira", Rule::Whole, 1, MostTile + 1, false},
            {"beira", "a beira da folha, em pontos", Rule::Whole, 0, 4096, false}, {"espaco", "o espaço entre dois vizinhos, em pontos", Rule::Whole, 0, 4096, false}}, set_sheet});
    teach({"nomear", "Muda o nome do mapa.", {{"nome", "como a pessoa o chama", Rule::Text, 0, 200}}, [](Stroke& s, const Arguments& a) { s.outline().name = text(a, "nome"); return std::string(); }});
    teach({"anotar", "Deixa um recado no mapa. Vazio tira o que havia.", {{"nota", "o recado", Rule::Text, 0, 10000}}, [](Stroke& s, const Arguments& a) { s.outline().note = text(a, "nota"); return std::string(); }});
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
        if (stroke.before) restore(live, *stroke.before);
        live.replay(stroke.cells, true);
        return {false, std::move(wrong)};
    }
    Step step{std::move(what), std::move(stroke.cells), {}};
    std::erase_if(step.cells, [](const auto& layer) { return layer.second.empty(); });
    size_t changed = 0;
    for (const auto& [id, list] : step.cells) changed += list.size();
    if (stroke.before) if (TileMap after = outline_of(live); !(after == *stroke.before)) step.outline.emplace(std::move(*stroke.before), std::move(after));
    if (!step.cells.empty() || step.outline) steps.resize(now), steps.push_back(std::move(step)), now++;  // o que não mudou nada não vira passo
    return {true, std::to_string(changed)};
}

// ---- desfazer ----
std::string MapEditor::undo() {
    if (!now) return "";
    const Step& s = steps[--now];
    if (s.outline) restore(live, s.outline->first);
    live.replay(s.cells, true);
    return s.what;
}
std::string MapEditor::redo() {
    if (now == steps.size()) return "";
    const Step& s = steps[now++];
    if (s.outline) restore(live, s.outline->second);
    live.replay(s.cells, false);
    return s.what;
}
}  // namespace atelie
