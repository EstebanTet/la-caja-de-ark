// The console's memory, for the frontend.
//
// The bsnes libretro build returns null from retro_get_memory_data and sets
// no memory map, but its objects are public globals. Compiled into the bsnes
// static library so it gets the same flags and headers; the submodule itself
// is not modified.
#include <sfc/sfc.hpp>

using namespace SuperFamicom;

extern "C" const unsigned char* dsnes_wram() { return cpu.wram; }

// Writable view, for the emulation thread only.
extern "C" unsigned char* dsnes_wram_mut() { return cpu.wram; }

extern "C" unsigned dsnes_wram_size() { return sizeof(cpu.wram); }

// 64 KiB, as bytes from the lowest address on.
extern "C" const unsigned char* dsnes_vram() { return reinterpret_cast<const unsigned char*>(ppufast.vram); }

// How lit the middle of the last frame was, 0 to 15: the game's fades.
extern "C" int dsnes_screen_light() {
  const auto& line = ppufast.lines[112];
  return line.io.displayDisable ? 0 : line.io.displayBrightness;
}

// The copy of the ROM the emulator runs, for cheats that change the game's code.
extern "C" unsigned char* dsnes_rom_mut() { return cartridge.rom.data(); }
extern "C" unsigned dsnes_rom_size() { return cartridge.rom.size(); }

// The cartridge's own save.
extern "C" const unsigned char* dsnes_sram(unsigned* size) {
  *size = cartridge.ram.size();
  return cartridge.ram.data();
}

// Frames that nobody sees or hears: without drawing them they take much less.
extern "C" void dsnes_blind(bool on) { SuperFamicom::system.runAhead = on; }
