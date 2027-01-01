// SPDX-License-Identifier: MIT
// O servidor MCP: entrega a um agente os comandos do editor, os mesmos dos botões, em JSON-RPC 2.0. Como ligar um agente está em docs/mcp.md.
#pragma once
#include <cstdio>
#include <functional>
#include <memory>

#include "atelie/event_desk.h"

namespace atelie {

// De onde se vê a cena, em metros: a foto tem `width` × `height` pontos, e `lens` é a abertura na largura, em graus.
struct Shot { Vec3 eye, target; double lens = 60; int width = 640, height = 480; };
// Quem desenha: recebe a cena no texto em que é gravada e devolve o PNG da foto; nada, com o motivo, se não deu. O servidor não conhece a placa de vídeo.
using Photographer = std::function<std::vector<uint8_t>(const std::string& scene, const Shot&, std::string& why)>;
// O fotógrafo de verdade: abre a cada pedido o programa `foto`, do motor, e espera por ele até `seconds`. `folder` é a pasta do projeto, de onde contam os
// modelos. Placa que falta, modelo estragado e programa que não há voltam como motivo, e quem chamou continua de pé.
Photographer photographer(std::string program, std::string folder, int seconds = 120);

// O que uma pessoa liberou ao abrir o servidor. Sem liberar, cada um destes é recusado, e nada do que o agente manda muda isto.
struct Permissions {
    bool code = false;                                      // rodar código livre
    bool erase = false;                                     // apagar mais de `Mcp::MostErased` peças e fichas num pedido
    bool leave = false;                                     // ler ou gravar arquivo que está fora da pasta do projeto
};
// Se `path` leva para fora de `folder`, pelo caminho de verdade: com `..` e com os atalhos seguidos, também o que aponta para o que ainda não há.
// O que não dá para seguir, como atalho em círculo, conta como fora.
bool outside(const std::string& path, const std::string& folder);

class Mcp {
public:
    static constexpr size_t MostMessage = 1 << 20;          // em bytes; uma mensagem maior é recusada sem ser lida
    static constexpr int Tools = 1;                         // a versão do conjunto de ferramentas, dita no `initialize`. Só sobe quando uma ferramenta ou um parâmetro sai ou muda: docs/formatos.md
    static constexpr size_t MostText = 32 << 10;            // em bytes; o texto de uma resposta que passa disto é cortado, e diz quanto ficou de fora
    static constexpr int LeastSide = 64, MostSide = 1024;   // em pontos; cada lado da foto
    static constexpr size_t MostPhoto = 2 << 20;            // em bytes; o PNG maior que isto é recusado, e não cortado

    static constexpr size_t MostErased = 10;                // peças e fichas num pedido, contando as peças que estão nas outras e todos os comandos de `fazer`; mais que isto pede o sim

    // O editor vive mais que o servidor. `file` é onde `gravar` escreve; sem ele, a cena fica só na memória.
    // `library` é a do editor, de onde vêm as peças prontas e os modelos que o resumo e as medidas leem; sem ela, vale a pasta de `file`, se ele é um caminho inteiro, ou a
    // em que o servidor está. É a pasta dela a do projeto, de onde não se sai sem liberar.
    // `p` é quem tira a foto; sem ele, a ferramenta `foto` responde que não há quem desenhe. `y` é o que a pessoa liberou: nada, se ela não disse.
    explicit Mcp(Editor& e, std::string f = {}, Library* l = nullptr, Photographer p = {}, Permissions y = {})
        : editor(e), file(std::move(f)), own(file.starts_with('/') ? file.substr(0, file.rfind('/') + 1) : "."), library(l ? l : &own), camera(std::move(p)), yes(y) {}
    // Uma mensagem, e a resposta dela numa linha só; nada se era um aviso, que não se responde.
    // Entrada estragada vira resposta de erro, e nunca exceção. A lista de ferramentas sai do editor a cada pedido: comando novo já aparece.
    std::string answer(std::string_view message);
    void serve(FILE* in, FILE* out);                        // uma mensagem por linha, até a entrada acabar

private:
    EventDesk& stories();                                   // os eventos da pasta do projeto, abertos na primeira vez que se pede. Os passos deles no editor vivem tanto quanto este servidor
    Editor& editor;
    std::unique_ptr<EventDesk> desk;
    std::string file;
    Library own;
    Library* library;
    Photographer camera;
    Permissions yes;
};

}  // namespace atelie
