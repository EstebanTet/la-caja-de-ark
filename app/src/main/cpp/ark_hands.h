// What the panel does in the game: use a thing, put it on, throw it away, cast a spell. It goes by the game's own ways
// (its button X, the script that its own menu starts), so what happens is what the game says. No Android here.
#pragma once

#include "ark_game.h"

namespace ark {

enum class Deed { kUse, kWear, kThrow, kCast };
enum Answer { kDone = 0, kNotNow = 1, kUseless = 2, kNotHere = 3, kLast = 4, kImportant = 5 };

/// Attack or defence, and what a weapon or an armour adds to who wears it.
struct Worth {
  int value = 0, life = 0, strength = 0, defence = 0, luck = 0, elements = 0;
};

inline Worth worthOf(const Rom& rom, int id) {
  if (id < 0x80 || id >= 0xC0) return {};
  const uint32_t row = rom.tables().equipment + (id - 0x80) * 4;
  const int w = rom.word(row);
  Worth out;
  out.value = w & 0x3FF;
  out.elements = rom.word(row + 2);
  if (w & 0x8000) {
    const uint32_t b = rom.tables().bonus + (w >> 10 & 31) * 4;
    out.life = (int8_t)rom.at(b);
    out.strength = (int8_t)rom.at(b + 1);
    out.defence = (int8_t)rom.at(b + 2);
    out.luck = (int8_t)rom.at(b + 3);
  }
  return out;
}

/// The game keeps those of the story.
inline bool important(const Rom& rom, int id) {
  const uint32_t t = rom.tables().descriptions;
  return rom.at((t & 0xFF0000) | (uint16_t)(rom.word(t + 2 * (id & 0xFF)) - 1)) != 0;
}

/// Fields split by tabs: 1 if it cannot be thrown away, attack or defence, life, strength, defence and luck that it adds, and its text.
inline std::string describe(const Rom& rom, int id) {
  if (!rom.ok() || id < 1 || id >= 0xC0) return {};
  const uint32_t t = rom.tables().descriptions;
  const Worth w = worthOf(rom, id);
  std::string out = important(rom, id) ? "1" : "0";
  for (int v : {w.value, w.life, w.strength, w.defence, w.luck}) out += '\t' + std::to_string(v);
  return out + '\t' + Rom::trimmed(rom.text((t & 0xFF0000) | rom.word(t + 2 * id)));
}

class Hands {
 public:
  /// Between two frames. With [kUse] and [kCast] it goes on in the next ones: see [buttons].
  Answer act(const Rom& rom, uint8_t* w, Deed deed, int id) {
    w_ = w;
    const Game g(rom, w);
    if (!g.playing() || !g.flag(0xFE) || id < 1 || id >= 0xC0 || !place(id)) return kNotNow;
    switch (deed) {
      case Deed::kWear: return wear(rom, g, id);
      case Deed::kThrow: return throwAway(rom, g, id);
      case Deed::kUse: return use(g, id);
      case Deed::kCast: return cast(rom, g, id);
    }
    return kNotNow;
  }

  /// Before each frame: the buttons that the game must see, given those that are held.
  uint32_t buttons(uint8_t* w, uint32_t held) {
    w_ = w;
    if (!using_) return held;
    ++frames_;
    const bool at = word(0x97C) || word(0x49A) || word(0xDC2);
    began_ |= at;
    if (!began_ && frames_ <= kPress) return key_;
    if ((began_ && !at) || (!began_ && frames_ > kPress + 6) || frames_ > 50 * 60) {
      using_ = false;
      vain_ = !began_;
      // What was at hand before goes back, unless it is not there any more.
      if (byte(0x648) == id_ || !byte(0x648)) put(0x648, before_ && place(before_) ? before_ : 0);
      return held;
    }
    return began_ ? held : 0;
  }

  bool busy() const { return using_; }

  /// The last thing that was used did nothing at all: the game says nothing of it.
  bool vain() const { return vain_; }

  /// Another moment of the game has come: nothing of this belongs to it.
  void forget() { using_ = vain_ = false; }

  /// Who is played stands or walks and nothing else goes on: a thing can be used.
  static bool calm(const Game& g) {
    const int c = g.word(0xDEE);
    return g.playing() && g.free() && !g.word(0x97C) && !g.word(0x49A) && !g.word(0x47C) && c >= 0x1000 && c < 0x1FC0 && (g.byte(c + 0xC) & 0x7F) == 4;
  }

 private:
  static constexpr int kPress = 8;

  int byte(int a) const { return w_[a]; }
  int word(int a) const { return w_[a] | w_[a + 1] << 8; }
  void put(int a, int v) {
    w_[a] = (uint8_t)v;
    w_[a + 1] = (uint8_t)(v >> 8);
  }

  /// Where the box has it: the address of its pair, 0 if it does not.
  int place(int id) const {
    const int from = id < 0x10 ? 0x80 : id < 0x80 ? 0 : id < 0xA0 ? 0x48 : 0x68;
    const int to = id < 0x10 ? 0xA0 : id < 0x80 ? 0x48 : id < 0xA0 ? 0x68 : 0x80;
    for (int a = 0x18000 + from; a < 0x18000 + to; a += 2) {
      if (w_[a] == id) return a;
    }
    return 0;
  }

  Answer wear(const Rom& rom, const Game& g, int id) {
    if (id < 0x10 || (id >= 0x7C && id < 0x80)) return kNotHere;
    if (g.word(0x97C) & 0x810) return kNotNow;  // the game's own box, or a spell
    const int at = id < 0x80 ? 0x648 : id < 0xA0 ? 0x64A : 0x64C;
    if (at == 0x648 && using_) return kNotNow;
    put(at, word(at) == id ? 0 : id);
    if (id >= 0x80) values(rom);
    return kDone;
  }

  Answer throwAway(const Rom& rom, const Game& g, int id) {
    if (id < 0x10) return kNotHere;
    if ((g.word(0x97C) & 0x810) || using_) return kNotNow;
    if (important(rom, id)) return kImportant;
    if (id >= 0x80) {  // the last weapon and the last armour stay
      int places = 0;
      const int from = id < 0xA0 ? 0x18048 : 0x18068;
      for (int a = from; a < from + (id < 0xA0 ? 0x20 : 0x18); a += 2) places += w_[a] != 0;
      if (places < 2) return kLast;
    }
    const int a = place(id);
    if (w_[a + 1] > 1) {
      --w_[a + 1];
      return kDone;
    }
    put(a, 0);
    for (int at : {0x648, 0x64A, 0x64C}) {
      if (word(at) == id) put(at, 0);
    }
    if (id >= 0x80) values(rom);
    return kDone;
  }

  Answer use(const Game& g, int id) {
    if (id < 0x10 || id >= 0x7C || (id >= 0x1B && id < 0x30)) return kNotHere;
    if (using_ || !calm(g)) return kNotNow;
    // The player may have changed the buttons in the game: the one that does what X does.
    static const int kPad[] = {8, 0, 9, 1, 10, 11};
    key_ = 1u << 9;
    for (int i = 0; i < 6; ++i) {
      if (word(0x634 + 2 * i) == 0x40) key_ = 1u << kPad[i];
    }
    id_ = id;
    before_ = word(0x648);
    put(0x648, id);
    using_ = true;
    vain_ = false;
    began_ = false;
    frames_ = 0;
    return kDone;
  }

  Answer cast(const Rom& rom, const Game& g, int id) {
    if (id > 15) return kNotHere;
    if (using_ || !calm(g)) return kNotNow;
    if (!(word(0x48A) & 0x8000) || g.flag(0xFF)) return kNotHere;
    const int ailments = word(0x66C);
    if ((id == 5 && ailments & 0x10) || (id == 11 && word(0x65D) + word(0x4CE) >= word(0x657)) || (id == 12 && !(ailments & 0xFE00)) || (id == 14 && ailments & 8)) return kUseless;
    if (id == 15) {
      const int stun = word(0x11020 + g.player());
      if (stun && stun < 0xFFC4) return kUseless;
    }
    // As when the box closes with a spell chosen: Menu_PlayerCastsScript.
    const int c = word(0xDEE);
    put(0x918, id);
    put(0x97C, word(0x97C) | 0x10);
    put(0x10000 + c + 0x1C, 0x87C1);
    put(0x12000 + c + 0x14, 0x84);
    put(c + 0xA, rom.tables().castScript & 0xFFFF);
    put(c + 0xC, rom.tables().castScript >> 16);
    put(c + 0xE, 0);
    return kDone;
  }

  /// The values of who wears it, as the game works them out (Player_ComputeStats).
  void values(const Rom& rom) {
    const Worth a = word(0x64A) ? worthOf(rom, word(0x64A)) : Worth{}, b = word(0x64C) ? worthOf(rom, word(0x64C)) : Worth{};
    const auto signedWord = [&](int at) { return (int)(int16_t)word(at); };
    const int life = a.life + b.life, luck = a.luck + b.luck;
    put(0x659, a.value);
    put(0x65B, b.value);
    put(0x664, a.elements);
    const bool kinds = b.elements & word(0x400);
    put(0x64E, kinds ? 0 : b.elements);
    put(0x650, kinds ? b.elements : 0);
    put(0x652, 0);
    put(0x654, 0);
    put(0x698, life);
    put(0x69A, luck);
    put(0x657, std::clamp(signedWord(0x69C) + life, 1, 999));
    if (word(0x65D) > word(0x657)) put(0x65D, word(0x657));
    w_[0x661] = w_[0x666] = (uint8_t)std::max(1, signedWord(0x69E) + luck);
    put(0x662, std::max(0, signedWord(0x6A0) + a.strength + b.strength));
    put(0x65F, std::max(0, signedWord(0x6A2) + a.defence + b.defence));
  }

  uint8_t* w_ = nullptr;
  bool using_ = false, began_ = false, vain_ = false;
  int id_ = 0, before_ = 0, frames_ = 0;
  uint32_t key_ = 0;
};

}  // namespace ark
