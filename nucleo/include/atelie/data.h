// SPDX-License-Identifier: MIT
// Uma tabela de dados, com listas e tabelas dentro, fora de qualquer linguagem: é como ela passa de um script para outro, e como vira texto para ser guardada.
// O texto é JSON. O guia é docs/salvar.md.
#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace atelie {

struct Data {
    static constexpr int Deep = 50;                         // tabela dentro de tabela: até quantas
    static constexpr size_t MostText = size_t(1) << 20;     // o texto não passa disto, em bytes
    using One = std::variant<std::monostate, bool, long long, double, std::string>;
    One one;
    bool table = false;
    std::vector<Data> pairs;                                // da tabela: chave, valor, chave, valor
    void put(const One& key, Data value);                   // mais um, no fim
    void put(const One& key, const One& value) { put(key, Data{value}); }
    Data* find(std::string_view key);                       // o valor que está nesta chave, ou nulo
};
// O texto, sempre igual para a mesma tabela. Vazio se ela não pode ser guardada, e `why` diz onde e por quê: a tabela é uma lista, de 1 até o fim, ou só
// tem nomes. Inteiro que não cabe exato num double é recusado. `name` é como a tabela se chama na mensagem.
std::string write_data(const Data& data, const std::string& name, std::string& why);
std::string short_name(const std::string& name);            // como uma chave sai na mensagem: a comprida, só o começo
std::optional<Data> read_data(std::string_view text, std::string& why);

}  // namespace atelie
