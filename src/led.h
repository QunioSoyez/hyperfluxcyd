#pragma once
#include <cstdint>

// Rear RGB LED (GPIO 4/16/17, active LOW): a short flash in the colors of the rows that just played.
void ledBegin();
void ledFlash(uint8_t rowsMask, uint32_t nowMs);  // no-op when disabled or mask is 0
void ledUpdate(uint32_t nowMs);                    // turns the flash off after 60 ms
void ledEnable(bool on);                           // off also darkens it right away
