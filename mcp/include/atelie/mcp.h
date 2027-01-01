// SPDX-License-Identifier: MIT
// O servidor MCP: entrega a um agente os comandos do editor, os mesmos dos botões, em JSON-RPC 2.0. Como ligar um agente está em docs/mcp.md.
#pragma once
#include <cstdio>
#include <functional>

#include "atelie/commands.h"

namespace atelie {

// De onde se vê a cena, em metros: a foto tem `width` × `height` pontos, e `lens` é a abertura na largura, em graus.
struct Shot { Vec3 eye, target; double lens = 60; int width = 640, height = 480; };
// Quem desenha: recebe a cena no texto em que é gravada e devolve o PNG da foto; nada, com o motivo, se não deu. O servidor não conhece a placa de vídeo.
using Photographer = std::function<std::vector<uint8_t>(const std::string& scene, const Shot&, std::string& why)>;
// O fotógrafo de verdade: abre a cada pedido o programa `foto`, do motor, e espera por ele até `seconds`. `folder` é a pasta do projeto, de onde contam os
// modelos. Placa que falta, modelo estragado e programa que não há voltam como motivo, e quem chamou continua de pé.
Photographer photographer(std::string program, std::string folder, int seconds = 120);

class Mcp {
public:
    static constexpr size_t MostMessage = 1 << 20;          // em bytes; uma mensagem maior é recusada sem ser lida
    static constexpr int Tools = 1;                         // a versão do conjunto de ferramentas, dita no `initialize`. Só sobe quando uma ferramenta ou um parâmetro sai ou muda: docs/formatos.md
    static constexpr size_t MostText = 32 << 10;            // em bytes; o texto de uma resposta que passa disto é cortado, e diz quanto ficou de fora
    static constexpr int LeastSide = 64, MostSide = 1024;   // em pontos; cada lado da foto
    static constexpr size_t MostPhoto = 2 << 20;            // em bytes; o PNG maior que isto é recusado, e não cortado

    // O editor vive mais que o servidor. `file` é onde `gravar` escreve; sem ele, a cena fica só na memória.
    // `library` é a do editor, de onde vêm as peças prontas e os modelos que o resumo e as medidas leem; sem ela, vale a pasta em que o servidor está.
    // `p` é quem tira a foto; sem ele, a ferramenta `foto` responde que não há quem desenhe.
    explicit Mcp(Editor& e, std::string f = {}, Library* l = nullptr, Photographer p = {}) : editor(e), file(std::move(f)), library(l ? l : &own), camera(std::move(p)) {}
    // Uma mensagem, e a resposta dela numa linha só; nada se era um aviso, que não se responde.
    // Entrada estragada vira resposta de erro, e nunca exceção. A lista de ferramentas sai do editor a cada pedido: comando novo já aparece.
    std::string answer(std::string_view message);
    void serve(FILE* in, FILE* out);                        // uma mensagem por linha, até a entrada acabar

private:
    Editor& editor;
    std::string file;
    Library own{"."};
    Library* library;
    Photographer camera;
};

}  // namespace atelie
