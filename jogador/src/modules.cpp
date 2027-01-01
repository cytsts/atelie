// SPDX-License-Identifier: MIT
// Os módulos com que o jogador abre um projeto, e em que ordem: a partida, o som, a física, os efeitos, o mapa, as extensões do projeto, as telas e as opções.
#include "atelie/game_options.h"

#include <utility>

#include "atelie/game_effects.h"
#include "atelie/game_events.h"
#include "atelie/game_maps.h"
#include "atelie/sound_script.h"

namespace atelie {
// A partida: sortear e os outros, o relógio, e guardar e recuperar, na pasta da pessoa, ao lado das opções dela.
struct MatchModule : Module {
    Match match;
    std::unique_ptr<Saves> saves;
    SaveMore more;                                          // o que os eventos põem na partida
    size_t of = 0;                                          // de qual dos projetos que o jogo já abriu
    void offer(Game& game, std::vector<ScriptFunction>& list) override {
        if (std::exchange(of, game.opened()) != game.opened()) saves = std::make_unique<Saves>(person_folder(game.project.name)), match = Match(game.seed);  // uma vez por jogo: a cena seguinte continua os sorteios
        for (auto& all : {match_functions(match), save_functions(*saves, match, &more)}) list.insert(list.end(), all.begin(), all.end());
    }
    void before(Game&, float seconds) override { match.clock.step(double(seconds)); }
};

// O som: tocar e os outros, com o lugar em pontos da cena, e quem ouve no meio da câmera. Na troca de cena a música continua, e o resto se cala.
struct SoundModule : Module {
    static constexpr float Away = 5;                        // quantos metros para fora da tela fica quem ouve: o que passa pelo meio não pula de um lado para o outro
    Sound& sound;
    size_t of = 0;                                          // como em MatchModule
    explicit SoundModule(Sound& s) : sound(s) {}
    ~SoundModule() override { sound.stop_all(); }
    void offer(Game& game, std::vector<ScriptFunction>& list) override {
        if (std::exchange(of, game.opened()) != game.opened()) {
            if (game.opened() > 1) sound.stop_all(), sound.volumes({1, 1, 1, 1, 1});  // a música e o volume do projeto anterior não passam para este
            if (const auto v = game.project.fields.find("som.volume"); v != game.project.fields.end()) {
                const double* n = v->second.as<double>();
                if (n && *n >= 0 && *n <= 4) sound.volume(Bus::All, float(*n)); else game.trouble("projeto.toml: som.volume: é um número de 0 a 4");
            }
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
    // O volume que a pessoa escolheu multiplica o do jogo: já ao abrir, antes do primeiro som de um script, e a cada quadro, também com o jogo à espera.
    void open(Game& game) override { sound.person(person_volumes(game.settings)); }
    void input(Game& game, GameFrame&) override { sound.person(person_volumes(game.settings)); }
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
    auto match = std::make_unique<MatchModule>();
    auto screens = std::make_unique<GameScreens>();
    auto options = std::make_unique<GameOptions>(*screens);
    auto effects = std::make_unique<GameEffects>();
    auto maps = std::make_unique<GameMaps>(*effects);
    auto events = std::make_unique<GameEvents>(*screens, match->match, match->more, *maps);
    list.push_back(std::move(match));                       // a partida, antes de todos: o relógio já está no passo de agora quando os outros andam
    list.push_back(std::make_unique<SoundModule>(sound));   // o som recebe a entrada depois das opções, e o volume que a pessoa muda vale no mesmo quadro
    list.push_back(physics());                              // a física: o script já disse o que o personagem quer, e ela escreve na cena onde cada um ficou
    list.push_back(std::move(effects));                     // os efeitos, depois da física: a chuva, a poeira e o escuro andam com cada peça já no lugar, e se desenham por baixo das telas
    list.push_back(std::move(events));                      // os eventos sem código, depois de quem toca, treme e guarda: eles chamam os outros. Recebem a entrada depois das telas
    list.push_back(std::move(maps));                        // o mapa no script e a viagem, depois dos efeitos e da partida: é com eles que escurece e que sorteia. E depois dos eventos: a viagem que um pede acontece no mesmo passo
    list.push_back(extensions());                           // as do projeto, depois de tudo o que elas usam, e por baixo das telas
    list.push_back(std::move(screens));                     // as telas, por cima do jogo: pintam por último e pegam a entrada antes dele
    list.push_back(std::move(options));                     // as opções, depois delas: a tecla que se está escolhendo não pode acionar um botão
    return list;
}
}  // namespace atelie
