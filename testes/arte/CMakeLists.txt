# SPDX-License-Identifier: MIT
# A arte e o som de começo: o motor lê tudo, a borda de cada azulejo é a que o mapa pede, e o gerador faz os mesmos arquivos.
add_executable(atelie_art_test art.cpp)
atelie_defaults(atelie_art_test)
target_link_libraries(atelie_art_test PRIVATE atelie::core)
file(GLOB_RECURSE art_files CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/arte/*")
list(FILTER art_files EXCLUDE REGEX "__pycache__")
add_test(NAME art COMMAND atelie_art_test "${CMAKE_SOURCE_DIR}/arte")
add_test(NAME art_files COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/arte.py" "${CMAKE_SOURCE_DIR}/arte")
set_tests_properties(art PROPERTIES REQUIRED_FILES "${art_files}")
set_tests_properties(art_files PROPERTIES TIMEOUT 300 REQUIRED_FILES "${art_files};${CMAKE_SOURCE_DIR}/motor/fonts/NotoSans-Regular.ttf")
