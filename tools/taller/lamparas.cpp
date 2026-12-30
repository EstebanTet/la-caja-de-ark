// Looks for the drawings of the lights in a game and writes them for ark_lamps.h.
//   g++ -std=c++17 -O2 -Iapp/src/main/cpp tools/taller/lamparas.cpp -o $TALLER/lamparas
//   $TALLER/lamparas <rom> list <tools/taller/lamparas.txt>  > app/src/main/cpp/ark_lamps.inc
//   $TALLER/lamparas <rom> count                              how many there are in each map, by class
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>

#include "ark_lamps.h"
using namespace ark;

static int hot(const Rom::Loaded& m, int layer, int block, int what) {
  int n = 0;
  const uint8_t* four = m.blocks[layer].data() + 8 * block;
  for (int q = 0; q < 4; ++q) {
    const int tile = four[2 * q] | four[2 * q + 1] << 8;
    const uint8_t* bits = m.vram.data() + (tile & 0x3FF) * 32;
    for (int i = 0; i < 64; ++i) {
      const int c = Rom::pixel4([&](uint32_t k) { return bits[k]; }, i & 7, i >> 3);
      if (!c) continue;
      const uint32_t p = m.colors[(tile >> 10 & 7) * 16 + c];
      const int r = p & 255, g = p >> 8 & 255, b = p >> 16 & 255, top = std::max({r, g, b}), low = std::min({r, g, b});
      const bool pure = top > 200 && top - low > 130, white = low > 190;
      n += what == 4 ? white : what == 3 ? pure || white : pure && r >= b && r * 5 >= g * 4 && top - low > 150;
    }
  }
  return n;
}

int main(int n, char** a) {
  std::ifstream f(a[1], std::ios::binary);
  const Bytes data((std::istreambuf_iterator<char>(f)), {});
  const Rom rom(data.data(), data.size());
  if (!std::strcmp(a[2], "count")) {
    for (int map = 4; map < Rom::kMaps; ++map) {
      const auto m = rom.load(map);
      int many[5] = {};
      for (int l = 0; l < 2; ++l) {
        std::map<int, int> known;
        for (size_t i = 0; i + 1 < m.words[l].size(); i += 2) {
          const int b = (m.words[l][i] | m.words[l][i + 1] << 8) & 511;
          if (!known.count(b)) {
            known[b] = 0;
            const uint32_t print = lampPrint(m, l, b);
            for (const LampDrawing& d : kLampDrawings) if (print && d.print == print) known[b] = (int)d.what;
          }
          ++many[known[b]];
        }
      }
      if (many[1] + many[2] + many[3] + many[4]) std::printf("%x %d %d %d %d\n", map, many[1], many[2], many[3], many[4]);
    }
    return 0;
  }
  // Each line: class (5: a window the game lights by itself at night, dark in its data), map (hex), column and row of a light.
  std::ifstream list(a[3]);
  std::map<uint32_t, int> prints;
  for (std::string line; std::getline(list, line);) {
    int what, map, x, y;
    if (std::sscanf(line.c_str(), "%d %x %d %d", &what, &map, &x, &y) != 4) continue;
    const auto m = rom.load(map);
    int best = 0;
    for (int l = 0; l < 2; ++l) {
      if (x >= m.w[l] || y >= m.h[l]) continue;
      const size_t i = 2 * ((size_t)y * m.w[l] + x);
      if (i + 1 >= m.words[l].size()) continue;
      const int b = (m.words[l][i] | m.words[l][i + 1] << 8) & 511, many = hot(m, l, b, what);
      best = std::max(best, many);
      if (what != 5 && many < (what == 4 ? 40 : 6)) continue;
      if (what == 5) {
        int times = 0;  // what is everywhere is no window
        for (size_t k = 0; k + 1 < m.words[l].size(); k += 2) times += ((m.words[l][k] | m.words[l][k + 1] << 8) & 511) == b;
        if (times > 40) continue;
        int holes = 0;  // and it is a hole in a wall
        const uint8_t* four = m.blocks[l].data() + 8 * b;
        for (int i = 0; i < 256; ++i) {
          const uint8_t* bits = m.vram.data() + ((four[2 * (i >> 6)] | four[2 * (i >> 6) + 1] << 8) & 0x3FF) * 32;
          holes += !Rom::pixel4([&](uint32_t k) { return bits[k]; }, i & 7, i >> 3 & 7);
        }
        if (holes < 6 || holes > 200) continue;
      }
      const uint32_t print = lampPrint(m, l, b);
      if (print) prints[print] = what == 5 ? 3 : what;
    }
    if (!best && what != 5) std::fprintf(stderr, "nothing there: %s\n", line.c_str());
  }
  static const char* const kNames[] = {"", "kFlame", "kLamp", "kShine", "kWindow"};
  for (const auto& p : prints) std::printf("{0x%08Xu, Lamp::%s},\n", p.first, kNames[p.second]);
}
