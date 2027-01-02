// SPDX-License-Identifier: MIT
#include "atelie/screen.h"

#include "atelie/commands.h"
#include "atelie/image.h"
#include "reader.h"

namespace atelie {
using namespace toml;
constexpr size_t MostFlaws = 20, MostControls = 500, MostItems = 2000, MostDeep = 8;
constexpr const char* KindNames[] = {"caixa", "texto", "botao", "lista", "abas", "aba", "imagem", "deslizante", "ligar", "botao-figura", "grade", "fileira"};
constexpr const char* Anchors = "centro cima baixo esquerda direita cima-esquerda cima-direita baixo-esquerda baixo-direita";

// Cada campo, uma vez só: em que coisas ele existe, o que aceita e o que vale quando ninguém o diz. `options` são as palavras aceitas.
namespace {
struct Field { const char *name, *kinds; Rule::Kind kind; double least, most; Value otherwise; const char *options, *about; };
}
static const std::vector<Field>& table() {
    static const std::vector<Field> list = {
        {"de", "deslizante", Rule::Number, -1e6, 1e6, 0, "", "o menor valor"},
        {"ate", "deslizante", Rule::Number, -1e6, 1e6, 100, "", "o maior valor"},
        {"passo", "deslizante", Rule::Number, 1e-6, 1e6, 1, "", "de quanto em quanto anda"},
        {"itens", "lista", Rule::Any, 0, 0, Value::Texts{}, "", "as linhas: uma lista de textos"},  // este e os três de cima antes de `valor` e `escolhido`, que dependem deles
        {"texto", "texto botao aba deslizante ligar imagem botao-figura", Rule::Text, 0, 8000, "", "", "o que está escrito"},
        {"valor", "deslizante", Rule::Number, -1e6, 1e6, 0, "", "onde o controle está"},
        {"ligado", "ligar", Rule::Yes, 0, 0, false, "", "se está ligado"},
        {"escolhido", "lista", Rule::Whole, 0, double(MostItems), 0, "", "a linha escolhida, contada do um; zero é nenhuma"},
        {"escolhida", "abas", Rule::Text, 0, 80, "", "", "a aba à frente; sem isto, a primeira"},
        {"linhas", "lista", Rule::Whole, 1, 50, 6, "", "quantas linhas aparecem de uma vez"},
        {"quebra", "lista", Rule::Yes, 0, 0, false, "", "a linha que não cabe na largura vira mais de uma; sem isto, acaba em reticências"},
        {"escolhido", "imagem botao-figura", Rule::Yes, 0, 0, false, "", "tem a marca de escolhido"},
        {"destaque", "imagem botao-figura", Rule::Yes, 0, 0, false, "", "tem a marca de destaque, como a casa aonde a peça pode ir"},
        {"destaque", "botao", Rule::Yes, 0, 0, false, "", "é o principal da tela; se mais de um é, aparece o primeiro que pode ser usado"},
        {"casa", "imagem botao-figura", Rule::Whole, 0, 2500, 0, "", "na grade: em que casa fica, contada do um, da esquerda para a direita e de cima para baixo; zero é a próxima"},
        {"linhas", "grade", Rule::Whole, 1, 50, 3, "", "quantas linhas de casas"},
        {"colunas", "grade", Rule::Whole, 1, 50, 3, "", "quantas colunas de casas"},
        {"proporcao", "grade", Rule::Number, .1, 10, 1, "", "a largura da casa dividida pela altura: 1 é quadrada"},
        {"vao", "grade", Rule::Number, 0, 200, 0, "", "o espaço entre as casas"},
        {"largura", "grade", Rule::Number, 16, 8000, 720, "", "a maior; encolhe para caber na janela"},
        {"figura", "imagem botao botao-figura", Rule::Any, 0, 1e6, 0, "", "o arquivo da figura, a partir da pasta do projeto, ou o número dela no pincel"},
        {"recorte", "imagem botao botao-figura", Rule::Any, 0, 1e6, Value::Numbers{}, "", "o pedaço da figura: x, y, largura e altura, em pontos dela"},
        {"largura", "caixa", Rule::Number, 16, 8000, 720, "", "em unidades do pincel; a tela estreita a encolhe"},
        {"largura", "imagem botao-figura", Rule::Number, 16, 8000, 240, "", "em unidades do pincel"},
        {"altura", "imagem botao-figura", Rule::Number, 16, 8000, 240, "", "em unidades do pincel"},
        {"largura_baixa", "caixa", Rule::Number, 0, 8000, 0, "", "a largura na tela baixa; zero é a mesma"},
        {"ancora", "caixa", Rule::Text, 0, 80, "centro", Anchors, "em que parte da tela a caixa fica"},
        {"linha", "caixa", Rule::Yes, 0, 0, false, "", "o que está nela vai lado a lado"},
        {"linha_baixa", "caixa", Rule::Yes, 0, 0, false, "", "vai lado a lado só na tela baixa, em que uma coluna não cabe sem rolar"},
        {"moldura", "caixa", Rule::Yes, 0, 0, true, "", "tem fundo e margem"},
        {"tamanho", "texto", Rule::Text, 0, 80, "corpo", "corpo titulo pequeno", "o tamanho da letra"},
        {"lado", "texto", Rule::Text, 0, 80, "esquerda", "esquerda centro direita", "para que lado o texto encosta"},
        {"visivel", "caixa texto botao lista abas aba imagem deslizante ligar botao-figura grade fileira", Rule::Yes, 0, 0, true, "", "aparece na tela"},
        {"ativo", "botao lista abas deslizante ligar botao-figura", Rule::Yes, 0, 0, true, "", "pode ser usado"},
    };
    return list;
}
static size_t letters(std::string_view s) { return size_t(std::count_if(s.begin(), s.end(), [](char c) { return (uint8_t(c) & 0xC0) != 0x80; })); }
static bool word_in(std::string_view list, std::string_view word) {
    for (size_t at = 0; at < list.size();) { const size_t end = std::min(list.find(' ', at), list.size()); if (list.substr(at, end - at) == word) return true; at = end + 1; }
    return false;
}
static const Field* field_of(Control::Kind kind, std::string_view name) {
    for (const Field& f : table()) if (f.name == name && word_in(f.kinds, KindNames[kind])) return &f;
    return nullptr;
}
std::vector<ControlField> control_fields() { std::vector<ControlField> o; for (const Field& f : table()) o.push_back({f.name, f.kinds, f.about}); return o; }

// O valor sozinho. O que depende de outro campo fica em `settle`.
static std::string wrong_value(const Field& f, const Value& v) {
    if (std::string_view(f.name) == "itens") {
        const auto* numbers = v.as<Value::Numbers>();       // a lista vazia não diz de que é
        const auto* texts = v.as<Value::Texts>();
        if (!texts && !(numbers && numbers->empty())) return "é uma lista de textos, como [\"Um\", \"Dois\"]";
        if (texts && texts->size() > MostItems) return "tem " + std::to_string(texts->size()) + " linhas, e cabem " + std::to_string(MostItems);
        if (texts) for (const std::string& t : *texts) if (letters(t) > 400 || !utf8(t)) return "cada linha tem até 400 letras, em UTF-8";
        return "";
    }
    if (std::string wrong = fits({f.name, f.about, f.kind, f.least, f.most}, v); !wrong.empty()) return wrong;
    const auto* t = v.as<std::string>();
    if (t && !utf8(*t)) return "não é UTF-8";
    if (std::string_view(f.name) == "figura") {
        const auto* n = v.as<double>();
        if (t ? !t->empty() && (t->size() > 400 || !inside(*t)) : !n || *n != std::floor(*n)) return "é o arquivo da figura, dentro da pasta do projeto, como \"arte/pecas.png\", ou o número dela";
    }
    if (std::string_view(f.name) == "recorte") {
        const auto* list = v.as<Value::Numbers>();
        if (!list || (!list->empty() && (list->size() != 4 || (*list)[2] < 1 || (*list)[3] < 1)) || std::any_of(list->begin(), list->end(), [](double x) { return x != std::floor(x); })) return "são quatro números inteiros: x, y, largura e altura, como [0, 0, 64, 64]";
    }
    if (*f.options && !word_in(f.options, *t)) return "é um destes: " + std::string(f.options);
    return "";
}
// O que um campo tem com os outros, com a mudança já feita. A resposta começa pelo campo. O que só ficou de fora do limite novo volta para dentro dele.
static std::string settle(Control& c, std::string_view changed) {
    if (c.kind == Control::Slider) {
        const double from = c.number("de", 0), to = c.number("ate", 100), at = c.number("valor", from);
        if (from >= to) return "ate: o maior valor tem de ser maior que o menor, que está em de";
        if (changed == "valor" && (at < from || at > to)) return "valor: " + Value(at).write() + " passa do limite, que vai de " + Value(from).write() + " a " + Value(to).write();
        c.fields.insert_or_assign("valor", std::clamp(at, from, to));
    }
    if (c.kind == Control::List) {
        const auto count = double(c.items().size()), at = c.number("escolhido", 0);
        if (changed == "escolhido" && at > count) return "escolhido: a lista tem " + Value(count).write() + " linhas";
        if (at > count) c.fields.insert_or_assign("escolhido", 0);
    }
    return "";
}

const Control* GameScreen::find(std::string_view id) const { for (const Control& c : all) if (c.id == id) return &c; return nullptr; }
Control* GameScreen::own(std::string_view id) { return const_cast<Control*>(find(id)); }

static bool same_anchor(const std::vector<Control>& all, std::string_view self, std::string_view anchor) {
    return std::any_of(all.begin(), all.end(), [&](const Control& c) { return c.parent.empty() && c.id != self && c.text("ancora", "centro") == anchor; });
}
constexpr const char* NoCell = "casa: só o que está dentro de uma grade tem";
static std::string taken(std::string_view anchor) { return "já há uma caixa em " + std::string(anchor) + ": ponha uma dentro da outra, ou mude a ancora"; }

std::string GameScreen::add(const std::string& id, std::string_view kind, const std::string& parent, const ControlFields& fields, int position) {
    if (!good_id(id) || id == Itself) return id == Itself ? "este nome é da própria tela: use outro" : "o nome tem só minúsculas sem acento, algarismos, - e _, e começa por letra";
    if (find(id)) return "já há nesta tela algo com o nome " + id;
    if (all.size() >= MostControls) return "a tela já tem " + std::to_string(MostControls) + " coisas, que é o máximo";
    const auto k = std::find(std::begin(KindNames), std::end(KindNames), kind);
    if (k == std::end(KindNames)) { std::string names; for (const char* n : KindNames) names += std::string(names.empty() ? "" : ", ") + n; return "o tipo é um destes: " + names; }
    Control c;
    c.id = id, c.parent = parent, c.kind = Control::Kind(k - std::begin(KindNames));
    if (parent.empty() && c.kind != Control::Box) return "falta em: o nome da caixa em que isto fica";
    if (!parent.empty()) {
        const Control* in = find(parent);
        if (!in) return "não há antes disto uma caixa chamada " + parent;
        if ((c.kind == Control::Tab) != (in->kind == Control::Tabs)) return c.kind == Control::Tab ? "a aba fica dentro de algo do tipo abas" : "dentro de abas só vai aba";
        const bool holder = in->kind == Control::Grid || in->kind == Control::Row;
        if (in->kind != Control::Box && in->kind != Control::Tab && in->kind != Control::Tabs && !holder) return parent + " não guarda nada dentro: só caixa, aba, grade e fileira guardam";
        if (holder && c.kind != Control::Picture && c.kind != Control::Figure) return "dentro de grade e de fileira só vai imagem e botao-figura";
        if (in->kind != Control::Grid && fields.contains("casa")) return NoCell;
        size_t deep = 1;
        for (const Control* up = in; !up->parent.empty(); up = find(up->parent)) deep++;
        if (deep > MostDeep) return "em: uma coisa fica dentro de até " + std::to_string(MostDeep) + " outras, e esta ficaria dentro de " + std::to_string(deep);
        if (fields.contains("ancora")) return "ancora: só a caixa que não está dentro de outra tem";
    }
    for (const auto& [name, v] : fields) if (!field_of(c.kind, name)) {
        std::string names;
        for (const Field& f : table()) if (word_in(f.kinds, *k)) names += std::string(names.empty() ? "" : ", ") + f.name;
        return name + ": " + *k + " não tem este campo; tem " + names;
    }
    for (const Field& f : table()) if (const auto given = fields.find(f.name); given != fields.end() && word_in(f.kinds, *k)) {  // na ordem da tabela: o limite vem antes do valor
        if (const std::string wrong = wrong_value(f, given->second); !wrong.empty()) return given->first + ": " + wrong;
        c.fields.insert_or_assign(given->first, given->second);
    }
    for (const char* name : {"valor", "escolhido"}) if (const std::string wrong = settle(c, fields.contains(name) ? name : ""); !wrong.empty()) return wrong;
    if (parent.empty() && same_anchor(all, id, c.text("ancora", "centro"))) return "ancora: " + taken(c.text("ancora", "centro"));
    all.push_back(std::move(c));
    if (const Control* in = find(parent); in && in->kind == Control::Grid) if (const std::string wrong = crowded(*in); !wrong.empty()) { all.pop_back(); return wrong; }
    if (const std::string wrong = position ? move(id, position) : ""; !wrong.empty()) { all.pop_back(); return wrong; }
    return "";
}

std::string GameScreen::move(std::string_view id, int position) {
    const Control* c = find(id);
    if (!c) return "não há nesta tela " + std::string(id);
    std::vector<std::string> beside;                        // os irmãos, sem ele
    for (const Control& k : all) if (k.parent == c->parent && k.id != id) beside.push_back(k.id);
    if (position < 1 || size_t(position) > beside.size() + 1) return "posicao: vai de 1 a " + std::to_string(beside.size() + 1);
    const auto with = family(id);
    const auto cut = std::stable_partition(all.begin(), all.end(), [&](const Control& k) { return std::find(with.begin(), with.end(), k.id) == with.end(); });
    if (size_t(position) <= beside.size()) std::rotate(std::find_if(all.begin(), cut, [&](const Control& k) { return k.id == beside[size_t(position) - 1]; }), cut, all.end());
    return "";
}
std::vector<std::string> GameScreen::family(std::string_view id) const {
    std::vector<std::string> o{std::string(id)};            // quem está dentro vem sempre depois
    for (const Control& c : all) if (std::find(o.begin(), o.end(), c.parent) != o.end()) o.push_back(c.id);
    return o;
}

std::string GameScreen::change(std::string_view id, std::string_view field, const Value& v) {
    if (id == Itself) {
        const auto *n = v.as<double>();
        const auto *t = v.as<std::string>();
        if (field == "fundo") { if (!n || !(*n >= 0 && *n <= 1)) return "fundo: vai de 0, que é nada, a 1, que é preto"; veil = float(*n); }
        else if (field == "prende") { if (!v.as<bool>()) return "prende: é true ou false"; grabs = *v.as<bool>(); }
        else if (field == "comeca" || field == "volta") {
            const Control* c = t ? find(*t) : nullptr;
            if (!t || (!t->empty() && (!c || !c->acts()))) return std::string(field) + ": é o nome de um botão, ou de outra coisa que se aciona, desta tela";
            (field == "comeca" ? first : back) = *t;
        } else return std::string(field) + ": a tela tem fundo, prende, comeca e volta";
        return "";
    }
    Control* c = own(id);
    if (!c) return "não há nesta tela " + std::string(id);
    const Field* f = field_of(c->kind, field);
    if (!f) return std::string(field) + ": " + KindNames[c->kind] + " não tem este campo";
    if (std::string wrong = wrong_value(*f, v); !wrong.empty()) return std::string(field) + ": " + wrong;
    const Control* in = find(c->parent);
    if (field == "casa" && (!in || in->kind != Control::Grid)) return NoCell;
    if (field == "ancora" && !c->parent.empty()) return "ancora: só a caixa que não está dentro de outra tem";
    if (field == "ancora" && same_anchor(all, id, *v.as<std::string>())) return "ancora: " + taken(*v.as<std::string>());
    if (field == "escolhida") if (const Control* tab = find(*v.as<std::string>()); !tab || tab->parent != id) return "escolhida: não há aqui uma aba chamada " + *v.as<std::string>();
    Control next = *c;
    next.fields.insert_or_assign(std::string(field), v);
    if (std::string wrong = settle(next, field); !wrong.empty()) return wrong;
    std::swap(*c, next);
    const Control* grid = c->kind == Control::Grid ? c : field == "casa" ? in : nullptr;
    if (const std::string wrong = grid ? crowded(*grid) : ""; !wrong.empty()) { std::swap(*c, next); return wrong; }
    return "";
}
std::string GameScreen::crowded(const Control& grid) const {
    const double cells = grid.number("linhas", 3) * grid.number("colunas", 3);
    double loose = 0;
    for (const Control& c : all) if (c.parent == grid.id) if (const double at = c.number("casa"); at > cells || (at == 0 && ++loose > cells)) return (at ? "casa: " : "") + grid.id + " tem " + Value(cells).write() + " casas" + (at ? ", e " + c.id + " ficaria na " + Value(at).write() : ", todas com uma coisa: diga em casa a de cada peça que fica por cima");
    return "";
}

std::string GameScreen::remove(std::string_view id) {
    if (!find(id)) return "não há nesta tela " + std::string(id);
    const auto gone = family(id);
    const auto out = [&](std::string_view name) { return std::find(gone.begin(), gone.end(), name) != gone.end(); };
    std::erase_if(all, [&](const Control& c) { return out(c.id); });
    for (Control& c : all) if (c.kind == Control::Tabs && out(c.text("escolhida"))) c.fields.erase("escolhida");
    if (out(first)) first.clear();
    if (out(back)) back.clear();
    return "";
}

std::optional<Value> GameScreen::read(std::string_view id, std::string_view field) const {
    if (id == Itself) return field == "fundo" ? std::optional(Value(veil)) : field == "prende" ? std::optional(Value(grabs)) : field == "comeca" ? std::optional(Value(first)) : field == "volta" ? std::optional(Value(back)) : std::nullopt;
    const Control* c = find(id);
    const Field* f = c ? field_of(c->kind, field) : nullptr;
    if (!f) return std::nullopt;
    const Value* v = c->find(field);
    return v ? *v : f->otherwise;
}

std::string GameScreen::names_missing() const {
    for (const Control& c : all) if (const std::string tab = c.text("escolhida"); !tab.empty()) if (const Control* t = find(tab); !t || t->parent != c.id) return "escolhida: não há em " + c.id + " uma aba chamada " + tab;
    return "";
}

// ---- o arquivo ----
std::optional<GameScreen> GameScreen::read_file(std::string_view text, Flaws& out) {
    struct Entry { Value value; int line; };
    struct Part { std::string id; int line; std::map<std::string, Entry, std::less<>> fields; };
    out.clear();
    std::vector<Part> parts;
    std::string in;
    int n = 0;
    const auto wrong = [&](std::string field, std::string what) { out.push_back({in, std::move(field), std::move(what), n}); };
    if (text.starts_with("\xEF\xBB\xBF")) { out.push_back({"", "", "o arquivo começa com uma marca invisível, a BOM: grave em UTF-8 sem ela", 1}); return std::nullopt; }
    Reader r{text};
    bool open = false, started = false;
    while (r.next()) {
        n = r.line, r.why.clear();
        if (!utf8(r.s)) { wrong("", "a linha não é UTF-8"); continue; }
        r.space();
        if (r.s.empty() || r.s[0] == '#') continue;
        if (r.take('[')) {
            const size_t close = r.s.find(']');
            in = r.s.substr(0, close), started = true, open = false;
            if (close != r.s.npos) r.s.remove_prefix(close + 1), r.space();
            const auto was = std::find_if(parts.begin(), parts.end(), [&](const Part& p) { return p.id == in; });
            if (close == r.s.npos || !good_id(in) || !(r.s.empty() || r.s[0] == '#')) in.clear(), wrong("", "cada coisa começa por uma linha só com [nome-dela], com minúsculas sem acento, algarismos, - e _");
            else if (was != parts.end()) wrong("", "este nome já está na linha " + std::to_string(was->line) + ": dê outro a um dos dois");
            else if (parts.size() > MostControls) { wrong("", "a tela já tem " + std::to_string(MostControls) + " coisas, que é o máximo"); break; }
            else parts.push_back({in, n, {}}), open = true;
            continue;
        }
        const size_t stop = std::min(r.s.find_first_of(" \t="), r.s.size());
        const std::string field(r.s.substr(0, stop));
        r.s.remove_prefix(stop), r.space();
        if (!r.take('=')) { wrong("", "não entendi a linha: ela é [nome] ou campo = valor"); continue; }
        if (!started) { wrong(field, "antes dos campos vem a linha [tela]"); continue; }
        r.space();
        const auto value = r.value();
        r.space();
        if (!value) { wrong(field, r.why == Lost ? "dentro da lista não vai comentário: ponha-o na linha de cima" : r.why); continue; }
        if (!r.s.empty() && r.s[0] != '#') { wrong(field, "sobrou algo depois do valor"); continue; }
        if (!open) continue;
        if (const auto [was, fresh] = parts.back().fields.try_emplace(field, Entry{*value, n}); !fresh) wrong(field, "o campo já está na linha " + std::to_string(was->second.line));
    }
    GameScreen screen;
    const auto split = [](const std::string& why, const std::map<std::string, Entry, std::less<>>& fields, int line, Flaw& flaw) {  // "campo: o que houve" ganha a linha do campo
        const size_t cut = why.find(": ");
        const auto f = cut == why.npos ? fields.end() : fields.find(why.substr(0, cut));
        flaw.line = f == fields.end() ? line : f->second.line;
        flaw.field = f == fields.end() ? "" : f->first, flaw.what = f == fields.end() ? why : why.substr(cut + 2);
    };
    const auto top = std::find_if(parts.begin(), parts.end(), [](const Part& p) { return p.id == Itself; });
    const auto version = top == parts.end() ? decltype(top->fields.end()){} : top->fields.find("formato");
    if (top != parts.end() && version != top->fields.end()) if (const double* v = version->second.value.as<double>(); v && *v > Format) {  // o resto pode ser novidade, e não defeito
        out = {{Itself, "formato", "foi feita para um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Format), version->second.line}};
        return std::nullopt;
    }
    if (out.empty()) {
        in = Itself, n = top == parts.end() ? 0 : top->line;
        const double* written = top == parts.end() || version == top->fields.end() ? nullptr : version->second.value.as<double>();
        if (written) n = version->second.line;
        if (top == parts.end()) in.clear(), wrong("", "falta a linha [tela], com formato = 1");
        else if (!written || *written != Format) wrong("formato", "falta formato = 1");
        else {
            for (Part& p : parts) {
                if (p.id == Itself) continue;
                Flaw flaw{p.id, "", "", p.line};
                const auto take = [&](const char* name) { const auto f = p.fields.find(name); const auto* t = f == p.fields.end() ? nullptr : f->second.value.as<std::string>(); return t ? *t : std::string(); };
                ControlFields fields;
                for (const auto& [name, e] : p.fields) if (name != "tipo" && name != "em") fields.emplace(name, e.value);
                if (const std::string why = screen.add(p.id, take("tipo"), take("em"), fields); !why.empty()) split(why, p.fields, p.line, flaw), out.push_back(flaw);
            }
            if (out.empty()) for (const auto& [name, e] : top->fields) if (name != "formato") if (const std::string why = screen.change(Itself, name, e.value); !why.empty()) { Flaw flaw{Itself, "", "", 0}; split(why, top->fields, e.line, flaw), out.push_back(flaw); }
            if (out.empty()) if (const std::string why = screen.names_missing(); !why.empty()) out.push_back({"", "", why, 0});
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const Flaw& a, const Flaw& b) { return a.line < b.line; });
    if (out.empty()) return screen;
    if (out.size() > MostFlaws) { const size_t more = out.size() - MostFlaws; out.resize(MostFlaws), out.push_back({"", "", "e mais " + std::to_string(more)}); }
    return std::nullopt;
}
std::optional<GameScreen> GameScreen::load(const std::string& path, Flaws& out) {
    const std::vector<uint8_t> bytes = load_file(path);
    if (!bytes.empty()) return read_file({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, out);
    out = {{"", "", "não consegui ler " + path + ", ou está vazio"}};
    return std::nullopt;
}
}  // namespace atelie
