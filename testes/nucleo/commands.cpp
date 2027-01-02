// SPDX-License-Identifier: MIT
// Os comandos: desfazem sem perda, recusam com o motivo, e o que é recusado não muda nada.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <stdexcept>

#include "atelie/commands.h"
#include "atelie/image.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }

static void each(const Scene& yard) {
    Editor e(yard);
    const auto does = [&](const std::string& line) { const Answer a = e.run(line); if (!a.ok) check(false, line + " → " + a.said); return a.said; };
    const auto at = [&](const std::string& id) -> const Piece& { return e.scene().pieces.at(id); };
    const std::string jar = does("criar nome=\"Jarro de água\" pai=\"mesa\" em=[0, 0.5, 0.75]");
    check(jar.starts_with("jarro-de-agua-") && at(jar).name == "Jarro de água" && at(jar).parent == "mesa" && *at(jar).find("lugar.em") == Value(Vec3{0, .5f, .75f}), "criar diz o número da peça nova");
    check(does("criar nome=\"Banco\" numero=\"banco\"") == "banco" && at("banco").parent.empty() && at("banco").fields.empty(), "e aceita um número escolhido");
    does("mover peca=\"banco\" em=[1, 2, 0]"), does("girar   peca = \"banco\"\tgiro=[0, 0, 90]"), does("escalar peca=\"banco\" escala=2"), does("nomear peca=\"banco\" nome=\"Banco de praça\""), does("anotar peca=\"banco\" nota=\"range\\nao sentar\"");
    does("mudar peca=\"banco\" campo=\"vida.maxima\" valor=3"), does("prender peca=\"banco\" pai=\"mesa\""), does("mudar peca=\"cena\" campo=\"sol.altura\" valor=60"), does("nomear peca=\"cena\" nome=\"Pátio de tarde\"");
    Piece bench{"Banco de praça", "mesa", "range\nao sentar", {{"lugar.em", Vec3{1, 2, 0}}, {"lugar.giro", Vec3{0, 0, 90}}, {"lugar.escala", 2}, {"vida.maxima", 3}}};
    check(at("banco") == bench, "cada comando muda só o que diz");
    check(e.scene().self.number("sol.altura") == 60 && e.scene().self.name == "Pátio de tarde", "a cena também muda por comando");
    does("prender peca=\"banco\""), does("tirar peca=\"banco\" campo=\"vida.maxima\""), does("anotar peca=\"banco\" nota=\"\"");
    check(at("banco").parent.empty() && !at("banco").find("vida.maxima") && at("banco").note.empty(), "e tira o que pôs");

    const Scene before = e.scene();
    const std::string twin = does("copiar peca=\"mesa\" em=[5, 0, 0]");
    const auto in = e.scene().children(twin), was = before.children("mesa");
    check(e.scene().pieces.size() == before.pieces.size() + 3 && in.size() == 2 && was.size() == 2, "copiar leva o que está na peça");
    check(*at(twin).find("lugar.em") == Value(Vec3{5, 0, 0}) && *at(twin).find("lugar.giro") == *at("mesa").find("lugar.giro") && at("mesa") == before.pieces.at("mesa"), "a cópia vai para o lugar pedido, e a original fica");
    for (const std::string& child : in) check(std::any_of(was.begin(), was.end(), [&](const std::string& w) { Piece p = before.pieces.at(w); p.parent = twin; return p == at(child); }), "o que está na cópia é igual ao que está na original");
    const std::string named = does("copiar peca=\"mesa\" nome=\"Mesa 2\"");
    check(at(named).name == "Mesa 2" && named.starts_with("mesa-de-pedra-") && e.scene().children(named).size() == 2 && at(e.scene().children(named)[0]).name == before.pieces.at(was[0]).name && !e.undo().empty(), "a cópia pode ganhar outro nome, e o que está nela fica com o seu");
    does("apagar peca=\"" + twin + "\"");
    check(e.scene() == before, "apagar leva o que está na peça");
    check(e.undo() == "apagar peca=\"" + twin + "\"" && e.scene().pieces.size() == before.pieces.size() + 3 && e.scene().children(twin) == in, "e desfazer traz tudo de volta");
}

static void refusals(const Scene& yard) {
    Editor e(yard);
    e.teach(Rule{"vida.maxima", "quanto aguenta", Rule::Whole, 1, 100});
    check(e.field("vida.maxima") && e.field("vida.maxima")->most == 100 && e.field("lugar.giro") && e.field("lugar.giro")->least == -36000 && !e.field("vida.resto") && !e.field(""), "o editor diz a regra de cada campo que tem uma, a do jogo e as que já vêm");
    const std::string before = e.scene().write();
    const std::pair<const char*, const char*> list[] = {
        {"voar peca=\"mesa\"", "não há o comando voar. Há criar, usar, copiar, apagar, mover"},
        {"", "não há o comando "},
        {"mover peca=\"mesa\"", "mover: falta em, o lugar a partir do pai"},
        {"mover em=[1, 2, 3]", "mover: falta peca, a peça"},
        {"mover peca=\"mesa\" em=[1, 2, 3] rapido=true", "mover: não usa rapido"},
        {"mover peca=\"sofa\" em=[1, 2, 3]", "mover: peca: não há peça sofa"},
        {"mover peca=3 em=[1, 2, 3]", "mover: peca: é o \"numero\" de uma peça"},
        {"mover peca=\"cena\" em=[1, 2, 3]", "mover: peca: não há peça cena"},
        {"mover peca=\"mesa\" em=[0, 1000001, 0]", "mover: em: 1000001 passa do limite, que vai de -1000000 a 1000000"},
        {"mover peca=\"mesa\" em=[0, -1000001, 0]", "mover: em: -1000001 passa do limite"},
        {"mover peca=\"mesa\" em=[1, 2]", "mover: mesa, lugar.em: "},
        {"mover peca=\"mesa\" em=true", "mover: mesa, lugar.em: "},
        {"girar peca=\"mesa\" giro=[0, 0, 36001]", "girar: giro: 36001 passa do limite, que vai de -36000 a 36000"},
        {"escalar peca=\"mesa\" escala=10001", "escalar: escala: 10001 passa do limite"},
        {"mudar peca=\"mesa\" campo=\"lugar.em\" valor=[0, 0, 2e6]", "mudar: lugar.em: 2000000 passa do limite"},
        {"mudar peca=\"mesa\" campo=\"vida.maxima\" valor=101", "mudar: vida.maxima: 101 passa do limite, que vai de 1 a 100"},
        {"mudar peca=\"mesa\" campo=\"vida.maxima\" valor=2.5", "mudar: vida.maxima: é um número inteiro, sem vírgula"},
        {"mudar peca=\"mesa\" campo=\"vida.maxima\" valor=\"muita\"", "mudar: vida.maxima: é um número"},
        {"mudar peca=\"mesa\" campo=\"Vida\" valor=1", "mudar: mesa, Vida: o campo se escreve parte.campo"},
        {"mudar peca=\"mesa\" campo=\"lugar.cor\" valor=1", "mudar: mesa, lugar.cor: o lugar só tem"},
        {"tirar peca=\"mesa\" campo=\"vida.maxima\"", "tirar: campo: ela não tem vida.maxima"},
        {"criar nome=3", "criar: nome: é um \"texto\""},
        {"criar nome=\"Outra\" numero=\"mesa\"", "criar: numero: já há uma peça mesa"},
        {"criar nome=\"Outra\" numero=\"cena\"", "criar: numero: este é o da própria cena"},
        {"criar nome=\"Outra\" numero=\"Mesa 2\"", "criar: Mesa 2: o número da peça tem só minúsculas"},
        {"criar nome=\"Outra\" pai=\"sala\"", "criar: pai: não há peça sala"},
        {"criar nome=\"Outra\" em=[1]", "criar: "},
        {"prender peca=\"mesa\" pai=\"mesa\"", "prender: mesa, pai: ela é pai dela mesma"},
        {"prender peca=\"mesa\" pai=\"vaso\"", "prender: mesa, pai: ela está dentro dela mesma, por vaso"},
        {"mover peca=\"mesa\" peca=\"vaso\" em=[1, 2, 3]", "mover: peca veio duas vezes"},
        {"mover \"mesa\"", "mover: depois do comando vem nome=valor"},
        {"mover peca", "mover: depois do comando vem nome=valor"},
        {"mover peca=", "mover: peca: "},
        {"mover peca=mesa em=[1, 2, 3]", "mover: peca: "},
        {"mover peca=\"mesa\"em=[1, 2, 3]", "mover: peca: sobrou algo depois do valor"},
        {"mover peca=\"mesa\" em=[1, 2,", "mover: em: "},
    };
    for (const auto& [line, why] : list) {
        const Answer a = e.run(line);
        check(!a.ok && a.said.starts_with(why) && a.said.size() > 8, std::string(line) + " → " + a.said);
        check(e.scene().write() == before, std::string(line) + " não mudou nada");
    }
    std::string letters;
    for (int i = 0; i < 200; i++) letters += "ã";
    check(e.run("criar", {{"nome", letters}}).ok && e.undo() == "criar" && e.run("criar", {{"nome", letters + "o"}}).said == "criar: nome: tem 201 letras, e cabem 200", "o limite do texto é em letras, e não em bytes");
    check(!e.run("nomear", {{"peca", "mesa"}, {"nome", "\xC3"}}).ok && !e.run("mudar", {{"peca", "mesa"}, {"campo", "vida.resto"}, {"valor", INFINITY}}).ok && !e.run("mover", {{"peca", "mesa"}, {"em", Vec3{0, NAN, 0}}}).ok, "o que o arquivo não guarda também é recusado");
    check(e.scene().write() == before && e.undo().empty() && !e.redo().empty() && e.undo() == "criar", "o que foi recusado não entra no desfazer, nem apaga o que se podia refazer");
    check(e.run("mudar peca=\"mesa\" campo=\"vida.maxima\" valor=100").ok && e.run("mudar peca=\"mesa\" campo=\"vida.maxima\" valor=1").ok, "o próprio limite vale");
    check(e.run("mover peca=\"mesa\" em=[1000000, -1000000, 0]").ok, "nos dois lados");
}

static void together(const Scene& yard) {
    Editor e(yard);
    Answer a = e.run(std::vector<std::string>{"criar nome=\"Sala\" numero=\"sala\"", "criar nome=\"Porta\" numero=\"porta\" pai=\"sala\"", "apagar peca=\"placa\"", "prender peca=\"mesa\" pai=\"sala\""});
    check(a.ok && a.said == "porta" && e.scene().pieces.size() == 4 && e.scene().pieces.at("mesa").parent == "sala", "um comando usa o que o anterior criou");
    const Scene after = e.scene();
    check(!e.undo().empty() && e.scene() == yard && e.undo().empty(), "um desfazer tira todos");
    check(!e.redo().empty() && e.scene() == after && e.redo().empty(), "e um refazer põe todos");
    a = e.run(std::vector<std::string>{"apagar peca=\"mesa\"", "criar nome=\"Mesa\" numero=\"mesa\"", "mover peca=\"cadeira\" em=[0, 0, 0]"});
    check(!a.ok && a.said == "comando 3, mover: peca: não há peça cadeira" && e.scene() == after, "se um não dá, nenhum vale");
    a = e.run(std::vector<std::string>{"nomear peca=\"mesa\" nome=\"Outra\"", "apagar peca=\"sofa\"", "nomear peca=\"vaso\" nome=\"Outro\""});
    check(!a.ok && a.said.starts_with("comando 2, ") && e.scene() == after, "nem os que viriam depois");
    check(e.run(std::vector<std::string>{"criar nome=\"Breve\" numero=\"breve\"", "apagar peca=\"breve\""}).ok && e.scene() == after, "o que nasce e morre no mesmo passo não deixa rastro");
    check(e.run(std::vector<std::string>{"nomear peca=\"mesa\" nome=\"Outra\"", "apagar peca=\"mesa\""}).ok && e.undo().starts_with("nomear") && e.scene() == after, "e o que muda antes de sair volta como era");
    check(!e.redo().empty() && !e.undo().empty(), "indo e vindo");
    check(e.run(std::vector<std::string>{}).ok && !e.undo().empty() && e.scene() == yard, "nenhum comando não vira passo");
    check(e.run("nomear peca=\"mesa\" nome=\"Mesa de pedra\"").ok && !e.redo().empty() && e.scene() == after, "o que não muda nada também não, e o refazer continua lá");
}

static void taught(const Scene& yard) {
    Editor e(yard);
    e.teach(Command{"fileira", "Põe peças iguais em fila.", {{"nome", "de cada uma", Rule::Text, 0, 200}, {"quantas", "peças", Rule::Whole, 1, 50}, {"vazio", "sem peça", Rule::Yes, 0, 0, false}, {"passo", "entre elas", Rule::Number, 0.1, 10}},
                    [](Change& c, const Arguments& with) {
                        const int n = int(*with.at("quantas").as<double>());
                        const float step = float(*with.at("passo").as<double>());
                        for (int i = 0; i < n; i++) {
                            Piece& p = c.edit("fila-" + std::to_string(i));
                            p.name = *with.at("nome").as<std::string>(), p.fields.insert_or_assign("lugar.em", Vec3{step * float(i), 0, 0});
                        }
                        return n == 13 ? std::string("treze não") : std::string();
                    }});
    check(e.run("fileira nome=\"Poste\" quantas=5 passo=2.5").ok && e.scene().pieces.size() == yard.pieces.size() + 5 && *e.scene().pieces.at("fila-4").find("lugar.em") == Value(Vec3{10, 0, 0}), "o jogo ensina os comandos dele");
    check(e.undo().starts_with("fileira") && e.scene() == yard, "e eles se desfazem sem ninguém escrever como");
    check(e.run("fileira nome=\"Poste\" quantas=13 passo=1").said == "fileira: treze não" && e.scene() == yard, "o que ele recusa no meio volta atrás");
    check(!e.run("fileira nome=\"Poste\" quantas=51 passo=1").ok && !e.run("fileira nome=\"Poste\" quantas=1.5 passo=1").ok && !e.run("fileira nome=\"Poste\" quantas=2 passo=0").ok && !e.run("fileira nome=\"P\" quantas=2 passo=1 vazio=0").ok, "e os limites dele valem");
    const size_t count = e.commands().size();
    e.teach(Command{"fileira", "Outra.", {}, [](Change& c, const Arguments&) { c.edit("vaso").parent = "sumiu"; return std::string(); }});
    check(e.commands().size() == count && e.run("fileira").said == "fileira: vaso, pai: não há peça sumiu" && e.scene() == yard, "um comando que deixaria a cena com defeito é recusado");
}

// Um comando do jogo pode errar de qualquer jeito: o que não se gravaria tem de ser recusado na hora.
static void clumsy(const Scene& yard) {
    const std::pair<const char*, std::function<void(Change&)>> list[] = {
        {"pai na cena", [](Change& c) { c.edit("cena").parent = "mesa"; }},
        {"campo torto na cena", [](Change& c) { c.edit("cena").fields.insert_or_assign("Sol", 1); }},
        {"lugar na cena", [](Change& c) { c.edit("cena").fields.insert_or_assign("lugar.em", 1); }},
        {"número torto", [](Change& c) { c.edit("Mesa 2"); }},
        {"pai que não há", [](Change& c) { c.edit("vaso").parent = "sala"; }},
        {"pai de quem saiu", [](Change& c) { c.remove("mesa"), c.edit("placa").parent = "mesa"; }},
        {"pai dela mesma", [](Change& c) { c.edit("mesa").parent = "mesa"; }},
        {"círculo de duas", [](Change& c) { c.edit("mesa").parent = "vaso"; }},
        {"círculo de novas", [](Change& c) { c.edit("a").parent = "b", c.edit("b").parent = "a"; }},
        {"texto que não é UTF-8", [](Change& c) { c.edit("mesa").note = "\xFF"; }},
        {"número sem fim", [](Change& c) { c.edit("mesa").fields.insert_or_assign("a.b", INFINITY); }},
    };
    for (const auto& [name, breaks] : list) {
        Scene broken = yard;
        Change raw(broken);
        breaks(raw);
        Editor e(yard);
        e.teach(Command{"errar", "", {}, [&breaks](Change& c, const Arguments&) { breaks(c); return std::string(); }});
        check(!broken.flaws().empty() && !e.run("errar").ok && e.scene() == yard, name);
    }
    Scene ring = yard;                                      // só se monta no código: arquivo assim é recusado
    ring.pieces["mesa"].parent = "vaso";
    Editor e(ring);
    check(!e.run("copiar peca=\"mesa\"").ok && e.scene() == ring && e.run("apagar peca=\"mesa\"").ok && !e.scene().pieces.contains("vaso"), "copiar e apagar terminam, mesmo com pais em círculo");
}

// Cem comandos ao acaso, e a volta por todos eles: a cena de cada passo tem de ser a mesma, letra por letra.
static void hundred(const Scene& start, unsigned seed) {
    std::mt19937 dice(seed);
    const auto roll = [&](int n) { return int(dice() % unsigned(n)); };
    Editor e(start);
    std::vector<std::string> seen{start.write()};
    const auto some = [&]() -> std::string { if (e.scene().pieces.empty()) return "nada"; auto i = e.scene().pieces.begin(); std::advance(i, roll(int(e.scene().pieces.size()))); return i->first; };
    const auto place = [&]() -> Value { const float x = float(roll(2001) - 1000) / 8, y = float(roll(2001) - 1000) / 8; return start.flat ? Value(Vec2{x, y}) : Value(Vec3{x, y, float(roll(80)) / 8}); };
    for (int tries = 0; seen.size() <= 100 && tries < 5000; tries++) {
        const std::string id = some();
        Answer a;
        switch (roll(12)) {
        case 0: case 1: case 2: a = e.run("criar", {{"nome", "Peça " + std::to_string(roll(9))}, {"em", place()}}); break;
        case 3: a = e.run("copiar", {{"peca", id}}); break;
        case 4: a = e.run("apagar", {{"peca", id}}); break;
        case 5: a = e.run("mover", {{"peca", id}, {"em", place()}}); break;
        case 6: a = e.run("escalar", {{"peca", id}, {"escala", 1 + roll(40) / 10.}}); break;
        case 7: a = e.run("prender", {{"peca", id}, {"pai", some()}}); break;
        case 8: a = e.run("mudar", {{"peca", roll(4) ? id : "cena"}, {"campo", "vida.resto"}, {"valor", roll(100)}}); break;
        case 9: a = e.run("tirar", {{"peca", id}, {"campo", roll(2) ? "vida.resto" : "lugar.em"}}); break;
        case 10: a = e.run("anotar", {{"peca", roll(4) ? id : "cena"}, {"nota", "nota\n\"" + std::to_string(roll(99)) + "\""}}); break;
        case 11: a = e.run(std::vector<std::string>{"apagar peca=\"" + id + "\"", "criar nome=\"De novo\" numero=\"" + id + "\""}); break;
        }
        const std::string now = e.scene().write();
        if (!a.ok) { if (now != seen.back()) check(false, "recusado, e mudou: " + a.said); continue; }
        if (now != seen.back()) seen.push_back(now);
        if (!e.scene().flaws().empty()) check(false, "um comando deixou passar um defeito: " + e.scene().flaws()[0].say());
    }
    check(seen.size() == 101, "cem comandos que mudam a cena");
    const Scene end = e.scene();
    bool same = true;
    for (size_t i = seen.size() - 1; i-- > 0;) same &= !e.undo().empty() && e.scene().write() == seen[i];
    check(same && e.scene() == start && e.undo().empty(), "cem desfeitos devolvem a cena idêntica, passo por passo");
    for (size_t i = 1; i < seen.size(); i++) same &= !e.redo().empty() && e.scene().write() == seen[i];
    check(same && e.scene() == end && e.redo().empty(), "e cem refeitos também");
    for (int i = 0; i < 40; i++) e.undo();
    check(e.run("criar nome=\"Outro rumo\"").ok && e.redo().empty() && !e.undo().empty() && e.scene().write() == seen[60], "um comando novo toma o lugar dos desfeitos");
}

// O teto de passos guardados: além dele, o mais antigo sai, e os outros continuam valendo.
static void ceiling(const Scene& yard) {
    Editor e(yard);
    check(e.keep == 10000 && e.undoable() == 0 && e.redoable() == 0, "o editor guarda até dez mil passos, e começa sem nenhum");
    e.keep = 3;
    std::vector<Scene> seen{yard};
    for (int i = 1; i <= 5; i++) e.run("mover", {{"peca", "mesa"}, {"em", Vec3{float(i), 0, 0}}}), seen.push_back(e.scene());
    check(e.undoable() == 3 && e.redoable() == 0, "além do teto, o passo mais antigo sai");
    check(!e.undo().empty() && e.scene() == seen[4] && !e.undo().empty() && e.scene() == seen[3] && e.undoable() == 1 && e.redoable() == 2, "os que ficaram se desfazem na ordem");
    check(!e.undo().empty() && e.scene() == seen[2] && e.undo().empty() && e.scene() == seen[2], "e o desfazer para no mais antigo que ficou, sem estragar a cena");
    check(!e.redo().empty() && !e.redo().empty() && !e.redo().empty() && e.redo().empty() && e.scene() == seen[5], "refazer traz os três de volta");
    e.undo(), e.undo();
    e.run("mover", {{"peca", "mesa"}, {"em", Vec3{9, 0, 0}}}), e.run("mover", {{"peca", "mesa"}, {"em", Vec3{8, 0, 0}}}), e.run("mover", {{"peca", "mesa"}, {"em", Vec3{7, 0, 0}}});
    check(e.undoable() == 3 && e.redoable() == 0 && !e.undo().empty() && !e.undo().empty() && !e.undo().empty() && e.scene() == seen[3] && e.undo().empty(), "o teto vale também depois de desfazer e seguir por outro rumo");
    e.keep = 1;                                             // baixado com três passos desfeitos: o que não vira passo não corta nenhum
    check(e.run("mover", {{"peca", "mesa"}, {"em", Vec3{3, 0, 0}}}).ok && e.undoable() == 0 && e.redoable() == 3 && e.undo().empty(), "o comando que não muda nada não mexe nos passos guardados, mesmo com mais deles do que o teto");
    check(!e.redo().empty() && e.undoable() == 1 && e.redoable() == 2, "e os desfeitos continuam lá para refazer");
    check(e.run("mover", {{"peca", "mesa"}, {"em", Vec3{6, 0, 0}}}).ok && e.undoable() == 1 && e.redoable() == 0, "o próximo que vira passo corta até o teto novo");
}

static void big() {
    Scene s;
    for (int i = 0; i < 10000; i++) s.pieces["p" + std::to_string(i)] = {"Peça", i % 10 ? "p" + std::to_string(i - i % 10) : "", "", {{"lugar.em", Vec3{float(i), 0, 0}}}};
    Editor e(s);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 1000; i++) if (!e.run("mover", {{"peca", "p" + std::to_string(i * 7)}, {"em", Vec3{0, 0, float(i + 1)}}}).ok) check(false, "mover em cena grande");
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    printf("mil comandos em cena de dez mil peças: %.1f ms\n", ms);
    check(ms < 1000, "um comando não confere a cena inteira");
}

static void tool(const std::string& folder, const std::string& program) {
    namespace fs = std::filesystem;
    const std::string file = (fs::temp_directory_path() / ("atelie-comandos-" + std::to_string(std::random_device{}()) + ".cena.toml")).string();
    fs::copy_file(folder + "/patio.cena.toml", file);
    const auto text = [&] { const auto b = load_file(file); return std::string(b.begin(), b.end()); };
    const auto run = [&](const std::string& with) { return std::system(("'" + program + "' " + with + " > /dev/null 2>&1").c_str()) == 0; };
    const std::string before = text();
    check(!run("--fazer '" + file + "' 'mover peca=\"mesa\" em=[1, 2, 0]' 'apagar peca=\"sofa\"'") && text() == before, "na ferramenta, um comando recusado deixa o arquivo como estava");
    check(run("--fazer '" + file + "' 'mover peca=\"mesa\" em=[1, 2, 0]' 'apagar peca=\"placa\"'"), "a ferramenta faz comandos num arquivo");
    Flaws f;
    const auto s = Scene::load(file, f);
    check(s && !s->pieces.contains("placa") && *s->pieces.at("mesa").find("lugar.em") == Value(Vec3{1, 2, 0}), "e grava o que fizeram");
    check(run("--comandos") && !run("--fazer") && !run("--fazer '" + file + "'") && !run("--outra"), "e diz como se usa");
    fs::remove(file);

    // A mesma cena por outro caminho escrito: ela não entra em si mesma por nenhum deles.
    const fs::path project = file + "-projeto";
    fs::create_directories(project / "fases"), fs::copy_file(folder + "/patio.cena.toml", project / "fases/casa.cena.toml");
    const auto inside = [&](const std::string& path) { return std::system(("cd '" + project.string() + "' && '" + program + "' --fazer '" + path + "' 'usar arquivo=\"fases/casa.cena.toml\"' > /dev/null 2>&1").c_str()) == 0; };
    for (const std::string& path : {std::string("fases/casa.cena.toml"), std::string("./fases/casa.cena.toml"), std::string("fases/../fases//casa.cena.toml"), "../" + project.filename().string() + "/fases/casa.cena.toml", (project / "fases/casa.cena.toml").string()}) check(!inside(path), "a cena não entra nela mesma, chamada de " + path);
    fs::remove_all(project);
    const auto guide = load_file(folder + "/../../docs/comandos.md");
    const std::string page(guide.begin(), guide.end());
    const Editor editor;
    for (const Command& c : editor.commands()) {
        const size_t at = page.find("| `" + c.name + "` |");
        const std::string row = at == std::string::npos ? "" : page.substr(at, page.find('\n', at) - at);
        check(!row.empty(), "o guia conta o comando " + c.name);
        for (const Rule& r : c.rules) check(row.find("`" + r.name + "`") != std::string::npos, "e o parâmetro " + r.name);
    }
}

// Quem atende um agente confere antes de um comando rodar e antes de o pedido valer: o que ele recusa não muda nada, e desfazer não passa por ele.
static void watched() {
    Scene s;
    s.pieces["sala"] = {"Sala", "", "", {}}, s.pieces["mesa"] = {"Mesa", "sala", "", {}}, s.pieces["vaso"] = {"Vaso", "mesa", "", {}}, s.pieces["banco"] = {"Banco", "", "", {}};
    using Lines = std::vector<std::string>;
    Editor e(s);
    size_t lost = 0;
    int ran = 0;
    e.teach(Command{"rodar", "Roda código.", {}, [&](Change&, const Arguments&) { ran++; return std::string(); }, true});
    e.watch({[](const Command& c) { return std::string(c.code ? "código não" : ""); }, [&](const Change& c) { lost = c.lost(); return std::string(lost > 2 ? "é demais" : ""); }});
    check(e.run("apagar peca=\"sala\"").said == "é demais" && lost == 3 && e.scene() == s && e.undo().empty(), "a conta leva as que estão nela, e o que foi recusado não muda nada");
    check(!e.run(Lines{"apagar peca=\"mesa\"", "apagar peca=\"banco\""}).ok && lost == 3 && e.scene() == s, "e vale para o pedido inteiro");
    check(!e.run(Lines{"apagar peca=\"sala\"", "criar nome=\"Sala\" numero=\"sala\"", "apagar peca=\"sala\""}).ok && lost == 3 && e.scene() == s, "criar de novo com o mesmo número não devolve a que se perdeu, nem a conta duas vezes");
    check(e.run(Lines{"criar nome=\"A\" numero=\"a\"", "criar nome=\"B\" numero=\"b\"", "apagar peca=\"a\"", "apagar peca=\"b\"", "apagar peca=\"banco\""}).ok && lost == 1, "a que nasceu no mesmo pedido não é perda");
    check(e.run("rodar").said == "código não" && e.run(Lines{"apagar peca=\"vaso\"", "rodar"}).said == "comando 2, código não" && ran == 0 && e.scene().pieces.contains("vaso"), "o código recusado não chega a rodar, nem no meio de outros");
    e.watch({});
    check(e.run("rodar").ok && ran == 1 && e.run("apagar peca=\"sala\"").ok && e.scene().pieces.empty(), "sem quem confira, tudo vale");
}
static Cards heroes() {                                     // um tipo de ficha, sem ficha nenhuma
    Flaws f;
    return *Cards::read({{"heroi.tipo.toml", "[tipo]\nformato = 1\nnome = \"Heróis\"\n\n[campos.vida]\nnome = \"Vida\"\ntipo = \"inteiro\"\nde = 0\nate = 10\npadrao = 5\n"}}, f);
}
// A conta das fichas: a tirada conta uma vez, com o nome que tinha antes do pedido, e trocar de nome não é perda.
static void lost_cards() {
    Cards cards = heroes();
    for (const char* name : {"ana", "bia", "caio"}) cards.cards["heroi"][name] = {};
    Editor e({}, nullptr, "", cards);
    e.teach(Command{"tomar_nome", "Troca o nome sem perguntar se ele já é de outra.", {{"nome", "de quem", Rule::Text, 0, 80}, {"novo", "o nome", Rule::Text, 0, 80}},
                    [](Change& c, const Arguments& a) { return c.rename_card("heroi", *a.at("nome").as<std::string>(), *a.at("novo").as<std::string>()), std::string(); }});
    size_t lost = 0;
    e.watch({{}, [&](const Change& c) { lost = c.lost_cards(); return std::string(c.lost() || lost > 1 ? "é demais" : ""); }});
    const auto rename = [](const std::string& from, const std::string& to) { return "nomear_ficha tipo=\"heroi\" nome=\"" + from + "\" novo=\"" + to + "\""; };
    const auto erase = [](const std::string& name) { return "apagar_ficha tipo=\"heroi\" nome=\"" + name + "\""; };
    const auto lose = [&](const std::vector<std::string>& lines, size_t many, const std::string& what) {
        const bool ok = e.run(lines).ok;
        check(lost == many && ok == (many < 2), what + ": perdeu " + std::to_string(lost));
        if (ok) e.undo();
        check(e.cards() == cards, what + ", e as fichas são as de antes");
    };
    lose({erase("ana"), erase("bia")}, 2, "duas apagadas passam da conta");
    lose({rename("ana", "eva"), rename("bia", "rui"), rename("caio", "lia")}, 0, "trocar o nome de todas não conta");
    lose({rename("ana", "eva"), rename("eva", "zoe"), erase("zoe"), erase("bia")}, 2, "trocar o nome antes de apagar não esconde a perda");
    lose({rename("ana", "eva"), rename("eva", "ana"), erase("ana")}, 1, "nem voltar ao nome de antes a conta duas vezes");
    lose({"criar_ficha tipo=\"heroi\" nome=\"nova\"", rename("nova", "outra"), erase("outra"), erase("ana")}, 1, "a que nasceu no mesmo pedido não é perda");
    const auto take = [](const std::string& from, const std::string& to) { return "tomar_nome nome=\"" + from + "\" novo=\"" + to + "\""; };
    lose({take("ana", "bia")}, 1, "tomar o nome de outra a apaga, e conta");
    lose({take("ana", "bia"), take("bia", "caio")}, 2, "tomar o nome de duas conta as duas");
    lose({rename("ana", "eva"), "criar_ficha tipo=\"heroi\" nome=\"ana\"", take("eva", "ana")}, 0, "voltar por cima da que nasceu no mesmo pedido não é perda");
}
// O comando do jogo que apaga onze peças, muda uma ficha, põe um arquivo na pasta e lança exceção: volta tudo, sem virar passo, e ela chega a quem chamou.
static void thrown() {
    Scene s;
    for (int i = 0; i < 12; i++) s.pieces["pedra-" + std::to_string(i)] = {"Pedra", "", "", {}};
    Cards cards = heroes();
    cards.cards["heroi"]["ana"].insert_or_assign("vida", 7);
    Editor e(s, nullptr, "", cards);
    int files = 0;
    e.teach(Command{"estourar", "Dá errado.", {}, [&](Change& c, const Arguments&) -> std::string {
        for (int i = 0; i < 11; i++) c.remove("pedra-" + std::to_string(i));
        c.edit("nova").name = "Nova", c.card("heroi", "ana").insert_or_assign("vida", 1), c.card("heroi", "bia").insert_or_assign("vida", 2);
        files++, c.made_outside([&] { files--; });
        throw std::runtime_error("bum");
    }});
    const auto burst = [&](const std::function<void()>& work) { try { work(); return std::string(); } catch (const std::runtime_error& x) { return std::string(x.what()); } };
    const auto same = [&] { return e.scene() == s && e.cards() == cards && files == 0 && e.undoable() == 0; };
    check(burst([&] { e.run("estourar", {}); }) == "bum" && same(), "o comando que apaga onze e lança não muda nada, e a exceção segue");
    check(burst([&] { e.run(std::vector<std::string>{"nomear peca=\"pedra-11\" nome=\"Outra\"", "apagar_ficha tipo=\"heroi\" nome=\"ana\"", "estourar"}); }) == "bum" && same(), "no meio de outros, o que eles fizeram também volta");
    e.watch({{}, [](const Change&) -> std::string { throw std::runtime_error("guarda"); }});
    check(burst([&] { e.run("apagar peca=\"pedra-0\""); }) == "guarda" && same(), "e se quem lança é quem confere, também");
    e.watch({});
    check(e.run("apagar peca=\"pedra-0\"").ok && e.undoable() == 1 && !e.undo().empty() && same(), "depois disso o editor segue, e se desfaz como antes");
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    Flaws f;
    const std::string folder = argv[1];
    const auto yard = Scene::load(folder + "/patio.cena.toml", f), square = Scene::load(folder + "/praca.cena.toml", f);
    if (!yard || !square) return 2;
    each(*yard), refusals(*yard), together(*yard), taught(*yard), clumsy(*yard), ceiling(*yard), watched(), lost_cards(), thrown();
    for (unsigned seed = 1; seed <= 20; seed++) hundred(seed % 2 ? *yard : *square, seed);
    hundred(Scene{}, 21), big(), tool(folder, argv[2]);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
