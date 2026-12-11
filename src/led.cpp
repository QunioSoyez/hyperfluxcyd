#include "led.h"

#include <Arduino.h>

#include "board.h"
#include "led_color.h"

namespace {

constexpr uint32_t FLASH_MS = 60;
constexpr int PINS[3] = {PIN_LED_R, PIN_LED_G, PIN_LED_B};
constexpr int CHANNELS[3] = {1, 2, 3};  // LEDC channels; 0 is left for the backlight (Task 11)

bool enabled = true;
bool lit = false;
uint32_t litAtMs = 0;

// Active LOW. A channel that should be dark is taken off PWM and held HIGH, so it is fully off
// (an 8-bit PWM duty can't reach 100% high on every core version).
void setChannel(int i, uint8_t level) {
  if (level == 0) {
    ledcDetachPin(PINS[i]);
    pinMode(PINS[i], OUTPUT);
    digitalWrite(PINS[i], HIGH);
  } else {
    ledcAttachPin(PINS[i], CHANNELS[i]);
    ledcWrite(CHANNELS[i], 255 - level);
  }
}

void show(uint32_t rgb) {
  for (int i = 0; i < 3; ++i) setChannel(i, (rgb >> (16 - 8 * i)) & 0xFF);
}

}  // namespace

void ledBegin() {
  for (int i = 0; i < 3; ++i) ledcSetup(CHANNELS[i], 5000, 8);
  show(0);
}

void ledFlash(uint8_t rowsMask, uint32_t nowMs) {
  if (!enabled || (rowsMask & 0x0F) == 0) return;
  show(ledColorFor(rowsMask));
  lit = true;
  litAtMs = nowMs;
}

void ledUpdate(uint32_t nowMs) {
  if (lit && nowMs - litAtMs >= FLASH_MS) {
    show(0);
    lit = false;
  }
}

void ledEnable(bool on) {
  enabled = on;
  if (!on) {
    show(0);
    lit = false;
  }
}
