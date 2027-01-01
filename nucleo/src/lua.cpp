// SPDX-License-Identifier: MIT
// O único arquivo que conhece o Lua. Para trocar de linguagem, escreve-se outro como este, com a mesma lista de funções.
//
// O Lua inteiro é compilado aqui dentro, sem nenhum nome que apareça para fora: o The Forge traz outro Lua, mais velho, e os dois
// se chocariam na hora de ligar o programa. Compilado como C++, o erro do Lua é uma exceção, e os nossos destrutores rodam.
#include "atelie/script.h"

#include <cstdlib>

#define LUA_CORE
#define LUA_LIB
#define ltable_c
#define lvm_c
#include <luaconf.h>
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
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>

static int luaB_setmetatable(lua_State* L);                 // o setmetatable do Lua, que está lá no fim do arquivo

namespace atelie {
namespace {
constexpr int Every = 1000;                                 // de quantas em quantas instruções o teto é conferido

struct Machine final : Script {
    Machine(std::vector<ScriptFunction> f, ScriptLimits l) : functions(std::move(f)), limits(l) {}
    ~Machine() override { close(); }
    bool load(std::string_view text, const std::string& file) override;
    bool send(std::string_view event, const std::vector<Value>& with) override;
    bool guarded(lua_CFunction work, void* job);
    void close() { if (state) lua_close(state); state = nullptr; }

    std::vector<ScriptFunction> functions;
    ScriptLimits limits;
    lua_State* state = nullptr;
    bool busy = false;                                      // há uma chamada na pilha deste Lua: outra por cima dela não entra
    long left = 0;                                          // instruções que ainda cabem nesta chamada
    size_t used = 0;                                        // bytes que o script guarda agora
    std::string loaded;                                     // o nome que `load` recebeu: vale para o erro que chega sem arquivo, como o do teto de memória
    std::string file;                                       // onde o erro aconteceu, quando a mensagem não diz
    int line = 0;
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
    if (self.left > 0) {
        if (lua_gethookcount(L) != Every) lua_sethook(L, count, LUA_MASKCOUNT, Every);  // uma corrotina que sobrou de uma chamada estourada
        if ((self.left -= Every) > 0) return;
    }
    lua_sethook(L, count, LUA_MASKCOUNT, 1);                // daqui em diante cada instrução para de novo: um pcall do script não segura o laço
    lua_getinfo(L, "Sl", at);
    lua_pushfstring(L, "%s:%d: passou de %d instruções numa chamada só: há um laço sem fim?", at->short_src, at->currentline, int(self.limits.steps));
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

// Uma função da lista, chamada pelo script: mover(mesa, {1, 2, 0}), na ordem da lista, ou mover{peca = mesa, em = {1, 2, 0}}, pelo nome.
int call(lua_State* L) {
    const ScriptFunction& f = machine(L).functions[size_t(lua_tointeger(L, lua_upvalueindex(1)))];
    const auto refuse = [&](const std::string& why) { return luaL_error(L, "%s", why.c_str()); };
    const auto take = [&](const std::string& name, int at) -> Value {
        std::string odd;
        auto v = pull(L, at, odd);
        if (!odd.empty()) refuse(f.name + ": " + name + ": a tabela tem a chave " + odd + ", e aqui só cabe lista, como {1, 2, 3}");
        if (!v) refuse(f.name + ": " + name + ": é sim ou não, número, texto, ou lista só de números ou só de textos");
        return *v;
    };
    const int given = lua_gettop(L);
    Arguments with;
    bool named = false;
    if (given == 1 && lua_istable(L, 1)) {
        lua_pushnil(L);
        if (lua_next(L, 1)) named = lua_type(L, -2) == LUA_TSTRING, lua_pop(L, 2);
    }
    if (named) {
        for (lua_pushnil(L); lua_next(L, 1); lua_pop(L, 1)) {
            if (lua_type(L, -2) != LUA_TSTRING) return refuse(f.name + ": com nome, todos os argumentos levam nome");
            const std::string name = lua_tostring(L, -2);
            with.insert_or_assign(name, take(name, -1));
        }
    } else {
        if (size_t(given) > f.rules.size()) return refuse(f.name + ": recebe até " + std::to_string(f.rules.size()) + " argumentos, e vieram " + std::to_string(given));
        for (int i = 1; i <= given; i++) if (!lua_isnil(L, i)) with.insert_or_assign(f.rules[size_t(i - 1)].name, take(f.rules[size_t(i - 1)].name, i));
    }
    ScriptReply reply;
    try { reply = f.run(with); } catch (const std::exception& e) { reply.wrong = f.name + ": " + e.what(); }
    if (!reply.wrong.empty()) return refuse(reply.wrong);
    if (reply.gives) push(L, *reply.gives);
    return reply.gives ? 1 : 0;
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
    lua_getglobal(L, LUA_MATHLIBNAME), lua_getfield(L, -1, "randomseed"), lua_pushinteger(L, 1), lua_call(L, 1, 0), lua_pop(L, 1);  // o mesmo sorteio toda vez
    for (size_t i = 0; i < self.functions.size(); i++) lua_pushinteger(L, lua_Integer(i)), lua_pushcclosure(L, call, 1), lua_setglobal(L, self.functions[i].name.c_str());
    if (luaL_loadbufferx(L, source.text.data(), source.text.size(), source.name.c_str(), "t") != LUA_OK) return lua_error(L);
    lua_call(L, 0, 0);
    return 0;
}

// O evento chama a função do script que tem o nome dele. As do motor e as do Lua não contam.
int deliver(lua_State* L) {
    const Event& event = *static_cast<const Event*>(lua_touserdata(L, 1));
    lua_pushglobaltable(L), lua_pushlstring(L, event.name.data(), event.name.size());
    if (lua_rawget(L, -2) != LUA_TFUNCTION || lua_iscfunction(L, -1)) return 0;
    luaL_checkstack(L, int(event.with.size()) + 1, "valores demais num evento só");
    for (const Value& v : event.with) push(L, v);
    lua_call(L, int(event.with.size()), 0);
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

// Roda `work` de um jeito que erro nenhum escapa: nem o do script, nem a falta de memória, nem o laço sem fim.
bool Machine::guarded(lua_CFunction work, void* job) {
    struct Turn { bool& on; explicit Turn(bool& b) : on(b) { on = true; } ~Turn() { on = false; } } turn(busy);
    left = limits.steps, line = 0, file.clear();
    lua_settop(state, 0);
    lua_sethook(state, count, LUA_MASKCOUNT, Every);
    lua_pushcfunction(state, where), lua_pushcfunction(state, work), lua_pushlightuserdata(state, job);
    const int status = lua_pcall(state, 1, 0, 1);
    if (status == LUA_OK) { lua_settop(state, 0); return true; }
    ScriptError e;
    if (status == LUA_ERRMEM) e.what = "passou do teto de memória, de " + std::to_string(limits.memory >> 20) + " MB";
    else if (lua_type(state, -1) == LUA_TSTRING) e = parse(lua_tostring(state, -1));
    else e.what = "o script parou com error() e um valor que não é texto";
    if (!e.line) e.file = file, e.line = line;
    if (e.file.empty()) e.file = loaded;
    close();
    stopped = std::move(e);
    return false;
}
bool Machine::load(std::string_view text, const std::string& name) {
    if (busy) return false;                                 // fecharia o Lua com a chamada de fora ainda na pilha
    close(), stopped.reset(), used = 0, loaded = name;
    state = lua_newstate(allot, this);
    if (!state) { stopped = ScriptError{name, "não há memória para o script começar"}; return false; }
    Source source{text, "@" + name};
    return guarded(begin, &source);
}
bool Machine::send(std::string_view event, const std::vector<Value>& with) {
    Event job{event, with};
    return !busy && state && !stopped && guarded(deliver, &job);
}
}  // namespace

std::unique_ptr<Script> lua_script(std::vector<ScriptFunction> functions, ScriptLimits limits) { return std::make_unique<Machine>(std::move(functions), limits); }
}  // namespace atelie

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
