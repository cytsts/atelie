// SPDX-License-Identifier: MIT
// Os eventos sem código, sem jogo nem janela: o arquivo, o editor, cada comando, o estado, a conferência e os testes em texto.
//   atelie_events_test PASTA                  as contas, numa pasta que ele cria
//   atelie_events_test --tempo                seis mil chaves e variáveis, 25 páginas e cem eventos em paralelo
#include <chrono>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <sys/stat.h>
#include <unistd.h>

#include "atelie/image.h"
#include "atelie/story.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool right, const std::string& what) { done++; if (!right) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, std::string_view part) { return text.find(part) != text.npos; }
static std::string all(const Flaws& list) { std::string s; for (const Flaw& f : list) s += "\n      " + f.say(); return s; }
static std::string told(const std::vector<std::string>& list) { std::string s; for (const std::string& l : list) s += "\n      " + l; return s; }
static void write(const fs::path& p, const std::string& text) { fs::create_directories(p.parent_path()); check(save_file(p.string(), text.data(), text.size()), "gravar " + p.string()); }

// ---- o arquivo ----
constexpr const char* Chest = R"(# SPDX-License-Identifier: MIT
# O baú.
[evento]
formato = 1
nome = "Baú"

[pagina.fechado]
gatilho = "agir"
imagem.visivel = true
faz = '''
# abre
ligar "eu.aberto"
repetir 2
  se variavel="sorte" ao_menos=3
    dar "caldo" quantos="sorte"  # muitos
  senao

    dar "caldo"
  fim
fim
'''

[pagina.aberto]
chave = ["eu.aberto", "dia"]
)";
static EventFile file(const std::string& text) { Flaws f; auto e = EventFile::read(text, f); check(e.has_value(), "o evento se lê:" + all(f)); return e.value_or(EventFile{}); }
static std::string body(const std::string& commands, const std::string& more = "") { return "[evento]\nformato = 1\n\n[pagina.uma]\n" + more + "faz = '''\n" + commands + "\n'''\n"; }
static void writes() {
    const EventFile e = file(Chest);
    std::string canonical = Chest;
    canonical.replace(canonical.find("  # muitos"), 10, " # muitos");
    check(e.write() == canonical, "o que se lê se grava igual, com comentário e linha vazia:\n" + e.write());
    Flaws f;
    check(EventFile::read(canonical, f) == e && e.pages.size() == 2 && e.pages[0].lines[1].line == 12, "e volta igual, sabendo as linhas");
    const std::string messy = body("se   chave=\"a\"\nfala \"oi\"   quem=\"B\"\n      fim");
    check(file(messy).write() == body("se chave=\"a\"\n  fala \"oi\" quem=\"B\"\nfim"), "arruma o recuo e os espaços: " + file(messy).write());
    const auto no = [](const std::string& text, const std::string& why) { Flaws w; const bool refused = !EventFile::read(text, w); check(refused && has(all(w), why), "recusa com \"" + why + "\":" + all(w)); };
    no(body("dar \"caldo\" quantos=0"), "linha 6, uma, dar: quantos: 0 passa do limite");
    no(body("voar 3"), "linha 6, uma: não há o comando voar");
    no(body("fala oi"), "linha 6, uma: fala: oi: o texto vai entre aspas");
    no(body("fala"), "linha 6, uma, fala: falta texto");
    no(body("fala \"a\" cor=3"), "linha 6, uma, fala: não usa cor");
    no(body("fala \"a\" \"b\""), "sobrou \"b\"");
    no(body("se chave=\"a\"\nfala \"x\""), "linha 6, uma, se: falta o fim deste bloco");
    no(body("fim"), "linha 6, uma, fim: não há bloco aberto");
    no(body("senao"), "linha 6, uma, senao: só vai dentro de se ou comprar ou vender");
    no(body("se chave=\"a\"\nsenao\nsenao\nfim"), "linha 8, uma, senao: já veio neste bloco");
    no(body("escolha\nfala \"x\"\nfim"), "linha 7, uma, fala: aqui falta opcao");
    no(body("escolha\nfim"), "a escolha não tem nenhuma opcao");
    no(body("sair"), "linha 6, uma, sair: só vai dentro de repetir");
    no(body("se"), "falta uma condição");
    no(body("se ao_menos=3\nfim"), "falta variavel");
    no(body("se variavel=\"a\"\nfim"), "falta ao_menos, ate ou igual");
    no(body("mover \"a\" [\"norte 3\"]"), "não entendi o passo \"norte 3\"");
    no(body("mover \"a\" [\"olha 3\"]"), "não entendi o passo");
    no(body("variavel \"a\" sorteia=[3, 1]"), "o menor primeiro");
    no(body("efeito \"tremer\" cor=[1, 1, 1]"), "tremer não usa cor");
    no(body("efeito \"escurecer\""), "falta quanto");
    no(body("efeito \"voar\""), "é um destes: escurecer");
    no(body("agir \"a\""), "só serve nos casos de teste");
    no(body("fala \"a\"", "gatilho = \"pular\"\n"), "linha 5, uma, gatilho: é um destes: agir");
    no(body("fala \"a\"", "cor = 3\n"), "linha 5, uma, cor: não há este campo");
    no(body("fala \"a\"", "evento.nome = \"x\"\n"), "a página não muda o evento da peça"), no(body("fala \"a\"", "valor.item = \"x\"\n"), "nem os valores");
    no("[evento]\nformato = 1\n", "falta uma página");
    no("[evento]\nformato = 2\nnovidade = {a = 1}\n", "foi gravado por um Ateliê mais novo");
    no("[pagina.a]\n", "a primeira tabela é [evento]");
    no("[evento]\nformato = 1\n[pagina.a]\n[pagina.a]\n", "há duas páginas com este nome");
    no("[evento]\nformato = 1\n[pagina.a]\nfaz = '''\nparar\n", "falta a linha '''");
    no("[evento]\nformato = 1\n[pagina.a]\n# nota\n", "comentário aqui se perderia");
}
static void edits() {
    EventEditor e(file(Chest));
    const EventFile first = e.file();
    const auto run = [&](const std::string& line) { const Answer a = e.run(line); check(a.ok, line + ": " + a.said); };
    const auto no = [&](const std::string& line, const std::string& why) { const EventFile was = e.file(); const Answer a = e.run(line); check(!a.ok && has(a.said, why) && e.file() == was, line + " é recusado com \"" + why + "\", e nada muda: " + a.said); };
    run("por pagina=\"fechado\" linha=3 texto=\"dinheiro 5\\nse chave=\\\"dia\\\"\"");
    check(e.file().pages[0].lines[2].write() == "dinheiro 5" && e.file().pages[0].lines[4].name == "fim", "o bloco novo ganha o fim");
    run("tirar pagina=\"fechado\" linha=6");
    check(e.file().pages[0].lines.size() == 5, "tirar o repetir leva o bloco inteiro: " + e.file().write());
    run("mover pagina=\"fechado\" linha=4 para=1");
    check(e.file().pages[0].lines[0].name == "se" && e.file().pages[0].lines[1].name == "fim", "mover leva o bloco: " + e.file().write());
    run("trocar pagina=\"fechado\" linha=5 texto=\"dinheiro 7\""), run("mudar pagina=\"fechado\" campo=\"gatilho\" valor=\"encostar\""), run("mudar campo=\"nome\""), run("pagina nome=\"meio\" posicao=2"), run("tirar_pagina nome=\"aberto\"");
    check(e.file().pages.size() == 2 && e.file().pages[1].name == "meio" && e.file().pages[0].trigger() == "encostar" && e.file().fields.empty(), "as páginas e os campos mudam");
    no("por pagina=\"fechado\" texto=\"voar\"", "não há o comando voar"), no("por pagina=\"nada\" texto=\"parar\"", "não há a página nada"), no("tirar pagina=\"fechado\" linha=99", "linha: há");
    no("tirar pagina=\"fechado\" linha=2", "falta o fim"), no("mudar pagina=\"fechado\" campo=\"gatilho\" valor=3", "gatilho"), no("nada", "não há o comando nada");
    check(!e.run(std::vector<std::string>{"pagina nome=\"z\"", "voar"}).ok && !e.file().find("z"), "de vários, todos ou nenhum");
    int steps = 0;
    while (!e.undo().empty()) steps++;
    check(steps == 8 && e.file() == first, "desfazer tudo volta ao começo, em " + std::to_string(steps) + " passos");
    while (!e.redo().empty()) steps--;
    check(!steps && e.file().find("meio"), "e refazer traz de volta");
    run(R"(por pagina="meio" texto="escolha\nopcao \"A\"\nse chave=\"x\"\nparar\nsenao\nparar\nfim\nopcao \"B\"\ndinheiro 1")");
    run("mover pagina=\"meio\" linha=8 para=2"), check(e.file().pages[1].lines[2].name == "dinheiro" && e.file().pages[1].lines[3].write() == "opcao \"A\"", "mover uma resposta leva o que está nela: " + e.file().write());
    run("tirar pagina=\"meio\" linha=4"), check(e.file().pages[1].lines.size() == 4 && e.file().pages[1].lines[3].name == "fim", "e tirar também, com os blocos de dentro: " + e.file().write());
    run("pagina nome=\"meio\" novo=\"outra\""), check(e.file().pages[1].name == "outra" && e.file().pages[1].lines.size() == 4, "a página troca de nome, sem sair do lugar");

    StateEditor s;
    check(s.run("chave nome=\"dia\" sobre=\"É dia\"").ok && s.run("mudar campo=\"dinheiro\" valor=5").ok && !s.run("mudar campo=\"dinheiro\" valor=-5").ok && !s.run("chave nome=\"É\" sobre=\"\"").ok, "o estado também se edita");
    check(s.file().write() == "[estado]\nformato = 1\ndinheiro = 5\n\n[chaves]\ndia = \"É dia\"\n", "e se grava: " + s.file().write());
    Flaws f;
    check(StateFile::read(s.file().write(), f) == s.file() && !s.undo().empty() && s.file().fields.empty(), "volta igual, e se desfaz");
    check(!StateFile::read("[estado]\nformato = 1\nmoedas = 3\n", f) && has(all(f), "linha 3, estado, moedas: não há este campo"), "campo que não há:" + all(f));
}

// O que o editor aceita, o leitor abre igual: textos sorteados, com tudo o que fecha aspas, bloco, lista ou linha.
static void any_text() {
    Match luck(11);
    const auto pick = [&](int n) { return int(luck.dice("t").between(0, n - 1)); };
    const std::string bits[] = {"'''", "'", "\"", "\\", "\n", "\r", "\t", "#", "@", "{", "}", "[", "]", "=", ",", " ", "a", "é", "😀", "\x01", "|", "fim", "\\n"};
    const auto text = [&] { std::string s; for (int i = pick(7); i >= 0; i--) s += bits[pick(int(std::size(bits)))]; return s; };
    const auto said = [&] { return Value(text()).write(); };
    EventEditor e(file(Chest));
    StateEditor s;
    int fine = 0, tried = 0;
    Flaws f;
    for (int i = 0; i < 3000; i++) {
        const std::string lines[] = {"fala " + said() + " quem=" + said(), "escolha\nopcao " + said() + "\nfim", "#" + text(), "parar #" + text(), "\n\nfala " + said() + "\n\n\n", "loja [" + said() + ", " + said() + "]", "script \"f\" com=[" + said() + "]", "ligar " + said()};
        const std::string asks[] = {"por pagina=\"fechado\" texto=" + Value(lines[pick(8)]).write(), "trocar pagina=\"fechado\" linha=1 texto=" + Value(lines[pick(8)]).write(), "mudar campo=\"nome\" valor=" + said(), "mudar campo=\"quem\" valor=" + said(), "mudar pagina=\"aberto\" campo=\"item\" valor=[" + said() + "]", "mudar pagina=\"aberto\" campo=\"texto.frase\" valor=" + said(), "tirar pagina=\"fechado\" linha=1", "tirar pagina=\"fechado\" linha=" + std::to_string(e.file().pages[0].lines.size())};
        const std::string& ask = asks[pick(8)];
        tried++;
        if (!e.run(ask).ok) continue;
        fine++;
        const auto back = EventFile::read(e.file().write(), f);
        if (!(back == e.file())) { check(false, "o editor aceitou, e o leitor não abre igual: " + ask + all(f) + "\n" + e.file().write()); break; }
        if (e.file().pages[0].lines.size() > 60) while (!e.undo().empty()) {}
        if (s.run("chave nome=\"c" + std::to_string(pick(20)) + "\" sobre=" + said()).ok && !(StateFile::read(s.file().write(), f) == s.file())) { check(false, "o estado não volta igual:" + all(f) + s.file().write()); break; }
    }
    check(fine > tried / 2, "o editor aceita a maior parte: " + std::to_string(fine) + " de " + std::to_string(tried));
    EventEditor big(file(Chest));
    std::string many;
    for (int i = 0; i < 9000; i++) many += "parar\n";
    check(big.run("por pagina=\"fechado\" texto=" + Value(many).write()).ok && big.run("por pagina=\"fechado\" texto=" + Value(many).write()).ok, "nove mil linhas cabem");
    const Answer more = big.run("por pagina=\"fechado\" texto=" + Value(many).write());
    check(!more.ok && has(more.said, "cabem 20000 linhas"), "e o que o leitor não abriria, o editor recusa: " + more.said);
}

// ---- rodar ----
struct World : StoryWorld {
    Story* story = nullptr;
    std::vector<StoryAsk> asked;
    std::vector<std::string> log;
    std::set<std::string> moving;
    std::deque<Value> replies;
    bool leaving = false;
    std::function<void()> gone;                             // o que acontece ao mudar de lugar
    std::map<int, std::string> parties;
    Arguments mine;                                         // os valores da peça p
    Arguments own(const std::string& p) override { return p == "p" ? mine : Arguments{}; }
    void ask(const StoryAsk& a) override { asked.push_back(a); if (!replies.empty()) { story->answer(replies.front()); replies.pop_front(); } }
    void walk(const StoryRoute& r) override { log.push_back("anda " + r.piece + " " + r.steps[0]), moving.insert(r.piece); }
    bool walking(const std::string& p) override { return moving.contains(p); }
    std::string go(const StoryTrip& t) override { log.push_back("vai " + t.scene + " " + (t.place ? t.place->write() : "") + " " + t.side + (t.map.empty() ? "" : " mapa " + t.map) + (t.cell ? " lugar " + std::to_string((*t.cell)[0]) + "," + std::to_string((*t.cell)[1]) : "")); if (gone) gone(); return ""; }
    bool going() override { return leaving; }
    std::string call(const std::string& f, const Arguments& with) override { std::string line = f; for (const auto& [k, v] : with) line += " " + k + "=" + v.write(); log.push_back(line); return f == "tremer" ? "não deu" : ""; }
    void tell(const std::string& f, const std::vector<Value>& with) override { std::string line = "avisa " + f; for (const Value& v : with) line += " " + v.write(); log.push_back(line); if (gone) gone(); }
    std::string save(int slot) override { std::string why; parties[slot] = story->state.write(why); return why; }
    bool kept() override { return parties.contains(0); }
    std::string load(int slot, bool& found) override { found = parties.contains(slot); return found ? story->state.read(parties[slot]) : ""; }
    void trouble(const std::string& t) override { log.push_back("! " + t); }
};
static Cards cards() {
    Flaws f;
    const std::string item = "[tipo]\nformato = 1\nnome = \"Itens\"\n\n[campos.nome]\nnome = \"Nome\"\ntipo = \"texto\"\nate = 40\npadrao = \"\"\n\n[campos.preco]\nnome = \"P\"\ntipo = \"inteiro\"\nde = 0\nate = 999\npadrao = 10\n";
    const std::string hero = "[tipo]\nformato = 1\nnome = \"H\"\n\n[campos.nome]\nnome = \"Nome\"\ntipo = \"texto\"\nate = 40\npadrao = \"\"\n\n[campos.vida]\nnome = \"V\"\ntipo = \"inteiro\"\nde = 1\nate = 999\npadrao = 20\n\n[campos.folego]\nnome = \"F\"\ntipo = \"inteiro\"\nde = 0\nate = 999\npadrao = 8\n";
    auto c = Cards::read({{"item.tipo.toml", item}, {"item.fichas.toml", "[fichas]\nformato = 1\n\n[caldo]\nnome = \"Caldo\"\npreco = 12\n\n[limao]\n"}, {"traje.tipo.toml", item}, {"traje.fichas.toml", "[fichas]\nformato = 1\n\n[capa]\npreco = 5\n"}, {"heroi.tipo.toml", hero}, {"heroi.fichas.toml", "[fichas]\nformato = 1\n\n[ana]\nnome = \"Ana\"\n\n[bia]\nvida = 30\n"}}, f);
    check(c.has_value(), "as fichas do teste se leem:" + all(f));
    return c.value_or(Cards{});
}
struct Stage {                                              // um projeto na memória, com um evento que se dá em texto
    Tales tales;
    World world;
    Match match{7};
    std::unique_ptr<Story> story;
    explicit Stage(const std::map<std::string, std::string>& events = {}, const std::string& state = "grupo = [\"ana\"]\ndinheiro = 50\nbolsa = [\"caldo\"]\nitens = [\"item\", \"traje\"]\ncabem = 9\n") {
        Flaws f;
        auto s = StateFile::read("[estado]\nformato = 1\n" + state, f);
        check(s.has_value(), "o estado do teste se lê:" + all(f));
        tales.any = true, tales.cards = cards();
        if (s) tales.state = *s;
        for (const auto& [name, text] : events) tales.events[name] = file(text);
        tales.compile(), story = std::make_unique<Story>(tales, match, world), world.story = story.get(), story->restart();
    }
    void run(const std::string& commands, int steps = 50) {  // como um evento comum da peça p
        tales.events["agora"] = file(body(commands)), tales.compile(), story->stop();
        check(story->call("agora", "p"), "começa");
        for (int i = 0; i < steps && story->busy(); i++) story->step(1. / 60);
    }
    long long life(const char* who) { Data* h = story->state.hero(who); const auto* n = h ? std::get_if<long long>(&h->find("hp")->one) : nullptr; return n ? *n : -1; }
};
static std::vector<ScriptFunction> calls(Story& story, const Tales& tales, std::function<std::string(const std::string&)> fight) { std::vector<ScriptFunction> all; for (auto& f : story_functions(story, tales, std::move(fight))) all.push_back(std::move(f.call)); return all; }
static void commands() {
    Stage s;
    GameState& st = s.story->state;
    check(st.money == 50 && st.bag.at("caldo") == 1 && s.life("ana") == 20, "o estado do começo");
    s.run("ligar [\"a\", \"eu.b\"]\nvariavel \"x\" poe=4 soma=2 vezes=3\nse chave=\"a\" variavel=\"x\" igual=18 ate=\"x\"\nvariavel \"y\" poe=1\nsenao\nvariavel \"y\" poe=2\nfim");
    check(st.on("a") && st.on("#p.b") && st.number("x") == 18 && st.number("y") == 1, "chave, variável e se");
    s.run("desligar \"a\"\nse chave=\"a\"\nvariavel \"y\" poe=5\nsenao\nvariavel \"y\" poe=6\nfim\nse sem_chave=\"a\" heroi=\"ana\" sem_heroi=\"bia\" item=\"caldo\" sem_item=\"limao\" dinheiro=50 ate_dinheiro=50\nvariavel \"z\" soma=1\nfim");
    check(!st.on("a") && st.number("y") == 6 && st.number("z") == 1, "senão, e as outras condições");
    s.run("repetir 3\nrepetir\nvariavel \"n\" soma=1\nsair\nvariavel \"n\" soma=100\nfim\nfim\nvariavel \"m\" soma=1\nparar\nvariavel \"m\" soma=100");
    check(st.number("n") == 3 && st.number("m") == 1, "repetir dentro de repetir, sair e parar");
    s.run("variavel \"d\" sorteia=[3, 5]");
    check(st.number("d") >= 3 && st.number("d") <= 5, "sortear");
    s.run("dar \"caldo\" quantos=20\ndar \"capa\"\ntirar \"limao\" quantos=3");
    check(st.bag.at("caldo") == 9 && st.kept.at("capa") == 1 && !st.bag.contains("capa") && !st.bag.contains("limao"), "dar até o que cabe; o que não é do primeiro tipo fica à parte; tirar o que não há não deixa zero");
    s.run("tirar \"caldo\" quantos=9\ncomprar \"caldo\" quantos=2\nvariavel \"c\" poe=1\nsenao\nvariavel \"c\" poe=2\nfim\ncomprar \"caldo\" quantos=3\nvariavel \"c\" soma=10\nsenao\nvariavel \"c\" soma=20\nfim");
    check(st.money == 26 && st.bag.at("caldo") == 2 && st.number("c") == 21, "comprar, e o que fazer se o dinheiro não dá: " + std::to_string(st.money));
    s.run("vender \"capa\"\nfim\nvender \"capa\"\nsenao\nvariavel \"c\" poe=7\nfim\nvender \"caldo\" preco=100\nfim");
    check(st.money == 26 + 2 + 100 && !st.kept.contains("capa") && st.number("c") == 7, "vender por metade, ou pelo preço dito");
    s.run("dinheiro -1000\ndinheiro 7"), check(st.money == 7, "o dinheiro não fica negativo");
    s.run("entra \"bia\" nivel=3\nentra \"ana\"\ncura \"ana\" vida=-15"), check(st.heroes.size() == 2 && s.life("bia") == 30 && s.life("ana") == 5, "quem entra, uma vez só, e quem se machuca");
    s.run("cura vida=3"), check(s.life("ana") == 8 && s.life("bia") == 30, "a cura não passa do cheio");
    s.run("cura\nsai \"bia\""), check(s.life("ana") == 20 && st.heroes.size() == 1, "cura inteira, e quem sai");

    s.world.log.clear(), s.world.replies = {true, 2., true, 5., std::string("derrota"), true};
    s.run("fala \"Tem {dinheiro}, {v.d2}{item.caldo} {nome.caldo} de {heroi.1} {nada}\" quem=\"Q\"\nescolha\nopcao \"um\"\nvariavel \"e\" poe=1\nopcao \"dois\"\nvariavel \"e\" poe=2\nfim\nfala \"antes\"\nnumero \"quantos?\" em=\"f\" ate=9\nbatalha \"ratos\"\nvitoria\nvariavel \"b\" poe=1\nderrota\nvariavel \"b\" poe=2\nfim\nloja [\"caldo\"] vende=true");
    check(s.world.asked[0].text == "Tem 7, 01 Caldo de Ana {nada}" && s.world.asked[0].who == "Q" && s.world.asked[0].followed, "a fala, com o que muda dentro, e já sabendo que vem a escolha: " + s.world.asked[0].text);
    check(st.number("e") == 2 && st.number("f") == 5 && st.number("b") == 2 && s.world.asked.size() == 6 && s.world.asked[5].sells && !s.story->busy(), "escolha, número, batalha e loja seguem a resposta");
    s.world.asked.clear(), s.run("fala \"um\"", 5), check(s.story->busy() && s.story->waits() && s.world.asked.size() == 1, "sem resposta, a fala espera");

    s.world.log.clear();
    s.run("som \"a.wav\" volume=0.5\nmusica \"\"\nefeito \"escurecer\" quanto=1 segundos=0.05 espera=true\nefeito \"tremer\"\nscript \"abre\" com=[1, 2]\nir em=[3, 4] olha=\"cima\"\nmover \"eu\" [\"cima 1\"]\nmover \"quem_joga\" [\"olha cima\"] espera=true\nvariavel \"fim\" poe=1", 20);
    const std::vector<std::string> want{"tocar arquivo=\"a.wav\" volume=0.5", "musica arquivo=\"\"", "escurecer quanto=1 segundos=0.05", "tremer", "! eventos/agora.evento.toml: linha 9, uma: não deu", "avisa abre 1 2", "vai  [3, 4] cima", "anda p cima 1", "anda heroi olha cima"};
    std::string got;
    for (const auto& l : s.world.log) got += l + "\n";
    check(s.world.log == want && s.story->busy(), "o que se pede ao mundo, na ordem, e ele espera quem anda:\n" + got);
    s.world.moving.clear(), s.story->step(.1), check(!s.story->busy() && st.number("fim") == 1, "e segue quando ela chega");
    s.run("esperar 0.5\nvariavel \"t\" poe=1", 30), check(s.story->busy(), "espera meio segundo"), s.story->step(.1), check(st.number("t") == 1, "e não mais");
    s.world.log.clear(), s.run("ir mapa=\"mapas/b.mapa.toml\" lugar=[3, -4] olha=\"baixo\"\nir \"cenas/a.cena.toml\" em=\"eu\"");
    check(s.world.log == std::vector<std::string>{"vai   baixo mapa mapas/b.mapa.toml lugar 3,-4", "vai cenas/a.cena.toml \"p\" "}, "ir leva a um mapa e a um lugar da grade: " + s.world.log.at(0));
    for (const auto& [line, why] : {std::pair{"ir lugar=[1.5, 2]", "lugar: é [x, y], um lugar na grade do mapa, com números inteiros"}, std::pair{"ir lugar=\"cama\"", "lugar: é [x, y]"}, std::pair{"ir lugar=[1, 2] em=\"cama\"", "é lugar ou em, e não os dois"}, std::pair{"ir", "falta dizer aonde"}, std::pair{"ir lugar=[1, 99999999]", "lugar: "}}) {
        Flaws bad;
        check(!EventFile::read(body(line), bad) && has(all(bad), why), std::string(line) + " é recusado: " + all(bad));
    }
    s.run("guardar espaco=3\nligar \"depois\"\ncontinuar espaco=4\nligar \"vazio\"\ncontinuar espaco=3\nligar \"nunca\"");
    {                                                       // continuar volta à mesma sorte; com outra_sorte, não
        s.run("guardar espaco=5");
        const auto luck = [&](const char* more) { s.run(std::string("continuar espaco=5") + more); return s.match.dice("prova").between(1, 1'000'000'000); };
        s.match.sow(7);
        const auto first = luck("");
        check(first == Match{7}.dice("prova").between(1, 1'000'000'000), "continuar sozinho não mexe na sorte");
        s.match.sow(7);
        const auto other = luck(" outra_sorte=true"), third = luck(" outra_sorte=true");
        check(other != first && third != other && third != first, "outra_sorte muda os sorteios, e cada vez para outros");
        s.world.parties.clear();
    }
    s.run("se partida=true\nligar \"havia\"\nfim\nse partida=false\nligar \"faltava\"\nfim\nguardar\nse partida=true\nligar \"ha\"\nfim\nse partida=false\nligar \"falta\"\nfim");
    check(!st.on("havia") && st.on("faltava") && st.on("ha") && !st.on("falta"), "a condição partida olha o espaço automático, antes e depois de guardar");
    check(!st.on("depois") && !st.on("vazio") && !st.on("nunca") && !s.story->busy(), "guardar e continuar: o que veio depois some, e o evento não segue");
    s.run("ligar \"a\"\nfechar\nligar \"nunca\""), check(s.world.log.back() == "fechar_jogo" && st.on("a") && !st.on("nunca") && !s.story->busy(), "fechar pede ao jogo, e o evento acaba");
    s.run("ligar \"a\"\nrecomecar"), check(!st.on("a") && st.money == 50, "recomeçar");
}
static void pages() {
    const std::string text = "[evento]\nformato = 1\n\n[pagina.a]\nfaz = '''\nfala \"a\"\n'''\n\n[pagina.b]\nchave = \"k\"\ngatilho = \"encostar\"\n\n[pagina.c]\nchave = \"k\"\nitem = \"limao\"\nfaz = '''\nparar\n'''\n";
    Stage s({{"e", text}, {"auto", body("variavel \"n\" soma=1", "gatilho = \"sozinho\"\nsem_chave = \"chega\"\n")}, {"par", body("repetir\nvariavel \"p\" soma=1\nesperar 0\nfim", "gatilho = \"paralelo\"\n")}});
    std::string turned;
    s.story->turned = [&](const std::string& p, const EventPage* was, const EventPage* now) { turned += p + ":" + (was ? was->name : "-") + ">" + (now ? now->name : "-") + " "; };
    s.story->arrive("x", {{"p", "e"}, {"q", "e"}});
    check(turned == "p:->a q:->a " && s.story->page("p")->name == "a", "ao chegar, cada peça sabe a página: " + turned);
    turned.clear(), s.story->state.turn("k", true), s.story->step(.1);
    check(turned == "p:a>b q:a>b " && !s.story->start("p"), "vale a última que serve, e a sem comandos não começa: " + turned);
    s.story->give("limao", 1), s.story->step(.1), check(s.story->page("q")->name == "c" && s.story->start("q"), "a de baixo ganha"), s.story->stop();
    s.story->state.turn("x#p.z", true), check(s.story->serves({{"chave", "eu.z"}}, "x#p") && !s.story->serves({{"chave", "eu.z"}}, "x#q"), "a chave eu. é de uma peça só");

    s.story->arrive("x", {{"p", "auto"}, {"q", "par"}});
    for (int i = 0; i < 10; i++) s.story->step(.1);
    check(s.story->state.number("n") == 10 && s.story->state.number("p") == 10, "sozinho recomeça a cada passo, e o paralelo corre ao lado: " + Value(s.story->state.number("n")).write() + " e " + Value(s.story->state.number("p")).write());
    s.story->state.turn("chega", true);
    for (int i = 0; i < 3; i++) s.story->step(.1);
    check(s.story->state.number("n") == 10 && !s.story->busy(), "até a página deixar de servir");
}
static void loops() {
    Stage s({{"roda", body("chamar \"roda\"\nvariavel \"r\" soma=1")}});
    s.run("repetir\nvariavel \"n\" soma=1\nfim", 1);
    check(s.story->busy() && s.story->state.number("n") == 333 && s.world.log.size() == 1 && has(s.world.log[0], "eventos/agora.evento.toml: linha 7, uma: fez 1000 comandos num passo sem esperar nada"), "o laço sem fim para no teto, e avisa onde: " + Value(s.story->state.number("n")).write() + " " + (s.world.log.empty() ? "" : s.world.log[0]));
    s.story->step(.1), check(s.story->state.number("n") == 667, "e continua no passo seguinte");
    s.world.log.clear(), s.run("chamar \"roda\""), check(s.story->state.number("r") == 49 && !s.world.log.empty() && has(s.world.log[0], "eles se chamam em roda?"), "evento que se chama para na conta: " + Value(s.story->state.number("r")).write());
    std::map<std::string, std::string> many;
    std::vector<Story::Place> places;
    for (int i = 0; i < 40; i++) many["e" + std::to_string(i)] = body("repetir\nvariavel \"n" + std::to_string(i) + "\" soma=1\nfim", "gatilho = \"paralelo\"\n"), places.push_back({"p" + std::to_string(i), "e" + std::to_string(i)});
    Stage t(many);
    t.story->arrive("x", places);
    for (int i = 0; i < 40; i++) t.story->step(.1);
    double total = 0, least = 1e9;
    for (int i = 0; i < 40; i++) { const double n = t.story->state.number("n" + std::to_string(i)); total += n, least = std::min(least, n); }
    check(total < 40 * Story::MostInAll / 2.9 && least > 0, "quarenta laços sem espera respeitam o teto de todos, e cada um tem a sua vez: " + Value(total).write() + ", o menor " + Value(least).write());
}
static void crosses() {                                      // o paralelo que pediu a viagem passa para a outra cena; os outros param
    Stage s({{"vai", body("variavel \"n\" soma=1\nir \"b\"\nvariavel \"m\" soma=1\nesperar 100", "gatilho = \"paralelo\"\n")}, {"fica", body("esperar 1\nvariavel \"k\" soma=1\nesperar 100", "gatilho = \"paralelo\"\n")}});
    Story& story = *s.story;
    story.arrive("a", {{"p", "vai"}, {"q", "fica"}}), s.world.leaving = true, story.step(.1);
    story.arrive("b", {{"p", "vai"}}), s.world.leaving = false;
    for (int i = 0; i < 30; i++) story.step(.1);
    check(story.state.number("n") == 2 && story.state.number("m") == 2, "o que viajou segue, e o da peça de mesmo nome da cena nova é outro: " + Value(story.state.number("n")).write() + ", " + Value(story.state.number("m")).write());
    check(story.state.number("k") == 0, "e o que não pediu a viagem parou");
    story.arrive("c", {}), story.step(200), check(story.state.number("m") == 2, "numa troca que ele não pediu, também para");

    Stage r({{"gira", body("ir \"b\"\nrepetir\nvariavel \"r\" soma=1\nesperar 0\nfim", "gatilho = \"paralelo\"\nsem_chave = [\"k\", \"eu.k\"]\n")}});
    for (const char* key : {"k", "a#p.k"}) {
        r.story->restart(), r.story->arrive("a", {{"p", "gira"}}), r.world.leaving = true, r.story->step(.1), r.story->arrive("b", {}), r.world.leaving = false;
        for (int i = 0; i < 10; i++) r.story->step(.1);
        const double before = r.story->state.number("r");
        r.story->state.turn(key, true);
        for (int i = 0; i < 10; i++) r.story->step(.1);
        check(before >= 9 && r.story->state.number("r") <= before + 1, std::string("o que repete fora da cena dele para quando a página deixa de valer, com ") + key + ": " + Value(before).write() + ", " + Value(r.story->state.number("r")).write());
    }
}
static void ends() {                                         // a peça que some, ou que muda de página, no meio do evento dela
    Stage s({{"pede", body("fala \"oi\"\nvariavel \"n\" poe=1", "gatilho = \"paralelo\"\n")}, {"vai", body("ir em=[1, 2]\nvariavel \"n\" poe=1\nvariavel \"n\" soma=1", "gatilho = \"paralelo\"\n")},
             {"avisa", body("script \"x\"\nvariavel \"n\" poe=1", "gatilho = \"paralelo\"\n")}, {"gira", "[evento]\nformato = 1\n\n[pagina.a]\ngatilho = \"paralelo\"\nfaz = '''\nrepetir\nvariavel \"a\" soma=1\nligar \"k\"\nvariavel \"b\" soma=1\nesperar 0\nfim\n'''\n\n[pagina.b]\nchave = \"k\"\ngatilho = \"paralelo\"\nfaz = '''\nrepetir\nvariavel \"c\" soma=1\nesperar 0\nfim\n'''\n"}});
    Story& story = *s.story;
    story.arrive("x", {{"p", "pede"}}), story.step(.1);
    check(story.waits() && s.world.asked.size() == 1, "o paralelo pergunta");
    story.place({{"q", "pede"}}), check(!story.waits(), "a peça que perguntou sumiu: ninguém espera mais");
    story.step(.1), check(story.waits() && s.world.asked.size() == 2, "e outra pode perguntar");
    story.answer(true), story.step(.1), check(story.state.number("n") == 1, "com a resposta dela");

    story.arrive("x", {{"p", "vai"}}), story.state.set("n", 0), s.world.gone = [&] { story.place({}); };
    for (int i = 0; i < 3; i++) story.step(.1);
    check(story.state.number("n") == 0, "a peça que some no meio do próprio comando para ali: " + Value(story.state.number("n")).write());

    story.arrive("x", {{"p", "avisa"}});
    for (int i = 0; i < 3; i++) story.step(.1);
    check(story.state.number("n") == 0, "também quando o comando não espera: " + Value(story.state.number("n")).write());

    s.world.gone = [&] { story.stop(); };
    s.run("script \"x\"\nvariavel \"n\" poe=1"), check(!story.busy() && story.state.number("n") == 0, "parar tudo, do meio de um comando");
    s.world.gone = {}, s.world.asked.clear(), s.run("fala \"oi\"\nvariavel \"n\" poe=7", 3), story.arrive("y", {}), story.step(.1);
    check(story.waits() && s.world.asked.size() == 2, "a cena trocou no meio da fala: ela aparece de novo"), story.answer(true), story.step(.1), check(story.state.number("n") == 7 && !story.busy(), "e o evento segue");
    story.arrive("x", {{"p", "gira"}});
    for (int i = 0; i < 10; i++) story.step(.1);
    check(story.state.number("a") == 1 && story.state.number("b") == 1 && story.state.number("c") >= 7, "o paralelo que trocou de página acaba o que fazia, não dá outra volta, e a página nova começa: " + Value(story.state.number("a")).write() + " " + Value(story.state.number("c")).write());
    Stage late({{"e", "[evento]\nformato = 1\n\n[pagina.a]\ngatilho = \"paralelo\"\nfaz = '''\nligar \"k\"\nesperar 0\nrepetir\n  variavel \"a\" soma=1\n  esperar 0\nfim\nvariavel \"b\" soma=1\n'''\n\n[pagina.b]\nchave = \"k\"\n"}});
    late.story->arrive("x", {{"p", "e"}});
    for (int i = 0; i < 9; i++) late.story->step(.1);
    check(late.story->state.number("a") == 1, "o que troca de página antes do repetir ainda entra nele uma vez, e só uma: " + Value(late.story->state.number("a")).write());

    const ScriptFiles files = [](const std::string&, std::string&) -> std::optional<std::string> { return "return {novo = function(n, l) return {card = n, level = l, hp = 9, energy = 4} end, cheio = function(h) mudar_grupo({heroes = {}, bag = {}, money = 3}) return {hp = 9, energy = 4} end}"; };
    std::string why;
    story.heroes = HeroRules("r.lua", calls(story, s.tales, {}), files, why);
    s.run("cura\nvariavel \"fim\" poe=1"), check(why.empty() && story.state.heroes.empty() && story.state.money == 3 && story.state.number("fim") == 1, "as regras que trocam o grupo no meio da cura não quebram nada: " + why);
}
static void keeps() {
    Stage s;
    GameState& st = s.story->state;
    st.turn("a", true), st.set("x", 2.5), st.set("y", -3), s.story->give("capa", 2);
    std::string why;
    const std::string text = st.write(why);
    Stage t;
    check(t.story->state.read(text).empty() && t.story->state.write(why) == text && t.story->state.on("a") && t.story->state.number("x") == 2.5 && t.story->state.kept.at("capa") == 2 && t.life("ana") == 20, "o estado inteiro vai em texto e volta: " + text);
    check(!t.story->state.read("{\"chaves\": 3}").empty() && t.story->state.on("a"), "texto estragado não muda nada");

    // O grupo como a batalha do RPG pequeno o recebe e o devolve, com campos que os eventos não conhecem.
    const auto group = read_data("{\"heroes\": [{\"card\": \"ana\", \"level\": 2, \"xp\": 30, \"hp\": 3, \"energy\": 1, \"gear\": {\"arma\": \"vara\", \"roupa\": \"\"}}], \"bag\": {\"caldo\": 3}, \"money\": 40}", why);
    check(group && st.set_group(*group).empty() && st.money == 40 && s.life("ana") == 3, "a batalha devolve o grupo: " + why);
    s.run("cura"), check(s.life("ana") == 20 && has(st.write(why), "\"arma\":\"vara\"") + has(st.write(why), "\"arma\": \"vara\"") > 0, "e o que é do jogo fica no herói: " + st.write(why));
    for (const char* bad : {"{\"heroes\": [], \"bag\": {\"caldo\": 0}, \"money\": 0}", "{\"heroes\": [], \"bag\": {}, \"money\": -1}", "{\"heroes\": [{\"card\": \"ana\"}], \"bag\": {}, \"money\": 0}", "{\"heroes\": [], \"bag\": {\"caldo\": 1.5}, \"money\": 0}", "{\"money\": 1}"}) { const auto d = read_data(bad, why); check(d && !st.set_group(*d).empty() && st.money == 40, std::string("grupo que não serve: ") + bad); }

    // As funções do script, e as regras de herói num arquivo de Lua.
    const auto functions = calls(*s.story, s.tales, [](const std::string& how) { return how == "fuga" ? "não há batalha" : ""; });
    s.tales.state.switches["a"] = "", s.tales.state.variables["x"] = "";
    const auto script = lua_script(functions);
    const auto lua = [&](const std::string& code) { const bool ok = script->load(code, "teste"); return ok ? "" : script->error()->what; };
    std::string got = lua("mudar_chave('a', false) assert(chave('a') == false) mudar_variavel('x', 7) assert(variavel('x') == 7) local g = grupo() assert(math.type(g.money) == 'integer' and g.heroes[1].gear.arma == 'vara' and g.bag.caldo == 3) g.money = 99 g.heroes[1].hp = 11 mudar_grupo(g) assert(quantos('caldo') == 3 and dar_item('caldo', -2) == -2 and quantos('capa') == 2) fim_da_batalha('vitoria', g) assert(not em_evento())");
    check(got.empty() && !st.on("a") && st.number("x") == 7 && st.money == 99 && s.life("ana") == 11, "o script lê e muda: " + got);
    for (const auto& [code, part] : std::map<std::string, std::string>{{"chave('b')", "a chave b não está"}, {"dar_item('ouro')", "não há o item ouro"}, {"fim_da_batalha('empate')", "é vitoria, derrota ou fuga"}, {"fim_da_batalha('fuga')", "não há batalha"}, {"comecar_evento('x')", "não há o evento x"}, {"mudar_grupo({heroes = {}, bag = {capa = 1}, money = 0})", "bag: não há o item capa"}}) check(has(got = lua(code), part), code + " é recusado: " + got);

    const ScriptFiles files = [](const std::string& f, std::string&) -> std::optional<std::string> { return f == "r.lua" ? "return {novo = function(n, l) return {card = n, level = l, hp = l * 10, energy = 4, gear = {}} end, cheio = function(h) return {hp = h.level * 10, energy = 4} end}" : "return 3"; };
    why.clear(), s.story->heroes = HeroRules("r.lua", functions, files, why);
    check(why.empty(), "as regras carregam: " + why);
    s.run("entra \"bia\" nivel=5\ncura vida=-5"), check(s.life("bia") == 45, "o herói novo vem das regras: " + std::to_string(s.life("bia")));
    s.run("cura"), check(s.life("bia") == 50 && s.life("ana") == 20, "e a cura também");
    HeroRules("x.lua", functions, files, why), check(has(why, "devolva uma tabela com novo e cheio"), "regras que não servem: " + why);
}

// Os valores que a peça dá ao evento dela.
static void owns() {
    Stage s;
    auto& w = s.world;
    w.mine = {{"item", "limao"}, {"quantos", 3}, {"quem", "@Bia"}, {"cena", "b.cena.toml"}, {"porta", "p2"}, {"caminho", Value::Texts{"cima 1"}}, {"onde", "n"}};
    w.replies = {true, 1, 4};
    w.gone = [&] { w.mine.clear(); };                       // ao mudar de cena, a peça fica para trás
    s.run("dar \"eu.item\" quantos=\"eu.quantos\"\nir \"eu.cena\" em=\"eu.porta\"\nse item=\"eu.item\" quantos=\"eu.quantos\"\n  mover \"eu\" \"eu.caminho\"\nfim\nfala \"{nome.eu.item}: {eu.quantos}, {item.eu.item}\" quem=\"eu.quem\"\nescolha\nopcao \"eu.quem\"\n  ligar \"eu.aberto\"\nfim\nnumero \"?\" em=\"eu.onde\"");
    check(s.story->count("limao") == 3 && w.log == std::vector<std::string>{"vai b.cena.toml \"p2\" ", "anda p cima 1"}, "o valor entra no campo, e fica com o evento depois de mudar de cena: " + told(w.log));
    check(w.asked.size() == 3 && w.asked[0].text == "limao: 3, 3" && w.asked[0].who == "Bia" && w.asked[1].options == std::vector<std::string>{"Bia"} && s.story->state.number("n") == 4, "no texto, no nome, na opção e na resposta: " + (w.asked.empty() ? "" : w.asked[0].text + " " + w.asked[0].who));
    check(s.story->state.on("#p.aberto"), "e a chave própria continua a ser outra coisa");
    {                                                       // dez moradores num arquivo: o nome e o rosto são de cada um
        Stage many({{"e", "[evento]\nformato = 1\nquem = \"eu.quem\"\nrosto = \"eu.rosto\"\n\n[pagina.a]\nfaz = '''\nfala \"oi, {eu.frase}\"\nfala \"eu... não sei\" quem=\"Outro\"\n'''\n"}});
        many.world.mine = {{"quem", "@Bia"}, {"rosto", "b.png"}, {"frase", "de {eu.quem}"}}, many.world.replies = {true, true};
        many.story->arrive("x", {{"p", "e"}}), many.story->start("p"), many.story->step(.1), many.story->step(.1);
        const auto& a = many.world.asked;
        check(a.size() == 2 && a[0].who == "Bia" && a[0].face == "b.png" && a[0].text == "oi, de Bia" && a[1].who == "Outro" && a[1].face == "b.png" && a[1].text == "eu... não sei" && many.world.log.empty(), "quem e rosto de [evento] vêm da peça, e um valor pode usar outro: " + (a.empty() ? "" : a[0].who + " " + a[0].face + " " + a[0].text) + told(many.world.log));
        Arguments wide;                                     // cada um repete o de baixo dez vezes: seriam cem milhões
        for (char c = 'a'; c < 'h'; c++) { std::string t; for (int k = 0; k < 10; k++) t += std::string("{eu.") + char(c + 1) + "}"; wide.insert_or_assign(std::string(1, c), Value(t)); }
        wide.insert_or_assign("h", Value("fim"));
        const std::string text = many.story->words("{eu.a}", wide);
        check(text.size() < 20000 && has(text, "fim") && has(text, "{eu."), "o texto que se multiplica para no limite: " + std::to_string(text.size()));
    }
    w.gone = {}, w.log.clear(), w.mine = {{"item", 3}, {"quantos", -2}};
    s.run("se item=\"eu.item\"\n  ligar \"k1\"\nsenao\n  ligar \"k1\"\nfim\ndar \"limao\" quantos=\"eu.quantos\"\nmusica \"eu.nada\"\nligar \"k2\"");
    check(w.log.size() == 3 && has(w.log[0], "linha 6, uma: se: item: valor.item: ") && has(w.log[1], "dar: quantos: valor.quantos: -2 passa do limite") && has(w.log[2], "musica: arquivo: a peça não diz valor.nada"), "o que falta ou não serve é dito: " + told(w.log));
    check(!s.story->state.on("k1") && s.story->state.on("k2") && s.story->count("limao") == 3, "e só aquele comando se pula, com o bloco dele");
}

// Todo lugar do arquivo em que se escreve um valor: ou "eu.NOME" vale ali, e a conferência e quem roda pedem o valor à peça, ou é recusado com a linha e o motivo. Os campos
// saem das listas do motor: um novo que se esqueça disto cai aqui.
static void everywhere(const fs::path& root) {
    fs::remove_all(root);
    struct Spot { std::string where, text; bool words, key, test, state = false; };
    std::vector<Spot> spots;                                // XXX é o valor
    // O que mais a linha precisa para valer, quando não é só o que a lista marca como preciso.
    const std::map<std::string, std::string> with{{"efeito.nome", "quanto=1"}, {"efeito.quanto", "nome=\"escurecer\""}, {"efeito.cor", "nome=\"tom\""}, {"efeito.forca", "nome=\"tremer\""}, {"efeito.onde", "nome=\"poeira\""}, {"efeito.folha", "nome=\"golpe\" onde=[1, 1]"}, {"efeito.segundos", "nome=\"chuva\" quanto=1"}, {"efeito.espera", "nome=\"chuva\" quanto=1"},
        {"variavel.nome", "poe=1"}, {"variavel", "ate=1"}, {"ao_menos", "variavel=\"n\""}, {"ate", "variavel=\"n\""}, {"igual", "variavel=\"n\""}, {"quantos", "item=\"caldo\""}};
    const auto sample = [](const EventField& f) -> std::string {
        if (!f.options.empty()) return Value(f.options[0]).write();
        if (f.name == "caminho") return "[\"cima 1\"]";
        return f.kind == Rule::Text ? "\"a\"" : f.points == EventField::Amount || f.name == "respostas" ? "1" : "\"a\"";
    };
    const auto place = [&](const EventCommand& c, const EventField& f, bool condition) {
        std::string line = c.name + " " + f.name + "=XXX";
        for (const EventField& other : c.rules) if (other.needed && other.name != f.name && c.name != "efeito") line += " " + other.name + "=" + sample(other);
        if (const auto more = with.find(condition ? f.name : c.name + "." + f.name); more != with.end()) line += " " + more->second;
        if (c.name == "variavel" && !f.needed) line = "variavel nome=\"n\" " + f.name + "=XXX";
        if (c.name == "opcao") line = "escolha\n" + line + "\nfim"; else if (c.opens) line += c.name == "batalha" ? "\nvitoria\nfim" : "\nfim";
        spots.push_back({c.name + "." + f.name, c.test ? "[teste]\nformato = 1\n\n[caso.um]\nfaz = '''\n" + line + "\n'''\n" : body(line), f.points == EventField::Words, f.points == EventField::Switch, c.test});
    };
    for (const EventCommand& c : event_commands()) { for (const EventField& f : c.rules) place(c, f, false); if (c.conditions) for (const EventField& f : event_conditions()) place(c, f, true); }
    for (const EventField& f : event_head()) spots.push_back({"[evento]." + f.name, "[evento]\nformato = 1\n" + f.name + " = XXX\n\n[pagina.uma]\nfaz = '''\nfala \"oi\"\n'''\n", f.points == EventField::Words, false, false});
    for (const auto* rules : {&event_page_head(), &event_conditions()}) for (const EventField& f : *rules) spots.push_back({"pagina." + f.name, body("parar", f.name + " = XXX\n"), false, f.points == EventField::Switch, false});
    for (const char* f : {"imagem.arquivo", "imagem.pedaco", "imagem.visivel", "quadros.arquivo", "quadros.toca", "texto.frase", "lugar.em", "nova.qualquer"}) spots.push_back({std::string("pagina.") + f, body("parar", std::string(f) + " = XXX\n"), false, false, false});

    for (const EventField& f : StateFile::rules()) spots.push_back({"[estado]." + f.name, "[estado]\nformato = 1\n" + f.name + " = XXX\n", false, false, false, true});

    std::string scene = "[cena]\nformato = 1\ntipo = \"2d\"\n";
    std::vector<std::pair<std::string, const Spot*>> taken;   // os que o leitor aceitou, pela peça
    int refused = 0;
    for (const Spot& s : spots) for (const char* value : {"\"eu.x\"", "[\"eu.x\"]", "\"eu.Xis\"", "\"{eu.x}\"", "\"{nome.eu.x}\""}) {
        std::string text = s.text;
        text.replace(text.find("XXX"), 3, value);
        const bool inside = value[1] == '{', whole = std::string(value) == "\"eu.x\"";
        Flaws f;
        if (!(s.state ? StateFile::read(text, f).has_value() : s.test ? EventTests::read(text, f).has_value() : EventFile::read(text, f).has_value())) {
            refused++;
            bool told = false;
            for (const Flaw& w : f) told = told || (w.line > 0 && has(w.what, "eu."));
            if (s.test && whole && !s.key) check(has(all(f), "agir"), s.where + ": a mensagem fala dos casos de teste:" + all(f));
            check(told && !(s.words && inside), s.where + " = " + value + " é recusado com a linha e o motivo:" + all(f));
            continue;
        }
        if (s.key && !inside) continue;                     // em chave, eu. é a chave própria da peça
        if (s.test) { check(s.words && inside, s.where + " = " + value + ": um caso de teste não tem peça, e isto passou calado"); continue; }
        check(!s.state && (whole || (s.words && inside)), s.where + " = " + value + " passou, e ninguém o troca");
        if (s.state) continue;
        const std::string id = "p" + std::to_string(taken.size());
        taken.push_back({id, &s}), write(root / ("eventos/" + id + ".evento.toml"), text), scene += "\n[" + id + "]\nevento.nome = \"" + id + "\"\n";
        if (!whole) continue;
        Stage run({{"e", text}});                           // quem roda também o pede, e não o mostra como está
        run.world.replies = {1, 1, 1}, run.story->arrive("x", {{"p", "e"}});
        check(run.story->start("p"), s.where + ": começa");
        for (int i = 0; i < 9 && run.story->busy(); i++) run.story->step(1);
        std::string shown;
        for (const StoryAsk& a : run.world.asked) shown += a.who + "|" + a.face + "|" + a.text + "|" + told(a.options) + "|";
        check(has(told(run.world.log), "a peça não diz valor.x") && !has(shown, "eu.x"), s.where + ": sem o valor, quem roda avisa: " + told(run.world.log) + shown);
    }
    write(root / "cenas/a.cena.toml", scene), write(root / "eventos/estado.toml", "[estado]\nformato = 1\n\n[variaveis]\nn = \"\"\n");
    Flaws flaws;
    const Tales t = Tales::load(root.string(), flaws);
    check(flaws.empty(), "a pasta se lê:" + all(flaws));
    const Flaws found = t.check();
    for (const auto& [id, s] : taken) check(std::any_of(found.begin(), found.end(), [&](const Flaw& f) { return f.piece == id && f.field == "valor.x" && f.line > 0 && has(f.what, "falta"); }), s->where + ": a conferência aponta a peça sem o valor: " + s->text);
    check(spots.size() > 100 && taken.size() > 60 && refused > 200, "foram muitos: " + std::to_string(spots.size()) + " campos, " + std::to_string(taken.size()) + " aceitos, " + std::to_string(refused) + " recusados");
}

static void speaks_of_piece(const fs::path& root) {         // quem começa um evento sem peça e quem confere a pasta fazem a mesma conta
    const std::pair<const char*, bool> lines[] = {{"ligar \"eu.a\"", true}, {"se chave=\"eu.a\"\nfim", true}, {"ligar [\"a\", \"eu.a\"]", true}, {"fala \"oi, {eu.nome}\"", true}, {"fala \"@a.eu\"", true}, {"fala \"@a.item\"", true}, {"fala \"@a.so_em_ingles\"", true},
        {"escolha\nopcao \"@a.eu\"\nfim", true}, {"dar \"eu.item\"", true}, {"mover \"eu\" [\"cima 1\"]", true}, {"chamar \"eu.qual\"", true}, {"chamar \"meio\"", true}, {"chamar \"roda\"", false},
        {"fala \"eu\"", false}, {"fala \"eu... não sei\"", false}, {"fala \"@a.ola\"", false}, {"fala \"@@a.eu\"", false}, {"ligar \"a\"", false}, {"mover \"quem_joga\" [\"cima 1\"]", false}};
    for (const auto& [line, own] : lines) for (const bool there : {false, true}) {
        fs::remove_all(root);
        write(root / "eventos/estado.toml", "[estado]\nformato = 1\n\n[chaves]\na = \"\"\n"), write(root / "eventos/e.evento.toml", body(line));
        write(root / "eventos/meio.evento.toml", body("chamar \"fundo\"")), write(root / "eventos/fundo.evento.toml", body("desligar \"eu.a\"")), write(root / "eventos/roda.evento.toml", body("chamar \"e\""));
        write(root / "idiomas/pt-BR.idioma.toml", "[idioma]\nformato = 1\nnome = \"P\"\na.ola = \"oi, eu\"\na.eu = \"oi, {eu.nome}\"\na.item = \"um {nome.eu.item}\"\na.so_em_ingles = \"oi\"\n"), write(root / "idiomas/en.idioma.toml", "[idioma]\nformato = 1\nnome = \"E\"\na.so_em_ingles = \"hi, {eu.nome}\"\n");
        write(root / "a.lua", "function comeco() comecar_evento('e') end\n"), write(root / "cenas/a.cena.toml", std::string("[cena]\nformato = 1\ntipo = \"2d\"\n") + (there ? "\n[p]\nevento.nome = \"e\"\n" : ""));
        Flaws flaws;
        const Tales t = Tales::load(root.string(), flaws);
        check(flaws.empty() && t.needs_piece("e") == own, std::string(line) + (own ? ": fala da peça" : ": não fala da peça") + all(flaws));
        const Flaws found = t.check();
        check(std::any_of(found.begin(), found.end(), [](const Flaw& f) { return f.file == "a.lua" && f.line == 1 && has(f.what, "o evento e usa eu") && has(f.what, "aqui não há uma"); }) == (own && !there), std::string(line) + ": a conferência da pasta diz o mesmo do script" + (there ? ", e aceita quando uma peça o tem:" : ":") + all(found));
    }
    for (const auto& [lua, gives] : std::map<std::string, bool>{{"mudar(criar('P'), 'evento.nome', 'e')", true}, {"mudar(\"p\", \"evento.nome\", \"e\")", true}, {"mudar('p', 'evento.nome', 'outro')", false}, {"-- mudar('p', 'evento.nome', 'e')", false}}) {
        fs::remove_all(root);                               // o script que dá o evento a uma peça pode começá-lo
        write(root / "eventos/estado.toml", "[estado]\nformato = 1\n"), write(root / "eventos/e.evento.toml", body("ligar \"eu.a\"")), write(root / "a.lua", lua + "\ncomecar_evento('e')\n");
        Flaws flaws;
        const Flaws found = Tales::load(root.string(), flaws).check();
        check(flaws.empty() && has(all(found), "aqui não há uma") != gives, lua + ":" + all(flaws) + all(found));
    }
    for (const auto& [line, wrong] : std::map<std::string, std::string>{{"fala \"{eu.encontro}\"", ""}, {"batalha \"eu.encontro\"\nfim", ""}, {"ligar \"eu.encontro\"", "eu.encontro"}, {"fala \"{eu.encontro} {eu.nome}\"", "eu.nome"}, {"mover \"eu\" [\"cima 1\"]", "eu"}}) {
        fs::remove_all(root);                               // no encontro, o jogo dá o valor de mesmo nome, e mais nada
        write(root / "eventos/estado.toml", "[estado]\nformato = 1\nencontro = \"e\"\n"), write(root / "eventos/e.evento.toml", body(line));
        Flaws flaws;
        const Tales t = Tales::load(root.string(), flaws);
        const Flaws found = t.check();
        check(flaws.empty() && t.needs_piece("e") && std::any_of(found.begin(), found.end(), [&](const Flaw& f) { return f.file == "eventos/estado.toml" && has(f.what, "o evento e usa " + wrong + ", que é de uma peça"); }) == !wrong.empty() && (!wrong.empty() || !has(all(found), "que é de uma peça")), line + " no encontro:" + all(flaws) + all(found));
    }
}

// ---- a pasta ----
static std::string many_values() {                          // v0 usa todos os outros, v1 todos menos v0, e assim por diante: os caminhos dobram a cada um
    std::string o = "valor.fala = \"{eu.v0}\"\nvalor.item = \"caldo\"\nvalor.porta = \"porta\"\nvalor.quantos = 1\nvalor.tempo = 1\n";
    for (int i = 0; i < 24; i++) { o += "valor.v" + std::to_string(i) + " = \"oi"; for (int k = i + 1; k < 24; k++) o += " {eu.v" + std::to_string(k) + "}"; o += "\"\n"; }
    return o;
}
static void own_folder(const fs::path& root) {
    fs::remove_all(root);
    const auto put = [&](const char* name, const std::string& text) { write(root / name, text); };
    const std::string scene = "[cena]\nformato = 1\ntipo = \"2d\"\n";
    put("idiomas/pt-BR.idioma.toml", "[idioma]\nformato = 1\nnome = \"P\"\na.ola = \"{eu.nota} {nome.eu.item}\"\na.outro = \"{eu.fundo}\"\na.roda = \"de novo {eu.fala}\"\n");
    put("fichas/item.tipo.toml", "[tipo]\nformato = 1\nnome = \"I\"\n\n[campos.nome]\nnome = \"N\"\ntipo = \"texto\"\nate = 9\npadrao = \"\"\n"), put("fichas/item.fichas.toml", "[fichas]\nformato = 1\n\n[caldo]\n");
    put("eventos/estado.toml", "[estado]\nformato = 1\nem_toda_cena = [\"dentro\"]\n");
    put("eventos/bau.evento.toml", body("dar \"eu.item\" quantos=\"eu.quantos\"\nfala \"eu.fala\"\nir \"eu.cena\" em=\"eu.porta\"\nchamar \"dentro\"\nchamar \"eu.depois\"")), put("eventos/dentro.evento.toml", body("fala \"@a.ola\"")), put("eventos/fim.evento.toml", body("esperar \"eu.tempo\""));
    const auto piece = [](const char* name, const char* more) { return "\n[" + std::string(name) + "]\nevento.nome = \"bau\"\nvalor.cena = \"cenas/b.cena.toml\"\nvalor.depois = \"fim\"\nvalor.nota = 1\n" + more; };
    put("cenas/b.cena.toml", scene + "\n[porta]\n");
    put("cenas/a.cena.toml", scene + piece("certo", "valor.fala = \"oi\"\nvalor.item = \"caldo\"\nvalor.porta = \"porta\"\nvalor.quantos = 2\nvalor.tempo = 1\n") + piece("roda", "valor.fala = \"@a.roda\"\nvalor.item = \"caldo\"\nvalor.porta = \"porta\"\nvalor.quantos = 1\nvalor.tempo = 1\n") + piece("errado", "valor.fala = \"@a.outro\"\nvalor.item = \"cado\"\nvalor.porta = \"certo\"\nvalor.quantos = 0\n") + piece("muitos", many_values().c_str()));
    put("testes/t.eventos.toml", "[teste]\nformato = 1\n\n[caso.um]\nfaz = '''\nagir \"bau\" peca=\"certo\"\nespera fala=\"@a.ola\" item=\"caldo\" quantos=2 cena=\"cenas/b.cena.toml\" sem_chave=\"eu.a\"\nligar \"eu.a\"\nespera chave=\"eu.a\"\n'''\n\n[caso.dois]\nfaz = '''\nligar \"eu.a\"\n'''\n\n[caso.tres]\nfaz = '''\nse item=\"caldo\"\n  ligar \"eu.a\"\nfim\n'''\n\n[caso.quatro]\nfaz = '''\nespera sem_chave=\"eu.a\"\n'''\n");
    Flaws flaws;
    const Tales t = Tales::load(root.string(), flaws);
    check(flaws.empty(), "a pasta se lê:" + all(flaws));
    const Flaws found = t.check();
    const char* wanted[] = {"muitos, valor.v13: há valores demais um dentro do outro: cabem 200", "linha 21, roda, valor.fala: o texto dela dá a volta", "linha 28, errado, valor.fundo: falta, e quem o usa é idiomas/pt-BR.idioma.toml, a.outro", "linha 28, errado, valor.tempo: falta, e quem o usa é eventos/fim.evento.toml: linha 6, uma", "errado, valor.item: não há o item cado; há caldo", "errado, valor.item: não há item nem herói chamado cado", "errado, valor.porta: não há a peça certo em cenas/b.cena.toml", "errado, valor.quantos: 0 passa do limite",
                            "eventos/estado.toml: linha 3, em_toda_cena: o evento dentro usa eu.nota"};
    for (const char* w : wanted) check(has(all(found), w), std::string("a conferência dos valores diz \"") + w + "\":" + all(found));
    check(found.size() == std::size(wanted) && !has(all(found), "certo, valor"), "e só isso:" + all(found));
    std::vector<std::string> said;
    std::string why;
    const EventReport r = run_event_tests(t, "t", read_safely((root / "testes/t.eventos.toml").string(), why).value_or(""), "", [&](const std::string& line) { said.push_back(line); });
    check(r.ran == 4 && r.fell == 3 && said[0] == "  ok    um", "o teste em texto usa os valores e as chaves da peça que agiu: " + told(said));
    check(has(told(said), "ligar: a chave eu. é de uma peça, e nenhuma agiu ainda") && has(told(said), "se: a chave eu. é de uma peça") && has(told(said), "espera: a chave eu. é de uma peça"), "e antes de uma agir, eu. não é de ninguém: " + told(said));
}
static void folder(const fs::path& root) {
    fs::remove_all(root);
    const auto put = [&](const char* name, const std::string& text) { write(root / name, text); };
    put("projeto.toml", "[projeto]\nformato = 1\nnome = \"P\"\ncena = \"cenas/a.cena.toml\"\npontos_por_metro = 16\n");
    put("idiomas/pt-BR.idioma.toml", "[idioma]\nformato = 1\nnome = \"P\"\na.ola = \"Oi {v.sumiu} {coisa} {1}\"\n");
    put("fichas/item.tipo.toml", "[tipo]\nformato = 1\nnome = \"I\"\n\n[campos.nome]\nnome = \"N\"\ntipo = \"texto\"\nate = 9\npadrao = \"\"\n"), put("fichas/item.fichas.toml", "[fichas]\nformato = 1\n\n[caldo]\n");
    put("cenas/a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[p]\nevento.nome = \"bau\"\n\n[q]\nevento.nome = \"bao\"\n\n[r]\n  evento.nome = \"bie\"\n\n[u]\ncena.arquivo = \"modelos/m.cena.toml\"\n"), put("modelos/m.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[dentro]\nevento.nome = \"bum\"\n"), put("cenas/b.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[so-aqui]\n");
    put("eventos/estado.toml", "[estado]\nformato = 1\n\n[chaves]\nk = \"Uma chave\"\n\n[variaveis]\nn = \"Um número\"\n");
    put("eventos/bau.evento.toml", body("ligar \"kk\"\ndar \"cado\"\nfala \"@a.ola\"\nfala \"@a.nada\"\nchamar \"x\"\nmover \"so-aqui\" [\"cima 1\"]\nir \"cenas/b.cena.toml\" em=\"so-aqui\"\nir \"cenas/c.cena.toml\"\nir \"cenas/a.cena.toml\" em=\"so-aqui\"\nsom \"a.wav\"\ntela \"t\"\nentra \"ana\"\nbatalha \"r\"\nvitoria\nfim\nloja [\"caldo\"]\nmover \"eu\" [\"cima 1\"]\nvariavel \"m\" poe=\"n\"\nir mapa=\"mapas/b.mapa.toml\" em=\"so-aqui\"\nir mapa=\"mapas/b.mapa.toml\" em=\"ninguem\"\nir mapa=\"mapas/c.mapa.toml\""));
    put("mapas/b.mapa.toml", "");
    put("eventos/preso.evento.toml", body("fala \"oi\"", "gatilho = \"sozinho\"\n")), put("eventos/vila/x.evento.toml", body("parar"));
    put("eventos/ruim.evento.toml", body("voar"));
    put("scripts/s.lua", "-- chave(\"comentada\")\nif chave(\"k\") then mudar_variavel(\"outra\", 1) end\nminha_chave(\"z\")\n");
    Flaws flaws;
    const Tales t = Tales::load(root.string(), flaws);
    check(flaws.size() == 1 && has(all(flaws), "eventos/ruim.evento.toml: linha 6, uma: não há o comando voar") && t.events.contains("vila/x"), "a pasta se lê, com a de dentro, e o arquivo com defeito é dito:" + all(flaws));
    const Flaws found = t.check();
    const std::string got = all(found) + "\n";
    const char* wanted[] = {"cenas/a.cena.toml: linha 9, q, evento.nome: não há o evento bao; há bau, preso, vila/x\n", "cenas/a.cena.toml: linha 12, r, evento.nome: não há o evento bie;", "cenas/a.cena.toml: u/dentro, evento.nome: não há o evento bum;", "eventos/bau.evento.toml: linha 6, uma, ligar: a chave kk não está em eventos/estado.toml\n", "linha 7, uma, dar: não há o item cado; há caldo\n", "linha 9, uma, fala: não há o texto a.nada\n", "linha 10, uma, chamar: não há o evento x;", "linha 11, uma, mover: não há a peça so-aqui em cenas/a.cena.toml\n",
                            "linha 13, uma, ir: não há a cena cenas/c.cena.toml;", "linha 14, uma, ir: não há a peça so-aqui em cenas/a.cena.toml\n", "linha 15, uma, som: não há o arquivo a.wav\n", "linha 16, uma, tela: não há a tela t\n", "linha 17, uma, entra: não há o herói ana\n", "linha 18, uma, batalha: não há a ficha r do tipo grupo\n", "não há quem faça a batalha", "linha 21, uma, loja: caldo não tem preco na ficha\n",
                            "linha 23, uma, variavel: a variável m não está", "linha 25, uma, ir: não há a peça ninguem em cenas/b.cena.toml\n", "linha 26, uma, ir: não há o mapa mapas/c.mapa.toml; há mapas/b.mapa.toml\n", "eventos/preso.evento.toml: linha 4, uma, gatilho: nada aqui muda o jogo", "idiomas/pt-BR.idioma.toml: a.ola, fala: a variável sumiu não está", "idiomas/pt-BR.idioma.toml: a.ola, fala: no texto, não há {coisa}", "scripts/s.lua: linha 2, mudar_variavel: a variável outra não está"};
    for (const char* w : wanted) check(has(got, w), std::string("a conferência diz \"") + w + "\":" + got);
    check(found.size() == std::size(wanted), "e só isso: " + std::to_string(found.size()) + " de " + std::to_string(std::size(wanted)) + got);
    {                                                       // o encontro: o que a região do mapa diz é o valor do evento dele
        const auto was = load_file((root / "eventos/estado.toml").string());
        const std::string kept(was.begin(), was.end()), map = "[mapa]\nformato = 1\nfolha.arquivo = \"f.png\"\nfolha.azulejo = [16, 16]\nfolha.colunas = 8\n\n[camada.chao]\nordem = 0\n\n[regiao.3]\nnome = \"Mata\"\nencontros = [\"ratos\", \"sumidos\"]\n";
        put("eventos/estado.toml", "[estado]\nformato = 1\nbatalha = \"scripts/s.lua\"\nencontro = \"acha\"\n\n[chaves]\nk = \"\"\n\n[variaveis]\nn = \"\"\n"), put("mapas/b.mapa.toml", map), put("eventos/acha.evento.toml", body("batalha \"eu.encontro\"\nfim"));
        put("fichas/grupo.tipo.toml", "[tipo]\nformato = 1\nnome = \"G\"\n\n[campos.nome]\nnome = \"N\"\ntipo = \"texto\"\nate = 9\npadrao = \"\"\n"), put("fichas/grupo.fichas.toml", "[fichas]\nformato = 1\n\n[ratos]\n");
        Flaws first;
        std::string said = all(Tales::load(root.string(), first).check());
        check(has(said, "mapas/b.mapa.toml: regiao 3, encontros: não há a ficha sumidos do tipo grupo; há ratos") && !has(said, "acha usa eu."), "o nome da região que não há é dito, no mapa dele:" + said);
        put("eventos/acha.evento.toml", body("batalha \"eu.encontro\"\nfim\ndar \"eu.premio\""));
        said = all(Tales::load(root.string(), first).check()), check(has(said, "o evento acha usa eu.premio, que é de uma peça"), "e o valor que o encontro não dá também:" + said);
        write(root / "eventos/estado.toml", kept), fs::remove(root / "eventos/acha.evento.toml"), fs::remove(root / "fichas/grupo.tipo.toml"), fs::remove(root / "fichas/grupo.fichas.toml"), put("mapas/b.mapa.toml", "");
    }
    {                                                       // ir para dentro de uma parede
        const auto was = load_file((root / "cenas/b.cena.toml").string());
        put("mapas/b.mapa.toml", "[mapa]\nformato = 1\nfolha.arquivo = \"f.png\"\nfolha.azulejo = [16, 16]\nfolha.colunas = 8\n\n[azulejo.0]\nfecha = [\"cima\", \"direita\", \"baixo\", \"esquerda\"]\n\n[azulejo.1]\nfecha = [\"cima\"]\n\n[camada.chao]\nordem = 0\ny1.x0 = [-1, -1, 0, 1]\n");
        put("cenas/b.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[chao]\nmapa.arquivo = \"mapas/b.mapa.toml\"\n\n[so-aqui]\nevento.nome = \"entra\"\n");
        put("eventos/entra.evento.toml", body("ir mapa=\"mapas/b.mapa.toml\" lugar=[2, 1]\nir mapa=\"mapas/b.mapa.toml\" lugar=[3, 1]\nir \"cenas/b.cena.toml\" lugar=[2, 1]\nir lugar=[2, 1]\nir lugar=[2, 2]\nir \"cenas/a.cena.toml\" lugar=[2, 1]"));
        Flaws first;
        const std::string said = all(Tales::load(root.string(), first).check());
        for (const int line : {6, 8}) check(has(said, "entra.evento.toml: linha " + std::to_string(line) + ", uma, ir: lugar: [2, 1] é fechado dos quatro lados em mapas/b.mapa.toml"), "a parede é dita, na linha " + std::to_string(line) + ":" + said);
        size_t many = 0;
        for (size_t i = said.find("fechado dos quatro"); i != said.npos; i = said.find("fechado dos quatro", i + 1)) many++;
        check(many == 2, "e só ela: a linha que só diz o lugar fica de fora, porque um ir de antes pode ter trocado o mapa:" + said);
        write(root / "cenas/b.cena.toml", std::string(was.begin(), was.end())), fs::remove(root / "eventos/entra.evento.toml"), put("mapas/b.mapa.toml", "");
    }
    // Cano e arquivo enorme no lugar de um texto: diz, e não para à espera.
    for (const char* name : {"eventos/estado.toml", "eventos/bau.evento.toml", "scripts/s.lua", "cenas/b.cena.toml", "testes/t.eventos.toml", "idiomas/pt-BR.idioma.toml"}) {
        const fs::path at = root / name, kept = root / "guardado";
        const bool was = fs::exists(at), other = !fs::path(name).string().starts_with("testes/") && !fs::path(name).string().starts_with("idiomas/");  // destes dois, quem diz é `testar` e `idiomas`
        fs::create_directories(at.parent_path());
        if (was) fs::rename(at, kept);
        check(mkfifo(at.c_str(), 0600) == 0, "o cano se cria"), alarm(20);  // quem o abre não volta: o teste acaba aqui, e não prende a bateria
        Flaws first;
        const Tales odd = Tales::load(root.string(), first);
        for (Flaw& w : odd.check()) first.push_back(std::move(w));
        check(!other || has(all(first), std::string(name) + ": não é um arquivo comum"), std::string("o cano em ") + name + " é dito:" + all(first));
        fs::remove(at);
        write(at, ""), fs::resize_file(at, uintmax_t(5) << 30);
        const Tales huge = Tales::load(root.string(), first);
        for (Flaw& w : huge.check()) first.push_back(std::move(w));
        check(!other || has(all(first), std::string(name) + ": o arquivo é grande demais"), std::string("o enorme em ") + name + " é dito:" + all(first));
        fs::remove(at), alarm(0);
        if (was) fs::rename(kept, at);
    }
    size_t uses = 0;
    for (const EventUse& u : t.uses()) uses += u.kind == "variavel" && u.name == "n";
    check(uses == 1, "a quantidade que é uma variável conta como uso");

    std::string told;
    const auto tell = [&](const std::string& line) { told += line + "\n"; };
    Stage s({{"bau", body("escolha\nopcao \"Sim\"\ndinheiro 5\nfala \"foi\"\nopcao \"Não\"\nfim\nsom \"x.wav\"")}, {"preso", body("repetir\nesperar 1\nfim")}, {"luta", body("batalha \"r\"\nvitoria\nligar \"v\"\nderrota\nligar \"d\"\nfim\nnumero \"?\" em=\"n\" de=2 ate=4")}, {"venda", body("loja [\"caldo\"]\nfala \"fim\"")}});
    const std::string tests = "[teste]\nformato = 1\n\n[caso.passa]\nfaz = '''\nresponde [1]\nagir \"bau\"\nespera dinheiro=55 fala=\"foi\" tocou=\"x.wav\"\n'''\n\n[caso.estado]\nfaz = '''\nse item=\"caldo\"\n  dinheiro 1\nfim\nresponde [\"Não\"]\nagir \"bau\"\nespera dinheiro=51 ate_dinheiro=51\n'''\n\n"
                              "[caso.errado]\nfaz = '''\nresponde [2]\nagir \"bau\"\nespera dinheiro=55\n'''\n\n[caso.calada]\nfaz = '''\nresponde [2]\nagir \"bau\"\nespera fala=\"foi\"\n'''\n\n[caso.falta]\nfaz = '''\nagir \"bau\"\n'''\n\n[caso.sobra]\nfaz = '''\nresponde [1, 2]\nagir \"bau\"\n'''\n\n[caso.preso]\nfaz = '''\nagir \"preso\"\n'''\n\n"
                              "[caso.luta]\nfaz = '''\nresponde [\"derrota\"]\nresponde 3\nagir \"luta\"\nespera chave=\"d\" sem_chave=\"v\" variavel=\"n\" igual=3\n'''\n\n[caso.loja]\nfaz = '''\nresponde [\"caldo\", \"sair\"]\nagir \"venda\"\nespera item=\"caldo\" quantos=2 ate_dinheiro=38 fala=\"fim\"\n'''\n";
    const EventReport r = run_event_tests(s.tales, "testes/t.eventos.toml", tests, "", tell);
    check(r.ran == 9 && r.fell == 5, "dos casos, cinco caem: " + std::to_string(r.fell) + " de " + std::to_string(r.ran) + "\n" + told);
    for (const char* part : {"  ok    passa\n", "  ok    estado\n", "  ok    luta\n", "  ok    loja\n", "  CAIU  errado\n        linha 25: espera: dinheiro: o grupo tem 50, e era para ter ao menos 55\n", "espera: fala: não veio \"foi\"; veio nada\n", "falta a resposta para a escolha", "sobrou a resposta 2\n", "não acaba\n"}) check(has(told, part), std::string("o teste diz \"") + part + "\":\n" + told);
    told.clear();
    check(run_event_tests(s.tales, "t", "[teste]\nformato = 1\n[caso.a]\nfaz = '''\nvoar\n'''\n", "", tell).fell == 1 && has(told, "linha 5, a: não há o comando voar"), "o arquivo de teste com defeito cai: " + told);
}

// ---- a medida ----
static int times() {
    std::map<std::string, std::string> events;
    std::vector<Story::Place> places;
    std::string state;
    for (int i = 0; i < 100; i++) events["p" + std::to_string(i)] = body("se chave=\"k" + std::to_string(i * 60) + "\" variavel=\"v" + std::to_string(i * 50) + "\" ao_menos=3\nvariavel \"v" + std::to_string(i) + "\" soma=1\nsenao\nvariavel \"v" + std::to_string(i) + "\" soma=-1\nfim", "gatilho = \"paralelo\"\n"), places.push_back({"q" + std::to_string(i), "p" + std::to_string(i)});
    std::string big = "[evento]\nformato = 1\n";
    for (int i = 0; i < 25; i++) big += "\n[pagina.n" + std::to_string(i) + "]\nchave = [\"k" + std::to_string(i * 7) + "\", \"k" + std::to_string(i * 9 + 1) + "\"]\nvariavel = \"v" + std::to_string(i * 100) + "\"\nao_menos = " + (i == 3 ? "0" : "1e6") + "\nfaz = '''\nparar\n'''\n";
    events["grande"] = big, places.push_back({"g", "grande"});
    Stage s(events);
    for (int i = 0; i < 6000; i++) s.story->state.turn("k" + std::to_string(i), true), s.story->state.set("v" + std::to_string(i), i % 9 + 1);
    s.story->arrive("x", places);
    std::vector<double> each;
    for (int i = 0; i < 2000; i++) { const auto a = std::chrono::steady_clock::now(); s.story->step(1. / 60); each.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count()); }
    std::sort(each.begin(), each.end());
    std::string why;
    const auto a = std::chrono::steady_clock::now();
    const std::string text = s.story->state.write(why);
    const double saved = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
    printf("cem em paralelo, seis mil chaves, seis mil variáveis e 25 páginas: metade dos passos em até %.3f ms, 99 em cada 100 em até %.3f ms, o pior %.3f ms\nguardar o estado: %.1f ms, %zu KB\n", each[1000], each[1980], each.back(), saved, text.size() / 1024);
    check(why.empty() && s.story->page("g") && s.story->page("g")->name == "n3", "a página certa entre as 25, e o estado cabe na partida: " + why);
    check(each[1000] < 4, "os eventos tomam menos de um quarto do passo");
    return errors;
}
int main(int argc, char** argv) {
    const std::string what = argc > 1 ? argv[1] : "";
    if (what.empty()) return fprintf(stderr, "uso: atelie_events_test PASTA | --tempo\n"), 2;
    if (what == "--tempo") return times() ? 1 : 0;
    writes(), edits(), any_text(), commands(), pages(), loops(), crosses(), ends(), keeps(), owns(), folder(what), own_folder(what + std::string("-valores")), everywhere(what + std::string("-campos")), speaks_of_piece(what + std::string("-peca"));
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
