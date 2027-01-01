#!/bin/sh
# SPDX-License-Identifier: MIT
# Roda os testes das regras do xadrez, sem tela, com o Lua do projeto.
#   demos/xadrez/testes/rodar.sh rapido     segundos: cada regra, FEN, PGN, a máquina e as contagens menores
#   demos/xadrez/testes/rodar.sh longo      uns cinco minutos: as contagens cheias e as cem partidas entre os níveis
set -eu
case "${1:-rapido}" in
  rapido) tests="rules notation machine count" ;;
  longo) tests="count_full levels" ;;
  *) sed -n '4,5s/^# *//p' "$0"; exit 2 ;;
esac
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
lua=$root/nucleo/externos/lua
out=$root/out/xadrez
mkdir -p "$out"

# O Lua do projeto vem sem o programa de linha de comando: este, mínimo, nasce em out/ só para o teste. Um script do motor não tem print,
# arquivo nem collectgarbage; por isso as regras, que vêm no primeiro arquivo, são carregadas antes de os testes os ganharem.
cat > "$out/main.c.new" <<'C'
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
#include <stdio.h>
static long long ran;                                       /* instruções até agora, para medir a fatia da máquina */
static void tick(lua_State* L, lua_Debug* at) { (void)L, (void)at, ran += 1000; }
static int instructions(lua_State* L) { lua_pushinteger(L, ran); return 1; }
static int trace(lua_State* L) { luaL_traceback(L, L, lua_tostring(L, 1), 1); return 1; }
int main(int count, char** names) {
    const char* late[] = {"print", "collectgarbage", "dofile", "loadfile"};
    const luaL_Reg parts[] = {{LUA_GNAME, luaopen_base}, {LUA_COLIBNAME, luaopen_coroutine}, {LUA_TABLIBNAME, luaopen_table},
                              {LUA_STRLIBNAME, luaopen_string}, {LUA_MATHLIBNAME, luaopen_math}, {LUA_UTF8LIBNAME, luaopen_utf8}};
    setvbuf(stdout, NULL, _IOLBF, 0);                       /* cada resultado aparece na hora, mesmo num arquivo */
    lua_State* L = luaL_newstate();
    lua_sethook(L, tick, LUA_MASKCOUNT, 1000);
    for (int i = 0; i < 6; i++) luaL_requiref(L, parts[i].name, parts[i].func, 1), lua_pop(L, 1);
    for (int i = 0; i < 4; i++) lua_pushnil(L), lua_setglobal(L, late[i]);
    for (int i = 1; i < count; i++) {
        lua_pushcfunction(L, trace);
        if (luaL_loadfile(L, names[i]) || lua_pcall(L, 0, 0, -2)) { fprintf(stderr, "%s\n", lua_tostring(L, -1)); return 1; }
        if (i == 1) lua_pushcfunction(L, luaopen_base), lua_call(L, 0, 0), lua_register(L, "instructions", instructions);
        lua_settop(L, 0);
    }
    lua_close(L);
    return 0;
}
C
if ! cmp -s "$out/main.c.new" "$out/main.c" || [ ! -x "$out/lua" ]; then
  mv "$out/main.c.new" "$out/main.c"
  cc -std=c99 -Wall -Wextra -Werror -O2 -isystem "$lua" -o "$out/lua" "$out/main.c" "$lua"/*.c -lm
fi

# As regras num texto só, como o motor as abre: um script dele não chama outro arquivo.
cat "$here/../regras/board.lua" "$here/../regras/notation.lua" "$here/../regras/machine.lua" > "$out/xadrez.lua"
for test in $tests; do "$out/lua" "$out/xadrez.lua" "$here/check.lua" "$here/$test.lua"; done
