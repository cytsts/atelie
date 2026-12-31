# SPDX-License-Identifier: MIT
# atelie::common   matemática, imagens, compressão de textura e o pincel das telas; não precisa de placa de vídeo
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

add_library(atelie_common STATIC src/brush.cpp src/compress.cpp src/image.cpp src/symbols.cpp)
add_library(atelie::common ALIAS atelie_common)
atelie_defaults(atelie_common)
target_include_directories(atelie_common PUBLIC include)
target_include_directories(atelie_common SYSTEM PRIVATE forge/Common_3/Utilities/ThirdParty/OpenSource/Nothings)
target_link_libraries(atelie_common PUBLIC Threads::Threads $<$<BOOL:${ANDROID}>:android>)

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

add_library(atelie_engine STATIC src/actions.cpp src/brush_renderer.cpp src/gpu.cpp src/keyboard.cpp src/mouse.cpp src/panel.cpp src/program.cpp src/proof.cpp src/text_input.cpp)
add_library(atelie::engine ALIAS atelie_engine)
atelie_defaults(atelie_engine)
target_include_directories(atelie_engine PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/include" PRIVATE .)
target_link_libraries(atelie_engine PUBLIC atelie_common forge)
if(ANDROID)
  target_sources(atelie_engine PRIVATE src/android.cpp)
endif()

if(NOT ANDROID)                                             # ferramentas de quem faz o jogo, e não do jogo
  add_executable(atelie_images tools/images.cpp)
  atelie_defaults(atelie_images)
  target_link_libraries(atelie_images PRIVATE atelie_common)
  add_executable(atelie_compare tools/compare.cpp)
  atelie_defaults(atelie_compare)
  target_link_libraries(atelie_compare PRIVATE atelie_common)
endif()

# Compila um programa com os arquivos dados, liga ao motor e monta a pasta de onde ele roda, com as sombras compiladas e as letras.
# No Android o programa é uma biblioteca, e o resto vai em `assets`: ferramentas/android.py faz disso um aplicativo.
#   FOLDER   onde o executável fica
#   SHADERS  as .list do projeto, além da nossa; tudo o que está na pasta delas é vigiado
#   FONTS    outros .ttf, além da Noto Sans
set(ATELIE_ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE INTERNAL "")
function(atelie_program target)
  cmake_parse_arguments(P "" "FOLDER" "SHADERS;FONTS" ${ARGN})
  if(TARGET ${target})
    if(ANDROID OR P_UNPARSED_ARGUMENTS)
      message(FATAL_ERROR "${target} já existe: passe os arquivos dele a atelie_program e tire o add_executable e o atelie_defaults")
    endif()
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${P_FOLDER}")  # projeto só para Linux, que cria o alvo antes
    set(place "${P_FOLDER}")
  elseif(ANDROID)
    add_library(${target} SHARED ${P_UNPARSED_ARGUMENTS})
    atelie_defaults(${target})
    set_target_properties(${target} PROPERTIES OUTPUT_NAME jogo LIBRARY_OUTPUT_DIRECTORY "${P_FOLDER}")
    target_compile_definitions(${target} PRIVATE main=atelie_main)  # quem começa o programa é o sistema, em src/android.cpp
    target_link_options(${target} PRIVATE -Wl,-u,ANativeActivity_onCreate -Wl,-z,max-page-size=16384)
    set(place "${P_FOLDER}/assets" --android)
  else()
    add_executable(${target} ${P_UNPARSED_ARGUMENTS})
    atelie_defaults(${target})
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${P_FOLDER}")
    set(place "${P_FOLDER}")
  endif()
  set(files "${ATELIE_ENGINE_DIR}/shaders/atelie.list" ${P_SHADERS} "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf" ${P_FONTS})
  set(watched "${ATELIE_ENGINE_DIR}/assets.sh" ${files})
  foreach(list "${ATELIE_ENGINE_DIR}/shaders/atelie.list" ${P_SHADERS})
    get_filename_component(folder "${list}" DIRECTORY)
    file(GLOB beside CONFIGURE_DEPENDS "${folder}/*")
    list(APPEND watched ${beside})
  endforeach()
  set(done "${CMAKE_CURRENT_BINARY_DIR}/${target}-assets.ok")
  add_custom_command(OUTPUT "${done}" DEPENDS ${watched} COMMAND "${ATELIE_ENGINE_DIR}/assets.sh" ${place} ${files} COMMAND "${CMAKE_COMMAND}" -E touch "${done}" VERBATIM)
  add_custom_target(${target}_assets DEPENDS "${done}")
  add_dependencies(${target} ${target}_assets)
  target_link_libraries(${target} PRIVATE atelie::engine)
endfunction()
