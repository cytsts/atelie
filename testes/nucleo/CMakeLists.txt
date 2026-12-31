# SPDX-License-Identifier: MIT
add_executable(atelie_scene_test scene.cpp)
atelie_defaults(atelie_scene_test)
target_link_libraries(atelie_scene_test PRIVATE atelie::core)
add_test(NAME scene COMMAND atelie_scene_test "${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME scene_toml COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/toml.py" $<TARGET_FILE:cena>)
