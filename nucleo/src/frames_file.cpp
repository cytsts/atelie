// SPDX-License-Identifier: MIT
#include "atelie/frames_file.h"

#include <set>

#include "atelie/image.h"
#include "reader.h"

namespace atelie {
using namespace toml;
constexpr size_t MostFlaws = 20;
constexpr double Most = 1e6;                                // o maior número de quadro e a maior medida da grade: além disso é engano
constexpr const char* Topmost = "comentário aqui se perderia ao gravar: fica só no topo do arquivo";
constexpr const char* Named = "tem só minúsculas sem acento, algarismos, - e _, e começa por letra";

// A mesma regra do número de uma peça da cena.
static bool is_id(std::string_view s) { return !s.empty() && s.size() <= 80 && lower(s[0]) && std::all_of(s.begin(), s.end(), [](char c) { return lower(c) || digit(c) || c == '-' || c == '_'; }); }
static double wide(float v) { return *Value(v).as<double>(); }  // .1f vira 0.1, como na cena
static std::string list(Value::Numbers n) { return Value(std::move(n)).write(); }

// ---- conferir ----
Flaws frame_flaws(const FrameSheet& s) {
    Flaws out;
    const auto wrong = [&](std::string_view clip, std::string_view field, std::string what) { out.push_back({std::string(clip), std::string(field), std::move(what)}); };
    for (std::string_view left = s.heading; !left.empty();) {
        const size_t end = left.find('\n');
        const std::string_view line = left.substr(0, end);
        if (end == left.npos || (!line.empty() && line[0] != '#') || !utf8(line) || std::any_of(line.begin(), line.end(), control)) { wrong("", "", "no topo só vão linhas de comentário, começadas por # e em UTF-8"); break; }
        left.remove_prefix(end + 1);
    }
    if (!utf8(s.image) || std::any_of(s.image.begin(), s.image.end(), control)) wrong("folha", "imagem", "é o caminho do arquivo da folha, em UTF-8 e sem letra de controle");
    const FrameGrid& g = s.grid;
    const bool gridded = g != FrameGrid{};
    if (gridded && (g.w < 1 || g.h < 1 || g.w > Most || g.h > Most)) wrong("folha", "grade.quadro", "é a largura e a altura de um quadro, em pontos inteiros da folha, como [16, 16]");
    if (gridded && (g.columns < 1 || g.columns > Most)) wrong("folha", "grade.colunas", "é quantos quadros a folha tem por linha: um ou mais");
    if (g.margin < 0 || g.margin > Most) wrong("folha", "grade.beira", "é a beira da folha, em pontos inteiros: zero ou mais");
    if (g.gap < 0 || g.gap > Most) wrong("folha", "grade.espaco", "é o espaço entre dois quadros vizinhos, em pontos inteiros: zero ou mais");
    std::set<std::string_view> seen;
    for (const FrameClip& c : s.clips) {
        if (c.name == "folha" || !is_id(c.name)) { wrong(c.name, "", c.name == "folha" ? "este nome é da própria folha: use outro" : std::string("o nome da animação ") + Named); continue; }
        if (!seen.insert(c.name).second) { wrong(c.name, "", "há duas animações com este nome: dê outro a uma delas"); continue; }
        if (c.frames.empty()) wrong(c.name, "quadros", "a animação precisa de ao menos um quadro");
        const auto first = [&](auto&& bad) { return std::find_if(c.frames.begin(), c.frames.end(), bad) != c.frames.end(); };  // um defeito de cada tipo por animação
        if (first([](const auto& f) { return !(f.seconds > 0) || !std::isfinite(f.seconds); })) wrong(c.name, "tempo", "o tempo de cada quadro é em segundos, e maior que zero");
        if (first([&](const auto& f) { return f.cell >= 0 && !gridded; })) wrong(c.name, "quadros", "a folha não diz a grade: ponha grade.quadro e grade.colunas em [folha], ou use pedacos");
        if (first([](const auto& f) { return f.cell > Most; })) wrong(c.name, "quadros", "o número do quadro na grade vai de zero a um milhão");
        if (first([](const auto& f) { const Region& r = f.region; return f.cell < 0 && !(r.x >= 0 && r.y >= 0 && r.w > 0 && r.h > 0 && std::isfinite(r.x + r.y + r.w + r.h)); }))
            wrong(c.name, "pedacos", "cada pedaço é x, y, largura e altura, em pontos da folha: nenhum negativo, e largura e altura maiores que zero");
        for (const auto& f : c.frames) if (!f.cue.empty() && !is_id(f.cue)) { wrong(c.name, "aviso." + f.cue, std::string("o nome do aviso ") + Named); break; }
    }
    return out;
}

// ---- gravar ----
std::string write_frames(const FrameSheet& s) {
    std::string t = s.heading + "[folha]\nformato = " + std::to_string(FramesFormat) + "\n";
    if (!s.image.empty()) t += "imagem = " + Value(s.image).write() + "\n";
    if (const FrameGrid& g = s.grid; g != FrameGrid{}) {
        t += "grade.quadro = " + list({double(g.w), double(g.h)}) + "\ngrade.colunas = " + std::to_string(g.columns) + "\n";
        if (g.margin) t += "grade.beira = " + std::to_string(g.margin) + "\n";
        if (g.gap) t += "grade.espaco = " + std::to_string(g.gap) + "\n";
    }
    for (const FrameClip& c : s.clips) {
        const bool cells = std::all_of(c.frames.begin(), c.frames.end(), [](const auto& f) { return f.cell >= 0; });  // um pedaço solto já leva todos para `pedacos`
        Value::Numbers which, times;
        std::map<std::string, Value::Numbers> cues;         // em ordem de letra
        for (size_t i = 0; i < c.frames.size(); i++) {
            const auto& f = c.frames[i];
            const Region r = s.region(f);
            if (cells) which.push_back(f.cell);
            else which.insert(which.end(), {wide(r.x), wide(r.y), wide(r.w), wide(r.h)});
            times.push_back(wide(f.seconds));
            if (!f.cue.empty()) cues[f.cue].push_back(double(i));
        }
        const bool even = !times.empty() && std::all_of(times.begin(), times.end(), [&](double v) { return v == times[0]; });
        t += "\n[" + c.name + "]\n" + (cells ? "quadros = " : "pedacos = ") + list(which) + "\ntempo = " + (even ? Value(times[0]).write() : list(times)) + "\nrepete = " + (c.loop ? "true" : "false") + "\n";
        for (const auto& [cue, where] : cues) t += "aviso." + cue + " = " + list(where) + "\n";
    }
    return t;
}
bool save_frames(const FrameSheet& s, const std::string& path, Flaws& out) {
    out = frame_flaws(s);
    if (!out.empty()) return false;
    const std::string t = write_frames(s);
    if (save_file(path, t.data(), t.size())) return true;
    out.push_back({"", "", "não consegui gravar " + path});
    return false;
}

// ---- ler ----
// Primeiro o texto vira trechos, um por [nome], cada um com os seus campos e a linha de cada um; depois cada trecho vira uma animação. Assim os
// campos podem vir em qualquer ordem, e todo defeito sai com a linha.
struct Entry { Value value; int line; };
struct Part { std::string name; int line = 0; std::map<std::string, Entry, std::less<>> fields; };

// Um número inteiro de `least` a `Most`, ou uma lista deles.
static bool whole(double v, double least, int& out) { if (v != std::floor(v) || v < least || v > Most) return false; out = int(v); return true; }
static bool whole(const Value& v, double least, int& out) { const double* n = v.as<double>(); return n && whole(*n, least, out); }
static bool wholes(const Value& v, double least, std::vector<int>& out) {
    const auto* list = v.as<Value::Numbers>();
    if (!list) return false;
    for (const double n : *list) if (!whole(n, least, out.emplace_back())) return false;
    return true;
}

std::optional<FrameSheet> read_frames(std::string_view text, Flaws& out) {
    out.clear();
    FrameSheet sheet;
    std::vector<Part> parts;
    std::string in;                                         // o trecho em que estamos
    bool started = false, open = false;                     // já houve um [nome]; e o de agora foi aceito
    int n = 0;
    const auto wrong = [&](std::string field, std::string what) { out.push_back({in, std::move(field), std::move(what), n}); };
    if (text.starts_with("\xEF\xBB\xBF")) { out.push_back({"", "", "o arquivo começa com uma marca invisível, a BOM: grave em UTF-8 sem ela", 1}); return std::nullopt; }
    Reader r{text};
    while (r.next()) {
        const std::string_view line = r.s;
        n = r.line, r.why.clear();
        r.space();
        if (r.s.empty()) { if (!started && !sheet.heading.empty()) sheet.heading += "\n"; continue; }
        if (!utf8(line)) { wrong("", "a linha não é UTF-8"); continue; }
        if (r.s[0] == '#') {
            if (started) wrong("", Topmost);
            else if (std::any_of(line.begin(), line.end(), control)) wrong("", "há no comentário uma letra de controle");
            else sheet.heading += std::string(r.s) + "\n";
            continue;
        }
        if (r.s.starts_with("<<<<<<<") || r.s.starts_with("=======") || r.s.starts_with(">>>>>>>")) { wrong("", "sobrou aqui uma briga do git: escolha um dos lados"); continue; }
        if (r.take('[')) {
            const size_t close = r.s.find(']');
            in = r.s.substr(0, close), r.s.remove_prefix(std::min(in.size() + 1, r.s.size())), r.space(), started = true, open = false;
            const auto was = std::find_if(parts.begin(), parts.end(), [&](const Part& p) { return p.name == in; });
            if (close == line.npos || !r.s.empty() || !is_id(in)) in.clear(), wrong("", std::string("a animação começa por uma linha só com [nome-dela], que ") + Named);
            else if (was != parts.end()) wrong("", "este nome já é da animação da linha " + std::to_string(was->line) + ": dê outro a uma das duas");
            else parts.push_back({in, n, {}}), open = true;
            continue;
        }
        const size_t stop = std::min(r.s.find_first_of(" \t="), r.s.size());
        const std::string field(r.s.substr(0, stop));
        r.s.remove_prefix(stop), r.space();
        if (!r.take('=')) { wrong("", "não entendi a linha: ela é [nome-da-animacao] ou campo = valor"); continue; }
        if (!started) { wrong(field, "antes dos campos vem a linha [folha]"); continue; }
        r.space();
        const auto value = r.value();                       // uma lista pode seguir pelas linhas de baixo; o defeito fica na linha em que o campo começa
        r.space();
        if (!value) { wrong(field, r.why == Lost ? Topmost : r.why); continue; }
        if (!r.s.empty()) { wrong(field, r.s[0] == '#' ? Topmost : r.s[0] == ',' ? "sobrou algo depois do valor: o número se escreve com ponto, como 0.1" : "sobrou algo depois do valor"); continue; }
        if (!open) continue;                                // o trecho já foi recusado
        if (const auto [was, fresh] = parts.back().fields.try_emplace(field, Entry{*value, n}); !fresh) wrong(field, "o campo já está na linha " + std::to_string(was->second.line));
    }
    const bool written = out.empty();                       // primeiro os defeitos de escrita, todos juntos; sem eles, os de conteúdo
    const auto top = std::find_if(parts.begin(), parts.end(), [](const Part& p) { return p.name == "folha"; });
    const auto find = [](const Part& p, std::string_view field) { const auto i = p.fields.find(field); return i == p.fields.end() ? nullptr : &i->second; };
    in = "folha", n = 0;
    int format = 0;
    if (top == parts.end()) in.clear(), wrong("", "falta a linha [folha], com formato = " + std::to_string(FramesFormat));
    else if (const Entry* f = find(*top, "formato"); n = f ? f->line : top->line, !f || !whole(f->value, 0, format) || format != FramesFormat) {
        if (format > FramesFormat) out.clear();             // o resto pode ser novidade, e não defeito
        wrong("formato", format > FramesFormat ? "foi gravada por um Ateliê mais novo do que este, que lê até o formato " + std::to_string(FramesFormat) : "falta formato = " + std::to_string(FramesFormat));
    } else if (written) {
        FrameGrid& g = sheet.grid;
        std::vector<int> size;
        for (const auto& [field, entry] : top->fields) {
            n = entry.line;
            const Value& v = entry.value;
            if (field == "formato") continue;
            if (field == "imagem") { if (const auto* t = v.as<std::string>(); t && !t->empty()) sheet.image = *t; else wrong(field, "é o arquivo da folha, como \"heroi.png\"; sem ele, tire a linha"); }
            else if (field == "grade.quadro") { if (wholes(v, 1, size) && size.size() == 2) g.w = size[0], g.h = size[1]; else wrong(field, "é a largura e a altura de um quadro, em pontos inteiros da folha, como [16, 16]"); }
            else if (field == "grade.colunas") { if (!whole(v, 1, g.columns)) wrong(field, "é quantos quadros a folha tem por linha: um número inteiro, de um para cima"); }
            else if (field == "grade.beira") { if (!whole(v, 0, g.margin)) wrong(field, "é a beira da folha, em pontos inteiros: zero ou mais"); }
            else if (field == "grade.espaco") { if (!whole(v, 0, g.gap)) wrong(field, "é o espaço entre dois quadros vizinhos, em pontos inteiros: zero ou mais"); }
            else wrong(field, "a folha tem formato, imagem, grade.quadro, grade.colunas, grade.beira e grade.espaco");
        }
        n = top->line;
        const bool sized = find(*top, "grade.quadro"), counted = find(*top, "grade.colunas");
        if (sized != counted) wrong(sized ? "grade.colunas" : "grade.quadro", sized ? "falta grade.colunas: quantos quadros a folha tem por linha" : "falta grade.quadro: a largura e a altura de um quadro, como [16, 16]");
        else if (!sized && g != FrameGrid{}) wrong("grade.quadro", "falta grade.quadro: a largura e a altura de um quadro, como [16, 16]");
        for (const Part& p : parts) {
            if (&p == &*top) continue;
            in = p.name, n = p.line;
            FrameClip& c = sheet.clips.emplace_back();
            c.name = p.name;
            const Entry *cells = find(p, "quadros"), *pieces = find(p, "pedacos"), *time = find(p, "tempo");
            std::vector<int> numbers;
            bool framed = false;                            // sem os quadros, não há como conferir o tempo e os avisos
            if (!cells == !pieces) wrong("quadros", "a animação diz os quadros de um jeito só: quadros = [números na grade] ou pedacos = [x, y, largura, altura, ...]");
            else if (cells) {
                n = cells->line;
                if ((framed = wholes(cells->value, 0, numbers))) for (const int number : numbers) c.frames.push_back({.cell = number});
                else wrong("quadros", "é a lista dos números dos quadros na grade, contados do zero, como [0, 1, 2]");
            } else {
                n = pieces->line;
                const auto* list = pieces->value.as<Value::Numbers>();
                if ((framed = list && list->size() % 4 == 0)) for (size_t i = 0; i < list->size(); i += 4) c.frames.push_back({.region = {float((*list)[i]), float((*list)[i + 1]), float((*list)[i + 2]), float((*list)[i + 3])}});
                else wrong("pedacos", "é uma lista com x, y, largura e altura de cada quadro, em pontos da folha: quatro números por quadro");
            }
            const size_t count = c.frames.size();
            n = time ? time->line : p.line;
            if (const auto* each = time ? time->value.as<Value::Numbers>() : nullptr; each && framed && each->size() == count) for (size_t i = 0; i < count; i++) c.frames[i].seconds = float((*each)[i]);
            else if (each && framed) wrong("tempo", "tem " + std::to_string(each->size()) + " tempos para " + std::to_string(count) + " quadros: ponha um por quadro, ou um número só para todos");
            else if (const double* one = time ? time->value.as<double>() : nullptr) for (auto& f : c.frames) f.seconds = float(*one);
            else if (!each) wrong("tempo", time ? "é em segundos: um número para todos os quadros, ou uma lista com um por quadro" : "falta tempo: os segundos de cada quadro, como tempo = 0.1");
            for (const auto& [field, entry] : p.fields) {
                n = entry.line;
                if (field == "quadros" || field == "pedacos" || field == "tempo") continue;
                if (field == "repete") { if (const bool* b = entry.value.as<bool>()) c.loop = *b; else wrong(field, "é true ou false"); continue; }
                if (!field.starts_with("aviso.")) { wrong(field, "a animação tem quadros ou pedacos, tempo, repete e aviso.nome"); continue; }
                const std::string cue = field.substr(6);
                std::vector<int> where;
                if (!is_id(cue)) wrong(field, std::string("o nome do aviso ") + Named);
                else if (!wholes(entry.value, 0, where) || where.empty()) wrong(field, "é a lista dos quadros que avisam, pelo lugar de cada um na animação, contado do zero, como [0, 2]; sem nenhum, tire a linha");
                else if (framed) for (const int i : where) {
                    if (size_t(i) >= count) wrong(field, "a animação tem " + std::to_string(count) + " quadros, contados do zero: não há o " + std::to_string(i));
                    else if (!c.frames[size_t(i)].cue.empty()) wrong(field, "o quadro " + std::to_string(i) + " já avisa " + c.frames[size_t(i)].cue + ": é um aviso por quadro");
                    else c.frames[size_t(i)].cue = cue;
                }
            }
        }
        if (out.empty()) for (Flaw& f : out = frame_flaws(sheet)) {  // o que sobra é o que vale também para a folha feita por código
            const auto p = std::find_if(parts.begin(), parts.end(), [&](const Part& x) { return x.name == f.piece; });
            const Entry* e = p == parts.end() ? nullptr : find(*p, f.field);
            f.line = e ? e->line : p == parts.end() ? 0 : p->line;
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const Flaw& a, const Flaw& b) { return a.line < b.line; });
    if (out.empty()) return sheet;
    if (out.size() > MostFlaws) { const size_t more = out.size() - MostFlaws; out.resize(MostFlaws), out.push_back({"", "", "e mais " + std::to_string(more)}); }
    return std::nullopt;
}
std::optional<FrameSheet> load_frames(const std::string& path, Flaws& out) {
    const std::vector<uint8_t> bytes = load_file(path);
    if (!bytes.empty()) return read_frames({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, out);
    out = {{"", "", "não consegui ler " + path + ", ou está vazio"}};
    return std::nullopt;
}
}  // namespace atelie
