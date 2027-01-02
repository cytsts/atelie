// SPDX-License-Identifier: MIT
// Achar caminho: quem anda pergunta por onde ir, e a resposta desvia do que o para. Hoje é uma grade de chão, e quem chama não fica sabendo. O guia está em docs/caminhos.md.
#pragma once
#include "atelie/physics.h"

namespace atelie {

struct Walker {                                             // quem anda, em metros
    float radius = .3f, height = 1.8f;                      // a cápsula em que ele cabe, em pé
    float step = .3f;                                       // o degrau mais alto que sobe ou desce andando
    float slope = 45;                                       // a rampa mais inclinada, em graus
};

struct Path {
    std::vector<Vec3> points;                               // do começo ao fim, no chão, onde pisa o pé; os do meio são as viradas
    float length = 0;                                       // em metros
    uint64_t made = 0;                                      // de quando é: quem lê é `Paths::valid`
};

// O chão em que se anda, tirado do mundo: onde há chão, e onde cabe quem anda. O mesmo mundo dá os mesmos caminhos, em qualquer máquina.
class Paths {
public:
    // Olha a caixa de `low` a `high`. `detail` é o tamanho do menor vão que se enxerga: uma passagem é achada com certeza quando a largura dela passa de
    // dois raios mais o detalhe. Só os corpos dos grupos pedidos contam: deixe de fora o que se mexe. O mundo precisa durar mais que isto.
    // Medida impossível, ou área grande demais para o detalhe, lança std::invalid_argument.
    Paths(const World& world, Vec3 low, Vec3 high, const Walker& who = {}, float detail = .25f, Groups groups = Everyone);
    ~Paths();

    // Uma parede entrou, saiu ou mudou: diga a caixa em que ela cabe, e só essa região é olhada de novo. Mudou de lugar: diga a de antes e a de depois.
    // Caixa que não é número lança std::invalid_argument, como ao criar.
    void changed(Vec3 low, Vec3 high);

    // Do chão mais perto de `from` ao mais perto de `to`; os dois são pontos do pé, e não do meio do corpo. Sem valor: não há por onde ir.
    std::optional<Path> find(Vec3 from, Vec3 to) const;
    bool valid(const Path& path) const;                     // falso: mudou alguma coisa por onde ele passa, e é preciso pedir de novo

    std::optional<Vec3> floor(Vec3 near) const;             // o lugar em que se anda mais perto dali, a até dois detalhes de distância para os lados
    size_t size() const;                                    // quantos lugares de chão há: serve para medir

private:
    struct Inner;
    std::unique_ptr<Inner> inner;
};

}  // namespace atelie
