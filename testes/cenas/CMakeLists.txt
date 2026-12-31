# SPDX-License-Identifier: MIT
set(scenes "${CMAKE_SOURCE_DIR}/exemplos/cenas")
add_executable(atelie_scenes world.cpp ${scenes}/house.cpp ${scenes}/lake.cpp ${scenes}/room.cpp ${scenes}/shapes.cpp ${scenes}/sky.cpp ${scenes}/trees.cpp)
atelie_defaults(atelie_scenes)
target_include_directories(atelie_scenes PRIVATE ${scenes})
target_link_libraries(atelie_scenes PRIVATE atelie::common)
add_test(NAME scenes COMMAND atelie_scenes)
add_test(NAME photos COMMAND ${Python3_EXECUTABLE} -B "${CMAKE_CURRENT_SOURCE_DIR}/photos.py" $<TARGET_FILE:cenas> $<TARGET_FILE:atelie_compare> "${CMAKE_BINARY_DIR}")
set_tests_properties(photos PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120 RUN_SERIAL TRUE LABELS gpu)
