// TEMPORARY bring-up sketch: touch accuracy check with crosshair targets.
// Tap each white crosshair (a stylus or fingernail tip works best). Serial shows where each tap
// landed and how far off it was, then a suggested TOUCH_CAL fitted from the 4 corner taps.
// Tap anywhere after the last target to start over. Replaced by the audio test in Task 8.
#include <Arduino.h>

#include "board.h"
#include "display.h"
#include "gesture.h"
#include "touch.h"

namespace {

struct Target {
  int x, y;
  const char* name;
};
// Corners first (used for the fit), then the center as an independent check.
constexpr Target TARGETS[] = {
    {20, 20, "top-left"}, {300, 20, "top-right"}, {20, 220, "bottom-left"}, {300, 220, "bottom-right"},
    {160, 120, "center"}};
constexpr int TARGET_N = sizeof(TARGETS) / sizeof(TARGETS[0]);
constexpr uint32_t RELEASE_MS = 100;  // contact gap that ends a press (resistive bounce)

int current = 0;
long sumRawX = 0, sumRawY = 0;  // averaged over the whole press
int samples = 0;
bool pressing = false;
uint32_t lastContact = 0;
int rawAvgX[TARGET_N], rawAvgY[TARGET_N];

void showTargets() {
  displayCenterText("");
  for (int i = 0; i < TARGET_N; ++i) displayCrosshair(TARGETS[i].x, TARGETS[i].y, i == current);
  char buf[48];
  snprintf(buf, sizeof(buf), "Tap the white target (%d/%d)", current + 1, TARGET_N);
  displayStatus(buf);
}

void printSuggestedCal() {
  // Linear fit through the corner taps: raw value per screen pixel, extended to pixel 0 and 319/239.
  const float rxL = (rawAvgX[0] + rawAvgX[2]) / 2.0f, rxR = (rawAvgX[1] + rawAvgX[3]) / 2.0f;
  const float ryT = (rawAvgY[0] + rawAvgY[1]) / 2.0f, ryB = (rawAvgY[2] + rawAvgY[3]) / 2.0f;
  const float sx = (rxR - rxL) / (300 - 20), sy = (ryB - ryT) / (220 - 20);
  const int xMin = lroundf(rxL - 20 * sx), xMax = lroundf(rxL + (319 - 20) * sx);
  const int yMin = lroundf(ryT - 20 * sy), yMax = lroundf(ryT + (239 - 20) * sy);
  Serial.printf("current  TOUCH_CAL = {%d, %d, %d, %d, false, false, false}\n", TOUCH_CAL.xMin,
                TOUCH_CAL.xMax, TOUCH_CAL.yMin, TOUCH_CAL.yMax);
  Serial.printf("fitted   TOUCH_CAL = {%d, %d, %d, %d, false, false, false}\n", xMin, xMax, yMin, yMax);
  const TouchCal fit = {xMin, xMax, yMin, yMax, false, false, false};
  const Point c = mapTouch(rawAvgX[4], rawAvgY[4], false, fit);
  Serial.printf("center with fitted cal -> %d,%d (target 160,120)\n", c.x, c.y);
}

void finishPress() {
  const int rx = sumRawX / samples, ry = sumRawY / samples;
  if (current >= TARGET_N) {  // tap after the last target: start over
    current = 0;
    Serial.println("\n--- starting over ---");
    showTargets();
    return;
  }
  const Target& t = TARGETS[current];
  const Point p = mapTouch(rx, ry, false, TOUCH_CAL);
  displayTapDot(p.x, p.y);
  Serial.printf("%-12s target %3d,%3d  tap %3d,%3d  off %+4d,%+4d  (raw %4d,%4d, %d samples)\n", t.name, t.x,
                t.y, p.x, p.y, p.x - t.x, p.y - t.y, rx, ry, samples);
  rawAvgX[current] = rx;
  rawAvgY[current] = ry;
  displayCrosshair(t.x, t.y, false);
  ++current;
  if (current < TARGET_N) {
    displayCrosshair(TARGETS[current].x, TARGETS[current].y, true);
    char buf[48];
    snprintf(buf, sizeof(buf), "Tap the white target (%d/%d)", current + 1, TARGET_N);
    displayStatus(buf);
  } else {
    displayStatus("Done - see serial. Tap to restart");
    printSuggestedCal();
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  for (int pin : {PIN_LED_R, PIN_LED_G, PIN_LED_B}) {  // active LOW: HIGH = off
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  displayBegin(false);  // backlight on (TFT_BL in platformio.ini)
  touchBegin();
  Serial.println("HyperFlux touch check: tap each white crosshair");
  showTargets();
}

void loop() {
  int rawX = 0, rawY = 0;
  const uint32_t now = millis();
  if (touchRead(rawX, rawY)) {
    if (!pressing) {
      pressing = true;
      sumRawX = sumRawY = samples = 0;
    }
    sumRawX += rawX;
    sumRawY += rawY;
    ++samples;
    lastContact = now;
  } else if (pressing && now - lastContact >= RELEASE_MS) {
    pressing = false;
    finishPress();
  }
  delay(5);
}
