#include "screen_main.h"

#include <Arduino.h>
#include <TFT_eSPI.h>

#include "display.h"
#include "layout.h"
#include "led_color.h"
#include "ui.h"

namespace {

using ui::BG;
using ui::BTN_EDGE;
using ui::BTN_FILL;
using ui::BTN_TEXT;
using ui::PINK;
using ui::shade;
using ui::text;
constexpr uint16_t PLAYHEAD = ui::WHITE;
constexpr int RADIUS = 4;

const char* const LABELS[ROWS] = {"K", "S", "CH", "CL"};

int shownPage = 0;

bool onShownPage(int step) { return step >= 0 && step < STEPS && pageOf(step) == shownPage; }

void drawSmallButton(MainTarget target, const char* s) { ui::labelButton(mainButtonRect(target), s, false, true); }

void drawMenuButton() {
  const Rect r = mainButtonRect(MainTarget::Menu);
  ui::button(r, BTN_FILL, BTN_EDGE);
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
  text(buf, r, ui::WHITE, BG);
}

void mainDrawPlayButton(bool playing) {
  const Rect r = mainButtonRect(MainTarget::Play);
  const uint16_t fill = playing ? PINK : BTN_FILL;
  ui::button(r, fill, playing ? PINK : BTN_EDGE);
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
    ui::labelButton(r, names[i], sel, true);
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
