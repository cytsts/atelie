# SPDX-License-Identifier: MIT
# O boneco feito por código também serve aos testes, que o estragam de propósito.
add_library(atelie_doll STATIC doll.cpp)
atelie_defaults(atelie_doll)
target_include_directories(atelie_doll PUBLIC .)
target_link_libraries(atelie_doll PUBLIC atelie::common)

add_executable(personagens main.cpp)
atelie_defaults(personagens)
atelie_program(personagens FOLDER "${CMAKE_BINARY_DIR}/personagens")
target_link_libraries(personagens PRIVATE atelie::core atelie_doll)
