// SPDX-License-Identifier: MIT
#include "atelie/cards.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <set>

#include "atelie/image.h"
#include "reader.h"

namespace atelie {
using namespace toml;
namespace {
constexpr size_t MostFlaws = 20, LongestName = 40, LongestCard = 80;
constexpr double Farthest = 1e9, LongestText = 10000, MostPointed = 1000;  // limite além disto não limita nada
constexpr std::array<std::string_view, 7> Kinds{"sim", "inteiro", "numero", "texto", "escolha", "ficha", "fichas"};  // na ordem de CardField::Kind
constexpr const char* KindsSaid = "sim, inteiro, numero, texto, escolha, ficha ou fichas";
constexpr std::string_view TypeHeader = "tipo", CardsHeader = "fichas", FieldPrefix = "campos.";
constexpr const char* NoLimit = ": campo sem limite é recusado";
constexpr const char* NameRule = "minúsculas sem acento, algarismos e _, começa por letra e tem até 40 letras";
constexpr const char* CardRule = "o nome da ficha tem só minúsculas sem acento, algarismos, - e _, começa por letra, tem até 80 letras e não é \"fichas\"";

std::string plain(double v) { return Value(v).write(); }
bool good_name(std::string_view s) {                        // o nome de um tipo e o de um campo: servem de nome de arquivo e de variável
    return !s.empty() && s.size() <= LongestName && lower(s[0]) && std::all_of(s.begin(), s.end(), [](char c) { return lower(c) || digit(c) || c == '_'; });
}
size_t letters(std::string_view t) { return size_t(std::count_if(t.begin(), t.end(), [](char c) { return (uint8_t(c) & 0xC0) != 0x80; })); }
std::string_view trimmed(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}
std::string listed(const std::vector<std::string>& names) { std::string s; for (const std::string& n : names) s += (s.empty() ? "" : ", ") + n; return s; }
}  // namespace

bool good_card_name(std::string_view s) {
    return !s.empty() && s.size() <= LongestCard && s != CardsHeader && lower(s[0]) && std::all_of(s.begin(), s.end(), [](char c) { return lower(c) || digit(c) || c == '-' || c == '_'; });
}

// ---- o campo ----
std::string CardField::kind_name() const { return std::string(Kinds[size_t(kind)]); }
std::string CardField::limit() const {
    switch (kind) {
    case Yes: return "sim";
    case Text: return "texto, com até " + plain(most) + " letras";
    case Choice: return "escolha, uma de " + Value(options).write();
    case One: return "ficha de " + points + ", ou \"\" para nenhuma";
    case Many: return "fichas de " + points + ", até " + plain(most);
    default: return kind_name() + ", de " + plain(least) + " a " + plain(most);
    }
}
std::string CardField::check(const Value& v) const {
    const auto* t = v.as<std::string>();
    if (kind == Yes) return v.as<bool>() ? "" : "é true ou false";
    if (kind == Choice) return t && std::find(options.begin(), options.end(), *t) != options.end() ? "" : (t ? v.write() + " não está nas opções, que são " : "é uma das opções: ") + Value(options).write();
    if (kind == Text) {
        if (!t) return "é um \"texto\"";
        if (!utf8(*t)) return "o texto não é UTF-8";
        return double(letters(*t)) > most ? "tem " + std::to_string(letters(*t)) + " letras, e cabem " + plain(most) : "";
    }
    if (kind == One) return t ? "" : "é o nome de uma ficha de " + points + ", entre aspas; \"\" é nenhuma";
    if (kind == Many) {
        const auto* list = v.as<Value::Texts>();
        const auto* none = v.as<Value::Numbers>();          // a lista vazia não diz de que é
        if (!list && !(none && none->empty())) return "é uma lista de nomes de fichas de " + points + ", como [\"uma\", \"outra\"]";
        return list && double(list->size()) > most ? "tem " + std::to_string(list->size()) + " fichas, e cabem " + plain(most) : "";
    }
    const auto* n = v.as<double>();
    if (!n || !std::isfinite(*n)) return "é um número";
    if (kind == Whole && *n != std::floor(*n)) return plain(*n) + " não é inteiro";
    if (*n < least || *n > most) return plain(*n) + " passa do limite, que vai de " + plain(least) + " a " + plain(most);
    return "";
}
std::string CardField::show(const Value& v) const {
    if (const auto* b = v.as<bool>()) return *b ? "sim" : "não";
    if (const auto* t = v.as<std::string>()) return *t;
    if (const auto* list = v.as<Value::Texts>()) return listed(*list);
    if (const auto* list = v.as<Value::Numbers>(); list && list->empty()) return "";
    return v.write();
}
Value CardField::read(std::string_view typed) const {
    typed = trimmed(typed);
    if (kind == Yes && (typed == "sim" || typed == "não" || typed == "nao" || typed == "true" || typed == "false")) return Value(typed == "sim" || typed == "true");
    if (kind == Whole || kind == Number) {
        std::string digits(typed);
        std::replace(digits.begin(), digits.end(), ',', '.');  // quem escreve em português põe vírgula
        double n = 0;
        const auto end = std::from_chars(digits.data(), digits.data() + digits.size(), n);
        if (!digits.empty() && end.ec == std::errc() && end.ptr == digits.data() + digits.size()) return Value(n);
    }
    if (kind == Many) {
        Value::Texts names;
        for (std::string_view rest = typed; !rest.empty();) {
            const size_t cut = std::min(rest.find(','), rest.size());
            if (const std::string_view one = trimmed(rest.substr(0, cut)); !one.empty()) names.emplace_back(one);
            rest.remove_prefix(std::min(cut + 1, rest.size()));
        }
        return Value(std::move(names));
    }
    return Value(std::string(typed));
}
const CardField* CardType::find(std::string_view field) const {
    const auto i = std::find_if(fields.begin(), fields.end(), [&](const CardField& f) { return f.id == field; });
    return i == fields.end() ? nullptr : &*i;
}

// ---- conferir ----
size_t Cards::count(std::string_view type) const { const auto i = cards.find(type); return i == cards.end() ? 0 : i->second.size(); }
const Card* Cards::find(std::string_view type, std::string_view name) const {
    const auto table = cards.find(type);
    if (table == cards.end()) return nullptr;
    const auto i = table->second.find(name);
    return i == table->second.end() ? nullptr : &i->second;
}
const Value* Cards::value(std::string_view type, std::string_view name, std::string_view field) const {
    const auto t = types.find(type);
    const Card* card = find(type, name);
    const CardField* f = t == types.end() ? nullptr : t->second.find(field);
    if (!card || !f) return nullptr;
    const auto said = card->find(field);
    return said == card->end() ? &f->otherwise : &said->second;
}
// A ficha para onde o valor aponta e que não existe; nada se existem todas.
static std::optional<std::string> missing(const Cards& all, const CardField& f, const Value& v) {
    if (const auto* t = v.as<std::string>(); t && f.kind == CardField::One && !t->empty() && !all.find(f.points, *t)) return *t;
    if (const auto* list = v.as<Value::Texts>(); list && f.kind == CardField::Many) for (const std::string& name : *list) if (!all.find(f.points, name)) return name;
    return std::nullopt;
}
static std::string no_field(const CardType& type) {
    std::vector<std::string> has;
    for (const CardField& f : type.fields) has.push_back(f.id);
    return "o tipo " + type.id + " não tem este campo" + (has.empty() ? "" : "; tem " + listed(has));
}
std::string Cards::lacks(std::string_view type) const {
    std::vector<std::string> has;
    for (const auto& [id, t] : types) has.push_back(id);
    if (types.contains(type)) return "";
    return "não há o tipo " + std::string(type) + (has.empty() ? ": nenhum tipo de ficha foi declarado" : "; há " + listed(has));
}
// O primeiro defeito de uma ficha: o campo, que fica vazio se é dela inteira, e o motivo. Falso se ela está certa.
static bool wrong_card(const Cards& all, std::string_view type, std::string_view name, const Card& card, std::string& field, std::string& why) {
    const auto t = all.types.find(type);
    field.clear();
    if (t == all.types.end()) return why = all.lacks(type), true;
    if (!good_card_name(name)) return why = CardRule, true;
    for (const auto& [id, v] : card) {
        const CardField* f = t->second.find(id);
        why = f ? f->check(v) : no_field(t->second);
        if (const auto gone = f && why.empty() ? missing(all, *f, v) : std::nullopt) why = "não há a ficha " + *gone + " em " + f->points;
        if (!why.empty()) return field = id, true;
    }
    return false;
}
std::string Cards::flaw(std::string_view type, std::string_view name) const {
    static const Card none;
    const Card* card = find(type, name);
    std::string field, why;
    if (!wrong_card(*this, type, name, card ? *card : none, field, why)) return "";
    return field.empty() ? why : field + ": " + why;
}
std::string Cards::pointed(std::string_view type, std::string_view name) const {
    for (const auto& [id, t] : types) for (const CardField& f : t.fields) {
        const auto table = cards.find(id);
        if (f.points != type || table == cards.end()) continue;
        for (const auto& [other, card] : table->second) {
            const auto said = card.find(f.id);
            if (said == card.end()) continue;
            const auto* one = said->second.as<std::string>();
            const auto* many = said->second.as<Value::Texts>();
            if ((one && *one == name) || (many && std::find(many->begin(), many->end(), name) != many->end())) return other + ", de " + id + ", aponta para ela em " + f.id;
        }
    }
    return "";
}
Flaws Cards::flaws() const {
    Flaws out;
    std::string field, why;
    for (const auto& [type, table] : cards) for (const auto& [name, card] : table)
        if (wrong_card(*this, type, name, card, field, why)) out.push_back({name, field, why, 0, type + CardsFile});
    return out;
}

// ---- gravar ----
std::string Cards::write(std::string_view type) const {
    const auto t = types.find(type);
    const auto table = cards.find(type);
    if (t == types.end()) return "";
    std::string s = t->second.heading + "[" + std::string(CardsHeader) + "]\nformato = " + std::to_string(Format) + "\n";
    if (table != cards.end()) for (const auto& [name, card] : table->second) {
        s += "\n[" + name + "]\n";
        for (const CardField& f : t->second.fields) if (const auto said = card.find(f.id); said != card.end()) s += f.id + " = " + said->second.write() + "\n";
    }
    return s;
}
// O que há no arquivo; nada se ele não existe. Falso se existe e não se consegue ler.
static bool on_disk(const std::string& path, std::optional<std::string>& text) {
    text.reset();
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return errno == ENOENT;
    text.emplace();
    char part[16384];
    for (size_t n; (n = fread(part, 1, sizeof part, f)) > 0;) text->append(part, n);
    const bool whole = !ferror(f);
    fclose(f);
    return whole;
}
bool Cards::save(const std::string& folder, Flaws& out, bool tidy, const Forbids& forbids) const {
    out = flaws();
    if (!out.empty()) return false;
    std::vector<std::pair<std::string, std::string>> changed;  // o tipo e o texto novo. Todos são conferidos antes de gravar o primeiro: uns apontam para os outros
    for (const auto& [id, type] : types) {
        const Known& was = known[id];
        std::string text = write(id);
        if ((!was.file && !count(id)) || (tidy ? was.file == text : was.cards == text)) continue;
        const std::string path = folder + "/" + id + CardsFile;
        std::string wrong = forbids ? forbids(path) : "";
        if (forbids && wrong.empty()) wrong = forbids(path + ".parte");  // o que se grava primeiro, e depois toma o lugar do outro
        if (!wrong.empty()) { out.push_back({"", "", wrong, 0, id + CardsFile}); continue; }
        std::optional<std::string> now;
        if (!on_disk(path, now)) out.push_back({"", "", "existe, mas não consegui ler: nada foi gravado", 0, id + CardsFile});
        else if (now != was.file && now != text)
            out.push_back({"", "", std::string(!now ? "sumiu" : was.file ? "mudou" : "apareceu") + " por fora, e nada foi gravado: desfaça a mudança daqui, ou abra as fichas de novo", 0, id + CardsFile});
        changed.emplace_back(id, std::move(text));
    }
    if (!out.empty()) return false;
    for (auto& [id, text] : changed) {
        const std::string path = folder + "/" + id + CardsFile;
        if (save_file(path, text.data(), text.size())) known[id] = {text, text};
        else out.push_back({"", "", "não consegui gravar " + path});
    }
    return out.empty();
}

// ---- ler ----
namespace {
struct Entry { std::string field; Value value; int line; };
struct Block {                                              // uma [tabela], com os campos na ordem em que vieram
    std::string id;
    int line = 0;
    std::vector<Entry> fields;
    const Entry* at(std::string_view field) const {
        const auto i = std::find_if(fields.begin(), fields.end(), [&](const Entry& e) { return e.field == field; });
        return i == fields.end() ? nullptr : &*i;
    }
};
// Para conferir quando tudo estiver lido: um campo que aponta para um tipo, ou uma ficha que aponta para outra.
struct Pointer { std::string file, block, field, type; std::optional<Value> value; const CardField* rule; int line; };

// A escrita de um arquivo: cada [tabela] com os campos dela e a linha de cada um. O arquivo do tipo é escrito à mão e o programa não o regrava: nele o
// comentário vale em qualquer linha. No das fichas, só no topo, e vai para `heading`.
std::vector<Block> blocks(const Cards::File& file, std::string* heading, Flaws& out) {
    constexpr const char* Gone = "comentário aqui se perderia ao gravar: ele só vale no topo do arquivo";
    std::vector<Block> all;
    std::map<std::string, int, std::less<>> seen;
    Block* block = nullptr;
    bool headed = false;                                    // já veio uma linha [...], mesmo que recusada
    std::string id;
    int n = 1;
    const auto wrong = [&](std::string_view field, std::string what) { out.push_back({id, std::string(field), std::move(what), n, file.name}); };
    if (file.text.starts_with("\xEF\xBB\xBF")) { wrong("", "o arquivo começa com uma marca invisível, a BOM: grave em UTF-8 sem ela"); return all; }
    Reader r{file.text};
    while (r.next()) {
        const std::string_view whole = r.s;
        n = r.line, r.why.clear();
        r.space();
        if (!utf8(whole)) { wrong("", "a linha não é UTF-8"); continue; }
        if (std::any_of(whole.begin(), whole.end(), control)) { wrong("", "há na linha uma letra de controle; no texto, escreva \\uXXXX"); continue; }
        if (r.s.empty()) { if (heading && !headed && !heading->empty()) *heading += "\n"; continue; }
        if (r.s[0] == '#') {
            if (heading && headed) wrong("", Gone);
            else if (heading) *heading += std::string(r.s) + "\n";
            continue;
        }
        if (r.s.starts_with("<<<<<<<") || r.s.starts_with("=======") || r.s.starts_with(">>>>>>>")) { wrong("", "sobrou aqui uma briga do git: escolha um dos lados"); continue; }
        if (r.take('[')) {
            const std::string name(r.s.substr(0, r.s.find(']')));
            r.s.remove_prefix(name.size());
            const bool closed = r.take(']');
            r.space(), block = nullptr, headed = true, id = name;
            if (!closed || name.empty() || !(r.s.empty() || (!heading && r.s[0] == '#'))) { id.clear(), wrong("", "a linha é só [nome], com o ] no fim"); continue; }
            const auto [was, fresh] = seen.emplace(name, n);
            if (!fresh) { wrong("", "este nome já está na linha " + std::to_string(was->second) + ": dê outro a um dos dois, ou junte-os"); continue; }
            block = &all.emplace_back(Block{name, n, {}});
            continue;
        }
        const size_t stop = std::min(r.s.find_first_of(" \t="), r.s.size());
        const std::string field(r.s.substr(0, stop));
        r.s.remove_prefix(stop), r.space();
        if (!r.take('=')) { wrong("", "não entendi a linha: ela é [nome] ou campo = valor"); continue; }
        if (!headed) { wrong(field, std::string("antes dos campos vem a linha [") + std::string(heading ? CardsHeader : TypeHeader) + "]"); continue; }
        r.space();
        const auto value = r.value();
        r.space();
        if (!value) { wrong(field, r.why == Lost ? "dentro da lista não vai comentário" : r.why); continue; }
        if (!r.s.empty() && (heading || r.s[0] != '#')) { wrong(field, r.s[0] == '#' ? Gone : "sobrou algo depois do valor"); continue; }
        if (!block) continue;                               // a tabela já foi recusada
        if (const Entry* was = block->at(field)) { wrong(field, "o campo já está na linha " + std::to_string(was->line)); continue; }
        block->fields.push_back({field, *value, n});
    }
    return all;
}

// Confere o formato, dito na tabela `header`. Falso se o arquivo não é para ser lido adiante: tem defeito de escrita, ou é de outro formato.
bool right_format(const Cards::File& file, const std::vector<Block>& all, std::string_view header, const char* rest, size_t from, Flaws& out) {
    const auto top = std::find_if(all.begin(), all.end(), [&](const Block& b) { return b.id == header; });
    const Entry* said = top == all.end() ? nullptr : top->at("formato");
    const double* version = said ? said->value.as<double>() : nullptr;
    if (version && *version > Cards::Format && *version == std::floor(*version)) {  // o resto pode ser novidade, e não defeito
        out.resize(from);
        out.push_back({std::string(header), "formato", "foi escrito para um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Cards::Format), said->line, file.name});
    } else if (out.size() > from) return false;
    else if (top == all.end()) out.push_back({"", "", "falta a linha [" + std::string(header) + "], com formato = " + std::to_string(Cards::Format) + rest, 1, file.name});
    else if (!version || *version != Cards::Format) out.push_back({std::string(header), "formato", "falta formato = " + std::to_string(Cards::Format), said ? said->line : top->line, file.name});
    return out.size() == from;
}

// O tipo de um arquivo NOME.tipo.toml, já sem defeito de escrita. Os defeitos de conteúdo vão para `out`.
CardType read_type(const std::string& id, const Cards::File& file, const std::vector<Block>& all, std::vector<Pointer>& pointers, Flaws& out) {
    CardType type;
    type.id = id;
    std::string table;
    int n = 0;
    const auto wrong = [&](std::string_view field, std::string what) { out.push_back({table, std::string(field), std::move(what), n, file.name}); };
    // O campo de uma tabela; `n` fica na linha dele ou, se falta, na da tabela.
    const auto at = [&](const Block& b, std::string_view field) -> const Value* {
        const Entry* e = b.at(field);
        n = e ? e->line : b.line;
        return e ? &e->value : nullptr;
    };
    const auto text_of = [&](const Block& b, std::string_view field, std::string_view lacking) -> std::string {
        const Value* v = at(b, field);
        const auto* s = v ? v->as<std::string>() : nullptr;
        if (!v) { if (!lacking.empty()) wrong(field, std::string(lacking)); }
        else if (!s || s->empty()) wrong(field, "é um \"texto\", e não fica vazio");
        return s ? *s : "";
    };
    const auto amount_of = [&](const Block& b, std::string_view field, std::string_view lacking, double farthest) -> std::optional<double> {
        const Value* v = at(b, field);
        const auto* d = v ? v->as<double>() : nullptr;
        if (!v) { if (!lacking.empty()) wrong(field, std::string(lacking)); }
        else if (!d || std::fabs(*d) > farthest) wrong(field, "é um número de " + plain(-farthest) + " a " + plain(farthest));
        else return *d;
        return std::nullopt;
    };
    const auto only = [&](const Block& b, std::initializer_list<std::string_view> fields, const std::string& what) {
        for (const Entry& e : b.fields) if (std::find(fields.begin(), fields.end(), e.field) == fields.end()) n = e.line, wrong(e.field, what);
    };
    for (const Block& b : all) {
        table = b.id, n = b.line;
        if (b.id == TypeHeader) {
            only(b, {"formato", "nome", "sobre"}, "o tipo tem formato, nome e sobre; cada campo vai em [campos.nome]");
            type.name = text_of(b, "nome", "falta o nome, como a pessoa vai ver o tipo: \"Heróis\""), type.about = text_of(b, "sobre", "");
            continue;
        }
        CardField f;
        f.id = b.id.starts_with(FieldPrefix) ? b.id.substr(FieldPrefix.size()) : "";
        if (!good_name(f.id)) { wrong("", std::string("a linha é [tipo] ou [campos.nome]; o nome do campo tem só ") + NameRule); continue; }
        only(b, {"nome", "sobre", "tipo", "de", "ate", "padrao", "opcoes", "aponta"}, "o campo tem nome, sobre, tipo, de, ate, padrao, opcoes e aponta");
        f.name = text_of(b, "nome", ""), f.about = text_of(b, "sobre", "");
        if (f.name.empty()) f.name = f.id;
        const std::string kind = text_of(b, "tipo", std::string("falta o tipo: ") + KindsSaid);
        const auto found = std::find(Kinds.begin(), Kinds.end(), kind);
        if (found == Kinds.end()) { if (!kind.empty()) wrong("tipo", std::string("é ") + KindsSaid); continue; }
        f.kind = CardField::Kind(found - Kinds.begin());
        const bool amount = f.kind == CardField::Whole || f.kind == CardField::Number, points = f.kind == CardField::One || f.kind == CardField::Many;
        const bool counted = f.kind == CardField::Text || f.kind == CardField::Many;  // o limite é só `ate`: quantas letras, ou quantas fichas
        if (!amount && at(b, "de")) wrong("de", "só vale em inteiro e numero");
        if (!amount && !counted && at(b, "ate")) wrong("ate", "não vale no tipo " + kind);
        if (f.kind != CardField::Choice && at(b, "opcoes")) wrong("opcoes", "só vale no tipo escolha");
        if (!points && at(b, "aponta")) wrong("aponta", "só vale nos tipos ficha e fichas");
        if (points && at(b, "padrao")) wrong("padrao", "não vale no tipo " + kind + ": o campo começa sem apontar para nenhuma");
        bool whole = true;                                  // falso se falta ao campo alguma coisa sem a qual ele não se confere
        if (f.kind == CardField::Choice) {
            const Value* list = at(b, "opcoes");
            const auto* options = list ? list->as<Value::Texts>() : nullptr;
            if (!list) wrong("opcoes", std::string("faltam as opções, como [\"espada\", \"arco\"], que são o limite da escolha") + NoLimit);
            else if (!options || std::set<std::string>(options->begin(), options->end()).size() != options->size() || std::find(options->begin(), options->end(), "") != options->end())
                wrong("opcoes", "é uma lista de textos, como [\"espada\", \"arco\"], sem vazio nem repetido");
            else f.options = *options;
            whole = !f.options.empty();
        } else if (amount) {
            const auto least = amount_of(b, "de", std::string("falta o limite de baixo") + NoLimit, Farthest), most = amount_of(b, "ate", std::string("falta o limite de cima") + NoLimit, Farthest);
            if ((whole = least && most)) {
                f.least = *least, f.most = *most;
                if (f.least >= f.most) at(b, "ate"), wrong("ate", "é maior que de"), whole = false;
                for (const std::string_view field : {"de", "ate"}) if (const Value* v = at(b, field); f.kind == CardField::Whole && *v->as<double>() != std::floor(*v->as<double>())) wrong(field, "é inteiro, como o campo");
            }
        } else if (counted) {
            const bool text = f.kind == CardField::Text;
            const auto most = amount_of(b, "ate", std::string(text ? "falta ate, quantas letras cabem" : "falta ate, quantas fichas cabem") + NoLimit, text ? LongestText : MostPointed);
            if ((whole = most.has_value()) && (*most < 1 || *most != std::floor(*most))) wrong("ate", "é um número inteiro, de 1 para cima"), whole = false;
            else if (most) f.most = *most;
        }
        if (points) {
            f.points = text_of(b, "aponta", "falta aponta, o tipo das fichas para onde o campo aponta, como \"habilidade\"");
            f.otherwise = f.kind == CardField::One ? Value("") : Value(Value::Texts{});
            if (!f.points.empty()) pointers.push_back({file.name, b.id, "aponta", f.points, std::nullopt, nullptr, n});
            whole = whole && !f.points.empty();
        } else {
            const Value* start = at(b, "padrao");
            if (!start) wrong("padrao", "falta o padrão, o que vale na ficha que não diz este campo");
            else if (std::string why = whole ? f.check(*start) : ""; !why.empty()) wrong("padrao", std::move(why));
            else f.otherwise = *start;
        }
        type.fields.push_back(std::move(f));
    }
    return type;
}
}  // namespace

std::optional<Cards> Cards::read(const std::vector<File>& files, Flaws& out) {
    out.clear();
    Cards all;
    std::vector<Pointer> pointers;
    std::set<std::string> seen, filled;                     // os tipos que têm arquivo, mesmo com defeito: as fichas deles não ganham outro defeito por isso
    const auto stem = [](const File& file, std::string_view suffix) { return file.name.substr(0, file.name.size() - std::min(suffix.size(), file.name.size())); };
    for (const File& file : files) {
        const std::string id = stem(file, TypeFile);
        const size_t from = out.size();
        if (!file.name.ends_with(TypeFile)) {
            if (!file.name.ends_with(CardsFile)) out.push_back({"", "", "o arquivo de um tipo se chama NOME.tipo.toml, e o das fichas dele, NOME.fichas.toml", 0, file.name});
            continue;
        }
        if (!good_name(id)) { out.push_back({"", "", std::string("o arquivo se chama NOME.tipo.toml, e o nome tem só ") + NameRule, 0, file.name}); continue; }
        if (!seen.insert(id).second) { out.push_back({"", "", "o tipo " + id + " veio duas vezes", 0, file.name}); continue; }
        const std::vector<Block> found = blocks(file, nullptr, out);
        if (!right_format(file, found, TypeHeader, " e nome", from, out)) continue;
        CardType type = read_type(id, file, found, pointers, out);
        if (out.size() == from) all.types.emplace(id, std::move(type));
    }
    for (const File& file : files) {
        const std::string id = stem(file, CardsFile);
        const size_t from = out.size();
        const auto type = all.types.find(id);
        if (!file.name.ends_with(CardsFile) || (type == all.types.end() && seen.contains(id))) continue;
        if (type == all.types.end()) { out.push_back({"", "", "não há o tipo " + id + ": falta " + id + TypeFile + " nesta pasta", 0, file.name}); continue; }
        if (!filled.insert(id).second) { out.push_back({"", "", "as fichas de " + id + " vieram duas vezes", 0, file.name}); continue; }
        const std::vector<Block> found = blocks(file, &type->second.heading, out);
        if (!right_format(file, found, CardsHeader, "", from, out)) continue;
        Table table;
        for (const Block& b : found) {
            const auto wrong = [&](const Entry* e, std::string what) { out.push_back({b.id, e ? e->field : "", std::move(what), e ? e->line : b.line, file.name}); };
            if (b.id == CardsHeader) { for (const Entry& e : b.fields) if (e.field != "formato") wrong(&e, "a linha [fichas] só tem formato; cada ficha começa por [nome-dela]"); continue; }
            if (!good_card_name(b.id)) { wrong(nullptr, CardRule); continue; }
            Card& card = table[b.id];
            for (const Entry& e : b.fields) {
                const CardField* f = type->second.find(e.field);
                if (std::string why = f ? f->check(e.value) : no_field(type->second); !why.empty()) { wrong(&e, std::move(why)); continue; }
                if (!f->points.empty()) pointers.push_back({file.name, b.id, e.field, f->points, e.value, f, e.line});
                card.emplace(e.field, e.value);
            }
        }
        if (!table.empty()) all.cards.emplace(id, std::move(table));  // o tipo sem ficha nenhuma não tem tabela: assim duas bases iguais se escrevem igual
    }
    if (out.empty()) for (const Pointer& p : pointers) {     // só com tudo lido se sabe se o que é apontado existe
        if (!p.rule && !all.types.contains(p.type)) out.push_back({p.block, p.field, all.lacks(p.type), p.line, p.file});
        else if (const auto gone = p.rule ? missing(all, *p.rule, *p.value) : std::nullopt) out.push_back({p.block, p.field, "não há a ficha " + *gone + " em " + p.type, p.line, p.file});
    }
    std::stable_sort(out.begin(), out.end(), [](const Flaw& a, const Flaw& b) { return a.file != b.file ? a.file < b.file : a.line < b.line; });
    if (out.empty()) {
        for (const auto& [id, type] : all.types) all.known[id].cards = all.write(id);
        for (const File& file : files) if (file.name.ends_with(CardsFile)) all.known[stem(file, CardsFile)].file = file.text;
        return all;
    }
    if (out.size() > MostFlaws) { const size_t more = out.size() - MostFlaws; out.resize(MostFlaws), out.push_back({"", "", "e mais " + std::to_string(more)}); }
    return std::nullopt;
}
std::optional<Cards> Cards::load(const std::string& folder, Flaws& out, const Forbids& forbids) {
    std::vector<File> files;
    Flaws unread;
    if (const std::string wrong = forbids ? forbids(folder) : ""; !wrong.empty()) { out = {{"", "", folder + ": " + wrong}}; return std::nullopt; }
    std::error_code failed, ignored;
    for (std::filesystem::directory_iterator each(folder, failed), end; !failed && each != end; each.increment(failed)) {
        const std::string name = each->path().filename().string();
        if (!(name.ends_with(TypeFile) || name.ends_with(CardsFile)) || !each->is_regular_file(ignored)) continue;
        if (std::string wrong = forbids ? forbids(each->path().string()) : ""; !wrong.empty()) { unread.push_back({"", "", std::move(wrong), 0, name}); continue; }
        std::optional<std::string> text;
        if (!on_disk(each->path().string(), text)) unread.push_back({"", "", "existe, mas não consegui ler", 0, name});
        else if (text) files.push_back({name, std::move(*text)});
    }
    if (failed) { out = {{"", "", "não consegui ler a pasta " + folder}}; return std::nullopt; }
    if (!unread.empty()) { out = std::move(unread); return std::nullopt; }  // sem ele, os outros teriam defeitos que não têm
    std::sort(files.begin(), files.end(), [](const File& a, const File& b) { return a.name < b.name; });  // a pasta vem em qualquer ordem, e os defeitos saem sempre na mesma
    return read(files, out);
}
}  // namespace atelie
