# SPDX-License-Identifier: MIT
# atelie::sound   tocar, repetir, som num lugar e música longa. Só src/miniaudio.cpp conhece as bibliotecas: é o único arquivo que acha as delas
add_library(atelie_sound STATIC src/miniaudio.cpp src/ogg.cpp)
add_library(atelie::sound ALIAS atelie_sound)
atelie_defaults(atelie_sound)
set_source_files_properties(src/miniaudio.cpp PROPERTIES COMPILE_OPTIONS "-isystem;${CMAKE_CURRENT_SOURCE_DIR}/externos/miniaudio;-isystem;${CMAKE_CURRENT_SOURCE_DIR}/externos/stb_vorbis")
target_include_directories(atelie_sound PUBLIC include)
target_link_libraries(atelie_sound PUBLIC atelie_common PRIVATE ${CMAKE_DL_LIBS})  # quem fala com a placa de som é achado na hora de rodar

# atelie::sound_script   o som nos scripts
add_library(atelie_sound_script STATIC src/sound_script.cpp)
add_library(atelie::sound_script ALIAS atelie_sound_script)
atelie_defaults(atelie_sound_script)
target_link_libraries(atelie_sound_script PUBLIC atelie_sound atelie_script)
