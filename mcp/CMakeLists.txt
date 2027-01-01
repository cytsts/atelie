# SPDX-License-Identifier: MIT
# atelie::mcp   os comandos do editor, o resumo, as medidas e a foto da cena para um agente, em JSON-RPC 2.0; como o núcleo, não precisa de placa de vídeo nem de
#               janela: a foto é o programa `foto`, do motor, que o servidor abre a cada pedido
add_library(atelie_mcp STATIC src/json.cpp src/mcp.cpp src/photographer.cpp)
add_library(atelie::mcp ALIAS atelie_mcp)
atelie_defaults(atelie_mcp)
target_include_directories(atelie_mcp PUBLIC include)
target_compile_definitions(atelie_mcp PRIVATE ATELIE_VERSION="${ATELIE_VERSION}")
target_link_libraries(atelie_mcp PUBLIC atelie_script PRIVATE atelie::summary)

add_executable(mcp tools/mcp.cpp)
atelie_defaults(mcp)
target_link_libraries(mcp PRIVATE atelie_mcp)
