// SPDX-License-Identifier: MIT
// O script: cria peça, atende evento, e o erro dele diz a linha sem derrubar a cena. O que o motor oferece vem de uma lista só.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>

#include "atelie/image.h"
#include "atelie/script.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, const std::string& part) { return text.find(part) != text.npos; }

// O exemplo do guia: uma caixa que nasce no começo, sobe a cada passo e atende um evento com nome.
static void behaves(const std::string& folder) {
    Editor e;
    std::vector<std::string> said;
    const auto script = lua_script(script_functions(e, [&](const std::string& line) { said.push_back(line); }));
    check(script->open(folder + "/caixa.lua") && !script->error() && e.scene().pieces.empty(), "carregar só deixa as funções prontas");
    check(script->send(Script::Start) && e.scene().pieces.size() == 1, "no começo, o script cria a peça");
    if (e.scene().pieces.empty()) return;
    const std::string id = e.scene().pieces.begin()->first;
    const auto box = [&]() -> const Piece& { return e.scene().pieces.at(id); };
    check(box().name == "Caixa" && *box().find("lugar.em") == Value(Vec3{0, 0, 1}) && said == std::vector<std::string>{"nasceu Caixa"}, "com o nome e o lugar que ele pediu, e lê o que criou");
    for (int i = 0; i < 60; i++) check(script->send(Script::Step, {1 / 60.}), "atende cada passo");
    const auto* at = box().find("lugar.em")->as<Value::Numbers>();
    check(at && at->size() == 3 && std::fabs((*at)[2] - 2) < 1e-9, "e a caixa sobe um metro por segundo");
    check(script->send("pulou", {2.5, "Ana"}) && box().number("pulo.altura") == 2.5 && box().note == "Ana", "atende um evento com nome, e recebe o que veio com ele");
    check(script->send("ninguem_atende") && script->send("criar", {"Intrusa"}) && script->send("type", {"x"}) && e.scene().pieces.size() == 1, "evento sem função não faz nada, e nome de função do motor não é evento");
    check(script->answers("pulou") && !script->answers("ninguem_atende"), "e dá para perguntar se ele atende, sem mandar nada");
    check(e.scene().flaws().empty() && e.undo() == "anotar" && box().note.empty(), "o que o script fez passou pelos comandos: a cena serve, e desfaz");
}

static void talks() {
    Editor e;
    e.teach(Rule{"vida.maxima", "quanto aguenta", Rule::Whole, 1, 100});
    const auto script = lua_script(script_functions(e));
    const char* text = R"(local mesa = criar("Mesa", "mesa")                       -- na ordem da lista: nome, numero
local vaso = criar{nome = "Vaso", pai = mesa, em = {0, 0, 0.8}}  -- ou pelo nome
assert(mesa == "mesa" and ler(vaso, "pai") == "mesa" and ler(vaso, "nome") == "Vaso")
assert(ler(vaso, "lugar.em")[3] == 0.8 and ler(vaso, "nao.tem") == nil and ler("cena", "nome") == "")
mudar(vaso, "flor.cores", {"rosa", "lilás"})
mudar(vaso, "flor.viva", true)
mudar(vaso, "vida.maxima", 5)
anotar(vaso, "regar")
assert(ler(vaso, "flor.cores")[2] == "lilás" and ler(vaso, "flor.viva") == true and ler(vaso, "nota") == "regar")
assert(math.type(ler(vaso, "vida.maxima")) == "integer" and "vida " .. ler(vaso, "vida.maxima") == "vida 5")
assert(#filhas(mesa) == 1 and filhas(mesa)[1] == vaso and #filhas() == 1 and #filhas(vaso) == 0)
assert(achar("Vaso") == vaso and achar("Sofá") == nil)
assert(copiar(vaso) ~= vaso and #filhas(mesa) == 2)
local function recusa(parte, f, ...)
  local ok, why = pcall(f, ...)
  assert(not ok and why:find(parte, 1, true), tostring(why))
end
recusa("mover: falta em", mover, mesa)
recusa("mover: recebe até 2 argumentos, e vieram 3", mover, mesa, {1, 2, 3}, 4)
recusa("mover: em: é sim ou não, número, texto, ou lista", mover, mesa, {1, "x", 3})
recusa("mover: em: é sim ou não", mover, mesa, function() end)
recusa("mover: peca: não há peça sofa", mover, "sofa", {1, 2, 3})
recusa("mover: não usa para", mover, {peca = mesa, para = {1, 2, 3}})
recusa("mudar: vida.maxima: 500 passa do limite, que vai de 1 a 100", mudar, vaso, "vida.maxima", 500)
recusa("ler: peca: não há peça sofa", ler, "sofa", "nome")
recusa("ler: falta campo", ler, vaso)
recusa("filhas: pai: não há peça sofa", filhas, "sofa")
local ok, why = pcall(function() mover("sofa", {1, 2, 3}) end)
assert(not ok and why == "conversa.lua:28: mover: peca: não há peça sofa", why)
recusa('mudar: valor: a tabela tem a chave "x", e aqui só cabe lista, como {1, 2, 3}', mudar, vaso, "flor.cores", {"azul", "roxo", x = 3})
recusa('mudar: valor: a tabela tem a chave "', mudar, vaso, "flor.nomes", {x = 1, y = 2})
recusa("mover: em: a tabela tem a chave 0, e aqui só cabe lista", mover, mesa, {[0] = 1, 2, 3})
recusa("mover: em: a tabela tem a chave do tipo boolean", mover, mesa, {1, 2, 3, [true] = 4})
assert(ler(vaso, "flor.cores")[1] == "rosa" and ler(vaso, "flor.nomes") == nil and ler(mesa, "lugar.em") == nil)
function depois() apagar(vaso) end
)";
    check(script->load(text, "conversa.lua"), "o script chama pela ordem ou pelo nome, e lê de volta o que escreveu" + (script->error() ? ": " + script->error()->say() : ""));
    check(e.scene().pieces.size() == 3 && e.scene().flaws().empty(), "o que foi recusado não mudou nada");
    check(script->send("depois") && e.scene().pieces.size() == 2, "erro que o script segurou com pcall não o para");
}

// As fichas do jogo: o script lê uma pelo tipo e pelo nome, e as muda pelos mesmos comandos, com os mesmos limites.
static void cards(const std::string& folder) {
    Flaws flaws;
    auto read = Cards::load(folder + "/fichas", flaws);
    check(read && flaws.empty(), "as fichas de exemplo abrem");
    if (!read) return;
    Editor e({}, nullptr, {}, std::move(*read));
    std::vector<std::string> said;
    const auto script = lua_script(script_functions(e, [&](const std::string& line) { said.push_back(line); }));
    const char* text = R"(assert(ficha("heroi", "lia", "vida") == 120 and math.type(ficha("heroi", "lia", "vida")) == "integer")
assert(ficha("heroi", "lia", "oficio") == "ferreira")                -- o que a ficha não diz é o padrão do tipo
assert(ficha("heroi", "lia", "arma") == "espada-curta" and ficha("item", ficha("heroi", "lia", "arma"), "preco") == 90)
assert(#ficha("heroi", "tomas", "habilidades") == 2 and ficha("heroi", "tomas", "habilidades")[2] == "brasa")
assert(ficha("inimigo", "vespa-do-brejo", "voa") == true and ficha("inimigo", "vespa-do-brejo", "chance") == 0.5)
assert(ficha("heroi", "rui", "vida") == nil and ficha("heroi", "lia", "sorte") == nil and ficha("bicho", "lia", "vida") == nil)
assert(ficha{tipo = "heroi", nome = "lia", campo = "ataque"} == 14)
local nomes = fichas("item")
assert(#nomes == 3 and nomes[1] == "cajado-de-cedro" and nomes[3] == "pocao-pequena" and #fichas("bicho") == 0)
for _, nome in ipairs(fichas("inimigo")) do
    dizer(nome .. " tem " .. ficha("inimigo", nome, "vida") .. " de vida")
end
mudar_ficha("heroi", "lia", "vida", 150)
criar_ficha("item", "anel-de-cobre")
assert(ficha("heroi", "lia", "vida") == 150 and #fichas("item") == 4 and ficha("item", "anel-de-cobre", "preco") == 10)
local ok, why = pcall(mudar_ficha, "heroi", "lia", "vida", 120000)
assert(not ok and why:find("mudar_ficha: lia, vida: 120000 passa do limite, que vai de 1 a 9999", 1, true), tostring(why))
ok, why = pcall(ficha, "heroi", "lia")
assert(not ok and why:find("ficha: falta campo", 1, true), tostring(why))
)";
    check(script->load(text, "fichas.lua"), "o script lê uma ficha pelo tipo e pelo nome, e a lista de um tipo" + (script->error() ? ": " + script->error()->say() : ""));
    check(said == std::vector<std::string>{"lobo-cinzento tem 45 de vida", "vespa-do-brejo tem 18 de vida"}, "como no exemplo do guia");
    check(*e.cards().value("heroi", "lia", "vida") == Value(150) && e.cards().flaws().empty() && e.undo() == "criar_ficha" && e.undo() == "mudar_ficha" && *e.cards().value("heroi", "lia", "vida") == Value(120), "o que ele mudou passou pelos comandos: recusa com o limite, e desfaz");
}

// A peça de dentro de uma peça pronta: o script a lê inteira, e a cena guarda só o que ele mudou.
static void inside(const std::string& folder) {
    Library lib(folder);
    Editor e(Scene{}, &lib, "fase.cena.toml");
    const auto script = lua_script(script_functions(e));
    const char* text = R"(local poste = usar{arquivo = "poste.cena.toml", numero = "poste"}
assert(ler("poste/lampada", "luz.forca") == 40 and ler("poste/lampada", "nome") == "Lâmpada")
mudar("poste/lampada", "luz.forca", 0)
assert(ler("poste/lampada", "luz.forca") == 0 and ler("poste/lampada", "nome") == "Lâmpada" and ler("poste/haste", "nome") == "Haste")
assert(ler(poste, "cena.arquivo") == "poste.cena.toml" and not pcall(ler, "poste/sumiu", "nome"))
)";
    check(script->load(text, "dentro.lua"), "o script lê e muda a peça de dentro de uma peça pronta" + (script->error() ? ": " + script->error()->say() : ""));
    check(e.scene().pieces.size() == 2 && e.scene().pieces.contains("poste/lampada") && e.scene().pieces.at("poste/lampada").fields.size() == 1 && e.scene().pieces.at("poste/lampada").name.empty(), "e a cena guarda só a diferença");
}

static void fails(const std::string& folder) {
    Editor e;
    const auto script = lua_script(script_functions(e));
    const auto stopped_at = [&](const std::string& file, int line, const std::string& part) { const auto& w = script->error(); return w && w->file == file && w->line == line && has(w->what, part); };
    check(!script->load("function comeco()\n  criar{nome = \"A\"}\n  local = 3\nend\n", "torto.lua"), "erro de sintaxe não carrega");
    check(stopped_at("torto.lua", 3, "'='") && script->error()->say().starts_with("torto.lua, linha 3: "), "e aponta o arquivo e a linha");
    check(!script->send(Script::Start) && e.scene().pieces.empty(), "o script com erro fica parado");

    const char* far = "function comeco()\n  local a = criar{nome = \"A\", numero = \"a\"}\n  mover(a, {1, 2, 3})\n  mover(a, {0, 2000000, 0})\n  criar{nome = \"B\"}\nend\nfunction passo() criar{nome = \"C\"} end\n";
    check(script->load(far, "longe.lua") && !script->error(), "carregar de novo tira o erro");
    check(!script->send(Script::Start) && stopped_at("longe.lua", 4, "") && script->error()->what == "mover: em: 2000000 passa do limite, que vai de -1000000 a 1000000", "comando recusado para o script, na linha do comando");
    check(e.scene().pieces.size() == 1 && *e.scene().pieces.at("a").find("lugar.em") == Value(Vec3{1, 2, 3}) && e.scene().flaws().empty(), "a cena fica com o que deu certo antes, e sem defeito");
    check(!script->send(Script::Step) && !script->send(Script::Start) && e.scene().pieces.size() == 1, "e ele fica parado até ser carregado de novo");
    check(e.run("mover peca=\"a\" em=[5, 5, 5]").ok && e.undo() == "mover peca=\"a\" em=[5, 5, 5]" && e.undo() == "mover" && e.undo() == "criar" && e.scene().pieces.empty(), "a cena continua viva: aceita comando e desfaz");

    check(script->load("local function fundo(t)\n  return t.x.y\nend\nfunction comeco()\n  fundo({})\nend\n", "fundo.lua") && !script->send(Script::Start) && stopped_at("fundo.lua", 2, "attempt to index a nil value"), "erro do Lua aponta a linha de dentro");
    check(script->load("function comeco()\n\n  error({codigo = 3})\nend\n", "valor.lua") && !script->send(Script::Start) && stopped_at("valor.lua", 3, "não é texto"), "error() sem texto ainda diz a linha");
    check(script->load("function comeco()\n  error('acabou a vida', 0)\nend\n", "texto.lua") && !script->send(Script::Start) && stopped_at("texto.lua", 2, "acabou a vida"), "e o que pediu para ir sem linha também");
    check(!script->load("x = 1\nnada()\n", "topo.lua") && stopped_at("topo.lua", 2, "global 'nada'"), "erro ao carregar aponta a linha");
    check(script->load("function comeco() criar{nome = 'Certo'} end", "certo.lua") && script->send(Script::Start) && e.scene().pieces.size() == 1, "consertado e carregado de novo, volta a rodar");

    const std::string file = (fs::temp_directory_path() / ("atelie-script-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".lua")).string();
    std::ofstream(file) << "function comeco()\n  criar{nome = 'Do arquivo'}\n  sumiu()\nend\n";
    check(script->open(file) && !script->send(Script::Start) && stopped_at(fs::path(file).filename().string(), 3, "global 'sumiu'") && e.scene().pieces.size() == 2, "do arquivo, o erro traz o nome dele");
    check(script->load("function comeco() end", "certo.lua") && !script->open(folder + "/nao-existe.lua") && stopped_at("nao-existe.lua", 0, "não consegui ler") && !script->send(Script::Start), "arquivo que não há é erro, e não derruba");
    check(script->error()->say() == "nao-existe.lua: não consegui ler o arquivo", "sem linha, a mensagem não inventa uma");
    fs::remove(file);
}

static void limits() {
    Editor e;
    const auto before = std::chrono::steady_clock::now();
    const auto script = lua_script(script_functions(e), {20'000, size_t(4) << 20});
    const auto stops = [&](const char* text, int line, const char* part) {
        const bool loaded = script->load(text, "teto.lua");
        const bool ran = loaded && script->send(Script::Start);
        const auto& w = script->error();
        return !ran && w && (line < 0 || w->line == line) && has(w->what, part) ? "" : std::string(": ") + (w ? w->say() : "não parou");
    };
    const auto stopped = [&](const char* text, int line, const char* part, const std::string& what) { const std::string wrong = stops(text, line, part); check(wrong.empty(), what + wrong); };
    stopped("function comeco()\n  while true do end\nend\n", 2, "passou de 20000 instruções numa chamada só", "laço sem fim vira erro, com a linha");
    stopped("x = 0\nwhile true do x = x + 1 end\n", 2, "instruções", "também ao carregar");
    stopped("function comeco()\n  while true do\n    pcall(function() while true do end end)\n  end\nend\n", -1, "instruções", "pcall não segura o laço");
    stopped("function comeco()\n  local outro = coroutine.wrap(function() while true do pcall(coroutine.yield) end end)\n  while true do pcall(outro) end\nend\n", -1, "instruções", "nem uma corrotina");
    stopped("function comeco()\n  local t = {}\n  while true do pcall(function() t[#t + 1] = ('x'):rep(100000) .. #t end) end\nend\n", -1, "", "nem guardar sem parar");
    stopped("function comeco()\n  local s = ('x'):rep(1e8)\nend\n", -1, "passou do teto de memória, de 4 MB", "texto grande demais bate no teto de memória");
    check(script->error() && script->error()->file == "teto.lua" && script->error()->line == 0 && script->error()->say() == "teto.lua: passou do teto de memória, de 4 MB", "e o erro que chega sem linha ainda diz o arquivo");
    stopped("function comeco()\n  return 1 + comeco()\nend\n", -1, "", "função que se chama sem parar vira erro");
    check(script->load("function passo() local x = 0 for i = 1, 3000 do x = x + i end end", "leve.lua"), "um script leve carrega");
    bool all = true;
    for (int i = 0; i < 50; i++) all = all && script->send(Script::Step);
    check(all, "o teto é por chamada: muitas chamadas leves passam");
    const auto roomy = lua_script(script_functions(e), {2'000'000'000, size_t(4) << 20});
    check(roomy->load("function comeco()\n  local t = {}\n  for i = 1, 1e9 do t[i] = ('x'):rep(1000) .. i end\nend\n", "cheio.lua") && !roomy->send(Script::Start) && has(roomy->error()->what, "teto de memória"), "guardar demais bate no teto de memória");
    check(std::chrono::steady_clock::now() - before < std::chrono::seconds(20), "e nada disso demora");
    check(e.scene().pieces.empty() && e.run("criar nome=\"Viva\"").ok, "a cena continua viva depois de tudo");
}

static void closed() {
    Editor e;
    std::vector<std::string> said;
    const auto list = script_functions(e, [&](const std::string& line) { said.push_back(line); });
    const auto script = lua_script(list);
    for (const char* name : {"io", "os", "package", "debug", "require", "dofile", "loadfile", "loadstring", "collectgarbage", "print", "string.dump"})
        check(script->load("assert(" + std::string(name) + " == nil)", "fechado.lua"), std::string("o script não tem ") + name);
    check(script->load("assert(load('return 1 + 1')() == 2)\nlocal f, why = load('\\27Lua')\nassert(f == nil and why:find('attempt to load a binary chunk'), why)\nassert(select('#', load('x =')) == 2)", "texto.lua"), "load lê texto, e recusa código já compilado" + (script->error() ? ": " + script->error()->say() : ""));
    check(!script->load("\x1bLua\x54\x00", "pronto.lua") && has(script->error()->what, "attempt to load a binary chunk"), "o próprio script também não entra já compilado");
    const char* dice = "local t = {} for i = 1, 5 do t[i] = math.random(1000) end dizer(t) local letras, nomes = {}, {} for i = 1, 26 do letras[string.char(96 + i):rep(3)] = i end for nome in pairs(letras) do nomes[#nomes + 1] = nome end dizer(nomes)";
    check(script->load(dice, "dado.lua") && lua_script(list)->load(dice, "dado.lua") && said.size() == 4 && said[0] == said[2] && said[1] == said[3] && said[0] != "[]", "o mesmo script sorteia e percorre igual toda vez");
}

// O finalizador roda com a contagem de instruções desligada, e de novo ao fechar, depois do erro: por isso não entra.
static void finalizers() {
    Editor e;
    const auto script = lua_script(script_functions(e), {20'000, size_t(4) << 20});
    const auto refused = [&](const char* text, int line) {
        const bool loaded = script->load(text, "fim.lua");
        const auto& w = script->error();
        return !loaded && w && w->file == "fim.lua" && w->line == line && has(w->what, "setmetatable: finalizador (__gc) não é aceito");
    };
    check(refused("local t = {}\nsetmetatable(t, {__gc = function() criar{nome = 'Fantasma'} end})\nerror('parou')\n", 2), "tabela com finalizador é recusada, com a linha" + (script->error() ? ": " + script->error()->say() : ""));
    check(e.scene().pieces.empty(), "e nada do script roda depois do erro, ao fechar");
    const char* usual = R"(local t = setmetatable({}, {__index = function(_, k) return k .. "!" end})
assert(t.oi == "oi!" and getmetatable(t).__index and setmetatable(t, nil) == t and getmetatable(t) == nil)
local ok, why = pcall(setmetatable, {}, {__gc = true})
assert(not ok and why:find("__gc", 1, true), why)
ok, why = pcall(setmetatable, 1, {})
assert(not ok and why:find("bad argument #1 to 'setmetatable'", 1, true), why)
assert(not pcall(setmetatable, {}) and not pcall(setmetatable, setmetatable({}, {__metatable = 1}), {}))
)";
    check(script->load(usual, "meta.lua"), "o resto do setmetatable continua igual, e pcall segura a recusa" + (script->error() ? ": " + script->error()->say() : ""));
    const auto before = std::chrono::steady_clock::now();
    check(refused("function comeco() end\nsetmetatable({}, {__gc = function() while true do end end})\n", 2) && !script->send(Script::Start), "finalizador com laço sem fim também");
    check(script->load("function comeco()\n  local x <close> = setmetatable({}, {__close = function() while true do end end})\nend\n", "fecha.lua") && !script->send(Script::Start) && has(script->error()->what, "instruções"), "o __close roda dentro da chamada, e o teto de instruções vale nele");
    check(script->load("x = 1", "leve.lua") && std::chrono::steady_clock::now() - before < std::chrono::seconds(10), "e nada trava: nem na coleta, nem ao fechar");
}

// A lista é uma só: o Lua nasce dela, e outra linguagem a usa sem passar pelo Lua.
static void one_list(const std::string& folder) {
    Editor e;
    e.teach(Command{"curar", "Enche a vida.", {{"peca", "a peça", Rule::OnePiece}}, [](Change& c, const Arguments& a) { c.edit(*a.at("peca").as<std::string>()).fields.insert_or_assign("vida.resto", 10); return std::string(); }});
    std::vector<ScriptFunction> list = script_functions(e);
    list.push_back({"dobro", "Dobra um número.", {{"numero", "o número", Rule::Number}}, "o dobro", [](const Arguments& a) { return ScriptReply{Value(*a.at("numero").as<double>() * 2), ""}; }});
    std::set<std::string> names;
    std::string every;
    for (const ScriptFunction& f : list) {
        check(names.insert(f.name).second && !f.about.empty() && f.run, "cada função da lista tem um nome só dela e diz o que faz: " + f.name);
        every += "assert(type(" + f.name + ") == 'function', '" + f.name + "')\n";
    }
    for (const Command& c : e.commands()) check(names.contains(c.name), "todo comando está na lista, também o do jogo: " + c.name);
    const auto find = [&](const std::string& name) -> const ScriptFunction& { return *std::find_if(list.begin(), list.end(), [&](const ScriptFunction& f) { return f.name == name; }); };
    ScriptReply reply = find("criar").run({{"nome", "Direto"}, {"numero", "direto"}});
    check(reply.wrong.empty() && reply.gives == Value("direto") && e.scene().pieces.contains("direto"), "sem linguagem nenhuma, a lista já cria a peça");
    reply = find("ler").run({{"peca", "direto"}, {"campo", "nome"}});
    check(reply.wrong.empty() && reply.gives == Value("Direto"), "e responde");
    check(find("ler").run({{"peca", "sofa"}, {"campo", "nome"}}).wrong == "ler: peca: não há peça sofa" && find("mover").run({{"peca", "direto"}}).wrong.starts_with("mover: falta em"), "com os mesmos limites");
    const auto script = lua_script(list);
    check(script->load(every + "assert(dobro(21) == 42 and achar('Direto') == 'direto')\ncurar('direto')\nassert(ler('direto', 'vida.resto') == 10)", "lista.lua"), "o Lua tem cada função da lista, e só por estar nela" + (script->error() ? ": " + script->error()->say() : ""));

    const auto guide = load_file(folder + "/../../docs/scripts.md");
    const std::string page(guide.begin(), guide.end());
    const Editor plain;
    Editor other;
    for (const ScriptFunction& f : script_functions(other)) {
        if (std::any_of(plain.commands().begin(), plain.commands().end(), [&](const Command& c) { return c.name == f.name; })) continue;  // os comandos estão em docs/comandos.md
        const size_t at = page.find("| `" + f.name + "` |");
        const std::string row = at == std::string::npos ? "" : page.substr(at, page.find('\n', at) - at);
        check(!row.empty(), "o guia conta a função " + f.name);
        for (const Rule& r : f.rules) check(has(row, "`" + r.name + "`"), "e o argumento " + r.name);
    }
    std::string example;
    for (const uint8_t c : load_file(folder + "/caixa.lua")) example += char(c);
    example.erase(0, example.find('\n') + 1);                 // sem a linha da licença
    check(!example.empty() && has(page, example), "o exemplo do guia é o script que este teste roda");
}

// Só um arquivo nosso conhece o Lua. O resto do projeto é conferido por ferramentas/conferir.py; aqui, os vizinhos dele.
static void hidden(const fs::path& core) {
    std::set<std::string> lua;
    for (const auto& entry : fs::directory_iterator(core / "externos/lua")) lua.insert(entry.path().filename().string());
    check(lua.contains("lua.h") && lua.contains("lvm.c"), "o Lua está em nucleo/externos/lua");
    int seen = 0;
    for (const char* part : {"src", "include", "tools"}) for (const auto& entry : fs::recursive_directory_iterator(core / part)) {
        if (!entry.is_regular_file()) continue;
        std::ifstream in(entry.path());
        bool uses = false;
        for (std::string line; std::getline(in, line);) {
            const size_t hash = line.find_first_not_of(" \t"), word = hash == line.npos || line[hash] != '#' ? line.npos : line.find("include", hash);
            const size_t from = word == line.npos ? line.npos : line.find_first_of("<\"", word), to = from == line.npos ? line.npos : line.find_first_of(">\"", from + 1);
            if (to != line.npos && lua.contains(fs::path(line.substr(from + 1, to - from - 1)).filename().string())) uses = true;
        }
        seen++;
        check(uses == (entry.path().filename() == "lua.cpp"), entry.path().filename().string() + (uses ? " inclui o Lua: só nucleo/src/lua.cpp pode" : " devia ser quem inclui o Lua"));
    }
    check(seen > 8, "e os arquivos do núcleo foram olhados");
}

// O Lua não deixa nome nenhum para fora da biblioteca: o The Forge traz outro, e os dois entram no mesmo programa.
static void unseen(const std::string& library) {
    FILE* names = popen(("nm -gC --defined-only '" + library + "'").c_str(), "r");
    int seen = 0, loose = 0;
    bool ours = false;
    char line[4096];
    while (names && fgets(line, sizeof line, names)) {
        const std::string text = line;                      // 0000000000000000 T nome(argumentos)
        if (text.size() < 20 || text[16] != ' ' || text[18] != ' ') continue;
        seen++, ours = ours || text.compare(19, 19, "atelie::lua_script(") == 0;
        if (text.compare(19, 3, "lua") == 0) loose++, printf("     %s", line);
    }
    check(names && pclose(names) == 0 && seen > 5 && ours, "nm leu os nomes da biblioteca");
    check(loose == 0, "o Lua não deixa nome para fora: " + std::to_string(loose) + " apareceram");
}

// Uma função que o script chamou tenta avisar e recarregar esse mesmo script: as duas são recusadas, e nada cai.
static void reenters() {
    Editor e;
    std::unique_ptr<Script> script;
    int refused = 0;
    auto list = script_functions(e);
    list.push_back({"de_novo", "Avisa quem está rodando.", {}, "", [&](const Arguments&) { refused += !script->send("ouve"); return ScriptReply{}; }});
    list.push_back({"recarrega", "Recarrega quem está rodando.", {}, "", [&](const Arguments&) { refused += !script->load("x = 1", "outro.lua"); return ScriptReply{}; }});
    script = lua_script(list, {.steps = 100000});
    check(script->load("recarrega()\nfunction comeco()\n  de_novo()\n  coroutine.wrap(function() de_novo() end)()\n  recarrega()\n  criar{nome = 'Depois'}\nend\nfunction ouve() error('caiu') end\nfunction laco() for i = 1, 200000 do de_novo() end end\n", "volta.lua") && refused == 1, "ao carregar, recarregar por dentro é recusado");
    check(script->send(Script::Start) && refused == 4 && !script->error() && e.scene().pieces.size() == 1, "a chamada por cima da outra é recusada, e a de fora segue até o fim");
    check(!script->send("laco") && script->error() && has(script->error()->what, "passou de 100000 instruções"), "e ela não devolve o teto de instruções cheio à de fora");
    check(script->load("function ouve() criar{nome = 'Ouviu'} end", "volta.lua") && script->send("ouve") && e.scene().pieces.size() == 2, "depois que a de fora volta, avisar e recarregar funcionam como antes");
}

int main(int argc, char** argv) {
    if (argc != 4) return 2;
    const std::string folder = argv[1];
    behaves(folder), talks(), cards(folder), inside(folder), fails(folder), limits(), reenters(), finalizers(), closed(), one_list(folder), hidden(argv[2]), unseen(argv[3]);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
