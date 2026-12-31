# The emulator of the app for a Linux computer, to try it without the console (RealGameTest.kt):
#   cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -S tools/taller/ordenador -B <carpeta> && ninja -C <carpeta>
# Android's window and sound are made up here: the window keeps the picture for the test and there is no sound.
cmake_minimum_required(VERSION 3.22.1)
project(ark C CXX)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CPP ${CMAKE_CURRENT_LIST_DIR}/../../../app/src/main/cpp)
include(${CPP}/bsnes.cmake)
include(${CPP}/rcheevos.cmake)
find_package(JNI REQUIRED)
add_library(ark SHARED ${CPP}/emu.cpp ${CPP}/trophies.cpp ${CPP}/shaders/shader_jni.cpp ${CPP}/shaders/shader_off.cpp android.cpp)
target_compile_options(ark PRIVATE -O2 -std=c++17)
target_include_directories(ark PRIVATE ${CMAKE_CURRENT_LIST_DIR} ${JNI_INCLUDE_DIRS})
target_link_libraries(ark bsnes rcheevos pthread dl)
