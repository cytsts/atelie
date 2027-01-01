// SPDX-License-Identifier: MIT
#include "atelie/process.h"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <string_view>
#include <utility>

namespace atelie {
constexpr size_t Most = size_t(1) << 20, Longest = size_t(1) << 16;  // de cada saída por vez, e de uma linha

std::unique_ptr<Process> Process::start(const std::vector<std::string>& command, std::string& why, const std::vector<std::string>& more) {
    std::vector<char*> words;
    for (const std::string& word : command) words.push_back(const_cast<char*>(word.c_str()));
    words.push_back(nullptr);
    std::vector<char*> around;
    for (const std::string& one : more) around.push_back(const_cast<char*>(one.c_str()));
    for (char** one = environ; one && *one; one++) {
        const std::string_view name = std::string_view(*one).substr(0, std::string_view(*one).find('='));
        if (std::none_of(more.begin(), more.end(), [&](const std::string& m) { return std::string_view(m).substr(0, m.find('=')) == name; })) around.push_back(*one);
    }
    around.push_back(nullptr);
    int ends[3][2] = {{-1, -1}, {-1, -1}, {-1, -1}};        // a saída, a de erro, e por onde se sabe que o programa não abriu
    const auto shut = [&] { for (auto& pair : ends) for (int& one : pair) if (one >= 0) ::close(std::exchange(one, -1)); };
    bool good = !command.empty();
    for (auto& pair : ends) good = good && !pipe2(pair, O_CLOEXEC);
    const int nothing = good ? open("/dev/null", O_RDONLY | O_CLOEXEC) : -1;
    const pid_t parent = getpid(), id = nothing >= 0 ? fork() : -1;
    if (id == 0) {                                          // daqui até o programa, só o que se pode chamar num filho de quem tem várias threads
        setpgid(0, 0), prctl(PR_SET_PDEATHSIG, SIGKILL);
        if (getppid() != parent) _exit(127);                // quem abriu já morreu
        sigset_t none;
        sigemptyset(&none), sigprocmask(SIG_SETMASK, &none, nullptr), ::signal(SIGPIPE, SIG_DFL);
        if (dup2(nothing, 0) >= 0 && dup2(ends[0][1], 1) >= 0 && dup2(ends[1][1], 2) >= 0) {
            for (int other = 3; other < 1024; other++) if (other != ends[2][1]) ::close(other);  // o que o motor abriu sem fechar para os filhos
            execve(words[0], words.data(), around.data());
        }
        const int wrong = errno;
        _exit(write(ends[2][1], &wrong, sizeof wrong) == sizeof wrong ? 127 : 126);
    }
    int wrong = id < 0 ? errno : 0;
    if (nothing >= 0) ::close(nothing);
    if (id > 0) {
        setpgid(id, id);                                    // dos dois lados: quem chegar primeiro
        ::close(std::exchange(ends[2][1], -1));
        while (::read(ends[2][0], &wrong, sizeof wrong) < 0 && errno == EINTR) {}
        if (wrong) waitpid(id, nullptr, 0);
    }
    if (id < 0 || wrong) return shut(), why = (command.empty() ? std::string("nenhum programa") : command[0]) + ": não abriu: " + std::strerror(wrong), nullptr;
    std::unique_ptr<Process> made(new Process);
    made->id = id;
    for (int i = 0; i < 2; i++) {
        made->pipes[i].from = std::exchange(ends[i][0], -1);
        fcntl(made->pipes[i].from, F_SETFL, O_NONBLOCK), fcntl(made->pipes[i].from, F_SETPIPE_SZ, int(Most));  // folga para o filho não esperar por um quadro
    }
    shut();
    return made;
}
Process::~Process() { stop(); }

std::vector<Process::Line> Process::read() {
    std::vector<Line> lines;
    reap();                                                 // antes de ler: o que ele disse até acabar já está nos canos
    for (Pipe& p : pipes) {
        char bytes[1 << 16];
        bool dry = false;
        for (size_t taken = 0; p.from >= 0 && !dry && taken < Most;) {
            const ssize_t n = ::read(p.from, bytes, sizeof bytes);
            if (n < 0 && errno == EINTR) continue;
            if (n > 0) { p.left.append(bytes, size_t(n)), taken += size_t(n); continue; }
            dry = true;
            if (n == 0 || errno != EAGAIN || ended) ::close(std::exchange(p.from, -1));  // acabado o programa, um neto que segura o cano não prende ninguém
        }
        size_t from = 0;
        for (size_t end; (end = p.left.find('\n', from)) != p.left.npos || p.left.size() - from > Longest;) {
            size_t cut = end == p.left.npos || end - from > Longest ? from + Longest : end;
            while (cut != end && cut > from + 1 && (p.left[cut] & 0xC0) == 0x80) cut--;  // nunca no meio de uma letra
            lines.push_back({p.left.substr(from, cut - from), &p == &pipes[1]});
            from = cut + (cut == end);
        }
        p.left.erase(0, from);
        if (p.from < 0 && !p.left.empty()) lines.push_back({std::exchange(p.left, {}), &p == &pipes[1]});
    }
    return lines;
}
void Process::reap() {
    int how = 0;
    if (ended || waitpid(id, &how, WNOHANG) != id) return;
    ended = true, code = WIFEXITED(how) ? WEXITSTATUS(how) : 0, signal = WIFSIGNALED(how) ? WTERMSIG(how) : 0;
    kill(-id, SIGKILL);                                     // o que ele abriu e deixou
}
bool Process::running() { return reap(), !ended || pipes[0].from >= 0 || pipes[1].from >= 0; }
void Process::stop() {
    reap();
    for (Pipe& p : pipes) if (p.from >= 0) ::close(std::exchange(p.from, -1));  // o que ainda vinha já não interessa
    if (ended) return;
    asked = true, kill(-id, SIGTERM);
    for (int i = 0; i < 30 && !ended; i++) poll(nullptr, 0, 10), reap();
    if (ended) return;
    kill(-id, SIGKILL);
    while (waitpid(id, nullptr, 0) < 0 && errno == EINTR) {}
    ended = true, signal = SIGKILL;
}
std::string Process::ending() const {
    if (!ended || well()) return "";
    if (asked) return "foi encerrado";
    return signal ? std::string("caiu: ") + strsignal(signal) : "saiu com o código " + std::to_string(code);
}
}  // namespace atelie
