#pragma once

#include <cstdint>
#include <vector>

namespace ark_light {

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
};

}  // namespace ark_light
