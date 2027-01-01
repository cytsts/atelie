# SPDX-License-Identifier: MIT
# atelie::core   a cena, as que entram dentro dela, os comandos que a mudam, o material, a partida guardada e o contrato das ferramentas; não precisa de placa de vídeo nem de janela
add_library(atelie_core STATIC src/commands.cpp src/library.cpp src/material.cpp src/save.cpp src/scene.cpp src/tool.cpp)
add_library(atelie::core ALIAS atelie_core)
atelie_defaults(atelie_core)
target_include_directories(atelie_core PUBLIC include)
target_link_libraries(atelie_core PUBLIC atelie_common)

# atelie::script   o que o motor oferece aos scripts, e o Lua. Só src/lua.cpp o conhece: é o único arquivo que acha os dele
add_library(atelie_script STATIC src/lua.cpp src/script.cpp)
add_library(atelie::script ALIAS atelie_script)
atelie_defaults(atelie_script)
set_source_files_properties(src/lua.cpp PROPERTIES COMPILE_OPTIONS "-isystem;${CMAKE_CURRENT_SOURCE_DIR}/externos/lua")
target_link_libraries(atelie_script PUBLIC atelie_core)

if(NOT ANDROID)                                             # ferramenta de quem faz o jogo, e não do jogo
  add_executable(ferramenta tools/tool.cpp)
  atelie_defaults(ferramenta)
  target_link_libraries(ferramenta PRIVATE atelie_core)
  # atelie::summary   o que lê modelos: a malha para desenhar, o resumo, e os comandos que trazem um modelo de fora e lhe dão material
  add_library(atelie_summary STATIC src/import.cpp src/model.cpp src/summary.cpp)
  add_library(atelie::summary ALIAS atelie_summary)
  atelie_defaults(atelie_summary)
  target_include_directories(atelie_summary SYSTEM PRIVATE externos/cgltf)
  target_link_libraries(atelie_summary PUBLIC atelie_core atelie::animation)
  add_executable(cena tools/scene.cpp)
  atelie_defaults(cena)
  target_link_libraries(cena PRIVATE atelie_summary)
  add_executable(resumo tools/summary.cpp)
  atelie_defaults(resumo)
  target_link_libraries(resumo PRIVATE atelie_summary)
endif()
