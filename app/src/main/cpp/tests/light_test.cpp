// The light and the enlargement, without a GPU:
//   g++ -std=c++17 -O1 -g -fsanitize=address,undefined -I.. light_test.cpp -lpthread && ./a.out
#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "ark_bag.h"
#include "light/enlarge.h"
#include "light/guise.h"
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
  assert(!at(3, 0, 2) && !at(35, 20, 2) && !at(10, 40, 2));  // nothing shines by itself
  assert(at(35, 29, 3) == 255 && !at(35, 12, 3));               // the feet
  assert(at(35, 29, 1) > 100 && at(28, 34, 1) > 100 && !at(60, 34, 1));  // at the feet, and to the left and below
  assert(s.day > .9f && s.open > .9f);
  // In the air: nothing at the feet, and its shadow, where it falls.
  s.look(p.data(), w, h, 1, true, {}, {{35, 41, 8, 0, 0}});
  assert(!at(35, 29, 1) && !at(35, 29, 3) && at(35, 42, 3) == 255 && at(29, 44, 1) > 100);
  s.look(p.data(), w, h, 1, true, {}, {{5, 41, 8, 0, 0}});  // it is of somebody else
  assert(at(35, 29, 3) == 255);
  // Somebody goes by below somebody else, and what falls is of the one below: the other keeps its shadow.
  {
    auto two = std::vector<uint32_t>((size_t)w * h, dot(120, 160, 70, kGround));
    for (int y = 4; y < 20; ++y) for (int x = 30; x < 40; ++x) two[(size_t)y * w + x] = dot(200, 40, 40, kActor);
    for (int y = 24; y < 40; ++y) for (int x = 30; x < 40; ++x) two[(size_t)y * w + x] = dot(40, 40, 200, kActor);
    Scene t;
    t.look(two.data(), w, h, 1, true, {}, {{35, 40, 8, 0, 0}});
    const auto foot = [&](int x, int y) { return (int)t.mask[((size_t)y * w + x) * 4 + 3]; };
    assert(foot(35, 19) == 255);
  }
  // Two who touch: the shadow of the one behind is at his own feet, not at those of the other.
  {
    auto two = std::vector<uint32_t>((size_t)w * h, dot(120, 160, 70, kGround));
    std::vector<uint8_t> whose(two.size(), 0);
    for (int y = 4; y < 20; ++y) for (int x = 44; x < 54; ++x) two[(size_t)y * w + x] = dot(200, 40, 40, kActor), whose[(size_t)y * w + x] = 2;
    for (int y = 14; y < 32; ++y) for (int x = 34; x < 44; ++x) two[(size_t)y * w + x] = dot(40, 40, 200, kActor), whose[(size_t)y * w + x] = 1;
    Scene one, each;
    one.look(two.data(), w, h, 1, true);
    each.look(two.data(), w, h, 1, true, {}, {}, whose.data(), {{34, 14, 44, 32}, {44, 4, 54, 20}});
    const size_t below = (size_t)33 * w + 46, his = (size_t)19 * w + 49;
    assert(one.mask[below * 4 + 1] > 100 && !each.mask[below * 4 + 1]);
    assert(each.mask[his * 4 + 3] == 255 && each.mask[((size_t)31 * w + 39) * 4 + 3] == 255);
  }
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

// Only the lights the game has give light, though there be things as yellow.
static void lamps() {
  const int w = 128, h = 96;
  std::vector<uint32_t> p((size_t)w * h, dot(90, 80, 70, kGround));
  const auto paint = [&](int x0, int y0, int wide, int high, uint32_t c) { for (int y = 0; y < high; ++y) for (int x = 0; x < wide; ++x) p[(size_t)(y0 + y) * w + x0 + x] = c; };
  paint(20, 20, 8, 8, dot(255, 180, 20, kGround));   // a torch
  paint(80, 20, 8, 8, dot(255, 180, 20, kGround));   // a pot of honey
  paint(48, 64, 32, 16, dot(255, 255, 255, kGround));  // a window, in two blocks
  const auto g = [](int x, int y, int what) { return Glow{(int16_t)x, (int16_t)y, (uint8_t)what}; };
  Scene s;
  const auto shines = [&](int x, int y) { return s.mask[((size_t)y * w + x) * 4 + 2] > 200; };
  s.look(p.data(), w, h, 1, true, {g(16, 16, Glow::kFlame), g(48, 64, Glow::kWindow), g(64, 64, Glow::kWindow)});
  assert(shines(24, 24) && !shines(84, 24) && !shines(17, 17) && shines(60, 70));
  assert(s.lamps.size() == 1 && s.lamps[0].flame && std::abs(s.lamps[0].x - 24) < 1 && s.lamps[0].r > s.lamps[0].b * 2);
  assert(s.windows.size() == 1 && s.windows[0].left == 48 && s.windows[0].right == 80 && s.windows[0].sill == 80);
  // Put out, it is none; outside the picture it still is; and there may be many.
  paint(20, 20, 8, 8, dot(40, 40, 40, kGround));
  s.look(p.data(), w, h, 1, false, {g(16, 16, Glow::kFlame), g(-40, 16, Glow::kLamp)});
  assert(s.lamps.size() == 1 && s.lamps[0].x == -32);
  std::vector<Glow> many;
  for (int i = 0; i < 40; ++i) many.push_back(g(-600 + i * 40, -20, Glow::kFlame));
  s.look(p.data(), w, h, 1, false, many);
  assert(s.lamps.size() == Scene::kLamps);
  for (const auto& l : s.lamps) assert(l.much >= 0 && l.much <= 1);
}

/// A place that comes out of the dark is as bright as it will be; and what is nearly black says nothing.
static void fades() {
  const int w = 64, h = 64;
  const auto picture = [&](float much) { return std::vector<uint32_t>(w * h, dot(120 * much, 110 * much, 90 * much, 1)); };
  Scene whole, dim;
  whole.look(picture(1).data(), w, h, 1, true);
  dim.look(picture(.1f).data(), w, h, 1, true, {}, {}, nullptr, {}, .1f);
  assert(dim.day == 0);
  dim.look(picture(.5f).data(), w, h, 1, false, {}, {}, nullptr, {}, .5f);  // the first that is seen counts whole
  assert(whole.day > .3f && std::abs(whole.day - dim.day) < .03f);
  dim.look(picture(.1f).data(), w, h, 1, false, {}, {}, nullptr, {}, .1f);
  assert(std::abs(whole.day - dim.day) < .03f);
}

/// What is painted as it is seen is left as it is.
static void asSeen() {
  const uint32_t none[16] = {}, his[16] = {0, 0x102030, 0x405060}, now[16] = {0, 0x302010, 0x605040};
  ark_light::Guise g;
  ark_light::wears(none, his, now, g);
  assert(!g.other && g.gain[0] == 1 && g.add[0] == 0);
  ark_light::wears(his, none, now, g);
  assert(g.other);
}

/// The bag of the gems: yellow, with its line round it, and nothing at the corners or outside.
static void bag() {
  std::vector<uint32_t> p(80 * 80);
  ark::bag::draw(p.data(), 80, 80, 8, 8);
  assert(!p[0] && !p[79 * 80 + 79]);
  const uint32_t skin = p[(8 + 12 * 4 + 2) * 80 + 8 + 13 * 4];  // at the right of the G
  assert((skin & 255) > 200 && (skin >> 8 & 255) > 200 && (skin >> 16 & 255) < 90);
  for (int x = 0; x < 80; ++x) assert(!p[x] && !p[79 * 80 + x] && !p[x * 80 + 79]);
  ark::bag::draw(p.data(), 80, 80, 70, -60);  // cut by the edge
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
    // Larger still, and nearly all of it either is there or is not.
    for (int times : {2, 4}) {
      const auto c = crisp(b, 64, 64, times);
      const size_t side = 64 * times;
      assert(c.size() == side * side && !(c[0] >> 24) && c[side * side / 2 + side / 2] >> 24 > 240);
      size_t between = 0;
      for (uint32_t v : c) between += v >> 24 > 25 && v >> 24 < 230;
      assert(between < side * side / 40);
    }
    const auto half = halve(b, 64, 64);
    assert(half.size() == 32 * 32 && !(half[0] >> 24) && half[16 * 32 + 16] >> 24 > 240);
  }
  assert(enlarge({0xFFFFFFFFu}, 1, 1).size() == 16);
  assert(enlarge({}, 0, 0).empty() && crisp({}, 0, 0, 4).empty());
}

int main() {
  fades();
  asSeen();
  bag();
  shadows();
  lamps();
  larger();
  std::puts("ok");
}
