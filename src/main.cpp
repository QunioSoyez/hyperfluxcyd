// HyperFlux CYD - sequencer screen (plan Task 9). Menu, saving, LED and flip come in Task 10;
// splash and idle in Task 11.
// TEMPORARY serial command (Task 9 Step 2): p = load the next preset (switch beats mid-play).
#include <Arduino.h>

#include "audio.h"
#include "board.h"
#include "display.h"
#include "gesture.h"
#include "layout.h"
#include "presets.h"
#include "screen_main.h"
#include "touch.h"
#include "touch_press.h"

namespace {

constexpr uint32_t PAGE_PIN_MS = 4000;  // a page tapped while playing stays put this long after the last touch

Beat beat;
int page = 0;
bool playing = false;
int shownStep = -1;  // step the playhead is drawn on, -1 = none
bool pagePinned = false;
uint32_t lastTouchMs = 0;
int presetIdx = 0;

PressTracker press;
Repeater bpmRepeat;
MainHit downHit{MainTarget::None, 0, 0};

void showPage(int p) {
  if (p == page) return;
  page = p;
  mainDrawPages(page);
  mainDrawGrid(beat, page, shownStep);
}

void setPlaying(bool on) {
  const int old = shownStep;
  playing = on;
  audioPlay(on);
  pagePinned = false;
  shownStep = -1;
  mainDrawPlayButton(on);
  if (old >= 0) mainDrawColumn(beat, old, false);
  if (!on) showPage(0);  // stop = back to step 1
  Serial.println(on ? "play" : "stop");
}

void changeBpm(int delta) {
  const uint16_t bpm = clampBpm(beat.bpm + delta);
  if (bpm == beat.bpm) return;
  beat.bpm = bpm;
  audioSetBeat(beat);
  mainDrawBpm(bpm);
}

void redrawRow(int row) {
  mainDrawRowLabel(beat, row);
  for (int col = 0; col < PAGE_STEPS; ++col) {
    const int step = stepFor(page, col);
    mainDrawCell(beat, row, step, step == shownStep);
  }
}

void onDown(const MainHit& hit) {
  switch (hit.target) {
    case MainTarget::Cell: {
      const int step = stepFor(page, hit.col);
      toggleStep(beat, hit.row, step);
      audioSetBeat(beat);
      mainDrawCell(beat, hit.row, step, step == shownStep);
      Serial.printf("row %d step %2d %s\n", hit.row, step + 1, stepOn(beat, hit.row, step) ? "on" : "off");
      break;
    }
    case MainTarget::Play:
      setPlaying(!playing);
      break;
    case MainTarget::Page1:
    case MainTarget::Page2:
      showPage(hit.target == MainTarget::Page1 ? 0 : 1);
      if (playing) pagePinned = true;
      break;
    case MainTarget::Menu:
      Serial.println("menu (Task 10)");
      break;
    default:  // RowLabel acts on release; BPM +/- go through the Repeater
      break;
  }
}

void onUp(const MainHit& hit) {
  if (hit.target == MainTarget::RowLabel) {  // mute on release (a future hold-to-swap won't also mute)
    toggleMute(beat, hit.row);
    audioSetBeat(beat);
    redrawRow(hit.row);
    Serial.printf("row %d %s\n", hit.row, isMuted(beat, hit.row) ? "muted" : "unmuted");
  }
}

void handleTouch(uint32_t now) {
  int rawX = 0, rawY = 0;
  const bool pressed = touchRead(rawX, rawY);
  const Point p = pressed ? mapTouch(rawX, rawY, false, TOUCH_CAL) : Point{};
  if (pressed) lastTouchMs = now;
  const PressEvent ev = press.update(pressed, p, now);
  if (ev == PressEvent::Down) {
    downHit = hitMain(press.downAt());
    onDown(downHit);
  }
  const bool bpmHeld =
      press.held() && (downHit.target == MainTarget::BpmDown || downHit.target == MainTarget::BpmUp);
  if (bpmRepeat.update(bpmHeld, now)) changeBpm(downHit.target == MainTarget::BpmUp ? 1 : -1);
  if (ev == PressEvent::Up) {
    onUp(downHit);
    downHit = MainHit{MainTarget::None, 0, 0};
  }
}

void followPlayhead(uint32_t now) {
  if (!playing) return;
  if (pagePinned && now - lastTouchMs >= PAGE_PIN_MS) pagePinned = false;
  const int step = audioCurrentStep();
  if (step != shownStep) {
    const int old = shownStep;
    shownStep = step;
    if (old >= 0) mainDrawColumn(beat, old, false);  // no-op if that step isn't on the shown page
    mainDrawColumn(beat, step, true);
  }
  if (!pagePinned && pageOf(step) != page) showPage(pageOf(step));
}

void handleSerial() {
  if (!Serial.available()) return;
  if (Serial.read() != 'p') return;
  presetIdx = (presetIdx + 1) % PRESET_COUNT;
  beat = presetBeat(presetIdx);
  audioSetBeat(beat);
  mainDrawBpm(beat.bpm);
  for (int row = 0; row < ROWS; ++row) mainDrawRowLabel(beat, row);
  mainDrawGrid(beat, page, shownStep);
  Serial.printf("preset %s (%u BPM) at step %d\n", presetName(presetIdx), beat.bpm, audioCurrentStep() + 1);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  for (int pin : {PIN_LED_R, PIN_LED_G, PIN_LED_B}) {  // active LOW: HIGH = off (LED glow is Task 10)
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  displayBegin(false);
  touchBegin();
  beat = presetBeat(presetIdx);
  audioBegin();
  audioSetVolume(2);
  audioSetBeat(beat);
  mainDrawAll(beat, page, -1, false);
  Serial.println("HyperFlux Task 9: sequencer screen. Serial: p = next preset");
}

void loop() {
  const uint32_t now = millis();
  handleTouch(now);
  followPlayhead(now);
  audioTakeHits();  // LED comes in Task 10; just keep the mask from piling up
  handleSerial();
  delay(2);
}
