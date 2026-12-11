#pragma once

// XPT2046 resistive touch on its own VSPI bus. Raw readings are mapped to the screen by
// mapTouch() (lib/core/gesture.h) with TOUCH_CAL from board.h.
void touchBegin();
bool touchRead(int& rawX, int& rawY);  // false when not pressed
