// Everybody but Ark: people, animals and plants that somebody has painted again. Which of their drawings each one is shown
// with, and where, by the sprites of the picture. The pieces of each drawing come from the cartridge that is played.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "../ark_museum.h"
#include "../wide/wide.h"
#include "figures.h"

namespace ark_light {

class Crowd {
 public:
  struct Colors { uint32_t c[16] = {}; };  // R in the low byte

  /// [list]: assets/gente/gente.bin.
  void read(const std::vector<uint8_t>& list) {
    figures_.clear();
    painted_.clear();
    steps_.clear();
    loose_.clear();
    const auto word = [&](size_t a) { return a + 1 < list.size() ? list[a] | list[a + 1] << 8 : 0; };
    if (list.size() < 8 || std::memcmp(list.data(), "GEN1", 4)) return;
    const int many = word(4), steps = word(6);
    if (list.size() < 8 + (size_t)many * 18 + (size_t)steps * 14) return;
    size_t a = 8;
    for (int i = 0; i < many; ++i, a += 18) {
      figures_.push_back({(uint16_t)word(a), (uint16_t)word(a + 2), (uint16_t)word(a + 4), (uint16_t)word(a + 6), (uint16_t)word(a + 8), (int16_t)word(a + 10), (int16_t)word(a + 12), (uint16_t)word(a + 14)});
      painted_.push_back(word(a + 16));
    }
    for (int i = 0; i < steps; ++i, a += 14) {
      const Step s{word(a), word(a + 2), word(a + 4), word(a + 6), (int16_t)word(a + 8), (int16_t)word(a + 10), word(a + 12)};
      if (s.set < ark::Actors::kSets && s.figure < many) steps_.push_back(s);
    }
    actors_ = steps_.size();
    // Those of nobody: coins, crystals, the book on a table. The console always has them, and the list says what they are made of.
    if (a + 14 > list.size() || std::memcmp(&list[a], "SUE1", 4)) return;
    for (int i = 0; i < 2; ++i) looseColors_[i] = word(a + 4 + 4 * i) | (uint32_t)word(a + 6 + 4 * i) << 16 | 0xC00000;
    const int loose = word(a + 12);
    a += 14;
    for (int i = 0; i < loose && a + 12 <= list.size(); ++i) {
      const int pieces = list[a + 11];
      const Step s{ark::Actors::kSets, 0, word(a), word(a + 2), (int16_t)word(a + 4), (int16_t)word(a + 6), word(a + 8)};
      const int palette = list[a + 10] & 7;
      a += 12;
      if (s.figure >= many || !pieces || a + 18 * (size_t)pieces > list.size()) return;
      for (int flip = 0; flip < 2; ++flip) {
        Look l;
        l.step = (int)steps_.size();
        l.flip = flip;
        l.palette = palette;
        for (int n = 0; n < pieces; ++n) {
          const size_t p = a + 18 * (size_t)n;
          Part q;
          q.x = (int16_t)word(p + 2 * flip);
          q.y = (int16_t)word(p + 4);
          q.big = list[p + 6];
          q.turned = list[p + 7] ^ flip;
          q.palette = list[p + 8];
          q.tiles = 0;
          for (int b = 7; b >= 0; --b) q.tiles = q.tiles << 8 | list[p + 10 + b];
          l.parts.push_back(q);
          l.left = n ? std::min<int>(l.left, q.x) : q.x;
          l.top = n ? std::min<int>(l.top, q.y) : q.y;
        }
        loose_.push_back(std::move(l));
      }
      steps_.push_back(s);
      a += 18 * (size_t)pieces;
    }
  }

  /// Another cartridge: everything has to be learnt again.
  void forget() {
    looks_.clear();
    first_.clear();
    colors_.clear();
    next_ = 0;
  }

  /// Learns a few more of the pieces, at most [sets] actors: unpacking them all at once would be noticed. False: that was all.
  bool learn(const ark::Actors& all, int sets) {
    if (colors_.empty()) {
      colors_.resize(ark::Actors::kSets + 2);  // the last ones, all nothing, are of who is painted as he is seen
      for (int i = 0; i < ark::Actors::kSets; ++i) all.colors(i, colors_[i].c);
      all.colorsAt(looseColors_[all.spanish() ? 0 : 1], colors_[ark::Actors::kSets].c);
      for (const Look& l : loose_) keep(l);
    }
    for (; sets > 0 && next_ < actors_; --sets) {
      const int set = steps_[next_].set;
      ark::Bytes tiles;
      const ark::Bytes f = all.pieces(set, &tiles);
      for (; next_ < actors_ && steps_[next_].set == set; ++next_) {
        const size_t at = steps_[next_].at;
        const int count = at + 16 < f.size() ? f[at + 16] : 0;
        if (count < 1 || count > 100 || at + 17 + 7 * (size_t)count > f.size()) continue;
        for (int flip = 0; flip < 2; ++flip) {
          Look l;
          l.step = (int)next_;
          l.flip = flip;
          for (int i = 0; i < count; ++i) {
            const uint8_t* p = &f[at + 17 + 7 * i];
            const int look = p[5] | p[6] << 8;
            Part q;
            q.x = (int16_t)(p[1 + flip] - f[at + flip]);
            q.y = (int16_t)(p[3] - f[at + 2]);
            q.big = p[0] != 0;
            q.palette = look >> 9 & 7;
            q.turned = (uint8_t)(((look >> 14 & 1) ^ flip) | (look >> 15 & 1) << 1);
            q.tiles = kSeed;
            for (int t = 0; t < (q.big ? 4 : 1); ++t) {
              const size_t from = (size_t)((look & 0x1FF) + (t & 1) + (t >> 1) * 16) * 32;
              for (int b = 0; b < 32; b += 2) q.tiles = mix(q.tiles, from + b + 1 < tiles.size() ? tiles[from + b] | tiles[from + b + 1] << 8 : 0);
            }
            l.parts.push_back(q);
            l.left = i ? std::min<int>(l.left, q.x) : q.x;
            l.top = i ? std::min<int>(l.top, q.y) : q.y;
          }
          int much[8] = {};
          for (const Part& p : l.parts) much[p.palette] += p.big ? 4 : 1;
          l.palette = (int)(std::max_element(much, much + 8) - much);
          keep(std::move(l));
        }
      }
    }
    return next_ < actors_;
  }

  /// The sheets that are open, a bit each, and those somebody would have needed: till then he is as the console draws him.
  std::atomic<uint32_t> open{~0u};
  mutable std::atomic<uint32_t> asked{0};

  bool ready() const { return !looks_.empty(); }
  const Figures::Figure& figure(int n) const { return figures_[n]; }
  /// The colours a drawing was painted with, and those of who is seen with a step.
  const uint32_t* painted(int n) const { return colors_[painted_[n]].c; }
  const uint32_t* worn(int step) const { return colors_[steps_[step].set].c; }
  int seen(int step) const { return steps_[step].set; }

  /// Those among the 128 [sprites] from [first] on, without the ones from [from] to [to]: up to [most], in their order.
  /// [cgram]: the 256 colours of the console.
  int find(const ark_wide::Sprite* sprites, const uint16_t* video, const uint16_t* cgram, unsigned base, unsigned base2, int first, int from, int to, int columns, ark_wide::Found* out, int most) const {
    int many = 0;
    Part now[128];
    for (int i = first; i < 128; ++i) {
      const auto& s = sprites[i];
      Part& p = now[i];
      p.x = (int16_t)(s.x >= 352 ? s.x - 512 : s.x);
      p.y = (int16_t)((s.y > 224 ? s.y - 256 : s.y) - 1);  // the first line of the picture is the 1
      p.big = s.big;
      p.turned = s.hflip | s.vflip << 1;
      p.tiles = kSeed;
      if (p.y >= 224 || p.y + (s.big ? 16 : 8) <= 0) {
        p.tiles = 0;
        continue;
      }
      for (int t = 0; t < (s.big ? 4 : 1); ++t) {
        const unsigned tile = ((s.look + (t >> 1) * 16) & 0xF0) | ((s.look + (t & 1)) & 15), at = ((s.look >> 8 ? base2 : base) + tile * 16) & 0x7FFF;
        for (int b = 0; b < 16; ++b) p.tiles = mix(p.tiles, video[(at + b) & 0x7FFF]);
      }
    }
    for (int i = first; i < 128 && many < most;) {
      if ((i >= from && i < to) || !now[i].tiles) {
        ++i;
        continue;
      }
      int best = 0;
      const Look* is = nullptr;
      int wears = 0;
      int dx = 0, dy = 0;
      float off = 0;
      if (const auto f = first_.find(key(now[i])); f != first_.end()) {
        for (const auto& [n, part] : f->second) {
          const Look& l = looks_[n];
          const int x = now[i].x - l.parts[part].x, y = now[i].y - l.parts[part].y;
          const int end = i < from ? from : 128, count = same(l, part, x, y, now, sprites, i, end, columns);
          if (!count || count < best) continue;
          // Some are the same but for what they wear, and each one has a drawing.
          const int dress = (sprites[i].palette - l.parts[part].palette + l.palette) & 7;
          const float other = unlike(colors_[steps_[l.step].set].c, cgram + 128 + dress * 16);
          if (count > best || other < off) best = count, is = &l, dx = x, dy = y, off = other, wears = dress;
        }
      }
      if (!is) {
        ++i;
        continue;
      }
      const Step& s = steps_[is->step];
      const Figures::Figure& g = figures_[s.figure];
      if (!(open >> (g.sheet & 31) & 1)) {
        asked |= 1u << (g.sheet & 31);
        i += best;
        continue;
      }
      ark_wide::Found& o = out[many++];
      o = {};
      o.from = i;
      o.to = i + best;
      o.figure = s.figure;
      o.step = is->step;
      o.palette = wears;
      o.standsX = dx;
      o.standsY = dy;
      o.mirrored = s.mirrored ^ is->flip;
      const int wide = g.columns, left = is->flip ? s.wide - s.x - wide : s.x, k = Figures::kTimes;
      o.x = (dx + is->left + left) * k + (o.mirrored ? wide * k - g.left - g.w : g.left);
      o.y = (dy + is->top + s.y) * k + g.top;
      o.w = g.w;
      o.h = g.h;
      i += best;
    }
    return many;
  }

 private:
  static constexpr uint64_t kSeed = 0xCBF29CE484222325ull;
  struct Step { int set, at, figure, mirrored, x, y, wide; };
  struct Part {
    int16_t x = 0, y = 0;
    uint8_t big = 0, turned = 0, palette = 0;
    uint64_t tiles = 0;
  };
  struct Look {
    int step = 0, flip = 0, left = 0, top = 0;
    int palette = 0;  // of most of him: somebody's hands are of another
    std::vector<Part> parts;
  };

  void keep(Look l) {
    // It may begin by any of them: those before can be out of the picture.
    for (int i = 0; i < (int)l.parts.size(); ++i) first_[key(l.parts[i])].push_back({(int)looks_.size(), i});
    looks_.push_back(std::move(l));
  }

  static uint64_t mix(uint64_t h, unsigned v) { return (h ^ v ^ h >> 29) * 0x100000001B3ull; }
  static uint64_t key(const Part& p) { return p.tiles ^ (uint64_t)(p.big | p.turned << 1) << 61; }

  /// How many sprites from [at] on are the pieces of [l] from [part] on, 0 if they are not. The game leaves out what is not
  /// in the picture, and only that may be missing.
  static int same(const Look& l, int part, int dx, int dy, const Part* now, const ark_wide::Sprite* sprites, int at, int end, int columns) {
    int n = at;
    for (int i = 0; i < (int)l.parts.size(); ++i) {
      const Part& p = l.parts[i];
      if (i >= part && n < end && now[n].big == p.big && now[n].turned == p.turned && now[n].tiles == p.tiles && now[n].x == p.x + dx && now[n].y == p.y + dy && ((sprites[n].palette - p.palette - sprites[at].palette + l.parts[part].palette) & 7) == 0) {
        ++n;
        continue;
      }
      const int x = p.x + dx, y = p.y + dy, size = p.big ? 16 : 8, side = (columns - 256) / 2;
      if (x + size > -side && x < 256 + side && y + size > 0 && y < 223) return 0;
    }
    return n - at;
  }

  /// How different two groups of colours are, whatever the light: what is in each one is a part of all of it.
  static float unlike(const uint32_t* his, const uint16_t* now) {
    float a[45], b[45], all = 1e-3f, most = 1e-3f, off = 0;
    for (int i = 0; i < 45; ++i) {
      a[i] = his[1 + i / 3] >> 8 * (i % 3) & 255, all += a[i];
      b[i] = now[1 + i / 3] >> 5 * (i % 3) & 31, most += b[i];
    }
    for (int i = 0; i < 45; ++i) off += std::abs(a[i] / all - b[i] / most);
    return off;
  }

  std::vector<Figures::Figure> figures_;
  std::vector<int> painted_;
  std::vector<Step> steps_;
  size_t actors_ = 0;  // how many of them are of somebody
  std::vector<Look> looks_, loose_;
  uint32_t looseColors_[2] = {};  // in the Spanish cartridge, and in the English one
  std::vector<Colors> colors_;  // of each actor
  std::unordered_map<uint64_t, std::vector<std::pair<int, int>>> first_;
  size_t next_ = 0;
};

}  // namespace ark_light
