// TEMPORARY audio test (plan Task 8): plays the Hip-Hop preset on boot and prints each step with
// millis(); touch points still print, to check touch works while audio runs (GPIO 25 is touch CLK).
// Serial commands: v = cycle volume 0-3, b = cycle BPM 90/120/180, s = play/stop.
// (The crosshair touch check from Task 1 is in git history: commit "chore: crosshair touch check".)
#include <Arduino.h>

#include "audio.h"
#include "board.h"
#include "display.h"
#include "gesture.h"
#include "presets.h"
#include "touch.h"

namespace {
Beat beat;
int lastStep = -1;
uint32_t barStart = 0;
bool wasPressed = false;
uint8_t volume = 2;
bool playing = true;
}  // namespace

void setup() {
  Serial.begin(115200);
  for (int pin : {PIN_LED_R, PIN_LED_G, PIN_LED_B}) {  // active LOW: HIGH = off
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  displayBegin(false);
  displayCenterText("HyperFlux audio test");
  touchBegin();
  beat = presetBeat(0);
  beat.bpm = 120;  // 120 BPM: one bar = 2000 ms, easy to check
  audioBegin();
  audioSetVolume(volume);
  audioSetBeat(beat);
  audioPlay(true);
  Serial.println("audio test: Hip-Hop at 120 BPM. Serial: v=volume b=bpm s=play/stop");
}

void loop() {
  const uint32_t now = millis();
  const int step = audioCurrentStep();
  if (audioPlaying() && step != lastStep) {
    if (step == 0) {
      if (barStart) Serial.printf("--- bar took %lu ms\n", (unsigned long)(now - barStart));
      barStart = now;
    }
    Serial.printf("step %2d  t=%lu\n", step, (unsigned long)now);
    lastStep = step;
  }
  audioTakeHits();  // LED comes in Task 10; just keep the mask from piling up

  int rawX = 0, rawY = 0;
  const bool pressed = touchRead(rawX, rawY);
  if (pressed && !wasPressed) {
    const Point p = mapTouch(rawX, rawY, false, TOUCH_CAL);
    Serial.printf("touch %3d,%3d (raw %4d,%4d)\n", p.x, p.y, rawX, rawY);
  }
  wasPressed = pressed;

  if (Serial.available()) {
    switch (Serial.read()) {
      case 'v':
        volume = (volume + 1) % 4;
        audioSetVolume(volume);
        Serial.printf("volume %u\n", volume);
        break;
      case 'b':
        beat.bpm = beat.bpm == 90 ? 120 : beat.bpm == 120 ? 180 : 90;
        audioSetBeat(beat);
        barStart = 0;
        Serial.printf("bpm %u (bar should take %lu ms)\n", beat.bpm, 240000UL / beat.bpm);
        break;
      case 's':
        playing = !playing;
        audioPlay(playing);
        lastStep = -1;
        barStart = 0;
        Serial.println(playing ? "play" : "stop");
        break;
    }
  }
  delay(2);
}
