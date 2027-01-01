# SPDX-License-Identifier: MIT
add_executable(atelie_json_test json.cpp)
atelie_defaults(atelie_json_test)
target_link_libraries(atelie_json_test PRIVATE atelie::mcp)
add_test(NAME json COMMAND atelie_json_test)
