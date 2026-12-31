# SPDX-License-Identifier: MIT
# cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build --output-on-failure
#
# Para Android: python3 ferramentas/android.py exemplos/ola
cmake_minimum_required(VERSION 3.25)
file(READ VERSAO ATELIE_VERSION)
string(STRIP "${ATELIE_VERSION}" ATELIE_VERSION)
project(atelie VERSION ${ATELIE_VERSION} LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de compilação" FORCE)
endif()

option(ATELIE_TESTS "Compila os testes e os exemplos" ${PROJECT_IS_TOP_LEVEL})
option(ATELIE_STRICT "Trata os avisos como erro" ${PROJECT_IS_TOP_LEVEL})

find_package(Python3 REQUIRED COMPONENTS Interpreter)       # quem compila as sombras é um script do The Forge
add_subdirectory(motor)
add_subdirectory(nucleo)
if(ATELIE_TESTS)
  add_subdirectory(exemplos/ola)
endif()
if(ATELIE_TESTS AND NOT ANDROID)                            # as cenas de prova pedem as texturas da tarefa 2.5
  enable_testing()
  add_subdirectory(exemplos/cenas)
  add_subdirectory(testes/motor)
  add_subdirectory(testes/cenas)
  add_subdirectory(testes/nucleo)
endif()
