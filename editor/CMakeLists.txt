# SPDX-License-Identifier: MIT
# atelie::dock     a arrumação dos painéis e o desenho dela com o pincel; não precisa de placa de vídeo nem de janela
# atelie::arrange  escolher, mover e alinhar as peças da cena, e pintar o mapa de azulejos: só as contas, também sem placa nem janela
# atelie::play     jogar uma cópia da cena, com os scripts e a física: também sem placa nem janela
# atelie::editor   a janela do editor, por cima do motor
add_library(atelie_dock STATIC src/dock.cpp src/dock_view.cpp src/focus.cpp)
add_library(atelie::dock ALIAS atelie_dock)
atelie_defaults(atelie_dock)
target_include_directories(atelie_dock PUBLIC include)
target_link_libraries(atelie_dock PUBLIC atelie_common)

add_library(atelie_arrange STATIC src/arrange.cpp src/handles.cpp src/map_desk.cpp src/shapes.cpp src/sight.cpp)
add_library(atelie::arrange ALIAS atelie_arrange)
atelie_defaults(atelie_arrange)
target_link_libraries(atelie_arrange PUBLIC atelie_dock atelie::core)

# atelie::card_table   a tabela das fichas do jogo num painel: as contas e o desenho com o pincel; também sem placa de vídeo nem janela
add_library(atelie_card_table STATIC src/card_table.cpp)
add_library(atelie::card_table ALIAS atelie_card_table)
atelie_defaults(atelie_card_table)
target_link_libraries(atelie_card_table PUBLIC atelie_dock atelie_core)

# atelie::event_panel  o painel dos eventos sem código: as contas e o desenho com o pincel; também sem placa de vídeo nem janela
add_library(atelie_event_panel STATIC src/event_panel.cpp)
add_library(atelie::event_panel ALIAS atelie_event_panel)
atelie_defaults(atelie_event_panel)
target_link_libraries(atelie_event_panel PUBLIC atelie_dock atelie::script)

# atelie::run_panels   o jogo noutra janela, o registro dele, o depurador, os testes do projeto e o pacote para Linux: processos à parte, as mesas e os painéis; também sem placa de vídeo nem janela
add_library(atelie_run_panels STATIC src/debug_desk.cpp src/debug_panel.cpp src/export_desk.cpp src/game_run.cpp src/log_desk.cpp src/run_panels.cpp src/tests_desk.cpp)
add_library(atelie::run_panels ALIAS atelie_run_panels)
atelie_defaults(atelie_run_panels)
target_link_libraries(atelie_run_panels PUBLIC atelie_dock atelie::script)

add_library(atelie_play STATIC src/play.cpp)
add_library(atelie::play ALIAS atelie_play)
atelie_defaults(atelie_play)
target_include_directories(atelie_play PUBLIC include)
target_link_libraries(atelie_play PUBLIC atelie::script PRIVATE atelie::solids)

# atelie::flat   a cena 2D na vista: as contas de mostrar, escolher, levar e girar, por cima do que o jogador mostra; também sem placa nem janela
add_library(atelie_flat STATIC src/flat_desk.cpp)
add_library(atelie::flat ALIAS atelie_flat)
atelie_defaults(atelie_flat)
target_link_libraries(atelie_flat PUBLIC atelie_arrange atelie::stage)

# atelie::files   os arquivos do projeto: a árvore, criar, mudar o nome, quem cita, a lixeira, o editor de texto de fora e o desenho do painel e das perguntas; também sem placa nem janela
add_library(atelie_files STATIC src/ask.cpp src/files_desk.cpp src/files_panel.cpp src/text_editor.cpp)
add_library(atelie::files ALIAS atelie_files)
atelie_defaults(atelie_files)
target_link_libraries(atelie_files PUBLIC atelie_dock atelie_core)

# atelie::system_dialog   a janela de arquivos do sistema, pelo portal do D-Bus. Só src/system_dialog.cpp conhece a nativefiledialog-extended: 1.4.1, commit
# 65b2f070a0fcfee0d453a64e770a217ab0b6ff4f, a pasta src e a licença dela. Só o editor a liga: o jogador não passa a pedir o D-Bus
find_library(ATELIE_DBUS NAMES libdbus-1.so.3 REQUIRED)
add_library(atelie_system_dialog STATIC src/system_dialog.cpp externos/nativefiledialog-extended/src/nfd_portal.cpp)
add_library(atelie::system_dialog ALIAS atelie_system_dialog)
atelie_defaults(atelie_system_dialog)
set_source_files_properties(externos/nativefiledialog-extended/src/nfd_portal.cpp PROPERTIES COMPILE_OPTIONS "-w" COMPILE_DEFINITIONS "NFD_PORTAL;NFD_X11")
target_include_directories(atelie_system_dialog PUBLIC include)
target_include_directories(atelie_system_dialog SYSTEM PRIVATE externos/nativefiledialog-extended/src/include ../motor/sistema)
target_link_libraries(atelie_system_dialog PUBLIC atelie_common PRIVATE "${ATELIE_DBUS}")

add_library(atelie_editor STATIC src/editor_files.cpp src/editor_window.cpp src/flat_view.cpp src/map_panel.cpp src/scene_view.cpp)
add_library(atelie::editor ALIAS atelie_editor)
atelie_defaults(atelie_editor)
target_include_directories(atelie_editor PRIVATE .)
target_link_libraries(atelie_editor PUBLIC atelie_arrange atelie_flat atelie_card_table atelie_event_panel atelie_files atelie_system_dialog atelie_play atelie_run_panels atelie::engine atelie::live PRIVATE atelie::summary)

# Todo programa que abre a janela do editor leva as sombras dela: atelie_program(... SHADERS "${ATELIE_EDITOR_SHADERS}").
set(ATELIE_EDITOR_SHADERS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/editor.list" CACHE INTERNAL "")
add_executable(atelie main.cpp)
atelie_defaults(atelie)
atelie_program(atelie FOLDER "${CMAKE_BINARY_DIR}/atelie" SHADERS "${ATELIE_EDITOR_SHADERS}")
target_link_libraries(atelie PRIVATE atelie::editor)
