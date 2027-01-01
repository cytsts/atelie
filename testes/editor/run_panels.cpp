// SPDX-License-Identifier: MIT
// O que roda fora da janela, sem tela: o processo filho, a cópia de atalhos, o registro e os testes do projeto. O filho de mentira é este mesmo programa.
// Uso: atelie_run_panels_test <pasta> <testar> <letra.ttf>
#include <unistd.h>

#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <thread>

#include "atelie/game_run.h"
#include "atelie/run_panels.h"
#include "atelie/map_tree.h"
#include "atelie/save.h"

using namespace atelie;
namespace fs = std::filesystem;
static int wrong = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "certo:" : "ERRADO:", what.c_str()), wrong += !ok; }
static void nap() { std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void put(const fs::path& file, const std::string& text) { fs::create_directories(file.parent_path()), std::ofstream(file) << text; }
static std::string text(const fs::path& file) { std::string why; return read_safely(file.string(), why).value_or("?"); }

// O filho de mentira, que faz o que o primeiro argumento manda; o que o `GameRun` acrescenta não lhe interessa.
static int child(const std::string& what) {
    if (what == "fala") return puts("uma"), fputs("duas\n", stderr), fputs("sem quebra", stdout), 0;
    if (what == "cala") return pause(), 0;
    if (what == "trava") { signal(SIGTERM, SIG_IGN), puts("pronto"), fflush(stdout); for (;;) pause(); }
    if (what == "neto") { if (!fork()) for (;;) pause(); return puts("deixei um"), 0; }
    if (what == "cai") return fflush(stdout), signal(SIGSEGV, SIG_DFL), raise(SIGSEGV), 0;
    if (what == "muito") { for (int i = 0; i < 100000; i++) puts(LogLine{LogLine::Kind(i % 3), "linha número " + std::to_string(i), "scripts/a.lua", i + 1}.write().c_str()); return 0; }
    return 7;
}
struct Told { std::vector<Process::Line> lines; std::unique_ptr<Process> process; };
static Told whole(const std::string& me, const std::string& what) {
    std::string why;
    Told t{{}, Process::start({me, "--filho", what}, why)};
    for (const double end = now() + 20; t.process && now() < end; nap()) {
        for (auto& l : t.process->read()) t.lines.push_back(std::move(l));
        if (!t.process->running()) break;
    }
    return t;
}
static bool gone(int id) { for (int i = 0; i < 200; i++, nap()) if (kill(id, 0)) return true; return false; }

static void processes(const std::string& me) {
    std::string why;
    check(!Process::start({"/nao/ha"}, why) && why.find("/nao/ha") == 0, "o programa que não há diz por quê");
    auto t = whole(me, "fala");
    check(t.lines.size() == 3 && t.process->well() && t.process->ending().empty(), "as linhas chegam, também a última sem quebra");
    check(t.lines.size() == 3 && (t.lines[0].error || t.lines[1].error || t.lines[2].error), "e a saída de erro se distingue");
    t = whole(me, "cai");
    check(!t.process->well() && t.process->ending().starts_with("caiu"), "quem cai diz que caiu: " + t.process->ending());
    check(whole(me, "outro").process->ending() == "saiu com o código 7", "e o código de quem sai com erro");
    double begin = now();
    t = whole(me, "neto");
    check(t.process->well() && now() - begin < 5, "o neto que segura o cano não prende ninguém");
    auto quiet = Process::start({me, "--filho", "cala"}, why);
    begin = now();
    check(quiet->read().empty() && quiet->running() && now() - begin < .05, "ler de quem cala não espera");
    quiet->stop();
    check(!quiet->running() && quiet->stopped(), "e ele se encerra");
    auto stuck = Process::start({me, "--filho", "trava"}, why);
    while (stuck->read().empty()) nap();
    begin = now(), stuck.reset();
    check(now() - begin < 2, "quem não atende ao pedido sai à força");
    // Quem abriu morre de repente: o filho vai junto.
    int ends[2];
    check(!pipe(ends), "cano");
    const int middle = fork();
    if (!middle) {
        auto one = Process::start({me, "--filho", "cala"}, why);
        const std::string id = std::to_string(getpid()) + "\n";
        if (write(ends[1], id.data(), id.size()) < 0) _exit(1);
        for (;;) pause();
    }
    char got[32];
    check(read(ends[0], got, sizeof got) > 0, "o do meio abriu o dele");
    std::ifstream list("/proc/" + std::to_string(middle) + "/task/" + std::to_string(middle) + "/children");
    int grandchild = 0;
    list >> grandchild, kill(middle, SIGKILL), ::close(ends[0]), ::close(ends[1]);
    check(grandchild > 0 && gone(grandchild), "quem abriu morreu, e o filho morreu junto");
}
static void copies(const fs::path& folder) {
    const fs::path game = folder / "jogo", out = folder / "fora.txt";
    put(game / "projeto.toml", "antes"), put(game / "cenas/a.cena.toml", "gravada"), put(game / "scripts/fundo/b.lua", "return 1"), put(game / ".git/x", "x"), put(out, "segredo");
    fs::create_symlink(out, game / "atalho.txt");
    std::string why;
    auto copy = LinkedCopy::make(game, {{"cenas/a.cena.toml", "na mão"}, {"mapas/novo.mapa.toml", "novo"}, {"scripts/fundo/b.lua", std::nullopt}}, why);
    check(copy != nullptr, "a cópia se monta " + why);
    if (!copy) return;
    const fs::path at = copy->folder();
    check(text(at / "cenas/a.cena.toml") == "na mão" && text(at / "mapas/novo.mapa.toml") == "novo" && !fs::exists(at / "scripts/fundo/b.lua") && !fs::exists(at / ".git"), "nela está o que o editor tem na mão");
    check(text(game / "cenas/a.cena.toml") == "gravada" && text(game / "scripts/fundo/b.lua") == "return 1", "e o projeto não mudou");
    check(fs::is_symlink(at / "projeto.toml") && !stays_in(at / "projeto.toml", at), "o resto são atalhos, que sem aviso ficam fora da pasta");
    plays_copy_of(at, game);
    check(stays_in(at / "projeto.toml", at) && stays_in(at / "cenas/a.cena.toml", at), "avisado, são do projeto");
    check(!stays_in(at / "atalho.txt", at) && !stays_in(at / "../x", at) && !stays_in(out, at), "e o que sai do projeto continua fora");
    check(!stays_in(game / "projeto.toml", folder / "outra"), "só nessa pasta");
    check(!LinkedCopy::make(game, {{"../fuga.txt", "x"}}, why) && !fs::exists(fs::temp_directory_path() / "fuga.txt"), "nada se grava fora da cópia");
    put(folder / "outra/c.cena.toml", "de verdade"), fs::create_directory_symlink(folder / "outra", game / "ligada");
    check(!LinkedCopy::make(game, {{"ligada/c.cena.toml", "na mão"}}, why) && why.find("atalho") != why.npos && text(folder / "outra/c.cena.toml") == "de verdade", "por uma pasta que é atalho, não se grava no arquivo de verdade: " + why);
    check(LinkedCopy::make(game, {{"./cenas/a.cena.toml", "na mão"}}, why) && text(game / "cenas/a.cena.toml") == "gravada", "nem por um caminho escrito de outro jeito");
    copy.reset();
    check(!fs::exists(at) && text(game / "projeto.toml") == "antes", "a cópia some, e o projeto fica");
}
static void logs(const std::string& me, Brush& brush) {
    LogLine l{LogLine::Error, "um\tdois\nnuma \\ só", "a\tb.lua", 12};
    const auto back = LogLine::read(l.write());
    check(back && back->text == l.text && back->file == l.file && back->line == 12 && back->kind == LogLine::Error && l.write().find('\n') == std::string::npos, "a linha do registro vai e volta");
    check(!LogLine::read("registro\tnada\ta\t1\tb") && !LogLine::read("qualquer coisa"), "e a que não é dele se recusa");
    const auto place = [](const std::string& s) { LogLine one{LogLine::Error, s, "", 0}; one.find_place(); return one.file + ":" + std::to_string(one.line); };
    check(place("scripts/a b.lua, linha 4: parou") == "scripts/a b.lua:4" && place("cenas/rua.cena.toml: linha 9, caixa: falta") == "cenas/rua.cena.toml:9" && place("mapas/x.mapa.toml: não abre") == "mapas/x.mapa.toml:0" && place("Não deu. Veja: nada") == ":0", "o lugar se acha no texto");

    LogPanel panel;
    std::string opened;
    panel.open_file = [&](const std::string& f, int n) { opened = f + ":" + std::to_string(n); };
    const Rect body{0, 0, 900, 400};
    std::string why;
    const double begin = now();
    double worst = 0;
    auto game = Process::start({me, "--filho", "muito"}, why);
    for (bool on = true; on && now() - begin < 30;) {       // como a janela: um quadro lê, guarda e desenha
        const double frame = now();
        for (const auto& one : game->read()) panel.desk.add(*LogLine::read(one.text));
        on = game->running(), brush.begin(900, 400), panel.paint(brush, body);
        worst = std::max(worst, now() - frame);
    }
    printf("cem mil linhas em %.2f s; o pior quadro, %.0f ms\n", now() - begin, worst * 1000);
    check(panel.desk.total() == 100000 && worst < .25, "cem mil linhas entram sem travar");
    check(panel.desk.at(panel.desk.size() - 1).what.text == "linha número 99999" && panel.spots().back().text == "linha número 99999", "e a última fica à vista");
    const double search = now();
    panel.write({U'N', U'Ú', U'M', U'E', U'R', U'O', U' ', U'7', U'7', U'7', U'7'});
    check(panel.desk.size() == 11 && now() - search < 3, "a procura não liga para maiúscula: " + std::to_string(panel.desk.size()));
    panel.place(brush, body);
    const auto spot = [&](const std::string& id) { for (const auto& s : panel.spots()) if (s.id == id) return s.box; return Rect{}; };
    const auto tap = [&](const std::string& id) { const Rect r = spot(id); panel.tap(r.x + 3, r.y + 3), panel.place(brush, body); };
    tap("linha 0");
    check(opened == "scripts/a.lua:7778" && panel.desk.picked(), "um clique abre o arquivo na linha: " + opened);
    tap("avisos"), tap("erros");
    check(panel.desk.size() == 3, "o filtro deixa um tipo: " + std::to_string(panel.desk.size()));
    tap("avisos"), tap("erros"), panel.cancel(), panel.place(brush, body);
    panel.press(RunPanel::Key::PageUp);
    const size_t stays = panel.desk.top();
    panel.desk.add({LogLine::Said, "chegou", "", 0}), panel.desk.add({LogLine::Said, "chegou", "", 0});
    check(panel.desk.top() == stays && panel.desk.at(panel.desk.size() - 1).times == 2, "quem rolou para cima fica onde está, e a repetida se conta");
    panel.press(RunPanel::Key::End);
    check(panel.desk.top() > stays, "End volta a acompanhar");
    for (int i = 0; i < 150000; i++) panel.desk.add({LogLine::Warning, std::to_string(i), "", 0});
    check(panel.desk.total() == LogDesk::Most && panel.desk.size() == LogDesk::Most && panel.desk.count(LogLine::Warning) >= 150000, "o registro tem teto");
    tap("limpar");
    check(!panel.desk.total() && !panel.desk.size() && !panel.desk.picked(), "e se limpa");
}
static void tests(const fs::path& folder, const fs::path& program, Brush& brush) {
    const fs::path game = folder / "provas";
    put(game / "testes/a.lua", "teste(\"soma\", function() dizer(\"oi\\n  ok    intruso\") assert(1 + 1 == 2) end)\n\nteste(\"erra\", function()\n  assert(1 == 2)\nend)\nteste(\"soma de novo\", function() end)\n");
    put(game / "testes/b.lua", "teste(\"demora\", function() local n = 0 while true do n = n + 1 end end)\n");
    TestsPanel panel;
    TestsDesk& d = panel.desk;
    const Rect body{0, 0, 900, 400};
    std::string opened;
    panel.open_file = [&](const std::string& f, int n) { opened = f + ":" + std::to_string(n); };
    d.project = game, d.look();
    check(d.refused && !d.message.empty(), "sem o programa dos testes, diz o que falta");
    d.program = program;
    const auto until = [&](const std::function<bool()>& ok) { for (const double end = now() + 40; now() < end; nap()) { d.update(); if (ok()) return true; } return false; };
    const auto state = [&](const char* name) { for (const auto& t : d.tests) if (t.name == name) return int(t.state); return -1; };
    d.look();
    check(until([&] { return d.tests.size() == 4; }) && state("soma") == TestsDesk::Waiting, "a lista vem sem rodar nenhum: " + std::to_string(d.tests.size()));
    until([&] { return !d.update(); });
    d.run();
    check(until([&] { return state("demora") == TestsDesk::Running; }), "um teste aparece em andamento");
    check(state("soma") == TestsDesk::Right && state("erra") == TestsDesk::Fallen && state("soma de novo") == TestsDesk::Right, "e os de antes, certos e caídos");
    d.stop();
    check(!d.busy() && state("demora") == TestsDesk::Waiting && d.message.starts_with("Parado"), "dá para parar no meio: " + d.message);
    panel.place(brush, body);
    const auto tap = [&](const std::string& id) { for (const auto& s : panel.spots()) if (s.id == id) { const Rect r = s.box; panel.tap(r.x + 3, r.y + 3); break; } panel.place(brush, body); };
    tap("linha 1");
    check(opened == "testes/a.lua:4" && !d.tests[1].why.empty(), "o caído abre na linha: " + opened + " " + d.tests[1].why);
    tap("linha 0"), tap("abrir");
    check(opened == "testes/a.lua:1" && d.tests[0].said == "oi\n  ok    intruso\n" && d.tests.size() == 4, "o certo abre onde está escrito, e guarda o que disse");
    d.run(0);
    check(d.busy() && state("erra") == TestsDesk::Fallen && until([&] { return !d.busy(); }) && state("soma") == TestsDesk::Right && state("soma de novo") == TestsDesk::Right, "roda um só, pelo nome inteiro: " + d.message);
    put(game / "testes/b.lua", "teste(\"outro\", function() end)\n"), d.run();
    check(until([&] { return !d.busy(); }) && state("demora") == -1 && state("outro") == TestsDesk::Right && d.message == "1 caiu.", "o que saiu do projeto sai da lista: " + d.message);
    brush.begin(900, 400), panel.paint(brush, body);
    check(!brush.quads.empty(), "e se desenha");
}
int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--filho") return child(argv[2]);
    if (argc != 4) return 2;
    const fs::path folder = fs::absolute(argv[1]);
    fs::remove_all(folder), fs::create_directories(folder);
    Brush brush;
    if (!brush.open({argv[3]})) return 2;
    brush.begin(900, 400);
    const std::string me = fs::canonical("/proc/self/exe").string();
    processes(me), copies(folder), logs(me, brush), tests(folder, fs::absolute(argv[2]), brush);
    return wrong ? 1 : 0;
}
