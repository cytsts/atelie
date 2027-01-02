// SPDX-License-Identifier: MIT
// Um programa aberto por outro: o jogo que se joga ao lado do editor, os testes. Abre sem shell, lê o que ele diz sem esperar por ele, e o encerra com tudo
// o que ele abriu. Se quem o abriu morre, ele morre junto.
//     std::string why;
//     auto game = Process::start({"/caminho/jogador", "pasta"}, why);
//     for (const auto& [text, error] : game->read()) ...   // a cada quadro
//     if (!game->running()) puts(game->ending().c_str());
#pragma once
#include <memory>
#include <string>
#include <vector>

namespace atelie {
class Process {
public:
    struct Line { std::string text; bool error = false; };  // `error`: veio pela saída de erro
    // O primeiro item é o caminho do programa. Nulo, com o motivo, se ele não abre.
    // `more`: variáveis de ambiente só dele, como "NOME=valor": ao contrário do comando, os outros usuários da máquina não as leem.
    static std::unique_ptr<Process> start(const std::vector<std::string>& command, std::string& why, const std::vector<std::string>& more = {});
    ~Process();                                             // encerra o que ainda roda
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;

    // As linhas inteiras que chegaram desde a última vez, sem esperar. Lê um tanto por vez: o resto fica para a próxima. A linha comprida demais sai em pedaços.
    std::vector<Line> read();
    bool running();                                         // falso só depois de ele acabar e de `read` entregar tudo
    void stop();                                            // pede para sair e, se ele não sai logo, encerra à força
    bool stopped() const { return asked; }                  // foi `stop` que o encerrou
    bool well() const { return ended && !signal && !code; }  // acabou bem
    std::string ending() const;                             // como acabou, em palavras; vazio se acabou bem, ou se ainda roda

private:
    Process() = default;
    void reap();
    struct Pipe { int from = -1; std::string left; } pipes[2];  // a saída e a de erro
    int id = 0, code = 0, signal = 0;
    bool ended = false, asked = false;
};
}  // namespace atelie
