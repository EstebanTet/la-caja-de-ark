// The songs of the game: where each one is and how long it lasts. No Android here.
#pragma once

#include "ark_rom.h"

namespace ark {

class Songs {
 public:
  static constexpr int kSongs = 59;

  explicit Songs(const Rom& rom) : rom_(rom) {}

  uint32_t pack(int song) const { return rom_.word(entry(song)) | rom_.at(entry(song) + 2) << 16; }
  int echo(int song) const { return rom_.at(entry(song) + 3) & 15; }

  /// Puts a song in the memory of the sound chip, as the game's own loader leaves it. The one before must have stopped.
  bool load(int song, uint8_t* ram) const {
    uint32_t a = pack(song);
    int to = 0;
    for (int blocks = 0; blocks < 16; ++blocks) {
      const int size = rom_.word(a);
      to = rom_.word(a + 2);
      a += 4;
      if (!size) break;
      if (to + size > 0x10000) return false;
      for (int i = 0; i < size; ++i) ram[to + i] = rom_.at(a++);
    }
    for (int left = rom_.at(a++); left > 0; --left) {
      // The samples lie one behind the other, with their size in front, through the upper halves of four banks.
      int from = 0;
      for (int skip = rom_.at(a++) & 0x7F; skip > 0; --skip) from += 2 + sample(from) + sample(from + 1) * 256;
      const int size = sample(from) | sample(from + 1) << 8;
      if (to + size > 0x10000) return false;
      for (int i = 0; i < size; ++i) ram[to++] = sample(from + 2 + i);
    }
    return true;
  }

  struct Length {
    double once = 0;   // seconds from the beginning to where it ends or goes back
    double again = 0;  // where it goes back to; what comes from there on repeats
    bool loops = false;
  };

  /// Reads the score to know how long it lasts.
  Length length(int song) const {
    std::vector<uint8_t> ram(0x10000);
    if (!load(song, ram.data())) return {};
    const auto word = [&](int a) { return ram[a & 0xFFFF] | ram[(a + 1) & 0xFFFF] << 8; };
    Length out;
    int at = word(0x10FC) + 2, count = 0;  // the word before the list is not of it
    std::map<int, double> begun;           // when each place of the list was first come to
    Clock clock;
    for (int steps = 0; steps < 2000; ++steps) {
      begun.emplace(at, clock.seconds);
      const int what = word(at);
      at += 2;
      if (!what) break;
      if (what >= 0x100) {
        pattern(ram.data(), what, clock);
        continue;
      }
      const int target = word(at);
      at += 2;
      if (what > 0x80) {  // for ever
        out.loops = true;
        const auto there = begun.find(target);
        out.again = there == begun.end() ? 0 : there->second;
        break;
      }
      count = count ? count - 1 : what;
      if (count) at = target;
    }
    out.once = clock.seconds;
    return out;
  }

 private:
  uint32_t entry(int song) const { return (rom_.language() == Language::kSpanish ? 0xD9FA14 : 0xD9F9EE) + 4 * song; }
  uint8_t sample(int i) const { return rom_.at(0xFA8000 + (i >> 15) * 0x10000 + (i & 0x7FFF)); }

  struct Clock {
    double seconds = 0, tempo = 0x20, step = 0;
    int left = 0;  // ticks of a change of tempo little by little
    void tick() {
      if (left && left--) tempo += step;
      seconds += 256 / (500 * tempo);
    }
  };

  /// Eight tracks at once, until the first one ends.
  static void pattern(const uint8_t* ram, int table, Clock& clock) {
    struct Track {
      int at, wait, length;
    } tracks[8];
    for (int t = 0; t < 8; ++t) tracks[t] = {ram[(table + 2 * t) & 0xFFFF] | ram[(table + 2 * t + 1) & 0xFFFF] << 8, 0, 1};
    for (int ticks = 0; ticks < 20000; ++ticks) {
      for (Track& t : tracks) {
        if (t.at < 0x100) continue;
        if (t.wait && --t.wait) continue;
        for (int n = 0; n < 200; ++n) {
          const int c = ram[t.at++ & 0xFFFF];
          if (!c) return;
          const uint8_t* p = ram + (t.at & 0xFFFF);
          if (c < 0x80) {
            t.length = c;
            if (*p < 0x80) ++t.at;
          } else if (c < 0xE0) {
            t.wait = t.length;
            break;
          } else {
            if (c == 0xE7) clock.tempo = p[0], clock.left = 0;
            if (c == 0xE8 && p[0]) clock.left = p[0], clock.step = (p[1] - clock.tempo) / p[0];
            static const uint8_t size[] = {1, 1, 2, 3, 0, 1, 2, 1, 2, 1, 1, 3, 0, 1, 2, 3, 1, 3, 3, 0, 1, 3, 0, 3, 3, 3, 1, 0, 0, 0, 0, 3};
            t.at += size[c - 0xE0];
          }
        }
      }
      clock.tick();
    }
  }

  const Rom& rom_;
};

}  // namespace ark
