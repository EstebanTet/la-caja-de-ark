// Which of his drawings Ark is shown with, and where: by the sprites of the picture, that are compared with the pieces the
// cartridge has for each one. So that another drawing of the same can be put there (light_gl.h).
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "../ark_rom.h"
#include "../wide/wide.h"

namespace ark_light {

class Figures {
 public:
  static constexpr int kTimes = 4;  // points of the new drawings for each one of the console

  /// One of the new drawings: which sheet, where in it, and where it goes from the corner of what it replaces, in its points.
  struct Figure {
    uint16_t sheet = 0, x = 0, y = 0, w = 0, h = 0;
    int16_t left = 0, top = 0;
    uint16_t columns = 0;  // of the console, what it replaces
  };

  /// [list]: assets/heroe/ark.bin, that says which drawings there are and of which of the cartridge is each one.
  void read(const std::vector<uint8_t>& list) {
    figures_.clear();
    steps_.clear();
    const auto word = [&](size_t a) { return a + 1 < list.size() ? list[a] | list[a + 1] << 8 : 0; };
    if (list.size() < 8 || std::memcmp(list.data(), "ARK1", 4)) return;
    const int many = word(4), steps = word(6);
    if (list.size() < 8 + (size_t)many * 16 + (size_t)steps * 12) return;
    size_t a = 8;
    for (int i = 0; i < many; ++i, a += 16) {
      figures_.push_back({(uint16_t)word(a), (uint16_t)word(a + 2), (uint16_t)word(a + 4), (uint16_t)word(a + 6), (uint16_t)word(a + 8), (int16_t)word(a + 10), (int16_t)word(a + 12), (uint16_t)word(a + 14)});
    }
    for (int i = 0; i < steps; ++i, a += 12) {
      Step s;
      s.set = list[a];
      s.mirrored = list[a + 1];
      s.at = word(a + 2);
      s.figure = word(a + 4);
      s.x = (int16_t)word(a + 6);
      s.y = (int16_t)word(a + 8);
      s.wide = word(a + 10);
      if (s.set >= 1 && s.set <= 6 && s.figure < many) steps_.push_back(s);
    }
  }

  /// The pieces of each one, from the cartridge. [rom] is not kept.
  void cartridge(const ark::Rom& rom) {
    looks_.clear();
    if (!rom.ok()) return;
    for (size_t n = 0; n < steps_.size(); ++n) {
      const Step& s = steps_[n];
      const uint32_t list = 0xC0A24F + 6 * (s.set - 1), at = far(rom, list) + s.at, tiles = far(rom, list + 3);
      const int count = rom.at(at + 16);
      if (count < 1 || count > 128) continue;
      for (int flip = 0; flip < 2; ++flip) {
        Look l;
        l.step = (int)n;
        l.flip = flip;
        for (int i = 0; i < count; ++i) {
          const uint32_t p = at + 17 + 7 * i;
          const int look = rom.word(p + 5);
          Part q;
          q.big = rom.at(p) != 0;
          q.x = (int16_t)(rom.at(p + 1 + flip) - rom.at(at + flip));
          q.y = (int16_t)(rom.at(p + 3) - rom.at(at + 2));
          q.hflip = (look >> 14 & 1) ^ flip;
          q.vflip = look >> 15 & 1;
          q.palette = look >> 9 & 7;
          for (int b = 0; b < 32; ++b) q.tile[b] = rom.at(tiles + (look & 0x1FF) * 32 + b);
          l.parts.push_back(q);
          l.left = i ? std::min<int>(l.left, q.x) : q.x;
          l.top = i ? std::min<int>(l.top, q.y) : q.y;
        }
        looks_[count << 3 | l.parts[0].big << 2 | l.parts[0].hflip << 1 | l.parts[0].vflip].push_back(std::move(l));
      }
    }
  }

  bool ready() const { return !looks_.empty(); }
  const Figure& figure(int n) const { return figures_[n]; }

  /// The colours that Ark has in the cartridge, as a picture has them (R in the low byte).
  static bool colors(const ark::Rom& rom, uint32_t* out) {
    if (!rom.ok()) return false;
    const uint32_t from = rom.language() == ark::Language::kSpanish ? 0xF3DDC0 : 0xF3DDB2;
    for (int i = 0; i < 16; ++i) out[i] = ark::Rom::rgb(rom.word(from + 2 * i));
    return true;
  }

  /// Among the 128 [sprites], with their tiles in [video] from the word [base] (and [base2], the second table) on.
  bool find(const ark_wide::Sprite* sprites, const uint16_t* video, unsigned base, unsigned base2, ark_wide::Found& out) const {
    for (int from = 0; from < 128; ++from) {
      const auto& a = sprites[from];
      if (a.look || a.y >= 240) continue;  // the game keeps the first tiles for him
      for (int count = 128 - from; count > 0; --count) {
        const auto f = looks_.find(count << 3 | a.big << 2 | a.hflip << 1 | a.vflip);
        if (f == looks_.end()) continue;
        for (const Look& l : f->second) {
          if (!same(l, sprites + from, video, base, base2)) continue;
          const Step& s = steps_[l.step];
          const Figure& g = figures_[s.figure];
          const int x = signedX(a.x) - l.parts[0].x + l.left, y = signedY(a.y) - l.parts[0].y + l.top;  // the corner of its pieces
          out.from = from;
          out.to = from + count;
          out.figure = s.figure;
          out.palette = a.palette;
          out.arm = -1;
          for (int i = 0; i < count; ++i) if (l.parts[i].palette == 1) out.arm = sprites[from + i].palette;
          for (int i = count - 1; i >= 0; --i) if (!l.parts[i].palette) out.palette = sprites[from + i].palette;  // what he has in his hands has others
          out.standsX = signedX(a.x) - l.parts[0].x;
          out.standsY = signedY(a.y) - l.parts[0].y;
          out.mirrored = s.mirrored ^ l.flip;
          // What the drawing replaces has its own corner; in the sheet it may be the other way round.
          const int wide = g.columns, left = l.flip ? s.wide - s.x - wide : s.x;
          out.x = (x + left) * kTimes + (out.mirrored ? wide * kTimes - g.left - g.w : g.left);
          out.y = (y + s.y) * kTimes + g.top;
          out.w = g.w;
          out.h = g.h;
          return true;
        }
      }
    }
    return false;
  }

 private:
  struct Step {
    int set = 0, mirrored = 0, at = 0, figure = 0, x = 0, y = 0, wide = 0;
  };
  struct Part {
    int16_t x = 0, y = 0;
    uint8_t big = 0, hflip = 0, vflip = 0, palette = 0, tile[32];
  };
  struct Look {
    int step = 0, flip = 0, left = 0, top = 0;
    std::vector<Part> parts;
  };

  static uint32_t far(const ark::Rom& rom, uint32_t a) { return rom.word(a) | rom.at(a + 2) << 16; }
  static int signedX(int x) { return x >= 352 ? x - 512 : x; }
  static int signedY(int y) { return (y > 224 ? y - 256 : y) - 1; }  // the first line of the picture is the 1

  // The colours do not count: what he has in his hands comes with its own.
  static bool same(const Look& l, const ark_wide::Sprite* s, const uint16_t* video, unsigned base, unsigned base2) {
    const int n = (int)l.parts.size(), dx = s[0].x - l.parts[0].x, dy = s[0].y - l.parts[0].y;
    for (int i = 0; i < n; ++i) {
      const auto& p = l.parts[i];
      if (s[i].big != p.big || s[i].hflip != p.hflip || s[i].vflip != p.vflip || ((s[i].x - p.x - dx) & 511) || ((s[i].y - p.y - dy) & 255)) return false;
    }
    for (int i = 0; i < n; ++i) {
      const unsigned at = (s[i].look >> 8 ? base2 : base) + (s[i].look & 255) * 16;
      for (int b = 0; b < 16; ++b) if (video[(at + b) & 0x7FFF] != (l.parts[i].tile[b * 2] | l.parts[i].tile[b * 2 + 1] << 8)) return false;
    }
    return true;
  }

  std::vector<Figure> figures_;
  std::vector<Step> steps_;
  std::unordered_map<int, std::vector<Look>> looks_;
};

}  // namespace ark_light
