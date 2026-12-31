# SPDX-License-Identifier: MIT
add_executable(cenas main.cpp house.cpp lake.cpp room.cpp shapes.cpp sky.cpp stage.cpp trees.cpp)
atelie_defaults(cenas)
atelie_program(cenas FOLDER "${CMAKE_BINARY_DIR}/cenas" SHADERS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scenes.list")
