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
  std::shared_ptr<const Points> dress(uint32_t* p, int line, int w, int h, bool plain, const Dye& how, const std::shared_ptr<const Face>& face, bool menu = false, const std::vector<int>* coming = nullptr, float bright = 1) {
    if (bright <= 0) return nullptr;
    // While all goes dark it is read as if it were not, and then it is as dark as the rest.
    const auto times = [](uint32_t c, float much) {
      uint32_t out = c & 0xFF000000;
      for (int k = 0; k < 24; k += 8) out |= std::min((uint32_t)std::lround((c >> k & 255) * much), 255u) << k;
      return out;
    };
    const auto all = [&](float much) { for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) p[(size_t)y * line + x] = times(p[(size_t)y * line + x], much); };
    if (bright < 1) all(1 / bright);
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
    More more;
    if (face) read(p, line, w, h, behind, said, plain || menu ? nullptr : &more, plain);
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
    if (more.fold > 0) more.color = dye(more.color);
    if (bright < 1) {
      all(bright);
      for (One& o : said) o.color = times(o.color, bright);
      more.color = times(more.color, bright);
    }
    if (!face) return nullptr;
    if (drawn_ && said == last_ && more == more_ && face == face_ && paper == paper_ && menu == menu_ && w == w_ && h == h_) return drawn_;
    last_ = said, more_ = more, face_ = face, paper_ = paper, menu_ = menu, w_ = w, h_ = h;
    if (coming && !plain && !menu) flow(said, *face, w, h, *coming);
    else began_.clear();
    placed_ = said;
    const auto out = write(said, *face, w, h, paper, menu);
    if (more.fold > 0) leaf(*out, w, h, more.color, more.fold);
    return drawn_ = out;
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

  /// A whole screen of [w] x [h] with words and letters, each in its own place and with its own colour (0xRRGGBB): [x] is its
  /// middle. Under 0 they are signs: to take the last letter away, and to finish.
  enum { kBack = -1, kDone = -2 };
  struct Put { std::vector<int> codes; float x; int y; uint32_t color; };
  static std::shared_ptr<const Points> screen(const std::vector<Put>& all, const Face& face, int h, int w = 256) {
    std::vector<One> said;
    for (const Put& p : all) {
      if (!p.codes.empty() && p.codes[0] < 0) continue;
      int wide = 0;
      for (const int c : p.codes) wide += face.wide[c];
      int pen = (int)std::lround(p.x * 64) - wide / 2;
      for (const int c : p.codes) said.push_back({c, pen / 64, p.y, p.color, pen}), pen += face.wide[c];
    }
    auto out = std::make_shared<Points>(*write(said, face, w, h, false));
    for (const Put& p : all) {
      static constexpr float kArrow[][4] = {{1.5f, 8.5f, 12.5f, 8.5f}, {1.5f, 8.5f, 6, 4.5f}, {1.5f, 8.5f, 6, 12.5f}}, kTick[][4] = {{2, 9, 5.5f, 12.5f}, {5.5f, 12.5f, 12.5f, 4}};
      if (p.codes.empty() || p.codes[0] >= 0) continue;
      if (p.codes[0] == kBack) stroke(*out, w, h, kArrow, 3, p.x - 7, (float)p.y, p.color);
      else stroke(*out, w, h, kTick, 2, p.x - 7, (float)p.y, p.color);
    }
    return out;
  }

  /// Words of less size than the rest, each one with its middle there, both ways: made large first.
  static Points small(std::vector<Put> all, const Face& face, int w, int h, float much = .7f) {
    for (Put& p : all) p.x /= much, p.y = (int)std::lround(p.y / much - 8);
    const int lw = (int)(w / much) + 1, lh = (int)(h / much) + 1;
    const auto large = screen(all, face, lh, lw);
    Points out((size_t)w * h * 16);
    const float more = 1 / much;
    for (int y = 0; y < h * 4; ++y) for (int x = 0; x < w * 4; ++x) {
      float sum[4] = {};
      const float x0 = x / much, y0 = y / much;
      for (int qy = (int)y0; qy < std::min(y0 + more, lh * 4.f); ++qy) for (int qx = (int)x0; qx < std::min(x0 + more, lw * 4.f); ++qx) {
        const uint32_t v = (*large)[(size_t)qy * lw * 4 + qx];
        if (!v) continue;
        const float k = (std::min(x0 + more, qx + 1.f) - std::max(x0, (float)qx)) * (std::min(y0 + more, qy + 1.f) - std::max(y0, (float)qy)) / (more * more);
        for (int n = 0; n < 4; ++n) sum[n] += k * (v >> 8 * n & 255);
      }
      for (int n = 0; n < 4; ++n) out[(size_t)y * w * 4 + x] |= std::min((uint32_t)std::lround(sum[n]), 255u) << 8 * n;
    }
    return out;
  }

  /// With the codes of the game.
  static std::vector<int> spell(const char* text) {
    std::vector<int> out;
    for (; *text; ++text) out.push_back(*text >= 'a' && *text <= 'z' ? *text - 'a' + 0x41 : *text >= 'A' && *text <= 'Z' ? *text - 'A' + 0x21 : *text >= '0' && *text <= '9' ? *text - '0' + 0x63 : *text == '/' ? 0x7D : 0x20);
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

  struct More {  // the leaf that says there is more: how much of it is folded, 0 if there is none
    float fold = 0;
    uint32_t color = 0;
    bool operator==(const More& o) const { return fold == o.fold && color == o.color; }
  };

  // The leaf of the game, whose corner turns in four drawings: the others lack some points of the first.
  static float page(const std::vector<uint16_t>& column, int x, int w) {
    static constexpr uint16_t kTop[6] = {0xFF, 0x1C7, 0x1FF, 0x1A1, 0x1FF, 0x1CB};
    if (x + 9 > w) return 0;
    uint16_t all = 0;
    int dots = 0, from = 0;
    for (int k = 0; k < 9; ++k) all |= column[x + k], dots += __builtin_popcount(column[x + k]);
    if (!all || dots < 60) return 0;
    while (!(all >> from & 1)) ++from;
    for (int y = 0; y < 6; ++y) for (int k = 0; k < 9; ++k) if ((column[x + k] >> (from + y) & 1) != (kTop[y] >> k & 1)) return 0;
    return std::clamp(3.6f + (80 - dots) * .4f, 3.6f, 6.6f);
  }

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

  void read(uint32_t* p, int line, int w, int h, const std::vector<uint32_t>& behind, std::vector<One>& said, More* more, bool plain) const {
    const int end = plain ? w : w - kEdge;  // without a frame, the last letter may be where it would be
    const auto at = [&](int x, int y) -> uint32_t& { return p[(size_t)y * line + x]; };
    const auto inked = [&](int x, int y) { return x < w && light(at(x, y)); };
    for (int top = kEdge; top + 16 <= h - kEdge + 1; top += 16) {
      std::vector<uint16_t> column(w + 17, 0);
      for (int x = kEdge; x < end; ++x) for (int y = 0; y < 16; ++y) if (inked(x, top + y)) column[x] |= (uint16_t)(1 << y);
      for (int x = kEdge; x < end;) {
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
        if (const float fold = best < 0 && more ? page(column, x, w) : 0; fold > 0) {
          more->fold = fold;
          for (int y = 0; y < 16 && !more->color; ++y) if (light(at(x, top + y))) more->color = at(x, top + y);
          for (int y = 0; y < 16; ++y) for (int k = 0; k < 11 && x + k < end; ++k) at(x + k, top + y) = behind[top + y];
          x += 11;
          continue;
        }
        if (best < 0) {  // the hand, the mark of the page: they stay as they are, whole
          while (x < end && column[x]) ++x;
          continue;
        }
        const Shape& s = shapes_[best];
        uint32_t color = 0;
        for (int y = 0; y < 16 && !color; ++y) if (s.row[y] & 1) color = at(x, top + y);
        said.push_back({best, x - s.left, top, color});
        for (int y = 0; y < 16; ++y) {
          for (int k = 0; k <= s.wide && x + k < end; ++k) {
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
  void flow(std::vector<One>& said, const Face& face, int w, int h, const std::vector<int>& coming) {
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
      const bool full = n && pen + space + wide > (y + 2 * kLine > h - kEdge ? right - 18 * 64 : right);
      if (!n) {
        how = 1;
      } else if (first && joined(said, k.from)) {
        how = 2;
      } else if (n < began_.size()) {
        how = began_[n];
        if (!how && full) how = began_[n] = 1;  // it has gone on growing: never cut
      } else {
        const One& last = said[k.from - 1];
        const bool name = first && shapes_[last.code].names && last.color != said[k.from].color;
        const bool free = first && last.cell + kCell * (2 + (int)all.size()) <= w - kText;  // the game had room for it
        const bool gone = first && k.y - words[n - 1].y > kLine;
        const bool item = free && !shapes_[said[k.from].code].small && ((last.code >= 0x63 && last.code <= 0x6C) || last.cell < w * .4f);  // a list
        how = full || name || gone || item || (free && shapes_[last.code].ends && pen > right * .6f);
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

  /// Lines of some points of width with round ends, dark below; in points of the console from ([x0], [y0]).
  static void stroke(Points& out, int w, int h, const float (*lines)[4], int many, float x0, float y0, uint32_t color, float thick = .95f, float dark = .75f) {
    const auto far = [&](float x, float y) {
      float least = 99;
      for (int i = 0; i < many; ++i) {
        const float *l = lines[i], dx = l[2] - l[0], dy = l[3] - l[1], t = std::clamp(((x - l[0]) * dx + (y - l[1]) * dy) / std::max(dx * dx + dy * dy, 1e-6f), 0.f, 1.f);
        least = std::min(least, std::hypot(x - l[0] - t * dx, y - l[1] - t * dy));
      }
      return least;
    };
    for (int pass = 0; pass < 2; ++pass) {
      const float away = pass ? 0 : dark;
      for (int y = std::max((int)(y0 * 4) - 8, 0); y < std::min((int)(y0 * 4) + 80, h * 4); ++y) {
        for (int x = std::max((int)(x0 * 4) - 8, 0); x < std::min((int)(x0 * 4) + 80, w * 4); ++x) {
          const float a = std::clamp((thick - far((x + .5f) / 4 - x0 - away, (y + .5f) / 4 - y0 - away)) * 4 + .5f, 0.f, 1.f);
          if (a > 0) blend(out[(size_t)y * w * 4 + x], pass ? color : 0, a);
        }
      }
    }
  }
  static void blend(uint32_t& to, uint32_t rgb, float a) {
    const auto one = [&](uint32_t is, int s) { return (uint32_t)std::lround(is * a + (to >> s & 255) * (1 - a)) << s; };
    to = one(rgb >> 16 & 255, 0) | one(rgb >> 8 & 255, 8) | one(rgb & 255, 16) | one(255, 24);
  }

  /// The leaf that says there is more, always in the corner of its window; its own corner goes up and down.
  static void leaf(Points& out, int w, int h, uint32_t color, float fold) {
    const float x0 = w - 23.f, y0 = h - 24.f;
    constexpr float W = 12, H = 15;
    for (int y = (int)(y0 * 4) - 4; y < h * 4; ++y) {
      for (int x = (int)(x0 * 4) - 4; x < w * 4; ++x) {
        const float px = (x + .5f) / 4 - x0, py = (y + .5f) / 4 - y0;
        const auto sheet = [&](float qx, float qy) {  // how far inside of it, without its corner
          const float r = 1.2f, dx = std::max({r - qx, qx - W + r, 0.f}), dy = std::max({r - qy, qy - H + r, 0.f});
          return std::min(r - std::hypot(dx, dy), (W + H - fold - qx - qy) * .7071f);
        };
        const auto much = [](float d) { return std::clamp(d * 4 + .5f, 0.f, 1.f); };
        uint32_t& c = out[(size_t)y * w * 4 + x];
        if (const float a = much(sheet(px - .8f, py - .8f)); a > 0) blend(c, 0, a * .8f);
        const float a = much(sheet(px, py));
        if (a > 0) blend(c, color, a);
        for (int i = 0; i < 4; ++i) {  // what is written in it
          const float ly = 3 + i * 2.9f, to = i == 3 ? 5.5f : i == 1 ? 8.5f : 9.5f;
          const float d = .5f - std::hypot(px - std::clamp(px, 2.6f, to), py - ly);
          if (const float b = much(d) * a; b > 0) blend(c, look::mix(color, 0, .72f), b);
        }
        // The corner, folded over the sheet.
        const float qx = px - (W - fold), qy = py - (H - fold), in = std::min({qx, qy, (fold - qx - qy) * .7071f});
        if (const float b = much(in); b > 0) blend(c, look::mix(color, 0, .38f), b);
      }
    }
  }

  static std::shared_ptr<Points> write(const std::vector<One>& said, const Face& face, int w, int h, bool paper, bool menu = false, bool round = false) {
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
  More more_;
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
