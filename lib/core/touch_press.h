#pragma once
#include <cstdint>

#include "gesture.h"

enum class PressEvent { None, Down, Up };

// Turns raw "pressed + where" samples into one Down per physical press and one Up after it.
// A press only ends after releaseMs without contact, so resistive-touch bounce (contact dropping
// for a few ms mid-press) can never cause a second Down.
class PressTracker {
 public:
  explicit PressTracker(uint32_t releaseMs = 100);
  PressEvent update(bool pressed, Point p, uint32_t nowMs);
  Point downAt() const;  // where the current / last press started
  bool held() const;     // a press is in progress

 private:
  uint32_t releaseMs_;
  bool active_ = false;
  uint32_t lastContactMs_ = 0;
  Point downAt_;
};

// Auto-repeat for held buttons (BPM +/-): true when the press starts, again after firstMs,
// then every everyMs while still held.
class Repeater {
 public:
  explicit Repeater(uint32_t firstMs = 400, uint32_t everyMs = 80);
  bool update(bool pressed, uint32_t nowMs);

 private:
  uint32_t firstMs_, everyMs_;
  bool active_ = false;
  uint32_t startMs_ = 0, nextOffsetMs_ = 0;
};
