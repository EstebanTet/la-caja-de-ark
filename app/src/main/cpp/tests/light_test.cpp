// The light and the enlargement, without a GPU:
//   g++ -std=c++17 -O1 -g -fsanitize=address,undefined -I.. light_test.cpp -lpthread && ./a.out
#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "light/enlarge.h"
#include "light/scene.h"

using namespace ark_light;

static uint32_t dot(int r, int g, int b, int tag) { return r | g << 8 | b << 16 | (uint32_t)tag << 24; }

static void shadows() {
  const int w = 64, h = 48;
  std::vector<uint32_t> p((size_t)w * h, dot(120, 160, 70, kGround));
  for (int y = 10; y < 30; ++y) for (int x = 30; x < 40; ++x) p[(size_t)y * w + x] = dot(200, 40, 40, kActor);
  for (int x = 0; x < 9; ++x) p[x] = dot(255, 255, 255, kOver);
  Scene s;
  s.look(p.data(), w, h, 1, true);
  const auto at = [&](int x, int y, int c) { return (int)s.mask[((size_t)y * w + x) * 4 + c]; };
  assert(at(35, 20, 0) == 255 && !at(20, 20, 0));
  assert(at(3, 0, 2) == 255 && !at(35, 20, 2));
  assert(at(35, 29, 1) > 100 && at(28, 34, 1) > 100 && !at(60, 34, 1));  // at the feet, and to the left and below
  assert(s.day > .9f && s.open > .9f);
  // Without a cut the light changes little by little; a black room is not the open air.
  for (auto& c : p) if ((c >> 24) == kGround) c = dot(8, 8, 16, kGround);
  const float day = s.day;
  s.look(p.data(), w, h, 1, false);
  assert(s.day < day && s.day > day - .1f);
  s.look(p.data(), w, h, 1, true);
  assert(s.day < .01f && s.open < .01f);
  // Actors at every edge, and the picture of the world in high definition.
  for (auto& c : p) c = dot(200, 200, 200, kActor);
  s.look(p.data(), w, h, 1, false);
  s.look(p.data(), w, h, 4, false);
  assert(s.width == w / 4 && s.height == h / 4);
}

static void larger() {
  // A flat colour stays; what is not there is not there; and all sizes will do.
  const std::vector<uint32_t> flat(50 * 3, 0xFF4080C0u);
  const auto f = enlarge(flat, 50, 3);
  assert(f.size() == 50 * 3 * 16);
  for (uint32_t c : f) for (int k = 0; k < 24; k += 8) assert(std::abs((int)(c >> k & 255) - (int)(0xFF4080C0u >> k & 255)) < 14 && c >> 24 == 255);
  std::vector<uint32_t> ball(16 * 16, 0);
  for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) if ((x - 8) * (x - 8) + (y - 8) * (y - 8) < 30) ball[y * 16 + x] = 0xFF2030F0u;
  for (bool figure : {false, true}) {
    const auto b = enlarge(ball, 16, 16, figure);
    assert(!(b[0] >> 24) && b[32 * 64 + 32] >> 24 > 240 && (b[32 * 64 + 32] & 255) > 200);
    const auto half = halve(b, 64, 64);
    assert(half.size() == 32 * 32 && !(half[0] >> 24) && half[16 * 32 + 16] >> 24 > 240);
  }
  assert(enlarge({0xFFFFFFFFu}, 1, 1).size() == 16);
  assert(enlarge({}, 0, 0).empty());
}

int main() {
  shadows();
  larger();
  std::puts("ok");
}
