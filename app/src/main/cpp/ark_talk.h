// What is said in the game, as it is being written on the screen. It follows the place where the game is reading, frame by
// frame, and reads the same: so there are no words that were not seen, nor any way to spoil what is to come. No Android here.
#pragma once

#include <deque>
#include <string>
#include <vector>

#include "ark_game.h"

namespace ark {

class Talk {
 public:
  struct Line {
    int number = 0;  // grows with each one said
    int map = 0;
    std::string place, who, text;  // who, if the game says it
  };

  /// After each frame of the game.
  void after(const Rom& rom, const uint8_t* w) {
    if (!rom.ok()) return;
    const Game g(rom, w);
    const Spot now = spot(g);
    if (now.bank < 0x80 || now.bank == 0xFF || !g.playing()) {  // $FF: it waits for an answer
      if (open_ && (!now.bank || now.bank == 0xFF)) {  // the last letters, written in the same frame
        std::string more;
        int steps = 0;
        while (steps < kMost && step(rom, g, at_, more)) ++steps;
        if (steps < kMost) text_ += more;
      }
      return finish();
    }
    if (!open_) {
      begin(rom, g, now);
    } else if (!(now == at_)) {
      std::string more;
      Spot p = at_;
      int steps = 0;
      while (steps < kMost && !(p == now) && step(rom, g, p, more)) ++steps;
      if (p == now) {
        text_ += more;
      } else {  // another text
        if (steps < kMost) text_ += more;  // the last letters of the one before
        finish();
        begin(rom, g, now);
      }
      at_ = now;
    }
  }

  /// What is to come of the word that is being written, with the codes of the game and [kNext] where its line ends: to know
  /// whether it will fit. After [after].
  static constexpr int kNext = -1;
  static std::vector<int> coming(const Rom& rom, const uint8_t* w) {
    std::vector<int> out;
    if (!rom.ok()) return out;
    const Game g(rom, w);
    Spot p = spot(g);
    if (p.bank < 0x80 || p.bank == 0xFF || !g.playing()) return out;
    std::string more;
    for (int steps = 0, lines = 0; steps < 80 && out.size() < 40; ++steps) {
      const int c = p.at < 0x2000 ? g.byte(p.at) : (int)rom.at((uint32_t)(p.bank << 16 | p.at));
      if (c == 0x20) break;
      more.clear();
      if (!step(rom, g, p, more)) break;
      if (c < 0x80) {
        out.push_back(c);
        continue;
      }
      for (const char m : more) {
        if (m == ' ') return out;
        if (m == kLine && ++lines > 1) return out;
        if (m == kLine) out.push_back(kNext);
        else if (m >= '0' && m <= '9') out.push_back(m - '0' + 0x63);
      }
    }
    return out;
  }

  /// Another moment of the game has come: what was half said is not said.
  void forget() {
    open_ = false;
    text_.clear();
  }

  /// The new ones, which are no longer here.
  std::vector<Line> take() {
    std::vector<Line> out(said_.begin(), said_.end());
    said_.clear();
    return out;
  }

 private:
  static constexpr int kMost = 600;  // letters and codes in a frame: some windows are written at once
  static constexpr int kDeep = 8;    // texts inside texts
  static constexpr size_t kKept = 64;
  static constexpr int kBook = 0x0F;  // where the game is saved
  static constexpr char kWho = 1, kSays = 2, kLine = 3;

  struct Spot {
    int bank = 0, at = 0;
    std::vector<uint32_t> back;
    bool operator==(const Spot& o) const { return bank == o.bank && at == o.at && back.size() == o.back.size(); }
  };

  static Spot spot(const Game& g) {
    Spot s;
    s.bank = g.byte(0xDC2);
    s.at = g.word(0xDC0);
    const int deep = std::min(g.word(0xDC4), kDeep);
    for (int i = 0; i < deep; ++i) s.back.push_back(g.word(0x100 + 3 * i) | g.byte(0x102 + 3 * i) << 16);
    return s;
  }

  void begin(const Rom& rom, const Game& g, const Spot& now) {
    open_ = true;
    text_.clear();
    at_ = now;
    map_ = g.map();
    place_ = g.world() ? std::string() : g.place();
    // The first letter may be written in the same frame.
    const auto before = [&](int n) { return (int)rom.at((uint32_t)(now.bank << 16 | ((now.at - n) & 0xFFFF))); };
    const int c = before(1), code = before(2);
    if (now.at > 0x8002 && c > 0x20 && c < 0x80 && !(code >= 0xC2 && code <= 0xCE) && code != 0xD2 && code < 0xD8) text_ = rom.letter((uint8_t)c);
  }

  void finish() {
    if (!open_) return;
    open_ = false;
    // Each one who speaks in it, with what it says.
    std::string who, said;
    size_t from = 0;
    while (from <= text_.size()) {
      const size_t to = std::min(text_.find(kWho, from), text_.size());
      std::string part = text_.substr(from, to - from);
      from = to + 1;
      const size_t name = part.find(kSays);
      if (name != std::string::npos && name > 1 && part.find_last_not_of(' ', name - 1) == part.rfind(':', name - 1)) {  // not only a word in another colour
        add(who, clean(said));
        said.clear();
        who = clean(part.substr(0, name));
        while (!who.empty() && (who.back() == ':' || who.back() == ' ')) who.pop_back();
        part = part.substr(name);
      }
      said += part;
    }
    add(who, clean(said));
    text_.clear();
  }

  void add(const std::string& who, const std::string& text) {
    if (map_ == kBook || text.find(' ') == std::string::npos) return;  // a price, a yes: not a sentence
    said_.push_back({++number_, map_, place_, who, text});
    if (said_.size() > kKept) said_.pop_front();
  }

  /// Where the last lines are what can be answered: they begin with a gap for the hand that points at them.
  static size_t choices(const std::string& s) {
    size_t end = s.size(), at = s.size();
    for (int n = 0; at > 0;) {
      const size_t line = s.rfind(kLine, at - 1);
      if (line == std::string::npos || line + 1 >= s.size()) break;
      if (s[line + 1] != ' ') {
        if (line + 1 != at) break;  // an empty one is neither
      } else if (++n > 1) {
        end = line;
      }
      at = line;
    }
    return end;
  }

  /// Without what is there to choose, and with the words that were cut at the end of a line whole again.
  static std::string clean(const std::string& s) {
    std::string out;
    for (size_t i = 0, end = choices(s); i < end; ++i) {
      const char c = s[i];
      if (c == kWho || c == kSays) continue;
      if (c != kLine) {
        out += c;
      } else if (out.size() > 1 && out.back() == '-' && out[out.size() - 2] != ' ') {
        if (i + 1 < s.size() && s[i + 1] >= 'a' && s[i + 1] <= 'z') out.pop_back();
      } else {
        out += ' ';
      }
    }
    return Rom::trimmed(out);
  }

  /// One letter or one code, as the game does it. False where it would not go on.
  static bool step(const Rom& rom, const Game& g, Spot& p, std::string& out) {
    const auto rom8 = [&](int n) {
      const int a = (p.at + n) & 0xFFFF;
      return a < 0x2000 ? g.byte(a) : (int)rom.at((uint32_t)(p.bank << 16 | a));  // the hero's name is in the memory: it can be another
    };
    const auto rom16 = [&](int n) { return rom8(n) | rom8(n + 1) << 8; };
    const auto number = [&](long v) { out += std::to_string(v); };
    const auto call = [&](int size, int bank, int at) {
      if (p.back.size() >= kDeep) return false;
      p.back.push_back((uint32_t)(p.bank << 16 | ((p.at + size) & 0xFFFF)));
      p.bank = bank;
      p.at = at;
      return true;
    };
    const auto listed = [&](int size, uint32_t table, int n) { return call(size, (int)((table >> 16 & 0x3F) | 0x80), rom.word(table + 2 * n)); };
    const int c = rom8(0);
    int size = 1;
    if (c < 0x80) {
      out += rom.letter((uint8_t)c);
    } else if (c < 0xC0) {
      size = 2;  // a Japanese letter: none is left
    } else {
      switch (c) {
        case 0xC2: size = 5; break;
        case 0xC3: size = 3; break;
        case 0xC4: case 0xC5: case 0xC6: case 0xC7: case 0xC8: case 0xD9: size = 2; break;
        case 0xDC: out += kSays; break;
        case 0xC9: size = 2, out += ' '; break;
        case 0xCA: size = 4, out += kWho; break;  // another colour: a name comes
        case 0xCB: p.at = rom16(1); return true;
        case 0xCC: return call(4, rom8(3), rom16(1));
        case 0xCD: size = 3, number(ram(g, rom16(1), 2)); break;
        case 0xDE: {
          const int n = ram(g, rom16(1), 2);
          if (n >= 2) number(n);
          size = 3;
          break;
        }
        case 0xD8: {
          const int from = rom16(1), a = from & 0x7FFF;
          if (a + 4 < 0x2000) number((long)g.bcd(a, from & 0x8000 ? 3 : 2));
          size = 3;
          break;
        }
        case 0xCE: {
          const int table = rom16(3);
          p.back.size() < kDeep ? p.back.push_back((uint32_t)(p.bank << 16 | ((p.at + 5) & 0xFFFF))) : void();
          p.at = rom.word((uint32_t)(p.bank << 16 | ((table + 2 * (ram(g, rom16(1), 1))) & 0xFFFF)));
          return true;
        }
        case 0xCF: case 0xC0: case 0xD5: case 0xD6: out += kLine; break;
        case 0xD2: return listed(2, rom.tables().phrases, rom8(1));
        case 0xE4: case 0xE5: return listed(2, rom.tables().words[0], rom8(1));
        case 0xE6: return listed(2, rom.tables().words[1], rom8(1));
        case 0xE3: {
          for (int i = 0; i < 6; ++i) {
            if (g.word(0x634 + 2 * i) == rom16(1)) return listed(3, rom.tables().hands, i);
          }
          size = 3;
          break;
        }
        case 0xD3: case 0xD4: {
          if (c == 0xD3) out += ' ';
          if (p.back.empty()) return false;
          p.bank = (int)(p.back.back() >> 16);
          p.at = (int)(p.back.back() & 0xFFFF);
          p.back.pop_back();
          return true;
        }
        default:
          if (c > 0xE6 || (c > 0xDF && c < 0xE3)) return false;
          if (c == 0xD7) out += ' ';
      }
    }
    p.at = (p.at + size) & 0xFFFF;
    return true;
  }

  static int ram(const Game& g, int a, int bytes) { return a + bytes > 0x2000 ? 0 : bytes == 1 ? g.byte(a) : g.word(a); }

  bool open_ = false;
  Spot at_;
  std::string text_, place_;
  int map_ = 0, number_ = 0;
  std::deque<Line> said_;
};

}  // namespace ark
