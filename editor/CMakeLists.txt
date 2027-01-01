# SPDX-License-Identifier: MIT
# atelie::dock     a arrumação dos painéis e o desenho dela com o pincel; não precisa de placa de vídeo nem de janela
# atelie::arrange  escolher, mover e alinhar as peças da cena: só as contas, também sem placa nem janela
# atelie::editor   a janela do editor, por cima do motor
add_library(atelie_dock STATIC src/dock.cpp src/dock_view.cpp)
add_library(atelie::dock ALIAS atelie_dock)
atelie_defaults(atelie_dock)
target_include_directories(atelie_dock PUBLIC include)
target_link_libraries(atelie_dock PUBLIC atelie_common)

add_library(atelie_arrange STATIC src/arrange.cpp src/handles.cpp src/sight.cpp)
add_library(atelie::arrange ALIAS atelie_arrange)
atelie_defaults(atelie_arrange)
target_link_libraries(atelie_arrange PUBLIC atelie_dock atelie::core)

add_library(atelie_editor STATIC src/editor_window.cpp)
add_library(atelie::editor ALIAS atelie_editor)
atelie_defaults(atelie_editor)
target_link_libraries(atelie_editor PUBLIC atelie_dock atelie::engine)

add_executable(atelie main.cpp)
atelie_defaults(atelie)
atelie_program(atelie FOLDER "${CMAKE_BINARY_DIR}/atelie")
target_link_libraries(atelie PRIVATE atelie::editor)
