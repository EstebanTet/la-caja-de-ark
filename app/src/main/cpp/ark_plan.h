// The plan of a place: its rooms put together by the doors that join them, as on a map drawn by hand.
// Everything comes from the ROM: the ground, the doors, the chests and the names. No Android here.
#pragma once

#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <set>

#include "ark_game.h"

namespace ark {

/// What a block is on the plan.
enum Ground : uint8_t { kNone, kFloor, kHigh, kWater, kLedge, kClimb, kHole, kRock, kRising, kFalling };

/// A piece of ground that can be walked without going through a door. Some maps have several.
struct Room {
  int map = 0, piece = 0;
  int x = 0, y = 0, w = 0, h = 0;  // in its map
  int px = 0, py = 0;              // on the plan
  std::vector<uint8_t> cells;      // Ground, w x h
  bool has(int cx, int cy) const { return cx >= x && cy >= y && cx < x + w && cy < y + h && cells[(cy - y) * w + cx - x]; }
};

struct Link {
  int from, to;               // rooms
  float x, y, x2, y2;         // on the plan, in blocks
};

/// A door that leads out of the plan, or into a house of the town.
struct Door {
  int room;
  float x, y;  // on the plan
  int map;
  std::string name;
};

struct Plan {
  bool town = false;
  std::string name;
  std::vector<Room> rooms;
  std::vector<Link> links;
  std::vector<Door> doors;
};

class Planner {
 public:
  using Flag = std::function<bool(int)>;

  explicit Planner(const Rom& rom) : rom_(rom) {
    if (!rom.ok()) return;
    exits_.resize(Rom::kMaps);
    fights_.resize(Rom::kMaps);
    for (int m = 0; m < Rom::kMaps; ++m) {
      exits_[m] = rom.exits(m);
      fights_[m] = rom.fights(m);
    }
  }

  /// The world and the pages of the game's own menu: they are nowhere.
  static bool globe(int map) { return map <= 7 || map == 0x22 || map == 0x23; }

  /// The name of a place, or the nearest one from it that does not go through [but].
  std::string nameOf(int map, int but, const Flag& flag) const {
    std::vector<int> line{map};
    std::set<int> seen{map, but};
    for (size_t i = 0; i < line.size() && i < 12; ++i) {
      const std::string name = rom_.mapName(line[i]);
      if (!name.empty()) return name;
      for (const int next : neighbours(line[i], flag)) if (fights_[next] == fights_[map] && seen.insert(next).second) line.push_back(next);
    }
    return {};
  }

  /// The town around [map], or -1: the nearest place without fights that goes to the world and has houses.
  /// [door]: the way in its streets that leads here.
  int town(int map, const Flag& flag, int* door = nullptr) const {
    if (door) *door = -1;
    if (map < 0 || map >= (int)fights_.size() || fights_[map]) return -1;
    std::vector<std::pair<int, int>> line{{map, -1}};
    std::set<int> seen{map};
    for (size_t i = 0; i < line.size() && line.size() < 200; ++i) {
      const auto [m, from] = line[i];
      if (streets(m, flag)) {
        if (door) *door = from;
        return m;
      }
      for (const int next : neighbours(m, flag)) if (!fights_[next] && seen.insert(next).second) line.push_back({next, m});
    }
    return -1;
  }

  Plan plan(int map, const Flag& flag) const {
    Plan p;
    if (map < 0 || map >= (int)exits_.size() || globe(map)) return p;
    const int streets = town(map, flag);
    p.town = streets >= 0;
    if (p.town) {
      p.name = rom_.mapName(streets);
      p.rooms = roomsOf(streets, {}, flag);
      // One sheet, wherever its pieces are.
      for (Room& r : p.rooms) r.px = r.x, r.py = r.y;
      doorsOf(p, {streets}, flag);
      return p;
    }
    const std::vector<int> maps = around(map, flag);
    std::map<int, std::vector<std::pair<int, int>>> arrivals;
    for (int m : maps) for (const auto& e : exits_[m]) if (const Rom::Goal* g = goal(e, flag)) arrivals[g->map].push_back({g->x / 16, (g->y - 1) / 16});
    for (int m : maps) for (Room& r : roomsOf(m, arrivals[m], flag)) p.rooms.push_back(std::move(r));
    lay(p, flag);
    doorsOf(p, {maps.begin(), maps.end()}, flag);
    for (int m : maps) if (p.name.empty()) p.name = rom_.mapName(m);
    return p;
  }

  const Rom::Goal* goal(const Rom::Exit& e, const Flag& flag) const {
    for (const auto& g : e.goals) if (!g.flag || flag(g.flag) != e.clear) return g.map < Rom::kMaps ? &g : nullptr;
    return nullptr;
  }

  const std::vector<Rom::Exit>& exits(int map) const {
    static const std::vector<Rom::Exit> none;
    return map >= 0 && map < (int)exits_.size() ? exits_[map] : none;
  }

 private:
  std::set<int> neighbours(int map, const Flag& flag) const {
    std::set<int> out;
    for (const auto& e : exits_[map]) if (const Rom::Goal* g = goal(e, flag)) if (!globe(g->map) && g->map != map) out.insert(g->map);
    return out;
  }

  bool streets(int map, const Flag& flag) const {
    if (fights_[map]) return false;
    bool world = false;
    int houses = 0;
    for (const auto& e : exits_[map]) {
      const Rom::Goal* g = goal(e, flag);
      if (!g) continue;
      world |= globe(g->map);
      houses += !globe(g->map) && !fights_[g->map] && g->map != map;
    }
    return world && houses;
  }

  /// All that is joined to [map] without going through the world or a town.
  std::vector<int> around(int map, const Flag& flag) const {
    std::map<int, std::set<int>> back;
    for (int m = 0; m < (int)exits_.size(); ++m) if (!globe(m)) for (int n : neighbours(m, flag)) back[n].insert(m);
    std::vector<int> line{map};
    std::set<int> seen{map};
    for (size_t i = 0; i < line.size() && line.size() < 80; ++i) {
      std::set<int> next = neighbours(line[i], flag);
      next.insert(back[line[i]].begin(), back[line[i]].end());
      for (int n : next) if (!streets(n, flag) && seen.insert(n).second) line.push_back(n);
    }
    std::sort(line.begin(), line.end());
    return line;
  }

  static Ground ground(int kind) {
    switch (kind & 0x1F) {
      case 0x00: case 0x02: case 0x16: return kFloor;
      case 0x01: case 0x11: return kHigh;
      case 0x06: return kRising;
      case 0x07: return kFalling;
      case 0x08: case 0x09: case 0x0A: case 0x0B: return kLedge;
      case 0x0D: return kRock;
      case 0x12: case 0x14: return kHole;
      case 0x13: return kWater;
      case 0x1A: case 0x1B: case 0x1D: case 0x1F: return kClimb;
      default: return kNone;
    }
  }

  std::vector<Room> roomsOf(int map, const std::vector<std::pair<int, int>>& arrivals, const Flag& flag) const {
    std::vector<Room> out;
    Rom::Loaded m = rom_.load(map, flag);
    const int w = m.w[0], h = m.h[0];
    if (w < 1 || h < 1 || w > 256 || h > 256) return out;
    m.words[0].resize((size_t)w * h * 2);
    std::vector<uint8_t> all((size_t)w * h);
    for (int i = 0; i < w * h; ++i) all[i] = ground(m.kinds[(m.words[0][2 * i] | m.words[0][2 * i + 1] << 8) & 0x1FF]);
    // Who steps on the way to the world is gone: what is behind belongs to nothing.
    std::vector<bool> last((size_t)w * h);
    for (const auto& e : exits_[map]) {
      const Rom::Goal* g = goal(e, flag);
      if (!g || !globe(g->map)) continue;
      for (int y = e.y; y < std::min(h, e.y + e.h); ++y) for (int x = e.x; x < std::min(w, e.x + e.w); ++x) last[y * w + x] = true;
    }
    std::vector<int> mark((size_t)w * h);
    std::vector<std::pair<int, int>> seeds = arrivals;
    for (const auto& e : exits_[map]) for (int y = e.y; y < e.y + e.h; ++y) for (int x = e.x; x < e.x + e.w; ++x) seeds.push_back({x, y});
    for (const auto& c : rom_.chests(map)) seeds.push_back({c.x, c.y + 1});
    int pieces = 0;
    for (const auto& [sx, sy] : seeds) {
      if (sx < 0 || sy < 0 || sx >= w || sy >= h || mark[sy * w + sx] || !all[sy * w + sx]) continue;
      ++pieces;
      std::vector<int> line{sy * w + sx};
      mark[line[0]] = pieces;
      int x0 = sx, x1 = sx, y0 = sy, y1 = sy;
      for (size_t i = 0; i < line.size(); ++i) {
        const int x = line[i] % w, y = line[i] / w;
        x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
        if (last[line[i]] && i) continue;
        const int next[4][2] = {{x - 1, y}, {x + 1, y}, {x, y - 1}, {x, y + 1}};
        for (const auto& n : next) {
          const int at = n[1] * w + n[0];
          if (n[0] < 0 || n[1] < 0 || n[0] >= w || n[1] >= h || mark[at] || !all[at]) continue;
          mark[at] = pieces;
          line.push_back(at);
        }
      }
      if (line.size() < 4) continue;
      Room r;
      r.map = map, r.piece = pieces, r.x = x0, r.y = y0, r.w = x1 - x0 + 1, r.h = y1 - y0 + 1;
      r.cells.resize((size_t)r.w * r.h);
      for (int at : line) r.cells[(at / w - y0) * r.w + at % w - x0] = all[at];
      out.push_back(std::move(r));
    }
    return out;
  }

  /// The room of [map] at a block, or the nearest one within three of it.
  static int roomAt(const Plan& p, int map, int x, int y) {
    int best = -1, least = 5;
    for (int i = 0; i < (int)p.rooms.size(); ++i) {
      const Room& r = p.rooms[i];
      if (r.map != map) continue;
      if (r.has(x, y)) return i;
      for (int dy = -3; dy <= 3; ++dy) for (int dx = -3; dx <= 3; ++dx) {
        const int far = std::abs(dx) + std::abs(dy);
        if (far < least && r.has(x + dx, y + dy)) least = far, best = i;
      }
    }
    return best;
  }

  /// Puts every room where its doors say, or as near as there is place.
  void lay(Plan& p, const Flag& flag) const {
    struct Way { int from, to; float x, y; int ax, ay, dx, dy; };
    std::vector<Way> ways;
    for (int i = 0; i < (int)p.rooms.size(); ++i) {
      const int map = p.rooms[i].map;
      if (i && p.rooms[i - 1].map == map) continue;
      for (const auto& e : exits_[map]) {
        const Rom::Goal* g = goal(e, flag);
        if (!g || globe(g->map)) continue;
        const int from = roomAt(p, map, e.x + e.w / 2, e.y + e.h / 2), to = roomAt(p, g->map, g->x / 16, (g->y - 1) / 16);
        if (from < 0 || to < 0 || from == to) continue;
        Way w{from, to, e.x + e.w / 2.f, e.y + e.h / 2.f, g->x / 16, (g->y - 1) / 16, 0, 0};
        const Room& r = p.rooms[from];
        switch (e.way) {
          case 1: case 5: case 11: w.dy = 1; break;
          case 2: case 6: case 9: w.dy = -1; break;
          case 3: case 7: w.dx = -1; break;
          case 4: case 8: w.dx = 1; break;
          default: {  // stairs: to the side of the room where they are
            const float l = w.x - r.x, t = w.y - r.y, rr = r.x + r.w - w.x, b = r.y + r.h - w.y, m = std::min({l, t, rr, b});
            if (m == t) w.dy = -1;
            else if (m == b) w.dy = 1;
            else if (m == l) w.dx = -1;
            else w.dx = 1;
          }
        }
        ways.push_back(w);
      }
    }
    std::vector<bool> placed(p.rooms.size());
    const auto free = [&](int i, int x, int y) {
      const Room& r = p.rooms[i];
      for (size_t k = 0; k < p.rooms.size(); ++k) {
        const Room& o = p.rooms[k];
        if (placed[k] && x < o.px + o.w + 2 && o.px < x + r.w + 2 && y < o.py + o.h + 2 && o.py < y + r.h + 2) return false;
      }
      return true;
    };
    int right = 0;
    for (size_t root = 0; root < p.rooms.size(); ++root) {
      if (placed[root]) continue;
      p.rooms[root].px = right, p.rooms[root].py = 0;  // not joined to the others: beside them
      placed[root] = true;
      std::vector<int> line{(int)root};
      for (size_t i = 0; i < line.size(); ++i) {
        for (const Way& way : ways) {
          const bool out = way.from == line[i];
          const int other = out ? way.to : way.from;
          if ((!out && way.to != line[i]) || placed[other]) continue;
          const Room& a = p.rooms[line[i]];
          Room& b = p.rooms[other];
          // The door of one in front of the door of the other.
          const float hereX = out ? way.x : way.ax + .5f, hereY = out ? way.y : way.ay + .5f;
          const float thereX = out ? way.ax + .5f : way.x, thereY = out ? way.ay + .5f : way.y;
          const int dx = out ? way.dx : -way.dx, dy = out ? way.dy : -way.dy;
          const int wantX = (int)std::lround(dx > 0 ? a.px + a.w + 3 : dx < 0 ? a.px - b.w - 3 : a.px + hereX - a.x - (thereX - b.x));
          const int wantY = (int)std::lround(dy > 0 ? a.py + a.h + 3 : dy < 0 ? a.py - b.h - 3 : a.py + hereY - a.y - (thereY - b.y));
          int bestX = wantX, bestY = wantY;
          float least = 1e9f;
          for (int far = 0; far < 200 && far * .8f < least; ++far) {
            for (int k = -far; k <= far; ++k) {
              const int around[4][2] = {{k, -far}, {k, far}, {-far, k}, {far, k}};
              for (const auto& s : around) {
                float cost = std::hypot((float)s[0], (float)s[1]);
                if (s[0] * dx + s[1] * dy < 0) cost *= 1.6f;  // rather farther that way than back
                if (cost < least && free(other, wantX + s[0], wantY + s[1])) least = cost, bestX = wantX + s[0], bestY = wantY + s[1];
              }
            }
          }
          b.px = bestX, b.py = bestY;
          placed[other] = true;
          line.push_back(other);
        }
      }
      for (size_t k = 0; k < p.rooms.size(); ++k) if (placed[k]) right = std::max(right, p.rooms[k].px + p.rooms[k].w + 6);
    }
    int left = 1 << 20, top = 1 << 20;
    for (const Room& r : p.rooms) left = std::min(left, r.px), top = std::min(top, r.py);
    for (Room& r : p.rooms) r.px -= left, r.py -= top;
    for (const Way& w : ways) {
      const Room &a = p.rooms[w.from], &b = p.rooms[w.to];
      const Link k{w.from, w.to, a.px + w.x - a.x, a.py + w.y - a.y, b.px + w.ax + .5f - b.x, b.py + w.ay + .5f - b.y};
      bool known = false;  // the way back is the same one
      for (const Link& o : p.links) {
        known |= o.from == k.to && o.to == k.from && std::hypot(o.x - k.x2, o.y - k.y2) < 6 && std::hypot(o.x2 - k.x, o.y2 - k.y) < 6;
        known |= o.from == k.from && o.to == k.to && std::hypot(o.x - k.x, o.y - k.y) < 3;
      }
      if (!known) p.links.push_back(k);
    }
  }

  void doorsOf(Plan& p, const std::set<int>& inside, const Flag& flag) const {
    for (int map : inside) {
      for (const auto& e : exits_[map]) {
        const Rom::Goal* g = goal(e, flag);
        if (!g || inside.count(g->map)) continue;
        const float x = e.x + e.w / 2.f, y = e.y + e.h / 2.f;
        const int i = roomAt(p, map, (int)x, (int)y);
        if (i < 0) continue;
        const Room& r = p.rooms[i];
        Door d{i, r.px + x - r.x, r.py + y - r.y, g->map, globe(g->map) ? std::string() : nameOf(g->map, map, flag)};
        bool again = false;
        for (const Door& o : p.doors) again |= o.map == d.map && std::hypot(o.x - d.x, o.y - d.y) < 4;
        if (!again) p.doors.push_back(std::move(d));
      }
    }
  }

  const Rom& rom_;
  std::vector<std::vector<Rom::Exit>> exits_;
  std::vector<bool> fights_;
};

/// The plan of where the game is, in lines of fields split by tabs. Places in blocks of 16 pixels:
///   "p", 1 a town, 1 a world, name
///   "r", map, column and row in it, width, height, column and row on the plan, 1 it is there, its blocks (Ground, a digit each)
///   "k", from and to (x, y, x, y), 1 the other end is still unknown
///   "d", x, y, name: a way out; without a name, to the world
///   "c", x, y, 1 open: a chest
///   "u", x, y: the door of the house where one is
/// Of the places with fights only what has been seen.
inline std::string planText(const Rom& rom, const Planner& planner, const uint8_t* ram) {
  const Game g(rom, ram);
  if (!rom.ok() || !g.playing()) return {};
  const Planner::Flag flag = [&](int n) { return n >= 0 && n < 0x800 && g.flag(n); };
  std::string out;
  char line[160];
  const auto put = [&](const char* format, auto... values) {
    std::snprintf(line, sizeof line, format, values...);
    out += line;
  };
  if (g.world()) {
    out = "p\t0\t1\t\n";
    const Bytes cells = g.worldCells();
    const int w = g.width();
    for (const auto& e : planner.exits(g.map())) {
      const Rom::Goal* to = planner.goal(e, flag);
      if (!to || Planner::globe(to->map)) continue;
      const size_t at = (size_t)e.y * w + e.x;
      if (at >= cells.size() || (cells[at] >= 0xA0 && cells[at] <= 0xBF)) continue;  // still under the sea
      const std::string name = planner.nameOf(to->map, g.map(), flag);
      if (name.size() > 1) put("d\t%.1f\t%.1f\t%s\n", e.x + e.w / 2.f, e.y + e.h / 2.f, name.c_str());
    }
    return out;
  }
  const Plan p = planner.plan(g.map(), flag);
  put("p\t%d\t0\t%s\n", p.town, p.name.c_str());
  const int column = g.word(g.player()) / 16, row = (g.word(g.player() + 2) - 1) / 16;
  std::vector<bool> seen(p.rooms.size()), joined(p.rooms.size());
  for (const Link& k : p.links) joined[k.from] = joined[k.to] = true;
  int here = -1, least = 6;
  for (int i = 0; i < (int)p.rooms.size(); ++i) {
    const Room& r = p.rooms[i];
    if (r.map != g.map()) continue;
    for (int d = 0; d < least; ++d) {
      if (!r.has(column, row + d) && !r.has(column, row - d) && !r.has(column + d, row) && !r.has(column - d, row)) continue;
      here = i, least = d;
    }
  }
  for (int i = 0; i < (int)p.rooms.size(); ++i) {
    const Room& r = p.rooms[i];
    bool holds = i == here || joined[i];
    if (p.town) {  // the pieces that are in sight from the streets, not the gates and corners used in scenes
      size_t most = 0;
      for (const Room& o : p.rooms) most = std::max(most, o.cells.size());
      holds |= r.cells.size() * 2 >= most;
    }
    for (const auto& c : rom.chests(r.map)) holds |= r.has(c.x, c.y) || r.has(c.x, c.y + 1);
    seen[i] = holds && (p.town || g.visited(r.map));
    if (!seen[i]) continue;
    put("r\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t", r.map, r.x, r.y, r.w, r.h, r.px, r.py, i == here);
    for (uint8_t c : r.cells) out += (char)('0' + c);
    out += '\n';
    for (const auto& c : rom.chests(r.map)) {
      if (r.has(c.x, c.y) || r.has(c.x, c.y + 1)) put("c\t%d\t%d\t%d\n", r.px + c.x - r.x, r.py + c.y - r.y, flag(c.flag));
    }
  }
  for (const Link& k : p.links) {
    if (seen[k.from] && seen[k.to]) put("k\t%.1f\t%.1f\t%.1f\t%.1f\t0\n", k.x, k.y, k.x2, k.y2);
    else if (seen[k.from]) put("k\t%.1f\t%.1f\t%.1f\t%.1f\t1\n", k.x, k.y, k.x2, k.y2);
    else if (seen[k.to]) put("k\t%.1f\t%.1f\t%.1f\t%.1f\t1\n", k.x2, k.y2, k.x, k.y);
  }
  for (const Door& d : p.doors) if (seen[d.room]) put("d\t%.1f\t%.1f\t%s\n", d.x, d.y, d.name.size() > 1 ? d.name.c_str() : "");
  int by = -1;
  if (p.town && planner.town(g.map(), flag, &by) != g.map()) {
    for (const Door& d : p.doors) if (d.map == by) put("u\t%.1f\t%.1f\n", d.x, d.y);
  }
  return out;
}

}  // namespace ark
