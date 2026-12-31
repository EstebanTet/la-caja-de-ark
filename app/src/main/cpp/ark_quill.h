// The feather that chooses in the screen of what is saved, drawn here: the console's is 16 points wide.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ark {

/// Takes several frames: see [quill].
inline std::vector<uint32_t> drawQuill() {
  constexpr int kSide = 64, kFine = 4;
  struct C { float r, g, b; };
  const auto mix = [](C a, C b, float t) { t = std::clamp(t, 0.f, 1.f); return C{a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; };
  const auto smooth = [](float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); };
  // [t]: along it, from the nib to the end; [s]: how far to a side, above first.
  const auto middle = [](float t, float& x, float& y) { x = 5 + 54 * t + 5 * std::sin(t * 3.1f) * (1 - t) - 3, y = 61 - 56 * t - 5 * std::sin(t * 3.1f); };
  std::vector<float> all((size_t)kSide * kSide * 4, 0);
  for (int py = 0; py < kSide * kFine; ++py) {
    for (int px = 0; px < kSide * kFine; ++px) {
      const float x = (px + .5f) / kFine, y = (py + .5f) / kFine;
      float t = 0, near = 1e9f, side = 0;
      for (int i = 0; i <= 64; ++i) {
        float mx, my, nx, ny;
        middle(i / 64.f, mx, my);
        const float d = std::hypot(x - mx, y - my);
        if (d >= near) continue;
        middle(i / 64.f + .01f, nx, ny);
        near = d, t = i / 64.f, side = (nx - mx) * (y - my) - (ny - my) * (x - mx);
      }
      const bool above = side < 0;
      // The vane: narrow by the nib, wide past the middle, round at the end; with three cuts, as in one that has been used.
      const float lean = t - near * .012f;  // the barbs point to the end
      float wide = (above ? 9.5f : 12.5f) * smooth(.20f, .52f, t) * std::sqrt(std::max(0.f, 1 - std::pow(std::max(0.f, (t - .55f) / .49f), 2.6f)));
      for (const float cut : {above ? .47f : .40f, above ? .70f : .60f, above ? 2.f : .80f}) wide *= 1 - .45f * std::exp(-std::pow((lean - cut) / .014f, 2.f)) * smooth(.3f, 1, near / std::max(wide, .1f));
      const float shaft = 1.7f - 1.0f * t;
      C c;
      if (near <= shaft) {
        c = mix({150, 62, 22}, {255, 240, 190}, t * 1.1f + (above ? .25f : -.05f));
      } else if (near <= wide) {
        c = mix({190, 44, 20}, {248, 136, 44}, (t - .22f) * 2.2f);
        c = mix(c, {255, 226, 140}, smooth(.62f, 1, t) * .9f);
        if (above) c = mix(c, {255, 236, 180}, .30f);
        const float barb = .5f + .5f * std::sin((t * 62 - near * .95f) * 3.1f);
        c = mix(c, {120, 24, 16}, .24f * barb + .30f * smooth(.6f, 1, near / wide) * (above ? .3f : 1));
      } else if (near <= std::max(wide, shaft) + 1.3f && t > .01f) {
        c = {62, 20, 14};
      } else {
        continue;
      }
      float* to = &all[((size_t)(py / kFine) * kSide + px / kFine) * 4];
      to[0] += c.r, to[1] += c.g, to[2] += c.b, to[3] += 255;
    }
  }
  std::vector<uint32_t> out((size_t)kSide * kSide);
  for (size_t i = 0; i < out.size(); ++i) {
    for (int k = 0; k < 4; ++k) out[i] |= (uint32_t)std::lround(all[i * 4 + k] / (kFine * kFine)) << 8 * k;
  }
  return out;
}

/// 64 x 64, from below at the left to above at the right; 0xAABBGGRR, the colour already as much as its alpha, and [much]
/// of it, 0-1, as bright as the picture is. It is drawn the first time only: before the game, so that its music does not stop.
inline std::vector<uint32_t> quill(float much = 1) {
  static const std::vector<uint32_t> all = drawQuill();
  std::vector<uint32_t> out = all;
  const uint32_t part = (uint32_t)std::lround(std::clamp(much, 0.f, 1.f) * 256);
  if (part < 256) for (uint32_t& c : out) c = (c & 0xFF000000) | ((c & 0xFF00FF) * part >> 8 & 0xFF00FF) | ((c & 0xFF00) * part >> 8 & 0xFF00);
  return out;
}

}  // namespace ark
