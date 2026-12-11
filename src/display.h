#pragma once

// Screen drawing for HyperFlux. Landscape 320x240 only: rotation 1 (normal) or 3 (flipped).
void displayBegin(bool flipped);       // init TFT, backlight on, black screen
void displaySetFlipped(bool flipped);  // rotation 1/3, clears and redraws the current screen

// Idle screen: the HyperGloss logo card bouncing DVD-style on black.
void displayIdleStart();  // black screen, creates the card sprite, draws the flip icon
void displayIdleFrame();  // one bounce step; call every ~33 ms while idle
void displayIdleStop();   // frees the card sprite

void displayShowSetup();             // "connect to HyperFlux-Setup" screen
void displayShowWarning(bool on);    // orange dot, top-right: last Last.fm check failed
