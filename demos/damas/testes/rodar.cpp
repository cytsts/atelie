// SPDX-License-Identifier: MIT
// Roda um teste escrito em Lua dentro do mesmo Lua que o jogo usa, com a mesma proteção: rodar PASTA_DA_DEMO TESTE.lua [INSTRUÇÕES_POR_CHAMADA]
//
// O teste ganha duas funções: `arquivo(nome)`, que devolve o texto de um arquivo da demo, e `dizer(recado)`. Depois de ler o teste, manda o
// evento `passo` até ele chamar `fim()`; um teste sem `passo` já fez tudo ao ser lido.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "atelie/script.h"

using namespace atelie;

static std::string read(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("não abre " + path);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

int main(int count, char** given) {
    if (count < 3) { std::fprintf(stderr, "uso: rodar PASTA_DA_DEMO TESTE.lua [INSTRUÇÕES_POR_CHAMADA]\n"); return 2; }
    const std::string folder = given[1], test = given[2];
    bool over = false;
    std::vector<ScriptFunction> list;
    list.push_back({"arquivo", "O texto de um arquivo da demo.", {{"nome", "o caminho dele na demo", Rule::Text}}, "o texto",
        [&](const Arguments& with) { return ScriptReply{Value(read(folder + "/" + *with.at("nome").as<std::string>())), ""}; }});
    list.push_back({"dizer", "Escreve um recado.", {{"recado", "o recado", Rule::Text}}, "",
        [](const Arguments& with) { std::puts(with.at("recado").as<std::string>()->c_str()); std::fflush(stdout); return ScriptReply{}; }});
    list.push_back({"fim", "O teste acabou.", {}, "", [&](const Arguments&) { over = true; return ScriptReply{}; }});
    ScriptLimits limits;
    if (count > 3) limits.steps = std::atol(given[3]);
    const auto script = lua_script(list, limits);
    bool good = script->load(read(folder + "/testes/" + test), test);
    for (int i = 0; good && !over && i < 100000; i++) good = script->send(Script::Step, {1 / 60.});
    if (script->error()) std::fprintf(stderr, "%s\n", script->error()->say().c_str());
    else if (!over) std::fprintf(stderr, "%s: não chegou ao fim\n", test.c_str());
    return good && over ? 0 : 1;
}
