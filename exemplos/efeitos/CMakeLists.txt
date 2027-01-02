# SPDX-License-Identifier: MIT
add_executable(efeitos main.cpp art.cpp)
atelie_defaults(efeitos)
atelie_program(efeitos FOLDER "${CMAKE_BINARY_DIR}/efeitos")
target_link_libraries(efeitos PRIVATE atelie::script)
configure_file(efeitos.lua "${CMAKE_BINARY_DIR}/efeitos/efeitos.lua" COPYONLY)  # o programa o lê ao lado dele
