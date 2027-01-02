# The console: bsnes-hd, as the static library "bsnes".
# Core: bsnes (libretro fork) or bsnes-hd (DerKoun's fork, GPLv3, adds HD
# Mode 7 and widescreen). Same source layout and libretro API.
set(DSNES_CORE "bsnes-hd" CACHE STRING "bsnes or bsnes-hd")
set(BSNES ${CMAKE_CURRENT_LIST_DIR}/../../../../third_party/${DSNES_CORE})

set(BSNES_SOURCES
  ${BSNES}/bsnes/target-libretro/libretro.cpp
  ${BSNES}/bsnes/emulator/emulator.cpp
  ${BSNES}/libco/libco.c
  ${BSNES}/bsnes/filter/filter.cpp
  ${BSNES}/bsnes/lzma/lzma.cpp
  ${BSNES}/bsnes/sfc/interface/interface.cpp
  ${BSNES}/bsnes/sfc/system/system.cpp
  ${BSNES}/bsnes/sfc/controller/controller.cpp
  ${BSNES}/bsnes/sfc/cartridge/cartridge.cpp
  ${BSNES}/bsnes/sfc/memory/memory.cpp
  ${BSNES}/bsnes/sfc/cpu/cpu.cpp
  ${BSNES}/bsnes/sfc/smp/smp.cpp
  ${BSNES}/bsnes/sfc/dsp/dsp.cpp
  ${BSNES}/bsnes/sfc/ppu/ppu.cpp
  ${CMAKE_CURRENT_LIST_DIR}/wide/ppu.cpp  # ours, for the wide picture
  ${CMAKE_CURRENT_LIST_DIR}/wide/wide.cpp
  ${CMAKE_CURRENT_LIST_DIR}/wide/fresco.cpp
  ${BSNES}/bsnes/sfc/expansion/expansion.cpp
  ${BSNES}/bsnes/sfc/coprocessor/coprocessor.cpp
  ${BSNES}/bsnes/sfc/slot/slot.cpp
  ${BSNES}/bsnes/gb/Core/apu.c
  ${BSNES}/bsnes/gb/Core/camera.c
  ${BSNES}/bsnes/gb/Core/display.c
  ${BSNES}/bsnes/gb/Core/gb.c
  ${BSNES}/bsnes/gb/Core/joypad.c
  ${BSNES}/bsnes/gb/Core/mbc.c
  ${BSNES}/bsnes/gb/Core/memory.c
  ${BSNES}/bsnes/gb/Core/printer.c
  ${BSNES}/bsnes/gb/Core/random.c
  ${BSNES}/bsnes/gb/Core/rewind.c
  ${BSNES}/bsnes/gb/Core/save_state.c
  ${BSNES}/bsnes/gb/Core/sgb.c
  ${BSNES}/bsnes/gb/Core/sm83_cpu.c
  ${BSNES}/bsnes/gb/Core/symbol_hash.c
  ${BSNES}/bsnes/gb/Core/timing.c
  ${BSNES}/bsnes/processor/arm7tdmi/arm7tdmi.cpp
  ${BSNES}/bsnes/processor/spc700/spc700.cpp
  ${BSNES}/bsnes/processor/wdc65816/wdc65816.cpp
)

# Ours: the console's memory for the frontend.
add_library(bsnes STATIC ${BSNES_SOURCES} ${CMAKE_CURRENT_LIST_DIR}/memory.cpp)
target_include_directories(bsnes PUBLIC ${BSNES} ${BSNES}/bsnes)
target_include_directories(bsnes PRIVATE ${BSNES}/bsnes/sfc/ppu-fast)
target_compile_definitions(bsnes PUBLIC
  __LIBRETRO__ GB_INTERNAL DISABLE_DEBUGGER $<$<BOOL:${ANDROID}>:PLATFORM_ANDROID>
  $<$<STREQUAL:${DSNES_CORE},bsnes-hd>:DSNES_BSNES_HD>)
#[[ bsnes-hd specializes std::is_signed for 128-bit integers; the libc++ of NDK 30 turns that into
    an error (-w does not hide it). The code is third party, so the check is switched off here. ]]
target_compile_options(bsnes PRIVATE -O3 -fomit-frame-pointer -ffast-math -w
  $<$<COMPILE_LANGUAGE:CXX>:-std=c++17 -fexceptions -frtti -Wno-invalid-specialization>)
