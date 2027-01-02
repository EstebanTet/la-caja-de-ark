// How fast the game writes what is said, and whether each letter sounds: some orders of its code, changed in the copy of the
// game that is in memory, never in the file. The speed that one chooses in the game itself is not touched. No Android here.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "ark_rom.h"

namespace ark {

class Tell {
 public:
  enum Speed { kAsMade, kSlow, kFast, kAtOnce };

  /// [mute]: without the sound of the letters.
  void set(uint8_t* rom, size_t size, int speed, bool mute) {
    if (Rom(rom, size).language() == Language::kNone) return;
    for (const Piece& p : old_) std::copy(p.was.begin(), p.was.end(), rom + p.at);
    old_.clear();
    // LDA $06A4, STA $0DBE: the pictures from one letter to the next that one chose; STA $04B7: the sound.
    const uint8_t wait = speed == kSlow ? 3 : speed == kFast ? 1 : 0;
    if (speed != kAsMade) {
      // Most texts say their own speed: only "all at once" is left as they say.
      put(rom, {0xB9, 0, 0, 0x29, 0xFF, 0, 0xC9, 0xFF, 0, 0xD0, 3, 0xAD, 0xA4, 6, 0x8D, 0xBE, 0x0D}, 6, {0xF0, 6, 0xA9, wait, 0, 0xEA, 0xEA, 0xEA});
      put(rom, {0xAD, 0xA4, 6, 0x8D, 0xBE, 0x0D}, 0, {0xA9, wait, 0});
    }
    // After a letter, if there is to be a wait, back to the game: now after every other one. TYA, AND #1, BNE to go on.
    if (speed == kFast) {
      put(rom, {0xAD, 0xBE, 0x0D, 0x29, 0xFF, 0, 0xF0, 3, 0x4C}, 0, {0x98, 0x29, 1, 0, 0xD0, 5, 0xEA, 0xEA});
      // A pause takes it that the letter before it is already on the screen, unless all goes at once: here it may not be, and
      // only a piece of it came, as in the numbers of a new level. BEQ to where it says how much there is to take, now always.
      put(rom, {0xAD, 0xBE, 0x0D, 0xF0, 0x0A, 0xB9, 0, 0}, 3, {0x80});
    }
    if (mute) {
      put(rom, {0xAD, 0xC6, 0x0D, 0x8D, 0xB7, 4}, 3, {0xEA, 0xEA, 0xEA});
      put(rom, {0xAD, 0xB3, 9, 0x8D, 0xB7, 4}, 3, {0xEA, 0xEA, 0xEA});
    }
  }
  /// Another game is in the memory.
  void forget() { old_.clear(); }
  size_t changed() const { return old_.size(); }

 private:
  struct Piece {
    uint32_t at;
    std::vector<uint8_t> was;
  };

  /// Wherever the routine that writes says [what], [fresh] from its byte [from] on.
  void put(uint8_t* rom, const std::vector<uint8_t>& what, size_t from, const std::vector<uint8_t>& fresh) {
    for (uint32_t a = 0x59000; a < 0x5A000; ++a) {
      if (!std::equal(what.begin(), what.end(), rom + a)) continue;
      uint8_t* p = rom + a + from;
      old_.push_back({(uint32_t)(a + from), {p, p + fresh.size()}});
      std::copy(fresh.begin(), fresh.end(), p);
    }
  }
  std::vector<Piece> old_;
};

}  // namespace ark
