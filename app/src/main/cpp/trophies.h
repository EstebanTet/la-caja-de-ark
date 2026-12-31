// The achievements of RetroAchievements, over their library: it looks at the memory of the game after each frame and says
// what it wants to ask their server and what has been won. The requests go out from Trophies.kt. Always in the casual
// mode: there are states, rewinding and tricks here. No Android nor JNI.
#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <string>

#include "rc_client.h"

namespace trophies {

class Trophies {
 public:
  Trophies() {
    client_ = rc_client_create(read, call);
    rc_client_set_userdata(client_, this);
    rc_client_set_hardcore_enabled(client_, 0);
    rc_client_set_event_handler(client_, event);
  }
  ~Trophies() { rc_client_destroy(client_); }
  Trophies(const Trophies&) = delete;

  /// [secret]: the password, or what the server gave for it another time.
  void enter(const std::string& user, const std::string& secret, bool token) {
    Lock lock(all_);
    if (token) rc_client_begin_login_with_token(client_, user.c_str(), secret.c_str(), entered, this);
    else rc_client_begin_login_with_password(client_, user.c_str(), secret.c_str(), entered, this);
  }

  void leave() {
    Lock lock(all_);
    rc_client_logout(client_);
  }

  /// [sum]: the MD5 of the game. It waits for who is entering.
  void open(const std::string& sum) {
    Lock lock(all_);
    rc_client_begin_load_game(client_, sum.c_str(), opened, this);
  }

  void close() {
    Lock lock(all_);
    rc_client_unload_game(client_);
    ram_ = nullptr;
  }

  /// After each frame that is played.
  void frame(const uint8_t* ram, size_t size) {
    Lock lock(all_);
    ram_ = ram;
    size_ = size;
    rc_client_do_frame(client_);
    ram_ = nullptr;
  }

  /// While the game waits.
  void idle() {
    Lock lock(all_);
    rc_client_idle(client_);
  }

  /// Another moment of the game has come: what was half done, was not.
  void jump() {
    Lock lock(all_);
    rc_client_reset(client_);
  }

  /// The next thing that there is to do outside, for [ms] at most; empty if there is none. Its first line is a number:
  /// that of a request, with its address, its type and its body in the other three, or 0 and a piece of news.
  std::string next(int ms) {
    std::unique_lock<std::mutex> lock(out_);
    some_.wait_for(lock, std::chrono::milliseconds(ms), [&] { return !queue_.empty(); });
    if (queue_.empty()) return {};
    std::string first = std::move(queue_.front());
    queue_.pop_front();
    return first;
  }

  /// What the server answered to the request [id]; [status] 0 without a network.
  void answer(int id, int status, const std::string& body) {
    Waiting w;
    {
      std::lock_guard<std::mutex> lock(out_);
      const auto it = waiting_.find(id);
      if (it == waiting_.end()) return;
      w = it->second;
      waiting_.erase(it);
    }
    rc_api_server_response_t r{};
    r.body = body.data();
    r.body_length = body.size();
    r.http_status_code = status ? status : RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
    Lock lock(all_);
    w.done(&r, w.data);
  }

  /// A line for each one: 1 if it is won, its points, title and what has to be done, split by tabs. Those won, last.
  std::string list() {
    Lock lock(all_);
    std::string won, left;
    rc_client_achievement_list_t* l = rc_client_create_achievement_list(client_, RC_CLIENT_ACHIEVEMENT_CATEGORY_CORE, RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_LOCK_STATE);
    if (!l) return {};
    for (uint32_t b = 0; b < l->num_buckets; ++b) {
      for (uint32_t i = 0; i < l->buckets[b].num_achievements; ++i) {
        const rc_client_achievement_t* a = l->buckets[b].achievements[i];
        const bool has = a->unlocked != RC_CLIENT_ACHIEVEMENT_UNLOCKED_NONE;
        (has ? won : left) += std::string(has ? "1\t" : "0\t") + std::to_string(a->points) + '\t' + line(a->title) + '\t' + line(a->description) + '\n';
      }
    }
    rc_client_destroy_achievement_list(l);
    return left + won;
  }

 private:
  using Lock = std::lock_guard<std::recursive_mutex>;
  struct Waiting {
    rc_client_server_callback_t done;
    void* data;
  };

  static std::string line(const char* text) {
    std::string out = text ? text : "";
    for (char& c : out) {
      if ((unsigned char)c < 32) c = ' ';
    }
    return out;
  }

  static Trophies& of(const rc_client_t* c) { return *static_cast<Trophies*>(rc_client_get_userdata(c)); }

  void push(std::string what) {
    std::lock_guard<std::mutex> lock(out_);
    queue_.push_back(std::move(what));
    some_.notify_all();
  }
  void tell(const std::string& what) { push("0\n" + what); }

  /// For them the memory of the console is at 0; that of the cartridge, after it, is not looked at here.
  static uint32_t read(uint32_t address, uint8_t* to, uint32_t n, rc_client_t* c) {
    const Trophies& t = of(c);
    if (!t.ram_) return address < 0xA0000 ? zeros(to, n) : 0;
    if (address >= 0x20000) return address < 0xA0000 ? zeros(to, n) : 0;
    uint32_t i = 0;
    for (; i < n && address + i < t.size_; ++i) to[i] = t.ram_[address + i];
    return i;
  }
  static uint32_t zeros(uint8_t* to, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i) to[i] = 0;
    return n;
  }

  static void call(const rc_api_request_t* r, rc_client_server_callback_t done, void* data, rc_client_t* c) {
    Trophies& t = of(c);
    std::string what;
    {
      std::lock_guard<std::mutex> lock(t.out_);
      what = std::to_string(++t.last_);
      t.waiting_[t.last_] = {done, data};
    }
    t.push(what + '\n' + r->url + '\n' + (r->content_type ? r->content_type : "") + '\n' + (r->post_data ? r->post_data : ""));
  }

  static void entered(int result, const char* error, rc_client_t* c, void*) {
    Trophies& t = of(c);
    const rc_client_user_t* u = result == RC_OK ? rc_client_get_user_info(c) : nullptr;
    if (u) return t.tell("user\t" + line(u->display_name) + '\t' + line(u->username) + '\t' + line(u->token));
    t.tell(std::string("nouser\t") + (result == RC_INVALID_CREDENTIALS || result == RC_EXPIRED_TOKEN || result == RC_ACCESS_DENIED ? "1" : "0") + '\t' + line(error));
  }

  static void opened(int result, const char* error, rc_client_t* c, void*) {
    Trophies& t = of(c);
    if (result != RC_OK) return t.tell("nogame\t" + line(error));
    t.count("game");
  }

  void count(const char* what) {
    rc_client_user_game_summary_t s{};
    rc_client_get_user_game_summary(client_, &s);
    tell(std::string(what) + '\t' + std::to_string(s.num_unlocked_achievements) + '\t' + std::to_string(s.num_core_achievements));
  }

  static void event(const rc_client_event_t* e, rc_client_t* c) {
    Trophies& t = of(c);
    // Their warnings come as achievements of no points.
    if (e->type == RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED && e->achievement->points) {
      t.tell("won\t" + std::to_string(e->achievement->points) + '\t' + line(e->achievement->title) + '\t' + line(e->achievement->description));
      t.count("game");
    } else if (e->type == RC_CLIENT_EVENT_GAME_COMPLETED) {
      t.tell("all");
    }
  }

  rc_client_t* client_;
  std::recursive_mutex all_;  // of the library and of what it looks at
  const uint8_t* ram_ = nullptr;
  size_t size_ = 0;
  std::mutex out_;  // of the three below; nothing else is locked under it
  std::condition_variable some_;
  std::deque<std::string> queue_;
  std::map<int, Waiting> waiting_;
  int last_ = 0;
};

/// One for the app, made the first time that somebody asks for it.
Trophies& all();
/// From the game's thread: nothing until somebody has asked for them.
void frame(const uint8_t* ram, size_t size);
void jump();

}  // namespace trophies
