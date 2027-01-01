// SPDX-License-Identifier: MIT
// Os textos do jogo, num arquivo por idioma, pedidos pela chave. O que falta num idioma aparece no de base, e a conferência o aponta. Não usa placa nem
// janela. O guia é docs/opcoes-e-idiomas.md.
#pragma once
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "atelie/scene.h"

namespace atelie {
// Um idioma, do arquivo CÓDIGO.idioma.toml.
struct Language {
    static constexpr int Format = 1;                        // a versão do arquivo: docs/formatos.md
    static constexpr std::string_view Ending = ".idioma.toml";
    static constexpr size_t Most = 4 << 20;                 // bytes num arquivo
    std::string code, name;                                 // "pt-BR", do nome do arquivo; e como ele se chama nele mesmo, "Português do Brasil"
    std::map<std::string, std::string, std::less<>> texts;  // "parte.chave"
    static std::optional<Language> read(std::string_view text, Flaws&);
};
const std::vector<Language>& engine_languages();            // os textos do próprio Ateliê, os da tela de Opções: o primeiro é o português do Brasil

class Languages {
public:
    std::string base = "pt-BR";                             // em que idioma o jogo foi escrito: é o que aparece quando falta a tradução
    std::vector<Language> all;                              // os do jogo

    // Os de idiomas/, na pasta do projeto. Devolve os defeitos, com o arquivo e a linha; o arquivo com defeito fica de fora. `may`: se ele pode ser aberto.
    std::vector<std::string> load(const std::string& project, const std::function<bool(const std::string& file)>& may = {});
    void use(std::string_view wanted);                      // "en-US" serve-se de "en", e o que não há fica na base
    const std::string& code() const { return now; }         // o que está em uso
    bool has(std::string_view key) const { return look(key) != nullptr; }
    std::string text(std::string_view key, const std::vector<std::string>& with = {}) const;  // {1} vira o primeiro de `with`. Chave que não há aparece como está escrita
    std::string number(double) const;                       // como o idioma o escreve: 2,5 ou 2.5
    std::string say(std::string_view written) const;        // "@chave|um|dois"; o que não começa por @ volta igual, e "@@" é um @ de verdade
    std::vector<std::string> wrong() const;                 // o que falta ou sobra em cada idioma, contra o de base

private:
    const std::string* look(std::string_view key) const;
    std::string now = "pt-BR";
};
std::string computer_language();                            // o que o sistema pede, como "pt-BR"; vazio se ele não diz
// A conferência de uma pasta de projeto, sem rodar o jogo: cada idioma contra o de base, e as chaves que as telas e os scripts pedem e não há.
std::vector<std::string> language_flaws(const std::string& project);
}  // namespace atelie
