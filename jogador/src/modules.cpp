// SPDX-License-Identifier: MIT
#include "atelie/game.h"

#include <cstdlib>

namespace atelie {
// A partida: sortear e os outros, o relógio, e guardar e recuperar, na pasta de dados da pessoa.
struct Play : Module {
    std::unique_ptr<Saves> saves;
    static std::string folder(const std::string& name) {
        const char *data = std::getenv("XDG_DATA_HOME"), *home = std::getenv("HOME");
        std::string s = data && *data == '/' ? data : std::string(home ? home : ".") + "/.local/share";
        s += "/atelie/";
        for (const char c : name) s += uint8_t(c) >= 0x80 || std::isalnum(uint8_t(c)) ? c : '-';
        return s;
    }
    void offer(Game& game, std::vector<ScriptFunction>& list) override {
        if (!saves) saves = std::make_unique<Saves>(folder(game.project.name));
        for (auto& all : {match_functions(game.match), save_functions(*saves, game.match)}) for (ScriptFunction f : all) {
            f.run = [run = f.run, name = f.name.size() + 2](const Arguments& with) { ScriptReply r = run(with); r.wrong.erase(0, name); return r; };  // o nome da função o jogo põe
            list.push_back(std::move(f));
        }
    }
    void step(Game& game, float seconds) override { game.match.clock.step(double(seconds)); }
};

// Cada módulo entra aqui com uma linha, como `list.push_back(std::make_unique<Sound>());`, e com a biblioteca dele no CMakeLists.txt desta pasta.
// A ordem é a dos passos e a do desenho: o de baixo anda depois, pinta por cima e recebe a entrada antes.
std::vector<std::unique_ptr<Module>> modules() {
    std::vector<std::unique_ptr<Module>> list;
    list.push_back(std::make_unique<Play>());
    return list;
}
}  // namespace atelie
