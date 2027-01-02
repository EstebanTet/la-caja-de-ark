// The game being played, read from its memory: what the panel shows of it. No Android here.
// The places are the same in the Spanish and in the English version.
#pragma once

#include <cstdio>
#include <cstdlib>

#include "ark_rom.h"

namespace ark {

class Game {
 public:
  /// [wram]: the console's 128 KiB.
  Game(const Rom& rom, const uint8_t* wram) : rom_(rom), w_(wram) {}

  const Rom& rom() const { return rom_; }
  int byte(int a) const { return w_[a]; }
  int word(int a) const { return w_[a] | w_[a + 1] << 8; }
  uint32_t bcd(int a, int bytes) const {
    uint32_t v = 0;
    for (int i = bytes - 1; i >= 0; --i) v = v * 100 + (w_[a + i] >> 4) * 10 + (w_[a + i] & 15);
    return v;
  }
  bool flag(int n) const { return w_[0x6C0 + n / 8] >> (n & 7) & 1; }

  int map() const { return word(0x47E); }
  /// A game is going on: not the title nor the saved games.
  bool playing() const { return rom_.ok() && level() >= 1 && level() <= 60 && maxLife() > 0 && map() > 1 && map() != 4 && player() != 0; }
  /// What the game shows by itself before it begins: its names, the story, the title and the walk with those who made it.
  bool show() const { return map() <= 1 || map() == 4 || (map() >= 0x22 && map() <= 0x25); }
  /// The world from above, the films between two chapters, the planetarium, the plane and the names of the end.
  bool film() const { const int m = map(); return m == 2 || m == 3 || m == 5 || m == 7 || m == 0x23 || m == 0x26 || m == 0x106; }
  /// The card of a chapter, which also comes in the middle of a game.
  bool card() const { return map() == 0x129; }
  /// The player has the control: no scene, no conversation.
  bool free() const { return !word(0x45E) && !word(0xDC2); }
  /// Stopped with START: the game waits in a small loop, and where it comes back to is in its stack. In all versions the same.
  bool halted() const {
    for (int a = 0x1EC; a < 0x1FD; ++a) if (w_[a] == 0x61 && w_[a + 1] == 0x82 && w_[a + 2] == 0x80) return true;
    return false;
  }
  bool world() const { return byte(0x48B) & 0x40; }
  bool under() const { return byte(0x884) == 0xD8; }

  int level() const { return byte(0x656); }
  int life() const { return word(0x65D); }
  int maxLife() const { return word(0x657); }
  uint32_t gems() const { return bcd(0x694, 3); }
  uint32_t experience() const { return bcd(0x690, 3); }
  /// What is missing for the next level; 0 at the last one.
  uint32_t toNext() const {
    const uint32_t need = rom_.bcd(rom_.tables().levels + 11 * level(), 3);
    return need > experience() ? need - experience() : 0;
  }

  /// How much of this level is done, in hundredths.
  int done() const {
    const uint32_t from = rom_.bcd(rom_.tables().levels + 11 * (level() - 1), 3), need = rom_.bcd(rom_.tables().levels + 11 * level(), 3);
    if (need <= from || experience() <= from) return 0;
    return (int)std::min<uint32_t>(100, (experience() - from) * 100 / (need - from));
  }
  /// The name that was given to the hero.
  std::string hero() const {
    std::string out;
    for (int a = 0x610; a < 0x620 && w_[a] < 0x80; ++a) out += rom_.letter(w_[a]);
    return Rom::trimmed(out);
  }

  struct Foe {
    int number, life, most, level, x, y;  // from the hero, in pixels
  };
  /// Who can be fought and is in sight; those who have just fallen, with no life left. Who has been hit flickers, and is
  /// not here in every other picture.
  std::vector<Foe> foes() const {
    std::vector<Foe> out;
    const int p = player();
    if (!p || world()) return out;
    const uint32_t table = rom_.tables().monsters;
    for (int i = 0; i < 0xFC; i += 2) {
      const int a = word(0xC24 + i);
      if (a < 0x1000 || a >= 0x2000) break;
      const int record = word(0x11022 + a), life = word(0x1102A + a);
      const int x = (int16_t)(word(a) - word(p)), y = (int16_t)(word(a + 2) - word(p + 2));
      if (a == p || std::abs(x) > 170 || std::abs(y) > 140) continue;
      for (int n = 1; n <= 98; ++n) {
        if (rom_.word(table + 2 * n) != record) continue;
        const int most = rom_.word((table & 0xFF0000) | (record + 9));
        if (life <= most) out.push_back({n, life, most, rom_.at((table & 0xFF0000) | (record + 8)), x, y});
        break;
      }
    }
    return out;
  }

  /// Magic rocks that have not been made into anything.
  int rocks() const { return (int)bcd(0x7ED, 2); }
  /// Of those that lie about, the ones taken: each has a flag from $900 on.
  int rocksFound() const {
    int n = 0;
    for (int i = 0; i < 0x68; ++i) n += flag(0x900 + i);
    return n;
  }

  /// The record of who is played, 0 when there is none.
  int player() const {
    const int a = word(0xDEA);
    return a >= 0x100 && a < 0x2000 ? a : 0;
  }

  /// The name the game gives to where one is.
  std::string place() const { return rom_.whole(cutPlace()); }
  /// As it is written in the game, with its eight letters at most.
  std::string cutPlace() const {
    const uint32_t a = word(0x10806) | w_[0x10808] << 16;
    const int bank = a >> 16;
    if (bank < 0x80 || (a & 0xFFFF) < 0x8000) return {};
    return Rom::trimmed(rom_.text(a));
  }

  int width() const { return word(0x826) / 16; }
  int height() const { return word(0x82A) / 16; }

  /// Changes when the place looks different: another map, a door open, other colours.
  uint32_t mapPrint(const uint8_t* vram) const {
    uint32_t h = 2166136261u;
    const auto mix = [&](const uint8_t* p, size_t n, size_t step) {
      for (size_t i = 0; i < n; i += step) h = (h ^ p[i]) * 16777619u;
    };
    mix(w_ + 0x47E, 2, 1);
    h = (h ^ (w_[0x468] & 3)) * 16777619u;
    if (world()) return h;
    mix(w_ + 0xA000, std::min<size_t>(0x4000, (size_t)width() * height() * 2), 1);
    mix(w_ + 0x2000, 0x1800, 7);
    mix(w_ + 0x10600, 0x100, 1);
    // Not the water nor the fire, that change all the time: only whether there are tiles.
    int full = 0;
    for (int i = 0; i < 0x8000; i += 257) full += vram[i] != 0;
    return (h ^ (uint32_t)(full / 16)) * 16777619u;
  }

  /// The whole place, [scale] points for each block of 16.
  Picture area(const uint8_t* vram) const {
    const int w = width(), h = height();
    if (world() || w < 1 || h < 1 || w * h * 2 > 0x4000) return {};
    std::vector<uint32_t> colors(256, 0xFF000000);
    for (int i = 0; i < 128; ++i) colors[i] = Rom::rgb(word(0x10600 + 2 * i));
    const int w2 = word(0x828) / 16, h2 = word(0x82C) / 16;
    const bool two = w2 > 0 && h2 > 0 && w2 * h2 * 2 <= 0x2000;
    return drawLayers({vram, {w_ + 0x2000, w_ + 0x3000}, {w_ + 0xA000, w_ + 0xE000}, w, h, two ? w2 : 0, two ? h2 : 0, colors.data(), (w_[0x468] & 3) == 3, rom_.swapped(map())}, 0, 0, w, h, scale());
  }
  /// Points of the picture for each block of 16.
  int scale() const { return width() * height() > 80 * 80 ? 4 : 8; }

  /// The world as it is now, 4 points a block.
  Picture globe(const uint8_t* vram) const {
    if (!world()) return {};
    const int w = width(), h = height();
    if (w > 256 || h > 256) return {};
    Picture p{w * 4, h * 4, std::vector<uint32_t>((size_t)w * h * 16)};
    // Mode 7: the tiles are the odd bytes, 64 each; the four numbers of a block at 7E:2800.
    std::vector<uint32_t> small(256 * 4);
    for (int t = 0; t < 256; ++t) {
      for (int q = 0; q < 4; ++q) {
        uint32_t sum[3] = {0, 0, 0};
        for (int i = 0; i < 16; ++i) {
          const int at = t * 64 + ((q >> 1) * 4 + i / 4) * 8 + (q & 1) * 4 + i % 4;
          const uint32_t c = Rom::rgb(word(0x10600 + 2 * vram[2 * at + 1]));
          for (int k = 0; k < 3; ++k) sum[k] += c >> (8 * k) & 0xFF;
        }
        small[t * 4 + q] = 0xFF000000u | sum[2] / 16 << 16 | sum[1] / 16 << 8 | sum[0] / 16;
      }
    }
    const Bytes cells = worldCells();
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        for (int i = 0; i < 16; ++i) {
          const int tile = w_[0x2800 + cells[y * w + x] * 4 + (i / 8) * 2 + (i % 4) / 2];
          p.rgba[(size_t)(y * 4 + i / 4) * p.w + x * 4 + i % 4] = small[tile * 4 + (i / 4 % 2) * 2 + i % 2];
        }
      }
    }
    return p;
  }

  /// The blocks of the world as the story has left it, row by row.
  Bytes worldCells() const {
    const int w = width(), h = height();
    if (!world() || w > 256 || h > 256) return {};
    Bytes cells((size_t)w * h);
    const uint32_t bank = byte(0x884) << 16;
    for (int i = 0; i < w * h; ++i) cells[i] = i < 0x8000 ? rom_.at(bank | i) : rom_.at(0xDB0000 | i);
    pieces(cells, w, h);
    return cells;
  }

  /// Someone has been in that map. The game only notes it from number $100 on.
  bool visited(int map) const {
    if (map == this->map() || map < 0x100) return true;
    return map < 0x480 && w_[0x180E0 + (map - 0x100) / 8] >> (map & 7) & 1;
  }

  /// Who is played as drawn right now, 32x40 with the feet at (16, 36). The game keeps those tiles for it.
  Picture heroNow(const uint8_t* vram) const {
    const int p = player();
    if (!p) return {};
    Picture out{32, 40, std::vector<uint32_t>(32 * 40, 0)};
    const int feetX = (int16_t)(word(p) - word(0x81E)), feetY = (int16_t)(word(p + 2) - word(0x822));
    const bool all = world();  // there the camera is another one: it is always in the middle
    const int left = (all ? 128 : feetX) - 16, top = (all ? 128 : feetY) - 36;
    bool any = false;
    for (int i = std::min(word(0xC20), 0x200) - 4; i >= 0; i -= 4) {  // the first ones go in front
      const uint8_t* s = w_ + 0xA00 + i;
      const int high = w_[0xC00 + i / 16] >> (i / 4 % 4 * 2) & 3;
      const int tile = s[2] | (s[3] & 1) << 8, size = high & 2 ? 16 : 8;
      if (tile >= 0x20) continue;
      for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
          const int fx = s[3] & 0x40 ? size - 1 - x : x, fy = s[3] & 0x80 ? size - 1 - y : y;
          const uint8_t* bits = vram + 0x8000 + (tile + fx / 8 + fy / 8 * 16) * 32;
          const int c = Rom::pixel4([&](uint32_t n) { return bits[n]; }, fx & 7, fy & 7);
          const int px = s[0] - (high & 1) * 256 + x - left, py = s[1] + 1 + y - top;
          if (!c || px < 0 || py < 0 || px >= 32 || py >= 40) continue;
          out.rgba[py * 32 + px] = Rom::rgb(word(0x10600 + 2 * (128 + (s[3] >> 1 & 7) * 16 + c)));
          any = true;
        }
      }
    }
    return any ? out : Picture{};
  }

  /// The things carried, in the order of the box: number and how many.
  std::vector<std::pair<int, int>> bag(int page) const {
    static const int from[] = {0, 0x48, 0x68, 0x80, 0xE0};
    std::vector<std::pair<int, int>> out;
    for (int a = 0x18000 + from[page]; a < 0x18000 + from[page + 1]; a += 2) {
      if (page == 3 && a >= 0x180A0) break;
      out.push_back({w_[a], w_[a + 1]});
    }
    return out;
  }

 private:
  /// The parts of the world that the story changes: lists by row from DA:0002 on.
  void pieces(Bytes& cells, int w, int h) const {
    for (int y = 0; y < h; ++y) {
      uint32_t p = rom_.word(0xDA0000 + 2 * (y + 1));
      if (!p) continue;
      for (int n = 0; n < 32 && !(rom_.word(0xDA0000 + p) & 0x8000); ++n, p += 10) {
        const uint32_t e = 0xDA0000 + p;
        if (rom_.word(e) != map()) continue;
        const int f = rom_.word(e + 2);
        if (!(w_[0x740 + ((f & 0xFFF) >> 3)] >> (f & 7) & 1)) continue;
        const int from = rom_.word(e + 4), count = rom_.word(e + 6) + 1, x = rom_.word(e + 8) & (w - 1);
        for (int i = 0; i < count && x + i < w; ++i) cells[(size_t)y * w + x + i] = rom_.at(0xDA0000 + from + i);
      }
    }
  }

  const Rom& rom_;
  const uint8_t* w_;
};

}  // namespace ark
