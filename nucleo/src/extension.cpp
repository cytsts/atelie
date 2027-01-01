// SPDX-License-Identifier: MIT
#include "atelie/extension.h"

#include <algorithm>
#include <array>
#include <charconv>

#include "reader.h"

namespace atelie {
using namespace toml;

// O nome vira uma tabela no script: não pode ser palavra da linguagem, nem tomar o lugar do que ela já traz.
static bool good_name(std::string_view s) {
    static constexpr std::string_view Taken[] = {"and", "assert", "break", "cancelar", "cena", "coroutine", "do", "else", "elseif", "end", "error", "false", "for", "function", "getmetatable", "goto", "if", "in", "incluir", "ipairs",
        "ler_texto", "load", "local", "math", "next", "nil", "not", "or", "pairs", "pcall", "pensar", "rawequal", "rawget", "rawlen", "rawset", "repeat", "restam", "return", "select", "setmetatable", "string",
        "table", "then", "tonumber", "tostring", "true", "type", "until", "utf8", "warn", "while", "xpcall"};
    return good_field("x." + std::string(s)) && lower(s[0]) && s.size() <= 40 && std::find(std::begin(Taken), std::end(Taken), s) == std::end(Taken);
}

std::string Version::write() const { return std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch); }
std::optional<Version> Version::read(std::string_view s) {
    std::array<int, 3> parts{};
    const char *at = s.data(), *const end = at + s.size();
    for (int& part : parts) {
        const auto [stop, wrong] = std::from_chars(at, end, part);
        if (wrong != std::errc() || part < 0) return std::nullopt;
        if ((at = stop) == end) return Version{parts[0], parts[1], parts[2]};
        if (*at++ != '.') return std::nullopt;
    }
    return std::nullopt;
}
std::optional<Need> Need::read(std::string_view s) {
    const size_t gap = std::min(s.find(' '), s.size());
    Need n{std::string(s.substr(0, gap))};
    if (!good_name(n.name)) return std::nullopt;
    if (gap == s.size()) return n;
    const auto v = Version::read(s.substr(gap + 1));
    if (!v) return std::nullopt;
    return n.version = *v, n.any = false, n;
}
Version Extension::atelie() { return Version::read(ATELIE_VERSION).value_or(Version{}); }

std::optional<Extension> Extension::read(std::string_view text, Flaws& out) {
    const auto fields = read_table(text, "extensao", Format, out);
    if (!fields) return std::nullopt;
    Extension e;
    const auto wrong = [&](const std::string& field, std::string what, int line = 0) { out.push_back({"extensao", field, std::move(what), line}); };
    for (const char* needed : {"nome", "versao", "arquivo"}) if (!fields->contains(needed)) wrong(needed, "falta");
    for (const auto& [field, written] : *fields) {
        const auto& [value, line] = written;
        const auto* word = value.as<std::string>();
        const auto* list = value.as<Value::Texts>();
        const auto* none = value.as<Value::Numbers>();      // uma lista vazia não diz de que é
        const bool lists = list || (none && none->empty());
        if (field == "nome") { if (word && good_name(*word)) e.name = *word; else wrong(field, "é de minúsculas sem acento, números e _, como \"vento\", e não é palavra do Lua", line); }
        else if (field == "versao") { if (const auto v = word ? Version::read(*word) : std::nullopt) e.version = *v; else wrong(field, "é um \"texto\" com três números, como \"1.0.0\"", line); }
        else if (field == "atelie") { if (const auto v = word ? Version::read(*word) : std::nullopt) e.engine = *v, e.engine_line = line; else wrong(field, "é a versão mais velha do Ateliê que serve, como \"0.5.0\"", line); }
        else if (field == "arquivo") { if (word && inside(*word) && (word->ends_with(".lua") || word->ends_with(".so"))) e.file = *word; else wrong(field, "é um .lua, ou um .so para C++, a partir da pasta da extensão", line); }
        else if (field == "pede") {
            if (!lists) wrong(field, "é a lista das extensões de que ela precisa, como [\"vento 1.2\"]", line);
            for (const std::string& s : list ? *list : Value::Texts()) if (auto n = Need::read(s)) n->line = line, e.needs.push_back(std::move(*n)); else wrong(field, "\"" + s + "\" não é um nome e, se quiser, a versão, como \"vento 1.2\"", line);
        } else if (field == "oferece") {
            if (!lists) wrong(field, "é a lista das funções que o script ganha, como [\"soprar\"]", line);
            for (const std::string& s : list ? *list : Value::Texts())
                if (!good_name(s) || s == "abrir" || s == "passo" || s == "fechar") wrong(field, "\"" + s + "\" não serve de nome: é de minúsculas sem acento, números e _, e abrir, passo e fechar são os avisos do jogo", line);
                else if (std::find(e.offers.begin(), e.offers.end(), s) != e.offers.end()) wrong(field, "\"" + s + "\" veio duas vezes", line);
                else e.offers.push_back(s);
        } else if (field != "sobre") wrong(field, "a extensão tem formato, nome, versao, arquivo, atelie, pede, oferece e sobre", line);
    }
    return out.empty() ? std::optional(std::move(e)) : std::nullopt;
}
}  // namespace atelie
