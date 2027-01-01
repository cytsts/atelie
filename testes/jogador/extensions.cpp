// SPDX-License-Identifier: MIT
// Abre um projeto com todos os módulos, dá tantos passos e pinta dois quadros e conta o que os scripts disseram e o que deu errado: PASTA PASSOS LETRA [VEZES]. Com VEZES, abre de novo tantas vezes e diz quantas bibliotecas ficaram na memória. Quem o usa é extensions.py.
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "atelie/game.h"
#include "atelie/sound.h"

using namespace atelie;

int main(int argc, char** argv) {
    if (argc != 4 && argc != 5) return 2;
    Sound quiet(Output::Memory);
    Game game(modules(quiet));
    game.seed = 7, game.limits.wait = true;
    game.says = [](const std::string& line) { printf("disse %s\n", line.c_str()); };
    std::string why;
    if (!game.open(argv[1], why)) return printf("não abriu: %s\n", why.c_str()), 1;
    for (int i = std::atoi(argv[2]); i > 0; i--) game.step();
    Brush brush;
    if (!brush.open({argv[3]})) return 2;
    Actions actions;
    game.bind(actions), game.show(640, 360);
    for (const bool tab : {false, true}) {                  // dois quadros sem passo, o segundo com a tecla Tab
        Moment m;
        m.width = 640, m.height = 360;
        if (tab) m.held.push_back(K_TAB);
        actions.read(m);
        const GameView view{640, 360, {}, 96 / 25.4f, &brush};
        GameFrame frame{actions, view};
        game.update(frame), brush.begin(640, 360), game.paint(brush, view);
        printf("pintou %s\n", brush.quads.empty() ? "nada" : "algo");
    }
    for (const std::string& t : game.troubles) printf("defeito %s\n", t.c_str());
    if (argc == 5) {
        for (int i = std::atoi(argv[4]); i > 0; i--) if (!game.open(argv[1], why)) return printf("não abriu: %s\n", why.c_str()), 1;
        int held = 0;
        std::error_code none;
        for (const auto& file : std::filesystem::directory_iterator("/proc/self/fd")) held += std::filesystem::read_symlink(file, none).string().starts_with("/memfd:");
        printf("bibliotecas na memória: %d\n", held);
    }
    game.close();
    return 0;
}
