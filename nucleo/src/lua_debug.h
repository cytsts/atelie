// SPDX-License-Identifier: MIT
// O depurador por dentro do Lua. É um pedaço de lua.cpp, que o inclui no meio dele: só ali o Lua existe.
#pragma once

// O script parado em `L`. O que se pergunta roda noutra corrotina, `side`: um erro ali não chega ao script, e o teto volta a valer, que dentro de um gancho o Lua não conta.
struct Look final : ScriptPause {
    static constexpr int Half = 1 << 24;                    // os números de `open`: abaixo disto, tabelas; acima, as partes de cada função
    static constexpr int Most = 1000;                       // de uma tabela, quantos se mostram
    static constexpr size_t Spare = size_t(16) << 20;       // memória a mais para olhar, mesmo com o script no teto
    enum { Opened = 1, Box = 2 };                           // no fundo da pilha de `side`, e de tudo o que roda nela: as tabelas já abertas, e a caixa por onde uma conta acha este objeto

    Look(Machine& m, lua_State* l, std::string e = {}) : self(m), L(l), top(lua_gettop(l)), here(m.here), error(std::move(e)) { self.limits.memory += Spare, self.looking = true; }
    ~Look() override {
        if (side) *static_cast<Look**>(lua_touserdata(side, Box)) = nullptr;  // uma função feita aqui pode durar mais que a parada
        lua_settop(L, top), self.limits.memory -= Spare, self.looking = false, self.here = here;
    }

    // Roda `work` protegido, com o teto de uma chamada inteira só para ele.
    bool guard(const std::function<void(lua_State*)>& work, std::string& why) {
        if (!side) {
            if (!lua_checkstack(L, 8)) { why = "a pilha do script encheu, e não dá para olhar dentro"; return false; }
            side = lua_newthread(L);
            lua_newtable(side), *static_cast<Look**>(lua_newuserdatauv(side, sizeof(Look*), 0)) = this;
        }
        const long left = std::exchange(self.left, self.limits.steps);
        lua_sethook(side, count, LUA_MASKCOUNT, Every);
        const lua_CFunction runs = [](lua_State* S) { const auto* f = static_cast<const std::function<void(lua_State*)>*>(lua_touserdata(S, 3)); lua_settop(S, Box), (*f)(S); return 0; };
        lua_pushcfunction(side, runs);
        lua_pushvalue(side, Opened), lua_pushvalue(side, Box), lua_pushlightuserdata(side, const_cast<void*>(static_cast<const void*>(&work)));
        const int status = lua_pcall(side, 3, 0, 0);
        self.left = left;
        if (status != LUA_OK) why = status == LUA_ERRMEM ? "não há memória para isso" : lua_type(side, -1) == LUA_TSTRING ? lua_tostring(side, -1) : "deu um erro que não é texto";
        lua_settop(side, Box);
        return status == LUA_OK;
    }

    struct Frame { lua_State* in; int level; };
    const std::vector<ScriptCall>& calls() override {
        if (!named.empty()) return named;
        for (lua_State* in : {L, self.state}) {
            lua_Debug at;
            for (int level = 0; lua_checkstack(in, 8) && lua_getstack(in, level, &at); level++) {
                lua_getinfo(in, "nSlf", &at);
                if (at.currentline > 0) {
                    std::string name = *at.what == 'm' ? "o arquivo" : at.name ? at.name : "";
                    if (name.empty()) {                     // quem chamou foi o motor: o nome é o da função do script
                        lua_pushglobaltable(in);
                        for (lua_pushnil(in); lua_next(in, -2); lua_pop(in, 1)) if (lua_rawequal(in, -1, -4) && lua_type(in, -2) == LUA_TSTRING) { name = lua_tostring(in, -2), lua_pop(in, 2); break; }
                        lua_pop(in, 1);
                    }
                    if (name.empty()) name = "função da linha " + std::to_string(at.linedefined);
                    frames.push_back({in, level}), named.push_back({name, {file_of(at), at.currentline}});
                }
                lua_pop(in, 1);
            }
            if (L == self.state) break;
        }
        if (named.empty()) { const ScriptError e = parse(error); named.push_back({"o arquivo", {e.line ? e.file : self.loaded, e.line}}); }  // o que nem se leu: a linha está no erro
        return named;
    }
    static std::string file_of(const lua_Debug& at) { return *at.source == '@' ? at.source + 1 : at.short_src; }

    int part(size_t call, Part p) const override { return Half + int(call) * Parts + p; }
    const Frame* frame(size_t call) { calls(); return call < frames.size() ? &frames[call] : nullptr; }

    // Põe em `S` a variável de uma função com esse nome, a mais de dentro; com `put`, tira de `S` o valor e o escreve nela. Diz se ela existe.
    static bool local(lua_State* S, const Frame& f, const std::string& name, bool put) {
        lua_Debug at;
        int found = 0;
        if (!lua_checkstack(f.in, 4) || !lua_getstack(f.in, f.level, &at)) return false;
        for (int i = 1; const char* n = lua_getlocal(f.in, &at, i); i++) { if (name == n) found = i; lua_pop(f.in, 1); }
        if (!found) return false;
        if (put) lua_xmove(S, f.in, 1), lua_setlocal(f.in, &at, found); else lua_getlocal(f.in, &at, found), lua_xmove(f.in, S, 1);
        return true;
    }
    static bool outer(lua_State* S, const Frame& f, const std::string& name, bool put) {
        lua_Debug at;
        int found = 0;
        if (!lua_checkstack(f.in, 4) || !lua_getstack(f.in, f.level, &at)) return false;
        lua_getinfo(f.in, "f", &at);
        for (int i = 1; const char* n = lua_getupvalue(f.in, -1, i); i++) { if (name == n) found = i; lua_pop(f.in, 1); }
        if (found && put) lua_xmove(S, f.in, 1), lua_setupvalue(f.in, -2, found);
        else if (found) lua_getupvalue(f.in, -1, found), lua_xmove(f.in, S, 1);
        lua_pop(f.in, 1);
        return found;
    }

    // Os nomes que a conta usa: os da função, os de fora dela, e os do script. Guardam a caixa, e não o objeto.
    static int lookup(lua_State* S) {                         // (tabela, nome[, valor])
        Look* look = *static_cast<Look**>(lua_touserdata(S, lua_upvalueindex(1)));
        const int call = int(lua_tointeger(S, lua_upvalueindex(2)));
        const bool put = lua_gettop(S) == 3;
        const Frame* f = look && call >= 0 ? look->frame(size_t(call)) : nullptr;
        if (f && lua_type(S, 2) == LUA_TSTRING) { const std::string n = lua_tostring(S, 2); if (local(S, *f, n, put) || outer(S, *f, n, put)) return put ? 0 : 1; }
        if (!f || !outer(S, *f, "_ENV", false)) lua_pushglobaltable(S);
        lua_insert(S, 2);
        if (put) return lua_settable(S, 2), 0;
        return lua_gettable(S, 2), 1;
    }
    // Lê `text` e deixa o valor em `S`.
    void compute(lua_State* S, std::optional<size_t> call, const std::string& text) {
        const std::string asked = "return " + text;
        if (luaL_loadbufferx(S, asked.data(), asked.size(), "=conta", "t") != LUA_OK) {  // não é uma conta: é um comando, como x = 2
            lua_pop(S, 1);
            if (luaL_loadbufferx(S, text.data(), text.size(), "=conta", "t") != LUA_OK) lua_error(S);
        }
        lua_newtable(S), lua_newtable(S);
        for (const char* event : {"__index", "__newindex"}) {
            lua_pushvalue(S, Box), lua_pushinteger(S, call ? lua_Integer(*call) : -1), lua_pushcclosure(S, lookup, 2), lua_setfield(S, -2, event);
        }
        lua_setmetatable(S, -2), lua_setupvalue(S, -2, 1), lua_call(S, 0, 1);
    }
    std::optional<ScriptVariable> run(std::optional<size_t> call, const std::string& text, std::string& why) override {
        std::optional<ScriptVariable> v;
        guard([&](lua_State* S) { compute(S, call, text), v = tell(S, -1, text); }, why);
        return v;
    }

    static std::string quoted(std::string_view text, size_t most) {  // como se escreve em Lua
        std::string s = "\"";
        size_t i = 0;
        while (i < text.size() && s.size() < most) {
            size_t end = i;
            const char c = text[i];
            if (c == '"' || c == '\\') s += '\\', s += c, i++;
            else if (c == '\n') s += "\\n", i++;
            else if (static_cast<unsigned char>(c) >= 0x20 && c != 0x7f && toml::letter(text, end)) s += text.substr(i, end - i), i = end;
            else { char code[8]; snprintf(code, sizeof code, "\\x%02X", static_cast<unsigned char>(c)), s += code, i++; }
        }
        return s + (i < text.size() ? "\"…" : "\"");
    }
    static std::string key(lua_State* S, int at) {          // o nome de uma entrada da tabela: nome, [3] ou ["com espaço"]
        if (lua_type(S, at) != LUA_TSTRING) return "[" + brief(S, at) + "]";
        size_t size = 0;
        const char* t = lua_tolstring(S, at, &size);
        const std::string_view text(t, size);
        const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
        const bool plain = size && size <= 80 && letter(t[0]) && std::all_of(text.begin(), text.end(), [&](char c) { return letter(c) || (c >= '0' && c <= '9'); });
        return plain ? std::string(text) : "[" + quoted(text, 200) + "]";
    }
    static std::string brief(lua_State* S, int at, size_t most = 60) {  // o valor, sem entrar em tabela. Nenhum metamétodo roda
        switch (lua_type(S, at)) {
        case LUA_TNIL: return "nil";
        case LUA_TBOOLEAN: return lua_toboolean(S, at) ? "true" : "false";
        case LUA_TNUMBER: { lua_pushvalue(S, at); const std::string n = lua_tostring(S, -1); lua_pop(S, 1); return n; }  // numa cópia: o Lua troca o número pelo texto
        case LUA_TSTRING: { size_t size = 0; const char* t = lua_tolstring(S, at, &size); return quoted({t, size}, most); }
        case LUA_TTABLE: return "{…}";
        case LUA_TFUNCTION: {
            lua_Debug of;
            lua_pushvalue(S, at), lua_getinfo(S, ">S", &of);
            return *of.what == 'C' ? "função do motor" : "função, " + file_of(of) + ", linha " + std::to_string(of.linedefined);
        }
        case LUA_TTHREAD: { lua_State* t = lua_tothread(S, at); lua_Debug a; return lua_status(t) == LUA_YIELD ? "corrotina que espera" : lua_status(t) != LUA_OK || (!lua_getstack(t, 0, &a) && !lua_gettop(t)) ? "corrotina que acabou" : "corrotina"; }
        default: return lua_typename(S, lua_type(S, at));
        }
    }
    ScriptVariable tell(lua_State* S, int at, std::string name) {
        at = lua_absindex(S, at);
        luaL_checkstack(S, 8, "tabela dentro de tabela demais");
        ScriptVariable v{std::move(name), {}, lua_typename(S, lua_type(S, at))};
        if (!lua_istable(S, at)) { v.value = brief(S, at, size_t(64) << 10); return v; }
        v.value = "{";                                      // as primeiras entradas: basta para ler um lugar ou uma cor
        int shown = 0;
        for (lua_pushnil(S); lua_next(S, at); lua_pop(S, 1)) {
            if (shown == 8 || v.value.size() > 100) { v.value += ", …", lua_pop(S, 2); break; }
            v.value += std::string(shown ? ", " : "") + (lua_isinteger(S, -2) && lua_tointeger(S, -2) == shown + 1 ? "" : key(S, -2) + " = ") + brief(S, -1), shown++;
        }
        v.value += "}";
        lua_pushvalue(S, at), lua_rawseti(S, Opened, v.inside = int(lua_rawlen(S, Opened)) + 1);
        return v;
    }
    // Chama `each` com a chave e o valor no alto de `S`, para cada entrada; falso para.
    static void entries(lua_State* S, int at, const std::function<bool()>& each) { at = lua_absindex(S, at); for (lua_pushnil(S); lua_next(S, at); lua_pop(S, 1)) if (!each()) { lua_pop(S, 2); return; } }

    std::vector<ScriptVariable> open(int inside) override {
        std::vector<ScriptVariable> list;
        std::string why;
        const auto add = [&](ScriptVariable v) { std::erase_if(list, [&](const ScriptVariable& had) { return had.name == v.name; }), list.push_back(std::move(v)); };  // de duas com o mesmo nome, vale a de dentro
        const int p = (inside - Half) % Parts;
        const Frame* f = inside >= Half && p != Globals ? frame(size_t((inside - Half) / Parts)) : nullptr;
        if (inside >= Half && p != Globals && !f) return list;
        guard([&](lua_State* S) {
            lua_Debug at;
            if (f) {
                if (!lua_checkstack(f->in, 4) || !lua_getstack(f->in, f->level, &at)) return;
                if (p == Outer) lua_getinfo(f->in, "f", &at);
                for (int i = 1; const char* n = p == Outer ? lua_getupvalue(f->in, -1, i) : lua_getlocal(f->in, &at, i); i++) {
                    lua_xmove(f->in, S, 1);
                    if (*n != '(' && std::string_view(n) != "_ENV") add(tell(S, -1, n));  // com parêntese, é do próprio Lua
                    lua_pop(S, 1);
                }
                if (p == Outer) lua_pop(f->in, 1);
                return;
            }
            const bool all = inside >= Half;
            if (all) lua_pushglobaltable(S); else if (inside < 1 || lua_rawgeti(S, Opened, inside) != LUA_TTABLE) return;
            struct Entry { bool word; double number; ScriptVariable v; };
            std::vector<Entry> found;
            bool more = false;
            entries(S, -1, [&] {
                const bool word = lua_type(S, -2) != LUA_TNUMBER;
                if (all && (lua_iscfunction(S, -1) || (word && own(lua_tostring(S, -2))))) return true;  // as do motor não são do script
                if (found.size() == size_t(Most)) return more = true, false;
                found.push_back({word, word ? 0 : double(lua_tonumber(S, -2)), tell(S, -1, key(S, -2))});
                return true;
            });
            std::sort(found.begin(), found.end(), [](const Entry& a, const Entry& b) { return std::tie(a.word, a.number, a.v.name) < std::tie(b.word, b.number, b.v.name); });
            for (Entry& e : found) list.push_back(std::move(e.v));
            if (more) list.push_back({"…", "há mais: peça pelo nome numa conta", ""});
        }, why);
        return list;
    }
    static bool own(const char* name) { for (const char* lib : {LUA_GNAME, LUA_COLIBNAME, LUA_TABLIBNAME, LUA_STRLIBNAME, LUA_MATHLIBNAME, LUA_UTF8LIBNAME, "_VERSION"}) if (name && !strcmp(name, lib)) return true; return false; }

    std::optional<ScriptVariable> set(int inside, const std::string& name, const std::string& text, std::string& why) override {
        std::optional<ScriptVariable> v;
        const int p = (inside - Half) % Parts;
        const size_t call = inside >= Half ? size_t((inside - Half) / Parts) : 0;
        const Frame* f = inside >= Half && p != Globals ? frame(call) : nullptr;
        guard([&](lua_State* S) {
            compute(S, call, text), lua_pushnil(S);         // o valor fica em 3, e a chave, em 4
            bool done = false;
            if (f) lua_pushvalue(S, 3), done = p == Outer ? outer(S, *f, name, true) : local(S, *f, name, true);
            else if (inside >= Half) lua_pushglobaltable(S); else if (inside >= 1) lua_rawgeti(S, Opened, inside);
            if (!f && lua_istable(S, -1)) {
                entries(S, -1, [&] { if (key(S, -2) != name) return true; lua_pushvalue(S, -2), lua_replace(S, 4), done = true; return false; });
                if (done) lua_pushvalue(S, 4), lua_pushvalue(S, 3), lua_rawset(S, -3);
            }
            if (!done) luaL_error(S, "não há %s aqui", name.c_str());
            v = tell(S, 3, name);
        }, why);
        return v;
    }

    Machine& self;
    lua_State *L, *side = nullptr;
    const int top;
    lua_State* const here;
    const std::string error;
    std::vector<Frame> frames;
    std::vector<ScriptCall> named;
};

// Quantas funções há na pilha, da que está rodando para fora.
int depth(lua_State* L) { lua_Debug at; int n = 0; while (lua_getstack(L, n, &at)) n++; return n; }
bool ended(lua_State* L) { const int s = lua_status(L); return s != LUA_YIELD && (s != LUA_OK || !depth(L)); }

void Machine::walk(lua_State* L, ScriptGo how) {
    if (going.kept != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, going.kept);
    going = {how, L, depth(L)};
    if (how == ScriptGo::On) going.from = nullptr;
    else if (L != state) lua_pushthread(L), going.kept = luaL_ref(L, LUA_REGISTRYINDEX);  // guardada, outra corrotina não nasce no lugar dela
}
bool Machine::arrived(lua_State* L) {
    if (going.how == ScriptGo::On) return false;
    if (going.how == ScriptGo::In) return true;
    if (L != going.from) return ended(going.from);          // a corrotina acabou, e quem a retomou segue. A que só espera é esperada
    return depth(L) < going.depth + (going.how == ScriptGo::Over);
}
ScriptPlace Machine::at() const {
    lua_Debug at;
    for (int level = 0; busy && here && lua_getstack(here, level, &at); level++)
        if (lua_getinfo(here, "Sl", &at) && at.currentline > 0) return {Look::file_of(at), at.currentline};
    return {};
}

// O gancho de quem está sendo depurado: o teto, como sempre, e cada linha.
void watch(lua_State* L, lua_Debug* at) {
    if (at->event == LUA_HOOKCOUNT) return count(L, at);
    Machine& self = machine(L);
    if (!self.debugger->on() || self.looking) return;       // numa conta do depurador, uma corrotina do script que ela retoma não para de novo
    lua_getinfo(L, "S", at);
    Look look(self, L);
    auto why = self.debugger->here(*at->source == '@' ? at->source + 1 : at->short_src, at->currentline, look);
    if (!why && self.arrived(L)) why = ScriptStop::Step;
    if (why) self.walk(L, self.debugger->stop(*why, {}, look));
}
// Um erro acaba de sair de `L`. Quem o segura é um pcall da mesma corrotina; sem ele, o script vai parar, e é aqui que ainda dá para ver por quê.
void thrown(lua_State* L) {
    void* owner = nullptr;
    if (lua_getallocf(L, &owner); !owner) return;           // o Lua que só conta as linhas de um arquivo não tem script nenhum
    Machine& self = machine(L);
    if (!self.debugger || self.looking || !self.busy || !self.debugger->on() || !lua_checkstack(L, 8)) return;
    bool caught = false;
    lua_Debug at;
    for (int level = 0; !caught && lua_getstack(L, level, &at); level++) {
        lua_getinfo(L, "f", &at);
        const lua_CFunction f = lua_tocfunction(L, -1);
        caught = f == luaB_pcall || f == luaB_xpcall, lua_pop(L, 1);
    }
    if (!self.debugger->fails(caught)) return;
    const std::string what = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "error() com um valor que não é texto";
    if (!self.told.empty() && what.ends_with(self.told)) return;
    self.told = what;
    Look look(self, L, what);
    self.walk(L, self.debugger->stop(ScriptStop::Error, what, look) == ScriptGo::On ? ScriptGo::On : ScriptGo::In);  // daqui não há linha seguinte: para onde o script continuar
}
