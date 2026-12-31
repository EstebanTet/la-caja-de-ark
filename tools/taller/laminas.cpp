// Los números de los bloques de las láminas del mundo que se han vuelto a dibujar (app/src/main/cpp/light/redrawn.h):
// con ellos la app sabe dónde va cada trozo, sin llevar nada del juego.
//   g++ -std=c++17 -O2 -I../../app/src/main/cpp laminas.cpp -o laminas
//   ./laminas <rom> <lista> <salida>
// Cada línea de la lista es una lámina, en su orden: mapa (hex), columna, fila y capas (1 o 2). Las de remate, hechas de
// trozos, empiezan con «=» y siguen con una línea por trozo: + mapa columna fila capas ancho alto columna-fila-en-la-lámina
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

#include "light/redrawn.h"

int main(int n, char** v) {
  if (n < 4) return 2;
  std::ifstream in(v[1], std::ios::binary), list(v[2]);
  const ark::Bytes data((std::istreambuf_iterator<char>(in)), {});
  const ark::Rom rom(data.data(), data.size());
  std::ofstream out(v[3], std::ios::binary);
  constexpr int side = ark_light::Redrawn::kSide;
  std::vector<ark_light::Redrawn::Keys> sheets;
  for (std::string line; std::getline(list, line);) {
    std::istringstream words(line);
    if (line.empty()) continue;
    if (line[0] == '=') {
      sheets.emplace_back(side * side, 0);
      continue;
    }
    const bool piece = line[0] == '+';
    if (piece) words.get();
    unsigned map;
    int x, y, layers, w = side, h = side, toX = 0, toY = 0;
    if (!(words >> std::hex >> map >> std::dec >> x >> y >> layers) || (piece && (sheets.empty() || !(words >> w >> h >> toX >> toY)))) return 1;
    if (toX < 0 || toY < 0 || toX + w > side || toY + h > side) return 1;
    if (!piece) sheets.emplace_back(side * side, 0);
    ark_light::Redrawn::Place p;
    if (!ark_light::Redrawn::draw(rom.load(map), layers == 2, p)) return 1;
    const auto all = ark_light::Redrawn::keys(p.looks[layers == 2].was, p.w, p.h);
    for (int r = 0; r < h; ++r) {
      for (int c = 0; c < w; ++c) {
        if (x + c < p.w && y + r < p.h) sheets.back()[(size_t)(toY + r) * side + toX + c] = all[(size_t)(y + r) * p.w + x + c];
      }
    }
  }
  for (const auto& s : sheets) {
    out.write(reinterpret_cast<const char*>(s.data()), s.size() * 4);
    std::printf("%d bloques\n", (int)std::count_if(s.begin(), s.end(), [](uint32_t k) { return k != 0; }));
  }
}
