// SPDX-License-Identifier: MIT
// O servidor MCP de uma cena e das fichas do jogo: o agente manda os comandos do editor pela entrada padrão e lê as respostas na saída. Sem janela e sem
// placa de vídeo. As fichas são as da pasta `fichas` do projeto, se ela existe.
#include <csignal>
#include <cstdio>
#include <filesystem>

#include "atelie/mcp.h"

using namespace atelie;
static constexpr const char* CardsFolder = "fichas";        // a partir da pasta do projeto

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    if (args.size() >= 2 && args[0] == "--pasta") {
        std::error_code failed;
        std::filesystem::current_path(args[1], failed);
        if (failed) return fprintf(stderr, "mcp: não consegui entrar na pasta %s\n", args[1].c_str()), 2;
        args.erase(args.begin(), args.begin() + 2);
    }
    if (args.size() > 1 || (!args.empty() && args[0].starts_with("--"))) return fprintf(stderr, "uso: mcp [--pasta PASTA_DO_PROJETO] [ARQUIVO.cena.toml]\n     sem arquivo, a cena começa vazia, em 3D, e fica só na memória\n     as fichas do jogo são as da pasta fichas do projeto\n"), 2;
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
    Cards cards;
    const bool with_cards = std::filesystem::is_directory(CardsFolder);
    if (with_cards) {
        Flaws flaws;
        auto read = Cards::load(CardsFolder, flaws);
        for (const Flaw& flaw : flaws) fprintf(stderr, "%s/%s\n", CardsFolder, flaw.say().c_str());
        if (!read) return 1;
        cards = std::move(*read);
    }
    Editor editor(std::move(scene), &library, file, std::move(cards));
    // Gravar as fichas é um comando que só este programa ensina: assim o agente o encontra na lista, e o script de um jogo não escreve no disco.
    if (with_cards) editor.teach(Command{"gravar_fichas", "Grava as fichas do jogo na pasta fichas do projeto. Não se desfaz: quem guarda a história é o git. Vai sozinho, e não junto de outros em `fazer`.", {}, [](Change& change, const Arguments&) {
        if (change.together) return std::string("não vai junto de outros comandos: se um deles fosse recusado, o arquivo ficaria com o que foi desfeito. Chame depois");
        Flaws flaws;
        if (!change.cards().save(CardsFolder, flaws)) return flaws.at(0).say();
        change.made = std::string("gravado em ") + CardsFolder;
        return std::string();
    }});
    Mcp server(editor, file);
    signal(SIGPIPE, SIG_IGN);                               // se o agente fechar no meio de uma resposta, o servidor sai pela porta, e não derrubado
    size_t count = 0;
    for (const auto& [type, table] : editor.cards().cards) count += table.size();
    fprintf(stderr, "mcp: %s, com %zu peças, e %zu fichas de %zu tipos. Esperando um agente na entrada padrão.\n", file.empty() ? "cena nova, só na memória" : file.c_str(), editor.scene().pieces.size(), count, editor.cards().types.size());
    server.serve(stdin, stdout);
    return 0;
}
