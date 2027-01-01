// SPDX-License-Identifier: MIT
// Script para dar comportamento às peças: a linguagem fica atrás de `Script`, e o que o motor oferece a ela, numa lista só. Hoje é o Lua, e o guia é docs/scripts.md.
#pragma once
#include <memory>

#include "atelie/commands.h"
#include "atelie/tilemap.h"

namespace atelie {

// Uma função que o script chama. Os argumentos têm nome, tipo e limites, como os de um comando, e valem para qualquer linguagem.
struct ScriptReply {
    std::optional<Value> gives;                             // o que a função devolve, se devolve
    std::string wrong;                                      // por que não deu, ou nada
};
struct ScriptFunction {
    std::string name, about;
    std::vector<Rule> rules;                                // os argumentos, na ordem em que o script os dá
    std::string gives;                                      // o que ela devolve, em palavras; vazio se não devolve nada
    std::function<ScriptReply(const Arguments&)> run;
};

// A lista: cada comando do editor, com o mesmo nome e os mesmos limites, e as perguntas. O editor vive mais que ela.
// Comando do jogo se ensina ao editor antes. `said` recebe o que o script diz; sem ele, vai para a saída do programa.
std::vector<ScriptFunction> script_functions(Editor& editor, std::function<void(const std::string&)> said = {});

// As perguntas que um script faz ao mapa de azulejos: se dá para passar, o que há num lugar, que região é e aonde a passagem leva. Junte-as à lista
// de cima. O mapa vive mais que ela; quando o jogo troca de mapa, ponha o novo no lugar do antigo, na mesma variável.
std::vector<ScriptFunction> map_questions(const TileMap& map);

struct ScriptError {
    std::string file, what;
    int line = 0;                                           // zero quando não se sabe
    std::string say() const;                                // porta.lua, linha 12: ...
};

struct ScriptLimits {
    long steps = 1'000'000;                                 // instruções por chamada: laço sem fim vira erro, e não trava o jogo
    size_t memory = size_t(64) << 20;                       // em bytes, para tudo o que o script guarda; a conta ao lado tem outro tanto
    long thought = 1'000'000'000;                           // instruções de uma conta ao lado, quando o script não diz quantas
    bool wait = false;                                      // o passo espera as contas ao lado: o resultado chega sempre no passo seguinte, para teste e partida gravada
};

// Um script carregado. Erro nele não derruba nada: ele para, diz onde foi e espera ser carregado de novo.
// Não abre arquivo, não roda programa e não carrega código já compilado.
class Script {
public:
    static constexpr const char* Start = "comeco";          // os dois eventos que o jogo sempre manda; os outros têm o nome que o jogo quiser
    static constexpr const char* Step = "passo";            // com os segundos que passaram

    virtual ~Script() = default;
    // Lê o texto e roda uma vez, para ele dizer que eventos atende. `file` é o nome que aparece no erro. Chamar de novo recarrega do zero.
    virtual bool load(std::string_view text, const std::string& file) = 0;
    // Avisa um evento. O script o atende se tiver uma função com esse nome; se não tiver, nada acontece. Falso se ele está parado, ou parou agora.
    // O `Step` entrega antes o resultado das contas ao lado que ficaram prontas.
    virtual bool send(std::string_view event, const std::vector<Value>& with = {}) = 0;
    const std::optional<ScriptError>& error() const { return stopped; }  // por que parou; vazio enquanto está rodando
    bool open(const std::string& path);                     // load() com o que está no arquivo

protected:
    std::optional<ScriptError> stopped;
};

// A linguagem de hoje. Outra entra com outra função como esta, feita da mesma lista: o jogo e o editor não mudam.
std::unique_ptr<Script> lua_script(std::vector<ScriptFunction> functions, ScriptLimits limits = {});

}  // namespace atelie
