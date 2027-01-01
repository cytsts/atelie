// SPDX-License-Identifier: MIT
// Joga um percurso gravado num projeto qualquer, só com números, sem placa nem janela, e escreve como acabou.
//   atelie_walk_test JOGO LETRA.ttf PERCURSO [--passos QUANTOS]    PERCURSO é o que o jogador grava com --gravar; "-" é nenhum. Depois dele, mais QUANTOS quadros sem apertar nada
// Escreve o que o jogo disse, com o número do quadro na frente, os defeitos, a cena em que parou e o resumo dela. As partidas e as opções ficam em XDG_DATA_HOME.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "atelie/game.h"
#include "atelie/image.h"
#include "atelie/sound.h"

using namespace atelie;

int main(int argc, char** argv) {
    if (argc != 4 && !(argc == 6 && std::string(argv[4]) == "--passos")) return fprintf(stderr, "uso: atelie_walk_test JOGO LETRA.ttf PERCURSO [--passos QUANTOS]\n"), 2;
    Brush brush;
    if (!brush.open({argv[2]})) return fprintf(stderr, "a letra não abriu\n"), 2;
    std::vector<Moment> list;
    std::string why;
    if (const std::string file = argv[3]; file != "-") {
        if (!std::filesystem::exists(file)) return fprintf(stderr, "%s: o percurso não abriu: não há esse arquivo\n", file.c_str()), 2;
        const auto bytes = load_file(file);
        if (!read_moments({bytes.begin(), bytes.end()}, list, why)) return fprintf(stderr, "%s: %s\n", argv[3], why.c_str()), 2;
    }
    Moment idle;
    idle.seconds = Game::Step, idle.width = 1280, idle.height = 720;
    if (argc == 6) list.insert(list.end(), size_t(std::max(0, atoi(argv[5]))), idle);

    Sound sound(Output::Memory);
    Game game(modules(sound));
    game.seed = 7, game.limits.wait = true, game.limits.steps = 800'000;      // mais apertado que o do jogador: é a folga que as demos têm de guardar
    size_t played = 0, where = 0;
    game.says = [&](const std::string& line) { printf("%zu %s\n", played, line.c_str()); };
    if (!game.open(std::filesystem::absolute(argv[1]).string(), why)) return fprintf(stderr, "%s\n", why.c_str()), 1;
    Actions actions;
    game.bind(actions);
    double slowest = 0;
    for (const Moment& m : list) {
        if (game.over) break;
        const auto start = std::chrono::steady_clock::now();
        actions.read(m);
        GameFrame frame{actions, {m.width, m.height, {}, m.mm, &brush}, m.step(), actions.cursor};
        game.update(frame), played++;
        const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        if (took > slowest) slowest = took, where = played;
    }
    for (const std::string& t : game.troubles) printf("DEFEITO: %s\n", t.c_str());
    printf("fim: %zu de %zu quadros, %s, em %s\n", played, list.size(), game.over ? "fechou o jogo" : "ainda aberto", game.playing().c_str());
    uint64_t sum = 1469598103934665603u;                    // FNV-1a da cena inteira: duas rodadas iguais dão o mesmo número
    for (const char c : game.scene().write()) sum = (sum ^ uint8_t(c)) * 1099511628211u;
    printf("cena: %016llx\n", static_cast<unsigned long long>(sum));
    fprintf(stderr, "o quadro mais lento: %.1f ms, o de número %zu\n", slowest, where);
    return game.troubles.empty() ? 0 : 1;
}
