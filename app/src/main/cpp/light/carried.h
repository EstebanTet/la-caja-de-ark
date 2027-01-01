// What Ark lifts over his head: a jar, a basket, a stone. The console cuts it out of the place and carries it about as a
// sprite; here it is cut out of the same place as it has been painted again. No GL nor Android here.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include "redrawn.h"

namespace ark_light {

constexpr int kCarriedEdge = 4;  // empty points round it

/// [sprite]: its 16 x 16 points, R in the low byte, 0 where there is nothing. [sheet]: the blocks of [place], 2048 x 2048.
/// Null if it is not of this place, or it has not been painted.
inline std::shared_ptr<const Over> carried(const uint32_t* sprite, const Redrawn::Place& place, const std::vector<uint32_t>& sheet) {
  constexpr int kWide = Redrawn::kSide * 64;
  if (sheet.size() != (size_t)kWide * kWide) return nullptr;
  // The console redraws its edge, and may keep it a point higher or lower than it is in the place.
  std::vector<int> has, clear;
  for (int i = 0; i < 256; ++i) {
    if (!(sprite[i] >> 24)) continue;
    has.push_back(i);
    if ((sprite[i] & 255) + (sprite[i] >> 8 & 255) + (sprite[i] >> 16 & 255) > 200) clear.push_back(i);
  }
  if (has.size() < 40 || clear.size() < 24) return nullptr;
  constexpr int kOff = 2;
  const int wide = place.w * 16, high = place.h * 16;
  const Redrawn::Look* look = nullptr;
  int left = 0, top = 0;
  float most = .8f;
  for (const auto& l : place.looks) {
    if (l.cells.size() != (size_t)place.w * place.h || l.was.size() != l.cells.size() * 256) continue;
    for (int b = 0; b < (int)l.cells.size(); ++b) {
      if (l.cells[b] == Redrawn::kNowhere) continue;
      for (int n = 0; n < (2 * kOff + 1) * (2 * kOff + 1); ++n) {
        const int x0 = b % place.w * 16 + n % (2 * kOff + 1) - kOff, y0 = b / place.w * 16 + n / (2 * kOff + 1) - kOff;
        if (x0 < 0 || y0 < 0 || x0 + 16 > wide || y0 + 16 > high) continue;
        const int may = (int)(clear.size() * (1 - most));
        int off = 0;
        for (size_t i = 0; i < clear.size() && off <= may; ++i) {  // not in a row: what is near is alike
          const int at = clear[i * 97 % clear.size()];
          const uint32_t c = sprite[at], o = l.was[(size_t)(y0 + (at >> 4)) * wide + x0 + (at & 15)];
          int d = 0;
          for (int k = 0; k < 3; ++k) d += std::abs((int)(c >> 8 * k & 255) - (int)(o >> 8 * k & 255));
          off += d > 14;
        }
        const float same = 1 - (float)off / clear.size();
        if (off > may || same <= most) continue;
        most = same, look = &l, left = x0, top = y0;
      }
    }
  }
  if (!look) return nullptr;
  auto o = std::make_shared<Over>();
  o->w = o->h = 16 + 2 * kCarriedEdge;
  const int n = o->w * 4;
  o->points.assign((size_t)n * n, 0);
  // Its edge, without the steps of the console.
  const auto in = [&](int x, int y) { return x >= 0 && y >= 0 && x < 16 && y < 16 && sprite[y * 16 + x] >> 24 ? 1.f : 0.f; };
  const auto painted = [&](int x, int y) {
    const uint16_t cell = look->cells[(size_t)(y >> 6) * place.w + (x >> 6)];
    return cell == Redrawn::kNowhere ? 0 : sheet[((size_t)(cell >> 5) * 64 + (y & 63)) * kWide + (cell & 31) * 64 + (x & 63)];
  };
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      const float px = (x + .5f) / 4, py = (y + .5f) / 4;
      float sum = 0, all = 0;
      for (int j = (int)py - 2; j <= (int)py + 2; ++j) {
        for (int i = (int)px - 2; i <= (int)px + 2; ++i) {
          const float dx = i + .5f - px, dy = j + .5f - py, w = std::exp(-(dx * dx + dy * dy) / .72f);
          sum += in(i, j) * w, all += w;
        }
      }
      const float a = std::clamp((sum / all - .5f) * 3.2f + .5f, 0.f, 1.f);
      if (a <= 0) continue;
      const uint32_t c = painted(left * 4 + x, top * 4 + y);
      if (!(c >> 24)) continue;
      uint32_t v = (uint32_t)std::lround(a * 255) << 24;
      for (int k = 0; k < 3; ++k) v |= (uint32_t)std::lround((c >> 8 * k & 255) * a) << 8 * k;
      o->points[(size_t)(y + kCarriedEdge * 4) * n + x + kCarriedEdge * 4] = v;
    }
  }
  return o;
}

}  // namespace ark_light
