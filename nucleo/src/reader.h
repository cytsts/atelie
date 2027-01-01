// SPDX-License-Identifier: MIT
// O pedaço do TOML que os arquivos do Ateliê usam: uma [tabela] por coisa, um campo por linha. Quem lê TOML lê os nossos; o contrário nem sempre.
// Só para o núcleo: a cena e o contrato de ferramenta leem com ele, cada um com as suas regras; o mapa de azulejos usa as contas de letra, de número fixo e de caminho.
#pragma once
#include <algorithm>
#include <charconv>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "atelie/scene.h"

namespace atelie::toml {
inline bool lower(char c) { return c >= 'a' && c <= 'z'; }
inline bool digit(char c) { return c >= '0' && c <= '9'; }
inline bool control(char c) { return (uint8_t(c) < 0x20 && c != '\t') || c == 0x7F; }
// O número fixo de uma peça, de um terreno ou de uma camada: minúsculas sem acento, algarismos, - e _, começado por letra.
inline bool good_id(std::string_view s) {
    return !s.empty() && s.size() <= 80 && lower(s[0]) && std::all_of(s.begin(), s.end(), [](char c) { return lower(c) || digit(c) || c == '-' || c == '_'; });
}
// Um caminho a partir de uma pasta: um jeito só de escrever cada um, e nenhum que saia dela.
inline bool inside(std::string_view s) {
    if (s.find('\\') != s.npos || std::any_of(s.begin(), s.end(), control)) return false;
    for (;;) {
        const size_t cut = s.find('/');
        const std::string_view part = s.substr(0, cut);
        if (part.empty() || part == "." || part == "..") return false;
        if (cut == s.npos) return true;
        s.remove_prefix(cut + 1);
    }
}
// Uma letra de UTF-8 a partir de `i`, que anda; nada se os bytes não forem UTF-8.
inline std::optional<char32_t> letter(std::string_view s, size_t& i) {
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
inline bool utf8(std::string_view s) { for (size_t i = 0; i < s.size();) if (!letter(s, i)) return false; return true; }
inline void put(std::string& s, char32_t u) {
    if (u < 0x80) s += char(u);
    else if (u < 0x800) s += char(0xC0 | u >> 6), s += char(0x80 | (u & 0x3F));
    else if (u < 0x10000) s += char(0xE0 | u >> 12), s += char(0x80 | (u >> 6 & 0x3F)), s += char(0x80 | (u & 0x3F));
    else s += char(0xF0 | u >> 18), s += char(0x80 | (u >> 12 & 0x3F)), s += char(0x80 | (u >> 6 & 0x3F)), s += char(0x80 | (u & 0x3F));
}

inline constexpr const char* Lost = "comentário aqui se perderia ao gravar: ponha o texto no campo nota";
// Lê valor a valor; quem chama decide o que é tabela e o que é campo.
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

// O arquivo de uma tabela só: a linha [tabela], `formato`, e um campo por linha. Quem chama confere o que há em cada campo. Nada se há defeito.
struct Written { Value value; int line; };
inline std::optional<std::map<std::string, Written, std::less<>>> read_table(std::string_view text, const std::string& table, int format, Flaws& out) {
    std::map<std::string, Written, std::less<>> fields;
    bool open = false;
    out.clear();
    Reader r{text};
    const auto wrong = [&](std::string field, std::string what, int line) { out.push_back({table, std::move(field), std::move(what), line}); };
    while (r.next()) {
        const int n = r.line;
        r.why.clear();
        if (!utf8(r.s)) { wrong("", "a linha não é UTF-8", n); continue; }
        r.space();
        if (r.s.empty() || r.s[0] == '#') continue;
        if (r.s[0] == '[') { if (open || !r.s.starts_with("[" + table + "]")) wrong("", "aqui só há uma tabela, [" + table + "]", n); open = true; continue; }
        const size_t stop = std::min(r.s.find_first_of(" \t="), r.s.size());
        const std::string field(r.s.substr(0, stop));
        r.s.remove_prefix(stop), r.space();
        if (!open || !r.take('=')) { wrong(field, open ? "não entendi a linha: ela é campo = valor" : "antes dos campos vem a linha [" + table + "]", n); continue; }
        r.space();
        const auto value = r.value();
        r.space();
        if (!value) wrong(field, r.why, n);
        else if (!r.s.empty() && r.s[0] != '#') wrong(field, "sobrou algo depois do valor", n);
        else if (!fields.try_emplace(field, Written{*value, n}).second) wrong(field, "o campo veio duas vezes", n);
    }
    const auto said = fields.find("formato");
    const double* version = said == fields.end() ? nullptr : said->second.value.as<double>();
    if (version && *version > format) {                     // o resto pode ser novidade, e não defeito
        const int line = said->second.line;
        out.clear(), wrong("formato", "foi gravado por um Ateliê mais novo do que este, que lê até o formato " + std::to_string(format), line);
    } else if (!open) { if (out.empty()) wrong("", "falta a linha [" + table + "]", 0); }
    else if (!version || *version != format) wrong("formato", "falta formato = " + std::to_string(format), 0);
    fields.erase("formato");
    return out.empty() ? std::optional(std::move(fields)) : std::nullopt;
}
}  // namespace atelie::toml
