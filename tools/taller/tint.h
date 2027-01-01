// The colours of a painted tile turned into others that the game gives it in another place. What is known of it is what
// was painted over each colour of the game: a soft change is fitted to that, the same for all that was painted together
// and a little of its own for each tile. Point by point it would bring the dots of the game back.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ark_light {

struct Tint {
  double m[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};  // red, green, blue and one: 0 to 1

  uint32_t of(uint32_t c) const {
    const double v[3] = {(c & 255) / 255., (c >> 8 & 255) / 255., (c >> 16 & 255) / 255.};
    uint32_t out = c & 0xFF000000u;
    for (int k = 0; k < 3; ++k) out |= (uint32_t)std::clamp(std::lround((m[k][0] * v[0] + m[k][1] * v[1] + m[k][2] * v[2] + m[k][3]) * 255), 0L, 255L) << 8 * k;
    return out;
  }
};

/// What was painted over each colour, and what it has to be.
class Tinter {
 public:
  void add(const double* painted, const double* is, double many) {
    const double v[4] = {painted[0], painted[1], painted[2], 1};
    for (int i = 0; i < 4; ++i) {
      for (int j = 0; j < 4; ++j) a_[i][j] += many * v[i] * v[j];
      for (int k = 0; k < 3; ++k) b_[k][i] += many * v[i] * is[k];
    }
    all_ += many;
  }

  /// As near to [other] as [hold] says.
  Tint near(const Tint& other, double hold) const {
    Tint t;
    if (all_ <= 0) return other;
    const double turn = hold * all_, shift = turn * .05;
    for (int k = 0; k < 3; ++k) {
      double m[4][5];
      for (int i = 0; i < 4; ++i) {
        const double h = i < 3 ? turn : shift;
        for (int j = 0; j < 4; ++j) m[i][j] = a_[i][j] + (i == j ? h : 0);
        m[i][4] = b_[k][i] + h * other.m[k][i];
      }
      for (int i = 0; i < 4; ++i) {
        for (int r = 0; r < 4; ++r) {
          if (r == i) continue;
          const double f = m[r][i] / m[i][i];
          for (int j = i; j < 5; ++j) m[r][j] -= f * m[i][j];
        }
      }
      for (int i = 0; i < 4; ++i) t.m[k][i] = m[i][4] / m[i][i];
    }
    return t;
  }

 private:
  double a_[4][4] = {}, b_[3][4] = {}, all_ = 0;
};

}  // namespace ark_light
