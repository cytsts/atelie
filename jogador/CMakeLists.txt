# SPDX-License-Identifier: MIT
# atelie::game   o jogo 2D rodando: abre a pasta de um projeto e junta cena, imagens, quadros, azulejos e scripts; roda sem placa e sem janela: do motor, só usa as contas da entrada
add_library(atelie_game STATIC src/conversation.cpp src/debugger.cpp src/game.cpp src/game_effects.cpp src/game_events.cpp src/game_maps.cpp src/game_options.cpp src/game_screens.cpp src/game_trial.cpp src/modules.cpp src/physics.cpp src/show.cpp)
add_library(atelie::game ALIAS atelie_game)
atelie_defaults(atelie_game)
target_include_directories(atelie_game PUBLIC include)
target_link_libraries(atelie_game PUBLIC atelie::script atelie::engine atelie::sound PRIVATE atelie::sound_script atelie::physics2d_tiles)
set_source_files_properties(src/physics.cpp PROPERTIES COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off")  # o que entra na física também se arredonda igual em toda máquina

# O jogador: o programa que mostra o jogo, com janela ou sem ela.
add_executable(jogador src/main.cpp)
atelie_defaults(jogador)
atelie_program(jogador FOLDER "${CMAKE_BINARY_DIR}/jogador")
target_link_libraries(jogador PRIVATE atelie::game)
# Só com este arquivo ao lado do jogador o F9 abre a tela de provas. O exportar.py leva o que está na lista dele, e este não está: no pacote ela não abre.
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/jogador/provas.txt" CONTENT "Com este arquivo aqui, F9 abre a tela de provas do jogo: docs/eventos.md. O pacote exportado não o leva.\n")
