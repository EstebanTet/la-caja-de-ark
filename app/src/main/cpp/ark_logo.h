// The name of the game drawn again eight times as big: too small and too soft at its edges for the network of light/.
// Every point is so much of two of its four colours: nothing, grey, blue or white. How much of each is what grows, by a
// smooth curve, and then the most wins: so the outlines come out round and clean.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "ark_rom.h"

namespace ark {

inline Picture bigLogo(const Picture& from) {
  constexpr int kTimes = 8, kKinds = 4, kParts = kKinds + 4;  // the last four: grey of the place, and how much there is
  using Point = std::array<float, kParts>;
  static constexpr float kColors[kKinds][3] = {{0, 0, 0}, {160, 164, 165}, {16, 16, 255}, {255, 255, 255}};
  if (from.rgba.empty()) return {};
  const int w = from.w, h = from.h, W = w * kTimes, H = h * kTimes;

  std::vector<Point> parts((size_t)w * h);
  for (size_t n = 0; n < parts.size(); ++n) {
    const uint32_t p = from.rgba[n];
    float c[3];
    for (int k = 0; k < 3; ++k) c[k] = p >> 24 ? p >> (8 * k) & 255 : 0;
    float least = 1e9f, much = 0;
    int one = 0, two = 1;
    for (int i = 0; i < kKinds; ++i) {
      for (int j = i + 1; j < kKinds; ++j) {
        float along = 0, whole = 0, off = 0;
        for (int k = 0; k < 3; ++k) {
          const float d = kColors[j][k] - kColors[i][k];
          along += (c[k] - kColors[i][k]) * d;
          whole += d * d;
        }
        const float t = std::clamp(along / whole, 0.f, 1.f);
        for (int k = 0; k < 3; ++k) {
          const float d = c[k] - kColors[i][k] - t * (kColors[j][k] - kColors[i][k]);
          off += d * d;
        }
        if (off < least - 1) least = off, one = i, two = j, much = t;
      }
    }
    Point& o = parts[n];
    o = {};
    o[one] = 1 - much;
    o[two] = much;
    if (o[1] > .8f) {
      for (int k = 0; k < 3; ++k) o[kKinds + k] = c[k];
      o[kParts - 1] = 1;
    }
  }

  // A cubic B-spline between the points, first along and then down.
  struct Step {
    int from;
    float much[4];
  };
  const auto steps = [](int n) {
    std::vector<Step> s((size_t)n * kTimes);
    for (size_t i = 0; i < s.size(); ++i) {
      const float at = (i + .5f) / kTimes - .5f, base = std::floor(at), f = at - base, g = 1 - f;
      s[i] = {(int)base - 1, {g * g * g / 6, (3 * f * f * f - 6 * f * f + 4) / 6, (3 * g * g * g - 6 * g * g + 4) / 6, f * f * f / 6}};
    }
    return s;
  };
  Point outside{};
  outside[0] = 1;
  const auto across = steps(w), down = steps(h);
  std::vector<Point> wide((size_t)W * h);
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < W; ++x) {
      Point& o = wide[(size_t)y * W + x];
      o = {};
      for (int q = 0; q < 4; ++q) {
        const int at = across[x].from + q;
        const Point& p = at < 0 || at >= w ? outside : parts[(size_t)y * w + at];
        for (int k = 0; k < kParts; ++k) o[k] += across[x].much[q] * p[k];
      }
    }
  }

  Picture out{W, H, std::vector<uint32_t>((size_t)W * H, 0)};
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      Point o{};
      for (int q = 0; q < 4; ++q) {
        const int at = down[y].from + q;
        const Point& p = at < 0 || at >= h ? outside : wide[(size_t)at * W + x];
        for (int k = 0; k < kParts; ++k) o[k] += down[y].much[q] * p[k];
      }
      float all = 0;
      for (int k = 0; k < kKinds; ++k) all += o[k] = std::pow(std::max(o[k], 0.f), 4.5f);
      const float seen = 1 - o[0] / all;
      if (seen < .004f) continue;
      uint32_t c = (uint32_t)(seen * 255 + .5f) << 24;
      for (int k = 0; k < 3; ++k) {
        const float grey = o[kParts - 1] > .02f ? o[kKinds + k] / o[kParts - 1] : kColors[1][k];
        const float v = (o[1] * grey + o[2] * kColors[2][k] + o[3] * kColors[3][k]) / (all - o[0]);
        c |= (uint32_t)std::clamp((int)(v + .5f), 0, 255) << (8 * k);
      }
      out.rgba[(size_t)y * W + x] = c;
    }
  }
  return out;
}

}  // namespace ark
