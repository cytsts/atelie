// SPDX-License-Identifier: MIT
// A peça pronta: muda a original, mudam todas, e cada cópia guarda só o que tem de diferente.
#include <chrono>
#include <cstdio>
#include <random>

#include "atelie/commands.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(Vec3 a, Vec3 b) { return length(a - b) < 1e-3f; }
static bool says(const Flaws& f, const std::string& what) { return f.size() == 1 && f[0].say().find(what) != std::string::npos; }

static void street(const std::string& folder) {
    Library lib(folder);
    Flaws f;
    const Scene street = *Scene::load(folder + "/rua.cena.toml", f);
    Scene all = lib.whole(street, "rua.cena.toml", f);
    check(f.empty() && all.pieces.size() == 6 && all.pieces.at("poste-1/lampada").parent == "poste-1/haste" && all.pieces.at("poste-1/haste").parent == "poste-1", "as de dentro entram no lugar, presas à cópia");
    check(near(all.place("poste-1/lampada").at, {.4f, 5, 3.2f}) && near(all.place("poste-2/lampada").at, {11.6f, 5, 3.2f}), "e andam e giram com ela");
    check(all.pieces.at("poste-1/lampada").number("luz.forca") == 40 && all.pieces.at("poste-2/lampada").number("luz.forca") == 0 && all.pieces.at("poste-2/lampada").note == "queimou" && all.pieces.at("poste-2/lampada").name == "Lâmpada", "uma cópia muda só o que diz");

    // Muda a original por um editor dela: mudam as duas, menos o que a segunda tem de diferente.
    std::string why;
    Editor original(*lib.find("poste.cena.toml", why), &lib, "poste.cena.toml");
    for (const char* line : {"mudar peca=\"lampada\" campo=\"luz.forca\" valor=60", "mudar peca=\"lampada\" campo=\"luz.cor\" valor=[0, 1, 0]", "criar nome=\"Placa\" numero=\"placa\" pai=\"haste\"", "nomear peca=\"haste\" nome=\"Haste nova\""}) check(original.run(line).ok, line);
    lib.put("poste.cena.toml", original.scene());
    all = lib.whole(street, "rua.cena.toml", f);
    check(f.empty() && all.pieces.size() == 8 && all.pieces.contains("poste-1/placa") && all.pieces.contains("poste-2/placa") && all.pieces.at("poste-2/haste").name == "Haste nova", "mudar a original muda todas");
    const auto green = [&](const char* id) { return *all.pieces.at(id).find("luz.cor") == Value(Vec3{0, 1, 0}); };
    check(green("poste-1/lampada") && green("poste-2/lampada") && all.pieces.at("poste-1/lampada").number("luz.forca") == 60 && all.pieces.at("poste-2/lampada").number("luz.forca") == 0, "menos o que a cópia tem de diferente");
    check(original.run("apagar peca=\"haste\"").ok, "apagar na original");
    lib.put("poste.cena.toml", original.scene());
    all = lib.whole(street, "rua.cena.toml", f);
    check(all.pieces.size() == 2 && says(f, "poste-2/lampada: a original não tem mais"), "o que sobrou de uma peça que saiu da original é dito, e a cena abre");
    lib.forget("poste.cena.toml");
    check(lib.whole(street, "rua.cena.toml", f).pieces.size() == 6 && f.empty(), "esquecer faz ler do disco outra vez");
}

static void edits(const std::string& folder) {
    Library lib(folder);
    Flaws f;
    const Scene street = *Scene::load(folder + "/rua.cena.toml", f);
    Editor e(street, &lib, "rua.cena.toml");
    const auto own = [&](const char* id) { const auto i = e.scene().pieces.find(id); return i == e.scene().pieces.end() ? Piece{} : i->second; };
    check(e.run("mover peca=\"poste-1/lampada\" em=[1, 0, 3.2]").ok && own("poste-1/lampada") == Piece{"", "", "", {{"lugar.em", Vec3{1, 0, 3.2f}}}}, "mexer na de dentro guarda só a diferença");
    check(e.run("mudar peca=\"poste-1/lampada\" campo=\"luz.forca\" valor=40").ok && own("poste-1/lampada").fields.size() == 1, "o que é igual ao da original não se guarda");
    check(e.run("nomear peca=\"poste-1/lampada\" nome=\"Lâmpada torta\"").ok && own("poste-1/lampada").name == "Lâmpada torta", "nome também");
    check(e.run("tirar peca=\"poste-1/lampada\" campo=\"lugar.em\"").ok && own("poste-1/lampada").fields.empty() && lib.piece(e.scene(), "poste-1/lampada")->find("lugar.em")->as<Value::Numbers>()->at(0) == .4, "tirar volta ao da original");
    check(e.run("nomear peca=\"poste-1/lampada\" nome=\"Lâmpada\"").ok && !e.scene().pieces.contains("poste-1/lampada"), "sem diferença nenhuma, não sobra nada no arquivo");
    while (!e.undo().empty()) {}
    check(e.scene() == street, "e tudo se desfaz");

    const Answer copy = e.run("copiar peca=\"poste-2\" em=[20, 5, 0]");
    check(copy.ok && e.scene().pieces.at(copy.said + "/lampada") == street.pieces.at("poste-2/lampada"), "copiar leva as diferenças");
    check(e.run("apagar peca=\"poste-2\"").ok && !e.scene().pieces.contains("poste-2/lampada") && e.scene().pieces.contains(copy.said + "/lampada"), "apagar também");
    check(!e.undo().empty() && !e.undo().empty() && e.scene() == street, "e voltam");
    const Answer made = e.run("usar arquivo=\"poste.cena.toml\" em=[3, 0, 0] pai=\"poste-1\"");
    check(made.ok && made.said.starts_with("poste-") && e.scene().pieces.at(made.said).name == "poste" && lib.whole(e.scene(), "rua.cena.toml", f).pieces.size() == 9 && f.empty(), "usar põe uma cena dentro da outra");
    check(e.run("usar arquivo=\"poste.cena.toml\" nome=\"Farol\" numero=\"farol\"").said == "farol" && e.scene().pieces.at("farol").name == "Farol" && !e.undo().empty() && !e.undo().empty(), "com o nome e o número que se quiser");

    lib.put("chato.cena.toml", [] { Scene s; s.flat = true; return s; }());
    lib.put("bairro.cena.toml", [] { Scene s; s.pieces["r"].fields = {{"cena.arquivo", "rua.cena.toml"}}; return s; }());
    lib.put("cidade.cena.toml", [] { Scene s; s.pieces["b"].fields = {{"cena.arquivo", "bairro.cena.toml"}}; return s; }());
    const std::string before = e.scene().write();
    for (const auto& [line, why] : {std::pair{"usar arquivo=\"nada.cena.toml\"", "nada.cena.toml: não consegui ler"}, {"usar arquivo=\"../rua.cena.toml\"", "a partir da pasta do projeto"}, {"usar arquivo=\"chato.cena.toml\"", "é uma cena 2D, e esta é 3D"},
             {"usar arquivo=\"rua.cena.toml\"", "ficaria dentro dela mesma"}, {"usar arquivo=\"bairro.cena.toml\"", "ficaria dentro dela mesma, por bairro.cena.toml"}, {"usar arquivo=\"cidade.cena.toml\"", "ficaria dentro dela mesma, por cidade.cena.toml"}, {"mudar peca=\"poste-1\" campo=\"cena.arquivo\" valor=\"bairro.cena.toml\"", "ficaria dentro dela mesma"},
             {"apagar peca=\"poste-1/lampada\"", "isto se faz na original"}, {"copiar peca=\"poste-1/lampada\"", "isto se faz na original"}, {"prender peca=\"poste-1/lampada\" pai=\"poste-2\"", "isto se faz na original"}, {"prender peca=\"poste-2\" pai=\"poste-1/haste\"", "isto se faz na original"},
             {"criar nome=\"a\" pai=\"poste-1/haste\"", "isto se faz na original"}, {"mover peca=\"poste-1/nada\" em=[0, 0, 0]", "não há peça poste-1/nada"}, {"mover peca=\"nada/haste\" em=[0, 0, 0]", "não há peça nada/haste"}, {"mover peca=\"poste-1/haste\" em=[0, 0, 2e6]", "passa do limite"},
             {"mover peca=\"poste-1/haste\" em=[0, 0]", "uma lista de 3 números"}, {"mudar peca=\"poste-1/haste\" campo=\"cena.arquivo\" valor=\"poste.cena.toml\"", "troque na original"}, {"tirar peca=\"poste-2\" campo=\"cena.arquivo\"", "ainda há o que mudou em poste-2/lampada"},
             {"nomear peca=\"poste-1/lampada\" nome=\"\"", "poste-1/lampada, nome: a original tem um"}}) {
        const Answer a = e.run(line);
        check(!a.ok && a.said.find(why) != std::string::npos && e.scene().write() == before, std::string(line) + " → " + a.said);
    }
    lib.put("vaso.cena.toml", [] { Scene s; s.pieces["flor"].note = "murcha"; return s; }());
    Editor room(Scene{}, &lib, "sala.cena.toml");
    check(room.run("usar arquivo=\"vaso.cena.toml\" numero=\"vaso\"").ok && room.run("anotar peca=\"vaso/flor\" nota=\"\"").said.find("vaso/flor, nota: a original tem uma") != std::string::npos && room.run("anotar peca=\"vaso/flor\" nota=\"viva\"").ok, "a nota da original se troca, mas não se esvazia calado");
    e.teach(Command{"mudar_de_pai", "", {}, [](Change& c, const Arguments&) { c.edit("poste-1/lampada").parent = "poste-2"; return std::string(); }});
    e.teach(Command{"inventar", "", {}, [](Change& c, const Arguments&) { c.edit("poste-1/nova").name = "Nova"; return std::string(); }});
    e.teach(Command{"dobrar", "", {}, [](Change& c, const Arguments&) { for (int i = 0; i < 2; i++) { Piece& p = c.edit("poste-1/lampada"); p.fields.insert_or_assign("luz.forca", 2 * p.number("luz.forca")); } return std::string(); }});
    e.teach(Command{"voltar", "", {}, [](Change& c, const Arguments&) { c.remove("poste-1/lampada"); return std::string(); }});
    check(e.run("mudar_de_pai").said.find("fica onde a original a pôs") != std::string::npos && e.run("inventar").said.find("não há peça poste-1/nova") != std::string::npos && e.scene().write() == before, "o comando do jogo tem as mesmas regras");
    check(e.run("dobrar").ok && own("poste-1/lampada") == Piece{"", "", "", {{"luz.forca", 160}}}, "e vê a peça de dentro inteira");
    check(e.run("voltar").ok && e.scene().write() == before, "tirar a de dentro a deixa como a original");
    Editor alone(street);
    check(alone.run("copiar peca=\"poste-2\"").ok && !alone.run("mover peca=\"poste-1/haste\" em=[0, 0, 0]").ok && alone.run("mover peca=\"poste-1\" em=[0, 0, 0]").ok, "sem a biblioteca, só não se mexe no que está dentro");
}

// Quem abre o projeto dos outros pode recusar um caminho: a cena de lá não entra, e o que já está na memória não depende disso.
static void refuses_paths(const std::string& folder) {
    Library lib(folder);
    std::vector<std::string> asked;
    lib.allows = [&](const std::string& file) { asked.push_back(file); return file != "poste.cena.toml"; };
    Flaws f;
    std::string why;
    const Scene street = *Scene::load(folder + "/rua.cena.toml", f);
    check(!lib.find("poste.cena.toml", why) && why == "poste.cena.toml: fica fora da pasta do projeto" && lib.refuses(street, "rua.cena.toml", "poste.cena.toml") == why, "a recusada não se lê, e diz por quê: " + why);
    lib.whole(street, "rua.cena.toml", f);
    check(!f.empty() && f[0].say().find("fica fora da pasta") != std::string::npos, "a cena que a pede abre sem ela, com o defeito dito");
    check(lib.find("rua.cena.toml", why) && asked.back() == "rua.cena.toml", "a permitida se lê");
    lib.put("poste.cena.toml", Scene());
    check(lib.find("poste.cena.toml", why), "a que já está aberta não vem do disco");
}
static void mixed() {
    Library lib("");
    Flaws f;
    Scene flat, deep;
    flat.flat = true, flat.pieces["x"].name = "Chata", lib.put("chata.cena.toml", flat);
    deep.pieces["a"].fields = {{"cena.arquivo", "chata.cena.toml"}};
    check(lib.whole(deep, "", f).pieces.size() == 1 && says(f, "a, cena.arquivo: chata.cena.toml é uma cena 2D, e esta é 3D") && !lib.piece(deep, "a/x") && !lib.original(deep, "a/x"), "2D não entra em 3D, nem ao montar nem ao perguntar por uma");
    Scene s;
    for (const char* id : {"a", "a-b", "a0"}) s.pieces[id].fields = {{"cena.arquivo", "outra.cena.toml"}}, s.pieces[std::string(id) + "/x"].name = "Mudada";
    check(s.flaws().empty() && s.children("") == std::vector<std::string>{"a", "a-b", "a0"}, "as de dentro não estão soltas na cena");
    check(s.remove("a").size() == 2 && s.pieces.size() == 4 && s.pieces.contains("a0/x") && s.pieces.contains("a-b/x"), "apagar uma não mexe na de nome parecido");
}

static void loops() {
    Library lib("");
    Flaws f;
    const auto with = [](std::vector<std::string> files) { Scene s; for (size_t i = 0; i < files.size(); i++) s.pieces["p" + std::to_string(i)].fields = {{"cena.arquivo", files[i]}}; return s; };
    lib.put("a.cena.toml", with({"b.cena.toml"})), lib.put("b.cena.toml", with({"c.cena.toml"})), lib.put("c.cena.toml", with({"a.cena.toml"}));
    check(lib.whole(with({"a.cena.toml"}), "", f).pieces.size() == 4 && f.size() == 1 && f[0].what.ends_with("está dentro dela mesma, por a.cena.toml"), "cena dentro dela mesma é dita, e não trava");
    check(lib.whole(with({"b.cena.toml"}), "a.cena.toml", f).pieces.size() == 3 && f.size() == 1, "também quando é a que está aberta");
    check(lib.whole(with({"nada.cena.toml", "nada.cena.toml"}), "", f).pieces.size() == 2 && says(f, "p0, cena.arquivo: nada.cena.toml: não consegui ler"), "a que falta é dita uma vez, e a peça fica");
    for (int i = 0; i < 60; i++) lib.put("d" + std::to_string(i) + ".cena.toml", with(i ? std::vector<std::string>{"d" + std::to_string(i - 1) + ".cena.toml"} : std::vector<std::string>{}));
    lib.whole(with({"d20.cena.toml"}), "", f);
    check(f.empty(), "vinte e uma, uma dentro da outra, cabem");
    lib.whole(with({"d59.cena.toml"}), "", f);
    check(f.size() == 1 && f[0].what.ends_with("mais de 32 vezes"), "sessenta, não");
    for (int i = 0; i < 30; i++) lib.put("m" + std::to_string(i) + ".cena.toml", with(std::vector<std::string>(i ? 2 : 1000, i ? "m" + std::to_string(i - 1) + ".cena.toml" : "")));
    Scene stones;
    for (int i = 0; i < 1000; i++) stones.pieces["p" + std::to_string(i)];
    lib.put("m0.cena.toml", stones);
    const size_t n = lib.whole(with({"m29.cena.toml"}), "", f).pieces.size();
    check(n <= 1000000 && !f.empty() && f[0].what.ends_with("a cena passa de 1000000 peças"), "cópias que dobram a cada andar param no teto: " + std::to_string(n));
}

// As duas contas têm de bater: a cena montada inteira, e cada peça perguntada sozinha. E o que um comando muda aparece nas duas.
static void random_projects() {
    std::mt19937 dice(5);
    const auto roll = [&](int n) { return int(dice() % unsigned(n)); };
    bool same = true, kept = true, back = true, least = true;
    int inner = 0;
    for (int round = 0; round < 300; round++) {
        Library lib("");
        Flaws f;
        std::vector<Scene> made;
        for (int file = 0; file < 5; file++) {
            Editor e(Scene{}, &lib);
            std::vector<std::string> steps{e.scene().write()};
            for (int i = 0; i < 14; i++) {
                const Scene whole = lib.whole(e.scene(), "", f);
                back &= f.empty();
                auto any = whole.pieces.begin();
                if (!whole.pieces.empty()) std::advance(any, roll(int(whole.pieces.size())));
                const std::string id = whole.pieces.empty() ? "nada" : any->first, field = "a.b" + std::to_string(roll(3));
                switch (roll(6)) {
                case 0: e.run("criar", {{"nome", "Peça"}}); break;
                case 1: if (file) e.run("usar", {{"arquivo", "f" + std::to_string(roll(file)) + ".cena.toml"}}); break;
                case 2: e.run("copiar", {{"peca", id}}); break;
                case 3: e.run("nomear", {{"peca", id}, {"nome", roll(2) ? "Peça" : "Outra"}}); break;
                default: {
                    const int v = roll(3);
                    if (id == "nada") break;
                    const bool ok = e.run("mudar", {{"peca", id}, {"campo", field}, {"valor", v}}).ok;
                    kept &= ok && lib.piece(e.scene(), id)->number(field, -1) == v && lib.whole(e.scene(), "", f).pieces.at(id).number(field, -1) == v;
                    inner += id.find('/') != id.npos;
                }
                }
                if (e.scene().write() != steps.back()) steps.push_back(e.scene().write());
            }
            const Scene end = e.scene(), whole = lib.whole(end, "", f);
            for (const auto& [id, p] : whole.pieces) same &= lib.piece(end, id) == p;
            for (const auto& [id, p] : end.pieces) if (id.find('/') != id.npos) least &= p != Piece{} && difference(*lib.piece(end, id), *lib.original(end, id)) == p;
            for (size_t i = steps.size() - 1; i-- > 0;) back &= !e.undo().empty() && e.scene().write() == steps[i];
            back &= e.undo().empty() && Scene::read(end.write(), f) == end;
            lib.put("f" + std::to_string(file) + ".cena.toml", end);
        }
    }
    check(same, "a peça perguntada sozinha é a mesma da cena inteira");
    check(kept && inner > 500, "o que se muda numa de dentro aparece nela: " + std::to_string(inner));
    check(least, "e só a diferença fica guardada");
    check(back, "tudo se desfaz, se grava e se lê igual");
}

static void big() {
    Library lib("");
    Scene tree, wood;
    for (int i = 0; i < 9; i++) tree.pieces["parte-" + std::to_string(i)] = {"Parte", i ? "parte-0" : "", "", {{"lugar.em", Vec3{0, 0, float(i)}}, {"malha.arquivo", "modelos/parte.glb"}}};
    lib.put("arvore.cena.toml", tree);
    for (int i = 0; i < 10000; i++) wood.pieces["arvore-" + std::to_string(i)].fields = {{"cena.arquivo", "arvore.cena.toml"}, {"lugar.em", Vec3{float(i), 0, 0}}};
    Flaws f;
    const auto start = std::chrono::steady_clock::now();
    const size_t n = lib.whole(wood, "", f).pieces.size();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    printf("dez mil cópias de dez peças: cem mil peças em %.0f ms; no arquivo, %.1f MB\n", ms, double(wood.write().size()) / 1e6);
    check(n == 100000 && f.empty() && ms < 2000, "dez mil cópias");
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    street(argv[1]), edits(argv[1]), refuses_paths(argv[1]), mixed(), loops(), random_projects(), big();
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
