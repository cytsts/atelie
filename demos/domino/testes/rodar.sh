#!/bin/sh
# SPDX-License-Identifier: MIT
# Roda os testes das regras do dominó num interpretador do Lua do projeto, que ele mesmo compila em out/ na primeira vez.
#
#   python3 ferramentas/pesado.py sh demos/domino/testes/rodar.sh [regras partidas maquina]
#
# Compila com o que estiver em CC; sem ele, com cc.
# O projeto só tem o Lua dentro do motor. Este programa de teste fica aqui, e não num arquivo .c: nada do jogo nem do motor depende dele.
set -eu
cd "$(dirname "$0")/../../.."
lua=nucleo/externos/lua
made=out/domino/lua
if [ ! -x "$made" ] || [ "$0" -nt "$made" ] || [ -n "$(find "$lua" -newer "$made" -name '*.[ch]')" ]; then
  mkdir -p out/domino
  ${CC:-cc} -std=c11 -O2 -I"$lua" -x c - -x none "$lua"/*.c -lm -o "$made.novo" <<'END'
#include <stdio.h>
#include "lauxlib.h"
#include "lualib.h"
static long rounds;
static void tick(lua_State *L, lua_Debug *at) { (void)L, (void)at; rounds++; }
static int count_steps(lua_State *L) {                      /* count_steps(f, ...): quantas instruções f gasta, de cem em cem */
  rounds = 0;
  lua_sethook(L, tick, LUA_MASKCOUNT, 100);
  lua_call(L, lua_gettop(L) - 1, 0);
  lua_sethook(L, NULL, 0, 0);
  lua_pushinteger(L, rounds * 100);
  return 1;
}
int main(int argc, char **argv) {
  const luaL_Reg parts[] = {{"_G", luaopen_base}, {"table", luaopen_table}, {"string", luaopen_string}, {"math", luaopen_math}};
  lua_State *L = luaL_newstate();
  if (!L || argc != 2) return 2;
  for (int i = 0; i < 4; i++) luaL_requiref(L, parts[i].name, parts[i].func, 1), lua_pop(L, 1);
  lua_register(L, "count_steps", count_steps);
  int failed = luaL_dofile(L, argv[1]);
  if (failed) fprintf(stderr, "%s\n", lua_tostring(L, -1));
  lua_close(L);
  return failed != 0;
}
END
  mv "$made.novo" "$made"
fi
[ $# -gt 0 ] || set -- regras partidas maquina
failed=0
for name; do
  if "$made" "demos/domino/testes/$name.lua"; then echo "passou: $name"; else echo "FALHOU: $name"; failed=1; fi
done
exit $failed
