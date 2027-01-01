// Who lives in the game, for the museum: their drawings, how they move, and what a monster is worth.
#pragma once

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "ark_rom.h"

namespace ark {

/// The 521 sets of drawings that the lists of the maps name, by their place in the ROM, and the ten of Ark.
class Actors {
 public:
  static constexpr int kSets = 521;

  explicit Actors(const Rom& rom) : rom_(rom) {
    if (!rom.ok()) return;
    const bool es = rom.language() == Language::kSpanish;
    monsters_ = es ? 0xCDBBC9 : 0xCDBCC3;
    ark_ = es ? 0xF3DDC0 : 0xF3DDB2;
    const uint32_t starts[3] = {es ? 0xC2E96Eu : 0xC2E96Du, es ? 0xC2F32Au : 0xC2F329u, es ? 0xC3EB67u : 0xC3EB8Cu};
    const int many[3] = {152, 92, 277};
    for (int part = 0; part < 3; ++part) {
      uint32_t a = starts[part];
      for (int i = 0; i < many[part]; ++i) {
        Set s = read(a);
        // What one does not say is as in the one before.
        if (!sets_.empty()) {
          if (!s.frames) s.frames = sets_.back().frames;
          if (!s.colors) s.colors = sets_.back().colors;
          if (!s.tiles) s.tiles = sets_.back().tiles;
        }
        sets_.push_back(s);
      }
    }
  }

  /// One movement: its pictures, all of the same size and with the feet in the same place, and how long each one stays.
  struct Movement {
    int w = 0, h = 0;
    std::vector<int> frames;  // where each one is in the set
    std::vector<int> times;   // in pictures of the console
    int left = 0, top = 0;
  };

  /// [set]: of the 521, or -1 to -6 for those of Ark.
  std::vector<Movement> movements(int set) const {
    std::vector<Movement> out;
    Bytes tiles;
    const Bytes f = load(set, nullptr);
    if (f.size() < 4) return out;
    const size_t end = word(f, 0);  // where the first list is, the table of lists ends
    for (size_t t = 0; t + 3 < end && t + 1 < f.size(); t += 2) {
      Movement m;
      int right = 0, bottom = 0, most = 0;
      for (size_t a = word(f, t); a + 3 < f.size() && word(f, a) != 0xFFFF && m.frames.size() < 64; a += 4) {
        const int at = word(f, a + 2);
        if ((size_t)at + 17 > f.size()) break;
        m.frames.push_back(at);
        m.times.push_back(std::max<int>(1, f[a]));
        const int n = f[at + 16];
        for (int i = 0; i < n && (size_t)at + 17 + 7 * i + 7 <= f.size(); ++i) {
          const uint8_t* p = &f[at + 17 + 7 * i];
          const int size = p[0] ? 16 : 8, x = p[1] - f[at], y = p[3] - f[at + 2];
          most = std::max({most, -x, x + size});
          m.top = std::min(m.top, y);
          bottom = std::max(bottom, y + size);
        }
      }
      right = most;
      m.left = -most;
      m.w = 2 * right;
      m.h = bottom - m.top;
      if (m.w < 1 || m.h < 1 || m.w > 512 || m.h > 512) m = {};
      out.push_back(m);
    }
    return out;
  }

  /// "<how many pictures wide>\t<high>\t<time>,<time>..." for each movement; an empty line for one
  /// that is not drawn, or is as another before it.
  std::string about(int set) const {
    std::string out;
    const auto all = movements(set);
    for (size_t n = 0; n < all.size(); ++n) {
      const Movement& m = all[n];
      const bool again = std::any_of(all.begin(), all.begin() + n, [&](const Movement& o) { return o.frames == m.frames; });
      if (!m.frames.empty() && !again) {
        out += std::to_string(m.w) + '\t' + std::to_string(m.h) + '\t';
        for (size_t i = 0; i < m.times.size(); ++i) out += (i ? "," : "") + std::to_string(m.times[i]);
      }
      out += '\n';
    }
    return out;
  }

  Picture picture(int set, int movement, int frame) const {
    const auto all = movements(set);
    if (movement < 0 || movement >= (int)all.size() || frame < 0 || frame >= (int)all[movement].frames.size()) return {};
    const Movement& m = all[movement];
    Bytes tiles;
    const Bytes f = load(set, &tiles);
    uint32_t colors[16];
    const uint32_t from = set < 0 ? ark_ : sets_[set].colors;
    for (int i = 0; i < 16; ++i) colors[i] = Rom::rgb(rom_.word(from + 2 * i));
    Picture p{m.w, m.h, std::vector<uint32_t>((size_t)m.w * m.h, 0)};
    const size_t at = m.frames[frame];
    // The first ones are over the others.
    for (int i = f[at + 16] - 1; i >= 0; --i) {
      if (at + 17 + 7 * i + 7 > f.size()) continue;
      const uint8_t* q = &f[at + 17 + 7 * i];
      const int size = q[0] ? 16 : 8, t = q[5] | q[6] << 8;
      const int left = q[1] - f[at] - m.left, top = q[3] - f[at + 2] - m.top;
      for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
          const int fx = t & 0x4000 ? size - 1 - x : x, fy = t & 0x8000 ? size - 1 - y : y;
          const size_t o = ((t & 0x1FF) + fx / 8 + fy / 8 * 16) * 32 + (fy & 7) * 2;
          if (o + 17 >= tiles.size()) continue;
          const int b = 7 - (fx & 7);
          const int c = (tiles[o] >> b & 1) | (tiles[o + 1] >> b & 1) << 1 | (tiles[o + 16] >> b & 1) << 2 | (tiles[o + 17] >> b & 1) << 3;
          if (c && left + x >= 0 && left + x < p.w && top + y >= 0 && top + y < p.h) p.rgba[(size_t)(top + y) * p.w + left + x] = colors[c];
        }
      }
    }
    return p;
  }

  /// Level, life, experience and gems.
  std::string monster(int n) const {
    if (!rom_.ok() || n < 1 || n > 98) return {};
    const uint32_t a = 0xCD0000 | rom_.word(monsters_ + 2 * n);
    return std::to_string(rom_.at(a + 8)) + '\t' + std::to_string(rom_.word(a + 9)) + '\t' + std::to_string(rom_.bcd(a + 11, 2)) + '\t' +
           std::to_string(rom_.bcd(a + 13, 2) % 1000);
  }

  /// What an actor is made of: where its pieces go, and in [tiles], what they are.
  Bytes pieces(int set, Bytes* tiles) const { return load(set, tiles); }
  /// Its sixteen colours, R in the low byte.
  bool colors(int set, uint32_t* out) const {
    if (set < 0 || set >= (int)sets_.size() || !sets_[set].colors) return false;
    return colorsAt(sets_[set].colors, out);
  }
  bool colorsAt(uint32_t a, uint32_t* out) const {
    for (int i = 0; i < 16; ++i) out[i] = Rom::rgb(rom_.word(a + 2 * i));
    return true;
  }
  bool spanish() const { return rom_.language() == Language::kSpanish; }

 private:
  struct Set {
    uint32_t frames = 0, colors = 0, tiles = 0;
  };

  static int word(const Bytes& b, size_t a) { return a + 1 < b.size() ? b[a] | b[a + 1] << 8 : 0xFFFF; }
  uint32_t far(uint32_t a) const { return rom_.word(a) | rom_.at(a + 2) << 16; }

  /// Four parts, and $FFFF for one that is not there.
  Set read(uint32_t& a) const {
    Set s;
    int place = 0;
    if (rom_.word(a) == 0xFFFF) {
      a += 2;
    } else {
      s.frames = far(a);
      place = rom_.at(a + 3);
      a += 5;
    }
    if (!s.frames || (place & 0x70) != 0x20) a += rom_.word(a) == 0xFFFF ? 2 : 3;  // how fast it goes
    if (rom_.word(a) == 0xFFFF) {
      a += 2;
    } else {
      const int common = rom_.at(a);
      if (common & 0x80) {
        s.colors = far(0xC0FC72 + 3 * (common & 63));
        a += 1;
      } else {
        s.colors = far(a + 1);
        a += 4;
      }
      s.colors += rom_.at(a) * 16;
      a += 3;
    }
    if (rom_.word(a) == 0xFFFF) {
      a += 2;
    } else {
      const bool common = rom_.at(a + 2) & 0x80;
      s.tiles = common ? far(0xC0FDA4 + rom_.at(a + 3)) : far(a + 3);
      a += common ? 4 : 6;
    }
    return s;
  }

  /// Its frames, and its tiles if they are wanted.
  Bytes load(int set, Bytes* tiles) const {
    if (!rom_.ok() || set >= (int)sets_.size() || set < -6) return {};
    const auto plain = [&](uint32_t a, size_t n) {
      Bytes b(n);
      for (size_t i = 0; i < n; ++i) b[i] = rom_.at(a + (uint32_t)i);
      return b;
    };
    if (set < 0) {
      const uint32_t a = 0xC0A24F + 6 * (-1 - set);
      if (tiles) *tiles = plain(far(a + 3), 0x4000);
      return plain(far(a), 0x8000);
    }
    const Set& s = sets_[set];
    if (!s.frames || !s.tiles || !s.colors) return {};
    if (tiles) {
      *tiles = rom_.unpack(s.tiles);
      if (tiles->size() % 32 || tiles->size() < 256) *tiles = plain(s.tiles, 0x4000);
    }
    return rom_.unpack(s.frames);
  }

  const Rom& rom_;
  std::vector<Set> sets_;
  uint32_t monsters_ = 0, ark_ = 0;
};

}  // namespace ark
