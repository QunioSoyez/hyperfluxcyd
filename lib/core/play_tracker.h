#pragma once
#include <cstdint>

#include "lastfm_parse.h"

// Decides "playing" vs "idle" from a stream of Last.fm poll results.
// - A playing result shows that track right away and resets the not-playing count.
// - Not-playing results only switch to idle after idleAfter of them in a row
//   (stops flicker in the gap between songs). Failed polls neither add to nor reset the count.
// - A failed poll keeps the current state and raises the warning; a good poll clears it.
// - After failTimeoutMs of continuous failures (from the first failure after the last good
//   poll) it falls back to idle, so a stale song never sits on screen.
class PlayTracker {
 public:
  explicit PlayTracker(uint8_t idleAfter = 2, uint32_t failTimeoutMs = 300000);
  void onSuccess(const NowPlaying& np, uint32_t nowMs);
  void onFailure(uint32_t nowMs);
  bool playing() const;
  bool warning() const;
  const NowPlaying& track() const;  // the track on screen (meaningful while playing())

 private:
  uint8_t idleAfter_;
  uint32_t failTimeoutMs_;
  NowPlaying track_;
  bool playing_ = false;
  uint8_t notPlayingCount_ = 0;
  bool failing_ = false;
  uint32_t firstFailMs_ = 0;
};
