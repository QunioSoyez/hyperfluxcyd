#pragma once
#include <cstdint>

#include "hold_detector.h"

// Screen point in the current (possibly flipped) 320x240 landscape view.
struct Point {
  int x = 0, y = 0;
};

// Raw XPT2046 range and axis orientation, measured on the board (Task 9).
struct TouchCal {
  int xMin, xMax, yMin, yMax;
  bool swapXY, invertX, invertY;
};

// Maps a raw touch reading to screen coordinates (clamped to 0..319 / 0..239).
// flipped = screen rotated 180 degrees, so the point is mirrored too.
Point mapTouch(int rawX, int rawY, bool flipped, const TouchCal& cal);

enum class Gesture { None, FlipTap, Hold };

// Turns raw "pressed + where" samples into gestures.
// Each press is classified when it starts:
// - starts in the flip zone (bottom-right 40x40 of the visible screen) -> FlipTap once, the rest
//   of that press is ignored (so a finger resting on the icon never opens setup);
// - starts anywhere else -> a hold press: Hold once after holdMs (sliding onto the icon never flips).
// A press only ends after releaseMs without contact, so resistive-touch bounce can't double-flip.
class TouchGesture {
 public:
  explicit TouchGesture(uint32_t holdMs = 5000, uint32_t releaseMs = 100);
  Gesture update(bool pressed, Point p, uint32_t nowMs);

 private:
  enum class Press { None, Flip, Hold };
  HoldDetector hold_;
  uint32_t releaseMs_;
  Press press_ = Press::None;
  bool wasPressed_ = false;
  uint32_t releaseStartMs_ = 0;
};

bool inFlipZone(Point p);
