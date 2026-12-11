#include "hold_detector.h"

HoldDetector::HoldDetector(uint32_t holdMs) : holdMs_(holdMs) {}

bool HoldDetector::update(bool pressed, uint32_t nowMs) {
  if (!pressed) {
    pressing_ = false;
    fired_ = false;
    return false;
  }
  if (!pressing_) {
    pressing_ = true;
    pressStartMs_ = nowMs;
  }
  if (!fired_ && static_cast<uint32_t>(nowMs - pressStartMs_) >= holdMs_) {
    fired_ = true;
    return true;
  }
  return false;
}
