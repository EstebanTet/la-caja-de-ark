#include <sfc/sfc.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <map>
#include <mutex>
#include <thread>
#include <unordered_map>

#include "../light/enlarge.h"
#include "fresco.h"
#include "wide.h"

namespace ark_wide {
namespace {

using SuperFamicom::ppufast;

uint64_t stir(uint64_t h, uint64_t v) {
  h = (h ^ v) * 0x9E3779B97F4A7C15ull;
  return h ^ h >> 29;
}

/// One of the list: how to know it, and where it goes.
struct Scene {
  enum { kPlane, kWorld, kCast, kTiles };  // a group of sprites; each tile of the plane that turns has always the same painting
  uint64_t is = 0;
  int kind = kPlane, layer = 0, canvas = 0;
  std::array<int, 256> field{};                           // world: of each block, 1 + which of the cloths of 4 x 4 it is cut from
  std::array<bool, 256> stirs{};                          // and the colours that go round: water
  int wet = 0;                                            // which of the cloths are water
  bool twin = false;                                      // there is another one for the same place
  bool whole = false;                                     // all its colours change together, if they do
  uint16_t colors[256];                                   // those that the painting was made with
  struct Piece { uint8_t x, y, w, h, ax, ay; };           // in tiles: of the plane, and of the painting
  std::vector<Piece> pieces;
  std::unordered_map<uint32_t, uint8_t> blocks;           // of the world: by its four tiles
};
std::vector<Scene> scenes;
Brings brings;


/// A background that is being seen.
struct Wall {
  const Scene* scene = nullptr;
  uint64_t is = 0;      // what the console has in it
  std::shared_ptr<const Canvas> canvas;
  int w = 0, h = 0;     // of the painting, in points of the console
  std::vector<uint16_t> at = std::vector<uint16_t>(128 * 128);
  std::vector<uint8_t> was;              // the colour that each of its points had
  std::vector<uint8_t> there;            // of each of its quarters, whether the console has something
  std::vector<std::array<uint64_t, 4>> uses;  // the colours of each block of 16
  std::vector<uint32_t> level[Fresco::kLevels];
  std::array<int, 256> many;             // and how many points there are of each
  std::array<uint32_t, 256> gain;        // the one it is made with
  bool made = false;
  Fresco fresco;
} walls[4];

uint16_t vram(unsigned a) { return ppufast.vram[a & 0x7FFF]; }

const std::remove_reference_t<decltype(ppufast.io)>* ios[4] = {};  // as they are where each background is seen: below the plane that turns there may be one of tiles

struct Map {  // of a background of tiles
  unsigned screen, tiles;
  int w, h, mode;  // in tiles of 8
  bool large;
};
Map mapOf(int layer) {
  const auto& io = *ios[layer];
  const auto& b = layer == 1 ? io.bg1 : layer == 2 ? io.bg2 : io.bg3;
  Map m;
  m.screen = b.screenAddress, m.tiles = b.tiledataAddress, m.mode = b.tileMode;
  m.large = b.tileSize;
  m.w = (b.screenSize & 1 ? 64 : 32) << m.large, m.h = (b.screenSize & 2 ? 64 : 32) << m.large;
  return m;
}
unsigned entry(const Map& m, int x, int y) {  // as Line::getTile
  const auto& wide = m.w >> m.large > 32;
  x >>= m.large, y >>= m.large;
  return vram(m.screen + (x & 32 ? 1024 : 0) + (y & 32 ? 1024 << wide : 0) + (y & 31) * 32 + (x & 31));
}

uint64_t numberOf(int layer) {
  uint64_t n = layer + 1;
  if (!layer) {
    const auto* p = reinterpret_cast<const uint64_t*>(ppufast.vram);
    for (int i = 0; i < 0x1000; ++i) n = stir(n, p[i] & 0xFF00FF00FF00FF00ull);
    return n;
  }
  const Map m = mapOf(layer);
  n = stir(n, m.mode * 4 + (m.w > 32) + 2 * (m.h > 32));
  const int words = 8 << m.mode;
  for (int y = 0; y < m.h; y += 1 + m.large) {
    for (int x = 0; x < m.w; x += 1 + m.large) {
      const unsigned t = entry(m, x, y), a = m.tiles + (t & 0x3FF) * words;
      n = stir(n, t | (uint64_t)vram(a + 2) << 16 | (uint64_t)vram(a + 5) << 32 | (uint64_t)vram(a + 7) << 48);
    }
  }
  return n;
}
uint64_t floorOf() {  // and how the tiles of the plane that turns are placed
  uint64_t n = 5;
  const auto* p = reinterpret_cast<const uint64_t*>(ppufast.vram);
  for (int i = 0; i < 0x1000; ++i) n = stir(n, p[i] & 0x00FF00FF00FF00FFull);
  return n;
}

/// The colour of a point of the plane; 0: nothing there.
int colorAt(int layer, const Map& m, int x, int y) {
  if (!layer) return vram(((y & 7) << 3) + (x & 7) + ((vram((y >> 3 & 127) * 128 + (x >> 3 & 127)) & 0xFF) << 6)) >> 8;
  const unsigned t = entry(m, x >> 3, y >> 3);
  const int side = 8 << m.large;
  const int px = t & 0x4000 ? side - 1 - (x & side - 1) : x & side - 1, py = t & 0x8000 ? side - 1 - (y & side - 1) : y & side - 1;
  const unsigned a = m.tiles + ((((t & 0x3FF) + (px >> 3) + (py >> 3) * 16)) * (8 << m.mode)) + (py & 7);
  int c = 0;
  for (int i = 0; i < 1 << m.mode; ++i) {
    const unsigned v = vram(a + 8 * i);
    c |= (v >> (7 - (px & 7)) & 1) << 2 * i | (v >> (15 - (px & 7)) & 1) << (2 * i + 1);
  }
  return c ? (m.mode == 2 ? c : c + ((t >> 10 & 7) << (2 << m.mode))) : 0;
}

/// Where each tile of the plane is in the painting.
void place(Wall& w, int layer) {
  const Scene& s = *w.scene;
  const int across = w.w / 8;
  std::fill(w.at.begin(), w.at.end(), 0);
  if (s.kind == Scene::kWorld) {
    for (int y = 0; y < 128; y += 2) for (int x = 0; x < 128; x += 2) {
      const int i = y * 128 + x;
      const auto b = s.blocks.find((vram(i) & 255) | (vram(i + 1) & 255) << 8 | (vram(i + 128) & 255) << 16 | (uint32_t)(vram(i + 129) & 255) << 24);
      if (b == s.blocks.end()) {
        // the map of the films puts the same tiles together in its own way: each of them, from the block that has it with others like those around it
        for (int n = 0; n < 4; ++n) {
          const int xx = x + n % 2, yy = y + n / 2;
          const auto has = [&](int dx, int dy) { return (int)vram(((yy + dy) & 127) * 128 + ((xx + dx) & 127)) & 255; };
          const int c = has(0, 0);
          int best = -1, where = 0;
          for (const auto& [key, block] : s.blocks) for (int q = 0; q < 4; ++q) if ((int)(key >> 8 * q & 255) == c) {
            const int dx = q % 2 ? -1 : 1, dy = q / 2 ? -1 : 1;
            int like = (has(dx, 0) == (int)(key >> 8 * (q ^ 1) & 255)) * 4 + (has(0, dy) == (int)(key >> 8 * (q ^ 2) & 255)) * 4 + (has(dx, dy) == (int)(key >> 8 * (q ^ 3) & 255));
            like = like * 2 + (q == n);
            int a = block % 16, d = block / 16;
            if (const int f = s.field[block]) like += 100, a = (f - 1) % 4 * 4 + x / 2 % 4, d = 16 + (f - 1) / 4 * 4 + y / 2 % 4, q == n || (like = -1);
            const int t = (d * 2 + q / 2) * across + a * 2 + q % 2 + 1;
            if (like > best || (like == best && t < where)) best = like, where = t;
          }
          if (best >= 0) w.at[i + n % 2 + n / 2 * 128] = where;
        }
        continue;
      }
      int c = b->second % 16, d = b->second / 16;
      if (const int f = s.field[b->second]) c = (f - 1) % 4 * 4 + x / 2 % 4, d = 16 + (f - 1) / 4 * 4 + y / 2 % 4;
      const int t = d * 2 * across + c * 2 + 1;
      w.at[i] = t, w.at[i + 1] = t + 1, w.at[i + 128] = t + across, w.at[i + 129] = t + across + 1;
    }
    return;
  }
  if (s.kind == Scene::kTiles) {
    for (int i = 0; i < 128 * 128; ++i) w.at[i] = (vram(i) & 255) + 1;
    return;
  }
  const Map m = layer ? mapOf(layer) : Map{0, 0, 128, 128, 0, false};
  for (const auto& p : s.pieces) for (int y = 0; y < p.h; ++y) for (int x = 0; x < p.w; ++x) {
    const int t = (p.ay + y) * across + p.ax + x + 1;
    for (int yy = p.y + y; yy < 128; yy += m.h) for (int xx = p.x + x; xx < 128; xx += m.w) w.at[yy * 128 + xx] = t;
  }
}

/// The painting may not be the one that the list says, if somebody has changed the files: nothing out of it.
void within(Wall& w) {
  const unsigned most = w.w / 8 * (w.h / 8);
  for (auto& t : w.at) if (t > most) t = 0;
}

/// What the console has where the painting goes.
void read(Wall& w, int layer) {
  const Map m = layer ? mapOf(layer) : Map{};
  const int across = w.w / 8;
  w.was.assign((size_t)w.w * w.h, 0);
  const auto tile = [&](int t, const std::function<int(int, int)>& c) {
    const int ax = t % across * 8, ay = t / across * 8;
    if (ay + 8 > w.h) return;  // not the painting that the list says
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) w.was[(size_t)(ay + y) * w.w + ax + x] = c(x, y);
  };
  if (w.scene->kind == Scene::kWorld) {
    for (const auto& [key, b] : w.scene->blocks) for (int q = 0; q < 4; ++q) {
      const unsigned from = (key >> 8 * q & 255) << 6;
      const auto put = [&](int c, int d) { tile((d * 2 + q / 2) * across + c * 2 + q % 2, [&](int x, int y) { return vram(from + y * 8 + x) >> 8; }); };
      put(b % 16, b / 16);
      if (const int f = w.scene->field[b]) for (int n = 0; n < 16; ++n) put((f - 1) % 4 * 4 + n % 4, 16 + (f - 1) / 4 * 4 + n / 4);
    }
  } else if (w.scene->kind == Scene::kTiles) {
    for (int t = 0; t < 256 && t < across * (w.h / 8); ++t) tile(t, [&](int x, int y) { return vram(t * 64 + y * 8 + x) >> 8; });
  } else {
    std::vector<uint8_t> done(across * (w.h / 8));
    for (int i = 0; i < 128 * 128; ++i) {
      const int t = w.at[i] - 1;
      if (t < 0 || done[t]) continue;
      done[t] = 1;
      tile(t, [&](int x, int y) { return colorAt(layer, m, (i & 127) * 8 + x, (i >> 7) * 8 + y); });
    }
  }
  const int bw = (w.w + 15) / 16, bh = (w.h + 15) / 16;
  w.uses.assign(bw * bh, {});
  w.many.fill(0);
  for (const uint8_t c : w.was) ++w.many[c];
  for (int y = 0; y < w.h; ++y) for (int x = 0; x < w.w; ++x) {
    // with those next to it, that count too
    const int c = w.was[(size_t)y * w.w + x];
    for (int by = std::max(y - 1, 0) / 16; by <= std::min(y + 1, w.h - 1) / 16; ++by) for (int bx = std::max(x - 1, 0) / 16; bx <= std::min(x + 1, w.w - 1) / 16; ++bx) w.uses[by * bw + bx][c >> 6] |= 1ull << (c & 63);
  }
  for (int l = 0; l < Fresco::kLevels; ++l) w.level[l].assign((size_t)(w.w * 4 >> l) * (w.h * 4 >> l), 0);
}

constexpr int kOff[4] = {-3, -1, 1, 3};  // from the middle of a point, in eighths of it, to each of its quarters

/// A block of 16 of the painting with the colours of now.
void bake(Wall& w, int bx, int by, const std::array<uint32_t, 256>& gain) {
  const int step = w.scene->kind == Scene::kWorld ? 16 : w.scene->kind == Scene::kTiles ? 8 : 1 << 12;  // in the world what is next to a block is another one
  const int big = w.w * 4;
  const auto at = [&](int x, int y, int x0, int y0) {
    x = std::clamp(x, x0 / step * step, std::min(x0 / step * step + step, w.w) - 1);
    y = std::clamp(y, y0 / step * step, std::min(y0 / step * step + step, w.h) - 1);
    return w.was[(size_t)y * w.w + x];
  };
  bool same = true, full = true;
  uint32_t first = 0;
  bool any = false;
  for (int c = 0; c < 256; ++c) {
    if (!(w.uses[by * ((w.w + 15) / 16) + bx][c >> 6] >> (c & 63) & 1)) continue;
    if (!c) { full = false; continue; }
    if (!any) first = gain[c], any = true;
    same &= gain[c] == first;
  }
  const uint32_t* from = w.canvas->points.data();
  uint32_t* to = w.level[0].data();
  for (int y = by * 16; y < std::min(by * 16 + 16, w.h); ++y) for (int x = bx * 16; x < std::min(bx * 16 + 16, w.w); ++x) {
    const int own = at(x, y, x, y);
    int near[3][3];
    bool flat = same && full;
    if (!flat) {
      flat = true;
      for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i) {
        near[j][i] = at(x + i - 1, y + j - 1, x, y);
        flat &= gain[near[j][i]] == gain[own] && !near[j][i] == !own;
      }
    }
    for (int q = 0; q < 16; ++q) {
      const int X = x * 4 + (q & 3), Y = y * 4 + (q >> 2);
      uint32_t& out = to[(size_t)Y * big + X];
      const uint32_t p = from[(size_t)Y * big + X];
      // its top byte: 255, there is something where the console has it; 128, there is; 0, there is not
      const int own8 = p >> 24;
      if (own8 < 64 && !(w.scene->kind == Scene::kWorld)) { out = 1; continue; }
      int g[3], much = 64;
      if (own8 < 192 && w.scene->whole) {
        uint32_t v = 0xFF000000u;
        for (int k = 0; k < 3; ++k) v |= (uint32_t)std::min<int>((p >> 8 * k & 255) * (gain[1] >> 10 * k & 1023) / 256, gain[0] >> 10 * k & 1023) << 8 * (2 - k);
        out = v;
        continue;
      }
      if (flat) {
        if (!own) { out = 1; continue; }
        for (int k = 0; k < 3; ++k) g[k] = (gain[own] >> 10 * k & 1023) * 64;
      } else {
        const int fx = kOff[q & 3], fy = kOff[q >> 2], sx = fx < 0 ? 0 : 2, sy = fy < 0 ? 0 : 2, ax = std::abs(fx), ay = std::abs(fy);
        const int c[4] = {own, near[1][sx], near[sy][1], near[sy][sx]}, m[4] = {(8 - ax) * (8 - ay), ax * (8 - ay), (8 - ax) * ay, ax * ay};
        g[0] = g[1] = g[2] = much = 0;
        for (int n = 0; n < 4; ++n) if (c[n]) {
          much += m[n];
          for (int k = 0; k < 3; ++k) g[k] += (gain[c[n]] >> 10 * k & 1023) * m[n];
        }
        if (much < 32) { out = 1; continue; }
      }
      uint32_t v = 0xFF000000u;
      for (int k = 0; k < 3; ++k) v |= (uint32_t)std::min<int>(((p >> 8 * k & 255) * g[k]) / (much * 256), w.scene->whole ? gain[0] >> 10 * k & 1023 : 255) << 8 * (2 - k);
      out = v;
    }
  }
  const bool world = w.scene->kind == Scene::kWorld;
  if (world) for (int y = by * 64; y < std::min(by * 64 + 64, w.h * 4); ++y) for (int x = bx * 64; x < std::min(bx * 64 + 64, big); ++x) {
    uint32_t& v = to[(size_t)y * big + x];
    v = (v & 0xFFFFFF) | (from[(size_t)y * big + x] & 0xFF000000u);
  }
  for (int l = 1; l < Fresco::kLevels; ++l) {
    const int side = 64 >> l, W = big >> l, H = w.h * 4 >> l;
    const uint32_t* a = w.level[l - 1].data();
    uint32_t* b = w.level[l].data();
    for (int y = by * side; y < std::min((by + 1) * side, H); ++y) for (int x = bx * side; x < std::min((bx + 1) * side, W); ++x) {
      const uint32_t* q = a + (size_t)y * 2 * W * 2 + x * 2;
      const uint32_t four[4] = {q[0], q[1], q[W * 2], q[W * 2 + 1]};
      int n = 0;
      uint32_t rb = 0, gr = 0;
      for (const uint32_t v : four) if (v >> 24) ++n, rb += v & 0xFF00FF, gr += v >> 8 & 0xFF;
      uint32_t& o = b[(size_t)y * W + x];
      o = n < 2 ? 1 : n == 4 ? 0xFF000000u | (rb >> 2 & 0xFF00FF) | gr / 4 << 8 : 0xFF000000u | (rb & 0xFFFF) / n | (rb >> 16) / n << 16 | gr / n << 8;
      if (world) {
        int much = 0;
        for (const uint32_t v : four) much += v >> 24 & 31;
        o = (o & 0xFFFFFF) | (q[0] >> 29) << 29 | (uint32_t)(much / 4) << 24;
      }
    }
  }
}

/// How each colour is now, to how it was when it was painted: three numbers of ten bits, 256 as it was.
std::array<uint32_t, 256> gains(const Scene& s, const uint16_t* now) {
  std::array<uint32_t, 256> g;
  for (int c = 0; c < 256; ++c) {
    g[c] = 0;
    for (int k = 0; k < 3; ++k) {
      const int a = now[c] >> 5 * k & 31, b = s.colors[c] >> 5 * k & 31;
      // the darker it was, the less is known of how much it has changed
      const int v = a == b ? 256 : a < b ? a * 256 / b : std::min((a * 2 + 5) * 256 / (b * 2 + 5), 1000);
      g[c] |= (uint32_t)v << 10 * k;
    }
  }
  if (s.kind == Scene::kWorld) {
    // the colours of the water go round: all of them as one, or it would go on and off
    uint32_t v = 0;
    for (int k = 0; k < 3; ++k) {
      int a = 0, b = 1;
      for (int c = 0; c < 256; ++c) if (s.stirs[c]) a += now[c] >> 5 * k & 31, b += s.colors[c] >> 5 * k & 31;
      v |= (uint32_t)std::min(a * 256 / b, 1000) << 10 * k;
    }
    for (int c = 0; c < 256; ++c) if (s.stirs[c]) g[c] = v;
  }
  return g;
}
std::array<uint32_t, 256> gains(const Scene& s, const uint16_t* now, const std::array<int, 256>& many) {
  if (!s.whole) return gains(s, now);
  uint32_t v = 0;
  for (int k = 0; k < 3; ++k) {
    int64_t a = 0, b = 1;
    for (int c = 1; c < 256; ++c) a += (int64_t)many[c] * (now[c] >> 5 * k & 31), b += (int64_t)many[c] * (s.colors[c] >> 5 * k & 31);
    v |= (uint32_t)std::min<int64_t>((a * 256 + b / 2) / b, 1000) << 10 * k;
  }
  std::array<uint32_t, 256> g;
  g.fill(v);
  // The console makes it appear with the same limit for all its colours: what was brighter does not go over it. It goes in the place of 0.
  g[0] = 0;
  for (int k = 0; k < 3; ++k) {
    int a = 0, b = 0;
    for (int c = 1; c < 256; ++c) if (many[c]) a = std::max(a, now[c] >> 5 * k & 31), b = std::max(b, s.colors[c] >> 5 * k & 31);
    g[0] |= (uint32_t)(a < b ? a * 255 / 31 : 255) << 10 * k;
  }
  return g;
}

/// Some threads that wait.
class Gang {
 public:
  static Gang& all() {
    static Gang* g = new Gang;  // it is never done away with: they would have to be waited for
    return *g;
  }
  void run(int count, const std::function<void(int)>& work) {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      work_ = &work, count_ = count, next_ = 0, left_ = (int)kOthers, ++turn_;
    }
    wake_.notify_all();
    for (int n; (n = next_++) < count;) work(n);
    std::unique_lock<std::mutex> lock(mutex_);
    done_.wait(lock, [&] { return !left_; });
  }

 private:
  static constexpr int kOthers = 3;
  Gang() {
    for (int i = 0; i < kOthers; ++i) std::thread([this] {
      uint64_t seen = 0;
      for (;;) {
        std::unique_lock<std::mutex> lock(mutex_);
        wake_.wait(lock, [&] { return turn_ != seen; });
        seen = turn_;
        const auto* work = work_;
        const int count = count_;
        lock.unlock();
        for (int n; (n = next_++) < count;) (*work)(n);
        lock.lock();
        if (!--left_) done_.notify_one();
      }
    }).detach();
  }
  std::mutex mutex_;
  std::condition_variable wake_, done_;
  const std::function<void(int)>* work_ = nullptr;
  std::atomic<int> next_{0};
  int count_ = 0, left_ = 0;
  uint64_t turn_ = 0;
};

const uint16_t* colorsNow = nullptr;

bool follow(Wall& w, int layer) {
  const uint64_t is = numberOf(layer), whole = layer ? is : stir(is, floorOf());
  if (!w.scene || w.scene->is != is || w.scene->twin) {
    // the same place may be painted twice, alive and dead: the one whose colours are nearer
    const Scene* found = nullptr;
    int least = 0;
    for (const auto& s : scenes) if (s.kind != Scene::kCast && s.layer == layer && (s.is == is || s.is == whole)) {
      int far = 0;
      if (s.twin) for (int c = 0; c < 256; ++c) for (int k = 0; k < 15; k += 5) far += std::abs((colorsNow[c] >> k & 31) - (s.colors[c] >> k & 31));
      if (!found || far < least) found = &s, least = far;
      if (!s.twin) break;
    }
    if (found != w.scene) w.made = false, w.canvas = nullptr, w.scene = found, w.is = 0;
  }
  if (!w.scene) return false;
  if (!w.canvas) {
    w.canvas = brings ? brings(w.scene->canvas) : nullptr;
    if (!w.canvas || w.canvas->w % 32 || w.canvas->h % 32 || w.canvas->points.size() != (size_t)w.canvas->w * w.canvas->h ||
        (w.scene->kind == Scene::kWorld && (w.canvas->w != 1024 || w.canvas->h < 1280))) return w.canvas = nullptr, false;
    w.w = w.canvas->w / 4, w.h = w.canvas->h / 4;
    w.is = 0;
  }
  if (w.is != whole) {
    w.is = whole;
    place(w, layer);
    within(w);
    if (!w.made) read(w, layer);
  }
  const auto gain = gains(*w.scene, colorsNow, w.many);
  if (!w.made || gain != w.gain) {
    uint64_t other[4] = {};
    for (int c = 0; c < 256; ++c) if (!w.made || gain[c] != w.gain[c] || (w.scene->whole && gain[0] != w.gain[0])) other[c >> 6] |= 1ull << (c & 63);
    const int bw = (w.w + 15) / 16;
    std::vector<int> todo;
    for (int i = 0; i < (int)w.uses.size(); ++i) {
      bool any = !w.made;
      for (int k = 0; k < 4; ++k) any |= (w.uses[i][k] & other[k]) != 0;
      if (any) todo.push_back(i);
    }
    if (todo.size() > 8) share((int)todo.size(), [&](int n) { bake(w, todo[n] % bw, todo[n] / bw, gain); });
    else for (const int n : todo) bake(w, n % bw, n / bw, gain);
    w.gain = gain;
    w.made = true;
  }
  w.fresco.at = w.at.data();
  w.fresco.across = w.w / 8;
  w.fresco.cloth = w.scene->kind == Scene::kWorld ? 1024 : 0;
  w.fresco.wet = w.scene->wet;
  for (int l = 0; l < Fresco::kLevels; ++l) w.fresco.level[l] = w.level[l].data();
  return true;
}

bool seen[4] = {};

}  // namespace

void forget();
void share(int count, const std::function<void(int)>& work) { Gang::all().run(count, work); }

void paints(const std::vector<uint8_t>& list, Brings bring) {
  for (auto& w : walls) w = Wall{};
  forget();
  scenes.clear();
  brings = std::move(bring);
  size_t at = 4;
  const auto byte = [&] { return at < list.size() ? (int)list[at++] : 0; };
  if (list.size() < 5 || memcmp(list.data(), "FRE1", 4)) return;
  for (int n = byte(); n > 0 && at < list.size(); --n) {
    Scene s;
    for (int i = 0; i < 8; ++i) s.is |= (uint64_t)byte() << 8 * i;
    s.kind = byte(), s.whole = s.kind & 0x80, s.kind &= 15, s.layer = byte(), s.canvas = byte();
    for (auto& c : s.colors) c = byte(), c |= byte() << 8;
    if (s.kind == Scene::kWorld) {
      for (int b = 0; b < 256; ++b) {
        uint32_t key = 0;
        for (int i = 0; i < 4; ++i) key |= (uint32_t)byte() << 8 * i;
        s.blocks.emplace(key, b);
      }
      for (int i = 0; i < 32; ++i) for (int k = 0, v = byte(); k < 8; ++k) s.stirs[i * 8 + k] = v >> k & 1;
      for (int i = 0, many = byte(); i < many; ++i) s.field[byte()] = i + 1;
      s.wet = byte();
    } else {
      int many = byte();
      for (many |= byte() << 8; many > 0 && at < list.size(); --many) {
        Scene::Piece p;
        for (uint8_t* v : {&p.x, &p.y, &p.w, &p.h, &p.ax, &p.ay}) *v = byte();
        s.pieces.push_back(p);
      }
    }
    if (s.layer < 4) scenes.push_back(std::move(s));
  }
  for (auto& a : scenes) for (const auto& b : scenes) a.twin |= &a != &b && a.kind != Scene::kCast && a.kind == b.kind && a.layer == b.layer && a.is == b.is;
}
bool shown = true;
void painted(bool on) { shown = smooth = on; }

int beat = 0;  // of the water

void fresh() {
  ++beat;
  const auto& p = ppufast;
  for (bool& s : seen) s = false;
  if (scenes.empty() || !shown) return;
  // What each part of the picture has: the plane that turns may be below and the sky above it.
  bool want[4] = {};
  const uint16_t* colors = nullptr;
  for (int y : {30, 60, 112, 150, 200}) {
    const auto& l = p.lines[y];
    if (l.io.displayDisable) continue;
    if (!colors || y == 112) colors = reinterpret_cast<const uint16_t*>(l.cgram);
    const auto& b = l.io;
    const bool one = b.bg1.aboveEnable || b.bg1.belowEnable, two = b.bg2.aboveEnable || b.bg2.belowEnable;
    const bool is[4] = {b.bgMode == 7 && one, b.bgMode < 4 && one, b.bgMode < 4 && two, b.bgMode <= 1 && (b.bg3.aboveEnable || b.bg3.belowEnable)};
    for (int n = 0; n < 4; ++n) if (is[n] && !want[n]) want[n] = true, ios[n] = &b;
  }
  if (!colors) return;
  colorsNow = colors;
  for (int l = 0; l < 4; ++l) seen[l] = want[l] && follow(walls[l], l);
}
namespace {
/// How light the water is there: three waves that cross, and where they meet, a glint. 256: as it is painted.
int ripple(float x, float y, float size) {
  static const std::array<float, 1024> wave = [] { std::array<float, 1024> w; for (int i = 0; i < 1024; ++i) w[i] = std::sin(i * 6.2831853f / 1024); return w; }();
  const auto at = [&](float v) { return wave[(int)std::floor(v) & 1023]; };
  // whole turns in the 1024 points of the plane, so that it goes on at the other side
  const float a = at(x * 21 + y * 47 + beat * 9 + 90 * at(x * 9 - y * 5)), b = at(x * 38 - y * 29 - beat * 7 + 120 * at(y * 11 + x * 3)), c = at(y * 83 + x * 12 + beat * 12);
  const float v = a + b + c * .6f, far = size < .5f ? 1 : .5f / size;
  return 256 + (int)((v * 6 + (v > 1.5f ? (v - 1.5f) * 60 : 0)) * far);
}
}  // namespace
bool frescoed() { return seen[0] || seen[1] || seen[2] || seen[3]; }
const Fresco* fresco(int layer) { return seen[layer] ? &walls[layer].fresco : nullptr; }

uint32_t Fresco::near(float x, float y, float size) const {
  const float X = x, Y = y;
  size *= 4;  // in points of the painting
  const int l = size < 1.6f ? 0 : size < 3.2f ? 1 : size < 6.4f ? 2 : 3;
  const float much4 = 4 >> l ? (float)(4 >> l) : .5f;
  x = x * much4 - .5f, y = y * much4 - .5f;
  const int ix = (int)std::floor(x), iy = (int)std::floor(y), fx = (int)((x - ix) * 16), fy = (int)((y - iy) * 16);
  const int m[4] = {(16 - fx) * (16 - fy), fx * (16 - fy), (16 - fx) * fy, fx * fy};
  const auto mix = [&](const uint32_t* c, uint32_t much) {
    uint32_t rb = 0, rb2 = 0, g = 0;
    for (int i = 0; i < 4; ++i) if (c[i] >> 24 || much == 256) rb += (c[i] & 255) * m[i], rb2 += (c[i] >> 16 & 255) * m[i], g += (c[i] >> 8 & 255) * m[i];
    return 0xFF000000u | rb / much | (g / much) << 8 | (rb2 / much) << 16;
  };
  const uint32_t c[4] = {point(ix << l, iy << l, l), point(ix + 1 << l, iy << l, l), point(ix << l, iy + 1 << l, l), point(ix + 1 << l, iy + 1 << l, l)};
  if (!cloth) {
    if (c[0] == c[1] && c[0] == c[2] && c[0] == c[3]) return c[0];
    uint32_t much = 0;
    for (int i = 0; i < 4; ++i) if (c[i] >> 24) much += m[i];
    if (much < 128) return c[0] && c[1] && c[2] && c[3] ? 1 : 0;
    return mix(c, much);
  }
  // the world: what there is, and the ground that goes on under it
  if (!c[0] || !c[1] || !c[2] || !c[3]) return 0;
  const int kind = (c[(fy > 7) * 2 + (fx > 7)] >> 29) - 1;
  int over = 0;
  for (int i = 0; i < 4; ++i) over += (int)(c[i] >> 24 & 31) * m[i];
  over = kind < 0 ? 0 : over * 256 / (31 * 256);
  uint32_t v = over < 250 ? mix(c, 256) : 0;
  if (over > 5) {
    const int side = 256 >> l, row = across * 8 * 4 >> l;
    const uint32_t* from = level[l] + (size_t)((cloth >> l) + kind / 4 * side) * row + kind % 4 * side;
    const int x0 = ix & side - 1, x1 = ix + 1 & side - 1, y0 = (iy & side - 1) * row, y1 = (iy + 1 & side - 1) * row;
    const uint32_t d[4] = {from[y0 + x0], from[y0 + x1], from[y1 + x0], from[y1 + x1]};
    const uint32_t g = mix(d, 256);
    if (over >= 250) v = g;
    else v = 0xFF000000u | ((v & 0xFF00FF) * (256 - over) + (g & 0xFF00FF) * over) >> 8 & 0xFF00FF | ((v & 0xFF00) * (256 - over) + (g & 0xFF00) * over) >> 8 & 0xFF00;
    if (wet >> kind & 1) {
      const uint32_t w = 256 + (ripple(X, Y, size / 4) - 256) * over / 256;
      const auto one = [&](int k) { return std::min<uint32_t>((v >> k & 255) * w >> 8, 255) << k; };
      v = 0xFF000000u | one(0) | one(8) | one(16);
    }
  }
  return v;
}

Figures figures;
bool smooth = true;
namespace {

/// A group of sprites, made bigger once.
struct Cast {
  std::vector<uint32_t> big;  // the top byte, how much there is of it
  bool painted = false;
  int light = 0;              // how bright it was then, all of it
  int sum[3] = {};
};
std::unordered_map<uint64_t, Cast> casts;

}  // namespace

void forget() { casts.clear(); }

void Figures::refine(int from, int to) {
  if (big.empty()) big.resize((size_t)kW * kH * 16);
  for (const auto& p : parts) for (int y = p.y * 4; y < (p.y + p.h) * 4; ++y) std::fill_n(big.begin() + (size_t)y * kW * 4 + p.x * 4, p.w * 4, 0);
  parts.clear();
  // What touches goes together, in cells of 8.
  constexpr int cw = kW / 8, ch = kH / 8;
  static uint8_t cell[ch][cw];
  memset(cell, 0, sizeof cell);
  for (int y = from; y < to; ++y) for (int x = 0; x < kW; ++x) if (color[y][x]) cell[y / 8][x / 8] = 1;
  int spare = 2600;  // points that can be made in one picture
  std::vector<std::pair<int, int>> group;
  for (int cy = 0; cy < ch; ++cy) for (int cx = 0; cx < cw; ++cx) {
    if (cell[cy][cx] != 1) continue;
    group.assign(1, {cx, cy});
    cell[cy][cx] = 2;
    int x0 = cx, x1 = cx, y0 = cy, y1 = cy;
    for (size_t i = 0; i < group.size(); ++i) {
      const auto [gx, gy] = group[i];
      x0 = std::min(x0, gx), x1 = std::max(x1, gx), y0 = std::min(y0, gy), y1 = std::max(y1, gy);
      for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
        const int nx = gx + dx, ny = gy + dy;
        if (nx < 0 || ny < 0 || nx >= cw || ny >= ch || cell[ny][nx] != 1) continue;
        cell[ny][nx] = 2;
        group.push_back({nx, ny});
      }
    }
    static uint8_t mine[ch][cw];
    memset(mine, 0, sizeof mine);
    for (const auto& [gx, gy] : group) mine[gy][gx] = 1;
    int l = kW, r = 0, t = kH, b = 0;  // without what is empty
    for (const auto& [gx, gy] : group) for (int y = std::max(gy * 8, from); y < std::min(gy * 8 + 8, to); ++y) for (int x = gx * 8; x < gx * 8 + 8; ++x) if (color[y][x]) l = std::min(l, x), r = std::max(r, x + 1), t = std::min(t, y), b = std::max(b, y + 1);
    if (r <= l) continue;
    l = std::max(l - 2, 0), t = std::max(t - 2, 0), r = std::min(r + 2, kW), b = std::min(b + 2, kH);
    const int w = r - l, h = b - t;
    const auto has = [&](int x, int y) { return mine[y / 8][x / 8] && color[y][x]; };
    std::vector<uint32_t> is((size_t)w * h);
    uint64_t key = stir(w, h);
    int sum[3] = {};
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
      const bool on = has(l + x, t + y);
      const uint32_t c = on ? shown[t + y][l + x] & 0xFFFFFF : 0;
      is[(size_t)y * w + x] = on ? c | 0xFF000000u : 0;
      key = stir(key, on ? color[t + y][l + x] : 0);
      for (int k = 0; k < 3; ++k) sum[k] += c >> 8 * k & 255;
    }
    const int light = sum[0] + sum[1] + sum[2];
    auto found = casts.find(key);
    for (const auto& s : scenes) {  // painted again
      if (s.kind != Scene::kCast || s.is != key || !brings || (found != casts.end() && found->second.painted)) continue;
      const auto canvas = brings(s.canvas);
      if (!canvas || canvas->w != w * 4 || canvas->h != h * 4) continue;
      Cast c;
      c.painted = true;
      c.big = canvas->points;
      for (auto& v : c.big) v = (v & 0xFF00FF00u) | (v & 255) << 16 | (v >> 16 & 255);  // as the PPU has them, B in the low byte
      for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) if (is[(size_t)y * w + x]) {
        const int was = s.colors[color[t + y][l + x]];
        for (int k = 0; k < 3; ++k) c.sum[k] += (was >> 5 * (2 - k) & 31) * 255 / 31;
      }
      found = casts.insert_or_assign(key, std::move(c)).first;
    }
    if (found == casts.end() || !found->second.painted && light > found->second.light * 5 / 4) {
      if (w * h <= spare) {
        spare -= w * h;
        if (casts.size() > 500) casts.clear();
        Cast c;
        c.light = light;
        std::copy(sum, sum + 3, c.sum);
        c.big = ark_light::enlarge(is, w, h, true);
        found = casts.insert_or_assign(key, std::move(c)).first;
      } else {
        found = casts.end();
      }
    }
    std::vector<uint32_t> plain;
    int gain[3] = {256, 256, 256};
    if (found == casts.end()) plain = ark_light::detail::twice(ark_light::detail::twice(is, w, h), w * 2, h * 2);
    else for (int k = 0; k < 3; ++k) gain[k] = found->second.sum[k] ? (int)((int64_t)sum[k] * 256 / found->second.sum[k]) : 256;
    parts.push_back({l, t, w, h, key});
    const uint32_t* made = plain.empty() ? found->second.big.data() : plain.data();
    for (int y = 0; y < h * 4; ++y) for (int x = 0; x < w * 4; ++x) {
      const uint32_t c = made[(size_t)y * w * 4 + x];
      if (c >> 24 < 128) continue;
      // who of those around is there, for what is in front of it
      int of = -1;
      const int px = l + x / 4, py = t + y / 4, sx = (x & 3) < 2 ? -1 : 1, sy = (y & 3) < 2 ? -1 : 1;
      static const int kTry[9][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {-1, 0}, {0, -1}, {-1, 1}, {1, -1}, {-1, -1}};
      for (int n = 0; n < 9 && of < 0; ++n) {
        const int nx = px + kTry[n][0] * sx, ny = py + kTry[n][1] * sy;
        if (nx >= 0 && ny >= from && nx < kW && ny < to && has(nx, ny)) of = (ny - py + 1) * 3 + nx - px + 1;
      }
      if (of < 0) continue;
      uint32_t v = (uint32_t)(of + 1) << 24;
      for (int k = 0; k < 3; ++k) v |= (uint32_t)std::min<int>((c >> 8 * k & 255) * gain[k] >> 8, 255) << 8 * k;
      big[(size_t)(t * 4 + y) * kW * 4 + l * 4 + x] = v;
    }
  }
}

}  // namespace ark_wide

/// For tools/taller: the number of a background, and the colour of each point of its first 1024 x 1024.
extern "C" uint64_t ark_wide_fresco(int layer, int line, bool world, uint8_t* to) {
  using namespace ark_wide;
  ios[layer] = &ppufast.lines[line].io;
  const uint64_t n = numberOf(layer);
  const Map m = layer ? mapOf(layer) : Map{0, 0, 128, 128, 0, false};
  if (to) for (int y = 0; y < 1024; ++y) for (int x = 0; x < 1024; ++x) to[y * 1024 + x] = x < m.w * 8 && y < m.h * 8 ? colorAt(layer, m, x, y) : 0;
  return layer || world ? n : stir(n, floorOf());
}
/// And the groups of sprites that there were in the last one: the corner and the size of each, and its number; [colors], 512 x 240.
extern "C" int ark_wide_casts(int* where, uint64_t* numbers, const uint8_t** colors) {
  int n = 0;
  for (const auto& p : ark_wide::figures.parts) where[n * 4] = p.x, where[n * 4 + 1] = p.y, where[n * 4 + 2] = p.w, where[n * 4 + 3] = p.h, numbers[n++] = p.is;
  *colors = ark_wide::figures.color[0];
  return n;
}
