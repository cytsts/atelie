# SPDX-License-Identifier: MIT
# A nossa cópia do The Forge, como biblioteca. O que veio, de onde e o que mudou: LEIA-ME.md.
set(FORGE_SOURCES
  Application/CameraController.cpp
  Application/Fonts/FontSystem.cpp
  Application/Fonts/stbtt.cpp
  Application/Profiler/GpuProfiler.cpp
  Application/Profiler/ProfilerBase.cpp
  Application/Screenshot/Screenshot.cpp
  Application/UI/UI.cpp
  Game/Scripting/LuaManager.cpp
  Game/Scripting/LuaManagerImpl.cpp
  Game/Scripting/LuaSystem.cpp
  Graphics/GraphicsConfig.cpp
  Graphics/Vulkan/Vulkan.c
  Graphics/Vulkan/VulkanRaytracing.c
  Graphics/Vulkan/Vulkan_cxx.cpp
  OS/CPUConfig.cpp
  OS/WindowSystem/WindowSystem.cpp
  Resources/ResourceLoader/ResourceLoader.cpp
  Utilities/FileSystem/FileSystem.c
  Utilities/FileSystem/UnixFileSystem.c
  Utilities/Log/Log.c
  Utilities/Math/Algorithms.c
  Utilities/Math/StbDs.c
  Utilities/MemoryTracking/MemoryTracking.c
  Utilities/ThirdParty/OpenSource/bstrlib/bstrlib.c
  Utilities/ThirdParty/OpenSource/lz4/lz4.c
  Utilities/Threading/ThreadSystem.c
  Utilities/Timer.c)
file(GLOB imgui RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/Common_3" Common_3/Application/ThirdParty/OpenSource/imgui/*.cpp)
file(GLOB lua RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/Common_3" Common_3/Game/ThirdParty/OpenSource/lua-5.3.5/src/*.c)
file(GLOB zstd RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/Common_3" Common_3/Utilities/ThirdParty/OpenSource/zstd/common/*.c Common_3/Utilities/ThirdParty/OpenSource/zstd/decompress/*.c)
list(APPEND FORGE_SOURCES ${imgui} ${lua} ${zstd})

if(ANDROID)
  list(APPEND FORGE_SOURCES
    OS/Android/AndroidBase.cpp
    OS/Android/AndroidFileSystem.cpp
    OS/Android/AndroidInput.cpp
    OS/Android/AndroidLog.c
    OS/Android/AndroidThread.c
    OS/Android/AndroidTime.c
    OS/Android/AndroidWindow.cpp
    OS/Android/android_native_app_glue.c
    OS/ThirdParty/OpenSource/cpu_features/src/hwcaps.c
    OS/ThirdParty/OpenSource/cpu_features/src/impl_$<IF:$<STREQUAL:${ANDROID_ABI},x86_64>,x86,aarch64>_linux_or_android.c)
else()
  list(APPEND FORGE_SOURCES
    OS/Linux/LinuxBase.cpp
    OS/Linux/LinuxFileSystem.c
    OS/Linux/LinuxInput.cpp
    OS/Linux/LinuxLog.c
    OS/Linux/LinuxThread.c
    OS/Linux/LinuxTime.c
    OS/Linux/LinuxWindow.cpp
    OS/ThirdParty/OpenSource/cpu_features/src/impl_x86_linux_or_android.c
    OS/ThirdParty/OpenSource/hidapi/linux/hid.c)
endif()
list(TRANSFORM FORGE_SOURCES PREPEND Common_3/)

add_library(forge STATIC ${FORGE_SOURCES} no-reload.cpp)
# C++14, sem exceções e sem RTTI, como o motor pede. Os avisos dele não são nossos.
set_target_properties(forge PROPERTIES CXX_STANDARD 14 C_STANDARD 11)
target_compile_options(forge PRIVATE -w $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti -fno-exceptions>)
target_compile_definitions(forge PUBLIC _GNU_SOURCE PRIVATE ZSTD_DISABLE_ASM)
target_include_directories(forge SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

if(ANDROID)
  target_compile_definitions(forge PRIVATE ATELIE_NO_AGDK)    # só os cabeçalhos dessas bibliotecas da Google estão aqui: LEIA-ME.md
  target_include_directories(forge SYSTEM PUBLIC "${ANDROID_NDK}/sources/android/native_app_glue" PRIVATE Common_3/OS/ThirdParty/OpenSource/agdk/include)
  target_link_libraries(forge PUBLIC android log)
  return()
endif()

# Os tipos de matemática mudam com isto: o motor e quem o inclui têm de concordar.
target_compile_options(forge PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-mavx2 -mfma>)
# As bibliotecas são as do sistema. Os cabeçalhos vão junto, em ../sistema, para ninguém precisar instalar pacote de desenvolvimento.
target_include_directories(forge SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../sistema")
find_package(Threads REQUIRED)
foreach(name libX11.so.6 libXrandr.so.2 libgtk-3.so.0 libglib-2.0.so.0 libudev.so.1 libvulkan.so.1)
  find_library(FORGE_${name} NAMES ${name} REQUIRED)
  target_link_libraries(forge PUBLIC "${FORGE_${name}}")
endforeach()
target_link_libraries(forge PUBLIC ${CMAKE_DL_LIBS} Threads::Threads)
