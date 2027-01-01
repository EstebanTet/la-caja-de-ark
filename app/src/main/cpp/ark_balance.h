// A gentler climb, if it is asked for: more experience for who is below the level of the monsters around, and nothing more
// for who is up with them; and hits that take less. And the tricks of whoever asks for them. It looks at the game after each frame, and the ROM stays as it is. No Android here.
#pragma once

#include <algorithm>
#include <map>

#include "ark_game.h"

namespace ark {

/// What makes it easier still, each on its own: bits, as Ease in Ease.kt.
enum Ease { kFull = 1, kStrong = 2, kLearn = 4, kRich = 8, kMagic = 16, kRun = 32, kForce = 64 };

enum class Climb { kAsMade = 0, kEven = 1, kGentle = 2 };

class Balance {
 public:
  /// Experience on top of [gained], for a hero of [level] that has beaten something of level [foe].
  static uint32_t more(uint32_t gained, int level, int foe) {
    return foe <= 0 ? 0 : gained * (uint32_t)std::clamp(foe - level + 1, 0, 4) / 2;
  }

  /// What is given back of a hit that took [lost] and left [life]. The one that kills, kills.
  static int back(int lost, int life) { return life > 0 ? lost / 3 : 0; }

  /// After each frame of the game.
  void after(const Rom& rom, uint8_t* w, Climb climb, int ease = 0) {
    const Game g(rom, w);
    if ((climb == Climb::kAsMade && !(ease & ~kRun)) || !g.playing()) return forget();
    const int foe = beaten(rom, g);
    const uint32_t experience = g.experience();
    const int life = g.life(), most = g.maxLife();
    if (known_ && foe && experience > experience_) {
      const uint32_t gained = experience - experience_;
      put(w, 0x690, experience + (climb == Climb::kAsMade ? 0 : more(gained, g.level(), foe)) + (ease & kLearn ? gained : 0));
    }
    const uint32_t gems = g.gems();
    // Only those picked up: what is sold is worth the same.
    if (known_ && ease & kRich && gems > gems_ && g.free()) put(w, 0x694, gems + (gems - gems_));
    if (ease & kMagic) keepSpells(w);
    // While a spell is seen all the rest stands still: what is lost then, it took.
    const int times = (ease & kStrong ? 1 : 0) + (ease & kForce && w[0x97C] & 0x10 ? 1 : 0);
    if (times) hitAgain(g, w, times);
    int now = life;
    if (known_ && climb == Climb::kGentle && most == most_ && life < life_) {
      now += back(life_ - life, life);
      w[0x65D] = (uint8_t)now;
      w[0x65E] = (uint8_t)(now >> 8);
    }
    if (ease & kFull && life > 0) {
      now = most;
      w[0x65D] = (uint8_t)now;
      w[0x65E] = (uint8_t)(now >> 8);
    }
    std::copy(w + kSpells, w + kSpells + 32, spells_);
    remember(g);
    known_ = true;
    experience_ = g.experience();
    gems_ = g.gems();
    life_ = now;
    most_ = most;
  }

  /// Another moment of the game has come.
  void forget() {
    known_ = false;
    alive_.clear();
    lives_.clear();
  }

 private:
  /// The level of the strongest one that had life in the frame before and has none now; 0 when nobody has fallen.
  int beaten(const Rom& rom, const Game& g) {
    const int first = rom.language() == Language::kSpanish ? 0xBBC9 : 0xBCC3;  // their table, in bank CD
    std::map<int, int> now;
    int level = 0;
    for (int i = 0; i < 0xFC; i += 2) {
      const int a = g.word(0xC24 + i);
      if (a < 0x1000 || a >= 0x2000) break;
      const int record = g.word(0x11022 + a);
      if (record < first || record >= first + 0x1000) continue;
      if (g.word(0x1102A + a) > 0) {
        now[a] = record;
      } else if (const auto was = alive_.find(a); was != alive_.end() && was->second == record) {
        level = std::max(level, (int)rom.at(0xCD0000 | (record + 8)));
      }
    }
    alive_ = std::move(now);
    return level;
  }

  static constexpr int kSpells = 0x18080;  // sixteen pairs: which and how many

  /// One that has just been cast comes back.
  void keepSpells(uint8_t* w) const {
    if (!known_) return;
    for (int i = 0; i < 32; i += 2) {
      uint8_t* now = w + kSpells + i;
      const uint8_t* was = spells_ + i;
      if (was[0] && was[1] == now[1] + 1 && (now[0] == was[0] || (!now[0] && was[1] == 1))) std::copy(was, was + 2, now);
    }
  }

  template <class F> static void everyFoe(const Game& g, F&& f) {
    const uint32_t first = g.rom().tables().monsters & 0xFFFF;
    for (int i = 0; i < 0xFC; i += 2) {
      const int a = g.word(0xC24 + i);
      if (a < 0x1000 || a >= 0x2000) break;
      const uint32_t record = (uint32_t)g.word(0x11022 + a);
      if (a != g.player() && record >= first && record < first + 0x1000) f(a, (int)record, g.word(0x1102A + a));
    }
  }

  /// Each hit takes as much again, [times] times, but the last point: the one that beats it has to be of the game.
  void hitAgain(const Game& g, uint8_t* w, int times) const {
    everyFoe(g, [&](int a, int record, int life) {
      const auto was = lives_.find(a);
      if (was == lives_.end() || was->second.first != record || life <= 0 || life >= was->second.second) return;
      const int left = std::max(1, life - times * (was->second.second - life));
      w[0x1102A + a] = (uint8_t)left;
      w[0x1102B + a] = (uint8_t)(left >> 8);
    });
  }

  void remember(const Game& g) {
    lives_.clear();
    everyFoe(g, [&](int a, int record, int life) { lives_[a] = {record, life}; });
  }

  static void put(uint8_t* w, int at, uint32_t v) {
    v = std::min<uint32_t>(999999, v);
    for (int i = 0; i < 3; ++i, v /= 100) w[at + i] = (uint8_t)(v / 10 % 10 << 4 | v % 10);
  }

  bool known_ = false;
  uint32_t experience_ = 0, gems_ = 0;
  uint8_t spells_[32] = {};
  int life_ = 0, most_ = 0;
  std::map<int, int> alive_;  // who is on the screen with life, and what each one is
  std::map<int, std::pair<int, int>> lives_;  // what each one is, and its life
};

/// Running without holding the button; holding it, one walks. With a foe at arm's length it is the other way round: who runs
/// has only one blow. [buttons]: those of libretro.
inline uint32_t run(const Rom& rom, const uint8_t* w, uint32_t buttons) {
  constexpr uint32_t kWays = 0xF0;
  constexpr int kClose = 40;
  const Game g(rom, w);
  if (!(buttons & kWays) || !g.playing() || !g.free() || g.world()) return buttons;
  for (const Game::Foe& f : g.foes()) if (f.life && std::abs(f.x) <= kClose && std::abs(f.y) <= kClose) return buttons;
  // The player may have changed the buttons in the game: the one that does what Y does.
  static const int kPad[] = {8, 0, 9, 1, 10, 11};
  int key = 1;
  for (int i = 0; i < 6; ++i) if (g.word(0x634 + 2 * i) == 0x4000) key = kPad[i];
  return buttons ^ 1u << key;
}

}  // namespace ark
