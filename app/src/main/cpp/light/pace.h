/* Whether the pictures are drawn as fast as they come. What one of them takes says little: a GPU with time to spare slows
   itself down. What counts is how many are never drawn, because the next one came before. */
#pragma once

#include <algorithm>
#include <cmath>

namespace ark_light {

class Pace {
 public:
  /// A picture comes at [now] (milliseconds); [lost]: the one before was not drawn. When something has to give, how many are
  /// lost in a hundred; 0 when all is well. And kBack when what was given first can be taken again: what is lost while the
  /// drawings are being read, at the beginning, says nothing of how the rest will go.
  static constexpr int kBack = -1;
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
    good_ = share_ <= 2 ? good_ + 1 : 0;
    if (given_ == 1 && good_ >= patience_) {
      given_ = good_ = 0;
      patience_ = std::min(patience_ * 4, 1 << 20);  // if it goes wrong again, it takes longer each time
      return kBack;
    }
    if (bad_ < 2) return 0;
    bad_ = good_ = 0;
    ++given_;
    return share_;
  }

  /// In the last seconds, -1 before knowing.
  int share() const { return share_; }

 private:
  static constexpr double kPace = 12, kSpan = 5000;

  void start(double now) { since_ = now, all_ = lost_ = 0; }

  double came_ = -1e9, since_ = 0;
  int all_ = 0, lost_ = 0, bad_ = 0, share_ = -1, given_ = 0, good_ = 0, patience_ = 3;  // spans
};

/// When each picture is to begin to be seen. The console gives them now a little before and now a little after: they are
/// put at the same distance, and as late as is needed for them to be there in time. Milliseconds.
class Clock {
 public:
  double given(double now) {
    const double gap = now - came_;
    came_ = now;
    if (gap < 100) every_ += (gap - every_) * .03;
    due_ += every_;
    if (std::abs(now - due_) > 40 || every_ < 12) {  // after a pause, or going faster
      due_ = now;
      wait_ = kLeast;
      return last_ = now + (every_ < 12 ? 0 : wait_);
    }
    due_ += (now - due_) * .05;
    const double late = std::min(now - due_ + 1, kMost);
    wait_ += late > wait_ ? late - wait_ : (std::max(late, kLeast) - wait_) * .004;
    return last_ = std::max(due_ + wait_, last_ + every_ * .5);
  }
  double every() const { return every_; }

 private:
  static constexpr double kLeast = 2, kMost = 14;
  double came_ = -1e9, due_ = -1e9, every_ = 20, wait_ = kLeast, last_ = -1e9;
};

/// At which beats of the screen it is drawn: at all of them, or, if they cannot all be had, at one of each two. A steady 60
/// is seen better than 120 with holes.
class Beats {
 public:
  /// A beat, at [at]: whether it is one to draw at.
  bool draw(double at) {
    const double gap = at - last_;
    if (gap > .5 && gap < period_ * .7) period_ = gap;
    else if (gap > .5 && gap < period_ * 1.3) period_ += (gap - period_) * .05;
    last_ = at;
    const double step = at - drawn_;
    if (step < (each_ - .5) * period_) return false;
    drawn_ = at;
    if (step > 200) return since_ = at, all_ = missed_ = 0, true;
    ++all_;
    missed_ += step > (each_ + .5) * period_;
    if (at - since_ < 1000) return true;
    const bool bad = all_ > 20 && missed_ * 12 > all_;
    since_ = at, all_ = missed_ = 0;
    bad_ = bad ? bad_ + 1 : 0;
    if (bad_ >= 2 && each_ == 1 && period_ < 12) each_ = 2, bad_ = 0, good_ = 0;
    else if (each_ == 2 && (good_ = bad ? 0 : good_ + 1) >= patience_) each_ = 1, patience_ = std::min(patience_ * 4, 1 << 20);  // as in Pace
    return true;
  }
  double period() const { return period_; }
  int each() const { return each_; }

 private:
  double last_ = -1e9, drawn_ = -1e9, since_ = 0, period_ = 17;
  int each_ = 1, all_ = 0, missed_ = 0, bad_ = 0, good_ = 0, patience_ = 15;  // seconds
};

}  // namespace ark_light
