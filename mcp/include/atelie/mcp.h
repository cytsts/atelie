// SPDX-License-Identifier: MIT
// O servidor MCP: entrega a um agente os comandos do editor, os mesmos dos botões, em JSON-RPC 2.0. Como ligar um agente está em docs/mcp.md.
#pragma once
#include <cstdio>

#include "atelie/commands.h"

namespace atelie {

class Mcp {
public:
    static constexpr size_t MostMessage = 1 << 20;          // em bytes; uma mensagem maior é recusada sem ser lida
    static constexpr size_t MostText = 32 << 10;            // em bytes; o texto de uma resposta que passa disto é cortado, e diz quanto ficou de fora

    // O editor vive mais que o servidor. `file` é onde `gravar` escreve; sem ele, a cena fica só na memória.
    // `library` é a do editor, de onde vêm as peças prontas e os modelos que o resumo e as medidas leem; sem ela, vale a pasta em que o servidor está.
    explicit Mcp(Editor& e, std::string f = {}, Library* l = nullptr) : editor(e), file(std::move(f)), library(l ? l : &own) {}
    // Uma mensagem, e a resposta dela numa linha só; nada se era um aviso, que não se responde.
    // Entrada estragada vira resposta de erro, e nunca exceção. A lista de ferramentas sai do editor a cada pedido: comando novo já aparece.
    std::string answer(std::string_view message);
    void serve(FILE* in, FILE* out);                        // uma mensagem por linha, até a entrada acabar

private:
    Editor& editor;
    std::string file;
    Library own{"."};
    Library* library;
};

}  // namespace atelie
