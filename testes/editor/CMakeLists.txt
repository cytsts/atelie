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

# A cena 2D na vista: o que aparece e onde, escolher, levar, girar e desfazer. Só contas.
add_executable(atelie_flat_test flat.cpp)
atelie_defaults(atelie_flat_test)
target_link_libraries(atelie_flat_test PRIVATE atelie::flat)
add_test(NAME flat COMMAND atelie_flat_test "${CMAKE_CURRENT_BINARY_DIR}")

# Os arquivos do projeto: a árvore, criar, mudar o nome, a lixeira e o que é recusado. Só contas e disco.
add_executable(atelie_files_test files.cpp)
atelie_defaults(atelie_files_test)
target_link_libraries(atelie_files_test PRIVATE atelie::files)
add_test(NAME files COMMAND atelie_files_test "${CMAKE_CURRENT_BINARY_DIR}" "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf")
set_tests_properties(files PROPERTIES TIMEOUT 60)

# A janela de arquivos do sistema, contra um portal de mentira: nenhuma abre.
add_executable(atelie_system_dialog_test system_dialog.cpp)
atelie_defaults(atelie_system_dialog_test)
target_link_libraries(atelie_system_dialog_test PRIVATE atelie::system_dialog)
add_test(NAME system-dialog COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/system_dialog.py" $<TARGET_FILE:atelie_system_dialog_test>)
set_tests_properties(system-dialog PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

add_executable(atelie_card_table_test card_table.cpp)
atelie_defaults(atelie_card_table_test)
target_link_libraries(atelie_card_table_test PRIVATE atelie::card_table)
add_test(NAME card_table COMMAND atelie_card_table_test "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas" "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf")

# O painel dos eventos sem código, por contas: o pincel monta os quadros, e os toques são nos lugares que ele diz.
add_executable(atelie_event_panel_test event_panel.cpp)
atelie_defaults(atelie_event_panel_test)
target_link_libraries(atelie_event_panel_test PRIVATE atelie::event_panel)
add_test(NAME event_panel COMMAND atelie_event_panel_test "${CMAKE_CURRENT_BINARY_DIR}/event-panel" "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf")
set_tests_properties(event_panel PROPERTIES TIMEOUT 60)

# O jogo noutra janela, o registro e os testes do projeto: processos de verdade, com um filho de mentira, e sem tela.
add_executable(atelie_run_panels_test run_panels.cpp)
atelie_defaults(atelie_run_panels_test)
target_link_libraries(atelie_run_panels_test PRIVATE atelie::run_panels)
add_test(NAME run_panels COMMAND atelie_run_panels_test "${CMAKE_CURRENT_BINARY_DIR}/run-panels" $<TARGET_FILE:testar> "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf")
set_tests_properties(run_panels PROPERTIES TIMEOUT 120)

# O depurador na janela, contra o jogador de verdade sem janela; e o pacote para Linux, igual ao do comando.
add_executable(atelie_debug_panel_test debug_panel.cpp)
atelie_defaults(atelie_debug_panel_test)
target_link_libraries(atelie_debug_panel_test PRIVATE atelie::run_panels)
add_test(NAME debug_panel COMMAND atelie_debug_panel_test "${CMAKE_CURRENT_BINARY_DIR}/debug-panel" $<TARGET_FILE:jogador> "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf")
add_executable(atelie_export_panel_test export_panel.cpp)
atelie_defaults(atelie_export_panel_test)
target_link_libraries(atelie_export_panel_test PRIVATE atelie::run_panels)
add_test(NAME export_panel COMMAND atelie_export_panel_test "${CMAKE_CURRENT_BINARY_DIR}/export-panel" $<TARGET_FILE:jogador> "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf" "${PROJECT_SOURCE_DIR}/ferramentas/exportar.py")
set_tests_properties(debug_panel export_panel PROPERTIES TIMEOUT 240 RESOURCE_LOCK jogador)

# Jogar uma cópia da cena: scripts, física, começo pedido e erro, também só por contas.
add_executable(atelie_play_test play.cpp)
atelie_defaults(atelie_play_test)
target_link_libraries(atelie_play_test PRIVATE atelie::arrange atelie::play)
add_test(NAME play COMMAND atelie_play_test "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(play PROPERTIES TIMEOUT 60)

# Pintar o mapa de azulejos, e quem recebe o teclado: só contas.
add_executable(atelie_paint_test paint.cpp)
atelie_defaults(atelie_paint_test)
target_link_libraries(atelie_paint_test PRIVATE atelie::arrange)
add_test(NAME paint COMMAND atelie_paint_test)

# A janela do editor, numa tela virtual (Xvfb): nada aparece nem mexe na tela de quem usa.
add_executable(atelie_editor_window window.cpp)
atelie_defaults(atelie_editor_window)
add_dependencies(atelie_editor_window jogador testar)     # o F5 numa cena 2D abre um, e o painel Testes o outro
atelie_program(atelie_editor_window FOLDER "${CMAKE_BINARY_DIR}/editor-window" SHADERS "${ATELIE_EDITOR_SHADERS}")
target_include_directories(atelie_editor_window PRIVATE ../motor)
target_link_libraries(atelie_editor_window PRIVATE atelie::editor)
add_test(NAME editor COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/window.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")
# Montar a cena nela: escolher, arrastar a alça até o ponto de encaixe, girar, escrever o número, desfazer.
add_test(NAME editor-assemble COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/assemble.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor-assemble PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")
# Muitos passos nela, com o mouse e o teclado: criar, arrastar, duplicar e apagar; um Ctrl+Z por passo, e o arquivo gravado volta igual, byte a byte.
# O último argumento é o número de voltas, de onze passos cada: nove dão cem. Sem placa bastam três, que são 34: cada quadro lá custa muito mais.
add_test(NAME editor-undo COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/undo.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}" 9)
set_tests_properties(editor-undo PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300 LABELS gpu RESOURCE_LOCK "editor-window;atelie")
# Jogar nela: F5, a cena mexe pelo script e pela física, F5 de novo, e o arquivo gravado é igual; de outro lugar e estado; e o script com erro.
add_test(NAME editor-play COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/play.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor-play PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")

# A tabela das fichas na mesma janela: escolher o tipo, escrever numa célula, ver a recusa, criar, apagar, desfazer e rolar.
add_test(NAME editor_cards COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/cards.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}" "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas")
set_tests_properties(editor_cards PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")

# De quem é o teclado, com a vista e a tabela lado a lado: a que está em uso, e só ela.
add_test(NAME editor_keyboard COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/keyboard.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}" "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas")
set_tests_properties(editor_keyboard PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")

# As três mesas em seguida: uma ficha, o mapa e uma peça, com desfazer, gravar e jogar; nada vai para a mesa errada.
add_test(NAME editor-desks COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/desks.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}" "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas")
set_tests_properties(editor-desks PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")

# Pintar um mapa de azulejos nela, com o mouse e o teclado, e conferir o arquivo gravado e a foto.
add_test(NAME editor-paint COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/paint.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor-paint PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")
# Pintar nela o que o jogo entende: as regras de cada azulejo, as regiões, as passagens de um mapa para outro, o fundo e a volta.
add_test(NAME editor-world COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/world.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor-world PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")

# Montar um evento nela: do projeto novo a um baú que dá um item, e o jogador o abre. As fotos do guia saem daqui.
set(EVENTS_BY_HAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/events.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:jogador> $<TARGET_FILE:atelie_compare>)
add_test(NAME editor-events COMMAND ${EVENTS_BY_HAND} "${CMAKE_BINARY_DIR}/eventos-fotos")
set_tests_properties(editor-events PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 400 LABELS gpu RESOURCE_LOCK "editor-window;atelie")

# A arte vem da pasta do projeto.toml, também para o mapa e a cena de subpasta; e o que não abre diz por quê, e sai com erro.
add_test(NAME editor-root COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/root.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor-root PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")

# O painel Arquivos: abrir de tudo com um clique, criar, mudar o nome, a lixeira, outro projeto, e a pergunta de antes de perder mudança.
add_test(NAME editor-files COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/files.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor-files PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")
add_test(NAME editor-files-maps COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/files.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}" mapas)
set_tests_properties(editor-files-maps PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")
# Do projeto novo ao pacote que roda, sem fechar a janela: a prova do marco.
add_test(NAME editor-files-game COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/files.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}" jogo)
set_tests_properties(editor-files-game PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie;jogador")

# A cena 2D nela: escolher, levar, girar, duplicar, criar, apagar e andar com a vista; desfeito tudo, o arquivo volta igual, byte a byte.
add_test(NAME editor-flat COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/flat.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor-flat PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;atelie")
# E a vista contra a foto do jogador, na mesma câmera, com as cenas das demos.
set(flat_games "${CMAKE_SOURCE_DIR}/demos/damas" "${CMAKE_SOURCE_DIR}/demos/xadrez" "${CMAKE_SOURCE_DIR}/demos/jogo-da-velha" "${CMAKE_SOURCE_DIR}/demos/domino" "${CMAKE_SOURCE_DIR}/demos/barro-e-brasa")
add_test(NAME editor-flat-photos COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/flat_photos.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:jogador> "${CMAKE_BINARY_DIR}" ${flat_games})
set_tests_properties(editor-flat-photos PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;jogador")

# O jogo noutra janela, o registro dele e os testes do projeto, com o mouse e o teclado.
add_test(NAME editor-run COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/run.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor-run PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;jogador")

# O depurador e o pacote nela: parar num ponto, mudar um valor, parar no erro; e exportar, com a pasta aberta no fim.
add_test(NAME editor-debug COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/debug.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}")
set_tests_properties(editor-debug PROPERTIES REQUIRED_FILES "${PROJECT_SOURCE_DIR}/ferramentas/exportar.py;$<TARGET_FILE:jogador>" SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK "editor-window;jogador")

# O mesmo na placa imitada pelo processador (lavapipe, do Mesa), onde ela está instalada.
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
if(lavapipe)
  list(GET lavapipe 0 lavapipe)
  add_test(NAME editor_cards-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/cards.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/sem-placa" "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas")
  set_tests_properties(editor_cards-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor_keyboard-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/keyboard.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}/sem-placa" "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas")
  set_tests_properties(editor_keyboard-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/window.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-assemble-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/assemble.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-assemble-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-undo-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/undo.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/sem-placa" 3)
  set_tests_properties(editor-undo-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-play-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/play.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-play-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-desks-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/desks.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}/sem-placa" "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas")
  set_tests_properties(editor-desks-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-paint-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/paint.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-paint-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-world-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/world.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-world-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-events-no-card COMMAND ${EVENTS_BY_HAND} "${CMAKE_BINARY_DIR}/sem-placa/eventos-fotos")
  set_tests_properties(editor-events-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 400 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-root-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/root.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-root-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-files-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/files.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-files-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-files-maps-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/files.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}/sem-placa" mapas)
  set_tests_properties(editor-files-maps-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-files-game-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/files.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}/sem-placa" jogo)
  set_tests_properties(editor-files-game-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie;jogador" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-flat-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/flat.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-flat-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;atelie" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-flat-photos-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/flat_photos.py" $<TARGET_FILE:atelie_editor_window> $<TARGET_FILE:jogador> "${CMAKE_BINARY_DIR}/sem-placa" ${flat_games})
  set_tests_properties(editor-flat-photos-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;jogador" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-run-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/run.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-run-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;jogador" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME editor-debug-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/debug.py" $<TARGET_FILE:atelie_editor_window> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(editor-debug-no-card PROPERTIES REQUIRED_FILES "${PROJECT_SOURCE_DIR}/ferramentas/exportar.py;$<TARGET_FILE:jogador>" SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK "editor-window;jogador" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
endif()
