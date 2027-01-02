# SPDX-License-Identifier: MIT
# Um programa pequeno com uma biblioteca que o sistema não traz: o pacote, as recusas e os créditos, sem placa de vídeo. Roda em toda máquina.
add_library(atelie_probe_lib SHARED probe_lib.cpp)
add_executable(atelie_probe probe.cpp)
atelie_defaults(atelie_probe_lib)
atelie_defaults(atelie_probe)
target_link_libraries(atelie_probe PRIVATE atelie_probe_lib)
target_link_options(atelie_probe PRIVATE -Wl,--disable-new-dtags)
set_target_properties(atelie_probe atelie_probe_lib PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/probe" LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/probe/lib" BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "\$ORIGIN/lib")
set(used "${CMAKE_SOURCE_DIR}/ferramentas/exportar.py" "${CMAKE_SOURCE_DIR}/ferramentas/conferir.py" "${CMAKE_SOURCE_DIR}/ferramentas/comum.py" "${CMAKE_SOURCE_DIR}/ferramentas/pacote.py" "${CMAKE_SOURCE_DIR}/ferramentas/icone-do-jogo.svg"
  "${CMAKE_SOURCE_DIR}/licencas.toml" "${CMAKE_CURRENT_SOURCE_DIR}/outside.py")
add_test(NAME export COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/package.py" $<TARGET_FILE:atelie_probe> $<TARGET_FILE:colisao> $<TARGET_FILE:atelie_sound_test>)
set_tests_properties(export PROPERTIES REQUIRED_FILES "${used}")

# O APK, sem aparelho: precisa do kit do Android em ANDROID_HOME.
add_test(NAME export_android COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/android.py")
set_tests_properties(export_android PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120 REQUIRED_FILES "${used};${CMAKE_SOURCE_DIR}/ferramentas/apk.py;${CMAKE_SOURCE_DIR}/motor/android/AndroidManifest.xml")

# Cem idas e voltas num aparelho, em cinco partes de vinte. Só roda com o aparelho em ATELIE_APARELHO e o kit em ANDROID_HOME.
foreach(part sair bloquear girar dobrar fechado)
  add_test(NAME export_device_${part} COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/device.py" ${part})
  set_tests_properties(export_device_${part} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900 RUN_SERIAL TRUE REQUIRED_FILES "${used};${CMAKE_SOURCE_DIR}/ferramentas/apk.py")
endforeach()

# O .deb e o .rpm: o que há dentro, instalar e desinstalar numa raiz de mentira, e a receita do .rpm.
find_program(DPKG_DEB dpkg-deb)
if(DPKG_DEB)
  add_test(NAME export_packages COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/packages.py" $<TARGET_FILE:atelie_probe>)
  set_tests_properties(export_packages PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120 REQUIRED_FILES "${used}")
endif()

# Um exemplo de verdade, aberto do pacote numa tela virtual, em janela e em tela cheia, sem ver a pasta do projeto.
list(APPEND used "${CMAKE_SOURCE_DIR}/testes/motor/virtual_screen.py")
add_test(NAME export_opens COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/opens.py" $<TARGET_FILE:imagens>)
set_tests_properties(export_opens PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK imagens LABELS gpu REQUIRED_FILES "${used}")

# Do projeto novo ao pacote, com o jogador: sem a pasta do projeto, o pacote mostra e diz o mesmo que ela.
set(whole ${used} "${CMAKE_SOURCE_DIR}/ferramentas/novo.py" "${CMAKE_SOURCE_DIR}/ferramentas/arte_2d.py")
add_test(NAME export_game COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/game.py" $<TARGET_FILE:jogador> $<TARGET_FILE:atelie_compare>)
set_tests_properties(export_game PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK jogador LABELS gpu REQUIRED_FILES "${whole}")
# O Ateliê do .deb, com a pasta do sistema só de leitura: cria um jogo, testa, joga, abre o editor e exporta.
set(tools "${whole}" "${CMAKE_SOURCE_DIR}/ferramentas/empacotar.py" $<TARGET_FILE:atelie> $<TARGET_FILE:jogador> $<TARGET_FILE:foto> $<TARGET_FILE:mcp> $<TARGET_FILE:testar> $<TARGET_FILE:atelie_editor_window>
  "${CMAKE_SOURCE_DIR}/testes/editor/files.py")
set(packages ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/packages.py" --instalado "${CMAKE_BINARY_DIR}")
if(DPKG_DEB)
  add_test(NAME package_installed COMMAND ${packages})
  set_tests_properties(package_installed PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 500 LABELS gpu REQUIRED_FILES "${tools}")
endif()
file(GLOB lavapipe /usr/share/vulkan/icd.d/lvp_icd*.json)
if(lavapipe)
  list(GET lavapipe 0 lavapipe)
  add_test(NAME export_opens-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/opens.py" $<TARGET_FILE:imagens>)
  set_tests_properties(export_opens-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK imagens LABELS software REQUIRED_FILES "${used}" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  add_test(NAME export_game-no-card COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/game.py" $<TARGET_FILE:jogador> $<TARGET_FILE:atelie_compare>)
  set_tests_properties(export_game-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240 RESOURCE_LOCK jogador LABELS software REQUIRED_FILES "${whole}" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  if(DPKG_DEB)
    add_test(NAME package_installed-no-card COMMAND ${packages})
    set_tests_properties(package_installed-no-card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 500 LABELS software REQUIRED_FILES "${tools}" ENVIRONMENT "VK_DRIVER_FILES=${lavapipe};VK_ICD_FILENAMES=${lavapipe}")
  endif()
endif()
