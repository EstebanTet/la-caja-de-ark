// The slips of the Spanish translation, mended in the copy of the game that is in memory, never in the file. The list is made
// by tools/texto; each one takes exactly the place of what it mends, so nothing else of the game moves. No Android here.
#pragma once

#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>

#include "ark_rom.h"

namespace ark {

class Words {
 public:
  /// [list]: where in the ROM (3 bytes), how long (1), the sum of what must be there (2), and what goes in its place.
  void read(const uint8_t* list, size_t size) {
    std::lock_guard<std::mutex> lock(mutex_);
    all_.clear();
    for (size_t i = 0; i + 6 <= size;) {
      One one{(uint32_t)(list[i] | list[i + 1] << 8 | list[i + 2] << 16), (uint16_t)(list[i + 4] | list[i + 5] << 8), {}, {}};
      const size_t from = i + 6, to = from + list[i + 3];
      if (to > size) break;
      one.fresh.assign(list + from, list + to);
      all_.push_back(std::move(one));
      i = to;
    }
  }

  /// All of them or none: a ROM that says something else is left as it is. True when it has changed.
  bool put(uint8_t* rom, size_t size, bool on) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (all_.empty() || Rom(rom, size).language() != Language::kSpanish) return false;
    for (const One& one : all_) {
      if (one.at + one.fresh.size() > size) return false;
      const uint8_t* p = rom + one.at;
      if (!on) {
        if (one.old.empty() || std::memcmp(p, one.fresh.data(), one.fresh.size())) return false;
        continue;
      }
      uint16_t sum = 0;
      for (size_t i = 0; i < one.fresh.size(); ++i) sum = (uint16_t)(sum + p[i]);
      if (sum != one.sum) return false;
    }
    for (One& one : all_) {
      if (on) one.old.assign(rom + one.at, rom + one.at + one.fresh.size());
      std::memcpy(rom + one.at, (on ? one.fresh : one.old).data(), one.fresh.size());
    }
    return true;
  }

  /// The game may be in the middle of a text that was laid out in the other way, of a moment kept before. It goes on from
  /// the next whole letter: the second half of a word of two bytes would be an order for it.
  void settle(const uint8_t* rom, uint8_t* w) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto fix = [&](uint8_t* p) {
      const int at = p[0] | p[1] << 8;
      const uint32_t o = (uint32_t)(p[2] & 0x3F) << 16 | (uint32_t)at;
      for (const One& one : all_) {
        if (o <= one.at || o >= one.at + one.fresh.size()) continue;
        uint32_t next = one.at;
        while (next < o) next += rom[next] == 0xE5 || rom[next] == 0xE6 ? 2 : 1;
        p[0] = (uint8_t)next;
        p[1] = (uint8_t)(next >> 8);
      }
    };
    if (w[0xDC2] < 0x80 || w[0xDC2] == 0xFF) return;
    fix(w + 0xDC0);
    const int deep = w[0xDC4] | w[0xDC5] << 8;
    for (int i = 0; i < deep && i < 8; ++i) fix(w + 0x100 + 3 * i);
  }

 private:
  struct One {
    uint32_t at;
    uint16_t sum;
    std::vector<uint8_t> fresh, old;
  };
  std::mutex mutex_;
  std::vector<One> all_;
};

}  // namespace ark
