#pragma once
#include <cstdint>
#include <string>

// Album-art rules, layout and pixel darkening. Pure logic, unit-tested on the PC.

// False when there's no art worth showing: an empty URL or Last.fm's grey-star placeholder.
// (Any real image is fine, PNG included: the art-converter Worker turns it into a baseline JPEG.)
bool artUsable(const std::string& url);

// Where a JPEG goes on the 320x240 screen. scale is the TJpg_Decoder scale (1, 2, 4 or 8):
// the smallest one that makes the image at most 320 px in both directions. The scaled image
// is centered; x/y can be negative (it overhangs and gets clipped). ok = false if it can't fit.
struct ArtLayout {
  uint8_t scale = 1;
  int x = 0, y = 0;
  bool ok = false;
};
ArtLayout layoutArt(int jpgW, int jpgH);

// Scales each channel of an RGB565 color by keep256/256 (256 = unchanged, 0 = black).
uint16_t darken565(uint16_t c, uint16_t keep256);
