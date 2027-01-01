// The names of who made the game, before it begins: the console has few points for them,
// so they are made round here from those same points, each time. No Android here.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include "ark_type.h"
#include "light/moment.h"

namespace ark {

class Badge {
 public:
  /// Takes out of [picture], [line] wide, what there is in those columns and rows of the 256 x 224 that begin at [left], and
  /// gives it four times as fine. [soft]: how much its edges are smoothed. Nothing if there is nothing.
  std::shared_ptr<const ark_light::Over> take(uint32_t* picture, int line, int left, int x0, int y0, int x1, int y1, float soft, const Face* face = nullptr) {
    int l = x1, r = x0, t = y1, b = y0;
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) if (light(picture[y * line + left + x]) > 8) l = std::min(l, x), r = std::max(r, x), t = std::min(t, y), b = std::max(b, y);
    if (l > r) return nullptr;
    l = std::max(l - 2, 0), r = std::min(r + 3, 256), t = std::max(t - 2, 0), b = std::min(b + 3, 224);
    const int w = r - l, h = b - t;
    std::vector<uint32_t> now((size_t)w * h);
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
      uint32_t& c = picture[(t + y) * line + left + l + x];
      now[y * w + x] = c & 0xFFFFFF;
      c &= 0xFF000000u;
    }
    if (out_ && now == was_ && out_->x == left + l && out_->y == t) return out_;
    was_ = now;
    auto o = std::make_shared<ark_light::Over>();
    o->x = left + l, o->y = t, o->w = w, o->h = h;
    // The first has a word below it, with such small letters that they can only be written again.
    int from = h - 3, most = 0;
    uint32_t color = 0;
    const auto empty = [&](int y) { for (int x = 0; x < w; ++x) if (light(now[y * w + x]) > 8) return false; return true; };
    while (from > 0 && !empty(from)) --from;
    const bool word = face && h < 46 && w > 84 && from > h / 2;
    if (word) for (int i = from * w; i < w * h; ++i) {
      if (light(now[i]) > most) most = light(now[i]), color = now[i];
      now[i] = 0;
    }
    o->points = fine(now, w, h, soft);
    if (word) {
      const auto more = Type::small({{Type::spell("PRESENTS"), w / 2.f, (from + h - 2) / 2, (color & 255) << 16 | (color & 0xFF00) | (color >> 16 & 255)}}, *face, w, h);
      for (size_t i = 0; i < more.size(); ++i) if (more[i]) o->points[i] = more[i];
    }
    return out_ = o;
  }

  static std::vector<uint32_t> fine(const std::vector<uint32_t>& now, int w, int h, float soft) {
    const auto at = [&](int x, int y) { return now[(size_t)std::clamp(y, 0, h - 1) * w + std::clamp(x, 0, w - 1)]; };
    std::vector<float> much((size_t)w * h);  // next to the brightest round it: the edges of the console are darker
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
      int most = 0;
      for (int k = 0; k < 25; ++k) most = std::max(most, light(at(x + k % 5 - 2, y + k / 5 - 2)));
      much[y * w + x] = most > 12 ? (float)light(at(x, y)) / most : 0;
    }
    std::vector<uint32_t> out((size_t)w * h * 16);
    // Each point falls in one of 16 places of that of the console: how much those round it weigh is the same all over.
    float near[16][25], wide[16][25];
    for (int i = 0; i < 16; ++i) for (int k = 0; k < 25; ++k) {
      const float x = (i % 4 + .5f) / 4 - .5f, y = (i / 4 + .5f) / 4 - .5f, dx = x - (k % 5 - 2), dy = y - (k / 5 - 2), d = dx * dx + dy * dy;
      near[i][k] = std::exp(-d / (2 * soft * soft)), wide[i][k] = std::exp(-d / 1.28f);
    }
    for (int y = 0; y < h * 4; ++y) for (int x = 0; x < w * 4; ++x) {
      const int cx = x / 4, cy = y / 4, i = y % 4 * 4 + x % 4;
      float ink = 0, all = 0, sum[3] = {}, some = 0;
      for (int k = 0; k < 25; ++k) {
        const int qx = std::clamp(cx + k % 5 - 2, 0, w - 1), qy = std::clamp(cy + k / 5 - 2, 0, h - 1);
        const float is = much[qy * w + qx];
        ink += near[i][k] * is, all += near[i][k];
        if (is <= .5f) continue;
        const float e = wide[i][k];
        for (int c = 0; c < 3; ++c) sum[c] += e * (now[qy * w + qx] >> 8 * c & 255);
        some += e;
      }
      float a = std::clamp((ink / all - .4f) / .2f, 0.f, 1.f);
      a *= a * (3 - 2 * a);
      if (a <= 0 || some < 1e-4f) continue;
      uint32_t& c = out[(size_t)y * w * 4 + x];
      c = (uint32_t)std::lround(a * 255) << 24;
      for (int k = 0; k < 3; ++k) c |= (uint32_t)std::lround(std::min(sum[k] / some, 255.f) * a) << 8 * k;
    }
    return out;
  }

 private:
  static int light(uint32_t c) { return (int)std::max({c & 255, c >> 8 & 255, c >> 16 & 255}); }
  std::vector<uint32_t> was_;
  std::shared_ptr<const ark_light::Over> out_;
};

}  // namespace ark
