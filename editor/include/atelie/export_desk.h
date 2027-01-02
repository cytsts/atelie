// SPDX-License-Identifier: MIT
// O pacote do jogo para Linux, feito pelo mesmo `ferramentas/exportar.py` do terminal, num processo à parte. Só as contas, sem janela; o painel é `ExportPanel`.
#pragma once
#include <chrono>
#include <filesystem>
#include <functional>

#include "atelie/process.h"

namespace atelie {
// Um programa de `ferramentas/` do Ateliê em que está este editor, como exportar.py: na pasta instalada ou no repositório. Vazio se não há.
std::filesystem::path find_script(const std::filesystem::path& from, const std::string& name);
// O começo do comando que o roda. Vazio, com o motivo, se falta ele ou o Python.
std::vector<std::string> python_command(const std::filesystem::path& script, std::string& why);

class ExportDesk {
public:
    struct Lack { std::string text, file; bool wrong = false; };  // `file`: o arquivo do projeto de que se fala, se há um; `wrong`: sem isto não há pacote
    std::filesystem::path program, script, project;         // `program`: o jogador
    std::filesystem::path out;                              // onde pôr; vazio é a pasta padrão do comando
    std::string kind = "tar";                               // ou deb, ou rpm
    std::vector<Lack> lacks;
    std::vector<std::string> said;                          // o resto do que o comando disse
    std::string message;
    bool refused = false;                                   // `message` é um defeito
    std::filesystem::path made;                             // o pacote, depois de pronto
    std::function<void(const std::filesystem::path&)> open_folder;

    void start();
    void stop();
    bool busy() const { return process != nullptr; }
    bool update();                                          // a cada quadro; verdadeiro se algo mudou

private:
    std::unique_ptr<Process> process;
    std::chrono::steady_clock::time_point since;
    std::string trouble;
};
// Abre uma pasta no programa de arquivos da pessoa. Ele não é filho do editor: continua aberto depois dele.
void open_outside(const std::filesystem::path& folder);
}  // namespace atelie
