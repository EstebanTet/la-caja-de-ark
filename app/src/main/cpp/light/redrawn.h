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
  };
  struct Place {
    int map = -1, w = 0, h = 0;  // in blocks
    std::vector<int> sheets;
    Look looks[2];
    bool any() const { return !sheets.empty(); }
  };

  /// The number of each block of a picture; 0 for one of a single colour.
  static Keys keys(const std::vector<uint32_t>& p, int w, int h) {
    Keys out((size_t)w * h);
    for (int by = 0; by < h; ++by) {
      for (int bx = 0; bx < w; ++bx) {
        const uint32_t* at = &p[((size_t)by * 16 * w + bx) * 16];
        uint32_t k = 2166136261u;
        bool flat = true;
        for (int i = 0; i < 256; ++i) {
          const uint32_t c = at[(size_t)(i >> 4) * w * 16 + (i & 15)] & 0xFFFFFF;
          flat &= c == (at[0] & 0xFFFFFF);
          k = (k ^ c) * 16777619u;
          k ^= k >> 15;
        }
        out[(size_t)by * w + bx] = flat ? 0 : k ? k : 1;
      }
    }
    return out;
  }

  static bool draw(const ark::Rom::Loaded& l, bool both, Place& to) {
    if (!l.w[0] || !l.h[0] || !l.floor.empty() || l.words[0].size() < (size_t)l.w[0] * l.h[0] * 2) return false;
    const bool two = both && l.w[1] && l.words[1].size() >= (size_t)l.w[1] * l.h[1] * 2;
    const ark::Layers m{l.vram.data(), {l.blocks[0].data(), l.blocks[1].data()}, {l.words[0].data(), two ? l.words[1].data() : nullptr},
                        l.w[0], l.h[0], two ? l.w[1] : 0, two ? l.h[1] : 0, l.colors.data(), true};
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

  /// Takes some hundredths of a second.
  std::shared_ptr<const Place> place(const ark::Rom& rom, int map, const std::function<bool(int)>& flag) const {
    auto p = std::make_shared<Place>();
    p->map = map;
    const auto l = rom.load(map, flag);
    std::vector<int> found[2];
    std::vector<int> uses(sheets_.size(), 0);
    for (int both = 0; both < 2; ++both) {
      if (!draw(l, both, *p)) return p;
      const Keys k = keys(p->looks[both].was, p->w, p->h);
      found[both] = find(k, p->w, p->h);
      whole(k, found[both], p->w, p->h);
      for (const int f : found[both]) if (f >= 0) ++uses[f >> 10];
    }
    for (int i = 0; i < kSheets; ++i) {
      const auto most = std::max_element(uses.begin(), uses.end());
      if (most == uses.end() || *most < 8) break;
      p->sheets.push_back((int)(most - uses.begin()));
      *most = 0;
    }
    for (int both = 0; both < 2; ++both) {
      auto& cells = p->looks[both].cells;
      cells.assign(found[both].size(), kNowhere);
      for (size_t i = 0; i < cells.size(); ++i) {
        if (found[both][i] < 0) continue;
        const auto s = std::find(p->sheets.begin(), p->sheets.end(), found[both][i] >> 10);
        if (s != p->sheets.end()) cells[i] = (uint16_t)((s - p->sheets.begin()) << 10 | (found[both][i] & 1023));
      }
    }
    return p;
  }

  /// What is to be changed in a picture with its tags, seen from ([left], [top]) of the place on.
  static std::shared_ptr<const Dress> dress(const std::shared_ptr<const Place>& place, const uint32_t* picture, int w, int h, int left, int top) {
    if (!place || !place->any()) return nullptr;
    const Place& p = *place;
    const int wide = p.w * 16, high = p.h * 16;
    const auto ground = [](uint32_t c) { const int t = c >> 24 & 15; return t == 1 || t == 2; };  // 7, nothing at all, has a colour that says nothing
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
            if (!(o & 0xFFFFFF)) continue;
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
    const int look = right[1] > right[0] ? 1 : 0;
    if (right[look] < .6f) return nullptr;
    const auto& was = p.looks[look].was;
    const auto& cells = p.looks[look].cells;
    auto d = std::make_shared<Dress>();
    d->place = p.map;
    d->sheets = p.sheets;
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
            if (far(c, o, d->gain) < 48) continue;
            bool light = true;  // it is lighter all over: something that shines over it
            for (int k = 0; k < 3; ++k) light &= (int)(c >> 8 * k & 255) + 8 >= (o >> 8 * k & 255) * d->gain[k];
            other += !light;
          }
        }
        if (other * 8 > all) continue;
        some = true;
        for (int y = y0; y < y1; ++y) {
          for (int x = x0; x < x1; ++x) {
            const size_t i = (size_t)y * w + x;
            const int ix = (left + x) & 15, iy = (top + y) & 15;
            d->cells[i] = (cell & 31) | (cell >> 5 & 31) << 8 | (uint32_t)(iy << 4 | ix) << 16 | (uint32_t)(1 + (cell >> 10)) << 24;
            const uint32_t c = picture[i], o = was[(size_t)(top + y) * wide + left + x];
            if (!ground(c) || far(c, o, d->gain) < 24) continue;
            uint32_t more = 0;
            for (int k = 0; k < 3; ++k) more |= (uint32_t)std::min(std::max((int)std::lround((c >> 8 * k & 255) - (o >> 8 * k & 255) * d->gain[k]) / 2 + 128, 0), 255) << 8 * k;
            d->more[i] = more;
          }
        }
      }
    }
    return some ? d : nullptr;
  }

 private:
  static float far(uint32_t c, uint32_t o, const float* gain) {
    float d = 0;
    for (int k = 0; k < 3; ++k) d += std::fabs((c >> 8 * k & 255) - (o >> 8 * k & 255) * gain[k]);
    return d;
  }

  // Where to take each block from: the one that goes on from its neighbours, and if there is none, one that has them.
  std::vector<int> find(const Keys& k, int w, int h) const {
    std::vector<int> out(k.size(), -1);
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        const size_t i = (size_t)y * w + x;
        const auto f = k[i] ? where_.find(k[i]) : where_.end();
        if (f == where_.end()) continue;
        int best = -1;
        for (const int at : f->second) {
          const Keys& s = sheets_[at >> 10];
          const int c = at & 31, r = at >> 5 & 31;
          int much = 0;
          if (x && c && out[i - 1] == at - 1) much += 6;
          if (y && r && out[i - w] == at - kSide) much += 6;
          for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
              if (x + dx < 0 || y + dy < 0 || x + dx >= w || y + dy >= h || c + dx < 0 || r + dy < 0 || c + dx >= kSide || r + dy >= kSide) continue;
              much += s[(r + dy) * kSide + c + dx] == k[i + dy * w + dx] ? 1 : 0;
            }
          }
          if (much > best) best = much, out[i] = at;
        }
      }
    }
    return out;
  }

  // A room half painted would be a strange mixture: it is taken all of it, or nothing. A room is what black surrounds.
  static void whole(const Keys& k, std::vector<int>& found, int w, int h) {
    std::vector<uint8_t> seen(k.size(), 0);
    std::vector<int> room;
    for (size_t first = 0; first < k.size(); ++first) {
      if (!k[first] || seen[first]) continue;
      room.assign(1, (int)first);
      seen[first] = 1;
      size_t has = 0;
      for (size_t i = 0; i < room.size(); ++i) {
        const int x = room[i] % w, y = room[i] / w;
        has += found[room[i]] >= 0;
        for (int n = 0; n < 9; ++n) {
          const int nx = x + n % 3 - 1, ny = y + n / 3 - 1, at = ny * w + nx;
          if (nx < 0 || ny < 0 || nx >= w || ny >= h || !k[at] || seen[at]) continue;
          seen[at] = 1;
          room.push_back(at);
        }
      }
      if (has < room.size()) for (const int i : room) found[i] = -1;
    }
  }

  std::vector<Keys> sheets_;
  std::unordered_map<uint32_t, std::vector<int>> where_;
};

}  // namespace ark_light
