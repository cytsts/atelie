// SPDX-License-Identifier: MIT
// O depurador do lado do editor, sem tela: a mesa e o painel contra o `jogador` de verdade, sem janela, e contra um jogo de mentira que manda lixo.
// Uso: atelie_debug_panel_test <pasta> <jogador> <letra.ttf>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <thread>

#include "atelie/debug_panel.h"
#include "atelie/game_run.h"
#include "atelie/save.h"

using namespace atelie;
namespace fs = std::filesystem;
static int wrong = 0;
static void tell(bool ok, const std::string& what) { printf("%s %s\n", ok ? "certo:" : "ERRADO:", what.c_str()), fflush(stdout), wrong += !ok; }
// Primeiro a conta, que espera o jogo; depois as palavras, que dizem como ficou.
#define check(ok, ...) do { const bool good = (ok); tell(good, __VA_ARGS__); } while (false)
static void put(const fs::path& file, const std::string& text) { fs::create_directories(file.parent_path()), std::ofstream(file) << text; }

static const char* const Script = R"(local regras = incluir("scripts/regras.lua")
local passos, dados = 0, {vida = 3, lista = {7, 8}}

function comeco()
  dizer("nasceu")
end

function passo(segundos)
  passos = passos + 1
  local dobro = regras.dobro(passos)
  dados.passo = dobro

  if passos == 6 then
    local nada = nil
    dizer(nada.campo)
  end
end
)";
static const char* const Rules = "local regras = {}\nfunction regras.dobro(n)\n  local d = n * 2\n  return d\nend\nreturn regras\n";

struct Game {
    std::unique_ptr<Process> process;
    std::string password = DebugDesk::new_password();
    int port = 0;
    Game(const std::string& player, const fs::path& folder, const fs::path& copied = {}) {
        std::string why;
        std::vector<std::string> command{player, folder.string(), "--sem-janela", "--passos", "100", "--depurar", "0"};
        if (!copied.empty() && copied != folder) command.insert(command.end(), {"--atalhos-de", copied.string()});
        process = Process::start(command, why, {"ATELIE_DEPURAR_SENHA=" + password});
        constexpr std::string_view Waits = "Depurador: esperando em 127.0.0.1:";
        for (int i = 0; process && i < 4000 && !port && process->running(); i++, std::this_thread::sleep_for(std::chrono::milliseconds(5)))
            for (const auto& l : process->read()) if (l.text.starts_with(Waits)) std::from_chars(l.text.data() + Waits.size(), l.text.data() + l.text.size(), port); else puts(l.text.c_str());
    }
};
static std::vector<LogLine> heard;
static bool until(DebugDesk& d, const std::function<bool()>& right) {
    for (int i = 0; i < 4000 && !right(); i++, std::this_thread::sleep_for(std::chrono::milliseconds(5))) d.update([](LogLine l) { heard.push_back(std::move(l)); });
    return right();
}
static const DebugDesk::Row* row(const DebugDesk& d, const std::string& name) { for (const auto& r : d.rows) if (r.name == name) return &r; return nullptr; }
static size_t index(const DebugDesk& d, const std::string& name) { const auto* r = row(d, name); return r ? size_t(r - d.rows.data()) : size_t(-1); }
static std::string value(const DebugDesk& d, const std::string& name) { const auto* r = row(d, name); return r ? r->value : "?"; }
static std::string at(const DebugDesk& d) { return d.calls.empty() ? "?" : d.calls[0].file + ":" + std::to_string(d.calls[0].line); }

static void points(const fs::path& game, const fs::path& kept) {
    DebugDesk d;
    d.project = game, d.kept = kept;
    d.toggle("scripts/caixa.lua", 12);
    check(d.points["scripts/caixa.lua"].contains(13), "numa linha vazia, o ponto vai para a seguinte que tem código");
    d.condition("scripts/caixa.lua", 13, "passos == 3"), d.toggle("scripts/regras.lua", 3);
    DebugDesk other, again;
    other.project = game.parent_path() / "outro", other.kept = kept, other.load();
    check(other.points.empty(), "outro projeto não os vê");
    again.project = game, again.kept = kept, again.load();
    check(again.points == d.points && again.points["scripts/caixa.lua"][13] == "passos == 3", "e a próxima vez os acha, com a condição");
    d.toggle("scripts/caixa.lua", 13), d.toggle("scripts/regras.lua", 3);
    again.load();
    check(d.points.empty() && again.points.empty(), "tirados, não voltam");
    d.toggle("scripts/caixa.lua", 90);
    check(d.refused && d.points.empty(), "depois do fim não há onde parar: " + d.message);
    check(!fs::exists(game / "paradas.json"), "e nada vai para a pasta do projeto");
}

static void talk(const std::string& player, const fs::path& game, const fs::path& opened, const std::string& name) {
    heard.clear();
    DebugDesk d;
    d.project = game;
    d.toggle("scripts/caixa.lua", 10), d.condition("scripts/caixa.lua", 10, "passos == 3");
    Game g(player, opened, game);
    if (!g.port) return tell(false, name + ": o jogador não abriu");
    check(d.attach(g.port, g.password, opened), name + ": entra no jogo");
    check(until(d, [&] { return row(d, "dobro") || row(d, "passos"); }) && d.state() == DebugDesk::Paused && at(d) == "scripts/caixa.lua:10" && value(d, "passos") == "3", name + ": para no ponto, e só quando a condição vale: " + at(d) + ", passos " + value(d, "passos"));
    check(!heard.empty() && heard[0].text == "nasceu" && heard[0].file == "scripts/caixa.lua" && heard[0].line == 5 && heard[0].kind == LogLine::Said, name + ": o que o jogo diz chega, com o lugar");
    check(d.file == "scripts/caixa.lua" && d.lines.size() == 17, name + ": e o texto é o do script");
    const auto step = [&](const char* how) { const int before = d.stops(); d.go(how); return until(d, [&] { return d.stops() > before && !d.rows.empty() && !d.calls.empty(); }); };
    check(step("stepIn") && until(d, [&] { return row(d, "n"); }) && at(d) == "scripts/regras.lua:3" && value(d, "n") == "3" && d.calls.size() >= 2, name + ": entra na função, no outro arquivo: " + at(d));
    d.choose(1);
    check(until(d, [&] { return row(d, "segundos"); }) && d.file == "scripts/caixa.lua", name + ": na pilha, olha quem chamou");
    check(step("stepOut") && at(d).starts_with("scripts/caixa.lua:1"), name + ": sai dela: " + at(d));
    check(step("next") && until(d, [&] { return row(d, "dados"); }) && d.calls[0].file == "scripts/caixa.lua", name + ": passa por cima: " + at(d));
    d.open(index(d, "dados"));
    check(until(d, [&] { return row(d, "vida"); }) && value(d, "vida") == "3", name + ": abre a tabela");
    d.set(index(d, "vida"), "vida_errada +");
    check(until(d, [&] { return d.refused; }), name + ": a conta errada é recusada: " + d.message);
    d.set(index(d, "vida"), "40 + 2");
    check(until(d, [&] { return value(d, "vida") == "42"; }), name + ": muda um valor de dentro dela");
    d.set(index(d, "lugar.em"), "{30, 40}");
    check(until(d, [&] { return value(d, "lugar.em").find("30") != std::string::npos; }), name + ": e um campo da peça: " + value(d, "lugar.em"));
    const int before = d.stops();
    d.go("continue");
    check(until(d, [&] { return d.stops() > before && !d.calls.empty(); }) && d.refused && at(d) == "scripts/caixa.lua:15" && d.message.starts_with("Parou no erro"), name + ": para sozinho no erro: " + at(d) + " " + d.message);
    check(std::any_of(heard.begin(), heard.end(), [](const LogLine& l) { return l.kind == LogLine::Error && l.line == 15; }), name + ": que também vai para o registro");
    d.go("continue");
    check(until(d, [&] { return d.state() == DebugDesk::Off; }), name + ": o jogo vai até o fim, e a conversa acaba");
    for (int i = 0; i < 2000 && g.process->running(); i++) g.process->read(), std::this_thread::sleep_for(std::chrono::milliseconds(5));
    check(!g.process->running(), name + ": o jogador fechou");
}

static void liars(const fs::path& game) {
    const auto says = [&](const std::string& what, const std::string& name) {
        const int door = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in a{};
        a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t size = sizeof a;
        if (bind(door, reinterpret_cast<sockaddr*>(&a), sizeof a) || listen(door, 1) || getsockname(door, reinterpret_cast<sockaddr*>(&a), &size)) return tell(false, name);
        DebugDesk d;
        d.project = game, d.attach(ntohs(a.sin_port), DebugDesk::new_password(), game);
        const int one = accept(door, nullptr, nullptr);
        const ssize_t sent = ::send(one, what.data(), what.size(), MSG_NOSIGNAL);
        check(sent == ssize_t(what.size()) && until(d, [&] { return d.state() == DebugDesk::Off; }) && d.refused, name + ": " + d.message);
        close(one), close(door);
    };
    says("GET / HTTP/1.1\r\n\r\n", "outro protocolo");
    says("Content-Length: 99999999999\r\n\r\n", "mensagem grande demais");
    says(std::string(9000, 'x'), "cabeçalho sem fim");
    says("Content-Length: 3\r\n\r\n{]}", "JSON torto");
    DebugDesk d;
    check(!d.attach(1, DebugDesk::new_password(), game) && d.refused && d.state() == DebugDesk::Off, "ninguém na porta: " + d.message);
    check(DebugDesk::new_password().size() == 48 && DebugDesk::new_password() != DebugDesk::new_password(), "cada jogo tem a sua senha");
}

static void panel(const std::string& player, const fs::path& game, Brush& brush) {
    DebugPanel p;
    p.desk.project = game;
    const Rect body{0, 0, 1000, 600};
    const auto spot = [&](const std::string& id) { p.paint(brush, body); for (const auto& s : p.spots()) if (s.id == id) return &s; return static_cast<const RunPanel::Spot*>(nullptr); };
    const auto tap = [&](const std::string& id) { const auto* s = spot(id); if (s) p.tap(s->box.x + 4, s->box.y + 4); else tell(false, "falta " + id); };
    const auto field = [&](const std::string& kind, const std::string& name) { for (size_t i = 0; i < p.desk.rows.size(); i++) if (p.desk.rows[i].name == name) return tap("linha " + kind + " " + std::to_string(i)); tell(false, "falta " + name); };
    const auto type = [&](const std::string& text) { p.write(std::vector<char32_t>(200, 8)), p.write({text.begin(), text.end()}), p.enter(); };
    bool open = true;
    p.playing = [&] { return open; };
    check(spot("parar") && !spot("depurar"), "com o jogo aberto e o depurador fora, o que se pode é parar");
    open = false, p.look_up(), tap("linha arquivo 0");
    check(p.desk.file == "scripts/caixa.lua" && spot("linha margem 9"), "o clique num script mostra o texto dele");
    tap("linha margem 9");
    check(spot("linha margem 9")->lit && spot("linha ponto 0"), "o clique na margem põe o ponto");
    tap("condicao"), type("passos == 2");
    check(p.desk.points["scripts/caixa.lua"][9] == "passos == 2", "e a condição se escreve");
    std::unique_ptr<Game> g;
    p.start = [&] { g = std::make_unique<Game>(player, game), p.desk.attach(g->port, g->password, game); };
    tap("depurar");
    check(until(p.desk, [&] { return index(p.desk, "passos") != size_t(-1); }) && spot("linha texto 9")->lit && spot("seguir") && spot("linha pilha 0"), "parado, a linha atual, a pilha e os botões aparecem");
    const auto step = [&](const char* how) { const int before = p.desk.stops(); p.desk.go(how); return until(p.desk, [&] { return p.desk.stops() > before && !p.desk.calls.empty(); }); };
    tap("condicao"), p.write(std::vector<char32_t>(200, 8)), p.write({U'p', U'a'});
    check(step("stepIn") && step("stepIn") && spot("linha texto 1") && p.typing() && p.desk.calls[0].file == "scripts/regras.lua", "parar noutro script não apaga a condição que se escreve: " + (p.desk.calls.empty() ? "sem pilha" : p.desk.calls[0].file + ":" + std::to_string(p.desk.calls[0].line)) + (p.typing() ? "" : ", campo fechado"));
    p.write({U's', U's', U'o', U's', U' ', U'=', U'=', U' ', U'2'}), p.enter();
    check(p.desk.points["scripts/caixa.lua"][9] == "passos == 2" && !p.desk.points.contains("scripts/regras.lua"), "e ela fica no ponto em que se começou: " + p.desk.points["scripts/caixa.lua"][9]);
    check(step("stepOut"), "volta a quem chamou");
    check(until(p.desk, [&] { return index(p.desk, "passos") != size_t(-1); }), "e as variáveis voltam");
    field("valor", "passos"), type("5");
    check(until(p.desk, [&] { return value(p.desk, "passos") == "5"; }), "o clique no valor o muda");
    tap("lista");
    check(spot("linha arquivo 0"), "parado, os scripts também se abrem");
    tap("lista"), tap("linha margem 9"), tap("seguir");
    check(until(p.desk, [&] { return p.desk.refused && !p.desk.calls.empty(); }) && spot("linha texto 15")->lit, "e o erro para na linha dele");
    p.desk.detach(), g.reset();
    check(spot("depurar"), "sem jogo, volta o botão");
}

// Um jogo de mentira: fala, espera um arquivo e fala de novo.
static void hush(const fs::path& base) {
    const fs::path program = base / "fala", go = base / "segue", told = base / "disse";
    put(program, "#!/bin/sh\necho antes\ntouch '" + told.string() + "'\nwhile [ ! -e '" + go.string() + "' ]; do sleep .01; done\necho depois\n");
    fs::permissions(program, fs::perms::owner_all), fs::create_directories(base / "nada");
    std::string why, heard;
    auto run = GameRun::start({program, base / "nada", base / "partidas", "", true, DebugDesk::new_password()}, {}, why);
    if (!run) return tell(false, why);
    const auto turn = [&](int times) { for (int i = 0; i < times && run->update([&](LogLine l) { heard += l.text + "|"; }); i++) std::this_thread::sleep_for(std::chrono::milliseconds(5)); };
    run->debugger_inside(true);
    for (int i = 0; i < 2000 && !fs::exists(told); i++) turn(1);
    turn(4), run->debugger_inside(false), turn(4);
    check(heard.empty(), "com o depurador dentro, o que o script diz não se repete: " + heard);
    put(go, ""), turn(2000);
    check(heard == "depois|O jogo fechou.|", "e, sem ele, volta ao registro: " + heard);
}

int main(int argc, char** argv) {
    if (argc != 4) return 2;
    const fs::path folder = fs::absolute(argv[1]), game = folder / "jogo", copy = folder / "copia";
    fs::remove_all(folder), fs::create_directories(folder / "pessoa"), setenv("XDG_DATA_HOME", (folder / "pessoa").c_str(), 1);
    put(game / "projeto.toml", "[projeto]\nformato = 1\nnome = \"Prova\"\ncena = \"cenas/inicio.cena.toml\"\npontos_por_metro = 16\njanela = [320, 240]\n");
    put(game / "cenas/inicio.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[caixa]\nnome = \"Caixa\"\nlugar.em = [10, 20]\nscript.arquivo = \"scripts/caixa.lua\"\n");
    put(game / "scripts/caixa.lua", Script), put(game / "scripts/regras.lua", Rules);
    Brush brush;
    if (!brush.open({argv[3]})) return 2;
    brush.begin(1000, 600);
    points(game, folder / "ajustes/paradas.json"), liars(game), talk(argv[2], game, game, "o projeto"), panel(argv[2], game, brush);
    std::string why;
    const auto made = LinkedCopy::make(game, {{"cenas/inicio.cena.toml", read_safely((game / "cenas/inicio.cena.toml").string(), why)}}, why);
    check(made != nullptr, "a cópia de atalhos");
    if (made) talk(argv[2], game, made->folder(), "a cópia");
    hush(folder / "fala");
    return wrong ? 1 : 0;
}
