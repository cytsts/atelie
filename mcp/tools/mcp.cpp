// SPDX-License-Identifier: MIT
// O servidor MCP de uma cena: o agente manda os comandos do editor pela entrada padrão e lê as respostas na saída. Sem janela e sem placa de vídeo.
#include <csignal>
#include <cstdio>
#include <filesystem>

#include "atelie/mcp.h"

using namespace atelie;

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    if (args.size() >= 2 && args[0] == "--pasta") {
        std::error_code failed;
        std::filesystem::current_path(args[1], failed);
        if (failed) return fprintf(stderr, "mcp: não consegui entrar na pasta %s\n", args[1].c_str()), 2;
        args.erase(args.begin(), args.begin() + 2);
    }
    if (args.size() > 1 || (!args.empty() && args[0].starts_with("--"))) return fprintf(stderr, "uso: mcp [--pasta PASTA_DO_PROJETO] [ARQUIVO.cena.toml]\n     sem arquivo, a cena começa vazia, em 3D, e fica só na memória\n"), 2;
    Library library(".");
    Scene scene;
    std::string file;
    if (!args.empty()) {
        file = std::filesystem::absolute(args[0]).lexically_normal().lexically_proximate(std::filesystem::current_path()).generic_string();  // como as outras cenas a chamariam
        if (file == ".." || file.starts_with("../")) return fprintf(stderr, "mcp: %s fica fora da pasta do projeto\n", args[0].c_str()), 2;
        Flaws flaws;
        auto read = Scene::load(file, flaws);
        for (const Flaw& flaw : flaws) fprintf(stderr, "%s: %s\n", file.c_str(), flaw.say().c_str());
        if (!read) return 1;
        scene = std::move(*read);
    }
    Editor editor(std::move(scene), &library, file);
    Mcp server(editor, file, &library);
    signal(SIGPIPE, SIG_IGN);                               // se o agente fechar no meio de uma resposta, o servidor sai pela porta, e não derrubado
    fprintf(stderr, "mcp: %s, com %zu peças. Esperando um agente na entrada padrão.\n", file.empty() ? "cena nova, só na memória" : file.c_str(), editor.scene().pieces.size());
    server.serve(stdin, stdout);
    return 0;
}
