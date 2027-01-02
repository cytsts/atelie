// SPDX-License-Identifier: MIT
#include "atelie/export_desk.h"

#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <sstream>

namespace atelie {
namespace fs = std::filesystem;

static fs::path in_path(const std::string& name) {          // só pastas inteiras: a em que se está não conta
    const char* held = getenv("PATH");
    std::istringstream all(held ? held : "/usr/bin:/bin");
    for (std::string one; std::getline(all, one, ':');) if (one.starts_with('/') && !access((one + "/" + name).c_str(), X_OK)) return fs::path(one) / name;
    return {};
}
fs::path find_script(const fs::path& from, const std::string& name) {
    std::error_code none;
    fs::path at = fs::weakly_canonical(from, none);
    for (int i = 0; i < 4 && !at.empty(); i++, at = at.parent_path()) if (const fs::path one = at / "ferramentas" / name; fs::is_regular_file(one, none)) return one;
    return {};
}
std::vector<std::string> python_command(const fs::path& script, std::string& why) {
    const fs::path python = in_path("python3");
    if (script.empty()) return why = "Falta a pasta ferramentas do Ateliê, com o programa que faz isto.", std::vector<std::string>{};
    if (python.empty()) return why = "Falta o Python: instale o python3.", std::vector<std::string>{};
    return {python.string(), "-B", "-u", script.string()};
}
void ExportDesk::start() {
    if (busy()) return;
    lacks.clear(), said.clear(), trouble.clear(), made.clear(), message.clear(), refused = true;
    std::error_code none;
    if (project.empty() || !fs::is_regular_file(project / "projeto.toml", none)) { message = "Falta o projeto.toml na pasta do jogo."; return; }
    std::vector<std::string> command = python_command(script, message);
    if (command.empty()) return;
    if (!program.empty()) command.push_back(program.string());  // o jogador deste editor, e não um de outra compilação
    command.insert(command.end(), {project.string(), "--tipo", kind});
    if (!out.empty()) command.insert(command.end(), {"--para", out.string()});
    if (!(process = Process::start(command, message, {"PYTHONIOENCODING=utf-8"}))) return;
    since = std::chrono::steady_clock::now(), refused = false, message = "Montando o pacote…";
}
void ExportDesk::stop() { if (process) process.reset(), message = "Parado: nenhum pacote foi feito.", refused = true; }
bool ExportDesk::update() {
    if (!process) return false;
    for (const Process::Line& l : process->read()) {
        constexpr std::string_view Warns = "aviso: ", Fails = "erro: ", Data = "dados/";
        const bool fails = l.text.starts_with(Fails);
        if (!fails && !l.text.starts_with(Warns)) {
            if (l.error) { if (!l.text.empty()) trouble = l.text; }  // de um defeito do Python, a última linha é a que diz qual
            else if (l.text.starts_with('/') && made.empty()) made = l.text;
            else if (!l.text.empty()) said.push_back(l.text.substr(std::min(l.text.find_first_not_of(' '), l.text.size())));
            continue;
        }
        Lack one{l.text.substr(fails ? Fails.size() : Warns.size()), "", fails};
        if (const size_t end = one.text.find(" não tem ficha"); end != one.text.npos && one.text.starts_with(Data)) one.file = one.text.substr(Data.size(), end - Data.size());
        lacks.push_back(std::move(one));
    }
    if (process->running()) {
        const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - since).count();
        return message = "Montando o pacote… " + std::to_string(seconds) + " s", true;
    }
    const bool well = process->well() && !made.empty();
    const std::string how = process->ending();
    process.reset(), refused = !well;
    if (well) {
        message = "Pronto: " + made.string() + (lacks.empty() ? "" : lacks.size() == 1 ? ". Há um aviso" : ". Há " + std::to_string(lacks.size()) + " avisos");
        if (open_folder) open_folder(made.parent_path());
    } else {
        made.clear();
        message = !lacks.empty() && lacks.back().wrong ? "Não saiu: " + lacks.back().text : "Não saiu: o exportar " + (how.empty() ? "não disse onde pôs o pacote" : how) + (trouble.empty() ? "" : ": " + trouble);
    }
    return true;
}

void open_outside(const fs::path& folder) {
    const std::string opener = in_path("xdg-open").string(), what = folder.string();
    if (opener.empty() || !folder.is_absolute()) return;
    char* words[] = {const_cast<char*>(opener.c_str()), const_cast<char*>(what.c_str()), nullptr};
    const pid_t id = fork();                                // o filho abre um neto e acaba: o neto fica com o sistema
    if (id == 0) {
        setsid();
        if (fork()) _exit(0);
        sigset_t none;
        sigemptyset(&none), sigprocmask(SIG_SETMASK, &none, nullptr), ::signal(SIGPIPE, SIG_DFL);
        if (const int nothing = open("/dev/null", O_RDWR); nothing >= 0) for (int i = 0; i < 3; i++) dup2(nothing, i);
        for (int other = 3; other < 1024; other++) ::close(other);
        execv(words[0], words);
        _exit(127);
    }
    while (id > 0 && waitpid(id, nullptr, 0) < 0 && errno == EINTR) {}
}
}  // namespace atelie
