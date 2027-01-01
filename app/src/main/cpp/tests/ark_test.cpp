// On a computer: g++ -std=c++17 -I.. ark_test.cpp -o /tmp/ark_test && /tmp/ark_test [ROM...]
// With no ROM, only what can be tested without one.
#include "ark_reel.h"
#include "../light/pace.h"
#include "../light/crowd.h"
#include "../light/figures.h"
#include "../light/living.h"
#include "../light/carried.h"
#include "../light/things.h"
#include "../ark_price.h"
#include "../ark_balance.h"
#include "ark_tell.h"
#include "ark_type.h"
#include "../ark_panel.h"
#include "../ark_song.h"
#include "../ark_plan.h"
#include "../ark_words.h"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <set>

using namespace ark;

#undef assert
#define assert(x) ((x) ? (void)0 : (std::printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #x), std::exit(1)))

Bytes blank(const char* title) {
  Bytes d(0x400000, 0);
  std::memcpy(d.data() + 0xFFC0, title, 12);
  return d;
}

void unpacking() {
  Bytes d = blank("TERRANIGMA S");
  // "abc", three back twice over itself, "d", the end.
  // flags: 1 b, 1 c, 00 10 (4 bytes, 3 back), 1 d, 01 (long: 2 back, 7+... ), 01 end
  const uint8_t packed[] = {0, 11, 0, 'a', 0b11001010, 'b', 'c', 253, 'd', 0b10000000, 0xFF, 0xF1};
  std::copy(packed, packed + sizeof packed, d.begin() + 0x100);
  const Rom r(d.data(), d.size());
  const Bytes out = r.unpack(0xC00100);
  // a b c abca d, then 3 bytes from 2 back
  assert(std::string(out.begin(), out.end()) == "abcabcadada");
}

void unknown() {
  const Bytes d = blank("CHRONO TRIGG");
  const Rom r(d.data(), d.size());
  assert(!r.ok());
  assert(!Rom(d.data(), 100).ok());
  const Bytes ram(0x20000, 0), vram(0x10000, 0);
  assert(panelText(r, ram.data(), vram.data(), 15).empty());
  assert(panelPicture(r, "font", ram, vram).rgba.empty());
}

void nothingPlayed() {
  // Memory full of nonsense must never read out of place.
  const Bytes d = blank("TERRANIGMA P");
  const Rom r(d.data(), d.size());
  const Planner planner(r);
  uint32_t seed = 1;
  for (int turn = 0; turn < 60; ++turn) {
    Bytes ram(0x20000), vram(0x10000);
    for (auto& b : ram) b = (uint8_t)((seed = seed * 1103515245 + 12345) >> 16);
    for (auto& b : vram) b = (uint8_t)((seed = seed * 1103515245 + 12345) >> 16);
    // Every other time it looks like a game.
    if (turn & 1) ram[0x656] = 5, ram[0xDEA] = 0, ram[0xDEB] = 0x10, ram[0x47F] = 0, ram[0x47E] = 0x20;
    if (turn & 2) ram[0x826] = 0, ram[0x827] = (uint8_t)(turn % 9), ram[0x82A] = 0, ram[0x82B] = (uint8_t)(turn % 7);
    panelText(r, ram.data(), vram.data(), 15);
    planText(r, planner, ram.data());
    for (const char* name : {"area", "world", "hero", "icon:300", "icon:-1", "x", "ground:20:0:0:9:9:16", "ground:9999:-4:7:900:9:8", "ground:3:0:0:1:1:3"}) panelPicture(r, name, ram, vram);
  }
}

void real(const char* path) {
  std::ifstream f(path, std::ios::binary);
  const Bytes d((std::istreambuf_iterator<char>(f)), {});
  const Rom r(d.data(), d.size());
  assert(r.ok());
  const bool es = r.language() == Language::kSpanish;
  assert(r.itemName(0x10) == (es ? "Bulbo Curativo" : "S.Bulb"));
  assert(r.itemName(0x81) == (es ? "Lanza Diamante" : "CrySpear"));
  assert(r.bcd(r.tables().levels + 11, 3) == 38);  // from level 1 to 2
  // The two worlds of the cover: sea all around, and land in the middle of Africa in both.
  for (const bool above : {true, false}) {
    const Picture e = r.earth(above, 4);
    assert(e.w == 1024 && e.h == 1024 && e.rgba[0] != e.rgba[(size_t)460 * 1024 + 150]);
    // In strips it is the same world; and out of it there is none.
    const std::string world = above ? "earth:" : "under earth:";
    const Picture strip = panelPicture(r, world + "3", {}, {}), whole = r.earth(above, 16);
    assert(strip.w == 4096 && strip.h == 512 && std::equal(strip.rgba.begin(), strip.rgba.end(), whole.rgba.begin() + (size_t)4096 * 512 * 3));
    assert(panelPicture(r, world + "8", {}, {}).rgba.empty() && panelPicture(r, world + "-1", {}, {}).rgba.empty());
  }
  for (const char* name : {"icon:16", "logo", "big logo", "font", "box", "spells", "parchment", "roll"}) {
    const Picture p = panelPicture(r, name, {}, {});
    assert(p.w > 0 && p.rgba.size() == (size_t)p.w * p.h);
    assert(std::set<uint32_t>(p.rgba.begin(), p.rgba.end()).size() > 2);
  }
  // Every map there is has its plan, and says it without reading out of place.
  const Planner planner(r);
  Bytes ram(0x20000);
  ram[0x656] = 5, ram[0x657] = 30, ram[0xDEB] = 0x10;
  std::fill(ram.begin() + 0x180E0, ram.begin() + 0x18150, 0xFF);
  int plans = 0, towns = 0;
  for (int map = 0x10; map < Rom::kMaps; ++map) {
    ram[0x47E] = (uint8_t)map, ram[0x47F] = (uint8_t)(map >> 8);
    const std::string t = planText(r, planner, ram.data());
    plans += t.find("\nr\t") != std::string::npos;
    towns += t.rfind("p\t1", 0) == 0;
  }
  assert(plans > 500 && towns > 100);
  const auto none = [](int) { return false; };
  int door = -1;
  assert(planner.town(0x10, none, &door) == 0xA && door > 0);  // the house of the Elder is in Krista
  assert(planner.plan(0x10, none).name == (es ? "Krista" : "Crysta"));
  const Plan tower = planner.plan(0x101, none);
  assert(!tower.town && tower.rooms.size() > 2 && !tower.links.empty());
  // Who lives there: all of them can be drawn, and the knight with the shield is worth what it is.
  const Actors actors(r);
  assert(actors.monster(39) == "24\t170\t59\t57");
  int drawn = 0;
  for (int set = -6; set < Actors::kSets; ++set) {
    const auto moves = actors.movements(set);
    for (size_t m = 0; m < moves.size(); m += 7) {
      if (moves[m].frames.empty()) continue;
      const Picture p = actors.picture(set, (int)m, 0);
      assert(p.w == moves[m].w && p.h == moves[m].h && p.rgba.size() == (size_t)p.w * p.h);
      drawn += std::any_of(p.rgba.begin(), p.rgba.end(), [](uint32_t c) { return c != 0; });
    }
  }
  std::printf("%d movements\n", drawn);
  assert(drawn > 500 && actors.picture(999, 0, 0).w == 0 && actors.about(-9).empty());
  // Every song fits in the sound chip and has an end or a way round; the one of the village goes round after 105 s.
  const Songs songs(r);
  for (int i = 1; i < Songs::kSongs; ++i) {
    Bytes sound(0x10000);
    assert(songs.load(i, sound.data()));
    const auto l = songs.length(i);
    assert(l.once > .5 && l.once < 400 && (!l.loops || l.again < l.once));
  }
  assert((int)songs.length(3).once == 105 && songs.length(3).loops && !songs.length(58).loops);
  std::printf("%d plans, %d of towns\n", plans, towns);
  // The magic rocks: 73 lie about, each with a flag of its own, and there is a drawing of them.
  {
    const Picture rock = r.rock();
    assert(rock.w == 16 && std::count_if(rock.rgba.begin(), rock.rgba.end(), [](uint32_t c) { return c && (c >> 16 & 255) > (c & 255); }) > 60);
    assert(!rock.rgba[0] && !rock.rgba[255]);
    Bytes ram(0x20000, 0);
    ram[0x7ED] = 0x12, ram[0x7EE] = 1, ram[0x7E0 + 9] = 2, ram[0x656] = 1, ram[0x691] = 0;
    const Game g(r, ram.data());
    assert(g.rocks() == 112 && g.rocksFound() == 1 && g.flag(0x949) && g.done() == 0);
    ram[0x690] = 0x15;
    assert(g.done() > 0 && g.done() < 100);
  }
  // In the woods the crowns stand before the snow. The mist of a town in ruins and its light do not.
  assert(r.among(0x172) && r.among(0x189) && !r.among(0x1A5) && !r.among(0x47) && !r.among(0x87));
  {
    const Picture wood = r.scenery(0x172, 29, 11, 2, 1);
    assert(wood.rgba[15 * 32 + 16] != r.scenery(0x172, 27, 11, 2, 1).rgba[15 * 32 + 16]);
  }
  std::printf("%s: %s\n", path, es ? "Spanish" : "English");
}

// Somebody of level 5 beats a monster of level 8, and is hit.
/// The tricks, each on its own.
void easing() {
  Bytes d = blank("TERRANIGMA S");
  d[0xDBC00 + 8] = 8;
  const Rom r(d.data(), d.size());
  for (const int ease : {0, (int)kFull, (int)kStrong, (int)kLearn, (int)kRich, (int)kMagic, (int)kRun, (int)kForce, kForce | kStrong}) {
    Bytes ram(0x20000, 0);
    const auto put = [&](int a, int v) { ram[a] = (uint8_t)v, ram[a + 1] = (uint8_t)(v >> 8); };
    const auto life = [&] { return ram[0x1102A + 0x1040] | ram[0x1102B + 0x1040] << 8; };
    put(0x656, 5), put(0x657, 90), put(0x65D, 60), put(0xDEA, 0x1000), put(0x47E, 0x101);
    put(0xC24, 0x1000), put(0xC26, 0x1040), put(0x11022 + 0x1040, 0xBC00), put(0x1102A + 0x1040, 300);
    ram[0x18080] = 3, ram[0x18081] = 1, ram[0x18082] = 4, ram[0x18083] = 5;
    Balance b;
    b.after(r, ram.data(), Climb::kAsMade, ease);
    put(0x1102A + 0x1040, 280), put(0x65D, 30), put(0x694, 0x50), put(0x18080, 0), ram[0x18083] = 4;
    b.after(r, ram.data(), Climb::kAsMade, ease);
    const Game g(r, ram.data());
    assert(g.life() == (ease == kFull ? 90 : 30));
    assert(life() == (ease & kStrong ? 260 : 280));
    assert(g.gems() == (ease == kRich ? 100u : 50u));
    assert(ram[0x18080] == (ease == kMagic ? 3 : 0) && ram[0x18081] == (ease == kMagic ? 1 : 0) && ram[0x18083] == (ease == kMagic ? 5 : 4));
    // The same hit, of a spell.
    const int before = life();
    put(0x97C, 0x810), put(0x1102A + 0x1040, before - 20);
    b.after(r, ram.data(), Climb::kAsMade, ease);
    assert(life() == before - 20 * (1 + !!(ease & kStrong) + !!(ease & kForce)));
    put(0x97C, 0);
    put(0x1102A + 0x1040, 1);  // the last point is for the next hit
    b.after(r, ram.data(), Climb::kAsMade, ease);
    assert(life() == 1);
    put(0x1102A + 0x1040, 0), put(0x690, 0x20);
    b.after(r, ram.data(), Climb::kAsMade, ease);
    assert(g.experience() == (ease == kLearn ? 40u : 20u) && life() == 0);
    put(0x65D, 0);  // who falls, falls
    b.after(r, ram.data(), Climb::kAsMade, ease);
    assert(g.life() == 0);
    // Running: the other way round while the button is held, and not with somebody in front.
    const uint32_t left = 1 << 6, y = 1 << 1;
    put(0xC24, 0);
    put(0x65D, 9);
    assert(run(r, ram.data(), left) == (left | y) && run(r, ram.data(), left | y) == left && run(r, ram.data(), y) == y);
    put(0x634 + 2 * 3, 0x20), put(0x634 + 2 * 4, 0x4000);  // the button changed in the game
    assert(run(r, ram.data(), left) == (left | 1 << 10));
    put(0x634 + 2 * 3, 0x4000), put(0x634 + 2 * 4, 0x20);
  }
}

void climbing() {
  assert(Balance::more(100, 8, 8) == 50 && Balance::more(100, 5, 8) == 200 && Balance::more(100, 1, 40) == 200);
  assert(Balance::more(100, 9, 8) == 0 && Balance::more(100, 1, 0) == 0);
  assert(Balance::back(30, 10) == 10 && Balance::back(30, 0) == 0);
  Bytes d = blank("TERRANIGMA S");
  d[0xDBC00 + 8] = 8;
  const Rom r(d.data(), d.size());
  for (const Climb climb : {Climb::kAsMade, Climb::kEven, Climb::kGentle}) {
    Bytes ram(0x20000, 0);
    const auto put = [&](int a, int v) { ram[a] = (uint8_t)v, ram[a + 1] = (uint8_t)(v >> 8); };
    put(0x656, 5), put(0x657, 90), put(0x65D, 60), put(0xDEA, 0x1000), put(0x47E, 0x101);
    put(0xC24, 0x1000), put(0xC26, 0x1040), put(0x11022 + 0x1040, 0xBC00), put(0x1102A + 0x1040, 20);
    Balance b;
    b.after(r, ram.data(), climb);
    put(0x1102A + 0x1040, 0), put(0x690, 0x9990), put(0x65D, 30);  // 9990 at once: the carry too
    b.after(r, ram.data(), climb);
    const Game g(r, ram.data());
    assert((int)g.experience() == (climb == Climb::kAsMade ? 9990 : 29970));
    assert(g.life() == (climb == Climb::kGentle ? 40 : 30));
    put(0x690, 0x9999), ram[0x692] = 9;  // of something that nobody has beaten
    b.after(r, ram.data(), climb);
    assert(g.experience() == 99999);
    put(0x65D, 0);
    b.after(r, ram.data(), climb);
    assert(g.life() == 0);
  }
}

// The translation mended: all or nothing, and back to what it was.
// The names that the game cuts, whole and as they are.
void naming(const char* path) {
  std::ifstream f(path, std::ios::binary);
  const std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)), {});
  const ark::Rom rom(b.data(), b.size());
  std::vector<std::string> cut, whole;
  for (int i = 0; i < 0x400; ++i) cut.push_back(rom.mapName(i));
  ark::Rom::wholeNames = true;
  for (int i = 0; i < 0x400; ++i) whole.push_back(rom.mapName(i));
  ark::Rom::wholeNames = false;
  int changed = 0, stops = 0;
  for (size_t i = 0; i < cut.size(); ++i) {
    changed += cut[i] != whole[i];
    stops += !whole[i].empty() && whole[i].back() == '.';
    assert(cut[i].empty() == whole[i].empty());
  }
  assert(changed > 5 && stops == 0);
}

void mending(const char* path) {
  std::ifstream f(path, std::ios::binary), g("../assets/ark/texto-es.bin", std::ios::binary);
  Bytes d((std::istreambuf_iterator<char>(f)), {});
  const Bytes list((std::istreambuf_iterator<char>(g)), {}), was = d;
  assert(!list.empty());
  Words words;
  assert(!words.put(d.data(), d.size(), true));
  words.read(list.data(), list.size());
  assert(!words.put(d.data(), d.size(), false) && d == was);
  const bool es = Rom(d.data(), d.size()).language() == Language::kSpanish;
  assert(words.put(d.data(), d.size(), true) == es && (d != was) == es);
  if (!es) return;
  assert(Rom(d.data(), d.size()).at(0xC38A88 + 2) == 0x59);  // Krysta
  assert(!words.put(d.data(), d.size(), true));
  // In the middle of each text: always at the beginning of a letter, and never out of it.
  for (size_t i = 0; i + 6 < list.size(); i += 6 + list[i + 3]) {
    const uint32_t at = list[i] | list[i + 1] << 8 | list[i + 2] << 16;
    for (uint32_t k = 0; k <= list[i + 3]; ++k) {
      Bytes w(0x2000, 0);
      w[0xDC0] = (uint8_t)(at + k), w[0xDC1] = (uint8_t)((at + k) >> 8), w[0xDC2] = (uint8_t)(0xC0 | (at + k) >> 16);
      words.settle(d.data(), w.data());
      const uint32_t now = (at & 0xFF0000) | w[0xDC1] << 8 | w[0xDC0];
      assert(now >= at + k && now <= at + k + 1 && now <= at + list[i + 3]);
      uint32_t p = at;
      while (p < now) p += d[p] == 0xE5 || d[p] == 0xE6 ? 2 : 1;
      assert(p == now);
    }
  }
  assert(words.put(d.data(), d.size(), false) && d == was);
  d[list[0] | list[1] << 8 | list[2] << 16] ^= 1;
  const Bytes other = d;
  assert(!words.put(d.data(), d.size(), true) && d == other);
}

/// A window written with the letters of the game, read back and written with others.
void dressing(const char* path) {
  std::ifstream f(path, std::ios::binary);
  Bytes d((std::istreambuf_iterator<char>(f)), {});
  const Bytes was = d;
  const Rom r(d.data(), d.size());
  const Picture font = r.font();
  Type type;
  type.learn(r);
  constexpr int kLine = 240, w = 240, h = 80;
  const uint32_t blue = 0xFF000050, white = 0xFFFFFFFF, black = 0xFF000000;
  std::vector<int> all;
  for (int c = 0; c < 128; ++c) {
    bool ink = false;
    for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) ink |= font.rgba[(size_t)(c / 16 * 16 + y) * 256 + c % 16 * 16 + x] == white;
    if (ink && *r.letter((uint8_t)c)) all.push_back(c);
  }
  assert(all.size() > 70);
  auto face = std::make_shared<Face>();
  face->much.assign((size_t)128 * Face::kW * Face::kH, 0);
  face->wide.fill(6 * 64);
  for (int c : all) for (int y = Face::kTop - 6; y < Face::kTop + 60; ++y) face->much[((size_t)c * Face::kH + y) * Face::kW + Face::kLeft] = 255;
  int wrong = 0;
  for (size_t from = 0; from < all.size(); from += 17) {
    std::vector<uint32_t> p((size_t)kLine * h, blue);
    std::vector<int> put;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) if (y < 8 || y >= h - 8 || x < 8 || x >= w - 8) p[(size_t)y * kLine + x] = white;
    const std::vector<uint32_t> empty = p;
    for (size_t i = 0; i < 17 && from + i < all.size(); ++i) {
      const int c = all[from + i];
      put.push_back(c);
      for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 12; ++x) {
          const uint32_t dot = font.rgba[(size_t)(c / 16 * 16 + y) * 256 + c % 16 * 16 + x];
          if (dot == white || dot == black) p[(size_t)(24 + y) * kLine + 10 + i * 12 + x] = dot;
        }
      }
    }
    auto q = p;
    const auto over = type.dress(q.data(), kLine, w, h, false, Dye{}, face);
    assert(over && over->size() == (size_t)w * h * 16);
    const auto read = type.codes();
    assert(read.size() == put.size());
    for (size_t i = 0; i < put.size(); ++i) wrong += read[i] != put[i];
    assert(q == empty);  // nothing is left of them
    size_t ink = 0;
    for (uint32_t c : *over) ink += c == white;
    assert(ink == put.size() * 66);  // and none of the others is cut
    auto again = p;
    assert(type.dress(again.data(), kLine, w, h, false, Dye{}, face) == over);
    Dye paper;
    paper.box = paper.paper = true, paper.from = 0xE2CC98, paper.to = 0xEEDCB0, paper.ink = 0x3A2412;
    again = p;
    assert(!type.dress(again.data(), kLine, w, h, false, paper, nullptr));
    assert(again[0] == white && again[(size_t)12 * kLine + 100] != blue);
  }
  assert(wrong <= 2);  // those which are the same drawing
  std::vector<uint32_t> none((size_t)kLine * h, 0), odd = none;
  type.dress(none.data(), kLine, w, h, true, Dye{}, face);
  assert(none == odd);
  uint32_t seed = 7;
  for (auto& c : odd) c = (seed = seed * 1103515245 + 12345) & 0x10000 ? white : black;
  type.dress(odd.data(), kLine, w, h, false, Dye{}, face);

  // The screen of what is saved: «Sin dat» is completed, only there, and its title is read from what is drawn.
  const auto written = [&](const std::vector<int>& codes) {
    std::vector<uint32_t> p((size_t)kLine * h, 0);
    for (size_t i = 0; i < codes.size(); ++i) {
      for (int y = 0; y < 16; ++y) for (int x = 0; x < 12; ++x) if (font.rgba[(size_t)(codes[i] / 16 * 16 + y) * 256 + codes[i] % 16 * 16 + x] == white) p[(size_t)(24 + y) * kLine + 10 + i * 12 + x] = white;
    }
    return p;
  };
  auto cut = written(Type::spell("Sin dat"));
  type.dress(cut.data(), kLine, w, h, true, Dye{}, face);
  assert(type.codes().size() == 6);
  cut = written(Type::spell("Sin dat"));
  type.dress(cut.data(), kLine, w, h, true, Dye{}, face, true);
  assert(type.codes().size() == 8);
  cut = written(Type::spell("Copiar datos"));
  type.dress(cut.data(), kLine, w, h, true, Dye{}, face, true);
  assert(type.codes().size() == 11);
  for (const int c : Type::spell("Records")) {
    uint16_t rows[16] = {};
    for (int y = 0; y < 16; ++y) for (int x = 0; x < 14; ++x) if (font.rgba[(size_t)(c / 16 * 16 + y) * 256 + c % 16 * 16 + x] == white) rows[y] |= (uint16_t)(1 << (x + 1));
    assert(type.code(rows) == c);
  }
  {  // the letters of the name of a place: each one in its own box, with nothing cut at its edges
    const auto apart = Type::apart(Type::spell("Mg"), 0xF8F8F8, *face);
    const int across = 2 * Type::kApartW * 4, down = Type::kApartH * 4;
    assert((int)apart->size() == across * down);
    for (int n = 0; n < 2; ++n) {
      int some = 0;
      for (int y = 0; y < down; ++y) for (int x = 0; x < across / 2; ++x) some += (*apart)[(size_t)y * across + n * across / 2 + x] != 0;
      assert(some > 100);
    }
  }
  const auto title = Type::title(Type::spell("Records"), 0xD0B870, *face, true);
  int left = 1024, right = 0;
  for (size_t i = 0; i < title->size(); ++i) if ((*title)[i] >> 24) left = std::min(left, (int)(i % 1024)), right = std::max(right, (int)(i % 1024));
  assert(left > 200 && right - left > 16 * 24 && std::abs(left - (1024 - 18 * 24) / 2) < 8);  // in the middle

  Boxes boxes;
  Dye wine;
  wine.box = true, wine.menuFrom = 0x240810, wine.menuTo = 0x481420;
  boxes.paint(d.data(), d.size(), wine);
  size_t changed = 0;
  for (size_t i = 0; i < d.size(); ++i) if (d[i] != was[i]) ++changed, assert(i >= look::kBoxes && i < look::kBoxes + look::kLines * 4);
  assert(changed > 200);
  boxes.paint(d.data(), d.size(), Dye{});
  assert(d == was);
}

/* The light only goes when pictures are lost, for a while. */
static void pace() {
  const auto run = [](double gap, int every, int pictures) {  // one of [every] is lost; 0: none
    ark_light::Pace p;
    int gives = 0;
    for (int i = 0; i < pictures; ++i) gives += p.given(1000 + i * gap, every && i % every == 0) > 0;
    return gives;
  };
  const bool good = run(20, 0, 3000) == 0 && run(16.6, 10, 3000) == 0 && run(20, 2, 400) == 0 && run(20, 2, 600) == 1 && run(5, 1, 9000) == 0;
  if (!good) { std::printf("pace: wrong\n"); std::exit(1); }
}

/* Pictures that come at any moment are seen at the same distance, none before it is there. */
static void clocks() {
  for (const double apart : {20., 16.64}) {
    ark_light::Clock c;
    double before = 0, worst = 0;
    int late = 0;
    for (int i = 0; i < 3000; ++i) {
      const double now = 1000 + i * apart + (i * 7919 % 61) / 10.;  // up to 6 ms late
      const double at = c.given(now);
      if (i > 600) worst = std::max(worst, std::abs(at - before - apart)), late += at < now;
      before = at;
    }
    if (worst > 1 || late > 20) std::printf("clocks: %f, %d late\n", worst, late), std::exit(1);
  }
  const auto beats = [](double period, int hole) {  // one of [hole] is lost
    ark_light::Beats b;
    int drawn = 0;
    for (int i = 0; i < 1200; ++i) if (!hole || i % hole) drawn += b.draw(1000 + i * period);
    return std::make_pair(b.each(), drawn);
  };
  const auto slow = beats(8.33, 5), fast = beats(8.33, 0), sixty = beats(16.7, 5);
  if (fast.first != 1 || fast.second != 1200 || slow.first != 2 || sixty.first != 1) std::puts("clocks: wrong beats"), std::exit(1);
}

/* The speed and the sound of the text: found in the game, and put back as it was. */
static void telling(const char* path) {
  std::ifstream f(path, std::ios::binary);
  std::vector<uint8_t> rom((std::istreambuf_iterator<char>(f)), {});
  const std::vector<uint8_t> before = rom;
  ark::Tell t;
  const size_t found[] = {0, 6, 7, 6};
  for (int speed = 3; speed >= 0; --speed) {
    for (const bool mute : {true, false}) {
      t.set(rom.data(), rom.size(), speed, mute);
      if (t.changed() != found[speed] + (mute ? 2 : 0)) { std::printf("telling %d: %zu\n", speed, t.changed()); std::exit(1); }
    }
  }
  if (rom != before) { std::printf("telling: not as it was\n"); std::exit(1); }
}

// What the workshop would say of these blocks; [more]: one that only what moves in a place needs.
static std::vector<uint32_t> painted(const std::vector<uint32_t>& keys, int map, uint32_t more) {
  std::set<uint32_t> all(keys.begin(), keys.end());
  all.erase(0);
  if (more) all.insert(more);
  std::vector<uint32_t> out{(uint32_t)all.size(), 1};
  out.insert(out.end(), all.begin(), all.end());
  out.insert(out.end(), {(uint32_t)map, 1, 0, 0, 0, 0, 0, 0, 0, 1u << 30, more ? 1u : 0u});  // the last colour turns
  if (more) out.push_back(more);
  return out;
}

// The places painted again: with the blocks of the first rooms of the village's houses.
static void repainting(const char* file) {
  using ark_light::Redrawn;
  std::ifstream f(file, std::ios::binary);
  const ark::Bytes data((std::istreambuf_iterator<char>(f)), {});
  const ark::Rom rom(data.data(), data.size());
  if (!rom.ok()) return;
  Redrawn::Place whole;
  if (!Redrawn::draw(rom.load(0x0B), false, whole)) std::puts("repainting: no place"), std::exit(1);
  auto k = Redrawn::keys(whole.looks[0].was, whole.w, whole.h);
  k.resize(32 * 32);
  Redrawn r;
  if (!r.read(painted(k, 0x0B, 0)) || r.read({9, 9})) std::puts("repainting: it cannot be read"), std::exit(1);
  const auto p = r.place(rom, 0x0B, nullptr);
  int above = 0, below = 0;
  for (size_t i = 0; i < p->looks[0].cells.size(); ++i) (i < 32 * 32 ? above : below) += p->looks[0].cells[i] != Redrawn::kNowhere;
  // What the console would show, half as bright, with somebody in the middle and a block that is not what it was.
  std::vector<uint32_t> seen(256 * 224);
  for (int y = 0; y < 224; ++y) {
    for (int x = 0; x < 256; ++x) {
      const uint32_t c = p->looks[0].was[(size_t)y * p->w * 16 + x];
      uint32_t& s = seen[(size_t)y * 256 + x] = (c >> 1 & 0x7F7F7F) | 1u << 24;
      if (x >= 100 && x < 120 && y >= 100 && y < 130) s = 0x05FFFFFF;
      if (x >= 64 && x < 80 && y >= 144 && y < 160) s = 0x01000000 | (x * 7 & 127) << 8;
    }
  }
  const auto d = Redrawn::dress(p, seen.data(), 256, 224, {{3, 2}, {0, 0}});
  const bool good = above > 600 && d && std::abs(d->gain[0] - .5f) < .03f && d->cells[150 * 256 + 70] == 0 && d->cells[110 * 256 + 110] && d->cells[150 * 256 + 100] &&
                    d->more[150 * 256 + 100] == 0x808080 && (d->cells[150 * 256 + 100] & 31) == (p->cell(k[9 * 32 + 6]) & 31u) && (d->cells[150 * 256 + 100] >> 8 & 31) == p->cell(k[9 * 32 + 6]) >> 5u && !Redrawn::dress(p, seen.data(), 256, 224, {{5, 3}});
  if (!good) std::printf("repainting: wrong %d %d, %f, %d\n", above, below, d ? d->gain[0] : 0, !Redrawn::dress(p, seen.data(), 256, 224, {{5, 3}})), std::exit(1);
  // With sand over everything, lighter and darker by itself, it is the same place; what is not as it was, still is not.
  auto sand = seen;
  for (size_t i = 0; i < sand.size(); ++i) {
    if (sand[i] >> 24 != 1) continue;
    const int grain = 60 + (int)((uint32_t)i * 2654435761u >> 28) - 20;
    uint32_t c = 1u << 24;
    for (int j = 0; j < 24; j += 8) c |= (uint32_t)std::min<int>((p->looks[0].was[i / 256 * p->w * 16 + i % 256] >> j & 255) * 7 / 10 + grain, 255) << j;
    sand[i] = c;
  }
  for (int y = 144; y < 160; ++y) for (int x = 64; x < 80; ++x) sand[(size_t)y * 256 + x] = 0x01F0F0F0;
  const auto under = Redrawn::dress(p, sand.data(), 256, 224, {{0, 0}});
  if (!under || !under->cells[150 * 256 + 100] || under->cells[150 * 256 + 70]) std::puts("repainting: lost in the sand"), std::exit(1);
  // For little it does not go back to how it was, which would be to flicker; for much, it does.
  auto less = seen;
  for (int i = 0; i < 40; ++i) less[(size_t)(144 + i / 16) * 256 + 96 + i % 16] = 0x01FF00FF;
  const auto first = Redrawn::dress(p, less.data(), 256, 224, {{0, 0}}), then = Redrawn::dress(p, less.data(), 256, 224, {{0, 0}}, d.get());
  if (!first || first->cells[150 * 256 + 100] || !then || !then->cells[150 * 256 + 100] || then->cells[150 * 256 + 70]) std::puts("repainting: it flickers"), std::exit(1);
  // It has another look, and both can be: what only one of them has says which.
  Redrawn::Place two = *p;
  two.can = 3;
  two.looks[1] = two.looks[0];
  std::fill(two.looks[1].cells.begin(), two.looks[1].cells.end(), Redrawn::kNowhere);
  for (int y = 48; y < 64; ++y) for (int x = 0; x < 256; ++x) two.looks[1].was[(size_t)y * p->w * 16 + x] ^= 0x7F7F7F;
  const auto shows = [&] { return Redrawn::dress(std::make_shared<const Redrawn::Place>(two), seen.data(), 256, 224, {{0, 0}}) != nullptr; };
  if (!shows()) std::puts("repainting: the other look is taken"), std::exit(1);
  std::swap(two.looks[0], two.looks[1]);
  if (!shows()) std::puts("repainting: the second look is not taken"), std::exit(1);
  // What is behind everything is left to the console: whatever is there does not take the block away.
  Redrawn::Place open = *p;
  for (int i = 0; i < 128; ++i) open.looks[0].was[(size_t)(144 + i / 16) * p->w * 16 + 96 + i % 16] = 0x6B3152, seen[(size_t)(144 + i / 16) * 256 + 96 + i % 16] = 0x0100FF00;
  const auto o = Redrawn::dress(std::make_shared<const Redrawn::Place>(open), seen.data(), 256, 224, {{0, 0}});
  if (!o || !o->cells[150 * 256 + 100] || o->more[146 * 256 + 100] != 0x808080) std::puts("repainting: nothing can be seen through it"), std::exit(1);
}

// What moves in a place: a tile that changes takes its block to where that drawing is painted, or leaves it to the console,
// and the colours that go round are known.
static void living(const char* file) {
  using ark_light::Redrawn;
  std::ifstream f(file, std::ios::binary);
  const ark::Bytes data((std::istreambuf_iterator<char>(f)), {});
  const ark::Rom rom(data.data(), data.size());
  if (!rom.ok()) return;
  Redrawn::Place whole;
  const auto l = rom.load(0x0B);
  Redrawn::draw(l, false, whole);
  auto k = Redrawn::keys(whole.looks[0].was, whole.w, whole.h);
  k.resize(32 * 32);
  int tile = -1, block = -1;
  for (int i = 40; i < 32 * 32 && tile < 0; ++i) {
    if (!k[i]) continue;
    const uint8_t* four = &l.blocks[0][8 * ((l.words[0][i * 2] | l.words[0][i * 2 + 1] << 8) & 0x1FF)];
    tile = (four[0] | four[1] << 8) & 0x3FF, block = i;
  }
  // The block with that tile changed is painted too, where there was nothing.
  ark::Bytes vram = l.vram;
  vram[tile * 32 + 3] ^= 0x5A;
  auto other = l;
  other.vram = vram;
  Redrawn::Place then;
  Redrawn::draw(other, false, then);
  const auto its = Redrawn::keys(then.looks[0].was, then.w, then.h)[block];
  Redrawn r;
  r.read(painted(k, 0x0B, its));
  const auto p = r.place(rom, 0x0B, nullptr);
  uint16_t colors[128];
  for (int i = 0; i < 128; ++i) colors[i] = (uint16_t)(i * 37);
  if (p->turns[127] != Redrawn::kTurns || p->turns[126]) std::puts("living: what turns is not known"), std::exit(1);
  ark_light::Living live;
  const auto same = [&](const Redrawn::Place& a) { return a.looks[0].cells == p->looks[0].cells && a.looks[0].was == p->looks[0].was; };
  if (!same(*live.at(p, l.vram.data(), colors))) std::puts("living: it changes alone"), std::exit(1);
  if (live.at(p, vram.data(), colors)->looks[0].cells[block] != p->cell(its) || p->cell(its) == Redrawn::kNowhere) std::puts("living: the other drawing is not found"), std::exit(1);
  if (live.at(p, l.vram.data(), colors)->looks[0].was != p->looks[0].was) std::puts("living: it does not come back"), std::exit(1);
  // A chest is opened: the game puts another block there. And with the blocks of another place, nothing is done.
  std::vector<uint8_t> ram(0x20000);
  std::copy(l.words[0].begin(), l.words[0].begin() + l.w[0] * l.h[0] * 2, &ram[0xA000]);
  std::copy(l.words[1].begin(), l.words[1].begin() + std::min<size_t>(l.words[1].size(), (size_t)l.w[1] * l.h[1] * 2), &ram[0xE000]);
  for (int i = 0; i < l.w[0] * l.h[0]; ++i) ram[0xA001 + i * 2] ^= 0x98;  // for who walks there
  if (!same(*live.at(p, l.vram.data(), colors, ram.data()))) std::puts("living: the blocks are not where they are"), std::exit(1);
  int spot = -1;
  for (int i = 0; i < 32 * 32 && spot < 0; ++i) if (p->looks[0].cells[i] != Redrawn::kNowhere && k[i] != k[block]) spot = i;
  ram[0xA000 + spot * 2] = l.words[0][block * 2], ram[0xA000 + spot * 2 + 1] = l.words[0][block * 2 + 1];
  const auto shut = p->looks[0].cells[spot];
  if (live.at(p, l.vram.data(), colors, ram.data())->looks[0].cells[spot] != p->cell(k[block]) || p->cell(k[block]) == shut) std::puts("living: the chest stays shut"), std::exit(1);
  auto away = ram;
  for (int i = 0; i < l.w[0] * l.h[0]; ++i) away[0xA000 + i * 2] ^= 1;
  if (live.at(p, l.vram.data(), colors, away.data())->looks[0].cells[spot] != p->cell(k[block])) std::puts("living: it takes another place"), std::exit(1);
  std::copy(l.words[0].begin(), l.words[0].begin() + l.w[0] * l.h[0] * 2, &ram[0xA000]);
  if (!same(*live.at(p, l.vram.data(), colors, ram.data()))) std::puts("living: the chest does not shut"), std::exit(1);
  // Seven colours go round, another one flickers.
  for (int n = 0; n < 4; ++n) {
    std::rotate(colors + 49, colors + 55, colors + 56);
    colors[5] ^= 0x111;
    live.at(p, l.vram.data(), colors);
  }
  const auto t = live.at(p, l.vram.data(), colors);
  if (t->turns[49] != Redrawn::kRuns || t->turns[55] != Redrawn::kRuns || t->turns[56] || t->turns[5] != Redrawn::kTurns || t->ran <= 0 || t->looks[0].colors.size() != t->looks[0].was.size()) std::puts("living: the water does not run"), std::exit(1);
  for (auto& c : colors) c ^= 1;  // it gets dark: nothing turns
  if (live.at(p, l.vram.data(), colors)->turns[80]) std::puts("living: the night is not water"), std::exit(1);
}

// Ark among the sprites: each of his drawings as the game would put it, both ways, with somebody before him in the list.
static void finding(const char* file) {
  using ark_light::Figures;
  std::ifstream f(file, std::ios::binary), l("../../../../../privado/assets/heroe/ark.bin", std::ios::binary), m("privado/assets/heroe/ark.bin", std::ios::binary), n("../assets/heroe/ark.bin", std::ios::binary);
  const ark::Bytes data((std::istreambuf_iterator<char>(f)), {});
  std::istream& from = l ? (std::istream&)l : m ? (std::istream&)m : (std::istream&)n;
  const std::vector<uint8_t> list((std::istreambuf_iterator<char>(from)), {});
  const ark::Rom rom(data.data(), data.size());
  if (!rom.ok()) return;
  Figures all;
  all.read(list);
  all.cartridge(rom);
  if (!all.ready()) std::puts("finding: nothing is ready"), std::exit(1);
  std::vector<uint16_t> video(0x8000);
  const int many = list[4] | list[5] << 8, steps = list[6] | list[7] << 8;
  int found = 0, right = 0;
  for (int i = 0; i < steps; ++i) {
    const uint8_t* s = &list[8 + many * 16 + i * 12];
    const auto far = [&](uint32_t a) { return (uint32_t)(rom.word(a) | rom.at(a + 2) << 16); };
    const uint32_t at = far(0xC0A24F + 6 * (s[0] - 1)) + (s[2] | s[3] << 8), tiles = far(0xC0A24F + 6 * (s[0] - 1) + 3);
    const int count = rom.at(at + 16), flip = i & 1;
    if (count > 100) continue;
    ark_wide::Sprite who[128];
    for (auto& w : who) w.y = 240;
    who[0].y = 50, who[0].look = 0x72;
    for (int k = 0; k < count; ++k) {
      const uint32_t p = at + 17 + 7 * k;
      auto& w = who[3 + k];
      const int look = rom.word(p + 5);
      w.x = (uint16_t)((100 - rom.at(at + flip) + rom.at(p + 1 + flip)) & 511);
      w.y = (uint16_t)((100 - rom.at(at + 2) + rom.at(p + 3)) & 255);
      w.big = rom.at(p) != 0, w.hflip = (look >> 14 & 1) ^ flip, w.vflip = look >> 15 & 1;
      w.look = (uint16_t)(k * 2 & 0x1FF);
      for (int b = 0; b < 16; ++b) video[(w.look * 16 + b) & 0x7FFF] = rom.word(tiles + (look & 0x1FF) * 32 + 2 * b);
    }
    ark_wide::Found is;
    if (!all.find(who, video.data(), 0, 0x1000, is)) continue;
    ++found;
    right += is.figure == (s[4] | s[5] << 8) && is.to - is.from == count;
  }
  if (found * 100 < steps * 97 || right * 100 < steps * 90) std::printf("finding: %d and %d right of %d\n", found, right, steps), std::exit(1);
}

// The others: each drawing as the game would put it, both ways, whole and with a part out of the picture, behind somebody else.
static void crowding(const char* file) {
  std::ifstream f(file, std::ios::binary), l("../../../../../privado/assets/gente/gente.bin", std::ios::binary), m("privado/assets/gente/gente.bin", std::ios::binary), n("../assets/gente/gente.bin", std::ios::binary);
  const ark::Bytes data((std::istreambuf_iterator<char>(f)), {});
  std::istream& from = l ? (std::istream&)l : m ? (std::istream&)m : (std::istream&)n;
  const std::vector<uint8_t> list((std::istreambuf_iterator<char>(from)), {});
  const ark::Rom rom(data.data(), data.size());
  if (!rom.ok()) return;
  const ark::Actors actors(rom);
  ark_light::Crowd all;
  all.read(std::vector<uint8_t>(list.begin(), list.begin() + list.size() / 2));  // cut short: nothing
  if (all.learn(actors, 9) || all.ready()) std::puts("crowding: half a list"), std::exit(1);
  all.read(list);
  while (all.learn(actors, 50)) {}
  if (!all.ready()) std::puts("crowding: nothing is ready"), std::exit(1);
  uint32_t wanted = 0;
  std::vector<uint16_t> video(0x8000);
  const int many = list[4] | list[5] << 8, steps = list[6] | list[7] << 8;
  int right = 0, cut = 0, tried = 0, parted = 0;
  for (int i = 0; i < steps; i += i < 50 ? 1 : 3) {
    const uint8_t* s = &list[8 + many * 18 + i * 14];
    const int at = s[2] | s[3] << 8, figure = s[4] | s[5] << 8, flip = i & 1;
    ark::Bytes tiles;
    const ark::Bytes p = actors.pieces(s[0] | s[1] << 8, &tiles);
    const int count = p[at + 16];
    if (count > 60) continue;
    uint16_t colors[256] = {};
    uint32_t his[16];
    actors.colors(s[0] | s[1] << 8, his);
    int much[8] = {};
    for (int q = 0; q < count; ++q) much[p[at + 17 + 7 * q + 6] >> 1 & 7] += p[at + 17 + 7 * q] ? 4 : 1;
    const int body = (int)(std::max_element(much, much + 8) - much);
    for (int c = 0; c < 16; ++c) colors[128 + body * 16 + c] = (uint16_t)((his[c] & 255) >> 4 | (his[c] >> 8 & 255) >> 4 << 5 | (his[c] >> 16 & 255) >> 4 << 10);  // at night
    for (int out = 0; out < 2; ++out) {
      ark_wide::Sprite who[128];
      for (auto& w : who) w.y = 240;
      who[0].y = 50, who[0].look = 0x1FF;
      int k = 0;
      for (int q = 0; q < count; ++q) {
        const uint8_t* e = &p[at + 17 + 7 * q];
        const int look = e[5] | e[6] << 8, x = (out ? -43 : 100) + e[1 + flip] - p[at + flip];
        if (x + (e[0] ? 16 : 8) <= -43) continue;  // the game leaves it out
        auto& w = who[3 + k];
        w.x = (uint16_t)(x & 511), w.y = (uint16_t)((100 + e[3] - p[at + 2]) & 255);
        w.big = e[0] != 0, w.hflip = (look >> 14 & 1) ^ flip, w.vflip = look >> 15 & 1;
        w.palette = look >> 9 & 7;  // the hands of some are of another
        w.look = (uint16_t)((k & 7) * 2 | (k >> 3) * 32);
        for (int t = 0; t < (w.big ? 4 : 1); ++t) {
          for (int b = 0; b < 16; ++b) {
            const size_t o = ((look & 0x1FF) + (t & 1) + (t >> 1) * 16) * 32 + 2 * b;
            video[((w.look + (t & 1) + (t >> 1) * 16) * 16 + b) & 0x7FFF] = o + 1 < tiles.size() ? tiles[o] | tiles[o + 1] << 8 : 0;
          }
        }
        ++k;
      }
      if (!k || (out && k == count)) continue;
      ark_wide::Found is[4];
      const int found = all.find(who, video.data(), colors, 0, 0x1000, 0, 128, 128, 342, is, 4);
      if (found == 1 && i % 7 == 0) {  // with his sheet closed he is not there, and it is asked for
        const uint32_t sheet = 1u << all.figure(is[0].figure).sheet;
        all.open = ~sheet;
        ark_wide::Found no[4];
        if (all.find(who, video.data(), colors, 0, 0x1000, 0, 128, 128, 342, no, 4) || all.asked.exchange(0) != sheet) std::puts("crowding: a closed sheet"), std::exit(1);
        all.open = ~0u, wanted |= sheet;
      }
      ++(out ? parted : tried);
      if (found == 1 && is[0].from == 3 && is[0].to == 3 + k && is[0].palette == body && (out || is[0].figure == figure)) ++(out ? cut : right);
    }
  }
  if (wanted < 31) std::puts("crowding: few sheets"), std::exit(1);
  if (right * 100 < tried * 97 || cut * 100 < parted * 95) std::printf("crowding: %d right of %d, and %d of %d in part\n", right, tried, cut, parted), std::exit(1);
}

/// The introduction: each thing in its place, and smooth.
void reeling() {
  using F = ark_wide::Film;
  ark::Reel reel;
  std::vector<uint32_t> picture(342 * 224, 0xFF000000u);
  F f;
  f.scene = F::kShip;
  const auto bad = [](const char* what) { std::printf("reeling: %s\n", what), std::exit(1); };
  if (reel.make(f, picture.data(), 342, 43)) bad("without its list");
  if (reel.read({1, 2, 3}) || !reel.read(std::vector<uint8_t>((48 + 32) * 16 * 3, 100))) bad("list");
  f.under[0] = 3488 / 2, f.under[1] = 3667, f.under[2] = 0, f.bright = .5f;
  auto r = reel.make(f, picture.data(), 342, 43);
  if (!r || r->left != 43 || r->plates.size() != 1 || std::abs(r->plates[0].gain[0] - .25f) > .01f || std::abs(r->plates[0].gain[1] - .5f) > .01f || r->plates[0].gain[2]) bad("light");
  // The clock goes half a point each time, and its hands with it, by the shortest way.
  f.clock = true;
  f.over[0] = 312, f.over[1] = 305, f.over[2] = 264;
  float last = 0;
  for (int i = 0; i < 40; ++i) {
    f.clockX = 20 + i / 2, f.clockY = 69;
    f.hands[2] = {true, f.clockX + 12.f, f.clockY + 42.f, i % 2 ? 179.f : -179.f};
    r = reel.make(f, picture.data(), 342, 43);
    if (r->plates.size() != 3) bad("clock");
    const auto &c = r->plates[1], &h = r->plates[2];
    if (i > 20 && (c.x - last < .35f || c.x - last > .65f)) bad("pace");
    if (std::abs(h.about[0] - c.x - 43.8f) > .01f || std::cos(h.turn * 3.14159 / 180) > -.99) bad("hands");
    last = c.x;
  }
  // Black is black, and as it was, as it is.
  f = F();
  f.scene = F::kLand;
  r = reel.make(f, picture.data(), 342, 43);
  if (r->grid.size() != 512 || (r->grid[100] & 0xff) > 3) bad("black");
  std::fill(picture.begin(), picture.end(), 0xFF646464u);
  r = reel.make(f, picture.data(), 342, 43);
  if (std::abs((int)(r->grid[100] & 0xff) - 128) > 1) bad("grid");
  for (int s = F::kPlanet; s <= F::kCover; ++s) {
    f.scene = s, f.logo = true, f.size = 0;
    const auto needs = ark::Reel::needs(s);
    r = reel.make(f, picture.data(), 342, 43);
    for (const auto& p : r->plates) if (!needs.count(p.art)) bad("needs");
  }
  f.scene = F::kNone, f.clock = false;
  if (reel.make(f, picture.data(), 342, 43)) bad("nothing");
}

// The rooms of the box: its things, known by their drawing, as they are and half in the dark; what is lifted; and the signs of a price.
static void boxes(const char* path) {
  std::ifstream in(path, std::ios::binary);
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
  const ark::Rom rom(bytes.data(), bytes.size());
  const auto bad = [](const char* what) { std::printf("box: %s\n", what), std::exit(1); };
  ark_light::Things t;
  std::vector<uint32_t> sheet(2048 * 2048);
  for (int id = 1; id < 200; ++id) if (id != 0x40) for (int i = 0; i < 64 * 64; ++i) sheet[(size_t)(id / 16 * 72 + 4 + i / 64) * 2048 + id % 16 * 72 + 4 + i % 64] = 0xFF808080u;
  t.learn(rom, sheet);
  const int ids[] = {0x10, 0x30, 0x80, 0x8C, 0xA4, 0x40};
  for (const int id : ids) {
    uint8_t which[256];
    uint32_t its[16], dark[16];
    rom.icon(id, which, its);
    for (int i = 0; i < 16; ++i) dark[i] = (its[i] >> 1 & 0x7F7F7F) | 0xFF000000u;
    float lit = 0, half = 0;
    const int as = t.of(which, its, &lit), low = t.of(which, dark, &half);
    if (id == 0x40 ? as == id : rom.icon(id).rgba != rom.icon(as).rgba || as != low || std::abs(lit - 1) > .02f || std::abs(half - .5f) > .05f) std::printf("%x is %x, %f %f\n", id, as, lit, half), bad("a thing is not known");
  }
  uint8_t none[256] = {};
  uint32_t black[16] = {};
  float lit = 0;
  if (t.of(none, black, &lit)) bad("nothing is taken for something");
  const auto g = ark_light::Things::guise(0x10, 4, -3, 220, .5f, 342, 224);
  if (!g || !g->thing || g->columns != 13 || g->rows != 4 || g->x != -12 || ark_light::Things::guise(0x10, 4, 342, 0, 1, 342, 224)) bad("a thing at the edge");

  const auto p = ark_light::Redrawn::box(rom);
  if (p->w != 32 || p->blocks.size() != 1024 || !p->bare || p->looks[0].was == p->looks[1].was) bad("there is no room");

  // What is lifted is a thing of the place: one painted over an even floor, and the console keeps it a point to the right.
  ark_light::Redrawn::Place place;
  place.w = place.h = 4;
  place.looks[0].was.assign(64 * 64, 0xFF306030u);
  std::vector<uint32_t> sprite(256), painted(2048 * 2048, 0xFF306030u);
  for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) if ((x - 8) * (x - 8) + (y - 8) * (y - 8) < 40) {
    const uint32_t c = 0xFF000000u | (uint32_t)(120 + 7 * x) | (uint32_t)(90 + (x * y * 5) % 90) << 8 | (uint32_t)(60 + 8 * y) << 16;
    sprite[y * 16 + x] = c, place.looks[0].was[(size_t)(32 + y) * 64 + 16 + x] = c;
    for (int i = 0; i < 16; ++i) painted[(size_t)((32 + y) * 4 + i / 4) * 2048 + (16 + x) * 4 + i % 4] = c;
  }
  for (int i = 0; i < 16; ++i) place.blocks.push_back(i), place.looks[0].cells.push_back((uint16_t)(i / 4 * 32 + i % 4));
  place.looks[1] = place.looks[0];
  const auto jar = ark_light::carried(sprite.data(), place, painted);
  if (!jar || jar->points.size() != (size_t)jar->w * jar->h * 16) bad("what is lifted is not found");
  const auto middle = jar->points[(size_t)(jar->h * 2) * jar->w * 4 + jar->w * 2];
  if (middle >> 24 < 250 || jar->points[0] >> 24) bad("what is lifted is not cut out");
  for (uint32_t& c : sprite) if (c) c ^= 0x5A3C71;
  if (ark_light::carried(sprite.data(), place, painted)) bad("what is not of the place is found");

  const auto signs = ark::priceSigns(1);
  for (int n = 0; n < 3; ++n) if (signs->points[(size_t)(32 + (n == 1 ? 5 : 0)) * 192 + n * 64 + 32] >> 24 < 200 || signs->points[(size_t)n * 64] >> 24) bad("the signs of a price");
}

// What was given up while it could not be had is taken again when all goes well, and later each time.
static void again() {
  ark_light::Pace p;
  double now = 0;
  const auto goes = [&](int seconds, int of, int expected) {
    int got = 0;
    for (int i = 0; i < seconds * 50; ++i) if (const int g = p.given(now += 20, of && i % of == 0)) got = g;
    if ((got > 0) - (got < 0) != expected) std::printf("pace: %d and not %d\n", got, expected), std::exit(1);
  };
  goes(15, 3, 1), goes(25, 0, -1), goes(15, 3, 1), goes(40, 0, 0), goes(40, 0, -1);
}

int main(int n, char** a) {
  reeling();
  pace();
  clocks();
  climbing();
  easing();
  unpacking();
  unknown();
  again();
  nothingPlayed();
  for (int i = 1; i < n; ++i) real(a[i]), naming(a[i]), mending(a[i]), dressing(a[i]), telling(a[i]), repainting(a[i]), living(a[i]), finding(a[i]), crowding(a[i]), boxes(a[i]);
  std::puts("ok");
}
