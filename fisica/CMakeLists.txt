# SPDX-License-Identifier: MIT
# atelie::physics   corpos, colisão, raios e consultas; não precisa de placa de vídeo. O Jolt fica todo aqui dentro
file(GLOB_RECURSE sources CONFIGURE_DEPENDS externos/jolt/Jolt/*.cpp)
add_library(atelie_jolt STATIC ${sources})
target_compile_features(atelie_jolt PUBLIC cxx_std_20)
target_include_directories(atelie_jolt SYSTEM PUBLIC externos/jolt)
# Igual em toda máquina: sem juntar conta de multiplicar com a de somar, que cada processador arredonda de um jeito.
target_compile_definitions(atelie_jolt PUBLIC JPH_CROSS_PLATFORM_DETERMINISTIC JPH_OBJECT_LAYER_BITS=32)
target_compile_options(atelie_jolt PRIVATE -w PUBLIC -ffp-contract=off "$<$<AND:$<NOT:$<BOOL:${ANDROID}>>,$<STREQUAL:${CMAKE_SYSTEM_PROCESSOR},x86_64>>:-mavx2;-mbmi;-mpopcnt;-mlzcnt;-mf16c>")
set_target_properties(atelie_jolt PROPERTIES UNITY_BUILD ON UNITY_BUILD_BATCH_SIZE 12)  # compila em um terço do tempo

add_library(atelie_physics STATIC src/jolt.cpp)
add_library(atelie::physics ALIAS atelie_physics)
atelie_defaults(atelie_physics)
target_include_directories(atelie_physics PUBLIC include)
target_link_libraries(atelie_physics PUBLIC atelie_common PRIVATE atelie_jolt)

# atelie::solids   as peças de uma cena viram corpos parados
add_library(atelie_solids STATIC src/solids.cpp)
add_library(atelie::solids ALIAS atelie_solids)
atelie_defaults(atelie_solids)
target_link_libraries(atelie_solids PUBLIC atelie_physics atelie_core)

# atelie::physics2d   o mesmo em 2D, com o personagem de plataforma. O Box2D fica todo aqui dentro
file(GLOB sources CONFIGURE_DEPENDS externos/box2d/box2d/src/*.c)
add_library(atelie_box2d STATIC ${sources})
target_include_directories(atelie_box2d SYSTEM PUBLIC externos/box2d)
set_target_properties(atelie_box2d PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS ON)
# Igual em toda máquina: cada conta se arredonda sozinha, e nenhuma se troca por outra parecida. Vale depois do que vier de CMAKE_C_FLAGS.
set(exact -fno-fast-math -ffp-contract=off)
target_compile_options(atelie_box2d PRIVATE -w ${exact})
target_link_libraries(atelie_box2d PUBLIC m)

add_library(atelie_physics2d STATIC src/box2d.cpp)
add_library(atelie::physics2d ALIAS atelie_physics2d)
atelie_defaults(atelie_physics2d)
target_compile_options(atelie_physics2d PRIVATE ${exact})
target_include_directories(atelie_physics2d PUBLIC include)
target_link_libraries(atelie_physics2d PUBLIC atelie_common PRIVATE atelie_box2d)

# atelie::physics2d_tiles   o mapa de azulejos vira chão
add_library(atelie_physics2d_tiles STATIC src/tiles2d.cpp)
add_library(atelie::physics2d_tiles ALIAS atelie_physics2d_tiles)
atelie_defaults(atelie_physics2d_tiles)
target_compile_options(atelie_physics2d_tiles PRIVATE ${exact})
target_link_libraries(atelie_physics2d_tiles PUBLIC atelie_physics2d atelie_core)

# atelie::physics2d_script   o que o script pergunta à física em 2D
add_library(atelie_physics2d_script STATIC src/physics2d_script.cpp)
add_library(atelie::physics2d_script ALIAS atelie_physics2d_script)
atelie_defaults(atelie_physics2d_script)
target_link_libraries(atelie_physics2d_script PUBLIC atelie_physics2d atelie_script)

# atelie::paths   achar caminho pelo chão do mundo
add_library(atelie_paths STATIC src/paths.cpp)
add_library(atelie::paths ALIAS atelie_paths)
atelie_defaults(atelie_paths)
target_compile_options(atelie_paths PRIVATE -ffp-contract=off)  # a mesma conta, e o mesmo caminho, em toda máquina
target_link_libraries(atelie_paths PUBLIC atelie_physics)
if(NOT ANDROID)
  add_executable(colisao tools/collision.cpp)
  atelie_defaults(colisao)
  target_link_libraries(colisao PRIVATE atelie_solids atelie_summary)
endif()
