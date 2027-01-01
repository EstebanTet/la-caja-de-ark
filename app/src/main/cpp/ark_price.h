// What goes with the numbers of a price, drawn again: the sign of times, that of equals and a gold coin. No Android here.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>

#include "light/moment.h"

namespace ark {

/// The three in a row, 16 points each with 4 empty round them, as in ark_light::Hit.
inline std::shared_ptr<const ark_light::Over> priceSigns(float bright) {
  auto o = std::make_shared<ark_light::Over>();
  o->w = 48, o->h = 16;
  const int line = o->w * 4;
  o->points.assign((size_t)line * o->h * 4, 0);
  const auto in = [](float d) { return std::clamp(.5f - d, 0.f, 1.f); };  // [d]: how far from the edge, in quarters of a point
  const auto bar = [](float x, float y, float ax, float ay, float bx, float by) {
    const float t = std::clamp(((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / ((bx - ax) * (bx - ax) + (by - ay) * (by - ay)), 0.f, 1.f);
    return std::hypot(x - ax - t * (bx - ax), y - ay - t * (by - ay));
  };
  for (int n = 0; n < 3; ++n) {
    for (int y = 0; y < 64; ++y) {
      for (int x = 0; x < 64; ++x) {
        const float px = x + .5f - 32, py = y + .5f - 32;
        float c[3], a, round;
        if (n < 2) {
          const float d = n ? std::min(bar(px, py, -9, -5, 9, -5), bar(px, py, -9, 5, 9, 5)) : std::min(bar(px, py, -8, -8, 8, 8), bar(px, py, -8, 8, 8, -8));
          a = in(d - 2.6f), round = in((d - 6) / 1.5f);
          for (float& k : c) k = 250;
        } else {  // lying, with its edge below
          const auto oval = [&](float cy, float rx, float ry) { return (std::hypot(px / rx, (py - cy) / ry) - 1) * ry; };
          const float top = oval(-2, 14, 9), low = std::min(oval(3, 14, 9), std::max(std::fabs(px) - 14, std::fabs(py - .5f) - 2.5f)), ring = std::fabs(oval(-2, 10, 6));
          a = in(std::min(top, low)), round = in(std::min(top, low) - 3);
          const float face = in(top), lit = std::clamp(.72f - px * .018f - (py + 2) * .03f, .3f, 1.1f) - in(ring - 1) * .28f, edge = .5f + .25f * std::cos(px * .9f);
          const float gold[3] = {255, 205, 70}, deep[3] = {196, 120, 28};
          for (int k = 0; k < 3; ++k) c[k] = std::min(255.f, gold[k] * lit * 1.15f) * face + deep[k] * edge * 1.2f * (1 - face);
        }
        uint32_t v = (uint32_t)std::lround(std::max(a, round) * 255) << 24;
        for (int k = 0; k < 3; ++k) v |= (uint32_t)std::lround(std::clamp(c[k] * a * bright, 0.f, 255.f)) << 8 * k;
        o->points[(size_t)y * line + n * 64 + x] = v;
      }
    }
  }
  return o;
}

}  // namespace ark
