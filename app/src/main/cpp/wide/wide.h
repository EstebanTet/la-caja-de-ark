// The wide picture: 342 columns where the console had 256, which on the screen is 16:9 and not 4:3.
//
// The console knows only its 256 columns: beyond them the maps of its video memory repeat themselves.
// So at the sides the ground is taken from the place the game keeps in its memory, the actors are let
// out of the old edges by changing some numbers of the game's code, and what is written over the
// picture (texts, life) stays in the middle. Where there is nothing to show the picture stays in 4:3.
//
// The top byte of each point of the picture, which the console leaves at 0, says what is seen there: 1-4 a background,
// 5 and 6 an actor, 7 nothing, 8 a sprite written over the picture (life, menus). The light needs it (light/scene.h).
//
// Used by the copies here of some files of bsnes-hd's fast PPU (ppu, line, background, mode7 and object.cpp).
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
void begin(bool big);
/// Once its middle has been drawn: how far everything has gone since the picture before.
void follow();

/// That, for whoever draws what there was in between (light/). In points of the console.
struct Motion {
  bool known = false;             // false: another place, or the world, which turns
  int ground[2][2] = {};          // the scroll of both backgrounds, this one less the one before
  int floor = 0;                  // which of them is the one that is walked on: out of doors it is often the second, and the first, clouds
  int groundWas[2][2] = {};       // and what it was one picture earlier: the game goes 1, 2, 1, 2 points
  int width = 0;                  // columns of the picture, 224 lines
  int8_t actors[kView * 224][4];  // where there is an actor, how far it has gone, x and y, and how far the picture before
};
extern Motion motion;

/// The picture is of a room of the box. The sign of the game for that is also there while a door opens or one goes to
/// another place; in the box, besides, both backgrounds have changed places.
extern bool boxed;

/// The background that is seen through over the ground (bubbles, clouds) goes at its own pace, and both are one in the
/// picture. While they do not go together, here is what each point of the ground is without it, and what it adds.
struct Veil {
  bool on = false;    // there is one in this picture
  bool less = false;  // it takes away
  float off[2] = {}, v[2] = {}, w[2] = {};  // where it is to be seen, from where it is; and how far it has gone over the ground, and the picture before
  bool row[224] = {};
  uint32_t bare[224][kView];  // the colour of the ground, and 1 in the top byte if it is mixed
  uint32_t adds[224][kView];  // and in the top byte how much there is of the ground under it: 255, or 128
};
extern Veil veil;
/// Whether somebody draws them apart. Emulation thread.
void veils(bool apart);
/// Which background is it for the picture that is being drawn, 0 or 1; -1: there is none.
extern int over;

/// The window with what somebody says, apart from the picture so that it can be written smaller over it.
struct Letters {
  static constexpr int kW = 240, kH = 224;
  bool on = false;       // there is one, and it is kept here and not in the picture
  bool plain = false;    // without a frame: only letters
  bool crumbs = false;   // and the game has left pieces of some other letter out of its place: they are not seen
  bool menu = false;     // the screen of what is saved
  float bright = 1;      // how much there is to see of all, 0-1
  int column = 0, row = 0, columns = 0, rows = 0;  // on the map of the third background, in tiles of 8, with the frame
  int left = 0, top = 0; // where the console shows it, in points
  uint32_t point[kW * kH];  // as in the picture, and the top byte 255 where there is something
};
extern Letters letters;
/// A tile of the third background with a letter, or with the hand that chooses.
bool letter(unsigned tile);

/// A number or a small word over the scene, that is not in the picture: somebody else draws it (ark_count.h).
struct Mark {
  static constexpr int kWords = 4;
  int what = 0;             // 0-9; 10, the bar between two; from 11 on, a word: life, level, thing, time; 15, the two points of the time; 16, the bag of the gems
  int x = 0, y = 0;         // where the console has it, in points
  uint32_t color[4] = {};   // from above to below, R in the low byte
};
struct Marks {
  static constexpr int kMost = 64;
  bool on = false;
  int count = 0;
  Mark all[kMost];
  bool cell[1024] = {};     // the tiles of the third background that are not drawn
};
extern Marks marks;
/// The place of the thing at hand, with its word over it, between the level and the life. Somebody else may draw it.
struct Slot {
  bool on = false;       // the game shows it now
  bool hidden = false;   // and it is not seen
  int bright = 0;        // of the screen, 0-15
  int x[128] = {};       // where each of its sprites belongs, in points of the console
  bool sprite[128] = {};
};
extern Slot slot;
/// Whether somebody else draws it. Emulation thread.
void hands(bool apart);
/// The numbers that jump when somebody is hit, that are sprites: the same.
struct Hits {
  static constexpr int kMost = 32;
  int count = 0;
  struct Hit {
    int what = 0, x = 0, y = 0;  // its corner, in points of the console
    uint32_t color = 0;
    int sprite = 0, vx = 0, vy = 0, wx = 0, wy = 0;  // which, how far it has gone since the picture before, and how far then
  } all[kMost];
  bool sprite[128] = {};  // those that are not drawn
};
extern Hits hits;
/// Those who made it, at the end: letters of 8 x 8, each one a sprite.
struct Staff {
  int count = 0;
  struct One { char is; int x, y; uint32_t color[2]; } all[128];  // its corner, in points of the console; from above to below
};
extern Staff staff;
/// The light that goes round the tower before the game begins: the console shows another drawing of it in each picture.
struct Spark {
  bool on = false;
  float x = 0, y = 0, bright = 1;      // its middle, in points of the console; 0-1
  float vx = 0, vy = 0, wx = 0, wy = 0;  // how far it has gone since the picture before, and how far then
  bool sprite[128] = {};
};
extern Spark spark;
/// The little pictures of the things of the box, in its rooms, where they are a background of their own.
struct Things {
  static constexpr int kMost = 48;
  int count = 0;
  struct Thing { int id = 0, x = 0, y = 0; float bright = 1; } all[kMost];  // its corner, in points of the console; 0-1
  int layer = -1;        // in which background
  bool cell[1024] = {};  // and which of its tiles are not drawn
};
extern Things things;
/// Who knows which thing it is, see light/things.h; 0, none. Null: they are not looked for.
extern int (*isThing)(const uint8_t* which, const uint32_t* colors, float* bright);
/// What goes with what is sold: how many, what it costs and a coin, all of them sprites. The numbers are in Hits.
struct Price {
  enum : int { kTimes, kEquals, kCoin };
  static constexpr int kMost = 8;
  int count = 0;
  struct One { int what = 0, x = 0, y = 0; } all[kMost];  // its corner, in points of the console
  float bright = 1;
  bool sprite[128] = {};
};
extern Price price;
/// What Ark has over his head, which is a piece of the place, or what is sold: the console always keeps it in the same tiles.
struct Carried {
  bool on = false;
  float x = 0, y = 0, bright = 1;        // its corner, in points of the console; 0-1
  float vx = 0, vy = 0, wx = 0, wy = 0;  // as in Spark
  uint32_t points[256] = {};             // R in the low byte, 0 where there is nothing
  uint64_t is = 0;                       // the number of its drawing
  uint64_t known = 0;                    // the one that somebody else draws: written from out of here
  int thing = 0;                         // it is one of those of the box
  float lit = 1;                         // and how bright it is, as well
  bool flip = false;                     // seen the other way round: he looks to the left
  bool sprite[128] = {};
};
extern Carried carried;
/// The name of a place, that comes down letter by letter when one gets there: sprites as well.
struct Caption {
  static constexpr int kMost = 24;
  int count = 0;
  struct Letter {
    uint16_t is[16];              // what is written of it, the first point in the lowest bit
    int which = 0, x = 0, y = 0;  // which of the name, and its corner, in points of the console
    int vx = 0, vy = 0, wx = 0, wy = 0;
    uint32_t color = 0;
  } all[kMost];
  bool sprite[128] = {};  // those that are not drawn
  /// All of them go the same way as the first, each one [kAfter] pictures after the one before: where that one has been.
  static constexpr int kAfter = 4, kTrail = 128;
  struct Step { bool there; int x, y; } trail[kTrail] = {};
  int at = 0;  // the last one
  const Step& ago(int n) const { return trail[(at - n) & (kTrail - 1)]; }
};
extern Caption caption;
/// The black ovals below who is in the air, that are sprites too: with a soft shadow instead they are not drawn.
struct Falls {
  static constexpr int kMost = 8;
  int count = 0;
  struct Fall {
    float x = 0, y = 0, wide = 0;  // its middle and half of its width, in points of the console
    int sprite = 0, vx = 0, vy = 0, wx = 0, wy = 0;
  } all[kMost];
  bool sprite[128] = {};
};
extern Falls falls;
/// In the screen of what is saved: its title, letter by letter, and the feather that chooses, that are sprites.
struct Heading {
  static constexpr int kMost = 20;
  using Reads = bool (*)(const uint16_t rows[][16], int count);  // whether somebody can write that
  int count = 0;                  // letters that are not drawn; 0, it is left as it is
  uint16_t letter[kMost][16];     // what is written of each one, the first point in the lowest bit
  int cell[kMost] = {};           // and how many cells it is from the first one
  int x = 0, y = 0;               // of the first one, in points of the console
  uint32_t color = 0;             // R in the low byte
  bool quill = false;             // it is not drawn either
  int quillX = 0, quillY = 0;
  float bright = 1;               // of the screen, 0-1
  bool alone = false;             // there is nothing in the parchment that somebody else does not draw: it can be another
  bool naming = false;            // it asks for his name, with all the letters to choose from (Loose)
  bool any = false, sprite[128] = {};
};
extern Heading heading;
void headings(Heading::Reads reads);
/// The letters that are neither in a window nor one of the above, one by one: those that fly over a scene, the name that is
/// being written and those to choose it from.
struct Loose {
  static constexpr int kMost = 160;
  enum { kFlies, kName, kKey, kOdd };  // the last: one to choose that is not a letter
  int count = 0;
  struct Letter {
    uint16_t is[16];
    int kind = kFlies, x = 0, y = 0;  // its corner, in points of the console
    int vx = 0, vy = 0, wx = 0, wy = 0;
    uint32_t color = 0;               // R in the low byte
  } all[kMost];
  bool any = false, sprite[128] = {};
};
extern Loose loose;
/// The introduction: which of its scenes is this, and what goes over it, that somebody else draws (ark_reel.h).
struct Film {
  enum Scene { kNone, kPlanet, kLand, kCave, kShip, kPlane, kFire, kEarth, kCover };
  static constexpr int kMost = 96;
  int scene = kNone;
  struct Letter { uint16_t is[16]; int x, y; };  // what is written of it, the first point in the lowest bit, and its corner
  int count = 0;
  Letter letters[kMost];
  uint32_t color = 0;                 // of them, R in the low byte
  struct Line { char is[40]; float x; int y; };  // what is written below the title: its middle and the row where it begins
  int lines = 0;
  Line line[4];
  bool clock = false, thirteen = false;  // and with how many hours
  int clockX = 0, clockY = 0;         // its first sprite
  struct Hand { bool there = false; float x = 0, y = 0, turn = 0; } hands[3];  // hours, minutes and seconds: its pivot, and degrees from above
  bool logo = false;
  int logoX = 0, logoY = 0;
  int over[3] = {}, under[3] = {};    // R, G, B: the colours of the clock or of the logo, all together, and those of the scene, 0-31 each one
  bool any = false, sprite[128] = {}; // those that are not drawn
  // How the picture has been made; once it is done.
  float bright = 1, less[3] = {};     // 0-1; and what is taken away of each colour
  int pan = 0, size = 0;              // the scroll, and of the Earth, 256 as it is and less when it comes nearer
  int8_t wave[224] = {};              // and how far each line goes apart from the others
};
extern Film film;
/// Who reads its letters, or nobody if nobody draws it. Emulation thread.
void films(Heading::Reads reads);
/// Once the picture is done.
void filmed();
/// Whether somebody will draw them. Emulation thread.
void counts(bool apart);
void shades(bool apart);

/// One of the 128 sprites of a picture, as the console keeps it.
struct Sprite {
  uint16_t x = 0, y = 0, look = 0;  // look: its first tile, and 256 if it is of the second table
  uint8_t big = 0, hflip = 0, vflip = 0, palette = 0, priority = 0;
};

/// Ark among them, and the drawing that goes in his place (light/figures.h).
struct Found {
  int from = 0, to = 0;  // his sprites
  int figure = 0, step = 0;
  int palette = -1;  // his, if it is not that of the first of them
  int arm = -1;      // and that of what he has in his hands
  bool mirrored = false;
  bool stays = false;  // nobody draws him: he stays in the picture
  int standsX = 0, standsY = 0;    // the point of him that all his drawings share, in points of the console: where he is, also in the air
  int x = 0, y = 0, w = 0, h = 0;  // where the drawing goes: from the first of the 256 columns, in quarters of a point
};

/// Who is played, left out of the picture so that somebody draws him over it.
struct Hero {
  using Find = bool (*)(const Sprite* sprites, const uint16_t* video, unsigned base, unsigned base2, Found& out);
  bool on = false;       // he is not in this picture
  bool known = false;    // [found] is of this picture
  bool moves = false;    // and [vx], [vy] is how far he has gone since the one before
  int vx = 0, vy = 0, wx = 0, wy = 0;  // and [wx], [wy], the picture before
  Found found;
  int left = 0, top = 0, right = 0, bottom = 0;  // the points round him, in the picture
  uint32_t colors[16] = {};  // his, as the console has them now
  uint32_t arm[16] = {};     // and those of what he has in his hands
  bool less = false;  // the console takes away what is in [seen], and does not add it
  // For each of those points: what is added to who is there, and in the top byte 255, or 0 where something is in front.
  uint32_t seen[224][kView];
  uint8_t how[224][kView];  // and how much there is of him: 128, all
  uint32_t was[224][kView];  // what the console would have drawn of him, with a 5 in the top byte; 0, nothing
};
/// Ark is the first one, although he may not be on; then, the others, as they are in the list of sprites.
constexpr int kHeroes = 24;
extern Hero heroes[kHeroes];
extern Hero& hero;
extern int crowd;            // how many of [heroes] there are, 1 at least
extern bool played;          // some of them is on
extern uint8_t owner[128];   // of each sprite, 1 + which of them, if it is not in the picture
/// Who finds him; none: he stays in the picture. Emulation thread.
void draws(Hero::Find find);
/// And the others: up to [most] from the sprite [first] on, without those of Ark, [from] to [to]. The picture has [columns].
using Others = int (*)(const Sprite* sprites, const uint16_t* video, const uint16_t* cgram, unsigned base, unsigned base2, int first, int from, int to, int columns, Found* out, int most);
void drawsOthers(Others find);

}  // namespace ark_wide

/// Wide where it can be; false: always the picture of the console.
extern "C" void ark_wide_allow(bool on);
/// The windows of dialogue go to ark_wide::letters.
extern "C" void ark_wide_letters(bool apart);
/// Another moment of the game has been loaded: its shape is to be seen from the first picture on.
extern "C" void ark_wide_again();
/// The place that is seen is wide, by the last picture.
extern "C" bool ark_wide_on();
