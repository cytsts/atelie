# SPDX-License-Identifier: MIT
# atelie::animation   ossos, movimentos, mistura e pé no chão; só conta: não precisa de placa de vídeo nem de física
add_library(atelie_animation STATIC src/animation.cpp)
add_library(atelie::animation ALIAS atelie_animation)
atelie_defaults(atelie_animation)
# Igual em toda máquina: sem juntar conta de multiplicar com a de somar, que cada processador arredonda de um jeito.
target_compile_options(atelie_animation PRIVATE -ffp-contract=off)
target_include_directories(atelie_animation PUBLIC include)
target_link_libraries(atelie_animation PUBLIC atelie_common)
