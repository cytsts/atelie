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
    long spent = 0;                                         // instruções que outro script gastou para responder: saem do teto de quem chamou
};
struct ScriptFunction {
    std::string name, about;                                // o nome pode ter um ponto: em `placar.somar`, o script recebe a tabela `placar`
    std::vector<Rule> rules;                                // os argumentos, na ordem em que o script os dá
    std::string gives;                                      // o que ela devolve, em palavras; vazio se não devolve nada
    std::function<ScriptReply(const Arguments&)> run;
    std::string table;                                      // o argumento que é uma tabela de dados, com listas e tabelas dentro: chega como texto, feito por `write_data`
    bool gives_table = false;                               // devolve uma tabela de dados, também como esse texto
    bool loose = false;                                     // recebe e devolve quantos valores quiser, como as de uma extensão: `run` os recebe em `valores`, e dá a resposta, como em `Script::call`
};

// A lista: cada comando do editor, com o mesmo nome e os mesmos limites, e as perguntas. O editor vive mais que ela.
// Duas com o mesmo nome, ou com o nome de uma que a linguagem já tem, são recusadas ao carregar. Comando do jogo se ensina ao editor antes. `said` recebe o que o script diz; sem ele, vai para a saída do programa.
std::vector<ScriptFunction> script_functions(Editor& editor, std::function<void(const std::string&)> said = {});

// As perguntas que um script faz ao mapa de azulejos: se dá para passar, o que há num lugar, que região é e aonde a passagem leva. Junte-as à lista
// de cima. O mapa vive mais que ela; quando o jogo troca de mapa, use a segunda, ou ponha o novo no lugar do antigo, na mesma variável.
class Languages;
ScriptFunction text_function(const Languages& languages);    // `texto`: um texto do jogo, no idioma de agora
std::vector<ScriptFunction> map_questions(const TileMap& map);
std::vector<ScriptFunction> map_questions(std::function<const TileMap*()> which);  // o mesmo, com o mapa perguntado a cada vez; nulo: a cena não tem um, e o script recebe o erro

// Quem lê os arquivos que o script pede, com `incluir` e `ler_texto`: recebe o caminho a partir da pasta do projeto, e dá o texto ou o motivo.
// Com a conta ao lado, é chamada também da thread dela, uma vez por arquivo.
using ScriptFiles = std::function<std::optional<std::string>(const std::string& file, std::string& why)>;
ScriptFiles project_files(const std::string& folder);       // os da pasta do projeto; o que sai dela, também por atalho, é recusado

struct ScriptPlace { std::string file; int line = 0; };     // zero quando não se sabe
class ScriptDebugger;                                       // em atelie/script_debug.h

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
    bool pieces = false;                                    // só para teste: coroutine.yield() no meio de um evento faz as vezes do passo seguinte, e o teto recomeça; acabar com conta ao lado pendente é erro
};

// Um script carregado. Erro nele não derruba nada: ele para, diz onde foi e espera ser carregado de novo.
// Não alcança arquivo sozinho, não roda programa e não carrega código já compilado.
class Script {
public:
    static constexpr const char* Start = "comeco";          // os dois eventos que o jogo sempre manda; os outros têm o nome que o jogo quiser
    static constexpr const char* Step = "passo";            // com os segundos que passaram

    virtual ~Script() = default;
    // Lê o texto e roda uma vez, para ele dizer que eventos atende. `file` é o nome que aparece no erro. Chamar de novo recarrega do zero.
    virtual bool load(std::string_view text, const std::string& file) = 0;
    // Avisa um evento. O script o atende se tiver uma função com esse nome; se não tiver, nada acontece. Falso se ele está parado, ou parou agora.
    // O `Step` entrega antes o resultado das contas ao lado que ficaram prontas.
    // Uma função que o script chamou não avisa nem recarrega esse mesmo script: as duas chamadas são recusadas, com falso, e ele segue. Guarde o
    // aviso e mande quando o `send` de fora voltar, como faz o jogador.
    virtual bool send(std::string_view event, const std::vector<Value>& with = {}) = 0;
    virtual bool hears(std::string_view event) = 0;         // tem uma função com este nome; falso também se parou, ou no meio de uma chamada dele
    // Chama uma função do script e espera a resposta. `with` e `gives` são o texto de uma tabela de dados com os valores em "1", "2" e assim por diante; o que falta é nada.
    // O erro comum é de quem chamou, e o script segue; passar de um teto o para, como em `send`. No meio de uma chamada dele, é recusada.
    virtual ScriptReply call(std::string_view function, const std::string& with) = 0;
    const std::optional<ScriptError>& error() const { return stopped; }  // por que parou; vazio enquanto está rodando
    virtual ScriptPlace at() const { return {}; }           // onde ele está: só responde a uma função do motor, enquanto o script a chama
    virtual void debug(ScriptDebugger*) {}                  // quem o depura, que vive mais que ele. Diga antes de carregar; sem isto, nada é vigiado
    bool open(const std::string& path, const std::string& name = {});  // load() com o que está no arquivo. Sem `name`, o erro diz só o nome dele, sem a pasta

protected:
    std::optional<ScriptError> stopped;
};

// A linguagem de hoje. Outra entra com outra função como esta, feita da mesma lista: o jogo e o editor não mudam.
std::unique_ptr<Script> lua_script(std::vector<ScriptFunction> functions, ScriptLimits limits = {}, ScriptFiles files = {});

}  // namespace atelie
