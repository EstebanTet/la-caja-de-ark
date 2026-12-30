// The same enlargement as light_gl.h, without a GPU: for the pictures of the bottom screen and of the museum.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <thread>
#include <vector>

#include "net.h"

namespace ark_light {

/// How much the best of the near points wins over the rest: with 1, as the network learnt it, the edges come out soft.
/// The same number is in shaders.h.
constexpr float kChoice = 3;

namespace detail {

/// Scale2x, by comparing neighbours.
inline std::vector<uint32_t> twice(const std::vector<uint32_t>& p, int w, int h) {
  std::vector<uint32_t> out((size_t)w * h * 4);
  for (int y = 0; y < h; ++y) {
    const uint32_t *row = &p[(size_t)y * w], *up = y ? row - w : row, *down = y + 1 < h ? row + w : row;
    uint32_t *a = &out[(size_t)y * 4 * w], *b = a + 2 * w;
    for (int x = 0; x < w; ++x) {
      const uint32_t P = row[x], U = up[x], D = down[x], L = row[x ? x - 1 : 0], R = row[x + 1 < w ? x + 1 : x];
      a[2 * x] = L == U && L != D && U != R ? U : P;
      a[2 * x + 1] = U == R && U != L && R != D ? R : P;
      b[2 * x] = D == L && D != R && L != U ? L : P;
      b[2 * x + 1] = R == D && R != U && D != L ? D : P;
    }
  }
  return out;
}

struct Weights {
  std::vector<float> layer[kNetLayers], last;  // for each tap and each one that comes in, the 16 that go out; and at the end what is added
  Weights() {
    const Net net;
    for (int l = 0; l < kNetLayers; ++l) {
      for (int y = 0; y < 3; ++y) for (int x = 0; x < 3; ++x) for (int i = 0; i < Net::in(l); ++i) for (int o = 0; o < kNetWide; ++o) layer[l].push_back(net.weight(l, y, x, i, o));
      for (int o = 0; o < kNetWide; ++o) layer[l].push_back(net.bias(l, o));
    }
    for (int i = 0; i < kNetWide; ++i) for (int o = 0; o < 16 * kNetOut; ++o) last.push_back(net.last(i, o));
    for (int o = 0; o < 16 * kNetOut; ++o) last.push_back(net.lastBias(o));
  }
};

/// A piece of the picture, [x0, x1) x [y0, y1), with what is around it: each layer sees one point further.
inline void piece(const Weights& W, const std::vector<uint32_t>& big, const std::vector<uint8_t>& actor, int w, int h, int x0, int y0, int x1, int y1, std::vector<uint32_t>& out) {
  constexpr int kEdge = kNetLayers;
  const int pw = x1 - x0 + 2 * kEdge, ph = y1 - y0 + 2 * kEdge;
  const auto at = [&](int x, int y) { return big[(size_t)std::clamp(y, 0, h * 4 - 1) * w * 4 + std::clamp(x, 0, w * 4 - 1)]; };
  std::vector<float> a((size_t)pw * ph * 13), b;
  for (int y = 0; y < ph; ++y) {
    for (int x = 0; x < pw; ++x) {
      const int sx = std::clamp(x0 - kEdge + x, 0, w - 1), sy = std::clamp(y0 - kEdge + y, 0, h - 1);
      float* f = &a[((size_t)y * pw + x) * 13];
      const uint32_t c[4] = {at(sx * 4, sy * 4), at(sx * 4 + 3, sy * 4), at(sx * 4, sy * 4 + 3), at(sx * 4 + 3, sy * 4 + 3)};
      for (int k = 0; k < 4; ++k) for (int i = 0; i < 3; ++i) *f++ = (c[k] >> (8 * i) & 255) / 255.f * 2 - .8f;
      *f = actor[(size_t)sy * w + sx] ? 1 : -1;
    }
  }
  for (int l = 0; l < kNetLayers; ++l) {
    const int in = Net::in(l), e = l + 1;
    b.assign((size_t)pw * ph * kNetWide, 0);
    const float *bias = &W.layer[l][9 * in * kNetWide];
    for (int y = e; y < ph - e; ++y) {
      for (int x = e; x < pw - e; ++x) {
        float s[kNetWide];
        for (int o = 0; o < kNetWide; ++o) s[o] = bias[o];
        const float* k = W.layer[l].data();
        for (int t = 0; t < 9; ++t) {
          const float* f = &a[((size_t)(y + t / 3 - 1) * pw + x + t % 3 - 1) * in];
          for (int i = 0; i < in; ++i, k += kNetWide) {
            const float v = f[i];
            if (v != 0) for (int o = 0; o < kNetWide; ++o) s[o] += v * k[o];
          }
        }
        float* to = &b[((size_t)y * pw + x) * kNetWide];
        for (int o = 0; o < kNetWide; ++o) to[o] = s[o] > 0 ? s[o] : 0;
      }
    }
    a.swap(b);
  }
  static const int kNear[9][2] = {{0, 0}, {0, -1}, {0, 1}, {-1, 0}, {1, 0}, {0, -2}, {0, 2}, {-2, 0}, {2, 0}};
  constexpr int kAll = 16 * kNetOut;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      const float* f = &a[((size_t)(y - y0 + kEdge) * pw + x - x0 + kEdge) * kNetWide];
      float s[kAll];
      for (int o = 0; o < kAll; ++o) s[o] = W.last[kNetWide * kAll + o];
      for (int i = 0; i < kNetWide; ++i) if (f[i] != 0) for (int o = 0; o < kAll; ++o) s[o] += f[i] * W.last[i * kAll + o];
      for (int k = 0; k < 16; ++k) {
        float* q = s + k * kNetOut;
        const int bx = x * 4 + k % 4, by = y * 4 + k / 4;
        q[0] += 3;
        const float top = *std::max_element(q, q + kNetNear);
        float sum = 0, c[3] = {};
        for (int n = 0; n < kNetNear; ++n) {
          const float v = std::exp((q[n] - top) * kChoice);
          if (v < 1e-3f) continue;
          const uint32_t p = at(bx + kNear[n][0], by + kNear[n][1]);
          sum += v;
          for (int i = 0; i < 3; ++i) c[i] += v * (p >> (8 * i) & 255);
        }
        uint32_t r = 0xFF000000u;
        for (int i = 0; i < 3; ++i) r |= (uint32_t)std::clamp((int)(c[i] / sum + q[kNetNear + i] * .3f * 255 + .5f), 0, 255) << (8 * i);
        out[(size_t)by * w * 4 + bx] = r;
      }
    }
  }
}

inline std::vector<uint32_t> solid(const std::vector<uint32_t>& p, const std::vector<uint8_t>& actor, int w, int h) {
  static const Weights weights;
  const std::vector<uint32_t> big = twice(twice(p, w, h), w * 2, h * 2);
  std::vector<uint32_t> out((size_t)w * h * 16);
  constexpr int kSide = 48;
  const int across = (w + kSide - 1) / kSide, all = across * ((h + kSide - 1) / kSide);
  std::atomic<int> next{0};
  const auto work = [&] {
    for (int n; (n = next++) < all;) {
      const int x = n % across * kSide, y = n / across * kSide;
      piece(weights, big, actor, w, h, x, y, std::min(x + kSide, w), std::min(y + kSide, h), out);
    }
  };
  std::vector<std::thread> others;
  for (int i = 1; i < std::min(all, 4); ++i) others.emplace_back(work);
  work();
  for (auto& t : others) t.join();
  return out;
}

}  // namespace detail

/// Four times as big. What is seen through stays so: it is drawn on black and on white, and the difference tells how much.
/// [figure]: people and things, with their line thinner.
inline std::vector<uint32_t> enlarge(const std::vector<uint32_t>& rgba, int w, int h, bool figure = false) {
  std::vector<uint8_t> there(rgba.size());
  bool whole = true;
  for (size_t i = 0; i < rgba.size(); ++i) there[i] = rgba[i] >> 24 > 127, whole &= there[i];
  std::vector<uint32_t> dark(rgba.size()), light(rgba.size());
  for (size_t i = 0; i < rgba.size(); ++i) dark[i] = there[i] ? rgba[i] & 0xFFFFFF : 0x000000, light[i] = there[i] ? rgba[i] & 0xFFFFFF : 0xFFFFFF;
  const std::vector<uint8_t> none(rgba.size(), 0);
  const std::vector<uint8_t>& actor = figure ? there : none;
  std::vector<uint32_t> out = detail::solid(dark, actor, w, h);
  if (whole) return out;
  const std::vector<uint32_t> other = detail::solid(light, actor, w, h);
  for (size_t i = 0; i < out.size(); ++i) {
    int seen = 0;
    for (int k = 0; k < 24; k += 8) seen += (int)(other[i] >> k & 255) - (int)(out[i] >> k & 255);
    const float a = std::clamp((1 - seen / 765.f - .06f) / .88f, 0.f, 1.f);
    uint32_t c = 0;
    if (a > 0) for (int k = 0; k < 24; k += 8) c |= (uint32_t)std::min((int)((out[i] >> k & 255) / a + .5f), 255) << k;
    out[i] = c | (uint32_t)(a * 255 + .5f) << 24;
  }
  return out;
}

/// So many times bigger, 2 or 4, with clean edges: over [enlarge], for what is seen very large. Each point is of the colour
/// most of those around it agree on, and not a mix of them: so the outlines go on as curves instead of melting.
inline std::vector<uint32_t> crisp(const std::vector<uint32_t>& p, int w, int h, int times) {
  const int W = w * times, H = h * times;
  std::vector<uint32_t> out((size_t)W * H);
  if (out.empty()) return out;
  std::vector<std::array<float, 4>> much(times);
  std::vector<int> first(times);
  for (int i = 0; i < times; ++i) {
    const float at = (i + .5f) / times - .5f, base = std::floor(at), f = at - base, g = 1 - f;
    first[i] = (int)base - 1;
    much[i] = {g * g * g / 6, (3 * f * f * f - 6 * f * f + 4) / 6, (3 * g * g * g - 6 * g * g + 4) / 6, f * f * f / 6};
  }
  std::atomic<int> next{0};
  const auto work = [&] {
    for (int y; (y = next++) < h;) {
      for (int x = 0; x < w; ++x) {
        // Five by five around: all that its small points look at.
        uint32_t near[25];
        float c[25][4];
        bool same = true;
        for (int n = 0; n < 25; ++n) {
          near[n] = p[(size_t)std::clamp(y + n / 5 - 2, 0, h - 1) * w + std::clamp(x + n % 5 - 2, 0, w - 1)];
          same &= near[n] == near[0];
          const float a = (near[n] >> 24) / 255.f;
          for (int k = 0; k < 3; ++k) c[n][k] = (near[n] >> (8 * k) & 255) * a;
          c[n][3] = a * 255;
        }
        if (same) {
          for (int o = 0; o < times * times; ++o) out[(size_t)(y * times + o / times) * W + x * times + o % times] = near[0];
          continue;
        }
        float like[25][25];
        for (int i = 0; i < 25; ++i) {
          for (int j = i; j < 25; ++j) {
            float d = 0;
            for (int k = 0; k < 4; ++k) d += (c[i][k] - c[j][k]) * (c[i][k] - c[j][k]);
            like[i][j] = like[j][i] = 1 / (1 + d / 900);
          }
        }
        for (int o = 0; o < times * times; ++o) {
          const int oy = o / times, ox = o % times;
          int which[16];
          float w16[16];
          for (int n = 0; n < 16; ++n) {
            which[n] = (first[oy] + n / 4 + 2) * 5 + first[ox] + n % 4 + 2;
            w16[n] = much[oy][n / 4] * much[ox][n % 4];
          }
          float sum = 0, got[4] = {};
          for (int i = 0; i < 16; ++i) {
            float agree = 0;
            for (int j = 0; j < 16; ++j) agree += w16[j] * like[which[i]][which[j]];
            agree *= agree;
            agree *= agree;
            const float v = w16[i] * agree * agree;
            sum += v;
            for (int k = 0; k < 4; ++k) got[k] += v * c[which[i]][k];
          }
          uint32_t r = (uint32_t)std::clamp((int)(got[3] / sum + .5f), 0, 255) << 24;
          if (got[3] > 0) for (int k = 0; k < 3; ++k) r |= (uint32_t)std::clamp((int)(got[k] / got[3] * 255 + .5f), 0, 255) << (8 * k);
          out[(size_t)(y * times + oy) * W + x * times + ox] = r;
        }
      }
    }
  };
  std::vector<std::thread> others;
  for (int i = 1; i < std::min(h, 4); ++i) others.emplace_back(work);
  work();
  for (auto& t : others) t.join();
  return out;
}

/// Half of that, by the mean of each four.
inline std::vector<uint32_t> halve(const std::vector<uint32_t>& p, int w, int h) {
  std::vector<uint32_t> out((size_t)(w / 2) * (h / 2));
  for (int y = 0; y < h / 2; ++y) {
    for (int x = 0; x < w / 2; ++x) {
      const uint32_t q[4] = {p[(size_t)y * 2 * w + x * 2], p[(size_t)y * 2 * w + x * 2 + 1], p[(size_t)(y * 2 + 1) * w + x * 2], p[(size_t)(y * 2 + 1) * w + x * 2 + 1]};
      uint32_t a = 0, c[3] = {};
      for (uint32_t v : q) {
        a += v >> 24;
        for (int i = 0; i < 3; ++i) c[i] += (v >> (8 * i) & 255) * (v >> 24);
      }
      uint32_t r = (a / 4) << 24;
      if (a) for (int i = 0; i < 3; ++i) r |= c[i] / a << (8 * i);
      out[(size_t)y * (w / 2) + x] = r;
    }
  }
  return out;
}

}  // namespace ark_light
