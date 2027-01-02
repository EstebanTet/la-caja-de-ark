#pragma once

#include <atomic>
#include <chrono>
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
  int sheet = 0;                   // the number of its blocks
  float gain[3] = {1, 1, 1};       // how bright the game shows them now
  float less[3] = {};              // and what the console takes away from each colour, 0-255
  std::vector<uint32_t> cells;     // for each point: column and row of its block, which point of it, 1, and 128 if it is water that runs; 0: nothing
  std::vector<uint32_t> more;      // what the console adds to it, 128 being nothing
  float ran = 0;                   // how far the water has run, in points
  int look = 0;                    // with which of its looks it is seen
  bool misty = false;              // through something with a drawing of its own
  std::vector<uint8_t> blocks;     // for each block of the place, whether it is changed
};

/// The background that is seen through over the ground, apart from it (ark_wide::Veil).
struct Haze {
  int w = 0, h = 0;
  bool less = false;               // it takes away
  float off[2] = {}, v[2] = {}, w0[2] = {};  // where it is to be seen, from where it is; how far it has gone over the ground, and the picture before
  std::vector<uint32_t> points;    // what it adds, and how much there is of the ground under it, 255 being all
};

/// The sheets that could not be taken to the GPU, and until when (milliseconds, of whoever draws): meanwhile the console's
/// drawing goes back to its place. They are tried again afterwards.
struct Missing {
  static constexpr int kSheets = 32;
  static constexpr int64_t kWait = 1500;
  void fails(int sheet) { if (sheet >= 0 && sheet < kSheets) until_[sheet] = now() + kWait; }
  bool operator()(int sheet) const { return sheet >= 0 && sheet < kSheets && until_[sheet] > now(); }

 private:
  static int64_t now() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
  std::atomic<int64_t> until_[kSheets] = {};
};
inline Missing missing;

/// Another drawing of Ark, or of somebody else, that goes over a picture where he is not (guise.h). It is in quarters of a point.
struct Guise {
  int sheet = 0, from[2] = {}, w = 0, h = 0;  // where it is in its sheet
  int x = 0, y = 0;                           // where it goes in the picture
  bool mirrored = false, less = false;
  float gain[3] = {1, 1, 1}, add[3] = {};     // how the game shows its colours now
  bool other = false;                         // before that, those of [painted] become those of [wears]
  float painted[45] = {}, wears[45] = {};
  bool armed = false;                         // what he has in his hands, whose points have an even alpha, goes from dark to light by [arm]
  float arm[24] = {};
  int left = 0, top = 0, columns = 0, rows = 0;  // the points of the picture round it
  std::vector<uint32_t> seen;                 // for each: what the console adds to him, and 255, or 0 where something is in front
  std::vector<uint32_t> how;                  // and how much there is of him, 128 being all
  std::vector<uint8_t> covers;                // which of them it covers
  bool thing = false;                         // it is nobody: a thing of the box, that has no shadow
};

/// Numbers and small words over all, four points for each one of the picture, their colour as much as their alpha.
struct Over {
  int x = 0, y = 0, w = 0, h = 0;  // in points of the picture
  std::vector<uint32_t> points;
  std::shared_ptr<const void> from;  // kept with it, whoever made them
};

/// The numbers of the blows, ten in a row in [ten], 16 points each, with 4 empty round them; or the letters of a name, [many] of them.
struct Hit {
  std::shared_ptr<const Over> ten;
  int what = 0;
  float x = 0, y = 0, vx = 0, vy = 0, wx = 0, wy = 0;  // in points of the picture, how far it has gone since the one before, and how far then
  int many = 10, left = 4, top = 4;  // how many there are in the row, and how much is empty there before each one
};

/// Where the shadow of who is in the air falls: its middle and half of its width, in points of the picture, and how far it has gone.
struct Fall { float x = 0, y = 0, wide = 0, vx = 0, vy = 0, wx = 0, wy = 0; };

/// A picture of the introduction, painted again, over that of the console: it has 256 x 224 points, and this goes in them.
struct Plate {
  int art = 0;                              // which one
  float x = 0, y = 0, w = 0, h = 0;         // where
  float part[4] = {0, 0, 1, 1};             // which part of it: left, top, how much across and down, 0-1
  float about[2] = {}, turn = 0;            // it is turned round that point, in degrees
  float gain[3] = {1, 1, 1}, less[3] = {};  // how bright each colour is, and what is taken away from it
  bool round = false;                       // the screen stretches the points of the console, and not this: it keeps its shape round [about]
  float much = 1;                           // how much of it there is
  float adds = 0;                           // 1: what is below goes on being seen, as with a light
  bool grid = false, wave = false;          // it is lit as [Reel::grid] says; its lines go as [Reel::wave] says
};
struct Reel {
  static constexpr int kAcross = 32, kDown = 16;
  int left = 0;                             // where the 256 columns begin in the picture
  std::vector<Plate> plates;                // the first ones, below
  std::vector<uint32_t> grid;               // kAcross x kDown, over the first plate: 128 is as it is
  std::vector<uint32_t> wave;               // 224: 128, and 32 more for each point to the left
};

/// What goes with a picture, from the game.
struct Moment {
  int times = 1;                  // points of the picture for each one of the console
  float scrollX = 0, scrollY = 0; // where the picture is in the place
  float heroX = -1, heroY = -1;   // 0-1; -1: nobody
  bool flat = false;              // a place without ground: menus, titles, the whole world
  bool cut = false;               // another place
  float bright = 1;               // how much of its light the screen has, 0-1
  // How far everything has gone since the picture before, in points of the console; without it nothing is drawn in between.
  bool moves = false;
  int ground[2][2] = {};          // the scroll of both backgrounds
  int floor = 0;                  // which of them is walked on
  int groundWas[2][2] = {};       // and how far they went the picture before
  std::vector<int8_t> actors;     // four for each point where there is an actor: x and y, and those of the picture before
  std::vector<Glow> glows;
  Words words;
  std::shared_ptr<const Dress> dress;
  std::shared_ptr<const Haze> haze;  // with it, the ground of the picture comes without what is seen through
  std::vector<std::shared_ptr<const Guise>> guises;  // the last ones, over the others
  std::shared_ptr<const Over> marks;
  std::shared_ptr<const Over> board, title, quill;  // of the screen of what is saved
  std::vector<Hit> hits;
  std::vector<Fall> falls;
  std::shared_ptr<const Reel> reel;  // the introduction
};

}  // namespace ark_light
