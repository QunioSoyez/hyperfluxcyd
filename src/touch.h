#pragma once

// XPT2046 resistive touch on its own VSPI bus. Raw readings are mapped to the screen by
// mapTouch() (lib/core/gesture.h) with TOUCH_CAL from board.h.
void touchBegin();
bool touchRead(int& rawX, int& rawY);  // false when not pressed

// The SD slot shares the touch SPI bus. Pause ends the touch bus so the SD card can use it;
// resume puts it back on the touch pins. Don't call touchRead() in between.
void touchPause();
void touchResume();
