// The ground of the game painted again by hand, over the one the console draws.
//
// Whoever painted did it over sheets of 32x32 blocks of the game (512 points), four points for each one. Of the game
// the app keeps only a number for each block, to know it again wherever it appears: so one sheet serves in every place
// made with the same blocks. At each picture the place, as the cartridge has it, is compared with what is seen: only
// what is the same is changed. What moves, opens or says something is left as the console drew it, and what the console
// adds (rays of light, the night, a fade) is added too. No GL nor Android here.
#pragma once

#include <algorithm>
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
  static constexpr int kSide = 32, kSheets = 4, kNowhere = 0xFFFF;  // blocks of a sheet; sheets at once
  using Keys = std::vector<uint32_t>;  // kSide x kSide

  /// A place, as it is in the cartridge: with both of its layers, or only the first one.
  struct Look {
    std::vector<uint32_t> was;    // points
    std::vector<uint16_t> cells;  // sheet of [sheets] << 10 | row << 5 | column, for each block
    std::vector<uint8_t> colors;  // the number of the colour of each point, once it is known that some turn (living.h)
  };
  enum Turns : uint8_t { kStill, kTurns, kRuns };  // a colour: always the same, changing, or one of those of the water
  struct Place {
    int map = -1, w = 0, h = 0;  // in blocks
    std::vector<int> sheets;
    Look looks[2];
    ark::Rom::Loaded from;  // what it is made of
    Turns turns[128] = {};
    float ran = 0;          // how far the water has gone, in points
    bool any() const { return !sheets.empty(); }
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
            l.w[0], l.h[0], two ? l.w[1] : 0, two ? l.h[1] : 0, colors, true};
  }

  static bool draw(const ark::Rom::Loaded& l, bool both, Place& to) {
    if (!l.w[0] || !l.h[0] || !l.floor.empty() || l.words[0].size() < (size_t)l.w[0] * l.h[0] * 2) return false;
    const ark::Layers m = layers(l, both, l.colors.data());
    to.w = m.w;
    to.h = m.h;
    to.looks[both].was = ark::drawLayers(m, 0, 0, m.w, m.h).rgba;
    return true;
  }

  /// Another sheet. The numbers of its blocks, row by row.
  void add(Keys k) {
    if (k.size() != kSide * kSide) return;
    const int n = (int)sheets_.size();
    for (int i = 0; i < kSide * kSide; ++i) if (k[i]) where_[k[i]].push_back(n << 10 | i);
    sheets_.push_back(std::move(k));
  }
  bool empty() const { return sheets_.empty(); }

  /// Where a block is painted, among the sheets of a place; kNowhere: it is not.
  uint16_t cell(uint32_t key, const std::vector<int>& sheets) const {
    const auto f = key ? where_.find(key) : where_.end();
    if (f != where_.end()) for (const int at : f->second) for (size_t s = 0; s < sheets.size(); ++s) if (sheets[s] == at >> 10) return (uint16_t)(s << 10 | (at & 1023));
    return kNowhere;
  }

  /// Takes some hundredths of a second.
  std::shared_ptr<const Place> place(const ark::Rom& rom, int map, const std::function<bool(int)>& flag) const {
    auto p = std::make_shared<Place>();
    p->map = map;
    const auto l = rom.load(map, flag);
    std::vector<int> found[2];
    Keys k[2];
    std::vector<int> uses(sheets_.size(), 0);
    for (int both = 0; both < 2; ++both) {
      if (!draw(l, both, *p)) return p;
      k[both] = keys(p->looks[both].was, p->w, p->h);
      found[both] = find(k[both], p->w, p->h);
      for (const int f : found[both]) if (f >= 0) ++uses[f >> 10];
    }
    for (int i = 0; i < kSheets; ++i) {
      const auto most = std::max_element(uses.begin(), uses.end());
      if (most == uses.end() || *most < 8) break;
      p->sheets.push_back((int)(most - uses.begin()));
      *most = 0;
    }
    for (int both = 0; both < 2; ++both) {
      for (int& f : found[both]) if (f >= 0 && std::find(p->sheets.begin(), p->sheets.end(), f >> 10) == p->sheets.end()) f = -1;
      whole(k[both], found[both], p->w, p->h);
      auto& cells = p->looks[both].cells;
      cells.assign(found[both].size(), kNowhere);
      for (size_t i = 0; i < cells.size(); ++i) {
        if (found[both][i] < 0) continue;
        const auto s = std::find(p->sheets.begin(), p->sheets.end(), found[both][i] >> 10);
        if (s != p->sheets.end()) cells[i] = (uint16_t)((s - p->sheets.begin()) << 10 | (found[both][i] & 1023));
      }
    }
    if (p->any()) p->from = l;
    return p;
  }

  using From = std::pair<int, int>;  // left, top

  /// What is to be changed in a picture with its tags, seen from one of [from] of the place on. More than one, since the
  /// picture may be of before or after the camera has been moved: the one that fits is taken.
  static std::shared_ptr<const Dress> dress(const std::shared_ptr<const Place>& place, const uint32_t* picture, int w, int h, const std::vector<From>& from) {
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
    // How bright the game shows the place now, each colour, and with which of its looks.
    float gain[2][3];
    float right[2] = {};
    for (int both = 0; both < 2; ++both) {
      const auto& was = p.looks[both].was;
      std::fill(gain[both], gain[both] + 3, 1.f);
      for (int turn = 0; turn < 3; ++turn) {
        double is[3] = {1, 1, 1}, should[3] = {1, 1, 1};
        int all = 0, same = 0;
        for (int y = 2; y < h; y += 3) {
          for (int x = 1; x < w; x += 3) {
            const int px = left + x, py = top + y;
            const uint32_t c = picture[(size_t)y * w + x];
            if (px < 0 || py < 0 || px >= wide || py >= high || !ground(c)) continue;
            const uint32_t o = was[(size_t)py * wide + px];
            if (!(o & 0xFFFFFF) || turns(p.looks[both], (size_t)py * wide + px)) continue;
            ++all;
            const bool like = far(c, o, gain[both]) < 40;
            same += like;
            if (turn && !like) continue;
            for (int k = 0; k < 3; ++k) is[k] += c >> 8 * k & 255, should[k] += o >> 8 * k & 255;
          }
        }
        right[both] = all ? (float)same / all : 0;
        if (turn < 2) for (int k = 0; k < 3; ++k) gain[both][k] = std::min((float)(is[k] / should[k]), 1.2f);
      }
    }
    // The two are often almost the same, and somebody that hides a few points is not to choose: only when it is clear, the one
    // that is not painted, or not all.
    size_t painted[2];
    for (int both = 0; both < 2; ++both) painted[both] = p.looks[both].cells.size() - std::count(p.looks[both].cells.begin(), p.looks[both].cells.end(), kNowhere);
    const int best = painted[1] > painted[0] ? 1 : 0;
    const int look = right[1 - best] > right[best] + (painted[1 - best] < painted[best] ? .04f : 0) ? 1 - best : best;
    if (right[look] < .6f) return nullptr;
    const auto& was = p.looks[look].was;
    const auto& cells = p.looks[look].cells;
    auto d = std::make_shared<Dress>();
    d->place = p.map;
    d->sheets = p.sheets;
    d->ran = p.ran;
    std::copy(gain[look], gain[look] + 3, d->gain);
    d->cells.assign((size_t)w * h, 0);
    d->more.assign((size_t)w * h, 0x808080);
    bool some = false;
    const auto down = [](int v) { return v >= 0 ? v / 16 : (v - 15) / 16; };
    for (int by = std::max(0, down(top)); by <= std::min(p.h - 1, down(top + h - 1)); ++by) {
      for (int bx = std::max(0, down(left)); bx <= std::min(p.w - 1, down(left + w - 1)); ++bx) {
        const uint16_t cell = cells[(size_t)by * p.w + bx];
        if (cell == kNowhere) continue;
        const int x0 = std::max(0, bx * 16 - left), x1 = std::min(w, bx * 16 + 16 - left), y0 = std::max(0, by * 16 - top), y1 = std::min(h, by * 16 + 16 - top);
        int all = 0, other = 0;
        for (int y = y0; y < y1; ++y) {
          for (int x = x0; x < x1; ++x) {
            const uint32_t c = picture[(size_t)y * w + x];
            if (!ground(c)) continue;
            ++all;
            const uint32_t o = was[(size_t)(top + y) * wide + left + x];
            if (turns(p.looks[look], (size_t)(top + y) * wide + left + x)) continue;
            if (far(c, o, d->gain) < 48) continue;
            bool light = true;  // it is lighter all over: something that shines over it
            for (int k = 0; k < 3; ++k) light &= (int)(c >> 8 * k & 255) + 8 >= (o >> 8 * k & 255) * d->gain[k];
            other += !light;
          }
        }
        if (other * 8 > all) continue;
        some = true;
        int runs = 0;
        if (!p.looks[look].colors.empty()) for (int i = 0; i < 256; ++i) runs += turns(p.looks[look], ((size_t)by * 16 + (i >> 4)) * wide + bx * 16 + (i & 15)) == kRuns;
        const uint32_t water = runs > 64 ? 128u << 24 : 0;
        for (int y = y0; y < y1; ++y) {
          for (int x = x0; x < x1; ++x) {
            const size_t i = (size_t)y * w + x;
            const int ix = (left + x) & 15, iy = (top + y) & 15;
            d->cells[i] = (cell & 31) | (cell >> 5 & 31) << 8 | (uint32_t)(iy << 4 | ix) << 16 | (uint32_t)(1 + (cell >> 10)) << 24 | water;
            const uint32_t c = picture[i], o = was[(size_t)(top + y) * wide + left + x];
            if (!ground(c) || far(c, o, d->gain) < 24 || turns(p.looks[look], (size_t)(top + y) * wide + left + x) == kRuns) continue;
            uint32_t more = 0;
            for (int k = 0; k < 3; ++k) more |= (uint32_t)std::min(std::max((int)std::lround((c >> 8 * k & 255) - (o >> 8 * k & 255) * d->gain[k]) / 2 + 128, 0), 255) << 8 * k;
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

  static float far(uint32_t c, uint32_t o, const float* gain) {
    float d = 0;
    for (int k = 0; k < 3; ++k) d += std::fabs((c >> 8 * k & 255) - (o >> 8 * k & 255) * gain[k]);
    return d;
  }

  // A room is what black surrounds: the blocks of each.
  static std::vector<std::vector<int>> rooms(const Keys& k, int w, int h) {
    std::vector<std::vector<int>> all;
    std::vector<uint8_t> seen(k.size(), 0);
    for (size_t first = 0; first < k.size(); ++first) {
      if (!k[first] || seen[first]) continue;
      std::vector<int> room{(int)first};
      seen[first] = 1;
      for (size_t i = 0; i < room.size(); ++i) {
        const int x = room[i] % w, y = room[i] / w;
        for (int n = 0; n < 9; ++n) {
          const int nx = x + n % 3 - 1, ny = y + n / 3 - 1, at = ny * w + nx;
          if (nx < 0 || ny < 0 || nx >= w || ny >= h || !k[at] || seen[at]) continue;
          seen[at] = 1;
          room.push_back(at);
        }
      }
      all.push_back(std::move(room));
    }
    return all;
  }

  // Where to take each block from. Two sheets are never painted just alike, so each room is covered with pieces as large as
  // can be: the one that covers most, then the one that covers most of what is left, and better of a sheet that is there already.
  std::vector<int> find(const Keys& k, int w, int h) const {
    std::vector<int> out(k.size(), -1);
    const int across = w + kSide, down = h + kSide;
    const auto piece = [&](int cell, int at) {  // a sheet, laid at one place
      return ((at >> 10) * down + cell / w - (at >> 5 & 31) + kSide) * across + cell % w - (at & 31) + kSide;
    };
    for (const auto& room : rooms(k, w, h)) {
      std::unordered_map<int, std::vector<std::pair<int, int>>> pieces;
      for (const int cell : room) {
        const auto f = where_.find(k[cell]);
        if (f != where_.end()) for (const int at : f->second) pieces[piece(cell, at)].push_back({cell, at});
      }
      // By what they cover at most, so that few have to be counted again.
      std::vector<std::pair<size_t, int>> order;
      for (const auto& p : pieces) order.push_back({p.second.size(), p.first});
      std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
      std::vector<uint8_t> used(sheets_.size(), 0);
      for (;;) {
        size_t most = 0;
        int best = 0;
        for (auto& o : order) {
          if (o.first * 4 <= most) break;
          const auto& p = pieces[o.second];
          size_t n = 0;
          for (const auto& c : p) n += out[c.first] < 0;
          if (used[p[0].second >> 10]) n *= 4;
          if (n > most) most = n, best = o.second;
        }
        if (!most) break;
        for (const auto& c : pieces[best]) if (out[c.first] < 0) out[c.first] = c.second, used[c.second >> 10] = 1;
      }
    }
    return out;
  }

  // A room half painted would be a strange mixture: it is taken all of it, or nothing.
  static void whole(const Keys& k, std::vector<int>& found, int w, int h) {
    for (const auto& room : rooms(k, w, h)) {
      if (std::any_of(room.begin(), room.end(), [&](int i) { return found[i] < 0; })) for (const int i : room) found[i] = -1;
    }
  }

  std::vector<Keys> sheets_;
  std::unordered_map<uint32_t, std::vector<int>> where_;
};

}  // namespace ark_light
