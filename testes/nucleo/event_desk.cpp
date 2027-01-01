// SPDX-License-Identifier: MIT
// Os eventos na mão da janela e de um agente, sem janela: os comandos, a fila de desfazer, a troca de nome, o disco que muda por fora e a frase de cada comando.
//   atelie_event_desk_test PASTA              numa pasta que ele cria
//   atelie_event_desk_test --sorteio PASTA    seiscentos projetos ao acaso, para quem mexe na gravação ou no desfazer; sem isto, nove
//   atelie_event_desk_test --tempo PASTA      seis mil chaves, seis mil variáveis e um evento de 25 páginas
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>

#include "atelie/event_desk.h"
#include "atelie/save.h"
#include "atelie/screen_script.h"
#include "atelie/talk.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool right, const std::string& what) { done++; if (!right) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, std::string_view part) { return text.find(part) != text.npos; }
static std::string root;
static void write(const std::string& file, const std::string& text) { check(write_safely(root + "/" + file, text), "gravar " + file); }
static std::string disk(const std::string& file) { std::string why; return read_safely(root + "/" + file, why).value_or("(não há)"); }
static std::string told(const Flaws& all) { std::string s; for (const Flaw& f : all) s += "\n      " + f.say(); return s; }

constexpr const char* Scene1 = R"([cena]
formato = 1
tipo = "2d"

[bau-1]
nome = "Baú"
evento.nome = "bau"
valor.item = "caldo"
valor.soma = "sorte"

[heroi]
nome = "Herói"
)";
static void project() {
    fs::remove_all(root);
    write("projeto.toml", "[projeto]\nformato = 1\nnome = \"Prova\"\ncena = \"cenas/a.cena.toml\"\nidioma.base = \"pt-BR\"\n");
    write("cenas/a.cena.toml", Scene1), write("cenas/b.cena.toml", Scene1);
    write("fichas/item.tipo.toml", "[tipo]\nformato = 1\nnome = \"Itens\"\n\n[campos.nome]\nnome = \"Nome\"\ntipo = \"texto\"\nate = 40\npadrao = \"\"\n\n[campos.preco]\nnome = \"Preço\"\ntipo = \"inteiro\"\nde = 0\nate = 999\npadrao = 10\n");
    write("fichas/item.fichas.toml", "[fichas]\nformato = 1\n\n[caldo]\nnome = \"Caldo\"\n");
    write("eventos/estado.toml", "# o começo\n[estado]\nformato = 1\ndinheiro = 5\n\n[chaves]\nporta = \"A porta abriu\"\n\n[variaveis]\nsorte = \"A sorte\"\n");
    write("eventos/bau.evento.toml", "[evento]\nformato = 1\nnome = \"Baú\"\n\n[pagina.fechado]\nfaz = '''\nfala \"Há {v.sorte} aqui.\"\nse chave=\"porta\"\n  dar \"eu.item\" quantos=\"sorte\"\nfim\nvariavel \"sorte\" soma=\"eu.soma\"\nligar \"eu.aberto\"\n'''\n\n[pagina.aberto]\nchave = \"eu.aberto\"\n");
    write("idiomas/pt-BR.idioma.toml", "# os textos\n[idioma]\nformato = 1\nnome = \"Português do Brasil\"\nbau.oi = \"Sorte: {v.sorte}\"  # ao abrir\nporta.oi = \"Porta.\"\n");
    write("idiomas/en.idioma.toml", "[idioma]\nformato = 1\nnome = \"English\"\nbau.oi = \"Luck: {v.sorte}\"\nporta.oi = \"Door.\"\n");
    write("testes/a.eventos.toml", "# os casos\n[teste]\nformato = 1\n\n[caso.abre]\nfaz = '''\nligar \"porta\"\nvariavel \"sorte\" poe=2\nagir \"bau\" peca=\"bau-1\"\nespera item=\"caldo\" quantos=2 chave=\"porta\"\n'''\n");
    write("scripts/a.lua", "-- porta\nlocal nome = \"porta\"\nif chave(\"porta\") then mudar_chave('porta', false) end\n");
}
struct Hand {                                               // o editor e a mesa, como a janela os abre
    Library library{root};
    Flaws flaws;
    Editor editor;
    EventDesk desk;
    explicit Hand(bool at_once = true) : editor(*Scene::read(disk("cenas/a.cena.toml"), flaws), &library, "cenas/a.cena.toml", Cards::load(root + "/fichas", flaws).value_or(Cards{})), desk(editor, root, "cenas/a.cena.toml", at_once) {}
    void run(const std::vector<std::string>& lines) { const Answer a = desk.run(lines); check(a.ok, lines[0] + ": " + a.said); }
    void no(const std::vector<std::string>& lines, const std::string& why) { const size_t steps = editor.undoable(); const Answer a = desk.run(lines); check(!a.ok && has(a.said, why) && editor.undoable() == steps, lines[0] + " é recusado com \"" + why + "\", e nada muda: " + a.said); }
};

static void commands() {
    project();
    Hand h;
    check(h.desk.check().empty(), "o projeto começa sem defeito:" + told(h.desk.check()));
    const std::string state = disk("eventos/estado.toml"), words = disk("idiomas/pt-BR.idioma.toml");
    h.run({"evento nome=\"vila/loja\" titulo=\"Loja\" pagina=\"aberta\"", "chave nome=\"visitou\" sobre=\"Já entrou na loja\"", "texto chave=\"loja.oi\" valor=\"Bom dia!\"", "por pagina=\"aberta\" texto=\"fala \\\"@loja.oi\\\"\\nligar \\\"visitou\\\"\"", "por pagina=\"aberta\" texto=\"loja [\\\"caldo\\\"]\""});
    check(has(disk("eventos/vila/loja.evento.toml"), "[pagina.aberta]\nfaz = '''\nfala \"@loja.oi\"\nligar \"visitou\"\nloja [\"caldo\"]\n'''"), "o evento novo está no disco: " + disk("eventos/vila/loja.evento.toml"));
    check(has(disk("eventos/estado.toml"), "visitou = \"Já entrou na loja\"") && has(disk("eventos/estado.toml"), "# o começo"), "a chave nova entra, e o comentário fica");
    check(has(disk("idiomas/pt-BR.idioma.toml"), "loja.oi = \"Bom dia!\"") && has(disk("idiomas/en.idioma.toml"), "loja.oi = \"Bom dia!\"") && has(disk("idiomas/pt-BR.idioma.toml"), "# ao abrir"), "o texto novo entra em todos os idiomas, e o comentário da linha fica");
    check(h.desk.check().empty() && h.editor.undoable() == 1, "tudo num passo só, sem defeito:" + told(h.desk.check()));
    check(!h.editor.undo().empty() && disk("eventos/vila/loja.evento.toml") == "(não há)" && disk("eventos/estado.toml") == state && disk("idiomas/pt-BR.idioma.toml") == words, "desfazer põe cada arquivo como estava, letra por letra");
    check(!h.editor.redo().empty() && has(disk("eventos/vila/loja.evento.toml"), "loja [\"caldo\"]") && h.desk.tales().events.contains("vila/loja"), "refazer traz de volta");
    h.run({"texto chave=\"bau.oi\" valor=\"Sorte grande\""});
    check(has(disk("idiomas/pt-BR.idioma.toml"), "bau.oi = \"Sorte grande\"  # ao abrir") && has(disk("idiomas/en.idioma.toml"), "Luck"), "mudar o texto de base não apaga a tradução: " + disk("idiomas/pt-BR.idioma.toml"));
    h.run({"texto chave=\"bau.oi\" valor=\"Great luck\" idioma=\"en\""}), check(has(disk("idiomas/en.idioma.toml"), "Great luck"), "e um idioma se muda sozinho");
    h.run({"tirar_texto chave=\"porta.oi\""}), check(!has(disk("idiomas/en.idioma.toml"), "porta.oi") && has(disk("idiomas/en.idioma.toml"), "bau.oi"), "tirar o texto tira de todos");
    const size_t steps = h.editor.undoable();
    const Answer look = h.desk.run({"evento nome=\"bau\"", "tirar pagina=\"fechado\" linha=2"}, true);
    check(look.ok && has(look.said, "eventos/bau.evento.toml, linha 8") && has(look.said, "- se chave=\"porta\"") && has(look.said, "-   dar") && h.editor.undoable() == steps && has(disk("eventos/bau.evento.toml"), "se chave"), "a prévia mostra o que sairia, e nada muda: " + look.said);
    h.no({"evento nome=\"bau\"", "por pagina=\"fechado\" texto=\"voar\""}, "não há o comando voar");
    h.no({"chave nome=\"boa\" sobre=\"x\"", "chave nome=\"Ruim\" sobre=\"x\""}, "minúsculas"), check(!has(disk("eventos/estado.toml"), "boa"), "de vários, todos ou nenhum");
    h.no({"por pagina=\"fechado\" texto=\"parar\""}, "diga antes de que evento"), h.no({"evento nome=\"../fora\""}, "nome"), h.no({"apagar_evento nome=\"nada\""}, "não há o evento"), h.no({"texto chave=\"sem\" valor=\"x\""}, "parte.nome"), h.no({"nada"}, "não há o comando nada"), h.no({""}, "");
    h.run({"caso nome=\"novo\" texto=\"responde [\\\"sair\\\"]\\nagir \\\"vila/loja\\\"\\nespera fala=\\\"@loja.oi\\\" chave=\\\"visitou\\\"\""});
    std::string said;
    const EventReport one = h.desk.test("vila/loja", said), both = h.desk.test("", said);
    check(one.ran == 1 && !one.fell && both.ran == 2 && !both.fell && h.desk.tests("bau").size() == 1, "os testes rodam, só os do evento ou todos: " + said);
    h.run({"caso nome=\"novo\" texto=\"responde [\\\"sair\\\"]\\nagir \\\"vila/loja\\\"\\nespera item=\\\"caldo\\\"\""}), said.clear();
    check(h.desk.test("vila/loja", said).fell == 1 && has(said, "novo"), "e o que não serve cai: " + said);
    h.run({"tirar_caso nome=\"novo\""}), check(disk("testes/janela.eventos.toml") == "(não há)", "o arquivo de testes sem nenhum caso sai");
    h.run({"apagar_evento nome=\"vila/loja\""}), check(disk("eventos/vila/loja.evento.toml") == "(não há)" && h.desk.uses("chave", "visitou").empty(), "apagar o evento");
    h.editor.undo(), check(has(disk("eventos/vila/loja.evento.toml"), "loja ["), "e desfazer o traz");
    h.run({"evento nome=\"bau\"", "pagina nome=\"aberto\" novo=\"vazio\"", "pagina nome=\"vazio\" posicao=1"});
    check(h.desk.tales().events.at("bau").pages[0].name == "vazio", "a página troca de nome e de lugar");
}
static void renames() {
    project();
    Hand h;
    const auto files = [] { std::string all; for (const char* f : {"eventos/estado.toml", "eventos/bau.evento.toml", "idiomas/en.idioma.toml", "testes/a.eventos.toml", "scripts/a.lua", "cenas/a.cena.toml", "cenas/b.cena.toml"}) all += disk(f); return all; };
    const std::string first = files();
    const Answer look = h.desk.rename("variavel", "sorte", "fortuna", true);
    check(look.ok && has(look.said, "cenas/b.cena.toml") && files() == first && h.editor.undoable() == 0, "a prévia da troca diz onde, e nada muda: " + look.said);
    const Answer a = h.desk.rename("variavel", "sorte", "fortuna");
    check(a.ok && !has(a.said, "ainda usam"), "a variável troca de nome: " + a.said);
    check(has(disk("eventos/estado.toml"), "fortuna = \"A sorte\"") && has(disk("eventos/bau.evento.toml"), "Há {v.fortuna} aqui.") && has(disk("eventos/bau.evento.toml"), "quantos=\"fortuna\"") && has(disk("eventos/bau.evento.toml"), "variavel \"fortuna\"") && has(disk("idiomas/en.idioma.toml"), "{v.fortuna}") && has(disk("testes/a.eventos.toml"), "variavel \"fortuna\" poe=2"), "nos eventos, no estado, nos textos e nos testes");
    check(has(disk("cenas/b.cena.toml"), "valor.soma = \"fortuna\"") && h.editor.scene().pieces.at("bau-1").text("valor.soma") == "fortuna" && has(disk("cenas/a.cena.toml"), "\"sorte\""), "na outra cena pelo arquivo, e na aberta pela mão, que se grava com a cena");
    check(h.desk.check().empty() && h.desk.uses("variavel", "sorte").empty() && h.desk.uses("variavel", "fortuna").size() == 6 && h.editor.undoable() == 1, "nada ficou para trás, num passo só: " + std::to_string(h.desk.uses("variavel", "sorte").size()) + ", " + std::to_string(h.desk.uses("variavel", "fortuna").size()) + " usos, " + std::to_string(h.editor.undoable()) + " passos" + told(h.desk.check()));
    h.editor.undo(), check(files() == first && h.editor.scene().pieces.at("bau-1").text("valor.soma") == "sorte", "um desfazer volta tudo, na cena e nos arquivos");
    check(h.desk.rename("chave", "porta", "passagem").ok, "a chave troca de nome");
    check(disk("scripts/a.lua") == "-- porta\nlocal nome = \"porta\"\nif chave(\"passagem\") then mudar_chave('passagem', false) end\n", "no script, só onde é chave: " + disk("scripts/a.lua"));
    check(has(disk("testes/a.eventos.toml"), "chave=\"passagem\"") && h.desk.check().empty(), "e nada quebra:" + told(h.desk.check()));
    check(h.desk.rename("evento", "bau", "moveis/bau").ok && disk("eventos/bau.evento.toml") == "(não há)" && has(disk("eventos/moveis/bau.evento.toml"), "Baú") && has(disk("cenas/b.cena.toml"), "evento.nome = \"moveis/bau\"") && h.editor.scene().pieces.at("bau-1").text("evento.nome") == "moveis/bau" && h.desk.check().empty(), "o evento troca de nome, com o arquivo dele:" + told(h.desk.check()));
    check(!h.desk.rename("chave", "nada", "x").ok && !h.desk.rename("variavel", "sorte", "Ruim nome").ok && !h.desk.rename("cor", "a", "b").ok, "o que não há, ou o nome que não serve, é recusado");
    h.run({"chave nome=\"outra\" sobre=\"\""}), check(has(h.desk.rename("chave", "passagem", "outra").said, "já há a chave outra"), "e não junta duas");
}
static void outside() {
    project();
    Hand h;
    h.run({"chave nome=\"minha\" sobre=\"daqui\""});
    std::string now = disk("eventos/estado.toml");
    write("eventos/estado.toml", now.replace(now.find("dinheiro = 5"), 12, "dinheiro = 77")), write("eventos/de-fora.evento.toml", "[evento]\nformato = 1\n\n[pagina.a]\n");
    check(h.desk.refresh() && h.desk.tales().state.number("dinheiro", 0) == 77 && h.desk.tales().events.contains("de-fora") && has(h.desk.news, "outro programa mudou"), "o que outro programa escreveu entra: " + h.desk.news);
    check(!h.desk.refresh(), "e uma vez só");
    h.editor.undo(), check(has(disk("eventos/estado.toml"), "dinheiro = 5\n") && has(disk("eventos/estado.toml"), "minha") && disk("eventos/de-fora.evento.toml") == "(não há)", "desfazer volta ao de antes dele, com o daqui");
    h.editor.redo(), check(has(disk("eventos/estado.toml"), "dinheiro = 77") && has(disk("eventos/estado.toml"), "minha"), "e refazer, ao de depois");
    write("eventos/estado.toml", disk("eventos/estado.toml") + "nova = \"de fora\"\n");
    const Answer a = h.desk.run("chave nome=\"z\" sobre=\"\"");
    check(!a.ok && has(a.said, "mudou por fora") && has(disk("eventos/estado.toml"), "nova") && h.desk.tales().state.variables.contains("nova"), "uma mudança em cima da de fora não a apaga, e ela já entrou: " + a.said);
    write("eventos/bau.evento.toml", "[evento]\nformato = 1\n\n[pagina.a]\nfaz = '''\nvoar\n'''\n");
    h.desk.refresh();
    bool said = false;
    for (const Flaw& f : h.desk.check()) said |= f.file == "eventos/bau.evento.toml" && f.line == 6 && has(f.what, "voar");
    check(said, "o arquivo de fora que não abre é apontado, com a linha:" + told(h.desk.check()));
    h.no({"evento nome=\"bau\"", "pagina nome=\"b\""}, "não abre"), check(has(disk("eventos/bau.evento.toml"), "voar"), "e não é gravado por cima");

    project();                                              // o jeito do agente: só grava quando pede
    Hand slow(false);
    slow.run({"chave nome=\"minha\" sobre=\"daqui\""});
    check(!has(disk("eventos/estado.toml"), "minha") && slow.desk.unsaved().size() == 1, "sem gravar na hora, o disco espera");
    write("eventos/estado.toml", disk("eventos/estado.toml") + "nova = \"de fora\"\n");
    slow.desk.refresh();
    check(!slow.desk.save().ok && has(disk("eventos/estado.toml"), "de fora") && slow.desk.tales().state.switches.contains("minha"), "o que mudou dos dois lados não se grava por cima, nem se perde");
    slow.editor.undo(), slow.desk.refresh();
    check(slow.desk.tales().state.variables.contains("nova"), "desfeito o daqui, o de fora entra");
    slow.run({"chave nome=\"minha\" sobre=\"daqui\""});
    check(slow.desk.save().ok && has(disk("eventos/estado.toml"), "minha") && has(disk("eventos/estado.toml"), "nova") && slow.desk.unsaved().empty(), "e então grava os dois");
}
// ---- o que já se perdeu uma vez ----
constexpr const char* Sign = "[cena]\nformato = 1\ntipo = \"2d\"\n\n[placa]\nnome = \"Placa\"\nevento.nome = \"placa\"\nvalor.texto = \"Você tem {v.sorte} de sorte.\"\n";
static void stop(const std::string& file, bool yes) {       // a gravação deste arquivo falha: o lugar do provisório está tomado
    const std::string part = root + "/" + file + ".parte";
    if (yes) fs::create_directories(part + "/x"); else fs::remove_all(part);
}
static void other(const std::string& file, const std::string& text) { std::ofstream(root + "/" + file, std::ios::binary) << text; }  // outro programa, que não usa provisório
static void signs() { project(), write("cenas/a.cena.toml", Sign), write("cenas/b.cena.toml", Sign), write("eventos/placa.evento.toml", "[evento]\nformato = 1\n\n[pagina.sempre]\nfaz = '''\nfala \"eu.texto\"\n'''\n"); }
static void words_kept() {                                  // trocar um nome muda só o nome
    signs();
    Hand h;
    const Answer a = h.desk.rename("variavel", "sorte", "azar");
    check(a.ok && has(disk("cenas/b.cena.toml"), "valor.texto = \"Você tem {v.azar} de sorte.\"\n") && h.editor.scene().pieces.at("placa").text("valor.texto") == "Você tem {v.azar} de sorte.", "no texto de uma peça, só {v.nome} muda, nas duas cenas: " + a.said + disk("cenas/b.cena.toml"));
    check(has(a.said, "Grave a cena também"), "e a resposta lembra de gravar a cena aberta: " + a.said);
    write("cenas/b.cena.toml", std::string(Sign) + "\n[outra]\nnota = \"placa\"\nevento.nome = \"placa\"\n"), write("scripts/b.lua", "-- chamar(\"placa\")\nminha_chave(\"porta\") chave(\"porta\") -- chave(\"porta\")\n");
    std::string b = disk("cenas/b.cena.toml");
    check(h.desk.uses("evento", "placa").size() == 2, "sem olhar o disco, o que se sabia vale"), h.desk.refresh(), check(h.desk.uses("evento", "placa").size() == 3, "olhado, a cena que mudou por fora conta de novo");
    write("cenas/b.cena.toml", b.insert(b.find("evento.nome"), "nota = \"placa\"\n"));
    other("scripts/c.lua", "chamar(\"placa\")\nchave(\"porta\")\n"), check(has(h.desk.rename("chave", "porta", "passagem", true).said, "scripts/c.lua"), "a prévia também olha o disco de agora"), fs::remove(root + "/scripts/c.lua");
    check(h.desk.rename("evento", "placa", "aviso").ok, "o evento troca de nome");
    b = disk("cenas/b.cena.toml");
    check(has(b, "nota = \"placa\"\nevento.nome = \"aviso\"") && has(b, "[outra]\nnota = \"placa\"\nevento.nome = \"aviso\""), "a linha é achada no arquivo de agora, e a nota da pessoa fica: " + b);
    check(h.desk.rename("chave", "porta", "passagem").ok && disk("scripts/b.lua") == "-- chamar(\"placa\")\nminha_chave(\"porta\") chave(\"passagem\") -- chave(\"porta\")\n", "no script, nem outra função, nem o comentário: " + disk("scripts/b.lua"));
    write("testes/ruim.eventos.toml", "[teste]\nformato = 1\n\n[caso.a]\nfaz = '''\nvoar \"passagem\"\n'''\n");
    check(has(h.desk.rename("chave", "passagem", "porta").said, "testes/ruim.eventos.toml não abre"), "o teste que não abre é avisado");
    write("cenas/c.cena.toml", "[cena]\nformato = 1\nnada\n"), check(has(h.desk.rename("chave", "porta", "portao", true).said, "cenas/c.cena.toml não abre"), "e a cena também"), fs::remove(root + "/cenas/c.cena.toml");
    h.desk.run({"evento nome=\"s\"", "por pagina=\"sempre\" texto=\"som \\\"sons/a.wav\\\"\""});
    const auto lacks = [&] { for (const Flaw& f : h.desk.check()) if (has(f.what, "sons/a.wav")) return true; return false; };
    check(lacks(), "o som que falta é defeito:" + told(h.desk.check())), write("sons/a.wav", "x"), h.desk.refresh(), check(!lacks(), "criado por fora, deixa de ser:" + told(h.desk.check()));
}
static void writing_fails() {                               // a gravação que falha espera aqui, e volta a tentar; e ninguém apaga antes de gravar
    project();
    Hand h;
    const std::string bau = disk("eventos/bau.evento.toml"), state = disk("eventos/estado.toml");
    stop("eventos/arca.evento.toml", true);
    const Answer a = h.desk.rename("evento", "bau", "arca");
    check(a.ok && has(a.said, "AINDA SÓ AQUI") && disk("eventos/bau.evento.toml") == bau && has(h.desk.leftover(), "==== eventos/arca.evento.toml\n[evento]"), "o novo não foi, e o velho fica no disco: " + a.said);
    check(!h.desk.save().ok && disk("eventos/bau.evento.toml") == bau, "gravar diz que ainda não dá");
    stop("eventos/arca.evento.toml", false);
    h.run({"chave nome=\"minha\" sobre=\"\""}), check(disk("eventos/arca.evento.toml") == bau && disk("eventos/bau.evento.toml") == "(não há)" && h.desk.unsaved().empty(), "na mudança seguinte, o que esperava vai junto");
    stop("eventos/estado.toml", true);
    h.run({"chave nome=\"outra\" sobre=\"que espera\""}), h.desk.news.clear();
    check(!has(disk("eventos/estado.toml"), "outra"), "falhou"), h.run({"chave nome=\"mais\" sobre=\"\""}), h.desk.refresh();
    check(h.desk.tales().state.switches.contains("outra") && h.desk.tales().state.switches.contains("mais") && h.desk.unsaved().size() == 1, "e outra mudança no mesmo arquivo não se recusa, nem perde a que espera: " + h.desk.news);
    stop("eventos/estado.toml", false), check(h.desk.save().ok && has(disk("eventos/estado.toml"), "que espera") && has(disk("eventos/estado.toml"), "mais"), "gravar leva as duas");
    while (h.editor.undoable()) h.editor.undo();
    check(disk("eventos/bau.evento.toml") == bau && disk("eventos/estado.toml") == state && disk("eventos/arca.evento.toml") == "(não há)", "e desfazer tudo volta ao começo");

    project();                                              // renomear com um arquivo mudado por fora: o de fora entra antes, e fica
    Hand k;
    other("eventos/estado.toml", disk("eventos/estado.toml") + "de-fora = \"F\"\n");
    check(k.desk.rename("variavel", "sorte", "azar").ok && has(disk("eventos/estado.toml"), "de-fora = \"F\"") && has(disk("eventos/estado.toml"), "azar = "), "os dois ficam: " + disk("eventos/estado.toml"));
    k.editor.undo(), check(has(disk("eventos/estado.toml"), "de-fora") && has(disk("eventos/estado.toml"), "sorte = "), "e desfazer a troca não leva o de fora");

    project();                                              // e mudado bem na hora de gravar: recusa sem tocar na cena, e nenhum passo de outro se desfaz
    Hand r;
    bool armed = false;
    EventDesk late(r.editor, root, "cenas/a.cena.toml", true, [&](const std::string& path) { if (path.ends_with("estado.toml.parte") && std::exchange(armed, false)) other("eventos/estado.toml", disk("eventos/estado.toml") + "de-fora = \"F\"\n"); return std::string(); });
    check(late.run("chave nome=\"antes\" sobre=\"\"").ok, "um passo de antes"), armed = true;
    const Answer b = late.rename("variavel", "sorte", "azar");
    check(!b.ok && has(b.said, "mudou por fora") && r.editor.scene().pieces.at("bau-1").text("valor.soma") == "sorte" && has(disk("eventos/estado.toml"), "de-fora = \"F\"") && late.tales().state.variables.contains("de-fora") && late.tales().state.switches.contains("antes") && r.editor.undoable() == 2, "recusa, e o de fora fica, no disco e aqui: " + b.said);
    while (r.editor.undoable()) r.editor.undo();

    project();
    fs::create_symlink(root + "/scripts/a.lua", root + "/eventos/estado.toml.parte");
    const std::string script = disk("scripts/a.lua");
    Hand s;
    s.run({"chave nome=\"x\" sobre=\"\""}), check(disk("scripts/a.lua") == script && has(disk("eventos/estado.toml"), "x = \"\""), "um atalho no lugar do provisório não leva a gravação a outro arquivo");
}
// A cena aberta só vai para o disco quando alguém a grava: até lá, um nome trocado a deixa para trás, e a mesa o diz. Ao fechar, ele não troca.
static void scene_behind() {
    const auto all = [](Hand& h) { std::string o; for (const std::string& l : h.desk.behind()) o += l + "\n"; return o; };
    const auto save = [](Hand& h) { write("cenas/a.cena.toml", h.editor.scene().write()); };
    const auto start = [] { signs(), write("cenas/a.cena.toml", Sign), write("eventos/placa.evento.toml", "[evento]\nformato = 1\n\n[pagina.sempre]\nfaz = '''\nfala \"eu.texto\"\nligar \"porta\"\n'''\n"), write("eventos/livre.evento.toml", "[evento]\nformato = 1\n\n[pagina.sempre]\n"); };
    for (const auto& [kind, from, field] : {std::array<std::string, 3>{"evento", "placa", "evento.nome"}, {"variavel", "sorte", "valor.texto"}}) {
        start();
        Hand h;
        const std::string scene = h.editor.scene().write(), state = disk("eventos/estado.toml"), other_scene = disk("cenas/b.cena.toml");
        check(all(h).empty(), "nada trocado, nada falta"), h.desk.closing = true;
        const Answer no = h.desk.rename(kind, from, "novo");
        check(!no.ok && has(no.said, "ao fechar") && h.editor.scene().write() == scene && disk("eventos/estado.toml") == state && disk("cenas/b.cena.toml") == other_scene && disk("eventos/novo.evento.toml") == "(não há)" && !h.editor.undoable(), "ao fechar, o nome que a cena usa não troca em lugar nenhum, " + kind + ": " + no.said);
        check(h.desk.rename("evento", "livre", "solto").ok && disk("eventos/livre.evento.toml") == "(não há)" && all(h).empty(), "e o que ela não usa troca"), check(h.desk.rename("chave", "porta", "portao").ok && all(h).empty(), "nem a chave: nenhum valor de peça guarda uma"), h.desk.closing = false;
        check(h.desk.rename(kind, from, "novo").ok && has(all(h), "placa, " + field + ": no disco, ") && has(all(h), from), "trocado, a cena do disco ficou para trás: " + all(h));
        h.editor.undo(), check(all(h).empty(), "desfeito, não: " + all(h)), h.editor.redo(), check(!all(h).empty(), "refeito, sim");
        check(h.desk.rename(kind, "novo", "outro-nome").ok && h.desk.behind().size() == 1 && has(all(h), from) && has(all(h), "outro-nome"), "trocado duas vezes, do primeiro ao último: " + all(h));
        const std::string again = kind + " nome=\"" + from + "\"" + (kind == "evento" ? " titulo=\"Outro\"" : " sobre=\"\"");
        check(h.desk.run(again).ok && has(all(h), "no disco, "), "recriar o nome velho não cala o aviso: " + all(h)), h.editor.undo();
        save(h), check(all(h).empty(), "gravada a cena, nada falta: " + all(h)), h.editor.undo(), check(has(all(h), "no disco, ") && has(all(h), "outro-nome"), "e desfazer depois de gravar a deixa para trás de novo: " + all(h)), h.editor.redo();
        check(all(h).empty(), "refeito, está igual"), h.editor.run("mudar peca=\"placa\" campo=\"" + field + "\" valor=\"solto\""), check(all(h).empty(), "mudar a peça por querer não é troca de nome: " + all(h));
    }
    start();                                                // a cena daqui já não usa o nome, e a do disco ainda usa
    Hand h;
    h.editor.run("tirar peca=\"placa\" campo=\"evento.nome\""), h.desk.closing = true, check(!h.desk.rename("evento", "placa", "novo").ok, "ao fechar, vale o que a cena diz no disco"), h.desk.closing = false;
    check(h.desk.rename("evento", "placa", "novo").ok && has(all(h), "o de agora, nada"), "e no uso ela também fica para trás: " + all(h));

    project();                                              // os dois lados mudaram: o aviso vem uma vez de cada texto de fora
    Hand k(false);
    k.run({"chave nome=\"minha\" sobre=\"\""});
    const std::string state = disk("eventos/estado.toml");
    const auto news = [&] { k.desk.refresh(); return std::exchange(k.desk.news, {}); };
    other("eventos/estado.toml", state + "um = \"\"\n"), check(has(news(), "mudou aqui e por fora") && news().empty() && news().empty(), "avisa uma vez só"), check(!k.desk.save().ok, "e gravar continua a recusar");
    other("eventos/estado.toml", state + "outro = \"\"\n"), check(has(news(), "mudou aqui e por fora") && news().empty(), "outra mudança de lá, outro aviso");
    k.editor.undo(), check(has(news(), "outro programa mudou") && k.desk.tales().state.variables.contains("outro") && k.desk.save().ok, "desfeito o daqui, entra o de lá");
}
static void cases_kept() {                                  // tirar um caso não leva o que é do vizinho, nem o que a pessoa escreveu
    project();
    const std::string two = "# meus casos\n[teste]\nformato = 1\n\n# o primeiro\n[caso.um]\nfaz = '''\nligar \"porta\"\n'''\n\n# este é o segundo\n# e custou a achar\n[caso.dois]\nfaz = '''\nligar \"porta\"\n'''\n";
    write("testes/b.eventos.toml", two);
    Hand h;
    h.no({"caso nome=\"um\" texto=\"desligar \\\"porta\\\"\""}, "comentário aqui se perderia");
    h.run({"tirar_caso nome=\"um\""}), check(has(disk("testes/b.eventos.toml"), "# este é o segundo\n# e custou a achar\n[caso.dois]") && !has(disk("testes/b.eventos.toml"), "caso.um"), "tirar também: " + disk("testes/b.eventos.toml"));
    h.no({"tirar_caso nome=\"dois\""}, "comentários seus"), check(has(disk("testes/b.eventos.toml"), "# meus casos"), "e o último caso não leva o que a pessoa escreveu");
    h.editor.undo(), check(disk("testes/b.eventos.toml") == two, "desfazer volta letra por letra");
}
// ---- o sorteio ----
// Cada coisa que se escreve leva uma marca própria, e uma marca só pode sumir do disco e daqui por um desfazer, ou com o evento que se apaga.
static std::map<std::string, std::string> whole_disk() {
    std::map<std::string, std::string> all;
    for (const auto& e : fs::recursive_directory_iterator(root)) if (e.is_regular_file()) { const std::string f = e.path().lexically_relative(root).generic_string(); all[f] = disk(f); }
    return all;
}
static std::set<std::string> marks(const std::string& text) {
    std::set<std::string> all;
    for (size_t i = text.find("marca"); i != text.npos; i = text.find("marca", i + 5)) { size_t e = i + 5; while (e < text.size() && text[e] >= '0' && text[e] <= '9') e++; if (e > i + 5) all.insert(text.substr(i, e - i)); }
    return all;
}
static void lottery(unsigned seed, bool failing, bool outsiders) {
    project(), write("cenas/a.cena.toml", std::string(Scene1) + "\n[placa]\nnome = \"Placa\"\nevento.nome = \"placa\"\nvalor.texto = \"Você tem {v.sorte} de sorte.\"\n"), write("cenas/b.cena.toml", Sign), write("eventos/placa.evento.toml", "[evento]\nformato = 1\n\n[pagina.sempre]\nfaz = '''\nfala \"eu.texto\"\n'''\n");
    std::mt19937 dice(seed);
    const auto roll = [&](int n) { return int(dice() % unsigned(n)); };
    Hand h;
    const auto first = whole_disk();
    const std::string scene = h.editor.scene().write();
    std::string story = "semente " + std::to_string(seed) + ":";
    std::set<std::string> unseen;                           // o que outro programa escreveu, e esta mesa ainda não leu
    std::vector<std::string> stopped;
    int n = 0;
    const auto everything = [&] {                           // sem o que já saiu daqui, e só espera para sair do disco
        const std::string left = h.desk.leftover();
        std::string all;
        for (size_t i = 0; i < left.size();) { const size_t e = left.find('\n', i); if (const std::string l = left.substr(i, e - i); !l.ends_with(" (apagado)")) all += l + "\n"; i = e == left.npos ? left.size() : e + 1; }
        for (const auto& [f, t] : whole_disk()) if (!has(left, "==== " + f + " (apagado)")) all += t;
        return all;
    };
    const auto any = [&](const auto& map) { auto i = map.begin(); std::advance(i, roll(int(map.size()))); return i->first; };
    for (int step = 0; step < 24 && !errors; step++) {
        const auto before = marks(everything());
        const std::string mark = "marca" + std::to_string(++n), q = "\"" + mark + "\"";
        const Tales& t = h.desk.tales();
        std::set<std::string> may_go;
        bool turned = false;
        Answer a{true, ""};
        const int what = roll(outsiders ? 15 : 11);
        if (what == 0) story += " chave", a = h.desk.run("chave nome=" + q + " sobre=" + q);
        else if (what == 1) story += " texto", a = h.desk.run("texto chave=\"a." + mark + "\" valor=" + q);
        else if (what == 2) story += " evento", a = h.desk.run("evento nome=" + q + " titulo=" + q);
        else if (what == 3 && !t.events.empty()) { const std::string e = any(t.events); story += " fala em " + e, a = h.desk.run({"evento nome=\"" + e + "\"", "por pagina=\"" + t.events.at(e).pages[0].name + "\" texto=\"fala \\\"" + mark + " {v." + any(t.state.variables) + "}\\\"\""}); }
        else if (what == 4) { const std::string k = any(t.state.switches); story += " renomeia a chave " + k, a = h.desk.rename("chave", k, "k" + std::to_string(n)); may_go = marks(k); }
        else if (what == 5) { const std::string v = any(t.state.variables); story += " renomeia a variável " + v, a = h.desk.rename("variavel", v, "v" + std::to_string(n)); }
        else if (what == 6 && !t.events.empty()) { const std::string e = any(t.events); story += " renomeia o evento " + e, a = h.desk.rename("evento", e, "e" + std::to_string(n)); may_go = marks(e); }
        else if (what == 7) story += " caso", a = h.desk.run("caso nome=" + q + " texto=\"ligar \\\"porta\\\" # " + mark + "\"");
        else if (what == 8 && t.events.size() > 2) { const std::string e = any(t.events); story += " apaga " + e, may_go = marks(t.events.at(e).write() + e), a = h.desk.run("apagar_evento nome=\"" + e + "\""); }
        else if (what == 9 || what == 10) {
            if (failing && roll(2)) {
                if (stopped.empty()) { const std::string f = std::vector<std::string>{"eventos/estado.toml", "idiomas/en.idioma.toml", "eventos/bau.evento.toml", "eventos/e" + std::to_string(n + 1) + ".evento.toml", "cenas/b.cena.toml"}[size_t(roll(5))]; story += " trava " + f, stop(f, true), stopped.push_back(f); }
                else story += " destrava", stop(stopped.back(), false), stopped.pop_back();
            } else {
                if (!failing) h.desk.refresh(), unseen.clear();  // como a janela e o servidor; sem isso, mudam os dois lados
                turned = true, story += roll(3) ? " desfaz" + h.editor.undo() : " refaz" + h.editor.redo();
            }
        } else if (what == 11) h.desk.refresh(), story += " olha", unseen.clear();
        else if (what >= 12) {                              // outro programa, em cima do que está no disco
            const auto now = whole_disk();
            std::vector<std::string> files;
            for (const auto& [f, text] : now) if (f.starts_with("eventos/") || f.starts_with("idiomas/") || (failing && (f == "cenas/b.cena.toml" || f == "scripts/a.lua"))) files.push_back(f);
            const std::string f = files[size_t(roll(int(files.size())))];
            story += " de fora em " + f, other(f, (f.ends_with(".lua") ? "-- " : "# ") + mark + "\n" + now.at(f)), unseen.insert(mark);
        }
        if (!a.ok) { story += "(não: " + a.said.substr(0, 60) + ")"; if (has(a.said, "mudou por fora")) unseen.clear(); }
        if (what >= 4 && what <= 6) unseen.clear();         // trocar um nome lê o disco antes
        auto after = marks(everything());
        for (const auto& [f, t] : whole_disk()) for (const std::string& m : marks(t)) if (unseen.contains(m)) after.insert(m);  // o que esta mesa não leu não sai do disco, nem quando daqui o arquivo já saiu
        for (const std::string& m : before) if (!after.contains(m) && !may_go.contains(m) && !(turned && !unseen.contains(m))) check(false, m + " sumiu. " + story);
        const auto& pieces = h.editor.scene().pieces;       // a cena do disco é a do começo: ela está para trás quando um nome de lá já não há, e aqui se trocou
        const bool late = (!t.events.contains("bau") && pieces.at("bau-1").text("evento.nome") != "bau") || (!t.events.contains("placa") && pieces.at("placa").text("evento.nome") != "placa") || (!t.state.variables.contains("sorte") && (!has(pieces.at("placa").text("valor.texto"), "{v.sorte}") || pieces.at("bau-1").text("valor.soma") != "sorte"));
        check(h.desk.behind().empty() != late, std::string("a cena do disco ") + (late ? "ficou" : "não ficou") + " para trás, e a mesa diz o contrário. " + story);
        if (a.ok && (what < 4 || what == 7) && !(what == 3 && t.events.empty())) check(after.contains(mark), mark + " não ficou em lugar nenhum. " + story);
    }
    for (const std::string& f : stopped) stop(f, false);
    h.desk.refresh();
    for (int i = 0; h.editor.undoable() && !errors; i++) h.editor.undo(), h.desk.refresh(), check(i < 1000, "desfazer não acaba. " + story);
    const Answer a = h.desk.save();
    check(a.ok == h.desk.unsaved().empty() && (a.ok || (failing && outsiders && has(a.said, "mudou por fora"))), "desfeito tudo, ficou o que gravar: " + a.said + ". " + story);
    if (failing && outsiders) return;                       // os dois mudaram o mesmo arquivo: nada sumiu, e quem decide é a pessoa
    const auto last = whole_disk();
    for (const auto& [f, t] : first) check(last.contains(f) && last.at(f) == t, f + " não voltou ao começo. " + a.said + story);
    check(last.size() == first.size() && h.editor.scene().write() == scene, "desfeito tudo, sobrou arquivo, ou a cena mudou. " + story);
}
static void lotteries(unsigned from, unsigned many) { for (unsigned seed = from; seed < from + many && !errors; seed++) lottery(seed, seed % 3 != 1, seed % 3 != 2); }
static void starts() {
    fs::remove_all(root), write("cenas/a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n");
    Hand h;
    check(!h.desk.begun() && h.desk.check().empty(), "sem a pasta eventos, nada é defeito");
    check(h.desk.begin(true).ok && !fs::exists(root + "/eventos"), "a prévia de começar não cria nada");
    check(h.desk.begin().ok && h.desk.begun() && fs::exists(root + "/fichas/item.tipo.toml") && h.editor.cards().types.contains("item"), "começar cria o estado e o tipo dos itens");
    check(h.editor.run("criar_ficha tipo=\"item\" nome=\"moeda\"").ok && h.desk.run(std::vector<std::string>{"evento nome=\"a\"", "por pagina=\"sempre\" texto=\"dar \\\"moeda\\\"\""}).ok && h.desk.check().empty(), "e o primeiro item já serve num evento:" + told(h.desk.check()));
    Flaws wrong;
    check(h.editor.cards().save(root + "/fichas", wrong) && Cards::load(root + "/fichas", wrong), "as fichas gravadas abrem de novo:" + told(wrong));
    check(has(h.desk.begin().said, "pronto"), "começar de novo não muda nada");
}
static void phrases() {
    project();
    Hand h;
    const Tales& t = h.desk.tales();
    const auto say = [&](const std::string& line, const std::string& wanted) { std::string why; const auto l = EventLine::read(line, why); check(l && say_line(*l, t) == wanted, line + " se lê \"" + wanted + "\": " + (l ? say_line(*l, t) : why)); };
    say("fala \"@bau.oi\" quem=\"Ana\"", "Ana: “Sorte: {v.sorte}”"), say("dar \"caldo\" quantos=3", "Dá Caldo (3)"), say("dar \"eu.item\"", "Dá o valor item da peça"), say("ligar [\"a\", \"b\"]", "Liga as chaves a, b"), say("ligar \"eu.aberto\"", "Liga a chave aberto desta peça");
    say("se chave=\"porta\" variavel=\"sorte\" ao_menos=3", "Se há a chave porta ligada, e sorte pelo menos 3:"), say("variavel \"sorte\" soma=-2", "A variável sorte perde 2"), say("dinheiro -5", "Tira 5 de dinheiro"), say("esperar 0.5", "Espera 0,5 s"), say("chamar \"bau\"", "Faz o evento Baú");
    say("mover \"eu\" [\"direita 1\"]", "Move esta peça: direita 1"), say("# oi", "Nota: oi"), say("opcao \"Sim\"", "Se escolhe “Sim”:");
    for (const EventCommand& c : event_commands()) check(!event_title(c).empty() && (c.test || !say_line({c.name, {}, ""}, t).empty()), c.name + " tem título e frase, também sem nenhum campo");
    for (const EventCommand& c : event_commands()) {        // o que o campo mostra, lido de volta, é o mesmo valor
        EventFile f;
        f.pages.push_back({"a", {}, first_lines(c)});
        if (c.opens && c.name != "comprar" && c.name != "vender" && c.name != "se" && c.name != "batalha") check(f.flaws().empty(), c.name + " nasce pronto:" + told(f.flaws()));
    }
    const auto back = [&](const char* command, const char* field, const Value& v, const std::string& shown) {
        const EventCommand* c = event_command(command);
        const EventField* f = nullptr;
        for (const auto* all : {&c->rules, &event_conditions()}) for (const EventField& one : *all) if (!f && one.name == field) f = &one;
        check(f && show_value(v) == shown && read_value(*f, shown) == v, std::string(command) + ", " + field + ": mostra \"" + shown + "\", e lê o mesmo de volta: " + show_value(v) + ", " + (f ? read_value(*f, shown).write() : ""));
    };
    back("dar", "quantos", 2.5, "2,5"), back("dar", "quantos", "sorte", "sorte"), back("ligar", "chave", Value::Texts{"a", "b"}, "a, b"), back("ligar", "chave", "a", "a"), back("ir", "em", Value::Numbers{12, 8}, "12, 8"), back("ir", "em", Value::Numbers{1.5, 2}, "1,5; 2"), back("ir", "em", "porta", "porta");
    back("variavel", "sorteia", Value::Numbers{1, 6}, "1, 6"), back("loja", "vende", true, "sim"), back("mover", "caminho", Value::Texts{"direita 3", "olha cima"}, "direita 3, olha cima"), back("fala", "texto", "Oi, 3", "Oi, 3");
}
static void talks() {                                       // a caixa da fala, com letras de largura fixa
    Screens s;
    s.space = {1920, 1080, {0, 0, 1920, 1080}, 1, 4, [](const std::string& t, float h) { return Vec2{float(t.size()) * h * .5f, h * 1.2f}; }};
    s.put(TalkScreen, talk_screen()), s.open(TalkScreen);
    std::string text;
    for (int i = 0; i < 30; i++) text += "Uma frase de tamanho comum, a de número " + std::to_string(i) + ". ";
    const auto all = talk_pages(s, text);
    size_t used = 0;
    for (const TalkPage& p : all) check(p.lines.size() <= size_t(TalkLines) && p.lines.back().ends_with("."), "cada página cabe, e acaba num fim de frase: " + p.lines.back()), used += p.used;
    check(all.size() > 3 && used == text.size() && talk_pages(s, "Oi.").size() == 1 && talk_pages(s, "").empty(), "a fala comprida se parte em " + std::to_string(all.size()) + " páginas, sem perder letra");
}
static int times() {
    fs::remove_all(root), write("cenas/a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n");
    std::string state = "[estado]\nformato = 1\n\n[chaves]\n", event = "[evento]\nformato = 1\n";
    for (int i = 0; i < 6000; i++) state += "k" + std::to_string(i) + " = \"a chave número " + std::to_string(i) + "\"\n";
    state += "\n[variaveis]\n";
    for (int i = 0; i < 6000; i++) state += "v" + std::to_string(i) + " = \"a variável\"\n";
    for (int i = 0; i < 25; i++) { event += "\n[pagina.n" + std::to_string(i) + "]\nchave = \"k" + std::to_string(i) + "\"\nfaz = '''\n"; for (int k = 0; k < 200; k++) event += "fala \"linha " + std::to_string(k) + "\"\n"; event += "'''\n"; }
    write("eventos/estado.toml", state), write("eventos/grande.evento.toml", event);
    const auto time = [](const char* what, double most, const std::function<void()>& work) { const auto a = std::chrono::steady_clock::now(); work(); const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); printf("%s: %.1f ms\n", what, ms); check(ms < most, std::string(what) + " em menos de " + std::to_string(int(most)) + " ms"); };
    Hand h;
    time("mudar um comando de um evento de 25 páginas", 250, [&] { h.run({"evento nome=\"grande\"", "trocar pagina=\"n12\" linha=7 texto=\"ligar \\\"k9\\\"\""}); });
    time("criar uma chave entre seis mil", 250, [&] { h.run({"chave nome=\"nova\" sobre=\"\""}); });
    time("olhar se algo mudou no disco", 30, [&] { h.desk.refresh(); });
    for (int i = 0; i < 9000; i++) { const std::string n = std::to_string(i), in = root + "/arte/p" + std::to_string(i % 90); if (i < 90) fs::create_directories(in); std::ofstream(in + "/f" + n + ".png") << "x"; }
    for (int i = 0; i < 1000; i++) std::ofstream(root + "/cenas/c" + std::to_string(i) + ".cena.toml") << "[cena]\nformato = 1\n";
    time("olhar o disco de um projeto de dez mil arquivos", 30, [&] { h.desk.refresh(); });
    fs::remove_all(root + "/arte");
    for (int i = 0; i < 1000; i++) fs::remove(root + "/cenas/c" + std::to_string(i) + ".cena.toml");
    time("conferir tudo", 1500, [&] { check(h.desk.check().empty(), told(h.desk.check())); });
    return errors;
}
int main(int argc, char** argv) {
    const std::string what = argc > 1 ? argv[1] : "";
    root = argc > 2 ? argv[2] : what;
    if (root.empty() || (argc > 2 && what != "--tempo" && what != "--sorteio")) return fprintf(stderr, "uso: atelie_event_desk_test [--tempo | --sorteio] PASTA\n"), 2;
    if (what == "--sorteio") return lotteries(1000, 600), printf("%d conferências, %d erros\n", done, errors), errors > 0;
    if (argc > 2) return times() ? 1 : 0;
    commands(), renames(), outside(), words_kept(), writing_fails(), scene_behind(), cases_kept();
    lotteries(1, 9);
    starts(), phrases(), talks();
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
