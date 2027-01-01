// Ark, or somebody else, as he has been painted again, over a picture where the console has not drawn him (wide/wide.h, Hero).
#pragma once

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include "../wide/wide.h"
#include "figures.h"
#include "moment.h"

namespace ark_light {

/// The colours of Ark now, as those of the cartridge by [gain] and with [add] more (0-1): a night, a blow, a flash. False
/// if it is not that: they are others.
inline bool tint(const uint32_t* his, const uint32_t* now, float* gain, float* add, float most = .07f) {
  float off = 0;
  for (int c = 0; c < 3; ++c) {
    const int from = 16 - 8 * c;  // the picture of the console begins with the blue
    float x = 0, y = 0, xx = 0, xy = 0;
    for (int i = 1; i < 16; ++i) {
      const float a = (his[i] >> 8 * c & 255) / 255.f, b = (now[i] >> from & 255) / 255.f;
      x += a, y += b, xx += a * a, xy += a * b;
    }
    const float d = 15 * xx - x * x;
    gain[c] = d > 1e-4f ? (15 * xy - x * y) / d : 1;
    add[c] = (y - gain[c] * x) / 15;
    for (int i = 1; i < 16; ++i) {
      const float e = (his[i] >> 8 * c & 255) / 255.f * gain[c] + add[c] - (now[i] >> from & 255) / 255.f;
      off += e * e;
    }
  }
  return off / 45 < most * most;
}

/// Whose colours a drawing was painted with is not always who wears it: the same person with other clothes.
/// [as]: those it was painted with, [his]: those he has in the cartridge, R in the low byte, and [now], as the console has them.
inline void wears(const uint32_t* as, const uint32_t* his, const uint32_t* now, Guise& g) {
  if (std::all_of(as + 1, as + 16, [](uint32_t c) { return !(c & 0xFFFFFF); })) return;  // painted as it is seen, with colours that are not those of its own
  if (std::equal(as + 1, as + 16, his + 1) && tint(his, now, g.gain, g.add)) return;
  const bool known = tint(his, now, g.gain, g.add, .04f);
  if (!known) std::fill(g.gain, g.gain + 3, 1.f), std::fill(g.add, g.add + 3, 0.f);
  g.other = true;
  for (int i = 1; i < 16; ++i) {
    for (int c = 0; c < 3; ++c) {
      g.painted[(i - 1) * 3 + c] = (as[i] >> 8 * c & 255) / 255.f;
      g.wears[(i - 1) * 3 + c] = (known ? his[i] >> 8 * c & 255 : now[i] >> (16 - 8 * c) & 255) / 255.f;
    }
  }
}

/// The weapons are one drawing with the colours of each: the console has them from dark to light, from 1 to 7, and white.
inline void arms(const ark_wide::Hero& h, Guise& g) {
  g.armed = h.found.arm >= 0;
  for (int i = 0; g.armed && i < 8; ++i) for (int c = 0; c < 3; ++c) g.arm[i * 3 + c] = (h.arm[i < 7 ? i + 1 : 15] >> (16 - 8 * c) & 255) / 255.f;
}

/// [f]: his drawing. [painted]: null if they are [his]. [before]: how many sheets there are before those of [sheets].
/// [side]: columns of the picture before the first one of the console's. [sheets]: the points of each one, 2048 x 2048.
/// The points of [m.actors] that the new drawing covers go where he goes.
inline std::shared_ptr<const Guise> guise(const ark_wide::Hero& h, const Figures::Figure& f, const uint32_t* painted, const uint32_t* his, const std::vector<std::shared_ptr<const std::vector<uint32_t>>>& sheets,
                                          int before, int first, int side, int columns, Moment& m) {
  if (!h.on) return nullptr;
  if (f.sheet >= sheets.size() || !sheets[f.sheet] || f.x + f.w > 2048 || f.y + f.h > 2048) return nullptr;
  auto g = std::make_shared<Guise>();
  wears(painted ? painted : his, his, h.colors, *g);  // always: the console has not drawn him, and he would not be there
  arms(h, *g);
  g->sheet = before + f.sheet;
  g->from[0] = f.x, g->from[1] = f.y;
  g->w = f.w, g->h = f.h;
  g->x = h.found.x + (first + side) * Figures::kTimes;
  g->y = h.found.y;
  g->mirrored = h.found.mirrored;
  g->less = h.less;
  g->left = h.left + side, g->top = h.top;
  g->columns = h.right - h.left, g->rows = h.bottom - h.top;
  g->seen.resize((size_t)g->columns * g->rows);
  g->how.resize(g->seen.size());
  g->covers.assign(g->seen.size(), 0);
  int8_t goes[4] = {};
  if (h.moves) goes[0] = h.vx, goes[1] = h.vy, goes[2] = h.wx, goes[3] = h.wy;
  bool known = h.moves && !m.actors.empty();
  for (int y = 0; y < g->rows; ++y) {
    for (int x = 0; x < g->columns; ++x) {
      const uint32_t p = h.seen[h.top + y][h.left + x];
      g->seen[(size_t)y * g->columns + x] = (p & 0xff00ff00u) | (p & 0xff) << 16 | (p >> 16 & 0xff);
      g->how[(size_t)y * g->columns + x] = h.how[h.top + y][h.left + x];
      if (known || !h.was[h.top + y][h.left + x] || m.actors.empty()) continue;
      const int8_t* a = &m.actors[((size_t)(g->top + y) * columns + g->left + x) * 4];
      std::copy(a, a + 4, goes), known = true;
    }
  }
  const uint32_t* points = sheets[f.sheet]->data();
  for (int y = 0; y < f.h; y += 2) {
    for (int x = 0; x < f.w; x += 2) {
      if (points[(size_t)(f.y + y) * 2048 + f.x + x] >> 24 < 60) continue;
      const int px = g->x + (g->mirrored ? f.w - 1 - x : x), py = g->y + y;
      if (px < 0 || py < 0) continue;
      const int cx = px / 4 - g->left, cy = py / 4 - g->top;
      if (cx < 0 || cy < 0 || cx >= g->columns || cy >= g->rows) continue;
      const size_t at = (size_t)cy * g->columns + cx;
      if (!(g->seen[at] >> 24) || g->covers[at]) continue;
      g->covers[at] = 1;
      if (known) std::copy(goes, goes + 4, &m.actors[((size_t)(g->top + cy) * columns + g->left + cx) * 4]);
    }
  }
  return g;
}

}  // namespace ark_light
