#pragma once

// XPT2046 resistive touch on its own VSPI bus. Raw readings are mapped to the screen by
// mapTouch() (lib/core/gesture.h) with the calibration in main.cpp.
void touchBegin();
bool touchRead(int& rawX, int& rawY);  // false when not pressed
