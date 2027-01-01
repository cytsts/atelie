// SPDX-License-Identifier: MIT
// O que a pessoa escolheu nas opções: cada uma com nome, limites e padrão, num arquivo de texto na pasta dela. Quem aplica é o jogo. O guia é docs/opcoes-e-idiomas.md.
#pragma once
#include "atelie/commands.h"

namespace atelie {
class Settings {
public:
    static constexpr int Format = 1;                        // a versão do arquivo: docs/formatos.md
    struct Option { Rule rule; Value otherwise; std::string words; };  // `words`: se é texto, os aceitos, separados por espaço; vazio aceita todos
    struct Switch { std::string field, name, about; bool otherwise = true; };  // um ligar que aparece sozinho na tela de Opções; `name` e `about` podem ser "@chave"

    void offer(Rule rule, Value otherwise, std::string words = {});  // `rule.name` é o campo, como "som.geral". Oferecer de novo troca
    void offer(const Switch&);
    std::vector<std::string> refused;                       // os que não entraram, porque o nome não se escreve parte.campo e estragaria o arquivo: o jogo avisa
    const std::vector<Switch>& switches() const { return list; }

    const Option* find(std::string_view field) const;
    Value value(std::string_view field) const;              // o escolhido, ou o padrão. O campo tem de ter sido oferecido
    double number(std::string_view field) const;
    std::string text(std::string_view field) const;
    bool yes(std::string_view field) const;
    std::string set(std::string_view field, const Value&);  // por que não deu, ou nada
    void reset(std::string_view start);                     // ao padrão, as que começam assim: "teclas."
    size_t changes() const { return changed; }              // cresce quando alguma muda: quem aplica compara com o da última vez

    // O arquivo. O que ninguém ofereceu fica guardado como está: pode ser de um módulo que ainda vai abrir.
    bool read(std::string_view text, Flaws&);               // com defeito, nada muda
    std::string write() const;
    std::vector<std::string> mend(std::string_view spared = {});  // tira o que não cabe no que foi oferecido, e diz o que tirou. `spared`: o campo que fica guardado assim mesmo, valendo o padrão

private:
    std::string wrong(const Option&, const Value&) const;
    std::map<std::string, Option, std::less<>> known;
    std::map<std::string, Value, std::less<>> chosen;
    std::vector<Switch> list;
    size_t changed = 0;
};
}  // namespace atelie
