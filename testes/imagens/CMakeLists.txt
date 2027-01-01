# SPDX-License-Identifier: MIT
# As contas, sem placa de vídeo: rodam em toda máquina.
add_executable(atelie_sprites_math arrange.cpp)
atelie_defaults(atelie_sprites_math)
target_link_libraries(atelie_sprites_math PRIVATE atelie::common)
add_test(NAME sprites COMMAND atelie_sprites_math)

# O que chega à tela, conferido na foto, sem janela.
add_executable(atelie_sprites drawn.cpp)
atelie_defaults(atelie_sprites)
atelie_program(atelie_sprites FOLDER "${CMAKE_BINARY_DIR}/sprites")
add_test(NAME sprites_drawn COMMAND atelie_sprites)
set_tests_properties(sprites_drawn PROPERTIES TIMEOUT 240 RESOURCE_LOCK sprites LABELS gpu)

# O que chega à tela, também na placa imitada pelo processador, onde ela está instalada: é outro programa a desenhar, e o ponto tem de cair no mesmo lugar.
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
if(lavapipe)
  list(GET lavapipe 0 lavapipe)
  add_test(NAME sprites_drawn-no-card COMMAND atelie_sprites)
  set_tests_properties(sprites_drawn-no-card PROPERTIES TIMEOUT 240 RESOURCE_LOCK sprites LABELS software ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
endif()
