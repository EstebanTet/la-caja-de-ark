// What the light needs to know of a picture, worked out from the picture itself: who stands on it and what shadow
// they cast, what is written over it, and whether it is a bright place out of doors or a dark one. No GL nor Android here.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ark_light {

/// What a point of the picture is; the console's own order plus one (wide/line.cpp).
enum Tag : uint8_t { kNothing, kGround, kGround2, kWritten, kGround4, kActor, kActorClear, kBackdrop, kOver };

class Scene {
 public:
  static constexpr int kMostW = 512, kMostH = 240;

  int width = 0, height = 0;
  /// For each point: actor, shadow, written over the picture, and 255.
  std::vector<uint8_t> mask;
  float day = 0;    // 0: dark place, 1: bright
  float open = 0;   // 0: a room or a cave, 1: grass or snow under the sky

  /// [picture]: R, G, B and the tag. [times]: points of it for each one of the console. [cut]: nothing of before counts.
  void look(const uint32_t* picture, int w, int h, int times, bool cut) {
    width = std::min(w / times, kMostW);
    height = std::min(h / times, kMostH);
    const size_t n = (size_t)width * height;
    mask.assign(n * 4, 0);
    actor_.assign(n, 0);
    long light = 0, seen = 0, green = 0, pale = 0, black = 0;
    for (int y = 0; y < height; ++y) {
      const uint32_t* row = picture + (size_t)y * times * w;
      for (int x = 0; x < width; ++x) {
        const uint32_t p = row[x * times];
        const int r = p & 255, g = p >> 8 & 255, b = p >> 16 & 255, tag = p >> 24 & 15;
        const size_t i = (size_t)y * width + x;
        uint8_t* m = &mask[i * 4];
        m[3] = 255;
        if (tag == kActor || tag == kActorClear) m[0] = 255, actor_[i] = 1;
        if (tag == kWritten || tag == kOver) m[2] = 255;
        if (tag != kGround && tag != kGround2) continue;
        ++seen;
        black += r + g + b < 66;
        light += (r * 77 + g * 150 + b * 29) >> 8;
        green += g > 40 && g * 20 >= r * 19 && g * 5 > b * 6;
        pale += r > 150 && g > 160 && b > 170;
      }
    }
    shadows();
    if (seen * 5 < (long)n) return;  // a text or a black screen says nothing of the place
    const float l = light / (float)seen / 255;
    const float nowDay = smooth(.16f, .40f, l), nowOpen = smooth(.18f, .38f, (green + pale) / (float)seen) * smooth(.12f, .25f, l) * (1 - smooth(.10f, .20f, black / (float)seen));  // round a room all is black
    const float k = cut ? 1 : .03f;
    day += (nowDay - day) * k;
    open += (nowOpen - open) * k;
  }

 private:
  static float smooth(float a, float b, float x) {
    x = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return x * x * (3 - 2 * x);
  }

  // Everyone's shadow goes to the left and towards us, from the feet: the sun of the game comes from behind, at the right.
  void shadows() {
    for (int y0 = 0; y0 < height; ++y0) {
      for (int x0 = 0; x0 < width; ++x0) {
        if (actor_[(size_t)y0 * width + x0] != 1) continue;
        body_.clear();
        body_.push_back({(int16_t)x0, (int16_t)y0});
        actor_[(size_t)y0 * width + x0] = 2;
        int left = x0, right = x0, bottom = y0;
        for (size_t i = 0; i < body_.size(); ++i) {
          const Point p = body_[i];
          left = std::min<int>(left, p.x), right = std::max<int>(right, p.x), bottom = std::max<int>(bottom, p.y);
          for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
              const int x = p.x + dx, y = p.y + dy;
              if (x < 0 || y < 0 || x >= width || y >= height || actor_[(size_t)y * width + x] != 1) continue;
              actor_[(size_t)y * width + x] = 2;
              body_.push_back({(int16_t)x, (int16_t)y});
            }
          }
        }
        if (body_.size() < 70 || right - left > 130) continue;  // sparks and numbers; and what fills the picture
        for (const Point p : body_) {
          const int up = bottom - p.y;
          if (up > 90) continue;
          for (int half = 0; half < 2; ++half) dark(p.x - (up * 3 + half) / 5, bottom - 2 + up * 2 / 5, 200 - up);
        }
        // Where the feet touch.
        const int middle = (left + right) / 2, wide = std::max(5, (right - left) * 2 / 5);
        for (int y = -3; y <= 3; ++y) {
          for (int x = -wide; x <= wide; ++x) {
            const float d = (float)(x * x) / (wide * wide) + y * y / 9.f;
            if (d < 1) dark(middle + x, bottom - 1 + y, (int)(230 * (1 - d * .6f)));
          }
        }
      }
    }
  }

  void dark(int x, int y, int how) {
    if (x < 0 || y < 0 || x >= width || y >= height) return;
    uint8_t& m = mask[((size_t)y * width + x) * 4 + 1];
    m = (uint8_t)std::max<int>(m, how);
  }

  struct Point { int16_t x, y; };
  std::vector<uint8_t> actor_;
  std::vector<Point> body_;
};

}  // namespace ark_light
