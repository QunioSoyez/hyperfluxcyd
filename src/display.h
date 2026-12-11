#pragma once

#include "art_fetch.h"
#include "lastfm_parse.h"

// Screen drawing for HyperFlux. Landscape 320x240 only: rotation 1 (normal) or 3 (flipped).
void displayBegin(bool flipped);  // init TFT and JPEG decoder, backlight on, black screen

// Rotation 1/3; clears and redraws the setup or idle screen. On the now-playing screen it only
// clears: the caller redraws with displayNowPlaying() (it holds the track and the art).
void displaySetFlipped(bool flipped);

// Idle screen: the HyperGloss logo card bouncing DVD-style on black.
void displayIdleStart();  // black screen, creates the card sprite, draws the flip icon
void displayIdleFrame();  // one bounce step; call every ~33 ms while idle
void displayIdleStop();   // frees the card sprite

// Now playing: album art (or the no-art pink background when art is null) with title / artist /
// album on a darkened panel at the bottom. Stops the idle screen if it's running.
// Returns false if art was given but couldn't be decoded (it drew the no-art screen instead).
bool displayNowPlaying(const NowPlaying& np, const ArtBuffer* art);

void displayShowSetup();           // "connect to HyperFlux-Setup" screen
void displayShowWarning(bool on);  // orange dot, top-right: last Last.fm check failed
