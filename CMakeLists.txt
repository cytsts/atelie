# SPDX-License-Identifier: MIT
# cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build --output-on-failure
#
# Para Android, só a biblioteca do The Forge, por enquanto: veja motor/forge/LEIA-ME.md.
cmake_minimum_required(VERSION 3.25)
file(READ VERSAO ATELIE_VERSION)
string(STRIP "${ATELIE_VERSION}" ATELIE_VERSION)
project(atelie VERSION ${ATELIE_VERSION} LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de compilação" FORCE)
endif()

option(ATELIE_TESTS "Compila os testes e os exemplos" ${PROJECT_IS_TOP_LEVEL})
option(ATELIE_STRICT "Trata os avisos como erro" ${PROJECT_IS_TOP_LEVEL})
add_compile_options("-fmacro-prefix-map=${PROJECT_SOURCE_DIR}/=")   # o jogo pronto não leva escrito o caminho da máquina em que foi compilado

if(NOT ANDROID)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)     # quem compila as sombras é um script do The Forge
endif()
add_subdirectory(motor)
add_subdirectory(animacao)
add_subdirectory(nucleo)
add_subdirectory(fisica)
add_subdirectory(som)
if(NOT ANDROID)                                             # o editor roda só no Linux, e o MCP é ferramenta de quem faz o jogo
  add_subdirectory(pontes/pintura)
  add_subdirectory(editor)
  add_subdirectory(mcp)
endif()
if(ATELIE_TESTS AND NOT ANDROID)
  enable_testing()
  add_subdirectory(exemplos/ola)
  add_subdirectory(exemplos/cenas)
  add_subdirectory(exemplos/modelos)
  add_subdirectory(exemplos/imagens)
  add_subdirectory(exemplos/azulejos)
  add_subdirectory(exemplos/personagens)
  add_subdirectory(testes/motor)
  add_subdirectory(testes/cenas)
  add_subdirectory(testes/modelos)
  add_subdirectory(testes/imagens)
  add_subdirectory(testes/azulejos)
  add_subdirectory(testes/nucleo)
  add_subdirectory(testes/fisica)
  add_subdirectory(testes/som)
  add_subdirectory(testes/animacao)
  add_subdirectory(testes/editor)
  add_subdirectory(testes/mcp)
  add_subdirectory(testes/formatos)
  add_subdirectory(testes/arte)
  add_subdirectory(testes/pintura)
  add_subdirectory(testes/exportar)
endif()
