# SPDX-License-Identifier: MIT
add_executable(atelie_dock_test dock.cpp)
atelie_defaults(atelie_dock_test)
target_link_libraries(atelie_dock_test PRIVATE atelie::dock)
add_test(NAME dock COMMAND atelie_dock_test "${ATELIE_ENGINE_DIR}/fonts/NotoSans-Regular.ttf")
