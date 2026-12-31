// Leaves in a folder what the emulator would hand to the screens, for the tests that draw them (ScreensTest.kt).
//   g++ -std=c++17 -O1 -Iapp/src/main/cpp tools/taller/pictures.cpp -o $TALLER/pictures
//   $TALLER/pictures <rom> <dump, without .ram nor .vram> <folder>
#include <cstdio>
#include <fstream>
#include <iterator>

#include <sstream>

#include "ark_panel.h"
#include "ark_plan.h"
#include "light/enlarge.h"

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
  // The plan, and the grounds that it will ask for.
  const std::string plan = ark::planText(rom, ark::Planner(rom), ram.data());
  std::ofstream(to + "plan", std::ios::binary) << plan;
  std::ofstream tales(to + "tales", std::ios::binary);
  for (int i = 0; i < 0xC0; ++i) tales << ark::describe(rom, i) << '\n';
  std::vector<std::string> names = {"font", "box", "spells", "parchment", "roll", "area", "world", "hero"};
  for (int i = 1; i < 0xC0; ++i) names.push_back("icon:" + std::to_string(i));
  // Those of Border in Kotlin.
  for (const char* s : {"10:4:20", "350:10:14", "412:2:8", "373:17:14", "531:35:2", "471:0:2", "558:4:16"}) names.push_back(std::string("scene:") + s + ":15:34");
  std::istringstream lines(plan);
  for (std::string line; std::getline(lines, line);) {
    int r[5];
    if (std::sscanf(line.c_str(), "r\t%d\t%d\t%d\t%d\t%d", r, r + 1, r + 2, r + 3, r + 4) != 5) continue;
    std::string name = "ground";
    for (int v : r) name += ':' + std::to_string(v);
    names.push_back(name + ":16");
    names.push_back(name + ":8");
  }
  for (const std::string& name : names) {
    ark::Picture p = ark::panelPicture(rom, name, ram, vram);
    if (p.rgba.empty()) continue;
    const auto leave = [&](const std::string& as) {
      std::ofstream f(to + as, std::ios::binary);
      f.write(reinterpret_cast<const char*>(&p.w), 4).write(reinterpret_cast<const char*>(&p.h), 4);
      f.write(reinterpret_cast<const char*>(p.rgba.data()), (std::streamsize)p.rgba.size() * 4);
    };
    leave(name);
    if (name.rfind("icon:", 0) == 0) {  // as Core.pixels does it
      p.rgba = ark_light::crisp(ark_light::enlarge(p.rgba, p.w, p.h, false), p.w * 4, p.h * 4, 2);
      p.w *= 8, p.h *= 8;
      leave("x8:" + name);
    }
  }
}
