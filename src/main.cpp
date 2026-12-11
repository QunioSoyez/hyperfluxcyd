// HyperFlux CYD - shows the Tidal track Bailey is playing (via Last.fm "now playing") over its
// album art, and his bouncing HyperGloss logo when nothing is playing.
// setup()/loop() wiring only; logic lives in lib/core, hardware modules in src/.
#include <Arduino.h>
#include <WiFi.h>

#include "display.h"
#include "gesture.h"
#include "settings.h"
#include "touch.h"
#include "wifi_setup.h"

namespace {

constexpr int LED_PINS[] = {4, 16, 17};  // RGB LED, active LOW: drive HIGH = off
constexpr uint32_t FRAME_MS = 33;        // idle animation, ~30 fps

// Measured on the ESP32-32E test board (Task 9): raw x grows left->right, raw y top->bottom.
constexpr TouchCal TOUCH_CAL = {139, 3744, 291, 3891, false, false, false};

Settings settings;
TouchGesture gesture;  // 5 s hold, 100 ms release
uint32_t lastFrameMs = 0;

}  // namespace

void setup() {
  Serial.begin(115200);
  for (int pin : LED_PINS) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }

  const bool complete = settingsLoad(settings);
  displayBegin(settings.flipped);
  displayIdleStart();
  displayIdleFrame();
  touchBegin();

  if (!wifiConnectOrSetup(settings, !complete)) {
    Serial.println("Setup incomplete or Wi-Fi failed - restarting.");
    delay(2000);
    ESP.restart();
  }
  WiFi.setAutoReconnect(true);
  Serial.printf("Connected to %s, IP %s, Last.fm user '%s'\n", WiFi.SSID().c_str(),
                WiFi.localIP().toString().c_str(), settings.user.c_str());  // never the key

  displayIdleStart();  // the portal may have drawn the setup screen
  lastFrameMs = millis();
}

void loop() {
  const uint32_t now = millis();

  int rawX = 0, rawY = 0;
  const bool pressed = touchRead(rawX, rawY);
  const Point p = pressed ? mapTouch(rawX, rawY, settings.flipped, TOUCH_CAL) : Point{};
  switch (gesture.update(pressed, p, now)) {
    case Gesture::FlipTap:
      settings.flipped = !settings.flipped;
      settingsSaveFlip(settings.flipped);
      displaySetFlipped(settings.flipped);
      Serial.printf("Flip: %s\n", settings.flipped ? "upside down" : "normal");
      break;
    case Gesture::Hold:
      Serial.println("5 s hold - opening setup portal.");
      wifiConnectOrSetup(settings, true);
      ESP.restart();
      break;
    case Gesture::None:
      break;
  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;
    displayIdleFrame();
  }
  delay(2);
}
