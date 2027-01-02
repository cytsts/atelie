# SPDX-License-Identifier: MIT
add_test(NAME models COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/photos.py" $<TARGET_FILE:modelos> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}" $<TARGET_FILE:cena>)
set_tests_properties(models PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK modelos LABELS gpu)

# Trocar de nível e de tamanho com uma cena 3D aberta.
add_executable(atelie_levels levels.cpp)
atelie_defaults(atelie_levels)
atelie_program(atelie_levels FOLDER "${CMAKE_BINARY_DIR}/levels" SHADERS "${ATELIE_ENGINE_DIR}/view/shaders/view.list")
add_test(NAME models-levels COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/levels.py" $<TARGET_FILE:atelie_levels> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(models-levels PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK levels LABELS gpu)

# As peças soltas também na placa imitada pelo processador, onde ela está instalada. As duas mil cópias levariam minutos nela.
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
if(lavapipe)
  list(GET lavapipe 0 lavapipe)
  add_test(NAME models-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/photos.py" $<TARGET_FILE:modelos> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}" $<TARGET_FILE:cena> --soltos)
  set_tests_properties(models-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK modelos LABELS software ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME models-levels-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/levels.py" $<TARGET_FILE:atelie_levels> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}/sem-placa")
  set_tests_properties(models-levels-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK levels LABELS software ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
endif()

# A peça que o Blender ao lado entrega pela memória: aparece igual à do arquivo, e a de doze mil triângulos fica pronta em até 50 ms. Pulado onde ele não existe.
add_test(NAME models_beside COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/beside.py" $<TARGET_FILE:modelos> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}" "${CMAKE_SOURCE_DIR}/pontes/blender")
set_tests_properties(models_beside PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK "modelos;blender" LABELS gpu)
