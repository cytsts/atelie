// SPDX-License-Identifier: MIT
#include "atelie/tool.h"

#include <array>
#include <set>

#include "atelie/image.h"
#include "reader.h"

namespace atelie {
using namespace toml;
constexpr int Format = 1;
constexpr size_t MostFlaws = 20;
constexpr size_t LongestName = 40;                        // o nome da medida vira nome de variável e rótulo de controle
constexpr double Farthest = 1e6;                            // limite além disto não limita nada; é o mesmo teto dos campos da cena
constexpr std::array<std::string_view, 6> Kinds{"sim", "inteiro", "numero", "metros", "graus", "escolha"};  // na ordem de Measure::Kind
constexpr const char* KindsSaid = "sim, inteiro, numero, metros, graus ou escolha";
constexpr const char* NoLimit = ": medida sem limite é recusada";

static std::string plain(double v) { return Value(v).write(); }

std::string Measure::kind_name() const { return std::string(Kinds[size_t(kind)]); }
std::string Measure::check(const Value& v) const {
    if (kind == Yes) return v.as<bool>() ? "" : "é true ou false";
    if (kind == Choice) {
        const auto* t = v.as<std::string>();
        return t && std::find(options.begin(), options.end(), *t) != options.end() ? "" : (t ? v.write() + " não está nas opções, que são " : "é uma das opções: ") + Value(options).write();
    }
    const auto* n = v.as<double>();
    if (!n || !std::isfinite(*n)) return "é um número";
    if (kind == Whole && *n != std::floor(*n)) return plain(*n) + " não é inteiro";
    if (*n < least || *n > most) return plain(*n) + " passa do limite, que vai de " + plain(least) + " a " + plain(most);
    return "";
}

std::string Promise::say() const {
    std::string fits = "sem grade";
    if (gridded()) {
        const bool one = grid[0] == grid[1] && grid[1] == grid[2];
        fits = "na grade de " + (one ? plain(grid[0]) : plain(grid[0]) + " x " + plain(grid[1]) + " x " + plain(grid[2])) + " m, com folga de " + plain(grid_slack) + " m";
    }
    return std::string(closed ? "fechada" : "aberta") + ", " + fits + ", " + (uv_inside ? "UV de 0 a 1" : "UV livre") + ", duas rodadas iguais " +
           (repeat_slack > 0 ? "até " + plain(repeat_slack) + " m" : std::string("bit a bit"));
}

const Measure* Tool::find(std::string_view id) const {
    const auto i = std::find_if(measures.begin(), measures.end(), [&](const Measure& m) { return m.id == id; });
    return i == measures.end() ? nullptr : &*i;
}
std::optional<Values> Tool::fill(const Values& given, Flaws& out) const {
    out.clear();
    Values all;
    for (const auto& [id, value] : given) if (!find(id)) out.push_back({id, "", "a ferramenta não tem esta medida"});
    for (const Measure& m : measures) {
        const auto i = given.find(m.id);
        std::string why = i == given.end() ? "" : m.check(i->second);
        if (!why.empty()) out.push_back({m.id, "", std::move(why)});
        else all.emplace(m.id, i == given.end() ? m.otherwise : i->second);
    }
    if (out.empty()) return all;
    return std::nullopt;
}

// ---- ler ----
namespace {
struct Field { Value value; int line; };
struct Table { std::string id; int line = 0; std::map<std::string, Field, std::less<>> fields; };  // linha zero: a tabela não veio
}  // namespace
static bool good_name(std::string_view s) {                 // serve de nome de variável no script
    return !s.empty() && s.size() <= LongestName && lower(s[0]) && std::all_of(s.begin(), s.end(), [](char c) { return lower(c) || digit(c) || c == '_'; });
}
static std::optional<Tool> refused(Flaws& out) {
    std::stable_sort(out.begin(), out.end(), [](const Flaw& a, const Flaw& b) { return a.line < b.line; });
    if (out.size() > MostFlaws) { const size_t more = out.size() - MostFlaws; out.resize(MostFlaws), out.push_back({"", "", "e mais " + std::to_string(more)}); }
    return std::nullopt;
}

std::optional<Tool> Tool::read(std::string_view text, Flaws& out) {
    out.clear();
    if (text.starts_with("\xEF\xBB\xBF")) { out.push_back({"", "", "o arquivo começa com uma marca invisível, a BOM: grave em UTF-8 sem ela", 1}); return std::nullopt; }
    for (Reader all{text}; all.next();) {                   // o TOML não aceita estas letras nem em comentário
        if (!utf8(all.s)) out.push_back({"", "", "a linha não é UTF-8", all.line});
        else if (std::any_of(all.s.begin(), all.s.end(), control)) out.push_back({"", "", "há na linha uma letra de controle; no texto, escreva \\uXXXX", all.line});
    }
    if (!out.empty()) return refused(out);

    // Primeiro a escrita: cada [tabela] com os campos dela e a linha de cada um.
    Table self, piece;
    std::vector<Table> listed;
    Table* table = nullptr;
    bool headed = false;                                    // já veio uma linha [...], mesmo que recusada
    std::string id;                                         // a tabela em que estamos, como está escrita
    int n = 0;                                              // a linha em que começa o que se está lendo
    const auto wrong = [&](std::string_view field, std::string what) { out.push_back({id, std::string(field), std::move(what), n}); };
    Reader r{text};
    while (r.next()) {
        n = r.line, r.why.clear();
        r.space();
        if (r.s.empty() || r.s[0] == '#') continue;         // o contrato é escrito à mão e o programa não o regrava: o comentário não se perde
        if (r.s.starts_with("<<<<<<<") || r.s.starts_with("=======") || r.s.starts_with(">>>>>>>")) { wrong("", "sobrou aqui uma briga do git: escolha um dos lados"); continue; }
        if (r.take('[')) {
            const std::string name(r.s.substr(0, r.s.find(']')));
            r.s.remove_prefix(name.size());
            const bool closed = r.take(']'), measure = name.starts_with("medidas.");
            const std::string bare = measure ? name.substr(8) : name;
            r.space(), table = nullptr, headed = true, id = name;
            if (!closed || !(r.s.empty() || r.s[0] == '#') || !(measure ? good_name(bare) : name == "ferramenta" || name == "peca")) {
                id.clear();
                wrong("", "a linha é [ferramenta] ou [medidas.nome], ou ainda [peca]; o nome da medida tem só minúsculas sem acento, algarismos e _, começa por letra e tem até " + std::to_string(LongestName) + " letras");
                continue;
            }
            const auto same = std::find_if(listed.begin(), listed.end(), [&](const Table& t) { return t.id == bare; });
            Table& whole = name == "peca" ? piece : self;
            const int was = !measure ? whole.line : same == listed.end() ? 0 : same->line;
            if (was) { wrong("", "já está na linha " + std::to_string(was) + ": junte as duas"); continue; }
            table = measure ? &listed.emplace_back() : &whole;
            table->id = bare, table->line = n;
            continue;
        }
        const size_t stop = std::min(r.s.find_first_of(" \t="), r.s.size());
        const std::string field(r.s.substr(0, stop));
        r.s.remove_prefix(stop), r.space();
        if (!r.take('=')) { wrong("", "não entendi a linha: ela é [ferramenta], [medidas.nome], [peca] ou campo = valor"); continue; }
        if (!headed) { wrong(field, "antes dos campos vem a linha [ferramenta]"); continue; }
        r.space();
        const auto value = r.value();
        r.space();
        if (!value) { wrong(field, r.why == Lost ? "dentro da lista não vai comentário: ponha numa linha só dele" : r.why); continue; }
        if (!r.s.empty() && r.s[0] != '#') { wrong(field, "sobrou algo depois do valor"); continue; }
        if (!table) continue;                               // a tabela já foi recusada
        const auto [was, fresh] = table->fields.emplace(field, Field{*value, n});
        if (!fresh) wrong(field, "o campo já está na linha " + std::to_string(was->second.line));
    }

    // O campo de uma tabela; `n` fica na linha dele ou, se falta, na da tabela.
    const auto at = [&](const Table& t, std::string_view field) -> const Value* {
        const auto i = t.fields.find(field);
        n = i == t.fields.end() ? t.line : i->second.line;
        return i == t.fields.end() ? nullptr : &i->second.value;
    };
    const auto text_of = [&](const Table& t, std::string_view field, std::string_view missing) -> std::string {
        const Value* v = at(t, field);
        const auto* s = v ? v->as<std::string>() : nullptr;
        if (!v) { if (!missing.empty()) wrong(field, std::string(missing)); }
        else if (!s || s->empty()) wrong(field, "é um \"texto\", e não fica vazio");
        return s ? *s : "";
    };
    const auto amount_of = [&](const Table& t, std::string_view field, std::string_view missing) -> std::optional<double> {
        const Value* v = at(t, field);
        const auto* d = v ? v->as<double>() : nullptr;
        if (!v) { if (!missing.empty()) wrong(field, std::string(missing)); }
        else if (!d || std::fabs(*d) > Farthest) wrong(field, "é um número de " + plain(-Farthest) + " a " + plain(Farthest));
        else return *d;
        return std::nullopt;
    };
    const auto only = [&](const Table& t, std::initializer_list<std::string_view> fields, const char* what) {
        for (const auto& [field, f] : t.fields) if (std::find(fields.begin(), fields.end(), field) == fields.end()) n = f.line, wrong(field, what);
    };

    id = "ferramenta";
    const Value* format = at(self, "formato");
    const double* version = format ? format->as<double>() : nullptr;
    if (version && *version > Format && *version == std::floor(*version)) {  // o resto pode ser novidade, e não defeito; formato quebrado, como 1.5, não é de Ateliê nenhum
        out.clear();
        wrong("formato", "foi escrito para um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Format));
        return std::nullopt;
    }
    if (!out.empty()) return refused(out);
    if (!self.line) { id.clear(), wrong("", "falta a linha [ferramenta], com formato = " + std::to_string(Format) + ", nome, faz e script"); return std::nullopt; }
    if (!version || *version != Format) { wrong("formato", "falta formato = " + std::to_string(Format)); return std::nullopt; }

    // Depois o conteúdo: o que falta, o que sobra e o que não cabe no limite.
    Tool tool;
    only(self, {"formato", "nome", "faz", "script"}, "a ferramenta tem formato, nome, faz e script; cada medida vai em [medidas.nome]");
    tool.name = text_of(self, "nome", "falta o nome, como a pessoa vai ver a ferramenta");
    tool.about = text_of(self, "faz", "falta dizer o que ela faz, numa frase");
    tool.script = text_of(self, "script", "falta o script que ela roda, como \"parede.py\"");
    if (!tool.script.empty() && !inside(tool.script)) wrong("script", "é o caminho a partir da pasta do contrato, como \"parede.py\", sem .. nem barra no começo");
    for (const Table& t : listed) {
        id = "medidas." + t.id;
        Measure m;
        m.id = t.id;
        only(t, {"nome", "sobre", "tipo", "de", "ate", "padrao", "passo", "opcoes"}, "a medida tem nome, sobre, tipo, de, ate, padrao, passo e opcoes");
        m.name = text_of(t, "nome", ""), m.about = text_of(t, "sobre", "");
        if (m.name.empty()) m.name = t.id;
        const std::string kind = text_of(t, "tipo", std::string("falta o tipo: ") + KindsSaid);
        const auto found = std::find(Kinds.begin(), Kinds.end(), kind);
        if (found == Kinds.end()) { if (!kind.empty()) wrong("tipo", std::string("é ") + KindsSaid); continue; }
        m.kind = Measure::Kind(found - Kinds.begin());
        const bool amount = m.kind != Measure::Yes && m.kind != Measure::Choice;
        for (const std::string_view field : {"de", "ate", "passo"}) if (!amount && at(t, field)) wrong(field, "não vale no tipo " + kind + ", que já tem limite: " + (m.kind == Measure::Yes ? "true ou false" : "as opcoes"));
        if (m.kind != Measure::Choice && at(t, "opcoes")) wrong("opcoes", "só vale no tipo escolha");
        const Value* start = at(t, "padrao");
        if (!start) wrong("padrao", "falta o padrão, o valor com que a medida começa: medida sem padrão é recusada");
        if (m.kind == Measure::Choice) {
            const Value* list = at(t, "opcoes");
            const auto* options = list ? list->as<Value::Texts>() : nullptr;
            if (!list) wrong("opcoes", std::string("faltam as opções, como [\"pedra\", \"tijolo\"], que são o limite da escolha") + NoLimit);
            else if (!options || std::set<std::string>(options->begin(), options->end()).size() != options->size() || std::find(options->begin(), options->end(), "") != options->end())
                wrong("opcoes", "é uma lista de textos, como [\"pedra\", \"tijolo\"], sem vazio nem repetido");
            else m.options = *options;
            if (m.options.empty()) continue;
        } else if (amount) {
            const auto least = amount_of(t, "de", std::string("falta o limite de baixo") + NoLimit);
            const auto most = amount_of(t, "ate", std::string("falta o limite de cima") + NoLimit);
            const auto step = amount_of(t, "passo", "");
            if (!least || !most) continue;
            m.least = *least, m.most = *most;
            if (m.least >= m.most) { at(t, "ate"), wrong("ate", "é maior que de"); continue; }
            for (const std::string_view field : {"de", "ate", "passo"}) {
                const Value* v = at(t, field);
                const auto* d = v ? v->as<double>() : nullptr;
                if (m.kind == Measure::Whole && d && *d != std::floor(*d)) wrong(field, "é inteiro, como a medida");
            }
            at(t, "passo");
            if (step && (*step <= 0 || *step > m.most - m.least)) wrong("passo", "é maior que zero e cabe entre de e ate");
            else if (step) m.step = *step;
        }
        at(t, "padrao");
        if (std::string why = start ? m.check(*start) : ""; !why.empty()) wrong("padrao", std::move(why));
        else if (start) m.otherwise = *start;
        tool.measures.push_back(std::move(m));
    }
    // Por fim o que a peça promete. A tabela pode faltar, e cada campo dela também: vale o padrão.
    id = "peca";
    only(piece, {"fechada", "grade", "folga_da_grade", "uv_de_0_a_1", "folga_entre_rodadas"}, "a peça tem fechada, grade, folga_da_grade, uv_de_0_a_1 e folga_entre_rodadas");
    const auto yes_of = [&](std::string_view field, bool& to) {
        const Value* v = at(piece, field);
        if (const bool* b = v ? v->as<bool>() : nullptr) to = *b;
        else if (v) wrong(field, "é true ou false");
    };
    Promise& promise = tool.promise;
    yes_of("fechada", promise.closed), yes_of("uv_de_0_a_1", promise.uv_inside);
    if (const Value* grid = at(piece, "grade")) {
        const auto *one = grid->as<double>();
        const auto *each = grid->as<Value::Numbers>();
        const Value::Numbers steps = one ? Value::Numbers(3, *one) : each ? *each : Value::Numbers();
        const bool fits = steps.size() == 3 && std::all_of(steps.begin(), steps.end(), [](double s) { return s >= 0 && s <= Farthest; });  // o que não é número também cai aqui
        if (!fits || std::all_of(steps.begin(), steps.end(), [](double s) { return s == 0; })) wrong("grade", "é o passo em metros, maior que zero e até " + plain(Farthest) + ", ou os três, [x, y, z], com zero no eixo que fica livre");
        else std::copy(steps.begin(), steps.end(), promise.grid);
    }
    double least = Farthest;                                // o menor passo: folga de metade dele já deixaria passar qualquer ponto
    for (const double step : promise.grid) if (step > 0) least = std::min(least, step);
    if (const auto slack = amount_of(piece, "folga_da_grade", "")) {
        if (!promise.gridded()) wrong("folga_da_grade", "só vale com a grade");
        else if (*slack < 0 || *slack >= least / 2) wrong("folga_da_grade", "vai de zero a menos da metade do passo da grade, que é " + plain(least) + " m");
        else promise.grid_slack = *slack;
    } else if (promise.gridded() && promise.grid_slack >= least / 2) promise.grid_slack = least / 4;  // grade mais fina que a folga de costume
    if (const auto slack = amount_of(piece, "folga_entre_rodadas", "")) {
        if (*slack < 0 || *slack > 1) wrong("folga_entre_rodadas", "vai de zero, que é igual bit a bit, a 1");
        else promise.repeat_slack = *slack;
    }
    if (!out.empty()) return refused(out);
    return tool;
}
std::optional<Tool> Tool::load(const std::string& path, Flaws& out) {
    const std::vector<uint8_t> bytes = load_file(path);
    const std::string_view file = std::string_view(path).substr(path.find_last_of('/') + 1);  // sem barra, é o caminho inteiro
    if (!file.ends_with(".ferramenta.toml") || file == ".ferramenta.toml") out = {{"", "", "o contrato se chama NOME.ferramenta.toml"}};
    else if (bytes.empty()) out = {{"", "", "não consegui ler " + path + ", ou está vazio"}};
    else return read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, out);
    return std::nullopt;
}
}  // namespace atelie
