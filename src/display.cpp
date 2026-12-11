#include "display.h"

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <TJpg_Decoder.h>

#include <algorithm>

#include "art.h"
#include "assets/bg_noart.h"
#include "assets/font_bold.h"
#include "assets/font_regular.h"
#include "assets/logo_card.h"
#include "bouncer.h"
#include "text_fit.h"

namespace {

TFT_eSPI tft;
TFT_eSprite card(&tft);
TFT_eSprite panel(&tft);  // now-playing text panel: created for one draw, then deleted

enum class Screen { None, Setup, Idle, NowPlaying };
Screen screen = Screen::None;
bool warnOn = false;
bool noArtShown = false;  // now-playing screen is using the BG_NOART background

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
// x 310-318: inside the black side bar next to the 300 px album art, so clearing it is just black.
constexpr int WARN_X = 314, WARN_Y = 7, WARN_R = 4;

// Now-playing text panel (screen coordinates). Art rows from PANEL_Y down are darkened into it.
constexpr int PANEL_X = 10, PANEL_Y = 160, PANEL_W = 300, PANEL_H = 80;
constexpr uint16_t PANEL_KEEP = 90;  // of 256: how much of the art's brightness stays
constexpr int TEXT_X = 20;           // left edge of the text
constexpr int TITLE_W = 280;         // title: up to 2 lines
constexpr int LINE_W = 260;          // artist and album: stop short of the flip icon (x >= 288)
constexpr int TITLE_BASE = 196, TITLE_STEP = 20, ARTIST_BASE = 214, ALBUM_BASE = 232;  // baselines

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

// TJpg_Decoder block callback (blocks are usually 16x16, native RGB565). Rows above the panel go
// straight to the screen (TFT_eSPI clips); panel rows are darkened into the panel sprite.
bool onArtBlock(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bmp) {
  if (y >= 240 || y + h <= 0 || x >= 320 || x + w <= 0) return true;  // off screen: keep decoding
  const int above = y < PANEL_Y ? std::min<int>(h, PANEL_Y - y) : 0;
  if (above > 0) tft.pushImage(x, y, w, above, bmp);
  if (above < h) {
    uint16_t* p = bmp + above * w;
    const int n = (h - above) * w;
    for (int i = 0; i < n; ++i) p[i] = darken565(p[i], PANEL_KEEP);
    panel.pushImage(x - PANEL_X, y + above - PANEL_Y, w, h - above, p);  // sprite clips
  }
  return true;
}

// Black everywhere the art won't cover: above the panel, and the screen strips beside the panel.
void clearAroundArt(int x, int y, int w, int h) {
  const int x0 = std::max(0, x), y0 = std::max(0, y), x1 = std::min(320, x + w), y1 = std::min(PANEL_Y, y + h);
  if (x0 >= x1 || y0 >= y1) {
    tft.fillRect(0, 0, 320, PANEL_Y, TFT_BLACK);
  } else {
    tft.fillRect(0, 0, 320, y0, TFT_BLACK);
    tft.fillRect(0, y1, 320, PANEL_Y - y1, TFT_BLACK);
    tft.fillRect(0, y0, x0, y1 - y0, TFT_BLACK);
    tft.fillRect(x1, y0, 320 - x1, y1 - y0, TFT_BLACK);
  }
  tft.fillRect(0, PANEL_Y, PANEL_X, PANEL_H, TFT_BLACK);
  tft.fillRect(PANEL_X + PANEL_W, PANEL_Y, 320 - PANEL_X - PANEL_W, PANEL_H, TFT_BLACK);
}

bool drawArt(const ArtBuffer& art) {
  uint16_t w = 0, h = 0;
  if (TJpgDec.getJpgSize(&w, &h, art.data, art.len) != JDR_OK) return false;
  const ArtLayout lay = layoutArt(w, h);
  if (!lay.ok) return false;
  clearAroundArt(lay.x, lay.y, (w + lay.scale - 1) / lay.scale, (h + lay.scale - 1) / lay.scale);
  TJpgDec.setJpgScale(lay.scale);
  return TJpgDec.drawJpg(lay.x, lay.y, art.data, art.len) == JDR_OK;
}

// BG_NOART is already dark at the bottom, so its panel rows are copied as-is (not darkened):
// that keeps the gradient seamless across the panel's edges.
void drawNoArt() {
  tft.pushImage(0, 0, 320, PANEL_Y, BG_NOART);
  for (int y = PANEL_Y; y < 240; ++y) {
    const uint16_t* row = BG_NOART + y * 320;
    tft.pushImage(0, y, PANEL_X, 1, row);
    tft.pushImage(PANEL_X + PANEL_W, y, 320 - PANEL_X - PANEL_W, 1, row + PANEL_X + PANEL_W);
    panel.pushImage(0, y - PANEL_Y, PANEL_W, 1, row + PANEL_X);
  }
}

void drawTrackText(const NowPlaying& np) {
  const Measure measure = [](const std::string& s) { return int(panel.textWidth(s.c_str())); };
  panel.setTextDatum(L_BASELINE);
  panel.setTextColor(TFT_WHITE, TFT_WHITE);  // fg == bg: glyph edges blend with the art under them
  const int x = TEXT_X - PANEL_X;

  panel.loadFont(FONT_BOLD);
  const std::vector<std::string> title = wrapTitle(sanitizeForFont(np.title), TITLE_W, measure);
  for (size_t i = 0; i < title.size(); ++i) {
    const int base = TITLE_BASE - int(title.size() - 1 - i) * TITLE_STEP;
    panel.drawString(title[i].c_str(), x, base - PANEL_Y);
  }

  panel.loadFont(FONT_REGULAR);
  panel.drawString(ellipsize(sanitizeForFont(np.artist), LINE_W, measure).c_str(), x, ARTIST_BASE - PANEL_Y);
  panel.drawString(ellipsize(sanitizeForFont(np.album), LINE_W, measure).c_str(), x, ALBUM_BASE - PANEL_Y);
  panel.unloadFont();
}

}  // namespace

void displayBegin(bool flipped) {
  tft.init();
  tft.setRotation(flipped ? 3 : 1);
  tft.setSwapBytes(true);  // asset arrays and decoder output are plain RGB565
  tft.fillScreen(TFT_BLACK);
  TJpgDec.setSwapBytes(false);
  TJpgDec.setCallback(onArtBlock);
}

void displaySetFlipped(bool flipped) {
  tft.setRotation(flipped ? 3 : 1);
  tft.fillScreen(TFT_BLACK);
  if (screen == Screen::Setup) drawSetup();
  if (screen == Screen::Idle) drawIdleOverlays();  // the card redraws itself on the next frame
  // NowPlaying: the caller redraws with displayNowPlaying().
}

bool displayNowPlaying(const NowPlaying& np, const ArtBuffer* art) {
  displayIdleStop();  // frees the card sprite's RAM before the panel sprite is made
  screen = Screen::NowPlaying;

  panel.setColorDepth(16);
  panel.setSwapBytes(true);
  if (!panel.createSprite(PANEL_W, PANEL_H)) {
    Serial.println("now playing: panel sprite allocation failed");
    return false;
  }
  panel.fillSprite(TFT_BLACK);

  const bool artOk = art && art->data && drawArt(*art);
  noArtShown = !artOk;
  if (!artOk) drawNoArt();  // also covers anything a failed decode half-drew

  drawTrackText(np);
  panel.pushSprite(PANEL_X, PANEL_Y);
  panel.deleteSprite();

  drawFlipIcon(tft, 0, 0);
  if (warnOn) drawWarnDot(tft, 0, 0);
  return art == nullptr || artOk;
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
    const int x0 = WARN_X - WARN_R, y0 = WARN_Y - WARN_R, n = 2 * WARN_R + 1;  // the dot's exact box
    if (screen == Screen::NowPlaying && noArtShown) {
      for (int y = y0; y < y0 + n; ++y) tft.pushImage(x0, y, n, 1, BG_NOART + y * 320 + x0);
    } else {
      // Black side bar, setup or idle screen; on idle a card under the dot repaints next frame.
      tft.fillRect(x0, y0, n, n, TFT_BLACK);
    }
  }
}
