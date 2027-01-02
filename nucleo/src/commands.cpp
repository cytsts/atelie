// SPDX-License-Identifier: MIT
#include "atelie/commands.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace atelie {
constexpr const char* TheScene = "cena";
static bool inner(const std::string& id) { return id.find('/') != id.npos; }

void Change::keep(const std::string& id) {
    if (before.contains(id)) return;
    const auto i = live.pieces.find(id);
    before[id] = id == TheScene ? std::optional(live.self) : i == live.pieces.end() ? std::nullopt : std::optional(i->second);
}
Piece& Change::edit(const std::string& id) {
    keep(id);
    if (id == TheScene) return live.self;
    if (!inner(id) || !library) return live.pieces[id];
    opened.insert(id);
    if (auto p = library->piece(live, id)) return live.pieces[id] = std::move(*p);
    return live.pieces[id];
}
void Change::same_changes(const std::string& from, const std::string& to) {
    std::vector<std::pair<std::string, Piece>> list;
    for (auto i = live.pieces.lower_bound(from + "/"); i != live.pieces.end() && i->first.starts_with(from + "/"); ++i) list.emplace_back(to + i->first.substr(from.size()), i->second);
    for (auto& [id, p] : list) keep(id), live.pieces[id] = std::move(p);
}
std::string Change::trim() {
    for (const std::string& id : std::exchange(opened, {})) {
        const auto i = live.pieces.find(id);
        if (i == live.pieces.end()) continue;               // o comando a tirou, e ela volta a ser a original
        const auto was = library->original(live, id);
        if (!was) return "não há peça " + id;
        if (i->second.parent != was->parent && !i->second.parent.empty()) return id + ", pai: a peça de dentro fica onde a original a pôs";
        if (i->second.name.empty() && !was->name.empty()) return id + ", nome: a original tem um, e vazio quer dizer igual ao dela";
        if (i->second.note.empty() && !was->note.empty()) return id + ", nota: a original tem uma, e vazio quer dizer igual à dela";
        i->second = difference(i->second, *was);
        if (i->second == Piece{}) live.pieces.erase(i);
    }
    return "";
}
void Change::remove(const std::string& id) {
    for (auto& [out, p] : live.remove(id)) {
        const auto was = before.try_emplace(out, std::move(p)).first;
        if (was->second && !inner(out)) gone.insert(out);   // a que nasceu neste mesmo pedido não é perda
    }
}
Card& Change::card(const std::string& type, const std::string& name) {
    const Card* was = set.find(type, name);
    cards_before.try_emplace({type, name}, was ? std::optional(*was) : std::nullopt);
    return set.cards[type][name];
}
void Change::remove_card(const std::string& type, const std::string& name) {
    const auto table = set.cards.find(type);
    const Card* was = set.find(type, name);
    if (!was) return;
    cards_before.try_emplace({type, name}, *was);
    const auto named = first_names.extract({type, name});   // trocar o nome antes de apagar não a tira da conta
    if (const CardId first{type, named ? named.mapped() : name}; cards_before.at(first)) gone_cards.insert(first);  // a que nasceu neste mesmo pedido não é perda
    table->second.erase(name);
    if (table->second.empty()) set.cards.erase(table);       // o tipo sem ficha nenhuma não tem tabela
}
void Change::rename_card(const std::string& type, const std::string& from, const std::string& to) {
    const Card* was = set.find(type, from);
    if (!was || from == to) return;
    Card moved = *was;
    const auto named = first_names.find({type, from});
    const std::string first = named == first_names.end() ? from : named->second;
    const bool lost = gone_cards.contains({type, first});
    remove_card(type, from), remove_card(type, to);          // a que já tinha esse nome sai do lugar, e conta como perda
    card(type, to) = std::move(moved);
    if (!lost) gone_cards.erase({type, first});
    first_names[{type, to}] = first;
}

// ---- os que já vêm ----
static std::string text(const Arguments& a, std::string_view name) { const auto i = a.find(name); const auto* t = i == a.end() ? nullptr : i->second.as<std::string>(); return t ? *t : ""; }
std::string create_piece(Change& c, const Arguments& a) {
    const std::string id = a.contains("numero") ? text(a, "numero") : c.new_id(text(a, "nome"));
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
        if (twin.contains(id)) continue;                    // só numa cena com pais em círculo, e a conferência a recusa depois
        Piece p = c.scene().pieces.at(id);                  // a original fica: isto é outra
        const std::string made = c.new_id(p.name);
        if (const auto up = twin.find(p.parent); up != twin.end()) p.parent = up->second;
        twin[id] = made, c.edit(made) = std::move(p), c.same_changes(id, made);
        for (const std::string& child : inside[id]) next.push_back(child);
    }
    c.made = twin[from];
    if (const auto at = a.find("em"); at != a.end()) c.edit(c.made).fields.insert_or_assign("lugar.em", at->second);
    if (a.contains("nome")) c.edit(c.made).name = text(a, "nome");
    return "";
}
static std::string use(Change& c, const Arguments& a) {
    const std::string file = text(a, "arquivo"), name = file.substr(file.rfind('/') + 1);
    Arguments with = a;
    with.erase("arquivo");
    if (!a.contains("nome")) with.insert_or_assign("nome", name.substr(0, name.find('.')));
    if (const std::string wrong = create_piece(c, with); !wrong.empty()) return wrong;
    c.edit(c.made).fields.insert_or_assign("cena.arquivo", file);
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
// ---- as fichas ----
// Por que não se pode fazer isto com a ficha: o tipo não existe, o nome não serve, ou ela já existe, ou ainda não. `there` é como ela tem de estar.
static std::string card_refused(const Cards& all, const std::string& type, const std::string& name, bool there, const char* parameter = "nome") {
    if (const std::string wrong = all.lacks(type); !wrong.empty()) return "tipo: " + wrong;
    if (!good_card_name(name)) return parameter + (": " + all.flaw(type, name));
    if (bool(all.find(type, name)) == there) return "";
    return parameter + std::string(there ? ": não há a ficha " : ": já há a ficha ") + name + " em " + type;
}
static std::string rename_card(Change& c, const Arguments& a) {
    const std::string type = text(a, "tipo"), name = text(a, "nome"), fresh = text(a, "novo");
    if (const std::string wrong = card_refused(c.cards(), type, name, true); !wrong.empty()) return wrong;
    if (fresh == name) return "";
    if (const std::string wrong = card_refused(c.cards(), type, fresh, false, "novo"); !wrong.empty()) return wrong;
    c.rename_card(type, name, fresh);
    for (const auto& [id, t] : c.cards().types) for (const CardField& f : t.fields) {  // quem apontava para ela passa a apontar para o nome novo
        std::vector<std::string> pointing;
        const auto table = c.cards().cards.find(id);
        if (f.points != type || table == c.cards().cards.end()) continue;
        for (const auto& [other, card] : table->second) if (card.contains(f.id)) pointing.push_back(other);
        for (const std::string& other : pointing) {
            const Value& said = c.cards().find(id, other)->at(f.id);
            const auto* one = said.as<std::string>();
            Value::Texts many = said.as<Value::Texts>() ? *said.as<Value::Texts>() : Value::Texts{};
            if (one ? *one != name : std::find(many.begin(), many.end(), name) == many.end()) continue;
            std::replace(many.begin(), many.end(), name, fresh);
            c.card(id, other).insert_or_assign(f.id, one ? Value(fresh) : Value(std::move(many)));
        }
    }
    return "";
}
// Um texto em partes: cada trecho com o nome dele, e o primeiro, sem nome, é o topo. Sai de `from` em diante, ou do topo, até o último trecho que cabe em
// `MostShown`; a última linha diz quantos ficaram de fora e por onde seguir. Sem ela, as partes em sequência são o texto inteiro. Nada, se não há o trecho.
using Section = std::pair<std::string, std::string>;
static std::string in_parts(const std::vector<Section>& all, const std::string& from, const char* one, const char* many) {
    const auto start = std::find_if(all.begin(), all.end(), [&](const Section& s) { return s.first == from; });
    if (start == all.end()) return "";
    const auto note = [&](size_t next) {                    // o que o texto diz no fim, se acaba antes do trecho `next`
        const size_t left = all.size() - next;
        return left ? "# cortado: ficaram de fora " + std::to_string(left) + " " + (left == 1 ? one : many) + ", de " + all[next].first + " em diante. Para ver, chame de novo com desde=\"" + all[next].first + "\"\n" : std::string();
    };
    size_t next = size_t(start - all.begin());
    std::string text = all[next++].second;                  // ao menos um trecho vai, caiba ou não
    while (next < all.size() && text.size() + all[next].second.size() + note(next + 1).size() <= MostShown) text += all[next++].second;
    return text + note(next);
}
static std::string show_cards(Change& c, const Arguments& a) {
    const Cards& all = c.cards();
    const std::string type = text(a, "tipo"), name = text(a, "nome"), from = text(a, "desde");
    const auto described = [&](const CardType& t) {
        const size_t count = all.count(t.id);
        std::string s = t.id + ": " + Value(t.name).write() + ", " + std::to_string(count) + (count == 1 ? " ficha" : " fichas") + (t.about.empty() ? "" : ". " + t.about) + "\n";
        for (const CardField& f : t.fields) s += "  " + f.id + ": " + f.limit() + (f.points.empty() ? "; padrão " + f.otherwise.write() : "") + (f.about.empty() ? "" : ". " + f.about) + "\n";
        return s;
    };
    std::vector<Section> parts;
    if (type.empty()) {
        if (!name.empty()) return std::string("nome: diga também o tipo");
        if (all.types.empty()) return c.made = "nenhum tipo de ficha foi declarado: cada um é um arquivo NOME.tipo.toml na pasta das fichas", std::string();
        parts.emplace_back();
        for (const auto& [id, t] : all.types) parts.emplace_back(id, described(t));
        c.made = in_parts(parts, from, "tipo", "tipos");
        return c.made.empty() ? "desde: " + all.lacks(from) : std::string();
    }
    if (const std::string wrong = all.lacks(type); !wrong.empty()) return "tipo: " + wrong;
    if (name.empty()) {
        const std::string file = all.write(type);           // o topo vai até a primeira ficha, e cada uma até a linha [nome] da seguinte
        parts.emplace_back("", described(all.types.at(type)) + "\n");
        size_t at = 0;
        const auto until = [&](size_t end) { parts.back().second += file.substr(at, end - at), at = end; };
        if (const auto table = all.cards.find(type); table != all.cards.end()) for (const auto& [id, card] : table->second) until(file.find("\n[" + id + "]\n", at) + 1), parts.emplace_back(id, "");
        until(file.size());
        c.made = in_parts(parts, from, "ficha", "fichas");
        return c.made.empty() ? "desde: não há a ficha " + from + " em " + type : std::string();
    }
    if (!from.empty()) return std::string("desde: não vale com nome, que já diz qual é a ficha");
    const Card* card = all.find(type, name);
    if (!card) return "nome: não há a ficha " + name + " em " + type;
    c.made = "[" + name + "]\n";                            // todos os campos, também os que a ficha não diz
    for (const CardField& f : all.types.at(type).fields) c.made += f.id + " = " + all.value(type, name, f.id)->write() + (card->contains(f.id) ? "" : "  # o padrão") + "\n";
    return std::string();
}

Editor::Editor(Scene scene, Library* l, std::string f, Cards cards) : live(std::move(scene)), library(l), file(std::move(f)), held(std::move(cards)) {
    teach(Rule{"lugar.em", "o lugar a partir do pai: [x, y] em pontos na cena 2D, [x, y, z] em metros na 3D"});
    teach(Rule{"lugar.giro", "o giro em graus: um número na cena 2D, [x, y, z] na 3D", Rule::Any, -36000, 36000});
    teach(Rule{"lugar.escala", "quantas vezes maior: um número, ou um para cada lado; negativo espelha", Rule::Any, -10000, 10000});
    const Rule name{"nome", "como a pessoa a chama", Rule::Text, 0, 200};
    const Rule number{"numero", "o número fixo dela, se quiser escolher", Rule::Text, 0, 80, false}, parent{"pai", "a peça em que ela fica", Rule::OwnPiece, 0, 0, false}, at{"em", "", Rule::Any, 0, 0, false, "lugar.em"}, own{"peca", "a peça", Rule::OwnPiece};
    Rule nickname = name;
    nickname.needed = false;
    teach(Command{"criar", "Cria uma peça e diz o número dela.", {name, number, parent, at}, create_piece});
    teach(Command{"usar", "Põe uma cena dentro desta, como peça pronta, e diz o número dela.", {{"arquivo", "a cena, como \"pecas/porta.cena.toml\"", Rule::Text, 0, 1000}, nickname, number, parent, at}, use});
    teach(Command{"copiar", "Faz outra igual, com tudo o que está nela, e diz o número da nova.", {own, at, nickname}, copy});
    teach(Command{"apagar", "Tira a peça e tudo o que está nela.", {own}, [](Change& c, const Arguments& a) { c.remove(text(a, "peca")); return std::string(); }});
    teach(placing("mover", "Põe a peça num lugar.", "em", "lugar.em"));
    teach(placing("girar", "Vira a peça para um lado.", "giro", "lugar.giro"));
    teach(placing("escalar", "Muda o tamanho da peça.", "escala", "lugar.escala"));
    teach(wording("nomear", "Muda o nome. O número continua o mesmo.", name, &Piece::name));
    teach(wording("anotar", "Deixa um recado na peça. Vazio tira o que havia.", {"nota", "o recado", Rule::Text, 0, 10000}, &Piece::note));
    teach(Command{"prender", "Põe a peça dentro de outra. Ela passa a ser medida a partir do novo pai.", {own, {"pai", "a outra; sem isto, a peça fica solta na cena", Rule::OwnPiece, 0, 0, false}},
                  [](Change& c, const Arguments& a) { c.edit(text(a, "peca")).parent = text(a, "pai"); return std::string(); }});
    const Rule field{"campo", "parte.campo, como vida.maxima", Rule::Text, 0, 80};
    teach(Command{"mudar", "Dá um valor a um campo da peça, ou da cena.", {{"peca", "a peça, ou cena", Rule::PieceOrScene}, field, {"valor", "conforme o campo", Rule::Any, -1e300, 1e300}},
                  [](Change& c, const Arguments& a) { c.edit(text(a, "peca")).fields.insert_or_assign(text(a, "campo"), a.find("valor")->second); return std::string(); }});
    teach(Command{"tirar", "Tira um campo da peça, ou da cena. Na de dentro de uma peça pronta, volta ao da original.", {{"peca", "a peça, ou cena", Rule::PieceOrScene}, field},
                  [](Change& c, const Arguments& a) { return c.edit(text(a, "peca")).fields.erase(text(a, "campo")) || inner(text(a, "peca")) ? std::string() : "campo: ela não tem " + text(a, "campo"); }});

    const Rule type{"tipo", "o tipo da ficha, como \"heroi\"", Rule::Text, 0, 40}, card{"nome", "o nome fixo da ficha, como \"ana\"", Rule::Text, 0, 80};
    Rule any_type = type, any_card = card;
    any_type.needed = any_card.needed = false;
    teach(Command{"criar_ficha", "Cria uma ficha do jogo, com o padrão do tipo em cada campo.", {type, card}, [](Change& c, const Arguments& a) {
                      const std::string wrong = card_refused(c.cards(), text(a, "tipo"), text(a, "nome"), false);
                      if (wrong.empty()) c.card(text(a, "tipo"), text(a, "nome"));
                      return wrong;
                  }});
    teach(Command{"apagar_ficha", "Tira uma ficha. Se outra aponta para ela, é recusado.", {type, card}, [](Change& c, const Arguments& a) {
                      const std::string wrong = card_refused(c.cards(), text(a, "tipo"), text(a, "nome"), true);
                      if (wrong.empty()) c.remove_card(text(a, "tipo"), text(a, "nome"));
                      return wrong;
                  }});
    teach(Command{"mudar_ficha", "Dá um valor a um campo de uma ficha. Sem valor, o campo volta ao padrão do tipo.",
                  {type, card, {"campo", "o campo, como vida", Rule::Text, 0, 40}, {"valor", "conforme o campo; sem isto, volta ao padrão", Rule::Any, -1e300, 1e300, false}}, [](Change& c, const Arguments& a) {
                      const std::string wrong = card_refused(c.cards(), text(a, "tipo"), text(a, "nome"), true);
                      if (!wrong.empty()) return wrong;
                      Card& changed = c.card(text(a, "tipo"), text(a, "nome"));
                      if (const auto value = a.find("valor"); value != a.end()) changed.insert_or_assign(text(a, "campo"), value->second);
                      else changed.erase(text(a, "campo"));
                      return wrong;
                  }});
    teach(Command{"nomear_ficha", "Muda o nome fixo de uma ficha. Quem apontava para ela passa a apontar para o nome novo.", {type, card, {"novo", "o nome novo", Rule::Text, 0, 80}}, rename_card});
    teach(Command{"ver_fichas", "Mostra as fichas, sem mudar nada: os tipos e os campos de cada um; com tipo, as fichas dele; com nome, uma só. A lista comprida vem em partes, e a última linha diz por onde seguir.",
                  {any_type, any_card, {"desde", "a ficha em que o texto começa ou, sem tipo, o tipo: para ver o que ficou de fora", Rule::Text, 0, 80, false}}, show_cards});
}

Editor Editor::twin(Scene scene, Library* l, std::string f) const {
    Editor other(std::move(scene), l, std::move(f), held);
    other.known = known, other.fields = fields, other.guard = guard;
    return other;
}
void Editor::teach(Command c) {
    const auto same = std::find_if(known.begin(), known.end(), [&](const Command& k) { return k.name == c.name; });
    if (same == known.end()) known.push_back(std::move(c)); else *same = std::move(c);
}

// ---- conferir e rodar ----
std::string fits(const Rule& r, const Value& v) {
    const auto* n = v.as<double>();
    const auto* t = v.as<std::string>();
    if (r.kind == Rule::Yes && !v.as<bool>()) return "é true ou false";
    if ((r.kind == Rule::Number || r.kind == Rule::Whole) && !n) return "é um número";
    if (r.kind >= Rule::Text && !t) return r.kind == Rule::Text ? "é um \"texto\"" : "é o \"numero\" de uma peça";
    if (r.kind == Rule::Whole && *n != std::floor(*n)) return "é um número inteiro, sem vírgula";
    if (r.kind >= Rule::OwnPiece) return "";
    const auto far = [&](double x) { return !(x >= r.least && x <= r.most); };
    const auto limits = [&](double x) { return Value(x).write() + " passa do limite, que vai de " + Value(r.least).write() + " a " + Value(r.most).write(); };
    if (n && far(*n)) return limits(*n);
    if (const auto* list = v.as<Value::Numbers>()) for (const double x : *list) if (far(x)) return limits(x);
    if (t) if (const auto letters = std::count_if(t->begin(), t->end(), [](char c) { return (uint8_t(c) & 0xC0) != 0x80; }); double(letters) > r.most) return "tem " + std::to_string(letters) + " letras, e cabem " + Value(r.most).write();
    return "";
}
std::string Editor::check(const Rule& r, const Value& v) const {
    if (std::string wrong = fits(r, v); !wrong.empty() || r.kind < Rule::OwnPiece) return wrong;
    const std::string& id = *v.as<std::string>();
    if (r.kind == Rule::PieceOrScene && id == TheScene) return "";
    if (!(inner(id) ? library && library->original(live, id) : live.pieces.contains(id))) return "não há peça " + id;
    return r.kind == Rule::OwnPiece && inner(id) ? id + " é de dentro de uma peça pronta: isto se faz na original" : "";
}
std::string Editor::check(const std::vector<Rule>& rules, const Arguments& with) const {
    for (const auto& [given, v] : with) if (std::none_of(rules.begin(), rules.end(), [&](const Rule& r) { return r.name == given; })) return "não usa " + given;
    for (const Rule& r : rules) {
        const auto given = with.find(r.name);
        const auto field = fields.find(r.field);
        if (given == with.end()) { if (r.needed) return "falta " + r.name + ", " + (field == fields.end() ? r.about : field->second.about); continue; }
        if (const std::string wrong = check(field == fields.end() ? r : field->second, given->second); !wrong.empty()) return r.name + ": " + wrong;
    }
    return "";
}
std::optional<Piece> Editor::piece(const std::string& id) const {
    if (id == TheScene) return live.self;
    if (inner(id) && library) return library->piece(live, id);
    const auto i = live.pieces.find(id);
    return i == live.pieces.end() ? std::nullopt : std::optional(i->second);
}
std::string Editor::apply(Change& change, std::string_view name, const Arguments& with) const {
    const auto c = std::find_if(known.begin(), known.end(), [&](const Command& k) { return k.name == name; });
    if (c == known.end()) {
        std::string all;
        for (const Command& k : known) all += (all.empty() ? "" : ", ") + k.name;
        return "não há o comando " + std::string(name) + ". Há " + all;
    }
    if (std::string wrong = guard.before ? guard.before(*c) : ""; !wrong.empty()) return wrong;
    const std::string at = c->name + ": ";
    if (const std::string wrong = check(c->rules, with); !wrong.empty()) return at + wrong;
    if (const auto known_field = fields.find(text(with, "campo")); known_field != fields.end() && with.contains("valor"))
        if (const std::string wrong = check(known_field->second, with.find("valor")->second); !wrong.empty()) return at + known_field->first + ": " + wrong;
    if (std::string wrong = c->run(change, with); !wrong.empty() || !(wrong = change.trim()).empty()) return at + wrong;
    std::vector<std::string> touched;
    for (const auto& [id, p] : change.before) touched.push_back(id);
    if (const Flaws flaws = live.flaws(touched); !flaws.empty()) return at + flaws[0].say();
    for (const auto& [id, was] : change.cards_before)       // a ficha que ficou tem de estar certa, e a que saiu não pode deixar outra apontando para o nada
        if (const std::string wrong = held.find(id.first, id.second) ? held.flaw(id.first, id.second) : held.pointed(id.first, id.second); !wrong.empty()) return at + id.second + ", " + wrong;
    if (library) for (const auto& [id, was] : change.before) {
        const auto now = live.pieces.find(id);
        const std::string* source = now == live.pieces.end() ? nullptr : now->second.original();
        const std::string* old = was ? was->original() : nullptr;
        if (source && (!old || *old != *source)) if (const std::string wrong = library->refuses(live, file, *source); !wrong.empty()) return at + id + ", cena.arquivo: " + wrong;
    }
    return "";
}
std::string read_command(std::string_view line, std::string& name, Arguments& with) {
    const auto space = [&] { while (!line.empty() && (line[0] == ' ' || line[0] == '\t')) line.remove_prefix(1); };
    const auto word = [&] { space(); const size_t end = std::min(line.find_first_of(" \t="), line.size()); const std::string w(line.substr(0, end)); line.remove_prefix(end), space(); return w; };
    name = word();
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
    return "";
}
std::string Editor::apply(Change& change, std::string_view line) const {
    std::string name;
    Arguments with;
    if (std::string wrong = read_command(line, name, with); !wrong.empty()) return wrong;
    return apply(change, name, with);
}
void Editor::take_back(const Change& change) {
    for (const auto& [id, p] : change.before) put(id, p);
    for (const auto& [id, c] : change.cards_before) put(id, c);
    for (auto back = change.outside.rbegin(); back != change.outside.rend(); ++back) (*back)();  // o último que entrou sai primeiro
}
// Faz `work` no que `change` segura. Se ela diz por que não deu, ou se quem confere diz, tudo volta. O comando do jogo que lança exceção também volta
// inteiro, e ela segue para quem chamou: o que ele fez até ali não passou por conferência nenhuma.
Answer Editor::attempt(Change& change, const std::string& what, const std::function<std::string()>& work) {
    std::string wrong;
    if (guard.forbids) change.forbids = guard.forbids;
    try {
        wrong = work();
        if (wrong.empty() && guard.after) wrong = guard.after(change);
    } catch (...) {
        take_back(change);
        throw;
    }
    if (!wrong.empty()) return take_back(change), Answer{false, std::move(wrong)};
    Step step{what, {}, {}};
    for (auto& [id, c] : change.cards_before) {
        const Card* now = held.find(id.first, id.second);
        auto after = now ? std::optional(*now) : std::nullopt;
        if (after != c) step.cards.emplace(id, std::pair{std::move(c), std::move(after)});
    }
    for (auto& [id, p] : change.before) {
        const auto i = live.pieces.find(id);
        auto after = id == TheScene ? std::optional(live.self) : i == live.pieces.end() ? std::nullopt : std::optional(i->second);
        if (after != p) step.pieces.emplace(id, std::pair{std::move(p), std::move(after)});
    }
    if (!step.pieces.empty() || !step.cards.empty()) {                      // o que não mudou nada não vira passo, e não mexe nos que há
        push(std::move(step));
    }
    return {true, change.made};
}
void Editor::push(Step step) {
    steps.resize(now), steps.push_back(std::move(step)), now++, changed++;
    while (steps.size() > keep) steps.pop_front(), now--;   // além do teto, o passo mais antigo sai
}
void Editor::add_step(std::string what, std::function<void(bool)> turn, bool with_last) {
    if (!with_last || !now) { Step s{std::move(what), {}, {}}; s.others.push_back(std::move(turn)); return push(std::move(s)); }
    steps.resize(now), steps[now - 1].others.push_back(std::move(turn)), changed++;
}
std::string Editor::add_type(CardType t) {
    if (held.types.contains(t.id)) return "já há o tipo " + t.id;
    const std::string id = t.id;
    return held.types.emplace(id, std::move(t)), changed++, "";
}
Answer Editor::run(std::string_view name, const Arguments& with) { Change c(live, library, &held, counted ? &*counted : nullptr); return attempt(c, std::string(name), [&] { return apply(c, name, with); }); }
Answer Editor::run(std::string_view line) { return run(std::vector<std::string>{std::string(line)}); }
Answer Editor::run(const std::vector<std::string>& lines) {
    Change c(live, library, &held, counted ? &*counted : nullptr);
    c.together = lines.size() > 1;
    std::string what;
    for (size_t i = 0; i < lines.size(); i++) what += (i ? "; " : "") + lines[i];
    return attempt(c, what, [&] {
        for (size_t i = 0; i < lines.size(); i++)
            if (const std::string wrong = apply(c, lines[i]); !wrong.empty()) return (lines.size() > 1 ? "comando " + std::to_string(i + 1) + ", " : "") + wrong;
        return std::string();
    });
}

// ---- desfazer ----
void Editor::put(const std::string& id, const std::optional<Piece>& p) {
    if (id == TheScene) live.self = *p;
    else if (p) live.pieces.insert_or_assign(id, *p);
    else live.pieces.erase(id);
}
void Editor::put(const CardId& id, const std::optional<Card>& c) {
    if (c) { held.cards[id.first].insert_or_assign(id.second, *c); return; }
    const auto table = held.cards.find(id.first);
    if (table == held.cards.end()) return;
    table->second.erase(id.second);
    if (table->second.empty()) held.cards.erase(table);
}
std::string Editor::undo() {
    if (!now) return "";
    const Step& s = steps[--now];
    changed++;
    for (const auto& [id, p] : s.pieces) put(id, p.first);
    for (const auto& [id, c] : s.cards) put(id, c.first);
    for (auto i = s.others.rbegin(); i != s.others.rend(); ++i) (*i)(true);
    return s.what;
}
std::string Editor::redo() {
    if (now == steps.size()) return "";
    const Step& s = steps[now++];
    changed++;
    for (const auto& [id, p] : s.pieces) put(id, p.second);
    for (const auto& [id, c] : s.cards) put(id, c.second);
    for (const auto& turn : s.others) turn(false);
    return s.what;
}
}  // namespace atelie
