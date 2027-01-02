// SPDX-License-Identifier: MIT
// O pacote pelo painel, sem tela: o mesmo `exportar.py` do terminal, igual byte a byte, com o que falta à vista.
// Uso: atelie_export_panel_test <pasta> <jogador> <letra.ttf> <exportar.py>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <thread>

#include "atelie/debug_panel.h"

using namespace atelie;
namespace fs = std::filesystem;
static int wrong = 0;
static void tell(bool ok, const std::string& what) { printf("%s %s\n", ok ? "certo:" : "ERRADO:", what.c_str()), fflush(stdout), wrong += !ok; }
static void put(const fs::path& file, const std::string& text) { fs::create_directories(file.parent_path()), std::ofstream(file) << text; }
static std::string bytes(const fs::path& file) { std::ifstream in(file, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }
static void nap() { std::this_thread::sleep_for(std::chrono::milliseconds(20)); }

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    const fs::path folder = fs::absolute(argv[1]), game = folder / "jogo", player = fs::absolute(argv[2]);
    fs::remove_all(folder);
    put(game / "projeto.toml", "[projeto]\nformato = 1\nnome = \"Prova do Pacote\"\ncena = \"cenas/inicio.cena.toml\"\npontos_por_metro = 16\njanela = [320, 240]\n");
    put(game / "cenas/inicio.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n");
    put(game / "arte/caixa.png", "uma figura de prova");
    Brush brush;
    if (!brush.open({argv[3]})) return 2;
    brush.begin(900, 400);
    ExportPanel p;
    const Rect body{0, 0, 900, 300};
    const auto spot = [&](const std::string& id) { p.paint(brush, body); for (const auto& s : p.spots()) if (s.id == id) return &s; return static_cast<const RunPanel::Spot*>(nullptr); };
    const auto tap = [&](const std::string& id) { const auto* s = spot(id); if (s) p.tap(s->box.x + 4, s->box.y + 4); else tell(false, "falta " + id); };
    const auto wait = [&] { bool moved = false; while (p.desk.busy()) moved |= p.desk.message.find("Montando") == 0, p.desk.update(), nap(); return moved; };
    std::string why, opened, asked, blocked = "há mudança sem gravar";
    p.desk.program = player, p.desk.script = argv[4], p.desk.project = game;
    p.desk.open_folder = [&](const fs::path& at) { opened = at.string(); };
    p.open_file = [&](const std::string& file, int) { asked = file; };
    p.ready = [&] { return blocked; };
    put(folder / "copia/ferramentas/exportar.py", "");
    tell(find_script(folder / "copia/build/jogador", "exportar.py") == folder / "copia/ferramentas/exportar.py", "acha o exportar.py do Ateliê");
    tap("exportar");
    tell(!p.desk.busy() && p.desk.refused && p.desk.message == blocked, "com mudança sem gravar, não exporta");
    blocked.clear();
    tell(!spot("pasta"), "sem a janela do sistema, não há o botão da pasta");
    p.ask_folder = [&](const std::function<void(const fs::path&)>& then) { then(folder / "janela"); };
    tap("pasta");
    for (const std::string kind : {"tar", "deb", "rpm"}) {
        tap(kind), tap("exportar");
        const bool moved = wait();
        if (kind == "rpm" && p.desk.refused && p.desk.message.find("rpm-build") != std::string::npos) { tell(true, "aqui falta o programa que faz o .rpm, e o painel diz qual"); continue; }
        tell(moved && !p.desk.refused && fs::is_regular_file(p.desk.made) && opened == (folder / "janela").string(), kind + ": feito, com o andamento, e a pasta se abre: " + p.desk.message);
        const auto same = Process::start({"/usr/bin/env", "python3", "-B", p.desk.script.string(), player.string(), game.string(), "--tipo", kind, "--para", (folder / "comando").string()}, why);
        while (same && same->running()) same->read(), nap();
        const std::string mine = bytes(p.desk.made);
        tell(mine.size() > 1000000 && mine == bytes(folder / "comando" / p.desk.made.filename()), kind + ": igual ao do comando, byte a byte");
    }
    tap("deb"), tap("exportar"), wait();
    tell(p.desk.lacks.size() == 1 && p.desk.lacks[0].file == "arte/caixa.png", "a arte sem crédito aparece");
    tap("linha 0");
    tell(asked == "arte/caixa.png", "e o clique abre o arquivo dela");
    put(game / "arte/letra.ttf", "uma letra sem licença"), opened.clear();
    tap("tar"), tap("exportar"), wait();
    tell(p.desk.refused && opened.empty() && p.desk.made.empty() && !p.desk.lacks.empty() && p.desk.lacks.back().wrong, "o que impede o pacote também se diz: " + p.desk.message);
    fs::remove(game / "arte/letra.ttf");
    tap("exportar"), tap("parar");
    tell(!p.desk.busy() && p.desk.refused && opened.empty(), "e para no meio: " + p.desk.message);

    // O programa de arquivos da pessoa: recebe a pasta como está escrita, sem passar por shell.
    const fs::path odd = folder / "com espaço; $(x)", seen = folder / "aberta";
    put(folder / "programas/xdg-open", "#!/bin/sh\nprintf %s \"$1\" > \"$ABERTA\"\n");
    fs::permissions(folder / "programas/xdg-open", fs::perms::owner_all);
    setenv("PATH", ((folder / "programas").string() + ":/usr/bin:/bin").c_str(), 1), setenv("ABERTA", seen.c_str(), 1);
    open_outside(odd);
    for (int i = 0; i < 200 && bytes(seen) != odd.string(); i++) nap();
    tell(bytes(seen) == odd.string(), "abre a pasta no programa de arquivos");
    return wrong ? 1 : 0;
}
