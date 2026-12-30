// A gentler climb, if it is asked for: more experience for who is below the level of the monsters around, and nothing more
// for who is up with them; and hits that take less. It looks at the game after each frame, and the ROM stays as it is. No Android here.
#pragma once

#include <algorithm>
#include <map>

#include "ark_game.h"

namespace ark {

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
  void after(const Rom& rom, uint8_t* w, Climb climb) {
    const Game g(rom, w);
    if (climb == Climb::kAsMade || !g.playing()) return forget();
    const int foe = beaten(rom, g);
    const uint32_t experience = g.experience();
    const int life = g.life(), most = g.maxLife();
    if (known_ && foe && experience > experience_) {
      put(w, std::min<uint32_t>(999999, experience + more(experience - experience_, g.level(), foe)));
    }
    int now = life;
    if (known_ && climb == Climb::kGentle && most == most_ && life < life_) {
      now += back(life_ - life, life);
      w[0x65D] = (uint8_t)now;
      w[0x65E] = (uint8_t)(now >> 8);
    }
    known_ = true;
    experience_ = g.experience();
    life_ = now;
    most_ = most;
  }

  /// Another moment of the game has come.
  void forget() {
    known_ = false;
    alive_.clear();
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

  static void put(uint8_t* w, uint32_t v) {
    for (int i = 0; i < 3; ++i, v /= 100) w[0x690 + i] = (uint8_t)(v / 10 % 10 << 4 | v % 10);
  }

  bool known_ = false;
  uint32_t experience_ = 0;
  int life_ = 0, most_ = 0;
  std::map<int, int> alive_;  // who is on the screen with life, and what each one is
};

}  // namespace ark
