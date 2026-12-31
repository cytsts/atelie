# SPDX-License-Identifier: MIT
atelie_program(cenas main.cpp house.cpp lake.cpp room.cpp shapes.cpp sky.cpp stage.cpp trees.cpp FOLDER "${CMAKE_BINARY_DIR}/cenas" SHADERS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/scenes.list")
