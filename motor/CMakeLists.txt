# SPDX-License-Identifier: MIT
# atelie::common   matemática, imagens, arquivos de pintura, malhas, compressão de textura, o pincel das telas e as contas das imagens 2D e da animação em quadros; não precisa de placa
# atelie::engine   tudo: placa, janela, teclado e mouse, por cima da nossa cópia do The Forge
add_subdirectory(forge)
find_package(Threads REQUIRED)

function(atelie_defaults target)
  target_compile_features(${target} PUBLIC cxx_std_20)
  target_compile_options(${target} PRIVATE -Wall -Wextra -Wno-missing-field-initializers $<$<BOOL:${ATELIE_STRICT}>:-Werror>)
  if(NOT ANDROID)
    target_compile_options(${target} PUBLIC -mavx2 -mfma)   # como em forge/CMakeLists.txt
  endif()
endfunction()

# O programa de um jogo. No Android ele é uma biblioteca, que o sistema abre: o `main` muda de nome, e quem o chama é src/platform_android.cpp.
function(atelie_executable target)
  if(NOT ANDROID)
    add_executable(${target} ${ARGN})
    return()
  endif()
  add_library(${target} SHARED ${ARGN})
  target_compile_definitions(${target} PRIVATE main=atelie_main)
  set_target_properties(${target} PROPERTIES OUTPUT_NAME atelie)
  target_link_options(${target} PRIVATE -u ANativeActivity_onCreate -Wl,-z,max-page-size=16384)
endfunction()

file(GLOB meshoptimizer CONFIGURE_DEPENDS externos/meshoptimizer/*.cpp)
add_library(atelie_common STATIC src/brush.cpp src/compress.cpp src/frames.cpp src/hidden.cpp src/image.cpp src/mesh.cpp src/painting.cpp src/sprites.cpp src/symbols.cpp ${meshoptimizer})
add_library(atelie::common ALIAS atelie_common)
atelie_defaults(atelie_common)
target_include_directories(atelie_common PUBLIC include)
target_include_directories(atelie_common SYSTEM PRIVATE externos/meshoptimizer forge/Common_3/Utilities/ThirdParty/OpenSource/Nothings)
set_source_files_properties(${meshoptimizer} PROPERTIES COMPILE_OPTIONS -w)
target_link_libraries(atelie_common PUBLIC Threads::Threads)

# Os nomes das teclas estão num arquivo do The Forge que não se pode incluir de fora: a lista sai dele na hora de compilar.
set(input forge/Common_3/OS/Input/InputCommon.h)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${input})
file(READ ${input} text)
string(FIND "${text}" "#define DECL_INPUTS" from)
string(FIND "${text}" "static const uint32_t CUSTOM_BINDING_FIRST" to)
math(EXPR size "${to} - ${from}")
if(from LESS 0 OR size LESS 1)
  message(FATAL_ERROR "Não achei a lista de teclas em motor/${input}.")
endif()
string(SUBSTRING "${text}" ${from} ${size} text)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/include/atelie/keys.h" CONTENT "// Gerado de motor/${input}. Não edite aqui.\n#pragma once\n#include <cstdint>\n${text}" @ONLY)

add_library(atelie_engine STATIC src/actions.cpp src/brush_renderer.cpp src/gpu.cpp src/keyboard.cpp src/models.cpp src/mouse.cpp src/panel.cpp src/platform_$<IF:$<BOOL:${ANDROID}>,android,linux>.cpp src/program.cpp src/proof.cpp src/quality.cpp src/sprite_renderer.cpp src/text_input.cpp src/view.cpp)
add_library(atelie::engine ALIAS atelie_engine)
atelie_defaults(atelie_engine)
target_include_directories(atelie_engine PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/include" PRIVATE .)
target_link_libraries(atelie_engine PUBLIC atelie_common forge)

if(NOT ANDROID)                                             # são ferramentas de quem faz o jogo
  add_executable(atelie_images tools/images.cpp)
  atelie_defaults(atelie_images)
  target_link_libraries(atelie_images PRIVATE atelie_common)
  add_executable(atelie_compare tools/compare.cpp)
  atelie_defaults(atelie_compare)
  target_link_libraries(atelie_compare PRIVATE atelie_common)
  add_executable(atelie_painting tools/painting.cpp)
  atelie_defaults(atelie_painting)
  target_link_libraries(atelie_painting PRIVATE atelie_common)
endif()

# Liga o programa ao motor e monta a pasta de onde ele roda, com as sombras compiladas e as letras.
#   FOLDER   onde o executável fica
#   SHADERS  as .list do projeto, além da nossa; tudo o que está na pasta delas é vigiado
#   FONTS    outros .ttf, além da Noto Sans
set(ATELIE_ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE INTERNAL "")
function(atelie_program target)
  cmake_parse_arguments(P "" "FOLDER" "SHADERS;FONTS" ${ARGN})
  set(files "${ATELIE_ENGINE_DIR}/shaders/atelie.list" ${P_SHADERS} "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf" ${P_FONTS})
  file(GLOB_RECURSE forge CONFIGURE_DEPENDS "${ATELIE_ENGINE_DIR}/forge/*")  # o assets.sh usa o compilador de sombras, o que elas incluem e a lista de placas
  set(watched "${ATELIE_ENGINE_DIR}/assets.sh" ${files} ${forge})
  foreach(list "${ATELIE_ENGINE_DIR}/shaders/atelie.list" ${P_SHADERS})
    get_filename_component(folder "${list}" DIRECTORY)
    file(GLOB beside CONFIGURE_DEPENDS "${folder}/*")
    list(APPEND watched ${beside})
  endforeach()
  set(done "${CMAKE_CURRENT_BINARY_DIR}/${target}-assets.ok")
  file(CONFIGURE OUTPUT "${done}.txt" CONTENT "${watched}")  # muda quando um arquivo some: o ninja só percebe os que mudam e os que chegam
  add_custom_command(OUTPUT "${done}" DEPENDS ${watched} "${done}.txt" COMMAND "${CMAKE_COMMAND}" -E env "ATELIE_PARA=$<IF:$<BOOL:${ANDROID}>,android,linux>" "${ATELIE_ENGINE_DIR}/assets.sh" "${P_FOLDER}" ${files} COMMAND "${CMAKE_COMMAND}" -E touch "${done}" VERBATIM)
  add_custom_target(${target}_assets DEPENDS "${done}")
  add_dependencies(${target} ${target}_assets)
  target_link_libraries(${target} PRIVATE atelie::engine)
  if(ANDROID)
    set_target_properties(${target} PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${P_FOLDER}")
    return()
  endif()
  # Biblioteca que o sistema não traz vai em lib/, ao lado do programa: é onde ferramentas/exportar.py a põe. RPATH, e não RUNPATH, para valer também para as que ela pede.
  set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${P_FOLDER}" BUILD_RPATH "\$ORIGIN/lib")
  target_link_options(${target} PRIVATE -Wl,--disable-new-dtags)
endfunction()

# Quem tira a foto de uma cena para o servidor MCP, que só o chama. Lê a cena e os modelos com o núcleo, montado depois desta pasta.
if(NOT ANDROID)                                             # como o servidor, é ferramenta de quem faz o jogo
  add_executable(foto tools/photo.cpp)
  atelie_defaults(foto)
  atelie_program(foto FOLDER "${CMAKE_BINARY_DIR}/foto" SHADERS "${CMAKE_CURRENT_SOURCE_DIR}/view/shaders/view.list")
  target_link_libraries(foto PRIVATE atelie::summary)
endif()
