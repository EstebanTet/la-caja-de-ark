// Any place of the game out of the pieces that somebody has painted. Seven hundred of them are enough for four hundred
// places, because the game makes its places the same way: with tiles of 8x8 points, turned round, and in other colours.
//
// Of each tile of a piece the app keeps a number that says its drawing, whatever its colours and however it is turned.
// The place is covered with parts as large as can be, so that what was painted together stays together.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <queue>
#include <unordered_map>
#include <vector>

namespace ark_light {

class Mosaic {
 public:
  /// The drawing of a tile. [is] 0: of a single colour.
  struct Tile {
    uint32_t is = 0;
    uint16_t colors = 0;  // a number for its colours, in the order they appear
    uint8_t turned = 0;   // 1: left to right, 2: upside down, of the one that gives the number; 4, 8: and it is the same so
  };
  struct Sheet {
    int w = 0, h = 0;  // in tiles
    std::vector<Tile> tiles;
  };
  /// Where a tile of a place is taken from.
  struct From {
    int16_t sheet = -1, x = 0, y = 0;
    uint8_t turned = 0;
    bool other = false;  // with other colours
  };

  static Tile tile(const uint32_t* p, int stride) {
    uint32_t best = 0;
    Tile t;
    uint32_t n[4];
    for (int turn = 0; turn < 4; ++turn) {
      uint32_t seen[64], h = 2166136261u, c = 2166136261u;
      int many = 0;
      for (int i = 0; i < 64; ++i) {
        const int x = turn & 1 ? 7 - (i & 7) : i & 7, y = turn & 2 ? 7 - (i >> 3) : i >> 3;
        const uint32_t v = p[y * stride + x] & 0xFFFFFF;
        int j = 0;
        while (j < many && seen[j] != v) ++j;
        if (j == many) seen[many++] = v, c = (c ^ v) * 16777619u, c ^= c >> 15;
        h = (h ^ (uint32_t)j) * 16777619u;
        h ^= h >> 15;
      }
      if (many == 1) return t;
      n[turn] = h;
      if (!turn || h < best) best = h, t.turned = (uint8_t)turn, t.colors = (uint16_t)(c ^ c >> 16);
    }
    t.is = best ? best : 1;
    for (int k = 1; k < 3; ++k) if (n[t.turned ^ k] == best) t.turned |= (uint8_t)(k << 2);
    return t;
  }

  static Sheet sheet(const uint32_t* p, int w, int h, int stride) {
    Sheet s{w, h, std::vector<Tile>((size_t)w * h)};
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) s.tiles[(size_t)y * w + x] = tile(p + ((size_t)y * stride + x) * 8, stride);
    return s;
  }

  void add(Sheet s) {
    const int n = (int)sheets_.size();
    for (size_t i = 0; i < s.tiles.size(); ++i) if (s.tiles[i].is) where_[s.tiles[i].is].push_back({n, (int)i});
    sheets_.push_back(std::move(s));
  }
  const Sheet& at(int n) const { return sheets_[n]; }
  size_t size() const { return sheets_.size(); }

  /// Where each tile of a place comes from.
  std::vector<From> cover(const Sheet& place) const {
    std::vector<From> out(place.tiles.size());
    std::unordered_map<uint64_t, float> lay;  // a sheet, laid in one way
    std::unordered_map<uint32_t, int> uses;
    for (const Tile& t : place.tiles) if (t.is) ++uses[t.is];
    for (int y = 0; y < place.h; ++y) {
      for (int x = 0; x < place.w; ++x) {
        const Tile& t = place.tiles[(size_t)y * place.w + x];
        const auto f = t.is ? where_.find(t.is) : where_.end();
        if (f == where_.end()) continue;
        const auto& all = f->second;
        // Those that are everywhere, as the grass, say little: a few of them will do, the rest come along with the others.
        const size_t step = std::max<size_t>(1, all.size() / kFew);
        for (size_t i = (size_t)(x * 7 + y * 13) % step; i < all.size(); i += step) {
          const Sheet& s = sheets_[all[i].first];
          const Tile& o = s.tiles[all[i].second];
          for (int turn = 0; turn < 4; ++turn) if (same(t, o, turn)) lay[key(all[i].first, turn, x, y, all[i].second % s.w, all[i].second / s.w)] += worth(t, o, turn);
        }
      }
    }
    std::priority_queue<std::pair<float, uint64_t>> best;
    for (const auto& l : lay) best.push({l.second * 1e9f, l.first});
    std::vector<uint8_t> used(sheets_.size(), 0);
    while (!best.empty()) {
      const auto top = best.top();
      best.pop();
      float much = 0;
      each(place, top.second, [&](size_t i, const Tile& t, const Tile& o, int turn, int, int) { if (out[i].sheet < 0) much += worth(t, o, turn); });
      if (much <= 0) continue;
      if (used[top.second >> 40]) much *= 1.3f;
      if (!best.empty() && much < best.top().first) { best.push({much, top.second}); continue; }
      each(place, top.second, [&](size_t i, const Tile& t, const Tile& o, int turn, int x, int y) {
        if (out[i].sheet < 0) out[i] = {(int16_t)(top.second >> 40), (int16_t)x, (int16_t)y, (uint8_t)turn, t.colors != o.colors};
      });
      used[top.second >> 40] = 1;
    }
    return out;
  }

 private:
  static constexpr int kFew = 24, kHalf = 4096;

  // [o] turned so is [t].
  static bool same(const Tile& t, const Tile& o, int turn) {
    const int d = (t.turned ^ o.turned ^ turn) & 3, free = t.turned >> 2;
    return t.is == o.is && !(d & ~free);
  }
  static float worth(const Tile& t, const Tile& o, int turn) { return (t.colors == o.colors ? 1.f : .5f) * (turn ? .9f : 1.f); }

  static uint64_t key(int sheet, int turn, int x, int y, int sx, int sy) {
    const int a = turn & 1 ? sx + x : sx - x, b = turn & 2 ? sy + y : sy - y;
    return (uint64_t)sheet << 40 | (uint64_t)turn << 32 | (uint64_t)(a + kHalf) << 16 | (uint64_t)(b + kHalf);
  }

  template <class F> void each(const Sheet& place, uint64_t lay, const F& f) const {
    const int turn = (int)(lay >> 32 & 255), a = (int)(lay >> 16 & 0xFFFF) - kHalf, b = (int)(lay & 0xFFFF) - kHalf;
    const Sheet& s = sheets_[lay >> 40];
    for (int sy = 0; sy < s.h; ++sy) {
      const int y = turn & 2 ? b - sy : sy - b;
      if (y < 0 || y >= place.h) continue;
      for (int sx = 0; sx < s.w; ++sx) {
        const int x = turn & 1 ? a - sx : sx - a;
        if (x < 0 || x >= place.w) continue;
        const size_t i = (size_t)y * place.w + x;
        const Tile &t = place.tiles[i], &o = s.tiles[(size_t)sy * s.w + sx];
        if (t.is && same(t, o, turn)) f(i, t, o, turn, sx, sy);
      }
    }
  }

  std::vector<Sheet> sheets_;
  std::unordered_map<uint32_t, std::vector<std::pair<int, int>>> where_;
};

}  // namespace ark_light
