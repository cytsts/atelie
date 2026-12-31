# SPDX-License-Identifier: MIT
add_executable(atelie_physics_test physics.cpp)
atelie_defaults(atelie_physics_test)
target_link_libraries(atelie_physics_test PRIVATE atelie::physics)
add_test(NAME physics COMMAND atelie_physics_test)
