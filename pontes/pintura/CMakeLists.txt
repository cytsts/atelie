# SPDX-License-Identifier: MIT
# atelie::live   a textura viva: o vigia de arquivos, que não precisa de placa, e quem relê a imagem salva e a troca nos modelos
add_library(atelie_live STATIC src/file_watch.cpp src/live_images.cpp)
add_library(atelie::live ALIAS atelie_live)
atelie_defaults(atelie_live)
target_include_directories(atelie_live PUBLIC include)
target_link_libraries(atelie_live PUBLIC atelie::engine)
