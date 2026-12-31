/* Whether the pictures are drawn as fast as they come. What one of them takes says little: a GPU with time to spare slows
   itself down. What counts is how many are never drawn, because the next one came before. */
#pragma once

namespace ark_light {

class Pace {
 public:
  /// A picture comes at [now] (milliseconds); [lost]: the one before was not drawn. When something has to give, how many are
  /// lost in a hundred; 0 when all is well.
  int given(double now, bool lost) {
    const double gap = now - came_;
    came_ = now;
    if (gap > 500) return start(now), bad_ = 0, 0;  // after a pause
    if (gap >= kPace) ++all_, lost_ += lost;  // those that come in a rush, or when going faster, are not for the eye
    if (now - since_ < kSpan) return 0;
    if (all_ > 100) share_ = lost_ * 100 / all_;
    const bool bad = all_ > 100 && lost_ * 5 > all_;
    start(now);
    bad_ = bad ? bad_ + 1 : 0;
    if (bad_ < 2) return 0;
    bad_ = 0;
    return share_;
  }

  /// In the last seconds, -1 before knowing.
  int share() const { return share_; }

 private:
  static constexpr double kPace = 12, kSpan = 5000;

  void start(double now) { since_ = now, all_ = lost_ = 0; }

  double came_ = -1e9, since_ = 0;
  int all_ = 0, lost_ = 0, bad_ = 0, share_ = -1;
};

}  // namespace ark_light
