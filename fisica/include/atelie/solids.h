// SPDX-License-Identifier: MIT
// A cena vira colisão: o que se vê é o que para quem anda, sem modelar duas vezes. O guia está em docs/fisica.md.
#pragma once
#include <functional>

#include "atelie/mesh.h"
#include "atelie/physics.h"
#include "atelie/scene.h"

namespace atelie {

class Solids {
public:
    using Read = std::function<std::optional<Mesh>(const std::string& file, std::string& why)>;  // no computador, `load_mesh`, com a pasta do projeto na frente

    // Põe no mundo as peças que param quem anda. A cena é a inteira, de `Library::whole`. O que não deu vai em `flaws`, e o resto entra.
    // De `like` valem o atrito, o quique e os grupos. Entre a forma e o que se vê, perto de `error` metros no pior lugar, já com a escala da peça.
    Solids(World&, const Scene& whole, const Read&, Flaws& flaws, const Put& like = {}, float error = .02f);

    std::map<std::string, Body, std::less<>> bodies;        // pelo número da peça na cena
    const std::string* piece(Body) const;                   // de quem é o corpo em que o raio bateu; nulo se não é da cena

    Vec3 low{INFINITY, INFINITY, INFINITY}, high = -low;    // a caixa em que tudo cabe, em metros; com low maior que high, nada entrou
    size_t shapes = 0, triangles = 0;                       // formas diferentes, e os triângulos delas depois de aliviadas
    float reading = 0, making = 0, placing = 0;             // em segundos: ler os arquivos, fazer as formas e pôr os corpos

private:
    std::map<Body, std::string> pieces;
};

}  // namespace atelie
