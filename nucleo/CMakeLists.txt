# SPDX-License-Identifier: MIT
# atelie::core   a cena, a tabela de dados em texto, as que entram dentro dela, o mapa de azulejos, os comandos que os mudam, a partida guardada, o contrato das ferramentas, o projeto do jogo e a folha de quadros em texto; não precisa de placa de vídeo nem de janela
add_library(atelie_core STATIC src/commands.cpp src/data.cpp src/frames_file.cpp src/library.cpp src/project.cpp src/save.cpp src/scene.cpp src/snap.cpp src/tilemap.cpp src/tilemap_commands.cpp src/tool.cpp)
add_library(atelie::core ALIAS atelie_core)
atelie_defaults(atelie_core)
target_include_directories(atelie_core PUBLIC include)
target_link_libraries(atelie_core PUBLIC atelie_common)

# atelie::script   o que o motor oferece aos scripts, com os sorteios e o relógio da partida, e o Lua. Só src/lua.cpp o conhece: é o único arquivo que acha os dele
add_library(atelie_script STATIC src/lua.cpp src/match.cpp src/script.cpp)
add_library(atelie::script ALIAS atelie_script)
atelie_defaults(atelie_script)
set_source_files_properties(src/lua.cpp PROPERTIES COMPILE_OPTIONS "-isystem;${CMAKE_CURRENT_SOURCE_DIR}/externos/lua")
target_link_libraries(atelie_script PUBLIC atelie_core)

if(NOT ANDROID)                                             # ferramenta de quem faz o jogo, e não do jogo
  # atelie::sidecar   o programa ao lado, que roda scripts noutro processo: hoje, o Blender sem janela. Só o Linux sabe subi-lo assim
  add_library(atelie_sidecar STATIC src/sidecar.cpp)
  add_library(atelie::sidecar ALIAS atelie_sidecar)
  atelie_defaults(atelie_sidecar)
  target_link_libraries(atelie_sidecar PUBLIC atelie_core)
  add_executable(cena tools/scene.cpp)
  atelie_defaults(cena)
  target_link_libraries(cena PRIVATE atelie_core)
  add_executable(mapa tools/tilemap.cpp)
  atelie_defaults(mapa)
  target_link_libraries(mapa PRIVATE atelie_core)
  add_executable(ferramenta tools/tool.cpp)
  atelie_defaults(ferramenta)
  target_link_libraries(ferramenta PRIVATE atelie_core)
  add_library(atelie_summary STATIC src/model.cpp src/summary.cpp)
  add_library(atelie::summary ALIAS atelie_summary)
  atelie_defaults(atelie_summary)
  target_include_directories(atelie_summary SYSTEM PRIVATE externos/cgltf)
  target_link_libraries(atelie_summary PUBLIC atelie_core atelie::animation)
  add_executable(resumo tools/summary.cpp)
  atelie_defaults(resumo)
  target_link_libraries(resumo PRIVATE atelie_summary)
endif()
