// The introduction with its pictures painted again: where each one goes and how it is lit, from what the console does at
// each moment (ark_wide::Film). The fades, the clouds and the pace are the game's. No Android nor GL here.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <set>
#include <vector>

#include "ark_type.h"
#include "light/moment.h"
#include "wide/wide.h"

namespace ark {

class Reel {
 public:
  enum Art { kPlanet = 1, kLand, kCave, kShip, kPlane, kFire, kClock, kClock13, kHands, kEarth, kCover, kLogo, kArts };

  /// How bright the first two scenes are in the game, in squares of 8 points: R, G, B of the planet, 48 x 16, and of the land, 32 x 16.
  bool read(const std::vector<uint8_t>& list) {
    if (list.size() != (48 + 32) * 16 * 3) return false;
    was_ = list;
    return true;
  }
  bool ready() const { return !was_.empty(); }

  /// The pictures that go with one of the scenes of the game; the last ones, those of the next.
  static std::set<int> needs(int scene) {
    using F = ark_wide::Film;
    switch (scene) {
      case F::kNone: return {kPlanet};
      case F::kPlanet: return {kPlanet, kLand};
      case F::kLand: return {kLand, kCave, kClock, kHands};
      case F::kCave: return {kCave, kShip, kClock, kHands};
      case F::kShip: return {kShip, kPlane, kClock, kHands};
      case F::kPlane: return {kPlane, kFire, kClock, kHands};
      case F::kFire: return {kFire, kClock, kClock13, kHands, kEarth};
      case F::kEarth: return {kClock13, kEarth, kLogo, kCover};
      case F::kCover: return {kLogo, kCover};
    }
    return {};
  }

  /// [picture], [line] wide, has the 256 columns of the console from [left] on.
  std::shared_ptr<const ark_light::Reel> make(const ark_wide::Film& f, uint32_t* picture, int line, int left) {
    using F = ark_wide::Film;
    if (!ready() || (f.scene == F::kNone && !f.clock)) return scene_ = F::kNone, nullptr;
    const bool cut = f.scene != scene_;
    scene_ = f.scene;
    auto r = std::make_shared<ark_light::Reel>();
    r->left = left;
    const auto lit = [&](const int* now, int red, int green, int blue, float* to) {
      const int full[3] = {red, green, blue};
      for (int k = 0; k < 3; ++k) to[k] = std::min((float)now[k] / full[k], 1.25f) * f.bright;
    };
    const auto plate = [&](int art, float x, float y, float w, float h) -> ark_light::Plate& {
      ark_light::Plate p;
      p.art = art, p.x = x, p.y = y, p.w = w, p.h = h;
      r->plates.push_back(p);
      return r->plates.back();
    };
    switch (f.scene) {
      case F::kPlanet: {
        pan_ = near(pan_, (float)f.pan, .12f, cut);
        auto& p = plate(kPlanet, 0, 48, 256, 128);
        const float from = std::min(std::max(pan_, 0.f), 128.f);
        p.part[0] = from / 384, p.part[2] = 256.f / 384;
        p.grid = true;
        r->grid = grid(picture, line, left, 48, was_.data(), 48, from / 8, f.bright);
        break;
      }
      case F::kLand:
        plate(kLand, 0, 47, 256, 128).grid = true;
        r->grid = grid(picture, line, left, 47, was_.data() + 48 * 16 * 3, 32, 0, f.bright);
        break;
      case F::kCave: lit(f.under, 2444, 1890, 1043, plate(kCave, 0, 39, 256, 128).gain); break;
      case F::kShip: lit(f.under, 3488, 3667, 2956, plate(kShip, 0, 39, 256, 128).gain); break;
      case F::kPlane: lit(f.under, 2595, 2512, 2248, plate(kPlane, 0, 39, 256, 128).gain); break;
      case F::kFire: {
        auto& p = plate(kFire, 0, 31, 256, 126);
        lit(f.under, 4636, 1329, 198, p.gain);
        // The game shakes the light twelve times a second, as an old projector; over a clean picture it only hurts.
        for (int k = 0; k < 3; ++k) less_[k] = cut ? f.less[k] : less_[k] + (f.less[k] - less_[k]) * kCalm, p.less[k] = less_[k] * f.bright;
        calm(picture, line, left, 31, 157, cut);
        p.wave = true;
        for (const int w : f.wave) r->wave.push_back(0xFF000000u | (uint32_t)(128 + w * 15) * 0x10101u);
        break;
      }
      case F::kCover: {
        auto& p = plate(kCover, 0, 15, 256, 167.04f);
        lit(f.under, 3685, 2536, 3053, p.gain);
        for (int k = 0; k < 3; ++k) p.less[k] = f.less[k] * f.bright;
        if (!f.logo) break;
        logoX_ = near(logoX_, (float)f.logoX, .35f, cut), logoY_ = near(logoY_, (float)f.logoY, .35f, cut);
        // In the game it is blue and suddenly it has its white edges. Here it has them from the beginning, and only its light grows.
        const float now = std::min(f.over[2] / 338.f, 1.f);
        logo_ = logoThere_ ? logo_ + (now - logo_) * .05f : 0;
        logoThere_ = true;
        auto& l = plate(kLogo, logoX_ - 132.05f, logoY_ - 9.06f, 172.03f, 71.94f);
        std::fill(l.gain, l.gain + 3, logo_ * f.bright);
        break;
      }
      default: break;
    }
    const float more = 560.f / std::max(f.size, 24), wide = 57.5f * more, earth[3] = {128.5f - wide / 2, 97 + 14 * more - wide / 2, wide};
    if (f.scene == F::kEarth) {  // that of the console is not seen; and the clock is between both
      auto& p = plate(kEarth, earth[0] - 2 * more, earth[1] - 2 * more, earth[2] + 4 * more, earth[2] + 4 * more);
      std::fill(p.gain, p.gain + 3, 0.f);
    }
    if (f.scene != F::kCover || !f.logo) logoThere_ = false;
    if (f.clock) clock(f, *r, cut && !clocked_, lit, plate);
    clocked_ = f.clock;
    if (!f.clock) thirteen_ = 0;
    if (f.scene == F::kEarth) {
      auto& p = plate(kEarth, earth[0], earth[1], earth[2], earth[2]);
      p.round = true, p.about[0] = earth[0] + wide / 2, p.about[1] = earth[1] + wide / 2;
      lit(f.under, 2275, 2596, 2842, p.gain);
      p.adds = 1;
    }
    return r;
  }

  /// What is written, with the letters of [face]; without them, with the points of the game. Nothing if there is nothing.
  std::shared_ptr<const ark_light::Over> words(const ark_wide::Film& f, int left, const Type& type, const std::shared_ptr<const Face>& face) {
    if (f.scene == ark_wide::Film::kCover) return below(f, left, face);
    if (!f.count) return nullptr;
    int top = 224, bottom = 0;
    std::vector<Type::Cell> cells;
    for (int i = 0; i < f.count; ++i) top = std::min(top, f.letters[i].y), bottom = std::max(bottom, f.letters[i].y);
    for (int i = 0; i < f.count; ++i) cells.push_back({type.code(f.letters[i].is), f.letters[i].x, f.letters[i].y - top + kAbove});
    const bool same = said_ && face == face_ && f.color == color_ && said_->x == left && top == top_ && cells.size() == cells_.size() &&
                      std::equal(cells.begin(), cells.end(), cells_.begin(), [](const Type::Cell& a, const Type::Cell& b) { return a.code == b.code && a.x == b.x && a.y == b.y; });
    if (same) return said_;
    auto o = std::make_shared<ark_light::Over>();
    o->x = left, o->y = top - kAbove, o->w = 256, o->h = bottom - top + kAbove + 24;
    const uint32_t c = (f.color & 0xff) << 16 | (f.color & 0xff00) | (f.color >> 16 & 0xff);
    if (face) {
      o->points = *Type::lines(cells, c, *face, o->w, o->h);
    } else {
      o->points.assign((size_t)o->w * o->h * 16, 0);
      for (int dark = 1; dark >= 0; --dark) {
        for (int i = 0; i < f.count; ++i) {
          for (int k = 0; k < 256 * 16; ++k) {
            const int px = k & 63, py = k >> 6, x = (cells[i].x + dark) * 4 + px, y = (cells[i].y + dark) * 4 + py;
            if (f.letters[i].is[py >> 2] >> (px >> 2) & 1 && x >= 0 && x < o->w * 4 && y < o->h * 4) o->points[(size_t)y * o->w * 4 + x] = dark ? 0xFF000000u : 0xFF000000u | f.color;
          }
        }
      }
    }
    face_ = face, color_ = f.color, top_ = top, cells_ = cells;
    return said_ = o;
  }

 private:
  /// What is below the title.
  std::shared_ptr<const ark_light::Over> below(const ark_wide::Film& f, int left, const std::shared_ptr<const Face>& face) {
    if (!f.lines || !face) return nullptr;
    std::string is;
    for (int i = 0; i < f.lines; ++i) is += std::string(f.line[i].is) + '|' + std::to_string(f.line[i].y) + '|';
    is += std::to_string(f.color) + '|' + std::to_string(left);
    for (const auto& b : below_) if (b.out && b.is == is && b.face == face) return b.out;  // one of its lines comes and goes
    constexpr int kTop = 150, kH = 224 - kTop;
    std::vector<Type::Put> all;
    const uint32_t c = (f.color & 0xff) << 16 | (f.color & 0xff00) | (f.color >> 16 & 0xff);
    for (int i = 0; i < f.lines; ++i) all.push_back({Type::spell(f.line[i].is), f.line[i].x, f.line[i].y - kTop + 4, c});
    auto o = std::make_shared<ark_light::Over>();
    o->x = left, o->y = kTop, o->w = 256, o->h = kH;
    o->points = Type::small(all, *face, 256, kH);
    std::swap(below_[0], below_[1]);
    below_[0] = {is, face, o};
    return o;
  }

  struct Below { std::string is; std::shared_ptr<const Face> face; std::shared_ptr<const ark_light::Over> out; } below_[2];
  static constexpr int kAbove = 6;
  static constexpr float kCalm = .05f;

  // The console goes from point to point; here there are more in between. A jump is a jump.
  static float near(float from, float to, float much, bool cut) { return cut || std::abs(to - from) > 8 ? to : from + (to - from) * much; }

  template <class Lit, class Put>
  void clock(const ark_wide::Film& f, ark_light::Reel& r, bool cut, const Lit& lit, const Put& plate) {
    cut |= !clocked_;
    clockX_ = near(clockX_, (float)f.clockX, .25f, cut), clockY_ = near(clockY_, (float)f.clockY, .25f, cut);
    thirteen_ = cut ? f.thirteen : std::min(std::max(thirteen_ + (f.thirteen ? .03f : -.03f), 0.f), 1.f);
    float gain[3];
    lit(f.over, 312, 305, 264, gain);
    const float much = std::min(gain[0] * 1.5f, 1.f);
    for (const int art : {kClock, kClock13}) {
      const float k = art == kClock ? (thirteen_ < 1 ? 1 : 0) : thirteen_;
      if (k <= 0) continue;
      auto& p = plate(art, clockX_ - 31, clockY_ - 9, 86, 86);
      p.round = true, p.about[0] = clockX_ + 12.8f, p.about[1] = clockY_ + 42.3f;
      std::copy(gain, gain + 3, p.gain);
      p.much = k * much;
    }
    for (int i = 0; i < 3; ++i) {
      auto h = f.hands[i];
      // At the sides of the screen the console leaves out its points before those of the clock.
      if (!h.there && turning_[i] && held_[i] && (f.clockX < 8 || f.clockX > 232)) h.there = true, h.x = f.clockX + 12.8f, h.y = f.clockY + 42.3f, h.turn = turn_[i];
      if (!h.there) { turning_[i] = false; continue; }
      float x = h.x, y = h.y;
      const float px = f.clockX + 12.8f, py = f.clockY + 42.3f;
      const bool held = held_[i] = std::abs(x - px) < 3.5f && std::abs(y - py) < 3.5f;
      if (held) x = clockX_ + 12.8f, y = clockY_ + 42.3f;
      if (!turning_[i]) {
        turn_[i] = h.turn, handX_[i] = x, handY_[i] = y;
      } else {
        float more = std::fmod(h.turn - turn_[i], 360.f);
        if (more > 180) more -= 360;
        if (more < -180) more += 360;
        turn_[i] += more * .4f;
        handX_[i] = held ? x : near(handX_[i], x, .6f, false), handY_[i] = held ? y : near(handY_[i], y, .6f, false);
      }
      turning_[i] = true;
      auto& p = plate(kHands, handX_[i] - 5, handY_[i] - 27, 10, 32);
      p.round = true;
      p.part[0] = i / 3.f, p.part[2] = 1 / 3.f;
      p.about[0] = handX_[i], p.about[1] = handY_[i], p.turn = turn_[i] ? turn_[i] : .001f;
      std::copy(gain, gain + 3, p.gain);
      p.much = much;
    }
    (void)r;
  }

  // What is above [top] and below [bottom] is not painted again: it is the mean of the last pictures, so that it does not shake.
  void calm(uint32_t* picture, int line, int left, int top, int bottom, bool cut) {
    if (!picture) return;
    if (still_.empty()) still_.assign(256 * 224 * 3, 0), cut = true;
    for (int y = 0; y < 224; ++y) {
      if (y >= top && y < bottom) continue;
      for (int x = 0; x < 256; ++x) {
        uint32_t& c = picture[(size_t)y * line + left + x];
        float* s = &still_[((size_t)y * 256 + x) * 3];
        uint32_t to = c & 0xFF000000u;
        for (int k = 0; k < 3; ++k) s[k] = cut ? (float)(c >> 8 * k & 255) : s[k] + ((float)(c >> 8 * k & 255) - s[k]) * kCalm, to |= (uint32_t)std::lround(s[k]) << 8 * k;
        c = to;
      }
    }
  }

  // How bright each square is now, next to what it was when it was painted.
  static std::vector<uint32_t> grid(const uint32_t* picture, int line, int left, int top, const uint8_t* was, int across, float from, float bright) {
    constexpr int W = ark_light::Reel::kAcross, H = ark_light::Reel::kDown;
    std::vector<float> is((size_t)W * H * 3);
    for (int y = 0; y < H; ++y) {
      for (int x = 0; x < W; ++x) {
        int sum[3] = {}, many = 0;
        for (int i = 0; i < 64; ++i) {
          const uint32_t c = picture[(size_t)(top + y * 8 + (i >> 3)) * line + left + x * 8 + (i & 7)];
          const int tag = c >> 24 & 15;
          if (tag == 5 || tag == 6 || tag == 8) continue;  // somebody over it
          for (int k = 0; k < 3; ++k) sum[k] += c >> 8 * k & 255;
          ++many;
        }
        const float at = std::min(x + from, across - 1.f);
        const int a = (int)at, b = std::min(a + 1, across - 1);
        for (int k = 0; k < 3; ++k) {
          const float should = was[(y * across + a) * 3 + k] * (1 - at + a) + was[(y * across + b) * 3 + k] * (at - a);
          is[(y * W + x) * 3 + k] = many ? std::min((sum[k] / (float)many + 1.5f * bright * bright) / (should + 1.5f), 1.9f) : 1;
        }
      }
    }
    std::vector<uint32_t> out((size_t)W * H);
    for (int y = 0; y < H; ++y) {
      for (int x = 0; x < W; ++x) {
        uint32_t c = 0xFF000000u;
        for (int k = 0; k < 3; ++k) {
          float sum = 0, all = 0;
          for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
              if (x + dx < 0 || x + dx >= W || y + dy < 0 || y + dy >= H) continue;
              const float m = (dx ? 1 : 2) * (dy ? 1 : 2);
              sum += is[((y + dy) * W + x + dx) * 3 + k] * m, all += m;
            }
          }
          c |= (uint32_t)std::lround(std::min(sum / all * 128, 255.f)) << 8 * k;
        }
        out[(size_t)y * W + x] = c;
      }
    }
    return out;
  }

  std::vector<uint8_t> was_;
  int scene_ = 0;
  bool clocked_ = false, turning_[3] = {}, held_[3] = {}, logoThere_ = false;
  float less_[3] = {}, logo_ = 0;
  std::vector<float> still_;
  float pan_ = 0, clockX_ = 0, clockY_ = 0, logoX_ = 0, logoY_ = 0, thirteen_ = 0, turn_[3] = {}, handX_[3] = {}, handY_[3] = {};
  std::shared_ptr<const ark_light::Over> said_;
  std::vector<Type::Cell> cells_;
  std::shared_ptr<const Face> face_;
  uint32_t color_ = 0;
  int top_ = 0;
};

}  // namespace ark
