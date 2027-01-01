// Keeps the files with the blocks of redrawn.h and has those of each place ready, on a thread of its own: neither the game nor the
// screen waits for it. Until they are, the place is seen as the console draws it.
#pragma once

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "living.h"

namespace ark_light {

class Painter {
 public:
  /// Each block has four points more on each side, so that those beside it do not colour it when they are kept together.
  static constexpr size_t kBlock = 64, kPitch = kBlock + 8, kFrom = Redrawn::kFile * kPitch;
  using Points = std::shared_ptr<const std::vector<uint32_t>>;
  /// From a file with a picture to its points, kFrom x kFrom, or nothing.
  using Open = std::vector<uint32_t> (*)(const std::vector<uint8_t>&);

  explicit Painter(Open open) : open_(open) {}
  ~Painter() { close(); }

  /// [index]: see Redrawn::read. Each file has 16 x 16 blocks; the one after the last of them, if there is, the rooms of the box.
  void sheets(const std::vector<uint32_t>& index, std::vector<std::vector<uint8_t>> files) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!all_.empty()) return;  // they are always the same
    files_ = std::move(files);
    const size_t many = index.empty() ? 0 : (index[0] + kEach - 1) / kEach;
    if (files_.size() > many) box_ = files_.back(), files_.resize(many);
    all_.read(index);
  }

  /// Another cartridge: it keeps its own copy.
  void cartridge(const uint8_t* data, size_t n) {
    close();
    rom_.assign(data, data + n);
  }

  /// Emulation thread. The place that is seen (or Redrawn::kBox), once it is ready; [ram]: for what has happened in the story.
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
  std::shared_ptr<const Redrawn::Place> living(const std::shared_ptr<const Redrawn::Place>& place, const uint8_t* vram, const uint16_t* colors, const uint8_t* ram = nullptr) {
    return living_.at(place, vram, colors, ram);
  }

  /// Any thread. The blocks of a place (Redrawn::Place::sheet), 2048 x 2048.
  Points sheet(int n) {
    std::lock_guard<std::mutex> lock(mutex_);
    return n && n == sheet_ ? points_ : nullptr;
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
  static constexpr size_t kWide = Redrawn::kSide * kBlock, kEach = Redrawn::kFile * Redrawn::kFile;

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
      std::shared_ptr<Redrawn::Place> place;
      Points points;
      if (map == Redrawn::kBox) {
        auto all = box_.empty() ? std::vector<uint32_t>() : open_(box_);
        place = all.size() == kWide * kWide ? Redrawn::box(rom) : std::make_shared<Redrawn::Place>();
        if (place->any()) points = std::make_shared<const std::vector<uint32_t>>(std::move(all));
      } else {
        place = std::make_shared<Redrawn::Place>(*all_.place(rom, map, [&](int n) { return n / 8 < kFlags && f[n / 8] >> (n & 7) & 1; }));
        if (place->any()) points = gather(place->blocks);
      }
      lock.lock();
      if (waiting_ || stop_) continue;  // it is another place already
      if (points) place->sheet = ++last_, sheet_ = last_, points_ = points;
      ready_ = place;
    }
  }

  // The blocks of a place, each from its file. It is four hundredths of a second for each one, so several at a time.
  Points gather(const std::vector<uint32_t>& blocks) const {
    std::map<size_t, std::vector<size_t>> of;
    for (size_t i = 0; i < blocks.size(); ++i) if (blocks[i] / kEach < files_.size()) of[blocks[i] / kEach].push_back(i);
    const std::vector<std::pair<size_t, std::vector<size_t>>> files(of.begin(), of.end());
    auto out = std::make_shared<std::vector<uint32_t>>(kWide * kWide);
    std::atomic<size_t> next{0};
    const auto some = [&] {
      for (size_t n; (n = next++) < files.size();) {
        const auto from = open_(files_[files[n].first]);
        if (from.size() != kFrom * kFrom) continue;
        for (const size_t i : files[n].second) {
          const size_t b = blocks[i] % kEach;
          const uint32_t* p = &from[(b / Redrawn::kFile * kPitch + 4) * kFrom + b % Redrawn::kFile * kPitch + 4];
          uint32_t* to = &(*out)[i / Redrawn::kSide * kBlock * kWide + i % Redrawn::kSide * kBlock];
          for (size_t y = 0; y < kBlock; ++y) std::copy(p + y * kFrom, p + y * kFrom + kBlock, to + y * kWide);
        }
      }
    };
    std::vector<std::thread> others;
    for (size_t i = 1; i < std::min<size_t>(files.size(), 4); ++i) others.emplace_back(some);
    some();
    for (auto& t : others) t.join();
    return out;
  }

  const Open open_;
  Redrawn all_;
  Living living_;
  std::vector<std::vector<uint8_t>> files_;
  std::vector<uint8_t> box_;
  std::vector<uint8_t> rom_;
  Points points_;
  int sheet_ = 0, last_ = 0;
  std::shared_ptr<const Redrawn::Place> ready_;
  uint8_t flags_[kFlags] = {};
  int asked_ = -1;
  bool waiting_ = false, stop_ = false;
  std::mutex mutex_;
  std::condition_variable wake_;
  std::thread thread_;
};

}  // namespace ark_light
