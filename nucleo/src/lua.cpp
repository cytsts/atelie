// SPDX-License-Identifier: MIT
// O único arquivo que conhece o Lua. Para trocar de linguagem, escreve-se outro como este, com a mesma lista de funções.
//
// O Lua inteiro é compilado aqui dentro, sem nenhum nome que apareça para fora: o The Forge traz outro Lua, mais velho, e os dois
// se chocariam na hora de ligar o programa. Compilado como C++, o erro do Lua é uma exceção, e os nossos destrutores rodam.
#include "atelie/script.h"

#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <tuple>

#include "atelie/data.h"
#include "atelie/match.h"
#include "atelie/script_debug.h"
#include "reader.h"

#define LUA_CORE
#define LUA_LIB
#define ltable_c
#define lvm_c
#include <luaconf.h>
#undef LUA_IDSIZE
#define LUA_IDSIZE 256                                      // o caminho do arquivo sai inteiro no erro: com os 60 do Lua, o de uma pasta funda vinha cortado
#undef LUA_API
#undef LUALIB_API
#undef LUAMOD_API
#undef LUAI_FUNC
#undef LUAI_DDEC
#undef LUAI_DDEF
#define LUA_API static
#define LUALIB_API static
#define LUAMOD_API static
#define LUAI_FUNC static
#define LUAI_DDEC(def)
#define LUAI_DDEF static
#define lua_ident atelie_lua_ident                          // o único nome que o Lua não deixa esconder
#define luai_makeseed(L) 20261231u                          // sem sorteio ao nascer: o mesmo script percorre uma tabela na mesma ordem toda vez
#define l_randomizePivot() (~0u)                            // o table.sort do Lua desempata pela hora da máquina: aqui, sempre igual
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>

static int luaB_setmetatable(lua_State* L);                 // as do Lua, que está lá no fim do arquivo
static int luaB_pcall(lua_State* L);
static int luaB_xpcall(lua_State* L);

namespace atelie {
namespace {
constexpr int Every = 1000;                                 // de quantas em quantas instruções o teto é conferido
constexpr size_t Waiting = 16;                              // quantas contas ao lado um script pode ter pedido ao mesmo tempo
constexpr lua_Integer Longest = 1'000'000'000'000;          // o maior teto que uma conta ao lado pode pedir
constexpr size_t LongestPath = 200;                         // de um arquivo que o script inclui ou lê: menor que LUA_IDSIZE
constexpr size_t MostText = size_t(1) << 20;                // bytes de um texto que o script lê
constexpr const char* Included = "atelie.incluidos";        // onde o Lua guarda o que cada arquivo incluído devolveu
struct Aside;

// Os textos do projeto que o script incluiu ou leu. Cada arquivo é lido uma vez: a conta ao lado usa as mesmas regras que o jogo, mesmo que o arquivo mude no disco.
struct Shelf {
    Shelf(const ScriptFiles& f, size_t r) : from(f), room(r) {}
    const std::string* take(const std::string& file, std::string& why, size_t most = SIZE_MAX) {  // o texto fica no lugar enquanto a estante existir
        const std::lock_guard lock(door);
        const auto fits = [&](const std::string& s) { if (s.size() > most) why = "passa de " + std::to_string(most >> 20) + " MB"; return s.size() <= most; };
        if (const auto i = texts.find(file); i != texts.end()) return fits(i->second) ? &i->second : nullptr;
        std::optional<std::string> text;
        try { if (from) text = from(file, why); else why = "aqui não há pasta de projeto de onde ler"; } catch (const std::exception& e) { why = e.what(); }
        if (!text || !fits(*text)) return nullptr;              // o recusado não gasta o teto de memória
        if (text->size() > room) { why = "os arquivos do projeto que ele usa passam do teto de memória do script"; return nullptr; }
        room -= text->size();
        return &texts.emplace(file, std::move(*text)).first->second;
    }
    const ScriptFiles from;
    size_t room;
    std::mutex door;
    std::map<std::string, std::string> texts;
};

struct Machine final : Script {
    Machine(std::vector<ScriptFunction> f, ScriptLimits l, ScriptFiles from);
    ~Machine() override;
    bool load(std::string_view text, const std::string& file) override;
    bool send(std::string_view event, const std::vector<Value>& with) override;
    bool hears(std::string_view event) override;
    ScriptReply call(std::string_view function, const std::string& with) override;
    bool guarded(lua_CFunction work, void* job);
    ScriptError blame();                                    // o erro que está no alto da pilha, com o lugar
    bool receive();                                         // entrega ao script as contas ao lado que ficaram prontas
    void close();

    std::vector<ScriptFunction> functions;
    ScriptLimits limits;
    ScriptFiles files;                                      // quem lê o que o script inclui
    std::shared_ptr<Shelf> shelf;                           // o que já foi lido; a conta ao lado usa a do jogo
    std::vector<std::string> including;                     // os que estão rodando agora, cada um incluído pelo de antes
    bool full = false;                                      // um pedaço do evento parou por falta de memória
    lua_State* state = nullptr;
    bool busy = false;                                      // há uma chamada na pilha deste Lua: outra por cima dela não entra
    long left = 0;                                          // instruções que ainda cabem nesta chamada
    size_t used = 0;                                        // bytes que o script guarda agora
    std::string loaded;                                     // o nome que `load` recebeu: vale para o erro que chega sem arquivo, como o do teto de memória
    std::string file;                                       // onde o erro aconteceu, quando a mensagem não diz
    int line = 0;
    std::string source;                                     // o texto do script: a conta ao lado o carrega de novo, no Lua dela
    std::unique_ptr<Aside> aside;                           // as contas ao lado; só existe depois da primeira
    int asked = 0;                                          // o número da última conta pedida
    ScriptPlace at() const override;
    void debug(ScriptDebugger* d) override { debugger = d; }
    void walk(lua_State* L, ScriptGo how);                  // como seguir depois de parado em `L`
    bool arrived(lua_State* L);                             // o passo que se pediu acaba aqui
    lua_State* here = nullptr;                              // quem chamou a função do motor que está rodando: a do jogo, ou uma corrotina
    ScriptDebugger* debugger = nullptr;
    bool looking = false;                                   // o script está parado, e o que roda é uma conta do depurador
    struct { ScriptGo how = ScriptGo::On; lua_State* from = nullptr; int depth = 0, kept = LUA_NOREF; } going;
    std::string told;                                       // o último erro em que se parou nesta chamada: o mesmo, passado adiante, não para de novo
    const std::atomic<bool>* stop = nullptr;                // só na máquina que faz a conta ao lado: alguém cancelou
};
struct Source { std::string_view text; std::string name; };
struct Event { std::string_view name; const std::vector<Value>& with; };

Machine& machine(lua_State* L) { void* m = nullptr; lua_getallocf(L, &m); return *static_cast<Machine*>(m); }

// Toda a memória do Lua passa por aqui, e por isso tem teto.
void* allot(void* m, void* block, size_t old, size_t now) {
    Machine& self = *static_cast<Machine*>(m);
    if (!block) old = 0;                                    // sem bloco, `old` diz o que vai nascer, e não um tamanho
    if (!now) { std::free(block), self.used -= old; return nullptr; }
    if (now > old && self.used - old + now > self.limits.memory) return nullptr;
    void* fresh = std::realloc(block, now);
    if (fresh) self.used = self.used - old + now;
    return fresh;
}

// O Lua chama a cada `Every` instruções. Estourou o teto: vira erro do script, na linha em que ele estava.
void count(lua_State* L, lua_Debug* at) {
    Machine& self = machine(L);
    if (self.stop && *self.stop) self.left = 0;
    if (self.left > 0) {
        if (lua_gethookcount(L) != Every) lua_sethook(L, lua_gethook(L), lua_gethookmask(L), Every);  // uma corrotina que sobrou de uma chamada estourada
        if ((self.left -= Every) > 0) return;
    }
    lua_sethook(L, lua_gethook(L), lua_gethookmask(L), 1);  // daqui em diante cada instrução para de novo: um pcall do script não segura o laço
    lua_getinfo(L, "Sl", at);
    lua_pushfstring(L, "%s:%d: passou de %I instruções numa chamada só: há um laço sem fim?", at->short_src, at->currentline, static_cast<long long>(self.limits.steps));
    lua_error(L);
}

// Guarda a linha do script em que o erro aconteceu, para a mensagem que não a traz.
int where(lua_State* L) {
    Machine& self = machine(L);
    lua_Debug at;
    for (int level = 0; lua_getstack(L, level, &at); level++)
        if (lua_getinfo(L, "Sl", &at) && at.currentline > 0) { self.file = at.short_src, self.line = at.currentline; break; }
    return 1;                                               // o erro segue como veio
}

void push_number(lua_State* L, double n) {                  // 3 e não 3.0, para o texto que o script montar com ele
    if (n == std::floor(n) && std::fabs(n) < 9e15) lua_pushinteger(L, lua_Integer(n)); else lua_pushnumber(L, n);
}
void push(lua_State* L, const Value& v) {
    if (const auto* yes = v.as<bool>()) lua_pushboolean(L, *yes);
    else if (const auto* n = v.as<double>()) push_number(L, *n);
    else if (const auto* t = v.as<std::string>()) lua_pushlstring(L, t->data(), t->size());
    else if (const auto* numbers = v.as<Value::Numbers>()) {
        lua_createtable(L, int(numbers->size()), 0);
        for (size_t i = 0; i < numbers->size(); i++) push_number(L, (*numbers)[i]), lua_rawseti(L, -2, lua_Integer(i + 1));
    } else if (const auto* texts = v.as<Value::Texts>()) {
        lua_createtable(L, int(texts->size()), 0);
        for (size_t i = 0; i < texts->size(); i++) lua_pushlstring(L, (*texts)[i].data(), (*texts)[i].size()), lua_rawseti(L, -2, lua_Integer(i + 1));
    }
}
// O que cabe num campo: sim ou não, número, texto, e tabela só de números ou só de textos. O resto não passa.
// Tabela com chave fora de 1 até o tamanho, como {x = 1}, não é lista: `odd` diz a chave, em vez de ela sumir sem aviso.
std::optional<Value> pull(lua_State* L, int at, std::string& odd) {
    at = lua_absindex(L, at);
    const auto text = [&](int i) { size_t size = 0; const char* t = lua_tolstring(L, i, &size); return std::string(t, size); };
    switch (lua_type(L, at)) {
    case LUA_TBOOLEAN: return Value(bool(lua_toboolean(L, at)));
    case LUA_TNUMBER: return Value(double(lua_tonumber(L, at)));
    case LUA_TSTRING: return Value(text(at));
    case LUA_TTABLE: {
        const size_t size = size_t(lua_rawlen(L, at));
        for (lua_pushnil(L); lua_next(L, at); lua_pop(L, 1)) {
            if (lua_isinteger(L, -2) && lua_tointeger(L, -2) >= 1 && lua_Unsigned(lua_tointeger(L, -2)) <= size) continue;
            lua_pushvalue(L, -2);                           // numa cópia: virar texto a própria chave atrapalharia o `lua_next`
            odd = lua_type(L, -1) == LUA_TSTRING ? '"' + text(-1) + '"' : lua_type(L, -1) == LUA_TNUMBER ? text(-1) : std::string("do tipo ") + luaL_typename(L, -1);
            lua_pop(L, 3);
            return std::nullopt;
        }
        Value::Numbers numbers;
        Value::Texts texts;
        for (size_t i = 1; i <= size; i++) {
            const int kind = lua_rawgeti(L, at, lua_Integer(i));
            if (kind == LUA_TNUMBER) numbers.push_back(double(lua_tonumber(L, -1)));
            else if (kind == LUA_TSTRING) texts.push_back(text(-1));
            lua_pop(L, 1);
        }
        if (numbers.size() == size) return Value(std::move(numbers));
        if (texts.size() == size) return Value(std::move(texts));
    }
    }
    return std::nullopt;
}

// As tabelas em volta do valor que está sendo copiado, da de dentro para a de fora. `key` é a chave de onde ele está em `table`.
struct Around { const void* table; const Around* out; int depth; const Data* key; };
// Onde ele está, como .casas[3]. Só se monta ao recusar: fazer isto a cada valor, com uma chave enorme, pararia o quadro.
std::string trail(const Around* a) {
    if (!a) return "";
    const auto* text = std::get_if<std::string>(&a->key->one);
    const auto* whole = std::get_if<lua_Integer>(&a->key->one);
    return trail(a->out) + (text ? "." + short_name(*text) : whole ? "[" + std::to_string(*whole) + "]" : "[?]");
}
// Copia o que está em `at` para fora do Lua: é assim que um valor passa de um Lua para outro, sem nada em comum entre as duas threads, e vira texto.
// `room` é quanto ainda cabe, em bytes; `name` é como o valor se chama na recusa.
void gather(lua_State* L, int at, Data& out, size_t& room, const char* name, const Around* around = nullptr) {
    at = lua_absindex(L, at);
    const auto refuse = [&](const char* why) { luaL_error(L, "%s%s: %s", name, trail(around).c_str(), why); };
    const auto spend = [&](size_t bytes) { if (bytes > room) refuse("é grande demais: não cabe no teto de memória do script"); room -= bytes; };
    spend(sizeof(Data));
    switch (lua_type(L, at)) {
    case LUA_TNIL: return;
    case LUA_TBOOLEAN: out.one = bool(lua_toboolean(L, at)); return;
    case LUA_TNUMBER: if (lua_isinteger(L, at)) out.one = lua_tointeger(L, at); else out.one = double(lua_tonumber(L, at)); return;
    case LUA_TSTRING: { size_t size = 0; const char* t = lua_tolstring(L, at, &size); spend(size), out.one = std::string(t, size); return; }
    case LUA_TTABLE: break;
    default: refuse("só passam valores: sim ou não, número, texto e tabela deles");
    }
    const void* itself = lua_topointer(L, at);
    const int depth = around ? around->depth + 1 : 0;
    for (const Around* a = around; a; a = a->out) if (a->table == itself) refuse("não passa uma que contém ela mesma");
    if (depth == Data::Deep) refuse("tabela dentro de tabela demais");
    luaL_checkstack(L, 4, "tabela dentro de tabela demais");
    out.table = true;
    for (lua_pushnil(L); lua_next(L, at); lua_pop(L, 1)) {
        const int kind = lua_type(L, -2);
        if (kind == LUA_TTABLE) refuse("a chave de uma tabela é número, texto, ou sim ou não");
        out.pairs.resize(out.pairs.size() + 2);
        Data &key = out.pairs[out.pairs.size() - 2], &value = out.pairs.back();
        gather(L, -2, key, room, name, around);
        const Around here{itself, around, depth, &key};
        gather(L, -1, value, room, name, &here);
    }
}
void push(lua_State* L, const Data& d) {
    luaL_checkstack(L, 4, "tabela dentro de tabela demais");
    if (d.table) {
        lua_newtable(L);
        for (size_t i = 0; i < d.pairs.size(); i += 2) push(L, d.pairs[i]), push(L, d.pairs[i + 1]), lua_rawset(L, -3);
    } else if (const auto* yes = std::get_if<bool>(&d.one)) lua_pushboolean(L, *yes);
    else if (const auto* whole = std::get_if<lua_Integer>(&d.one)) lua_pushinteger(L, *whole);
    else if (const auto* n = std::get_if<double>(&d.one)) lua_pushnumber(L, *n);
    else if (const auto* t = std::get_if<std::string>(&d.one)) lua_pushlstring(L, t->data(), t->size());
    else lua_pushnil(L);
}

// Os valores de `Script::call`, na ordem, com nada no lugar dos que faltam. Diz quantos pôs.
int push_all(lua_State* L, const Data& d) {
    int most = 0;
    const auto place = [](const Data& key) { const auto* t = std::get_if<std::string>(&key.one); return t ? std::atoi(t->c_str()) : 0; };
    for (size_t i = 0; i < d.pairs.size(); i += 2) most = std::max(most, place(d.pairs[i]));
    luaL_checkstack(L, most + 4, "valores demais numa chamada só");
    const int base = lua_gettop(L);
    for (int i = 0; i < most; i++) lua_pushnil(L);
    for (size_t i = 0; i < d.pairs.size(); i += 2) if (const int at = place(d.pairs[i]); at > 0) push(L, d.pairs[i + 1]), lua_replace(L, base + at);
    return most;
}

// Copiar é feito fora das instruções: desconta aqui, mesmo que a cópia seja recusada no meio.
struct Charge {
    Machine& self;
    size_t room = self.limits.memory;
    ~Charge() { self.left = std::max(self.left - long((self.limits.memory - room) / sizeof(Data)), 0L); }
};
std::string table_text(lua_State* L, int at, const std::string& name) {
    Data d;
    std::string why;
    Charge charge{machine(L)};
    if (lua_type(L, at) != LUA_TTABLE) luaL_error(L, "%s: é uma tabela", name.c_str());
    gather(L, at, d, charge.room, name.c_str());
    std::string text = write_data(d, name, why);
    if (!why.empty()) luaL_error(L, "%s", why.c_str());
    return text;
}

// Uma função da lista, chamada pelo script: mover(mesa, {1, 2, 0}), na ordem da lista, ou mover{peca = mesa, em = {1, 2, 0}}, pelo nome.
int call(lua_State* L) {
    const ScriptFunction& f = machine(L).functions[size_t(lua_tointeger(L, lua_upvalueindex(1)))];
    const auto refuse = [&](const std::string& why) { return luaL_error(L, "%s", why.c_str()); };
    if (!f.run) return refuse(f.name + ": a conta ao lado não alcança a cena nem o jogo: mande na entrada o que ela precisa");
    const auto take = [&](const std::string& name, int at) -> Value {
        if (name == f.table) return Value(table_text(L, at, f.name + ": " + name));
        std::string odd;
        auto v = pull(L, at, odd);
        if (!odd.empty()) refuse(f.name + ": " + name + ": a tabela tem a chave " + odd + ", e aqui só cabe lista, como {1, 2, 3}");
        if (!v) refuse(f.name + ": " + name + ": é sim ou não, número, texto, ou lista só de números ou só de textos");
        return *v;
    };
    const int given = lua_gettop(L);
    Arguments with;
    bool named = false;
    if (f.loose) {                                          // tudo o que veio, numa tabela: o lugar de cada um é a chave, e o que é nada falta
        lua_createtable(L, 0, given);
        for (int i = 1; i <= given; i++) lua_pushvalue(L, i), lua_setfield(L, -2, std::to_string(i).c_str());
        with.insert_or_assign("valores", Value(table_text(L, -1, f.name)));
    } else if (given == 1 && lua_istable(L, 1) && f.table.empty()) {
        lua_pushnil(L);
        if (lua_next(L, 1)) named = lua_type(L, -2) == LUA_TSTRING, lua_pop(L, 2);
    }
    if (f.loose) {                                          // já estão todos juntos
    } else if (named) {
        for (lua_pushnil(L); lua_next(L, 1); lua_pop(L, 1)) {
            if (lua_type(L, -2) != LUA_TSTRING) return refuse(f.name + ": com nome, todos os argumentos levam nome");
            const std::string name = lua_tostring(L, -2);
            with.insert_or_assign(name, take(name, -1));
        }
    } else {
        if (size_t(given) > f.rules.size()) return refuse(f.name + ": recebe até " + std::to_string(f.rules.size()) + " argumentos, e vieram " + std::to_string(given));
        for (int i = 1; i <= given; i++) if (!lua_isnil(L, i)) with.insert_or_assign(f.rules[size_t(i - 1)].name, take(f.rules[size_t(i - 1)].name, i));
    }
    machine(L).here = L;
    ScriptReply reply;
    try { reply = f.run(with); } catch (const std::exception& e) { reply.wrong = f.name + ": " + e.what(); }
    if (reply.spent && (machine(L).left = std::max(machine(L).left - reply.spent, 0L)) == 0) lua_sethook(L, count, LUA_MASKCOUNT, 1);  // o teto acabou: para na próxima instrução
    if (!reply.wrong.empty()) return refuse(reply.wrong);
    if (reply.gives && f.loose) {
        std::string why;
        const auto d = read_data(*reply.gives->as<std::string>(), why);
        if (!d) return refuse(f.name + ": a resposta está estragada: " + why);
        return push_all(L, *d);
    }
    if (reply.gives && f.gives_table) {
        std::string why;
        const auto d = read_data(*reply.gives->as<std::string>(), why);
        if (!d) return refuse(f.name + ": os dados estão estragados: " + why);
        push(L, *d);
    } else if (reply.gives) push(L, *reply.gives);
    return reply.gives ? 1 : 0;
}

struct Work {                                               // uma conta ao lado
    int number = 0;
    std::string name;                                       // a função que a faz
    Data with, gives;
    long steps = 0;
    int then = 0;                                           // a função que espera o resultado, guardada no Lua do jogo
    std::string wrong;
    bool done = false;
    std::atomic<bool> stop = false;
};
void think(const Machine& game, Work& w);

// Uma thread por script, que faz uma conta por vez, na ordem em que foram pedidas. Ela só lê do jogo o texto do script e a lista de funções.
struct Aside {
    explicit Aside(const Machine& m) : game(m), runner([this] { work(); }) {}
    ~Aside() {
        { const std::lock_guard lock(door); over = true; for (const auto& w : line) w->stop = true; if (now) now->stop = true; }
        wake.notify_all(), runner.join();
    }
    void work() {
        std::unique_lock lock(door);
        for (;;) {
            wake.wait(lock, [&] { const auto next = std::find_if(line.begin(), line.end(), [](const auto& w) { return !w->done; }); now = next == line.end() ? nullptr : *next; return over || now; });
            if (over) return;
            lock.unlock(), think(game, *now), lock.lock();
            now->done = true, ready.notify_all();
        }
    }
    bool pending() { const std::lock_guard lock(door); return !line.empty(); }
    bool full() { const std::lock_guard lock(door); return line.size() >= Waiting; }
    void ask(std::shared_ptr<Work> w) { { const std::lock_guard lock(door); line.push_back(std::move(w)); } wake.notify_all(); }
    std::shared_ptr<Work> cancel(lua_Integer number) {
        const std::lock_guard lock(door);
        const auto i = std::find_if(line.begin(), line.end(), [&](const auto& w) { return w->number == number; });
        if (i == line.end()) return nullptr;
        const auto w = *i;
        w->stop = true, line.erase(i);
        return w;
    }
    std::shared_ptr<Work> take(int last, bool wait) {       // a próxima pronta, das pedidas até `last`
        std::unique_lock lock(door);
        if (line.empty() || line.front()->number > last) return nullptr;
        if (wait) ready.wait(lock, [&] { return line.front()->done; });
        if (!line.front()->done) return nullptr;
        const auto w = line.front();
        line.pop_front();
        return w;
    }

    const Machine& game;
    std::mutex door;                                        // guarda tudo o que vem abaixo, menos a conta que está sendo feita
    std::condition_variable wake, ready;
    std::deque<std::shared_ptr<Work>> line;
    std::shared_ptr<Work> now;
    bool over = false;
    std::thread runner;                                     // por último: nasce com o resto pronto
};
Machine::Machine(std::vector<ScriptFunction> f, ScriptLimits l, ScriptFiles from) : functions(std::move(f)), limits(l), files(std::move(from)) {}
Machine::~Machine() { close(); }
void Machine::close() { aside.reset(), here = nullptr, going = {}; if (state) lua_close(state); state = nullptr; }

// Põe na pilha a função do script com este nome. As do motor e as do Lua não contam. Em `placar.somar`, a que está na tabela `placar`.
bool find_function(lua_State* L, std::string_view name) {
    if (const size_t dot = name.find('.'); dot != name.npos) {
        lua_pushglobaltable(L), lua_pushlstring(L, name.data(), dot);
        if (lua_rawget(L, -2) != LUA_TTABLE) return false;
        lua_pushlstring(L, name.data() + dot + 1, name.size() - dot - 1);
        return lua_rawget(L, -2) == LUA_TFUNCTION && !lua_iscfunction(L, -1);
    }
    lua_pushglobaltable(L), lua_pushlstring(L, name.data(), name.size());
    return lua_rawget(L, -2) == LUA_TFUNCTION && !lua_iscfunction(L, -1);
}

// pensar(funcao, entrada, depois, contas): a função roda ao lado, e `depois` recebe o resultado num passo seguinte.
int ask_aside(lua_State* L) {
    Machine& self = machine(L);
    if (self.stop) return luaL_error(L, "pensar: uma conta ao lado não pede outra");
    size_t size = 0;
    const char* name = luaL_checklstring(L, 1, &size);
    if (!lua_isfunction(L, 3)) return luaL_error(L, "pensar: depois: falta a função que recebe o resultado, como function(resultado, erro) ... end");
    const lua_Integer steps = luaL_optinteger(L, 4, self.limits.thought);
    if (steps < Every || steps > Longest) return luaL_error(L, "pensar: contas: vai de %d a %I", Every, static_cast<long long>(Longest));
    if (!find_function(L, {name, size})) return luaL_error(L, "pensar: o script não tem a função %s, ou ela é local", name);
    if (!self.aside) self.aside = std::make_unique<Aside>(self);
    if (self.aside->full()) return luaL_error(L, "pensar: já há %d contas esperando: cancele uma, ou espere", int(Waiting));
    const auto w = std::make_shared<Work>();
    { Charge charge{self}; gather(L, 2, w->with, charge.room, "pensar: entrada"); }
    w->name.assign(name, size), w->steps = long(steps), w->number = ++self.asked;
    lua_pushvalue(L, 3), w->then = luaL_ref(L, LUA_REGISTRYINDEX);
    self.aside->ask(w);
    lua_pushinteger(L, w->number);
    return 1;
}
// cancelar(conta): para a conta, e o resultado dela não chega. Diz se ainda dava tempo.
int cancel_aside(lua_State* L) {
    Machine& self = machine(L);
    const lua_Integer number = luaL_checkinteger(L, 1);
    const auto w = self.aside ? self.aside->cancel(number) : nullptr;
    if (w) luaL_unref(L, LUA_REGISTRYINDEX, w->then);
    lua_pushboolean(L, w != nullptr);
    return 1;
}
// incluir(arquivo): roda outro .lua do projeto, uma vez só por script, e dá o que ele devolveu. Quem lê é o motor.
// Em teste há incluir(arquivo, ambiente): ele só vê o que está nessa tabela, e roda uma vez por ambiente.
int include(lua_State* L) {
    Machine& self = machine(L);
    size_t size = 0;
    const char* text = luaL_checklstring(L, 1, &size);
    const std::string file(text, size);
    const auto refuse = [&](const std::string& why) { return luaL_error(L, "incluir: %s: %s", file.c_str(), why.c_str()); };
    if (size > LongestPath || !toml::inside(file) || !file.ends_with(".lua")) return refuse("é o caminho de um .lua a partir da pasta do projeto, e sem sair dela, como regras/mesa.lua");
    const bool sealed = self.limits.pieces && lua_istable(L, 2);
    if (!sealed && !lua_isnoneornil(L, 2)) return refuse(self.limits.pieces ? "depois do caminho só vem o ambiente, que é uma tabela" : "recebe só o caminho: para dar algo ao arquivo, ele devolve uma função");
    if (file == self.loaded) return refuse("é o script que já está rodando");
    if (const auto again = std::find(self.including.begin(), self.including.end(), file); again != self.including.end()) {
        std::string ring;
        for (auto i = again; i != self.including.end(); ++i) ring += *i + " inclui ";
        return refuse("os arquivos dão a volta: " + ring + file);
    }
    lua_settop(L, 2), luaL_getsubtable(L, LUA_REGISTRYINDEX, Included);
    if (sealed) {                                           // o que já rodou neste ambiente fica à parte
        lua_pushvalue(L, 2);
        if (lua_rawget(L, 3) != LUA_TTABLE) lua_newtable(L), lua_pushvalue(L, 2), lua_pushvalue(L, -2), lua_rawset(L, 3);
        lua_replace(L, 3), lua_settop(L, 3);
    }
    if (lua_getfield(L, 3, file.c_str()) == LUA_TTABLE) return lua_rawgeti(L, -1, 1), 1;
    std::string why;
    const std::string* source = self.shelf->take(file, why);
    if (!source) return refuse(why);
    if (luaL_loadbufferx(L, source->data(), source->size(), ("@" + file).c_str(), "t") != LUA_OK) return lua_error(L);
    if (sealed) lua_pushvalue(L, 2), lua_setupvalue(L, -2, 1);  // o primeiro de um arquivo é sempre o ambiente dele
    struct Turn { std::vector<std::string>& line; ~Turn() { line.pop_back(); } };
    { self.including.push_back(file); const Turn turn{self.including}; lua_call(L, 0, 1); }
    lua_createtable(L, 1, 0), lua_pushvalue(L, -2), lua_rawseti(L, -2, 1), lua_setfield(L, 3, file.c_str());  // numa caixa: o que devolveu nada também já rodou
    return 1;
}
// ler_texto(arquivo): o que há num arquivo de texto do projeto, como está. A porta é a de `incluir`: o mesmo caminho, e o texto lido uma vez só por script.
int read_text(lua_State* L) {
    size_t size = 0;
    const char* text = luaL_checklstring(L, 1, &size);
    const std::string file(text, size);
    const auto refuse = [&](const std::string& why) { return luaL_error(L, "ler_texto: %s: %s", file.c_str(), why.c_str()); };
    if (!lua_isnoneornil(L, 2)) return refuse("recebe só o caminho");
    if (size > LongestPath || !toml::inside(file)) return refuse("é o caminho de um arquivo a partir da pasta do projeto, e sem sair dela, como fases/1.txt");
    std::string why;
    const std::string* found = machine(L).shelf->take(file, why, MostText);
    if (!found) return refuse(why);
    if (!toml::utf8(*found)) return refuse("não é um texto em UTF-8");
    lua_pushlstring(L, found->data(), found->size());
    return 1;
}
// restam(): quantas instruções ainda cabem nesta chamada, de mil em mil. Não depende da máquina.
int remaining(lua_State* L) { lua_pushinteger(L, std::max(machine(L).left, 0L)); return 1; }

// math.randomseed sem número usaria a hora da máquina: aqui, recomeça do mesmo lugar.
int reseed(lua_State* L) {
    if (lua_isnone(L, 1)) lua_pushinteger(L, 1);
    lua_pushvalue(L, lua_upvalueindex(1)), lua_insert(L, 1);
    lua_call(L, lua_gettop(L) - 1, LUA_MULTRET);
    return lua_gettop(L);
}

// load(texto, nome) só lê texto. Código já compilado faria o que a linguagem não deixa.
int load_text(lua_State* L) {
    size_t size = 0;
    const char* text = luaL_checklstring(L, 1, &size);
    if (luaL_loadbufferx(L, text, size, luaL_optstring(L, 2, "=(load)"), "t") == LUA_OK) return 1;
    lua_pushnil(L), lua_insert(L, -2);
    return 2;
}

// setmetatable sem finalizador. O Lua roda o `__gc` com a contagem de instruções desligada, na coleta e ao fechar, já depois do erro: um laço
// sem fim ali travaria o programa, e uma função do motor seria chamada com o script parado. Basta olhar aqui: o Lua só dá finalizador à tabela
// que já traz `__gc` na hora do setmetatable, e o script não tem outro caminho até ele.
int set_metatable(lua_State* L) {
    if (lua_istable(L, 2)) {
        lua_pushliteral(L, "__gc");
        if (lua_rawget(L, 2) != LUA_TNIL) return luaL_error(L, "setmetatable: finalizador (__gc) não é aceito: ele rodaria fora do teto de instruções");
        lua_pop(L, 1);
    }
    return luaB_setmetatable(L);
}

// Um Lua novo: só o que não sai do jogo. Não há io, os, package nem debug: eles nem são compilados.
int begin(lua_State* L) {
    const Machine& self = machine(L);
    const Source& source = *static_cast<const Source*>(lua_touserdata(L, 1));
    const luaL_Reg parts[] = {{LUA_GNAME, luaopen_base}, {LUA_COLIBNAME, luaopen_coroutine}, {LUA_TABLIBNAME, luaopen_table}, {LUA_STRLIBNAME, luaopen_string}, {LUA_MATHLIBNAME, luaopen_math}, {LUA_UTF8LIBNAME, luaopen_utf8}};
    for (const luaL_Reg& part : parts) luaL_requiref(L, part.name, part.func, 1), lua_pop(L, 1);
    for (const char* gone : {"dofile", "loadfile", "collectgarbage", "print"}) lua_pushnil(L), lua_setglobal(L, gone);  // abrem arquivo, mexem na memória ou escrevem na saída
    lua_pushcfunction(L, load_text), lua_setglobal(L, "load");
    lua_pushcfunction(L, set_metatable), lua_setglobal(L, "setmetatable");
    lua_getglobal(L, LUA_STRLIBNAME), lua_pushnil(L), lua_setfield(L, -2, "dump"), lua_pop(L, 1);  // faria código compilado
    lua_getglobal(L, LUA_MATHLIBNAME), lua_getfield(L, -1, "randomseed"), lua_pushcclosure(L, reseed, 1), lua_pushvalue(L, -1), lua_call(L, 0, 0), lua_setfield(L, -2, "randomseed"), lua_pop(L, 1);  // o mesmo sorteio toda vez
    lua_register(L, "pensar", ask_aside), lua_register(L, "cancelar", cancel_aside), lua_register(L, "restam", remaining), lua_register(L, "incluir", include), lua_register(L, "ler_texto", read_text);
    for (size_t i = 0; i < self.functions.size(); i++) {
        const char* name = self.functions[i].name.c_str();
        if (const std::string& whole = self.functions[i].name; whole.find('.') != whole.npos) {
            const std::string table = whole.substr(0, whole.find('.')), field = whole.substr(table.size() + 1);
            if (lua_getglobal(L, table.c_str()) == LUA_TNIL) lua_pop(L, 1), lua_newtable(L), lua_pushvalue(L, -1), lua_setglobal(L, table.c_str());
            if (!lua_istable(L, -1) || lua_getfield(L, -1, field.c_str()) != LUA_TNIL) return luaL_error(L, "o motor oferece duas coisas com o nome %s: uma tomaria o lugar da outra", name);
            lua_pop(L, 1), lua_pushinteger(L, lua_Integer(i)), lua_pushcclosure(L, call, 1), lua_setfield(L, -2, field.c_str()), lua_pop(L, 1);
            continue;
        }
        if (lua_getglobal(L, name) != LUA_TNIL) return luaL_error(L, "o motor oferece duas funções com o nome %s: uma tomaria o lugar da outra", name);
        lua_pop(L, 1), lua_pushinteger(L, lua_Integer(i)), lua_pushcclosure(L, call, 1), lua_setglobal(L, name);
    }
    if (luaL_loadbufferx(L, source.text.data(), source.text.size(), source.name.c_str(), "t") != LUA_OK) return lua_error(L);
    lua_call(L, 0, 0);
    return 0;
}

// A conta, no Lua dela, e o resultado, no do jogo.
int compute(lua_State* L) {
    Work& w = *static_cast<Work*>(lua_touserdata(L, 1));
    if (!find_function(L, w.name)) return luaL_error(L, "pensar: a função %s não existe quando o script acaba de carregar", w.name.c_str());
    push(L, w.with);
    lua_call(L, 1, 1);
    size_t room = machine(L).limits.memory;
    gather(L, -1, w.gives, room, (w.name + ": resultado").c_str());
    return 0;
}
int arrive(lua_State* L) {
    const Work& w = *static_cast<const Work*>(lua_touserdata(L, 1));
    lua_rawgeti(L, LUA_REGISTRYINDEX, w.then), luaL_unref(L, LUA_REGISTRYINDEX, w.then);
    if (w.wrong.empty()) push(L, w.gives), lua_pushnil(L); else lua_pushnil(L), lua_pushlstring(L, w.wrong.data(), w.wrong.size());
    lua_call(L, 2, 0);
    return 0;
}

// O evento chama a função do script que tem o nome dele.
int deliver(lua_State* L) {
    const Event& event = *static_cast<const Event*>(lua_touserdata(L, 1));
    Machine& self = machine(L);
    if (!find_function(L, event.name)) return 0;
    int given = int(event.with.size());
    luaL_checkstack(L, given + 1, "valores demais num evento só");
    for (const Value& v : event.with) push(L, v);
    if (!self.limits.pieces) { lua_call(L, given, 0); return 0; }
    // Em pedaços: cada coroutine.yield() faz as vezes do passo seguinte, com o teto inteiro de novo e as contas ao lado entregues.
    lua_State* part = lua_newthread(L);
    lua_insert(L, 2), luaL_checkstack(part, given + 1, "valores demais num evento só"), lua_xmove(L, part, given + 1);
    for (int back = 0;; given = 0) {
        const int status = lua_resume(part, L, given, &back);
        if (status == LUA_OK) return self.aside && self.aside->pending() ? luaL_error(L, "acabou com uma conta de pensar sem entregar o resultado: chame coroutine.yield() para recebê-lo, ou cancele a conta") : 0;
        if (status != LUA_YIELD) { self.full = status == LUA_ERRMEM, where(part), lua_xmove(part, L, 1); return lua_error(L); }
        lua_pop(part, back), self.left = self.limits.steps;
        const int last = self.asked;
        while (const auto w = self.aside ? self.aside->take(last, self.limits.wait) : nullptr) lua_pushcfunction(L, arrive), lua_pushlightuserdata(L, w.get()), lua_call(L, 1, 0);
    }
}

int seek(lua_State* L) { auto& [name, found] = *static_cast<std::pair<std::string_view, bool>*>(lua_touserdata(L, 1)); return found = find_function(L, name), 0; }

// Uma chamada de fora, e a resposta. A de dentro é a que pode errar: a de fora segura o erro comum, e deixa passar o de um teto.
struct Call { std::string_view name; const Data& with; Data gives = {}; std::string wrong = {}; };
int answer_within(lua_State* L) {
    Call& c = *static_cast<Call*>(lua_touserdata(L, 1));
    if (!find_function(L, c.name)) return luaL_error(L, "não há a função %s", std::string(c.name).c_str());
    const int before = lua_gettop(L) - 1;
    lua_call(L, push_all(L, c.with), LUA_MULTRET);
    c.gives.table = true;
    for (int i = before + 1, last = lua_gettop(L); i <= last; i++) {
        if (lua_isnil(L, i)) continue;
        Data one;
        Charge charge{machine(L)};
        gather(L, i, one, charge.room, (std::string(c.name) + ": resultado").c_str());
        c.gives.put(std::to_string(i - before), std::move(one));
    }
    return 0;
}
int answer(lua_State* L) {
    Call& c = *static_cast<Call*>(lua_touserdata(L, 1));
    Machine& self = machine(L);
    lua_pushcfunction(L, where), lua_pushcfunction(L, answer_within), lua_pushlightuserdata(L, &c);
    const int status = lua_pcall(L, 1, 0, 2);
    if (status == LUA_OK) return 0;
    if (status == LUA_ERRMEM || self.left <= 0) { self.full = status == LUA_ERRMEM; return lua_error(L); }
    c.wrong = self.blame().say(), self.file.clear(), self.line = 0;
    return 0;
}

ScriptError parse(std::string_view text) {                  // "porta.lua:12: o que houve", como o Lua escreve
    for (size_t at = text.find(':'); at != text.npos; at = text.find(':', at + 1)) {
        size_t end = at + 1;
        while (end < text.size() && text[end] >= '0' && text[end] <= '9') end++;
        if (end > at + 1 && end - at < 9 && text.substr(end, 2) == ": ") return {std::string(text.substr(0, at)), std::string(text.substr(end + 2)), std::atoi(std::string(text.substr(at + 1, end - at - 1)).c_str())};
    }
    return {"", std::string(text), 0};
}

#include "lua_debug.h"

// Roda `work` de um jeito que erro nenhum escapa: nem o do script, nem a falta de memória, nem o laço sem fim.
bool Machine::guarded(lua_CFunction work, void* job) {
    struct Turn { bool& on; explicit Turn(bool& b) : on(b) { on = true; } ~Turn() { on = false; } } turn(busy);
    left = limits.steps, line = 0, full = false, file.clear(), told.clear(), here = nullptr;
    lua_settop(state, 0);
    if (debugger && debugger->on()) {
        if (going.from == state) walk(state, ScriptGo::In);  // a chamada em que se dava o passo acabou: para na próxima linha deste script
        lua_sethook(state, watch, LUA_MASKLINE | LUA_MASKCOUNT, Every);
    } else lua_sethook(state, count, LUA_MASKCOUNT, Every);
    lua_pushcfunction(state, where), lua_pushcfunction(state, work), lua_pushlightuserdata(state, job);
    const int status = lua_pcall(state, 1, 0, 1);
    if (status == LUA_OK) { lua_settop(state, 0); return true; }
    full |= status == LUA_ERRMEM;
    ScriptError e = blame();
    close();
    stopped = std::move(e);
    return false;
}
ScriptError Machine::blame() {
    ScriptError e;
    if (full) e.what = "passou do teto de memória, de " + std::to_string(limits.memory >> 20) + " MB";
    else if (lua_type(state, -1) == LUA_TSTRING) e = parse(lua_tostring(state, -1));
    else e.what = "o script parou com error() e um valor que não é texto";
    if (!e.line) e.file = file, e.line = line;
    if (e.file.empty()) e.file = loaded;
    return e;
}
bool Machine::load(std::string_view text, const std::string& name) {
    if (busy) return false;                                 // fecharia o Lua com a chamada de fora ainda na pilha
    close(), stopped.reset(), used = 0, loaded = name, source = text;
    if (!stop) shelf = std::make_shared<Shelf>(files, limits.memory);  // carregar de novo lê tudo de novo
    state = lua_newstate(allot, this);
    if (!state) { stopped = ScriptError{name, "não há memória para o script começar"}; return false; }
    Source source{text, "@" + name};
    return guarded(begin, &source);
}
bool Machine::send(std::string_view event, const std::vector<Value>& with) {
    Event job{event, with};
    if (busy || !state || stopped || ((event == Step || event.ends_with(".passo")) && !receive())) return false;  // `busy` antes: um resultado também é uma chamada
    return guarded(deliver, &job);
}
bool Machine::hears(std::string_view event) {
    std::pair<std::string_view, bool> job{event, false};
    return !busy && state && !stopped && guarded(seek, &job) && job.second;
}
ScriptReply Machine::call(std::string_view function, const std::string& with) {
    if (busy) return {std::nullopt, loaded + ": está no meio de outra chamada, e ela não entra por cima"};
    if (!state || stopped) return {std::nullopt, stopped ? "parou antes: " + stopped->say() : loaded + ": não foi carregado"};
    ScriptReply reply;
    const auto given = read_data(with, reply.wrong);
    if (!given) return reply;
    Call job{function, *given};
    const bool fine = guarded(answer, &job);
    reply.spent = limits.steps - left;
    reply.wrong = fine ? job.wrong : stopped->say();
    if (!reply.wrong.empty()) return reply;
    std::string text = write_data(job.gives, std::string(function) + ": resultado", reply.wrong);
    if (reply.wrong.empty()) reply.gives = Value(std::move(text));
    return reply;
}
bool Machine::receive() {
    const int last = asked;                                 // a que for pedida agora, por quem recebe um resultado, fica para o próximo passo
    while (const auto w = aside ? aside->take(last, limits.wait) : nullptr) if (!guarded(arrive, w.get())) return false;
    return true;
}

// Faz uma conta, na thread dela, num Lua que nasce só para isto: por isso a mesma entrada dá sempre o mesmo resultado, e o que
// ela muda some com ele. Do jogo ela só tem o sorteio, que aqui começa sempre da semente zero.
void think(const Machine& game, Work& w) {
    try {
        Match match;
        std::vector<ScriptFunction> list = match_functions(match);
        std::erase_if(list, [](const ScriptFunction& f) { return f.name == "relogio"; });
        for (const ScriptFunction& f : game.functions)
            if (std::none_of(list.begin(), list.end(), [&](const ScriptFunction& has) { return has.name == f.name; }))
                list.push_back({f.name, f.about, f.rules, f.gives, {}});  // sem `run`: existe só para dizer que dali não se alcança
        Machine side(std::move(list), game.limits, {});
        side.stop = &w.stop, side.shelf = game.shelf;
        const bool loads = side.load(game.source, game.loaded);
        side.limits.steps = w.steps;
        if (!loads || !side.guarded(compute, &w)) w.wrong = side.error()->say();
    } catch (const std::exception& e) { w.wrong = w.name + ": " + e.what(); }
}
}  // namespace

std::unique_ptr<Script> lua_script(std::vector<ScriptFunction> functions, ScriptLimits limits, ScriptFiles files) { return std::make_unique<Machine>(std::move(functions), limits, std::move(files)); }
}  // namespace atelie

// Todo erro do Lua sai por aqui, com a pilha de quem errou ainda de pé. Uma corrotina que espera também: por isso olha-se o motivo.
#define luai_jmpbuf int
#define LUAI_TRY(L, c, a) try { a } catch (...) { if ((c)->status == 0) (c)->status = -1; }
#define LUAI_THROW(L, c) { if ((c)->status == LUA_ERRRUN) atelie::thrown(L); throw(c); }

// O Lua, como veio. Fica no fim para as macros dele, de nomes curtos, não alcançarem o nosso código.
#if defined(__GNUC__) && !defined(__clang__)                // avisos que o GCC dá depois de juntar funções, e que não respeitam a pasta de fora
#pragma GCC diagnostic ignored "-Wstringop-overflow"
#pragma GCC diagnostic ignored "-Wrestrict"
#endif
#include <lzio.c>
#include <lctype.c>
#include <lopcodes.c>
#include <lmem.c>
#include <lundump.c>
#include <ldump.c>
#include <lstate.c>
#include <lgc.c>
#include <llex.c>
#include <lcode.c>
#include <lparser.c>
#include <ldebug.c>
#include <lfunc.c>
#include <lobject.c>
#include <ltm.c>
#include <lstring.c>
#include <ltable.c>
#include <ldo.c>
#include <lvm.c>
#include <lapi.c>
#include <lauxlib.c>
#include <lbaselib.c>
#include <lcorolib.c>
#include <lmathlib.c>
#include <lstrlib.c>
#include <ltablib.c>
#include <lutf8lib.c>

namespace atelie {
static void lines_of(const Proto* p, std::vector<int>& lines) {
    for (int i = p->is_vararg ? 1 : 0; i < p->sizecode; i++) lines.push_back(luaG_getfuncline(p, i));  // a primeira de quem recebe `...` só arruma a pilha
    for (int i = 0; i < p->sizep; i++) lines_of(p->p[i], lines);
}
std::vector<int> lua_lines(std::string_view text) {
    std::vector<int> lines;
    const std::unique_ptr<lua_State, void (*)(lua_State*)> L(luaL_newstate(), lua_close);
    if (!L || luaL_loadbufferx(L.get(), text.data(), text.size(), "=linhas", "t") != LUA_OK) return lines;
    lines_of(getproto(s2v(L->top.p - 1)), lines);
    std::sort(lines.begin(), lines.end()), lines.erase(std::unique(lines.begin(), lines.end()), lines.end());
    return lines;
}
}  // namespace atelie
