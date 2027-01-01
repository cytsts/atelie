# SPDX-License-Identifier: MIT
# As contas, sem placa de vídeo: rodam em toda máquina.
add_executable(atelie_sprites_math arrange.cpp)
atelie_defaults(atelie_sprites_math)
target_link_libraries(atelie_sprites_math PRIVATE atelie::common)
add_test(NAME sprites COMMAND atelie_sprites_math)

# A animação em quadros, só com números, e o arquivo dela em texto.
add_executable(atelie_frames_test frames.cpp)
atelie_defaults(atelie_frames_test)
target_link_libraries(atelie_frames_test PRIVATE atelie::core)
add_test(NAME frames COMMAND atelie_frames_test "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(frames PROPERTIES REQUIRED_FILES "${CMAKE_CURRENT_SOURCE_DIR}/heroi.quadros.toml")

# O que chega à tela, conferido na foto, sem janela.
add_executable(atelie_sprites drawn.cpp)
atelie_defaults(atelie_sprites)
atelie_program(atelie_sprites FOLDER "${CMAKE_BINARY_DIR}/sprites")
add_test(NAME sprites_drawn COMMAND atelie_sprites)
set_tests_properties(sprites_drawn PROPERTIES TIMEOUT 240 RESOURCE_LOCK sprites LABELS gpu)

# O exemplo: a mesma foto em duas voltas e na janela, e as dez mil imagens dentro do teto de tempo.
add_test(NAME sprites_photos COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/photos.py" $<TARGET_FILE:imagens> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(sprites_photos PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK imagens LABELS gpu)

# O que chega à tela, também na placa imitada pelo processador, onde ela está instalada: é outro programa a desenhar, e o ponto tem de cair no mesmo lugar.
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
if(lavapipe)
  list(GET lavapipe 0 lavapipe)
  add_test(NAME sprites_drawn-no-card COMMAND atelie_sprites)
  set_tests_properties(sprites_drawn-no-card PROPERTIES TIMEOUT 240 RESOURCE_LOCK sprites LABELS software ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
endif()
