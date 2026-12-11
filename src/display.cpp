#include "display.h"

#include <Arduino.h>
#include <TFT_eSPI.h>

#include "assets/font_bold.h"
#include "assets/logo_card.h"
#include "bouncer.h"

namespace {

TFT_eSPI tft;
TFT_eSprite card(&tft);
bool idle = false;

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

Bouncer* bouncer = nullptr;
int colorIdx = 0;
bool flashing = false;
uint32_t flashStart = 0;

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
}

TFT_eSPI& displayTft() { return tft; }

void displayCenterText(const char* text) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.loadFont(FONT_BOLD);
  tft.setTextColor(PINK, TFT_BLACK);
  tft.drawString(text, 160, 120);
  tft.unloadFont();
}

void displayCrosshair(int x, int y, bool active) {
  const uint16_t c = active ? TFT_WHITE : TFT_DARKGREY;
  tft.drawFastHLine(x - 10, y, 21, c);
  tft.drawFastVLine(x, y - 10, 21, c);
  tft.drawCircle(x, y, 6, c);
}

void displayTapDot(int x, int y) { tft.fillCircle(x, y, 2, PINK); }

void displayStatus(const char* text) {
  tft.fillRect(40, 0, 240, 16, TFT_BLACK);  // between the top corner targets
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.drawString(text, 160, 4, 2);  // built-in font 2
}

void displayIdleStart() {
  idle = true;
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
}

void displayIdleFrame() {
  if (!idle || !bouncer || !card.created()) return;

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
  card.pushSprite(sx, sy);  // the TFT clips the part past the screen edge
}

void displayIdleStop() {
  if (card.created()) card.deleteSprite();
  delete bouncer;
  bouncer = nullptr;
  idle = false;
}
