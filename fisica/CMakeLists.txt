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
