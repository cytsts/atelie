# SPDX-License-Identifier: MIT
# O mapa de azulejos na placa de vídeo, conferido ponto por ponto na foto, sem janela. As contas dele, sem placa, estão em testes/nucleo.
add_executable(atelie_tiles drawn.cpp)
atelie_defaults(atelie_tiles)
atelie_program(atelie_tiles FOLDER "${CMAKE_BINARY_DIR}/tiles")
target_link_libraries(atelie_tiles PRIVATE atelie::core)
add_test(NAME tilemap_drawn COMMAND atelie_tiles)
set_tests_properties(tilemap_drawn PROPERTIES TIMEOUT 240 RESOURCE_LOCK tiles LABELS gpu)

# O exemplo: a mesma foto em duas voltas e na janela, e uma tela do mapa de mil por mil dentro do teto de tempo.
add_test(NAME tilemap_photos COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/photos.py" $<TARGET_FILE:azulejos> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(tilemap_photos PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK azulejos LABELS gpu)

# Também na placa imitada pelo processador, onde ela está instalada: é outro programa a desenhar, e o azulejo tem de cair no mesmo lugar.
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
if(lavapipe)
  list(GET lavapipe 0 lavapipe)
  add_test(NAME tilemap_drawn-no-card COMMAND atelie_tiles)
  set_tests_properties(tilemap_drawn-no-card PROPERTIES TIMEOUT 240 RESOURCE_LOCK tiles LABELS software ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
endif()
