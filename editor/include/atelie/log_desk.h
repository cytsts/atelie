// SPDX-License-Identifier: MIT
// O registro: o que o jogo disse, avisou e errou, com procura e filtro. Só as contas, sem janela; o painel é `LogPanel`.
// Cada linha nova custa o mesmo com dez ou com duzentas mil guardadas; passou disso, as mais antigas somem.
#pragma once
#include <array>
#include <deque>

#include "atelie/log_line.h"

namespace atelie {
class LogDesk {
public:
    static constexpr size_t Most = 200000;
    struct Row { LogLine what; int times = 1; };            // `times`: quantas vezes seguidas ela veio

    void add(LogLine);
    void clear();
    void search(const std::string& text);                   // sem diferença entre maiúscula e minúscula; vazio mostra tudo
    const std::string& searching() const { return wanted; }
    void toggle(LogLine::Kind);
    bool shows(LogLine::Kind k) const { return kinds[k]; }
    size_t count(LogLine::Kind k) const { return counts[k]; }  // quantas há, à vista ou não
    size_t total() const { return rows.size(); }

    size_t size() const { return shown.size(); }            // as que passam pela procura e pelo filtro
    const Row& at(size_t i) const { return rows[shown[i] - gone]; }

    // O que o painel mostra: `fit` linhas a partir de `top`. No fim, acompanha as que chegam; rolou para cima, fica onde está.
    void fits(size_t lines);
    void scroll(long by);
    size_t top() const;
    void choose(size_t i) { chosen = i < size() ? shown[i] + 1 : 0; }
    const Row* picked() const { return chosen > gone && chosen - gone <= rows.size() ? &rows[chosen - 1 - gone] : nullptr; }
    bool is_picked(size_t i) const { return chosen == shown[i] + 1; }

private:
    bool passes(const Row&) const;
    void sift();
    std::deque<Row> rows;
    std::deque<size_t> shown;                               // os números das que se veem; a linha mais antiga guardada é a de número `gone`
    std::array<size_t, 3> counts{};
    std::array<bool, 3> kinds{true, true, true};
    std::string wanted, low;
    size_t gone = 0, chosen = 0, fit = 1, held = 0;         // `chosen`: o número dela mais um; `held`: o da primeira à vista, quando não acompanha
    bool follows = true;
};
}  // namespace atelie
