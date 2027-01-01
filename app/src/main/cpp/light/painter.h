// Keeps the sheets of redrawn.h and has those of each place ready, on a thread of its own: neither the game nor the
// screen waits for it. Until they are, the place is seen as the console draws it.
#pragma once

#include <condition_variable>
#include <mutex>
#include <thread>

#include "living.h"

namespace ark_light {

class Painter {
 public:
  using Points = std::shared_ptr<const std::vector<uint32_t>>;
  /// From a file with a picture to its points, 2048 x 2048, or nothing.
  using Open = std::vector<uint32_t> (*)(const std::vector<uint8_t>&);

  explicit Painter(Open open) : open_(open) {}
  ~Painter() { close(); }

  /// [keys]: the numbers of the blocks of all, one after another.
  void sheets(const std::vector<uint32_t>& keys, std::vector<std::vector<uint8_t>> files) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!all_.empty()) return;  // they are always the same
    constexpr size_t one = Redrawn::kSide * Redrawn::kSide;
    for (size_t i = 0; (i + 1) * one <= keys.size() && i < files.size(); ++i) all_.add({keys.begin() + i * one, keys.begin() + (i + 1) * one});
    files_ = std::move(files);
    points_.assign(files_.size(), nullptr);
  }

  /// Another cartridge: it keeps its own copy.
  void cartridge(const uint8_t* data, size_t n) {
    close();
    rom_.assign(data, data + n);
  }

  /// Emulation thread. The place that is seen, once it is ready; [ram]: for what has happened in the story.
  std::shared_ptr<const Redrawn::Place> at(int map, bool again, const uint8_t* ram) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (all_.empty() || rom_.empty()) return nullptr;
    if (map != asked_ || again) {
      asked_ = map;
      ready_ = nullptr;
      std::copy(ram + 0x6C0, ram + 0x6C0 + kFlags, flags_);
      if (!thread_.joinable()) stop_ = false, thread_ = std::thread([this] { work(); });
      waiting_ = true;
      wake_.notify_one();
    }
    return ready_;
  }

  /// Emulation thread, at every picture: the same place, with what moves in it as it is now.
  std::shared_ptr<const Redrawn::Place> living(const std::shared_ptr<const Redrawn::Place>& place, const uint8_t* vram, const uint16_t* colors) {
    return living_.at(place, vram, colors, all_);
  }

  /// Any thread.
  Points sheet(int n) {
    std::lock_guard<std::mutex> lock(mutex_);
    return n >= 0 && n < (int)points_.size() ? points_[n] : nullptr;
  }

  void close() {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      stop_ = true;
    }
    wake_.notify_one();
    if (thread_.joinable()) thread_.join();
    std::lock_guard<std::mutex> lock(mutex_);
    asked_ = -1;
    ready_ = nullptr;
    waiting_ = false;
  }

 private:
  static constexpr int kFlags = 0x200;

  void work() {
    const ark::Rom rom(rom_.data(), rom_.size());
    std::unique_lock<std::mutex> lock(mutex_);
    for (;;) {
      wake_.wait(lock, [this] { return stop_ || waiting_; });
      if (stop_) return;
      waiting_ = false;
      const int map = asked_;
      std::vector<uint8_t> f(flags_, flags_ + kFlags);
      lock.unlock();
      const auto place = all_.place(rom, map, [&](int n) { return n / 8 < kFlags && f[n / 8] >> (n & 7) & 1; });
      std::vector<std::pair<int, Points>> opened;
      for (const int s : place->sheets) {
        if (sheet(s)) continue;
        opened.push_back({s, std::make_shared<const std::vector<uint32_t>>(open_(files_[s]))});
      }
      lock.lock();
      for (auto& o : opened) points_[o.first] = std::move(o.second);
      if (waiting_ || stop_) continue;  // it is another place already
      // Each one is 16 MB: only those of this place, and those of the one before if this has none.
      if (place->any()) for (size_t i = 0; i < points_.size(); ++i) if (std::find(place->sheets.begin(), place->sheets.end(), (int)i) == place->sheets.end()) points_[i] = nullptr;
      ready_ = place;
    }
  }

  const Open open_;
  Redrawn all_;
  Living living_;
  std::vector<std::vector<uint8_t>> files_;
  std::vector<uint8_t> rom_;
  std::vector<Points> points_;
  std::shared_ptr<const Redrawn::Place> ready_;
  uint8_t flags_[kFlags] = {};
  int asked_ = -1;
  bool waiting_ = false, stop_ = false;
  std::mutex mutex_;
  std::condition_variable wake_;
  std::thread thread_;
};

}  // namespace ark_light
