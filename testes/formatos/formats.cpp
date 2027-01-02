// SPDX-License-Identifier: MIT
// Os formatos com versão: o exemplo guardado de cada versão continua lido e entendido igual, e as ferramentas do MCP são as da foto. Quem muda um formato sem subir a versão, ou sobe sem conversor, cai aqui.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <sstream>

#include "atelie/cards.h"
#include "atelie/character.h"
#include "atelie/event.h"
#include "atelie/extension.h"
#include "atelie/frames_file.h"
#include "atelie/image.h"
#include "atelie/json.h"
#include "atelie/language.h"
#include "atelie/material.h"
#include "atelie/mcp.h"
#include "atelie/project.h"
#include "atelie/save.h"
#include "atelie/screen.h"
#include "atelie/settings.h"
#include "atelie/tilemap.h"
#include "atelie/tool.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static std::string slurp(const fs::path& file) { const auto b = load_file(file.string()); return {b.begin(), b.end()}; }
static void spill(const fs::path& file, std::string_view text) { fs::create_directories(file.parent_path()); if (!save_file(file.string(), text.data(), text.size())) check(false, "o teste não gravou " + file.string()); }
static bool has(const std::string& text, std::string_view part) { return text.find(part) != text.npos; }
static std::vector<std::string> lines(const std::string& text) {
    std::vector<std::string> all;
    for (size_t from = 0; from < text.size();) { const size_t end = std::min(text.find('\n', from), text.size()); all.push_back(text.substr(from, end - from)), from = end + 1; }
    return all;
}

// ---- a regra, para qualquer arquivo com versão ----
// Os exemplos ficam em testes/formatos/NOME/VERSÃO/, cada um com o .esperado ao lado: o que o leitor de hoje entende dele, escrito em texto.
struct Kind {
    std::string name;                                       // a pasta dele
    int now;                                                // a versão que o Ateliê grava hoje
    std::string where;                                      // onde ela está no código
    std::function<std::string(const std::string& text, std::string& why)> understood;  // vazio se o leitor recusa, e `why` diz por quê
    std::string reader = "o leitor";                        // quem lê: nas ferramentas do MCP, é o servidor
};
static std::string difference(const std::string& expected, const std::string& got, const std::string& reader) {
    const auto a = lines(expected), b = lines(got);
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) i++;
    return "Na linha " + std::to_string(i + 1) + " do .esperado está `" + (i < a.size() ? a[i] : "<fim>") + "`, e " + reader + " deu `" + (i < b.size() ? b[i] : "<fim>") + "`.";
}
// Campo novo com padrão não quebra, e o exemplo guardado antes dele não o conhece: a linha `  campo = valor, o de costume` sai, se a mesma coisa não tem esse
// campo no .esperado. O padrão de um campo que ela tem continua cobrado. A coisa é a linha sem recuo que vem antes.
static std::string without_new_defaults(const std::string& got, const std::string& expected) {
    const auto each = [](const std::string& text, auto&& visit) {  // cada linha, com a coisa e o nome do campo
        std::string thing;
        for (const std::string& line : lines(text)) {
            if (!line.starts_with("  ")) thing = line;
            visit(line, thing + "\n" + line.substr(0, line.find(" = ")));
        }
    };
    std::set<std::string> known;
    each(expected, [&](const std::string&, const std::string& field) { known.insert(field); });
    std::string kept;
    each(got, [&](const std::string& line, const std::string& field) { if (!line.ends_with(", o de costume") || known.contains(field)) kept += line + "\n"; });
    return kept;
}
// O que está fora da regra, cada coisa com o que fazer. Vazio quando o formato a cumpre.
static std::vector<std::string> complaints(const Kind& k, const fs::path& root) {
    std::vector<std::string> out;
    const std::string place = "testes/formatos/" + k.name + "/", today = std::to_string(k.now);
    const std::string bump = "suba " + k.where + " para " + std::to_string(k.now + 1) + ", deixe os exemplos da versão " + today + " onde estão, guarde os da versão nova em " + place + std::to_string(k.now + 1) +
                             "/ e faça " + k.reader + " continuar entendendo os anteriores, por um conversor (docs/formatos.md)";
    std::map<int, std::vector<fs::path>> found;             // os exemplos de cada versão
    std::error_code none;
    for (const auto& entry : fs::directory_iterator(root / k.name, none)) {
        if (!entry.is_directory()) continue;
        const std::string name = entry.path().filename().string();
        const bool number = !name.empty() && name.size() < 6 && name[0] != '0' && std::all_of(name.begin(), name.end(), [](char c) { return c >= '0' && c <= '9'; });
        if (!number) { out.push_back(k.name + ": a pasta " + place + name + "/ não é uma versão: os exemplos ficam na pasta com o número dela, a partir de 1."); continue; }
        auto& files = found[std::stoi(name)];
        for (const auto& file : fs::directory_iterator(entry.path(), none)) if (file.is_regular_file() && file.path().extension() != ".esperado") files.push_back(file.path());
        std::sort(files.begin(), files.end());
    }
    for (const auto& [version, files] : found) if (version > k.now) out.push_back(k.name + ": há exemplos da versão " + std::to_string(version) + " em " + place + std::to_string(version) + "/, e " + k.reader + " de hoje vai até a " + today + ". Falta subir " + k.where + ".");
    for (int version = 1; version <= k.now; version++) {
        const std::string v = std::to_string(version);
        if (found[version].empty()) {
            out.push_back(k.name + ": a versão " + v + " não tem exemplo em " + place + v + "/. " + (version < k.now ? "Exemplo de versão anterior não se apaga: é com ele que se prova que o de ontem ainda abre."
                                                                                                                  : "Quem sobe a versão guarda um exemplo da versão nova e, ao lado, o .esperado dele (docs/formatos.md)."));
            continue;
        }
        for (const fs::path& file : found[version]) {
            const std::string label = place + v + "/" + file.filename().string();
            std::string why;
            std::string got = k.understood(slurp(file), why);
            if (fs::exists(file.string() + ".esperado")) got = without_new_defaults(got, slurp(file.string() + ".esperado"));
            if (!fs::exists(file.string() + ".esperado")) out.push_back(label + ": falta o .esperado ao lado. " + (got.empty() ? "E " + k.reader + " recusa o exemplo: " + why + "." : "Confira se é isto que o exemplo quer dizer, e grave:\n" + got));
            else if (got.empty() && version < k.now) out.push_back(label + ": " + k.reader + " de hoje, na versão " + today + ", recusa este exemplo da versão " + v + ": " + why + ". Mudança que quebra exige conversor: " + k.reader + " continua entendendo a versão anterior (docs/formatos.md).");
            else if (got.empty()) out.push_back(label + ": " + k.reader + " recusa este exemplo da versão de hoje: " + why + ". O que funcionava deixa de funcionar. Desfaça a mudança, ou " + bump + ".");
            else if (const std::string expected = slurp(file.string() + ".esperado"); got == expected) continue;
            else if (version < k.now) out.push_back(label + ": o conversor da versão " + v + " não dá mais o que dava. " + difference(expected, got, k.reader) + " O .esperado de uma versão anterior só muda no commit que sobe a versão.");
            else out.push_back(label + ": " + k.reader + " não entende mais este exemplo como antes. " + difference(expected, got, k.reader) + " Se a mudança é de propósito, ela quebra: " + bump + ". O .esperado não se muda para o teste passar.");
        }
    }
    return out;
}
static std::string joined(const std::vector<std::string>& all) { std::string s; for (const std::string& one : all) s += "\n   " + one; return s; }

// ---- o que cada leitor entende, em texto ----
static std::string said(const std::string& head, const Piece& p) {
    std::string s = head + "\n";
    if (!p.name.empty()) s += "  nome: " + Value(p.name).write() + "\n";
    if (!p.parent.empty()) s += "  pai: " + p.parent + "\n";
    if (!p.note.empty()) s += "  nota: " + Value(p.note).write() + "\n";
    for (const auto& [field, value] : p.fields) s += "  " + field + " = " + value.write() + "\n";
    return s;
}
static std::string said(const Scene& scene) {
    std::string s = said(scene.flat ? "cena 2d" : "cena 3d", scene.self);
    if (!scene.heading.empty()) s += "  topo: " + Value(scene.heading).write() + "\n";
    for (const auto& [id, p] : scene.pieces) {              // o lugar, o giro e a escala só querem dizer alguma coisa juntos: por onde um ponto da peça vai parar
        const Vec3 at = scene.place(id).apply({1, 2, 3});
        const auto near = [](float v) { const double r = std::round(double(v) * 1000) / 1000; return r == 0 ? 0 : r; };  // sem o zero negativo
        char b[96];
        snprintf(b, sizeof b, "  o ponto [1, 2, 3] dela fica em [%.3f, %.3f, %.3f]\n", near(at.x), near(at.y), near(at.z));
        s += said("peça " + id, p) + b;
    }
    return s;
}
static std::string said(const Tool& tool) {
    std::string s = "ferramenta " + Value(tool.name).write() + "\n  faz: " + Value(tool.about).write() + "\n  script: " + Value(tool.script).write() + "\n";
    for (const Measure& m : tool.measures) {
        s += "medida " + m.id + "\n  nome: " + Value(m.name).write() + "\n  sobre: " + Value(m.about).write() + "\n  tipo: " + m.kind_name() + "\n";
        if (m.kind == Measure::Choice) s += "  opcoes: " + Value(m.options).write() + "\n";
        else if (m.kind != Measure::Yes) s += "  limite: de " + Value(m.least).write() + " a " + Value(m.most).write() + (m.step > 0 ? ", de " + Value(m.step).write() + " em " + Value(m.step).write() : ", sem passo") + "\n";
        s += "  padrao: " + m.otherwise.write() + "\n";
    }
    return tool.promise == Promise{} ? s : s + "peça " + tool.promise.say() + "\n";  // sem nada prometido, não se escreve: é o mesmo que não ter a tabela
}
static std::string number(float v) { return Value(v).write(); }
static std::string said(const MaterialFile& m) {
    const Material& k = m.look;
    std::string s = "material " + Value(k.name).write() + "\n  cor: " + number(k.color.x) + ", " + number(k.color.y) + ", " + number(k.color.z) + ", opaco " + number(k.color.w) + "\n  aspereza: " + number(k.rough) + "\n  metal: " + number(k.metal) + "\n";
    s += "  relevo: " + number(k.bump) + "\n  brilho: " + Value(k.glow).write() + "\n  recorte: " + number(k.cut) + "\n  dois lados: " + (k.two_sided ? "sim" : "não") + "\n";
    const char* const names[4] = {"cor", "superfície", "relevo", "brilho"};
    for (size_t i = 0; i < 4; i++) if (!m.images[i].empty()) s += std::string("  imagem de ") + names[i] + ": " + Value(m.images[i]).write() + "\n";
    return s;
}
// O que o azulejo, ou o terreno, faz. Cada linha só existe se há o que dizer: o arquivo de antes destes campos continua entendido letra por letra.
static std::string said(const TileRules& r) {
    std::string s, shut;
    for (size_t i = 0; i < 4; i++) if (r.shut >> i & 1) shut += " " + std::string(SideNames[i]);
    return s + (shut.empty() ? "" : "  fecha:" + shut + "\n") + (r.harm ? "  dano: " + std::to_string(r.harm) + "\n" : "") + (r.counter ? "  balcão: sim\n" : "") + (r.ladder ? "  escada: sim\n" : "") + (r.mark.empty() ? "" : "  marca: " + Value(r.mark).write() + "\n");
}
static std::string grid(const TileLayer& layer) {
    std::map<std::pair<int, int>, int> tiles;               // por fileira e, nela, da esquerda para a direita
    std::string s;
    for (const auto& [key, chunk] : layer.chunks()) for (int y = 0; y < TileLayer::Span; y++) for (int x = 0; x < TileLayer::Span; x++) {
        const int at_x = TileLayer::chunk_x(key) * TileLayer::Span + x, at_y = TileLayer::chunk_y(key) * TileLayer::Span + y;
        if (const int tile = layer.at(at_x, at_y); tile != NoTile) tiles[{at_y, at_x}] = tile;
    }
    for (const auto& [place, tile] : tiles) s += "  em [" + std::to_string(place.second) + ", " + std::to_string(place.first) + "]: " + std::to_string(tile) + "\n";
    return s;
}
static std::string said(const TileMap& map) {
    const Tileset& t = map.tiles;
    std::string s = "mapa " + Value(map.name).write() + "\n  nota: " + Value(map.note).write() + "\n  topo: " + Value(map.heading).write() + "\n  folha: " + Value(t.file).write() + ", azulejo de " + std::to_string(t.width) + " x " + std::to_string(t.height) +
                    ", " + std::to_string(t.columns) + " por fileira, beira " + std::to_string(t.margin) + ", espaço " + std::to_string(t.gap) + "\n";
    for (const auto& [id, land] : map.terrains) s += "terreno " + id + "\n  nome: " + Value(land.name).write() + "\n  regra: " + std::string(RuleNames[land.rule]) + "\n  primeiro: " + std::to_string(land.first) + "\n  sólido: " + (land.solid ? "sim" : "não") + "\n" + said(land.rules);
    for (const auto& [id, layer] : map.layers) {
        s += "camada " + id + "\n  nome: " + Value(layer.name).write() + "\n  ordem: " + std::to_string(layer.order) + "\n  aparece: " + (layer.visible ? "sim" : "não") + "\n";
        if (!layer.in_world()) s += "  paralaxe: " + Value(Value::Numbers{layer.parallax[0], layer.parallax[1]}).write() + "\n";
        s += grid(layer);
    }
    if (!map.zoned.chunks().empty()) s += "regiões\n" + grid(map.zoned);
    for (const auto& [number, zone] : map.zones) s += "região " + std::to_string(number) + "\n  nome: " + Value(zone.name).write() + "\n  encontros: " + Value(zone.encounters).write() + "\n";
    for (const auto& [tile, r] : map.rules) s += "azulejo " + std::to_string(tile) + "\n" + said(r);
    for (const auto& [id, p] : map.passages) s += "passagem " + id + "\n  de: [" + std::to_string(p.from.x0) + ", " + std::to_string(p.from.y0) + "] a [" + std::to_string(p.from.x1) + ", " + std::to_string(p.from.y1) + "]\n  para: " + Value(p.to).write() + ", em [" + std::to_string(p.x) + ", " + std::to_string(p.y) + "], olhando " + (p.facing < 0 ? "como estava" : std::string(SideNames[p.facing])) + "\n";
    if (!map.parent.empty()) s += "pai " + Value(map.parent).write() + "\n";
    if (!map.area.empty()) s += "tamanho de [" + std::to_string(map.area.x0) + ", " + std::to_string(map.area.y0) + "] a [" + std::to_string(map.area.x1) + ", " + std::to_string(map.area.y1) + "], volta" + (map.loops_x ? " x" : "") + (map.loops_y ? " y" : "") + "\n";
    return s;
}
static std::string said(const FrameSheet& sheet) {
    const FrameGrid& g = sheet.grid;
    std::string s = "folha " + Value(sheet.image).write() + "\n  topo: " + Value(sheet.heading).write() + "\n  grade: quadro de " + std::to_string(g.w) + " x " + std::to_string(g.h) + ", " + std::to_string(g.columns) + " por linha, beira " + std::to_string(g.margin) + ", espaço " + std::to_string(g.gap) + "\n";
    for (const FrameClip& clip : sheet.clips) {
        s += "animação " + clip.name + (clip.loop ? ", repete\n" : ", para no fim\n");
        for (const auto& frame : clip.frames) {             // o pedaço da folha, e não só o número: é ele que aparece na tela
            const Region r = sheet.region(frame);
            s += "  " + (frame.cell < 0 ? "pedaço" : "quadro " + std::to_string(frame.cell)) + " em [" + number(r.x) + ", " + number(r.y) + "], de " + number(r.w) + " x " + number(r.h) + ", por " + number(frame.seconds) + " s" + (frame.cue.empty() ? "" : ", avisa " + frame.cue) + "\n";
        }
    }
    return s;
}
static std::string said(const Extension& e) {
    std::string s = "extensão " + e.name + " " + e.version.write() + ", em " + e.file + "\n  pede o Ateliê " + e.engine.write() + "\n";
    for (const Need& n : e.needs) s += "  pede " + n.name + (n.any ? "" : " " + n.version.write()) + "\n";
    for (const std::string& f : e.offers) s += "  oferece " + f + "\n";
    return s;
}
static std::string said(const Project& p) {
    std::string s = "projeto " + Value(p.name).write() + "\n  começa em: " + Value(p.scene).write() + "\n  um metro vale: " + number(p.points_per_metre) + " pontos\n  janela: " + std::to_string(p.width) + " x " + std::to_string(p.height) + "\n";
    for (const auto& [field, value] : p.fields) s += "  " + field + " = " + value.write() + "\n";
    return s;
}
static std::string said(const CharacterRecipe& r) {
    std::string s = "personagem de " + Value(r.file).write() + "\n  cada quadro de quem anda: " + number(r.walk_seconds) + " s\n  o pé bate no chão: ";
    if (!r.steps) s += "nos quadros pares";
    else if (r.steps->empty()) s += "nunca avisa";
    else for (size_t i = 0; i < r.steps->size(); i++) s += (i ? ", " : "no quadro ") + std::to_string((*r.steps)[i]);
    s += "\n";
    for (const auto& [part, option] : r.options) s += "parte " + part + ": " + option + "\n";
    for (const auto& [part, c] : r.colors) s += "cor de " + part + ": " + std::to_string(c.r) + ", " + std::to_string(c.g) + ", " + std::to_string(c.b) + "\n";
    return s;
}
// A tela: o que cada coisa diz, e onde está. O valor de costume de cada campo também é parte do formato: quem não o escreve conta com ele.
// Campo que entrou depois dos exemplos, sem subir a versão, só aparece onde está escrito: é o que docs/formatos.md promete.
static std::string said(const GameScreen& screen) {
    std::string s = "tela\n";
    for (const char* field : {"fundo", "prende", "comeca", "volta"}) s += "  " + std::string(field) + " = " + screen.read(GameScreen::Itself, field)->write() + "\n";
    for (const Control& c : screen.controls()) {
        s += "coisa " + c.id + "\n" + (c.parent.empty() ? "" : "  em: " + c.parent + "\n");
        std::set<std::string_view> told;                    // o mesmo nome em dois tipos vem duas vezes na lista
        for (const ControlField& f : control_fields()) if (!told.insert(f.name).second) continue; else if (const auto v = screen.read(c.id, f.name)) s += "  " + std::string(f.name) + " = " + v->write() + (c.find(f.name) ? "" : ", o de costume") + "\n";
    }
    return s;
}
static std::string said(const Language& l) {
    std::string s = "idioma " + Value(l.name).write() + "\n";
    for (const auto& [key, text] : l.texts) s += "  " + key + " = " + Value(text).write() + "\n";
    return s;
}
static std::string said(const EventLines& lines) {          // o que cada comando recebe, com todos os campos pelo nome
    std::string s;
    for (const EventLine& l : lines) {
        s += "  " + (l.name.empty() ? "comentário" : l.name) + "\n";
        for (const auto& [field, value] : l.with) s += "    " + field + " = " + value.write() + "\n";
        if (!l.comment.empty()) s += "    diz: " + Value(l.comment).write() + "\n";
    }
    return s;
}
static std::string said(const EventFile& e) {
    std::string s = "evento\n";
    for (const auto& [field, value] : e.fields) s += "  " + field + " = " + value.write() + "\n";
    for (const EventPage& p : e.pages) {
        s += "página " + p.name + ", começa por " + p.trigger() + "\n";
        for (const auto& [field, value] : p.fields) s += "  " + field + " = " + value.write() + "\n";
        if (!p.lines.empty()) s += " faz\n" + said(p.lines);
    }
    return s;
}
static std::string said(const EventTests& t) { std::string s; for (const auto& c : t.cases) s += "caso " + c.name + "\n" + said(c.lines); return s; }
static std::string said(const StateFile& f) {
    std::string s = "estado\n";
    for (const auto& [field, value] : f.fields) s += "  " + field + " = " + value.write() + "\n";
    for (const auto& [name, what] : f.switches) s += "chave " + name + ": " + what + "\n";
    for (const auto& [name, what] : f.variables) s += "variável " + name + ": " + what + "\n";
    return s;
}
// As opções só se entendem com o que o jogo oferece. A que ninguém oferece continua no arquivo.
static std::string options_file(const std::string& text, std::string& why) {
    Settings s;
    s.offer({"som.geral", "", Rule::Number, 0, 100}, 100), s.offer({"som.musica", "", Rule::Number, 0, 100}, 100), s.offer({"teclas.pular", "", Rule::Text, 1, 40}, "K_SPACE"), s.offer({"video.cheia", "", Rule::Yes}, false);
    Flaws flaws;
    if (!s.read(text, flaws)) return why = flaws.empty() ? "sem motivo" : flaws[0].say(), "";
    std::string o = "opções\n";
    for (const char* field : {"som.geral", "som.musica", "teclas.pular", "video.cheia"}) o += "  " + std::string(field) + " vale " + s.value(field).write() + "\n";
    const std::string again = s.write();
    return o + "de volta ao arquivo\n" + again.substr(again.find("[opcoes]"));
}
static std::string said(const CardType& type) {
    std::string s = "tipo " + type.id + "\n  nome: " + Value(type.name).write() + "\n  sobre: " + Value(type.about).write() + "\n";
    for (const CardField& f : type.fields) {
        s += "campo " + f.id + "\n  nome: " + Value(f.name).write() + "\n  sobre: " + Value(f.about).write() + "\n  tipo: " + f.kind_name() + "\n";
        if (f.kind == CardField::Whole || f.kind == CardField::Number) s += "  limite: de " + Value(f.least).write() + " a " + Value(f.most).write() + "\n";
        if (f.kind == CardField::Choice) s += "  opcoes: " + Value(f.options).write() + "\n";
        if (!f.points.empty()) s += "  aponta: " + f.points + "\n";
        if (f.kind == CardField::Text || f.kind == CardField::Many) s += "  ate: " + Value(f.most).write() + "\n";
        if (f.points.empty()) s += "  padrao: " + f.otherwise.write() + "\n";
    }
    return s;
}
// As fichas só se leem com o tipo delas ao lado: o que cada uma vale, também nos campos que não diz.
static std::string said(const Cards& all, const std::string& type) {
    std::string s = "fichas de " + type + "\n  topo: " + Value(all.types.at(type).heading).write() + "\n";
    if (const auto table = all.cards.find(type); table != all.cards.end()) for (const auto& [name, card] : table->second) {
        s += "ficha " + name + "\n";
        for (const CardField& f : all.types.at(type).fields) s += "  " + f.id + " = " + all.value(type, name, f.id)->write() + (card.contains(f.id) ? "" : ", o padrão") + "\n";
    }
    return s;
}
static std::optional<Cards> hero_files(const std::string& type, const std::string* cards, std::string& why) {
    Flaws flaws;
    std::vector<Cards::File> both{{std::string("heroi") + Cards::TypeFile, type}};
    if (cards) both.push_back({std::string("heroi") + Cards::CardsFile, *cards});
    auto read = Cards::read(both, flaws);
    if (!read) why = flaws.empty() ? "sem motivo" : flaws[0].say();
    return read;
}
template <auto Read> static std::string text_file(const std::string& text, std::string& why) {  // os que dizem os defeitos em `Flaws`
    Flaws flaws;
    const auto read = Read(text, flaws);
    if (!read) why = flaws.empty() ? "sem motivo" : flaws[0].say();
    return read ? said(*read) : "";
}
static std::string game_file(const std::string& text, std::string& why) {
    int format = 0;
    const auto game = read_game(text, why, &format);
    return game ? said("partida, guardada no formato " + std::to_string(format), *game) : "";
}

// ---- o MCP ----
static const Json* at(const Json& j, std::initializer_list<const char*> path) { const Json* now = &j; for (const char* key : path) if (now) now = now->find(key); return now; }
static std::string text(const Json* j) { const auto* t = j ? j->as<std::string>() : nullptr; return t ? *t : ""; }
static Json ask(Mcp& server, const std::string& method, const std::string& params = "{}") {
    std::string why;
    const auto back = Json::read(server.answer("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"" + method + "\",\"params\":" + params + "}"), why);
    return back ? *back : Json();
}
// A conversa de exemplo: uma chamada por linha, como vai em `params` de tools/call, e todas têm de ser aceitas. O que se entende dela é a cena em que o servidor acaba.
// O número de peça que o servidor inventa muda a cada vez: nas chamadas seguintes e no .esperado ele é <nova-1>, <nova-2>, na ordem em que veio.
static std::string talk(const std::string& calls, std::string& why, const std::string& file) {
    Editor editor;
    Mcp server(editor, file);
    std::vector<std::string> fresh;
    const auto swapped = [&](std::string s, bool to_mask) {
        for (size_t i = 0; i < fresh.size(); i++) {
            const std::string mask = "<nova-" + std::to_string(i + 1) + ">", &from = to_mask ? fresh[i] : mask, &to = to_mask ? mask : fresh[i];
            for (size_t found = s.find(from); found != s.npos; found = s.find(from, found + to.size())) s.replace(found, from.size(), to);
        }
        return s;
    };
    int n = 0;
    for (const std::string& line : lines(calls)) {
        const std::string where = "linha " + std::to_string(++n) + ": ";
        if (line.empty() || line[0] == '#') continue;
        const Json back = ask(server, "tools/call", swapped(line, false));
        const Json* refused = at(back, {"result", "isError"});
        const Json* content = at(back, {"result", "content"});
        const auto* list = content ? content->as<Json::List>() : nullptr;
        if (!refused || !refused->as<bool>() || !list || list->size() != 1) { why = where + "não é uma chamada: " + text(at(back, {"error", "message"})); return ""; }
        const std::string reply = text(list->front().find("text"));
        if (*refused->as<bool>()) { why = where + "o servidor recusa a chamada: " + reply; return ""; }
        if (editor.scene().pieces.contains(reply) && !has(line, "\"" + reply + "\"")) fresh.push_back(reply);
    }
    return swapped(said(editor.scene()), true);
}
static void flatten(const Json& j, const std::string& prefix, std::vector<std::string>& out) {
    if (const auto* inside = j.as<Json::Object>()) { for (const auto& [key, one] : *inside) if (!prefix.empty() || key != "description") flatten(one, prefix.empty() ? key : prefix + "." + key, out); }
    else out.push_back(prefix + "=" + (j.as<std::string>() ? *j.as<std::string>() : j.write()));
}
// A lista que o servidor dá, uma linha por ferramenta e uma por parâmetro, só com o que quebra quem já usa: os nomes, o que é exigido, os tipos e os limites.
// A frase que explica fica de fora, e pode melhorar à vontade; dela só entra o limite do parâmetro que não tem tipo, porque é ali que o servidor o diz.
static std::vector<std::string> photo(const Json& listed) {
    std::vector<std::string> out;
    const Json* tools = at(listed, {"result", "tools"});
    if (const auto* list = tools ? tools->as<Json::List>() : nullptr) for (const Json& tool : *list) {
        const std::string name = text(tool.find("name"));
        std::set<std::string> needed;
        const Json* required = at(tool, {"inputSchema", "required"});
        if (const auto* all = required ? required->as<Json::List>() : nullptr) for (const Json& one : *all) needed.insert(text(&one));
        out.push_back(name);
        const Json* given = at(tool, {"inputSchema", "properties"});
        if (const auto* properties = given ? given->as<Json::Object>() : nullptr) for (const auto& [key, schema] : *properties) {
            std::vector<std::string> parts;
            flatten(schema, "", parts);
            std::string line = name + "." + key + ": " + (needed.contains(key) ? "obrigatório" : "opcional");
            for (const std::string& part : parts) line += "; " + part;
            const std::string about = text(schema.find("description"));
            if (const size_t limit = about.find("Cada número vai de "); !schema.find("type")) line += "; sem type" + (limit == about.npos ? "" : "; diz \"" + about.substr(limit) + "\"");
            out.push_back(line);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}
// A foto guardada contra a lista de agora. Linha que saiu ou mudou quebra; linha nova não quebra, mas tem de entrar na foto, para ficar guardada também.
static std::vector<std::string> strayed(const std::string& kept, const std::vector<std::string>& live, int version) {
    constexpr std::string_view Head = "versão ";
    std::vector<std::string> out;
    std::map<std::string, std::string> was, is;             // de "ferramenta" ou "ferramenta.parametro" para a linha inteira
    const auto key = [](const std::string& line) { return line.substr(0, line.find(": ")); };
    const auto owner = [](const std::string& k) { return k.substr(0, k.find('.')); };
    int told = 0;
    for (const std::string& line : lines(kept)) {
        if (line.empty() || line[0] == '#') continue;
        if (line.starts_with(Head)) told = atoi(line.c_str() + Head.size()); else was[key(line)] = line;
    }
    for (const std::string& line : live) is[key(line)] = line;
    if (told != version) out.push_back("a foto é da versão " + std::to_string(told) + ", e o servidor diz no `initialize` que o conjunto é o " + std::to_string(version) + ": os dois sobem juntos");
    bool broke = false;
    for (const auto& [k, line] : was) {
        const auto now = is.find(k);
        const bool whole = owner(k) == k;
        if (now != is.end() && now->second == line) continue;
        if (now != is.end()) out.push_back(k + " mudou. Era `" + line + "`, e agora é `" + now->second + "`");
        else if (whole) out.push_back("a ferramenta " + k + " saiu da lista, ou mudou de nome");
        else if (is.contains(owner(k))) out.push_back("o parâmetro " + k + " saiu, ou mudou de nome");
        else continue;                                      // saiu com a ferramenta, que já foi dita
        broke = true;
    }
    for (const auto& [k, line] : is) {
        if (was.contains(k)) continue;
        if (owner(k) != k && was.contains(owner(k)) && has(line, ": obrigatório")) out.push_back("o parâmetro " + k + " é novo e obrigatório numa ferramenta que já existia: quem já a chama passa a ser recusado. Dê um padrão a ele"), broke = true;
        else out.push_back("falta na foto a linha `" + line + "`. Acrescentar não quebra e não pede versão nova: ponha a linha em testes/formatos/mcp/ferramentas.txt");
    }
    if (broke) out.push_back("Isto quebra o agente que já usa o servidor. Desfaça, ou suba Mcp::Tools em mcp/include/atelie/mcp.h para " + std::to_string(version + 1) + ", troque a foto, guarde uma conversa nova em testes/formatos/mcp/" +
                             std::to_string(version + 1) + "/ e faça o servidor seguir atendendo a de testes/formatos/mcp/" + std::to_string(version) + "/, que fica onde está (docs/formatos.md). Se a linha só ficou mais larga, como um limite maior "
                             "ou um parâmetro que deixou de ser exigido, não quebra: troque a linha na foto e diga isso no pedido");
    return out;
}

// ---- a regra funciona? Um formato de mentira, com um conversor de verdade ----
// O bilhete: na versão 1 tinha `largura`; na 2 ela passou a se chamar `comprimento`, e veio a `nota`. O leitor de hoje lê os dois, ou não, conforme se pede.
static Kind ticket(bool converts, bool forgets = false, int now = 2) {
    return {"bilhete", now, "a versão do bilhete", [=](const std::string& text, std::string& why) -> std::string {
        std::istringstream in(text);
        std::string word;
        int version = 0;
        std::map<std::string, std::string> fields;
        in >> word >> version;
        if (word != "bilhete" || version < 1) { why = "não é um bilhete"; return ""; }
        if (version > now) { why = "é de um programa mais novo, e este lê até a versão " + std::to_string(now); return ""; }
        if (version < now && !converts) { why = "é da versão " + std::to_string(version); return ""; }
        for (std::string key, value; in >> key >> value;) fields[version < 2 && key == "largura" ? "comprimento" : key] = value;  // o conversor
        return "comprimento " + fields["comprimento"] + "\n" + (forgets ? "" : "nota " + fields["nota"] + "\n");
    }, "o leitor"};
}
static void rule(const fs::path& tmp) {
    const fs::path one = tmp / "bilhete/1/curto.txt", two = tmp / "bilhete/2/longo.txt";
    const auto only = [&](const Kind& k, std::string_view says) { const auto all = complaints(k, tmp); return all.size() == 1 && has(all[0], says); };
    const auto said_by = [&](const Kind& k) { return joined(complaints(k, tmp)); };
    spill(one, "bilhete 1\nlargura 3\n"), spill(one.string() + ".esperado", "comprimento 3\nnota \n");
    spill(two, "bilhete 2\ncomprimento 7\nnota oi\n"), spill(two.string() + ".esperado", "comprimento 7\nnota oi\n");
    check(complaints(ticket(true), tmp).empty(), "versão nova, com o exemplo da anterior guardado e um conversor que o lê, passa:" + said_by(ticket(true)));
    check(only(ticket(false), "bilhete/1/curto.txt: o leitor de hoje, na versão 2, recusa este exemplo da versão 1: é da versão 1. Mudança que quebra exige conversor"), "subir a versão sem conversor cai, dizendo que falta o conversor:" + said_by(ticket(false)));
    check(has(said_by(ticket(true, true)), "bilhete/2/longo.txt: o leitor não entende mais este exemplo como antes. Na linha 2 do .esperado está `nota oi`, e o leitor deu `<fim>`. Se a mudança é de propósito, ela quebra: suba a versão do bilhete para 3"),
          "tirar um campo sem subir a versão cai, dizendo a linha e o que fazer:" + said_by(ticket(true, true)));
    spill(one.string() + ".esperado", "comprimento 4\nnota \n");
    check(only(ticket(true), "bilhete/1/curto.txt: o conversor da versão 1 não dá mais o que dava. Na linha 1 do .esperado está `comprimento 4`, e o leitor deu `comprimento 3`."), "conversor que passa a dar outra coisa cai:" + said_by(ticket(true)));
    spill(one.string() + ".esperado", "comprimento 3\nnota \n");
    check(only(ticket(true, false, 3), "bilhete: a versão 3 não tem exemplo em testes/formatos/bilhete/3/. Quem sobe a versão guarda um exemplo da versão nova"), "subir a versão sem guardar o exemplo novo cai:" + said_by(ticket(true, false, 3)));
    check(only(ticket(true, false, 1), "bilhete: há exemplos da versão 2 em testes/formatos/bilhete/2/, e o leitor de hoje vai até a 1. Falta subir a versão do bilhete."), "exemplo de uma versão que o código não tem cai:" + said_by(ticket(true, false, 1)));
    fs::remove(two.string() + ".esperado");
    check(only(ticket(true), "bilhete/2/longo.txt: falta o .esperado ao lado. Confira se é isto que o exemplo quer dizer, e grave:\ncomprimento 7\nnota oi\n"), "exemplo sem o resultado ao lado cai, e mostra o que gravar:" + said_by(ticket(true)));
    spill(two.string() + ".esperado", "comprimento 7\nnota oi\n");
    const std::string kept_fields = "coisa a\n  cor = 1, o de costume\ncoisa b\n  peso = 2\n";
    const auto fresh = [&](const char* got) { return without_new_defaults(got, kept_fields) == kept_fields; };
    check(fresh("coisa a\n  cor = 1, o de costume\n  peso = 0, o de costume\ncoisa b\n  peso = 2\n"), "campo novo com padrão passa sem mexer no .esperado, mesmo que outra coisa tenha um de mesmo nome");
    check(!fresh("coisa a\n  cor = 5, o de costume\ncoisa b\n  peso = 2\n"), "o padrão que muda continua caindo");
    check(!fresh("coisa a\n  cor = 1, o de costume\n  peso = 9\ncoisa b\n  peso = 2\n"), "e valor que o exemplo não escreveu nem é o de costume também");
    fs::remove_all(tmp / "bilhete/1");
    check(only(ticket(true), "bilhete: a versão 1 não tem exemplo em testes/formatos/bilhete/1/. Exemplo de versão anterior não se apaga"), "apagar o exemplo da versão anterior cai:" + said_by(ticket(true)));
    spill(tmp / "bilhete/antiga/x.txt", "bilhete 1\n");
    check(has(said_by(ticket(true)), "a pasta testes/formatos/bilhete/antiga/ não é uma versão"), "pasta que não é versão é apontada");
    check(complaints(ticket(true), tmp / "nada").size() == 2, "e formato sem pasta nenhuma não passa calado");

    const std::string kept = "# a foto\nversão 4\ncriar\ncriar.em: opcional; sem type; diz \"Cada número vai de -5 a 5\"\ncriar.nome: obrigatório; maxLength=200; type=string\nver\n";
    const std::vector<std::string> same{"criar", "criar.em: opcional; sem type; diz \"Cada número vai de -5 a 5\"", "criar.nome: obrigatório; maxLength=200; type=string", "ver"};
    const auto with = [&](size_t at, const char* line) { auto live = same; if (line) live[at] = line; else live.erase(live.begin() + long(at)); return joined(strayed(kept, live, 4)); };
    const auto plus = [&](const char* line) { auto live = same; live.emplace_back(line); return strayed(kept, live, 4); };
    check(strayed(kept, same, 4).empty(), "a lista igual à foto passa:" + joined(strayed(kept, same, 4)));
    check(has(with(2, "criar.nome: obrigatório; maxLength=100; type=string"), "criar.nome mudou. Era `criar.nome: obrigatório; maxLength=200; type=string`, e agora é `criar.nome: obrigatório; maxLength=100; type=string`") &&
          has(with(2, "criar.nome: obrigatório; maxLength=100; type=string"), "suba Mcp::Tools em mcp/include/atelie/mcp.h para 5"), "limite que muda cai, dizendo como era e o que fazer");
    check(has(with(1, "criar.em: opcional; sem type; diz \"Cada número vai de -1 a 1\""), "criar.em mudou"), "também o limite que o servidor só diz na frase");
    check(has(with(2, "criar.titulo: obrigatório; maxLength=200; type=string"), "o parâmetro criar.nome saiu, ou mudou de nome") && has(with(2, "criar.titulo: obrigatório; maxLength=200; type=string"), "criar.titulo é novo e obrigatório"), "parâmetro que muda de nome cai");
    check(has(with(3, nullptr), "a ferramenta ver saiu da lista") && has(with(3, nullptr), "Isto quebra o agente"), "ferramenta que sai cai");
    check(plus("medir").size() == 1 && has(plus("medir")[0], "falta na foto a linha `medir`. Acrescentar não quebra e não pede versão nova"), "ferramenta nova não quebra, mas tem de entrar na foto:" + joined(plus("medir")));
    check(plus("ver.como: opcional; type=string").size() == 1 && has(plus("ver.como: opcional; type=string")[0], "Acrescentar não quebra"), "parâmetro novo com padrão também não quebra");
    check(has(joined(plus("ver.como: obrigatório; type=string")), "ver.como é novo e obrigatório numa ferramenta que já existia") && has(joined(plus("ver.como: obrigatório; type=string")), "Isto quebra"), "parâmetro novo e exigido quebra");
    check(strayed(kept, same, 5).size() == 1 && has(strayed(kept, same, 5)[0], "a foto é da versão 4, e o servidor diz no `initialize` que o conjunto é o 5"), "a versão da foto e a do servidor sobem juntas");
}

// ---- os formatos de verdade ----
// A soma da partida, feita aqui: para escrever uma de um Ateliê que ainda não existe.
static std::string sealed(const std::string& rest) {
    uint32_t c = ~0u;
    for (const char b : rest) { c ^= uint8_t(b); for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1; }
    char b[32];
    snprintf(b, sizeof b, "soma = \"%08x\"\n", c ^ ~0u);
    return b + rest;
}
static void files(const fs::path& folder, const fs::path& tmp, const std::string& guide) {
    const std::string heroes = slurp(folder / "tipo/1/heroi.tipo.toml");  // o tipo dos exemplos de fichas, de qualquer versão delas
    const Kind kinds[] = {{"cena", Scene::Format, "Scene::Format (nucleo/include/atelie/scene.h)", text_file<Scene::read>}, {"contrato", Tool::Format, "Tool::Format (nucleo/include/atelie/tool.h)", text_file<Tool::read>},
                          {"partida", Saves::Format, "Saves::Format (nucleo/include/atelie/save.h)", game_file},
                          {"material", MaterialFile::Format, "MaterialFile::Format (nucleo/include/atelie/material.h)", text_file<MaterialFile::read>},
                          {"mapa", TileMap::Format, "TileMap::Format (nucleo/include/atelie/tilemap.h)", text_file<TileMap::read>},
                          {"quadros", FramesFormat, "FramesFormat (nucleo/include/atelie/frames_file.h)", text_file<read_frames>},
                          {"personagem", CharacterRecipe::Format, "CharacterRecipe::Format (nucleo/include/atelie/character.h)", text_file<read_recipe>},
                          {"tipo", Cards::Format, "Cards::Format (nucleo/include/atelie/cards.h)", [](const std::string& text, std::string& why) { const auto read = hero_files(text, nullptr, why); return read ? said(read->types.at("heroi")) : ""; }},
                          {"fichas", Cards::Format, "Cards::Format (nucleo/include/atelie/cards.h)", [&](const std::string& text, std::string& why) { const auto read = hero_files(heroes, &text, why); return read ? said(*read, "heroi") : ""; }},
                          {"projeto", Project::Format, "Project::Format (nucleo/include/atelie/project.h)", text_file<Project::read>},
                          {"extensao", Extension::Format, "Extension::Format (nucleo/include/atelie/extension.h)", text_file<Extension::read>},
                          {"tela", GameScreen::Format, "GameScreen::Format (nucleo/include/atelie/screen.h)", text_file<GameScreen::read_file>},
                          {"idioma", Language::Format, "Language::Format (nucleo/include/atelie/language.h)", text_file<Language::read>},
                          {"evento", EventFile::Format, "EventFile::Format (nucleo/include/atelie/event.h)", text_file<EventFile::read>},
                          {"estado", StateFile::Format, "StateFile::Format (nucleo/include/atelie/event.h)", text_file<StateFile::read>},
                          {"roteiro", EventTests::Format, "EventTests::Format (nucleo/include/atelie/event.h)", text_file<EventTests::read>},
                          {"opcoes", Settings::Format, "Settings::Format (nucleo/include/atelie/settings.h)", options_file},
                          {"mcp", Mcp::Tools, "Mcp::Tools (mcp/include/atelie/mcp.h)", [&](const std::string& calls, std::string& why) { return talk(calls, why, (tmp / "conversa.cena.toml").string()); }, "o servidor"}};
    for (const Kind& k : kinds) {
        const auto wrong = complaints(k, folder);
        check(wrong.empty(), k.name + ": os exemplos de cada versão são lidos e entendidos como estão guardados:" + joined(wrong));
        const bool told = std::ranges::any_of(lines(guide), [&](const std::string& row) { return row.starts_with("| " + k.name + " |") && row.ends_with("| " + std::to_string(k.now) + " |"); });
        check(told, "docs/formatos.md diz a versão de hoje: falta na tabela a linha `| " + k.name + " | … | " + std::to_string(k.now) + " |`");
    }

    // O arquivo de um Ateliê mais novo é recusado por isso, com um motivo só, e o leitor diz até onde lê. O resto do arquivo pode ser novidade, e não defeito.
    Flaws flaws;
    std::string why;
    const std::string next = "formato = " + std::to_string(Scene::Format + 1) + "\n", novelty = "coisa = {de = \"um jeito que ainda não existe\"}\n";
    const auto only = [&](const std::string& says) { return flaws.size() == 1 && flaws[0].say() == says ? "" : "; disse: " + (flaws.empty() ? "nada" : flaws[0].say()); };  // a conta vem antes do recado, em linhas separadas
    const bool scene = !Scene::read("[cena]\n" + next + "tipo = \"5d\"\n" + novelty, flaws);
    const std::string of_scene = only("linha 2, cena, formato: foi gravada por um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Scene::Format));
    check(scene && of_scene.empty(), "a cena de um Ateliê mais novo é recusada dizendo isso, e até que formato este lê" + of_scene);
    const bool tool = !Tool::read("[ferramenta]\nformato = " + std::to_string(Tool::Format + 1) + "\n" + novelty, flaws);
    const std::string of_tool = only("linha 2, ferramenta, formato: foi escrito para um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Tool::Format));
    check(tool && of_tool.empty(), "o contrato também" + of_tool);
    const bool material = !MaterialFile::read("[material]\nformato = " + std::to_string(MaterialFile::Format + 1) + "\n" + novelty, flaws);
    const std::string of_material = only("linha 2, formato: foi escrito para um Ateliê mais novo do que este, que lê até o formato " + std::to_string(MaterialFile::Format));
    check(material && of_material.empty(), "o material" + of_material);
    const bool map = !TileMap::read("[mapa]\nformato = " + std::to_string(TileMap::Format + 1) + "\n" + novelty, flaws);
    const std::string of_map = only("linha 2, mapa, formato: foi gravado por um Ateliê mais novo do que este, que lê até o formato " + std::to_string(TileMap::Format));
    check(map && of_map.empty(), "o mapa de azulejos" + of_map);
    const bool frames = !read_frames("[folha]\nformato = " + std::to_string(FramesFormat + 1) + "\n" + novelty, flaws);
    const std::string of_frames = only("linha 2, folha, formato: foi gravada por um Ateliê mais novo do que este, que lê até o formato " + std::to_string(FramesFormat));
    check(frames && of_frames.empty(), "a folha de quadros" + of_frames);
    const bool project = !Project::read("[projeto]\nformato = " + std::to_string(Project::Format + 1) + "\n" + novelty, flaws);
    const std::string of_project = only("linha 2, projeto, formato: foi gravado por um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Project::Format));
    check(project && of_project.empty(), "o projeto" + of_project);
    const bool recipe = !read_recipe("[personagem]\nformato = " + std::to_string(CharacterRecipe::Format + 1) + "\n" + novelty, flaws);
    const std::string of_recipe = only("linha 2, personagem, formato: foi escrita para um Ateliê mais novo do que este, que lê até o formato " + std::to_string(CharacterRecipe::Format));
    check(recipe && of_recipe.empty(), "a receita de personagem" + of_recipe);
    const bool screen = !GameScreen::read_file("[tela]\nformato = " + std::to_string(GameScreen::Format + 1) + "\n" + novelty + "\n[dado]\ntipo = \"dado\"\n", flaws);
    const std::string of_screen = only("linha 2, tela, formato: foi feita para um Ateliê mais novo do que este, que lê até o formato " + std::to_string(GameScreen::Format));
    check(screen && of_screen.empty(), "a tela do jogo" + of_screen);
    const std::string table = "foi gravado por um Ateliê mais novo do que este, que lê até o formato ";
    const bool language = !Language::read("[idioma]\nformato = " + std::to_string(Language::Format + 1) + "\n" + novelty, flaws);
    const std::string of_language = only("linha 2, idioma, formato: " + table + std::to_string(Language::Format));
    check(language && of_language.empty(), "o idioma" + of_language);
    const bool event = !EventFile::read("[evento]\nformato = " + std::to_string(EventFile::Format + 1) + "\n" + novelty, flaws);
    const std::string of_event = only("linha 2, evento, formato: " + table + std::to_string(EventFile::Format));
    check(event && of_event.empty(), "o evento" + of_event);
    const bool state = !StateFile::read("[estado]\nformato = " + std::to_string(StateFile::Format + 1) + "\n" + novelty, flaws);
    const std::string of_state = only("linha 2, estado, formato: " + table + std::to_string(StateFile::Format));
    check(state && of_state.empty(), "o estado do começo" + of_state);
    const bool cases = !EventTests::read("[teste]\nformato = " + std::to_string(EventTests::Format + 1) + "\n" + novelty, flaws);
    const std::string of_cases = only("linha 2, teste, formato: " + table + std::to_string(EventTests::Format));
    check(cases && of_cases.empty(), "o teste dos eventos" + of_cases);
    Settings options;
    const bool refused = !options.read("[opcoes]\nformato = " + std::to_string(Settings::Format + 1) + "\n" + novelty, flaws);
    const std::string of_options = only("linha 2, opcoes, formato: " + table + std::to_string(Settings::Format));
    check(refused && of_options.empty(), "e as opções da pessoa" + of_options);
    const std::string newer = "formato = " + std::to_string(Cards::Format + 1) + "\n" + novelty, both = "foi escrito para um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Cards::Format), strange = "[fichas]\n" + newer;
    check(!hero_files("[tipo]\n" + newer, nullptr, why) && why == "heroi.tipo.toml: linha 2, tipo, formato: " + both, "o tipo de ficha; disse: " + why);
    check(!hero_files(heroes, &strange, why) && why == "heroi.fichas.toml: linha 2, fichas, formato: " + both, "as fichas; disse: " + why);
    const bool game = !read_game(sealed("formato = " + std::to_string(Saves::Format + 1) + "\n" + novelty), why);
    check(game && why == "foi gravada por um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Saves::Format), "e a partida; disse: " + why);
}
static void server(const fs::path& folder, const std::string& version, const std::string& guide) {
    Editor editor;
    Mcp mcp(editor);
    const Json hello = ask(mcp, "initialize", "{\"protocolVersion\":\"2025-06-18\",\"capabilities\":{},\"clientInfo\":{\"name\":\"teste\",\"version\":\"1\"}}");
    const Json* tools = at(hello, {"result", "_meta", "atelie/ferramentas"});
    const auto* info = at(hello, {"result", "serverInfo"}) ? at(hello, {"result", "serverInfo"})->as<Json::Object>() : nullptr;
    check(!version.empty() && text(at(hello, {"result", "serverInfo", "version"})) == version, "no `initialize`, o servidor diz a versão do Ateliê, a do arquivo VERSAO: " + hello.write());
    check(tools && *tools == Json(Mcp::Tools), "e a versão do conjunto de ferramentas, em _meta");
    check(info && info->size() == 2, "o serverInfo fica só com o que o protocolo define, nome e versão");
    check(text(at(ask(mcp, "initialize", "{\"protocolVersion\":\"2999-01-01\"}"), {"result", "protocolVersion"})) == "2025-06-18", "a um protocolo mais novo, que ele não fala, responde com o mais novo que fala, como o MCP manda");
    check(has(guide, "`_meta`") && has(guide, "`atelie/ferramentas`"), "docs/formatos.md diz onde o servidor põe a versão das ferramentas");

    const auto wrong = strayed(slurp(folder / "mcp/ferramentas.txt"), photo(ask(mcp, "tools/list")), Mcp::Tools);
    check(wrong.empty(), "as ferramentas que o servidor dá são as da foto, em testes/formatos/mcp/ferramentas.txt:" + joined(wrong));
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--foto") {    // a foto de agora, para pôr em testes/formatos/mcp/ferramentas.txt depois de conferir
        Editor editor;
        Mcp mcp(editor);
        printf("versão %d\n", Mcp::Tools);
        for (const std::string& line : photo(ask(mcp, "tools/list"))) printf("%s\n", line.c_str());
        return 0;
    }
    if (argc != 3) return 2;
    const fs::path folder = argv[1];
    const fs::path tmp = fs::temp_directory_path() / ("atelie-formatos-" + std::to_string(std::random_device{}()));
    const std::string guide = slurp(folder / "../../docs/formatos.md");
    rule(tmp), files(folder, tmp, guide), server(folder, argv[2], guide);
    fs::remove_all(tmp);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
