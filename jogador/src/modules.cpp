// SPDX-License-Identifier: MIT
#include "atelie/game_options.h"

#include <cstdlib>
#include <utility>

#include "atelie/sound_script.h"

namespace atelie {
// A partida: sortear e os outros, o relógio, e guardar e recuperar, na pasta de dados da pessoa.
struct MatchModule : Module {
    Match match;
    std::unique_ptr<Saves> saves;
    static std::string folder(const std::string& name) {
        const char *data = std::getenv("XDG_DATA_HOME"), *home = std::getenv("HOME");
        std::string s = data && *data == '/' ? data : std::string(home ? home : ".") + "/.local/share";
        s += "/atelie/";
        for (const char c : name) s += uint8_t(c) >= 0x80 || std::isalnum(uint8_t(c)) ? c : '-';
        return s;
    }
    void offer(Game& game, std::vector<ScriptFunction>& list) override {
        if (!saves) saves = std::make_unique<Saves>(folder(game.project.name)), match.sow(game.seed);  // uma vez por jogo: a cena seguinte continua os sorteios
        for (auto& all : {match_functions(match), save_functions(*saves, match)}) list.insert(list.end(), all.begin(), all.end());
    }
    void before(Game&, float seconds) override { match.clock.step(double(seconds)); }
};

// O som: tocar e os outros, com o lugar em pontos da cena, e quem ouve no meio da câmera. Na troca de cena a música continua, e o resto se cala.
struct SoundModule : Module {
    static constexpr float Away = 5;                        // quantos metros para fora da tela fica quem ouve: o que passa pelo meio não pula de um lado para o outro
    Sound& sound;
    bool begun = false;
    explicit SoundModule(Sound& s) : sound(s) {}
    ~SoundModule() override { sound.stop_all(); }
    void offer(Game& game, std::vector<ScriptFunction>& list) override {
        if (const auto v = game.project.fields.find("som.volume"); !std::exchange(begun, true) && v != game.project.fields.end()) {
            const double* n = v->second.as<double>();
            if (n && *n >= 0 && *n <= 4) sound.volume(Bus::All, float(*n)); else game.trouble("projeto.toml: som.volume: é um número de 0 a 4");
        }
        for (ScriptFunction f : sound_functions(game.editor(), sound, game.path("."))) {
            if (f.name == "tocar") f.run = [&game, run = f.run](const Arguments& with) {
                const auto at = with.find("em");
                const auto* points = at == with.end() ? nullptr : at->second.as<Value::Numbers>();
                if (!points || points->size() < 2) return run(with);
                Value::Numbers metres = *points;
                for (double& n : metres) n /= double(game.project.points_per_metre);
                metres[1] = -metres[1];                     // na cena, y cresce para baixo; no som, para cima
                Arguments placed = with;
                placed.insert_or_assign("em", Value(std::move(metres)));
                return run(placed);
            };
            list.push_back(std::move(f));
        }
    }
    void step(Game& game, float seconds) override {
        const Vec2 at = game.camera.at;
        const float metre = game.project.points_per_metre;
        sound.listen({at.x / metre, -at.y / metre, Away}, {0, 0, -1}, {0, 1, 0});
        sound.mix(double(seconds));                         // só faz alguma coisa na memória: sem placa de som, é o passo que anda o tempo
    }
    void close(Game&) override { sound.stop_all(.02f, false); }
};

// Cada módulo entra aqui com uma linha, como `list.push_back(std::make_unique<Pause>());`, e com a biblioteca dele no CMakeLists.txt desta pasta.
// A ordem é a dos passos e a do desenho: o de baixo anda depois, pinta por cima e recebe a entrada antes.
std::vector<std::unique_ptr<Module>> modules(Sound& sound) {
    std::vector<std::unique_ptr<Module>> list;
    list.push_back(std::make_unique<MatchModule>());        // a partida, antes de todos: o relógio já está no passo de agora quando os outros andam
    list.push_back(std::make_unique<SoundModule>(sound));   // o som recebe a entrada depois das opções, e o volume que a pessoa muda vale no mesmo quadro
    list.push_back(physics());                              // a física: o script já disse o que o personagem quer, e ela escreve na cena onde cada um ficou
    // Aqui entram os movimentos e efeitos: seguem a peça já no lugar que a física deu, e se pintam por baixo das telas.
    auto screens = std::make_unique<GameScreens>();
    auto options = std::make_unique<GameOptions>(*screens);
    list.push_back(std::move(screens));                     // as telas, por cima do jogo: pintam por último e pegam a entrada antes dele
    list.push_back(std::move(options));                     // as opções, depois delas: a tecla que se está escolhendo não pode acionar um botão
    return list;
}
}  // namespace atelie
