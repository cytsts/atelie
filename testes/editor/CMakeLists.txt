# SPDX-License-Identifier: MIT
add_executable(atelie_dock_test dock.cpp)
atelie_defaults(atelie_dock_test)
target_link_libraries(atelie_dock_test PRIVATE atelie::dock)
add_test(NAME dock COMMAND atelie_dock_test "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf")

add_executable(atelie_arrange_test arrange.cpp)
atelie_defaults(atelie_arrange_test)
target_link_libraries(atelie_arrange_test PRIVATE atelie::arrange)
add_test(NAME arrange COMMAND atelie_arrange_test "${CMAKE_CURRENT_BINARY_DIR}")

# Criar, duplicar, apagar e cem passos desfeitos sem perda: só contas, também sem placa nem janela.
add_executable(atelie_undo_test undo.cpp)
atelie_defaults(atelie_undo_test)
target_link_libraries(atelie_undo_test PRIVATE atelie::arrange)
add_test(NAME undo COMMAND atelie_undo_test "${CMAKE_CURRENT_BINARY_DIR}")

# Jogar uma cópia da cena: scripts, física, começo pedido e erro, também só por contas.
add_executable(atelie_play_test play.cpp)
atelie_defaults(atelie_play_test)
target_link_libraries(atelie_play_test PRIVATE atelie::arrange atelie::play)
add_test(NAME play COMMAND atelie_play_test "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(play PROPERTIES TIMEOUT 60)

# A janela do editor, numa tela virtual (Xvfb): nada aparece nem mexe na tela de quem usa.
add_executable(atelie_editor_window window.cpp)
atelie_defaults(atelie_editor_window)
atelie_program(atelie_editor_window FOLDER "${CMAKE_BINARY_DIR}/editor-window" SHADERS "${ATELIE_EDITOR_SHADERS}")
target_include_directories(atelie_editor_window PRIVATE ../motor)
target_link_libraries(atelie_editor_window PRIVATE atelie::editor)
add_test(NAME editor COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/window.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")
# Montar a cena nela: escolher, arrastar a alça até o ponto de encaixe, girar, escrever o número, desfazer.
add_test(NAME editor-assemble COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/assemble.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor-assemble PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")
# Cem passos nela, com o mouse e o teclado: criar, arrastar, duplicar e apagar; cem vezes Ctrl+Z, e o arquivo gravado volta igual, byte a byte.
add_test(NAME editor-undo COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/undo.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor-undo PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300 LABELS gpu RESOURCE_LOCK "editor-window;atelie")
# Jogar nela: F5, a cena mexe pelo script e pela física, F5 de novo, e o arquivo gravado é igual; de outro lugar e estado; e o script com erro.
add_test(NAME editor-play COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/play.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor-play PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")

# O mesmo na placa imitada pelo processador (lavapipe, do Mesa), onde ela está instalada.
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
if(lavapipe)
  list(GET lavapipe 0 lavapipe)
  add_test(NAME editor-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/window.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-assemble-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/assemble.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-assemble-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-undo-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/undo.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-undo-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-play-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/play.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-play-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
endif()
