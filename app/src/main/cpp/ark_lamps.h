// What gives light in the places of the game: known by its drawing, one by one, and not by its colour, because corn and
// tablecloths are as yellow as a flame. The drawings are told by a number worked out from them (tools/taller/lamparas.cpp).
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "ark_game.h"

namespace ark {

enum class Lamp : uint8_t {
  kNone,
  kFlame,   // torches, braziers, hearths: it moves
  kLamp,    // on a wall, a table or over a door
  kShine,   // lava, neon, machines: it glows, without being a point that casts shadows
  kWindow,  // the day comes in
};

struct LampDrawing {
  uint32_t print;
  Lamp what;
};

inline constexpr LampDrawing kLampDrawings[] = {
#include "ark_lamps.inc"
};

/// The number of a block's drawing: its points without their colours. 0: empty.
inline uint32_t lampPrint(const Rom::Loaded& m, int layer, int block) {
  uint32_t h = 2166136261u;
  bool some = false;
  const uint8_t* four = m.blocks[layer].data() + 8 * block;
  for (int q = 0; q < 4; ++q) {
    const int tile = four[2 * q] | four[2 * q + 1] << 8;
    const uint8_t* bits = m.vram.data() + (tile & 0x3FF) * 32;
    for (int i = 0; i < 64; ++i) {
      const int x = i & 7, y = i >> 3;
      const int c = Rom::pixel4([&](uint32_t k) { return bits[k]; }, tile & 0x4000 ? 7 - x : x, tile & 0x8000 ? 7 - y : y);
      some |= c != 0;
      h = (h ^ (uint32_t)c) * 16777619u;
    }
  }
  return some ? h | 1 : 0;
}

/// The lights of the place where one is.
class Lamps {
 public:
  struct Block {
    int x, y;  // its corner, in points of the picture; it may be out of it
    Lamp what;
  };

  /// Those in the picture and [margin] blocks round it. [left], [top]: where the picture is, for each layer.
  std::vector<Block> near(const Rom& rom, const Game& g, const uint8_t* ram, const int (&left)[2], const int (&top)[2], int columns, int margin) {
    std::vector<Block> found;
    if (g.world()) return found;
    learn(rom, g);
    for (int l = 0; l < 2; ++l) {
      if (!any_[l]) continue;
      const int w = g.word(0x826 + 2 * l) / 16, h = g.word(0x82A + 2 * l) / 16, base = l ? 0xE000 : 0xA000;
      if (w < 1 || h < 1 || w * h * 2 > (l ? 0x2000 : 0x4000)) continue;
      const int x0 = std::max(0, (left[l] >> 4) - margin), x1 = std::min(w - 1, ((left[l] + columns) >> 4) + margin);
      const int y0 = std::max(0, (top[l] >> 4) - margin), y1 = std::min(h - 1, ((top[l] + 224) >> 4) + margin);
      for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
          const uint8_t* at = ram + base + 2 * (y * w + x);
          const Lamp what = what_[l][(at[0] | at[1] << 8) & 0x1FF];
          if (what != Lamp::kNone) found.push_back({x * 16 - left[l], y * 16 - top[l], what});
        }
      }
    }
    return found;
  }

 private:
  void learn(const Rom& rom, const Game& g) {
    if (g.map() == map_) return;
    map_ = g.map();
    const Rom::Loaded m = rom.load(map_, [&](int f) { return g.flag(f); });
    for (int l = 0; l < 2; ++l) {
      any_[l] = false;
      for (int b = 0; b < 512; ++b) {
        what_[l][b] = Lamp::kNone;
        const uint32_t print = lampPrint(m, l, b);
        if (!print) continue;
        for (const LampDrawing& d : kLampDrawings) if (d.print == print) what_[l][b] = d.what, any_[l] = true;
      }
    }
  }

  int map_ = -1;
  bool any_[2] = {};
  Lamp what_[2][512] = {};
};

}  // namespace ark
