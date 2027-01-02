// SPDX-License-Identifier: MIT
// Os testes do projeto, rodados pelo programa `testar` num processo à parte: a lista, e como está cada um. Só as contas, sem janela; o painel é `TestsPanel`.
#pragma once
#include <filesystem>

#include "atelie/process.h"

namespace atelie {
class TestsDesk {
public:
    enum State { Waiting, Running, Right, Fallen };
    struct Test { std::string file, name; State state = Waiting; std::string why, said; int line = 0; std::string where; };  // `where` e `line`: onde caiu
    TestsDesk() = default;
    ~TestsDesk() { drop(); }
    TestsDesk(const TestsDesk&) = delete;
    TestsDesk& operator=(const TestsDesk&) = delete;
    std::filesystem::path program, project;
    std::vector<Test> tests;                                // na ordem em que rodam
    std::string message;                                    // como foi a última rodada, ou por que ela não deu
    bool refused = false;                                   // `message` é um defeito

    void change(const std::filesystem::path& other);         // outro projeto: os testes do de antes param e saem da lista
    void look();                                            // pergunta quais há, sem rodar nenhum
    void run();                                             // todos
    void run(size_t which);                                 // um só
    void stop();
    bool busy() const { return process && !listing; }
    bool update();                                          // a cada quadro; verdadeiro se algo mudou
    size_t count(State) const;
    // O arquivo e a linha de um teste: onde ele caiu ou, se não caiu, onde o nome dele está escrito.
    std::pair<std::string, int> place(const Test&) const;

private:
    void start(std::vector<std::string> more);
    void hear(const Process::Line&);
    void finish();
    void drop();                                            // encerra o programa e apaga o que ele deixou
    Test& find(const std::string& name);                    // o deste nome no arquivo que fala agora; nasce se não há
    std::unique_ptr<Process> process;
    std::filesystem::path scratch;                          // as partidas que os testes guardam: some com a rodada, também parada no meio
    bool listing = false, whole = false, explains = false;  // `explains`: a próxima linha recuada é o motivo de `last`
    std::string file, said, trouble;
    size_t last = 0;
    std::vector<std::pair<std::string, std::string>> heard;  // os que esta rodada citou
};
}  // namespace atelie
