// What moves in a place without anybody walking: a weathercock, a mill, a river. The console does it in two ways: it
// changes the drawing of some tiles, or it makes some colours go round. And some blocks are changed for others: a chest that
// is opened, a wall that falls. Here the place as it is in the cartridge
// (redrawn.h) follows what the console has now, so that each drawing finds its own and the water runs.
#pragma once

#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <set>

#include "redrawn.h"

namespace ark_light {

class Living {
 public:
  static constexpr int kTiles = 1024;
  static constexpr int kHalfWay = 4;   // pictures
  static constexpr int kLate = 3;      // and for how many more a block that has changed may still be seen as it was
  static constexpr int kSure = 6;      // and those that a drawing has to stay to be believed again
  static constexpr float kRun = .19f;  // points of a river for each picture

  /// The place as it is at this picture. [vram]: 32 KB at least; [colors]: the first 128; [ram]: 128 KB, where the game has
  /// which block there is in each spot, or nothing.
  std::shared_ptr<const Redrawn::Place> at(const std::shared_ptr<const Redrawn::Place>& place, const uint8_t* vram, const uint16_t* colors, const uint8_t* ram = nullptr) {
    if (!place || !place->any()) return now_ = nullptr, place;
    if (place != from_ || !now_) begin(place, colors);
    turn(colors);
    if (runs_) now_->ran = std::fmod(now_->ran + kRun, 4096.f);
    std::vector<int> changed;
    for (int t = 0; t < kTiles; ++t) if (std::memcmp(vram + t * 32, &now_->from.vram[t * 32], 32)) changed.push_back(t);
    size_t much = 0;
    for (const int t : changed) much += users_[0][t].size();
    if (much * 2 > now_->looks[0].cells.size()) return now_;  // it is of another place still
    std::vector<int> blocks[2];
    for (const int t : changed) {
      std::memcpy(&now_->from.vram[t * 32], vram + t * 32, 32);
      for (int both = 0; both < 2; ++both) blocks[both].insert(blocks[both].end(), users_[both][t].begin(), users_[both][t].end());
    }
    const size_t before[2] = {blocks[0].size(), blocks[1].size()};
    if (ram) for (int l = 0; l < 2; ++l) others(l, ram + kWords[l], blocks);
    auto& old = now_->before;
    for (auto& b : old) --b.left;
    old.erase(std::remove_if(old.begin(), old.end(), [](const auto& b) { return b.left < 1; }), old.end());
    std::set<int> swapped[2];  // these start again, whatever they were
    if (ram) for (int both = 0; both < 2; ++both) swapped[both].insert(blocks[both].begin() + before[both], blocks[both].end());
    for (int both = 0; both < 2; ++both) {
      auto& b = blocks[both];
      std::sort(b.begin(), b.end());
      b.erase(std::unique(b.begin(), b.end()), b.end());
      auto& look = now_->looks[both];
      const auto m = Redrawn::layers(now_->from, both, now_->from.colors.data());
      for (const int i : b) {
        const auto p = ark::drawLayers(m, i % m.w, i / m.w, 1, 1).rgba;
        uint32_t* to = &look.was[((size_t)(i / m.w) * 16 * m.w + i % m.w) * 16];
        if (look.cells[i] != Redrawn::kNowhere) {
          Redrawn::Before b;
          b.look = both, b.block = i, b.left = kLate, b.cell = look.cells[i];
          for (int y = 0; y < 16; ++y) std::copy(to + (size_t)y * m.w * 16, to + (size_t)y * m.w * 16 + 16, &b.was[y * 16]);
          old.push_back(b);
        }
        for (int y = 0; y < 16; ++y) std::copy(&p[y * 16], &p[y * 16] + 16, to + (size_t)y * m.w * 16);
        if (!look.colors.empty()) number(both, i);
        const auto gone = lost_[both].find(i);
        if (look.cells[i] == Redrawn::kNowhere && gone == lost_[both].end() && !swapped[both].count(i)) continue;
        // The console may be half way from one drawing to the next: meanwhile, the one before. If it stays with one that
        // nobody has painted, it is the console's; and when one that is known comes back it has to stay for a while, twice
        // as long each time, so as not to be now one way and now the other. A place is half loaded when it begins.
        const uint16_t cell = now_->cell(Redrawn::keys(p, 1, 1)[0]);
        if (gone != lost_[both].end() && !swapped[both].count(i)) {
          gone->second.cell = cell, gone->second.left = gone->second.wait;
          continue;
        }
        if (cell != Redrawn::kNowhere) look.cells[i] = cell, unknown_[both].erase(i), lost_[both].erase(i);
        else if (look.cells[i] != Redrawn::kNowhere) unknown_[both].emplace(i, kHalfWay);
      }
      for (auto u = unknown_[both].begin(); u != unknown_[both].end();) {
        if (--u->second > 0) { ++u; continue; }
        now_->looks[both].cells[u->first] = Redrawn::kNowhere;
        int& wait = waits_[both][u->first];
        wait = std::min(wait ? wait * 2 : kSure, 4096);
        lost_[both][u->first] = {Redrawn::kNowhere, wait, wait};
        u = unknown_[both].erase(u);
      }
      for (auto l = lost_[both].begin(); l != lost_[both].end();) {
        if (l->second.cell == Redrawn::kNowhere || --l->second.left > 0) { ++l; continue; }
        now_->looks[both].cells[l->first] = l->second.cell;
        l = lost_[both].erase(l);
      }
    }
    return now_;
  }

 private:
  static constexpr int kWords[2] = {0xA000, 0xE000};

  // The spots of a layer that have another block now: nine bits of each word, the others are the game's for who walks there. If they are many it is not this place.
  void others(int layer, const uint8_t* words, std::vector<int> (&blocks)[2]) {
    auto& mine = now_->from.words[layer];
    const int w = now_->from.w[layer], h = now_->from.h[layer];
    const size_t n = (size_t)w * h * 2;
    if (!n || n > (layer ? 0x2000u : 0x4000u) || mine.size() < n) return;
    std::vector<int> spots;
    for (size_t i = 0; i < n; i += 2) if (mine[i] != words[i] || (mine[i + 1] ^ words[i + 1]) & 1) spots.push_back((int)(i / 2));
    if (spots.size() * 16 > n) return;
    for (const int i : spots) {
      mine[i * 2] = words[i * 2], mine[i * 2 + 1] = words[i * 2 + 1];
      const int x = i % w, y = i / w;
      for (int both = layer; both < 2; ++both) {
        if (x >= now_->w || y >= now_->h || now_->looks[both].cells.empty()) continue;
        blocks[both].push_back(y * now_->w + x);
        uses(both, y * now_->w + x);
      }
    }
  }

  // Which tiles a block has.
  void uses(int both, int i) {
    const auto m = Redrawn::layers(now_->from, both, now_->from.colors.data());
    for (int l = 0; l <= both; ++l) {
      const int w = l ? m.w2 : m.w, h = l ? m.h2 : m.h, x = i % m.w, y = i / m.w;
      if (x >= w || y >= h || !m.words[l]) continue;
      const uint8_t* at = m.words[l] + 2 * (y * w + x);
      const uint8_t* four = m.blocks[l] + 8 * ((at[0] | at[1] << 8) & 0x1FF);
      for (int q = 0; q < 4; ++q) {
        auto& u = users_[both][(four[2 * q] | four[2 * q + 1] << 8) & 0x3FF];
        if (u.empty() || u.back() != i) u.push_back(i);
      }
    }
  }

  void begin(const std::shared_ptr<const Redrawn::Place>& place, const uint16_t* colors) {
    from_ = place;
    now_ = std::make_shared<Redrawn::Place>(*place);
    now_->from.vram.resize(0x10000);
    std::copy(colors, colors + 128, before_);
    if (const auto k = known_.find(place->map); k != known_.end()) std::copy(k->second.begin(), k->second.end(), now_->turns);
    runs_ = std::count(now_->turns, now_->turns + 128, Redrawn::kRuns);
    if (std::any_of(now_->turns, now_->turns + 128, [](auto t) { return t != Redrawn::kStill; })) number();
    for (int both = 0; both < 2; ++both) {
      for (auto& u : users_[both]) u.clear();
      unknown_[both].clear(), lost_[both].clear(), waits_[both].clear();
      for (int i = 0; i < now_->w * now_->h; ++i) uses(both, i);
    }
  }

  // The colours that go round: each takes that of the one beside it. When all of them change it is the light.
  void turn(const uint16_t* colors) {
    int many = 0;
    for (int i = 0; i < 128; ++i) many += colors[i] != before_[i];
    bool more = false;
    if (many && many <= 32) {
      const auto went = [&](int i) { return colors[i] != before_[i]; };
      for (int i = 0; i < 128; ++i) {
        if (!went(i)) continue;
        int first = i, last = i;
        while (first & 15 && went(first - 1)) --first;
        while ((last & 15) < 15 && went(last + 1)) ++last;
        int round = 0;
        for (int k = first + 1; k <= last; ++k) round += colors[k] == before_[k - 1];
        const auto is = last - first >= 5 && round >= last - first ? Redrawn::kRuns : Redrawn::kTurns;
        if (now_->turns[i] < is) now_->turns[i] = is, more = true;
        if (is == Redrawn::kRuns) runs_ = true;
      }
    }
    std::copy(colors, colors + 128, before_);
    if (!more) return;
    std::copy(now_->turns, now_->turns + 128, known_[now_->map].begin());
    if (now_->looks[0].colors.empty()) number();
  }

  void number() {
    for (int both = 0; both < 2; ++both) {
      now_->looks[both].colors.resize(now_->looks[both].was.size());
      number(both, -1);
    }
  }

  // The numbers of the colours of a block, or of all.
  void number(int both, int block) {
    static const auto kNumbers = [] {
      std::array<uint32_t, 256> n;
      for (int i = 0; i < 256; ++i) n[i] = i;
      return n;
    }();
    const auto m = Redrawn::layers(now_->from, both, kNumbers.data());
    auto& to = now_->looks[both].colors;
    if (block < 0) {
      const auto p = ark::drawLayers(m, 0, 0, m.w, m.h).rgba;
      for (size_t i = 0; i < to.size(); ++i) to[i] = (uint8_t)p[i];
      return;
    }
    const auto p = ark::drawLayers(m, block % m.w, block / m.w, 1, 1).rgba;
    for (int i = 0; i < 256; ++i) to[((size_t)(block / m.w) * 16 + (i >> 4)) * m.w * 16 + block % m.w * 16 + (i & 15)] = (uint8_t)p[i];
  }

  std::shared_ptr<const Redrawn::Place> from_;
  std::shared_ptr<Redrawn::Place> now_;
  std::vector<int> users_[2][kTiles];
  std::map<int, int> unknown_[2];  // blocks with a drawing that is not known, and for how long they wait
  struct Lost { uint16_t cell; int wait, left; };
  std::map<int, Lost> lost_[2];    // those that are the console's, what they show now, and how long it has to last
  std::map<int, int> waits_[2];
  uint16_t before_[128] = {};
  std::map<int, std::array<Redrawn::Turns, 128>> known_;  // what turns in each place, from one visit to the next
  bool runs_ = false;
};

}  // namespace ark_light
