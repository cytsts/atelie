// SPDX-License-Identifier: MIT
// O olhar do editor sobre a cena 3D: a câmera que gira em volta de um ponto, anda e aproxima; o raio que sai dela por um ponto da vista; e a peça
// em que esse raio bate, pela caixa ou pela malha dela. Só contas: não conhece janela, placa de vídeo nem o módulo de física. Guia em docs/montar.md.
//     Viewpoint sight;
//     sight.orbit(dx, dy), sight.zoom(1);                     // o arrasto e a roda do mouse
//     if (const auto hit = pick(sight.ray(x, y, view), targets)) chosen = targets[hit->target].id;
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "atelie/dock.h"
#include "atelie/mesh.h"

namespace atelie {
struct Ray {
    Vec3 from, way;                                         // `way` tem tamanho um
    Vec3 at(float far) const { return from + way * far; }
};

// A câmera olha para `target` de uma distância, e gira em volta dele. Ângulos em graus, lugares em metros, e a vista na unidade de quem chama.
struct Viewpoint {
    Vec3 target{0, 0, 1};
    float yaw = -35, pitch = -25, distance = 14, lens = 50;  // pitch negativo olha de cima; lens é a abertura na largura da vista
    float near = .05f;

    Vec3 front() const, right() const, up() const, eye() const;
    void orbit(float dx, float dy);                         // o ponteiro andou isto na vista: para a direita gira a cena junto, para baixo olha mais de cima
    void pan(float dx, float dy, Rect view);                // leva o que está no meio da vista junto do ponteiro
    void walk(float ahead, float aside, float above);       // metros: para a frente e para o lado no chão, e para cima
    void zoom(float notches);                               // cada passo da roda chega 15% mais perto; negativo afasta
    void frame(Vec3 middle, float radius);                  // olha para uma bola, de onde ela cabe inteira

    Ray ray(float x, float y, Rect view) const;             // por um ponto da vista
    std::optional<Vec2> project(Vec3 p, Rect view) const;   // onde um ponto da cena aparece; vazio se está atrás da câmera
    float per_metre(Vec3 p, Rect view) const;               // quantas unidades da vista vale um metro, na distância desse ponto
};

// O que se pode escolher: a caixa da peça, na medida dela, e a malha, se houver.
struct Target {
    std::string id;
    Affine place;
    Vec3 low, high;
    const Mesh* mesh = nullptr;                             // com malha, vale o triângulo em que o raio bate, e não a caixa
    bool marker = false;                                    // a peça não tem forma nenhuma: a caixa é só uma marca de onde ela está
};
struct Picked { int target = -1; float far = 0; };         // qual, e a quantos metros da saída do raio
std::optional<float> hit_box(const Ray&, const Affine& place, Vec3 low, Vec3 high);
std::optional<float> hit_mesh(const Ray&, const Affine& place, const Mesh&);
std::optional<Picked> pick(const Ray&, const std::vector<Target>&);  // a mais perto da câmera
// Corta um traço na beira da vista: o pincel não corta sozinho, e a alça de uma peça no canto passaria por cima do painel vizinho. Falso se ele fica todo de fora.
bool clip(Rect, Vec2& a, Vec2& b);
}  // namespace atelie
