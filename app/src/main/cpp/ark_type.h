// How the windows where somebody speaks look: the colour of the window, that of the words, and other letters. The game does
// not know: it goes on writing its own, which are read here from what it draws. No Android here.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "ark_rom.h"

namespace ark {

/// The colours, 0xRRGGBB. A window goes from one to another and back.
struct Dye {
  bool box = false;    // another colour for the windows
  bool paper = false;  // those where somebody speaks are light: what is written, dark
  uint32_t from = 0, to = 0, menuFrom = 0, menuTo = 0;  // in the menus the words are white whatever happens
  uint32_t ink = 0xFFFFFF;
  bool operator==(const Dye& o) const {
    return box == o.box && paper == o.paper && from == o.from && to == o.to && menuFrom == o.menuFrom && menuTo == o.menuTo && ink == o.ink;
  }
};

namespace look {
constexpr uint32_t kBoxes = 0x0581E4;  // three runs of colour for the background, twice: 32 lines of 4 bytes
constexpr int kLines = 6 * 32;
inline uint32_t mix(uint32_t a, uint32_t b, float t) {
  uint32_t out = 0;
  for (int s = 0; s < 24; s += 8) out |= (uint32_t)std::lround((a >> s & 255) * (1 - t) + (b >> s & 255) * t) << s;
  return out;
}
inline int bright(uint32_t c) { return ((c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255)) / 10; }
}  // namespace look

/// All the windows of the game, also those of its menus: their colours are in its ROM, and it takes them from there for each
/// picture.
class Boxes {
 public:
  void paint(uint8_t* rom, size_t size, const Dye& dye) {
    if (Rom(rom, size).language() == Language::kNone) return;
    uint8_t* p = rom + look::kBoxes;
    if (old_.empty()) {
      for (int i = 0; i < look::kLines; ++i) if ((p[4 * i] != 3 && p[4 * i] != 7) || p[4 * i] != p[4 * i + 1]) return;  // something else
      old_.assign(p, p + look::kLines * 4);
    }
    std::copy(old_.begin(), old_.end(), p);
    if (!dye.box) return;
    int most = 1;
    const auto blue = [&](int i) { return old_[4 * (i % 32) + 3] >> 2 & 31; };
    for (int i = 0; i < 32; ++i) most = std::max(most, blue(i));
    for (int i = 0; i < look::kLines; ++i) {
      const uint32_t c = look::mix(dye.menuFrom, dye.menuTo, (float)blue(i) / most);
      const int v = (int)(c >> 19 & 31) | (int)(c >> 11 & 31) << 5 | (int)(c >> 3 & 31) << 10;
      p[4 * i + 2] = (uint8_t)v;
      p[4 * i + 3] = (uint8_t)(v >> 8);
    }
  }
  void forget() { old_.clear(); }

 private:
  std::vector<uint8_t> old_;
};

/// Other letters, 128 as those of the game, drawn four times as large.
struct Face {
  static constexpr int kW = 96, kH = 112, kLeft = 16, kTop = 24;  // of each one, where the pen is and how much there is above its line
  std::vector<uint8_t> much;                          // of ink, 0-255: 128 x kH x kW
  std::array<int, 128> wide{};                        // how far the pen goes, in sixteenths
};

class Type {
 public:
  using Points = std::vector<uint32_t>;

  /// The letters of the game, to know them when they are seen.
  void learn(const Rom& rom) {
    const Picture font = rom.font();
    for (int c = 0; c < 128; ++c) {
      Shape& s = shapes_[c];
      s = Shape();
      const std::string is = rom.letter((uint8_t)c);
      s.small = (is.size() == 1 && is[0] >= 'a' && is[0] <= 'z') || (is.size() == 2 && is[0] == '\xC3' && (uint8_t)is[1] >= 0xA0);
      s.ends = is == "." || is == "!" || is == "?" || is == "\"" || is == ")" || is == "\xE2\x80\xA6";
      s.cuts = is == "-";
      s.names = is == ":";
      uint32_t all = 0;
      for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) if (font.rgba[(size_t)(c / 16 * 16 + y) * 256 + c % 16 * 16 + x] == 0xFFFFFFFF) s.row[y] |= 1u << x, ++s.dots;
        all |= s.row[y];
      }
      if (!all) continue;
      while (!(all >> s.left & 1)) ++s.left;
      for (uint32_t& r : s.row) r >>= s.left;
      all >>= s.left;
      while (all >> s.wide) ++s.wide;
    }
    drawn_.reset();
    last_.clear();
  }

  /// [p]: the window as the game draws it, 0xFFRRGGBB and 0 where there is nothing, [w] x [h] and [line] from row to row.
  /// Puts its colours, and with a [face] takes the letters from it: they are given apart, four points for each one,
  /// 0xAABBGGRR with the colour already as much as its alpha. [coming]: somebody is speaking, and this is left of the word
  /// that is being written (Talk::coming): the lines go one after another, without the ends that the game gives them.
  std::shared_ptr<const Points> dress(uint32_t* p, int line, int w, int h, bool plain, const Dye& how, const std::shared_ptr<const Face>& face, bool menu = false, const std::vector<int>* coming = nullptr) {
    const bool paper = how.paper && (!plain || menu);
    const uint32_t ink = how.paper && !paper ? 0xFFFFFF : how.ink;  // over the scene there is no paper
    std::vector<One> said;
    std::vector<uint32_t> behind(h, 0);
    if (!plain) {
      for (int y = 0; y < h; ++y) {
        behind[y] = most(p + (size_t)y * line + kEdge, w - 2 * kEdge);
        if (light(behind[y])) behind[y] = 0;  // the frame
      }
    }
    if (face) read(p, line, w, h, behind, said);
    if (menu) complete(said);
    const auto dye = [&](uint32_t c) {
      const uint32_t own = c & 0xFFFFFF;
      if ((own & 0xF0F0F0) == 0xF0F0F0) return 0xFF000000 | ink;
      return paper ? 0xFF000000 | look::mix(0, own, look::bright(own) > 110 ? .42f : .8f) : c;  // the names, each with its own
    };
    if (paper || ink != 0xFFFFFF) {
      for (int y = 0; y < h; ++y) {
        const uint32_t sheet = look::mix(how.from, how.to, .5f + .5f * std::sin(y * .2f));
        const bool inside = y >= kEdge && y < h - kEdge;
        int first = 0, last = w - 1;  // the frame: nothing of the paper beyond it
        while (first < w && !light(p[(size_t)y * line + first])) ++first;
        while (last > first && !light(p[(size_t)y * line + last])) --last;
        if (inside) first = std::min(first, kEdge), last = std::max(last, w - kEdge - 1);
        for (int x = 0; x < w; ++x) {
          uint32_t& c = p[(size_t)y * line + x];
          if (!c) continue;
          const bool within = plain || (inside && x >= kEdge && x < w - kEdge);
          if (light(c)) {
            if (within) c = dye(c);
          } else if (paper && behind[y]) {
            if (c == behind[y] && x > first && x < last) c = 0xFF000000 | sheet;
            else if (c == behind[y]) continue;
            else if (within) c = 0xFF000000 | look::mix(sheet, 0, .18f);  // the shadow of a letter
          }
        }
      }
    }
    for (One& o : said) o.color = dye(o.color);
    if (!face) return nullptr;
    if (drawn_ && said == last_ && face == face_ && paper == paper_ && menu == menu_ && w == w_ && h == h_) return drawn_;
    last_ = said, face_ = face, paper_ = paper, menu_ = menu, w_ = w, h_ = h;
    if (coming && !plain && !menu) flow(said, *face, w, *coming);
    else began_.clear();
    placed_ = said;
    return drawn_ = write(said, *face, w, h, paper, menu);
  }

  /// The code of a letter by what is written of it, -1 if it is none; rows from above, the first point in the lowest bit.
  int code(const uint16_t* rows) const {
    int all = 0;
    for (int y = 0; y < 16; ++y) all |= rows[y];
    if (!all) return -1;
    int left = 0;
    while (!(all >> left & 1)) ++left;
    for (int c = 0; c < 128; ++c) {
      bool same = shapes_[c].dots > 0;
      for (int y = 0; y < 16 && same; ++y) same = shapes_[c].row[y] == (uint32_t)rows[y] >> left;
      if (same) return c;
    }
    return -1;
  }

  /// The title of the screen of what is saved, in the middle of 256 x 24 points, four for each one: 0xAABBGGRR, the colour
  /// already as much as its alpha.
  static std::shared_ptr<const Points> title(std::vector<int> codes, uint32_t color, const Face& face, bool spanish) {
    if (codes == spell("Records") || codes == spell("Record")) codes = spell(spanish ? "Partidas guardadas" : "Saved games");
    std::vector<One> said;
    int wide = 0;
    for (const int c : codes) wide += face.wide[c];
    const int from = 128 - wide / 128;
    for (size_t i = 0; i < codes.size(); ++i) said.push_back({codes[i], from + (int)i * kCell, 4, color});
    return write(said, face, 256, 24, false);
  }

  /// Those letters apart, dark all round them, one in each 24 x 28 points: the first line of the game is at the 6, and the pen at the 4.
  static constexpr int kApartW = Face::kW / 4, kApartH = Face::kH / 4;
  static std::shared_ptr<const Points> apart(const std::vector<int>& codes, uint32_t color, const Face& face) {
    std::vector<One> said;
    for (size_t i = 0; i < codes.size(); ++i) said.push_back({codes[i], (int)i * kApartW, Face::kTop / 4, color, ((int)i * kApartW + Face::kLeft / 4) * 64});
    return write(said, face, (int)codes.size() * kApartW, kApartH, false, false, true);
  }

  /// What is written in some lines over a scene, each letter where the game begins its cell; in points of a picture of [w] x [h].
  struct Cell { int code, x, y; };
  static std::shared_ptr<const Points> lines(const std::vector<Cell>& cells, uint32_t color, const Face& face, int w, int h) {
    std::vector<One> said;
    for (const Cell& c : cells) said.push_back({c.code, c.x, c.y, color});
    std::stable_sort(said.begin(), said.end(), [](const One& a, const One& b) { return a.y != b.y ? a.y < b.y : a.cell < b.cell; });
    return write(said, face, w, h, false, false, true);
  }

  /// With the codes of the game.
  static std::vector<int> spell(const char* text) {
    std::vector<int> out;
    for (; *text; ++text) out.push_back(*text >= 'a' && *text <= 'z' ? *text - 'a' + 0x41 : *text >= 'A' && *text <= 'Z' ? *text - 'A' + 0x21 : 0x20);
    return out;
  }

  /// What was read the last time, for the tests: the code of each letter.
  std::vector<int> codes() const {
    std::vector<int> out;
    for (const One& o : last_) out.push_back(o.code);
    return out;
  }

  /// And where each one went: code, sixteenths across, or -1 as the game had it, and points down.
  std::vector<std::array<int, 3>> places() const {
    std::vector<std::array<int, 3>> out;
    for (const One& o : placed_) out.push_back({o.code, o.pen, o.y});
    return out;
  }

 private:
  static constexpr int kEdge = 8, kCell = 12, kLine = 16;
  static constexpr int kText = 8;  // where the lines begin
  struct Shape {
    std::array<uint32_t, 16> row{};
    int left = 0, wide = 0, dots = 0;
    bool small = false, ends = false, cuts = false, names = false;  // a small letter; the end of a sentence; a word cut in two; who speaks
  };
  struct One {
    int code, cell, y;  // of the game: where its cell begins and the top of its line
    uint32_t color;
    int pen = -1;       // where it goes, in sixteenths, if it is not where the game had it
    bool operator==(const One& o) const { return code == o.code && cell == o.cell && y == o.y && color == o.color; }
  };

  // The game in Spanish leaves «Sin dat» where there is nothing saved.
  static void complete(std::vector<One>& said) {
    static const std::vector<int> cut = spell("Sindat");
    for (size_t i = cut.size(); i <= said.size(); ++i) {
      if (i < said.size() && said[i].y == said[i - 1].y) continue;
      bool same = true;
      for (size_t k = 0; k < cut.size() && same; ++k) same = said[i - cut.size() + k].code == cut[k] && said[i - cut.size() + k].y == said[i - 1].y;
      if (!same) continue;
      One o = said[i - 1];
      for (const int c : spell("os")) o.code = c, o.cell += kCell, said.insert(said.begin() + i++, o);
    }
  }

  static bool light(uint32_t c) { return look::bright(c) > 80; }  // what is written: neither its shadow nor the window
  static uint32_t most(const uint32_t* p, int n) {  // half of them and more, if there is one
    uint32_t c = 0;
    int votes = 0;
    for (int i = 0; i < n; ++i) if (!votes) c = p[i], votes = 1; else votes += p[i] == c ? 1 : -1;
    return c;
  }

  void read(uint32_t* p, int line, int w, int h, const std::vector<uint32_t>& behind, std::vector<One>& said) const {
    const auto at = [&](int x, int y) -> uint32_t& { return p[(size_t)y * line + x]; };
    const auto inked = [&](int x, int y) { return x < w && light(at(x, y)); };
    for (int top = kEdge; top + 16 <= h - kEdge + 1; top += 16) {
      std::vector<uint16_t> column(w + 17, 0);
      for (int x = kEdge; x < w - kEdge; ++x) for (int y = 0; y < 16; ++y) if (inked(x, top + y)) column[x] |= (uint16_t)(1 << y);
      for (int x = kEdge; x < w - kEdge;) {
        if (!column[x]) { ++x; continue; }
        int best = -1;
        for (int c = 0; c < 128; ++c) {
          const Shape& s = shapes_[c];
          if (!s.dots || (best >= 0 && s.dots <= shapes_[best].dots)) continue;
          bool same = true;
          for (int k = 0; k < s.wide && same; ++k) {
            uint16_t want = 0;
            for (int y = 0; y < 16; ++y) want |= (uint16_t)((s.row[y] >> k & 1) << y);
            same = column[x + k] == want;
          }
          if (same) best = c;
        }
        if (best < 0) {  // the hand, the mark of the page: they stay as they are, whole
          while (x < w - kEdge && column[x]) ++x;
          continue;
        }
        const Shape& s = shapes_[best];
        uint32_t color = 0;
        for (int y = 0; y < 16 && !color; ++y) if (s.row[y] & 1) color = at(x, top + y);
        said.push_back({best, x - s.left, top, color});
        for (int y = 0; y < 16; ++y) {
          for (int k = 0; k <= s.wide && x + k < w - kEdge; ++k) {
            uint32_t& c = at(x + k, top + y);
            if (k < s.wide || !light(c)) c = behind[top + y];  // with its shadow
          }
        }
        x += s.wide;
      }
    }
  }

  /// The lines of a window one after another. A name stays alone in its own, what can be chosen stays where the hand points at
  /// it, and a new paragraph begins where the game went down without need after a sentence, unless it leaves a line half empty.
  void flow(std::vector<One>& said, const Face& face, int w, const std::vector<int>& coming) {
    struct Word { size_t from, to; int cell, y; };
    std::vector<Word> words;
    for (size_t i = 0; i < said.size(); ++i) {
      const int gap = i && said[i].y == said[i - 1].y ? (said[i].cell - said[i - 1].cell + 2) / kCell - 1 : 99;
      if (gap > 2 && gap < 99) return;  // columns
      if (gap >= 1) words.push_back({i, i, said[i].cell, said[i].y});
      words.back().to = i + 1;
    }
    size_t many = 0;  // before what can be chosen
    while (many < words.size() && (words[many].cell < kText + kCell / 2 || (many && words[many].y == words[many - 1].y))) ++many;
    // What has been decided for a word stays, or it would jump while it is written.
    if (said.size() < before_ || words.empty() || said[0].code != code_) began_.clear();
    before_ = said.size();
    code_ = said.empty() ? -1 : said[0].code;
    const int right = (w - kText) * 64, space = face.wide[0x20];
    std::vector<One> out;
    int pen = 0, y = 0, end = 0;
    for (size_t n = 0; n < many; ++n) {
      const Word& k = words[n];
      const bool first = !n || k.y != words[n - 1].y;  // of its line
      std::vector<int> all;
      for (size_t i = k.from; i < k.to; ++i) all.push_back(said[i].code);
      if (n + 1 == words.size()) {
        const std::vector<int>& left = coming.size() > late_.size() ? coming : late_;
        for (size_t i = 0; i < left.size(); ++i) {
          if (left[i] >= 0) all.push_back(left[i] & 127);
          else if (i + 1 < left.size() && left[i + 1] >= 0 && shapes_[all.back()].cuts && shapes_[left[i + 1] & 127].small) all.pop_back();
          else break;
        }
      } else if (n + 1 < many && words[n + 1].y != k.y && joined(said, words[n + 1].from)) {
        all.pop_back();
        for (size_t i = words[n + 1].from; i < words[n + 1].to; ++i) all.push_back(said[i].code);
      }
      int wide = 0;
      for (const int c : all) wide += face.wide[c];
      int how = 0;  // 0: after the one before; 1: in another line; 2: the rest of the one before
      if (!n) {
        how = 1;
      } else if (first && joined(said, k.from)) {
        how = 2;
      } else if (n < began_.size()) {
        how = began_[n];
      } else {
        const One& last = said[k.from - 1];
        const bool full = pen + space + wide > right, name = first && shapes_[last.code].names && last.color != said[k.from].color;
        const bool free = first && last.cell + kCell * (2 + (int)all.size()) <= w - kText;  // the game had room for it
        const bool gone = first && k.y - words[n - 1].y > kLine;
        how = full || name || gone || (free && shapes_[last.code].ends && pen > right * .6f);
      }
      if (began_.size() <= n) began_.push_back((uint8_t)how);
      if (how == 1) {
        y = n ? std::max(y + kLine, first && k.y - words[n - 1].y > kLine ? k.y - words[n - 1].y - kLine + y + kLine : 0) : k.y;
        pen = kText * 64;
      } else if (how == 2) {
        out.pop_back();
        pen = end;
      } else {
        pen += space;
      }
      for (size_t i = k.from; i < k.to; ++i) {
        One o = said[i];
        o.y = y, o.pen = pen;
        end = pen;
        pen += face.wide[o.code];
        out.push_back(o);
      }
    }
    late_ = coming;
    if (many && y > words[many - 1].y) return;  // never more lines than there were
    if (many < words.size()) out.insert(out.end(), said.begin() + (std::ptrdiff_t)words[many].from, said.end());
    said = std::move(out);
  }
  /// Whether the word that begins at [i], in a new line, is the rest of the one before.
  bool joined(const std::vector<One>& said, size_t i) const {
    return i > 1 && shapes_[said[i - 1].code].cuts && said[i - 1].cell - said[i - 2].cell < kCell + 4 && said[i - 2].y == said[i - 1].y && shapes_[said[i].code].small;
  }

  static std::shared_ptr<const Points> write(const std::vector<One>& said, const Face& face, int w, int h, bool paper, bool menu = false, bool round = false) {
    const int across = w * 4, down = h * 4;
    auto out = std::make_shared<Points>((size_t)across * down, 0);
    std::vector<std::pair<int, int>> pens;
    int pen = 0;
    for (size_t i = 0; i < said.size(); ++i) {
      const One& o = said[i];
      const One* last = i && said[i - 1].y == o.y ? &said[i - 1] : nullptr;
      int gap = last ? (o.cell - last->cell + 2) / kCell - 1 : 99;
      if (menu && last && gap < 1 && last->code >= 0x63 && last->code < 0x6D && o.code < 0x5B) gap = 1;  // the number of each one stands a little apart
      if (gap <= 2) pen += face.wide[last->code] + std::max(gap, 0) * face.wide[0x20];
      else pen = std::max(o.cell, 0) * 64;  // the first, and what stands in a column of its own
      if (o.pen >= 0) pen = o.pen;
      pens.emplace_back(pen / 16, o.y * 4 - Face::kTop);
    }
    const auto put = [&](int dx, int dy, bool shade) {
      for (size_t i = 0; i < said.size(); ++i) {
        const uint8_t* m = face.much.data() + (size_t)said[i].code * Face::kW * Face::kH;
        const uint32_t c = shade ? 0 : said[i].color;
        for (int y = 0; y < Face::kH; ++y) {
          const int oy = pens[i].second + y + dy;
          if (oy < 0 || oy >= down) continue;
          for (int x = 0; x < Face::kW; ++x) {
            const int ox = pens[i].first - Face::kLeft + x + dx;
            const uint32_t a = m[y * Face::kW + x];
            if (!a || ox < 0 || ox >= across) continue;
            uint32_t& to = (*out)[(size_t)oy * across + ox];
            const uint32_t left = 255 - a;
            const auto one = [&](uint32_t is, int s) { return (is * a + (to >> s & 255) * left) / 255 << s; };
            to = one(c >> 16 & 255, 0) | one(c >> 8 & 255, 8) | one(c & 255, 16) | one(255, 24);
          }
        }
      }
    };
    if (round) {
      for (int dy = -3; dy <= 3; ++dy) for (int dx = -3; dx <= 3; ++dx) if (dx * dx + dy * dy <= 10) put(dx, dy, true);
    } else if (!paper) {
      for (int d = 1; d <= 3; ++d) put(d, d, true);
    }
    put(0, 0, false);
    return out;
  }

  std::array<Shape, 128> shapes_{};
  std::vector<One> last_, placed_;
  std::shared_ptr<const Face> face_;
  std::shared_ptr<const Points> drawn_;
  bool paper_ = false, menu_ = false;
  int w_ = 0, h_ = 0;
  std::vector<uint8_t> began_;  // for each word, whether it begins a line
  std::vector<int> late_;       // what was to come a picture before: what is seen may be that
  size_t before_ = 0;
  int code_ = -1;
};

}  // namespace ark
