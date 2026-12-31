// SPDX-License-Identifier: MIT
// Uma cena inteira na memória, antes de ir para a placa de vídeo.
#pragma once
#include "shapes.h"

namespace scenes {
struct Model { uint32_t first = 0, count = 0; Vec3 middle; float radius = 0; };
struct Place { Vec3 p; float size = 1, turn = 0, tint = 1, luck = 0, tall = 1; };
struct Group {                                              // muitas cópias da mesma peça, com versões mais leves para longe
    Model near, middle, far;
    float until_near = 1e9f, until_middle = 1e9f;           // em metros
    std::vector<Place> places;
    int first_shadow = 0;                                   // a primeira das quatro faixas de sombra em que entra; 4: nenhuma
    bool mirrored = true;                                   // aparece no reflexo da água
    bool from_outside = false;                              // só se desenha para quem está fora da casa: o vidro das janelas
};
struct Cell { Vec3 middle; uint32_t first, count; };
struct Meadow { Model blade; std::vector<Place> places; std::vector<Cell> cells; float reach; };  // capim: some com a distância; cada quadra vem embaralhada, para se poder desenhar só uma parte
struct Lamp { Vec3 p; float reach; Vec3 color; float size; Vec3 facing; enum { Evening, AllDay, FromSky } when; };  // `facing` zero: para todo lado; FromSky: traz a luz do céu para dentro, e `color` é a área

struct View { Vec3 eye; float yaw = 0, pitch = 0, lens = 55, hour = 12, now = 0; };  // graus, horas e segundos

struct World {
    Shape shape;
    std::vector<Group> groups;
    std::vector<Meadow> meadows;
    std::vector<Lamp> lamps, room_lamps;                    // as que valem para quem está fora e para quem está dentro
    Rigid room;                                             // a sala, onde o céu quase não entra
    Vec3 room_half;
    View outside, inside;                                   // de onde se olha ao começar
};

Model since(const Shape&, size_t first_index);              // a peça feita desde aquele índice
Model leafy_tree(Shape&, uint32_t seed, float tall, int leaves, float leaf, bool twigs);
Model pine_tree(Shape&, uint32_t seed, float tall, int leaves, float leaf);
void build_house(Shape&, const Rigid& at, World&, std::vector<uint32_t>& glass);
void furnish(Shape&, const Rigid& at);
World build_world();                                        // o vale, com a casa e a sala
float ground(float x, float y);                             // a altura do terreno, em metros
Vec3 walk(const World& w, Vec3 eye, Vec3 step);            // até onde o passo leva: parede, lago fundo e fim do vale param, e quem encosta escorrega
float floor_at(float x, float y);                           // onde se pisa: chão, piso da casa ou trapiche
}  // namespace scenes
