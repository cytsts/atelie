# SPDX-License-Identifier: MIT
# atelie::dock     a arrumação dos painéis e o desenho dela com o pincel; não precisa de placa de vídeo nem de janela
# atelie::editor   a janela do editor, por cima do motor
add_library(atelie_dock STATIC src/dock.cpp src/dock_view.cpp)
add_library(atelie::dock ALIAS atelie_dock)
atelie_defaults(atelie_dock)
target_include_directories(atelie_dock PUBLIC include)
target_link_libraries(atelie_dock PUBLIC atelie_common)

# atelie::card_table   a tabela das fichas do jogo num painel: as contas e o desenho com o pincel; também sem placa de vídeo nem janela
add_library(atelie_card_table STATIC src/card_table.cpp)
add_library(atelie::card_table ALIAS atelie_card_table)
atelie_defaults(atelie_card_table)
target_link_libraries(atelie_card_table PUBLIC atelie_dock atelie_core)

add_library(atelie_editor STATIC src/editor_window.cpp)
add_library(atelie::editor ALIAS atelie_editor)
atelie_defaults(atelie_editor)
target_link_libraries(atelie_editor PUBLIC atelie_dock atelie_card_table atelie::engine)

add_executable(atelie main.cpp)
atelie_defaults(atelie)
atelie_program(atelie FOLDER "${CMAKE_BINARY_DIR}/atelie")
target_link_libraries(atelie PRIVATE atelie::editor)
