#include "ui.h"

#include <TFT_eSPI.h>

#include "assets/font_bold.h"
#include "assets/font_regular.h"
#include "display.h"

namespace ui {

uint16_t shade(uint16_t c, int pct) {
  const int r = ((c >> 11) & 0x1F) * pct / 100;
  const int g = ((c >> 5) & 0x3F) * pct / 100;
  const int b = (c & 0x1F) * pct / 100;
  return (r << 11) | (g << 5) | b;
}

void button(const Rect& r, uint16_t fill, uint16_t edge) {
  TFT_eSPI& t = displayTft();
  t.fillRect(r.x, r.y, r.w, r.h, BG);
  t.fillRoundRect(r.x, r.y, r.w, r.h, 5, fill);
  t.drawRoundRect(r.x, r.y, r.w, r.h, 5, edge);
}

void text(const char* s, const Rect& r, uint16_t fg, uint16_t bg, bool bold, bool left) {
  TFT_eSPI& t = displayTft();
  t.loadFont(bold ? FONT_BOLD : FONT_REGULAR);
  t.setTextDatum(left ? ML_DATUM : MC_DATUM);
  t.setTextColor(fg, bg);
  t.drawString(s, left ? r.x : r.x + r.w / 2, r.y + r.h / 2 + 1);
  t.unloadFont();
}

void labelButton(const Rect& r, const char* s, bool selected, bool bold) {
  button(r, selected ? PINK : BTN_FILL, selected ? PINK : BTN_EDGE);
  text(s, r, selected ? BG : BTN_TEXT, selected ? PINK : BTN_FILL, bold);
}

}  // namespace ui
