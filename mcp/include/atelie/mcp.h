// SPDX-License-Identifier: MIT
// O servidor MCP: entrega a um agente os comandos do editor, os mesmos dos botões, em JSON-RPC 2.0. Como ligar um agente está em docs/mcp.md.
#pragma once
#include <cstdio>

#include "atelie/commands.h"

namespace atelie {

class Mcp {
public:
    static constexpr size_t MostMessage = 1 << 20;          // em bytes; uma mensagem maior é recusada sem ser lida
    static constexpr int Tools = 1;                         // a versão do conjunto de ferramentas, dita no `initialize`. Só sobe quando uma ferramenta ou um parâmetro sai ou muda: docs/formatos.md

    // O editor vive mais que o servidor. `file` é onde `gravar` escreve; sem ele, a cena fica só na memória.
    explicit Mcp(Editor& e, std::string f = {}) : editor(e), file(std::move(f)) {}
    // Uma mensagem, e a resposta dela numa linha só; nada se era um aviso, que não se responde.
    // Entrada estragada vira resposta de erro, e nunca exceção. A lista de ferramentas sai do editor a cada pedido: comando novo já aparece.
    std::string answer(std::string_view message);
    void serve(FILE* in, FILE* out);                        // uma mensagem por linha, até a entrada acabar

private:
    Editor& editor;
    std::string file;
};

}  // namespace atelie
