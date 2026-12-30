# SPDX-License-Identifier: MIT
# cmake -S . -B build -G Ninja && cmake --build build
#
# Para Android, o mesmo com o NDK: veja motor/forge/LEIA-ME.md.
cmake_minimum_required(VERSION 3.25)
file(READ VERSAO ATELIE_VERSION)
string(STRIP "${ATELIE_VERSION}" ATELIE_VERSION)
project(atelie VERSION ${ATELIE_VERSION} LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de compilação" FORCE)
endif()

add_subdirectory(motor)
