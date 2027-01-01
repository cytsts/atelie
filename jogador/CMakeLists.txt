# SPDX-License-Identifier: MIT
# atelie::game   o jogo 2D rodando: abre a pasta de um projeto e junta cena, imagens, quadros, azulejos e scripts; roda sem placa e sem janela: do motor, só usa as contas da entrada
add_library(atelie_game STATIC src/game.cpp src/game_effects.cpp src/modules.cpp src/show.cpp)
add_library(atelie::game ALIAS atelie_game)
atelie_defaults(atelie_game)
target_include_directories(atelie_game PUBLIC include)
target_link_libraries(atelie_game PUBLIC atelie::script atelie::engine atelie::sound PRIVATE atelie::sound_script)

# O jogador: o programa que mostra o jogo, com janela ou sem ela.
add_executable(jogador src/main.cpp)
atelie_defaults(jogador)
atelie_program(jogador FOLDER "${CMAKE_BINARY_DIR}/jogador")
target_link_libraries(jogador PRIVATE atelie::game)
