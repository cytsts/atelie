# SPDX-License-Identifier: MIT
add_executable(ola main.cpp)
atelie_defaults(ola)
atelie_program(ola FOLDER "${CMAKE_BINARY_DIR}/ola")
