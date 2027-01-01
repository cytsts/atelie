// SPDX-License-Identifier: MIT
#include "atelie/game_effects.h"

#include <utility>

namespace atelie {
static const std::string Part = "efeitos.";

std::vector<Settings::Switch> GameEffects::options() const {
    std::vector<Settings::Switch> all{{Calm, "@efeitos.reduzido", "@efeitos.reduzido_sobre", false}};
    for (const Effects::Switch& s : effects.switches) all.push_back({Part + s.name, "@" + Part + s.name, "", true});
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
    for (ScriptFunction& f : list) if (f.name == "escurecer") f.run = [this, run = f.run](const Arguments& with) { return veils++, run(with); };
    for (const auto& o : options()) game.settings.offer(o);
}
void GameEffects::open(Game& game) {
    if (art < 0) art = game.picture("#efeitos", Effects::picture(), Filter::Linear);  // uma vez por jogo: as imagens passam de uma cena para outra
    if (std::exchange(project, game.opened()) != game.opened()) effects.forget();
    effects.start(game.editor()), follow(game.settings);
}
void GameEffects::input(Game& game, GameFrame& f) {
    if (followed != game.settings.changes()) follow(game.settings);
    if (f.held) effects.idle(f.seconds);                    // as telas recebem antes, e já disseram se o seguram
}
void GameEffects::follow(const Settings& s) {
    followed = s.changes();
    for (const auto& o : options()) set(o.field, s.yes(o.field));
}
void GameEffects::before(Game& game, float seconds) { for (const Effects::Notice& n : effects.before(seconds)) game.tell(n.event, n.with); }
void GameEffects::aim(Game& game) { effects.aim(game.camera); }
void GameEffects::draw(Game& game, int width, int height) { effects.draw(game.sprites, game.camera, width, height, art); }
}  // namespace atelie
