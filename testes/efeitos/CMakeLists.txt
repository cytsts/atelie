# SPDX-License-Identifier: MIT
# As contas, sem placa de vídeo, e cada exemplo do guia, rodado: em toda máquina.
add_executable(atelie_effects_test effects.cpp)
atelie_defaults(atelie_effects_test)
target_link_libraries(atelie_effects_test PRIVATE atelie::script)
add_test(NAME effects COMMAND atelie_effects_test "${CMAKE_SOURCE_DIR}/docs/movimentos-e-efeitos.md")
set_tests_properties(effects PROPERTIES REQUIRED_FILES "${CMAKE_SOURCE_DIR}/docs/movimentos-e-efeitos.md")

# O que chega à tela, conferido na foto, sem janela.
add_executable(atelie_effects drawn.cpp)
atelie_defaults(atelie_effects)
atelie_program(atelie_effects FOLDER "${CMAKE_BINARY_DIR}/effects")
target_link_libraries(atelie_effects PRIVATE atelie::script)
add_test(NAME effects_drawn COMMAND atelie_effects)
set_tests_properties(effects_drawn PROPERTIES TIMEOUT 240 RESOURCE_LOCK effects LABELS gpu)

# O exemplo: a mesma foto em duas voltas e na janela, cada efeito aparece e cada um se desliga, e cabe no teto de tempo.
add_test(NAME effects_photos COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/photos.py" $<TARGET_FILE:efeitos> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(effects_photos PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK efeitos LABELS gpu)

# Também na placa imitada pelo processador, onde ela está instalada.
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
if(lavapipe)
  list(GET lavapipe 0 lavapipe)
  add_test(NAME effects_drawn-no-card COMMAND atelie_effects)
  set_tests_properties(effects_drawn-no-card PROPERTIES TIMEOUT 240 RESOURCE_LOCK effects LABELS software ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
endif()
