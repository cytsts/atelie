# SPDX-License-Identifier: MIT
add_executable(azulejos main.cpp art.cpp)
atelie_defaults(azulejos)
atelie_program(azulejos FOLDER "${CMAKE_BINARY_DIR}/azulejos")
target_link_libraries(azulejos PRIVATE atelie::core)
