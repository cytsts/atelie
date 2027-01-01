// SPDX-License-Identifier: MIT
// As alças da peça escolhida: uma seta por eixo, para mover, e um arco por eixo, para girar. Aparecem sempre do mesmo tamanho na vista, de perto ou
// de longe. Aqui estão só as contas: onde cada uma fica, qual está sob o ponteiro e quanto ele a levou. Quem desenha é a janela. Guia em docs/montar.md.
#pragma once
#include <array>
#include <optional>
#include <vector>

#include "atelie/scene.h"
#include "atelie/sight.h"

namespace atelie {
enum class Grip { None, MoveX, MoveY, MoveZ, TurnX, TurnY, TurnZ };
inline bool moves(Grip g) { return g >= Grip::MoveX && g <= Grip::MoveZ; }
inline bool turns(Grip g) { return g >= Grip::TurnX; }
inline int axis_of(Grip g) { return g == Grip::None ? -1 : (int(g) - 1) % 3; }  // 0 é x, 1 é y, 2 é z

struct Handles {
    Vec3 origin;                                            // o lugar da peça, na cena
    Vec3 move[3];                                           // para onde cada número de `lugar.em` leva a peça: os eixos do pai dela, de tamanho um
    Vec3 turn[3];                                           // em torno de que cada número de `lugar.giro` a vira: z é o do pai, y já vem virado por z, e x pelos dois
    float stretch[3] = {1, 1, 1};                           // quantos metros da cena vale uma unidade de `lugar.em`, em cada eixo: o pai pode estar esticado
    float reach = 1;                                        // o comprimento da seta, em metros, para ela ter o mesmo tamanho na vista

    Vec3 tip(int axis) const { return origin + move[axis] * reach; }
    std::vector<Vec3> arc(int axis, Vec3 eye, int parts = 12) const;  // um quarto de volta em torno de `turn[axis]`, do lado de quem olha
    // Qual alça está a até `slack` unidades da vista do ponteiro; a mais perto dele.
    Grip at(const Viewpoint&, Rect view, float x, float y, float slack = 9) const;
};
// As alças de uma peça da cena inteira; `size` é o comprimento da seta na unidade da vista. Vazio se a peça não existe.
std::optional<Handles> handles_for(const Scene& whole, const std::string& piece, const Viewpoint&, Rect view, float size = 110);

// Quanto a peça anda ao longo do eixo, em metros, quando o ponteiro vai de um raio ao outro: o ponto do eixo mais perto de cada raio.
float slide(const Ray& from, const Ray& to, Vec3 origin, Vec3 axis);
// Quantos graus ela vira em torno do eixo, pelo ponto em que cada raio fura o plano do giro. Zero se a vista está de lado para esse plano.
float swing(const Ray& from, const Ray& to, Vec3 origin, Vec3 axis);
}  // namespace atelie
