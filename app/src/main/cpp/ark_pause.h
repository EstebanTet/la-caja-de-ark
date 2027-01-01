// The sign that says that the game is stopped: it only gets darker by itself, and nobody knows what has happened. No Android here.
#pragma once

#include <algorithm>
#include <cmath>
#include <memory>

#include "ark_type.h"
#include "light/moment.h"

namespace ark {

inline std::shared_ptr<const ark_light::Over> pauseSign(const Face& face, bool spanish) {
  constexpr int kW = 212, kH = 58;
  auto o = std::make_shared<ark_light::Over>();
  o->w = kW, o->h = kH;
  o->points.assign((size_t)kW * kH * 16, 0);
  for (int y = 0; y < kH * 4; ++y) for (int x = 0; x < kW * 4; ++x) {
    const float px = std::abs((x + .5f) / 4 - kW / 2.f) - kW / 2.f + 9, py = std::abs((y + .5f) / 4 - kH / 2.f) - kH / 2.f + 9;
    const float d = std::hypot(std::max(px, 0.f), std::max(py, 0.f)) + std::min(std::max(px, py), 0.f) - 7;  // from its edge, negative inside
    const float in = std::clamp(.5f - d * 4, 0.f, 1.f), edge = std::clamp((1 - std::abs(d + 1.2f)) * 4, 0.f, 1.f), thin = std::clamp((.35f - std::abs(d + 4)) * 4 + .5f, 0.f, 1.f) * .6f;
    const float gold = std::max(edge, thin), a = in * (.86f + .14f * gold), up = 1.15f - .4f * y / (kH * 4);
    const float from[3] = {34, 20, 12}, to[3] = {214 * up, 164 * up, 84 * up};
    uint32_t& c = o->points[(size_t)y * kW * 4 + x];
    c = (uint32_t)std::lround(a * 255) << 24;
    for (int k = 0; k < 3; ++k) c |= (uint32_t)std::lround(std::min(from[k] + (to[k] - from[k]) * gold, 255.f) * a) << 8 * k;
  }
  const auto words = Type::screen({{Type::spell(spanish ? "Pausa" : "Pause"), kW / 2.f, 11, 0xFFE9B8}}, face, kH, kW);
  const auto small = Type::small({{Type::spell(spanish ? "Pulsa de nuevo Start para continuar" : "Press Start again to continue"), kW / 2.f, 40, 0xFFFFFF}}, face, kW, kH, .72f);
  for (size_t i = 0; i < small.size(); ++i) {
    for (const uint32_t v : {(*words)[i], small[i]}) {
      if (!v) continue;
      uint32_t& c = o->points[i], out = 0;
      const float left = 1 - (v >> 24) / 255.f;
      for (int k = 0; k < 32; k += 8) out |= std::min((uint32_t)std::lround((v >> k & 255) + (c >> k & 255) * left), 255u) << k;
      c = out;
    }
  }
  return o;
}

}  // namespace ark
