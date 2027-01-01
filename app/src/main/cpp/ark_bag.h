// The bag of the gems, for the corner where the game counts them: drawn here with its curves, 64 points a side.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ark::bag {

constexpr int kSide = 64;

struct Ink { float r, g, b; };
inline Ink mix(Ink a, Ink b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline float step(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }

/// Half of its width at that height; below 0, it is not there. The mouth, the neck where it is tied, and the belly.
inline float half(float y) {
  static const float k[][2] = {{5, 7}, {7, 12.5}, {10, 13}, {14, 9}, {18, 6.5}, {21, 7}, {25, 13}, {30, 20}, {36, 25}, {43, 27}, {50, 25.5}, {55, 21}, {58.5, 13}, {60, 5}};
  constexpr int n = sizeof k / sizeof k[0];
  if (y < k[0][0] || y > k[n - 1][0]) return -1;
  int i = 0;
  while (i < n - 2 && y > k[i + 1][0]) ++i;
  const float t = (y - k[i][0]) / (k[i + 1][0] - k[i][0]);
  const auto at = [&](int j) { return k[std::clamp(j, 0, n - 1)][1]; };
  const float a = at(i - 1), b = at(i), c = at(i + 1), d = at(i + 2);
  return b + .5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}
/// The mouth is not even: it is cloth gathered.
inline bool inside(float x, float y) {
  const float dx = x - 32, up = y < 14 ? 1.6f * std::sin(dx * .75f) : 0;
  const float h = half(y + up);
  return h > 0 && std::fabs(dx) <= h;
}
inline bool cord(float x, float y) {
  const float dx = x - 32;
  if (std::fabs(dx) < 8.6f && std::fabs(y - 18.5f - dx * dx * .02f) < 2.3f) return true;
  const auto end = [&](float x0, float y0, float x1, float y1) {
    const float ux = x1 - x0, uy = y1 - y0, t = std::clamp(((x - x0) * ux + (y - y0) * uy) / (ux * ux + uy * uy), 0.f, 1.f);
    return std::hypot(x - x0 - ux * t, y - y0 - uy * t) < 1.7f + t;
  };
  return end(38, 20, 47, 25) || end(38, 20, 43, 30);
}
/// [alpha]: 0 to 1.
inline Ink point(float x, float y, float& alpha) {
  constexpr Ink kLine{.13f, .07f, .05f}, kDeep{.50f, .25f, .05f}, kGold{.91f, .62f, .13f}, kPale{1, .87f, .42f}, kWhite{1, .98f, .84f};
  const auto any = [](float a, float b) { return inside(a, b) || cord(a, b); };
  alpha = 1;
  if (!any(x, y)) {
    for (int i = 0; i < 16; ++i) if (any(x + 2.6f * std::cos(i * .3927f), y + 2.6f * std::sin(i * .3927f))) return kLine;
    alpha = 0;
    return kLine;
  }
  if (cord(x, y)) {
    const bool rim = !cord(x + 1.1f, y + 1.1f);
    return rim ? Ink{.42f, .05f, .07f} : cord(x - 1.2f, y - 1.2f) ? Ink{.80f, .13f, .12f} : Ink{1, .47f, .36f};
  }
  const float dx = x - 32, h = std::max(half(y), 1.f), nx = std::clamp(dx / h, -1.f, 1.f), ny = y > 20 ? std::clamp((y - 41) / 19.f, -1.f, 1.f) : (y - 11) / 9.f;
  const float nz = std::sqrt(std::max(0.f, 1 - nx * nx * .85f - ny * ny * .6f));
  float light = .46f * -nx + .5f * -ny + .72f * nz;
  // The folds come out of the neck and go out on the belly.
  const float fold = y > 20 ? 1 - step(23, 38, y) : 1;
  light += fold * .2f * std::sin(nx * 9.5f + .6f);
  Ink c = light < .45f ? mix(kDeep, kGold, step(-.25f, .45f, light)) : mix(kGold, kPale, step(.5f, 1.02f, light));
  c = mix(c, kWhite, .85f * step(1, 0, std::hypot((x - 20) / 4.2f, (y - 36) / 6.5f)));
  c = mix(c, kDeep, .55f * step(22.5f, 20, y) * (y > 18 ? 1 : 0));
  // A gem sewn on it.
  const float gx = std::fabs(x - 35), gy = y - 43.5f, g = gx / 8.5f + std::fabs(gy) / 10.5f;
  if (g < 1.24f) {
    if (g > 1) return mix(c, kLine, .8f);
    const float t = gx / 8.5f + (gy < 0 ? -gy : gy) / 10.5f;
    const Ink deep{.05f, .30f, .52f}, mid{.16f, .62f, .80f}, pale{.72f, .96f, 1};
    return x < 35 ? (gy < 0 ? mix(pale, {1, 1, 1}, t < .45f ? .7f : 0) : mid) : (gy < 0 ? mid : deep);
  }
  return c;
}

/// Writes it with its corner at [x], [y]: R in the low byte, and the colour already as much as its alpha.
inline void draw(uint32_t* to, int w, int h, int x, int y, float bright = 1) {
  static const auto* all = [] {
    auto* p = new uint32_t[kSide * kSide];
    for (int j = 0; j < kSide; ++j) {
      for (int i = 0; i < kSide; ++i) {
        float r = 0, g = 0, b = 0, a = 0;
        for (int k = 0; k < 16; ++k) {
          float one;
          const Ink c = point(i + (k % 4 + .5f) / 4, j + (k / 4 + .5f) / 4, one);
          r += c.r * one, g += c.g * one, b += c.b * one, a += one;
        }
        const auto byte = [](float v) { return (uint32_t)std::lround(std::clamp(v / 16, 0.f, 1.f) * 255); };
        p[j * kSide + i] = byte(a) << 24 | byte(b) << 16 | byte(g) << 8 | byte(r);
      }
    }
    return p;
  }();
  for (int j = 0; j < kSide; ++j) {
    for (int i = 0; i < kSide; ++i) {
      const uint32_t c = all[j * kSide + i];
      if (!(c >> 24) || x + i < 0 || y + j < 0 || x + i >= w || y + j >= h) continue;
      const auto part = [&](int s) { return (uint32_t)((c >> s & 255) * bright) << s; };
      to[(size_t)(y + j) * w + x + i] = (c & 0xff000000u) | part(0) | part(8) | part(16);
    }
  }
}

}  // namespace ark::bag
