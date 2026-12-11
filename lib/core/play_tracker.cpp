#include "play_tracker.h"

PlayTracker::PlayTracker(uint8_t idleAfter, uint32_t failTimeoutMs)
    : idleAfter_(idleAfter), failTimeoutMs_(failTimeoutMs) {}

void PlayTracker::onSuccess(const NowPlaying& np, uint32_t /*nowMs*/) {
  failing_ = false;
  if (np.playing) {
    track_ = np;
    playing_ = true;
    notPlayingCount_ = 0;
    return;
  }
  if (notPlayingCount_ < idleAfter_) ++notPlayingCount_;
  if (notPlayingCount_ >= idleAfter_) playing_ = false;
}

void PlayTracker::onFailure(uint32_t nowMs) {
  if (!failing_) {
    failing_ = true;
    firstFailMs_ = nowMs;
  }
  // Unsigned subtraction keeps working when millis() wraps around.
  if (static_cast<uint32_t>(nowMs - firstFailMs_) >= failTimeoutMs_) playing_ = false;
}

bool PlayTracker::playing() const { return playing_; }

bool PlayTracker::warning() const { return failing_; }

const NowPlaying& PlayTracker::track() const { return track_; }
