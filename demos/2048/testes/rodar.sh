#!/bin/sh
# SPDX-License-Identifier: MIT
# Roda os testes das regras do 2048 num interpretador do Lua do projeto, que ele mesmo compila em out/ na primeira vez.
#
#   python3 ferramentas/pesado.py sh demos/2048/testes/rodar.sh [regras partidas]
#
# O projeto só tem o Lua dentro do motor. O programa abre as mesmas bibliotecas que o motor dá a um script, e mais nada.
set -eu
cd "$(dirname "$0")/../../.."
lua=nucleo/externos/lua
made=out/2048/lua
if [ ! -x "$made" ] || [ "$0" -nt "$made" ] || [ -n "$(find "$lua" -newer "$made" -name '*.[ch]')" ]; then
  mkdir -p out/2048
  "${CC:-cc}" -std=c11 -O2 -I"$lua" -x c - -x none "$lua"/*.c -lm -o "$made.novo" <<'END'
#include <stdio.h>
#include "lauxlib.h"
#include "lualib.h"
int main(int argc, char **argv) {
  const luaL_Reg parts[] = {{"_G", luaopen_base}, {"table", luaopen_table}, {"string", luaopen_string}, {"math", luaopen_math}};
  lua_State *L = luaL_newstate();
  if (!L || argc != 2) return 2;
  for (int i = 0; i < 4; i++) luaL_requiref(L, parts[i].name, parts[i].func, 1), lua_pop(L, 1);
  int failed = luaL_dofile(L, argv[1]);
  if (failed) fprintf(stderr, "%s\n", lua_tostring(L, -1));
  lua_close(L);
  return failed != 0;
}
END
  mv "$made.novo" "$made"
fi
[ $# -gt 0 ] || set -- regras partidas
failed=0
for name; do
  if "$made" "demos/2048/testes/$name.lua"; then echo "passou: $name"; else echo "FALHOU: $name"; failed=1; fi
done
exit $failed
