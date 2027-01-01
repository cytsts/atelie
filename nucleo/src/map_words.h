// SPDX-License-Identifier: MIT
// Como os lados e a volta do mapa se escrevem: o arquivo, os comandos e as perguntas do script usam as mesmas palavras. Só para o núcleo.
#pragma once
#include <optional>
#include <utility>

#include "atelie/tilemap.h"

namespace atelie::words {
inline constexpr const char* SideList = "é uma lista com os lados fechados: \"cima\", \"direita\", \"baixo\" e \"esquerda\"";
inline constexpr const char* LoopList = "é uma lista com os sentidos em que ele dá a volta: \"x\", \"y\" ou os dois";
inline constexpr const char* OneSide = "é \"cima\", \"direita\", \"baixo\" ou \"esquerda\"";

inline const Value::Texts* list(const Value& v) {           // a lista vazia não diz de que é, e vale como lista de textos; nulo se não é uma
    static const Value::Texts none;
    const auto* numbers = v.as<Value::Numbers>();
    return numbers && numbers->empty() ? &none : v.as<Value::Texts>();
}
inline std::optional<uint8_t> sides(const Value& v) {
    const auto* texts = list(v);
    if (!texts) return {};
    uint8_t shut = 0;
    for (const std::string& name : *texts) { const int side = side_named(name); if (side < 0) return {}; shut |= uint8_t(1 << side); }
    return shut;
}
inline Value sides(uint8_t shut) {
    Value::Texts names;
    for (size_t i = 0; i < 4; i++) if (shut >> i & 1) names.emplace_back(SideNames[i]);
    return Value(std::move(names));
}
inline std::optional<std::pair<bool, bool>> loops(const Value& v) {
    const auto* texts = list(v);
    if (!texts) return {};
    std::pair<bool, bool> both{false, false};
    for (const std::string& axis : *texts) { if (axis != "x" && axis != "y") return {}; (axis == "x" ? both.first : both.second) = true; }
    return both;
}
inline Value loops(bool x, bool y) {
    Value::Texts names;
    if (x) names.emplace_back("x");
    if (y) names.emplace_back("y");
    return Value(std::move(names));
}
}  // namespace atelie::words
