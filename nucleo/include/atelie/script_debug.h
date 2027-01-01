// SPDX-License-Identifier: MIT
// Depurar um script: quem quer parar herda de `ScriptDebugger`, e olha o script parado por `ScriptPause`. Nada aqui sabe em que linguagem ele foi escrito.
#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "atelie/script.h"

namespace atelie {

struct ScriptCall { std::string name; ScriptPlace at; };    // uma função que está na pilha
struct ScriptVariable {
    std::string name, value, type;                          // `value` é para ler: o texto vem entre aspas, e a tabela, resumida
    int inside = 0;                                         // o que dar a `open` para ver o que há dentro; zero: nada
};

// O script parado. Só vale até `ScriptDebugger::stop` voltar.
class ScriptPause {
public:
    enum Part { Locals, Outer, Globals };                   // as da função, as de fora que ela usa, e as do script inteiro
    static constexpr int Parts = 3;
    virtual ~ScriptPause() = default;
    virtual const std::vector<ScriptCall>& calls() = 0;     // da de dentro para a de fora. Parado numa corrotina, depois das dela vêm as do evento que a retomou
    virtual int part(size_t call, Part) const = 0;          // o número dela para `open`
    virtual std::vector<ScriptVariable> open(int inside) = 0;
    // Faz a conta, ou roda o comando, como se estivesse escrito naquela função; sem `call`, só com o que é do script inteiro. Tem o teto de uma chamada, à parte do que
    // a chamada parada ainda pode gastar. Nada, com o motivo, se deu erro.
    virtual std::optional<ScriptVariable> run(std::optional<size_t> call, const std::string& text, std::string& why) = 0;
    virtual std::optional<ScriptVariable> set(int inside, const std::string& name, const std::string& text, std::string& why) = 0;  // muda o que `open` mostrou com esse nome
};

enum class ScriptStop { Point, Step, Pause, Error };        // por que parou
enum class ScriptGo { On, In, Over, Out };                  // seguir, entrar, passar por cima, sair da função

class ScriptDebugger {
public:
    virtual ~ScriptDebugger() = default;
    virtual bool on() const = 0;                            // falso: o script roda como se não houvesse depurador
    virtual std::optional<ScriptStop> here(std::string_view file, int line, ScriptPause&) = 0;  // antes de cada linha: há o que pare aqui?
    virtual bool fails(bool caught) const = 0;              // para neste erro? `caught`: o próprio script o segura, com pcall
    virtual ScriptGo stop(ScriptStop why, const std::string& what, ScriptPause&) = 0;  // o script fica parado até isto voltar. `what`: o erro
};

std::vector<int> lua_lines(std::string_view text);          // as linhas em que o script pode parar, em ordem; nenhuma se ele não se lê

}  // namespace atelie
