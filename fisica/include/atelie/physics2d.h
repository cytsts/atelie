// SPDX-License-Identifier: MIT
// A física em 2D que o jogo vê: corpos, sensores, avisos de contato, raios, o mapa de azulejos como chão e o personagem de plataforma.
// Em metros, com y para baixo e giro em graus, de x para y, como na cena. Quem faz a conta fica atrás disto, e se pode trocar.
// Guia em docs/fisica-2d.md.
#pragma once
#include <array>

#include "atelie/physics.h"                                 // Body, Motion, Groups e Everyone são os mesmos do 3D

namespace atelie {
class TileMap;
struct Tileset;
struct Cells;

struct Place2D { Vec2 at; float turn = 0; };                // onde está, e quantos graus girou

// Uma forma serve a quantos corpos se quiser, centrada na origem do corpo. Medida impossível lança std::invalid_argument.
class Shape2D {
public:
    static Shape2D box(Vec2 size);                          // de ponta a ponta
    static Shape2D ball(float radius);
    static Shape2D capsule(float radius, float height);     // em pé; a altura conta com as duas pontas redondas
    static Shape2D ramp(Vec2 size, bool to_left = false);   // um triângulo com a base embaixo: sobe para a direita, ou para a esquerda
    static Shape2D convex(std::span<const Vec2> points);    // de 3 a 8 pontos, em qualquer ordem; ponto para dentro não conta

private:
    friend class World2D;
    std::array<Vec2, 8> points{};
    int count = 1;                                          // um ponto é bola, dois são cápsula
    float radius = 0;
};

struct Put2D {                                              // como o corpo entra
    Place2D at;
    Motion motion = Motion::Fixed;
    float mass = 0;                                         // em kg; zero: pelo tamanho, 100 kg por metro quadrado
    float friction = .5f, bounce = 0;                       // de 0 a 1
    Vec2 speed;                                             // em metros por segundo
    float drag = 0, spin_drag = 0;                          // quanto perde de velocidade e de giro por segundo: 1 deixa uns 37% depois de um segundo; zero, nada
    int group = 0;
    Groups meets = Everyone;                                // com que grupos ele bate; os dois precisam querer
    bool fast = false;                                      // para o que é veloz não atravessar outro que se mexe; no que está parado ninguém precisa disto
    bool upright = false;                                   // não gira
    bool one_way = false;                                   // segura só quem vem por cima: por baixo e pelos lados se passa. Gira com o corpo
    bool sensor = false;                                    // não segura ninguém, e avisa quem entrou e quem saiu
};

struct Hit2D { Body body; Vec2 at, normal; float far = 0; };  // onde bateu, para onde a superfície olha, e quanto andou até lá

struct Touch {                                              // dois corpos que se encostaram ou se largaram. Num sensor, ele é `a`
    Body a, b;
    bool began = false, sensor = false;
};

// Mesmos corpos, na mesma ordem, com os mesmos passos, dão o mesmo resultado até a última casa. Use cada mundo de uma thread por vez, e
// crie todos numa só. Cabem 128 de uma vez; um a mais lança std::length_error.
class World2D {
public:
    static constexpr float Tick = World::Tick;
    explicit World2D(Vec2 gravity = {0, 9.81f});
    ~World2D();
    World2D(const World2D&) = delete;
    World2D& operator=(const World2D&) = delete;

    Body add(const Shape2D& shape, const Put2D& put);
    void remove(Body b);
    bool has(Body b) const;
    size_t size() const;

    Place2D place(Body b) const;                            // o giro vem de -180 a 180
    void place(Body b, const Place2D& at);                  // põe lá de uma vez, sem passar pelo caminho
    void drive(Body b, const Place2D& at, float seconds = Tick);  // o levado chega lá em `seconds`, para, e empurra quem encontrar
    Vec2 speed(Body b) const;
    void speed(Body b, Vec2 metres_per_second);             // só do solto
    void push(Body b, Vec2 impulse);                        // em kg·m/s: uma pancada, e não uma força
    bool resting(Body b) const;                             // parou, e não gasta mais tempo até alguém mexer nele

    void step(float seconds = Tick);
    const std::vector<Touch>& touches() const;              // os avisos do último passo; o de um corpo tirado vem no passo seguinte

    // Nenhuma pergunta vê sensor. A plataforma de um lado só aparece por todos os lados.
    std::optional<Hit2D> ray(Vec2 from, Vec2 way, Groups groups = Everyone) const;  // o primeiro de `from` a `from + way`; não vê aquele em que começa
    std::optional<Hit2D> sweep(const Shape2D& shape, const Place2D& at, Vec2 way, Groups groups = Everyone) const;  // o mesmo, com a forma andando
    std::vector<Body> touching(const Shape2D& shape, const Place2D& at, Groups groups = Everyone) const;  // quem encosta na forma posta ali

private:
    friend class Character2D;
    struct Inner;
    std::unique_ptr<Inner> inner;
};

// Os lugares sólidos do mapa viram corpos parados, juntados para não haver emenda no chão. `points_per_metre` é o da câmera, e `origin`, em
// metros, é onde fica o canto do lugar 0 0. `like` diz atrito, grupo e o resto. Mudou o mapa: tire os que vieram e peça outra vez.
// No CMake: atelie::physics2d_tiles.
std::vector<Body> add_solids(World2D& world, const TileMap& map, float points_per_metre, Vec2 origin = {}, Put2D like = {});
std::vector<Body> add_blocks(World2D& world, const std::vector<Cells>& blocks, const Tileset& tiles, float points_per_metre, Vec2 origin = {}, Put2D like = {});  // os que `TileMap::blocks` escolheu

struct Skills {                                             // como o personagem se mexe, em metros e segundos
    float speed = 6;                                        // o mais que ele anda
    float gain = 60, air_gain = 30;                         // quanto ganha ou perde de velocidade por segundo, no chão e no ar
    float jump = 2.2f;                                      // a altura do pulo com o botão seguro; solto no meio, ele sobe menos
    float fall = 18;                                        // o mais depressa que cai
    float steep = 50;                                       // em graus: rampa mais íngreme não se sobe
    float late = .08f, early = .1f;                         // ainda pula logo depois de sair da beira, e guarda o botão apertado pouco antes do chão
    float strength = 600;                                   // em newtons, para empurrar o que é solto
};
struct Intent {                                             // o que o jogador quer neste passo
    float way = 0;                                          // de -1, para a esquerda, a 1
    bool jump = false;                                      // o botão está apertado: pula uma vez só, até soltar
    bool drop = false;                                      // desce da plataforma de um lado só em que está
};

// Anda, sobe rampa, pula, empurra, é levado por quem o carrega e passa por baixo da plataforma de um lado só. Não engancha em emenda de
// azulejo. É uma cápsula em pé, com o lugar no meio dela. O mundo vive mais que ele. A cada passo: world.step() e depois step().
class Character2D {
public:
    Character2D(World2D& world, Vec2 at, float radius = .3f, float height = 1.6f, int group = 0, Groups meets = Everyone);
    ~Character2D();
    Character2D(const Character2D&) = delete;
    Character2D& operator=(const Character2D&) = delete;

    Skills skills;                                          // pode mudar a qualquer hora; o que não serve, step() recusa com std::invalid_argument
    void step(const Intent& wants, float seconds = World2D::Tick);

    Body body() const { return self; }                      // o corpo dele, que os sensores e os raios veem
    Vec2 at() const { return where; }
    void at(Vec2 place);                                    // põe lá de uma vez, parado
    void reshape(Vec2 place, float radius, float height, int group = 0, Groups meets = Everyone);  // muda de lugar, de tamanho e de grupo sem parar: o pulo, o arranco e o chão continuam
    Vec2 speed() const;
    void speed(Vec2 metres_per_second);                     // pancada, mola, pulo no ar
    void dash(Vec2 metres_per_second, float seconds);       // arranco: por esse tempo vale essa velocidade, sem peso e sem `way`. Pular, descer ou bater o acaba, e não sobra subida
    bool dashing() const { return rush > 0; }
    bool grounded() const { return on_ground; }
    Body ground() const { return on_ground ? floor : Body{}; }  // em quem ele pisa
    int wall() const { return side; }                       // a parede que ele empurra: -1 à esquerda, 1 à direita, 0 nenhuma

private:
    struct Stride;
    World2D& world;
    Body self, floor;                                       // ele, e em quem pisa
    std::vector<uint64_t> through;                          // as plataformas de que está descendo, até não encostar mais nelas
    Vec2 where, slope{0, -1};                               // o lugar, e para onde o chão olha
    std::array<float, 4> spot{};                            // o lugar e o giro do chão, no passo passado
    Vec2 carried;                                           // a velocidade de quem o leva
    float along = 0, rise = 0, radius, height;              // a velocidade para o lado e para cima
    float late = 0, early = 0, rush = 0;                    // o que falta de cada um, em segundos; o último é o arranco
    float dropped = 0;                                      // quanto já desceu na vertical desde que pediu para descer
    int group, side = 0;
    Groups meets;
    bool on_ground = false, held = false, jumping = false, dropping = false;
};

}  // namespace atelie
