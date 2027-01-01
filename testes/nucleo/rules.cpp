// SPDX-License-Identifier: MIT
// Um script em vários arquivos, e a partida inteira guardada: o que o script inclui vem por uma interface, que aqui é de mentira, e a tabela volta igual.
#include <sys/stat.h>

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "atelie/data.h"
#include "atelie/image.h"
#include "atelie/match.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, const std::string& part) { return text.find(part) != text.npos; }
static std::string root;

// Um projeto que só existe na memória.
struct Game {
    explicit Game(std::map<std::string, std::string> f, ScriptLimits limits = {.wait = true}, Saves* saves = nullptr) : files(std::move(f)) {
        auto list = script_functions(editor, [this](const std::string& line) { said.push_back(line); });
        for (ScriptFunction& one : match_functions(match)) list.push_back(std::move(one));
        if (saves) for (ScriptFunction& one : save_functions(*saves, match)) list.push_back(std::move(one));
        script = lua_script(list, limits, [this](const std::string& file, std::string& why) -> std::optional<std::string> {
            reads++;
            if (const auto i = files.find(file); i != files.end()) return i->second;
            why = "não há esse arquivo";
            return std::nullopt;
        });
    }
    bool load() { return script->load(files.at("jogo.lua"), "jogo.lua"); }
    std::string wrong() const { return script->error() ? script->error()->say() : ""; }
    Editor editor;
    Match match;
    std::map<std::string, std::string> files;
    std::atomic<int> reads = 0;
    std::vector<std::string> said;
    std::unique_ptr<Script> script;
};

static void includes() {
    Game g({{"jogo.lua", "local regras = incluir('regras/mesa.lua')\nassert(regras.dobro(21) == 42 and incluir('regras/mesa.lua') == regras)\nassert(incluir('regras/conta.lua').vezes == 1 and incluir('vazio.lua') == nil and incluir('vazio.lua') == nil and vezes_vazio == 1)\n"
                         "function pensa(n) return regras.dobro(n) end\nfunction comeco() pensar('pensa', 4, function(r, erro) dizer(erro or r) end) end"},
            {"regras/mesa.lua", "local conta = incluir('regras/conta.lua')\nconta.vezes = conta.vezes + 1\nreturn {dobro = function(n) return conta.soma(n, n) end}"},
            {"regras/conta.lua", "return {vezes = 0, soma = function(a, b) return a + b end}"},
            {"vazio.lua", "vezes_vazio = (vezes_vazio or 0) + 1"}});
    check(g.load() && g.reads == 3, "o script inclui um arquivo, que inclui outro, e cada um roda uma vez só: " + g.wrong());
    g.files["regras/conta.lua"] = "return {soma = function(a, b) return a == 4 and 'mudou no meio' or a + b end, vezes = 0}";
    check(g.script->send(Script::Start) && g.script->send(Script::Step, {.1}) && g.said == std::vector<std::string>{"8"} && g.reads == 3, "a conta ao lado usa as mesmas regras, sem ler de novo: " + g.wrong() + (g.said.empty() ? "" : g.said[0]));
    check(g.load() && g.script->send(Script::Start) && g.script->send(Script::Step, {.1}) && g.said.back() == "mudou no meio", "carregar de novo lê tudo de novo");

    // O erro diz o arquivo e a linha certos.
    const auto fails = [](std::map<std::string, std::string> files, const std::string& file, int line, const std::string& part, const std::string& what, ScriptLimits limits = {}) {
        Game bad(std::move(files), limits);
        const bool ran = bad.load() && bad.script->send(Script::Start);
        const auto& e = bad.script->error();
        check(!ran && e && e->file == file && e->line == line && has(e->what, part), what + ": " + bad.wrong());
    };
    const std::string deep = "regras/uma-pasta-de-nome-comprido/outra-pasta-de-nome-comprido/mais-uma/mesa.lua";
    fails({{"jogo.lua", "\nincluir('a.lua')"}, {"a.lua", "local x = 1\nlocal = 2"}}, "a.lua", 2, "near '='", "erro de sintaxe no arquivo incluído");
    fails({{"jogo.lua", "local m = incluir('" + deep + "')\nfunction comeco()\n m() end"}, {deep, "return function()\n\n  return nada.x\nend"}}, deep, 3, "'nada'", "erro ao rodar, com o caminho inteiro");
    fails({{"jogo.lua", "local m = incluir('a.lua')\nfunction comeco() m() end"}, {"a.lua", "return function()\n  assert(false, 'não bateu')\nend"}}, "a.lua", 2, "não bateu", "assert, que não diz linha");
    fails({{"jogo.lua", "\nincluir('sumiu.lua')"}}, "jogo.lua", 2, "incluir: sumiu.lua: não há esse arquivo", "arquivo que não há, na linha de quem pediu");
    fails({{"jogo.lua", "incluir('a.lua')"}, {"a.lua", "\nincluir('b.lua')"}, {"b.lua", "\n\nincluir('a.lua')"}}, "b.lua", 3, "os arquivos dão a volta: a.lua inclui b.lua inclui a.lua", "ciclo");
    fails({{"jogo.lua", "incluir('a.lua')"}, {"a.lua", "incluir('jogo.lua')"}}, "a.lua", 1, "é o script que já está rodando", "ciclo pelo próprio script");
    fails({{"jogo.lua", "pcall(incluir, 'a.lua')\nassert(incluir('a.lua') == 7)\nincluir('x.txt')"}, {"a.lua", "tentou = (tentou or 0) + 1\nif tentou == 1 then error('ainda não') end\nreturn 7"}}, "jogo.lua", 3, "é o caminho de um .lua", "o que falhou se pode incluir de novo; e só .lua");
    for (const char* path : {"../fora.lua", "/tmp/fora.lua", "regras/../../fora.lua", "./a.lua", "regras//a.lua", "regras\\\\a.lua", ""})
        fails({{"jogo.lua", std::string("incluir('") + path + "')"}, {path, "return 1"}}, "jogo.lua", 1, "sem sair dela", std::string("caminho recusado antes de chegar a quem lê: ") + path);
    fails({{"jogo.lua", "incluir('a.lua')"}, {"a.lua", "\nwhile true do end"}}, "a.lua", 2, "passou de 20000 instruções", "o teto de instruções vale no arquivo incluído", {.steps = 20'000});
    fails({{"jogo.lua", "incluir('a.lua')"}, {"a.lua", "return ('x'):rep(5000000)"}}, "jogo.lua", 0, "teto de memória", "e o de memória", {.memory = size_t(4) << 20});
    fails({{"jogo.lua", "incluir('a.lua')"}, {"a.lua", std::string(size_t(5) << 20, ' ')}}, "jogo.lua", 1, "teto de memória", "também para o texto dele", {.memory = size_t(4) << 20});

    // ler_texto: o arquivo como está, pela mesma porta.
    Game level({{"jogo.lua", "local fase = ler_texto('fases/1.txt')\nassert(fase == '#é#\\r\\n#.#\\n' and ler_texto('fases/1.txt') == fase and ler_texto('vazio.txt') == '')\n"
                             "function conta() return #ler_texto('fases/1.txt') end\nfunction comeco() pensar('conta', nil, function(r, erro) dizer(erro or r) end) end"},
                {"fases/1.txt", "#é#\r\n#.#\n"}, {"vazio.txt", ""}}, {.wait = true});
    check(level.load() && level.reads == 2, "o texto vem como está no arquivo, lido uma vez só: " + level.wrong());
    level.files["fases/1.txt"] = "outra";
    check(level.script->send(Script::Start) && level.script->send(Script::Step, {.1}) && level.said == std::vector<std::string>{"10"} && level.reads == 2, "e a conta ao lado vê o mesmo: " + level.wrong() + (level.said.empty() ? "" : level.said[0]));
    for (const char* path : {"../fora.txt", "/tmp/fora.txt", "fases/../../fora.txt", "./a.txt", "fases//a.txt", "fases\\\\a.txt", "a.txt\\0.lua", ""})
        fails({{"jogo.lua", std::string("\nler_texto('") + path + "')"}, {path, "x"}, {std::string("a.txt\0.lua", 10), "x"}}, "jogo.lua", 2, "sem sair dela", std::string("ler_texto recusa o caminho antes de ler: ") + path);
    fails({{"jogo.lua", "\nler_texto('sumiu.txt')"}}, "jogo.lua", 2, "ler_texto: sumiu.txt: não há esse arquivo", "texto que não há, na linha de quem pediu");
    fails({{"jogo.lua", "ler_texto('a.txt', {})"}, {"a.txt", "x"}}, "jogo.lua", 1, "recebe só o caminho", "o que vem a mais é engano");
    fails({{"jogo.lua", "ler_texto('a.txt')"}, {"a.txt", "caf\xe9"}}, "jogo.lua", 1, "não é um texto em UTF-8", "o que não é texto");
    fails({{"jogo.lua", "ler_texto('a.txt')"}, {"a.txt", std::string((size_t(1) << 20) + 1, 'x')}}, "jogo.lua", 1, "passa de 1 MB", "o teto de tamanho");
    Game spared({{"jogo.lua", "for _ = 1, 3 do assert(not pcall(ler_texto, 'grande.txt')) end\nassert(#ler_texto('a.txt') == 700000 and #ler_texto('b.txt') == 700000)"}, {"grande.txt", std::string(size_t(3) << 20, 'x')}, {"a.txt", std::string(700000, 'x')}, {"b.txt", std::string(700000, 'y')}}, {.memory = size_t(4) << 20});
    check(spared.load(), "o recusado por tamanho não gasta o teto de memória: " + spared.wrong());
    fails({{"jogo.lua", "ler_texto('grande.txt')"}, {"grande.txt", std::string(size_t(5) << 20, 'x')}}, "jogo.lua", 1, "passa de 1 MB", "maior que os dois tetos, o motivo é o do texto", {.memory = size_t(4) << 20});
    Game full({{"jogo.lua", "assert(#ler_texto('a.txt') == 1 << 20)"}, {"a.txt", std::string(size_t(1) << 20, 'x')}});
    check(full.load(), "e 1 MB cabe: " + full.wrong());
    Editor e;
    check(has([&] { const auto s = lua_script(script_functions(e)); s->load("ler_texto('a.txt')", "so.lua"); return s->error() ? s->error()->what : ""; }(), "não há pasta de projeto"), "sem quem leia, não há texto");
    const auto alone = lua_script(script_functions(e));
    check(!alone->load("incluir('a.lua')", "so.lua") && has(alone->error()->what, "não há pasta de projeto") && alone->load("assert(require == nil and io == nil and dofile == nil)", "so.lua"), "sem quem leia, o script não alcança arquivo nenhum");
}

// Um comando vira função do script: o de mesmo nome que outra não toma o lugar dela calado.
static void names() {
    for (const char* name : {"incluir", "ler_texto", "pensar", "dizer", "mover", "type"}) {
        Editor e;
        auto list = script_functions(e);
        list.push_back({name, "outra", {}, "", [](const Arguments&) { return ScriptReply{}; }});
        const auto script = lua_script(list);
        check(!script->load("", "jogo.lua") && has(script->error()->say(), std::string("duas funções com o nome ") + name), std::string("nome repetido: ") + name);
    }
}

static void from_disk() {
    fs::remove_all(root), fs::create_directories(root + "/jogo/regras"), fs::create_directories(root + "/jogo-vizinho");
    const auto put = [](const std::string& name, const std::string& text) { std::ofstream(root + "/" + name) << text; };
    put("jogo/regras/a.lua", "return 1"), put("fora.lua", "return 2"), put("jogo-vizinho/v.lua", "return 3"), mkfifo((root + "/jogo/cano.txt").c_str(), 0600), put("jogo/vazio.lua", ""), put("jogo/zero.lua", std::string("\0x", 2));
    fs::create_symlink("../../fora.lua", root + "/jogo/regras/atalho.lua"), fs::create_directory_symlink("../jogo-vizinho", root + "/jogo/pasta"), fs::create_symlink("a.lua", root + "/jogo/regras/dentro.lua");
    fs::create_directories(root + "/jogo/pasta.lua"), fs::create_directory_symlink("jogo", root + "/apelido");
    const auto reads = [](const std::string& folder, const std::string& file) { std::string why; const auto t = project_files(root + "/" + folder)(file, why); return t ? "=" + *t : why; };
    check(reads("jogo", "regras/a.lua") == "=return 1" && reads("jogo", "vazio.lua") == "=" && reads("jogo", "regras/dentro.lua") == "=return 1" && reads("apelido", "regras/a.lua") == "=return 1", "lê os da pasta do projeto, mesmo que ela seja um atalho");
    check(reads("jogo", "zero.lua") == std::string("=\0x", 3), "o que começa com o byte zero não é vazio");
    for (const char* file : {"regras/atalho.lua", "pasta/v.lua", "../fora.lua"}) check(reads("jogo", file) == "sai da pasta do projeto", std::string("o que sai da pasta é recusado: ") + file + ": " + reads("jogo", file));
    check(has(reads("jogo", "nada.lua"), "não há") && has(reads("jogo", "pasta.lua"), "não é um arquivo") && has(reads("jogo", "cano.txt"), "não é um arquivo"), "o que não há, e o que é pasta, também");
}

static void tables() {
    Saves saves(root + "/partidas");
    const auto run = [&](const std::string& text) { Game g({{"jogo.lua", text}}, {}, &saves); g.load(); return g.wrong(); };
    const std::string ok = run(R"(
local antes = {casas = {0, 1, 2}, maos = {{63, 66}, {}, {"a", true, 1.5, {fundo = {{}}}}}, vez = 2, acabou = false, ["nome com espaço"] = "fim\n\"aspas\" \0 ção",
  semente = (1 << 52) - 1, grande = 1 << 60, menor = math.mininteger, tres = 3.0, decimo = 0.1, pequeno = 5e-324, enorme = 1.7976931348623157e308}
assert(guardar(antes, 3, "Terça") == nil)
local depois = recuperar(3)
local function igual(a, b, onde)
  assert(math.type(a) == math.type(b) and type(a) == type(b), onde)
  if type(a) ~= "table" then assert(a == b, onde .. ": " .. tostring(a) .. " e " .. tostring(b)) return end
  for k, v in pairs(a) do igual(v, b[k], onde .. "." .. k) end
  for k in pairs(b) do assert(a[k] ~= nil, onde .. "." .. k) end
end
igual(antes, depois, "partida")
assert(recuperar() == nil and recuperar(4) == nil)
assert(guardar({1, 2}) == nil and recuperar()[2] == 2)
local todas = espacos()
assert(#todas == 2 and todas[1].espaco == 0 and todas[2].espaco == 3 and todas[2].nome == "Terça" and todas[2].estado == "boa" and todas[2].aviso == nil)
)");
    check(ok.empty(), "a tabela volta igual, com listas dentro de listas: " + ok);
    const Saved file = saves.load(3);
    check(file.state == Saved::Good && file.format == 2 && file.game.find(GameTable), "no arquivo de sempre: o formato não mudou");

    const auto refused = [&](const std::string& table, const std::string& part) { const std::string said = run("local t = " + table + "\nguardar(t, 3)"); check(has(said, "jogo.lua, linha 2: guardar: " + part), "recusa " + table + ": " + said); };
    refused("(1 << 53) + 1", "partida: é uma tabela");
    refused("{a = {(1 << 53) + 1}}", "partida.a[1]: 9007199254740993 não cabe exato num double");
    refused("{math.maxinteger}", "partida[1]: 9223372036854775807 não cabe");
    refused("{a = {b = print or assert}}", "partida.a.b: só passam valores");
    refused("{1 / 0}", "partida[1]: não é um número que se possa guardar");
    refused("{x = '\\xff'}", "partida.x: o texto não é UTF-8");
    refused("{['\\xff'] = 1}", "partida: num dos nomes, o texto não é UTF-8");
    refused("{1, 2, x = 3}", "partida: a tabela mistura lista e nomes, como \"x\"");
    refused("{x = 3, [7] = 3}", "partida: a chave 7 não se guarda");
    refused("{a = {1, nil, 3}}", "partida.a: a chave 3 não se guarda");
    refused("{[0] = 1}", "partida: a chave 0 não se guarda");
    refused("{[1.5] = 1}", "partida: a chave 1.5 não se guarda");
    refused("{[true] = 1}", "partida: a chave true ou false não se guarda");
    refused("{[{}] = 1}", "partida: a chave de uma tabela é");
    refused("(function() local t = {} t.a = {t} return t end)()", "partida.a[1]: não passa uma que contém ela mesma");
    refused("(function() local t = {} for i = 1, 60 do t = {t} end return t end)()", "partida[1]");
    refused("{('x'):rep(1100000)}", "partida: a tabela inteira passa de 1 MB");
    refused("(function() local t, grande = {}, {} for i = 1, 20000 do t[i] = i end t[20000] = print or assert grande[('x'):rep(900000)] = t return grande end)()", "partida." + std::string(60, 'x') + "...[20000]: só passam valores");
    check(run("local a = {1} local t = {a, a} guardar(t, 5) assert(recuperar(5)[2][1] == 1)").empty(), "a mesma tabela em dois lugares não é ciclo");
    check(run("assert(recuperar(3).vez == 2)").empty(), "e o que foi recusado não mexeu na partida que estava lá");
    check(has(run("guardar({}, 100)"), "guardar: espaco: 100 passa do limite"), "espaço que não há");
    check(has(run("function f() guardar({}) end guardar{vez = 1, casas = {}} assert(recuperar().vez == 1) error('fim', 0)"), ": fim"), "uma tabela só, com nomes, é a partida, e não os argumentos");

    Game aside({{"jogo.lua", "function pensa() guardar({casas = {{1}, {2}}}) end\nfunction comeco() pensar('pensa', nil, function(r, erro) dizer(erro) end) end"}}, {.wait = true}, &saves);
    check(aside.load() && aside.script->send(Script::Start) && aside.script->send(Script::Step, {.1}) && aside.said.size() == 1 && has(aside.said[0], "linha 1: guardar: a conta ao lado não alcança"), "guardar numa conta ao lado diz que dali não alcança: " + (aside.said.empty() ? aside.wrong() : aside.said[0]));

    // Arquivo estragado: volta a cópia de segurança, e sem ela não há partida. O jogo segue nos dois.
    check(run("guardar({vez = 3}, 3)").empty(), "grava por cima");
    std::ofstream(saves.path(3), std::ios::app) << "x";
    check(run("assert(recuperar(3).vez == 2 and espacos()[2].estado == 'recuperada' and #espacos()[2].aviso > 5)").empty(), "a estragada volta pela cópia: " + run("assert(recuperar(3).vez == 2)"));
    std::ofstream(saves.path(3) + ".antes") << "x";
    check(run("assert(recuperar(3) == nil and espacos()[2].estado == 'estragada')").empty(), "sem cópia boa, não há partida");
    std::string why;
    Piece other;
    other.fields.insert_or_assign("heroi.vida", 2);
    check(saves.save(6, other, why) && has(run("recuperar(6)"), "não foi guardada por um script"), "partida de outro dono é recusada com motivo");
    other.fields.insert_or_assign(GameTable, "{\"a\": [1, }");
    other.fields.insert_or_assign(GameMatch, "{\"semente\": \"7\", \"relogio\": \"5\", \"sorteios\": {}}");
    Game torn({{"jogo.lua", "recuperar(6)"}}, {}, &saves);
    torn.match.sow(11);
    check(saves.save(6, other, why) && !torn.load() && has(torn.wrong(), "os dados estão estragados") && torn.match.seed == 11 && torn.match.clock.nanoseconds == 0, "texto estragado lá dentro também, e os sorteios de agora ficam: " + torn.wrong());
    Saves nowhere("/dev/null/x");
    Game g({{"jogo.lua", "assert(guardar({1}):find('não consegui gravar'))"}}, {}, &nowhere);
    check(g.load(), "disco que não deixa não para o script: " + g.wrong());

    for (const char* bad : {"", "[", "[1,]", "[1 2]", "{\"a\" 1}", "{a: 1}", "[1] 2", "nada", "[1.2.3]", "[99999999999999999999]", "[1e999]", "[\"a]"}) check(!read_data(bad, why) && !why.empty(), std::string("texto com defeito: ") + bad);
    check(!read_data(std::string(100000, '['), why) && has(why, "demais"), "fundo demais não derruba");
}

// Gravar e abrir no meio continua os mesmos sorteios e o mesmo relógio, bit a bit.
static void continues() {
    Saves saves(root + "/meio");
    const std::string text = "function antes() sortear(1, 6) sortear(1, 6, 'cartas ♠') guardar({}) end\nfunction depois() for i = 1, 5 do dizer(sortear(1, 1000000) .. ' ' .. sortear(1, 1000000, 'cartas ♠')) end dizer(sortear(1, 1000000, 'nasce depois') .. ' ' .. relogio()) end\nfunction abre() recuperar() end";
    const auto game = [&](uint64_t seed) { auto g = std::make_unique<Game>(std::map<std::string, std::string>{{"jogo.lua", text}}, ScriptLimits{}, &saves); g->match.sow(seed), g->match.clock.nanoseconds = (int64_t(1) << 60) + 1; check(g->load(), g->wrong()); return g; };
    const auto one = game(0xFEDCBA9876543211u), two = game(5);
    check(one->script->send("antes") && one->script->send("depois") && two->script->send("depois"), one->wrong());
    check(one->said != two->said, "outra semente sorteia outra coisa");
    two->said.clear(), two->match.clock.nanoseconds = 0;
    check(two->script->send("abre") && two->match.seed == 0xFEDCBA9876543211u && two->match.clock.nanoseconds == (int64_t(1) << 60) + 1, "a semente e o relógio voltam com os 64 bits: " + two->wrong());
    check(two->script->send("depois") && two->said == one->said, "e a partida aberta no meio sorteia o que sortearia: " + two->wrong());
    Piece bad = saves.load(0).game;
    std::string why;
    bad.fields.insert_or_assign(GameMatch, "{\"semente\": 7, \"relogio\": \"0\", \"sorteios\": {}}");
    check(saves.save(0, bad, why) && !two->script->send("abre") && has(two->wrong(), "os sorteios guardados estão estragados") && two->match.seed == 0xFEDCBA9876543211u, "sorteio estragado é recusado, e o de agora fica: " + two->wrong());
}

// Para teste: um evento em pedaços, cada um com o teto inteiro.
static void pieces() {
    const std::string text = "function longe() for i = 1, 20 do for j = 1, 3000 do end coroutine.yield() end dizer('fim') end\nfunction pensa() return 7 end\n"
                             "function espera() local r\n pensar('pensa', nil, function(v) r = v end)\n coroutine.yield()\n assert(r == 7, 'não chegou') dizer('chegou') end\n"
                             "function cai() coroutine.yield()\n local t\n assert(t, 'sem linha')\nend\nfunction laco()\n coroutine.yield() while true do end end\nfunction enche()\n coroutine.yield() local t = ('x'):rep(1e8) end";
    const ScriptLimits limits{.steps = 20'000, .memory = size_t(4) << 20, .wait = true, .pieces = true};
    Game g({{"jogo.lua", text}}, limits);
    check(g.load() && g.script->send("longe") && g.script->send("espera") && g.said == std::vector<std::string>{"fim", "chegou"}, "cada pedaço tem o teto inteiro, e a conta ao lado chega entre dois: " + g.wrong());
    check(!g.script->send("cai") && g.wrong() == "jogo.lua, linha 9: sem linha", "o erro dentro do pedaço diz a linha: " + g.wrong());
    check(g.load() && !g.script->send("laco") && has(g.wrong(), "linha 12: passou de 20000"), "o teto vale em cada pedaço: " + g.wrong());
    check(g.load() && !g.script->send("enche") && has(g.wrong(), "passou do teto de memória, de 4 MB"), "o de memória também: " + g.wrong());
    // incluir com ambiente: o arquivo só vê o que está nele, e roda uma vez em cada um.
    const std::string closed = "local function fecha(mais) local a = setmetatable({pairs = pairs}, {__index = function(_, k) error('usa de fora: ' .. k, 2) end}) a.incluir = function(f) return incluir(f, a) end return a end\n"
                               "local a, b = fecha(), fecha()\nlocal um = incluir('boa.lua', a)\nassert(um == incluir('boa.lua', a) and um ~= incluir('boa.lua', b) and um ~= incluir('boa.lua') and um.dentro.ok)\n";
    const std::map<std::string, std::string> files{{"boa.lua", "return {dentro = incluir('dentro.lua'), anda = pairs}"}, {"dentro.lua", "return {ok = true}"}, {"ruim.lua", "return {\n sorteia = sortear(1, 6)}"}, {"solta.lua", "\nsolta = 1"}};
    const auto with = [&](const std::string& last, ScriptLimits l) { auto all = files; all["jogo.lua"] = closed + last; Game g({all}, l); g.load(); return g.wrong(); };
    check(with("", limits).empty(), "cada ambiente tem os arquivos dele: " + with("", limits));
    check(with("incluir('ruim.lua', a)", limits) == "ruim.lua, linha 2: usa de fora: sortear", "a regra que usa algo de fora cai, na linha dela: " + with("incluir('ruim.lua', a)", limits));
    check(with("incluir('solta.lua', a) assert(rawget(a, 'solta') == 1 and solta == nil)", limits).empty(), "o global que ela cria fica no ambiente");
    check(has(with("incluir('boa.lua', 3)", limits), "só vem o ambiente") && has(with("", {}), "jogo.lua, linha 3: incluir: boa.lua: recebe só o caminho"), "fora do teste não há ambiente, e o que sobra é recusado: " + with("", {}));
    Game real({{"jogo.lua", text}}, {.steps = 20'000});
    check(real.load() && !real.script->send("longe"), "e num jogo isto não existe: o evento não para no meio");
}

static void seeds() {
    const uint64_t a = fresh_seed(), b = fresh_seed(), c = fresh_seed();
    check((a != b || b != c) && a < uint64_t(1e15) && b < uint64_t(1e15), "a semente de uma partida nova muda a cada vez, e cabe em semear");
}

static void guides(const fs::path& docs) {
    const auto page = [&](const char* name) { const auto bytes = load_file((docs / name).string()); return std::string(bytes.begin(), bytes.end()); };
    const std::string saving = page("salvar.md");
    Saves saves(root);
    Match match;
    for (const ScriptFunction& f : save_functions(saves, match)) {
        const size_t at = saving.find("| `" + f.name + "` |");
        const std::string row = at == saving.npos ? "" : saving.substr(at, saving.find('\n', at) - at);
        check(!row.empty(), "o guia conta a função " + f.name);
        for (const Rule& r : f.rules) check(has(row, "`" + r.name + "`"), "e o argumento " + r.name);
    }
    check(has(page("scripts.md"), "| `incluir` |"), "o guia conta incluir");
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    root = argv[1];
    includes(), names(), from_disk(), tables(), continues(), pieces(), seeds(), guides(argv[2]);
    fs::remove_all(root);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
