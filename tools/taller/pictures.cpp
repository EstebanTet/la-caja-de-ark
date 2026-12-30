// Leaves in a folder what the emulator would hand to the screens, for the tests that draw them (ScreensTest.kt).
//   g++ -std=c++17 -O1 -Iapp/src/main/cpp tools/taller/pictures.cpp -o $TALLER/pictures
//   $TALLER/pictures <rom> <dump, without .ram nor .vram> <folder>
#include <cstdio>
#include <fstream>
#include <iterator>

#include "ark_panel.h"

static ark::Bytes read(const std::string& name) {
  std::ifstream f(name, std::ios::binary);
  return ark::Bytes((std::istreambuf_iterator<char>(f)), {});
}

int main(int n, char** a) {
  if (n < 4) return 1;
  const ark::Bytes data = read(a[1]), ram = read(std::string(a[2]) + ".ram"), vram = read(std::string(a[2]) + ".vram");
  const ark::Rom rom(data.data(), data.size());
  const std::string to = std::string(a[3]) + '/';
  std::ofstream(to + "text", std::ios::binary) << ark::panelText(rom, ram.data(), vram.data(), 15);
  std::ofstream tales(to + "tales", std::ios::binary);
  for (int i = 0; i < 0xC0; ++i) tales << ark::describe(rom, i) << '\n';
  std::vector<std::string> names = {"font", "box", "spells", "parchment", "roll", "area", "world", "hero"};
  for (int i = 1; i < 0xC0; ++i) names.push_back("icon:" + std::to_string(i));
  // Those of Border in Kotlin.
  for (const char* s : {"10:4:20", "350:10:14", "412:2:8", "373:17:14", "531:35:2", "471:0:2", "558:4:16"}) names.push_back(std::string("scene:") + s + ":15:34");
  for (const std::string& name : names) {
    const ark::Picture p = ark::panelPicture(rom, name, ram, vram);
    if (p.rgba.empty()) continue;
    std::ofstream f(to + name, std::ios::binary);
    f.write(reinterpret_cast<const char*>(&p.w), 4).write(reinterpret_cast<const char*>(&p.h), 4);
    f.write(reinterpret_cast<const char*>(p.rgba.data()), (std::streamsize)p.rgba.size() * 4);
  }
}
