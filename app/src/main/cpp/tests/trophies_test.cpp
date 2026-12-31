// The achievements, against a server made up here:
//   gcc -c -O1 -DRC_DISABLE_LUA -I../../../../../third_party/rcheevos/{include,src} (their files, see rcheevos.cmake)
//   g++ -std=c++17 -I.. -I<rcheevos>/include trophies_test.cpp *.o -o test && ./test
#include "../trophies.h"

#include <cassert>
#include <cstdio>
#include <vector>

using trophies::Trophies;

struct Asked {
  int id;
  std::string url, post;
};
static std::vector<std::string> g_news;

// The next request, with the news there were before it kept.
static Asked asked(Trophies& t) {
  for (;;) {
    const std::string s = t.next(0);
    if (s.empty()) return {0, "", ""};
    const size_t a = s.find('\n');
    const int id = std::stoi(s.substr(0, a));
    if (!id) {
      g_news.push_back(s.substr(a + 1));
      continue;
    }
    const size_t b = s.find('\n', a + 1), c = s.find('\n', b + 1);
    return {id, s.substr(a + 1, b - a - 1), s.substr(c + 1)};
  }
}
static bool has(const std::string& s, const char* what) { return s.find(what) != std::string::npos; }
static std::string news() {
  std::string out;
  for (const auto& n : g_news) out += n + '\n';
  g_news.clear();
  return out;
}

int main() {
  Trophies t;
  std::vector<uint8_t> ram(0x20000, 0);
  // A wrong password, no network, and then the right one.
  t.enter("somebody", "wrong", false);
  Asked q = asked(t);
  assert(q.id && has(q.url, "https://retroachievements.org/") && has(q.post, "u=somebody") && has(q.post, "p=wrong"));
  t.answer(q.id, 401, R"({"Success":false,"Code":"invalid_credentials","Error":"Invalid user/password combination. Please try again","Status":401})");
  assert(!asked(t).id && has(news(), "nouser\t1\tInvalid user"));
  t.enter("somebody", "right", false);
  q = asked(t);
  t.answer(q.id, 0, "");
  asked(t);
  assert(has(news(), "nouser\t0\t"));
  t.enter("somebody", "right", false);
  t.open("5223853d5edc9856f2bf8a9f04d01d3a");
  q = asked(t);
  t.answer(q.id, 200, R"({"Success":true,"User":"somebody","Token":"TOKEN","Score":1,"SoftcoreScore":2,"Messages":0,"Permissions":1,"AccountType":"Registered"})");
  bool won = false;
  const auto serve = [&] {
    while ((q = asked(t)).id) {
      assert(has(q.url, "https://retroachievements.org/"));
      std::string body = R"({"Success":true})";
      if (has(q.post, "r=achievementsets")) {
        assert(has(q.post, "m=5223853d5edc9856f2bf8a9f04d01d3a") && has(q.post, "t=TOKEN"));
        body = R"({"Success":true,"GameId":242,"Title":"T","ConsoleId":3,"ImageIconUrl":"http://x/1.png","RichPresenceGameId":242,"RichPresencePatch":"","Sets":[
          {"AchievementSetId":1,"GameId":242,"Title":null,"Type":"core","ImageIconUrl":"http://x/1.png","Leaderboards":[],"Achievements":[
          {"ID":5,"Title":"First\tlevel","Description":"Get there","Flags":3,"Points":10,"MemAddr":"0xH000656=2_d0xH000656=1","Author":"a","BadgeName":"1","Created":1,"Modified":1,"Type":null,"Rarity":1,"RarityHardcore":1,"BadgeURL":"","BadgeLockedURL":""},
          {"ID":6,"Title":"Never","Description":"No","Flags":3,"Points":5,"MemAddr":"0xH01ffff=9","Author":"a","BadgeName":"1","Created":1,"Modified":1,"Type":null,"Rarity":1,"RarityHardcore":1,"BadgeURL":"","BadgeLockedURL":""}]}]})";
      } else if (has(q.post, "r=startsession")) {
        body = R"({"Success":true,"Unlocks":[],"HardcoreUnlocks":[],"ServerNow":1})";
      } else if (has(q.post, "r=awardachievement")) {
        assert(has(q.post, "a=5") && has(q.post, "h=0"));  // casual
        won = true;
        body = R"({"Success":true,"Score":1,"SoftcoreScore":12,"AchievementID":5,"AchievementsRemaining":1})";
      }
      t.answer(q.id, 200, body);
    }
  };
  serve();
  std::string n = news();
  assert(has(n, "user\tsomebody\tsomebody\tTOKEN") && has(n, "game\t0\t2"));
  assert(t.list() == "0\t10\tFirst level\tGet there\n0\t5\tNever\tNo\n" || t.list() == "0\t5\tNever\tNo\n0\t10\tFirst level\tGet there\n");
  // A level more than in the frame before; a moment that comes from elsewhere wins nothing.
  ram[0x656] = 1;
  for (int i = 0; i < 5; ++i) t.frame(ram.data(), ram.size());
  serve();
  assert(!won);
  ram[0x656] = 2;
  t.frame(ram.data(), ram.size());
  serve();
  n = news();
  assert(won && has(n, "won\t10\tFirst level\tGet there") && has(n, "game\t1\t2"));
  assert(has(t.list(), "1\t10\tFirst level"));
  t.jump();
  t.idle();
  t.close();
  t.frame(ram.data(), ram.size());
  assert(t.list().empty());
  t.leave();
  t.answer(999, 200, "x");
  std::puts("ok");
}
