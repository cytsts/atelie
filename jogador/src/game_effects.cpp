// SPDX-License-Identifier: MIT
#include "atelie/game_effects.h"

#include <cctype>

namespace atelie {
static const std::string Part = "efeitos.";

std::vector<GameEffects::Option> GameEffects::options() const {
    std::vector<Option> all{{Calm, "Menos movimento", "O que anda, gira ou treme chega logo. Para quem passa mal com a tela que se mexe.", false}};
    for (const Effects::Switch& s : effects.switches) {
        all.push_back({Part + s.name, s.about, "", true});
        all.back().name[0] = char(std::toupper(uint8_t(all.back().name[0])));
    }
    return all;
}
bool GameEffects::set(std::string_view field, bool on) {
    if (field == Calm) return effects.reduced = on, true;
    return field.starts_with(Part) && effects.turn(field.substr(Part.size()), on);
}

void GameEffects::offer(Game& game, std::vector<ScriptFunction>& list) {
    effects.strips = [&game](const std::string& file) {
        const FrameSheet* sheet = game.sheet(file);
        return sheet ? Effects::Strip{sheet, game.picture(sheet->image, Filter::Point)} : Effects::Strip{};
    };
    effects.offer(list);
}
void GameEffects::open(Game& game) {
    if (art < 0) art = game.picture("#efeitos", Effects::picture(), Filter::Linear);  // uma vez por jogo: as imagens passam de uma cena para outra
    effects.start(game.editor());
}
void GameEffects::before(Game& game, float seconds) { for (const Effects::Notice& n : effects.before(seconds)) game.tell(n.event, n.with); }
void GameEffects::aim(Game& game) { effects.aim(game.camera); }
void GameEffects::draw(Game& game, int width, int height) { effects.draw(game.sprites, game.camera, width, height, art); }
}  // namespace atelie
