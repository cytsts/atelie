// SPDX-License-Identifier: MIT
// Os eventos na mão da janela e de um agente, sem janela: os comandos, a fila de desfazer, a troca de nome, o disco que muda por fora e a frase de cada comando.
//   atelie_event_desk_test PASTA              numa pasta que ele cria
//   atelie_event_desk_test --tempo PASTA      seis mil chaves, seis mil variáveis e um evento de 25 páginas
#include <chrono>
#include <cstdio>
#include <filesystem>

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
    write("scripts/a.lua", "-- porta\nlocal nome = \"porta\"\nif chave(\"porta\") then ligar_chave('porta', false) end\n");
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
    check(disk("scripts/a.lua") == "-- porta\nlocal nome = \"porta\"\nif chave(\"passagem\") then ligar_chave('passagem', false) end\n", "no script, só onde é chave: " + disk("scripts/a.lua"));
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
    time("conferir tudo", 1500, [&] { check(h.desk.check().empty(), told(h.desk.check())); });
    return errors;
}
int main(int argc, char** argv) {
    const std::string what = argc > 1 ? argv[1] : "";
    root = argc > 2 ? argv[2] : what;
    if (root.empty() || (argc > 2 && what != "--tempo")) return fprintf(stderr, "uso: atelie_event_desk_test [--tempo] PASTA\n"), 2;
    if (argc > 2) return times() ? 1 : 0;
    commands(), renames(), outside(), starts(), phrases(), talks();
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
