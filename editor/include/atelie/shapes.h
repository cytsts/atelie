// SPDX-License-Identifier: MIT
// O que uma cena mostra: uma caixa ou uma malha por peça, com cada modelo lido uma vez só. Serve à cena que se monta e à cópia que se joga.
//     Shapes shapes(read);
//     Flaws flaws;
//     const std::vector<Target> seen = targets_of(whole, shapes, flaws);
#pragma once
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "atelie/scene.h"
#include "atelie/sight.h"

namespace atelie {
class Shapes {
public:
    using Read = std::function<std::optional<Mesh>(const std::string& file, std::string& why)>;  // no computador, `load_mesh`, com a pasta do projeto na frente
    struct One { Mesh mesh; Vec3 low, high; bool ok = false; std::string why; };
    explicit Shapes(Read r = {}) : read(std::move(r)) {}
    explicit operator bool() const { return bool(read); }   // falso: ninguém disse como se abre um modelo
    const One& find(const std::string& file);               // lê na primeira vez; o endereço da malha não muda mais

private:
    Read read;
    std::map<std::string, One> known;
};

// As peças da cena inteira, de `Library::whole`, cada uma no lugar. Modelo que não abriu vira caixa, e vai em `flaws` uma vez por arquivo.
std::vector<Target> targets_of(const Scene& whole, Shapes& shapes, Flaws& flaws);
}  // namespace atelie
