// SPDX-License-Identifier: MIT
// O programa ao lado: o canal, as peças que chegam pela memória, o limite de tempo, a volta depois da queda com teto de tentativas e o fechar junto, com um programa de mentira; e o mesmo com o Blender sem janela, onde ele existe.
#include <chrono>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>

#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include "atelie/sidecar.h"
#include "blocks.h"

using namespace atelie;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
constexpr int Skip = 77;                                    // o código que o ctest lê como pulado
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, const std::string& part) { return text.find(part) != text.npos; }
static bool near(Vec3 a, Vec3 b) { return length(a - b) < 1e-4f; }
static double since(Clock::time_point start) { return std::chrono::duration<double>(Clock::now() - start).count(); }
static std::string self() { return fs::read_symlink("/proc/self/exe").string(); }
static std::string read_all(const std::string& path) { std::ifstream file(path, std::ios::binary); return {std::istreambuf_iterator<char>(file), {}}; }
static std::set<int> opened;                                // todo processo que este teste subiu: no fim, nenhum pode ter sobrado
// Mata só um processo de verdade. O número zero, de um programa que não subiu, mataria o grupo inteiro: o teste, o ctest e quem os chamou.
static void kill_one(int pid) { if (pid > 0) kill(pid, SIGKILL); }

// O estado do processo para o sistema: 'Z' é o que já acabou e espera ser recolhido; zero, o que não existe mais.
static char state(int pid) {
    const std::string stat = read_all("/proc/" + std::to_string(pid) + "/stat");
    const size_t at = stat.rfind(") ");
    return at == stat.npos ? 0 : stat[at + 2];
}
// Acabou de verdade. Do filho deste teste, pergunta ao sistema sem recolher: com threads, como o Blender, ele aparece como 'Z' antes de poder ser recolhido.
static bool ended(int pid, double seconds = 10) {
    if (pid <= 0) return false;
    for (const auto start = Clock::now(); since(start) < seconds; usleep(5000)) {
        siginfo_t found{};
        if (waitid(P_PID, id_t(pid), &found, WEXITED | WNOHANG | WNOWAIT) == 0) { if (found.si_pid == pid) return true; }
        else if (const char now = state(pid); !now || now == 'Z') return true;
    }
    return false;
}

// Quantos arquivos o processo tem abertos, e quantos deles, ou das memórias que ele vê, são blocos de peça.
static size_t open_files(int pid) {
    std::error_code failed;
    size_t count = 0;
    for (fs::directory_iterator entry("/proc/" + std::to_string(pid) + "/fd", failed), end; !failed && entry != end; entry.increment(failed)) count++;
    return count;
}
static size_t blocks_held(int pid) {
    std::error_code failed;
    size_t count = 0;
    for (fs::directory_iterator entry("/proc/" + std::to_string(pid) + "/fd", failed), end; !failed && entry != end; entry.increment(failed))
        count += has(fs::read_symlink(entry->path(), failed).string(), "atelie-peca");
    std::ifstream maps("/proc/" + std::to_string(pid) + "/maps");
    for (std::string line; std::getline(maps, line);) count += has(line, "atelie-peca");
    return count;
}

// ---- o programa de mentira: fala pelo canal como o de verdade, e o script diz o que ele faz ----
static void note(const std::string& line) {
    if (const char* path = getenv("ATELIE_TESTE_NOTA")) std::ofstream(path, std::ios::app) << line << "\n";
}
[[noreturn]] static void sleep_forever() { for (;;) pause(); }
static int fake(const std::string& kind) {
    const int fd = atoi(getenv("ATELIE_CANAL"));
    const auto say = [&](const std::string& body) { const std::string m = wire::pack(body); return write(fd, m.data(), m.size()) == ssize_t(m.size()); };
    // A mensagem com os blocos de memória junto dela, como o canal pede (SCM_RIGHTS). Os daqui são fechados: o Ateliê fica com os dele.
    const auto hand = [&](const std::string& body, const std::vector<int>& blocks) {
        const std::string m = wire::pack(body);
        alignas(cmsghdr) char beside[CMSG_SPACE(sizeof(int) * 253)] = {};
        iovec out{const_cast<char*>(m.data()), m.size()};
        msghdr message{};
        message.msg_iov = &out, message.msg_iovlen = 1;
        if (!blocks.empty()) {
            message.msg_control = beside, message.msg_controllen = CMSG_SPACE(sizeof(int) * blocks.size());
            cmsghdr* const with = CMSG_FIRSTHDR(&message);
            with->cmsg_level = SOL_SOCKET, with->cmsg_type = SCM_RIGHTS, with->cmsg_len = CMSG_LEN(sizeof(int) * blocks.size());
            memcpy(CMSG_DATA(with), blocks.data(), sizeof(int) * blocks.size());
        }
        const bool sent = sendmsg(fd, &message, MSG_NOSIGNAL) == ssize_t(m.size());
        for (const int block : blocks) close(block);
        return sent;
    };
    const auto strips = [](size_t count) { std::vector<int> blocks; for (size_t i = 0; i < count; i++) blocks.push_back(made::shared(made::strip(int(i) + 1))); return blocks; };
    if (kind == "morre") return 5;
    if (kind == "mudo") sleep_forever();
    if (kind == "lixo" && write(fd, "oi, cheguei\n", 12) == 12) sleep_forever();
    if (kind == "com-bloco") hand("pronto 2 9.9.9", strips(1));  // quem chega já entregando um bloco, antes de qualquer pedido
    else say(kind == "outro-canal" ? "pronto 3 9.9.9" : "pronto 2 " + (kind.starts_with("versao:") ? kind.substr(7) : "9.9.9"));
    if (kind == "surdo") sleep_forever();                   // subiu, e não lê mais o canal: nem "sair", nem o canal fechado o tiram dali
    std::string buffer;
    for (char part[4096];;) {
        bool broken = false;
        const auto body = wire::unpack(buffer, broken);
        if (!body) {
            const ssize_t got = read(fd, part, sizeof part);
            if (got <= 0) return note("fechou"), 0;
            buffer.append(part, size_t(got));
            continue;
        }
        if (*body == "sair") return note("sair"), 0;
        size_t size = 0;
        char name[256] = "";
        const size_t cut = body->find('\n');
        if (sscanf(body->c_str(), "rodar %zu %255[^\n]", &size, name) != 2 || cut == body->npos) return 3;
        const std::string measures = body->substr(cut + 1, size), script = body->substr(cut + 1 + size);
        if (script == "cair") _exit(9);
        if (script == "travar") sleep_forever();
        if (script == "lixo") say("nem certo nem erro");
        else if (script == "metade") { if (write(fd, "100\ncerto 0\n", 12) != 12) return 3; }  // promete cem bytes e manda oito
        else if (script == "errar") say("erro 7 10\nvalor ruimantes do erro\n");
        else if (script.starts_with("pecas ")) hand("certo " + script.substr(6) + "\nentregues", strips(size_t(atoi(script.c_str() + 6))));  // uma fila de um quadrado, outra de dois, ...
        else if (script == "peca-ruim") {                   // a segunda diz ter mais índices do que traz
            made::Bytes lying = made::strip(1);
            made::put<uint32_t>(lying, made::Indices, 9), made::put<uint64_t>(lying, made::Total, lying.size() + 12);
            hand("certo 2\nantes da peça\n", {made::shared(made::strip(1)), made::shared(lying)});
        }
        else if (script == "nao-e-bloco") hand("certo 1\n", {open("/dev/null", O_RDONLY)});
        else if (script == "falta") hand("certo 2\n", strips(1));
        else if (script == "sobra") hand("certo 0\n", strips(1));
        else if (script == "erro-com-bloco") hand("erro 7 10\nvalor ruim", strips(1));
        else if (script == "demais") hand("certo 65\n", strips(65));
        else if (script.starts_with("diz:")) say(script.substr(4));  // a resposta que o teste ditar
        else say("certo 0\n" + std::string(name) + "|" + measures + "|" + script);
    }
}
static SidecarSetup fake_setup(const std::string& kind = "bom") {
    SidecarSetup setup{"Imitação", {self(), "--fake", kind}, "4.2"};
    setup.start_seconds = 20;                               // folga para a máquina cheia; os limites que o teste mede são outros, e curtos
    return setup;
}

// ---- quem abre o programa e morre de repente: roda noutro processo, para o teste poder matá-lo ----
static int host(const SidecarSetup& setup) {
    Sidecar beside(setup);
    const std::string why = beside.start();
    printf("%d %s\n", beside.pid(), why.c_str());
    fflush(stdout);
    sleep_forever();
}
// Sobe um `host`, lê o número do programa que ele abriu, mata o host sem aviso e devolve esse número.
static int orphan(const std::vector<std::string>& args) {
    int pipe_[2];
    if (pipe2(pipe_, O_CLOEXEC)) return 0;
    const pid_t made = fork();
    if (made < 0) return 0;
    if (made == 0) {
        dup2(pipe_[1], 1);
        std::vector<char*> argv;
        for (const std::string& arg : args) argv.push_back(const_cast<char*>(arg.c_str()));
        argv.push_back(nullptr);
        execv(argv[0], argv.data());
        _exit(127);
    }
    close(pipe_[1]);
    char said[256] = "";
    const ssize_t got = read(pipe_[0], said, sizeof said - 1);
    close(pipe_[0]);
    const int pid = got > 0 ? atoi(said) : 0;
    if (pid) opened.insert(pid);
    check(pid > 0 && state(pid) && state(pid) != 'Z', std::string("quem vai morrer abriu o programa, que está de pé: ") + said);
    kill_one(made);
    if (made > 0) waitpid(made, nullptr, 0);
    return pid;
}

static void messages(const std::string& guide) {
    check(wire::pack("salve") == "5\nsalve" && wire::pack("") == "0\n" && wire::pack("maçã") == "6\nmaçã", "a mensagem é o tamanho em bytes, uma quebra de linha e o texto");
    bool broken = true;
    std::string buffer = "5\nsal";
    check(!wire::unpack(buffer, broken) && !broken && buffer == "5\nsal", "a que não chegou inteira espera o resto, e nada se perde");
    buffer += "ve3\num\n0\n12";
    check(wire::unpack(buffer, broken) == "salve" && wire::unpack(buffer, broken) == "um\n" && wire::unpack(buffer, broken) == "" && !broken && buffer == "12", "as que chegaram juntas saem uma a uma, também a vazia");
    check(!wire::unpack(buffer, broken) && !broken, "um tamanho pela metade ainda não é erro");
    for (const char* bad : {"oi\n", "\n", "-3\nabc", "5 \nsalve", "123456789", "99999999\n"}) {
        buffer = bad;
        check(!wire::unpack(buffer, broken) && broken, std::string("o que não começa por um tamanho que caiba não é mensagem: ") + bad);
    }
    buffer = std::to_string(wire::Most) + "\n";
    check(!wire::unpack(buffer, broken) && !broken, "o teto vale: uma mensagem do tamanho dele é esperada");
    const std::string asked = wire::request("print(1)\n", "parede.py", {{"largura", 5.5}, {"material", "pedra-sabão"}, {"porta", true}, {"com espaço", 1}});
    const std::string measures = "\"com espaço\" = 1\nlargura = 5.5\nmaterial = \"pedra-sabão\"\nporta = true\n";
    check(asked == "rodar " + std::to_string(measures.size()) + " parede.py\n" + measures + "print(1)\n", "o pedido diz o tamanho das medidas, o nome do script, as medidas em TOML e o script: " + asked);
    check(wire::request("x", "a\nb", {}) == "rodar 0 a b\nx" && wire::request("x", "", {}) == "rodar 0 script\nx", "o nome não quebra a primeira linha, e sem nome vale 'script'");
    const std::string told = read_all(guide);               // o que o guia mostra do canal é o que o código faz
    check(has(told, "```\n" + wire::pack("sair?") + "\n```") && has(told, "```\n" + wire::request("print(medidas[\"largura\"] * 2)\n", "caixa.py", {{"largura", 2.5}}) + "```"), "a mensagem e o pedido de exemplo do guia são os do código");
    check(find_program("sh").starts_with("/") && find_program("/bin/sh") == "/bin/sh" && find_program("nao-ha-este-programa").empty() && find_program("/bin").empty() && find_program("").empty(), "acha o programa no PATH ou pelo caminho, e pasta não é programa");
}

static void answers() {
    Sidecar beside(fake_setup());
    check(beside.pid() == 0 && beside.starts() == 0, "não sobe antes do primeiro pedido");
    SidecarReply r = beside.run("print(1)", "parede.py", {{"largura", 5.5}, {"porta", true}});
    check(r.ok() && r.output == "parede.py|largura = 5.5\nporta = true\n|print(1)" && r.say().empty(), "o pedido chega inteiro e a resposta volta: " + r.output + r.why);
    const int pid = beside.pid();
    opened.insert(pid);
    check(pid > 0 && beside.starts() == 1 && beside.version() == "9.9.9", "subiu uma vez, e disse a versão");
    r = beside.run("errar", "parede.py");
    check(r.what == SidecarReply::Failed && r.line == 7 && r.why == "valor ruim" && r.output == "antes do erro\n" && r.say() == "parede.py, linha 7: valor ruim", "o erro do script volta com a linha, a mensagem e o que ele imprimiu antes: " + r.say());
    r = beside.run("maçã", "a.py");
    check(r.ok() && r.output == "a.py||maçã" && beside.pid() == pid && beside.starts() == 1, "depois do erro, o mesmo programa atende o pedido seguinte");
    const std::string big(3 << 20, 'x');                    // maior que o que cabe de uma vez no soquete: vai e volta aos pedaços
    r = beside.run(big, "g.py", {}, 20);
    check(r.ok() && r.output == "g.py||" + big, "uma mensagem de 3 MiB vai e volta inteira");
    r = beside.run(std::string(wire::Most, 'x'), "g.py");
    check(r.what == SidecarReply::Failed && has(r.why, "16 MiB") && beside.pid() == pid, "script que passa do teto da mensagem é recusado sem ir, e o programa segue de pé");
    const std::string path = (fs::temp_directory_path() / ("atelie-sidecar-" + std::to_string(getpid()) + ".py")).string();
    std::ofstream(path) << "print('do arquivo')\n";
    r = beside.run_file(path, {{"altura", 2}});
    check(r.ok() && r.output == path + "|altura = 2\n|print('do arquivo')\n", "o script de um arquivo vai com o caminho por nome");
    std::ofstream(path, std::ios::trunc).close();
    check(beside.run_file(path).output == path + "||", "o arquivo vazio é um script que não faz nada");
    fs::remove(path);
    r = beside.run_file(path);
    check(r.what == SidecarReply::Failed && has(r.say(), path) && has(r.why, "não consegui ler") && beside.pid() == pid, "script que não existe é erro, e nada é pedido");
}

// As peças: cada bloco de memória que chega com a resposta é conferido e vira malha, e nenhum descritor fica aberto.
static void pieces() {
    Sidecar beside(fake_setup());
    SidecarReply r = beside.run("oi", "a.py");
    check(r.ok() && r.pieces.empty(), "a resposta sem peça continua valendo");
    const int pid = beside.pid();
    opened.insert(pid);
    const size_t mine = open_files(getpid()), theirs = open_files(pid);
    r = beside.run("pecas 1", "a.py");
    check(r.ok() && r.output == "entregues" && r.pieces.size() == 1 && r.pieces[0].indices.size() == 6 && r.pieces[0].points.size() == 4 && r.reading > 0 && r.reading < 5, "uma peça chega pela memória, já como malha: " + r.say());
    r = beside.run("pecas 3", "a.py");
    check(r.ok() && r.pieces.size() == 3 && r.pieces[0].indices.size() == 6 && r.pieces[1].indices.size() == 12 && r.pieces[2].indices.size() == 18 && std::abs(r.pieces[2].radius - std::sqrt(2.5f)) < 1e-5f, "três peças no mesmo pedido chegam as três, na ordem em que foram entregues: " + r.say());
    r = beside.run("pecas 64", "a.py");
    check(r.ok() && r.pieces.size() == wire::MostPieces && r.pieces[63].indices.size() == 64 * 6, "o teto de peças de um pedido chega inteiro: " + r.say());
    r = beside.run("peca-ruim", "casa.py");
    check(r.what == SidecarReply::Failed && r.pieces.empty() && r.line == 0 && r.output == "antes da peça\n" && r.say() == "casa.py: a peça 2 chegou estragada: o cabeçalho diz que o bloco tem 260 bytes, e ele tem 248", "uma peça estragada recusa o pedido, com o motivo, e nenhuma das outras vem: " + r.say());
    r = beside.run("nao-e-bloco", "a.py");
    check(r.what == SidecarReply::Failed && r.why == "a peça 1 chegou estragada: o que chegou não é um bloco de memória", "o que não é memória também é recusado: " + r.why);
    check(beside.run("pecas 2", "a.py").pieces.size() == 2 && beside.pid() == pid && beside.starts() == 1, "e depois da peça recusada é o mesmo programa que atende");
    for (int i = 0; i < 100; i++) r = beside.run("pecas 2", "a.py"), check(r.ok() && r.pieces.size() == 2, "cem pedidos de duas peças");
    check(beside.run("oi", "a.py").ok() && beside.pid() == pid, "pelo mesmo programa");  // respondeu: o que ele tinha a fechar do pedido anterior já fechou
    check(open_files(getpid()) == mine && open_files(pid) == theirs && !blocks_held(getpid()) && !blocks_held(pid), "depois de cem pedidos, nenhum descritor a mais e nenhum bloco de memória preso, nem aqui nem lá: " + std::to_string(open_files(getpid())) + " e " + std::to_string(open_files(pid)));

    // Bloco a mais, a menos, ou onde não cabe: a conversa saiu do formato, e o programa é derrubado. Os blocos que chegaram são fechados.
    for (const char* wrong : {"falta", "sobra", "erro-com-bloco", "demais", "diz:certo\n", "diz:certo 1\n", "diz:certo 01\n", "diz:certo -1\n", "diz:certo 0 \n", "diz:certo 1000\n", "diz:certo 0"}) {
        check(beside.run("oi", "a.py").ok(), "de pé");
        const int before = beside.pid();
        opened.insert(before);
        r = beside.run(wrong, "a.py");
        check(r.what == SidecarReply::Down && has(r.why, "fora do formato") && r.pieces.empty() && !state(before), std::string("resposta fora do formato derruba o programa: ") + wrong + ": " + r.why);
    }
    check(open_files(getpid()) == mine - 1 && !blocks_held(getpid()), "e nenhum bloco recebido fora do formato fica aberto: " + std::to_string(open_files(getpid())) + " de " + std::to_string(mine));
    Sidecar early(fake_setup("com-bloco"));
    check(has(early.start(), "fora do formato") && early.pid() == 0 && !blocks_held(getpid()), "quem entrega um bloco antes de qualquer pedido é derrubado");
}

static void falls() {
    Sidecar beside(fake_setup());
    check(beside.run("oi", "a.py").ok(), "de pé");
    int pid = beside.pid();
    opened.insert(pid);
    auto start = Clock::now();
    SidecarReply r = beside.run("travar", "a.py", {}, 0.3);
    check(r.what == SidecarReply::Down && has(r.why, "Imitação passou de 0.3 s") && has(r.why, "foi derrubado") && since(start) >= 0.3 && since(start) < 5, "o pedido que passa do limite de tempo volta como queda, no tempo do limite: " + r.why);
    check(beside.pid() == 0 && !state(pid), "e o programa travado foi derrubado e recolhido");
    r = beside.run("oi", "a.py");
    check(r.ok() && beside.pid() != pid && beside.pid() > 0 && beside.starts() == 2, "o pedido seguinte sobe outro e funciona: " + r.why);
    opened.insert(pid = beside.pid());
    r = beside.run("cair", "a.py");
    check(r.what == SidecarReply::Down && has(r.why, "saiu com o código 9 no meio do pedido") && !state(pid), "o programa que cai no meio do pedido é queda, com o código dele: " + r.why);
    check(beside.run("oi", "a.py").ok() && beside.starts() == 3, "e o seguinte funciona");
    opened.insert(pid = beside.pid());
    kill_one(pid);                                          // alguém de fora o mata enquanto espera
    check(ended(pid), "morto de fora");
    r = beside.run("oi", "a.py");
    check(r.ok() && beside.starts() == 4 && beside.pid() != pid, "morto enquanto esperava, o pedido seguinte já sobe outro e funciona: " + r.why);
    opened.insert(pid = beside.pid());
    r = beside.run("lixo", "a.py");
    check(r.what == SidecarReply::Down && has(r.why, "fora do formato") && !state(pid), "resposta que não é certo nem erro derruba o programa: " + r.why);
    check(beside.run("oi", "a.py").ok(), "e o seguinte funciona");
    opened.insert(pid = beside.pid());
    start = Clock::now();
    r = beside.run("metade", "a.py", {}, 0.3);
    check(r.what == SidecarReply::Down && has(r.why, "passou de 0.3 s") && since(start) < 5 && !state(pid), "resposta que para pela metade também conta no limite de tempo: " + r.why);
    check(beside.run("oi", "a.py").ok(), "e o seguinte funciona");
    opened.insert(beside.pid());
}

static void ceiling() {
    Sidecar beside(fake_setup());
    for (int i = 0; i < 3; i++) {
        const SidecarReply r = beside.run("cair", "a.py");
        check(r.what == SidecarReply::Down && beside.starts() == i + 1, "cada queda sobe outro no pedido seguinte, até o teto");
    }
    SidecarReply r = beside.run("oi", "a.py");
    check(r.what == SidecarReply::Down && has(r.why, "3 vezes seguidas") && has(r.why, "não sobe mais sozinho") && beside.starts() == 3 && beside.pid() == 0, "depois de três tentativas seguidas sem resposta, não sobe mais: " + r.why);
    check(!beside.start().empty() && beside.starts() == 3, "nem quando se manda subir");
    beside.reset();
    r = beside.run("oi", "a.py");
    check(r.ok() && beside.starts() == 4, "quem consertou zera a conta, e ele volta: " + r.why);
    for (int i = 0; i < 3; i++) {                            // duas quedas e um pedido respondido, três vezes: nunca são três seguidas
        beside.run("cair", "a.py"), beside.run("cair", "a.py");
        r = beside.run("oi", "a.py");
        opened.insert(beside.pid());
        check(r.ok(), "um pedido respondido zera a conta: " + r.why);
    }
    r = beside.run("errar", "a.py");
    beside.run("cair", "a.py"), beside.run("cair", "a.py");
    check(r.what == SidecarReply::Failed && beside.run("oi", "a.py").ok(), "e erro de script é pedido respondido");

    Sidecar dead(fake_setup("morre"));
    for (int i = 0; i < 3; i++) {
        r = dead.run("oi", "a.py");
        check(r.what == SidecarReply::Down && has(r.why, "Imitação não subiu: saiu com o código 5") && dead.starts() == i + 1 && dead.pid() == 0, "o que cai ao subir é tentado de novo no pedido seguinte: " + r.why);
    }
    check(has(dead.run("oi", "a.py").why, "não sobe mais sozinho") && dead.starts() == 3, "e também para no teto");
}

static void starts(const std::string& guide) {
    SidecarSetup setup = fake_setup("mudo");
    setup.start_seconds = 0.3;
    Sidecar quiet(setup);
    const auto start = Clock::now();
    SidecarReply r = quiet.run("oi", "a.py");
    check(r.what == SidecarReply::Down && has(r.why, "passou de 0.3 s sem dizer que estava pronto") && quiet.pid() == 0 && since(start) < 5, "o que não diz que está pronto a tempo é derrubado: " + r.why);
    Sidecar noisy(fake_setup("lixo"));
    check(has(noisy.start(), "fora do formato") && noisy.pid() == 0, "o que começa falando outra coisa também");

    Sidecar old(fake_setup("versao:3.6.2"));
    r = old.run("oi", "a.py");
    check(r.what == SidecarReply::Down && r.why == "Imitação 3.6.2 é velho demais: precisa do 4.2 ou mais novo" && old.pid() == 0 && old.version() == "3.6.2", "a versão velha demais é recusada, e o erro diz qual é e qual serve: " + r.why);
    check(old.run("oi", "a.py").why == r.why && old.starts() == 1, "e não adianta subir de novo: fica recusada");
    SidecarSetup named = fake_setup("versao:3.6.2");
    named.name = "Blender";
    check(has(read_all(guide), "`" + Sidecar(named).start() + "`"), "e a recusa que o guia mostra é a do código");
    for (const char* good : {"4.2", "4.2.0", "4.10.1", "5.3.1", "10.0"}) {  // 4.10 é mais novo que 4.2: compara número, e não letra
        Sidecar fresh(fake_setup(std::string("versao:") + good));
        check(fresh.start().empty() && fresh.version() == good, std::string("a versão que serve sobe: ") + good);
    }
    for (const char* bad : {"4.1.9", "4", "3.99", "0.1"}) {
        Sidecar stale(fake_setup(std::string("versao:") + bad));
        check(has(stale.start(), "velho demais"), std::string("a que não serve, não: ") + bad);
    }
    Sidecar other(fake_setup("outro-canal"));
    check(has(other.start(), "fala a versão 3 do canal, e este Ateliê fala a 2") && other.pid() == 0, "programa que fala outra versão do canal é recusado");

    Sidecar missing(SidecarSetup{"Sumido", {"/nao/ha/este/programa"}});
    r = missing.run("oi", "a.py");
    check(r.what == SidecarReply::Down && has(r.why, "Sumido não subiu: não achei o programa /nao/ha/este/programa") && missing.starts() == 0, "programa que não existe é dito, e nada sobe: " + r.why);
    const std::string text = (fs::temp_directory_path() / ("atelie-sidecar-" + std::to_string(getpid()) + ".txt")).string();
    std::ofstream(text) << "isto não é um programa\n";
    fs::permissions(text, fs::perms::owner_all);
    Sidecar wrong(SidecarSetup{"Texto", {text}});
    check(has(wrong.start(), "o sistema não conseguiu abrir " + text), "arquivo que o sistema não sabe rodar também: " + wrong.start());
    fs::remove(text);

    // Achar o Blender, sem subir nenhum: a variável vale mais que o PATH, e ele é sempre pedido sem janela.
    const char* before = getenv("ATELIE_BLENDER");
    const std::string kept = before ? before : "";
    std::string why;
    setenv("ATELIE_BLENDER", self().c_str(), 1);
    auto found = blender_setup(guide, why);
    check(found && found->name == "Blender" && found->least == "4.2" && found->command == std::vector<std::string>{self(), "--background", "--factory-startup", "-noaudio", "--python", guide},
          "o Blender de ATELIE_BLENDER é pedido sem janela, sem as preferências de quem usa a máquina, e com o script de espera: " + why);
    check(!blender_setup(guide + ".nao-ha", why) && has(why, "script de espera") && has(why, guide + ".nao-ha"), "sem o script de espera, diz onde ele falta");
    setenv("ATELIE_BLENDER", "sh", 1);
    found = blender_setup(guide, why);
    check(found && found->command[0] == find_program("sh"), "a variável também aceita um nome que está no PATH");
    setenv("ATELIE_BLENDER", "/nao/ha/blender", 1);
    check(!blender_setup(guide, why) && has(why, "ATELIE_BLENDER") && has(why, "/nao/ha/blender"), "se ela aponta para o que não existe, o erro diz: " + why);
    const char* path = getenv("PATH");
    const std::string paths = path ? path : "";
    unsetenv("ATELIE_BLENDER"), setenv("PATH", "/nao/ha", 1);
    check(!blender_setup(guide, why) && has(why, "não achei o Blender") && has(why, "ATELIE_BLENDER"), "sem a variável e sem `blender` no PATH, o erro ensina os dois jeitos: " + why);
    setenv("PATH", paths.c_str(), 1);
    if (before) setenv("ATELIE_BLENDER", kept.c_str(), 1);
}

static void closes(const std::string& notes) {
    fs::remove(notes);
    Sidecar beside(fake_setup());
    check(beside.close() && beside.starts() == 0, "fechar sem programa de pé não faz nada");
    check(beside.run("oi", "a.py").ok(), "de pé");
    int pid = beside.pid();
    opened.insert(pid);
    check(beside.close() && beside.pid() == 0 && !state(pid) && read_all(notes) == "sair\n", "fechar manda 'sair', e o programa sai sozinho: " + read_all(notes));
    check(beside.run("oi", "a.py").ok() && beside.starts() == 2, "depois de fechado, um pedido o sobe de novo");
    {
        Sidecar scoped(fake_setup());
        check(scoped.start().empty(), "de pé");
        opened.insert(pid = scoped.pid());
    }
    check(!state(pid) && read_all(notes) == "sair\nsair\n", "quem sai de cena fecha o programa do mesmo jeito: " + read_all(notes));

    SidecarSetup setup = fake_setup("surdo");
    setup.stop_seconds = 0.3;
    Sidecar deaf(setup);
    check(deaf.start().empty(), "de pé");
    opened.insert(pid = deaf.pid());
    const auto start = Clock::now();
    check(!deaf.close() && since(start) >= 0.3 && since(start) < 5 && !state(pid), "o que não atende o 'sair' é derrubado depois do prazo, e fechar diz que precisou");

    // O Ateliê morre de repente. Este programa não lê o canal: só o aviso do sistema o derruba.
    pid = orphan({self(), "--host", "surdo"});
    check(pid > 0 && ended(pid), "morto quem o abriu, o sistema derruba o programa, mesmo travado");
    // E este lê: sem o aviso, o canal fechado já bastaria. Aqui os dois valem.
    pid = orphan({self(), "--host", "bom"});
    check(pid > 0 && ended(pid), "e o que está esperando pedido também não sobra");
}

// ---- com o Blender ----
static long memory_kb(int pid, const char* field) {
    std::ifstream status("/proc/" + std::to_string(pid) + "/status");
    for (std::string line; std::getline(status, line);)
        if (line.starts_with(field)) return atol(line.c_str() + strlen(field) + 1);
    return 0;
}

// Sobe o programa por fora do Sidecar, sem o aviso do sistema, e fecha o canal: o script de espera tem de sair sozinho.
static void leaves_alone(const SidecarSetup& setup) {
    int pair[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, pair)) return check(false, "abrir o canal");
    const pid_t made = fork();
    if (made < 0) return check(false, "abrir outro processo");
    if (made == 0) {
        const int end = fcntl(pair[1], F_DUPFD, 10);
        dup2(end, 3), close(end), dup2(2, 1);
        setenv("ATELIE_CANAL", "3", 1);
        std::vector<char*> argv;
        for (const std::string& arg : setup.command) argv.push_back(const_cast<char*>(arg.c_str()));
        argv.push_back(nullptr);
        execv(argv[0], argv.data());
        _exit(127);
    }
    opened.insert(made);
    close(pair[1]);
    std::string buffer;
    std::optional<std::string> hello;
    for (const auto start = Clock::now(); !hello && since(start) < 60;) {
        bool broken = false;
        pollfd watched{pair[0], POLLIN, 0};
        char part[256];
        if ((hello = wire::unpack(buffer, broken)) || broken || poll(&watched, 1, 100) <= 0) continue;
        if (const ssize_t got = read(pair[0], part, sizeof part); got > 0) buffer.append(part, size_t(got));
        else break;
    }
    check(hello && hello->starts_with("pronto 2 "), "por fora do Ateliê, o script de espera também diz que está pronto: " + hello.value_or(buffer));
    close(pair[0]);
    int status = -1;
    const auto start = Clock::now();
    while (since(start) < 20 && waitpid(made, &status, WNOHANG) == 0) usleep(5000);
    check(WIFEXITED(status) && WEXITSTATUS(status) == 0, "fechado o canal, o script de espera sai sozinho e sem erro, em " + std::to_string(since(start)) + " s");
    if (made > 0 && !WIFEXITED(status) && !WIFSIGNALED(status)) kill_one(made), waitpid(made, &status, 0);
}

// As peças pela memória, com o Blender de verdade: o que a escrita do bloco tem de acertar, o que ela recusa, e que nada sobra depois de cem pedidos.
// Devolve o que o teste escreve no fim, com os tempos da peça de doze mil triângulos.
static std::string blender_pieces(Sidecar& beside, const std::string& folder) {
    const int pid = beside.pid(), starts = beside.starts();
    SidecarReply r = beside.run_file(folder + "/testes/pecas.py");
    check(r.ok() && r.output == "entregues: deslocada, espelhada, fila\n" && r.pieces.size() == 3, "três peças no mesmo pedido chegam as três: " + r.output + r.say());
    if (r.pieces.size() == 3) {
        const Mesh &moved = r.pieces[0], &mirrored = r.pieces[1], &row = r.pieces[2];
        bool placed = moved.points.size() == 3 && moved.indices.size() == 3, mapped = placed;
        for (const Point& p : moved.points) {
            placed = placed && p.p.x > 10 - 1e-4f && p.p.x < 11 + 1e-4f && std::abs(p.p.z - 3) < 1e-4f && p.n[0] == 0 && p.n[1] == 0 && p.n[2] == 127;
            mapped = mapped && std::abs(p.uv.x - (p.p.x - 10)) < 1e-4f && std::abs(p.uv.y - (1 - p.p.y)) < 1e-4f;
        }
        check(placed && near(moved.middle, {10.5f, .5f, 3}), "a peça chega onde o objeto está na cena do Blender, em metros e com z para cima");
        check(mapped, "o UV chega como no glTF, com a origem em cima");
        bool outward = mirrored.indices.size() == 36 && mirrored.points.size() == 24;
        for (size_t i = 0; i + 2 < mirrored.indices.size(); i += 3) {
            const Point &a = mirrored.points[mirrored.indices[i]], &b = mirrored.points[mirrored.indices[i + 1]], &c = mirrored.points[mirrored.indices[i + 2]];
            const Vec3 face = cross(b.p - a.p, c.p - a.p), told{float(a.n[0]), float(a.n[1]), float(a.n[2])}, middle = (a.p + b.p + c.p) * (1 / 3.f);
            outward = outward && dot(face, middle) > 0 && dot(told, middle) > 0;  // o meio da caixa é a origem
        }
        check(outward && near(mirrored.middle, {}) && std::abs(mirrored.radius - std::sqrt(1.5f)) < 1e-4f, "a peça espelhada e esticada chega do tamanho que tem na cena, com as faces e as normais para fora");
        check(row.indices.size() == 18 && near(row.middle, {1, 0, 0}), "o modificador já vem aplicado: o quadrado repetido três vezes chega com seis triângulos");
    }

    const std::string cube = "import bmesh, bpy\nmesh = bpy.data.meshes.new('cubo')\nshape = bmesh.new()\nbmesh.ops.create_cube(shape, size=1)\nshape.to_mesh(mesh)\nshape.free()\ncubo = bpy.data.objects.new('cubo', mesh)\nbpy.context.scene.collection.objects.link(cubo)\n";
    const std::string twice = cube + "entregar(cubo)\nentregar(cubo)\n";
    r = beside.run(twice, "a.py");
    check(r.ok() && r.pieces.size() == 2 && r.pieces[0].indices.size() == 36 && r.pieces[1].points.size() == 24, "o mesmo objeto entregue duas vezes são duas peças: " + r.say());
    r = beside.run("import bpy\nvazia = bpy.data.objects.new('vazia', bpy.data.meshes.new('vazia'))\nbpy.context.scene.collection.objects.link(vazia)\nprint('antes')\nentregar(vazia)\nprint('depois')\n", "v.py");
    check(r.what == SidecarReply::Failed && r.line == 5 && r.why == "ValueError: vazia não tem nenhum triângulo" && r.output == "antes\n" && r.pieces.empty(), "a peça vazia é erro do script, com a linha: " + r.say());
    r = beside.run("import bpy\nnada = bpy.data.objects.new('nada', None)\nbpy.context.scene.collection.objects.link(nada)\nentregar(nada)\n", "v.py");
    check(r.what == SidecarReply::Failed && r.line == 4 && r.why == "ValueError: nada não tem malha: é EMPTY", "o objeto sem malha também: " + r.say());
    r = beside.run("import bpy\nentregar(bpy.data.objects.new('solta', bpy.data.meshes.new('solta')))\n", "v.py");
    check(r.what == SidecarReply::Failed && r.line == 2 && r.why.starts_with("ValueError: solta não está na cena"), "o objeto que não está na cena é recusado, porque chegaria sem os modificadores: " + r.say());
    r = beside.run("entregar(3)\n", "v.py");
    check(r.what == SidecarReply::Failed && r.line == 1 && r.why == "TypeError: entregar recebe um objeto do Blender, e não int", "e o que não é objeto: " + r.say());
    r = beside.run(cube + "entregar(cubo)\nraise ValueError('depois de entregar')\n", "v.py");
    check(r.what == SidecarReply::Failed && r.line == 10 && r.pieces.empty(), "com erro no script, a peça já entregue não vem: " + r.say());
    r = beside.run(cube + "import bloco\nkept = bloco.MOST_POINTS\nbloco.MOST_POINTS = 10\ntry:\n    entregar(cubo)\nfinally:\n    bloco.MOST_POINTS = kept\n", "v.py");
    check(r.what == SidecarReply::Failed && r.line == 13 && r.why == "ValueError: cubo tem 24 pontos e 12 triângulos, e o teto de uma peça é de 10 pontos e 8388608 triângulos", "a peça acima do teto é recusada antes de ser escrita: " + r.say());
    r = beside.run(cube + "for i in range(65):\n    entregar(cubo)\n", "v.py");
    check(r.what == SidecarReply::Failed && r.line == 10 && r.why == "ValueError: um pedido entrega até 64 peças" && r.pieces.empty(), "a peça além do teto de um pedido também: " + r.say());
    r = beside.run(cube + "for i in range(64):\n    entregar(cubo)\n", "v.py");
    check(r.ok() && r.pieces.size() == wire::MostPieces, "e o teto de um pedido chega inteiro: " + r.say());
    r = beside.run(cube + "mesh.vertices[0].co.x = float('nan')\nentregar(cubo)\n", "v.py");
    check(r.what == SidecarReply::Failed && r.why.starts_with("a peça 1 chegou estragada: ") && has(r.why, "não é número") && r.pieces.empty(), "a peça com um ponto que não é número é escrita pelo Blender e recusada aqui, na conferência: " + r.say());
    check(beside.run("print(1)\n", "v.py").ok() && beside.pid() == pid && beside.starts() == starts, "e depois de todas as recusas é o mesmo Blender que atende");

    // Nada sobra: depois de cem pedidos de duas peças, os mesmos descritores abertos aqui e no Blender, e nenhum bloco de memória preso.
    const size_t mine = open_files(getpid()), theirs = open_files(pid);
    for (int i = 0; i < 100; i++) r = beside.run(twice, "a.py"), check(r.ok() && r.pieces.size() == 2, "cem pedidos de duas peças: " + r.say());
    check(beside.run("print(1)\n", "v.py").ok() && beside.pid() == pid && beside.starts() == starts, "pelo mesmo Blender");  // respondeu: o que ele tinha a fechar do pedido anterior já fechou
    check(open_files(getpid()) == mine && open_files(pid) == theirs && !blocks_held(getpid()) && !blocks_held(pid), "depois de cem pedidos, nenhum descritor a mais e nenhum bloco de memória preso, nem aqui nem no Blender: " + std::to_string(open_files(getpid())) + " de " + std::to_string(mine) + " e " + std::to_string(open_files(pid)) + " de " + std::to_string(theirs));

    // A peça de doze mil triângulos: do pedido enviado à malha conferida, pronta para a placa. Subir para a placa se mede em testes/modelos/beside.py.
    // Vale a volta do meio de onze, na melhor de três medidas: outra coisa pode estar usando a máquina.
    std::vector<std::pair<double, SidecarReply>> rounds;
    for (int attempt = 0; attempt < 3 && (rounds.empty() || rounds[rounds.size() / 2].first >= .05); attempt++) {
        rounds.clear();
        for (int i = 0; i < 11; i++) {
            usleep(50000);                                  // a limpeza do pedido anterior já acabou
            const auto start = Clock::now();
            r = beside.run_file(folder + "/testes/grade.py");
            const double took = since(start);
            check(r.ok() && r.pieces.size() == 1 && r.pieces[0].indices.size() == 36000, "a peça de doze mil triângulos chega inteira: " + r.output + r.say());
            rounds.emplace_back(took, std::move(r));
        }
        std::sort(rounds.begin(), rounds.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    }
    const auto& [took, middle] = rounds[rounds.size() / 2];
    check(took < .05, "a peça de doze mil triângulos vai do pedido à malha conferida em menos de 50 ms: levou " + std::to_string(took * 1000) + " ms");
    char told[400];
    snprintf(told, sizeof told, "Peça de %zu triângulos, do pedido à malha conferida: %.1f ms na volta do meio de onze (de %.1f a %.1f), dos quais %.1f ms para ler e conferir; nessa volta, o Blender disse: %s",
             middle.pieces.empty() ? 0 : middle.pieces[0].indices.size() / 3, took * 1000, rounds.front().first * 1000, rounds.back().first * 1000, middle.reading * 1000, middle.output.c_str());
    return told;
}

static int blender(const std::string& folder) {
    std::string why;
    const auto setup = blender_setup(folder + "/espera.py", why);
    if (!setup) return printf("pulado: %s\n", why.c_str()), Skip;
    if (std::find(setup->command.begin(), setup->command.end(), "--background") == setup->command.end()) return printf("ERRO: o Blender seria aberto com janela, e o teste não o sobe\n"), 1;
    Sidecar beside(*setup);
    auto start = Clock::now();
    why = beside.start();
    const double up = since(start);
    check(why.empty() && beside.pid() > 0, "o Blender sobe sem janela: " + why);
    if (!why.empty()) return 1;
    int pid = beside.pid();
    opened.insert(pid);
    check(read_all("/proc/" + std::to_string(pid) + "/cmdline").find(std::string("--background\0", 13)) != std::string::npos, "com --background");

    // 1. Roda um script e devolve o resultado.
    SidecarReply r = beside.run("print('oi', medidas['largura'] * 2, medidas['material'], medidas['porta'])\n", "a.py", {{"largura", 5.5}, {"material", "pedra-sabão"}, {"porta", true}});
    check(r.ok() && r.output == "oi 11.0 pedra-sabão True\n", "roda o script com as medidas e devolve o que ele imprimiu: " + r.output + r.say());
    Flaws flaws;
    const auto tool = Tool::load(folder + "/exemplos/caixa.ferramenta.toml", flaws);
    const auto values = tool ? tool->fill({{"largura", 2}, {"nome", "baú"}}, flaws) : std::nullopt;
    check(tool && values, "o contrato do exemplo é aceito");
    if (values) r = beside.run_file(folder + "/exemplos/" + tool->script, *values);
    check(values && r.ok() && r.output == "baú de 2 x 1 x 0.5 m, com 8 vértices e 6 faces\n", "a ferramenta do exemplo roda com as medidas conferidas pelo contrato: " + r.output + r.say());
    check(r.pieces.size() == 1 && r.pieces[0].indices.size() == 36 && r.pieces[0].points.size() == 24 && near(r.pieces[0].middle, {0, 0, .25f}) && std::abs(r.pieces[0].radius - std::sqrt(1.3125f)) < 1e-4f, "e entrega a caixa pela memória: doze triângulos, do tamanho pedido e apoiada no chão");

    r = beside.run("print(medidas[\"largura\"] * 2)\n", "caixa.py", {{"largura", 2.5}});
    check(r.ok() && r.output == "5.0\n", "o pedido de exemplo do guia roda: " + r.output + r.say());

    // 2. Erro no script volta com a linha, e o Blender continua atendendo.
    r = beside.run("x = 1\nprint('antes')\nraise ValueError('medida ruim')\n", "b.py");
    check(r.what == SidecarReply::Failed && r.line == 3 && r.why == "ValueError: medida ruim" && r.output == "antes\n" && r.say() == "b.py, linha 3: ValueError: medida ruim", "a exceção volta com a linha, a mensagem e o que saiu antes: " + r.say());
    r = beside.run("a = 1\nb = (\n", "c.py");
    check(r.what == SidecarReply::Failed && r.line == 2 && r.why.starts_with("SyntaxError") && r.output.empty(), "o erro de sintaxe também, sem rodar nada: " + r.say());
    r = beside.run("def half(v):\n    return 1 / v\n\nhalf(0)\n", "d.py");
    check(r.what == SidecarReply::Failed && r.line == 2 && r.why.starts_with("ZeroDivisionError"), "a linha é a mais funda do script: " + r.say());
    r = beside.run("import json\njson.loads('{')\n", "e.py");
    check(r.what == SidecarReply::Failed && r.line == 2 && has(r.why, "JSONDecodeError"), "se o erro foi dentro de uma biblioteca, a linha é a do script que a chamou: " + r.say());
    r = beside.run("import sys\nprint('fim')\nsys.exit()\n", "f.py");
    check(r.ok() && r.output == "fim\n", "o script que pede para sair só acaba: quem sai é ele, e não o Blender");
    r = beside.run("import sys\nsys.exit(3)\n", "f.py");
    check(r.what == SidecarReply::Failed && r.line == 2 && r.why == "SystemExit: 3", "e sair com código de erro é erro: " + r.say());
    r = beside.run("print('\xff')\n", "l.py");
    check(r.what == SidecarReply::Failed && r.line == 0 && r.why.starts_with("pedido estragado"), "script que não é UTF-8 é recusado sem rodar: " + r.say());
    r = beside.run("print('x' * (3 << 20))\n", "m.py");
    check(r.ok() && r.output.size() > (1 << 20) && r.output.size() < (1 << 20) + 200 && has(r.output, "o resto foi cortado"), "o que o script imprime além de 1 MiB é cortado, e a resposta diz");
    r = beside.run("print(medidas)\n", "g.py");
    check(r.ok() && r.output == "{}\n" && beside.pid() == pid && beside.starts() == 1, "depois de todos os erros, é o mesmo Blender que atende: " + r.say());

    // O espaço é limpo: o segundo pedido não vê o que o primeiro criou, nem no Blender nem no Python.
    for (int i = 0; i < 2; i++) {
        r = beside.run_file(folder + "/testes/sobras.py");
        check(r.ok() && r.output == "antes: 0 objetos, 0 malhas, 0 materiais\ndepois: 1 objetos, 1 malhas, 1 materiais\n", "cada pedido começa com o Blender vazio: " + r.output + r.say());
    }
    check(beside.run("resto = 1\n", "h.py").ok() && beside.run("print('resto' in globals())\n", "h.py").output == "False\n", "e sem as variáveis do script anterior");
    const std::string measured = blender_pieces(beside, folder);

    // 3. Cai, ou trava além do limite: é derrubado, e o pedido seguinte sobe outro.
    r = beside.run("import os\nos._exit(7)\n", "i.py");
    check(r.what == SidecarReply::Down && has(r.why, "Blender saiu com o código 7 no meio do pedido") && beside.pid() == 0 && !state(pid), "o script que derruba o Blender é queda: " + r.why);
    r = beside.run("print('voltou')\n", "j.py");
    check(r.ok() && r.output == "voltou\n" && beside.starts() == 2 && beside.pid() != pid, "e o pedido seguinte sobe outro Blender e funciona: " + r.say());
    opened.insert(pid = beside.pid());
    kill_one(pid);
    check(ended(pid), "o Blender morto de fora");
    r = beside.run("print('voltou')\n", "j.py");
    check(r.ok() && r.output == "voltou\n" && beside.starts() == 3 && beside.pid() != pid, "morto enquanto esperava, volta sozinho no pedido seguinte: " + r.say());
    opened.insert(pid = beside.pid());
    start = Clock::now();
    r = beside.run("while True:\n    pass\n", "k.py", {}, 1);
    check(r.what == SidecarReply::Down && has(r.why, "Blender passou de 1 s") && since(start) >= 1 && since(start) < 10 && !state(pid), "o script que não acaba é derrubado no limite de tempo: " + r.why);
    r = beside.run("print('voltou')\n", "j.py");
    check(r.ok() && r.output == "voltou\n" && beside.starts() == 4, "e o pedido seguinte funciona: " + r.say());
    opened.insert(pid = beside.pid());

    // Medidas para o guia: o tempo de um pedido pequeno, sozinho e em fila, e a memória do Blender parado.
    double alone = 1e9;
    for (int i = 0; i < 10; i++) {
        usleep(50000);                                      // a limpeza do pedido anterior já acabou
        start = Clock::now();
        check(beside.run("print(1)\n", "p.py").ok(), "pedido pequeno");
        alone = std::min(alone, since(start));
    }
    start = Clock::now();
    for (int i = 0; i < 50; i++) check(beside.run("print(1)\n", "p.py").ok(), "pedido pequeno");
    const double each = since(start) / 50;
    usleep(500000);
    const long rss = memory_kb(pid, "VmRSS:"), own = memory_kb(pid, "RssAnon:") + memory_kb(pid, "RssShmem:");

    // 4. Fecha junto: do jeito normal, com 'sair'; e, se o Ateliê morre de repente, o Blender também morre.
    start = Clock::now();
    const bool left = beside.close();
    const double down = since(start);
    check(left && beside.pid() == 0 && !state(pid), "ao fechar, o Blender recebe 'sair' e sai sozinho");
    pid = orphan({self(), "--host", "blender", folder});
    check(pid > 0 && ended(pid), "morto quem o abriu, o Blender não sobra");
    leaves_alone(*setup);
    printf("Blender %s: sobe em %.2f s, atende um pedido pequeno em %.2f ms, ou em %.1f ms cada quando vêm em fila, parado ocupa %ld MB (%ld MB só dele) e fecha em %.2f s\n",
           beside.version().c_str(), up, alone * 1000, each * 1000, rss >> 10, own >> 10, down);
    printf("%s", measured.c_str());
    return 0;
}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "", arg = argc > 2 ? argv[2] : "";
    if (mode == "--fake") return fake(arg);
    std::string why;
    if (mode == "--host") return host(arg == "blender" ? blender_setup(std::string(argv[3]) + "/espera.py", why).value() : fake_setup(arg));
    const std::string notes = (fs::temp_directory_path() / ("atelie-sidecar-" + std::to_string(getpid()) + ".nota")).string();
    setenv("ATELIE_TESTE_NOTA", notes.c_str(), 1);
    int code = 0;
    if (mode == "--blender") code = blender(arg);
    else messages(mode), answers(), pieces(), falls(), ceiling(), starts(mode), closes(notes);
    fs::remove(notes);
    usleep(200000);                                         // o que foi derrubado some em seguida; o que sobrasse continuaria aqui
    for (const int pid : opened)
        if (const char now = pid > 0 ? state(pid) : 0; now && now != 'Z') check(false, "sobrou o processo " + std::to_string(pid)), kill_one(pid);
    check(opened.size() > 2 || code == Skip, "o teste subiu programas");
    if (code == Skip) return code;
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : code;
}
