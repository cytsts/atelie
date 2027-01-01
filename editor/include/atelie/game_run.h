// SPDX-License-Identifier: MIT
// O jogo aberto pelo editor noutra janela: o programa `jogador`, num processo à parte, com o que ainda não foi gravado. Se ele trava ou cai, o editor nem sente.
#pragma once
#include <filesystem>
#include <functional>
#include <map>
#include <optional>

#include "atelie/log_line.h"
#include "atelie/process.h"

namespace atelie {
// Um programa do Ateliê, a partir do que está rodando: ao lado dele, como na instalação, ou na pasta vizinha, como na compilação. Vazio se não há.
std::filesystem::path find_program(const std::filesystem::path& from, const std::string& name);

// O que só está no editor, pelo caminho a partir da pasta do projeto; nada, se o arquivo foi apagado.
using Unsaved = std::map<std::string, std::optional<std::string>>;

// Uma pasta temporária que se lê como o projeto: atalhos para os arquivos dele e, no lugar dos que mudaram, o texto de agora. Some com o objeto.
class LinkedCopy {
public:
    static std::unique_ptr<LinkedCopy> make(const std::filesystem::path& project, const Unsaved&, std::string& why);
    ~LinkedCopy();
    const std::filesystem::path& folder() const { return at; }

private:
    std::filesystem::path at;
};

class GameRun {
public:
    struct Order { std::filesystem::path program, project, keep; std::string scene; bool mute = false; std::string password = {}; };  // `keep`: onde ficam as partidas deste jogo; `scene` vazia é a primeira; com `password`, ele espera um depurador
    // Nulo, com o motivo, se não deu para abrir.
    static std::unique_ptr<GameRun> start(const Order&, const Unsaved&, std::string& why);
    // A cada quadro: entrega o que o jogo disse, e por fim como ele acabou. Falso quando acabou.
    bool update(const std::function<void(LogLine)>& heard);
    int debug_port() const { return port; }                 // onde ele espera o depurador; zero enquanto não diz
    void debugger_inside(bool is) { debugger = is; }        // com ele dentro, o que o script diz vem por ele, e não se repete
    const std::filesystem::path& folder() const { return opened; }  // a que ele abriu: a do projeto ou a cópia
    bool fell() const { return !process->well() && !process->stopped(); }

private:
    std::unique_ptr<LinkedCopy> copy;                       // some depois do processo
    std::unique_ptr<Process> process;
    std::filesystem::path opened;
    bool debugging = false, debugger = false, hushed = true;  // `hushed`: o que se lê agora foi dito com o depurador dentro
    int port = 0;
};
}  // namespace atelie
