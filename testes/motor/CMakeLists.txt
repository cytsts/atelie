# SPDX-License-Identifier: MIT
add_executable(atelie_units units.cpp)
atelie_defaults(atelie_units)
target_link_libraries(atelie_units PRIVATE atelie::engine)
add_test(NAME units COMMAND atelie_units "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf")

add_test(NAME images COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/images.py" $<TARGET_FILE:atelie_images>)
add_test(NAME paintings COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/paintings.py" $<TARGET_FILE:atelie_painting>)
add_test(NAME compare COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/compare.py" $<TARGET_FILE:atelie_compare>)

# A compilação já fez as sombras uma vez; aqui é a segunda, como acontece com quem muda uma delas.
add_test(NAME shaders COMMAND "${ATELIE_ENGINE_DIR}/assets.sh" "${CMAKE_BINARY_DIR}/input" "${ATELIE_ENGINE_DIR}/shaders/atelie.list")

# Os que abrem a placa de vídeo. A janela e o teclado são os de uma tela virtual (Xvfb): nada aparece nem mexe na tela de quem usa.
add_executable(atelie_input input.cpp)
atelie_defaults(atelie_input)
atelie_program(atelie_input FOLDER "${CMAKE_BINARY_DIR}/input")
add_executable(atelie_panel panel.cpp)
atelie_defaults(atelie_panel)
atelie_program(atelie_panel FOLDER "${CMAKE_BINARY_DIR}/panel")
add_executable(atelie_quality quality.cpp)
atelie_defaults(atelie_quality)
atelie_program(atelie_quality FOLDER "${CMAKE_BINARY_DIR}/quality")
add_executable(atelie_hidden hidden.cpp)
atelie_defaults(atelie_hidden)
atelie_program(atelie_hidden FOLDER "${CMAKE_BINARY_DIR}/hidden")
add_test(NAME watched COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/watched.py" "${CMAKE_MAKE_PROGRAM}" "${CMAKE_BINARY_DIR}/build.ninja" testes/motor/atelie_input-assets.ok)
add_test(NAME window COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/window.py" $<TARGET_FILE:ola> "${CMAKE_BINARY_DIR}")
add_test(NAME input COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/input.py" $<TARGET_FILE:atelie_input>)
add_test(NAME panel COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/panel.py" $<TARGET_FILE:atelie_panel>)
add_test(NAME quality COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/quality.py" $<TARGET_FILE:atelie_quality>)
set_tests_properties(window input panel quality PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu)
# O que está tapado: sem janela, a foto com a placa escolhendo é a mesma de quando tudo é desenhado. E numa placa sem o recurso, o desenho é o de antes.
add_test(NAME hidden COMMAND atelie_hidden --sem-janela)
add_test(NAME hidden-fallback COMMAND atelie_hidden --sem-janela --sem-recurso)
set_tests_properties(hidden hidden-fallback PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS gpu RESOURCE_LOCK hidden)
# Rodam juntos, cada um na sua tela. O mesmo programa não: ele escreve registros ao lado dele.
set_tests_properties(window PROPERTIES RESOURCE_LOCK ola)
set_tests_properties(input shaders PROPERTIES RESOURCE_LOCK input)
set_tests_properties(panel PROPERTIES RESOURCE_LOCK panel)
set_tests_properties(quality PROPERTIES RESOURCE_LOCK quality)

# Sem driver nenhum, o programa explica o que falta. Roda em toda máquina.
add_test(NAME no-driver COMMAND ola --sem-janela "${CMAKE_BINARY_DIR}/sem-driver.png")
set_tests_properties(no-driver PROPERTIES ENVIRONMENT "VK_DRIVER_FILES=/nao-ha;VK_ICD_FILENAMES=/nao-ha" RESOURCE_LOCK ola PASS_REGULAR_EXPRESSION "precisa de uma placa de vídeo")

# Os quatro de cima, na placa imitada pelo processador (lavapipe, do Mesa), onde ela está instalada. É como o Docker os roda.
file(GLOB ATELIE_LAVAPIPE /usr/share/vulkan/icd.d/lvp_icd*.json)
if(ATELIE_LAVAPIPE)
  list(GET ATELIE_LAVAPIPE 0 ATELIE_LAVAPIPE)
  add_test(NAME window-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/window.py" $<TARGET_FILE:ola> "${CMAKE_BINARY_DIR}")
  add_test(NAME input-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/input.py" $<TARGET_FILE:atelie_input>)
  add_test(NAME panel-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/panel.py" $<TARGET_FILE:atelie_panel>)
  add_test(NAME quality-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/quality.py" $<TARGET_FILE:atelie_quality>)
  set_tests_properties(window-no-card input-no-card panel-no-card quality-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software
    ENVIRONMENT "VK_DRIVER_FILES=${ATELIE_LAVAPIPE};VK_ICD_FILENAMES=${ATELIE_LAVAPIPE}")
  add_test(NAME hidden-no-card COMMAND atelie_hidden --sem-janela)
  set_tests_properties(hidden-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 LABELS software RESOURCE_LOCK hidden ENVIRONMENT "VK_DRIVER_FILES=${ATELIE_LAVAPIPE};VK_ICD_FILENAMES=${ATELIE_LAVAPIPE}")
  set_tests_properties(window-no-card PROPERTIES RESOURCE_LOCK ola)
  set_tests_properties(input-no-card PROPERTIES RESOURCE_LOCK input)
  set_tests_properties(panel-no-card PROPERTIES RESOURCE_LOCK panel)
  set_tests_properties(quality-no-card PROPERTIES RESOURCE_LOCK quality)
endif()
