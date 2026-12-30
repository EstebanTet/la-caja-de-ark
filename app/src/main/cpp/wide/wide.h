// The wide picture: 342 columns where the console had 256, which on the screen is 16:9 and not 4:3.
//
// The console knows only its 256 columns: beyond them the maps of its video memory repeat themselves.
// So at the sides the ground is taken from the place the game keeps in its memory, the actors are let
// out of the old edges by changing some numbers of the game's code, and what is written over the
// picture (texts, life) stays in the middle. Where there is nothing to show the picture stays in 4:3.
//
// Used by the copies here of three files of bsnes-hd's fast PPU (ppu, background and object.cpp).
#pragma once

#include <cstdint>

namespace ark_wide {

constexpr int kView = 342;    // columns to see: 224 lines high, 16:9 as a television stretched them
constexpr int kSide = (kView - 256) / 2;

/// How the frame that is being drawn is made. Emulation thread only.
struct Frame {
  int margin = 0;    // columns drawn at each side of the 256; 0: the picture of the console
  int crop = 0;      // columns of what is drawn to leave out at the left
  int shift = 0;     // how far what is written over the picture goes to the right
  int overlay = 0;   // sprites, the first ones, that are written over the picture too
  int layer[2] = {-1, -1};  // which layer of the place shows each background, -1: none
  int scroll[2][2] = {};    // of both layers, x and y
};
extern Frame now;

/// The word of the map at the column [x] and the line [y] of the picture, for a background with these
/// scroll registers. Also for the outer columns of the 256: the game keeps them wrong, under a black edge.
unsigned word(int background, unsigned hoffset, unsigned voffset, int x, int y);

/// Before the game sends a picture to the PPU: [dark], nothing is to be seen.
void prepare(bool dark, int mode);
/// Before the first line of a picture.
void begin();

}  // namespace ark_wide

/// Wide where it can be; false: always the picture of the console.
extern "C" void ark_wide_allow(bool on);
/// Another moment of the game has been loaded: its shape is to be seen from the first picture on.
extern "C" void ark_wide_again();
/// The place that is seen is wide, by the last picture.
extern "C" bool ark_wide_on();
