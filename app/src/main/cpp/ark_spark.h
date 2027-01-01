// The light that comes down the tower before the game begins. The console shows a point, a ball and a glimmer by turns, one
// each picture: on a tube they were one light, and on the screens of today they blink. Here they are one. No Android here.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>

#include "light/moment.h"

namespace ark {

constexpr int kSparkHalf = 14;  // points of the console from its middle to its edge

/// [bright]: how much of it is seen, 0-1. 0xAABBGGRR, the colour already as much as its alpha.
inline std::shared_ptr<const ark_light::Over> spark(float bright) {
  auto o = std::make_shared<ark_light::Over>();
  o->w = o->h = kSparkHalf * 2;
  const int n = o->w * 4;
  o->points.resize((size_t)n * n);
  const auto go = [](float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); };
  for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
    const float d = std::hypot(x + .5f - n / 2.f, y + .5f - n / 2.f) / 4;
    const float core = 1 - go(2.2f, 4.2f, d), ball = 1 - go(4.4f, 6.6f, d), round = std::pow(1 - go(3, kSparkHalf, d), 2.f) * .55f;
    const float a = std::max(ball, round) * bright;
    const float c[3] = {255, 168 + 30 * ball + 54 * core, 74 + 50 * ball + 110 * core};
    uint32_t v = (uint32_t)std::lround(std::max(ball, round * .5f) * bright * 255) << 24;  // round it, it only adds light
    for (int k = 0; k < 3; ++k) v |= (uint32_t)std::lround(std::min(c[k], 255.f) * a) << 8 * k;
    o->points[(size_t)y * n + x] = v;
  }
  return o;
}

}  // namespace ark
