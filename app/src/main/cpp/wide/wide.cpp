#include "wide.h"

#include <sfc/sfc.hpp>

#include <atomic>

namespace ark_wide {

Frame now;

namespace {

Frame next;
std::atomic<bool> allowed{false}, apart{false};
bool wide = false;
int waited = 0;  // pictures that wait for another shape
int hurry = 0;   // pictures that do not wait: what is seen is new

int word16(int a) { return SuperFamicom::cpu.wram[a] | SuperFamicom::cpu.wram[a + 1] << 8; }
int signed16(int a) { return (int16_t)word16(a); }

// The word of the map of [layer] at that point of the place, in pixels.
unsigned cell(int layer, int x, int y) {
  const uint8_t* w = SuperFamicom::cpu.wram;
  const int l = 2 * layer, width = word16(0x826 + l), height = word16(0x82A + l);
  if (width < 16 || height < 16) return 0;
  x = (x % width + width) % width;
  y = (y % height + height) % height;
  const int at = (word16(0x832 + l) + ((y >> 4) * (width >> 4) + (x >> 4)) * 2) & 0xFFFE;
  const int block = (w[at] | w[at + 1] << 8) & 0x1FF;
  const int tile = (word16(0x83A + l) + block * 8 + (y >> 3 & 1) * 4 + (x >> 3 & 1) * 2) & 0xFFFE;
  return w[tile] | w[tile + 1] << 8;
}

// Where each actor stands in the place, by the game: of the picture that comes, of the one that is drawn and of the last one seen.
constexpr int kActors = 64;
struct Seat {
  int x = 0, y = 0;
};
Seat seatsNext[kActors], seats[kActors], seatsBefore[kActors];
int leap[kActors] = {};  // how much of its last step was in the air

int near10(int registers, int scroll) { return (int)((unsigned)(registers - scroll) << 22) >> 22; }

// Whether a background shows what the place has in that layer, by looking at some points of the 256 columns.
bool shows(int background, int layer) {
  const auto& io = SuperFamicom::ppufast.io;
  const auto& bg = background ? io.bg2 : io.bg1;
  if (bg.tileSize) return false;
  const int sx = signed16(0x81E + 2 * layer), sy = signed16(0x822 + 2 * layer);
  int same = 0, all = 0;
  for (int y = 12; y < 224; y += 24) {
    for (int x = 12; x < 256; x += 24) {
      const int tx = (sx + x) >> 3, ty = (sy + y) >> 3;
      unsigned at = (ty & 31) << 5 | (tx & 31);
      if (bg.screenSize & 1 && tx & 32) at += 0x400;
      if (bg.screenSize & 2 && ty & 32) at += bg.screenSize & 1 ? 0x800 : 0x400;
      same += SuperFamicom::ppufast.vram[(bg.screenAddress + at) & 0x7FFF] == cell(layer, sx + x, sy + y);
      ++all;
    }
  }
  return same * 100 >= all * 80;
}

// ---- the actors at the sides ----

// Numbers inside of the code that chooses and draws the actors (C0:E9A2-F050, the same in every version
// sold in Europe): the picture begins [left] columns before the scroll position and has [width].
struct Patch {
  int at;
  int size;
  uint8_t was[26];
};
const Patch kBox[] = {
#define BOX(a, off1, off2) {a, 24, {0xA5, 0x00, 0x38, 0xED, 0x1E, 0x08, 0xAA, 0x38, 0xE5, 0x18, 0xC9, 0x00, 0x01, 0x90, 0x0B, 0x10, off1, 0x8A, 0x18, 0x65, 0x1C, 0xC9, 0x00, 0x01}}
    BOX(0xE9B2, 0x7D, 0), BOX(0xEA5A, 0x71, 0), BOX(0xEB34, 0x6C, 0),
#undef BOX
};
const int kPieces[] = {0xEEA0, 0xEF2B, 0xEFB8, 0xF045};  // CMP #$0110, BCS +38, SBC #$000F
const uint8_t kPiecesWas[] = {0xC9, 0x10, 0x01, 0xB0, 0x38, 0xE9, 0x0F, 0x00};
const int kOrigin = 0xEC1F;  // LDA scrollX, SEC, SBC #$0010
const uint8_t kOriginWas[] = {0xAD, 0x1E, 0x08, 0x38, 0xE9, 0x10, 0x00};

const int kNumbers = 0xECB3;  // the sprites that lie on the map: SEC, SBC scrollX, CMP #$0110, BCS +24, SEP #$20
const uint8_t kNumbersWas[] = {0x38, 0xED, 0x1E, 0x08, 0xC9, 0x10, 0x01, 0xB0, 0x24, 0xE2, 0x20};
const int kFree = 0xFF10, kFreeSize = 24;  // nothing in the ROM: all the same

uint8_t* rom() { return SuperFamicom::cartridge.rom.data(); }

const uint8_t kScroll[] = {0xED, 0x1E, 0x08};  // SBC scrollX

bool known() {
  if (SuperFamicom::cartridge.rom.size() < 0x200000) return false;
  const uint8_t* b = rom() + kBox[2].at;
  return b[0] == 0xA5 && (!memcmp(b + 3, kScroll, 3) || !memcmp(b + 2, kScroll, 3)) && !memcmp(rom() + kOrigin, kOriginWas, 5);
}

int doneLeft = 0, doneWidth = 256;
bool numbersOut = false;

void put16(uint8_t* p, int v) {
  p[0] = v;
  p[1] = v >> 8;
}

void letOut(int left, int width) {
  if (!known()) return;
  if (!memcmp(rom() + kPieces[0], kPiecesWas, 3)) doneLeft = 0, doneWidth = 256;  // perhaps the game has just been opened
  if (left == doneLeft && width == doneWidth) return;
  // The console must not be in the middle of the code that changes its shape: the next picture will do.
  const uint32_t pc = SuperFamicom::cpu.r.pc.d & 0x3FFFFF;
  if (pc >= 0xE900 && pc < 0xFFFF) return;
  uint8_t* r = rom();
  const bool plain = !left && width == 256;
  if (doneLeft == 0 && doneWidth == 256) {  // the first time everything has to be as it was sold
    for (const auto& p : kBox) if (memcmp(r + p.at, p.was, p.size)) return;
    for (int a : kPieces) if (memcmp(r + a, kPiecesWas, sizeof kPiecesWas)) return;
    if (memcmp(r + kOrigin, kOriginWas, sizeof kOriginWas)) return;
    numbersOut = !memcmp(r + kNumbers, kNumbersWas, sizeof kNumbersWas);
    for (int i = 1; i <= kFreeSize; ++i) numbersOut &= r[kFree + i] == r[kFree];
  }
  doneLeft = left;
  doneWidth = width;
  for (const auto& p : kBox) {
    uint8_t* b = r + p.at;
    if (plain) {
      memcpy(b, p.was, p.size);
      continue;
    }
    // The two SEC and the CLC make room for one ADC #left: the last column is not that exact.
    const uint8_t code[24] = {0xA5, 0x00, 0xED, 0x1E, 0x08, 0x69, (uint8_t)left, (uint8_t)(left >> 8), 0xAA, 0xE5, 0x18,
                              0xC9, (uint8_t)width, (uint8_t)(width >> 8), 0x90, 0x0A, 0x10, (uint8_t)(p.was[16] - 1),
                              0x8A, 0x65, 0x1C, 0xC9, (uint8_t)width, (uint8_t)(width >> 8)};
    memcpy(b, code, sizeof code);
  }
  for (int a : kPieces) {
    put16(r + a + 1, 16 + width);
    put16(r + a + 6, 15 + left);
  }
  put16(r + kOrigin + 5, 16 + left);
  if (!numbersOut) return;
  if (plain) {
    memcpy(r + kNumbers, kNumbersWas, sizeof kNumbersWas);
    memset(r + kFree, r[kFree + kFreeSize], kFreeSize);
    return;
  }
  const uint8_t jump[11] = {0x20, kFree & 0xFF, kFree >> 8, 0xEA, 0xEA, 0xEA, 0xEA, 0xB0, 0x24, 0xE2, 0x20};
  // SEC, SBC scrollX, CLC, ADC #left+16, CMP #width+32, BCS +4, SBC #left+15, CLC, RTS
  uint8_t sub[] = {0x38, 0xED, 0x1E, 0x08, 0x18, 0x69, 0, 0, 0xC9, 0, 0, 0xB0, 0x04, 0xE9, 0, 0, 0x18, 0x60};
  put16(sub + 6, left + 16);
  put16(sub + 9, width + 32);
  put16(sub + 14, left + 15);
  memcpy(r + kFree, sub, sizeof sub);
  memcpy(r + kNumbers, jump, sizeof jump);
}

// ---- where the camera stops ----

// The edges of a room count what there is around it: nothing, or the same stone over and over. In these ones the camera
// stops where the room ends, and it is he who goes on. In blocks of 16 points, as all the edges: left, top, right, bottom.
struct Room {
  int map;
  uint8_t edge[4];  // for the game
  uint8_t end[4];   // and of the room
};
const Room kRooms[] = {
    {0x66, {0, 0, 32, 16}, {4, 0, 26, 14}}, {0x69, {0, 16, 32, 32}, {4, 16, 26, 29}}, {0x6B, {16, 32, 48, 48}, {16, 32, 46, 47}}, {0x9D, {16, 0, 64, 16}, {17, 0, 63, 14}},
    {0xA0, {0, 0, 32, 32}, {1, 0, 31, 30}}, {0xA3, {32, 0, 64, 16}, {33, 1, 63, 14}}, {0xA4, {32, 16, 64, 32}, {34, 16, 63, 30}}, {0xA5, {0, 0, 32, 16}, {1, 0, 31, 14}},
    {0xA8, {0, 0, 32, 32}, {2, 0, 30, 30}}, {0xAC, {32, 0, 80, 16}, {33, 0, 79, 14}}, {0xAD, {0, 0, 48, 16}, {1, 1, 47, 14}}, {0xB4, {32, 0, 64, 16}, {33, 0, 63, 14}},
    {0xEF, {0, 0, 48, 16}, {1, 1, 47, 14}}, {0x102, {0, 0, 64, 48}, {9, 5, 55, 40}}, {0x103, {0, 0, 64, 64}, {9, 5, 55, 46}}, {0x104, {0, 0, 64, 64}, {9, 5, 55, 43}},
    {0x105, {0, 0, 64, 48}, {13, 5, 51, 32}}, {0x108, {0, 0, 48, 48}, {3, 1, 45, 40}}, {0x109, {0, 0, 48, 48}, {1, 1, 47, 39}}, {0x10A, {0, 0, 48, 48}, {3, 0, 45, 39}},
    {0x10B, {0, 0, 48, 48}, {3, 0, 45, 39}}, {0x10C, {0, 0, 48, 48}, {3, 0, 45, 39}}, {0x10F, {0, 0, 48, 64}, {4, 2, 44, 61}}, {0x110, {0, 0, 48, 48}, {3, 2, 45, 45}},
    {0x111, {0, 0, 48, 48}, {3, 2, 45, 42}}, {0x112, {0, 0, 48, 48}, {3, 2, 45, 43}}, {0x113, {0, 0, 48, 48}, {3, 2, 45, 43}}, {0x114, {0, 0, 32, 16}, {1, 0, 31, 13}},
    {0x116, {0, 0, 48, 64}, {3, 1, 45, 55}}, {0x117, {0, 0, 48, 64}, {3, 1, 45, 56}}, {0x118, {0, 0, 48, 64}, {3, 1, 45, 56}}, {0x119, {0, 0, 48, 64}, {3, 1, 45, 56}},
    {0x11A, {0, 0, 48, 64}, {3, 2, 45, 56}}, {0x12D, {0, 0, 64, 16}, {0, 0, 62, 16}}, {0x12E, {0, 16, 32, 64}, {0, 16, 32, 63}}, {0x132, {0, 0, 64, 32}, {0, 0, 63, 32}},
    {0x133, {0, 0, 64, 64}, {1, 0, 64, 62}}, {0x135, {0, 0, 32, 64}, {0, 1, 31, 64}}, {0x13B, {0, 0, 32, 32}, {4, 0, 28, 31}}, {0x13F, {16, 0, 64, 16}, {16, 0, 64, 14}},
    {0x145, {0, 0, 32, 48}, {0, 2, 32, 48}}, {0x146, {0, 0, 32, 14}, {0, 2, 32, 14}}, {0x148, {0, 0, 32, 96}, {0, 2, 32, 96}}, {0x149, {0, 0, 32, 96}, {0, 2, 32, 96}},
    {0x14D, {0, 0, 32, 32}, {0, 2, 32, 32}}, {0x159, {0, 0, 32, 16}, {3, 0, 30, 13}}, {0x15A, {0, 0, 32, 128}, {7, 0, 25, 128}}, {0x15B, {0, 0, 32, 128}, {7, 0, 25, 128}},
    {0x17F, {0, 0, 48, 64}, {1, 0, 47, 64}}, {0x1AE, {0, 0, 32, 16}, {4, 0, 26, 14}}, {0x1B1, {0, 16, 32, 32}, {4, 16, 26, 29}}, {0x1B3, {16, 32, 48, 48}, {16, 32, 46, 47}},
    {0x1B6, {16, 32, 48, 48}, {17, 32, 46, 46}}, {0x1B9, {32, 0, 64, 16}, {32, 1, 59, 14}}, {0x1BA, {32, 16, 64, 32}, {33, 19, 62, 29}}, {0x1BC, {0, 0, 32, 32}, {1, 0, 30, 30}},
    {0x1C1, {0, 16, 32, 32}, {1, 17, 31, 30}}, {0x1C2, {0, 0, 32, 16}, {6, 0, 27, 14}}, {0x1C4, {0, 16, 48, 32}, {1, 16, 47, 30}}, {0x1C5, {0, 32, 48, 48}, {1, 32, 45, 47}},
    {0x1C7, {0, 0, 32, 32}, {1, 0, 30, 30}}, {0x1CA, {0, 16, 32, 32}, {3, 16, 29, 30}}, {0x1CF, {0, 0, 32, 32}, {1, 0, 30, 30}}, {0x1D0, {0, 0, 48, 32}, {1, 0, 44, 30}},
    {0x1D1, {0, 0, 32, 16}, {1, 0, 31, 14}}, {0x1D4, {16, 16, 48, 32}, {16, 16, 46, 30}}, {0x1D6, {0, 0, 64, 64}, {4, 0, 64, 64}}, {0x1D7, {0, 0, 64, 64}, {2, 3, 62, 64}},
    {0x1D8, {0, 0, 64, 48}, {3, 0, 61, 45}}, {0x1D9, {0, 0, 48, 16}, {1, 1, 45, 14}}, {0x1DC, {0, 0, 32, 32}, {2, 0, 30, 30}}, {0x1DF, {0, 32, 48, 48}, {1, 32, 45, 45}},
    {0x1E2, {0, 0, 64, 32}, {0, 1, 64, 19}}, {0x1E3, {0, 0, 32, 64}, {3, 0, 31, 62}}, {0x1E4, {0, 0, 32, 64}, {1, 0, 29, 61}}, {0x1E5, {0, 32, 32, 64}, {4, 34, 28, 63}},
    {0x1E6, {0, 0, 32, 32}, {7, 0, 25, 31}}, {0x1E7, {0, 16, 64, 32}, {1, 16, 63, 31}}, {0x1E9, {0, 0, 32, 32}, {1, 0, 32, 21}}, {0x1EA, {0, 0, 32, 32}, {7, 4, 25, 26}},
    {0x1EC, {0, 0, 48, 48}, {0, 0, 48, 47}}, {0x1ED, {0, 0, 32, 80}, {0, 0, 32, 77}}, {0x1F0, {0, 32, 32, 64}, {0, 32, 32, 63}}, {0x1F1, {0, 0, 32, 32}, {0, 0, 32, 31}},
    {0x1F2, {32, 32, 64, 64}, {33, 32, 63, 60}}, {0x208, {0, 0, 32, 32}, {0, 2, 32, 32}}, {0x21C, {0, 0, 48, 48}, {3, 2, 45, 44}}, {0x21D, {0, 0, 48, 48}, {3, 0, 45, 45}},
    {0x220, {0, 0, 32, 32}, {1, 0, 31, 29}}, {0x227, {0, 0, 48, 16}, {0, 0, 48, 15}}, {0x22C, {0, 0, 64, 48}, {0, 0, 64, 46}}, {0x22D, {0, 0, 48, 16}, {6, 0, 43, 15}},
    {0x230, {0, 0, 32, 32}, {1, 0, 31, 32}}, {0x23B, {0, 32, 32, 48}, {3, 32, 32, 45}}, {0x23C, {32, 32, 64, 48}, {32, 32, 63, 46}}, {0x23D, {0, 0, 32, 80}, {0, 0, 32, 79}},
    {0x23E, {0, 80, 32, 96}, {3, 80, 30, 93}}, {0x242, {0, 0, 32, 48}, {1, 0, 32, 47}}, {0x243, {0, 48, 32, 64}, {3, 48, 32, 62}}, {0x244, {0, 16, 48, 32}, {1, 16, 48, 30}},
    {0x245, {16, 0, 48, 16}, {16, 0, 46, 16}}, {0x247, {0, 0, 64, 32}, {1, 0, 64, 32}}, {0x248, {0, 32, 32, 64}, {3, 32, 31, 61}}, {0x249, {32, 32, 64, 48}, {32, 32, 62, 46}},
    {0x24B, {0, 0, 64, 64}, {1, 1, 63, 64}}, {0x24E, {0, 16, 48, 32}, {1, 16, 47, 32}}, {0x253, {0, 0, 64, 16}, {1, 0, 64, 15}}, {0x255, {0, 0, 32, 48}, {0, 3, 32, 48}},
    {0x256, {0, 0, 32, 16}, {1, 0, 32, 14}}, {0x260, {0, 0, 32, 32}, {0, 0, 32, 30}}, {0x267, {0, 32, 32, 64}, {2, 32, 32, 64}}, {0x2C9, {0, 0, 32, 32}, {0, 0, 31, 32}},
    {0x32B, {0, 32, 32, 48}, {1, 34, 31, 46}}, {0x348, {0, 0, 48, 16}, {1, 1, 47, 14}}, {0x349, {16, 16, 48, 32}, {16, 17, 47, 30}}, {0x34A, {16, 16, 48, 32}, {16, 17, 47, 30}},
    {0x36B, {32, 32, 64, 48}, {32, 33, 63, 46}}, {0x36D, {0, 0, 48, 16}, {1, 1, 47, 14}}, {0x382, {32, 0, 64, 16}, {32, 1, 63, 14}}, {0x384, {0, 0, 48, 16}, {1, 1, 47, 14}},
    {0x3B6, {0, 48, 32, 64}, {1, 48, 31, 62}}, {0x3B9, {0, 80, 32, 96}, {8, 81, 31, 94}}, {0x3E0, {16, 0, 64, 16}, {16, 1, 64, 14}}, {0x41E, {0, 0, 64, 64}, {3, 0, 64, 64}},
    {0x41F, {0, 0, 64, 48}, {3, 0, 61, 45}}, {0x421, {0, 0, 64, 32}, {1, 1, 63, 30}}, {0x422, {0, 32, 48, 64}, {1, 34, 47, 62}}, {0x425, {0, 0, 48, 64}, {0, 0, 48, 62}},
    {0x426, {0, 0, 48, 64}, {2, 1, 46, 63}}, {0x427, {0, 0, 32, 32}, {7, 0, 25, 28}}, {0x428, {32, 0, 64, 32}, {34, 1, 62, 30}}, {0x429, {32, 32, 64, 48}, {33, 34, 62, 47}},
    {0x42A, {0, 32, 32, 48}, {1, 34, 31, 47}}, {0x42C, {0, 0, 32, 64}, {1, 2, 31, 63}}, {0x42F, {0, 0, 64, 48}, {0, 0, 64, 46}}, {0x433, {16, 16, 48, 48}, {23, 20, 41, 43}},
    {0x439, {16, 0, 48, 16}, {16, 1, 47, 14}}, {0x43A, {16, 16, 48, 32}, {16, 17, 48, 30}},
};
// The instructions that stop the camera, the same in every version sold in Europe: each reads an edge, $0874 to $087A,
// and can have the number in its place. The game's memory is left alone: other things look at the edges there.
const struct { int at; uint8_t was, number, edge; } kStops[] = {
    {0xF826, 0xED, 0xE9, 0}, {0xF82F, 0xAD, 0xA9, 0}, {0xF83B, 0xCD, 0xC9, 2}, {0xF840, 0xAD, 0xA9, 2},
    {0xF851, 0xED, 0xE9, 1}, {0xF85A, 0xAD, 0xA9, 1}, {0xF86A, 0xCD, 0xC9, 3}, {0xF86F, 0xAD, 0xA9, 3},
    {0x7900F, 0xED, 0xE9, 0}, {0x79018, 0xAD, 0xA9, 0}, {0x79024, 0xCD, 0xC9, 2}, {0x79029, 0xAD, 0xA9, 2},
    {0x79037, 0xED, 0xE9, 1}, {0x79040, 0xAD, 0xA9, 1}, {0x79050, 0xCD, 0xC9, 3}, {0x79055, 0xAD, 0xA9, 3},
    {0xDA1EE, 0xED, 0xE9, 0}, {0xDA1F7, 0xAD, 0xA9, 0}, {0xDA204, 0xCD, 0xC9, 2}, {0xDA209, 0xAD, 0xA9, 2},
    {0xDA21B, 0xED, 0xE9, 1}, {0xDA224, 0xAD, 0xA9, 1}, {0xDA235, 0xCD, 0xC9, 3}, {0xDA23A, 0xAD, 0xA9, 3},
};

struct Ends {
  int at[4];
};

/// Where the camera stops in this place, for the picture of [wide] columns. False: where the game says.
bool endsOf(int map, Ends& ends) {
  for (const auto& r : kRooms) {
    if (r.map != map) continue;
    for (int i = 0; i < 4; ++i) if (signed16(0x874 + 2 * i) != r.edge[i] * 16) return false;
    const int least[2] = {kView, 224};
    for (int i = 0; i < 2; ++i) {
      int from = r.end[i] * 16, to = r.end[i + 2] * 16;
      // A small room stays in the middle.
      if (to - from < least[i]) from = std::max(r.edge[i] * 16, std::min((from + to - least[i]) / 2, r.edge[i + 2] * 16 - least[i])), to = from + least[i];
      ends.at[i] = from, ends.at[i + 2] = to;
    }
    return true;
  }
  return false;
}

/// The camera stops at [ends]; null: where the game says. False if it is still as it was before.
bool stopAt(const Ends* ends) {
  if (SuperFamicom::cartridge.rom.size() < 0x200000) return false;
  uint8_t* r = rom();
  const int below = word16(0x866) - 224;  // the game leaves some lines under the picture
  const auto put = [&](bool write) {
    bool same = true;
    for (const auto& s : kStops) {
      const int value = !ends ? 0x874 + 2 * s.edge : ends->at[s.edge] + (s.edge == 3 ? below : 0);
      const uint8_t code[3] = {ends ? s.number : s.was, (uint8_t)value, (uint8_t)(value >> 8)};
      same &= !memcmp(r + s.at, code, 3);
      if (write) memcpy(r + s.at, code, 3);
    }
    return same;
  };
  if (put(false)) return true;
  for (const auto& s : kStops) {
    const uint8_t* b = r + s.at;
    if (b[0] != s.number && (b[0] != s.was || b[1] != 0x74 + 2 * s.edge || b[2] != 0x08)) return false;  // another game
  }
  const uint32_t pc = SuperFamicom::cpu.r.pc.d & 0x3FFFFF;
  for (const auto& s : kStops) if (pc >= (uint32_t)s.at - 4 && pc <= (uint32_t)s.at + 4) return false;  // the next picture will do
  put(true);
  return true;
}

}  // namespace

unsigned word(int background, unsigned hoffset, unsigned voffset, int x, int y) {
  const int l = now.layer[background], sx = now.scroll[l][0], sy = now.scroll[l][1];
  return cell(l, sx + near10(hoffset, sx) + x, sy + near10(voffset, sy) + y);
}

void prepare(bool dark, int mode) {
  Frame f;
  const uint8_t* w = SuperFamicom::cpu.wram;
  for (int i = 0; i < kActors; ++i) seatsNext[i] = {word16(0x1000 + 0x40 * i), word16(0x1002 + 0x40 * i)};
  const int map = word16(0x47E);
  const bool playing = w[0x656] >= 1 && w[0x656] <= 60 && word16(0x657) > 0 && map > 1 && map != 4;
  const bool world = playing && mode == 7 && w[0x48B] & 0x40;
  const bool swapped = w[0x86A] & 0x80;
  int left = signed16(0x874), right = signed16(0x878);
  bool can = false;
  if (allowed && playing && known()) {
    if (world) {
      can = true;
    } else if (mode == 1 && right - left >= kView && word16(0x826) >= kView) {
      f.layer[swapped] = 0;
      can = shows(swapped, 0);
      if (word16(0x828) >= 256 && shows(!swapped, 1)) f.layer[!swapped] = 1;
    }
  }
  // In the dark nobody sees the change. In the light only if it is for long: a spell is not.
  if (can == wide) waited = 0;
  else if (dark || hurry || !allowed || ++waited > 25) wide = can, waited = 0;
  if (hurry) --hurry;
  // In the dark, already: the place is about to be put where the camera will be.
  Ends ends;
  const bool room = (wide || (dark && allowed)) && !world && endsOf(map, ends);
  if (stopAt(room ? &ends : nullptr) && room) left = ends.at[0], right = ends.at[2];
  if (!wide) {
    letOut(0, 256);
    next = Frame{};
    if (playing) next.overlay = std::min(word16(0x10CA0) / 4, 128);
    return;
  }
  if (world) {
    f.margin = kSide;
    f.crop = 0;
    letOut(0, 256);
    next = f;
    return;
  }
  for (int l = 0; l < 2; ++l) {
    f.scroll[l][0] = signed16(0x81E + 2 * l);
    f.scroll[l][1] = signed16(0x822 + 2 * l);
  }
  const int from = std::max(-2 * kSide, std::min(0, std::max(left, std::min(right - kView, f.scroll[0][0] - kSide)) - f.scroll[0][0]));
  f.margin = 2 * kSide;
  f.crop = f.margin + from;
  f.shift = from + kSide;
  f.overlay = std::min(word16(0x10CA0) / 4, 128);
  letOut(-from, kView);
  next = f;
}

Slot slot;
Letters letters;
Heading heading;

namespace {

Heading::Reads reads = nullptr;
bool quills = false;

/// The colour of a point of a sprite, 0-15.
template <typename Object>
int pixel(const Object& o, int x, int y) {
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io.obj;
  const int tile = o.character + x / 8 + y / 8 * 16;
  const unsigned at = io.tiledataAddress + (o.nameselect ? (1 + io.nameselect) << 12 : 0) + (tile & 255) * 16 + (y & 7);
  const int a = p.vram[at & 0x7FFF], b = p.vram[(at + 8) & 0x7FFF], n = 7 - (x & 7);
  return (a >> n & 1) | (a >> (n + 8) & 1) << 1 | (b >> n & 1) << 2 | (b >> (n + 8) & 1) << 3;
}

/// The screen where a game is begun, saved, copied or erased is known by its rolls of parchment.
bool saving() {
  Heading& h = heading;
  if (h.any) h = Heading();
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io;
  if (io.bgMode != 1 || io.obj.baseSize || io.displayDisable) return false;
  // It is written over whatever place he was in, so the place says nothing.
  bool above = false, below = false;
  for (int i = 0; i < 128; ++i) {
    const auto& o = p.objects[i];
    if (o.character == 2 && o.nameselect && o.size && o.palette == 6 && o.x == 24) above |= o.y == 56, below |= o.y == 204;
  }
  if (!above || !below) return false;
  h.any = true;
  h.bright = io.displayBrightness / 15.f;
  int first = -1, n = 0;
  for (int i = 0; i < 128 && reads && n < Heading::kMost; ++i) {
    const auto& o = p.objects[i];
    const bool letter = o.size && o.palette == 4 && !o.nameselect && o.character >= 0xB0 && !o.hflip && !o.vflip && o.y < 48;
    const int cell = first >= 0 ? (o.x - p.objects[first].x) / 12 : 0;
    if (first >= 0 && (!letter || o.y != p.objects[first].y || cell <= h.cell[n - 1] || cell > h.cell[n - 1] + 3)) break;
    if (!letter) continue;
    if (first < 0) first = i, h.x = o.x, h.y = o.y - 1;
    h.cell[n] = cell;
    for (int y = 0; y < 16; ++y) {
      h.letter[n][y] = 0;
      for (int x = 0; x < 16; ++x) h.letter[n][y] |= (uint16_t)((pixel(o, x, y) == 1) << x);
    }
    ++n;
  }
  if (n > 2 && reads(h.letter, n)) {
    const uint32_t v = p.lightTable[io.displayBrightness][p.cgram[128 + 4 * 16 + 1]];
    h.color = (v & 0xff00) | (v & 0xff) << 16 | (v >> 16 & 0xff);
    h.count = n;
    for (int i = 0; i < n; ++i) h.sprite[first + i] = true;
  }
  for (int i = 0; i < 128 && quills; ++i) {
    const auto& o = p.objects[i];
    if (!o.size || !o.nameselect || o.character != 0x2A || o.palette != 4 || o.hflip || o.vflip || o.y > 224) continue;
    if (pixel(o, 8, 0) != 10 || pixel(o, 1, 15) != 10 || pixel(o, 15, 3) != 15) continue;  // it is something else
    h.quill = h.sprite[i] = true;
    h.quillX = o.x, h.quillY = o.y - 1;
    break;
  }
  return true;
}

// Only what is said while playing: the windows of the menus and the shops have their things at their sides.
void window() {
  Letters& l = letters;
  l.on = l.menu = l.crumbs = false;
  l.bright = SuperFamicom::ppufast.io.displayBrightness / 15.f;
  const bool menu = saving();
  const uint8_t* w = SuperFamicom::cpu.wram;
  const auto& io = SuperFamicom::ppufast.io;
  const int map = word16(0x47E);
  if (apart && menu) {
    const auto word = [&](int x, int y) { return SuperFamicom::ppufast.vram[(io.bg3.screenAddress + y * 32 + x) & 0x7FFF]; };
    bool some = false;
    for (int y = 11; y < 25 && !some; ++y) for (int x = 3; x < 29 && !some; ++x) some = letter(word(x, y));
    l.plain = l.menu = true;
    l.column = 2, l.row = 10, l.columns = 28, l.rows = 16;
    l.left = 16, l.top = 79;
    l.on = some && !(io.bg3.hoffset & 511) && !(io.bg3.voffset & 511) && !io.bg3.screenSize;
    if (l.on) memset(l.point, 0, sizeof l.point);
    return;
  }
  if (!apart || io.bgMode != 1 || w[0x656] < 1 || w[0x656] > 60 || !word16(0x657) || map <= 1 || map == 4) return;
  const int width = word16(0xDAE), lines = word16(0xDB2), offset = word16(0xDB6) / 2;
  if (width < 4 || width > 28 || lines < 1 || lines > 6 || offset >= 0x400) return;
  const int column = offset & 31, row = offset >> 5;
  if (column < 1 || column + width > 31 || row < 1 || row + 2 * lines > 31) return;
  const auto tile = [&](int x, int y) { return SuperFamicom::ppufast.vram[(io.bg3.screenAddress + y * 32 + x) & 0x7FFF] & 0x3FF; };
  l.plain = tile(column - 1, row - 1) != 0x10 || tile(column + width, row + 2 * lines) != 0x17;
  if (l.plain) {
    if (!(w[0xDA4] & 4)) return;
    bool some = false;
    for (int y = 0; y < 2 * lines && !some; ++y) for (int x = 0; x < width && !some; ++x) some = letter(tile(column + x, row + y));
    if (!some) return;
    int out = 0;
    for (int y = 0; y < 32; ++y) for (int x = 0; x < 32; ++x) out += (x < column - 1 || x > column + width || y < row - 1 || y > row + 2 * lines) && letter(tile(x, y));
    l.crumbs = out > 0 && out <= 4;
  }
  l.column = column - 1;
  l.row = row - 1;
  l.columns = width + 2;
  l.rows = 2 * lines + 2;
  l.left = (l.column * 8 - (int)(io.bg3.hoffset & 255) + 256) % 256;
  l.top = (l.row * 8 - 1 - (int)(io.bg3.voffset & 255) + 256) % 256;
  l.on = l.left + l.columns * 8 <= 256 && l.top + l.rows * 8 <= 232;
  if (l.on) memset(l.point, 0, sizeof l.point);
}

}  // namespace

Marks marks;
Hits hits;
Falls falls;
Caption caption;
Loose loose;
Spark spark;
Carried carried;
Things things;
Price price;
int (*isThing)(const uint8_t*, const uint32_t*, float*) = nullptr;

namespace {

bool counted = false;
bool handed = false;

// The game keeps the thing in the same four tiles, as one more of those that are in the scene: it goes away from its place when
// the camera stops at an edge.
void hold() {
  Slot& s = slot;
  if (s.on) memset(s.sprite, 0, sizeof s.sprite);
  s.on = s.hidden = false;
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io;
  if (io.bgMode != 1 || !io.bg3.aboveEnable || io.bg3.screenSize || io.bg3.tileSize || io.displayDisable || io.obj.baseSize) return;
  for (int y = 0; y < 4 && !s.on; ++y) {
    for (int x = 5; x < 10 && !s.on; ++x) {
      const unsigned a = io.bg3.screenAddress + y * 32 + x;
      s.on = (p.vram[a & 0x7FFF] & 0xC3FF) == 0x0C && (p.vram[(a + 1) & 0x7FFF] & 0xC3FF) == 0x0D;
    }
  }
  if (!s.on) return;
  s.bright = io.displayBrightness;
  s.hidden = handed;
  for (int i = 0; i < 128; ++i) {
    const auto& o = p.objects[i];
    const int column = o.character & 1, row = o.character >> 4 & 1;
    s.sprite[i] = !o.size && !o.nameselect && (o.character & 0xEE) == 0x6E && o.priority == 3 && o.y == 17 + 8 * row;
    s.x[i] = 56 + 8 * column;
  }
}

void mark() {
  Marks& m = marks;
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io;
  const auto& w = io.bg3.window;
  if (m.on) memset(m.cell, 0, sizeof m.cell);
  m.on = false;
  m.count = 0;
  if (!counted || io.bgMode != 1 || !io.bg3.aboveEnable || io.bg3.screenSize || io.bg3.tileSize || (w.aboveEnable && (w.oneEnable || w.twoEnable)) || io.displayDisable) return;
  const auto vram = [&](unsigned a) { return p.vram[a & 0x7FFF]; };
  // The numbers are there: those of the 0 and the 1 are looked at.
  static const uint16_t kZero[8] = {0, 0, 0, 0x1c, 0x1c3e, 0x3649, 0x2255, 0x6295}, kOne[8] = {0, 0, 0, 0x0e, 0x0e1f, 0x1e21, 0x344a, 0x043a};
  for (int i = 0; i < 8; ++i) if (vram(io.bg3.tiledataAddress + 0x21 * 8 + i) != kZero[i] || vram(io.bg3.tiledataAddress + 0x22 * 8 + i) != kOne[i]) return;
  const auto tile = [&](int x, int y) { return vram(io.bg3.screenAddress + (y & 31) * 32 + x); };
  const auto color = [&](unsigned t, int c) {
    const uint32_t v = p.lightTable[io.displayBrightness][p.cgram[(t >> 10 & 7) * 4 + c]];
    return (v & 0xff00) | (v & 0xff) << 16 | (v >> 16 & 0xff);
  };
  static const struct { int what, first, second, third; } kWords[] = {{11, 0x02, 0x03, 0}, {12, 0x3D, 0x3E, 0x2E}, {13, 0x0C, 0x0D, 0}, {14, 0x0E, 0x0F, 0}};
  for (int y = 0; y < 28; ++y) {
    for (int x = 1; x < 31; ++x) {
      const unsigned t = tile(x, y), n = t & 0x3FF;
      if (!n || (t & 0xC000) || m.count == Marks::kMost || m.cell[y * 32 + x]) continue;
      Mark a;
      a.x = (x * 8 - (int)(io.bg3.hoffset & 255) + 256) % 256;
      a.y = (y * 8 - 1 - (int)(io.bg3.voffset & 255) + 256) % 256;
      if ((n >= 0x21 && n <= 0x2A) || n == 0x2F) {
        const unsigned below = tile(x, y + 1);
        if ((below & 0xC3FF) != n + 0x10) continue;
        a.what = n == 0x2F ? 10 : n - 0x21;
        a.color[0] = color(t, 3), a.color[1] = color(t, 2), a.color[2] = color(below, 3), a.color[3] = color(below, 2);
        m.cell[y * 32 + x] = m.cell[(y + 1 & 31) * 32 + x] = true;
        m.all[m.count++] = a;
        continue;
      }
      if (n == 0x49 && (tile(x, y + 1) & 0x3FF) == 0x59) {
        const unsigned below = tile(x, y + 1);
        a.what = 15;
        a.color[0] = color(t, 3), a.color[1] = color(t, 2), a.color[2] = color(below, 3), a.color[3] = color(below, 2);
        m.cell[y * 32 + x] = m.cell[(y + 1 & 31) * 32 + x] = true;
        m.all[m.count++] = a;
        continue;
      }
      if (n == 0x40 && (tile(x + 1, y) & 0xC3FF) == 0x41 && (tile(x, y + 1) & 0xC3FF) == 0x50 && (tile(x + 1, y + 1) & 0xC3FF) == 0x51) {
        a.what = 16;
        a.color[0] = color(t, 3);
        for (const int c : {0, 1}) m.cell[y * 32 + x + c] = m.cell[(y + 1 & 31) * 32 + x + c] = true;
        m.all[m.count++] = a;
        continue;
      }
      for (const auto& w : kWords) {
        if ((int)n != w.first || (int)(tile(x + 1, y) & 0x3FF) != w.second) continue;
        a.what = w.what;
        a.color[0] = color(t, 1), a.color[1] = color(t, 2);
        m.cell[y * 32 + x] = m.cell[y * 32 + x + 1] = true;
        if (w.what == 13 && slot.hidden) continue;
        if (w.third && (int)(tile(x + 2, y) & 0x3FF) == w.third) m.cell[y * 32 + x + 2] = true;
        m.all[m.count++] = a;
      }
    }
  }
  m.on = m.count > 0;
}

// Whether all that is written in the parchment has been taken.
void alone() {
  const auto& p = SuperFamicom::ppufast;
  const auto& bg = p.io.bg3;
  Heading& h = heading;
  if (h.naming) { h.alone = h.count > 0; return; }
  h.alone = h.any && h.count && (letters.menu || !letters.on) && !(bg.hoffset & 511) && !(bg.voffset & 511) && !bg.screenSize;
  for (int y = 0; y < 28 && h.alone; ++y) {
    for (int x = 1; x < 31 && h.alone; ++x) {
      const unsigned n = p.vram[(bg.screenAddress + y * 32 + x) & 0x7FFF] & 0x3FF;
      const bool inside = letters.on && y >= letters.row && y < letters.row + letters.rows && x >= letters.column && x < letters.column + letters.columns;
      h.alone = !n || (marks.on && marks.cell[y * 32 + x]) || (inside && letter(n));
    }
  }
}

bool veiled = false;
int apartFor = 0;  // pictures still to come in which the veil is apart
bool shaded = false;

// They are the first sprites, one after another, and they come down from the right until each one is in its place.
void name() {
  static struct { int seen, x, y, vx, vy; } last[Caption::kMost];
  static int now_ = 0;
  Caption& t = caption;
  if (t.count) memset(t.sprite, 0, sizeof t.sprite);
  t.count = 0;
  ++now_;
  const Caption::Step before = t.trail[t.at];
  t.at = (t.at + 1) & (Caption::kTrail - 1);
  t.trail[t.at] = {false, 0, 0};
  struct End {  // it goes away over the top; anything else is another scene
    Caption& t;
    Caption::Step before;
    ~End() {
      const Caption::Step is = t.trail[t.at];
      if (!is.there && before.there && before.y > 0) for (auto& s : t.trail) s.there = false;
      if (is.there && !before.there && is.y > 0) for (auto& s : t.trail) s = is;  // a moment kept with the name already there
    }
  } end{t, before};
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io;
  if (!reads || heading.any || io.bgMode != 1 || io.obj.baseSize || !(io.obj.aboveEnable || io.obj.belowEnable) || io.displayDisable) return;
  for (int i = 0; i < std::min(now.overlay, 128); ++i) {
    const auto& o = p.objects[i];
    if (!o.size || o.nameselect || o.palette != 2 || o.priority != 3 || o.hflip || o.vflip || o.character < 0xB0 || o.character & 0x11 ^ 0x10) continue;
    if (t.count == Caption::kMost) break;
    auto& l = t.all[t.count];
    l.which = (o.character - 0xB0 >> 5) * 8 + (o.character >> 1 & 7);
    if (l.which >= Caption::kMost) continue;
    for (int y = 0; y < 16; ++y) {
      l.is[y] = 0;
      for (int x = 0; x < 16; ++x) l.is[y] |= (uint16_t)((pixel(o, x, y) == 1) << x);
    }
    if (!reads(&l.is, 1)) continue;
    l.x = o.x >= 352 ? o.x - 512 : (int)o.x, l.y = (o.y >= 224 ? o.y - 256 : (int)o.y) - 1;
    const uint32_t v = p.lightTable[io.displayBrightness][p.cgram[128 + o.palette * 16 + 1]];
    l.color = (v & 0xff00) | (v & 0xff) << 16 | (v >> 16 & 0xff);
    auto& was = last[l.which];
    const bool there = was.seen == now_ - 1;
    l.wx = there ? was.vx : 0, l.wy = there ? was.vy : 0;
    l.vx = there ? l.x - was.x : 0, l.vy = there ? l.y - was.y : 0;
    if (std::abs(l.vx) > 24 || std::abs(l.vy) > 24) l.vx = l.vy = l.wx = l.wy = 0;
    was = {now_, l.x, l.y, l.vx, l.vy};
    if (!l.which) t.trail[t.at] = {true, l.x, l.y};
    t.sprite[i] = true;
    ++t.count;
  }
}

// What is left. [o]: a sprite or a cell that has one, and nothing else but its shadow.
template <typename Point>
bool mask(uint16_t* is, int behind, const Point& at) {
  int dots = 0;
  for (int y = 0; y < 16; ++y) {
    is[y] = 0;
    for (int x = 0; x < 16; ++x) {
      const int c = at(x, y);
      if (c == 1) is[y] |= (uint16_t)(1 << x), ++dots;
      else if (c != behind && c != 2 && c != 3) return false;
    }
  }
  return dots > 0;
}

void stray() {
  static struct { int seen, x, y, vx, vy; } last[512];
  static int now_ = 0;
  Loose& l = loose;
  ++now_;
  if (l.any) memset(l.sprite, 0, sizeof l.sprite);
  l.any = false, l.count = 0;
  heading.naming = false;
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io;
  if (!reads || io.displayDisable || io.obj.baseSize || io.bgMode == 7) return;
  const auto color = [&](int c) {
    const uint32_t v = p.lightTable[io.displayBrightness][p.cgram[c]];
    return (v & 0xff00) | (v & 0xff) << 16 | (v >> 16 & 0xff);
  };
  for (int i = 0; i < 128 && l.count < Loose::kMost; ++i) {
    const auto& o = p.objects[i];
    if (!o.size || o.hflip || o.vflip || (o.y >= 224 && o.y < 240) || o.x == 256 || o.character & 1) continue;
    if (hits.sprite[i] || caption.sprite[i] || falls.sprite[i] || heading.sprite[i] || film.sprite[i]) continue;
    auto& a = l.all[l.count];
    if (!mask(a.is, 0, [&](int x, int y) { return pixel(o, x, y); }) || !reads(&a.is, 1)) continue;
    a.kind = heading.any && o.y < 56 ? Loose::kName : Loose::kFlies;
    a.x = o.x >= 352 ? o.x - 512 : (int)o.x, a.y = (o.y >= 224 ? o.y - 256 : (int)o.y) - 1;
    a.color = color(128 + o.palette * 16 + 1);
    auto& was = last[o.character | o.nameselect << 8];
    const bool there = was.seen == now_ - 1;
    a.wx = there ? was.vx : 0, a.wy = there ? was.vy : 0;
    a.vx = there ? a.x - was.x : 0, a.vy = there ? a.y - was.y : 0;
    if (std::abs(a.vx) > 32 || std::abs(a.vy) > 32) a.vx = a.vy = a.wx = a.wy = 0;
    was = {now_, a.x, a.y, a.vx, a.vy};
    l.sprite[i] = l.any = true;
    ++l.count;
  }
  // The screen of his name has two screens of letters in the third background, each one alone in two tiles by two.
  if (!heading.any || letters.on || io.bg3.screenSize != 2 || io.bg3.tileSize || io.bg3.hoffset & 511 || !(io.bg3.aboveEnable || io.bg3.belowEnable)) return;
  const auto tile = [&](int x, int y) { return p.vram[(io.bg3.screenAddress + y * 32 + x) & 0x7FFF]; };
  int keys = 0;
  for (int y = 10; y < 62; ++y) {
    for (int x = 3; x < 28 && l.count < Loose::kMost; ++x) {
      const unsigned t = tile(x, y), n = t & 0x3FF;
      if (n & 3 || t & 0xC000 || (tile(x + 1, y) & 0x3FF) != n + 1 || (tile(x, y + 1) & 0x3FF) != n + 2 || (tile(x + 1, y + 1) & 0x3FF) != n + 3) continue;
      auto& a = l.all[l.count];
      const bool clean = mask(a.is, 3, [&](int px, int py) {
        const uint16_t w = p.vram[(io.bg3.tiledataAddress + (n + px / 8 + py / 8 * 2) * 8 + (py & 7)) & 0x7FFF];
        return (w >> (7 - (px & 7)) & 1) | (w >> (15 - (px & 7)) & 1) << 1;
      });
      if (!clean) continue;
      a.kind = reads(&a.is, 1) ? Loose::kKey : Loose::kOdd;
      a.x = x * 8, a.y = y * 8 - 1 - (int)(io.bg3.voffset & 511);
      a.vx = a.vy = a.wx = a.wy = 0;
      a.color = color((t >> 10 & 7) * 4 + 1);
      ++l.count, ++keys, ++x;
    }
  }
  heading.naming = keys > 10;
  if (!heading.naming) l.count -= keys;
}

void shine() {
  Spark& s = spark;
  const Spark was = s;
  if (s.on) s = Spark{};
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io;
  if (!counted || word16(0x47E) != 0x24 || io.displayDisable || io.obj.baseSize) return;
  for (int i = 0; i < 128; ++i) {
    const auto& o = p.objects[i];
    const int t = o.character;
    if ((t != 0x24 && t != 0x25 && t != 0x34 && t != 0x50) || o.nameselect || o.size || o.palette != 2 || o.priority != 3 || (o.y >= 224 && o.y < 240) || o.x == 256) continue;
    s.sprite[i] = true;
    if (s.on) continue;
    s.on = true;  // a point alone, or a fourth part of the ball: its middle is in one of its corners
    s.x = (o.x >= 352 ? o.x - 512 : (int)o.x) + (t == 0x34 ? 4 : o.hflip ? 0 : 8) + (i < now.overlay ? now.shift : 0);
    s.y = (o.y >= 224 ? o.y - 256 : (int)o.y) - 1 + (t == 0x34 ? 4 : o.vflip ? 0 : 8);
  }
  if (!s.on) return;
  s.bright = io.displayBrightness / 15.f;
  if (!was.on || std::abs(s.x - was.x) > 24 || std::abs(s.y - was.y) > 24) return;
  s.vx = s.x - was.x, s.vy = s.y - was.y, s.wx = was.vx, s.wy = was.vy;
}

// 16 x 16 points from four tiles of 16 colours, [next] words from the upper ones to the lower ones.
void points(uint8_t* to, uint32_t* its, unsigned at, unsigned next, int colors) {
  const auto& p = SuperFamicom::ppufast;
  const auto up = [](unsigned v) { return (uint32_t)(v << 3 | v >> 2); };
  for (int n = 0; n < 256; ++n) {
    const int x = n & 15, y = n >> 4, bit = 7 - (x & 7);
    const unsigned t = at + (x >> 3) * 16 + (y >> 3) * next + (y & 7);
    const uint16_t a = p.vram[t & 0x7FFF], b = p.vram[(t + 8) & 0x7FFF];
    to[n] = (a >> bit & 1) | (a >> (bit + 8) & 1) << 1 | (b >> bit & 1) << 2 | (b >> (bit + 8) & 1) << 3;
  }
  for (int i = 0; i < 16; ++i) {
    const uint16_t k = p.cgram[colors + i];
    its[i] = i ? 0xFF000000u | up(k & 31) | up(k >> 5 & 31) << 8 | up(k >> 10 & 31) << 16 : 0;
  }
}

// The rooms of the box have a whole background for them, with four tiles in a row for each one.
void shelves() {
  Things& s = things;
  if (s.layer >= 0) memset(s.cell, 0, sizeof s.cell);
  s.layer = -1, s.count = 0;
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io;
  if (!isThing || !counted || io.bgMode != 1 || io.displayDisable || !(word16(0x97C) & 0x8000)) return;
  const float all = io.displayBrightness / 15.f;
  for (int layer = 0; layer < 2 && s.layer < 0; ++layer) {
    const auto& bg = layer ? io.bg2 : io.bg1;
    if (bg.screenSize || bg.tileSize || !(bg.aboveEnable || bg.belowEnable)) continue;
    const auto tile = [&](int x, int y) { return p.vram[(bg.screenAddress + y * 32 + x) & 0x7FFF]; };
    for (int y = 0; y < 31; ++y) {
      for (int x = 0; x < 31 && s.count < Things::kMost; ++x) {
        const unsigned t = tile(x, y), n = t & 0x3FF;
        if (!n || n & 3 || t & 0xC000 || tile(x + 1, y) != t + 1 || tile(x, y + 1) != t + 2 || tile(x + 1, y + 1) != t + 3) continue;
        uint8_t which[256];
        uint32_t its[16];
        float lit = 1;
        points(which, its, bg.tiledataAddress + n * 16, 32, (t >> 10 & 7) * 16);
        const int id = isThing(which, its, &lit);
        if (!id) continue;
        s.all[s.count++] = {id, (int)((x * 8 - bg.hoffset) & 255), (int)((y * 8 - 1 - bg.voffset) & 255), all * lit};
        for (const int c : {0, 1, 32, 33}) s.cell[y * 32 + x + c] = true;
        s.layer = layer;
      }
    }
  }
}

void sell() {
  Price& s = price;
  if (s.count) memset(s.sprite, 0, sizeof s.sprite);
  s.count = 0;
  if (!isThing || !counted || !carried.on || !carried.thing) return;
  const auto& p = SuperFamicom::ppufast;
  int all[Price::kMost], many = 0, row = -1;
  for (int i = 0; i < 128; ++i) {  // the two signs say that it is that
    const auto& o = p.objects[i];
    if (!o.size && !o.nameselect && o.palette == 4 && o.character == 0x5A && o.x < 256) row = o.y;
  }
  if (row < 0) return;
  bool equals = false;
  for (int i = 0; i < 128 && many < Price::kMost; ++i) {
    const auto& o = p.objects[i];
    if (o.size || o.nameselect || o.x >= 256 || o.hflip || o.vflip) continue;
    const int t = o.character, v = t == 0x5A ? Price::kTimes : t == 0x5B ? Price::kEquals : t == 0x5E ? Price::kCoin : -1;
    if (v < 0 || (v == Price::kCoin ? o.palette != 2 || std::abs((int)o.y - row) > 6 : o.palette != 4 || o.y != row)) continue;
    equals |= v == Price::kEquals;
    s.all[many] = {v, (int)o.x, (int)o.y - 1};
    all[many++] = i;
  }
  if (!equals) return;
  s.count = many, s.bright = carried.bright;  // the numbers are in hits
  for (int i = 0; i < many; ++i) s.sprite[all[i]] = true;
}

void carry() {
  Carried& c = carried;
  const Carried was = c;
  c.on = false;
  std::fill(c.sprite, c.sprite + 128, false);
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io;
  if (!counted || io.displayDisable || io.obj.baseSize || io.bgMode == 7) return;
  for (int i = 0; i < 128; ++i) {
    const auto& o = p.objects[i];
    if (o.character != 0x6A || o.nameselect || !o.size || o.palette != 7 || o.vflip || (o.y >= 224 && o.y < 240) || o.x == 256) continue;
    uint8_t which[256];
    uint32_t its[16];
    points(which, its, io.obj.tiledataAddress + 0x6A * 16, 256, 240);
    for (int n = 0; n < 256; ++n) c.points[n] = its[which[n]];
    c.is = 0xCBF29CE484222325ull;
    for (const uint32_t v : c.points) c.is = (c.is ^ v) * 0x100000001B3ull;
    c.thing = isThing ? isThing(which, its, &c.lit) : 0;
    if (c.thing && o.hflip) continue;  // those are never turned
    c.on = true, c.flip = o.hflip;
    c.x = (o.x >= 352 ? o.x - 512 : (int)o.x) + (i < now.overlay ? now.shift : 0);
    c.y = (o.y >= 224 ? o.y - 256 : (int)o.y) - 1;
    c.sprite[i] = c.thing || c.known == c.is;
    break;
  }
  c.vx = c.vy = c.wx = c.wy = 0;
  if (!c.on) return;
  c.bright = io.displayBrightness / 15.f;
  if (!was.on || std::abs(c.x - was.x) > 24 || std::abs(c.y - was.y) > 24) return;
  c.vx = c.x - was.x, c.vy = c.y - was.y, c.wx = was.vx, c.wy = was.vy;
}

void hit(bool big) {
  Hits& h = hits;
  Falls& f = falls;
  if (f.count) memset(f.sprite, 0, sizeof f.sprite);
  f.count = 0;
  if (h.count) memset(h.sprite, 0, sizeof h.sprite);
  h.count = 0;
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io;
  if ((!counted && !shaded) || io.bgMode == 7 || io.obj.baseSize || !io.obj.aboveEnable || io.displayDisable) return;
  static const uint16_t kZero[16] = {0x3804, 0x4c32, 0x4c22, 0x542a, 0x6412, 0x6412, 0x3844, 0x38, 0x3838, 0x4c4c, 0x4c4c, 0x5454, 0x6464, 0x6464, 0x3838, 0};
  for (int i = 0; i < 16; ++i) if (p.vram[(io.obj.tiledataAddress + 0x40 * 16 + i) & 0x7FFF] != kZero[i]) return;
  // The numbers are there, so the rest of the sheet is what it always is. The ovals: two halves, bigger or smaller.
  for (int i = 0; i + 1 < 128 && shaded && !big && f.count < Falls::kMost; ++i) {
    const auto &a = p.objects[i], &b = p.objects[i + 1];
    if ((a.character != 0x71 && a.character != 0x72) || a.nameselect || a.size || a.palette != 2) continue;
    if (b.character != a.character || b.nameselect || b.size || b.palette != 2 || b.y != a.y || a.hflip == b.hflip || (((b.x - a.x) & 511) != 8 && ((a.x - b.x) & 511) != 8)) continue;
    const int left = ((b.x - a.x) & 511) == 8 ? a.x : b.x;
    f.sprite[i] = f.sprite[i + 1] = true;
    f.all[f.count++] = {(left >= 352 ? left - 512 : left) + 8.f + (i < now.overlay ? now.shift : 0), (a.y >= 249 ? a.y - 256 : (int)a.y) - 1 + 4.f, a.character == 0x72 ? 8.f : 6.f, i};
    ++i;
  }
  for (int i = 0; i < 128 && counted && h.count < Hits::kMost; ++i) {
    const auto& o = p.objects[i];
    if (o.character < 0x40 || o.character > 0x49 || o.nameselect || o.size || o.hflip || o.vflip || (o.y >= 224 && o.y < 249)) continue;
    const uint32_t v = p.lightTable[io.displayBrightness][p.cgram[128 + o.palette * 16 + 14]];
    h.sprite[i] = true;
    h.all[h.count++] = {o.character - 0x40, (o.x >= 352 ? o.x - 512 : (int)o.x) + (i < now.overlay ? now.shift : 0), (o.y >= 249 ? o.y - 256 : (int)o.y) - 1, (v & 0xff00) | (v & 0xff) << 16 | (v >> 16 & 0xff), i};
  }
}

}  // namespace

Film film;
Staff staff;

namespace {

Heading::Reads filming = nullptr;
int filmLast = 0;  // pictures since a scene was known

// The hands of the clock are made of small tiles: of each one, whose it is, how it is turned, and where the pivot is from its corner.
struct Tile { uint8_t is; int hand; float turn, x, y; };
const Tile kHandTiles[] = {
    {0x28, 2, 0, 4.5, 25.5}, {0x38, 2, 0, 4.5, 17.5}, {0x48, 2, 0, 4.5, 9.5}, {0x58, 2, 0, 4.5, 1.5}, {0x29, 2, 6, 4.5, 25.5}, {0x39, 2, 6, 4.5, 17.5},
    {0x49, 2, 6, 4.5, 9.5}, {0x59, 2, 6, 4.5, 1.5}, {0x2B, 2, 13, -4.5, 26.5}, {0x3A, 2, 13, 3.5, 18.5}, {0x4A, 2, 13, 3.5, 10.5}, {0x5A, 2, 13, 3.5, 2.5},
    {0x2C, 2, 19, -4.5, 26.5}, {0x3B, 2, 19, 3.5, 17.5}, {0x3C, 2, 19, -4.5, 18.5}, {0x4B, 2, 19, 3.5, 10.5}, {0x5B, 2, 19, 3.5, 2.5}, {0x3D, 2, 26, -4.5, 18.5},
    {0x4D, 2, 26, -4.5, 10.5}, {0x4C, 2, 26, 3.5, 10.5}, {0x5C, 2, 26, 3.5, 2.5}, {0x2F, 2, 32, -5, 19.5}, {0x3F, 2, 32, -5, 11.5}, {0x2E, 2, 32, 3, 11.5},
    {0x3E, 2, 32, 3, 3.5}, {0x4F, 2, 39, -5, 19.5}, {0x5F, 2, 39, -5, 11.5}, {0x4E, 2, 39, 3, 11.5}, {0x5E, 2, 39, 3, 3.5}, {0x5D, 2, 45, -12.5, 19.5},
    {0x69, 2, 45, -4.5, 19.5}, {0x79, 2, 45, -4.5, 11.5}, {0x68, 2, 45, 3.5, 11.5}, {0x78, 2, 45, 3.5, 3.5}, {0x6B, 2, 50, -12.5, 20}, {0x7B, 2, 50, -12.5, 12},
    {0x6A, 2, 50, -4.5, 12}, {0x7A, 2, 50, 3.5, 4}, {0x6D, 2, 55, -12.5, 12}, {0x6C, 2, 55, -4.5, 12}, {0x7D, 2, 55, -4.5, 4}, {0x7C, 2, 55, 3.5, 4},
    {0x6F, 2, 62, -12.5, 12.5}, {0x6E, 2, 62, -4.5, 12.5}, {0x7F, 2, 62, -4.5, 4.5}, {0x7E, 2, 62, 3.5, 4.5}, {0x89, 2, 67, -12.5, 12.5}, {0x88, 2, 67, -4.5, 12.5},
    {0x99, 2, 67, -4.5, 4.5}, {0x98, 2, 67, 3.5, 4.5}, {0x8B, 2, 75, -12.5, 12.5}, {0x8A, 2, 75, -12.5, 4.5}, {0x9B, 2, 75, -4.5, 4.5}, {0x9A, 2, 75, 3.5, 4.5},
    {0x8E, 2, 80, -12.5, 4.5}, {0x8D, 2, 80, -4.5, 4.5}, {0x8C, 2, 80, 3.5, 4.5}, {0x9E, 2, 85, -12.5, 4.5}, {0x9D, 2, 85, -4.5, 4.5}, {0x9C, 2, 85, 3.5, 4.5},
    {0x9F, 2, 90, -12.5, 4.5}, {0x8F, 2, 90, 3.5, 4.5}, {0xA0, 1, -4.4, 4.5, 26.5}, {0xB0, 1, -4.4, 4.5, 18.5}, {0xC0, 1, -4.4, 4.5, 10.5}, {0xD0, 1, -4.4, 4.5, 2.5},
    {0xA1, 1, 0, 4.5, 26.5}, {0xB1, 1, 0, 4.5, 18.5}, {0xC1, 1, 0, 4.5, 10.5}, {0xD1, 1, 0, 4.5, 2.5}, {0xA2, 1, 6.5, 4.5, 26.5}, {0xB2, 1, 6.5, 4.5, 18.5},
    {0xC2, 1, 6.5, 4.5, 10.5}, {0xD2, 1, 6.5, 4.5, 2.5}, {0xA4, 1, 17, -3.5, 26.5}, {0xB4, 1, 17, -3.5, 18.5}, {0xB3, 1, 17, 4.5, 18.5}, {0xC4, 1, 17, -3.5, 10.5},
    {0xC3, 1, 17, 4.5, 10.5}, {0xD3, 1, 17, 4.5, 2.5}, {0xB6, 1, 31, -3.5, 18.5}, {0xC6, 1, 31, -3.5, 10.5}, {0xC5, 1, 31, 4.5, 10.5}, {0xD5, 1, 31, 4.5, 2.5},
    {0xE3, 1, 43, -11.5, 18.5}, {0xE2, 1, 43, -3.5, 18.5}, {0xE1, 1, 43, -3.5, 10.5}, {0xF1, 1, 43, -3.5, 2.5}, {0xE0, 1, 43, 4.5, 10.5}, {0xF0, 1, 43, 4.5, 2.5},
    {0xE6, 1, 57, -12.5, 19.5}, {0xF6, 1, 57, -12.5, 11.5}, {0xE5, 1, 57, -4.5, 11.5}, {0xF5, 1, 57, -3.5, 3.5}, {0xE4, 1, 57, 3.5, 11.5}, {0xF4, 1, 57, 4.5, 3.5},
    {0xE7, 1, 66, -11.5, 11.5}, {0xE8, 1, 66, -3.5, 11.5}, {0xF8, 1, 66, -3.5, 3.5}, {0xF7, 1, 66, 4.5, 3.5}, {0xAB, 1, 90, -18.5, 3.5}, {0xAA, 1, 90, -10.5, 3.5},
    {0xA9, 1, 90, -2.5, 3.5}, {0xA8, 1, 90, 5.5, 3.5}, {0xB8, 0, 0, 4.5, 18.5}, {0xC8, 0, 0, 4.5, 10.5}, {0xD8, 0, 0, 4.5, 2.5}, {0xB9, 0, 6, 4.5, 18.5},
    {0xC9, 0, 6, 4.5, 10.5}, {0xD9, 0, 6, 4.5, 2.5}, {0xBB, 0, 17, -3.5, 18.5}, {0xBA, 0, 17, 4.5, 18.5}, {0xCB, 0, 17, -3.5, 10.5}, {0xCA, 0, 17, 4.5, 10.5},
    {0xDA, 0, 17, 4.5, 2.5}, {0xBD, 0, 30, -3.5, 18.5}, {0xCD, 0, 30, -3.5, 10.5}, {0xCC, 0, 30, 4.5, 10.5}, {0xDC, 0, 30, 4.5, 2.5}, {0xCF, 0, 43.5, -3.5, 10.5},
    {0xDF, 0, 43.5, -3.5, 2.5}, {0xCE, 0, 43.5, 4.5, 10.5}, {0xDE, 0, 43.5, 4.5, 2.5}, {0xEB, 0, 55, -3.5, 11.5}, {0xEA, 0, 55, 4.5, 11.5}, {0xFB, 0, 55, -3.5, 3.5},
    {0xFA, 0, 55, 4.5, 3.5}, {0xED, 0, 66.5, -10.5, 11.5}, {0xEC, 0, 66.5, -2.5, 11.5}, {0xFD, 0, 66.5, -2.5, 3.5}, {0xFC, 0, 66.5, 5.5, 3.5}, {0xEE, 0, 81, -10.5, 3.5},
    {0xFF, 0, 81, -2.5, 3.5}, {0xFE, 0, 81, 5.5, 3.5}};

// What is written below the title, that is in small sprites. All of it, or nothing.
void below(Film& f) {
  static const struct { uint8_t tile; char is; } kAre[] = {{0xC8, 'A'}, {0xC9, 'B'}, {0xCA, 'C'}, {0xCC, 'E'}, {0xCD, 'F'}, {0xCE, 'G'}, {0xCF, 'H'}, {0xD8, 'I'}, {0xD9, 'J'}, {0xDA, 'K'},
      {0xDB, 'L'}, {0xDC, 'M'}, {0xDD, 'N'}, {0xDE, 'O'}, {0xDF, 'P'}, {0xE8, 'Q'}, {0xE9, 'R'}, {0xEA, 'S'}, {0xEB, 'T'}, {0xEC, 'U'}, {0xEE, 'W'}, {0xEF, 'X'}, {0xF8, 'Y'},
      {0xFA, '/'}, {0xFB, 0}, {0xBC, '1'}, {0xBD, '9'}, {0xBE, '9'}, {0xBF, '6'}};
  const auto& p = SuperFamicom::ppufast;
  struct One { int x, y, sprite; char is; } all[64];
  int many = 0;
  for (int i = 0; i < 128; ++i) {
    const auto& o = p.objects[i];
    if (o.size || o.palette != 7 || o.nameselect || o.y < 150 || o.y >= 224 || o.x >= 256) continue;
    if (o.hflip || o.vflip || many == 64) return;
    const auto* is = std::find_if(std::begin(kAre), std::end(kAre), [&](const auto& k) { return k.tile == o.character; });
    if (is == std::end(kAre)) return;
    all[many++] = {(int)o.x, (int)o.y - 1, i, is->is};
  }
  if (!many) return;
  std::sort(all, all + many, [](const One& a, const One& b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
  Film::Line* l = nullptr;
  int n = 0, lines = 0;
  for (int i = 0; i < many; ++i) {
    const bool first = !i || all[i].y != all[i - 1].y;
    if (first) {
      if (lines == 4) return;
      l = &f.line[lines++];
      memset(l->is, 0, sizeof l->is);
      n = 0, l->y = all[i].y;
      int last = i;
      while (last + 1 < many && all[last + 1].y == all[i].y) ++last;
      l->x = (all[i].x + all[last].x + 8) / 2.f;
    }
    if (n > 36) return;
    if (!first && all[i].x - all[i - 1].x > 12) l->is[n++] = ' ';
    if (all[i].is == '/' && n && l->is[n - 1] != ' ') l->is[n++] = ' ';
    if (all[i].is) l->is[n++] = all[i].is;
    else l->is[n++] = ' ';  // the second half of the bar
  }
  int best = -1;
  for (int c = 1; c < 16; ++c) {
    const uint32_t v = p.lightTable[p.io.displayBrightness][p.cgram[128 + 7 * 16 + c]];
    const int much = (int)((v & 255) + (v >> 8 & 255) + (v >> 16 & 255));
    if (much > best) best = much, f.color = (v & 0xff00) | (v & 0xff) << 16 | (v >> 16 & 0xff);
  }
  f.lines = lines;
  for (int i = 0; i < many; ++i) f.sprite[all[i].sprite] = f.any = true;
}

void reel() {
  Film& f = film;
  if (f.any) memset(f.sprite, 0, sizeof f.sprite);
  f.any = f.clock = f.logo = f.thirteen = false;
  f.count = f.lines = 0;
  for (auto& h : f.hands) h.there = false;
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io;
  const int was = f.scene;
  f.scene = Film::kNone;
  if (!filming || (io.bgMode != 3 && io.bgMode != 7)) return;
  uint64_t is = 0xCBF29CE484222325u;  // the first tiles say which scene it is
  for (int i = 0; i < 0x1000; i += 4) {
    const uint64_t w = p.vram[i] | (uint64_t)p.vram[i + 1] << 16 | (uint64_t)p.vram[i + 2] << 32 | (uint64_t)p.vram[i + 3] << 48;
    is = (is ^ w) * 0x100000001B3u;
    is ^= is >> 29;
  }
  static const struct { uint64_t is; int scene; } kScenes[] = {
      {0xe2da1e6f4e47c2a1u, Film::kPlanet}, {0x674d14b7aa6f15a8u, Film::kLand}, {0xf72d7dfca42fbe1au, Film::kCave}, {0x17c9a72591d2fb20u, Film::kShip},
      {0x7c2ae4782723a2b6u, Film::kPlane}, {0xe3588d5a4c271bf1u, Film::kFire}, {0xdf83c9b266843bb5u, Film::kEarth}, {0x07ce7aaafd07c966u, Film::kCover}};
  for (const auto& s : kScenes) if (s.is == is) f.scene = s.scene;
  if (f.scene == Film::kNone) {  // while the next one comes, the clock is still there
    if (++filmLast > 100) return;
    if (was == Film::kFire) f.scene = was;
  } else {
    filmLast = 0;
  }
  const auto& g = p.cgram;
  const auto sum = [&](int from, int to, int* out) {
    out[0] = out[1] = out[2] = 0;
    for (int i = from; i < to; ++i) out[0] += g[i] & 31, out[1] += g[i] >> 5 & 31, out[2] += g[i] >> 10 & 31;
  };
  sum(0, 224, f.under);
  sum(240, 256, f.over);
  const auto across = [](const auto& o) { return o.x >= 352 ? o.x - 512 : (int)o.x; };
  const auto down = [](const auto& o) { return (o.y >= 232 ? o.y - 256 : (int)o.y) - 1; };
  const auto out = [](const auto& o) { return (o.y >= 224 && o.y < 232) || o.x == 256; };
  if (f.scene == Film::kCover) {
    below(f);
    for (int i = 0; i < 128; ++i) {
      const auto& o = p.objects[i];
      if (!o.size || o.palette != 7 || out(o)) continue;
      if (o.character == 0x80 && !o.nameselect) f.logo = true, f.logoX = across(o), f.logoY = down(o);
      f.sprite[i] = f.any = true;
    }
    return;
  }
  const uint32_t v = p.lightTable[io.displayBrightness][g[128 + 6 * 16 + 1]];
  f.color = (v & 0xff00) | (v & 0xff) << 16 | (v >> 16 & 0xff);
  for (int i = 0; i < 128; ++i) {
    const auto& o = p.objects[i];
    if (out(o)) continue;
    if (!o.nameselect && o.size && o.palette == 6 && o.priority == 3 && !o.hflip && !o.vflip && f.count < Film::kMost) {
      auto& l = f.letters[f.count];
      for (int y = 0; y < 16; ++y) {
        l.is[y] = 0;
        for (int x = 0; x < 16; ++x) l.is[y] |= (uint16_t)((pixel(o, x, y) == 1) << x);
      }
      if (!filming(&l.is, 1)) continue;
      l.x = across(o), l.y = down(o);
      f.sprite[i] = f.any = true;
      ++f.count;
    } else if (o.nameselect && (o.palette == 7 || o.character == 0x1D)) {
      f.sprite[i] = f.any = true;
      if (o.character == 0x1D) f.thirteen = true;
      if (o.size) {
        // Any of its pieces says where it is: it comes in and goes out through the sides one after another.
        static const struct { uint8_t is; int8_t x, y; } kPieces[] = {{0x02, 0, 0}, {0x03, 8, 0}, {0x11, -8, 8}, {0x13, 8, 8}, {0x15, 24, 8}, {0x30, -16, 24}, {0x32, 0, 24}, {0x34, 16, 24}, {0x36, 32, 24},
            {0x50, -16, 40}, {0x52, 0, 40}, {0x54, 16, 40}, {0x56, 32, 40}, {0x70, -16, 56}, {0x72, 0, 56}, {0x74, 16, 56}, {0x76, 32, 56}};
        for (const auto& k : kPieces) if (k.is == o.character) f.clock = true, f.clockX = across(o) - k.x, f.clockY = down(o) - k.y;
        continue;
      }
      for (const Tile& t : kHandTiles) {
        if (t.is != o.character) continue;
        auto& h = f.hands[t.hand];
        if (h.there) break;
        h.there = true;
        h.x = across(o) + (o.hflip ? 8 - t.x : t.x);
        h.y = down(o) + (o.vflip ? 8 - t.y : t.y);
        h.turn = o.vflip ? 180 - t.turn : t.turn;
        if (o.hflip) h.turn = -h.turn;
        break;
      }
    }
  }
}

// The names go up, or come in through the sides, over the ground that turns.
void names() {
  Staff& s = staff;
  s.count = 0;
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io;
  if (!counted || io.bgMode != 7 || io.displayDisable || io.obj.baseSize || word16(0x47E) != 0x26) return;
  const auto color = [&](int c) {
    const uint32_t v = p.lightTable[io.displayBrightness][p.cgram[c]];
    return (v & 0xff00) | (v & 0xff) << 16 | (v >> 16 & 0xff);
  };
  for (int palette = 4; palette < 7; ++palette) {  // those of one colour together
    for (int i = 0; i < 128; ++i) {
      const auto& o = p.objects[i];
      if (o.size || o.nameselect || o.palette != palette || o.character > 42 || o.hflip || o.vflip || (o.y >= 224 && o.y < 240) || o.x == 256) continue;
      const int c = o.character;
      if (c == 11 || c == 13 || c == 15 || c == 16) continue;
      film.sprite[i] = film.any = true;
      s.all[s.count++] = {c < 10 ? (char)('0' + c) : c == 10 ? '/' : c == 12 ? '(' : c == 14 ? ')' : (char)('A' + c - 17), o.x >= 352 ? o.x - 512 : (int)o.x,
                          (o.y >= 224 ? o.y - 256 : (int)o.y) - 1, {color(128 + palette * 16 + 1), color(128 + palette * 16 + 2)}};
    }
  }
}

}  // namespace

void films(Heading::Reads r) { filming = r; }

void filmed() {
  Film& f = film;
  if (f.scene == Film::kNone && !f.clock) return;
  const auto& lines = SuperFamicom::ppufast.lines;
  const auto& io = lines[112].io;
  f.bright = io.displayDisable ? 0 : io.displayBrightness / 15.f;
  const bool takes = io.col.enable[0] && io.col.mathMode && !io.col.blendMode;
  for (int k = 0; k < 3; ++k) f.less[k] = takes ? (io.col.fixedColor >> 5 * k & 31) / 31.f : 0;
  const auto far = [](unsigned v) { return (int)(int16_t)(v << 6) >> 6; };
  f.pan = far(io.bg1.hoffset);
  f.size = (int16_t)io.mode7.a;
  for (int y = 0; y < 224; ++y) f.wave[y] = f.scene == Film::kFire ? (int8_t)std::clamp(far(lines[y + 1].io.bg1.hoffset), -8, 8) : 0;
}

void counts(bool apart) { counted = apart; }
void hands(bool apart) { handed = apart; }
void shades(bool apart) { shaded = quills = apart; }
void veils(bool apart) { veiled = apart; }
void headings(Heading::Reads r) { reads = r; }

bool letter(unsigned tile) {
  tile &= 0x3FF;
  return (tile >= 0x60 && tile <= 0x1C7) || tile == 0x2B || tile == 0x2C || tile == 0x3B || tile == 0x3C;
}

Veil veil;
int over = -1;

Hero heroes[kHeroes];
Hero& hero = heroes[0];
int crowd = 1;
bool played = false;
uint8_t owner[128] = {};

namespace {

Hero::Find finds = nullptr;
Others findsOthers = nullptr;

void rub(Hero& h) {
  if (h.on) for (int y = h.top; y < h.bottom; ++y) for (int x = h.left; x < h.right; ++x) h.seen[y][x] = h.was[y][x] = h.how[y][x] = 0;
  h.on = h.less = h.known = h.moves = false;
}

/// The points round him, in the picture.
void round(Hero& h) {
  const int first = now.margin ? now.margin - now.crop : 0, wide = now.margin ? kView : 256;
  const auto down = [](int v) { return v >= 0 ? v / 4 : -((3 - v) / 4); };
  h.left = std::max(0, down(h.found.x) + first - 2);
  h.top = std::max(0, down(h.found.y) - 2);
  h.right = std::min(wide, down(h.found.x + h.found.w) + first + 3);
  h.bottom = std::min(224, down(h.found.y + h.found.h) + 3);
  h.on = h.left < h.right && h.top < h.bottom;
}

void look(bool big) {
  Hero& h = hero;
  for (int i = 0; i < crowd; ++i) rub(heroes[i]);
  crowd = 1;
  played = false;
  std::fill(owner, owner + 128, 0);
  const auto& p = SuperFamicom::ppufast;
  if (!finds || p.io.bgMode == 7 || big) return;
  Sprite all[128];
  for (int i = 0; i < 128; ++i) {
    const auto& o = p.objects[i];
    all[i] = {(uint16_t)o.x, (uint16_t)o.y, (uint16_t)(o.character | o.nameselect << 8), (uint8_t)o.size, (uint8_t)o.hflip, (uint8_t)o.vflip, (uint8_t)o.palette, (uint8_t)o.priority};
  }
  const auto& io = p.io.obj;
  if (io.first || io.baseSize) return;  // the sizes of the game: 8 and 16
  const unsigned base = io.tiledataAddress, base2 = base + ((1 + io.nameselect) << 12);
  h.known = finds(all, p.vram, base, base2, h.found) && h.found.from >= now.overlay;
  if (h.known && !h.found.stays) round(h);
  if (findsOthers) {
    Found who[kHeroes - 1];
    const int many = findsOthers(all, p.vram, p.cgram, base, base2, now.overlay, h.known ? h.found.from : 128, h.known ? h.found.to : 128, now.margin ? kView : 256, who, kHeroes - 1);
    for (int i = 0; i < many; ++i) {
      Hero& o = heroes[crowd];
      o.found = who[i];
      round(o);
      if (o.on) o.known = true, ++crowd;
    }
  }
  for (int i = 0; i < crowd; ++i) {
    if (!heroes[i].on) continue;
    played = true;
    for (int n = heroes[i].found.from; n < heroes[i].found.to; ++n) owner[n] = i + 1;
  }
}

}  // namespace

void draws(Hero::Find find) { finds = find; }
void drawsOthers(Others find) { findsOthers = find; }

bool boxed = false;

void begin(bool big) {
  if (!SuperFamicom::ppufast.lightTable[15]) return;  // not a line drawn yet: it makes its colours then
  now = next;
  {
    const auto& io = SuperFamicom::ppufast.io;
    // The chains, the steps and the doors have that bit too, but neither the menu is open then nor is its place there.
    boxed = io.bgMode == 1 && io.bg1.screenAddress == 0x3800 && io.bg2.screenAddress == 0x3C00 && word16(0x97C) & 0x8000 &&
            (word16(0x49A) || word16(0x832) == 0xD000);
  }
  std::copy(seatsNext, seatsNext + kActors, seats);
  window();
  hold();
  mark();
  hit(big);
  name();
  reel();
  names();
  stray();
  shine();
  carry();
  sell();
  shelves();
  alone();
  look(big);
  over = veiled && apartFor && !big && SuperFamicom::ppufast.io.bgMode == 1 ? !(SuperFamicom::cpu.wram[0x86A] >> 7) : -1;
}

Motion motion;
namespace {

struct Piece {
  int x, y, w, h, look, colour, group, number;
};
Piece pieces[128], before[128];
int count = 0, countBefore = 0;
int scrolled[2][2], hdBefore = -1, placeBefore = -1;

int turn = 0;  // pictures followed
struct Went { int turn = -9, x = 0, y = 0; } wentHe, went[kActors];  // how far Ark and each actor went, and in which

bool stood = false;  // Ark was known in the picture before, and where
int stoodX = 0, stoodY = 0;

constexpr int kFar = 20;  // more than this in a picture is not walking

/// The shadow of who is in the air is one of three, bigger or smaller: the same thing all along.
int thing(int look) { return (look & 0x1FF) >= 0x70 && (look & 0x1FF) <= 0x72 ? look & ~3 : look; }

/// What points of a sprite are not empty.
bool solid(const Piece& q, int x, int y) {
  const auto& p = SuperFamicom::ppufast;
  const auto& io = p.io.obj;
  if (q.look >> 9 & 1) x = q.w - 1 - x;
  if (q.look >> 10 & 1) y = q.h - 1 - y;
  const int tile = ((q.look + (y >> 3) * 16) & 0xF0) | ((q.look + (x >> 3)) & 15);
  const unsigned at = io.tiledataAddress + (q.look >> 8 & 1 ? (1 + io.nameselect) << 12 : 0) + tile * 16 + (y & 7);
  const int all = p.vram[at & 0x7FFF] | p.vram[(at + 8) & 0x7FFF];
  return (all >> (7 - (x & 7)) | all >> (15 - (x & 7))) & 1;
}

int clear(int v) { return v < 0 ? -v : v; }

/// How far the veil has gone over the ground. The bubbles go one point every three pictures: they are seen to glide, always
/// near where they are. What goes faster, or is still on the screen while the ground goes, is where it is.
void drift(const Motion& m) {
  static float speed[2];
  static int fast = 0;
  Veil& v = veil;
  v.on = false;
  if (!m.known) {
    apartFor = fast = 0;
    for (int c = 0; c < 2; ++c) speed[c] = v.off[c] = v.v[c] = v.w[c] = 0;
    return;
  }
  const int gone[2] = {m.ground[!m.floor][0] - m.ground[m.floor][0], m.ground[!m.floor][1] - m.ground[m.floor][1]};
  if (gone[0] || gone[1]) apartFor = 250;
  else if (apartFor) --apartFor;
  if (clear(gone[0]) > 1 || clear(gone[1]) > 1) fast = 50;
  else if (fast) --fast;
  for (int c = 0; c < 2; ++c) {
    const float was = v.off[c];
    v.off[c] -= gone[c];
    speed[c] += (gone[c] - speed[c]) * .08f;
    v.off[c] = fast ? v.off[c] * .8f : v.off[c] + speed[c] - (v.off[c] + speed[c]) * .06f;
    if (clear((int)v.off[c]) > 4) v.off[c] = 0;
    if (std::abs(v.off[c]) < .001f) v.off[c] = 0;
    v.w[c] = v.v[c];
    v.v[c] = v.off[c] - was + gone[c];
  }
  if (over < 0) return;
  v.less = SuperFamicom::ppufast.lines[112].io.col.mathMode;
  for (int y = 0; y < 224 && !v.on; ++y) {
    if (!v.row[y]) continue;
    for (int x = 0; x < kView; ++x) if (v.bare[y][x] >> 24) { v.on = true; break; }
  }
}

}  // namespace

void follow() {
  auto& p = SuperFamicom::ppufast;
  const auto& io = p.lines[112].io;
  std::copy(pieces, pieces + count, before);
  countBefore = count;
  count = 0;
  const int place = word16(0x47E);
  const int wide = now.margin;
  Motion& m = motion;
  m.width = now.margin ? kView : 256;
  const bool flat = io.bgMode != 7 && !io.displayDisable;
  // Where the wide picture begins, from the 256 columns: it stops at the edge of the place before the game does, and from
  // there on it is this that moves. All is followed as it is seen.
  const int pan = now.crop - now.margin;
  int next[2][2] = {{(int)io.bg1.hoffset, (int)io.bg1.voffset}, {(int)io.bg2.hoffset, (int)io.bg2.voffset}};
  next[0][0] += pan, next[1][0] += pan;
  m.floor = SuperFamicom::cpu.wram[0x86A] >> 7;
  ++turn;
  const bool knew = m.known;
  m.known = flat && place == placeBefore && wide == hdBefore;
  for (int b = 0; b < 2; ++b) {
    for (int c = 0; c < 2; ++c) {
      m.groundWas[b][c] = knew ? m.ground[b][c] : 0;
      m.ground[b][c] = near10(next[b][c], scrolled[b][c]);
      scrolled[b][c] = next[b][c];
      if (clear(m.ground[b][c]) > 24) b != m.floor ? m.ground[b][c] = 0 : m.known = false;
    }
  }
  drift(m);
  const int *floor = m.ground[m.floor], *floorWas = m.groundWas[m.floor];
  placeBefore = flat ? place : -1;
  hdBefore = wide;
  static const uint8_t kW[2][8] = {{8, 8, 8, 16, 16, 32, 16, 16}, {16, 32, 64, 32, 64, 64, 32, 32}};
  static const uint8_t kH[2][8] = {{8, 8, 8, 16, 16, 32, 32, 32}, {16, 32, 64, 32, 64, 64, 64, 32}};
  int group = -1, his = -1;  // the group that is Ark
  Hero& h = hero;
  const int gonX = h.found.standsX - pan - stoodX, gonY = h.found.standsY - stoodY;
  const bool sure = h.known && stood && clear(gonX) <= kFar && clear(gonY) <= kFar;
  h.moves = sure && m.known;
  h.vx = gonX, h.vy = gonY;
  // What the picture before is not known of goes over the ground as now.
  const int turnX = floor[0] - floorWas[0], turnY = floor[1] - floorWas[1];
  const auto was = [&](const Went* w, int vx, int vy) {
    Went out{turn, vx + turnX, vy + turnY};
    if (!knew) out.x = out.y = 0;
    else if (w && w->turn == turn - 1 && clear(w->x - out.x) <= 4 && clear(w->y - out.y) <= 4) out.x = w->x, out.y = w->y;
    return out;
  };
  const Went his0 = was(&wentHe, gonX, gonY);
  h.wx = his0.x, h.wy = his0.y;
  if (h.moves) wentHe = {turn, gonX, gonY};
  stood = h.known;
  stoodX = h.found.standsX - pan, stoodY = h.found.standsY;
  for (int n = now.overlay; n < 128; ++n) {
    const auto& o = p.objects[n];
    Piece q;
    q.x = (o.x >= 352 ? (int)o.x - 512 : (int)o.x) - pan;
    q.y = (o.y > 224 ? (int)o.y - 256 : (int)o.y) - 1;  // the first line of the picture is the 1
    q.w = kW[o.size][io.obj.baseSize];
    q.h = kH[o.size][io.obj.baseSize];
    if (q.y + q.h <= 0) continue;
    q.look = o.character | o.nameselect << 8 | o.hflip << 9 | o.vflip << 10 | o.size << 11;
    q.colour = o.palette;
    // The game writes the pieces of each actor one after the other.
    const Piece* l = count ? &pieces[count - 1] : nullptr;
    const bool ark = h.known && n >= h.found.from && n < h.found.to;
    const int one = ark ? 1 : owner[n], last = l ? (his >= 0 && his == group ? 1 : owner[l->number]) : 0;  // of whom it is, and the one before
    if (one != last || (!one && (!l || l->colour != q.colour || q.x > l->x + l->w + 8 || l->x > q.x + q.w + 8 || q.y > l->y + l->h + 8 || l->y > q.y + q.h + 8))) ++group;
    q.group = group;
    q.number = n;
    if (ark) his = group;
    pieces[count++] = q;
  }
  memset(m.actors, 0, sizeof m.actors);
  Seat gone[kActors];
  for (int i = 0; i < kActors; ++i) {
    gone[i] = {(int16_t)(seats[i].x - seatsBefore[i].x) - floor[0], (int16_t)(seats[i].y - seatsBefore[i].y) - floor[1]};
    seatsBefore[i] = seats[i];
  }
  if (!m.known) return;
  // Each group goes where most of its pieces say, if they are drawn as they were. When the actor has changed its posture they
  // say nothing, and it goes as the game says that it has walked. What belongs to nobody, like a spear, goes with who has it
  // beside; and what is new, with the ground.
  const int scrollX = signed16(0x81E) + pan, scrollY = signed16(0x822);
  struct Group {
    int from, to, left, top, right, bottom, vx, vy;
    bool sure;
    int who;
  };
  Group groups[128];
  int many = 0;
  for (int a = 0; a < count;) {
    Group g{a, a, 9999, 9999, -9999, -9999, 0, 0, false, -1};
    int votes[2 * kFar + 1][2 * kFar + 1] = {}, best = 0;
    for (; g.to < count && pieces[g.to].group == pieces[a].group; ++g.to) {
      const Piece& q = pieces[g.to];
      g.left = std::min(g.left, q.x), g.right = std::max(g.right, q.x + q.w);
      g.top = std::min(g.top, q.y), g.bottom = std::max(g.bottom, q.y + q.h);
      int cost = 2 * kFar + 1, dx = 0, dy = 0;
      for (int j = 0; j < countBefore; ++j) {
        const Piece& o = before[j];
        const int x = q.x - o.x, y = q.y - o.y, c = clear(x) + clear(y);
        if (o.colour == q.colour && thing(o.look) == thing(q.look) && clear(x) <= kFar && clear(y) <= kFar && c < cost) cost = c, dx = x, dy = y;
      }
      if (cost > 2 * kFar) continue;
      const int v = ++votes[dy + kFar][dx + kFar];
      if (v > best) best = v, g.vx = dx, g.vy = dy;
    }
    int who = -1, near = 25;
    for (int i = 0; i < kActors; ++i) {
      if (!seats[i].x && !seats[i].y) continue;
      const int x = (int16_t)(seats[i].x - scrollX) - (g.left + g.right) / 2, y = (int16_t)(seats[i].y - scrollY) - g.bottom;
      if (clear(x) > (g.right - g.left) / 2 + 4 || y < g.top - g.bottom || y > 40 || clear(gone[i].x) > kFar || clear(gone[i].y) > kFar) continue;
      if (clear(x) + clear(y) < near) near = clear(x) + clear(y), who = i;
    }
    g.sure = best * 5 >= (g.to - a) * 3;
    if (sure && pieces[a].group == his) g.vx = gonX, g.vy = gonY, g.sure = true;  // whatever his posture
    if (who >= 0) {
      if (g.sure) {
        leap[who] = clear(g.vy - gone[who].y) < 12 ? g.vy - gone[who].y : 0;
      } else {
        g.vx = gone[who].x, g.vy = gone[who].y + leap[who];
        g.sure = true;
      }
    }
    g.who = who;
    groups[many++] = g;
    a = g.to;
  }
  int8_t moved[128][4];
  Went gonNow[kActors];
  for (int n = 0; n < many; ++n) {
    Group& g = groups[n];
    int vx = g.vx, vy = g.vy;
    if (!g.sure) {
      vx = -floor[0], vy = -floor[1];
      int best = 0;
      for (int o = 0; o < many; ++o) {
        const Group& h = groups[o];
        const int over = (std::min(g.right, h.right) - std::max(g.left, h.left) + 4) * (std::min(g.bottom, h.bottom) - std::max(g.top, h.top) + 4);
        if (!h.sure || g.right + 4 <= h.left || h.right + 4 <= g.left || g.bottom + 4 <= h.top || h.bottom + 4 <= g.top || over <= best) continue;
        best = over, vx = h.vx, vy = h.vy;
      }
    }
    const bool he = sure && pieces[g.from].group == his;
    const Went w = he ? his0 : was(g.who >= 0 ? &went[g.who] : nullptr, vx, vy);
    if (g.who >= 0) gonNow[g.who] = {turn, vx, vy};
    for (int i = g.from; i < g.to; ++i) moved[i][0] = vx, moved[i][1] = vy, moved[i][2] = w.x, moved[i][3] = w.y;
  }
  std::copy(gonNow, gonNow + kActors, went);
  for (int i = 0; i < count; ++i) {
    if (const int one = owner[pieces[i].number]; one > 1) heroes[one - 1].moves = true, heroes[one - 1].vx = moved[i][0], heroes[one - 1].vy = moved[i][1], heroes[one - 1].wx = moved[i][2], heroes[one - 1].wy = moved[i][3];
  }
  for (int i = 0; i < count && falls.count; ++i) for (int k = 0; k < falls.count; ++k) if (falls.all[k].sprite == pieces[i].number) falls.all[k].vx = moved[i][0], falls.all[k].vy = moved[i][1], falls.all[k].wx = moved[i][2], falls.all[k].wy = moved[i][3];
  for (int i = 0; i < count && hits.count; ++i) for (int k = 0; k < hits.count; ++k) if (hits.all[k].sprite == pieces[i].number) hits.all[k].vx = moved[i][0], hits.all[k].vy = moved[i][1], hits.all[k].wx = moved[i][2], hits.all[k].wy = moved[i][3];
  for (int i = count - 1; i >= 0; --i) {
    const Piece& q = pieces[i];
    if (owner[q.number]) continue;  // who draws him says where
    for (int y = std::max(q.y, 0); y < std::min(q.y + q.h, 224); ++y) {
      for (int x = std::max(q.x, 0); x < std::min(q.x + q.w, m.width); ++x) {
        if (!solid(q, x - q.x, y - q.y)) continue;
        memcpy(m.actors[y * m.width + x], moved[i], 4);
      }
    }
  }
}

void again() {
  const auto& io = SuperFamicom::ppufast.io;
  hurry = 3;
  prepare(false, io.bgMode);
  begin(false);
}

}  // namespace ark_wide

extern "C" void ark_wide_allow(bool on) { ark_wide::allowed = on; }
extern "C" void ark_wide_letters(bool on) { ark_wide::apart = on; }
extern "C" void ark_wide_again() { ark_wide::again(); }
extern "C" bool ark_wide_on() { return ark_wide::now.margin > 0; }
