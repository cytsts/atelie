// SPDX-License-Identifier: MIT
#include "atelie/settings.h"

#include <algorithm>

#include "reader.h"

namespace atelie {
void Settings::offer(Rule rule, Value otherwise, std::string words) {
    if (!good_field(rule.name)) return refused.push_back(Value(rule.name).write() + ": o nome de uma opção se escreve parte.campo, com minúsculas sem acento, números e _");
    std::string field = rule.name;
    known.insert_or_assign(std::move(field), Option{std::move(rule), std::move(otherwise), std::move(words)});
}
void Settings::offer(const Switch& s) {
    offer({s.field, s.about, Rule::Yes}, s.otherwise);
    if (!find(s.field)) return;
    const auto was = std::find_if(list.begin(), list.end(), [&](const Switch& o) { return o.field == s.field; });
    if (was == list.end()) list.push_back(s); else *was = s;
}
const Settings::Option* Settings::find(std::string_view field) const { const auto i = known.find(field); return i == known.end() ? nullptr : &i->second; }
std::string Settings::wrong(const Option& o, const Value& v) const {
    std::string why = fits(o.rule, v);
    const auto* t = v.as<std::string>();
    if (why.empty() && t && !t->empty() && !o.words.empty() && (t->find(' ') != t->npos || (" " + o.words + " ").find(" " + *t + " ") == std::string::npos)) why = o.words.size() > 200 ? "não conheço " + *t : "não é um dos que há: " + o.words;
    return why;
}
Value Settings::value(std::string_view field) const {
    const Option* o = find(field);
    const auto i = chosen.find(field);
    if (!o) return "";
    return i != chosen.end() && wrong(*o, i->second).empty() ? i->second : o->otherwise;
}
double Settings::number(std::string_view field) const { const Value v = value(field); const auto* n = v.as<double>(); return n ? *n : 0; }
std::string Settings::text(std::string_view field) const { const Value v = value(field); const auto* t = v.as<std::string>(); return t ? *t : ""; }
bool Settings::yes(std::string_view field) const { const Value v = value(field); const auto* b = v.as<bool>(); return b && *b; }
std::string Settings::set(std::string_view field, const Value& v) {
    const Option* o = find(field);
    if (!o) return "não há a opção " + std::string(field);
    if (std::string why = wrong(*o, v); !why.empty()) return std::string(field) + ": " + why;
    const auto was = chosen.find(field);                    // o que está guardado, mesmo que não esteja valendo: escolher o padrão no lugar dele também é mudança
    if ((was == chosen.end() ? o->otherwise : was->second) != v) chosen.insert_or_assign(std::string(field), v), changed++;
    return "";
}
void Settings::reset(std::string_view start) { if (std::erase_if(chosen, [&](const auto& c) { return c.first.starts_with(start); })) changed++; }

bool Settings::read(std::string_view text, Flaws& out) {
    const auto fields = toml::read_table(text, "opcoes", Format, out);
    if (!fields) return false;
    for (const auto& [field, e] : *fields) if (!good_field(field)) out.push_back({"opcoes", field, "o campo se escreve parte.campo, como som.geral", e.line});
    if (!out.empty()) return false;
    chosen.clear(), changed++;
    for (const auto& [field, e] : *fields) chosen.emplace(field, e.value);
    return true;
}
std::string Settings::write() const {
    std::string o = "# As opções deste jogo. Pode mudar à mão, com ele fechado; apagado, volta tudo ao padrão.\n[opcoes]\nformato = " + std::to_string(Format) + "\n";
    for (const auto& [field, v] : chosen) o += field + " = " + v.write() + "\n";
    return o;
}
std::vector<std::string> Settings::mend(std::string_view spared) {
    std::vector<std::string> out;
    for (const auto& [field, v] : chosen) if (const Option* o = find(field); o && field != spared) if (const std::string why = wrong(*o, v); !why.empty()) out.push_back(field + ": " + why);
    if (std::erase_if(chosen, [&](const auto& c) { const Option* o = find(c.first); return o && c.first != spared && !wrong(*o, c.second).empty(); })) changed++;
    return out;
}
}  // namespace atelie
