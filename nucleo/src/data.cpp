// SPDX-License-Identifier: MIT
#include "atelie/data.h"

#include <algorithm>
#include <cmath>

#include "reader.h"

namespace atelie {
void Data::put(const One& key, Data value) { pairs.emplace_back().one = key, pairs.push_back(std::move(value)), table = true; }
Data* Data::find(std::string_view key) {
    for (size_t i = 0; i < pairs.size(); i += 2) if (const auto* name = std::get_if<std::string>(&pairs[i].one); name && *name == key) return &pairs[i + 1];
    return nullptr;
}

// O nome como sai na mensagem: o comprido, só o começo, sem partir uma letra.
std::string short_name(const std::string& name) {
    size_t size = std::min<size_t>(name.size(), 60);
    while (size < name.size() && size && (uint8_t(name[size]) & 0xC0) == 0x80) size--;
    return name.substr(0, size) + (size < name.size() ? "..." : "");
}

static std::string number(double n) {                       // com ponto ou expoente, para voltar como número com vírgula, e não como inteiro
    char b[32];
    std::string s(b, std::to_chars(b, b + sizeof b, n).ptr);
    return s.find_first_of(".e") == s.npos ? s + ".0" : s;
}
static bool exact(long long n) { const double d = double(n); return d < 0x1p63 && static_cast<long long>(d) == n; }

// `at` se monta só na recusa, na volta: cada tabela põe na frente a chave em que o valor está.
static bool write(const Data& d, std::string& s, std::string& at, std::string& why) {
    const auto fail = [&](const std::string& what) { why = what; return false; };
    if (s.size() > Data::MostText) return fail("a tabela inteira passa de " + std::to_string(Data::MostText >> 20) + " MB de texto");
    if (const auto* yes = std::get_if<bool>(&d.one)) return s += *yes ? "true" : "false", true;
    if (const auto* n = std::get_if<long long>(&d.one)) return exact(*n) ? (s += std::to_string(*n), true) : fail(std::to_string(*n) + " não cabe exato num double, e perderia o fim: fique até 2^53");
    if (const auto* n = std::get_if<double>(&d.one)) return std::isfinite(*n) ? (s += number(*n), true) : fail("não é um número que se possa guardar");
    if (const auto* t = std::get_if<std::string>(&d.one)) {
        const Value v(*t);
        if (const std::string wrong = v.flaw(); !wrong.empty()) return fail(wrong);
        return s += v.write(), true;
    }
    if (!d.table) return fail("falta o valor");
    const size_t size = d.pairs.size() / 2;
    std::vector<const Data*> list(size);                    // os valores de uma lista, no lugar de cada um
    std::vector<std::pair<std::string_view, const Data*>> named;
    for (size_t i = 0; i < d.pairs.size(); i += 2) {
        const auto* name = std::get_if<std::string>(&d.pairs[i].one);
        const auto* place = std::get_if<long long>(&d.pairs[i].one);
        if (name) named.emplace_back(*name, &d.pairs[i + 1]);
        else if (place && *place >= 1 && size_t(*place) <= size) list[size_t(*place - 1)] = &d.pairs[i + 1];
        else {
            const auto* n = std::get_if<double>(&d.pairs[i].one);
            return fail("a chave " + (place ? std::to_string(*place) : n ? number(*n) : std::string("true ou false")) + " não se guarda: a tabela é uma lista, de 1 até o fim e sem buraco, ou só tem nomes");
        }
    }
    if (!named.empty() && named.size() < size) return fail("a tabela mistura lista e nomes, como \"" + short_name(std::string(named[0].first)) + "\": separe as duas");
    std::sort(named.begin(), named.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    s += named.empty() ? '[' : '{';
    for (size_t i = 0; i < size; i++) {
        if (i) s += ", ";
        if (named.empty()) { if (!write(*list[i], s, at, why)) return at = "[" + std::to_string(i + 1) + "]" + at, false; continue; }
        const Value name{std::string(named[i].first)};
        if (const std::string wrong = name.flaw(); !wrong.empty()) return fail("num dos nomes, " + wrong);
        s += name.write() + ": ";
        if (!write(*named[i].second, s, at, why)) return at = "." + short_name(std::string(named[i].first)) + at, false;
    }
    s += named.empty() ? ']' : '}';
    return s.size() <= Data::MostText || fail("a tabela inteira passa de " + std::to_string(Data::MostText >> 20) + " MB de texto");
}
std::string write_data(const Data& data, const std::string& name, std::string& why) {
    std::string s, at;
    why.clear();
    if (write(data, s, at, why)) return s;
    why = name + at + ": " + why;
    return "";
}

static bool read(toml::Reader& r, Data& out, int depth) {
    r.space();
    if (r.s.starts_with('"')) return r.text(out.one.emplace<std::string>());
    for (const bool yes : {true, false}) if (const std::string_view word = yes ? "true" : "false"; r.s.starts_with(word)) { out.one = yes, r.s.remove_prefix(word.size()); return true; }
    const bool named = r.take('{');
    if (named || r.take('[')) {
        if (depth == Data::Deep) return r.fail("tabela dentro de tabela demais");
        const char end = named ? '}' : ']';
        out.table = true;
        r.space();
        if (r.take(end)) return true;
        for (long long place = 1;; place++) {
            Data& key = out.pairs.emplace_back();
            r.space();
            if (!named) key.one = place;
            else if (!r.text(key.one.emplace<std::string>()) || (r.space(), !r.take(':'))) return r.fail("falta o : depois do nome");
            if (!read(r, out.pairs.emplace_back(), depth + 1)) return false;
            r.space();
            if (r.take(end)) return true;
            if (!r.take(',')) return r.fail("falta uma vírgula, ou o fim da tabela");
        }
    }
    const std::string_view word = r.s.substr(0, r.s.find_first_not_of("+-.0123456789eE"));
    const auto whole = [&](auto& n) { const auto got = std::from_chars(word.data(), word.data() + word.size(), n); return !word.empty() && got.ec == std::errc() && got.ptr == word.data() + word.size(); };
    const bool ok = word.find_first_of(".eE") == word.npos ? whole(out.one.emplace<long long>()) : whole(out.one.emplace<double>());
    r.s.remove_prefix(word.size());
    return ok || r.fail("não entendi um valor");
}
std::optional<Data> read_data(std::string_view text, std::string& why) {
    toml::Reader r;
    r.s = text;
    Data d;
    if (text.size() <= Data::MostText && read(r, d, 0) && (r.space(), r.s.empty())) return d;
    why = text.size() > Data::MostText ? "a tabela é grande demais" : r.why.empty() ? "sobrou algo depois da tabela" : r.why;
    return std::nullopt;
}
}  // namespace atelie
