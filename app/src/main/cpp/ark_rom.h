// What the panel draws, taken from the player's own ROM: letters, pictures of the things, the
// rooms of the box, the parchment of the saved games. The app has none of it inside.
//
// The formats are documented by the project terranigma-disasm (MIT, docs/CREDITOS.md). This is
// code of our own. No Android here: tests/ark_test.cpp runs it on a computer.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ark {

using Bytes = std::vector<uint8_t>;

struct Picture {
  int w = 0, h = 0;
  std::vector<uint32_t> rgba;  // red in the low byte
};

enum class Language { kNone, kSpanish, kEnglish };

/// Where each version keeps what differs between them (addresses of the console).
struct Tables {
  uint32_t itemNames;     // 256 words, in bank D2
  uint32_t words[2];      // dictionaries: $E5 and $E6
  uint32_t levels;        // 11 bytes a level: experience needed (BCD, 3 bytes) first
  uint32_t iconPalettes;  // a byte for each thing
  uint32_t weaponAttack;
  uint32_t boxPalette, boxBlocks, boxMap1, boxMap2, itemPalettes, wearPalette;
  uint32_t spellPalette, spellBlocks, spellMap1, spellMap2;
  uint32_t descriptions;       // 192 words, in bank D2; the byte before each text: it cannot be thrown away
  uint32_t equipment, bonus;   // 4 bytes for each weapon and armour, and for each set of what they add
  uint32_t chests;             // a word for each map, in bank D9
  uint32_t castScript;         // where the game's menu sends who casts a spell
  uint32_t logo, logoPalette;  // the name of the game on its title
  uint32_t common, rockColors;  // the drawings that are always there, and the colours of the magic rocks
  uint32_t monsters;           // a word for each one: level, life and what it is worth
  uint32_t phrases, hands;     // more words of what is said: the common ones, and those for each thing at hand
  uint32_t mixes;              // a word for each way of putting the layers together, in its bank: the four registers of each
};

inline const Tables kSpanishTables = {
    0xD28360, {0xD2C5F0, 0xD2CFA2}, 0xD9FDBE, 0xF3DFC0, 0xCDBA61,
    0xF3E489, 0xECF824, 0xF2B215, 0xF3E8BF, 0xF1EA17, 0xF1EAB7,
    0xF3E569, 0xF0932E, 0xF3868C, 0xF48FD0,
    0xD28D32, 0xCDBA61, 0xC5F6BD, 0xD9D87F, 0x8DD938, 0xF80C02, 0xFD0FFA, 0xEBF059, 0xF4911A, 0xCDBBC9, 0x92C435, 0x859790, 0x99C2D4};
inline const Tables kEnglishTables = {
    0xD283A4, {0xD2C793, 0xD2D2BB}, 0xCDB92A, 0xF3DFB2, 0xCDBB5B,
    0xF2FF15, 0xECF824, 0xF2B215, 0xF3E7D1, 0xF1E9A1, 0xF1EA41,
    0xF3E47B, 0xF0932E, 0xF3867E, 0xF48F71,
    0xD28EA4, 0xCDBB5B, 0xC5F68A, 0xD9D859, 0x8DD95A, 0xF80000, 0xFD0EC5, 0xEBF02F, 0xF490BB, 0xCDBCC3, 0x92C5CD, 0x85975D, 0x99C2AE};

class Rom {
 public:
  Rom() = default;
  Rom(const uint8_t* data, size_t size) : d_(data), n_(size) {
    if (n_ < 0x400000) return;
    const std::string title(reinterpret_cast<const char*>(d_ + 0xFFC0), 12);
    if (title == "TERRANIGMA S") language_ = Language::kSpanish;
    if (title == "TERRANIGMA P") language_ = Language::kEnglish;
  }

  Language language() const { return language_; }
  bool ok() const { return language_ != Language::kNone; }
  const Tables& tables() const { return language_ == Language::kSpanish ? kSpanishTables : kEnglishTables; }

  /// HiROM: $C0-$FF whole banks, $80-$BF their upper halves.
  uint8_t at(uint32_t address) const {
    const size_t o = address & 0x3FFFFF;
    return o < n_ ? d_[o] : 0;
  }
  uint16_t word(uint32_t a) const { return (uint16_t)(at(a) | at(a + 1) << 8); }
  uint32_t bcd(uint32_t a, int bytes) const {
    uint32_t v = 0;
    for (int i = bytes - 1; i >= 0; --i) v = v * 100 + (at(a + i) >> 4) * 10 + (at(a + i) & 15);
    return v;
  }

  /// The one format of packed data (LZ, distances up to 8192).
  Bytes unpack(uint32_t a) const {
    const size_t size = word(a + 1);
    Bytes out;
    out.reserve(size + 256);
    out.push_back(at(a + 3));
    uint32_t p = a + 4;
    const uint32_t end = a + 0x10000;  // no block is longer: a wrong address ends here
    int flags = 0, left = 0;
    const auto bit = [&] {
      if (!left) flags = at(p++), left = 8;
      return flags >> --left & 1;
    };
    while (out.size() < size && p < end) {
      if (bit()) {
        out.push_back(at(p++));
        continue;
      }
      size_t length, back;
      if (bit()) {
        const int w = at(p) << 8 | at(p + 1);
        p += 2;
        back = 8192 - (w >> 3);
        length = (w & 7) + 2;
        if (!(w & 7)) {
          const int more = at(p++);
          if (!more) break;
          length = more + 1;
        }
      } else {
        length = bit() << 1;
        length = (length | bit()) + 2;
        back = 256 - at(p++);
      }
      if (back > out.size()) break;
      for (; length; --length) out.push_back(out[out.size() - back]);
    }
    out.resize(size);
    return out;
  }

  // ---- texts ----

  /// A text of the game in UTF-8, up to its end. Line breaks as spaces.
  std::string text(uint32_t a, int depth = 0) const {
    std::string out;
    for (int i = 0; i < 400; ++i) {
      const uint8_t c = at(a++);
      if (c < 0x80) {
        out += letter(c);
      } else if ((c == 0xE5 || c == 0xE6) && depth < 2) {
        const uint32_t table = tables().words[c - 0xE5];
        out += text((table & 0xFF0000) | word(table + 2 * at(a++)), depth + 1);
      } else if (c == 0xCF) {
        out += ' ';
      } else if (c == 0xC9 || c == 0xC6) {
        ++a;  // a gap, a colour
      } else {
        break;
      }
    }
    return out;
  }

  /// The name of a thing, without the gaps that centre it.
  std::string itemName(int id) const {
    const uint32_t t = tables().itemNames;
    return trimmed(text((t & 0xFF0000) | word(t + 2 * (id & 0xFF))));
  }

  static std::string trimmed(const std::string& s) {
    std::string out;
    for (char c : s) {
      if (c == ' ' && (out.empty() || out.back() == ' ')) continue;
      out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
  }

  const char* letter(uint8_t c) const {
    static char one[2] = {0, 0};
    if (c >= 0x21 && c <= 0x3A) return one[0] = (char)('A' + c - 0x21), one;
    if (c >= 0x41 && c <= 0x5A) return one[0] = (char)('a' + c - 0x41), one;
    if (c >= 0x63 && c <= 0x6C) return one[0] = (char)('0' + c - 0x63), one;
    const bool es = language_ == Language::kSpanish;
    switch (c) {
      case 0x20: return " ";
      case 0x3B: return es ? "á" : "ü";
      case 0x3C: return es ? "é" : "ä";
      case 0x3D: return es ? "í" : "";
      case 0x3E: return es ? "ñ" : "ö";
      case 0x3F: return es ? "ó" : "";
      case 0x40: return es ? "º" : "ed";
      case 0x5B: return es ? "ú" : "";
      case 0x5C: return es ? "ü" : "";
      case 0x5D: return es ? "¿" : "";
      case 0x5E: return es ? "¡" : "";
      case 0x60: return "?";
      case 0x61: return "(";
      case 0x62: return ")";
      case 0x6D: return "!";
      case 0x6E: return ",";
      case 0x6F: return ":";
      case 0x1E: return "br";
      case 0x1F: return "ir";
      case 0x70: return "→";
      case 0x71: return "←";
      case 0x72: return "↑";
      case 0x73: return "↓";
      case 0x78: return "º";
      case 0x79: return "%";
      case 0x74: case 0x75: return "\"";
      case 0x76: return "'";
      case 0x7A: return "*";
      case 0x7B: return "+";
      case 0x7C: return "-";
      case 0x7D: return "/";
      case 0x7E: return "&";
      case 0x7F: return ".";
      default: return "";
    }
  }

  /// The 128 letters, 16 in a row, 16x16 each: ink white, its shadow black, the rest clear.
  Picture font() const {
    Picture p{256, 128, std::vector<uint32_t>(256 * 128, 0)};
    for (int c = 0; c < 128; ++c) {
      for (int q = 0; q < 4; ++q) {
        for (int y = 0; y < 8; ++y) {
          const uint32_t a = 0xF68000 + c * 64 + q * 16 + y * 2;
          for (int x = 0; x < 8; ++x) {
            const int v = (at(a) >> (7 - x) & 1) | (at(a + 1) >> (7 - x) & 1) << 1;
            if (v == 1 || v == 2) p.rgba[(c / 16 * 16 + (q >> 1) * 8 + y) * 256 + c % 16 * 16 + (q & 1) * 8 + x] = v == 1 ? 0xFFFFFFFF : 0xFF000000;
          }
        }
      }
    }
    return p;
  }

  // ---- things ----

  /// The picture of a thing in the box, 16x16; 0 is the empty place.
  Picture icon(int id) const {
    Picture p{16, 16, std::vector<uint32_t>(256, 0)};
    uint8_t which[256];
    uint32_t colors[16];
    icon(id, which, colors);
    for (int i = 0; i < 256; ++i) if (which[i]) p.rgba[i] = colors[which[i]];
    return p;
  }

  /// The same: which of its 16 colours each point has, 0 being none, and those.
  void icon(int id, uint8_t* which, uint32_t* its) const {
    constexpr uint32_t frames = 0xEA8000;
    const uint32_t list = frames + word(frames + 2 * (id & 0xFF));
    const uint32_t frame = frames + word(list + 2);
    const uint32_t tiles = 0xE48000 + (word(frame + 0x16) & 0x1FF) * 32;
    const int row = id ? at(tables().iconPalettes + (id & 0xFF)) & 7 : 0;
    std::vector<uint32_t> colors(256, 0);
    itemColors(colors);
    this->colors(colors, tables().itemPalettes + 0x80, 0x58, 8);
    for (int q = 0; q < 4; ++q) {
      for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
          which[((q >> 1) * 8 + y) * 16 + (q & 1) * 8 + x] = (uint8_t)pixel4([&](uint32_t i) { return at(tiles + (q >> 1) * 0x200 + (q & 1) * 32 + i); }, x, y);
        }
      }
    }
    std::copy(&colors[row * 16], &colors[row * 16] + 16, its);
  }

  // ---- rooms of the box, the page of the spells and the parchment ----

  /// The box: 512x512, four rooms. The main one, armour at its right, weapons under it, items.
  Picture box() const {
    const Tables& t = tables();
    return scene(0xE35DD5, t.boxBlocks, t.boxMap1, t.boxMap2, boxColors());
  }

  /// The red velvet where the spells are kept.
  Picture spells() const {
    const Tables& t = tables();
    std::vector<uint32_t> c(256, 0xFF000000);
    colors(c, t.spellPalette, 0x10, 0x70);
    itemColors(c);
    colors(c, t.itemPalettes + 0x80, 0x58, 8);
    return scene(0xE52DC4, t.spellBlocks, t.spellMap1, t.spellMap2, c);
  }

  /// The parchments of the saved games: 256x768.
  Picture parchment() const;

  /// A part of any map as it is before anyone comes in, from column [x] and row [y] on, in blocks of 16.
  Picture scenery(int map, int x, int y, int w, int h, int size = 16, const std::function<bool(int)>& flag = nullptr) const;

  /// The name of the game as its title writes it, 160x72: pieces of 32x32, the last two a little lower.
  Picture logo() const {
    const Bytes tiles = unpack(tables().logo);
    if (tiles.size() < 0x2000) return {};
    std::vector<uint32_t> c(16, 0);
    colors(c, tables().logoPalette, 0, 16);
    Picture out{160, 72, std::vector<uint32_t>(160 * 72, 0)};
    for (int n = 0; n < 10; ++n) {
      const bool last = n > 7;
      const int left = last ? 128 : n % 4 * 32, top = last ? 8 + (n - 8) * 32 : n / 4 * 32, first = last ? 0x80 + (n - 8) * 0x40 : n % 4 * 4 + n / 4 * 0x40;
      for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
          const int at = (first + y / 8 * 16 + x / 8) * 32;
          const int p = pixel4([&](int k) { return tiles[at + k]; }, x % 8, y % 8);
          if (p) out.rgba[(top + y) * 160 + left + x] = c[p];
        }
      }
    }
    return out;
  }

  /// A magic rock as it lies about, 16x16: a half, the same one the other way round, and a spark of its own on the right.
  Picture rock() const {
    const Bytes tiles = unpack(tables().common);
    if (tiles.size() < 0x2000) return {};
    std::vector<uint32_t> c(16, 0);
    colors(c, tables().rockColors, 0, 16);
    Picture out{16, 16, std::vector<uint32_t>(16 * 16, 0)};
    const struct { int tile, x, y; bool turned; } parts[] = {{0x29, 0, 0, false}, {0x39, 0, 8, false}, {0x29, 7, 0, true}, {0x39, 7, 8, true}, {0x63, 9, 0, false}};
    for (const auto& part : parts) {
      for (int i = 0; i < 64; ++i) {
        const int p = pixel4([&](int k) { return tiles[part.tile * 32 + k]; }, part.turned ? 7 - i % 8 : i % 8, i / 8);
        if (p) out.rgba[(part.y + i / 8) * 16 + part.x + i % 8] = c[p];
      }
    }
    return out;
  }

  /// The whole world above, alive, or the one below, with its lava and its crystal, that has the same shape: 256 blocks each way, [size] points each (4 or 8).
  Picture earth(bool above, int size, int first = 0, int rows = 256) const {
    const int map = above ? 5 : 3, side = 256;
    const Loaded m = load(map);
    if (m.floor.size() < 0x4000 || m.ground.size() < 0x400 || (size != 4 && size != 8 && size != 16) || first < 0 || rows < 1 || first + rows > side) return {};
    Bytes cells((size_t)side * side);
    for (int i = 0; i < side * side; ++i) cells[i] = at((i < 0x8000 ? 0xD90000 : 0xDB0000) | i);
    // What the story lays over it, all at once. See Game::pieces.
    for (int y = 0; above && y < side; ++y) {
      uint32_t p = word(0xDA0000 + 2 * (y + 1));
      for (int n = 0; p && n < 32 && !(word(0xDA0000 + p) & 0x8000); ++n, p += 10) {
        const uint32_t e = 0xDA0000 + p;
        if (word(e) != map) continue;
        const int from = word(e + 4), count = word(e + 6) + 1, x = word(e + 8) & (side - 1);
        for (int i = 0; i < count && x + i < side; ++i) cells[(size_t)y * side + x + i] = at(0xDA0000 + from + i);
      }
    }
    // A block has 16 points each way: so many of them become one.
    const int part = 16 / size, half = size / 2, few = 8 / half;
    std::vector<uint32_t> small((size_t)256 * half * half);
    for (int t = 0; t < 256; ++t) {
      for (int o = 0; o < half * half; ++o) {
        uint32_t sum[3] = {0, 0, 0};
        for (int i = 0; i < few * few; ++i) {
          const uint32_t c = m.colors[m.floor[t * 64 + (o / half * few + i / few) * 8 + o % half * few + i % few]];
          for (int k = 0; k < 3; ++k) sum[k] += c >> (8 * k) & 0xFF;
        }
        const uint32_t n = part * part;
        small[t * half * half + o] = 0xFF000000u | sum[2] / n << 16 | sum[1] / n << 8 | sum[0] / n;
      }
    }
    // At full size the fine dots of the sea and the lava would swirl on a globe that turns: each point takes the mean of
    // those like it around it, in its own block as if that went on. The coasts, of another colour, stay. And the open sea,
    // which is the same few blocks all over, becomes one colour.
    std::vector<uint32_t> calm;
    if (size == 16) {
      calm.resize(256 * 256);
      std::array<int, 256> often{};
      for (uint8_t c : cells) ++often[c];
      for (int b = 0; b < 256; ++b) {
        const int alike = often[b] > 600 ? 766 : 60;
        const auto of = [&](int x, int y) {
          x &= 15, y &= 15;
          return small[(m.ground[b * 4 + y / 8 * 2 + x / 8] * 8 + y % 8) * 8 + x % 8];
        };
        for (int y = 0; y < 16; ++y) {
          for (int x = 0; x < 16; ++x) {
            const uint32_t c = of(x, y);
            int sum[3] = {}, n = 0;
            for (int dy = -4; dy <= 4; ++dy) {
              for (int dx = -4; dx <= 4; ++dx) {
                const uint32_t o = of(x + dx, y + dy);
                int far = 0;
                for (int k = 0; k < 24; k += 8) far += std::abs((int)(o >> k & 255) - (int)(c >> k & 255));
                if (far > alike) continue;
                for (int k = 0; k < 3; ++k) sum[k] += o >> (8 * k) & 255;
                ++n;
              }
            }
            uint32_t& to = calm[(b * 16 + y) * 16 + x] = 0xFF000000u;
            for (int k = 0; k < 3; ++k) to |= (uint32_t)(sum[k] / n) << (8 * k);
          }
        }
      }
    }
    const int wide = side * size, tall = rows * size;
    Picture out{wide, tall, std::vector<uint32_t>((size_t)wide * tall)};
    for (int y = 0; y < tall; ++y) {
      for (int x = 0; x < wide; ++x) {
        const int in = y % size, ix = x % size;
        const int block = cells[(size_t)(first + y / size) * side + x / size];
        if (size == 16) {
          out.rgba[(size_t)y * wide + x] = calm[(block * 16 + in) * 16 + ix];
          continue;
        }
        const int t = m.ground[block * 4 + in / half * 2 + ix / half];
        out.rgba[(size_t)y * wide + x] = small[t * half * half + in % half * half + ix % half];
      }
    }
    return out;
  }

  /// The roll at both ends of the parchment, 240x24.
  Picture roll() const {
    const Bytes tiles = unpack(0xC8777E);
    std::vector<uint32_t> c(256, 0);
    colors(c, 0xCF0953, 0xB0, 0x50);
    Picture p{240, 24, std::vector<uint32_t>(240 * 24, 0)};
    for (int y = 0; y < 24; ++y) {
      for (int x = 0; x < 240; ++x) {
        const int i = x / 16, half = x / 8;
        int tile = i < 8 ? 2 * i : i < 11 ? 2 * i - 6 : 0x20 + 2 * (i - 11);
        tile += half % 2 + y / 8 % 2 * 16;
        if (y >= 16) tile = half < 2 ? 0x28 + half : half == 29 ? 0x39 : 0x38;
        const int v = pixel4([&](uint32_t n) { return tiles[tile * 32 + n]; }, x & 7, y & 7);
        if (v) p.rgba[y * 240 + x] = c[14 * 16 + v];
      }
    }
    return p;
  }

  std::vector<uint32_t> boxColors() const {
    std::vector<uint32_t> c(256, 0xFF000000);
    colors(c, tables().boxPalette, 0x10, 0x70);
    itemColors(c);
    colors(c, tables().itemPalettes + 0x40, 0x58, 8);
    return c;
  }

  void colors(std::vector<uint32_t>& to, uint32_t from, int first, int count) const {
    for (int i = 0; i < count && first + i < (int)to.size(); ++i) to[first + i] = rgb(word(from + 2 * i));
  }

  static uint32_t rgb(int c) {
    const auto up = [](int v) { return (uint32_t)(v << 3 | v >> 2); };
    return 0xFF000000u | up(c >> 10 & 31) << 16 | up(c >> 5 & 31) << 8 | up(c & 31);
  }

  template <class Read>
  static int pixel4(Read read, int x, int y) {
    const int b = 7 - x;
    return (read(2 * y) >> b & 1) | (read(2 * y + 1) >> b & 1) << 1 | (read(2 * y + 16) >> b & 1) << 2 | (read(2 * y + 17) >> b & 1) << 3;
  }

  // ---- the ways from one map to another ----

  static constexpr int kMaps = 1110;

  struct Goal {
    int flag, map, x, y;  // the place there in pixels; flag 0: always
  };
  struct Exit {
    int x, y, w, h;  // in blocks
    int way;         // how one walks out: 5 down, 6 up, 7 left, 8 right; others for stairs and holes
    bool clear;      // the flags count when they are not set
    std::vector<Goal> goals;
  };

  std::vector<Exit> exits(int map) const {
    std::vector<Exit> out;
    const int list = map >= 0 && map < kMaps ? word(0xC18000 + 2 * map) : 0;
    if (!list) return out;
    for (uint32_t a = 0xC10000 | list; at(a) != 0xFF && out.size() < 64; a += 12) {
      Exit e{at(a), at(a + 1), at(a + 2), at(a + 3), at(a + 7) & 15, (at(a + 6) & 0x80) != 0, {}};
      const int to = word(a + 4);
      if (to & 0x8000) {
        for (uint32_t g = 0xC10000 | to; word(g) != 0xFFFF && e.goals.size() < 8; g += 10) {
          if (e.goals.empty()) e.way = at(g + 5) & 15;
          e.goals.push_back({word(g), word(g + 2), word(g + 6), word(g + 8)});
          if (!word(g)) break;
        }
      } else {
        e.clear = false;
        e.goals.push_back({0, to, word(a + 8), word(a + 10)});
      }
      out.push_back(e);
    }
    return out;
  }

  struct Chest {
    int x, y, flag;
  };

  std::vector<Chest> chests(int map) const {
    std::vector<Chest> out;
    if (map < 0 || map >= kMaps) return out;
    for (uint32_t a = 0xD90000 | word(tables().chests + 2 * map); at(a) != 0xFF && out.size() < 32;) {
      const int kind = at(a + 2);
      Chest c{at(a), at(a + 1), 0};
      a += 3 + (kind & 0x80 ? 2 : 0) + (kind & 0x40 ? 4 : 0) + 2;
      c.flag = 0x500 + word(a);
      a += 2;
      out.push_back(c);
    }
    return out;
  }

  /// The list of who is in a map: the byte of its flags first. 0: there is none.
  uint32_t people(int map) const {
    if (map < 0 || map >= kMaps) return 0;
    if (const int a = word(0xC28000 + 2 * map)) return 0xC20000 | a;
    if (const int a = word(0xC38000 + 2 * map)) return 0xC30000 | a;
    return 0;
  }

  /// There are fights in it.
  bool fights(int map) const { return at(people(map)) & 0x80 && people(map); }

  /// Both layers are solid and stand among each other, as the crowns of a wood do. In the other places one of them is seen
  /// through (mist, clouds, a beam of light) or not at all.
  bool among(int map) const {
    const uint32_t a = people(map);
    if (!a) return false;
    return (at((tables().mixes & 0xFF0000) | word(tables().mixes + 2 * (at(a + 1) & 63))) & 3) == 3;
  }
  /// And the second is the one in front, as the tops of the columns of a tower are. Not where it is only light that is added to
  /// what there is behind.
  bool swapped(int map) const {
    const uint32_t a = people(map);
    if (!a) return false;
    const uint32_t m = (tables().mixes & 0xFF0000) | word(tables().mixes + 2 * (at(a + 1) & 63));
    return (at(m) & 3) == 3 && at(m + 5) & 0x80 && !(at(m + 2) & 2 && at(m + 3) & 1);
  }

  /// The names of the places have room for eight letters, so some are cut. With this they are given whole.
  static inline std::atomic<bool> wholeNames{false};
  std::string whole(const std::string& name) const {
    static const char* const kSpanish[][2] = {
        {"Bibliot.", "Biblioteca"}, {"Domicil.", "Domicilio"}, {"Gallin.", "Gallinero"}, {"Lab.", "Laboratorio"}, {"Santuar.", "Santuario"},
        {"L. Este", "Lado este"}, {"L. Norte", "Lado norte"}, {"L. Oeste", "Lado oeste"}, {"Nido rey", "Nido del rey"},
        {"Cemetery", "Cementerio"}, {"1st Ave", "Primera avenida"}, {"2nd Ave", "Segunda avenida"},
        {"Pres.", "Presidencia"}, {"Dep. Des", "Desarrollo"}};
    static const char* const kEnglish[][2] = {
        {"Sanctuar", "Sanctuary"}, {"Evegreen", "Evergreen"}, {"E Side", "East Side"}, {"N Side", "North Side"}, {"W Side", "West Side"},
        {"1st Ave.", "1st Avenue"}, {"2nd Ave.", "2nd Avenue"}, {"Kingnest", "King's Nest"}, {"Pres.", "President"},
        {"Dev. Dept", "Development"}, {"Furn.", "Furniture"}, {"Kidsgart", "Kindergarten"}};
    if (!wholeNames) return name;
    if (language_ == Language::kSpanish) { for (const auto& n : kSpanish) if (name == n[0]) return n[1]; }
    else for (const auto& n : kEnglish) if (name == n[0]) return n[1];
    return name;
  }

  /// The name that is shown on coming in: it stands behind the list of who is there. Most have none.
  std::string mapName(int map) const {
    uint32_t a = people(map);
    if (!a) return {};
    a += 2;
    for (int i = 0; i < 400; ++i) {
      const int k = at(a);
      if (k == 0xFF) return whole(trimmed(text(a + 1)));
      if (k == 0xFC) a += 1;
      else if (k == 0xFE || k == 0xFB) a += 5;
      else if (k == 0xFD || k == 0xF0) a += 7;
      else if (k == 0xFA) {
        for (a += 1; word(a) & 0xF800 && !(word(a) & 0x8000); a += 2) {}
        a += 4;
      } else a += (at(a + 3) & 0xC0) == 0xC0 ? 16 : 10;
    }
    return {};
  }

  // ---- maps, by their load script ----

  /// What a map loads, as the console would have it in its memory.
  struct Loaded {
    Bytes vram = Bytes(0x10000), blocks[2] = {Bytes(0x1000), Bytes(0x1000)}, words[2];
    int w[2] = {0, 0}, h[2] = {0, 0};  // in blocks of 16
    bool swapped = false;              // the second is the one in front
    Bytes floor, ground;               // of the world: its tiles, and the four of each block
    Bytes kinds = Bytes(512);          // what each block of the first layer is to who walks
    std::vector<uint32_t> colors = std::vector<uint32_t>(256, 0xFF000000);
  };

  /// [flag]: what has happened in the story; without it, nothing yet.
  Loaded load(int map, const std::function<bool(int)>& flag = nullptr) const {
    Loaded m;
    uint32_t p = pointer(0xC6959C + 3 * map);
    int then = 0;  // the script that goes after this one
    std::vector<std::pair<uint32_t, bool>> back;  // where calls come back to; those that do it at the next label
    for (int steps = 0; p && steps < 400; ++steps) {
      const uint8_t command = at(p++);
      if (!command) {
        if (!then) break;
        p = pointer(0xC6A28C + 3 * then);
        then = 0;
      } else
      if (command == 0x80) {
        const int from = at(p), to = at(p + 1), layer = at(p + 2);
        const uint32_t source = asset(p + 3);
        const int vram = (at(p + 6) & 0x7E) << 9;
        p += 8;
        const Bytes tiles = unpack(source);
        if (layer == 0xFF) {  // mode 7: a byte for each point
          m.floor = tiles;
          continue;
        }
        for (size_t i = (size_t)from * 512, o = vram; i < std::min<size_t>(tiles.size(), (size_t)to * 512) && o < m.vram.size(); ++i, ++o) m.vram[o] = tiles[i];
      } else if (command == 0x40) {
        const int from = at(p), to = at(p + 1), first = at(p + 2);
        colors(m.colors, asset(p + 3) + 2 * from, first, to - from);
        p += 6;
      } else if (command == 0x20) {
        const int from = at(p) & 0x7F, to = at(p + 1), first = at(p + 2), layer = at(p + 3);
        const bool plain = at(p) & 0x80;
        const uint32_t source = asset(p + 4);
        p += 7;
        Bytes blocks;
        if (plain) for (int i = 0; i < to * 64; ++i) blocks.push_back(at(source + i));
        else blocks = unpack(source);
        if (layer & 0x80) {
          if (!(layer & 1)) continue;
          for (size_t i = (size_t)from * 64, o = (size_t)first * 64; i < std::min<size_t>(blocks.size(), (size_t)to * 64) && o < 512; ++i, ++o) m.kinds[o] = blocks[i];
          continue;
        }
        if (!layer) m.ground = blocks;
        for (int l = 0; l < 2; ++l) {
          if (!(layer & (1 << l))) continue;
          for (size_t i = (size_t)from * 64, o = (size_t)first * 64; i < std::min<size_t>(blocks.size(), (size_t)to * 64) && o < 0x1000; ++i, ++o) m.blocks[l][o] = blocks[i];
        }
      } else if (command == 0x10) {
        const int layer = at(p);
        const uint32_t source = asset(p + 1);
        p += 4;
        for (int l = 0; l < 2; ++l) {
          if (layer & 0x80 || !(layer & (1 << l))) continue;
          m.w[l] = at(source) * 16, m.h[l] = at(source + 1) * 16;
          m.words[l] = unpack(source + 2);
        }
      } else if (command == 0x04) {
        p += 5;
      } else if (command == 0x02) {
        p += 5;
      } else if (command == 0x01) {
        p += 6;
      } else if (command == 0x08) {
        const uint8_t what = at(p++);
        const bool returns = what == 0xF8 || ((what == 0xFE || what == 0xFF) && !back.empty() && back.back().second);
        if (returns) {
          if (back.empty() && what == 0xF8 && !m.w[0]) continue;  // nobody asked only for what goes before this, and the place is still to come
          if (back.empty()) break;
          p = back.back().first;
          back.pop_back();
        }
        else if (what == 0xFF) p = pointer(0xC6A28C + 3 * word(p));
        else if (what == 0xFE || what == 0xFC) p += 2;
        else if (what == 0xFA) then = word(p), p += 2;
        else if (what == 0xFD) {
          const int f = word(p), to = word(p + 2);
          const bool set = flag && flag(f & 0x7FFF);
          p = set == ((f & 0x8000) != 0) ? pointer(0xC6A28C + 3 * to) : p + 4;
        }
        else if (what == 0xF9) {
          const int to = word(p);
          back.push_back({p + 2, (to & 0x8000) != 0});
          p = pointer(0xC6A28C + 3 * (to & 0x7FFF));
        }
        else if (what == 0x00) p += 2;
        else if (what != 0xFB) break;
      } else {
        break;
      }
    }
    return m;
  }

 private:
  uint32_t pointer(uint32_t a) const { return at(a + 2) ? word(a) | at(a + 2) << 16 : 0; }

  /// An address in a load script: counted in half banks from the script's own.
  uint32_t asset(uint32_t p) const {
    const uint32_t v = word(p) | at(p + 2) << 16;
    const uint32_t bank = ((p >> 16) + (v >> 15)) & 0xFF;
    return bank << 16 | (v & 0x7FFF) | (bank < 0xC0 ? 0x8000 : 0);
  }

  void itemColors(std::vector<uint32_t>& c) const {
    const Tables& t = tables();
    for (int i = 0; i < 4; ++i) colors(c, t.itemPalettes + 0x20 * i, 0x18 + 0x10 * i, 8);
    colors(c, t.wearPalette, 0x68, 8);
  }

  Picture scene(uint32_t tiles, uint32_t blocks, uint32_t map1, uint32_t map2, const std::vector<uint32_t>& colors) const;

  const uint8_t* d_ = nullptr;
  size_t n_ = 0;
  Language language_ = Language::kNone;
};

/// Two layers of 16x16 blocks, the second one behind.
struct Layers {
  const uint8_t* vram;       // tiles from byte 0
  const uint8_t* blocks[2];  // 8 bytes each: four words, tile and its attributes
  const uint8_t* words[2];   // row by row over the whole width; bits 0-8: the block
  int w, h;                  // in blocks
  int w2, h2;                // of the second layer; 0: there is none
  const uint32_t* colors;
  bool among = false;        // tiles of the second marked to go in front do so
  bool swapped = false;      // and among those alike, it is the second that is in front
};

/// Draws the blocks from (x0, y0) on, [w]x[h] of them, each in [size] pixels: 16, 8 or 4.
inline Picture drawLayers(const Layers& m, int x0, int y0, int w, int h, int size = 16) {
  const int step = 16 / size;
  Picture p{w * size, h * size, std::vector<uint32_t>((size_t)w * h * size * size, m.colors[0])};
  uint32_t block[256];
  for (int by = 0; by < h; ++by) {
    for (int bx = 0; bx < w; ++bx) {
      std::fill(block, block + 256, m.colors[0]);
      // As the console does: a tile marked to go in front is over any that is not, whatever its layer.
      for (int turn = m.among ? 0 : 2; turn < 4; ++turn) {
        const int l = m.swapped && m.among ? turn & 1 : ~turn & 1, front = turn >> 1;
        const int lw = l ? m.w2 : m.w, lh = l ? m.h2 : m.h;
        if (x0 + bx >= lw || y0 + by >= lh) continue;
        const uint8_t* at = m.words[l] + 2 * ((y0 + by) * lw + x0 + bx);
        const uint8_t* four = m.blocks[l] + 8 * ((at[0] | at[1] << 8) & 0x1FF);
        for (int q = 0; q < 4; ++q) {
          const int tile = four[2 * q] | four[2 * q + 1] << 8;
          if (m.among && (tile >> 13 & 1) != front) continue;
          const uint8_t* bits = m.vram + (tile & 0x3FF) * 32;
          const uint32_t* row = m.colors + (tile >> 10 & 7) * 16;
          for (int y = 0; y < 8; ++y) {
            const int from = tile & 0x8000 ? 7 - y : y;
            if (!(bits[2 * from] | bits[2 * from + 1] | bits[2 * from + 16] | bits[2 * from + 17])) continue;
            for (int x = 0; x < 8; ++x) {
              const int c = Rom::pixel4([&](uint32_t i) { return bits[i]; }, tile & 0x4000 ? 7 - x : x, from);
              if (c) block[((q >> 1) * 8 + y) * 16 + (q & 1) * 8 + x] = row[c];
            }
          }
        }
      }
      for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
          uint32_t sum[3] = {0, 0, 0};
          for (int i = 0; i < step * step; ++i) {
            const uint32_t c = block[(y * step + i / step) * 16 + x * step + i % step];
            for (int k = 0; k < 3; ++k) sum[k] += c >> (8 * k) & 0xFF;
          }
          uint32_t c = block[y * step * 16 + x * step] & 0xFF000000u;
          for (int k = 0; k < 3; ++k) c |= sum[k] / (step * step) << (8 * k);
          p.rgba[(size_t)(by * size + y) * p.w + bx * size + x] = c;
        }
      }
    }
  }
  return p;
}

inline Picture Rom::scene(uint32_t tiles, uint32_t blocks, uint32_t map1, uint32_t map2, const std::vector<uint32_t>& colors) const {
  Bytes vram = unpack(tiles), b = unpack(blocks), one = unpack(map1), two = unpack(map2);
  // The size, in screens, stands in front of the packed words.
  const int w = at(map1 - 2) * 16, h = at(map1 - 1) * 16, w2 = at(map2 - 2) * 16, h2 = at(map2 - 1) * 16;
  vram.resize(0x10000);
  b.resize(0x1000);
  one.resize((size_t)w * h * 2);
  two.resize((size_t)w2 * h2 * 2);
  return drawLayers({vram.data(), {b.data(), b.data()}, {one.data(), two.data()}, w, h, w2, h2, colors.data()}, 0, 0, w, h);
}

inline Picture Rom::parchment() const {
  Loaded m = load(4);
  if (!m.w[0]) return {};
  // The game puts these tiles there by itself: they are also those of the plans of the dungeons.
  const Bytes tiles = unpack(0xED9543);
  std::copy(tiles.begin(), tiles.end(), m.vram.begin());
  m.words[0].resize((size_t)m.w[0] * m.h[0] * 2);
  return drawLayers({m.vram.data(), {m.blocks[0].data(), m.blocks[0].data()}, {m.words[0].data(), nullptr}, m.w[0], m.h[0], 0, 0, m.colors.data()}, 0, 0, m.w[0], m.h[0]);
}

inline Picture Rom::scenery(int map, int x, int y, int w, int h, int size, const std::function<bool(int)>& flag) const {
  if (map < 0 || map >= kMaps || x < 0 || y < 0 || w < 1 || h < 1) return {};
  Loaded m = load(map, flag);
  m.colors[0] = 0xFF000000;  // what is behind everything: the lists leave a pink there that is never seen
  if (x + w > m.w[0] || y + h > m.h[0]) return {};
  for (int l = 0; l < 2; ++l) m.words[l].resize((size_t)m.w[l] * m.h[l] * 2);
  return drawLayers({m.vram.data(), {m.blocks[0].data(), m.blocks[1].data()}, {m.words[0].data(), m.words[1].data()}, m.w[0], m.h[0], m.w[1], m.h[1], m.colors.data(), among(map), swapped(map)}, x, y, w, h, size);
}

}  // namespace ark
