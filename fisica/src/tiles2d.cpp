// SPDX-License-Identifier: MIT
// O mapa de azulejos vira chão: cada retângulo sólido é um corpo parado. Só usa a nossa interface.
#include "atelie/physics2d.h"
#include "atelie/tilemap.h"

namespace atelie {
std::vector<Body> add_solids(World2D& world, const TileMap& map, float points_per_metre, Vec2 origin, Put2D like) { return add_blocks(world, map.solid_blocks(), map.tiles, points_per_metre, origin, like); }
std::vector<Body> add_blocks(World2D& world, const std::vector<Cells>& blocks, const Tileset& tiles, float points_per_metre, Vec2 origin, Put2D like) {
    if (!(points_per_metre > 0) || !std::isfinite(points_per_metre)) throw std::invalid_argument("mapa: quantos pontos valem um metro é maior que zero");
    const float w = float(tiles.width) / points_per_metre, h = float(tiles.height) / points_per_metre;
    std::vector<Body> all;
    like.motion = Motion::Fixed;
    try {
        for (const Cells& c : blocks) {
            const Vec2 from{float(c.x0) * w, float(c.y0) * h}, to{float(c.x1 + 1) * w, float(c.y1 + 1) * h};
            like.at = {{origin.x + (from.x + to.x) / 2, origin.y + (from.y + to.y) / 2}};
            all.push_back(world.add(Shape2D::box({to.x - from.x, to.y - from.y}), like));
        }
    } catch (...) {                                         // ou entra o mapa inteiro, ou nada
        for (const Body b : all) world.remove(b);
        throw;
    }
    return all;
}
}  // namespace atelie
