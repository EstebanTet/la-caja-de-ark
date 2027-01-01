// cofres <rom>: de cada cofre de cada lugar, el número de su bloque cerrado, el de abierto y los puntos de los dos.
// El juego cambia el bloque F0 por el F1 al abrirlo, y al entrar si ya lo estaba.
#include <cstdio>
#include <fstream>
#include <iterator>
#include "light/redrawn.h"
int main(int, char** v) {
  using ark_light::Redrawn;
  std::ifstream f(v[1], std::ios::binary);
  const ark::Bytes data((std::istreambuf_iterator<char>(f)), {});
  const ark::Rom rom(data.data(), data.size());
  for (int map = 0; map < ark::Rom::kMaps; ++map) {
    const auto chests = rom.chests(map);
    if (chests.empty()) continue;
    auto l = Redrawn::load(rom, map);
    Redrawn::Place p;
    if (!Redrawn::draw(l, false, p)) continue;
    for (const auto& c : chests) {
      uint8_t* w = &l.words[0][((size_t)c.y * l.w[0] + c.x) * 2];
      if (c.x >= l.w[0] || c.y >= l.h[0]) continue;
      const uint8_t was[2] = {w[0], w[1]};
      const bool chest = w[0] == 0xF0 && !(w[1] & 1);  // si no, es algo del lugar que esconde una cosa: queda el F9
      for (int both = 0; both < 2; ++both) {
        const auto one = [&] { const auto m = Redrawn::layers(l, both, l.colors.data()); return ark::drawLayers(m, c.x, c.y, 1, 1).rgba; };
        const auto shut = one();
        w[0] = chest ? 0xF1 : 0xF9, w[1] &= 0xFE;
        const auto open = one();
        w[0] = was[0], w[1] = was[1];
        std::printf("%x %d %u %u", map, both, Redrawn::keys(shut, 1, 1)[0], Redrawn::keys(open, 1, 1)[0]);
        for (uint32_t q : shut) std::printf(" %u", q);
        for (uint32_t q : open) std::printf(" %u", q);
        std::puts("");
      }
    }
  }
}
