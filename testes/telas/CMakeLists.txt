# SPDX-License-Identifier: MIT
# As telas do jogo: as contas, sem placa nem janela, e depois a foto e a janela de verdade.
add_executable(atelie_screens_test screens.cpp)
atelie_defaults(atelie_screens_test)
target_link_libraries(atelie_screens_test PRIVATE atelie::script atelie::engine)
add_test(NAME screens COMMAND atelie_screens_test "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf" "${CMAKE_SOURCE_DIR}/exemplos/telas/arquivos" "${CMAKE_SOURCE_DIR}/docs/telas.md")
file(GLOB screens CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/exemplos/telas/arquivos/*.tela.toml")
set_tests_properties(screens PROPERTIES REQUIRED_FILES "${CMAKE_SOURCE_DIR}/docs/telas.md;${screens}")

# Na placa de vídeo, em três tamanhos de janela: deitada, pequena e em pé, cada uma com um recorte.
add_executable(atelie_screens drawn.cpp)
atelie_defaults(atelie_screens)
atelie_program(atelie_screens FOLDER "${CMAKE_BINARY_DIR}/screens")
target_include_directories(atelie_screens PRIVATE ../motor)
target_link_libraries(atelie_screens PRIVATE atelie::core)
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
function(screen_tests suffix label environment)
  foreach(size 1920x1080 640x360 450x900)
    add_test(NAME screens_drawn-${size}${suffix} COMMAND atelie_screens --sem-janela --tela ${size} --recorte 40,60,25,30)
    set_tests_properties(screens_drawn-${size}${suffix} PROPERTIES TIMEOUT 240 RESOURCE_LOCK screens LABELS ${label} ENVIRONMENT "${environment}")
  endforeach()
  add_test(NAME screens_window${suffix} COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/window.py" $<TARGET_FILE:atelie_screens> $<TARGET_FILE:telas> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/fotos-telas${suffix}")
  set_tests_properties(screens_window${suffix} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK "screens;telas" LABELS ${label} ENVIRONMENT "${environment}")
endfunction()
screen_tests("" gpu "")
if(lavapipe)                                                # e na placa imitada pelo processador, onde ela está instalada
  list(GET lavapipe 0 lavapipe)
  screen_tests(-no-card software "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
endif()
