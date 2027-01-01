// The name of a place when one gets there, with the letters that have been chosen for what is said. In the game they are sprites
// that come down one by one: wide/wide.h finds them and leaves them out of the picture.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "ark_rom.h"
#include "ark_type.h"
#include "light/moment.h"
#include "wide/wide.h"

namespace ark {

class Caption {
 public:
  /// Each one comes down as in the game, but to where its word wants it and not to a cell. All go the way of the first one,
  /// so that a name can have more letters than the eight of the game. [cut]: the name as the game has it; [name]: as it is to
  /// be written. [here]: where the 256 columns begin in the picture.
  void draw(std::vector<ark_light::Hit>& hits, const ark_wide::Caption& c, const std::string& cut, const std::string& name, int here, const Rom& rom, const Type& type, const std::shared_ptr<const Face>& face) {
    if (c.count) {
      const std::vector<std::string> all = letters(cut);
      std::vector<std::string> was;  // a space has no sprite
      for (const auto& l : all) if (l != " ") was.push_back(l);
      bool same = true;  // or it is not that name what is there
      for (int i = 0; i < c.count; ++i) same &= c.all[i].which < (int)was.size() && was[c.all[i].which] == rom.letter((uint8_t)type.code(c.all[i].is));
      if (!same) return apart(hits, c, here, type, face);
      if (name != name_) {
        name_ = name;
        codes_.clear();
        for (const auto& l : letters(name)) {
          int is = 0x20;
          for (int k = 0x21; k < 128 && l != " "; ++k) if (l == rom.letter((uint8_t)k)) { is = k; break; }
          codes_.push_back(is);
        }
      }
      first_ = 128 - (int)all.size() * kCell / 2;
      color_ = c.all[0].color;
    }
    if (codes_.empty()) return;
    std::vector<float> pen{0};
    for (const int k : codes_) pen.push_back(pen.back() + face->wide[k] / 64.f + 1);
    const float from = 128 - (pen.back() - 1) / 2;
    std::shared_ptr<const ark_light::Over> drawn;
    for (int i = 0; i < (int)codes_.size() && i * ark_wide::Caption::kAfter + 2 < ark_wide::Caption::kTrail; ++i) {
      const auto &is = c.ago(i * ark_wide::Caption::kAfter), &a = c.ago(i * ark_wide::Caption::kAfter + 1), &b = c.ago(i * ark_wide::Caption::kAfter + 2);
      if (!is.there || codes_[i] == 0x20) continue;
      if (!drawn) drawn = row(codes_, color_, face);
      ark_light::Hit one = letter(drawn, i, (int)codes_.size());
      one.x = here + from + pen[i] + (is.x - first_), one.y = (float)is.y;
      if (a.there) one.vx = (float)(is.x - a.x), one.vy = (float)(is.y - a.y);
      if (a.there && b.there) one.wx = (float)(a.x - b.x), one.wy = (float)(a.y - b.y);
      hits.push_back(one);
    }
  }

  /// Those that fly alone over a scene, as the names of who made the game: each one goes as in the game, and when they get to
  /// their places the words are whole.
  void flying(std::vector<ark_light::Hit>& hits, const ark_wide::Loose& c, int here, const Rom& rom, const Type& type, const std::shared_ptr<const Face>& face) {
    static const char* const kSaid[] = {"Trabajo Creativo", "Quintet Co.,Ltd.", "Direc. Artística", "Kamui Fujiwara", "Publicado por", "ENIX CORP.", "Creative Work", "Art Direction", "Licensed to", "NINTENDO"};
    std::vector<int> codes, of;
    std::string now;
    for (int i = 0; i < c.count; ++i) {
      if (c.all[i].kind != ark_wide::Loose::kFlies) continue;
      codes.push_back(type.code(c.all[i].is)), of.push_back(i);
      now += rom.letter((uint8_t)codes.back());
    }
    if (codes.empty()) { line_.clear(); return; }
    // Which line it is: those that are out of the screen are missing at its beginning or at its end.
    std::vector<float> off(codes.size(), 0);
    const auto bare = [](const std::string& s) { std::string o; for (const char k : s) if (k != ' ') o += k; return o; };
    if (line_.empty() || bare(line_).find(now) == std::string::npos) {
      line_.clear();
      for (const char* s : kSaid) if (const auto at = bare(s).find(now); at != std::string::npos && (at == 0 || codes.size() > 3)) { line_ = s; break; }
    }
    if (!line_.empty()) {
      const auto all = letters(line_);
      const std::string whole = bare(line_);
      size_t first = letters(whole.substr(0, whole.find(now))).size();
      std::vector<float> pen;
      std::vector<int> cell;
      float x = 0;
      for (size_t i = 0; i < all.size(); ++i) {
        int is = 0x20;
        for (int k = 0x21; k < 128 && all[i] != " "; ++k) if (all[i] == rom.letter((uint8_t)k)) { is = k; break; }
        if (is != 0x20) pen.push_back(x), cell.push_back((int)i);
        x += face->wide[is] / 64.f + (is == 0x20 ? 0 : .6f);
      }
      const float middle = (all.size() * kCell - x) / 2;
      for (size_t i = 0; i < codes.size() && first + i < pen.size(); ++i) off[i] = middle + pen[first + i] - cell[first + i] * kCell;
    }
    const auto drawn = row(codes, c.all[of[0]].color, face);
    for (size_t i = 0; i < codes.size(); ++i) {
      const auto& l = c.all[of[i]];
      ark_light::Hit one = letter(drawn, (int)i, (int)codes.size());
      one.x = l.x + here + (line_.empty() ? (kCell - face->wide[codes[i]] / 64.f) / 2 : off[i]), one.y = (float)l.y;
      one.vx = (float)l.vx, one.vy = (float)l.vy, one.wx = (float)l.wx, one.wy = (float)l.wy;
      hits.push_back(one);
    }
  }

 private:
  static constexpr int kCell = 12;

  static std::vector<std::string> letters(const std::string& s) {
    std::vector<std::string> out;
    for (const char b : s) {
      if ((b & 0xC0) == 0x80 && !out.empty()) out.back() += b;
      else out.push_back(std::string(1, b));
    }
    return out;
  }

  std::shared_ptr<const ark_light::Over> row(const std::vector<int>& codes, uint32_t color, const std::shared_ptr<const Face>& face) {
    if (drawn_ && codes == last_ && color == drawnColor_ && face == face_) return drawn_;
    auto o = std::make_shared<ark_light::Over>();
    o->w = (int)codes.size() * Type::kApartW, o->h = Type::kApartH;
    o->points = *Type::apart(codes, (color & 0xff) << 16 | (color & 0xff00) | (color >> 16 & 0xff), *face);
    last_ = codes, drawnColor_ = color, face_ = face;
    return drawn_ = o;
  }

  static ark_light::Hit letter(const std::shared_ptr<const ark_light::Over>& row, int which, int many) {
    ark_light::Hit one;
    one.ten = row, one.what = which, one.many = many, one.left = Face::kLeft / 4, one.top = Face::kTop / 4;
    return one;
  }

  /// Each letter where the game has it, in the middle of its cell.
  void apart(std::vector<ark_light::Hit>& hits, const ark_wide::Caption& c, int here, const Type& type, const std::shared_ptr<const Face>& face) {
    std::vector<int> codes;
    for (int i = 0; i < c.count; ++i) codes.push_back(type.code(c.all[i].is));
    const auto drawn = row(codes, c.all[0].color, face);
    for (int i = 0; i < c.count; ++i) {
      const auto& l = c.all[i];
      ark_light::Hit one = letter(drawn, i, c.count);
      one.x = l.x + here + (kCell - face->wide[codes[i]] / 64.f) / 2, one.y = (float)l.y;
      one.vx = (float)l.vx, one.vy = (float)l.vy, one.wx = (float)l.wx, one.wy = (float)l.wy;
      hits.push_back(one);
    }
  }

  std::string name_, line_;
  std::vector<int> codes_, last_;
  int first_ = 0;  // where the first one stays in the game
  uint32_t color_ = 0, drawnColor_ = 0;
  std::shared_ptr<const ark_light::Over> drawn_;
  std::shared_ptr<const Face> face_;
};

}  // namespace ark
