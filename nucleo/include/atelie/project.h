// SPDX-License-Identifier: MIT
// O projeto de um jogo: o `projeto.toml` na raiz da pasta dele, com o nome, a cena em que começa, a janela e quantos pontos valem um metro.
// Guia em docs/projeto.md.
#pragma once
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "atelie/scene.h"

namespace atelie {
struct Project {
    static constexpr int Format = 1;                        // a versão do arquivo, em `formato`; a mais nova do que esta é recusada: docs/formatos.md
    std::string name, scene;                                // `scene`: o caminho da primeira cena, a partir da pasta do projeto
    float points_per_metre = 0;                             // quantos pontos da cena 2D valem um metro
    int width = 1280, height = 720;                         // o tamanho com que a janela abre
    std::map<std::string, Value, std::less<>> fields;       // "parte.campo", como "som.volume": cada módulo do jogo lê os dele

    static std::optional<Project> read(std::string_view text, Flaws&);
    static std::optional<Project> load(const std::string& folder, Flaws&);  // o projeto.toml que está na pasta
};
// A pasta do projeto de um arquivo: a primeira, subindo a partir dele, que tem o projeto.toml. Sem nenhuma, a do próprio arquivo.
std::filesystem::path project_root(const std::filesystem::path& file);
}  // namespace atelie
