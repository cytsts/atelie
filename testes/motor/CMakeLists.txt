# SPDX-License-Identifier: MIT
add_executable(atelie_units units.cpp)
atelie_defaults(atelie_units)
target_link_libraries(atelie_units PRIVATE atelie::engine)
add_test(NAME units COMMAND atelie_units "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf")

add_test(NAME images COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/images.py" $<TARGET_FILE:atelie_images>)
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
add_test(NAME window COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/window.py" $<TARGET_FILE:ola> "${CMAKE_BINARY_DIR}")
add_test(NAME input COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/input.py" $<TARGET_FILE:atelie_input>)
add_test(NAME panel COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/panel.py" $<TARGET_FILE:atelie_panel>)
set_tests_properties(shaders PROPERTIES RUN_SERIAL TRUE)
set_tests_properties(window input panel PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60 RUN_SERIAL TRUE LABELS gpu)
