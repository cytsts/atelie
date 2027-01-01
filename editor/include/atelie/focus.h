// SPDX-License-Identifier: MIT
// Quem recebe o teclado, o desfazer e o gravar: um lugar só que decide, para que a tecla de um painel nunca mexa no outro. Cada mesa de trabalho tem
// um painel principal, como a vista ou o mapa, e pode ter outros que a acompanham, como as peças e as propriedades da cena.
// A regra: vale a mesa do último painel tocado, enquanto ele estiver à frente. Se não está mais, a primeira cujo principal está à frente, e, sem
// nenhum, a primeira que tenha algum à frente. Não conhece janela. Guia em docs/paineis.md.
//     Focus focus({{"vista", {"pecas"}}, {"mapa", {}}});
//     focus.touch(dock, x, y);                            // a cada clique ou arrasto que começa, depois de `Dock::tap`
//     if (focus.owner(dock) == "mapa") { /* as teclas são do mapa */ }
#pragma once
#include <string>
#include <vector>

#include "atelie/dock.h"

namespace atelie {
class Focus {
public:
    struct Desk { std::string main; std::vector<std::string> helpers; };
    explicit Focus(std::vector<Desk> desks);
    void touch(const Dock&, float x, float y);              // painel sem mesa não tira a vez de ninguém
    void give(const std::string& panel) { touched = panel; }  // como se ele tivesse sido tocado
    std::string owner(const Dock&) const;                   // o painel principal da mesa que recebe; vazio se nenhuma está à frente

private:
    const Desk* desk_of(const std::string& panel) const;
    std::vector<Desk> desks;
    std::string touched;
};
}  // namespace atelie
