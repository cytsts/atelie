# SPDX-License-Identifier: MIT
add_executable(modelos main.cpp ruins.cpp walker.cpp)
atelie_defaults(modelos)
atelie_program(modelos FOLDER "${CMAKE_BINARY_DIR}/modelos" SHADERS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/modelos.list")
target_link_libraries(modelos PRIVATE atelie::summary atelie::sidecar)
