// SPDX-License-Identifier: MIT
#include "atelie/commands.h"

#include <algorithm>
#include <cmath>

namespace atelie {
constexpr const char* TheScene = "cena";

void Change::keep(const std::string& id) {
    if (before.contains(id)) return;
    const auto i = live.pieces.find(id);
    before[id] = id == TheScene ? std::optional(live.self) : i == live.pieces.end() ? std::nullopt : std::optional(i->second);
}
Piece& Change::edit(const std::string& id) { keep(id); return id == TheScene ? live.self : live.pieces[id]; }
void Change::remove(const std::string& id) { for (auto& [gone, p] : live.remove(id)) if (!before.contains(gone)) before[gone] = std::move(p); }

// ---- os que já vêm ----
static std::string text(const Arguments& a, std::string_view name) { const auto i = a.find(name); const auto* t = i == a.end() ? nullptr : i->second.as<std::string>(); return t ? *t : ""; }
static std::string create(Change& c, const Arguments& a) {
    const std::string id = a.contains("numero") ? text(a, "numero") : c.scene().new_id(text(a, "nome"));
    if (c.scene().pieces.contains(id)) return "numero: já há uma peça " + id;
    if (id == TheScene) return "numero: este é o da própria cena";
    Piece& p = c.edit(id);
    p.name = text(a, "nome"), p.parent = text(a, "pai"), c.made = id;
    if (const auto at = a.find("em"); at != a.end()) p.fields.insert_or_assign("lugar.em", at->second);
    return "";
}
static std::string copy(Change& c, const Arguments& a) {
    const std::string from = text(a, "peca");
    std::map<std::string, std::string> twin;                // de cada peça para a cópia dela
    std::vector<std::string> next{from};
    std::map<std::string, std::vector<std::string>> inside;
    for (const auto& [id, p] : c.scene().pieces) inside[p.parent].push_back(id);
    while (!next.empty()) {
        const std::string id = next.back();
        next.pop_back();
        Piece p = c.scene().pieces.at(id);                  // a original fica: isto é outra
        const std::string made = c.scene().new_id(p.name);
        if (const auto up = twin.find(p.parent); up != twin.end()) p.parent = up->second;
        twin[id] = made, c.edit(made) = std::move(p);
        for (const std::string& child : inside[id]) next.push_back(child);
    }
    c.made = twin[from];
    if (const auto at = a.find("em"); at != a.end()) c.edit(c.made).fields.insert_or_assign("lugar.em", at->second);
    return "";
}
static Command placing(const char* name, const char* about, const char* parameter, const char* field) {
    return {name, about, {{"peca", "a peça", Rule::OnePiece}, {parameter, "", Rule::Any, 0, 0, true, field}},
            [parameter, field](Change& c, const Arguments& a) { c.edit(text(a, "peca")).fields.insert_or_assign(field, a.find(parameter)->second); return std::string(); }};
}
static Command wording(const char* name, const char* about, Rule rule, std::string Piece::*what) {
    const std::string parameter = rule.name;
    return {name, about, {{"peca", "a peça, ou cena", Rule::PieceOrScene}, std::move(rule)}, [parameter, what](Change& c, const Arguments& a) { c.edit(text(a, "peca")).*what = text(a, parameter); return std::string(); }};
}
Editor::Editor(Scene scene) : live(std::move(scene)) {
    teach(Rule{"lugar.em", "o lugar a partir do pai: [x, y] em pontos na cena 2D, [x, y, z] em metros na 3D"});
    teach(Rule{"lugar.giro", "o giro em graus: um número na cena 2D, [x, y, z] na 3D", Rule::Any, -36000, 36000});
    teach(Rule{"lugar.escala", "quantas vezes maior: um número, ou um para cada lado; negativo espelha", Rule::Any, -10000, 10000});
    const Rule name{"nome", "como a pessoa a chama", Rule::Text, 0, 200};
    teach(Command{"criar", "Cria uma peça e diz o número dela.", {name, {"numero", "o número fixo dela, se quiser escolher", Rule::Text, 0, 80, false}, {"pai", "a peça em que ela fica", Rule::OnePiece, 0, 0, false}, {"em", "", Rule::Any, 0, 0, false, "lugar.em"}}, create});
    teach(Command{"copiar", "Faz outra igual, com tudo o que está nela, e diz o número da nova.", {{"peca", "a peça", Rule::OnePiece}, {"em", "", Rule::Any, 0, 0, false, "lugar.em"}}, copy});
    teach(Command{"apagar", "Tira a peça e tudo o que está nela.", {{"peca", "a peça", Rule::OnePiece}}, [](Change& c, const Arguments& a) { c.remove(text(a, "peca")); return std::string(); }});
    teach(placing("mover", "Põe a peça num lugar.", "em", "lugar.em"));
    teach(placing("girar", "Vira a peça para um lado.", "giro", "lugar.giro"));
    teach(placing("escalar", "Muda o tamanho da peça.", "escala", "lugar.escala"));
    teach(wording("nomear", "Muda o nome. O número continua o mesmo.", name, &Piece::name));
    teach(wording("anotar", "Deixa um recado na peça. Vazio tira o que havia.", {"nota", "o recado", Rule::Text, 0, 10000}, &Piece::note));
    teach(Command{"prender", "Põe a peça dentro de outra. Ela passa a ser medida a partir do novo pai.", {{"peca", "a peça", Rule::OnePiece}, {"pai", "a outra; sem isto, a peça fica solta na cena", Rule::OnePiece, 0, 0, false}},
                  [](Change& c, const Arguments& a) { c.edit(text(a, "peca")).parent = text(a, "pai"); return std::string(); }});
    const Rule field{"campo", "parte.campo, como vida.maxima", Rule::Text, 0, 80};
    teach(Command{"mudar", "Dá um valor a um campo da peça, ou da cena.", {{"peca", "a peça, ou cena", Rule::PieceOrScene}, field, {"valor", "conforme o campo", Rule::Any, -1e300, 1e300}},
                  [](Change& c, const Arguments& a) { c.edit(text(a, "peca")).fields.insert_or_assign(text(a, "campo"), a.find("valor")->second); return std::string(); }});
    teach(Command{"tirar", "Tira um campo da peça, ou da cena.", {{"peca", "a peça, ou cena", Rule::PieceOrScene}, field},
                  [](Change& c, const Arguments& a) { return c.edit(text(a, "peca")).fields.erase(text(a, "campo")) ? std::string() : "campo: ela não tem " + text(a, "campo"); }});
}

void Editor::teach(Command c) {
    const auto same = std::find_if(known.begin(), known.end(), [&](const Command& k) { return k.name == c.name; });
    if (same == known.end()) known.push_back(std::move(c)); else *same = std::move(c);
}

// ---- conferir e rodar ----
std::string Editor::check(const Rule& r, const Value& v) const {
    const auto* n = v.as<double>();
    const auto* t = v.as<std::string>();
    if (r.kind == Rule::Yes && !v.as<bool>()) return "é true ou false";
    if ((r.kind == Rule::Number || r.kind == Rule::Whole) && !n) return "é um número";
    if (r.kind >= Rule::Text && !t) return r.kind == Rule::Text ? "é um \"texto\"" : "é o \"numero\" de uma peça";
    if (r.kind == Rule::Whole && *n != std::floor(*n)) return "é um número inteiro, sem vírgula";
    if (r.kind == Rule::PieceOrScene && *t == TheScene) return "";
    if (r.kind >= Rule::OnePiece) return live.pieces.contains(*t) ? "" : "não há peça " + *t;
    const auto far = [&](double x) { return !(x >= r.least && x <= r.most); };
    const auto limits = [&](double x) { return Value(x).write() + " passa do limite, que vai de " + Value(r.least).write() + " a " + Value(r.most).write(); };
    if (n && far(*n)) return limits(*n);
    if (const auto* list = v.as<Value::Numbers>()) for (const double x : *list) if (far(x)) return limits(x);
    if (t) if (const auto letters = std::count_if(t->begin(), t->end(), [](char c) { return (uint8_t(c) & 0xC0) != 0x80; }); double(letters) > r.most) return "tem " + std::to_string(letters) + " letras, e cabem " + Value(r.most).write();
    return "";
}
std::string Editor::apply(Change& change, std::string_view name, const Arguments& with) const {
    const auto c = std::find_if(known.begin(), known.end(), [&](const Command& k) { return k.name == name; });
    if (c == known.end()) {
        std::string all;
        for (const Command& k : known) all += (all.empty() ? "" : ", ") + k.name;
        return "não há o comando " + std::string(name) + ". Há " + all;
    }
    const std::string at = c->name + ": ";
    for (const auto& [given, v] : with) if (std::none_of(c->rules.begin(), c->rules.end(), [&](const Rule& r) { return r.name == given; })) return at + "não usa " + given;
    for (const Rule& r : c->rules) {
        const auto given = with.find(r.name);
        const auto field = fields.find(r.field);
        if (given == with.end()) { if (r.needed) return at + "falta " + r.name + ", " + (field == fields.end() ? r.about : field->second.about); continue; }
        if (const std::string wrong = check(field == fields.end() ? r : field->second, given->second); !wrong.empty()) return at + r.name + ": " + wrong;
    }
    if (const auto known_field = fields.find(text(with, "campo")); known_field != fields.end() && with.contains("valor"))
        if (const std::string wrong = check(known_field->second, with.find("valor")->second); !wrong.empty()) return at + known_field->first + ": " + wrong;
    if (const std::string wrong = c->run(change, with); !wrong.empty()) return at + wrong;
    std::vector<std::string> touched;
    for (const auto& [id, p] : change.before) touched.push_back(id);
    const Flaws flaws = live.flaws(touched);
    return flaws.empty() ? "" : at + flaws[0].say();
}
std::string Editor::apply(Change& change, std::string_view line) const {
    const auto space = [&] { while (!line.empty() && (line[0] == ' ' || line[0] == '\t')) line.remove_prefix(1); };
    const auto word = [&] { space(); const size_t end = std::min(line.find_first_of(" \t="), line.size()); const std::string w(line.substr(0, end)); line.remove_prefix(end), space(); return w; };
    const std::string name = word();
    Arguments with;
    while (!line.empty()) {
        const std::string key = word();
        if (key.empty() || line.empty() || line[0] != '=') return name + ": depois do comando vem nome=valor, como peca=\"mesa\"";
        line.remove_prefix(1), space();
        std::string why;
        const auto v = Value::read(line, why);
        if (!v) return name + ": " + key + ": " + why;
        if (!line.empty() && line[0] != ' ' && line[0] != '\t') return name + ": " + key + ": sobrou algo depois do valor";
        if (!with.emplace(key, *v).second) return name + ": " + key + " veio duas vezes";
        space();
    }
    return apply(change, name, with);
}
Answer Editor::finish(Change& change, std::string wrong, std::string what) {
    if (!wrong.empty()) {
        for (const auto& [id, p] : change.before) put(id, p);
        return {false, std::move(wrong)};
    }
    Step step{std::move(what), {}};
    for (auto& [id, p] : change.before) {
        const auto i = live.pieces.find(id);
        auto after = id == TheScene ? std::optional(live.self) : i == live.pieces.end() ? std::nullopt : std::optional(i->second);
        if (after != p) step.pieces.emplace(id, std::pair{std::move(p), std::move(after)});
    }
    if (!step.pieces.empty()) steps.resize(now), steps.push_back(std::move(step)), now++;  // o que não mudou nada não vira passo
    return {true, change.made};
}
Answer Editor::run(std::string_view name, const Arguments& with) { Change c(live); std::string wrong = apply(c, name, with); return finish(c, std::move(wrong), std::string(name)); }
Answer Editor::run(std::string_view line) { return run(std::vector<std::string>{std::string(line)}); }
Answer Editor::run(const std::vector<std::string>& lines) {
    Change c(live);
    std::string wrong, what;
    for (size_t i = 0; i < lines.size() && wrong.empty(); i++) {
        wrong = apply(c, lines[i]), what += (i ? "; " : "") + lines[i];
        if (!wrong.empty() && lines.size() > 1) wrong = "comando " + std::to_string(i + 1) + ", " + wrong;
    }
    return finish(c, std::move(wrong), std::move(what));
}

// ---- desfazer ----
void Editor::put(const std::string& id, const std::optional<Piece>& p) {
    if (id == TheScene) live.self = *p;
    else if (p) live.pieces.insert_or_assign(id, *p);
    else live.pieces.erase(id);
}
std::string Editor::undo() {
    if (!now) return "";
    const Step& s = steps[--now];
    for (const auto& [id, p] : s.pieces) put(id, p.first);
    return s.what;
}
std::string Editor::redo() {
    if (now == steps.size()) return "";
    const Step& s = steps[now++];
    for (const auto& [id, p] : s.pieces) put(id, p.second);
    return s.what;
}
}  // namespace atelie
