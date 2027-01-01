// SPDX-License-Identifier: MIT
// O editor de texto da pessoa, que abre os scripts e os outros textos do projeto. O comando é dela, como `code -g {arquivo}:{linha}`; vazio, é o programa que
// o sistema usa para texto. Ele nunca passa por um shell: cada palavra é um argumento, e o nome do arquivo entra inteiro no seu.
#pragma once
#include <optional>
#include <string>
#include <vector>

namespace atelie {
class TextEditor {
public:
    std::string command;
    // O comando em palavras, com o arquivo e a linha no lugar; sem {arquivo}, ele vai no fim. Vazio, com o motivo, se uma aspa não fecha.
    static std::vector<std::string> words(const std::string& command, const std::string& file, int line, std::string& why);
    std::string open(const std::string& file, int line = 0);  // por que não abriu, ou nada
    std::optional<std::string> failed();                    // a cada quadro: um que saiu com erro, e o que dizer

private:
    struct Running { int process; std::string name; };
    std::vector<Running> running;
};
}  // namespace atelie
