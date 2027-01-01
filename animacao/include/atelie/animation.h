// SPDX-License-Identifier: MIT
// Animação de personagem com ossos: tocar movimentos, misturar, passar de um para outro e assentar os pés no chão. Aqui é só conta: não há
// placa de vídeo nem física. Metros, com z para cima. Quem lê de um arquivo é `load_figure`, em `model.h`; quem desenha é `Models`. Guia em
// docs/animacao.md.
#pragma once
#include <functional>
#include <span>
#include <string_view>

#include "atelie/mesh.h"

namespace atelie {

struct Local { Vec3 at; Quat turn; Vec3 size{1, 1, 1}; };   // um osso visto do pai: primeiro o tamanho, depois o giro, depois o lugar
using Pose = std::vector<Local>;                            // um por osso

struct Skeleton {
    struct Bone { std::string name; int parent = -1; Local rest; };  // o pai vem sempre antes do filho; -1: não tem pai
    struct Joint { int bone = 0; Affine back; };            // back: leva um ponto da malha parada para dentro do osso
    std::vector<Bone> bones;
    std::vector<Joint> joints;                              // os que puxam a pele: é para estes que `Pull::joint` aponta
    int find(std::string_view name) const;                  // -1 se não há osso com esse nome
    Pose rest() const;                                      // a pose parada
};

// ---- movimentos ----
enum class Step { Hold, Line, Curve };                      // entre duas marcas: fica na de antes, vai em linha reta, ou em curva. No glTF: STEP, LINEAR e CUBICSPLINE
struct Track {                                              // o que um movimento faz com um osso
    enum What { Place, Turn, Size };
    int bone = 0;
    What what = Place;
    Step step = Step::Line;
    std::vector<float> times;                               // em segundos, crescendo
    std::vector<float> values;                              // por marca: três números, ou os quatro do giro. Em curva são três vezes isso: a chegada, o valor e a saída
};
struct Clip { std::string name; float seconds = 0; std::vector<Track> tracks; };

void sample(const Clip&, float time, bool loop, Pose&);     // põe na pose o que o movimento diz nesse instante; o osso que ele não mexe fica como está
Pose mix(const Pose& a, const Pose& b, float share);        // zero é `a` inteira, um é `b` inteira: o giro vai pelo caminho mais curto

// Toca vários movimentos de uma vez, cada um com o seu peso, e passa de um para outro sem tranco.
struct Playing { const Clip* clip = nullptr; float time = 0, speed = 1, weight = 1, goal = 1, fade = 0; bool loop = true; };  // o peso anda até `goal`, e leva `fade` segundos de zero a um
struct Mixer {
    std::vector<Playing> playing;                           // pode mexer à vontade: peso, velocidade, instante
    // Este passa a valer tudo em `fade` segundos, e os outros somem no mesmo tempo; com zero, na hora. Sem laço e já no fim, recomeça.
    Playing& play(const Clip&, float fade = .25f);          // o que devolve vale até a próxima chamada
    void advance(float seconds);                            // anda o tempo e os pesos; quem sumiu de todo sai da lista
    Pose pose(const Skeleton&) const;                       // a mistura de agora, com os pesos acertados para somarem um
};

// ---- da pose para a malha ----
std::vector<Affine> place(const Skeleton&, const Pose&);    // onde fica cada osso, no modelo
std::vector<Affine> skin(const Skeleton&, const Pose&);     // onde cada osso põe a pele, um por `joints`: é o que `Copy::bones` e `posed` pedem
Mesh posed(const Mesh&, const std::vector<Affine>& bones);  // a malha nessa pose, já sem ossos: a mesma conta que a placa faz, para conferir ou para guardar parada

// ---- pé no chão ----
struct Leg {
    int thigh = -1, shin = -1, foot = -1;                   // coxa, canela e pé: cada um é filho do anterior
    float sole = 0;                                         // do osso do pé até a sola, em metros
    Vec3 knee{0, -1, 0};                                    // para que lado o joelho dobra quando a perna está reta, no modelo
};
struct Floor { float height = 0; Vec3 up{0, 0, 1}; };       // o chão num ponto do mundo: a altura dele e para onde ele olha
using Ground = std::function<Floor(float x, float y)>;      // quem chama responde, com física, mapa de alturas ou conta

// Dobra a coxa e a canela para o osso do pé chegar a `goal`, no modelo. O joelho continua do lado em que estava. Falso se não alcança: a perna
// estica até onde dá, na direção certa.
bool reach(const Skeleton&, Pose&, const Leg&, Vec3 goal);
// Assenta os pés no chão que há debaixo de cada um. O corpo desce ou sobe até o pé mais baixo alcançar, as outras pernas dobram, e cada pé
// inclina como o chão. `at` é onde o personagem está no mundo, de pé. Devolve quanto o corpo andou para cima, em metros. `most`: o quanto um pé
// pode subir ou descer atrás do chão; além disso, é buraco ou degrau alto demais.
float plant(const Skeleton&, Pose&, std::span<const Leg>, const Rigid& at, const Ground&, float most = .4f);

// Um personagem inteiro: a malha parada, os ossos e os movimentos que vieram com ele.
struct Figure { Mesh mesh; Skeleton skeleton; std::vector<Clip> clips; };

}  // namespace atelie
