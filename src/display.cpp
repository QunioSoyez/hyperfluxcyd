#include "display.h"

#include <Arduino.h>
#include <TFT_eSPI.h>

#include "assets/font_bold.h"
#include "assets/font_regular.h"
#include "assets/logo_card.h"
#include "bouncer.h"

namespace {

TFT_eSPI tft;
TFT_eSprite card(&tft);

enum class Screen { None, Setup, Idle };
Screen screen = Screen::None;
bool warnOn = false;

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t PINK = rgb(255, 40, 160);
constexpr uint16_t PALETTE[] = {PINK, rgb(220, 0, 255), rgb(255, 30, 40), rgb(0, 230, 255), TFT_WHITE};
constexpr int PALETTE_N = sizeof(PALETTE) / sizeof(PALETTE[0]);

// Logo card: 104x104 logo (assets/logo_card.h) inside a BORDER px border = CARD px.
constexpr int LOGO = 104, BORDER = 3, CARD = LOGO + 2 * BORDER, CARD_RADIUS = 13;
constexpr int STEP = 2;                 // px per frame per axis; the sprite's black margin = STEP
constexpr int SPRITE = CARD + 2 * STEP;
constexpr uint32_t FLASH_MS = 300, FLASH_BLINK_MS = 60;  // corner hit: border blinks white

// Flip icon (bottom-right, inside the 40x40 touch zone x>=280, y>=200) and warning dot (top-right).
constexpr int ICON_CX = 300, ICON_CY = 220, ICON_R = 12;
constexpr uint16_t ICON_BACK = rgb(24, 24, 24);
constexpr int WARN_X = 313, WARN_Y = 7, WARN_R = 4;

Bouncer* bouncer = nullptr;
int colorIdx = 0;
bool flashing = false;
uint32_t flashStart = 0;

bool overlaps(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
  return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

// Drawn with primitives that TFT_eSprite overrides, so the same code draws on the screen or into
// the card sprite. (ox, oy) = screen position of the target's top-left corner.
template <class G>
void drawFlipIcon(G& g, int ox, int oy) {
  const int cx = ICON_CX - ox, cy = ICON_CY - oy;
  g.fillCircle(cx, cy, ICON_R, ICON_BACK);
  g.fillCircle(cx, cy, 8, TFT_WHITE);  // ring...
  g.fillCircle(cx, cy, 5, ICON_BACK);
  g.fillTriangle(cx, cy, cx + 1, cy - 9, cx + 7, cy - 6, ICON_BACK);  // ...with a gap top-right
  g.fillTriangle(cx, cy, cx + 7, cy - 6, cx + 9, cy + 1, ICON_BACK);
  g.fillTriangle(cx - 3, cy - 12, cx - 3, cy - 1, cx + 3, cy - 6, TFT_WHITE);  // clockwise arrowhead
}

template <class G>
void drawWarnDot(G& g, int ox, int oy) {
  g.fillCircle(WARN_X - ox, WARN_Y - oy, WARN_R, TFT_ORANGE);
}

void drawIdleOverlays() {
  drawFlipIcon(tft, 0, 0);
  if (warnOn) drawWarnDot(tft, 0, 0);
}

void drawSetup() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.loadFont(FONT_BOLD);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("Connect to Wi-Fi", 160, 50);
  tft.setTextColor(PINK, TFT_BLACK);
  tft.drawString("HyperFlux-Setup", 160, 82);
  tft.loadFont(FONT_REGULAR);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("on your phone, then enter Wi-Fi,", 160, 122);
  tft.drawString("Last.fm username and API key.", 160, 142);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.drawString("Hold the screen 5 sec any time", 160, 190);
  tft.drawString("to reopen setup.", 160, 210);
  tft.unloadFont();
  if (warnOn) drawWarnDot(tft, 0, 0);
}

}  // namespace

void displayBegin(bool flipped) {
  tft.init();
  tft.setRotation(flipped ? 3 : 1);
  tft.setSwapBytes(true);  // asset arrays are plain RGB565
  tft.fillScreen(TFT_BLACK);
}

void displaySetFlipped(bool flipped) {
  tft.setRotation(flipped ? 3 : 1);
  tft.fillScreen(TFT_BLACK);
  if (screen == Screen::Setup) drawSetup();
  if (screen == Screen::Idle) drawIdleOverlays();  // the card redraws itself on the next frame
}

void displayIdleStart() {
  screen = Screen::Idle;
  tft.fillScreen(TFT_BLACK);
  if (!card.created()) {
    card.setColorDepth(16);
    card.setSwapBytes(true);
    if (!card.createSprite(SPRITE, SPRITE)) Serial.println("idle: card sprite allocation failed");
  }
  if (!bouncer) {
    const int startX = esp_random() % (320 - CARD + 1);
    const int startY = esp_random() % (240 - CARD + 1);
    bouncer = new Bouncer(320, 240, CARD, STEP, startX, startY);
  }
  flashing = false;
  drawIdleOverlays();
}

void displayIdleFrame() {
  if (screen != Screen::Idle || !bouncer || !card.created()) return;

  const Hit hit = bouncer->step();
  const uint32_t now = millis();
  if (hit != Hit::None) colorIdx = (colorIdx + 1) % PALETTE_N;
  if (hit == Hit::Corner) {
    flashing = true;
    flashStart = now;
  }
  uint16_t border = PALETTE[colorIdx];
  if (flashing) {
    const uint32_t t = now - flashStart;  // unsigned: safe across the millis() wrap
    if (t >= FLASH_MS) flashing = false;
    else if ((t / FLASH_BLINK_MS) % 2 == 0) border = TFT_WHITE;
  }

  // Sprite = card plus a STEP-wide black margin, so pushing it at the new spot erases the old edge.
  const int sx = bouncer->x() - STEP, sy = bouncer->y() - STEP;
  card.fillSprite(TFT_BLACK);
  card.fillRoundRect(STEP, STEP, CARD, CARD, CARD_RADIUS, border);
  card.pushImage(STEP + BORDER, STEP + BORDER, LOGO, LOGO, LOGO_CARD);  // its black corners round the inside

  // Icon and dot are drawn into the sprite where they overlap it, so they never flicker.
  if (overlaps(sx, sy, SPRITE, SPRITE, ICON_CX - ICON_R, ICON_CY - ICON_R, 2 * ICON_R + 1, 2 * ICON_R + 1))
    drawFlipIcon(card, sx, sy);
  if (warnOn && overlaps(sx, sy, SPRITE, SPRITE, WARN_X - WARN_R, WARN_Y - WARN_R, 2 * WARN_R + 1, 2 * WARN_R + 1))
    drawWarnDot(card, sx, sy);

  card.pushSprite(sx, sy);  // the TFT clips the part past the screen edge
}

void displayIdleStop() {
  if (card.created()) card.deleteSprite();
  delete bouncer;
  bouncer = nullptr;
  if (screen == Screen::Idle) screen = Screen::None;
}

void displayShowSetup() {
  screen = Screen::Setup;
  drawSetup();
}

void displayShowWarning(bool on) {
  warnOn = on;
  if (on) {
    drawWarnDot(tft, 0, 0);
  } else {
    // Idle: the background is black; a card under the dot is repainted on the next frame.
    tft.fillRect(WARN_X - WARN_R - 1, WARN_Y - WARN_R - 1, 2 * WARN_R + 3, 2 * WARN_R + 3, TFT_BLACK);
  }
}
