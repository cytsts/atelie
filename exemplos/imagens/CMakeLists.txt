# SPDX-License-Identifier: MIT
add_executable(imagens main.cpp art.cpp)
atelie_defaults(imagens)
atelie_program(imagens FOLDER "${CMAKE_BINARY_DIR}/imagens")
