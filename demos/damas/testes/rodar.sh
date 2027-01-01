#!/bin/sh
# SPDX-License-Identifier: MIT
# Roda os testes das regras das damas: compila em out/damas/ o Lua do projeto, sem placa de vídeo nem janela, e passa os testes nele.
#
#   ferramentas/pesado.py demos/damas/testes/rodar.sh          o rápido, em menos de um minuto
#   ferramentas/pesado.py demos/damas/testes/rodar.sh longo    o rápido e o longo, com as cem partidas entre os níveis
set -e
cd "$(dirname "$0")/../../.."
made=out/damas/rodar
mkdir -p out/damas
if [ ! -e "$made" ] || [ -n "$(find nucleo motor/include motor/src/image.cpp demos/damas/testes -newer "$made" \( -name '*.cpp' -o -name '*.[ch]' -o -name rodar.sh \) -print -quit)" ]; then
  # Do núcleo só entra o que o script usa: o ligador joga fora o resto, e por isso não é preciso compilar o motor.
  "${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -Werror -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -Inucleo/include -Imotor/include -isystem nucleo/externos/lua -isystem motor/forge/Common_3/Utilities/ThirdParty/OpenSource/Nothings \
    nucleo/src/lua.cpp nucleo/src/match.cpp nucleo/src/script.cpp nucleo/src/scene.cpp nucleo/src/commands.cpp nucleo/src/cards.cpp nucleo/src/library.cpp \
    motor/src/image.cpp demos/damas/testes/rodar.cpp -o "$made"
fi
"$made" demos/damas regras.lua 100000000000
"$made" demos/damas gravar.lua 100000000000
"$made" demos/damas contagem.lua 100000000000
"$made" demos/damas teto.lua 800000                         # menos que o milhão que o jogo tem por chamada
if [ "$1" = longo ]; then "$made" demos/damas longo.lua 100000000000; fi
