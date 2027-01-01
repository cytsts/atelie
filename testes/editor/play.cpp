// SPDX-License-Identifier: MIT
// Jogar no lugar, sem janela nem placa de vídeo: os scripts e a física andam numa cópia, a cena que se monta fica igual byte a byte, o jogo começa da
// cena, do lugar e do estado pedidos, e o erro de um script para o jogo e diz a linha.
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "atelie/arrange.h"
#include "atelie/play.h"
#include "atelie/save.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static void write(const fs::path& path, const std::string& text) { fs::create_directories(path.parent_path()), std::ofstream(path, std::ios::binary) << text; }
static Vec3 at(const Play& p, const char* id) { return p.shown().place(id).at; }
static bool near(Vec3 a, Vec3 b, float far = .03f) { return length(a - b) < far; }
static void run(Play& p, double seconds) { for (int i = 0, n = int(seconds * 60 + .5); i < n; i++) p.update(float(Play::Tick)); }

static const char* const Street = R"([cena]
formato = 1
tipo = "3d"
nome = "Rua"
jogo.heroi = "heroi"
script.arquivo = "scripts/regra.lua"

[caixote]
nome = "Caixote"
colisao.medida = [1, 1, 1]
corpo.solto = true
lugar.em = [5, 0, 4]
lugar.giro = [20, 0, 0]

[chao]
nome = "Chão"
colisao.medida = [40, 40, 1]
lugar.em = [0, 0, -0.5]

[elevador]
nome = "Elevador"
colisao.medida = [2, 2, 0.5]
lugar.em = [-5, 0, 2]
script.arquivo = "scripts/some.lua"

[heroi]
nome = "Herói"
colisao.medida = [0.5, 0.5, 1.75]
lugar.em = [0, 0, 0.875]
script.arquivo = "scripts/anda.lua"

[pacote]
nome = "Pacote"
colisao.medida = [0.5, 0.5, 0.5]
corpo.massa = 3
corpo.solto = true
lugar.em = [-5, 0, 2.5]
)";

int main(int, char** argv) {
    setvbuf(stdout, nullptr, _IOLBF, BUFSIZ);               // se uma conferência não acaba, o que já se disse aparece
    const fs::path root = fs::path(argv[1]) / "jogar";
    fs::remove_all(root);
    write(root / "rua.cena.toml", Street);
    write(root / "torre.cena.toml", "[cena]\nformato = 1\ntipo = \"3d\"\n\n[sino]\nnome = \"Sino\"\nlugar.em = [0, 0, 9]\n");
    write(root / "mapa.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\njogo.heroi = \"peao\"\n\n[peao]\nlugar.em = [10, 20]\nscript.arquivo = \"scripts/plano.lua\"\n");
    write(root / "scripts/plano.lua", "local eu\nfunction comeco(peca) eu = peca end\nfunction passo() local em = ler(eu, 'lugar.em') mover(eu, {em[1] + 1, em[2]}) end\n");
    write(root / "scripts/anda.lua", "local eu\nfunction comeco(peca) eu = peca end\nfunction passo(s) local em = ler(eu, 'lugar.em') mover(eu, {em[1] + s, em[2], em[3]}) end\n");
    write(root / "scripts/regra.lua", "function comeco(peca)\n  dizer(peca .. ' com vida ' .. (ler('cena', 'heroi.vida') or 'nenhuma'))\n  criar{nome = 'Vela', numero = 'vela', em = {1, 1, 1}}\n"
                                      "  mudar('vela', 'script.arquivo', 'scripts/vela.lua')\nend\nfunction sai(quem) apagar(quem) end\n");
    write(root / "scripts/vela.lua", "function comeco(peca) nomear(peca, 'Acesa') end\n");
    write(root / "scripts/some.lua", "local eu, t = nil, 0\nfunction comeco(peca) eu = peca end\nfunction passo(s) t = t + 1 if t == 60 then mover(eu, {-15, 0, 2}) end end\n");

    Flaws flaws;
    auto street = Scene::load((root / "rua.cena.toml").string(), flaws);
    check(street && street->write() == Street, "a cena de prova se lê, e se grava igual");
    if (!street) return 1;
    Arrange arrange(*street, root.string(), "rua.cena.toml");
    arrange.choose("heroi"), check(arrange.set("em", 1, "2").empty(), "um passo de desfazer antes de jogar");
    const Scene before = arrange.scene();
    const std::string text = before.write();
    const auto folder = [&] { std::string all; for (const auto& f : fs::recursive_directory_iterator(root)) if (f.is_regular_file()) all += f.path().string() + std::to_string(f.file_size()) + "\n"; return all; };
    const std::string files = folder();
    std::string why;

    // ---- jogar e parar ----
    auto play = Play::start(arrange.scene(), root.string(), "rua.cena.toml", {}, why);
    check(play && why.empty(), "o jogo começa: " + why);
    if (!play) return 1;
    check(near(at(*play, "heroi"), {0, 2, .875f}) && play->hero() == "heroi", "sem lugar dito, começa como a cena está, com o que ainda não se gravou");
    check(play->shown().pieces.contains("vela") && play->shown().pieces.at("vela").name == "Acesa", "o script da cena cria uma peça, e o script dela começa também");
    check(!play->said().empty() && play->said()[0] == "cena com vida nenhuma", "o script da cena sabe de quem é");
    run(*play, .5);
    check(play->ticks() == 30 && near(at(*play, "heroi"), {.5f, 2, .875f}, .001f), "em meio segundo, o script anda meio metro com o herói");
    check(at(*play, "caixote").z < 3.5f && at(*play, "caixote").z > 1, "a caixa solta está caindo");
    check(near(at(*play, "pacote"), {-5, 0, 2.5f}), "o pacote está parado em cima do elevador");
    run(*play, 4);
    const Vec3 fell = at(*play, "caixote");
    const Affine lying = play->shown().place("caixote");
    check(std::fabs(fell.z - .5f) < .03f && std::max({std::fabs(lying.x.z), std::fabs(lying.y.z), std::fabs(lying.z.z)}) > .999f, "ela bateu no chão e assentou numa face: " + Value(fell).write());
    check(std::fabs(at(*play, "pacote").z - .25f) < .03f && near(at(*play, "elevador"), {-15, 0, 2}), "o script leva o elevador embora, e o pacote cai: " + Value(at(*play, "pacote")).write());
    check(play->send("sai", {Value("caixote")}) && !play->shown().pieces.contains("caixote"), "um evento do jogo chega ao script, que apaga a caixa");
    run(*play, .1);
    check(play->error().empty() && play->flaws().empty(), "e o jogo segue");
    const Vec3 before_slow = at(*play, "heroi");
    play->update(30), check(at(*play, "heroi").x - before_slow.x < .1f, "um quadro de trinta segundos não vira trinta segundos de conta");
    const std::string played = play->scene().write();
    play.reset();
    check(played != text && arrange.scene() == before && arrange.scene().write() == text, "parado o jogo, a cena é a de antes, byte a byte, e a jogada era outra");
    check(arrange.chosen == "heroi" && arrange.undoable() == 1 && arrange.redoable() == 0 && arrange.undo() && arrange.scene() == *street && arrange.redo() && arrange.scene() == before, "a escolha e o desfazer estão onde estavam");
    check(folder() == files, "jogar não grava nada na pasta do projeto");
    const auto again = [&] { auto p = Play::start(before, root.string(), "rua.cena.toml", {}, why); run(*p, 2); return p->scene().write(); };
    check(again() == again(), "jogar duas vezes dá o mesmo");

    // ---- de qualquer cena, lugar e estado ----
    PlayFrom from;
    from.at = Vec3{7, -3, 2};
    check(add_state(from.state, "heroi.vida=2.5").empty() && add_state(from.state, "lugar.em=[1, 1, 1]").empty(), "o estado se diz por valores");
    play = Play::start(before, root.string(), "rua.cena.toml", from, why);
    check(play && near(at(*play, "heroi"), from.at.value(), .001f) && play->scene().self.find("jogo.em") && *play->scene().self.find("jogo.em") == Value(*from.at), "o herói começa no lugar pedido, e o script o lê em jogo.em: " + why);
    check(play && play->said()[0] == "cena com vida 2.5", "o script lê o estado pedido já no começo");

    Saves saves((root / "partidas").string());
    Piece game;
    game.name = "Antes do chefe", game.fields = {{"heroi.vida", 1}, {"lugar.em", Vec3{3, 4, 1}}, {"porta.aberta", true}};
    check(saves.save(1, game, why), "a partida se grava: " + why);
    PlayFrom saved;
    check(add_state(saved.state, saves.path(1)).empty() && add_state(saved.state, "heroi.vida=9").empty(), "o estado pode ser uma partida guardada, e um valor depois dela vale mais");
    play = Play::start(before, root.string(), "rua.cena.toml", saved, why);
    check(play && near(at(*play, "heroi"), {3, 4, 1}, .001f) && play->scene().self.number("heroi.vida") == 9 && play->scene().self.yes("porta.aberta"), "a partida põe o herói onde estava, e traz os valores: " + why);

    play = Play::start(before, root.string(), "rua.cena.toml", {.scene = "torre.cena.toml", .at = Vec3{1, 2, 3}, .state = {}}, why);
    check(play && play->shown().pieces.contains("sino") && !play->shown().pieces.contains("heroi") && play->hero().empty(), "começa de outra cena do projeto, também sem herói: " + why);
    play = Play::start(before, root.string(), "rua.cena.toml", {.scene = "mapa.cena.toml", .at = Vec3{50, 60, 0}, .state = {}}, why);
    if (play) run(*play, .5);
    check(play && play->shown().flat && near(at(*play, "peao"), {80, 60, 0}, .001f), "a cena 2D joga com os scripts, sem física: " + why);

    for (const auto& [what, expected] : {std::pair{"sem igual", "não consegui ler"}, {"Ruim=1", "parte.campo"}, {"a.b=[", "a.b"}, {"a.b=1 2", "sobrou"}, {"nada.partida.toml", "não consegui ler"}}) {
        Piece state;
        check(add_state(state, what).find(expected) != std::string::npos && state.fields.empty(), std::string("estado mal escrito é recusado com o motivo: ") + what);
    }
    for (const auto& [what, right] : {std::pair{"4,-6,0.875", true}, {"", false}, {"1,2", false}, {"1,2,3,4", false}, {"1,2,3 ", false}, {"1, 2,3", false}, {"1,2,nan", false}, {"a,b,c", false}}) {
        std::optional<Vec3> place;
        const std::string wrong = read_place(place, what);
        check(right ? wrong.empty() && place && length(*place - Vec3{4, -6, .875f}) == 0 : !place && wrong.find("x,y,z em metros") != std::string::npos, std::string("o lugar se lê, ou é recusado com o motivo: ") + what);
    }
    check(!Play::start(before, root.string(), "rua.cena.toml", {.scene = "nenhuma.cena.toml", .at = {}, .state = {}}, why) && why.find("nenhuma.cena.toml") != std::string::npos, "cena que não há não começa: " + why);
    from.at = Vec3{9e6f, 0, 0};
    check(!Play::start(before, root.string(), "rua.cena.toml", from, why) && why.find("limite") != std::string::npos, "lugar além do limite não começa: " + why);
    Scene lost = before;
    lost.self.fields.insert_or_assign("jogo.heroi", "ninguem");
    check(!Play::start(lost, root.string(), "rua.cena.toml", {}, why) && why.find("ninguem") != std::string::npos, "herói que não há não começa: " + why);

    // ---- o erro de um script ----
    write(root / "scripts/anda.lua", "local n = 0\nfunction passo()\n  n = n + 1\n  if n == 10 then mover('sumida', {0, 0, 0}) end\nend\n");
    play = Play::start(before, root.string(), "rua.cena.toml", {}, why);
    if (play) run(*play, 1);
    check(play && play->ticks() == 10 && play->error().find("anda.lua, linha 4") != std::string::npos && !play->update(1) && !play->send("sai"), "o erro para o jogo no passo em que houve, e diz a linha: " + (play ? play->error() : why));
    write(root / "scripts/anda.lua", "function comeco() while true do end end\n");
    check(!Play::start(before, root.string(), "rua.cena.toml", {}, why) && why.find("anda.lua, linha 1") != std::string::npos, "erro já no começo não deixa começar: " + why);
    Scene out = before;
    out.pieces.at("heroi").fields.insert_or_assign("script.arquivo", "../fora.lua");
    check(!Play::start(out, root.string(), "rua.cena.toml", {}, why) && why.find("heroi, script.arquivo") != std::string::npos, "script de fora do projeto é recusado: " + why);
    check(before.write() == text, "e a cena continua a mesma");

    // ---- quem é apagado, trocado e criado durante o jogo ----
    const std::string head = "[cena]\nformato = 1\ntipo = \"3d\"\n";
    const auto actor = [](const std::string& id, const std::string& script) { return "\n[" + id + "]\nnome = \"" + id + "\"\nscript.arquivo = \"scripts/" + script + ".lua\"\n"; };
    const auto open = [&](const std::string& text_of) { Flaws f; auto s = Scene::read(text_of, f); check(bool(s), "a cena de prova se lê"); auto p = Play::start(s ? *s : Scene(), root.string(), "prova.cena.toml", {}, why); check(p && why.empty(), "o jogo de prova começa: " + why); return p; };
    write(root / "scripts/conta.lua", "local eu\nfunction comeco(peca) eu = peca mudar(eu, 'conta.vezes', 0) end\nfunction passo() mudar(eu, 'conta.vezes', ler(eu, 'conta.vezes') + 1) end\n");
    write(root / "casa.cena.toml", head + actor("porta", "conta"));
    write(root / "scripts/apaga.lua", "local n = 0\nfunction passo() n = n + 1 if n == 3 then apagar('tocha') apagar('vila') end end\n");
    play = open("[cena]\nformato = 1\ntipo = \"3d\"\nscript.arquivo = \"scripts/apaga.lua\"\n" + actor("tocha", "conta") + "\n[vila]\nnome = \"Vila\"\ncena.arquivo = \"casa.cena.toml\"\n" + actor("fica", "conta"));
    if (play) run(*play, .1);
    check(play && play->error().empty() && play->ticks() == 6 && play->shown().pieces.size() == 1 && play->shown().pieces.at("fica").number("conta.vezes") == 6, "apagar no passo uma peça que tem script, também de dentro de uma peça pronta, não para o jogo: " + (play ? play->error() : why));
    write(root / "scripts/cedo.lua", "function comeco() apagar('tocha') end\n");
    play = open("[cena]\nformato = 1\ntipo = \"3d\"\nscript.arquivo = \"scripts/cedo.lua\"\n" + actor("tocha", "conta"));
    check(play && play->update(.1f) && play->shown().pieces.empty(), "apagar no comeco uma peça que ainda ia começar também não para: " + (play ? play->error() : why));

    write(root / "scripts/troca.lua", "local n = 0\nfunction passo()\n  n = n + 1\n  if n == 2 then mudar('ator', 'script.arquivo', 'scripts/outro.lua') end\n  if n == 4 then tirar('ator', 'script.arquivo') end\nend\n");
    write(root / "scripts/outro.lua", "local eu\nfunction comeco(peca) eu = peca end\nfunction passo() mudar(eu, 'outro.vezes', (ler(eu, 'outro.vezes') or 0) + 1) end\n");
    play = open("[cena]\nformato = 1\ntipo = \"3d\"\nscript.arquivo = \"scripts/troca.lua\"\n" + actor("ator", "conta"));
    if (play) run(*play, .1);
    check(play && play->shown().pieces.at("ator").number("conta.vezes") == 2 && play->shown().pieces.at("ator").number("outro.vezes") == 2, "trocar ou tirar script.arquivo no jogo vale a partir do passo seguinte: " + (play ? play->scene().write() + play->error() : why));

    // Seis por volta: a vela, o pavio, as cópias dos dois, a casa, e o que a porta de dentro dela mudou.
    write(root / "scripts/cria.lua", "local n = 0\nfunction passo()\n  n = n + 1\n  if n > 4 then return end\n  local nova = criar{nome = 'Vela', em = {n, 0, 0}}\n  mudar(nova, 'script.arquivo', 'scripts/fila.lua')\n"
                                     "  criar{nome = 'Pavio', pai = nova}\n  copiar(nova)\n  usar('casa.cena.toml')\nend\n");
    write(root / "scripts/fila.lua", "local eu\nfunction comeco(peca) eu = peca end\nfunction passo() local n = (ler('cena', 'fila.ultimo') or 0) + 1 mudar('cena', 'fila.ultimo', n) mudar(eu, 'fila.vez', n) end\n");
    const auto made = [&] {
        play = open("[cena]\nformato = 1\ntipo = \"3d\"\nscript.arquivo = \"scripts/cria.lua\"\n\n[vela-00001]\nnome = \"A que já havia\"\n");
        if (play) run(*play, .2);
        check(play && play->error().empty() && play->scene().pieces.size() == 1 + 4 * 6 && play->scene().pieces.at("vela-00001").name == "A que já havia", "as peças novas não tomam o número de quem já estava: " + (play ? play->error() : why));
        return play ? play->scene().write() : "";
    };
    const std::string once = made(), twice = made();
    check(!once.empty() && once == twice, "com peças criadas, copiadas e usadas sem número, o mesmo começo dá a mesma cena gravada");

    // ---- o script em vários arquivos, como no jogador ----
    Flaws scrap;
    write(root / "scripts/conta.lua", "return {dobro = function(n) return n * 2 end}\n"), write(root / "fases/1.txt", "#.#"), write(fs::path(argv[1]) / "fora.txt", "segredo");
    write(root / "scripts/soma.lua", "local conta = incluir('scripts/conta.lua')\nfunction comeco(eu) mudar(eu, 'conta.vezes', conta.dobro(21)) mudar(eu, 'fase.texto', ler_texto('fases/1.txt')) end\n");
    play = Play::start(*Scene::read(head + actor("ator", "soma"), scrap), root.string(), "prova.cena.toml", {}, why);
    check(play && play->shown().pieces.at("ator").number("conta.vezes") == 42 && play->shown().pieces.at("ator").text("fase.texto") == "#.#", "incluir e ler_texto funcionam ao jogar no editor: " + why);
    write(root / "scripts/soma.lua", "function comeco() ler_texto('../fora.txt') end\n");
    check(!Play::start(*Scene::read(head + actor("ator", "soma"), scrap), root.string(), "prova.cena.toml", {}, why) && why.find("soma.lua, linha 1") != why.npos, "e não leem o que está fora da pasta: " + why);

    // ---- o script que não para de começar ---- (sem o teto, isto não acaba: o limite de tempo está no CMakeLists.txt)
    write(root / "scripts/fenix.lua", "function comeco(peca)\n  mudar(criar('Fênix'), 'script.arquivo', 'scripts/fenix.lua')\n  apagar(peca)\nend\n");
    Flaws none;
    check(!Play::start(*Scene::read(head + actor("ave", "fenix"), none), root.string(), "prova.cena.toml", {}, why) && why.find("scripts/fenix.lua: não para de começar") != std::string::npos, "o comeco que cria outro igual e se apaga para o jogo, com o motivo: " + why);

    // ---- o jogo sabe o que o editor sabe: as fichas, os comandos e os campos do jogo, a biblioteca, e os tetos de quem confere ----
    {
        Flaws bad;
        const auto cards = Cards::read({{"heroi.tipo.toml", "[tipo]\nformato = 1\nnome = \"Heróis\"\n\n[campos.vida]\nnome = \"Vida\"\ntipo = \"inteiro\"\nde = 0\nate = 10\npadrao = 5\n"},
                                        {"heroi.fichas.toml", "[fichas]\nformato = 1\n\n[ana]\nvida = 7\n\n[bia]\nvida = 2\n"}}, bad);
        check(cards.has_value(), "as fichas de prova se leem");
        if (!cards) return 1;
        Library shelf(root.string());
        shelf.put("aberta.cena.toml", *Scene::read("[cena]\nformato = 1\ntipo = \"3d\"\n\n[mastro]\nnome = \"Mastro\"\n", bad));  // só na memória do editor
        int files = 0;
        Scene arena = *Scene::read(head + actor("juiz", "fichas"), bad);
        Editor editor(arena, &shelf, "prova.cena.toml", *cards);
        editor.teach(Rule{"vida.maxima", "quanto aguenta", Rule::Whole, 1, 100});
        editor.teach(Command{"curar", "Enche a vida de um herói.", {{"quem", "a ficha", Rule::Text, 0, 80}}, [](Change& c, const Arguments& a) { return c.card("heroi", *a.at("quem").as<std::string>()).insert_or_assign("vida", 10), std::string(); }});
        editor.teach(Command{"por_arquivo", "Põe um arquivo na pasta.", {}, [&](Change& c, const Arguments&) { return files++, c.made_outside([&] { files--; }), std::string(); }});
        const auto with = [&](const std::string& lua) { return write(root / "scripts/fichas.lua", "function comeco()\n" + lua + "\nend\n"), Play::start(editor, root.string(), "prova.cena.toml", {}, why); };
        const auto kept = [&] { return editor.cards() == *cards && editor.scene() == arena && editor.undoable() == 0 && files == 0; };

        play = with("  dizer(ficha('heroi', 'ana', 'vida') .. ' ' .. #fichas('heroi'))\n  mudar_ficha('heroi', 'ana', 'vida', 1)\n  apagar_ficha('heroi', 'bia')\n  curar('ana')\n  usar('aberta.cena.toml')");
        check(play && !play->said().empty() && play->said().back() == "7 2", "o script lê as fichas do editor: " + why);
        check(play && play->cards().find("heroi", "ana")->at("vida") == Value(10) && !play->cards().find("heroi", "bia"), "e as muda, também pelo comando que o jogo ensinou");
        check(play && play->shown().pieces.size() == 3, "a cena que só está na memória do editor também se usa no jogo");
        check(kept(), "as fichas e a cena do editor são as de antes");
        play.reset();
        check(kept(), "e parado o jogo também");

        check(!with("  mudar('juiz', 'vida.maxima', 500)") && why.find("vida.maxima: 500 passa do limite") != why.npos, "o limite de um campo do jogo vale: " + why);
        check(!with("  por_arquivo()") && why.find("durante o jogo não se põe arquivo") != why.npos && kept(), "o comando que põe arquivo na pasta é recusado, e o arquivo sai: " + why);
        int asked = 0;
        editor.watch({[&](const Command& c) { return asked++, std::string(c.name == "girar" ? "girar não pode" : ""); }, [](const Change& c) { return std::string(c.lost_cards() ? "ficha não se apaga" : ""); }});
        check(!with("  girar('juiz', {0, 0, 1})") && why.find("girar não pode") != why.npos && asked, "a guarda do editor recusa antes do comando: " + why);
        check(!with("  apagar_ficha('heroi', 'bia')") && why.find("ficha não se apaga") != why.npos && kept(), "e depois dele: " + why);
        check(!with("  por_arquivo()") && why.find("durante o jogo não se põe arquivo") != why.npos, "com guarda, arquivo na pasta também não: " + why);
        shelf.forbids = [](const std::string& path) { return std::string(path.ends_with("fichas.lua") ? "fechado" : ""); };
        check(!with("  dizer('oi')") && why.find("scripts/fichas.lua: fechado") != why.npos, "o arquivo que a biblioteca não pode ler, o jogo também não lê: " + why);
        shelf.forbids = [](const std::string& path) { return std::string(path.ends_with("fases/1.txt") ? "fechado" : ""); };
        check(!with("  ler_texto('fases/1.txt')") && why.find("fechado") != why.npos, "nem quando é um script que o pede: " + why);
    }

    // ---- o que não cabe na física não impede de jogar ----
    Scene odd;
    odd.pieces["solta"] = {"Solta", "", "", {{"corpo.solto", true}}};
    play = Play::start(odd, "", "", {}, why);
    check(play && play->update(.1f) && play->flaws().size() == 1 && play->flaws()[0].piece == "solta", "peça solta sem medida fica onde está, e o jogo diz: " + why);

    printf("%d conferências, %d erros\n", done, errors);
    return errors != 0;
}
