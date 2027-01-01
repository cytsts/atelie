// SPDX-License-Identifier: MIT
// O contrato de ferramenta: lê o exemplo, preenche com o padrão, e recusa medida sem limite, sem padrão ou fora do limite, dizendo qual e em que linha.
#include <cmath>
#include <cstdio>

#include "atelie/image.h"
#include "atelie/tool.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }

// A linha em que `part` aparece pela primeira vez, contando de 1; zero se não aparece.
static int line_of(const std::string& text, std::string_view part) {
    const size_t at = text.find(part);
    return at == text.npos ? 0 : 1 + int(std::count(text.begin(), text.begin() + long(at), '\n'));
}
static std::string swapped(std::string text, std::string_view from, std::string_view to) {
    const size_t at = text.find(from);
    check(at != text.npos, "o exemplo mudou, e o teste não acha mais: " + std::string(from));
    return at == text.npos ? text : text.replace(at, from.size(), to);
}
// O exemplo sem o campo de uma medida.
static std::string without(const std::string& text, const std::string& measure, const std::string& field) {
    const size_t table = text.find("[medidas." + measure + "]"), from = text.find("\n" + field + " = ", table), next = text.find("\n[", table);
    check(table != text.npos && from < next, "o exemplo mudou, e o teste não acha mais " + field + " em " + measure);
    return from < next ? std::string(text).erase(from, text.find('\n', from + 1) - from) : text;
}
// Recusado com um defeito nessa tabela e nesse campo, que diz `says`; se `line` não é zero, nessa linha.
static bool refused(const std::string& text, std::string_view piece, std::string_view field, std::string_view says, int line = 0) {
    Flaws flaws;
    if (Tool::read(text, flaws) || flaws.empty()) return false;
    for (const Flaw& f : flaws) if (f.line <= 0) return false;  // todo defeito de um arquivo diz a linha
    return std::any_of(flaws.begin(), flaws.end(), [&](const Flaw& f) { return f.piece == piece && f.field == field && f.what.find(says) != f.what.npos && (!line || f.line == line); });
}

static std::optional<Tool> sample(const std::string& folder) {
    Flaws f;
    const auto tool = Tool::load(folder + "/parede.ferramenta.toml", f);
    check(tool && f.empty(), "o exemplo é aceito");
    for (const Flaw& one : f) printf("  %s\n", one.say().c_str());
    if (!tool) return tool;
    check(tool->name == "Parede com porta" && tool->script == "parede.py" && tool->about.starts_with("Levanta uma parede"), "a ferramenta diz o nome, o que faz e o script");
    std::string order;
    for (const Measure& m : tool->measures) order += m.id + " ";
    check(order == "largura altura fiadas porta inclinacao material semente desgaste ", "as medidas vêm na ordem do arquivo, que é a dos controles");
    const Measure& wide = tool->measures[0], & stuff = tool->measures[5];
    check(wide.kind == Measure::Meters && wide.kind_name() == "metros" && wide.least == 1 && wide.most == 12 && wide.step == .25 && wide.otherwise == Value(4) && wide.name == "Largura", "a medida traz tipo, limites, padrão e passo");
    check(stuff.kind == Measure::Choice && stuff.options == Value::Texts{"pedra", "tijolo", "taipa"} && stuff.otherwise == Value("pedra"), "o limite da escolha é a lista");
    check(tool->find("porta")->kind == Measure::Yes && tool->find("fiadas")->kind == Measure::Whole && tool->find("inclinacao")->kind == Measure::Degrees && tool->find("inclinacao")->least == -15, "cada tipo é lido");
    const Measure* worn = tool->find("desgaste");
    check(worn && worn->kind == Measure::Number && worn->kind_name() == "numero" && worn->least == 0 && worn->most == 1 && worn->otherwise == Value(.2) && worn->step == .05, "o número sem unidade também");
    check(tool->find("semente")->name == "semente" && tool->find("semente")->step == 0 && tool->find("fiadas")->about.starts_with("quantas fileiras") && !tool->find("espessura"), "sem nome, vale o da tabela; sem passo, zero");
    check(!Tool::load(folder + "/patio.cena.toml", f) && f.size() == 1 && f[0].what.find(".ferramenta.toml") != std::string::npos, "arquivo com outro nome não é contrato");
    check(!Tool::load(folder + "/nao-ha.ferramenta.toml", f) && f.size() == 1, "nem o que não existe");
    for (const std::string& bare : {folder + "/.ferramenta.toml", std::string(".ferramenta.toml")})  // a recusa é pelo nome: tanto faz o arquivo existir
        check(!Tool::load(bare, f) && f.size() == 1 && f[0].what.find("NOME.ferramenta.toml") != std::string::npos, "nem o que se chama só .ferramenta.toml, sem nome antes");
    return tool;
}

static void fill(const Tool& tool) {
    Flaws f;
    const auto plain = tool.fill({}, f);
    check(plain && f.empty() && plain->size() == 8 && plain->at("largura") == Value(4) && plain->at("altura") == Value(2.8) && plain->at("porta") == Value(true) && plain->at("material") == Value("pedra"), "sem nada dito, cada medida fica com o padrão");
    const auto some = tool.fill({{"largura", 12}, {"fiadas", 4}, {"porta", false}, {"material", "taipa"}, {"inclinacao", -15}, {"desgaste", .35}}, f);
    check(some && some->at("largura") == Value(12) && some->at("fiadas") == Value(4) && some->at("porta") == Value(false) && some->at("material") == Value("taipa") && some->at("inclinacao") == Value(-15) && some->at("desgaste") == Value(.35) && some->at("altura") == Value(2.8),
          "o que foi dito vale, até em cima do limite, e o resto fica com o padrão");
    struct Bad { const char* id; Value value; const char* says; };
    for (const Bad& b : {Bad{"largura", 12.01, "12.01 passa do limite, que vai de 1 a 12"}, Bad{"largura", .99, "passa do limite"}, Bad{"fiadas", 4.5, "4.5 não é inteiro"}, Bad{"fiadas", 41, "passa do limite, que vai de 4 a 40"},
                         Bad{"porta", 1, "true ou false"}, Bad{"largura", "4", "é um número"}, Bad{"largura", true, "é um número"}, Bad{"largura", double(NAN), "é um número"}, Bad{"material", "gelo", "\"gelo\" não está nas opções"},
                         Bad{"material", 2, "é uma das opções"}, Bad{"inclinacao", Value::Numbers{1, 2}, "é um número"}, Bad{"espessura", 1, "não tem esta medida"}, Bad{"desgaste", 1.5, "1.5 passa do limite, que vai de 0 a 1"}}) {
        const auto got = tool.fill({{"altura", 3}, {b.id, b.value}}, f);
        check(!got && f.size() == 1 && f[0].piece == b.id && f[0].what.find(b.says) != std::string::npos, std::string(b.id) + " = " + b.value.write() + " é recusado, e a resposta diz por quê");
    }
    check(!tool.fill({{"largura", 0}, {"altura", 99}, {"nada", 1}}, f) && f.size() == 3, "cada valor que não serve é dito, e nenhum é devolvido");
}

static void limits(const std::string& text, const Tool& tool) {
    for (const Measure& m : tool.measures) {                // o "pronto quando": toda medida, sem limite ou sem padrão, é recusada
        const std::string table = "medidas." + m.id;
        const int line = line_of(text, "[" + table + "]");
        const bool amount = m.kind != Measure::Yes && m.kind != Measure::Choice;
        if (amount) check(refused(without(text, m.id, "de"), table, "de", "falta o limite de baixo: medida sem limite é recusada", line), m.id + " sem limite de baixo é recusada, com o nome dela e do campo");
        if (amount) check(refused(without(text, m.id, "ate"), table, "ate", "falta o limite de cima: medida sem limite é recusada", line), m.id + " sem limite de cima é recusada");
        if (m.kind == Measure::Choice) check(refused(without(text, m.id, "opcoes"), table, "opcoes", "medida sem limite é recusada", line), m.id + " sem as opções é recusada");
        check(refused(without(text, m.id, "padrao"), table, "padrao", "medida sem padrão é recusada", line), m.id + " sem padrão é recusada");
    }
    Flaws f;
    check(!Tool::read(without(without(text, "largura", "de"), "altura", "padrao"), f) && f.size() == 2 && f[0].piece == "medidas.largura" && f[1].piece == "medidas.altura" && f[0].say().starts_with("linha 9, medidas.largura, de: falta"),
          "os defeitos vêm todos juntos, na ordem das linhas");
    f.clear();                                              // o passo é conferido antes do padrão, que vem uma linha acima dele
    check(!Tool::read(swapped(swapped(text, "padrao = 4\n", "padrao = 12.5\n"), "passo = 0.25\n", "passo = 0\n"), f) && f.size() == 2 && f[0].field == "padrao" && f[1].field == "passo" && f[0].line < f[1].line,
          "e a ordem é a das linhas, não a em que foram achados");
}

static const std::string LongName(40, 'a');                 // o nome mais comprido que uma medida pode ter

static void content(const std::string& text) {
    const std::string longer = "[medidas." + LongName + "a]";
    struct Case { const char* from; const char* to; const char* piece; const char* field; const char* says; const char* at; };  // `at`: o trecho em cuja linha o defeito é apontado; sem ele, a 17
    for (const Case& c : {
             Case{"padrao = 4\n", "padrao = 12.5\n", "medidas.largura", "padrao", "12.5 passa do limite, que vai de 1 a 12", "padrao = 12.5"},
             Case{"ate = 12\n", "ate = 1\n", "medidas.largura", "ate", "é maior que de", "ate = 1\n"},
             Case{"ate = 12\n", "ate = 1e9\n", "medidas.largura", "ate", "é um número de -1000000 a 1000000", "ate = 1e9"},
             Case{"de = 1\n", "de = -1e300\n", "medidas.largura", "de", "é um número de -1000000 a 1000000", "de = -1e300"},
             Case{"de = 1\n", "de = -1000000.5\n", "medidas.largura", "de", "é um número de -1000000 a 1000000", "de = -1000000.5"},
             Case{"de = 1\n", "de = \"1\"\n", "medidas.largura", "de", "é um número", "de = \"1\""},
             Case{"passo = 0.25\n", "passo = 0\n", "medidas.largura", "passo", "é maior que zero", "passo = 0\n"},
             Case{"passo = 0.25\n", "passo = 20\n", "medidas.largura", "passo", "cabe entre de e ate", "passo = 20"},
             Case{"padrao = 12\n", "padrao = 12.5\n", "medidas.fiadas", "padrao", "12.5 não é inteiro", "padrao = 12.5"},
             Case{"de = 4\n", "de = 4.5\n", "medidas.fiadas", "de", "é inteiro, como a medida", "de = 4.5"},
             Case{"ate = 40\n", "ate = 40.5\n", "medidas.fiadas", "ate", "é inteiro, como a medida", "ate = 40.5"},
             Case{"padrao = 12\n", "padrao = 12\npasso = 0.5\n", "medidas.fiadas", "passo", "é inteiro, como a medida", "passo = 0.5"},
             Case{"passo = 0.25\n", "passo = \"x\"\n", "medidas.largura", "passo", "é um número de -1000000 a 1000000", "passo = \"x\""},
             Case{"passo = 0.25\n", "passo = 1e9\n", "medidas.largura", "passo", "é um número de -1000000 a 1000000", "passo = 1e9"},
             Case{"padrao = true\n", "padrao = 1\n", "medidas.porta", "padrao", "é true ou false", "padrao = 1\n"},
             Case{"padrao = true\n", "padrao = true\nde = 0\n", "medidas.porta", "de", "não vale no tipo sim", "de = 0\n"},
             Case{"padrao = true\n", "padrao = true\nate = 7\n", "medidas.porta", "ate", "não vale no tipo sim", "ate = 7\n"},
             Case{"padrao = true\n", "padrao = true\npasso = 7\n", "medidas.porta", "passo", "não vale no tipo sim", "passo = 7\n"},
             Case{"padrao = \"pedra\"", "padrao = \"pedra\"\nde = 7", "medidas.material", "de", "não vale no tipo escolha", "de = 7"},
             Case{"padrao = \"pedra\"", "padrao = \"pedra\"\nate = 7", "medidas.material", "ate", "não vale no tipo escolha", "ate = 7"},
             Case{"padrao = \"pedra\"", "padrao = \"pedra\"\npasso = 7", "medidas.material", "passo", "não vale no tipo escolha", "passo = 7"},
             Case{"\"tijolo\", \"taipa\"]", "\"pedra\"]", "medidas.material", "opcoes", "sem vazio nem repetido", "opcoes = "},
             Case{"\"tijolo\", \"taipa\"]", "\"\"]", "medidas.material", "opcoes", "sem vazio nem repetido", "opcoes = "},
             Case{"[\"pedra\", \"tijolo\", \"taipa\"]", "[1, 2]", "medidas.material", "opcoes", "é uma lista de textos", "opcoes = "},
             Case{"padrao = \"pedra\"", "padrao = \"gelo\"", "medidas.material", "padrao", "\"gelo\" não está nas opções", "padrao = \"gelo\""},
             Case{"tipo = \"escolha\"", "tipo = \"metros\"", "medidas.material", "opcoes", "só vale no tipo escolha", "opcoes = "},
             Case{"tipo = \"escolha\"", "tipo = \"metros\"", "medidas.material", "ate", "falta o limite de cima", "[medidas.material]"},
             Case{"tipo = \"graus\"", "tipo = \"angulo\"", "medidas.inclinacao", "tipo", "é sim, inteiro, numero, metros, graus ou escolha", "tipo = \"angulo\""},
             Case{"tipo = \"graus\"\n", "", "medidas.inclinacao", "tipo", "falta o tipo: sim, inteiro", "[medidas.inclinacao]"},
             Case{"ate = 15\n", "até = 15\n", "medidas.inclinacao", "até", "a medida tem nome, sobre, tipo, de, ate, padrao, passo e opcoes", "até = 15"},
             Case{"script = \"parede.py\"", "script = \"../parede.py\"", "ferramenta", "script", "sem .. nem barra no começo", "script = "},
             Case{"script = \"parede.py\"", "script = \"/parede.py\"", "ferramenta", "script", "sem .. nem barra no começo", "script = "},
             Case{"script = \"parede.py\"\n", "", "ferramenta", "script", "falta o script", "[ferramenta]"},
             Case{"nome = \"Parede com porta\"\n", "nome = \"\"\n", "ferramenta", "nome", "não fica vazio", "nome = \"\""},
             Case{"faz = ", "fez = ", "ferramenta", "faz", "falta dizer o que ela faz", "[ferramenta]"},
             Case{"faz = ", "fez = ", "ferramenta", "fez", "a ferramenta tem formato, nome, faz e script", "fez = "},
             Case{"formato = 1\n", "", "ferramenta", "formato", "falta formato = 1", "[ferramenta]"},
             Case{"formato = 1\n", "formato = 0\n", "ferramenta", "formato", "falta formato = 1", "formato = 0"},
             Case{"formato = 1\n", "formato = 1.5\n", "ferramenta", "formato", "falta formato = 1", "formato = 1.5"},  // formato quebrado não é de um Ateliê mais novo
             Case{"[ferramenta]\n", "", "", "formato", "antes dos campos vem a linha [ferramenta]", "formato = 1"},
             Case{"[ferramenta]\n", "[medidas.x]\n[ferramenta ]\n", "", "", "a linha é [ferramenta] ou [medidas.nome]", "[ferramenta ]"},
             Case{"[medidas.altura]", "[medidas.largura]", "medidas.largura", "", "já está na linha 9: junte as duas", nullptr},
             Case{"[medidas.altura]", "[medidas.Altura]", "", "", "a linha é [ferramenta] ou [medidas.nome]", "[medidas.Altura]"},
             Case{"[medidas.altura]", longer.c_str(), "", "", "começa por letra e tem até 40 letras", longer.c_str()},
             Case{"[medidas.altura]", "[altura]", "", "", "a linha é [ferramenta] ou [medidas.nome]", "[altura]"},
             Case{"tipo = \"sim\"\n", "tipo = \"sim\"\ntipo = \"sim\" # de novo\n", "medidas.porta", "tipo", "o campo já está na linha 35", "tipo = \"sim\" # de novo"},
             Case{"padrao = 2.8", "padrao = 2,8", "medidas.altura", "padrao", "sobrou algo depois do valor", "padrao = 2,8"},
             Case{"padrao = 2.8", "padrao 2.8", "medidas.altura", "", "não entendi a linha", "padrao 2.8"},
             Case{"\"tijolo\",", "\"tijolo\", # barro\n", "medidas.material", "opcoes", "dentro da lista não vai comentário", "opcoes = "},
             Case{"[medidas.porta]", "<<<<<<< HEAD\n[medidas.porta]", "medidas.fiadas", "", "sobrou aqui uma briga do git", "<<<<<<< HEAD"},
         }) {
        const std::string broken = swapped(text, c.from, c.to);
        const int line = c.at ? line_of(broken, c.at) : 17;
        check(line && refused(broken, c.piece, c.field, c.says, line), std::string("recusa, na linha certa: ") + c.from + " -> " + c.to + ": " + c.says);
    }
}

static void writing(const std::string& text) {
    Flaws f;
    check(Tool::read(swapped(text, "formato = 1", "formato = 1 # a versão") + "# fim, sem quebra de linha", f) && f.empty(), "comentário vale em linha própria e depois do valor");
    const auto spread = Tool::read(swapped(text, "[\"pedra\", \"tijolo\", \"taipa\"]", "[\n  \"pedra\",\n  \"tijolo\",\n]"), f);
    check(spread && spread->find("material")->options == Value::Texts{"pedra", "tijolo"}, "a lista pode ocupar várias linhas");
    std::string windows = text;
    for (size_t at = 0; (at = windows.find('\n', at)) != windows.npos; at += 2) windows.insert(at, "\r");
    check(Tool::read(windows, f) && f.empty(), "fim de linha do Windows não atrapalha");
    const auto wide = Tool::read(swapped(swapped(text, "de = -15", "de = -1000000"), "ate = 15", "ate = 1000000"), f);
    check(wide && wide->find("inclinacao")->least == -1e6 && wide->find("inclinacao")->most == 1e6, "o limite pode chegar a um milhão, para cima e para baixo");
    const auto named = Tool::read(swapped(text, "[medidas.altura]", "[medidas." + LongName + "]"), f);
    check(named && named->find(LongName), "o nome da medida pode ter 40 letras");
    const std::string head = text.substr(0, text.find("\n[medidas."));
    const auto bare = Tool::read(head, f);
    check(bare && bare->measures.empty() && bare->fill({}, f) && !bare->fill({{"largura", 1}}, f), "ferramenta sem medida nenhuma vale, e não aceita valor");
    const size_t cut = text.find("[ferramenta]"), end = text.find("[medidas.largura]");
    const auto late = Tool::read(text.substr(0, cut) + text.substr(end) + "\n" + text.substr(cut, end - cut), f);
    check(late && late->measures.size() == 8 && late->name == "Parede com porta", "a ordem das tabelas é livre");

    check(!Tool::read(swapped(text, "formato = 1\n", "formato = 2\nnovidade = [\n") + "isto não é linha\n", f) && f.size() == 1 && f[0].field == "formato" && f[0].line == 4 && f[0].what.find("mais novo") != std::string::npos,
          "contrato de um Ateliê mais novo é recusado com um motivo só, e não com cada novidade");
    check(!Tool::read("\xEF\xBB\xBF" + text, f) && f.size() == 1 && f[0].line == 1, "a marca invisível do começo é recusada");
    check(!Tool::read(swapped(text, "O exemplo", "O \xFF exemplo"), f) && f.size() == 1 && f[0].line == 2 && f[0].what == "a linha não é UTF-8", "o que não é UTF-8 é recusado, até em comentário");
    check(!Tool::read(swapped(text, "O exemplo", "O \x01 exemplo"), f) && f.size() == 1 && f[0].line == 2, "letra de controle também");
    check(!Tool::read("", f) && f.size() == 1 && f[0].what.starts_with("falta a linha [ferramenta]"), "arquivo vazio não é contrato");
    check(!Tool::read("# só um comentário\n[medidas.a]\ntipo = \"sim\"\npadrao = true\n", f) && f.size() == 1 && f[0].what.starts_with("falta a linha [ferramenta]"), "nem o que só tem medidas");
    std::string many = text;
    for (int i = 0; i < 30; i++) many += "isto não é linha\n";
    check(!Tool::read(many, f) && f.size() == 21 && f[0].line == 66 && f.back().what == "e mais 10", "arquivo muito estragado não enche a tela");
}

int main(int argc, char** argv) {
    const std::string folder = argc > 1 ? argv[1] : ".";
    const auto bytes = load_file(folder + "/parede.ferramenta.toml");
    const std::string text(bytes.begin(), bytes.end());
    if (const auto tool = sample(folder)) fill(*tool), limits(text, *tool), content(text), writing(text);
    printf("%d conferências, %d erros\n", done, errors);
    return errors || done < 100 ? 1 : 0;
}
