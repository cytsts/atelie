#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Roda os testes das regras do pôquer, sem tela, com o Lua do projeto.
# Uso: rodar.sh [rapido|longo|tudo]     sem dizer, o rápido
#
# O Lua que mora no núcleo vem sem o programa de linha de comando. Este aqui nasce em out/, só para os testes: abre as mesmas
# bibliotecas que o motor dá a um script e mais duas funções, `read_file` e `count`, que diz quantas instruções uma chamada gastou.
set -euo pipefail
cd "$(dirname "$0")/../../.."
which=${1:-rapido} lua=nucleo/externos/lua out=out/poquer
case $which in rapido | longo) list=$which ;; tudo) list="rapido longo" ;; *) echo "uso: rodar.sh [rapido|longo|tudo]" >&2; exit 2 ;; esac

mkdir -p "$out"
cat >"$out/lua.c" <<'C'
#include <stdio.h>
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"

static long long spent;
static void tick(lua_State* L, lua_Debug* what) { (void)L, (void)what, spent += 100; }

static int count(lua_State* L) {
    spent = 0;
    lua_sethook(L, tick, LUA_MASKCOUNT, 100);
    lua_call(L, lua_gettop(L) - 1, 0);
    lua_sethook(L, NULL, 0, 0);
    lua_pushinteger(L, spent);
    return 1;
}

static int read_file(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    FILE* file = fopen(name, "rb");
    if (!file) return luaL_error(L, "não abri %s", name);
    luaL_Buffer text;
    luaL_buffinit(L, &text);
    for (int letter; (letter = fgetc(file)) != EOF;) luaL_addchar(&text, (char)letter);
    fclose(file);
    luaL_pushresult(&text);
    return 1;
}

int main(int many, char** with) {
    lua_State* L = luaL_newstate();
    const luaL_Reg parts[] = {{LUA_GNAME, luaopen_base}, {LUA_TABLIBNAME, luaopen_table}, {LUA_STRLIBNAME, luaopen_string}, {LUA_MATHLIBNAME, luaopen_math}};
    for (int i = 0; i < 4; i++) luaL_requiref(L, parts[i].name, parts[i].func, 1), lua_pop(L, 1);
    lua_register(L, "read_file", read_file);
    lua_register(L, "count", count);
    if (many != 2 || luaL_dofile(L, with[1])) return fprintf(stderr, "%s\n", many == 2 ? lua_tostring(L, -1) : "uso: lua ARQUIVO"), 1;
    lua_close(L);
    return 0;
}
C
# Compila de novo quando muda este programa ou qualquer arquivo do Lua: a soma guardada é a do que entrou no que está em out/.
sum=$(cat "$out/lua.c" "$lua"/*.[ch] | sha256sum)
if [ ! -x "$out/lua" ] || [ "$sum" != "$(cat "$out/lua.sum" 2>/dev/null)" ]; then
  ${CC:-cc} -std=c11 -O2 -I"$lua" -o "$out/lua" "$out/lua.c" "$lua"/*.c -lm
  echo "$sum" >"$out/lua.sum"
fi
for one in $list; do "$out/lua" "demos/poquer/testes/$one.lua"; done
