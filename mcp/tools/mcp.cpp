// SPDX-License-Identifier: MIT
// O servidor MCP de uma cena: o agente manda os comandos do editor pela entrada padrão e lê as respostas na saída. Sem janela e sem placa de vídeo:
// a foto é de outro programa, o `foto` do motor, que o servidor abre a cada pedido.
#include <csignal>
#include <cstdio>
#include <filesystem>

#include "atelie/mcp.h"

using namespace atelie;

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    std::vector<std::string> args(argv + 1, argv + argc);
    std::error_code failed;
    std::string folder, drawer = (fs::canonical("/proc/self/exe", failed).parent_path().parent_path() / "foto" / "foto").string();  // onde a construção o deixa
    Permissions yes;                                        // o sim só vem daqui: quem abre o servidor é que o dá
    while (args.size() >= 2 && (args[0] == "--pasta" || args[0] == "--foto" || args[0] == "--liberar")) {
        if (args[0] == "--liberar") {
            bool* const what = args[1] == "codigo" ? &yes.code : args[1] == "apagar-em-massa" ? &yes.erase : args[1] == "fora-da-pasta" ? &yes.leave : nullptr;
            if (!what) return fprintf(stderr, "mcp: não há o que liberar com o nome %s. Há codigo, apagar-em-massa e fora-da-pasta\n", args[1].c_str()), 2;
            *what = true;
        } else
            (args[0] == "--pasta" ? folder : drawer) = args[0] == "--pasta" ? args[1] : fs::absolute(args[1]).string();  // o caminho do programa conta de onde o servidor foi aberto
        args.erase(args.begin(), args.begin() + 2);
    }
    if (!folder.empty()) {
        fs::current_path(folder, failed);
        if (failed) return fprintf(stderr, "mcp: não consegui entrar na pasta %s\n", folder.c_str()), 2;
    }
    if (args.size() > 1 || (!args.empty() && args[0].starts_with("--")))
        return fprintf(stderr, "uso: mcp [--pasta PASTA_DO_PROJETO] [--foto PROGRAMA_QUE_DESENHA] [--liberar codigo|apagar-em-massa|fora-da-pasta]... [ARQUIVO.cena.toml]\n     sem arquivo, a cena começa vazia, em 3D, e fica só na memória\n"), 2;
    Library library(".");
    Scene scene;
    std::string file;
    if (!args.empty()) {
        file = fs::absolute(args[0]).lexically_normal().lexically_proximate(fs::current_path()).generic_string();  // como as outras cenas a chamariam
        if (!yes.leave && outside(file, ".")) return fprintf(stderr, "mcp: %s fica fora da pasta do projeto. Para abrir assim mesmo, --liberar fora-da-pasta\n", args[0].c_str()), 2;
        Flaws flaws;
        auto read = Scene::load(file, flaws);
        for (const Flaw& flaw : flaws) fprintf(stderr, "%s: %s\n", file.c_str(), flaw.say().c_str());
        if (!read) return 1;
        scene = std::move(*read);
    }
    Editor editor(std::move(scene), &library, file);
    Mcp server(editor, file, &library, photographer(drawer, fs::current_path().string()), yes);
    signal(SIGPIPE, SIG_IGN);                               // se o agente fechar no meio de uma resposta, o servidor sai pela porta, e não derrubado
    fprintf(stderr, "mcp: %s, com %zu peças. Esperando um agente na entrada padrão.\n", file.empty() ? "cena nova, só na memória" : file.c_str(), editor.scene().pieces.size());
    server.serve(stdin, stdout);
    return 0;
}
