// SPDX-License-Identifier: MIT
#include "atelie/sidecar.h"

#include <chrono>
#include <csignal>
#include <cstring>
#include <cstdio>
#include <fstream>
#include <sstream>

#include <fcntl.h>
#include <poll.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "atelie/mesh_block.h"

extern char** environ;

namespace atelie {
using Clock = std::chrono::steady_clock;
constexpr size_t Digits = 8;                                // os algarismos do teto de uma mensagem
constexpr int Inherited = 3;                                // o número com que o programa recebe o canal
constexpr int NotOpened = 127;                              // o código de quem não conseguiu virar o programa, como no sh
constexpr size_t MostHanded = 253;                          // quantos descritores o Linux deixa mandar de uma vez (SCM_MAX_FD)

static std::string plain(double v) { return Value(v).write(); }
static Clock::time_point after(double seconds) { return Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(std::max(seconds, 0.))); }
static int left_ms(Clock::time_point end) {                 // para o poll: zero quando o tempo acabou
    const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(end - Clock::now()).count();
    return left <= 0 ? 0 : int(std::min<long long>(left + 1, 1 << 30));
}

// ---- o canal ----
std::string wire::pack(std::string_view body) { return std::to_string(body.size()) + "\n" + std::string(body); }
std::optional<std::string> wire::unpack(std::string& buffer, bool& broken) {
    const size_t end = buffer.find('\n');
    const std::string_view head(buffer.data(), std::min(end, buffer.size()));
    broken = head.size() > Digits || !std::all_of(head.begin(), head.end(), [](char c) { return c >= '0' && c <= '9'; }) || (head.empty() && end != buffer.npos);
    if (broken || end == buffer.npos) return std::nullopt;
    const size_t size = std::stoul(std::string(head));
    broken = size > Most;
    if (broken || buffer.size() - end - 1 < size) return std::nullopt;
    std::string body = buffer.substr(end + 1, size);
    buffer.erase(0, end + 1 + size);
    return body;
}
std::string wire::request(std::string_view script, std::string_view file, const Values& values) {
    std::string measures, name(file.empty() ? "script" : file);
    std::replace(name.begin(), name.end(), '\n', ' ');      // o nome vai na primeira linha, que acaba na quebra
    for (const auto& [id, value] : values) {                // TOML, como no contrato: quem lê do outro lado não precisa de um leitor nosso
        const bool bare = !id.empty() && std::all_of(id.begin(), id.end(), [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-'; });
        measures += (bare ? id : Value(id).write()) + " = " + value.write() + "\n";
    }
    return "rodar " + std::to_string(measures.size()) + " " + name + "\n" + measures + std::string(script);
}

// Falso se o tempo acabou ou o canal fechou; `closed` diz qual dos dois.
static bool send_all(int fd, const std::string& data, Clock::time_point end, bool& closed) {
    closed = false;
    for (size_t sent = 0; sent < data.size();) {
        const ssize_t put = ::send(fd, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
        if (put > 0) sent += size_t(put);
        else if (errno == EAGAIN || errno == EWOULDBLOCK) {  // o outro lado ainda não leu o que já foi
            pollfd watched{fd, POLLOUT, 0};
            if (poll(&watched, 1, left_ms(end)) == 0) return false;
        } else if (errno != EINTR) return !(closed = true);
    }
    return true;
}
// Lê o que houver no canal. Os descritores que vieram junto (SCM_RIGHTS) vão para `handed`, já marcados para não passarem a outro programa:
// são de quem chamou, que os fecha. Há sempre lugar para todos os que cabem numa remessa, e nenhum se perde sem ser fechado.
static ssize_t read_some(int fd, char* part, size_t size, std::vector<int>& handed) {
    alignas(cmsghdr) char beside[CMSG_SPACE(sizeof(int) * MostHanded)];
    iovec into{part, size};
    msghdr message{};
    message.msg_iov = &into, message.msg_iovlen = 1, message.msg_control = beside, message.msg_controllen = sizeof beside;
    const ssize_t got = recvmsg(fd, &message, MSG_CMSG_CLOEXEC);
    if (got < 0) return got;
    for (cmsghdr* one = CMSG_FIRSTHDR(&message); one; one = CMSG_NXTHDR(&message, one)) {
        if (one->cmsg_level != SOL_SOCKET || one->cmsg_type != SCM_RIGHTS) continue;
        const size_t count = (one->cmsg_len - CMSG_LEN(0)) / sizeof(int);
        for (size_t i = 0; i < count; i++) memcpy(&handed.emplace_back(), CMSG_DATA(one) + i * sizeof(int), sizeof(int));
    }
    return got;
}
// Quantas peças a primeira linha de uma resposta diz que vêm: "certo 2". Nada, se a linha não é essa.
static std::optional<size_t> pieces_told(std::string_view head) {
    if (!head.starts_with("certo ")) return std::nullopt;
    head.remove_prefix(6);
    const bool number = !head.empty() && head.size() <= 3 && (head.size() == 1 || head[0] != '0') && std::all_of(head.begin(), head.end(), [](char c) { return c >= '0' && c <= '9'; });
    return number ? std::optional<size_t>(std::stoul(std::string(head))) : std::nullopt;
}
// A próxima mensagem. Sem ela, `why` diz o motivo, e fica vazio quando o canal fechou: o programa acabou.
static std::optional<std::string> receive(int fd, std::string& buffer, std::vector<int>& handed, Clock::time_point end, std::string& why) {
    for (why.clear();;) {
        bool broken = false;
        if (auto body = wire::unpack(buffer, broken)) return body;
        if (broken) return why = "respondeu fora do formato", std::nullopt;
        pollfd watched{fd, POLLIN, 0};
        const int ready = poll(&watched, 1, left_ms(end));
        if (ready < 0 && errno == EINTR) continue;
        if (ready <= 0) return why = "não respondeu a tempo", std::nullopt;
        char part[1 << 16];
        const ssize_t got = read_some(fd, part, sizeof part, handed);
        if (handed.size() > wire::MostPieces) return why = "respondeu fora do formato", std::nullopt;  // mais blocos do que uma resposta pode trazer
        if (got > 0) buffer.append(part, size_t(got));
        else if (got == 0 || (errno != EAGAIN && errno != EINTR)) return std::nullopt;
    }
}

// ---- o programa ----
static bool runs(const std::string& path) {
    struct stat found;
    return !stat(path.c_str(), &found) && S_ISREG(found.st_mode) && !access(path.c_str(), X_OK);
}
std::string find_program(const std::string& name) {
    if (name.empty()) return "";
    if (name.find('/') != name.npos) return runs(name) ? name : "";
    const char* path = getenv("PATH");
    std::istringstream folders(path ? path : "/usr/local/bin:/usr/bin:/bin");
    for (std::string folder; std::getline(folders, folder, ':');)
        if (const std::string full = (folder.empty() ? "." : folder) + "/" + name; runs(full)) return full;
    return "";
}
// "4.10" é mais novo que "4.2": compara número por número, e o que falta vale zero.
static bool older(const std::string& version, const std::string& least) {
    std::istringstream a(version), b(least);
    for (int i = 0; i < 4; i++) {
        long x = 0, y = 0;
        a >> x, b >> y;
        a.clear(), b.clear(), a.ignore(1), b.ignore(1);
        if (x != y) return x < y;
    }
    return false;
}
static std::string ended(int status) {
    if (WIFSIGNALED(status)) return "caiu com o sinal " + std::to_string(WTERMSIG(status));
    if (WIFEXITED(status)) return "saiu com o código " + std::to_string(WEXITSTATUS(status));
    return "caiu";
}

std::string SidecarReply::say() const {
    if (what == Done) return "";
    return what == Down ? why : file + (line > 0 ? ", linha " + std::to_string(line) : "") + ": " + why;
}

Sidecar::Sidecar(SidecarSetup s) : setup(std::move(s)) {
    if (setup.name.empty()) setup.name = setup.command.empty() ? "o programa ao lado" : setup.command[0];
}
Sidecar::~Sidecar() { close(); }

bool Sidecar::alive() {
    if (!child) return false;
    if (waitpid(child, &status, WNOHANG) == 0) return true;
    kill();
    return false;
}
bool Sidecar::gone(double seconds) {
    for (const auto end = after(seconds);; usleep(2000)) {
        if (!child || waitpid(child, &status, WNOHANG) != 0) return true;
        if (Clock::now() >= end) return false;
    }
}
void Sidecar::kill() {
    if (!child) return;
    const bool collected = waitpid(child, &status, WNOHANG) != 0;  // quem já foi recolhido não tem mais o número: só o grupo dele ainda é nosso
    ::kill(-child, SIGKILL);                                // o grupo: o que o programa abriu cai junto
    if (!collected) ::kill(child, SIGKILL), waitpid(child, &status, 0);
    ::close(channel);
    child = 0, channel = -1;
    buffer.clear(), drop();
}
void Sidecar::drop() {
    for (const int fd : handed) ::close(fd);
    handed.clear();
}
void Sidecar::reset() { row = 0, refused.clear(); }

std::string Sidecar::start() {
    if (alive()) return "";
    if (!refused.empty()) return refused;
    if (row >= setup.attempts) return setup.name + " foi tentado " + std::to_string(row) + " vezes seguidas sem responder a nenhum pedido, e não sobe mais sozinho";
    row++;
    const std::string program = setup.command.empty() ? "" : find_program(setup.command[0]);
    if (program.empty()) return setup.name + " não subiu: não achei o programa" + (setup.command.empty() ? "" : " " + setup.command[0]);
    int pair[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, pair)) return setup.name + " não subiu: não consegui abrir o canal";
    // Tudo o que pede memória fica pronto antes do fork: depois dele, num programa com threads, só se pode chamar o sistema.
    std::vector<std::string> told_env;
    for (char** one = environ; one && *one; one++)
        if (!std::string_view(*one).starts_with("ATELIE_CANAL=")) told_env.emplace_back(*one);
    told_env.push_back("ATELIE_CANAL=" + std::to_string(Inherited));
    std::vector<char*> args, env;
    for (const std::string& arg : setup.command) args.push_back(const_cast<char*>(args.empty() ? program.c_str() : arg.c_str()));
    for (const std::string& one : told_env) env.push_back(const_cast<char*>(one.c_str()));
    args.push_back(nullptr), env.push_back(nullptr);
    const pid_t parent = getpid(), made = fork();
    if (made < 0) return ::close(pair[0]), ::close(pair[1]), setup.name + " não subiu: o sistema não abriu outro processo";
    if (made == 0) {
        prctl(PR_SET_PDEATHSIG, SIGKILL);                   // o sistema o derruba quando quem o abriu acabar, de qualquer jeito
        if (getppid() != parent) _exit(NotOpened);          // e se quem o abriu já acabou, antes do aviso valer
        setpgid(0, 0);                                      // um grupo só dele, para cair com tudo o que abrir
        const int end = fcntl(pair[1], F_DUPFD, Inherited + 1), nothing = open("/dev/null", O_RDONLY);
        dup2(nothing, 0);
        dup2(2, 1);                                         // o que o programa escreve por conta própria vai para a saída de erro de quem o abriu
        dup2(end, Inherited);                               // a cópia nasce sem a marca de fechar ao virar outro programa
        close_range(Inherited + 1, ~0U, 0);                 // nenhum outro arquivo aberto de quem o abriu passa para ele
        execve(program.c_str(), args.data(), env.data());
        _exit(NotOpened);
    }
    ::close(pair[1]);
    setpgid(made, made);                                    // dos dois lados: não se sabe qual roda primeiro
    fcntl(pair[0], F_SETFL, O_NONBLOCK);
    child = made, channel = pair[0], status = 0, started++;
    std::string why;
    const auto hello = receive(channel, buffer, handed, after(setup.start_seconds), why);
    std::istringstream words(hello ? *hello : "");
    std::string word, version;
    int spoken = 0;
    words >> word >> spoken >> version;
    if (hello && (word != "pronto" || version.empty() || !handed.empty())) why = "respondeu fora do formato";
    if (!hello || !why.empty()) {
        const bool left = why.empty() && gone(1);           // o canal fechou: ele está acabando, e o código dele diz mais que o nosso sinal
        kill();
        if (left) why = WIFEXITED(status) && WEXITSTATUS(status) == NotOpened ? "o sistema não conseguiu abrir " + program : ended(status) + " antes de dizer que estava pronto";
        else if (why.empty()) why = "fechou o canal antes de dizer que estava pronto";
        else if (hello == std::nullopt && why == "não respondeu a tempo") why = "passou de " + plain(setup.start_seconds) + " s sem dizer que estava pronto";
        return setup.name + " não subiu: " + why;
    }
    told = version;
    if (spoken != wire::Version) refused = setup.name + " fala a versão " + std::to_string(spoken) + " do canal, e este Ateliê fala a " + std::to_string(wire::Version);
    else if (!setup.least.empty() && older(version, setup.least)) refused = setup.name + " " + version + " é velho demais: precisa do " + setup.least + " ou mais novo";
    if (!refused.empty()) close();
    return refused;
}

bool Sidecar::close() {
    if (!alive()) return true;
    bool closed = false;
    const bool left = send_all(channel, wire::pack("sair"), after(1), closed) && gone(setup.stop_seconds);
    kill();
    return left;
}

SidecarReply Sidecar::run(std::string_view script, const std::string& file, const Values& values, double seconds) {
    SidecarReply reply;
    reply.file = file;
    const std::string request = wire::request(script, file, values);
    if (request.size() > wire::Most) return reply.what = SidecarReply::Failed, reply.why = "o script passa de " + std::to_string(wire::Most >> 20) + " MiB, o teto de uma mensagem", reply;
    if (reply.why = start(); !reply.why.empty()) return reply;
    const auto end = after(seconds);
    std::string why;
    bool closed = false;
    std::optional<std::string> body;
    drop();                                                 // nenhum bloco fica de um pedido para o outro
    if (send_all(channel, wire::pack(request), end, closed)) body = receive(channel, buffer, handed, end, why);
    else if (!closed) why = "não respondeu a tempo";
    const size_t cut = body ? body->find('\n') : std::string::npos;
    const std::string head = body ? body->substr(0, std::min(cut, body->size())) : "";
    size_t size = 0;
    // "certo P": os P blocos já chegaram, junto com a mensagem. Bloco a mais ou a menos é conversa fora do formato, como o erro que traz bloco.
    if (const auto count = pieces_told(head); cut != std::string::npos && count && *count <= wire::MostPieces && *count == handed.size())
        reply.what = SidecarReply::Done, reply.output = body->substr(cut + 1);
    else if (cut != std::string::npos && handed.empty() && sscanf(body->c_str(), "erro %d %zu\n", &reply.line, &size) == 2 && size <= body->size() - cut - 1)
        reply.what = SidecarReply::Failed, reply.why = body->substr(cut + 1, size), reply.output = body->substr(cut + 1 + size);
    else if (body) why = "respondeu fora do formato";
    const auto start = Clock::now();
    for (size_t i = 0; i < handed.size() && reply.what == SidecarReply::Done; i++) {  // cada bloco é conferido inteiro: o programa ao lado não é de confiança
        std::string flaw;
        if (auto piece = read_block(handed[i], flaw)) reply.pieces.push_back(std::move(*piece));
        else reply.what = SidecarReply::Failed, reply.pieces.clear(), reply.why = "a peça " + std::to_string(i + 1) + " chegou estragada: " + flaw;
    }
    if (reply.what != SidecarReply::Down) {
        reply.reading = std::chrono::duration<double>(Clock::now() - start).count();
        return drop(), row = 0, reply;
    }
    const bool fell = why.empty() && gone(1);               // o canal fechou no meio: espera ele acabar de cair, para dizer como foi
    kill();
    if (why == "não respondeu a tempo") why = "passou de " + plain(seconds) + " s";
    reply.line = 0;
    reply.why = setup.name + " " + (fell ? ended(status) + " no meio do pedido" : (why.empty() ? "fechou o canal no meio do pedido" : why) + ", e foi derrubado") + ": o pedido seguinte o sobe de novo";
    return reply;
}

SidecarReply Sidecar::run_file(const std::string& path, const Values& values, double seconds) {
    if (std::ifstream file(path, std::ios::binary); file) return run(std::string(std::istreambuf_iterator<char>(file), {}), path, values, seconds);
    SidecarReply reply;
    return reply.what = SidecarReply::Failed, reply.file = path, reply.why = "não consegui ler o script", reply;
}

std::optional<SidecarSetup> blender_setup(const std::string& wait_script, std::string& why) {
    const char* told = getenv("ATELIE_BLENDER");
    const std::string asked = told && *told ? told : "blender", program = find_program(asked);
    if (program.empty()) why = told && *told ? "ATELIE_BLENDER diz " + asked + ", que não é um programa que rode" : "não achei o Blender: ponha `blender` no PATH, ou diga onde ele está em ATELIE_BLENDER";
    else if (!std::ifstream(wait_script)) why = "não achei o script de espera do Blender em " + wait_script;
    else return SidecarSetup{"Blender", {program, "--background", "--factory-startup", "-noaudio", "--python", wait_script}, "4.2"};
    return std::nullopt;
}

}  // namespace atelie
