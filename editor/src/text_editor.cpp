// SPDX-License-Identifier: MIT
#include "atelie/text_editor.h"

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <utility>

extern char** environ;
namespace atelie {
std::vector<std::string> TextEditor::words(const std::string& command, const std::string& file, int line, std::string& why) {
    std::vector<std::string> all;
    std::string word;
    bool some = false;
    char quote = 0;
    for (const char c : command) {
        if (quote) { if (c == quote) quote = 0; else word += c; }
        else if (c == '"' || c == '\'') quote = c, some = true;
        else if (c != ' ' && c != '\t') word += c, some = true;
        else if (some) all.push_back(std::exchange(word, {})), some = false;
    }
    if (quote) return why = "a aspa do comando não fecha", std::vector<std::string>{};
    if (some) all.push_back(word);
    if (all.empty()) return why = "falta o nome do programa", all;
    bool told = false;
    const std::string number = std::to_string(std::max(line, 1));
    for (std::string& w : all) {                            // de uma vez só: o nome do arquivo pode ter {linha} no meio
        std::string made;
        for (size_t i = 0; i < w.size();) {
            if (w.compare(i, 9, "{arquivo}") == 0) made += file, i += 9, told = true;
            else if (w.compare(i, 7, "{linha}") == 0) made += number, i += 7;
            else made += w[i++];
        }
        w = made;
    }
    if (!told) all.push_back(file);
    return all;
}
std::string TextEditor::open(const std::string& file, int line) {
    if (command.empty() && getenv("ATELIE_SEM_CAIXA")) return "escolha o editor de texto";  // nos testes, nenhuma janela abre
    std::string why;
    std::vector<std::string> all = words(command.empty() ? "xdg-open" : command, file, line, why);
    if (!why.empty()) return why;
    std::vector<char*> given;
    for (std::string& w : all) given.push_back(w.data());
    given.push_back(nullptr);
    posix_spawn_file_actions_t files;
    posix_spawnattr_t how;
    posix_spawn_file_actions_init(&files), posix_spawnattr_init(&how);
    posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDONLY, 0), posix_spawn_file_actions_addclosefrom_np(&files, 3);
    posix_spawnattr_setflags(&how, POSIX_SPAWN_SETSID);     // fechar o editor do Ateliê não leva o de texto junto
    pid_t process = 0;
    const int bad = posix_spawnp(&process, given[0], &files, &how, given.data(), environ);
    posix_spawn_file_actions_destroy(&files), posix_spawnattr_destroy(&how);
    if (bad) return "não consegui abrir " + all[0] + ": " + (bad == ENOENT ? "não há esse programa" : strerror(bad));
    running.push_back({process, all[0]});
    return {};
}
std::optional<std::string> TextEditor::failed() {
    std::optional<std::string> said;
    std::erase_if(running, [&](const Running& r) {
        int state = 0;
        if (waitpid(r.process, &state, WNOHANG) == 0) return false;
        if (WIFEXITED(state) && WEXITSTATUS(state)) said = r.name + " saiu com o erro " + std::to_string(WEXITSTATUS(state)) + ": confira o editor de texto escolhido";
        return true;
    });
    return said;
}
}  // namespace atelie
