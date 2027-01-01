// SPDX-License-Identifier: MIT
#include "atelie/json.h"

#include <charconv>
#include <cmath>
#include <cstdint>
#include <utility>

namespace atelie {

const Json* Json::find(std::string_view key) const {
    const auto* o = as<Object>();
    const auto i = o ? o->find(key) : Object::const_iterator();
    return o && i != o->end() ? &i->second : nullptr;
}

// ---- escrever ----
static void quote(std::string& s, std::string_view text) {
    s += '"';
    for (const char c : text) {
        if (c == '"' || c == '\\') s += '\\', s += c;
        else if (c == '\n') s += "\\n";
        else if (c == '\t') s += "\\t";
        else if (c == '\r') s += "\\r";
        else if (uint8_t(c) < 0x20) s += "\\u00", s += "0123456789abcdef"[c >> 4], s += "0123456789abcdef"[c & 15];
        else s += c;
    }
    s += '"';
}
static void put(std::string& s, const Json& j) {
    if (j.null()) s += "null";
    else if (const auto* b = j.as<bool>()) s += *b ? "true" : "false";
    else if (const auto* n = j.as<double>()) {
        char text[32];
        const bool whole = *n == std::floor(*n) && std::fabs(*n) < 9007199254740992.0;  // inteiro sai sem ponto nem expoente: é como vêm os números de pedido
        if (!std::isfinite(*n)) s += "null";                // o JSON não tem infinito
        else s.append(text, whole ? std::to_chars(text, text + sizeof text, *n == 0 ? 0 : *n, std::chars_format::fixed, 0).ptr : std::to_chars(text, text + sizeof text, *n).ptr);
    } else if (const auto* t = j.as<std::string>()) quote(s, *t);
    else if (const auto* list = j.as<Json::List>()) {
        s += '[';
        for (const Json& one : *list) { if (&one != list->data()) s += ','; put(s, one); }
        s += ']';
    } else {
        s += '{';
        bool first = true;
        for (const auto& [key, one] : *j.as<Json::Object>()) { if (!std::exchange(first, false)) s += ','; quote(s, key), s += ':', put(s, one); }
        s += '}';
    }
}
std::string Json::write() const { std::string s; put(s, *this); return s; }

// ---- ler ----
namespace {
struct Reader {
    std::string_view s;
    size_t at = 0;
    std::string why;

    bool fail(const std::string& what) { if (why.empty()) why = "na letra " + std::to_string(at + 1) + ": " + what; return false; }
    void space() { while (at < s.size() && (s[at] == ' ' || s[at] == '\t' || s[at] == '\n' || s[at] == '\r')) at++; }
    bool take(char c) { if (at < s.size() && s[at] == c) return at++, true; return false; }
    bool digits() { const size_t from = at; while (at < s.size() && s[at] >= '0' && s[at] <= '9') at++; return at > from; }

    bool hex(uint32_t& u) {                                 // os quatro de um \uXXXX
        u = 0;
        for (int i = 0; i < 4; i++, at++) {
            const char c = at < s.size() ? s[at] : 0;
            const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (v < 0) return fail("depois de \\u vêm quatro letras de 0 a f");
            u = u << 4 | uint32_t(v);
        }
        return true;
    }
    static void utf8(std::string& out, uint32_t u) {
        if (u < 0x80) out += char(u);
        else if (u < 0x800) out += char(0xC0 | u >> 6), out += char(0x80 | (u & 0x3F));
        else if (u < 0x10000) out += char(0xE0 | u >> 12), out += char(0x80 | (u >> 6 & 0x3F)), out += char(0x80 | (u & 0x3F));
        else out += char(0xF0 | u >> 18), out += char(0x80 | (u >> 12 & 0x3F)), out += char(0x80 | (u >> 6 & 0x3F)), out += char(0x80 | (u & 0x3F));
    }
    bool letter(std::string& out) {                         // uma letra de UTF-8, que tem de estar inteira e escrita do jeito mais curto
        const auto c = uint8_t(s[at]);
        const size_t more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 9;
        if (more == 9 || at + more >= s.size()) return fail("o texto não é UTF-8");
        uint32_t u = more == 0 ? c : c & (0x3Fu >> more);
        for (size_t k = 1; k <= more; k++) {
            const auto next = uint8_t(s[at + k]);
            if ((next & 0xC0) != 0x80) return fail("o texto não é UTF-8");
            u = u << 6 | (next & 0x3F);
        }
        if ((more == 2 && u < 0x800) || (more == 3 && u < 0x10000) || u > 0x10FFFF || (u >= 0xD800 && u < 0xE000)) return fail("o texto não é UTF-8");
        out.append(s.substr(at, more + 1)), at += more + 1;
        return true;
    }
    bool text(std::string& out) {
        if (!take('"')) return fail("esperava um \"texto\"");
        for (;;) {
            if (at >= s.size()) return fail("o texto não fecha as aspas");
            const char c = s[at];
            if (c == '"') return at++, true;
            if (uint8_t(c) < 0x20) return fail("letra de controle dentro do texto: escreva \\n, \\t ou \\u00XX");
            if (c != '\\') { if (!letter(out)) return false; continue; }
            const char e = ++at < s.size() ? s[at++] : 0;
            const size_t plain = std::string_view("\"\\/bfnrt").find(e);
            if (e && plain != std::string_view::npos) { out += "\"\\/\b\f\n\r\t"[plain]; continue; }
            if (e != 'u') return at--, fail("depois de \\ vem \", \\, /, b, f, n, r, t ou u");
            uint32_t u = 0, low = 0;
            if (!hex(u)) return false;
            if (u >= 0xD800 && u < 0xDC00) {                // metade de uma letra de fora do plano básico: a outra vem em seguida
                if (!take('\\') || !take('u')) return fail("falta a segunda metade da letra");
                if (!hex(low)) return false;
                if (low < 0xDC00 || low >= 0xE000) return fail("falta a segunda metade da letra");
                u = 0x10000 + ((u - 0xD800) << 10) + (low - 0xDC00);
            } else if (u >= 0xDC00 && u < 0xE000) return fail("segunda metade de uma letra, sem a primeira");
            utf8(out, u);
        }
    }
    bool number(Json& out) {
        const size_t from = at;
        take('-');
        if (!take('0') && !digits()) return at = from, fail("esperava um valor");
        if (take('.') && !digits()) return fail("depois do ponto vem um algarismo");
        if (take('e') || take('E')) { if (!take('+')) take('-'); if (!digits()) return fail("depois do e vem o expoente"); }
        double v = 0;
        if (std::from_chars(s.data() + from, s.data() + at, v).ec != std::errc() || !std::isfinite(v)) return at = from, fail("o número não cabe");
        out = Json(v);
        return true;
    }
    bool word(std::string_view w) { if (s.substr(at, w.size()) != w) return false; at += w.size(); return true; }
    bool value(Json& out, int depth) {
        space();
        if (depth > Json::Deepest) return fail("passa de " + std::to_string(Json::Deepest) + " níveis, um dentro do outro");
        if (at >= s.size()) return fail("esperava um valor");
        if (s[at] == '"') { std::string t; if (!text(t)) return false; out = Json(std::move(t)); return true; }
        if (take('[')) {
            Json::List list;
            for (space(); !take(']'); space()) {
                if (!list.empty() && !take(',')) return fail("esperava , ou ]");
                if (!value(list.emplace_back(), depth + 1)) return false;
            }
            out = Json(std::move(list));
            return true;
        }
        if (take('{')) {
            Json::Object object;
            for (space(); !take('}'); space()) {
                if (!object.empty() && !take(',')) return fail("esperava , ou }");
                space();
                std::string key;
                const size_t here = at;
                if (!text(key)) return false;
                space();
                if (!take(':')) return fail("esperava : depois da chave");
                const auto [place, fresh] = object.try_emplace(std::move(key));
                if (!fresh) return at = here, fail("a chave " + place->first + " veio duas vezes");
                if (!value(place->second, depth + 1)) return false;
            }
            out = Json(std::move(object));
            return true;
        }
        if (word("true")) { out = Json(true); return true; }
        if (word("false")) { out = Json(false); return true; }
        if (word("null")) { out = Json(); return true; }
        return number(out);
    }
};
}  // namespace

std::optional<Json> Json::read(std::string_view text, std::string& why) {
    Reader r{text};
    Json out;
    if (r.value(out, 1)) {
        r.space();
        if (r.at == text.size()) return out;
        r.fail("sobrou algo depois do valor");
    }
    why = r.why;
    return std::nullopt;
}

}  // namespace atelie
