# SPDX-License-Identifier: MIT
# atelie::game   o jogo 2D rodando: abre a pasta de um projeto e junta cena, imagens, quadros, azulejos e scripts; roda sem placa e sem janela: do motor, só usa as contas da entrada
# atelie::stage  o que se vê de uma cena 2D: imagens, camadas, mapas e câmera; é por ela que o jogo e a vista do editor mostram a mesma coisa
add_library(atelie_stage STATIC src/stage.cpp)
add_library(atelie::stage ALIAS atelie_stage)
atelie_defaults(atelie_stage)
target_include_directories(atelie_stage PUBLIC include)
target_link_libraries(atelie_stage PUBLIC atelie::core atelie::engine)

add_library(atelie_game STATIC src/conversation.cpp src/debugger.cpp src/extensions.cpp src/game.cpp src/game_effects.cpp src/game_events.cpp src/game_maps.cpp src/game_options.cpp src/game_screens.cpp src/game_trial.cpp src/load_library_$<IF:$<BOOL:${ANDROID}>,android,linux>.cpp src/modules.cpp src/physics.cpp)
add_library(atelie::game ALIAS atelie_game)
atelie_defaults(atelie_game)
target_include_directories(atelie_game PUBLIC include)
target_link_libraries(atelie_game PUBLIC atelie::stage atelie::script atelie::engine atelie::sound PRIVATE atelie::sound_script atelie::physics2d_tiles ${CMAKE_DL_LIBS})
# As extensões em C++: o programa mostra a elas só os nomes do Ateliê, e com o que foi feito fica em extensao.txt, ao lado dele: é o que ferramentas/extensao.py usa para compilar uma igual
target_compile_definitions(atelie_game PUBLIC ATELIE_GAME_VERSION="${ATELIE_VERSION}")
if(NOT ANDROID)                                             # no celular não há extensões: o sistema só abre código que veio no APK
  target_link_options(atelie_game INTERFACE "LINKER:--dynamic-list=${CMAKE_CURRENT_SOURCE_DIR}/extensoes.ld")
endif()
set_source_files_properties(src/extensions.cpp PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/extensoes.ld")
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/jogador/extensao.txt" CONTENT "compilador=${CMAKE_CXX_COMPILER}
pastas=$<JOIN:$<TARGET_PROPERTY:atelie_game,INCLUDE_DIRECTORIES>,;>
definicoes=$<JOIN:$<TARGET_PROPERTY:atelie_game,COMPILE_DEFINITIONS>,;>
")
set_source_files_properties(src/physics.cpp PROPERTIES COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off")  # o que entra na física também se arredonda igual em toda máquina

# O jogador: o programa que mostra o jogo, com janela ou sem ela.
atelie_executable(jogador src/main.cpp)
atelie_defaults(jogador)
atelie_program(jogador FOLDER "${CMAKE_BINARY_DIR}/jogador")
target_link_libraries(jogador PRIVATE atelie::game)
# Só com este arquivo ao lado do jogador o F9 abre a tela de provas. O exportar.py leva o que está na lista dele, e este não está: no pacote ela não abre.
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/jogador/provas.txt" CONTENT "Com este arquivo aqui, F9 abre a tela de provas do jogo: docs/eventos.md. O pacote exportado não o leva.\n")
