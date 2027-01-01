// SPDX-License-Identifier: MIT
// JSON para falar com outros programas: lê com limites e diz onde está o erro, e escreve numa linha só.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace atelie {

class Json {
public:
    using List = std::vector<Json>;
    using Object = std::map<std::string, Json, std::less<>>;  // sai em ordem alfabética: no JSON a ordem não quer dizer nada
    Json() = default;                                       // null
    Json(bool v) : held(v) {}
    Json(double v) : held(v) {}
    Json(int v) : held(double(v)) {}
    Json(const char* v) : held(std::string(v)) {}
    Json(std::string v) : held(std::move(v)) {}
    Json(List v) : held(std::move(v)) {}
    Json(Object v) : held(std::move(v)) {}
    template <class T> const T* as() const { return std::get_if<T>(&held); }  // nulo se for de outro tipo
    bool null() const { return held.index() == 0; }
    const Json* find(std::string_view key) const;           // nulo se não é objeto, ou se não tem a chave
    bool operator==(const Json&) const = default;

    std::string write() const;                              // sem quebra de linha: serve a protocolo de uma mensagem por linha
    // O texto inteiro é um valor só. Recusa o que o JSON não aceita, chave repetida, texto que não é UTF-8 e mais de `Deepest` níveis.
    static std::optional<Json> read(std::string_view text, std::string& why);
    static constexpr int Deepest = 64;

private:
    std::variant<std::monostate, bool, double, std::string, List, Object> held;
};

}  // namespace atelie
