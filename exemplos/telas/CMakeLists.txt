# SPDX-License-Identifier: MIT
add_executable(telas main.cpp)
atelie_defaults(telas)
atelie_program(telas FOLDER "${CMAKE_BINARY_DIR}/telas")
target_link_libraries(telas PRIVATE atelie::script)
# As telas e o script vão para o lado do programa, e de novo quando mudam.
file(GLOB screens RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS arquivos/*.tela.toml)
foreach(file telas.lua ${screens})
  configure_file("${file}" "${CMAKE_BINARY_DIR}/telas/${file}" COPYONLY)
endforeach()
