// SPDX-License-Identifier: MIT
// A ficha de uma extensão, `extensoes/NOME/extensao.toml`: o nome, a versão, o arquivo dela, o que pede e o que oferece. Quem as carrega é o jogador.
// Guia em docs/projeto.md, "Extensões".
#pragma once
#include <compare>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "atelie/scene.h"

namespace atelie {
struct Version {
    int major = 0, minor = 0, patch = 0;
    auto operator<=>(const Version&) const = default;
    bool serves(const Version& asked) const { return major == asked.major && *this >= asked; }  // a mesma primeira parte, e não mais velha
    std::string write() const;
    static std::optional<Version> read(std::string_view);   // 1, 1.2 ou 1.2.3
};
struct Need {                                               // "vento" ou "vento 1.2"
    std::string name;
    Version version;
    bool any = true;                                        // não disse a versão
    int line = 0;
    static std::optional<Need> read(std::string_view);
};
struct Extension {
    static constexpr int Format = 1;                        // a versão do arquivo, em `formato`: docs/formatos.md
    static constexpr const char* File = "extensao.toml";
    std::string name, file;                                 // `file`: o .lua ou o .so, a partir da pasta dela
    Version version, engine;                                // `engine`: o Ateliê mais velho que serve, em `atelie`
    int engine_line = 0;
    std::vector<Need> needs;
    std::vector<std::string> offers;                        // as funções, sem o nome dela na frente
    bool native() const { return file.ends_with(".so"); }

    static std::optional<Extension> read(std::string_view text, Flaws&);
    static Version atelie();                                // a deste Ateliê
};
}  // namespace atelie
