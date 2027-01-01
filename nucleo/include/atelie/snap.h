// SPDX-License-Identifier: MIT
// Alinhar: a grade, o giro em passos e os pontos de encaixe, em que uma peça gruda na outra sem fresta. Só contas: não conhece janela nem mouse.
// Guia em docs/montar.md.
//     const Grid grid = grid_of(scene);                   // grade.passo e grade.giro, de [cena]; 0,5 m e 15 graus se ela não disser
//     x = grid.place(x), degrees = grid.angle(degrees);
//     if (const auto j = join(whole, "parede-2")) editor.run({"mover ... em=" + j->at.write(), ...});
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "atelie/scene.h"

namespace atelie {

// O passo de quem arrasta: o lugar de tanto em tanto, e o giro de tantos em tantos graus. Zero deixa livre.
struct Grid {
    double step = .5, turn = 15;                            // em metros na cena 3D, em pontos na 2D; graus
    double place(double v) const { return step > 0 ? std::round(v / step) * step : v; }
    double angle(double degrees) const { return turn > 0 ? std::round(degrees / turn) * turn : degrees; }
};
Grid grid_of(const Scene&);                                 // a cena 2D não tem passo de saída: o azulejo é o projeto que diz

// Um ponto de encaixe, já no lugar da cena: onde fica e para onde aponta, para fora da peça.
struct Socket {
    std::string piece, name;                                // de quem é, e o nome dele: `encaixe.leste` é "leste"
    Vec3 at, way;
};
// Os pontos da peça e de tudo o que está nela, lidos de `encaixe.<nome> = [x, y, z, dx, dy, dz]`; na cena 2D, `[x, y, dx, dy]`. A cena é a inteira,
// de `Library::whole`. Sem dizer a peça, vêm os de todas. O que não serve vai em `flaws`, e o resto entra.
std::vector<Socket> sockets(const Scene& whole, std::string_view piece, Flaws* flaws = nullptr);

// Como a peça fica grudada: o ponto `mine` dela em cima do ponto `other` de outra, e as direções opostas.
struct Join {
    Socket mine, other;                                     // como estavam antes de grudar
    Value at;                                               // o `lugar.em` novo da peça
    std::optional<Value> turn;                              // o `lugar.giro` novo, se ela precisou virar
    bool exact = false;                                     // os dois pontos ficaram no mesmo lugar, número por número
};
// Procura o par mais perto entre um ponto desta peça e um de outra, a até `reach` na medida da cena. A peça só vira em torno do eixo de pé do pai
// dela: par que pede outro giro não serve. Vazio se não há par. Os limites da conta exata estão em docs/montar.md.
std::optional<Join> join(const Scene& whole, const std::string& piece, float reach = .5f);

}  // namespace atelie
