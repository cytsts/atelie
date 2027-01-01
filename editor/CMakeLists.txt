# SPDX-License-Identifier: MIT
# atelie::dock   a arrumação dos painéis e o desenho dela com o pincel; não precisa de placa de vídeo nem de janela
add_library(atelie_dock STATIC src/dock.cpp src/dock_view.cpp)
add_library(atelie::dock ALIAS atelie_dock)
atelie_defaults(atelie_dock)
target_include_directories(atelie_dock PUBLIC include)
target_link_libraries(atelie_dock PUBLIC atelie_common)
