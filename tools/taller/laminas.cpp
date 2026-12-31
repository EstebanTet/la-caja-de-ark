// Los números de los bloques de las láminas del mundo que se han vuelto a dibujar (app/src/main/cpp/light/redrawn.h):
// con ellos la app sabe dónde va cada trozo, sin llevar nada del juego.
//   g++ -std=c++17 -O2 -I../../app/src/main/cpp laminas.cpp -o laminas
//   ./laminas <rom> <lista> <salida>      lista: mapa (hex), columna, fila y capas (1 o 2) de cada lámina, en su orden
#include <cstdio>
#include <fstream>
#include <iterator>

#include "light/redrawn.h"

int main(int n, char** v) {
  if (n < 4) return 2;
  std::ifstream in(v[1], std::ios::binary), list(v[2]);
  const ark::Bytes data((std::istreambuf_iterator<char>(in)), {});
  const ark::Rom rom(data.data(), data.size());
  std::ofstream out(v[3], std::ios::binary);
  constexpr int side = ark_light::Redrawn::kSide;
  int x, y, layers;
  for (unsigned map; list >> std::hex >> map >> std::dec >> x >> y >> layers;) {
    ark_light::Redrawn::Place p;
    if (!ark_light::Redrawn::draw(rom.load(map), layers == 2, p)) return 1;
    const auto all = ark_light::Redrawn::keys(p.looks[layers == 2].was, p.w, p.h);
    int some = 0;
    for (int i = 0; i < side * side; ++i) {
      const int c = x + i % side, r = y + i / side;
      const uint32_t k = c < p.w && r < p.h ? all[(size_t)r * p.w + c] : 0;
      out.write(reinterpret_cast<const char*>(&k), 4);
      some += k != 0;
    }
    std::printf("%X: %d bloques\n", map, some);
  }
}
