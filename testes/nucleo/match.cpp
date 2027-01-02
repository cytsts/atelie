// SPDX-License-Identifier: MIT
// A partida que se repete: os sorteios, o relógio do jogo e a conta longa, que roda ao lado sem segurar o quadro.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

#include "atelie/image.h"
#include "atelie/match.h"

using namespace atelie;
using Time = std::chrono::steady_clock;
using Said = std::vector<std::string>;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, const std::string& part) { return text.find(part) != text.npos; }
static double since(Time::time_point t) { return std::chrono::duration<double>(Time::now() - t).count(); }

// Um jogo inteiro, sem tela: a cena, a partida, o script e o que ele disse.
struct Game {
    explicit Game(uint64_t seed = 2027, ScriptLimits limits = {.wait = true}) : match(seed) {
        auto list = script_functions(editor, [this](const std::string& line) { said.push_back(line); });
        for (ScriptFunction& f : match_functions(match)) list.push_back(std::move(f));
        script = lua_script(list, limits);
    }
    bool load(const std::string& text) { return script->load(text, "jogo.lua"); }
    bool step() { match.clock.step(1 / 60.); return script->send(Script::Step, {1 / 60.}); }
    std::string wrong() const { return script->error() ? ": " + script->error()->say() : ""; }

    Editor editor;
    Match match;
    Said said;
    std::unique_ptr<Script> script;
};

static void dice() {
    Dice known{1234567};                                    // a sequência publicada do SplitMix64
    check(known.next() == 6457827717110365317u && known.next() == 3203168211198807973u && known.next() == 9817491932198370423u, "o sorteio é o SplitMix64, conta por conta");
    // Estes números foram feitos por outro programa, em Python, só com o que o guia conta.
    const char* rolls = "local t = {} for i = 1, 10 do t[i] = sortear(1, 6) end dizer(t)\nt = {} for i = 1, 10 do t[i] = sortear{de = 1, ate = 6, sorteio = 'cartas'} end dizer(t)";
    Game a, b, other(2028);
    check(a.load(rolls) && a.said == Said{"[1, 3, 2, 3, 2, 5, 2, 5, 4, 6]", "[1, 5, 6, 6, 4, 2, 6, 1, 1, 3]"}, "a semente 2027 dá sempre estes números, em qualquer máquina" + a.wrong());
    check(b.load(rolls) && b.said == a.said && other.load(rolls) && other.said != a.said, "a mesma semente repete, e outra semente muda");
    Game mixed;
    check(mixed.load("local t = {} for i = 1, 10 do sortear(1, 52, 'cartas') t[i] = sortear(1, 6) end dizer(t)") && mixed.said.at(0) == a.said[0], "tirar de um sorteio não mexe no outro");
    Game again;
    check(again.load("local function tres() return sortear(1, 1000000) .. ' ' .. sortear(1, 1000000, 'b') end\nlocal antes = tres()\nassert(tres() ~= antes)\nsemear(2027)\nassert(tres() == antes)"), "semear recomeça todos" + again.wrong());
    Game deck;
    check(deck.load("local antes = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10}\ndizer(embaralhar(antes))\nassert(antes[1] == 1 and antes[10] == 10 and #embaralhar({}) == 0)\nlocal s = embaralhar({'a', 'b', 'c'}, 'letras')\ntable.sort(s)\nassert(table.concat(s) == 'abc')")
        && deck.said == Said{"[1, 3, 4, 10, 5, 2, 8, 6, 9, 7]"}, "embaralhar devolve outra lista, com tudo dentro e na ordem da semente" + deck.wrong());
    int count[6] = {};
    Dice fair{1};
    for (int i = 0; i < 60'000; i++) count[fair.between(0, 5)]++;
    check(std::all_of(count, count + 6, [](int n) { return n > 9'600 && n < 10'400; }), "cada lado do dado sai perto de um sexto das vezes");
    int low = 0;
    for (int i = 0; i < 30'000; i++) low += fair.between(0, int64_t(3) << 61) < (int64_t(1) << 61);  // só com o resto da divisão, seria 3 em 8, e não 1 em 3
    check(low > 9'600 && low < 10'400, "e num intervalo enorme os primeiros não saem mais que os outros: " + std::to_string(low));
    Game wrong;
    check(wrong.load(R"(local function recusa(parte, ...) local ok, why = pcall(...) assert(not ok and why:find(parte, 1, true), tostring(why)) end
recusa("sortear: de é maior que ate", sortear, 6, 1)
recusa("sortear: falta ate", sortear, 6)
recusa("sortear: de: é um número inteiro", sortear, 1.5, 6)
recusa("embaralhar: lista: é uma lista", embaralhar, 3)
recusa("semear: semente: -1 passa do limite", semear, -1)
assert(sortear(7, 7) == 7 and math.type(sortear(1, 6)) == "integer")
recusa("sortear: sorteio: já há 256", function() for i = 1, 300 do sortear(1, 6, "s" .. i) end end))"), "o que não serve é recusado, com o motivo" + wrong.wrong());
}

static void game_clock() {
    Game g;
    check(g.load("function passo() dizer(relogio()) end"), "o script do relógio carrega");
    for (int i = 0; i < 600; i++) g.match.clock.step(1 / 60.);
    check(std::fabs(g.match.clock.seconds() - 10) < 1e-6, "seiscentos passos dão dez segundos");
    g.match.clock = {};
    g.match.clock.step(.5), g.script->send(Script::Step);
    g.match.clock.paused = true;
    g.match.clock.step(5), g.script->send(Script::Step);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    g.match.clock.paused = false;
    g.match.clock.step(.25), g.script->send(Script::Step);
    check(g.said == Said{"0.5", "0.5", "0.75"}, "o relógio para com o jogo, e não vê a hora da máquina");
}

// Passa por todo tipo de valor, ida e volta, e o que não é valor é recusado.
static void carries() {
    Game g;
    const char* text = R"(local visto = 0
function espelho(t)
  visto = visto + 1
  assert(t.casas[1][2] == "torre" and t[3.5] == true and t[true] == -1 and #t.vazio == 0 and math.type(t.um) == "integer" and math.type(t.meio) == "float")
  t.visto, t.casas[1][2] = visto, "mudou"
  return t
end
function nada() end
function funcao() return {lance = {print = function() end}} end
function comeco()
  local t = {casas = {{"peão", "torre"}}, [3.5] = true, [true] = -1, vazio = {}, um = 1, meio = 1.0}
  local function volta(r, erro) assert(not erro, erro) assert(r.casas[1][2] == "mudou" and r.visto == 1 and math.type(r.meio) == "float") dizer("voltou") end
  pensar("espelho", t, volta)
  pensar("espelho", t, volta)                                -- o Lua da conta nasce de novo: a primeira não deixou rastro
  assert(t.casas[1][2] == "torre" and visto == 0)
  pensar("nada", nil, function(r, erro) assert(r == nil and erro == nil) dizer("nada") end)
  pensar("funcao", nil, function(r, erro) dizer(tostring(r) .. " " .. erro) end)
end)";
    check(g.load(text) && g.script->send(Script::Start) && g.said.empty(), "pensar não espera" + g.wrong());
    check(g.step() && g.said == Said{"voltou", "voltou", "nada", "nil jogo.lua: funcao: resultado.lance.print: só passam valores: sim ou não, número, texto e tabela deles"}, "a tabela vai e volta copiada, na ordem em que foi pedida" + g.wrong() + (g.said.empty() ? "" : " " + g.said.back()));
    Game wrong;
    check(wrong.load(R"(function soma(x) return x end
local function escondida() end
local function recusa(parte, ...) local ok, why = pcall(pensar, ...) assert(not ok and why:find(parte, 1, true), tostring(why)) end
local function fim() end
local volta = {} volta.eu = volta
recusa("pensar: entrada.f: só passam valores", "soma", {f = fim}, fim)
recusa("pensar: entrada[2]: só passam valores", "soma", {1, fim}, fim)
recusa("uma que contém ela mesma", "soma", volta, fim)
recusa("a chave de uma tabela", "soma", {[{}] = 1}, fim)
recusa("não tem a função escondida", "escondida", 1, fim)
recusa("não tem a função type", "type", 1, fim)
recusa("depois: falta a função", "soma", 1)
recusa("contas: vai de 1000 a", "soma", 1, fim, 10)
local dobra = {1} for i = 1, 40 do dobra = {dobra, dobra} end
recusa("é grande demais", "soma", dobra, fim)
for i = 1, 16 do pensar("soma", i, fim) end
recusa("já há 16 contas esperando", "soma", 1, fim))"), "o que não passa é recusado na hora, e diz onde está" + wrong.wrong());
}

static void fails() {
    Game g;
    const char* text = R"(function torta(t)
  return t.x.y
end
function cena() criar{nome = "Fantasma"} end
function outra() pensar("torta", 1, function() end) end
function arquivo()
  for _, nome in ipairs{"io", "os", "package", "debug", "require", "dofile", "loadfile", "print"} do assert(_G[nome] == nil, nome) end
  return "fechado"
end
function laco() while true do pcall(function() while true do end end) end end
function bicho() return ficha("heroi", "ana", "vida") end
function bichos() return fichas("heroi") end
function comeco()
  local function volta(r, erro) dizer(erro or r) end
  pensar("torta", {}, volta)
  pensar("cena", nil, volta)
  pensar("outra", nil, volta)
  pensar("arquivo", nil, volta)
  pensar("laco", nil, volta, 50000)
  pensar("bicho", nil, volta)
  pensar("bichos", nil, volta)
end)";
    check(g.load(text) && g.script->send(Script::Start) && g.step() && g.said.size() == 7, "erro na conta não para o jogo" + g.wrong());
    if (g.said.size() != 7) return;
    check(g.said[0].starts_with("jogo.lua, linha 2: attempt to index a nil value"), "ele chega ao script com a linha: " + g.said[0]);
    check(g.said[1].starts_with("jogo.lua, linha 4: criar: a conta ao lado não alcança a cena") && g.editor.scene().pieces.empty(), "a conta não alcança a cena: " + g.said[1]);
    check(has(g.said[2], "uma conta ao lado não pede outra"), "nem pede outra: " + g.said[2]);
    check(g.said[3] == "fechado", "nem arquivo, programa ou rede: " + g.said[3]);
    check(has(g.said[5], "ficha: a conta ao lado não alcança") && has(g.said[6], "fichas: a conta ao lado não alcança"), "nem as fichas do jogo: " + g.said[5] + "; " + g.said[6]);
    check(has(g.said[4], "passou de 50000 instruções"), "e para no teto de contas: " + g.said[4]);
    Game wide;                                              // onde o valor está só se escreve na recusa: fazer a cada um copiaria a chave cem mil vezes
    const auto from = Time::now();
    check(wide.load("function f() end function comeco() local t = {} for i = 1, 90000 do t[i] = i end t[90001] = f local grande = {} grande[('x'):rep(3000000)] = {t} pensar('f', grande, f) end") && !wide.script->send(Script::Start) && has(wide.wrong(), "pensar: entrada." + std::string(60, 'x') + "...[1][90001]: só passam valores") && since(from) < 3, "chave enorme sobre uma tabela grande não trava o quadro" + wide.wrong());
    Game loud;
    check(loud.load("function f() end function comeco() pensar('f', 1, function() error('aqui') end) end") && loud.script->send(Script::Start) && !loud.step() && loud.script->error()->what == "aqui" && loud.script->error()->line == 1, "erro em quem recebe o resultado para o script, como qualquer outro");
}

// Pensa por número de contas: o mesmo em toda rodada, mesmo com a máquina ocupada, e mesmo num script que ordena e sorteia.
static void counts() {
    const char* text = R"(function pensa(t)
  semear(t.semente)
  local melhor, voltas, chamadas = 0, 0, 0
  math.randomseed()
  while restam() > 500000 do                                -- o resto fica para a lista de baixo
    local lances = embaralhar{5, 3, 8, 1, 9, 2}
    melhor = math.max(melhor, lances[1] * sortear(1, 1000) + math.random(1000))
    voltas = voltas + 1
  end
  local ruim = {}                                            -- uma lista que o table.sort reparte mal: o Lua puro a desempata pela hora
  for i = 1, 3000 do ruim[i] = i * 7919 % 3001 + 10 end
  ruim[1], ruim[1500], ruim[3000] = 1, 2, 3
  table.sort(ruim, function(a, b) chamadas = chamadas + 1 return a < b end)
  return voltas .. " " .. melhor .. " " .. chamadas
end
function comeco()
  local function volta(r, erro) dizer(erro or r) end
  for i = 1, 6 do pensar("pensa", {semente = 7}, volta, 700000) end
  pensar("pensa", {semente = 8}, volta, 700000)
  pensar("pensa", {semente = 7}, volta, 1200000)
end)";
    const auto run = [&](uint64_t seed) {
        Game g(seed, {.wait = true});
        check(g.load(text) && g.script->send(Script::Start) && g.step() && g.said.size() == 8, "as contas terminam" + g.wrong());
        g.said.resize(8);
        return g.said;
    };
    std::atomic<bool> stop = false;
    const Said calm = run(1);
    std::thread noise([&] { while (!stop) {} });
    const Said busy = run(2);
    stop = true, noise.join();
    check(!has(calm[0], "jogo.lua") && std::all_of(calm.begin(), calm.begin() + 6, [&](const std::string& s) { return s == calm[0]; }), "a mesma entrada dá o mesmo resultado, e as mesmas voltas: " + calm[0]);
    check(calm == busy, "também noutra partida, com a máquina ocupada: " + busy[0]);
    check(calm[6] != calm[0], "outra semente na entrada muda o sorteio da conta");
    check(std::atoi(calm[7].c_str()) > 2 * std::atoi(calm[0].c_str()), "e com mais contas ela pensa mais: " + calm[7]);
}

static void cancels() {
    Game g(1, {});
    const char* text = R"(local primeira
function eterna() while true do end end
function rapida() return "rápida" end
function comeco()
  primeira = pensar("eterna", nil, function() dizer("não devia chegar") end, 1000000000000)
  pensar("rapida", nil, dizer and function(r) dizer(r) end)
end
function desiste() assert(cancelar(primeira) == true and cancelar(primeira) == false and cancelar(99) == false) end)";
    check(g.load(text) && g.script->send(Script::Start), "a conta sem fim começa" + g.wrong());
    for (int i = 0; i < 5; i++) std::this_thread::sleep_for(std::chrono::milliseconds(4)), g.step();
    check(g.said.empty(), "uma conta por vez: a segunda espera");
    check(g.script->send("desiste"), "cancelar diz se ainda dava tempo" + g.wrong());
    for (const auto from = Time::now(); g.said.empty() && since(from) < 10;) std::this_thread::sleep_for(std::chrono::milliseconds(4)), g.step();
    check(g.said == Said{"rápida"}, "a cancelada para, não chega, e a próxima anda");
    check(g.script->send(Script::Start), "outra conta sem fim");
    const auto from = Time::now();
    check(g.load("x = 1") && since(from) < 2, "carregar de novo para a conta que estava rodando");
    check(g.load(text) && g.script->send(Script::Start), "e mais uma");
    const auto closing = Time::now();
    g.script.reset();
    check(since(closing) < 2, "fechar também");
}

// O "pronto quando": uma conta de três segundos ao lado, e o jogo a 60 quadros por segundo.
static void smooth() {
    const char* text = R"(function longa() local x = 0 while restam() > 2000 do for i = 1, 200 do x = x + i end end return x end
function mede(contas) pensar("longa", nil, function(r, erro) dizer(erro or "pronta") end, math.floor(contas)) end)";
    Game g(1, {});
    check(g.load(text), "o script da conta longa carrega" + g.wrong());
    const auto count = [&](double steps, double& seconds, int& frames, int& late) {
        g.said.clear(), frames = late = 0;
        const auto from = Time::now();
        check(g.script->send("mede", {steps}), "a conta é pedida" + g.wrong());
        while (g.said.empty() && since(from) < 60) {
            const auto frame = Time::now();
            if (!g.step()) break;
            late += since(frame) > 1 / 60., frames++;
            std::this_thread::sleep_until(frame + std::chrono::microseconds(16'667));
        }
        seconds = since(from);
        return g.said == Said{"pronta"};
    };
    double seconds = 0;
    int frames = 0, late = 0;
    check(count(1e8, seconds, frames, late), "uma conta curta, para medir a máquina" + g.wrong());
    const double steps = 1e8 * 3.6 / seconds;               // o número de contas que aqui leva mais de três segundos
    check(count(steps, seconds, frames, late), "a conta longa chega" + g.wrong());
    printf("conta de %.0f milhões de instruções: %.2f s ao lado, %d quadros, %d atrasados\n", steps / 1e6, seconds, frames, late);
    check(seconds > 2.5 && frames > seconds * 50, "o jogo continua a 60 quadros por segundo enquanto ela roda: " + std::to_string(frames) + " quadros em " + std::to_string(seconds) + " s");
    check(late <= 2, "e nenhum quadro espera por ela");     // dois de folga: outro programa pode tomar a vez deste por um instante
}

static void guide(const std::string& folder) {
    const auto bytes = load_file(folder + "/../../docs/sorteio-e-conta-longa.md");
    const std::string page(bytes.begin(), bytes.end());
    Match match;
    std::vector<std::string> names{"pensar", "cancelar", "restam"};
    for (const ScriptFunction& f : match_functions(match)) {
        names.push_back(f.name);
        const size_t at = page.find("| `" + f.name + "` |");
        const std::string row = at == page.npos ? "" : page.substr(at, page.find('\n', at) - at);
        for (const Rule& r : f.rules) check(has(row, "`" + r.name + "`"), "o guia conta o argumento " + r.name + " de " + f.name);
    }
    check(has(page, "`ficha` e `fichas` não valem na conta"), "o guia conta que a conta não alcança as fichas");
    for (const std::string& name : names) check(has(page, "| `" + name + "` |"), "o guia conta a função " + name);
    std::string example;
    for (const uint8_t c : load_file(folder + "/palitos.lua")) example += char(c);
    example.erase(0, example.find('\n') + 1);               // sem a linha da licença
    check(has(page, example), "o exemplo do guia é o script que este teste roda");
    Game g;
    check(g.script->open(folder + "/palitos.lua") && g.script->send(Script::Start) && g.script->send("vez_da_maquina") && g.step() && g.said.size() == 1 && g.said[0].starts_with("tirei ") && g.said[0].ends_with("sobram 12"), "e a máquina dele joga bem: " + (g.said.empty() ? g.wrong() : g.said[0]));
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    dice(), game_clock(), carries(), fails(), counts(), cancels(), smooth(), guide(argv[1]);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
