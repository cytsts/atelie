# SPDX-License-Identifier: MIT
# atelie::mcp   o que o servidor para agentes usa; por enquanto, o JSON em que ele fala
add_library(atelie_mcp STATIC src/json.cpp)
add_library(atelie::mcp ALIAS atelie_mcp)
atelie_defaults(atelie_mcp)
target_include_directories(atelie_mcp PUBLIC include)
