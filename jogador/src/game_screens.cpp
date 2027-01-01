// SPDX-License-Identifier: MIT
#include "atelie/game_screens.h"

#include <algorithm>
#include <filesystem>

#include "atelie/image.h"
#include "atelie/screen_script.h"
#include "atelie/screen_view.h"

namespace atelie {
constexpr int FirstPicture = 1000;                          // no pincel, longe dos números da pasta dele
constexpr std::string_view Ending = ".tela.toml";

void fit_screens(Screens& screens, Brush& brush, const GameView& v) {
    const Region safe = v.safe.width > 0 ? Region{v.safe.x, v.safe.y, v.safe.width, v.safe.height} : Region{0, 0, float(v.width), float(v.height)};
    screens.space = screen_space(brush, safe, v.mm);
}

void GameScreens::offer(Game& game, std::vector<ScriptFunction>& list) {
    screens.words = [&game](const std::string& written) { return game.languages.say(written); };
    screens.figure = [this, &game](const std::string& file) { return picture(game, file); };
    for (ScriptFunction& f : screen_functions(screens)) list.push_back(std::move(f));
}
// As da cena que saiu já fecharam. O arquivo se lê de novo a cada cena: o que um script mudou numa tela não passa para a seguinte.
void GameScreens::open(Game& game) {
    if (std::exchange(project, game.opened()) != game.opened()) numbers.clear();  // a figura de mesmo nome, noutro projeto, é outra
    std::vector<std::string> names;
    std::error_code none;
    for (const auto& f : std::filesystem::directory_iterator(game.path("telas"), none)) if (const std::string name = f.path().filename().string(); name.ends_with(Ending)) names.push_back(name);
    std::sort(names.begin(), names.end());
    for (const std::string& name : names) {
        const std::string file = "telas/" + name;
        if (!game.inside(file)) continue;
        Flaws flaws;
        auto read = GameScreen::load(game.path(file), flaws);
        for (const Flaw& f : flaws) game.trouble(file + ": " + f.say());
        if (read) screens.put(name.substr(0, name.size() - Ending.size()), std::move(*read));
    }
}
std::optional<ScreenPicture> GameScreens::picture(Game& game, const std::string& file) {
    if (!brush) return std::nullopt;
    const auto [i, fresh] = numbers.try_emplace(file, -1);
    if (fresh && game.inside(file)) {
        const auto bytes = load_file(game.path(file));
        if (Pixels p = decode_image(bytes.data(), bytes.size(), 4); p.width) brush->set_picture(i->second = FirstPicture + int(numbers.size()), p.width, p.height, std::move(p.data));
        else game.trouble(file + ": não consegui abrir a imagem");
    }
    return i->second < 0 ? std::nullopt : std::optional(ScreenPicture{i->second});
}
void GameScreens::input(Game& game, GameFrame& f) {
    if (!f.view.brush) return;
    if (brush != f.view.brush) brush = f.view.brush, numbers.clear();
    if (of != &f.actions) of = &f.actions, keys.emplace(f.actions);
    const bool was = screens.grabs(), stopped = holds();    // a batida que fecha a tela ainda é dela
    brush->begin(f.view.width, f.view.height), fit_screens(screens, *brush, f.view);
    ScreenInput in = keys->read(screens, f.seconds, f.mouse);
    touched = !std::exchange(finger, in.finger.has_value()) && finger;
    if (f.taken) in = {.seconds = f.seconds, .lost = true};  // um módulo de cima já ficou com ela
    for (const ScreenEvent& e : screens.update(in)) if (!first || !first(game, e)) game.tell(Activated, {e.control, e.value, e.screen});
    if (was || screens.grabs()) f.taken = true;
    if (stopped || holds()) f.held = true;
    const float s = screens.space.scale;                    // sobre um botão do placar, o mouse é dele. O dedo que encosta ali já é, pelas ações
    if (f.mouse) for (const Region& r : screens.touch_areas()) if (Area{r.x * s, r.y * s, r.w * s, r.h * s}.has(*f.mouse)) { f.mouse.reset(); break; }
}
void GameScreens::paint(Game&, Brush& b, const GameView& v) { fit_screens(screens, b, v), draw_screens(b, screens); }
}  // namespace atelie
