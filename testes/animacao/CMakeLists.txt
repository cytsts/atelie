# SPDX-License-Identifier: MIT
add_executable(atelie_animation_test animation.cpp)
atelie_defaults(atelie_animation_test)
target_link_libraries(atelie_animation_test PRIVATE atelie::animation)
add_test(NAME animation COMMAND atelie_animation_test)
