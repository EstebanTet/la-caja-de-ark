// The things of the box, painted again: where the console draws the little picture of one of them, in the rooms of the box or
// in a shop, this knows which one it is. No GL nor Android here.
#pragma once

#include <cmath>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "../ark_rom.h"
#include "moment.h"

namespace ark_light {

class Things {
 public:
  static constexpr int kCell = 72, kEdge = 4, kRow = 16;  // of its sheet, with one of 64 x 64 in each

  /// [sheet]: 2048 x 2048; those that are not there are left as they are.
  void learn(const ark::Rom& rom, const std::vector<uint32_t>& sheet) {
    which_.clear();
    if (!rom.ok() || sheet.size() != 2048 * 2048) return;
    for (int id = 1; id < 256; ++id) {
      int much = 0;
      for (int i = 0; i < 64 * 64; i += 7) much += sheet[(size_t)(id / kRow * kCell + kEdge + i / 64) * 2048 + id % kRow * kCell + kEdge + i % 64] >> 31;
      if (much < 20) continue;
      uint8_t which[256];
      Known k;
      k.id = id;
      rom.icon(id, which, k.colors);
      bool used[16] = {};
      for (const uint8_t c : which) used[c & 15] = true;
      for (int i = 0; i < 16; ++i) if (!i || !used[i]) k.colors[i] = 0;
      which_[number(which)].push_back(k);
    }
  }

  /// The number in the game of a drawing of 16 x 16, 0 if it is of none of them: which colour each point has, 0 to 15, and
  /// those, R in the low byte. [bright]: how much they are of its own; a shop has what is too dear half in the dark.
  int of(const uint8_t* which, const uint32_t* colors, float* bright) const {
    const auto f = which_.find(number(which));
    if (f == which_.end()) return 0;
    int id = 0;
    float best = 12;
    for (const Known& k : f->second) {  // several have the same drawing
      float xx = 1, xy = 1, off = 0;
      int n = 0;
      const auto each = [&](auto what) { for (int i = 1; i < 16; ++i) if (k.colors[i] >> 24) for (int c = 0; c < 24; c += 8) what((float)(k.colors[i] >> c & 255), (float)(colors[i] >> c & 255)); };
      each([&](float a, float b) { xx += a * a, xy += a * b, ++n; });
      const float g = xy / xx;
      if (!n || g < .1f || g > 1.2f) continue;
      each([&](float a, float b) { off += std::fabs(b - a * g); });
      if (off / n >= best) continue;
      best = off / n, id = k.id, *bright = g;
    }
    return id;
  }
  size_t count() const { return which_.size(); }

  /// To be drawn with the people. [x], [y]: its corner, in points of the picture, [w] x [h].
  static std::shared_ptr<const Guise> guise(int id, int sheet, int x, int y, float bright, int w, int h) {
    if (x <= -16 || y <= -16 || x >= w || y >= h) return nullptr;
    auto g = std::make_shared<Guise>();
    g->sheet = sheet;
    g->from[0] = id % kRow * kCell + kEdge, g->from[1] = id / kRow * kCell + kEdge;
    g->w = g->h = 64;
    g->x = x * 4, g->y = y * 4;
    for (float& k : g->gain) k = bright;
    g->thing = true;
    g->left = x < 0 ? 0 : x, g->top = y < 0 ? 0 : y;
    g->columns = (x + 16 > w ? w : x + 16) - g->left, g->rows = (y + 16 > h ? h : y + 16) - g->top;
    g->seen.assign((size_t)g->columns * g->rows, 0xFF000000u);
    g->how.assign(g->seen.size(), 0x80808080u);
    g->covers.assign(g->seen.size(), 0);
    return g;
  }

 private:
  struct Known { int id = 0; uint32_t colors[16] = {}; };
  static uint64_t number(const uint8_t* p) {
    uint64_t h = 0xCBF29CE484222325ull;
    for (int i = 0; i < 256; ++i) h = (h ^ p[i]) * 0x100000001B3ull;
    return h;
  }
  std::unordered_map<uint64_t, std::vector<Known>> which_;
};

}  // namespace ark_light
