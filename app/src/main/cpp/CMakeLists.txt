# The emulator of the app, libark.so: bsnes-hd (GPLv3, git submodule) as a static
# library and the frontend (emu.cpp, begun as that of DSnes).
cmake_minimum_required(VERSION 3.22.1)
project(ark C CXX)

include(${CMAKE_CURRENT_SOURCE_DIR}/bsnes.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/rcheevos.cmake)

#[[ Shaders for the top screen (cpp/shaders/): RetroArch Slang presets run by
    librashader, which is loaded at run time (librashader.so in jniLibs, built by
    tools/build_librashader.sh). Without it the module simply stays off. Turn the
    whole module off with -DDSNES_SHADERS=OFF; the JNI entry points stay, answering "off". ]]
option(DSNES_SHADERS "Build the shader module" ON)

add_library(ark SHARED emu.cpp trophies.cpp)
target_compile_options(ark PRIVATE -O2 -std=c++17 -Wall)
target_link_libraries(ark bsnes rcheevos android log aaudio)
target_sources(ark PRIVATE shaders/shader_jni.cpp)
if(DSNES_SHADERS)
  target_sources(ark PRIVATE shaders/shader_output.cpp)
  target_compile_definitions(ark PRIVATE DSNES_SHADERS)
  target_link_libraries(ark EGL GLESv3 jnigraphics)
else()
  target_sources(ark PRIVATE shaders/shader_off.cpp)
endif()
