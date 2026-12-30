#pragma once

#include <cstdint>
#include <vector>

namespace ark_light {

/// A window with letters that goes over the picture, smaller than the console drew it.
struct Words {
  unsigned w = 0, h = 0;          // 0: none
  float x = 0, y = 0, wide = 0, high = 0;  // where, in parts of the picture (0-1)
  std::vector<uint32_t> points;   // R, G, B and what it is, as in the picture: 3, or 1 where one sees through

  bool operator==(const Words& o) const { return w == o.w && h == o.h && points == o.points; }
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
  Words words;
};

}  // namespace ark_light
