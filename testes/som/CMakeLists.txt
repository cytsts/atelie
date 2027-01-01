# SPDX-License-Identifier: MIT
# Nenhum destes toca na placa de som: o que se mistura vai para a memória, e lá é medido.
add_executable(atelie_sound_test sound.cpp)
atelie_defaults(atelie_sound_test)
target_link_libraries(atelie_sound_test PRIVATE atelie::sound)
add_test(NAME sound COMMAND atelie_sound_test "${CMAKE_CURRENT_SOURCE_DIR}" ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(sound PROPERTIES TIMEOUT 120)
add_executable(atelie_sound_script_test sound_script.cpp)
atelie_defaults(atelie_sound_script_test)
target_link_libraries(atelie_sound_script_test PRIVATE atelie::sound_script)
add_test(NAME sound_script COMMAND atelie_sound_script_test "${CMAKE_CURRENT_SOURCE_DIR}" ${CMAKE_CURRENT_BINARY_DIR} "${CMAKE_SOURCE_DIR}/docs/som.md")
set_tests_properties(sound_script PROPERTIES REQUIRED_FILES "${CMAKE_SOURCE_DIR}/docs/som.md")
