# SPDX-License-Identifier: MIT
add_executable(atelie_formats_test formats.cpp)
atelie_defaults(atelie_formats_test)
target_link_libraries(atelie_formats_test PRIVATE atelie::mcp)
# Os exemplos de cada versão estão nesta pasta. O teste também lê o guia, que diz a versão de cada formato, e recebe a versão do Ateliê, a do arquivo VERSAO.
add_test(NAME formats COMMAND atelie_formats_test "${CMAKE_CURRENT_SOURCE_DIR}" "${ATELIE_VERSION}")
set_tests_properties(formats PROPERTIES REQUIRED_FILES "${CMAKE_SOURCE_DIR}/docs/formatos.md")
