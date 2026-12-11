#pragma once
#include <cstdint>

class TFT_eSPI;

// Screen drawing for HyperFlux. Landscape 320x240 only: rotation 1 (normal) or 3 (flipped).
void displayBegin(bool flipped);      // init TFT, backlight PWM at full, black screen
void displayBacklight(uint8_t level);  // 0 = off .. 255 = full (LEDC channel 0 on GPIO 21)
void displaySplash();                  // HyperGloss logo card + "HyperFlux" on black
void displaySetFlipped(bool flipped);  // rotation 1/3 and a black screen; the caller redraws
TFT_eSPI& displayTft();               // the shared TFT, for the screen modules

// Temporary bring-up screen: one line of text centered on black.
void displayCenterText(const char* text);

// Temporary touch-check screen: crosshair target, tap dots and a status line at the top.
void displayCrosshair(int x, int y, bool active);  // active = white, done = dim grey
void displayTapDot(int x, int y);                  // pink dot where a tap landed
void displayStatus(const char* text);              // small text line at the top

// Idle screen: the HyperGloss logo card bouncing DVD-style on black.
void displayIdleStart();  // black screen, creates the card sprite
void displayIdleFrame();  // one bounce step; call every ~33 ms while idle
void displayIdleStop();   // frees the card sprite
