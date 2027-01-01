// SPDX-License-Identifier: MIT
// Uma malha pronta para a placa de vídeo: pontos, faces por material e as versões de longe. Aqui ainda não há placa: isto é só dado.
#pragma once
#include <string>
#include <vector>

#include "atelie/base.h"
#include "atelie/image.h"

namespace atelie {

struct Point {                                              // 28 bytes, como a placa lê
    Vec3 p;
    int8_t n[4] = {};                                       // a normal, de -127 a 127
    Vec2 uv;
    uint8_t color[4] = {255, 255, 255, 255};
};
static_assert(sizeof(Point) == 28);

struct Pull {                                               // os ossos que puxam um ponto, e quanto cada um: de 0 a 255, e somam 255
    uint16_t joint[4] = {};
    uint8_t share[4] = {255, 0, 0, 0};
};
static_assert(sizeof(Pull) == 12);

struct Material {                                           // o do glTF: cor, quanto é áspero e quanto é metal
    std::string name;
    Vec4 color{1, 1, 1, 1};
    float rough = 1, metal = 1, bump = 1;                   // bump: a força do relevo da imagem
    Vec3 glow;                                              // a luz que ele mesmo dá
    float cut = 0;                                          // some onde a imagem é mais transparente que isto; zero: não recorta
    bool two_sided = false;
    int color_image = -1, surface_image = -1, normal_image = -1, glow_image = -1;  // surface: verde é áspero, azul é metal
};

struct Mesh {
    struct Part { int material = 0; uint32_t first = 0, count = 0; };  // um trecho de `indices`
    struct Level { std::vector<Part> parts; float error = 0; size_t triangles() const; };  // error: quanto a forma se afasta da original, em metros
    std::vector<Point> points;
    std::vector<uint32_t> indices;
    std::vector<Level> levels;                              // da inteira para a mais leve; ao menos uma
    std::vector<Material> materials;
    std::vector<Pixels> images;                             // RGBA; vazia se não deu para ler
    std::vector<std::string> image_files;                   // de que arquivo veio cada uma, para quem relê a que muda; vazio, ou faltando no fim: de nenhum
    Vec3 middle;
    float radius = 0;                                       // a bola que guarda tudo
    std::vector<Pull> pulls;                                // na malha com ossos, um por ponto; nas outras, vazia. Os ossos estão em `animation.h`
};

// Quem lê de um arquivo é `load_mesh`, em `model.h`. Quem faz por código enche `points`, `indices`, `materials` e a primeira de `levels`, e chama estas duas.
void finish(Mesh&);                                         // junta os pontos iguais, põe as faces em boa ordem para a placa e mede
Pull pull(const uint16_t* joints, const float* weights, size_t count);  // os quatro ossos que mais puxam, com os pesos acertados para somarem 255
void add_levels(Mesh&);                                     // faz as versões de longe, cada uma com perto da metade da anterior

// A forma em que se bate: num só trecho, sem o que a imagem recorta, como folha e grade. Mais leve quando dá, e então a perto de `error` metros da que se vê.
struct Solid { std::vector<Vec3> points; std::vector<uint32_t> triangles; };
Solid solid(const Mesh&, float error = .02f);

// Abre uma lista comprimida como a EXT_meshopt_compression do glTF pede. Falso se o que veio está estragado.
enum class Squeeze { Points, Triangles, Indices };
enum class SqueezeFilter { Plain, Octahedral, Quaternion, Exponential };
bool unsqueeze(void* to, size_t count, size_t stride, const uint8_t* from, size_t bytes, Squeeze, SqueezeFilter);

}  // namespace atelie
