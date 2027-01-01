// SPDX-License-Identifier: MIT
// As fichas do jogo: heróis, itens, habilidades e inimigos numa tabela, e não no código. Um tipo diz os campos, cada um com tipo, limite e padrão,
// e as fichas de cada tipo ficam num texto, uma por bloco. Não conhece janela nem placa de vídeo. O formato está em docs/fichas.md.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "atelie/scene.h"

namespace atelie {

// Um campo de um tipo de ficha: uma coluna da tabela. Não existe campo sem limite.
struct CardField {
    enum Kind { Yes, Whole, Number, Text, Choice, One, Many };  // no arquivo: sim, inteiro, numero, texto, escolha, ficha e fichas
    std::string id, name, about;                            // `id` é como o arquivo e o script o chamam; `name`, como a pessoa o vê
    Kind kind = Number;
    double least = 0, most = 0;                             // do número, com os dois valendo; no texto, `most` é quantas letras cabem; em fichas, quantas
    Value::Texts options;                                   // só na escolha: o limite dela é a lista
    std::string points;                                     // só em ficha e fichas: o tipo para onde o campo aponta
    Value otherwise = false;                                // o padrão: o que vale na ficha que não diz o campo
    std::string kind_name() const;
    std::string limit() const;                              // o tipo e o limite em palavras, como "inteiro, de 1 a 9999"
    std::string check(const Value& v) const;                // por que o valor não serve, ou nada. Se a ficha apontada existe, quem sabe é `Cards`
    std::string show(const Value& v) const;                 // como aparece numa célula: sem aspas, a lista separada por vírgula
    Value read(std::string_view typed) const;               // o que foi escrito numa célula; o que não se entende vira texto, e `check` o recusa
    bool operator==(const CardField&) const = default;
};

struct CardType {
    std::string id, name, about;                            // `id` é o nome do arquivo, como "heroi"; `name`, como a pessoa vê, como "Heróis"
    std::vector<CardField> fields;                          // na ordem do arquivo, que é a das colunas
    std::string heading;                                    // os comentários do topo do arquivo das fichas, como o da licença
    const CardField* find(std::string_view field) const;
    bool operator==(const CardType&) const = default;
};

using Card = std::map<std::string, Value, std::less<>>;     // só os campos que a ficha diz; nos outros vale o padrão do tipo

class Cards {
public:
    struct File { std::string name, text; };                // "heroi.tipo.toml" ou "heroi.fichas.toml", e o que há dentro
    using Table = std::map<std::string, Card, std::less<>>; // pelo nome fixo de cada ficha
    static constexpr int Format = 1;                        // a versão dos dois arquivos, em `formato`; a mais nova do que esta é recusada
    static constexpr const char* TypeFile = ".tipo.toml";
    static constexpr const char* CardsFile = ".fichas.toml";

    std::map<std::string, CardType, std::less<>> types;
    std::map<std::string, Table, std::less<>> cards;        // as fichas de cada tipo; o tipo sem nenhuma pode faltar aqui

    size_t count(std::string_view type) const;
    std::string lacks(std::string_view type) const;         // por que não há este tipo, dizendo os que há; nada se há
    const Card* find(std::string_view type, std::string_view name) const;
    const Value* value(std::string_view type, std::string_view name, std::string_view field) const;  // o que a ficha diz ou, se não diz, o padrão; nulo se não há a ficha ou o campo
    std::string flaw(std::string_view type, std::string_view name) const;  // por que esta ficha não pode ficar como está, ou nada
    std::string pointed(std::string_view type, std::string_view name) const;  // quem aponta para ela, em palavras; nada se ninguém
    Flaws flaws() const;                                    // vazio quando tudo pode ser gravado
    bool operator==(const Cards& o) const { return types == o.types && cards == o.cards; }  // as mesmas fichas, venham do disco ou não

    std::string write(std::string_view type) const;         // o arquivo das fichas de um tipo
    // Lê os tipos e depois as fichas. Nada, se há defeito: cada um vem com o arquivo, a linha, a ficha, o campo e o que fazer.
    static std::optional<Cards> read(const std::vector<File>& files, Flaws& flaws);
    static std::optional<Cards> load(const std::string& folder, Flaws& flaws, const Forbids& forbids = {});  // todos os NOME.tipo.toml e NOME.fichas.toml da pasta
    // Na pasta de onde vieram, só os tipos cujas fichas mudaram aqui desde a última leitura ou gravação. Se o arquivo de um deles já não é o que se leu,
    // outro o escreveu: nada é gravado, e o defeito diz qual. Com `tidy`, também os tipos que não mudaram mas estão escritos de outro jeito.
    bool save(const std::string& folder, Flaws& flaws, bool tidy = false, const Forbids& forbids = {}) const;

private:
    struct Known { std::optional<std::string> file; std::string cards; };  // o arquivo como foi lido ou gravado por último, nada se não havia; e o que `write` dava então
    mutable std::map<std::string, Known, std::less<>> known;  // de cada tipo; gravar não muda as fichas, só isto
};

bool good_card_name(std::string_view name);                 // minúsculas sem acento, algarismos, - e _, começado por letra; "fichas" é do arquivo

}  // namespace atelie
