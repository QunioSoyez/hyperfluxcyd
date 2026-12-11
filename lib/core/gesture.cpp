#include "gesture.h"

#include <algorithm>
#include <utility>

namespace {
constexpr int SCREEN_W = 320, SCREEN_H = 240;
constexpr int FLIP_ZONE = 40;  // bottom-right square, px
}  // namespace

Point mapTouch(int rawX, int rawY, bool flipped, const TouchCal& cal) {
  int rx = rawX, ry = rawY;
  if (cal.swapXY) std::swap(rx, ry);
  int x = static_cast<int>(static_cast<long>(rx - cal.xMin) * (SCREEN_W - 1) / (cal.xMax - cal.xMin));
  int y = static_cast<int>(static_cast<long>(ry - cal.yMin) * (SCREEN_H - 1) / (cal.yMax - cal.yMin));
  x = std::clamp(x, 0, SCREEN_W - 1);
  y = std::clamp(y, 0, SCREEN_H - 1);
  if (cal.invertX) x = SCREEN_W - 1 - x;
  if (cal.invertY) y = SCREEN_H - 1 - y;
  if (flipped) {
    x = SCREEN_W - 1 - x;
    y = SCREEN_H - 1 - y;
  }
  return {x, y};
}

bool inFlipZone(Point p) { return p.x >= SCREEN_W - FLIP_ZONE && p.y >= SCREEN_H - FLIP_ZONE; }

TouchGesture::TouchGesture(uint32_t holdMs, uint32_t releaseMs) : hold_(holdMs), releaseMs_(releaseMs) {}

Gesture TouchGesture::update(bool pressed, Point p, uint32_t nowMs) {
  const bool releasedLongEnough = static_cast<uint32_t>(nowMs - releaseStartMs_) >= releaseMs_;

  if (!pressed) {
    if (wasPressed_) {
      wasPressed_ = false;
      releaseStartMs_ = nowMs;
    } else if (press_ != Press::None && releasedLongEnough) {
      press_ = Press::None;  // the press is really over
      hold_.update(false, nowMs);
    }
    return Gesture::None;
  }

  if (!wasPressed_) {  // contact starts (new press, or a bounce inside the current one)
    wasPressed_ = true;
    if (press_ != Press::None && releasedLongEnough) {
      press_ = Press::None;
      hold_.update(false, nowMs);
    }
  }

  if (press_ == Press::None) {
    if (inFlipZone(p)) {
      press_ = Press::Flip;
      return Gesture::FlipTap;
    }
    press_ = Press::Hold;
  }
  if (press_ == Press::Flip) return Gesture::None;
  return hold_.update(true, nowMs) ? Gesture::Hold : Gesture::None;
}
