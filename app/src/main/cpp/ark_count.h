// The numbers and the small words over the scene (life, level, what is at hand), with the letters that have been chosen for
// what is said. The console draws them with tiles of their own: wide/wide.h finds them and leaves them out of the picture.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

#include "ark_bag.h"
#include "ark_type.h"
#include "wide/wide.h"

namespace ark {

class Count {
 public:
  struct Seen {
    int x = 0, y = 0, w = 0, h = 0;  // in points of the console, from the first of its 256 columns
    std::vector<uint32_t> points;    // four for each one, 0xAABBGGRR with the colour already as much as its alpha
  };

  /// [paper]: they are written on parchment, with ink, so bright; 0, over the scene.
  std::shared_ptr<const Seen> draw(const ark_wide::Marks& m, const std::shared_ptr<const Face>& face, bool spanish, float paper = 0) {
    if (!m.on || !m.count || !face) return nullptr;
    if (drawn_ && face == face_ && m.count == count_ && spanish == spanish_ && paper == paper_ && !std::memcmp(m.all, last_, sizeof(m.all[0]) * m.count)) return drawn_;
    face_ = face, count_ = m.count, spanish_ = spanish, paper_ = paper;
    std::memcpy(last_, m.all, sizeof(m.all[0]) * m.count);
    auto s = std::make_shared<Seen>();
    int left = 256, top = 224, right = 0, bottom = 0;
    for (int i = 0; i < m.count; ++i) {
      left = std::min(left, m.all[i].x - 8), top = std::min(top, m.all[i].y - 4);
      right = std::max(right, m.all[i].x + 32), bottom = std::max(bottom, m.all[i].y + 22);
    }
    s->x = left, s->y = top, s->w = right - left, s->h = bottom - top;
    s->points.assign((size_t)s->w * s->h * 16, 0);
    static const char* const kWords[2][ark_wide::Mark::kWords] = {{"LIFE", "LEVEL", "ITEM", "TIME"}, {"VIDA", "NIVEL", "ITEM", "TIEM"}};
    for (int i = 0; i < m.count; ++i) {
      const ark_wide::Mark& a = m.all[i];
      const uint32_t ink = look::mix(0, 0x12243A, paper), red = look::mix(0, 0x1A3A8C, paper), dark[4] = {ink, ink, ink, ink}, title[2] = {red, red};
      const float x = (a.x - left) * 4.f, y = (a.y - top) * 4.f;
      if (a.what == 16) {
        const uint32_t c = a.color[0];  // it goes dark with the scene
        bag::draw(s->points.data(), s->w * 4, s->h * 4, (int)x, (int)y, std::max({c & 255, c >> 8 & 255, c >> 16 & 255}) / 255.f);
      } else if (a.what < 11 || a.what == 15) {
        const char one[2] = {a.what == 15 ? ':' : a.what == 10 ? '/' : (char)('0' + a.what), 0};
        write(*s, one, x, y + 8, 46, 32, paper > 0 ? dark : a.color, 4);
      } else {
        write(*s, kWords[spanish][a.what - 11], x, y + 4, 27, 64, paper > 0 ? title : a.color, 2);
      }
    }
    return drawn_ = s;
  }

  /// Ten numbers of that colour, 16 points each with 4 empty round them: those of the blows.
  std::shared_ptr<const Seen> ten(uint32_t color, const std::shared_ptr<const Face>& face) {
    if (!face) return nullptr;
    if (face != tenFace_) tens_.clear(), tenFace_ = face;
    for (const auto& t : tens_) if (t.first == color) return t.second;
    if (tens_.size() > 15) tens_.erase(tens_.begin());  // a fade has many
    face_ = face;
    drawn_ = nullptr;
    paper_ = 0;
    auto s = std::make_shared<Seen>();
    s->w = 160, s->h = 16;
    s->points.assign((size_t)s->w * s->h * 16, 0);
    const uint32_t bright = look::mix(color, 0xFFFFFF, .45f), all[2] = {bright, color};
    for (int i = 0; i < 10; ++i) {
      const char one[2] = {(char)('0' + i), 0};
      write(*s, one, i * 64 + 16.f, 14, 36, 32, all, 2);
    }
    tens_.push_back({color, s});
    return s;
  }

  /// The letters of those who made it, 16 points each with 4 empty round them, in the order of [kStaff].
  static constexpr const char* kStaff = "0123456789/()ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  static constexpr int kMany = 39;
  std::shared_ptr<const Seen> staff(const uint32_t* color, const std::shared_ptr<const Face>& face) {
    if (!face) return nullptr;
    if (face != staffFace_) staff_.clear(), staffFace_ = face;
    for (const auto& t : staff_) if (t.above == color[0] && t.below == color[1]) return t.seen;
    if (staff_.size() > 7) staff_.erase(staff_.begin());
    face_ = face, drawn_ = nullptr, paper_ = 0;
    auto s = std::make_shared<Seen>();
    s->w = 16 * kMany, s->h = 16;
    s->points.assign((size_t)s->w * s->h * 16, 0);
    const uint32_t all[3] = {color[0], color[1], color[1]};
    for (int i = 0; i < kMany; ++i) {
      const char one[2] = {kStaff[i], 0};
      write(*s, one, i * 64 + 16.f, 16, 32, 30, all, 3);
    }
    staff_.push_back({color[0], color[1], s});
    return s;
  }

 private:
  struct Box { int left = Face::kW, top = Face::kH, right = 0, bottom = 0; };

  /// Of the letters of the game.
  static int code(char c) { return c >= '0' && c <= '9' ? c - '0' + 0x63 : c >= 'A' && c <= 'Z' ? c - 'A' + 0x21 : c == ':' ? 0x6F : c == '(' ? 0x61 : c == ')' ? 0x62 : 0x7D; }

  Box box(int code) const {
    Box b;
    const uint8_t* p = face_->much.data() + (size_t)code * Face::kW * Face::kH;
    for (int y = 0; y < Face::kH; ++y) for (int x = 0; x < Face::kW; ++x) {
      if (p[y * Face::kW + x] > 40) b.left = std::min(b.left, x), b.right = std::max(b.right, x + 1), b.top = std::min(b.top, y), b.bottom = std::max(b.bottom, y + 1);
    }
    return b;
  }

  // [tall]: how much a number, or a capital, is; [across]: where it goes in the middle of.
  void write(Seen& s, const char* text, float x, float y, float tall, float across, const uint32_t* color, int colors) const {
    const Box like = box(code(across > 40 ? 'E' : '0'));
    if (like.bottom <= like.top) return;
    float k = tall / (like.bottom - like.top), wide = 0;
    for (const char* c = text; *c; ++c) wide += face_->wide[code(*c)] / 16.f * k;
    const float most = across + (across > 40 ? 10 : 6);
    const float narrow = wide > most ? most / wide : 1;
    float pen = x + (across - wide * narrow) / 2;
    const int line = s.w * 4, down = s.h * 4;
    const int left = std::max(0, (int)x - 28), top = std::max(0, (int)(y - tall * .4f) - 4), right = std::min(line, (int)(x + across) + 28), bottom = std::min(down, (int)(y + tall * 1.5f) + 4), wideInk = right - left;
    if (wideInk < 1 || bottom <= top) return;
    std::vector<float> ink((size_t)wideInk * (bottom - top), 0);
    for (const char* c = text; *c; ++c) {
      const uint8_t* p = face_->much.data() + (size_t)code(*c) * Face::kW * Face::kH;
      const float kx = k * narrow;
      for (int oy = top; oy < bottom; ++oy) {
        for (int ox = std::max(left, (int)(pen - Face::kLeft * kx)); ox < std::min(right, (int)(pen + (Face::kW - Face::kLeft) * kx)); ++ox) {
          float much = 0;  // nine of its points, since it gets smaller
          for (int i = 0; i < 9; ++i) much += at(p, (ox + (i % 3 + .5f) / 3 - pen) / kx + Face::kLeft, (oy + (i / 3 + .5f) / 3 - y) / k + like.top);
          float& to = ink[(size_t)(oy - top) * wideInk + ox - left];
          to = std::max(to, much / 9);
        }
      }
      pen += face_->wide[code(*c)] / 16.f * kx;
    }
    // Dark round it, so that it is read over anything; and the colours of the console, from above to below.
    const int r = paper_ > 0 ? 0 : across > 40 ? 3 : 4;
    for (int oy = top; oy < bottom; ++oy) {
      for (int ox = left; ox < right; ++ox) {
        float round = ink[(size_t)(oy - top) * wideInk + ox - left];
        for (int dy = -r; dy <= r; ++dy) for (int dx = -r; dx <= r; ++dx) {
          const int nx = ox + dx, ny = oy + dy;
          if (nx < left || ny < top || nx >= right || ny >= bottom) continue;
          const float in = ink[(size_t)(ny - top) * wideInk + nx - left] * std::min(1.f, std::max(0.f, r + .5f - std::sqrt((float)(dx * dx + dy * dy))));
          round = std::max(round, in);
        }
        const float a = ink[(size_t)(oy - top) * wideInk + ox - left];
        if (round <= 0) continue;
        const float v = std::min(std::max((oy - y) / tall, 0.f), 1.f) * (colors - 1);
        const int n = std::min((int)v, colors - 2);
        uint32_t& to = s.points[(size_t)oy * line + ox];
        const float under = 1 - round;
        uint32_t out = 0;
        for (int c = 0; c < 3; ++c) {
          const float is = ((color[n] >> 8 * c & 255) * (1 - (v - n)) + (color[n + 1] >> 8 * c & 255) * (v - n)) * a;
          out |= (uint32_t)std::lround(std::min(255.f, is + (to >> 8 * c & 255) * under)) << 8 * c;
        }
        to = out | (uint32_t)std::lround(std::min(255.f, round * 255 + (to >> 24) * under)) << 24;
      }
    }
  }

  static float at(const uint8_t* p, float x, float y) {
    x -= .5f, y -= .5f;
    const int ix = (int)std::floor(x), iy = (int)std::floor(y);
    if (ix < 0 || iy < 0 || ix + 1 >= Face::kW || iy + 1 >= Face::kH) return 0;
    const float fx = x - ix, fy = y - iy;
    const uint8_t* q = p + iy * Face::kW + ix;
    return ((q[0] * (1 - fx) + q[1] * fx) * (1 - fy) + (q[Face::kW] * (1 - fx) + q[Face::kW + 1] * fx) * fy) / 255;
  }

  std::shared_ptr<const Face> face_;
  std::shared_ptr<const Seen> drawn_;
  ark_wide::Mark last_[ark_wide::Marks::kMost];
  int count_ = 0;
  std::vector<std::pair<uint32_t, std::shared_ptr<const Seen>>> tens_;
  std::shared_ptr<const Face> tenFace_;
  struct Made { uint32_t above, below; std::shared_ptr<const Seen> seen; };
  std::vector<Made> staff_;
  std::shared_ptr<const Face> staffFace_;
  bool spanish_ = false;
  float paper_ = 0;
};

}  // namespace ark
