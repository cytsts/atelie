// SPDX-License-Identifier: MIT
// As duas perguntas que todo arquivo dos eventos faz a um comando. Só para o núcleo.
#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "atelie/commands.h"

namespace atelie {
inline std::string only(const Arguments& with, std::string_view f) { const auto i = with.find(f); const auto* t = i == with.end() ? nullptr : i->second.as<std::string>(); return t ? *t : ""; }  // o texto deste campo, ou vazio
inline std::vector<std::string> names(const Value& v) { if (const auto* t = v.as<std::string>()) return {*t}; const auto* l = v.as<Value::Texts>(); return l ? *l : std::vector<std::string>{}; }  // um nome, ou a lista deles
}  // namespace atelie
