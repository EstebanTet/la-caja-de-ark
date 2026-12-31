#pragma once

#include <cstdint>
#include <memory>
#include <vector>

namespace ark_light {

/// A window with letters that goes over the picture, smaller than the console drew it.
struct Words {
  unsigned w = 0, h = 0;          // 0: none
  float x = 0, y = 0, wide = 0, high = 0;  // where, in parts of the picture (0-1)
  std::vector<uint32_t> points;   // R, G, B and what it is, as in the picture: 3, or 1 where one sees through
  std::shared_ptr<const std::vector<uint32_t>> over;  // letters to put on it, or none: 4 points for each one, their colour as much as their alpha

  bool operator==(const Words& o) const { return over == o.over && w == o.w && h == o.h && points == o.points; }
};

/// A light of the place: a block of 16 points of the console.
struct Glow {
  enum What : uint8_t { kFlame = 1, kLamp, kShine, kWindow };
  int16_t x = 0, y = 0;  // its corner, in points of the picture; it may be out of it
  uint8_t what = 0;
};

/// Which points of the picture have been painted again, and where they are (redrawn.h).
struct Dress {
  int place = -1;
  std::vector<int> sheets;         // up to four
  float gain[3] = {1, 1, 1};       // how bright the game shows them now
  std::vector<uint32_t> cells;     // for each point: column and row of its block, which point of it, and 1 + which of [sheets]; 0: nothing
  std::vector<uint32_t> more;      // what the console adds to it, 128 being nothing
};

/// What goes with a picture, from the game.
struct Moment {
  int times = 1;                  // points of the picture for each one of the console
  float scrollX = 0, scrollY = 0; // where the picture is in the place
  float heroX = -1, heroY = -1;   // 0-1; -1: nobody
  bool flat = false;              // a place without ground: menus, titles, the whole world
  bool cut = false;               // another place
  // How far everything has gone since the picture before, in points of the console; without it nothing is drawn in between.
  bool moves = false;
  int ground[2][2] = {};          // the scroll of both backgrounds
  std::vector<int8_t> actors;     // x and y for each point where there is an actor
  std::vector<Glow> glows;
  Words words;
  std::shared_ptr<const Dress> dress;
};

}  // namespace ark_light
