// SPDX-License-Identifier: MIT
// A física que o jogo vê: corpos com forma e peso, o passo do tempo, raios e consultas. Quem faz a conta fica atrás disto, e se pode trocar.
#pragma once
#include <memory>
#include <optional>
#include <span>

#include "atelie/base.h"

namespace atelie {

// Uma forma serve a quantos corpos se quiser. Em metros, centrada na origem do corpo, com z para cima. Medida impossível lança std::invalid_argument.
class Shape {
public:
    static Shape box(Vec3 size);                            // de ponta a ponta
    static Shape ball(float radius);
    static Shape capsule(float radius, float height);       // em pé; a altura conta com as duas pontas redondas
    static Shape mesh(std::span<const Vec3> points, std::span<const uint32_t> triangles);  // de qualquer feitio, mas só para corpo parado
    // Começa na origem e cresce para x e y: heights[linha * columns + coluna], com um ponto a cada `step` metros. NAN é buraco. Só para corpo parado.
    // Cada quadrado são dois triângulos, partidos da quina (1, 0) à (0, 1): desenhe igual, ou o pé afunda.
    static Shape terrain(std::span<const float> heights, int columns, float step);
    Shape scaled(Vec3 times) const;                         // a mesma, maior ou menor de cada lado, sem gastar memória outra vez; negativo espelha

private:
    friend class World;
    struct Inner;
    explicit Shape(std::shared_ptr<const Inner> i) : inner(std::move(i)) {}
    std::shared_ptr<const Inner> inner;
};

enum class Motion { Fixed, Driven, Free };                  // parado; levado pelo jogo, e nada o segura; solto, com peso

struct Body {                                               // o número de um corpo. O de um que já saiu nunca vale para outro
    uint64_t id = 0;
    explicit operator bool() const { return id != 0; }
    auto operator<=>(const Body&) const = default;
};

using Groups = uint16_t;                                    // um bit por grupo, de 0 a 15
constexpr Groups Everyone = 0xFFFF;

struct Put {                                                // como o corpo entra
    Rigid at;
    Motion motion = Motion::Fixed;
    float mass = 0;                                         // em kg; zero: pelo tamanho, com o peso da água
    float friction = .5f, bounce = 0;                       // de 0 a 1
    Vec3 speed;                                             // em metros por segundo
    int group = 0;
    Groups meets = Everyone;                                // com que grupos ele bate; os dois precisam querer
    bool fast = false;                                      // para o que é pequeno e veloz não atravessar parede fina; custa mais
};

struct Hit { Body body; Vec3 at, normal; float far = 0; };  // onde bateu, para onde a superfície olha, e quanto andou até lá

// Mesmos corpos, na mesma ordem, com os mesmos passos, dão o mesmo resultado, com quantas threads for. Use cada mundo de uma thread por vez.
class World {
public:
    static constexpr float Tick = 1 / 60.f;
    explicit World(Vec3 gravity = {0, 0, -9.81f}, uint32_t most = 65536, int threads = 0);  // `most` corpos; zero threads: conforme a máquina
    ~World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    Body add(const Shape& shape, const Put& put);           // sem lugar para mais um, lança std::length_error
    void remove(Body b);
    bool has(Body b) const;
    size_t size() const;

    Rigid place(Body b) const;
    void place(Body b, const Rigid& at);                    // põe lá de uma vez, sem passar pelo caminho
    void drive(Body b, const Rigid& at, float seconds = Tick);  // o levado chega lá em `seconds`, para, e empurra quem encontrar; tempo que não é maior que zero vale um passo. Só vale para o levado
    Vec3 speed(Body b) const;
    void push(Body b, Vec3 impulse);                        // em kg·m/s: uma pancada, e não uma força
    bool resting(Body b) const;                             // parou, e não gasta mais tempo até alguém mexer nele

    bool step(float seconds = Tick);                        // falso se houve batidas demais para um passo: alguma ficou sem conta

    std::optional<Hit> ray(Vec3 from, Vec3 way, Groups groups = Everyone) const;  // o primeiro que o segmento de `from` a `from + way` encontra
    std::optional<Hit> sweep(const Shape& shape, const Rigid& at, Vec3 way, Groups groups = Everyone) const;  // o mesmo, com a forma andando
    std::vector<Body> touching(const Shape& shape, const Rigid& at, Groups groups = Everyone) const;  // quem encosta na forma posta ali

private:
    struct Inner;
    std::unique_ptr<Inner> inner;
};

}  // namespace atelie
