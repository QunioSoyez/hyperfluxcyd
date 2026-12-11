// TEMPORARY display demo (plan Task 7). Replaced by the real main loop in Task 9.
// Setup screen for 3 s, then the idle bouncing logo. The warning dot toggles every 5 s and the
// screen flips every 15 s. Free heap is printed every 5 s.
#include <Arduino.h>

#include "display.h"

namespace {

constexpr int LED_PINS[] = {4, 16, 17};  // RGB LED, active LOW: drive HIGH = off
constexpr uint32_t FRAME_MS = 33, WARN_MS = 5000, FLIP_MS = 15000;

uint32_t lastFrame = 0, lastWarn = 0, lastFlip = 0;
bool warn = false, flipped = false;

}  // namespace

void setup() {
  Serial.begin(115200);
  for (int pin : LED_PINS) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }

  displayBegin(flipped);
  displayShowSetup();
  delay(3000);

  displayIdleStart();
  lastFrame = lastWarn = lastFlip = millis();
}

void loop() {
  const uint32_t now = millis();

  if (now - lastFrame >= FRAME_MS) {
    lastFrame = now;
    displayIdleFrame();
  }

  if (now - lastWarn >= WARN_MS) {
    lastWarn = now;
    warn = !warn;
    displayShowWarning(warn);
    Serial.printf("warning %s | heap free %u, largest block %u\n", warn ? "on " : "off",
                  ESP.getFreeHeap(), heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  }

  if (now - lastFlip >= FLIP_MS) {
    lastFlip = now;
    flipped = !flipped;
    displaySetFlipped(flipped);
    Serial.printf("flipped: %s\n", flipped ? "yes" : "no");
  }
}
