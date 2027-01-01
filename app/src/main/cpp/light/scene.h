// What the light needs to know of a picture, worked out from the picture itself: who stands on it and what shadow
// they cast, what is written over it, and whether it is a bright place out of doors or a dark one. No GL nor Android here.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "moment.h"

namespace ark_light {

/// What a point of the picture is; the console's own order plus one (wide/line.cpp).
enum Tag : uint8_t { kNothing, kGround, kGround2, kWritten, kGround4, kActor, kActorClear, kBackdrop, kOver };

class Scene {
 public:
  static constexpr int kMostW = 512, kMostH = 240;

  int width = 0, height = 0;
  /// For each point: actor, shadow, whether it may give light, and where somebody's feet are.
  std::vector<uint8_t> mask;
  float day = 0;    // 0: dark place, 1: bright
  float open = 0;   // 0: a room or a cave, 1: grass or snow under the sky

  /// A light as the picture feels it: from where and how much (0-1), and its colour.
  struct Lamp {
    float x, y, much;
    float r, g, b;
    bool flame;
  };
  std::vector<Lamp> lamps;      // the strongest near the middle, as many as [kLamps]
  /// The day that comes in through a window: from [left] to [right] at the height of its sill.
  struct Window { float left, right, sill, much; };
  std::vector<Window> windows;
  static constexpr size_t kLamps = 10, kWindows = 4;

  struct Box { int left, top, right, bottom; };
  /// [picture]: R, G, B and the tag. [whose], if it is known: for each point, 1 + which of [people] is there, or 0. [times]: points of it for each one of the console. [cut]: nothing of before counts. [bright]: how much of the screen's light there is, 0-1: a place is as bright while it comes out of the dark.
  void look(const uint32_t* picture, int w, int h, int times, bool cut, const std::vector<Glow>& glows = {}, const std::vector<Fall>& falls = {}, const uint8_t* whose = nullptr, const std::vector<Box>& people = {}, float bright = 1) {
    width = std::min(w / times, kMostW);
    height = std::min(h / times, kMostH);
    new_ = new_ || cut;
    if (bright < .99f && bright >= kDim) {
      lifted_.resize((size_t)w * h);
      for (size_t i = 0; i < lifted_.size(); ++i) {
        uint32_t o = picture[i] & 0xFF000000;
        for (int s = 0; s < 24; s += 8) o |= std::min<uint32_t>(255, (uint32_t)((picture[i] >> s & 255) / bright)) << s;
        lifted_[i] = o;
      }
      picture = lifted_.data();
    }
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
        if (tag == kActorClear) m[2] = 255;  // spells and sparks
        if (tag == kActor || tag == kActorClear) m[0] = 255, actor_[i] = 1;
        if (tag != kGround && tag != kGround2) continue;
        ++seen;
        black += r + g + b < 66;
        light += (r * 77 + g * 150 + b * 29) >> 8;
        green += g > 40 && g * 20 >= r * 19 && g * 5 > b * 6;
        pale += r > 150 && g > 160 && b > 170;
      }
    }
    shadows(falls, times == 1 && w == width ? whose : nullptr, people);
    lights(picture, w, times, cut, glows);
    if (bright < kDim) return;       // there is hardly anything to see
    if (seen * 5 < (long)n) return;  // a text or a black screen says nothing of the place
    const float l = light / (float)seen / 255;
    float lit = 0;  // under a roof, with lamps, it is them that light
    for (const Lamp& a : lamps) lit += a.much * (a.flame ? .8f : .5f);
    const float nowOpen = smooth(.18f, .38f, (green + pale) / (float)seen) * smooth(.12f, .25f, l) * (1 - smooth(.10f, .20f, black / (float)seen));  // round a room all is black
    const float nowDay = smooth(.16f, .40f, l) * (1 - .62f * std::min(1.f, lit) * (1 - nowOpen) * (windows.empty() ? 1.f : .5f));
    const float k = new_ ? 1 : .03f;
    new_ = false;
    day += (nowDay - day) * k;
    open += (nowOpen - open) * k;
  }

 private:
  static constexpr float kDim = .3f;
  bool new_ = true;              // of this place nothing is known yet
  std::vector<uint32_t> lifted_;

  /// How much a point of a light shines: its flame, its lampshade, its panes; not the wall round it.
  static float shines(int r, int g, int b, int what) {
    const float top = std::max({r, g, b}) / 255.f, low = std::min({r, g, b}) / 255.f;
    const float white = smooth(.70f, .92f, low);
    if (what == Glow::kWindow) return white;
    const float pure = smooth(.45f, .75f, top - low) * smooth(.5f, .85f, top);
    const float night = smooth(.8f, .95f, b / 255.f) * smooth(.12f, .3f, (b - r) / 255.f) * smooth(.35f, .5f, r / 255.f);  // a window at night
    return what == Glow::kShine ? std::max({pure, white, night * .8f}) : std::max(pure * (r >= b ? 1.f : 0.f), white);
  }

  // The blocks with light that touch are one lamp. What is outside the picture lights too, with the colour last seen.
  void lights(const uint32_t* picture, int w, int times, bool cut, const std::vector<Glow>& glows) {
    lamps.clear();
    windows.clear();
    if (cut) for (Seen& s : seen_) s = Seen();
    std::vector<uint8_t> done(glows.size(), 0);
    std::vector<size_t> group;
    for (size_t first = 0; first < glows.size(); ++first) {
      if (done[first]) continue;
      const int what = glows[first].what;
      group.assign(1, first);
      done[first] = 1;
      float sum = 0, sx = 0, sy = 0, c[3] = {};
      int inside = 0, left = 1 << 20, right = -left, bottom = -left;
      for (size_t i = 0; i < group.size(); ++i) {
        const Glow& a = glows[group[i]];
        for (size_t k = 0; k < glows.size(); ++k) {
          if (what == Glow::kShine) break;  // each by itself: there may be hundreds
          if (done[k] || glows[k].what != what || std::abs(glows[k].x - a.x) > 16 || std::abs(glows[k].y - a.y) > 16) continue;
          done[k] = 1;
          group.push_back(k);
        }
        for (int y = 0; y < 16; ++y) {
          for (int x = 0; x < 16; ++x) {
            const int px = a.x + x, py = a.y + y;
            if (px < 0 || py < 0 || px >= width || py >= height) continue;
            ++inside;
            const uint32_t p = picture[(size_t)py * times * w + px * times];
            const int tag = p >> 24 & 15;
            if (tag != kGround && tag != kGround2 && tag != kGround4 && (tag != kBackdrop || what != Glow::kShine)) continue;  // the windows of a town at night are holes
            const float s = shines(p & 255, p >> 8 & 255, p >> 16 & 255, what);
            if (s < .1f) continue;
            uint8_t& m = mask[((size_t)py * width + px) * 4 + 2];
            m = std::max<uint8_t>(m, (uint8_t)(255 * s));
            sum += s, sx += s * (px + .5f), sy += s * (py + .5f);
            for (int j = 0; j < 3; ++j) c[j] += s * (p >> (8 * j) & 255) / 255;
            if (s > .5f) left = std::min(left, px), right = std::max(right, px + 1), bottom = std::max(bottom, py + 1);
          }
        }
      }
      if (what == Glow::kShine) continue;  // it glows and nothing more
      const bool all = inside == (int)group.size() * 256;
      if (what == Glow::kWindow) {
        if (sum > 60 && right - left > 6) windows.push_back({(float)left, (float)right, (float)bottom, std::min(1.f, sum / 220)});
        continue;
      }
      Seen& known = seen_[what];
      Lamp l{0, 0, 0, 1, .62f, .28f, what == Glow::kFlame};
      if (sum > 5) {
        const float top = std::max({c[0], c[1], c[2], .01f});
        const float now[3] = {c[0] / top, c[1] / top, c[2] / top};
        for (int j = 0; j < 3; ++j) known.c[j] = known.some ? known.c[j] + (now[j] - known.c[j]) * .08f : now[j];
        known.some = true;
      }
      if (all && sum <= 5) continue;  // it is out, or behind somebody
      if (known.some) l.r = l.r * .5f + known.c[0] * .5f, l.g = l.g * .5f + known.c[1] * .5f, l.b = l.b * .5f + known.c[2] * .5f;  // the heart of a flame is white; what it throws is not
      if (all) {
        l.x = sx / sum, l.y = sy / sum;
      } else {
        for (size_t i : group) l.x += glows[i].x + 8.f, l.y += glows[i].y + 8.f;
        l.x /= group.size(), l.y /= group.size();
      }
      l.much = 1;
      lamps.push_back(l);
    }
    const auto far = [&](const Lamp& l) { return std::hypot(l.x - width * .5f, l.y - height * .5f); };
    std::sort(lamps.begin(), lamps.end(), [&](const Lamp& a, const Lamp& b) { return far(a) < far(b); });
    if (lamps.size() > kLamps) {
      // The last ones fade as another comes nearer, so none goes out at once.
      const float edge = far(lamps[kLamps]);
      lamps.resize(kLamps);
      for (Lamp& l : lamps) l.much = smooth(0, 24, edge - far(l));
    }
    if (windows.size() > kWindows) windows.resize(kWindows);
  }

  static float smooth(float a, float b, float x) {
    x = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return x * x * (3 - 2 * x);
  }

  // Everyone's shadow goes to the left and towards us, from the feet: the sun of the game comes from behind, at the right.
  // Two who touch have each their own: what is of nobody, as what is held, goes with the one it is over.
  void shadows(const std::vector<Fall>& falls, const uint8_t* whose, const std::vector<Box>& people) {
    bodies_.clear();
    for (int known = whose ? 1 : 0; known >= 0; --known) for (int y0 = 0; y0 < height; ++y0) {
      for (int x0 = 0; x0 < width; ++x0) {
        if (actor_[(size_t)y0 * width + x0] != 1) continue;
        const int who = whose ? whose[(size_t)y0 * width + x0] : 0;
        if (known && !who) continue;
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
              if (who && !mine(whose[(size_t)y * width + x], who, x, y, people)) continue;
              actor_[(size_t)y * width + x] = 2;
              body_.push_back({(int16_t)x, (int16_t)y});
            }
          }
        }
        if (body_.size() < 70 || right - left > 130) continue;  // sparks and numbers; and what fills the picture
        if (who && who <= (int)people.size()) {  // somebody before him hides his feet
          const Box& b = people[who - 1];
          const int last = std::min(b.bottom, height) - 1;
          if (last > bottom && last - bottom < 16) {
            for (int x = std::max(b.left, 0); x < std::min(b.right, width); ++x) if (const int o = whose[(size_t)last * width + x]; o && o != who) { bottom = last; break; }
          }
        }
        bodies_.push_back({left, right, bottom, body_});
      }
    }
    // In the air: its shadow stays on the ground, further away the higher it is, and the feet touch nothing. Each oval is
    // of one alone, the nearest above it: whoever is further up the picture stands on the ground.
    std::vector<const Fall*> of(bodies_.size(), nullptr);
    for (const Fall& f : falls) {
      int best = -1;
      for (size_t i = 0; i < bodies_.size(); ++i) {
        const Body& b = bodies_[i];
        if (f.x < b.left - 4 || f.x > b.right + 4 || f.y < b.bottom - 8 || f.y > b.bottom + 90) continue;
        if (best < 0 || b.bottom > bodies_[best].bottom) best = (int)i;
      }
      if (best >= 0 && !of[best]) of[best] = &f;
    }
    for (size_t i = 0; i < bodies_.size(); ++i) {
      const Body& b = bodies_[i];
      const int left = b.left, right = b.right;
      const bool flies = of[i];
      const int air = flies ? std::max(0, (int)of[i]->y + 3 - b.bottom) : 0, bottom = b.bottom + air;
      for (const Point p : b.points) {
        const int up = bottom - air - p.y;
        if (up > 90) continue;
        for (int half = 0; half < 2; ++half) dark(p.x - (up * 3 + half) / 5, bottom - 2 + up * 2 / 5, 200 - up);
      }
      // Where the feet touch.
      const int middle = (left + right) / 2, wide = std::max(5, (right - left) * 2 / 5);
      for (int y = -4; y <= 3; ++y) {
        for (int x = -wide; x <= wide; ++x) {
          const int px = middle + x, py = bottom - 1 + y;
          if (x * x * 16 + y * y * wide * wide < wide * wide * 16 && px >= 0 && py >= 0 && px < width && py < height) mask[((size_t)py * width + px) * 4 + 3] = 255;
        }
      }
      for (int y = -3; y <= 3 && !flies; ++y) {
        for (int x = -wide; x <= wide; ++x) {
          const float d = (float)(x * x) / (wide * wide) + y * y / 9.f;
          if (d < 1) dark(middle + x, bottom - 1 + y, (int)(230 * (1 - d * .6f)));
        }
      }
    }
  }

  static bool mine(int other, int who, int x, int y, const std::vector<Box>& people) {
    if (other) return other == who;
    const Box& b = people[who - 1];
    return x >= b.left - 6 && x < b.right + 6 && y >= b.top - 32 && y < b.bottom + 2;
  }

  void dark(int x, int y, int how) {
    if (x < 0 || y < 0 || x >= width || y >= height) return;
    uint8_t& m = mask[((size_t)y * width + x) * 4 + 1];
    m = (uint8_t)std::max<int>(m, how);
  }

  struct Point { int16_t x, y; };
  struct Seen { float c[3] = {}; bool some = false; };
  Seen seen_[5];
  std::vector<uint8_t> actor_;
  std::vector<Point> body_;
  struct Body { int left, right, bottom; std::vector<Point> points; };
  std::vector<Body> bodies_;
};

}  // namespace ark_light
