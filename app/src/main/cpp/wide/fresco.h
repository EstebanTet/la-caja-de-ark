// The films, the planetarium, the credits and the world, painted again. They are not plates over the picture as those of
// the introduction (ark_reel.h): over them it rains, birds fly and the camera turns. So the PPU itself (the copies of this
// folder), when it draws four points for each one of the console, takes them from the painting and not from its tiles; the
// fades, what is seen through, the windows and who is in front are still the console's.
//
// What the console keeps is a plane of tiles of 8 x 8 for each background. Here is which piece of which painting goes in
// each of those tiles. The colours that the game changes (the water of the sea, the dusk) are changed in the painting too:
// it knows which colour each point had, and how each colour is now.
//
// Used from the emulation thread; the lines are drawn from several, which only read.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace ark_wide {

/// A painting: [w] x [h], four points for each one of the console, R in the low byte.
struct Canvas {
  int w = 0, h = 0;
  std::vector<uint32_t> points;
};

/// The list, video.bin, and who brings each painting: null while it is not ready, and it is asked for again.
/// Nobody: everything as the console has it. Emulation thread.
using Brings = std::function<std::shared_ptr<const Canvas>(int)>;
void paints(const std::vector<uint8_t>& list, Brings bring);
/// Whether they are to be seen now.
void painted(bool on);
/// The background that is seen has its painting: it is worth drawing it big.
bool frescoed();

/// What a background looks like painted, for the lines that are being drawn.
struct Fresco {
  static constexpr int kLevels = 4;  // each one half of the one before
  const uint16_t* at = nullptr;      // of each tile of its plane, 128 a row, which of the painting, + 1; 0, none
  int across = 0;                    // tiles in a row of the painting
  // The world: its ground is a cloth for each kind of it that goes on under everything. [cloth]: the row of the painting, in
  // its points, where they begin, 256 x 256 each, four a row. Then the top byte is which one (1 to 7) << 5 | how much of it is seen.
  int cloth = 0;
  int wet = 0;                       // which of them move as water does, a bit for each
  const uint32_t* level[kLevels] = {};  // the top byte: 255, or 0 where the console has nothing

  /// The point [x], [y], in quarters of a point of the console. 0 in the top byte and not 0 in the rest: nothing there. 0: not painted.
  uint32_t point(int x, int y, int l) const {
    const unsigned t = at[(y >> 5 & 127) << 7 | (x >> 5 & 127)];
    if (!t) return 0;
    const int s = 5 - l, side = 32 >> l;
    return level[l][(((t - 1) / across * side) + ((y & 31) >> l)) * (size_t)(across << s) + (t - 1) % across * side + ((x & 31) >> l)];
  }
  /// In points of the console; [size]: how many of them for each point of the picture.
  uint32_t near(float x, float y, float size) const;
};
/// Of the background [layer]: 0, the plane that turns; 1 to 3, the others. Null: as the console has it.
const Fresco* fresco(int layer);

/// The sprites of a whole picture, with cleaner edges. Each line says what it has, and once all of them have, [refine].
struct Figures {
  static constexpr int kW = 512, kH = 240;
  bool on = false;
  uint8_t color[kH][kW];     // which colour, 0: nothing
  uint8_t priority[kH][kW], over[kH][kW];
  uint32_t shown[kH][kW];    // and how it is seen
  std::vector<uint32_t> big;  // four by four for each one; the top byte: 0 nothing, or 1 + which of the nine around it has its place
  void refine(int from, int to);
  struct Part { int x, y, w, h; uint64_t is; };
  std::vector<Part> parts;    // where there is something in it
};
extern Figures figures;
extern bool smooth;  // whether they are to be so

/// Before the lines of a picture are drawn big.
void fresh();

/// Does [work] for 0 to [count] - 1 among several threads.
void share(int count, const std::function<void(int)>& work);

}  // namespace ark_wide
