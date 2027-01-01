// The bag of the gems, for the corner where the game counts them: drawn here with its curves.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace ark::bag {

constexpr int kSide = 72;    // the 16 points of the console, and one more all round
constexpr int kAround = 4;   // that one, in these

struct Ink { float r, g, b; };
inline Ink mix(Ink a, Ink b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
struct Spot { float x, y; };

/// A curve through some points, of the thickness that goes from [thick] to [thin]; or what it has inside.
struct Line {
  std::vector<Spot> at;
  float thick = 0, thin = 0;

  Line(std::initializer_list<Spot> p, float from = 0, float to = 0) : thick(from), thin(to) {
    const bool round = !from;
    const int n = (int)p.size();
    const auto one = [&](int i) { return p.begin()[round ? (i + n) % n : std::clamp(i, 0, n - 1)]; };
    for (int i = 0; i < (round ? n : n - 1); ++i) {
      const Spot a = one(i - 1), b = one(i), c = one(i + 1), d = one(i + 2);
      for (int k = 0; k < 8; ++k) {
        const float t = k / 8.f;
        const auto go = [&](float a, float b, float c, float d) { return b + .5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a))); };
        at.push_back({go(a.x, b.x, c.x, d.x), go(a.y, b.y, c.y, d.y)});
      }
    }
    at.push_back(one(round ? 0 : n - 1));
  }

  /// How far it is from there; 0 or less, in it.
  float from(float x, float y) const {
    float best = 1e9f;
    bool in = false;
    for (size_t i = 0; i + 1 < at.size(); ++i) {
      const Spot a = at[i], b = at[i + 1];
      const float ux = b.x - a.x, uy = b.y - a.y, d = ux * ux + uy * uy, t = d > 0 ? std::clamp(((x - a.x) * ux + (y - a.y) * uy) / d, 0.f, 1.f) : 0;
      best = std::min(best, std::hypot(x - a.x - ux * t, y - a.y - uy * t) - (thick + (thin - thick) * i / at.size()) / 2);
      if ((a.y > y) != (b.y > y) && x < a.x + (y - a.y) / uy * ux) in = !in;
    }
    return !thick && in ? -best : best;
  }
};

/// As the one of the game, line by line: yellow, with its knot, and the G of the gems on it. In points of the console.
/// [alpha]: 0 to 1.
inline Ink point(float x, float y, float& alpha) {
  static const Line belly({{7.2f, 9}, {9.6f, 8.7f}, {12.1f, 9.1f}, {14.1f, 10.6f}, {15.1f, 12.5f}, {14.4f, 14.3f}, {12.5f, 15.6f}, {9.6f, 16.05f}, {6.7f, 15.6f}, {4.7f, 14.3f}, {4, 12.5f}, {4.9f, 10.6f}});
  static const Line shine({{5.7f, 11.2f}, {6.5f, 10.3f}, {7, 10.35f}, {6.3f, 11.3f}, {5.9f, 12.6f}, {5.4f, 12.9f}, {5.3f, 12.1f}});
  static const Line sign[] = {{{{11.95f, 11.35f}, {11.1f, 10.45f}, {9.5f, 10.15f}, {7.8f, 10.7f}, {7, 12.5f}, {7.8f, 14.3f}, {9.5f, 14.85f}, {11.2f, 14.55f}, {12.05f, 13.7f}}, .95f, .95f},
                              {{{12.05f, 13.9f}, {12.05f, 12.6f}}, .95f, .95f}, {{{12.05f, 12.6f}, {9.9f, 12.6f}}, .95f, .95f},
                              {{{8.5f, 9.4f}, {8.5f, 15.6f}}, .6f, .6f}, {{{10.6f, 9.4f}, {10.6f, 15.6f}}, .6f, .6f}};
  static const Line cloth[] = {{{{8.5f, 8}, {6.4f, 7.5f}, {4.9f, 6.9f}, {3.2f, 6.4f}}, 1.2f, .75f}, {{{8.6f, 7.6f}, {7.6f, 5.8f}, {6.6f, 4.4f}, {5.3f, 3.4f}}, 1.25f, .7f},
                               {{{8.7f, 7.9f}, {8.5f, 5.8f}, {9.1f, 4.1f}, {10.7f, 3.35f}, {12.3f, 4}, {12.5f, 5.5f}, {11.4f, 6.7f}, {9.1f, 7.8f}}, 1.15f, 1.15f},
                               {{{7.5f, 8.15f}, {8.7f, 8.35f}, {10.1f, 8.15f}}, 1.15f, 1.15f}};
  constexpr Ink kLine{.10f, .06f, .10f}, kYellow{1, 1, .10f}, kWhite{1, 1, 1};
  const auto much = [](float d) { return std::clamp(.5f - d * 4, 0.f, 1.f); };  // of a point of ours, so that no edge has steps
  constexpr float kEdge = .85f;
  float d = belly.from(x, y);
  alpha = much(d - kEdge);
  Ink c = kLine;
  if (d < .5f) {
    Ink in = mix(kYellow, kWhite, much(shine.from(x, y)));
    for (const Line& l : sign) in = mix(in, kLine, much(l.from(x, y)));
    c = mix(c, in, much(d));
  }
  for (const Line& l : cloth) {
    d = l.from(x, y);
    const float edge = much(d - kEdge);
    alpha = std::max(alpha, edge);
    c = mix(mix(c, kLine, edge), kYellow, much(d));
  }
  return c;
}

/// Writes it with the corner of the 16 points of the console at [x], [y]: R in the low byte, and the colour already as much as its alpha.
inline void draw(uint32_t* to, int w, int h, int x, int y, float bright = 1) {
  static const auto* all = [] {
    auto* p = new uint32_t[kSide * kSide];
    for (int j = 0; j < kSide; ++j) {
      for (int i = 0; i < kSide; ++i) {
        float a;
        const Ink c = point((i + .5f) / 4, (j + .5f) / 4, a);
        const auto byte = [&](float v) { return (uint32_t)std::lround(std::clamp(v * a, 0.f, 1.f) * 255); };
        p[j * kSide + i] = byte(1) << 24 | byte(c.b) << 16 | byte(c.g) << 8 | byte(c.r);
      }
    }
    return p;
  }();
  x -= kAround, y -= kAround;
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
