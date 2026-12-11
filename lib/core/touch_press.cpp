#include "touch_press.h"

PressTracker::PressTracker(uint32_t releaseMs) : releaseMs_(releaseMs) {}

PressEvent PressTracker::update(bool pressed, Point p, uint32_t nowMs) {
  if (pressed) {
    lastContactMs_ = nowMs;
    if (!active_) {
      active_ = true;
      downAt_ = p;
      return PressEvent::Down;
    }
    return PressEvent::None;
  }
  if (active_ && nowMs - lastContactMs_ >= releaseMs_) {  // unsigned: millis() wrap safe
    active_ = false;
    return PressEvent::Up;
  }
  return PressEvent::None;
}

Point PressTracker::downAt() const { return downAt_; }

bool PressTracker::held() const { return active_; }

Repeater::Repeater(uint32_t firstMs, uint32_t everyMs) : firstMs_(firstMs), everyMs_(everyMs) {}

bool Repeater::update(bool pressed, uint32_t nowMs) {
  if (!pressed) {
    active_ = false;
    return false;
  }
  if (!active_) {
    active_ = true;
    startMs_ = nowMs;
    nextOffsetMs_ = firstMs_;
    return true;
  }
  if (nowMs - startMs_ >= nextOffsetMs_) {
    nextOffsetMs_ += everyMs_;
    return true;
  }
  return false;
}
