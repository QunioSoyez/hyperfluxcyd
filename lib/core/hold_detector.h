#pragma once
#include <cstdint>

// Fires once when a press has been held continuously for holdMs.
// Releasing resets it; a short press never fires.
class HoldDetector {
 public:
  explicit HoldDetector(uint32_t holdMs = 5000);
  bool update(bool pressed, uint32_t nowMs);

 private:
  uint32_t holdMs_;
  bool pressing_ = false;
  bool fired_ = false;
  uint32_t pressStartMs_ = 0;
};
