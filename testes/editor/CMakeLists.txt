# SPDX-License-Identifier: MIT
add_executable(atelie_dock_test dock.cpp)
atelie_defaults(atelie_dock_test)
target_link_libraries(atelie_dock_test PRIVATE atelie::dock)
add_test(NAME dock COMMAND atelie_dock_test "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf")

add_executable(atelie_card_table_test card_table.cpp)
atelie_defaults(atelie_card_table_test)
target_link_libraries(atelie_card_table_test PRIVATE atelie::card_table)
add_test(NAME card_table COMMAND atelie_card_table_test "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas" "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf")

# A janela do editor, numa tela virtual (Xvfb): nada aparece nem mexe na tela de quem usa.
add_executable(atelie_editor_window window.cpp)
atelie_defaults(atelie_editor_window)
atelie_program(atelie_editor_window FOLDER "${CMAKE_BINARY_DIR}/editor-window")
target_include_directories(atelie_editor_window PRIVATE ../motor)
target_link_libraries(atelie_editor_window PRIVATE atelie::editor)
add_test(NAME editor COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/window.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")

# A tabela das fichas na mesma janela: escolher o tipo, escrever numa célula, ver a recusa, criar, apagar, desfazer e rolar.
add_test(NAME editor_cards COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/cards.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}" "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas")
set_tests_properties(editor_cards PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")

# O mesmo na placa imitada pelo processador (lavapipe, do Mesa), onde ela está instalada.
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
if(lavapipe)
  list(GET lavapipe 0 lavapipe)
  add_test(NAME editor_cards-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/cards.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/sem-placa" "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas")
  set_tests_properties(editor_cards-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/window.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
endif()
