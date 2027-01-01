// SPDX-License-Identifier: MIT
// O contrato de uma ferramenta: o nome, o que ela faz, o script que roda e cada medida com tipo, limites e padrão. O formato está em docs/contrato-de-ferramenta.md.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "atelie/scene.h"

namespace atelie {

// Uma medida da ferramenta: o que a pessoa ajusta e o script recebe. Não existe medida sem limite nem sem padrão.
struct Measure {
    enum Kind { Yes, Whole, Number, Meters, Degrees, Choice };  // no arquivo: sim, inteiro, numero, metros, graus e escolha
    std::string id, name, about;                            // `id` é como o script a recebe; `name`, como a pessoa a vê
    Kind kind = Number;
    double least = 0, most = 0;                             // os dois valem: de `least` a `most`
    double step = 0;                                        // de quanto em quanto o controle anda; zero se o contrato não diz
    Value::Texts options;                                   // só na escolha: o limite dela é a lista
    Value otherwise = false;                                // o padrão, sempre dentro do limite
    std::string kind_name() const;
    std::string check(const Value& v) const;                // por que o valor não serve, ou nada
};

using Values = std::map<std::string, Value, std::less<>>;

struct Tool {
    static constexpr int Format = 1;                        // a versão do arquivo que este Ateliê grava. Só sobe em mudança que quebra, e o leitor segue lendo as anteriores: docs/formatos.md
    std::string name, about, script;                        // o script é o caminho a partir da pasta do contrato
    std::vector<Measure> measures;                          // na ordem do arquivo, que é a dos controles
    const Measure* find(std::string_view id) const;
    // O valor de todas as medidas: o que foi dado e, no resto, o padrão. Se um não é medida, é de outro tipo ou passa do limite, não devolve nenhum.
    std::optional<Values> fill(const Values& given, Flaws& flaws) const;

    static std::optional<Tool> read(std::string_view text, Flaws& flaws);  // nada se o contrato tem defeito; cada um vem com a linha
    static std::optional<Tool> load(const std::string& path, Flaws& flaws);  // o arquivo se chama NOME.ferramenta.toml
};

}  // namespace atelie
