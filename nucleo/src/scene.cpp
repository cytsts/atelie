// SPDX-License-Identifier: MIT
#include "atelie/scene.h"

#include <array>
#include <charconv>
#include <random>

#include "atelie/image.h"

namespace atelie {
constexpr int Format = 1;
constexpr size_t MostFlaws = 20;
static std::string number(double v) {
    char b[64];
    const bool plain = v == 0 || (std::fabs(v) >= 1e-4 && std::fabs(v) < 1e15);
    return {b, std::to_chars(b, b + sizeof b, v, plain ? std::chars_format::fixed : std::chars_format::scientific).ptr};  // o menor texto que volta ao mesmo número
}
static double widen(float v) {
    char b[32];
    double d = 0;
    std::from_chars(b, std::to_chars(b, b + sizeof b, v).ptr, d);
    return std::isfinite(v) ? d : double(v);
}

Value::Value(float v) : held(plain(widen(v))) {}
Value::Value(Vec2 v) : Value(Numbers{widen(v.x), widen(v.y)}) {}
Value::Value(Vec3 v) : Value(Numbers{widen(v.x), widen(v.y), widen(v.z)}) {}
Value::Value(Numbers v) : held(std::move(v)) { for (double& n : std::get<Numbers>(held)) n = plain(n); }
Value::Value(Texts v) { if (v.empty()) held = Numbers{}; else held = std::move(v); }  // no arquivo, as duas listas vazias são iguais

double Piece::number(std::string_view f, double otherwise) const { const Value* v = find(f); const auto* n = v ? v->as<double>() : nullptr; return n ? *n : otherwise; }
std::string Piece::text(std::string_view f, std::string_view otherwise) const { const Value* v = find(f); const auto* t = v ? v->as<std::string>() : nullptr; return t ? *t : std::string(otherwise); }
bool Piece::yes(std::string_view f, bool otherwise) const { const Value* v = find(f); const auto* b = v ? v->as<bool>() : nullptr; return b ? *b : otherwise; }

std::string Flaw::say() const {
    std::string s = line ? "linha " + std::to_string(line) : "";
    for (const std::string& part : {piece, field}) if (!part.empty()) s += (s.empty() ? "" : ", ") + part;
    return s.empty() ? what : s + ": " + what;
}

// ---- nomes e letras ----
static bool lower(char c) { return c >= 'a' && c <= 'z'; }
static bool digit(char c) { return c >= '0' && c <= '9'; }
static bool control(char c) { return (uint8_t(c) < 0x20 && c != '\t') || c == 0x7F; }
static bool good_id(std::string_view s) {
    return !s.empty() && s.size() <= 80 && lower(s[0]) && std::all_of(s.begin(), s.end(), [](char c) { return lower(c) || digit(c) || c == '-' || c == '_'; });
}
static bool good_path(std::string_view s) {                 // peca/de-dentro/mais-de-dentro
    for (;;) {
        const size_t cut = s.find('/');
        if (!good_id(s.substr(0, cut)) || s.substr(0, cut) == "cena") return false;
        if (cut == s.npos) return true;
        s.remove_prefix(cut + 1);
    }
}
static bool good_file(std::string_view s) {                 // um jeito só de escrever cada caminho, e nenhum que saia da pasta do projeto
    if (!s.ends_with(".cena.toml") || s.find('\\') != s.npos || std::any_of(s.begin(), s.end(), control)) return false;
    for (;;) {
        const size_t cut = s.find('/');
        const std::string_view part = s.substr(0, cut);
        if (part.empty() || part == "." || part == "..") return false;
        if (cut == s.npos) return part != ".cena.toml";
        s.remove_prefix(cut + 1);
    }
}
static bool good_field(std::string_view s) {                // parte.campo
    const size_t dot = s.find('.');
    const auto word = [](std::string_view w) { return !w.empty() && lower(w[0]) && std::all_of(w.begin(), w.end(), [](char c) { return lower(c) || digit(c) || c == '_'; }); };
    return s.size() <= 80 && dot != s.npos && word(s.substr(0, dot)) && word(s.substr(dot + 1));
}
// Uma letra de UTF-8 a partir de `i`, que anda; nada se os bytes não forem UTF-8.
static std::optional<char32_t> letter(std::string_view s, size_t& i) {
    const auto c = uint8_t(s[i]);
    const int more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : -1;
    if (more < 0 || i + size_t(more) >= s.size()) return std::nullopt;
    char32_t u = more == 0 ? c : c & (0x3F >> more);
    for (int k = 1; k <= more; k++) {
        const auto next = uint8_t(s[i + size_t(k)]);
        if ((next & 0xC0) != 0x80) return std::nullopt;
        u = u << 6 | (next & 0x3F);
    }
    if ((more == 2 && u < 0x800) || (more == 3 && u < 0x10000) || u > 0x10FFFF || (u >= 0xD800 && u < 0xE000)) return std::nullopt;
    i += size_t(more) + 1;
    return u;
}
static bool utf8(std::string_view s) { for (size_t i = 0; i < s.size();) if (!letter(s, i)) return false; return true; }
static void put(std::string& s, char32_t u) {
    if (u < 0x80) s += char(u);
    else if (u < 0x800) s += char(0xC0 | u >> 6), s += char(0x80 | (u & 0x3F));
    else if (u < 0x10000) s += char(0xE0 | u >> 12), s += char(0x80 | (u >> 6 & 0x3F)), s += char(0x80 | (u & 0x3F));
    else s += char(0xF0 | u >> 18), s += char(0x80 | (u >> 12 & 0x3F)), s += char(0x80 | (u >> 6 & 0x3F)), s += char(0x80 | (u & 0x3F));
}

std::string Scene::new_id(std::string_view name) const {
    static constexpr std::string_view Bare = "aaaaaaaceeeeiiiidnooooo-ouuuuypsaaaaaaaceeeeiiiidnooooo-ouuuuypy";  // de À a ÿ, sem acento
    static constexpr std::string_view Tail = "23456789abcdefghjkmnpqrstvwxyz";  // sem as que se confundem
    std::string base;
    for (size_t i = 0; i < name.size() && base.size() < 40;) {
        const auto u = letter(name, i);
        if (!u) { i++; continue; }
        const char c = *u >= 'A' && *u <= 'Z' ? char(*u + 32) : *u < 0x80 ? char(*u) : *u >= 0xC0 && *u <= 0xFF ? Bare[*u - 0xC0] : '-';
        if (lower(c) || (digit(c) && !base.empty())) base += c;
        else if (!base.empty() && base.back() != '-') base += '-';
    }
    if (base.empty()) base = "peca";
    if (base.back() != '-') base += '-';
    thread_local std::mt19937 dice{std::random_device{}()};
    for (;;) {
        std::string id = base;
        for (int i = 0; i < 5; i++) id += Tail[std::uniform_int_distribution<size_t>(0, Tail.size() - 1)(dice)];
        if (!pieces.contains(id)) return id;
    }
}

std::vector<std::string> Scene::children(std::string_view id) const {
    std::vector<std::string> found;
    for (const auto& [other, p] : pieces) if (p.parent == id && (!id.empty() || other.find('/') == other.npos)) found.push_back(other);
    return found;
}
std::map<std::string, Piece, std::less<>> Scene::remove(const std::string& id) {
    std::map<std::string, std::vector<std::string>> inside;  // de uma vez só: perguntar a cada peça seria lento numa cena grande
    for (const auto& [other, p] : pieces) if (!p.parent.empty()) inside[p.parent].push_back(other);
    std::map<std::string, Piece, std::less<>> out;
    std::vector<std::string> next{id};
    while (!next.empty()) {
        auto node = pieces.extract(next.back());
        next.pop_back();
        if (!node) continue;
        for (std::string& child : inside[node.key()]) next.push_back(std::move(child));
        for (auto i = pieces.lower_bound(node.key() + "/"); i != pieces.end() && i->first.starts_with(node.key() + "/"); i = pieces.erase(i)) out.insert(*i);
        out.insert(std::move(node));
    }
    return out;
}

// ---- o lugar ----
// Quantos números cada campo do lugar tem, em 2D e em 3D. A escala pode ser um só, para todos os lados.
struct Shape { std::string_view field; size_t flat, deep; bool one; };
constexpr std::array Shapes{Shape{"lugar.em", 2, 3, false}, Shape{"lugar.giro", 1, 3, false}, Shape{"lugar.escala", 2, 3, true}};

static std::array<float, 3> three(const Piece& p, std::string_view field, float otherwise) {
    std::array<float, 3> r{otherwise, otherwise, otherwise};
    const Value* v = p.find(field);
    if (const auto* n = v ? v->as<double>() : nullptr) r.fill(float(*n));
    if (const auto* list = v ? v->as<Value::Numbers>() : nullptr) for (size_t i = 0; i < std::min<size_t>(3, list->size()); i++) r[i] = float((*list)[i]);
    return r;
}
// Um giro de 90 em 90 graus: o seno e o cosseno são -1, 0 ou 1, sem conta que arredonde.
static bool quarter(float degrees, float& c, float& s) {
    const float turns = degrees / 90;
    if (turns != std::floor(turns) || std::fabs(turns) > 1e6f) return false;
    static constexpr float C[] = {1, 0, -1, 0}, S[] = {0, 1, 0, -1};
    const int k = (int(std::fmod(turns, 4.f)) + 4) % 4;
    c = C[k], s = S[k];
    return true;
}
Affine own_place(const Piece& p, bool flat) {
    constexpr float Degree = 3.14159265358979f / 180;
    const auto at = three(p, "lugar.em", 0), turn = three(p, "lugar.giro", 0), scale = three(p, "lugar.escala", 1);
    const float rx = flat ? 0 : turn[0], ry = flat ? 0 : turn[1], rz = turn[flat ? 0 : 2];
    float cx, sx, cy, sy, cz, sz;
    if (quarter(rx, cx, sx) && quarter(ry, cy, sy) && quarter(rz, cz, sz)) {  // os eixos só trocam de lugar e de sinal: é o que deixa duas paredes encostadas sem fresta
        const auto spin = [&](Vec3 v) {                     // x, depois y, depois z; somar zero tira o zero negativo
            v = {v.x, v.y * cx - v.z * sx, v.y * sx + v.z * cx};
            v = {v.x * cy + v.z * sy, v.y, v.z * cy - v.x * sy};
            return Vec3{v.x * cz - v.y * sz, v.x * sz + v.y * cz, v.z} + Vec3{};
        };
        return {spin({scale[0], 0, 0}), spin({0, scale[1], 0}), spin({0, 0, scale[2]}), {at[0], at[1], at[2]}};
    }
    const Quat z = axis_angle({0, 0, 1}, rz * Degree);
    const Quat q = flat ? z : z * axis_angle({0, 1, 0}, ry * Degree) * axis_angle({1, 0, 0}, rx * Degree);  // x, depois y, depois z: o "XYZ" do Blender
    return {q.rotate({scale[0], 0, 0}), q.rotate({0, scale[1], 0}), q.rotate({0, 0, scale[2]}), {at[0], at[1], at[2]}};
}
Affine Scene::place(std::string_view id) const {
    Affine a;
    size_t left = pieces.size();                            // numa cena com defeito, os pais podem dar a volta
    for (auto i = pieces.find(id); i != pieces.end() && left--; i = pieces.find(i->second.parent)) a = own_place(i->second, flat) * a;
    return a;
}

// ---- conferir ----
static std::string count(size_t n) { return n == 1 ? "um número" : std::to_string(n) + " números"; }
static void check_piece(const Scene& s, const std::string& id, const Piece& p, Flaws& out) {
    const auto wrong = [&](std::string_view field, std::string what) { out.push_back({id, std::string(field), std::move(what)}); };
    for (const auto& [field, text] : {std::pair{"nome", &p.name}, {"nota", &p.note}}) if (!utf8(*text)) wrong(field, "o texto não é UTF-8");
    for (const auto& [field, value] : p.fields) {
        if (!good_field(field)) { wrong(field, "o campo se escreve parte.campo, com minúsculas sem acento, números e _, como lugar.em"); continue; }
        if (const auto* n = value.as<double>(); n && !std::isfinite(*n)) wrong(field, "não é um número que se possa gravar");
        const auto* list = value.as<Value::Numbers>();
        if (list && !std::all_of(list->begin(), list->end(), [](double n) { return std::isfinite(n); })) wrong(field, "há na lista um número que não se pode gravar");
        if (const auto* t = value.as<std::string>(); t && !utf8(*t)) wrong(field, "o texto não é UTF-8");
        if (const auto* t = value.as<Value::Texts>(); t && !std::all_of(t->begin(), t->end(), utf8)) wrong(field, "há na lista um texto que não é UTF-8");
        if (field.starts_with("cena.")) {
            const auto* file = value.as<std::string>();
            if (field != "cena.arquivo") wrong(field, "de uma peça pronta só se diz cena.arquivo");
            else if (id == "cena") wrong(field, "é uma peça que recebe outra cena, e não a cena inteira");
            else if (id.find('/') != id.npos) wrong(field, "troque na original");
            else if (!file || !good_file(*file)) wrong(field, "é o caminho a partir da pasta do projeto, como \"pecas/porta.cena.toml\", sem .. nem barra no começo");
        }
        if (!field.starts_with("lugar.")) continue;
        const auto shape = std::find_if(Shapes.begin(), Shapes.end(), [&](const Shape& x) { return x.field == field; });
        if (shape == Shapes.end()) { wrong(field, "o lugar só tem em, giro e escala"); continue; }
        const size_t want = s.flat ? shape->flat : shape->deep, has = value.as<double>() ? 1 : list ? list->size() : 0;
        const bool alone = value.as<double>() != nullptr;
        if (alone ? want != 1 && !shape->one : has != want || want == 1)
            wrong(field, std::string("numa cena ") + (s.flat ? "2D" : "3D") + " pede " + (shape->one ? "um número, ou uma lista de " + std::to_string(want) : want == 1 ? "um número" : "uma lista de " + count(want)));
    }
}
static void check_one(const Scene& s, const std::string& id, const Piece& p, Flaws& out) {
    if (const size_t cut = id.find('/'); cut != id.npos) {
        const std::string owner = id.substr(0, cut);
        const auto own = s.pieces.find(owner);
        if (!good_path(id)) out.push_back({id, "", "a peça de dentro se escreve \"peca/de-dentro\", com os números das duas"});
        else if (own == s.pieces.end() || !own->second.original()) out.push_back({id, "", own == s.pieces.end() ? "não há peça " + owner : owner + " não é uma peça pronta: falta nela cena.arquivo"});
        if (!p.parent.empty()) out.push_back({id, "pai", "a peça de dentro fica onde a original a pôs"});
        return check_piece(s, id, p, out);
    }
    if (id == "cena" || !good_id(id)) out.push_back({id, "", id == "cena" ? "este número é da própria cena: use outro" : "o número da peça tem só minúsculas sem acento, algarismos, - e _, e começa por letra"});
    check_piece(s, id, p, out);
    if (p.parent.find('/') != p.parent.npos) out.push_back({id, "pai", "é de dentro de uma peça pronta: prenda à peça inteira, ou mude a original"});
    else if (!p.parent.empty() && !s.pieces.contains(p.parent)) out.push_back({id, "pai", "não há peça " + p.parent});
}
static void check_self(const Scene& s, Flaws& out) {
    if (!s.self.parent.empty()) out.push_back({"cena", "pai", "a cena não tem pai"});
    check_piece(s, "cena", s.self, out);
}
Flaws Scene::flaws(const std::vector<std::string>& changed) const {
    Flaws out;
    for (const std::string& id : changed) {
        if (id == "cena") { check_self(*this, out); continue; }
        const auto i = pieces.find(id);
        if (i == pieces.end()) continue;                    // saiu por remove(), que leva junto o que está nela
        check_one(*this, id, i->second, out);
        if (const auto inner = pieces.lower_bound(id + "/"); id.find('/') == id.npos && !i->second.original() && inner != pieces.end() && inner->first.starts_with(id + "/")) out.push_back({id, "", "deixou de ser peça pronta, e ainda há o que mudou em " + inner->first});
        size_t steps = 0;
        for (auto up = i; up != pieces.end() && steps <= pieces.size(); up = pieces.find(up->second.parent)) steps++;
        if (steps > pieces.size()) out.push_back({id, "pai", i->second.parent == id ? "ela é pai dela mesma" : "ela está dentro dela mesma, por " + i->second.parent});
    }
    return out;
}
Flaws Scene::flaws() const {
    Flaws out;
    for (std::string_view left = heading; !left.empty();) {
        const size_t end = left.find('\n');
        const std::string_view line = left.substr(0, end);
        if (end == left.npos || (!line.empty() && line[0] != '#') || !utf8(line) || std::any_of(line.begin(), line.end(), control)) { out.push_back({"", "", "no topo só vão linhas de comentário, começadas por # e em UTF-8"}); break; }
        left.remove_prefix(end + 1);
    }
    check_self(*this, out);
    for (const auto& [id, p] : pieces) check_one(*this, id, p, out);
    std::map<std::string_view, bool> known;                 // falso enquanto se sobe por ela; verdadeiro quando já se sabe onde acaba
    for (const auto& start : pieces) {
        std::vector<std::string_view> path;
        auto at = pieces.find(start.first);
        for (; at != pieces.end() && !known.contains(at->first); at = pieces.find(at->second.parent)) known[at->first] = false, path.push_back(at->first);
        if (at != pieces.end() && !known[at->first]) out.push_back({at->first, "pai", at->first == at->second.parent ? "ela é pai dela mesma" : "ela está dentro dela mesma, por " + at->second.parent});
        for (const std::string_view one : path) known[one] = true;
    }
    return out;
}

// ---- gravar ----
static std::string quoted(std::string_view t) {
    std::string s = "\"";
    for (const char c : t) {
        if (c == '"' || c == '\\') s += '\\', s += c;
        else if (c == '\n') s += "\\n";
        else if (c == '\t') s += "\\t";
        else if (uint8_t(c) < 0x20 || c == 0x7F) { char b[8]; snprintf(b, sizeof b, "\\u%04X", unsigned(uint8_t(c))); s += b; }
        else s += c;
    }
    return s + '"';
}
std::string Value::write() const {
    if (const auto* b = as<bool>()) return *b ? "true" : "false";
    if (const auto* n = as<double>()) return number(*n);
    if (const auto* t = as<std::string>()) return quoted(*t);
    std::string s;
    if (const auto* list = as<Numbers>()) for (const double n : *list) s += (s.empty() ? "" : ", ") + number(n);
    if (const auto* list = as<Texts>()) for (const std::string& t : *list) s += (s.empty() ? "" : ", ") + quoted(t);
    return "[" + s + "]";
}
static void write_piece(std::string& s, const Piece& p) {
    if (!p.name.empty()) s += "nome = " + quoted(p.name) + "\n";
    if (!p.parent.empty()) s += "pai = " + quoted(p.parent) + "\n";
    if (!p.note.empty()) s += "nota = " + quoted(p.note) + "\n";
    for (const auto& [field, value] : p.fields) s += field + " = " + value.write() + "\n";
}
std::string Scene::write() const {
    std::string s = heading + "[cena]\nformato = " + std::to_string(Format) + "\ntipo = " + (flat ? "\"2d\"" : "\"3d\"") + "\n";
    write_piece(s, self);
    for (const auto& [id, p] : pieces) s += "\n[" + (id.find('/') == id.npos ? id : quoted(id)) + "]\n", write_piece(s, p);
    return s;
}
bool Scene::save(const std::string& path, Flaws& out) const {
    out = flaws();
    if (!out.empty()) return false;
    const std::string s = write();
    if (save_file(path, s.data(), s.size())) return true;
    out.push_back({"", "", "não consegui gravar " + path});
    return false;
}

// ---- ler ----
constexpr const char* Lost = "comentário aqui se perderia ao gravar: ponha o texto no campo nota";
// Um pedaço do TOML, o bastante para a cena: uma peça por [tabela], um campo por linha. Quem lê TOML lê a cena; o contrário nem sempre.
struct Reader {
    std::string_view rest;                                  // as linhas que ainda não vieram
    int line = 0;
    std::string_view s;                                     // o que falta desta
    std::string why;
    bool next() {
        if (rest.empty()) return false;
        const size_t end = std::min(rest.find('\n'), rest.size());
        s = rest.substr(0, end), rest.remove_prefix(std::min(end + 1, rest.size())), line++;
        if (s.ends_with('\r')) s.remove_suffix(1);
        return true;
    }
    void gap() { for (space(); s.empty() && next();) space(); }  // dentro de uma lista, a linha pode acabar
    void space() { while (!s.empty() && (s[0] == ' ' || s[0] == '\t')) s.remove_prefix(1); }
    bool take(char c) { if (s.empty() || s[0] != c) return false; s.remove_prefix(1); return true; }
    bool fail(std::string what) { if (why.empty()) why = std::move(what); return false; }

    bool text(std::string& out) {
        if (!take('"')) return fail("o texto vai entre aspas duplas");
        if (s.starts_with("\"\"")) return fail("o texto fica numa linha só; a quebra se escreve \\n");
        for (;;) {
            if (s.empty()) return fail("faltou fechar as aspas");
            const char c = s[0];
            s.remove_prefix(1);
            if (c == '"') return true;
            if (control(c)) return fail("há no texto uma letra de controle: escreva \\uXXXX");
            if (c != '\\') { out += c; continue; }
            const char e = s.empty() ? '\0' : s[0];
            if (!s.empty()) s.remove_prefix(1);
            static constexpr std::string_view Short = "\"\\ntrbf", Means = "\"\\\n\t\r\b\f";
            if (const size_t k = Short.find(e); e && k != Short.npos) { out += Means[k]; continue; }
            const size_t digits = e == 'u' ? 4 : e == 'U' ? 8 : 0;
            uint32_t u = 0;
            if (!digits || s.size() < digits || std::from_chars(s.data(), s.data() + digits, u, 16).ptr != s.data() + digits || u > 0x10FFFF || (u >= 0xD800 && u < 0xE000)) return fail("depois de \\ vem \" \\ n t r b f, uXXXX ou UXXXXXXXX");
            put(out, u), s.remove_prefix(digits);
        }
    }
    bool amount(double& out) {
        size_t n = 0;
        const auto digits = [&] { const size_t from = n; while (n < s.size() && digit(s[n])) n++; return n - from; };
        if (n < s.size() && (s[n] == '-' || s[n] == '+')) n++;
        const size_t first = n, whole = digits();
        bool ok = whole && (whole == 1 || s[first] != '0');
        if (n < s.size() && s[n] == '.') n++, ok = digits() && ok;
        if (n < s.size() && (s[n] == 'e' || s[n] == 'E')) { n++; if (n < s.size() && (s[n] == '-' || s[n] == '+')) n++; ok = digits() && ok; }
        if (n < s.size() && s[n] != ',' && s[n] != ']' && s[n] != ' ' && s[n] != '\t' && s[n] != '#') ok = false;
        const size_t skip = !s.empty() && s[0] == '+';
        if (!ok || std::from_chars(s.data() + skip, s.data() + n, out).ec != std::errc()) return fail("não entendi o valor: é true, false, um número como -1.5, um \"texto\" ou uma [lista]");
        s.remove_prefix(n);
        return true;
    }
    std::optional<Value> value() {
        for (const auto& [word, v] : {std::pair<std::string_view, bool>{"true", true}, {"false", false}})
            if (s.starts_with(word) && (s.size() == word.size() || !(lower(s[word.size()]) || digit(s[word.size()])))) { s.remove_prefix(word.size()); return Value(v); }
        std::string t;
        double n = 0;
        if (s.starts_with('"')) return text(t) ? std::optional(Value(t)) : std::nullopt;
        if (!take('[')) return amount(n) ? std::optional(Value(n)) : std::nullopt;
        Value::Numbers numbers;
        Value::Texts texts;
        for (gap(); !take(']'); gap()) {
            if (s.empty()) { fail("falta o ] da lista"); return std::nullopt; }
            if (s[0] == '#') { fail(Lost); return std::nullopt; }
            if (s[0] == '"') { if (!text(texts.emplace_back())) return std::nullopt; }
            else if (!amount(numbers.emplace_back())) { why = "a lista é só de números ou só de textos, e acaba com ]"; return std::nullopt; }
            gap();
            if (!take(',') && !s.starts_with(']')) { fail(s.empty() ? "falta o ] da lista" : s[0] == '#' ? Lost : "falta uma vírgula na lista"); return std::nullopt; }
        }
        if (!numbers.empty() && !texts.empty()) { fail("a lista é só de números ou só de textos, e acaba com ]"); return std::nullopt; }
        return texts.empty() ? Value(std::move(numbers)) : Value(std::move(texts));
    }
};

std::optional<Value> Value::read(std::string_view& text, std::string& why) {
    Reader r{{}, 0, text, {}};
    auto v = r.value();
    text = r.s, why = r.why;
    return v;
}

std::optional<Scene> Scene::read(std::string_view text, Flaws& out) {
    out.clear();
    Scene scene;
    std::map<std::string, int, std::less<>> lines;          // onde cada peça e cada campo dela foi escrito
    std::string id;                                         // a peça em que estamos
    Piece* piece = nullptr;
    int n = 0;                                              // a linha em que começa o que se está lendo
    std::string kind;
    double format = 0;
    const auto wrong = [&](std::string field, std::string what) { out.push_back({id, std::move(field), std::move(what), n}); };
    Reader r{text};
    if (text.starts_with("\xEF\xBB\xBF")) { out.push_back({"", "", "o arquivo começa com uma marca invisível, a BOM: grave em UTF-8 sem ela", 1}); return std::nullopt; }
    while (r.next()) {
        const std::string_view whole = r.s;
        n = r.line, r.why.clear();
        r.space();
        if (r.s.empty()) { if (lines.empty() && !scene.heading.empty()) scene.heading += "\n"; continue; }
        if (!utf8(whole)) { wrong("", "a linha não é UTF-8"); continue; }
        if (r.s[0] == '#') {
            if (!lines.empty()) wrong("", Lost);
            else if (std::any_of(whole.begin(), whole.end(), control)) wrong("", "há no comentário uma letra de controle");
            else scene.heading += std::string(r.s) + "\n";
            continue;
        }
        if (r.s.starts_with("<<<<<<<") || r.s.starts_with("=======") || r.s.starts_with(">>>>>>>")) { wrong("", "sobrou aqui uma briga do git: escolha um dos lados"); continue; }
        if (r.take('[')) {
            std::string name;
            const bool quotes = r.s.starts_with('"');
            if (quotes) r.text(name);
            else name = r.s.substr(0, r.s.find(']')), r.s.remove_prefix(name.size());
            const bool closed = r.take(']');
            r.space(), piece = nullptr;
            if (!closed || !r.s.empty() || !(quotes ? good_path(name) : good_id(name))) {
                id.clear(), lines.emplace("?", n);
                wrong("", closed && good_path(name) && name.find('/') != name.npos && !quotes ? "a peça de dentro vai entre aspas: [\"" + name + "\"]" : "a peça começa por uma linha só com [numero-dela]: minúsculas sem acento, algarismos, - e _");
                continue;
            }
            id = name;
            const auto [was, fresh] = lines.emplace(name, n);
            if (!fresh) { wrong("", "este número já é da peça da linha " + std::to_string(was->second) + ": dê outro a uma das duas"); continue; }
            piece = name == "cena" ? &scene.self : &scene.pieces[name];
            continue;
        }
        const size_t stop = std::min(r.s.find_first_of(" \t="), r.s.size());
        const std::string field(r.s.substr(0, stop));
        r.s.remove_prefix(stop), r.space();
        if (!r.take('=')) { wrong("", "não entendi a linha: ela é [numero-da-peca] ou campo = valor"); continue; }
        if (lines.empty()) { wrong(field, "antes dos campos vem a linha [cena]"); continue; }
        r.space();
        const auto value = r.value();
        r.space();
        if (!value) { wrong(field, r.why); continue; }
        if (!r.s.empty()) { wrong(field, r.s[0] == '#' ? Lost : "sobrou algo depois do valor"); continue; }
        if (!piece) continue;                               // a peça já foi recusada
        const auto [was, fresh] = lines.emplace(id + " " + field, n);
        if (!fresh) { wrong(field, "o campo já está na linha " + std::to_string(was->second)); continue; }
        const auto* word = value->as<std::string>();
        const bool of_scene = piece == &scene.self;
        std::string* own = field == "nome" ? &piece->name : field == "nota" ? &piece->note : field == "pai" && !of_scene ? &piece->parent : field == "tipo" && of_scene ? &kind : nullptr;
        if (own && !word) wrong(field, "é um \"texto\"");
        else if (own && word->empty()) wrong(field, "está vazio: tire a linha");
        else if (own) *own = *word;
        else if (field == "formato" && of_scene) { if (const auto* f = value->as<double>()) format = *f; }
        else if (!good_field(field)) wrong(field, of_scene ? "a cena tem formato, tipo, nome e nota; o resto se escreve parte.campo" : "a peça tem nome, pai e nota; o resto se escreve parte.campo, como lugar.em");
        else piece->fields.insert_or_assign(field, *value);
    }
    n = 0, id = "cena";
    const auto line_of = [&](const std::string& key) { const auto i = lines.find(key); return i == lines.end() ? 0 : i->second; };
    const auto or_top = [&](const std::string& key) { return lines.contains(key) ? line_of(key) : line_of("cena"); };  // o que falta se põe embaixo de [cena]
    if (!lines.contains("cena")) id.clear(), wrong("", "falta a linha [cena], com formato = 1 e tipo = \"2d\" ou \"3d\"");
    else if (n = or_top("cena formato"); format != Format) {
        if (format > Format) out.clear();                   // o resto pode ser novidade, e não defeito
        wrong("formato", format > Format ? "foi gravada por um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Format) : "falta formato = " + std::to_string(Format));
    } else if (n = or_top("cena tipo"); kind != "2d" && kind != "3d") wrong("tipo", "é \"2d\" ou \"3d\"");
    scene.flat = kind == "2d";
    if (out.empty()) for (Flaw& f : out = scene.flaws()) f.line = line_of(f.field.empty() ? f.piece : f.piece + " " + f.field);
    std::stable_sort(out.begin(), out.end(), [](const Flaw& a, const Flaw& b) { return a.line < b.line; });
    if (out.empty()) return scene;
    if (out.size() > MostFlaws) { const size_t more = out.size() - MostFlaws; out.resize(MostFlaws), out.push_back({"", "", "e mais " + std::to_string(more)}); }
    return std::nullopt;
}
std::optional<Scene> Scene::load(const std::string& path, Flaws& out) {
    const std::vector<uint8_t> bytes = load_file(path);
    if (!bytes.empty()) return read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, out);
    out = {{"", "", "não consegui ler " + path + ", ou está vazio"}};
    return std::nullopt;
}
}  // namespace atelie
