// TEMPORARY bring-up sketch (plan Task 1): "HyperFlux" on screen, touch points on serial.
// Replaced as the beatpad is built (audio test in Task 8, the real app from Task 9).
#include <Arduino.h>

#include "board.h"
#include "display.h"
#include "gesture.h"
#include "touch.h"

namespace {
bool wasPressed = false;
uint32_t lastPrint = 0;
}  // namespace

void setup() {
  Serial.begin(115200);
  for (int pin : {PIN_LED_R, PIN_LED_G, PIN_LED_B}) {  // active LOW: HIGH = off
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  displayBegin(false);  // backlight on (TFT_BL in platformio.ini)
  displayCenterText("HyperFlux");
  touchBegin();
  Serial.println("HyperFlux bring-up: touch the screen");
}

void loop() {
  int rawX = 0, rawY = 0;
  const bool pressed = touchRead(rawX, rawY);
  const uint32_t now = millis();
  if (pressed && (!wasPressed || now - lastPrint >= 100)) {
    const Point p = mapTouch(rawX, rawY, false, TOUCH_CAL);
    Serial.printf("touch raw %4d,%4d -> screen %3d,%3d\n", rawX, rawY, p.x, p.y);
    lastPrint = now;
  }
  if (!pressed && wasPressed) Serial.println("release");
  wasPressed = pressed;
  delay(5);
}
