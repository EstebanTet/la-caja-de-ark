// What the bottom screen asks for: the game in lines of text, and pictures by their name.
#pragma once

#include <cstdio>
#include <cstdlib>

#include "ark_logo.h"
#include "ark_hands.h"
#include "ark_museum.h"

namespace ark {

/// Lines of fields split by tabs:
///   "l", es or en
///   "s", 1 playing, 1 in the world, 1 the player has the control, 1 the box is there, level, life, its most,
///        experience, what is missing for the next level, gems, number of the map, 1 in the world below, hundredths of this level, magic rocks left, those found
///   "m", number that changes with the picture of the place, its width and height in blocks of 16 pixels,
///        column and row of the player in pixels, left, right, top and bottom of the room in pixels
///   "n", name of the place as the game gives it, if it does
///   "a", thing, weapon and armour in use
///   "v", attack of the weapon, defence of the armour, strength, defence and luck of who wears them
///   "k", the maps from $100 to $47F where one has been: a digit for each four, the first map in the lowest bit
///   "f", the flags of the story up to $5FF, those of the chests among them: as in "k"
///   "h", the name of the hero
///   "e", an enemy in sight with life: its number, life, its most, level, how far to the right and down
///   "i", page (0 things, 1 weapons, 2 armour, 3 spells), place in it, number, how many, name
inline std::string panelText(const Rom& rom, const uint8_t* ram, const uint8_t* vram, int light, bool begun = true) {
  const Game g(rom, ram);
  if (!rom.ok()) return {};
  std::string out = std::string("l\t") + (rom.language() == Language::kSpanish ? "es" : "en") + '\n';
  const auto line = [&](char what, std::initializer_list<long> values) {
    out += what;
    for (long v : values) out += '\t' + std::to_string(v);
    out += '\n';
  };
  const bool playing = begun && g.playing() && !g.show();
  line('s', {playing, g.world(), g.free(), g.flag(0xFE), g.level(), g.life(), g.maxLife(), (long)g.experience(), (long)g.toNext(), (long)g.gems(), g.map(), g.under(), g.done(), g.rocks(), g.rocksFound()});
  if (!playing) return out;
  const int p = g.player();
  if (light > 11) {  // halfway from one place to another nothing of this goes together
    line('m', {(long)g.mapPrint(vram), g.width(), g.height(), g.word(p), g.word(p + 2), g.word(0x874), g.word(0x878), g.word(0x876), g.word(0x87A)});
  }
  out += "k\t";
  for (int map = 0x100; map < 0x480; map += 4) {
    int four = 0;
    for (int i = 0; i < 4; ++i) four |= g.visited(map + i) << i;
    out += "0123456789ABCDEF"[four];
  }
  out += "\nf\t";
  for (int n = 0; n < 0x600; n += 4) {
    int four = 0;
    for (int i = 0; i < 4; ++i) four |= g.flag(n + i) << i;
    out += "0123456789ABCDEF"[four];
  }
  out += '\n';
  if (!g.world()) out += "n\t" + g.place() + '\n';
  line('a', {g.byte(0x648), g.byte(0x64A), g.byte(0x64C)});
  line('v', {g.word(0x659), g.word(0x65B), g.word(0x662), g.word(0x65F), g.byte(0x661)});
  out += "h\t" + g.hero() + '\n';
  for (const auto& e : g.foes()) line('e', {e.number, e.life, e.most, e.level, e.x, e.y});
  for (int page = 0; page < 4; ++page) {
    int place = 0;
    for (const auto& [id, count] : g.bag(page)) {
      if (id && id < 0xC0) {
        out += "i\t" + std::to_string(page) + '\t' + std::to_string(place) + '\t' + std::to_string(id) + '\t' + std::to_string(count) + '\t' + rom.itemName(id) + '\n';
      }
      ++place;
    }
  }
  return out;
}

/// "ground:<map>:<column>:<row>:<columns>:<rows>:<points a block>": a part of a map as the story has left it.
/// "actor:<set>:<movement>:<picture>", see ark_museum.h.
/// "earth:0" to "earth:7", "under earth:0"...: the two whole worlds, 4096x4096, in eight strips from above. For the cover.
/// "big logo": the logo, eight times as big.
/// "scene:<map>:<column>:<row>:<columns>:<rows>", "icon:<number>", "logo", "font", "box", "spells", "parchment", "roll"; "area", "world" and "hero" need the game.
inline Picture panelPicture(const Rom& rom, const std::string& name, const Bytes& ram, const Bytes& vram) {
  if (!rom.ok()) return {};
  if (name.rfind("icon:", 0) == 0) return rom.icon(std::atoi(name.c_str() + 5));
  int at[6];
  if (std::sscanf(name.c_str(), "scene:%d:%d:%d:%d:%d", at, at + 1, at + 2, at + 3, at + 4) == 5) return rom.scenery(at[0], at[1], at[2], at[3], at[4]);
  if (std::sscanf(name.c_str(), "actor:%d:%d:%d", at, at + 1, at + 2) == 3) return Actors(rom).picture(at[0], at[1], at[2]);
  if (std::sscanf(name.c_str(), "ground:%d:%d:%d:%d:%d:%d", at, at + 1, at + 2, at + 3, at + 4, at + 5) == 6 && ram.size() >= 0x20000 && (at[5] == 4 || at[5] == 8 || at[5] == 16)) {
    const Game g(rom, ram.data());
    return rom.scenery(at[0], at[1], at[2], at[3], at[4], at[5], [&](int n) { return n >= 0 && n < 0x800 && g.flag(n); });
  }
  for (const bool above : {true, false}) {
    const std::string world = above ? "earth:" : "under earth:";
    if (name.rfind(world, 0) == 0) return rom.earth(above, 16, 32 * std::atoi(name.c_str() + world.size()), 32);
  }
  if (name == "logo") return rom.logo();
  if (name == "big logo") return bigLogo(rom.logo());
  if (name == "rock") return rom.rock();
  if (name == "font") return rom.font();
  if (name == "box") return rom.box();
  if (name == "spells") return rom.spells();
  if (name == "parchment") return rom.parchment();
  if (name == "roll") return rom.roll();
  if (ram.size() < 0x20000 || vram.size() < 0x10000) return {};
  const Game g(rom, ram.data());
  if (name == "hero") return g.heroNow(vram.data());
  if (name == "area") return g.area(vram.data());
  if (name == "world") return g.globe(vram.data());
  return {};
}

}  // namespace ark
