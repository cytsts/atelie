# SPDX-License-Identifier: MIT
# O vigia, sem placa de vídeo: roda em toda máquina.
add_executable(atelie_watch_test watch.cpp)
atelie_defaults(atelie_watch_test)
target_link_libraries(atelie_watch_test PRIVATE atelie::live)
add_test(NAME file_watch COMMAND atelie_watch_test "${CMAKE_CURRENT_BINARY_DIR}/vigia")

# Sair no meio de uma leitura, sem placa. Preso, o programa não acaba nunca: o prazo é a prova.
add_executable(atelie_live_exit_test live_exit.cpp)
atelie_defaults(atelie_live_exit_test)
target_link_libraries(atelie_live_exit_test PRIVATE atelie::live)
add_test(NAME live_exit COMMAND atelie_live_exit_test "${CMAKE_CURRENT_BINARY_DIR}/saida" sair)
add_test(NAME live_exit_stop COMMAND atelie_live_exit_test "${CMAKE_CURRENT_BINARY_DIR}/saida" parar)
set_tests_properties(live_exit live_exit_stop PROPERTIES TIMEOUT 60)

# A imagem trocada no meio dos quadros, com placa e sem janela: nenhum quadro mostra outra coisa, e a nova chega em até um segundo.
add_executable(atelie_live_test live.cpp)
atelie_defaults(atelie_live_test)
atelie_program(atelie_live_test FOLDER "${CMAKE_BINARY_DIR}/live")
target_link_libraries(atelie_live_test PRIVATE atelie::live)
add_test(NAME live_images COMMAND atelie_live_test --sem-janela --tela 320x240 "${CMAKE_CURRENT_BINARY_DIR}/viva")
set_tests_properties(live_images PROPERTIES TIMEOUT 240 RESOURCE_LOCK live LABELS gpu)

# A janela do editor, aberta numa tela virtual (Xvfb) enquanto a imagem é salva.
add_test(NAME live_editor COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/window.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(live_editor PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")

# O mesmo na placa imitada pelo processador (lavapipe, do Mesa), onde ela está instalada.
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
if(lavapipe)
  list(GET lavapipe 0 lavapipe)
  add_test(NAME live_images-no-card COMMAND atelie_live_test --sem-janela --tela 320x240 "${CMAKE_CURRENT_BINARY_DIR}/viva-sem-placa")
  set_tests_properties(live_images-no-card PROPERTIES TIMEOUT 240 RESOURCE_LOCK live LABELS software ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
endif()
