# SPDX-License-Identifier: MIT
# O jogo rodando, só com números: projeto, scripts, câmera, quadros e módulos. Roda em toda máquina.
add_executable(atelie_game_test game.cpp)
atelie_defaults(atelie_game_test)
target_link_libraries(atelie_game_test PRIVATE atelie::game)
add_test(NAME game COMMAND atelie_game_test "${CMAKE_CURRENT_BINARY_DIR}/mundo")

# Os movimentos e efeitos ligados ao jogo: cenas pequenas, e o jogo de exemplo, que é o do guia.
add_executable(atelie_game_effects_test effects.cpp)
atelie_defaults(atelie_game_effects_test)
target_link_libraries(atelie_game_effects_test PRIVATE atelie::game)
add_test(NAME game_effects COMMAND atelie_game_effects_test "${CMAKE_CURRENT_BINARY_DIR}/efeitos")
file(GLOB_RECURSE table CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/exemplos/efeitos/jogo/*")
list(APPEND table "${CMAKE_SOURCE_DIR}/exemplos/efeitos/criar.py" "${CMAKE_SOURCE_DIR}/ferramentas/arte_2d.py" "${CMAKE_SOURCE_DIR}/docs/movimentos-e-efeitos.md")
add_test(NAME game_effects_example COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/effects.py" $<TARGET_FILE:atelie_game_effects_test>)
set_tests_properties(game_effects_example PROPERTIES REQUIRED_FILES "${table}")
add_test(NAME game_effects_photos COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/effects.py" $<TARGET_FILE:jogador> $<TARGET_FILE:atelie_compare>)
set_tests_properties(game_effects_photos PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK jogador LABELS gpu REQUIRED_FILES "${table}")

# O projeto que `novo.py` cria: anda, a câmera o segue e para na beira do mapa. Com placa, também nas fotos e na janela, com o teclado.
add_test(NAME game_new COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/new.py" $<TARGET_FILE:atelie_game_test>)
file(GLOB_RECURSE mold CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/ferramentas/moldes/*")
set(makers ${mold} "${CMAKE_SOURCE_DIR}/ferramentas/novo.py" "${CMAKE_SOURCE_DIR}/ferramentas/arte_2d.py" "${CMAKE_SOURCE_DIR}/ferramentas/comum.py")
set_tests_properties(game_new PROPERTIES REQUIRED_FILES "${makers}")
add_test(NAME player COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/player.py" $<TARGET_FILE:jogador> $<TARGET_FILE:atelie_compare>)
set_tests_properties(player PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK jogador LABELS gpu REQUIRED_FILES "${makers}")
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
if(lavapipe)
  list(GET lavapipe 0 lavapipe)
  add_test(NAME player-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/player.py" $<TARGET_FILE:jogador> $<TARGET_FILE:atelie_compare>)
  set_tests_properties(player-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK jogador LABELS software REQUIRED_FILES "${makers}" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME game_effects_photos-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/effects.py" $<TARGET_FILE:jogador> $<TARGET_FILE:atelie_compare>)
  set_tests_properties(game_effects_photos-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK jogador LABELS software REQUIRED_FILES "${table}" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
endif()
