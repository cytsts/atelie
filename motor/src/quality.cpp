// SPDX-License-Identifier: MIT
#include "atelie/quality.h"

#include <algorithm>

namespace atelie {
static constexpr Level All[] = {Level::Phone, Level::Medium, Level::High};

const char* name_of(Level l) { return PerLevel<const char*>("celular", "médio", "alto").at(l); }
bool read_level(const std::string& text, Level& to) {
    for (const Level l : All) if (text == name_of(l) || (l == Level::Medium && text == "medio")) return to = l, true;
    return false;
}
std::string Quality::wrong() const {
    for (const Level l : All) {
        const Limits& q = limits.at(l);
        if (q.frames < 10 || q.frames > 1000) return std::string("O nível ") + name_of(l) + " precisa de um teto de 10 a 1000 quadros por segundo.";
        if (!(q.scene >= .25f && q.scene <= 1)) return std::string("No nível ") + name_of(l) + ", a cena tem de ficar entre 0,25 e 1 da tela.";
    }
    return {};
}
double Quality::rest(double now) {
    due = std::max(due + 1 / (pick(limits).frames * 1.02), now);  // a folga deixa a tela de mesma cadência mandar no ritmo; quem se atrasou não corre atrás
    return due - now;
}
}  // namespace atelie
