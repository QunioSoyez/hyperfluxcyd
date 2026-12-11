#include "screen_main.h"

#include <Arduino.h>
#include <TFT_eSPI.h>

#include "assets/font_bold.h"
#include "display.h"
#include "layout.h"
#include "led_color.h"

namespace {

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t BG = TFT_BLACK;
constexpr uint16_t BTN_FILL = rgb(30, 30, 40);
constexpr uint16_t BTN_EDGE = rgb(80, 80, 100);
constexpr uint16_t BTN_TEXT = rgb(200, 200, 210);
constexpr uint16_t PINK = rgb(255, 40, 160);
constexpr uint16_t PLAYHEAD = TFT_WHITE;
constexpr int RADIUS = 4;

const char* const LABELS[ROWS] = {"K", "S", "CH", "CL"};

int shownPage = 0;

// RGB565 color scaled toward black, pct 0-100.
uint16_t shade(uint16_t c, int pct) {
  const int r = ((c >> 11) & 0x1F) * pct / 100;
  const int g = ((c >> 5) & 0x3F) * pct / 100;
  const int b = (c & 0x1F) * pct / 100;
  return (r << 11) | (g << 5) | b;
}

bool onShownPage(int step) { return step >= 0 && step < STEPS && pageOf(step) == shownPage; }

void button(const Rect& r, uint16_t fill, uint16_t edge) {
  TFT_eSPI& t = displayTft();
  t.fillRect(r.x, r.y, r.w, r.h, BG);
  t.fillRoundRect(r.x, r.y, r.w, r.h, RADIUS + 1, fill);
  t.drawRoundRect(r.x, r.y, r.w, r.h, RADIUS + 1, edge);
}

void text(const char* s, const Rect& r, uint16_t fg, uint16_t bg) {
  TFT_eSPI& t = displayTft();
  t.loadFont(FONT_BOLD);
  t.setTextDatum(MC_DATUM);
  t.setTextColor(fg, bg);
  t.drawString(s, r.x + r.w / 2, r.y + r.h / 2 + 1);
  t.unloadFont();
}

void drawSmallButton(MainTarget target, const char* s) {
  const Rect r = mainButtonRect(target);
  button(r, BTN_FILL, BTN_EDGE);
  text(s, r, BTN_TEXT, BTN_FILL);
}

void drawMenuButton() {
  const Rect r = mainButtonRect(MainTarget::Menu);
  button(r, BTN_FILL, BTN_EDGE);
  const int x = r.x + 9, w = r.w - 18, cy = r.y + r.h / 2;
  for (int dy : {-6, 0, 6}) displayTft().fillRect(x, cy + dy - 1, w, 3, BTN_TEXT);
}

}  // namespace

void mainDrawCell(const Beat& b, int row, int step, bool playhead) {
  if (!onShownPage(step) || row < 0 || row >= ROWS) return;
  const Rect r = cellRect(row, step % PAGE_STEPS);
  const uint16_t c = rowColor565(row);
  const bool muted = isMuted(b, row);
  int pct;
  if (stepOn(b, row, step)) {
    pct = muted ? 35 : 100;
  } else {
    pct = playhead ? 40 : (step % 4 == 0 ? 22 : 14);  // first step of each beat a bit brighter
    if (muted) pct /= 2;
  }
  // Same radius for fill and outline, so a later fill always covers an old playhead outline.
  TFT_eSPI& t = displayTft();
  t.fillRoundRect(r.x, r.y, r.w, r.h, RADIUS, shade(c, pct));
  if (playhead) {
    t.drawRoundRect(r.x, r.y, r.w, r.h, RADIUS, PLAYHEAD);
    t.drawRoundRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, RADIUS, PLAYHEAD);
  }
}

void mainDrawColumn(const Beat& b, int step, bool playhead) {
  for (int row = 0; row < ROWS; ++row) mainDrawCell(b, row, step, playhead);
}

void mainDrawGrid(const Beat& b, int page, int playStep) {
  shownPage = page;
  for (int col = 0; col < PAGE_STEPS; ++col) {
    const int step = stepFor(page, col);
    mainDrawColumn(b, step, step == playStep);
  }
}

void mainDrawRowLabel(const Beat& b, int row) {
  if (row < 0 || row >= ROWS) return;
  const Rect r = rowLabelRect(row);
  displayTft().fillRect(r.x, r.y, r.w, r.h, BG);
  const uint16_t c = rowColor565(row);
  text(LABELS[row], r, isMuted(b, row) ? shade(c, 30) : c, BG);
}

void mainDrawBpm(uint16_t bpm) {
  const Rect r = bpmTextRect();
  displayTft().fillRect(r.x, r.y, r.w, r.h, BG);
  char buf[8];
  snprintf(buf, sizeof(buf), "%u", bpm);
  text(buf, r, TFT_WHITE, BG);
}

void mainDrawPlayButton(bool playing) {
  const Rect r = mainButtonRect(MainTarget::Play);
  const uint16_t fill = playing ? PINK : BTN_FILL;
  button(r, fill, playing ? PINK : BTN_EDGE);
  TFT_eSPI& t = displayTft();
  const int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
  if (playing) {  // [||] stop
    t.fillRect(cx - 7, cy - 7, 5, 15, TFT_BLACK);
    t.fillRect(cx + 2, cy - 7, 5, 15, TFT_BLACK);
  } else {  // [>] play
    t.fillTriangle(cx - 6, cy - 8, cx - 6, cy + 8, cx + 8, cy, TFT_WHITE);
  }
}

void mainDrawPages(int page) {
  const MainTarget targets[] = {MainTarget::Page1, MainTarget::Page2};
  const char* const names[] = {"1-8", "9-16"};
  for (int i = 0; i < 2; ++i) {
    const Rect r = mainButtonRect(targets[i]);
    const bool sel = i == page;
    button(r, sel ? PINK : BTN_FILL, sel ? PINK : BTN_EDGE);
    text(names[i], r, sel ? TFT_BLACK : BTN_TEXT, sel ? PINK : BTN_FILL);
  }
}

void mainDrawAll(const Beat& b, int page, int playStep, bool playing) {
  displayTft().fillScreen(BG);
  mainDrawPlayButton(playing);
  drawSmallButton(MainTarget::BpmDown, "-");
  mainDrawBpm(b.bpm);
  drawSmallButton(MainTarget::BpmUp, "+");
  mainDrawPages(page);
  drawMenuButton();
  for (int row = 0; row < ROWS; ++row) mainDrawRowLabel(b, row);
  mainDrawGrid(b, page, playStep);
}
