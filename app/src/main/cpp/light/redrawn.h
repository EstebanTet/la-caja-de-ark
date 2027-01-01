// The ground of the game painted again by hand, over the one the console draws.
//
// Somebody painted it over sheets of the game, four points for each one, and the workshop (tools/taller) made with that
// every block of 16x16 points that the game has in any place. Of the game the app keeps only a number for each block, to
// know it again wherever it appears. At each picture the place, as the cartridge has it, is compared with what is seen:
// only what is the same is changed. What moves, opens or says something is left as the console drew it, and what the
// console adds (rays of light, the night, a fade) is added too. No GL nor Android here.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <unordered_map>
#include <vector>

#include "../ark_rom.h"
#include "moment.h"

namespace ark_light {

class Redrawn {
 public:
  static constexpr int kSide = 32, kFile = 16, kNowhere = 0xFFFF;  // blocks to a side of what is ready for a place, and of each file
  using Keys = std::vector<uint32_t>;

  /// A place, as it is in the cartridge: with both of its layers, or only the first one.
  struct Look {
    std::vector<uint32_t> was;    // points
    std::vector<uint16_t> cells;  // row << 5 | column of each block among those of the place
    std::vector<uint8_t> colors;  // the number of the colour of each point, once it is known that some turn (living.h)
  };
  enum Turns : uint8_t { kStill, kTurns, kRuns };  // a colour: always the same, changing, or one of those of the water
  /// How a block was until a moment ago: the game changes it in its memory before the picture shows it.
  struct Before {
    int look = 0, block = 0, left = 0;  // for how many pictures more
    uint16_t cell = kNowhere;
    std::array<uint32_t, 256> was{};
  };

  struct Place {
    int map = -1, w = 0, h = 0;  // in blocks
    int sheet = 0;                // the number of this set of blocks, never the same for another
    std::vector<uint32_t> blocks; // which ones, of all there are, kSide to a row
    std::unordered_map<uint32_t, uint16_t> where;  // and where each one is
    int can = 3;                  // with which of its looks the game shows it: 1, 2 or both
    Look looks[2];
    ark::Rom::Loaded from;  // what it is made of
    Turns turns[128] = {};
    std::vector<Before> before;
    float ran = 0;          // how far the water has gone, in points
    bool bare = false;      // nothing shines over it: what is different is not added
    bool any() const { return !blocks.empty(); }
    uint16_t cell(uint32_t key) const {
      const auto f = key ? where.find(key) : where.end();
      return f == where.end() ? (uint16_t)kNowhere : f->second;
    }
  };

  /// The number of each block of a picture; 0 for one of a single colour, and for the black and white squares that fill what is never seen.
  static Keys keys(const std::vector<uint32_t>& p, int w, int h) {
    Keys out((size_t)w * h);
    for (int by = 0; by < h; ++by) {
      for (int bx = 0; bx < w; ++bx) {
        const uint32_t* at = &p[((size_t)by * 16 * w + bx) * 16];
        uint32_t k = 2166136261u;
        bool flat = true, filler = true;
        for (int i = 0; i < 256; ++i) {
          const uint32_t c = at[(size_t)(i >> 4) * w * 16 + (i & 15)] & 0xFFFFFF;
          flat &= c == (at[0] & 0xFFFFFF);
          filler &= (c == 0 || c == 0xFFFFFF) && c == (at[(size_t)(i >> 4 & 7) * w * 16 + (i & 7)] & 0xFFFFFF);
          k = (k ^ c) * 16777619u;
          k ^= k >> 15;
        }
        out[(size_t)by * w + bx] = flat || filler ? 0 : k ? k : 1;
      }
    }
    return out;
  }

  static ark::Layers layers(const ark::Rom::Loaded& l, bool both, const uint32_t* colors) {
    const bool two = both && l.w[1] && l.words[1].size() >= (size_t)l.w[1] * l.h[1] * 2;
    return {l.vram.data(), {l.blocks[0].data(), l.blocks[1].data()}, {l.words[0].data(), two ? l.words[1].data() : nullptr},
            l.w[0], l.h[0], two ? l.w[1] : 0, two ? l.h[1] : 0, colors, true, l.swapped};
  }

  /// A place as it is in the cartridge; what is behind everything can be seen through.
  static ark::Rom::Loaded load(const ark::Rom& rom, int map, const std::function<bool(int)>& flag = nullptr) {
    auto l = rom.load(map, flag);
    l.swapped = rom.swapped(map);
    l.colors[0] &= 0xFFFFFF;
    return l;
  }

  static bool draw(const ark::Rom::Loaded& l, bool both, Place& to) {
    if (!l.w[0] || !l.h[0] || !l.floor.empty() || l.words[0].size() < (size_t)l.w[0] * l.h[0] * 2) return false;
    const ark::Layers m = layers(l, both, l.colors.data());
    to.w = m.w;
    to.h = m.h;
    to.looks[both].was = ark::drawLayers(m, 0, 0, m.w, m.h).rgba;
    return true;
  }

  /// What the workshop says: how many blocks and how many places there are; the number of each block; and for each place
  /// its number, with which looks it is seen, what each of its 128 colours does (Turns, two bits each), how many more blocks
  /// it needs for what moves, and which ones.
  bool read(const std::vector<uint32_t>& in) {
    if (in.size() < 2 || in.size() < 2 + (size_t)in[0]) return false;
    size_t at = 2;
    for (uint32_t i = 0; i < in[0]; ++i) where_[in[at++]] = i;
    for (uint32_t n = 0; n < in[1] && at + 11 <= in.size(); ++n) {
      Known& k = known_[(int)in[at]];
      k.can = (int)in[at + 1];
      for (int i = 0; i < 128; ++i) k.turns[i] = (Turns)std::min(in[at + 2 + i / 16] >> i % 16 * 2 & 3, 2u);
      const size_t many = std::min<size_t>(in[at + 10], in.size() - at - 11);
      k.more.assign(in.begin() + at + 11, in.begin() + at + 11 + many);
      at += 11 + many;
    }
    return true;
  }
  bool empty() const { return where_.empty(); }

  /// Takes some hundredths of a second.
  std::shared_ptr<const Place> place(const ark::Rom& rom, int map, const std::function<bool(int)>& flag) const {
    auto p = std::make_shared<Place>();
    p->map = map;
    const auto l = load(rom, map, flag);
    const auto known = known_.find(map);
    if (known != known_.end()) p->can = known->second.can, std::copy(known->second.turns, known->second.turns + 128, p->turns);
    const auto take = [&](uint32_t key, uint32_t block) {
      if (p->blocks.size() >= kSide * kSide) return;
      if (p->where.emplace(key, (uint16_t)p->blocks.size()).second) p->blocks.push_back(block);
    };
    for (int both = 1; both >= 0; --both) {
      if (!draw(l, both, *p)) return p;
      const Keys k = keys(p->looks[both].was, p->w, p->h);
      auto& cells = p->looks[both].cells;
      cells.assign(k.size(), kNowhere);
      if (!(p->can >> both & 1)) continue;
      for (size_t i = 0; i < k.size(); ++i) {
        const auto f = k[i] ? where_.find(k[i]) : where_.end();
        if (f == where_.end()) continue;
        take(k[i], f->second);
        cells[i] = p->cell(k[i]);
      }
    }
    if (!p->any()) return p;
    if (known != known_.end()) for (const uint32_t key : known->second.more) if (const auto f = where_.find(key); f != where_.end()) take(key, f->second);
    p->from = l;
    return p;
  }

  static constexpr int kBox = 0x1000;  // instead of the number of a place: the rooms of the box
  /// They are painted whole, and their sheet is the place itself. Behind them there is a dark blue, or nothing at all.
  static std::shared_ptr<Place> box(const ark::Rom& rom) {
    auto p = std::make_shared<Place>();
    const auto all = rom.box();
    if (all.rgba.size() != 512 * 512) return p;
    p->map = kBox, p->w = p->h = kSide, p->bare = true;
    for (int i = 0; i < kSide * kSide; ++i) p->blocks.push_back(i);
    for (int both = 0; both < 2; ++both) {
      auto& l = p->looks[both];
      l.was = all.rgba, l.cells.resize(p->blocks.size());
      for (size_t i = 0; i < l.cells.size(); ++i) l.cells[i] = (uint16_t)i;
      for (uint32_t& c : l.was) if (c |= 0xFF000000u; both && (c == 0xFF181010u || c == 0xFF181018u || c == 0xFF000021u)) c = 0xFF000000u;
    }
    return p;
  }

  using From = std::pair<int, int>;  // left, top

  /// Of what goes up and down in the picture, how much goes the same way in the place, 0-1; -1 if it is too dark to say.
  /// The colours do not count, so that it does for a place that is going dark.
  static float sure(const Place& p, const uint32_t* picture, int w, int h, const std::vector<From>& from) {
    const int wide = p.w * 16, high = p.h * 16;
    const auto bright = [](uint32_t c) { return (int)((c & 255) + (c >> 8 & 255) + (c >> 16 & 255)); };
    float most = -1;
    for (const auto& f : from) {
      for (const auto& look : p.looks) {
        int same = 0, all = 0;
        for (int y = 2; y < h; y += 3) {
          for (int x = 1; x + 1 < w; x += 3) {
            const int px = f.first + x, py = f.second + y;
            if (px < 0 || py < 0 || px + 1 >= wide || py >= high) continue;
            const uint32_t* c = picture + (size_t)y * w + x;
            if (!ground(c[0]) || !ground(c[1])) continue;
            const uint32_t* o = &look.was[(size_t)py * wide + px];
            const int a = bright(c[1]) - bright(c[0]), b = bright(o[1]) - bright(o[0]);
            if (!a) continue;
            ++all, same += a * b > 0;
          }
        }
        if (all > 60) most = std::max(most, (float)same / all);
      }
    }
    return most;
  }

  /// What is to be changed in a picture with its tags, seen from one of [from] of the place on. More than one, since the
  /// picture may be of before or after the camera has been moved: the one that fits is taken. [last] is what came out for the
  /// picture before: what was changed does not go back to how it was for little, or it would flicker.
  static std::shared_ptr<const Dress> dress(const std::shared_ptr<const Place>& place, const uint32_t* picture, int w, int h, const std::vector<From>& from, const Dress* last = nullptr) {
    if (!place || !place->any() || from.empty()) return nullptr;
    const Place& p = *place;
    int left = from[0].first, top = from[0].second;
    if (from.size() > 1) {
      int most = -1;
      for (const auto& f : from) {
        const int n = fits(p, picture, w, h, f.first, f.second);
        if (n > most) most = n, left = f.first, top = f.second;
      }
    }
    const int wide = p.w * 16, high = p.h * 16;
    const auto turns = [&](const Look& l, size_t point) { return l.colors.empty() ? kStill : p.turns[l.colors[point] & 127]; };
    // How bright the game shows the place now, each colour, and with which of its looks: what both have alike does not say.
    float gain[2][3], over[2][3] = {};
    float right[2] = {}, near[2] = {40, 40};
    bool misty[2] = {}, taken[2] = {};
    const auto seen = [](uint32_t o) { return o >> 24 && o & 0xFFFFFF; };
    for (int both = 0; both < 2; ++both) {
      const auto& was = p.looks[both].was;
      std::fill(gain[both], gain[both] + 3, 1.f);
      // In some dark rooms the console takes the same away from every colour: what is left is no darker copy, and some is nothing.
      if (p.can >> both & 1) {
        std::vector<int> off[3];
        double alone = 0, half = 0;  // how far it is with what is taken away, and if it were only darker
        double c1[3] = {1, 1, 1}, o1[3] = {1, 1, 1};
        int all = 0;
        const auto each = [&](const auto& what) {
          for (int y = 2; y < h; y += 3) {
            for (int x = 1; x < w; x += 3) {
              const int px = left + x, py = top + y;
              const uint32_t c = picture[(size_t)y * w + x];
              if (px < 0 || py < 0 || px >= wide || py >= high || !ground(c)) continue;
              const uint32_t o = was[(size_t)py * wide + px];
              if (seen(o) && !turns(p.looks[both], (size_t)py * wide + px)) what(c, o);
            }
          }
        };
        each([&](uint32_t c, uint32_t o) {
          ++all;
          for (int k = 0; k < 3; ++k) {
            const int cv = c >> 8 * k & 255, ov = o >> 8 * k & 255;
            c1[k] += cv, o1[k] += ov;
            if (cv) off[k].push_back(ov - cv);
          }
        });
        float less[3] = {-1, -1, -1}, most = 0;
        for (int k = 0; k < 3; ++k) {
          if ((int)off[k].size() * 50 < all || all < 200) continue;
          std::nth_element(off[k].begin(), off[k].begin() + off[k].size() / 2, off[k].end());
          less[k] = (float)off[k][off[k].size() / 2];
          most = std::max(most, less[k]);
        }
        if (most >= 16) {
          float dark[3], minus[3];
          for (int k = 0; k < 3; ++k) minus[k] = less[k] < 0 ? -most : -less[k], dark[k] = std::min((float)(c1[k] / o1[k]), 1.2f);
          const float one[3] = {1, 1, 1};
          int same = 0;
          each([&](uint32_t c, uint32_t o) {
            const float a = far(c, o, one, minus);
            alone += a, half += far(c, o, dark), same += a < 24;
          });
          if (same * 10 >= all * 8 && alone * 2 < half) {
            std::copy(minus, minus + 3, over[both]);
            taken[both] = true, right[both] = (float)same / all;
            continue;
          }
        }
      }
      // First as if it were only brighter or darker; if it is not so, with something that is always there over it, as sand.
      for (int turn = 0; turn < 5; ++turn) {
        if (turn == 3 && (right[both] >= .6f || !(p.can >> both & 1))) break;
        const bool mixed = turn >= 3;
        if (mixed) near[both] = 95, misty[both] = true;  // what is over it has a drawing too
        double n = 1, c1[3] = {1, 1, 1}, o1[3] = {1, 1, 1}, oo[3] = {}, co[3] = {}, cc[3] = {};
        int all = 0, same = 0;
        for (int y = 2; y < h; y += 3) {
          for (int x = 1; x < w; x += 3) {
            const int px = left + x, py = top + y;
            const uint32_t c = picture[(size_t)y * w + x];
            if (px < 0 || py < 0 || px >= wide || py >= high || !ground(c)) continue;
            const uint32_t o = was[(size_t)py * wide + px];
            if (!seen(o) || turns(p.looks[both], (size_t)py * wide + px)) continue;
            ++all;
            const bool like = far(c, o, gain[both], over[both]) < near[both];
            same += like;
            if (turn && turn != 3 && !like) continue;
            ++n;
            for (int k = 0; k < 3; ++k) {
              const double cv = c >> 8 * k & 255, ov = o >> 8 * k & 255;
              c1[k] += cv, o1[k] += ov, oo[k] += ov * ov, co[k] += cv * ov, cc[k] += cv * cv;
            }
          }
        }
        right[both] = all ? (float)same / all : 0;
        if (turn == 2) continue;
        for (int k = 0; k < 3; ++k) {
          if (!mixed) {
            gain[both][k] = std::min((float)(c1[k] / o1[k]), 1.2f);
            continue;
          }
          // They are the same drawing if they go up and down together.
          const double wide2 = oo[k] - o1[k] * o1[k] / n, high2 = cc[k] - c1[k] * c1[k] / n, both2 = co[k] - c1[k] * o1[k] / n;
          gain[both][k] = wide2 > n ? (float)std::clamp(both2 / wide2, .2, 1.1) : .5f;
          over[both][k] = (float)((c1[k] - gain[both][k] * o1[k]) / n);
          if (!k) right[both] = 0;
          if (wide2 > n && high2 > n) right[both] += (float)(both2 / std::sqrt(wide2 * high2) / 3 * (n - 1) / std::max(all, 1));
        }
      }
    }
    int look = p.can == 1 ? 0 : 1;
    if (p.can == 3 && (misty[0] || misty[1])) {
      look = misty[0] && misty[1] ? right[1] >= right[0] : misty[0];
    } else if (p.can == 3) {
      // What is lighter than the first one, and not as the second, is light that comes over it.
      int mine[2] = {};
      for (int y = 2; y < h; y += 3) {
        for (int x = 1; x < w; x += 3) {
          const int px = left + x, py = top + y;
          const uint32_t c = picture[(size_t)y * w + x];
          if (px < 0 || py < 0 || px >= wide || py >= high || !ground(c)) continue;
          const size_t at = (size_t)py * wide + px;
          const uint32_t a = p.looks[0].was[at], b = p.looks[1].was[at];
          if (a == b) continue;
          bool lighter = true;
          for (int k = 0; k < 3; ++k) lighter &= (int)(c >> 8 * k & 255) + 8 >= (a >> 8 * k & 255) * gain[0][k];
          if (b >> 24 && far(c, b, gain[1], over[1]) < near[1]) ++mine[1];
          else if (a >> 24 ? lighter || far(c, a, gain[0], over[0]) < near[0] : true) ++mine[0];
        }
      }
      if (mine[0] > mine[1]) look = 0;
    }
    if (last && last->place != p.map) last = nullptr;
    const bool still = last && last->look == look;
    if (right[look] < (misty[look] ? still ? .55f : .75f : still ? .45f : .6f)) return nullptr;
    const auto& was = p.looks[look].was;
    const auto& cells = p.looks[look].cells;
    auto d = std::make_shared<Dress>();
    d->place = p.map;
    d->sheet = p.sheet;
    d->ran = p.ran;
    d->look = look, d->misty = misty[look];
    d->blocks.assign((size_t)p.w * p.h, 0);
    if (!still || last->blocks.size() != d->blocks.size()) last = nullptr;
    std::copy(gain[look], gain[look] + 3, d->gain);
    if (taken[look]) for (int k = 0; k < 3; ++k) d->less[k] = -over[look][k];
    d->cells.assign((size_t)w * h, 0);
    d->more.assign((size_t)w * h, 0x808080);
    bool some = false;
    std::unordered_map<int, const Before*> olds;  // the last one of each
    for (const Before& b : p.before) if (b.look == look && b.cell != kNowhere) olds[b.block] = &b;
    const auto down = [](int v) { return v >= 0 ? v / 16 : (v - 15) / 16; };
    for (int by = std::max(0, down(top)); by <= std::min(p.h - 1, down(top + h - 1)); ++by) {
      for (int bx = std::max(0, down(left)); bx <= std::min(p.w - 1, down(left + w - 1)); ++bx) {
        const int block = by * p.w + bx;
        uint16_t cell = cells[block];
        const uint32_t* of = &was[((size_t)by * wide + bx) * 16];
        size_t pitch = wide;
        const Before* old = nullptr;
        if (const auto o = olds.find(block); o != olds.end()) old = o->second;
        if (cell == kNowhere) {
          if (!old) continue;
          cell = old->cell, of = old->was.data(), pitch = 16, old = nullptr;
        }
        const int x0 = std::max(0, bx * 16 - left), x1 = std::min(w, bx * 16 + 16 - left), y0 = std::max(0, by * 16 - top), y1 = std::min(h, by * 16 + 16 - top);
        const bool had = last && last->blocks[(size_t)by * p.w + bx];
        const auto point = [&](int x, int y) { return of[(size_t)(top + y - by * 16) * pitch + (left + x - bx * 16)]; };
        const auto same = [&]() -> int64_t {  // how different it is, or -1 if it is another drawing
          int all = 0, other = 0, sum[3] = {};
          int64_t off = 0;
          for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
              const uint32_t c = picture[(size_t)y * w + x];
              const uint32_t o = point(x, y);
              if (!ground(c) || !(o >> 24)) continue;
              ++all;
              off += (int64_t)far(c, o, d->gain, over[look]);
              if (misty[look]) for (int k = 0; k < 3; ++k) sum[k] += (int)((c >> 8 * k & 255) - (o >> 8 * k & 255) * d->gain[k] - over[look][k]);
              if (turns(p.looks[look], (size_t)(top + y) * wide + left + x)) continue;
              if (far(c, o, d->gain, over[look]) < near[look] * 1.2f) continue;
              bool light = true;  // it is lighter all over: something that shines over it
              for (int k = 0; k < 3; ++k) light &= (int)(c >> 8 * k & 255) + 8 >= (o >> 8 * k & 255) * d->gain[k] + over[look][k];
              other += !light;
            }
          }
          // The drawing of what is over it is as light as dark: together they say whether the block is the same.
          return other * (!had ? 8 : misty[look] ? 4 : 5) <= all && std::abs(sum[0]) + std::abs(sum[1]) + std::abs(sum[2]) <= (had ? 72 : 48) * all ? off : -1;
        };
        const int64_t now = same();
        if (old) {
          cell = old->cell, of = old->was.data(), pitch = 16;
          const int64_t then = same();
          if (then < 0 || (now >= 0 && now <= then)) cell = cells[block], of = &was[((size_t)by * wide + bx) * 16], pitch = wide;
          if (then < 0 && now < 0) continue;
        } else if (now < 0) {
          continue;
        }
        some = true;
        d->blocks[(size_t)by * p.w + bx] = 1;
        int runs = 0;
        if (!p.looks[look].colors.empty()) for (int i = 0; i < 256; ++i) runs += turns(p.looks[look], ((size_t)by * 16 + (i >> 4)) * wide + bx * 16 + (i & 15)) == kRuns;
        const uint32_t water = runs > 64 ? 128u << 24 : 0;
        for (int y = y0; y < y1; ++y) {
          for (int x = x0; x < x1; ++x) {
            const size_t i = (size_t)y * w + x;
            const int ix = (left + x) & 15, iy = (top + y) & 15;
            d->cells[i] = (cell & 31) | (cell >> 5 & 31) << 8 | (uint32_t)(iy << 4 | ix) << 16 | 1u << 24 | water;
            const uint32_t c = picture[i], o = point(x, y);
            if (p.bare || !ground(c) || !(o >> 24) || far(c, o, d->gain, taken[look] ? over[look] : nullptr) < 24 || turns(p.looks[look], (size_t)(top + y) * wide + left + x) == kRuns) continue;
            uint32_t more = 0;
            for (int k = 0; k < 3; ++k) more |= (uint32_t)std::min(std::max((int)std::lround((c >> 8 * k & 255) - std::max((o >> 8 * k & 255) * d->gain[k] - d->less[k], 0.f)) / 2 + 128, 0), 255) << 8 * k;
            d->more[i] = more;
          }
        }
      }
    }
    if (some) soften(*d, picture, w, h);
    return some ? d : nullptr;
  }

 private:
  static bool ground(uint32_t c) { const int t = c >> 24 & 15; return t == 1 || t == 2; }  // 7, nothing at all, has a colour that says nothing

  // What shines over a place, as the light that comes in by a window: the console draws it with steps, and light has none.
  static void soften(Dress& d, const uint32_t* picture, int w, int h) {
    constexpr int kFar = 5;
    float near[kFar + 1];
    for (int i = 0; i <= kFar; ++i) near[i] = std::exp(-i * i / 7.f);
    const size_t all = (size_t)w * h;
    std::vector<float> light(all * 4, 0), across(all * 4, 0);
    bool any = false;
    for (size_t i = 0; i < all; ++i) {
      if (!d.cells[i] || !ground(picture[i])) continue;  // who stands before it does not say
      const uint32_t m = d.more[i];
      light[i * 4 + 3] = 1;
      if ((m & 255) < 126 || (m >> 8 & 255) < 126 || (m >> 16 & 255) < 126 || m == 0x808080) continue;  // a shadow stays as it is
      for (int k = 0; k < 3; ++k) light[i * 4 + k] = (float)((m >> 8 * k & 255) - 128.);
      any = true;
    }
    if (!any) return;
    const auto pass = [&](const std::vector<float>& from, std::vector<float>& to, bool down) {
      for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
          float sum[4] = {};
          const int at = down ? y : x, end = down ? h : w;
          for (int n = std::max(-kFar, -at); n <= std::min(kFar, end - 1 - at); ++n) {
            const float* p = &from[((size_t)(down ? y + n : y) * w + (down ? x : x + n)) * 4];
            for (int k = 0; k < 4; ++k) sum[k] += p[k] * near[n < 0 ? -n : n];
          }
          std::copy(sum, sum + 4, &to[((size_t)y * w + x) * 4]);
        }
      }
    };
    pass(light, across, false);
    pass(across, light, true);
    for (size_t i = 0; i < all; ++i) {
      const uint32_t m = d.more[i];
      const float* p = &light[i * 4];
      if (!d.cells[i] || p[3] < .01f || (m != 0x808080 && ((m & 255) < 126 || (m >> 8 & 255) < 126 || (m >> 16 & 255) < 126))) continue;
      uint32_t more = 0;
      for (int k = 0; k < 3; ++k) more |= (uint32_t)std::clamp((int)std::lround(p[k] / p[3]) + 128, 0, 255) << 8 * k;
      d.more[i] = more;
    }
  }

  // How many neighbours differ in the picture as they do in the place, however bright it is shown.
  static int fits(const Place& p, const uint32_t* picture, int w, int h, int left, int top) {
    const int wide = p.w * 16, high = p.h * 16;
    const auto bright = [](uint32_t c) { return (int)((c & 255) + (c >> 8 & 255) + (c >> 16 & 255)); };
    int most = 0;
    for (const auto& look : p.looks) {
      int n = 0;
      for (int y = 2; y < h; y += 5) {
        for (int x = 1; x + 1 < w; x += 3) {
          const int px = left + x, py = top + y;
          if (px < 0 || py < 0 || px + 1 >= wide || py >= high) continue;
          const uint32_t *c = picture + (size_t)y * w + x, *o = &look.was[(size_t)py * wide + px];
          const int t = c[0] >> 24 & 15, u = c[1] >> 24 & 15;
          if ((t != 1 && t != 2) || (u != 1 && u != 2)) continue;
          const int a = bright(c[1]) - bright(c[0]), b = bright(o[1]) - bright(o[0]);
          n += a * b > 0 || (!a && !b) ? 1 : -1;
        }
      }
      most = std::max(most, n);
    }
    return most;
  }

  static float far(uint32_t c, uint32_t o, const float* gain, const float* over = nullptr) {
    float d = 0;
    for (int k = 0; k < 3; ++k) d += std::fabs((c >> 8 * k & 255) - (over ? std::max((o >> 8 * k & 255) * gain[k] + over[k], 0.f) : (o >> 8 * k & 255) * gain[k]));
    return d;
  }

  struct Known {
    int can = 3;
    Turns turns[128] = {};
    std::vector<uint32_t> more;
  };
  std::unordered_map<uint32_t, uint32_t> where_;  // each block, by its number
  std::unordered_map<int, Known> known_;
};

/// What is to be changed, one picture after another. When one goes to another place the game has it already in its memory,
/// and the picture is still of the one before, going dark: until it has gone, that is the one.
class Follow {
 public:
  using Place = std::shared_ptr<const Redrawn::Place>;
  /// [place]: the one of the game now, or nothing if it is not ready. [from], [last]: as in Redrawn::dress.
  std::shared_ptr<const Dress> dress(const Place& place, const uint32_t* picture, int w, int h, const std::vector<Redrawn::From>& from) {
    if (was_ && (!place || place->map != was_->map)) {
      if (std::none_of(picture, picture + (size_t)w * h, [](uint32_t c) { return c & 0xFFFFFF; })) return was_ = nullptr, last_ = nullptr;
      const float old = Redrawn::sure(*was_, picture, w, h, from_), now = place && place->any() ? Redrawn::sure(*place, picture, w, h, from) : -1;
      if (old < 0 ? now < 0 : old > .75f && old >= now) return last_ = Redrawn::dress(was_, picture, w, h, from_, last_.get());
      was_ = nullptr;
    }
    last_ = Redrawn::dress(place, picture, w, h, from, last_.get());
    if (last_) was_ = place, from_ = from;
    return last_;
  }

 private:
  Place was_;
  std::vector<Redrawn::From> from_;
  std::shared_ptr<const Dress> last_;
};

}  // namespace ark_light
