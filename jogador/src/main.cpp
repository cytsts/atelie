// SPDX-License-Identifier: MIT
// O jogador: abre a pasta de um projeto 2D e roda o jogo, na janela ou sem ela.
//   jogador PASTA                                             abre a janela
//   jogador PASTA --nivel celular|medio|alto                  a qualidade; sem isto, a que a placa pede
//   jogador PASTA --semente NÚMERO                            a mesma partida toda vez, para teste; sem isto, outra a cada vez
//   jogador PASTA --sem-janela [O QUE FAZER...]               na ordem: --segura AÇÃO, --solta AÇÃO, --passos QUANTOS e --foto ARQUIVO.png
//                                                             --repetir PERCURSO joga o que --gravar PERCURSO guardou, na janela ou aqui
//   jogador PASTA --depurar PORTA|SOQUETE                     espera um depurador, que entra com a senha de ATELIE_DEPURAR_SENHA: docs/scripts.md
//   jogador PASTA --registro                                  cada aviso e cada coisa dita sai numa linha para outro programa ler: docs/jogar.md
//   jogador PASTA --cena CENA                                 começa nesta cena, e não na do projeto
//   jogador PASTA --mudo                                      sem som
//   jogador PASTA --guardar-em PASTA                          as partidas e as opções ficam aqui, longe das de quem joga
//   jogador PASTA --atalhos-de PROJETO                        PASTA é feita de atalhos para PROJETO: é como o editor joga o que ainda não gravou
//   jogador PASTA --ensaio ARQUIVO.png [O QUE FAZER...]       faz o mesmo na janela, guarda como ela aparece e fecha
#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <string>
#include <utility>

#include "atelie/game_trial.h"                               // antes dos da placa: o X11 deles faz de None um número
#include "atelie/brush_renderer.h"
#include "atelie/debugger.h"
#include "atelie/log_line.h"
#include "atelie/map_tree.h"
#include "atelie/program.h"
#include "atelie/sound.h"
#include "atelie/sprite_renderer.h"

using namespace atelie;
namespace {
struct Order { std::string what, with; };                   // um item de O QUE FAZER
static bool input(std::string_view name) { for (const char* one : Game::Inputs) if (name == one) return true; return name == "pausa"; }  // que não é das que o script lê: é o Esc

class Player : public Program {
public:
    explicit Player(Output output) : sound(output) {}
    Sound sound;                                            // antes do jogo, e acaba depois dele
    GameEvents* events = nullptr;                           // o do jogo, para a tela de provas
    Game game{with_events(modules(sound))};
    std::optional<GameTrial> trial;                         // só na janela, e só ao lado da compilação: docs/eventos.md
    std::vector<Order> orders;
    std::string rehearsal, level;                           // `level`: o último nível das opções que se seguiu
    std::string record;                                     // sem janela, onde gravar o que `--passos` joga; com ela, quem grava é o programa

    Debugger* debugger = nullptr;                           // só com --depurar
    bool registry = false;                                  // --registro
    static void write(const LogLine& l) { printf("%s\n", l.write().c_str()), fflush(stdout); }

    bool rest() {                                           // o script está parado: a imagem fica como estava, e a janela atende
        if (!std::exchange(resting, true)) hush();
        return breathe();
    }
    void awake() { if (std::exchange(resting, false)) hush(); }
    void background(bool gone) override { outside = gone, hush(); }  // no celular, outro aplicativo ficou na frente
    void hush() { sound.hold(resting || outside); }
    bool open() override {
        if (!brush.open({"Fonts/NotoSans-Regular.ttf"})) return fail("Falta a letra NotoSans-Regular.ttf ao lado do programa.");
        on_gpu.open(renderer, queue), words.open(renderer, brush);
        game.bind(actions), actions.bind(Fullscreen, {K_F11});
        if (std::error_code none; has_window() && rehearsal.empty() && events && std::filesystem::is_regular_file(program_folder() / GameTrial::Permit, none)) trial.emplace(game, *events);
        return true;
    }
    void close() override { game.close(), words.close(), on_gpu.close(); }
    void add_shaders() override { on_gpu.add_shaders(), words.add_shaders(); }
    void remove_shaders() override { words.remove_shaders(), on_gpu.remove_shaders(); }
    void add_targets(int w, int h) override { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "imagem pronta"), drawn = false; }
    void remove_targets() override { release(renderer, image); }
    void add_pipelines() override { on_gpu.add_pipelines(), words.add_pipelines(); }
    void remove_pipelines() override { words.remove_pipelines(), on_gpu.remove_pipelines(); }

    void update(float dt) override {
        if (!rehearsal.empty()) {
            if (!std::exchange(followed, true)) for (const Order& o : orders) follow(o);
            if ((waited += dt) > 1 && !asked) photograph_window(rehearsal), asked = true;
            if (waited > 1.5f) quit();
            return prepare();
        }
        attend();
        if (game.over) return prepare(), quit();            // o script fechou o jogo já no começo da primeira cena
        if (trial && trial->open()) return trial->update(actions, view(), dt), off_record = trial->open(), prepare();  // o jogo não vê este quadro, e o percurso também não
        if (actions.pressed(Fullscreen)) game.settings.set("video.cheia", !fullscreen());
        GameFrame now{actions, view(), dt, actions.cursor};
        game.update(now), awake(), obey(), prepare();
        if (trial) trial->watch(actions), off_record = trial->open();
        if (game.over) quit();
    }
    // Monta o quadro e sobe as imagens que ele pede. Fora do desenho: é onde a placa aceita imagem nova.
    void prepare() {
        game.show(scene_width(), scene_height());           // do tamanho da tela em todo nível: o jogo 2D não pede a cena menor, e a pixel art não se amplia
        game.upload(on_gpu);
        game.sprites.arrange(game.camera, on_gpu.sheets, scene_width(), scene_height());
        for (; told < game.troubles.size(); told++) if (!registry) fprintf(stderr, "%s\n", game.troubles[told].c_str());
    }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        kept = std::exchange(drawn, true) && resting;
        if (kept) return image;                             // com o que se pintou por cima e tudo
        transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
        on_gpu.draw(cmd, frame, game.sprites, scene_width(), scene_height());
        unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}});
        return image;
    }
    void draw_on_top(Cmd* cmd, int frame) override {        // o que os módulos pintam e os avisos: no tamanho da tela, nunca borram
        brush.begin(width(), height());
        if (kept) return;
        if (resting) return words.draw(cmd, frame, brush, width(), height());  // mudou de tamanho: o que já estava pintado, sem perguntar nada a um jogo que está no meio de um passo
        game.paint(brush, view());
        if (trial) trial->paint(brush, view());
        if (has_window()) for (size_t i = 0; i < std::min<size_t>(game.troubles.size(), 8); i++) brush.text(game.troubles[i], hex(0xFFD0C0), 30, 24 + float(i) * 34, 24, Face::Body, Align::Left, true);
        words.draw(cmd, frame, brush, width(), height());
    }
    int check(const std::vector<std::string>&) override {
        int errors = 0;
        if (!record.empty()) { tape.open(record), tape << MomentsHeader; if (!tape) fprintf(stderr, "Não consegui gravar em %s\n", record.c_str()), errors++; }
        for (const Order& o : orders) {
            if (o.what == "--repetir") errors += !replay(o.with); else follow(o);
            if (o.what != "--foto") continue;
            prepare(), render();
            if (!save_photo(o.with)) fprintf(stderr, "A foto não saiu: %s\n", o.with.c_str()), errors++;
        }
        prepare();
        return errors + int(game.troubles.size());
    }

private:
    std::vector<std::unique_ptr<Module>> with_events(std::vector<std::unique_ptr<Module>> list) { for (const auto& m : list) if (auto* e = dynamic_cast<GameEvents*>(m.get())) events = e; return list; }
    enum { Fullscreen = Game::Pause + 1 };
    GameView view() { return {width(), height(), safe_area(), rehearsal.empty() ? actions.mm : Moment{}.mm, &brush, quality.level}; }  // o ensaio tem a medida de quando não há janela, para a foto sair igual em qualquer monitor
    void obey() {                                           // a imagem que a pessoa escolheu nas opções, sem reabrir
        if (game.settings.yes("video.cheia") != fullscreen()) toggle_fullscreen();
        set_vsync(game.settings.yes("video.sincronia"));
        if (const std::string now = game.settings.text("video.nivel"); now != std::exchange(level, now)) if (Level l; read_level(now, l)) set_level(l);
    }
    void attend() { if (debugger) debugger->look(); }
    void follow(const Order& o) {
        if (o.what == "--segura") down.insert(o.with), game.hold(o.with, 1);
        else if (o.what == "--solta") down.erase(o.with), game.hold(o.with, 0);
        else if (o.what == "--passos") for (int i = std::stoi(o.with); i > 0 && !game.over; i--) {  // pelo mesmo caminho da janela, como se a tecla estivesse apertada: os módulos também veem
            Moment m;
            m.seconds = Game::Step, m.width = width(), m.height = height();
            for (size_t k = 0; k < std::size(Game::Inputs); k++) if (down.contains(Game::Inputs[k])) m.held.push_back(game.origins[k][0].input);
            if (down.contains("pausa")) m.held.push_back(K_ESCAPE);
            if (tape.is_open()) tape << write_moment(m, last), last = m;
            actions.read(m);
            GameFrame now{actions, view(), Game::Step};
            attend(), game.update(now), awake();
        }
    }
    std::ofstream tape;
    Moment last;                                            // o último que foi para ela
    std::set<std::string> down;                             // as ações que O QUE FAZER segura
    SpriteRenderer on_gpu;
    Brush brush;
    BrushRenderer words;
    RenderTarget* image = nullptr;
    size_t told = 0;
    float waited = 0;
    bool asked = false, followed = false;
    bool resting = false, outside = false, drawn = false, kept = false;  // o script está parado; o programa saiu da frente; `image` tem um quadro inteiro; e é ele que se mostra de novo
};
int usage(const std::string& why) {
    fprintf(stderr, "%s\nuso: jogador PASTA [--tela LARGURAxALTURA] [--nivel celular|medio|alto] [--recorte ESQUERDA,CIMA,DIREITA,BAIXO] [--semente NÚMERO] [--depurar PORTA|SOQUETE]\n     jogador PASTA --sem-janela [--segura AÇÃO] [--solta AÇÃO] [--passos QUANTOS] [--foto ARQUIVO.png] [--repetir PERCURSO] ... [--gravar PERCURSO]\n     jogador PASTA --ensaio ARQUIVO.png [--segura AÇÃO] [--passos QUANTOS] ...\nas ações são", why.c_str());
    for (const char* name : Game::Inputs) fprintf(stderr, " %s", name);
    return fprintf(stderr, " pausa\n"), 2;
}
}  // namespace

int main(int argc, char** argv) {
    Options first, options;
    std::string folder, debug, original;
    const auto rest = read_options(argc, argv, first);
    const bool quiet = first.headless || std::find(rest.begin(), rest.end(), "--ensaio") != rest.end();  // é teste: nada se ouve, e duas voltas dão o mesmo
    const bool mute = quiet || std::find(rest.begin(), rest.end(), "--mudo") != rest.end();
    static Player player(mute ? Output::Memory : Output::Speaker);
    for (size_t i = 0; i < rest.size(); i++) {
        const std::string& a = rest[i];
        if (a == "--registro") { player.registry = true; continue; }
        if (a == "--mudo") continue;
        if (!a.starts_with("--")) { if (!folder.empty()) return usage("só cabe uma pasta: " + folder + " ou " + a); folder = a; continue; }
        if (a != "--segura" && a != "--solta" && a != "--passos" && a != "--foto" && a != "--repetir" && a != "--ensaio" && a != "--semente" && a != "--depurar" && a != "--cena" && a != "--guardar-em" && a != "--atalhos-de") return usage("não conheço " + a);
        if (i + 1 == rest.size()) return usage("falta o que vem depois de " + a);
        std::string with = rest[++i];
        if ((a == "--segura" || a == "--solta") && !input(with)) return usage("não há a ação " + with);
        if (a == "--passos" && (with.empty() || with.size() > 7 || with.find_first_not_of("0123456789") != with.npos)) return usage("--passos pede um número inteiro");
        if (a == "--depurar") { debug = with; continue; }
        if (a == "--cena") { player.game.first = with; continue; }
        if (a == "--guardar-em") { setenv("XDG_DATA_HOME", std::filesystem::absolute(with).c_str(), 1); continue; }
        if (a == "--atalhos-de") { original = with; continue; }
        if (a == "--semente") {
            const auto [end, wrong] = std::from_chars(with.data(), with.data() + with.size(), player.game.seed);
            if (wrong != std::errc() || end != with.data() + with.size()) return usage("--semente pede um número inteiro, de 0 a 18446744073709551615");
            continue;
        }
        if (a == "--foto" || a == "--ensaio" || a == "--repetir") with = std::filesystem::absolute(with).string();
        if (a == "--ensaio") player.rehearsal = with; else player.orders.push_back({a, with});
    }
    if (folder.empty()) return usage("falta a pasta do projeto");
    if (!original.empty()) plays_copy_of(folder, original);
    if (player.registry && !debug.empty()) return usage("--registro e --depurar não vão juntos: o depurador já recebe tudo");
    if (player.registry) {
        player.game.says = [](const std::string& said) { const ScriptPlace at = player.game.place(); Player::write({LogLine::Said, said, at.file, at.line}); };
        player.game.warns = [](const std::string& what, const ScriptPlace& at, bool fell) { LogLine l{fell ? LogLine::Error : LogLine::Warning, what, at.file, at.line}; l.find_place(), Player::write(l); };
    }
    if (!first.headless && player.rehearsal.empty() && !player.orders.empty()) return usage(player.orders[0].what + " só vale com --sem-janela ou --ensaio");
    if (!first.headless) for (const Order& o : player.orders) if (o.what == "--repetir") return usage("--repetir só vale com --sem-janela");
    if (first.headless) player.record = first.record;
    player.game.limits.wait = quiet;                 // a conta ao lado chega sempre no passo seguinte
    std::string why;
    std::unique_ptr<Debugger> debugger;
    if (!debug.empty()) {
        const char* password = getenv("ATELIE_DEPURAR_SENHA");  // e não na linha de comando, que os outros usuários da máquina leem
        debugger = std::make_unique<Debugger>(player.game, std::filesystem::absolute(folder).string());
        if (!debugger->listen(debug, password ? password : "", why)) return usage("--depurar: " + why + (password ? "" : ". Ponha-a em ATELIE_DEPURAR_SENHA"));
        unsetenv("ATELIE_DEPURAR_SENHA");
        fprintf(stderr, "Depurador: esperando em %s\n", debugger->address.c_str());
        player.debugger = debugger.get(), debugger->wait();
        debugger->idle = [] { return player.rest(); };
    }
    if (!player.game.open(std::filesystem::absolute(folder).string(), why)) {
        if (player.registry) { LogLine l{LogLine::Error, "O jogo não abriu. " + why, "", 0}, place{LogLine::Error, why, "", 0}; place.find_place(), l.file = place.file, l.line = place.line, Player::write(l); }
        else fprintf(stderr, "%s\n", why.c_str());
        if (debugger) debugger->finish(1);
        return 1;
    }
    player.awake();
    player.level = player.game.settings.text("video.nivel");  // --nivel vale mais que o guardado, só desta vez
    if (Level l; !first.level && read_level(player.level, l)) options.level = l;
    options.vsync = player.game.settings.yes("video.sincronia"), options.name = player.game.project.name, options.width = player.game.project.width, options.height = player.game.project.height;
    read_options(argc, argv, options);                      // --tela vale mais que o projeto
    const int code = run(argc, argv, player, options);
    if (debugger) debugger->finish(code);
    return code;
}
