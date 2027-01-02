// SPDX-License-Identifier: MIT
#include "atelie/log_line.h"

#include <algorithm>
#include <array>
#include <charconv>

namespace atelie {
static const char* const Kinds[] = {"disse", "aviso", "erro"};
static std::string pack(std::string_view text) {
    std::string out;
    for (const char c : text) if (c == '\\') out += "\\\\"; else if (c == '\n') out += "\\n"; else if (c == '\t') out += "\\t"; else if (c == '\r') out += "\\r"; else out += c;
    return out;
}
static std::string unpack(std::string_view text) {
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] != '\\' || i + 1 == text.size()) { out += text[i]; continue; }
        const char c = text[++i];
        out += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
    }
    return out;
}
static int number(std::string_view text) {
    int n = 0;
    std::from_chars(text.data(), text.data() + text.size(), n);
    return n;
}
std::string LogLine::write() const { return std::string("registro\t") + Kinds[kind] + "\t" + pack(file) + "\t" + std::to_string(line) + "\t" + pack(text); }
std::optional<LogLine> LogLine::read(std::string_view from) {
    std::array<std::string_view, 5> parts;
    for (size_t i = 0; i < 4; i++) {
        const size_t cut = from.find('\t');
        if (cut == from.npos) return std::nullopt;
        parts[i] = from.substr(0, cut), from.remove_prefix(cut + 1);
    }
    parts[4] = from;
    if (parts[0] == "registro") for (const Kind k : {Said, Warning, Error}) if (parts[1] == Kinds[k]) return LogLine{k, unpack(parts[4]), unpack(parts[2]), number(parts[3])};
    return std::nullopt;
}
void LogLine::find_place() {
    if (!file.empty()) return;
    const std::string_view all = std::string_view(text).substr(0, text.find('\n'));
    const size_t begin = all.find_first_not_of(' '), colon = all.find(": "), comma = all.find(", linha "), end = std::min(colon, comma);
    if (begin == all.npos || end == all.npos || end <= begin) return;
    const std::string_view name = all.substr(begin, end - begin);
    if (const size_t dot = name.rfind('.'); dot == name.npos || dot + 1 == name.size() || name.find('/', dot) != name.npos || name.find(' ', dot) != name.npos) return;
    const size_t at = all.find("linha ", end);
    if (at != all.npos) line = number(all.substr(at + 6));
    if (line || name.find(' ') == name.npos) file = name;   // uma frase com um ponto no meio não é um arquivo
}
}  // namespace atelie
