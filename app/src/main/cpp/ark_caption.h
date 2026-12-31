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
  /// Each one comes down as in the game, but to where its word wants it and not to a cell: for that one has to know the
  /// whole [place] from the first letter on. [here]: where the 256 columns begin in the picture.
  void draw(std::vector<ark_light::Hit>& hits, const ark_wide::Caption& c, const std::string& place, int here, const Rom& rom, const Type& type, const std::shared_ptr<const Face>& face) {
    constexpr int kCell = 12, kMost = ark_wide::Caption::kMost;
    std::vector<std::string> name;  // letter by letter
    for (const char b : place) {
      if ((b & 0xC0) == 0x80 && !name.empty()) name.back() += b;
      else name.push_back(std::string(1, b));
    }
    int code[kMost];
    bool same = (int)name.size() <= kMost;
    for (int i = 0; i < c.count; ++i) {
      code[i] = type.code(c.all[i].is);
      same &= c.all[i].which < (int)name.size() && name[c.all[i].which] == rom.letter((uint8_t)code[i]);
    }
    std::vector<float> goes(kMost, 0);  // how far from where the game leaves it
    if (same) {
      std::vector<float> pen{0};
      for (const auto& l : name) {
        int is = 0x20;
        for (int k = 0x21; k < 128 && l != " "; ++k) if (l == rom.letter((uint8_t)k)) { is = k; break; }
        pen.push_back(pen.back() + face->wide[is] / 64.f + 1);
      }
      for (size_t i = 0; i < name.size(); ++i) goes[i] = pen[i] - (pen.back() - 1) / 2 - ((float)i - name.size() / 2.f) * kCell;
    } else {
      for (int i = 0; i < c.count; ++i) goes[c.all[i].which] = (kCell - face->wide[code[i]] / 64.f) / 2;
    }
    std::vector<int> codes(code, code + c.count);
    if (!drawn_ || codes != last_ || color_ != c.all[0].color || face != face_) {
      auto o = std::make_shared<ark_light::Over>();
      o->w = c.count * Type::kApartW, o->h = Type::kApartH;
      o->points = *Type::apart(codes, (c.all[0].color & 0xff) << 16 | (c.all[0].color & 0xff00) | (c.all[0].color >> 16 & 0xff), *face);
      drawn_ = o, last_ = codes, color_ = c.all[0].color, face_ = face;
    }
    for (int i = 0; i < c.count; ++i) {
      const auto& l = c.all[i];
      ark_light::Hit one;
      one.ten = drawn_, one.what = i, one.many = c.count, one.left = Face::kLeft / 4, one.top = Face::kTop / 4;
      one.x = l.x + here + goes[l.which], one.y = (float)l.y;
      one.vx = (float)l.vx, one.vy = (float)l.vy, one.wx = (float)l.wx, one.wy = (float)l.wy;
      hits.push_back(one);
    }
  }

 private:
  std::shared_ptr<const ark_light::Over> drawn_;
  std::vector<int> last_;
  uint32_t color_ = 0;
  std::shared_ptr<const Face> face_;
};

}  // namespace ark
