#pragma once
#include <cstdint>

#include "layout.h"

// Shared drawing helpers and colors for the main screen and the menu.
namespace ui {

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t BG = 0x0000;
constexpr uint16_t WHITE = 0xFFFF;
constexpr uint16_t BTN_FILL = rgb(30, 30, 40);
constexpr uint16_t BTN_EDGE = rgb(80, 80, 100);
constexpr uint16_t BTN_TEXT = rgb(200, 200, 210);
constexpr uint16_t DIM_TEXT = rgb(140, 140, 155);
constexpr uint16_t PINK = rgb(255, 40, 160);

uint16_t shade(uint16_t c, int pct);  // RGB565 scaled toward black, pct 0-100

void button(const Rect& r, uint16_t fill, uint16_t edge);  // rounded, clears its rect first
// Text centered in r (left-aligned at r.x when left = true). bold = Inter Bold 18, else Regular 15.
void text(const char* s, const Rect& r, uint16_t fg, uint16_t bg, bool bold = true, bool left = false);
// Button with a centered label; selected = pink with black text.
void labelButton(const Rect& r, const char* s, bool selected, bool bold = false);

}  // namespace ui
