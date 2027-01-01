// SPDX-License-Identifier: MIT
// Uma linha do registro de um jogo: o que o script disse, um aviso ou um erro, com o lugar. O jogador a escreve com `--registro`, e o editor a lê.
#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace atelie {
struct LogLine {
    enum Kind { Said, Warning, Error };                     // no texto: disse, aviso e erro
    Kind kind = Said;
    std::string text, file;                                 // `file`: a partir da pasta do projeto; vazio se não se sabe
    int line = 0;
    std::string write() const;                              // "registro", o tipo, o arquivo, a linha e o texto, com uma tabulação entre eles, numa linha só
    static std::optional<LogLine> read(std::string_view);   // nada se a linha não é do registro
    void find_place();                                      // sem arquivo, procura-o no texto: "scripts/heroi.lua, linha 4: ..." ou "cenas/rua.cena.toml: linha 4: ..."
};
}  // namespace atelie
