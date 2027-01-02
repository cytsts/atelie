// SPDX-License-Identifier: MIT
// O caminho mais curto entre dois lugares do mapa de azulejos da cena, pelas regras dele: o inimigo que persegue, o morador que volta para casa.
//   local lugares = caminho.achar({2, 3}, {40, 25})        {x1, y1, x2, y2, ...}, do primeiro passo até lá; vazio se já está lá, e nil se não há por onde
// Em C++ porque uma busca num mapa de 256 por 256 olha 65 mil lugares, e em Lua ela não caberia num passo.
#include <atelie/native.h>

#include <algorithm>
#include <cmath>

using namespace atelie;

struct Paths : Module {
    void offer(Game& game, std::vector<ScriptFunction>& list) override {
        const Rule from{"de", "o lugar de onde sai, {x, y} na grade", Rule::Any, -MapReach, MapReach - 1}, to{"ate", "o lugar aonde chega, {x, y} na grade", Rule::Any, -MapReach, MapReach - 1};
        list.push_back({"achar", "Acha o caminho mais curto, sem andar na diagonal.", {from, to}, "{x1, y1, x2, y2, ...}, ou nada se não há caminho", [&game](const Arguments& with) { return find(game, with); }});
    }

private:
    static constexpr size_t Most = 1 << 22;                 // lugares: um mapa maior que isto demoraria mais que um passo
    static ScriptReply find(Game& game, const Arguments& with) {
        int ends[2][2];
        for (int i = 0; i < 2; i++) {
            const char* name = i ? "ate" : "de";
            const auto* at = with.find(name)->second.as<Value::Numbers>();
            if (!at || at->size() != 2 || (*at)[0] != std::floor((*at)[0]) || (*at)[1] != std::floor((*at)[1])) return {std::nullopt, std::string(name) + ": é {x, y}, um lugar na grade, com números inteiros"};
            ends[i][0] = int((*at)[0]), ends[i][1] = int((*at)[1]);
        }
        if (game.grounds().empty()) return {std::nullopt, "a cena não tem mapa de azulejos"};
        const TileMap& map = *game.grounds().front().map;
        const Cells box = game.grounds().front().bounds;
        const int width = box.x1 - box.x0 + 1;
        if (box.count() > Most) return {std::nullopt, "o mapa é grande demais para uma busca só"};
        if (!box.has(ends[0][0], ends[0][1]) || !box.has(ends[1][0], ends[1][1])) return {};
        // Da chegada para a saída: aí o caminho sai já na ordem certa.
        const auto place = [&](int x, int y) { return size_t(y - box.y0) * size_t(width) + size_t(x - box.x0); };
        constexpr int Ways[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
        constexpr uint8_t Unseen = 255, End = 4;
        std::vector<uint8_t> way(box.count(), Unseen);
        std::vector<std::array<int, 2>> line{{ends[1][0], ends[1][1]}};
        way[place(ends[1][0], ends[1][1])] = End;
        const size_t goal = place(ends[0][0], ends[0][1]);
        for (size_t i = 0; i < line.size() && way[goal] == Unseen; i++) {
            const auto [x, y] = line[i];
            for (uint8_t w = 0; w < 4; w++) {
                const int nx = x - Ways[w][0], ny = y - Ways[w][1];
                if (!box.has(nx, ny) || way[place(nx, ny)] != Unseen || !map.can_go(nx, ny, x, y)) continue;
                way[place(nx, ny)] = w, line.push_back({nx, ny});
            }
        }
        if (way[goal] == Unseen) return {};
        Value::Numbers path;
        for (int x = ends[0][0], y = ends[0][1]; way[place(x, y)] != End;) {
            const auto& step = Ways[way[place(x, y)]];
            x += step[0], y += step[1];
            path.push_back(x), path.push_back(y);
        }
        return {Value(std::move(path)), ""};
    }
};

ATELIE_EXTENSION(list) { list.push_back(std::make_unique<Paths>()); }
