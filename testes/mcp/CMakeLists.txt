# SPDX-License-Identifier: MIT
add_executable(atelie_json_test json.cpp)
atelie_defaults(atelie_json_test)
target_link_libraries(atelie_json_test PRIVATE atelie::mcp)
add_test(NAME json COMMAND atelie_json_test)
add_executable(atelie_mcp_test server.cpp)
atelie_defaults(atelie_mcp_test)
target_link_libraries(atelie_mcp_test PRIVATE atelie::mcp atelie::summary)
add_test(NAME mcp COMMAND atelie_mcp_test)
add_test(NAME mcp_client COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/client.py" $<TARGET_FILE:mcp> $<TARGET_FILE:cena> $<TARGET_FILE:foto> "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas")
set_tests_properties(mcp_client PROPERTIES REQUIRED_FILES "${CMAKE_SOURCE_DIR}/docs/mcp.md")
# Os eventos sem código: um agente monta um baú e uma loja num projeto que ainda não os tem.
add_test(NAME mcp_events COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/events.py" $<TARGET_FILE:mcp> $<TARGET_FILE:cena> $<TARGET_FILE:foto>)
set_tests_properties(mcp_events PROPERTIES TIMEOUT 60)

# A foto, que é a única coisa do servidor que precisa de placa: na de verdade e, onde está instalada, na imitada pelo processador.
add_test(NAME mcp_photo COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/photo.py" $<TARGET_FILE:mcp> $<TARGET_FILE:cena> $<TARGET_FILE:foto> "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas")
set_tests_properties(mcp_photo PROPERTIES TIMEOUT 240 RESOURCE_LOCK foto LABELS gpu)
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
if(lavapipe)
  list(GET lavapipe 0 lavapipe)
  add_test(NAME mcp_photo-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/photo.py" $<TARGET_FILE:mcp> $<TARGET_FILE:cena> $<TARGET_FILE:foto> "${CMAKE_SOURCE_DIR}/testes/nucleo/fichas")
  set_tests_properties(mcp_photo-no-card PROPERTIES TIMEOUT 240 RESOURCE_LOCK foto LABELS software ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
endif()
