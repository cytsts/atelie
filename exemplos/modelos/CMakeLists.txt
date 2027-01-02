# SPDX-License-Identifier: MIT
add_executable(modelos main.cpp ruins.cpp walker.cpp)
atelie_defaults(modelos)
atelie_program(modelos FOLDER "${CMAKE_BINARY_DIR}/modelos" SHADERS "${ATELIE_ENGINE_DIR}/view/shaders/view.list")
target_link_libraries(modelos PRIVATE atelie::summary atelie::sidecar atelie::live)
