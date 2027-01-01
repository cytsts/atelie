// SPDX-License-Identifier: MIT
// Os arquivos do projeto, sem janela: a árvore, criar, mudar o nome com quem o cita, a lixeira do sistema, o que é recusado, a pasta de dez mil arquivos, o
// comando do editor de texto e a pergunta. Nada sai da pasta deste teste: a lixeira é a de XDG_DATA_HOME, e a de outro disco é a de /dev/shm.
#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <thread>

#include "atelie/ask.h"
#include "atelie/event.h"
#include "atelie/files_panel.h"
#include "atelie/save.h"
#include "atelie/scene.h"
#include "atelie/text_editor.h"
#include "atelie/tilemap.h"

using namespace atelie;
namespace fs = std::filesystem;
using Kind = FilesDesk::Kind;
using New = FilesDesk::New;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static void put(const fs::path& file, const std::string& text) { fs::create_directories(file.parent_path()), std::ofstream(file) << text; }
static std::string text_of(const fs::path& file) { std::string why; return read_safely(file.string(), why).value_or("?" + why); }
static bool shows(const FilesDesk& d, const std::string& file) { for (const auto& r : d.rows()) if (r.file == file) return true; return false; }

static void tree(const fs::path& root) {
    FilesDesk d;
    d.show(root);
    check(d.rows().size() == 7 && d.rows()[0].file == "arte" && d.rows().back().file == "projeto.toml", "a raiz: as pastas antes, e sem o que começa por ponto");
    d.turn("cenas");
    check(shows(d, "cenas/vila.cena.toml"), "a pasta aberta mostra o que tem");
    check(!d.refresh(), "sem mudança, nada a dizer");
    put(root / "cenas/de-fora.cena.toml", "");
    check(d.refresh() && shows(d, "cenas/de-fora.cena.toml"), "o arquivo que outro programa criou aparece");
    fs::remove(root / "cenas/de-fora.cena.toml");
    check(d.refresh() && !shows(d, "cenas/de-fora.cena.toml"), "e o que ele tirou some, mesmo no mesmo instante do relógio do disco");
    d.turn("cenas");
    check(!shows(d, "cenas/vila.cena.toml"), "outro clique fecha");
    d.turn("fora");
    check(!shows(d, "fora/segredo.txt"), "a pasta que é atalho para fora não se abre");
    check(FilesDesk::kind_of("fichas/item.tipo.toml") == Kind::Cards && FilesDesk::kind_of("eventos/a.evento.toml") == Kind::Event && FilesDesk::kind_of("outra/a.evento.toml") == Kind::Text && FilesDesk::kind_of("A.PNG") == Kind::Picture && FilesDesk::kind_of("a.exe") == Kind::Other, "o que cada um é, pelo nome");

    std::string why;
    check(d.find("cenas/vila.cena.toml", why) == "cenas/vila.cena.toml" && d.find(root / "cenas/vila.cena.toml", why) == "cenas/vila.cena.toml", "o caminho vem de dentro ou inteiro");
    for (const char* bad : {"../fora.txt", "cenas/../../fora.txt", "/etc/passwd", "fora/segredo.txt", "atalho.txt", "nao-ha.txt", ""}) check(d.find(bad, why).empty() && !why.empty(), std::string("devia recusar: ") + bad);
}
static void make(const fs::path& root) {
    FilesDesk d;
    d.show(root);
    std::string made;
    Flaws flaws;
    check(d.create(New::Scene2D, "cenas", "gruta", made).empty() && made == "cenas/gruta.cena.toml" && d.chosen == made && shows(d, made) && Scene::load((root / made).string(), flaws), "a cena 2D nova abre, e fica escolhida");
    check(d.create(New::Scene3D, "cenas", "torre.cena.toml", made).empty() && made == "cenas/torre.cena.toml" && Scene::load((root / made).string(), flaws), "a 3D também, com o fim já escrito");
    check(d.create(New::Map, "mapas", "gruta", made).empty() && TileMap::load((root / made).string(), flaws), "o mapa novo abre" + (flaws.empty() ? "" : ": " + flaws[0].say()));
    check(d.create(New::Event, "eventos", "placa", made).empty() && EventFile::load((root / made).string(), flaws), "o evento novo abre, e a pasta eventos nasce" + (flaws.empty() ? "" : ": " + flaws[0].say()));
    check(d.create(New::Folder, "", "extra", made).empty() && fs::is_directory(root / "extra"), "a pasta nova");
    check(d.create(New::Text, "extra", "leia.md", made).empty() && made == "extra/leia.md", "o texto com outro fim fica com ele");
    const std::string before = text_of(root / "cenas/vila.cena.toml");
    check(!d.create(New::Scene2D, "cenas", "vila", made).empty() && text_of(root / "cenas/vila.cena.toml") == before, "o que já existe não se cria de novo nem muda");
    for (const char* bad : {"", "a/b", "..", ".oculto", "../x", "a\nb", "a\"b", " a", "a\\b"}) check(!d.create(New::Text, "", bad, made).empty(), std::string("devia recusar o nome: ") + bad);
    check(!d.create(New::Text, "fora", "x", made).empty() && !d.create(New::Text, "..", "x", made).empty(), "nem numa pasta de fora");
}
static void names(const fs::path& root) {
    FilesDesk d;
    d.show(root), d.turn("arte");
    const auto cites = d.cites("arte/baú.png");
    std::string seen;
    for (const auto& c : cites) seen += c.file + ":" + std::to_string(c.line) + (c.sure ? "! " : "? ");
    check(seen == "arte/fichas.toml:2? cenas/vila.cena.toml:5! scripts/a.lua:1! scripts/a.lua:2? ", "quem cita a imagem, a linha e se dá para trocar: " + seen);
    std::string to, left;
    check(d.renamed("arte/baú.png", "cofre.png", to).empty() && to == "arte/cofre.png", "o nome novo, na mesma pasta");
    for (const char* bad : {"grande-baú.png", "baú.png", "../x.png", "x.lua", "x", ""}) check(!d.renamed("arte/baú.png", bad, to).empty(), std::string("devia recusar mudar para: ") + bad);
    check(!d.renamed("projeto.toml", "outro.toml", to).empty(), "projeto.toml não muda");
    check(d.rename("arte/baú.png", "arte/cofre.png", true, left).empty() && left.empty() && fs::exists(root / "arte/cofre.png") && !fs::exists(root / "arte/baú.png") && d.chosen == "arte/cofre.png", "mudou");
    check(text_of(root / "cenas/vila.cena.toml").find("imagem.arquivo = \"arte/cofre.png\"") != std::string::npos, "e a cena acompanha");
    check(text_of(root / "scripts/a.lua") == "mostra(\"arte/cofre.png\", \"arte/grande-baú.png\")\n-- o arte/baú.png é antigo\n", "no script, só o caminho inteiro entre aspas; nem o nome comprido que o contém, nem o comentário: " + text_of(root / "scripts/a.lua"));
    check(text_of(root / "arte/fichas.toml").find("baú.png") != std::string::npos, "o que não é certo fica");
    check(d.rename("cenas", "fases", true, left).empty() && text_of(root / "projeto.toml").find("cena = \"fases/vila.cena.toml\"") != std::string::npos && fs::exists(root / "fases/vila.cena.toml"), "a pasta muda, e quem cita o que há nela também");
    check(text_of(root / "fases/vila.cena.toml").find("\"fases/porta.cena.toml\"") != std::string::npos, "até o que está dentro dela");
    check(d.rename("fases", "cenas", false, left).empty() && text_of(root / "projeto.toml").find("fases/vila") != std::string::npos, "sem trocar, só o nome");
    fs::rename(root / "cenas", root / "fases");
    check(!d.rename("scripts/a.lua", "arte/a.lua", false, left).empty() && fs::exists(root / "scripts/a.lua"), "só muda de nome, não de pasta");
    const auto pair = d.cites("mapas/vila.mapa.toml");
    check(pair.empty(), "sem a cena de mesmo nome, ninguém"), put(root / "cenas/vila.cena.toml", ""), check(d.cites("mapas/vila.mapa.toml").size() == 1, "com ela, avisa: andam juntas pelo nome");
}
static void bin(const fs::path& root, const fs::path& data) {
    FilesDesk d;
    d.show(root);
    put(root / "vai fora.txt", "um");
    check(d.trash("vai fora.txt").empty() && !fs::exists(root / "vai fora.txt") && text_of(data / "Trash/files/vai fora.txt") == "um", "foi para a lixeira, inteiro");
    const std::string info = text_of(data / "Trash/info/vai fora.txt.trashinfo");
    check(info.starts_with("[Trash Info]\nPath=/") && info.find("/vai%20fora.txt\nDeletionDate=20") != std::string::npos, "com o caminho de onde veio, para o sistema o trazer de volta: " + info);
    put(root / "vai fora.txt", "dois");
    check(d.trash("vai fora.txt").empty() && text_of(data / "Trash/files/vai fora.txt") == "um" && text_of(data / "Trash/files/vai fora.txt.2") == "dois", "o de mesmo nome não toma o lugar do primeiro");
    put(root / "cheia/dentro.txt", "x");
    check(d.trash("cheia").empty() && fs::exists(data / "Trash/files/cheia/dentro.txt"), "a pasta vai com o que tem");
    check(d.trash("atalho.txt").empty() && fs::is_symlink(data / "Trash/files/atalho.txt") && fs::exists(root.parent_path() / "fora/segredo.txt"), "do atalho, vai ele, e não o arquivo de fora");
    for (const char* bad : {"projeto.toml", "", "..", "../fora", "cenas/../../fora", "fora/segredo.txt", "nao-ha"}) check(!d.trash(bad).empty(), std::string("não vai: ") + bad);
    check(fs::exists(root.parent_path() / "fora/segredo.txt") && fs::exists(root / "projeto.toml"), "e continuam lá");
    struct stat here = {}, other = {};
    const fs::path apart = "/dev/shm/atelie-arquivos-" + std::to_string(getpid());
    if (stat(data.c_str(), &here) || stat("/dev/shm", &other) || here.st_dev == other.st_dev || access("/dev/shm", W_OK)) return void(puts("não conferido: a lixeira de outro disco"));
    const fs::path own = "/dev/shm/.Trash-" + std::to_string(getuid());
    const bool had = fs::exists(own);
    put(apart / "projeto.toml", ""), put(apart / (apart.filename().string() + ".txt"), "longe");
    FilesDesk far;
    far.show(apart);
    const std::string name = apart.filename().string() + ".txt", why = far.trash(name);
    check(why.empty() && text_of(own / "files" / name) == "longe" && text_of(own / "info" / (name + ".trashinfo")).find("\nPath=" + apart.filename().string() + "/" + name + "\n") != std::string::npos, "em outro disco, a lixeira é a dele: " + why);
    fs::remove(own / "files" / name), fs::remove(own / "info" / (name + ".trashinfo")), fs::remove_all(apart);
    if (!had) fs::remove(own / "files"), fs::remove(own / "info"), fs::remove(own);
}
static void many(const fs::path& root, const std::string& letter) {
    for (int i = 0; i < 10000; i++) put(root / "muitos" / (std::to_string(i) + ".txt"), "x");
    FilesPanel p;
    p.desk.show(root);
    Brush brush;
    check(brush.open({letter}), "a letra abre");
    const auto time = [](const auto& what) { const auto t = std::chrono::steady_clock::now(); what(); return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); };
    const double opened = time([&] { p.desk.turn("muitos"); });
    const auto frame = [&] { brush.begin(1280, 720), p.paint(brush, {0, 0, 900, 300}); };
    frame();
    const double drawn = time(frame), looked = time([&] { p.desk.refresh(); });
    printf("dez mil arquivos: abrir a pasta %.1f ms, um quadro %.2f ms, olhar de novo %.1f ms\n", opened, drawn, looked);
    check(p.desk.rows().size() > 10000 && opened < 1000 && drawn < 50 && p.spots().size() < 40, "a pasta de dez mil não trava, e só se desenha o que cabe");
    p.desk.chosen = "muitos/0.txt", p.press(FilesPanel::Key::PageDown), frame();
    bool seen = false;
    for (const auto& s : p.spots()) seen |= s.id == "arquivo " + p.desk.chosen;
    check(seen, "a seta leva a lista junto");
    std::string asked, opens;
    p.does = [&](const std::string& id) { asked = id; }, p.open = [&](const std::string& f) { opens = f; };
    const auto tap = [&](const std::string& id) { for (const auto& s : p.spots()) if (s.id == id) { const Rect at = s.box; return p.tap(at.x + 4, at.y + 4); } };
    tap("criar"), tap("arquivo " + p.desk.chosen);
    check(asked == "criar" && opens == p.desk.chosen, "o botão pede, e um clique na linha abre");
}
static void words() {
    std::string why;
    using All = std::vector<std::string>;
    check(TextEditor::words("code -g {arquivo}:{linha}", "/a b/$(x);{linha}.lua", 7, why) == All{"code", "-g", "/a b/$(x);{linha}.lua:7"}, "o arquivo é um argumento só, como está");
    check(TextEditor::words("'meu editor' --novo", "/x", 0, why) == All{"meu editor", "--novo", "/x"}, "aspas juntam, e sem {arquivo} ele vai no fim");
    check(TextEditor::words("a \"b", "/x", 0, why).empty() && !why.empty(), "a aspa aberta é recusada");
    TextEditor e;
    e.command = "/nao/ha/este-programa";
    check(!e.open("/x").empty(), "o programa que não há é dito na hora");
    e.command = "false";
    std::optional<std::string> said;
    check(e.open("/x").empty(), "este abre");
    for (int i = 0; i < 200 && !said; i++) std::this_thread::sleep_for(std::chrono::milliseconds(10)), said = e.failed();
    check(said.has_value(), "e sai com erro, que é dito depois");
}
static void question(const std::string& letter) {
    Ask ask;
    std::string got;
    int left = 0;
    ask.show({"Nome?", {{"ok", "Usar", {}}, {"nao", "Desistir", [&] { left++; }}}, [&](const std::string& s) { got = s; return s == "é" ? std::string() : std::string("não serve"); }, "ab"});
    ask.write({8, 8, 8, U'é', U'x'}), ask.enter();
    check(ask.open() && got == "éx" && ask.question().why == "não serve" && ask.question().field == "éx", "o que não serve fica, com o motivo");
    ask.write({8}), ask.enter();
    check(!ask.open() && got == "é" && !left, "apagar tira a letra inteira, e o que serve fecha");
    ask.show({"Um?", {{"sim", "Sim", [&] { ask.show({"Dois?", {{"fim", "Fim", {}}}}); }}, {"nao", "Não", [&] { left++; }}}});
    Brush brush;
    brush.open({letter}), brush.begin(1280, 720), ask.paint(brush, {0, 0, 1920, 1080});
    const Rect yes = ask.boxes().at(0);
    ask.tap(1, 1);
    check(ask.open(), "clicar fora não responde"), ask.tap(yes.x + 2, yes.y + 2);
    check(ask.open() && ask.question().text == "Dois?", "uma resposta pode abrir outra pergunta");
    ask.escape(), ask.show({"Um?", {{"sim", "Sim", {}}, {"nao", "Não", [&] { left++; }}}}), ask.escape();
    check(!ask.open() && left == 1, "Esc é o último botão");
}
int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const fs::path all = fs::absolute(argv[1]) / "arquivos", root = all / "jogo", data = all / "dados";
    fs::remove_all(all), fs::create_directories(data), setenv("XDG_DATA_HOME", data.c_str(), 1);
    put(all / "fora/segredo.txt", "segredo"), put(all / "fora.txt", "");
    put(root / "projeto.toml", "[projeto]\nformato = 1\nnome = \"Prova\"\ncena = \"cenas/vila.cena.toml\"\npontos_por_metro = 16\n");
    put(root / "arte/baú.png", "x"), put(root / "arte/grande-baú.png", "x"), put(root / "arte/fichas.toml", "[[arte]]\narquivo = \"baú.png\"\n"), put(root / ".oculto/x.toml", "a = \"arte/baú.png\"\n");
    put(root / "cenas/vila.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n[a]\nimagem.arquivo = \"arte/baú.png\"\n[b]\ncena.arquivo = \"cenas/porta.cena.toml\"\n");
    put(root / "scripts/a.lua", "mostra(\"arte/baú.png\", \"arte/grande-baú.png\")\n-- o arte/baú.png é antigo\n"), put(root / "mapas/vila.mapa.toml", "");
    fs::create_directory_symlink(all / "fora", root / "fora"), fs::create_symlink(all / "fora/segredo.txt", root / "atalho.txt");
    tree(root), make(root), names(root), bin(root, data), words(), question(argv[2]), many(root, argv[2]);
    fs::remove_all(all);
    printf("%d conferências, %d erros\n", done, errors);
    return errors != 0;
}
