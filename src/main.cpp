// HyperFlux CYD - app state machine: main sequencer screen, menu and confirm dialog.
// Beats and settings auto-save to flash 3 s after the last change. Logo splash at boot; after 2 min
// stopped with no touch the backlight dims and the logo bounces until the next tap (that tap only wakes).
#include <Arduino.h>

#include "audio.h"
#include "board.h"
#include "display.h"
#include "gesture.h"
#include "layout.h"
#include "led.h"
#include "presets.h"
#include "save_codec.h"
#include "screen_main.h"
#include "screen_menu.h"
#include "sd_export.h"
#include "storage.h"
#include "touch.h"
#include "touch_press.h"

namespace {

constexpr uint32_t PAGE_PIN_MS = 4000;  // a page tapped while playing stays put this long after the last touch

enum class State { Main, Menu, Confirm, Idle };
enum class Pending { Replace, Clear };

SaveData save;
State state = State::Main;
Pending pending = Pending::Clear;
int pendingPreset = 0;

int page = 0;
bool playing = false;
int shownStep = -1;  // step the playhead is drawn on, -1 = none
bool pagePinned = false;
uint32_t lastTouchMs = 0;

PressTracker press;
Repeater bpmRepeat;
MainHit downHit{MainTarget::None, 0, 0};  // main-screen target of the current press
SaveDebouncer saver;

Beat& beat() { return save.slots[save.settings.currentSlot]; }

void changed() {
  audioSetBeat(beat());
  saver.markDirty(millis());
}

// ---------- main screen ----------

void showPage(int p) {
  if (p == page) return;
  page = p;
  mainDrawPages(page);
  mainDrawGrid(beat(), page, shownStep);
}

void enterMain() {
  state = State::Main;
  pagePinned = false;
  shownStep = playing ? audioCurrentStep() : -1;
  if (playing) page = pageOf(shownStep);
  mainDrawAll(beat(), page, shownStep, playing);
}

void setPlaying(bool on) {
  const int old = shownStep;
  playing = on;
  audioPlay(on);
  pagePinned = false;
  shownStep = -1;
  mainDrawPlayButton(on);
  if (old >= 0) mainDrawColumn(beat(), old, false);
  if (!on) showPage(0);  // stop = back to step 1
}

void changeBpm(int delta) {
  const uint16_t bpm = clampBpm(beat().bpm + delta);
  if (bpm == beat().bpm) return;
  beat().bpm = bpm;
  changed();
  mainDrawBpm(bpm);
}

void redrawRow(int row) {
  mainDrawRowLabel(beat(), row);
  for (int col = 0; col < PAGE_STEPS; ++col) {
    const int step = stepFor(page, col);
    mainDrawCell(beat(), row, step, step == shownStep);
  }
}

void mainDown(const MainHit& hit) {
  switch (hit.target) {
    case MainTarget::Cell: {
      const int step = stepFor(page, hit.col);
      toggleStep(beat(), hit.row, step);
      changed();
      mainDrawCell(beat(), hit.row, step, step == shownStep);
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
      state = State::Menu;
      menuDraw(save);
      break;
    default:  // RowLabel acts on release; BPM +/- go through the Repeater
      break;
  }
}

void mainUp(const MainHit& hit) {
  if (hit.target == MainTarget::RowLabel) {  // mute on release (a future hold-to-swap won't also mute)
    toggleMute(beat(), hit.row);
    changed();
    redrawRow(hit.row);
  }
}

void followPlayhead(uint32_t now) {
  if (!playing || state != State::Main) return;
  if (pagePinned && now - lastTouchMs >= PAGE_PIN_MS) pagePinned = false;
  const int step = audioCurrentStep();
  if (step != shownStep) {
    const int old = shownStep;
    shownStep = step;
    if (old >= 0) mainDrawColumn(beat(), old, false);  // no-op if that step isn't on the shown page
    mainDrawColumn(beat(), step, true);
  }
  if (!pagePinned && pageOf(step) != page) showPage(pageOf(step));
}

// ---------- menu ----------

bool messageUp = false;  // SD export result box is showing over the menu
uint32_t messageAt = 0;

// Exports the beat on screen (current slot) to the SD card. Blocks for well under a second;
// the audio task keeps the beat playing meanwhile.
void exportBeat() {
  menuDrawMessage("Saving to SD...");
  char name[24];
  const ExportResult r = sdExport(beat(), save.settings.currentSlot, name, sizeof(name));
  char msg[40];
  switch (r) {
    case ExportResult::Ok: snprintf(msg, sizeof(msg), "Saved %s", name); break;
    case ExportResult::NoCard: snprintf(msg, sizeof(msg), "No SD card"); break;
    case ExportResult::TooMany: snprintf(msg, sizeof(msg), "Too many files in HyperFlux"); break;
    default: snprintf(msg, sizeof(msg), "SD write failed"); break;
  }
  menuDrawMessage(msg);
  messageUp = true;
  messageAt = millis();
}

void closeMessage() {
  messageUp = false;
  if (state == State::Menu) menuDraw(save);
}

void loadPreset(int i) {
  beat() = presetBeat(i);
  changed();
  Serial.printf("beat %d = %s\n", save.settings.currentSlot + 1, presetName(i));
  enterMain();
}

void askConfirm(Pending what, int preset) {
  pending = what;
  pendingPreset = preset;
  state = State::Confirm;
  char q[48];
  if (what == Pending::Replace)
    snprintf(q, sizeof(q), "Replace beat %d with %s?", save.settings.currentSlot + 1, presetName(preset));
  else
    snprintf(q, sizeof(q), "Clear beat %d?", save.settings.currentSlot + 1);
  menuDrawConfirm(q);
}

void menuDown(const MenuHit& hit) {
  if (messageUp) {  // a tap while the export message is up only closes it
    closeMessage();
    return;
  }
  Settings& s = save.settings;
  switch (hit.target) {
    case MenuTarget::Back:
      enterMain();
      break;
    case MenuTarget::Preset:
      if (isEmpty(beat())) loadPreset(hit.index);
      else askConfirm(Pending::Replace, hit.index);
      break;
    case MenuTarget::Slot:
      s.currentSlot = hit.index;
      changed();  // the new slot's beat takes over at the next step
      enterMain();
      break;
    case MenuTarget::Swing:
      beat().swing = Swing(hit.index);
      changed();
      menuDrawButtons(save);
      break;
    case MenuTarget::Volume:
      s.volume = hit.index;
      audioSetVolume(s.volume);
      saver.markDirty(millis());
      if (!playing && s.volume > 0) audioPreview(0, beat().sound[0]);  // hear the new level
      menuDrawButtons(save);
      break;
    case MenuTarget::Led:
      s.led = !s.led;
      ledEnable(s.led);
      saver.markDirty(millis());
      menuDrawButtons(save);
      break;
    case MenuTarget::Flip:
      s.flipped = !s.flipped;
      displaySetFlipped(s.flipped);
      saver.markDirty(millis());
      menuDraw(save);
      break;
    case MenuTarget::Clear:
      if (!isEmpty(beat())) askConfirm(Pending::Clear, 0);
      break;
    case MenuTarget::Export:
      exportBeat();
      break;
    default:
      break;
  }
}

void confirmDown(const MenuHit& hit) {
  if (hit.target == MenuTarget::ConfirmYes) {
    if (pending == Pending::Replace) {
      loadPreset(pendingPreset);
    } else {
      clearSteps(beat());
      changed();
      enterMain();
    }
  } else if (hit.target == MenuTarget::ConfirmNo) {
    state = State::Menu;
    menuDraw(save);
  }
}

// ---------- idle ----------

uint32_t lastIdleFrameMs = 0;

void enterIdle(uint32_t now) {
  state = State::Idle;
  displayBacklight(BACKLIGHT_DIM);
  displayIdleStart();
  lastIdleFrameMs = now;
  Serial.println("idle");
}

// Wakes to the main screen, whatever screen idle started from.
void wake() {
  displayIdleStop();
  displayBacklight(BACKLIGHT_FULL);
  enterMain();
  Serial.println("wake");
}

void updateIdle(uint32_t now) {
  if (state == State::Idle) {
    if (now - lastIdleFrameMs >= IDLE_FRAME_MS) {
      lastIdleFrameMs = now;
      displayIdleFrame();
    }
  } else if (!playing && !press.held() && now - lastTouchMs >= IDLE_MS) {
    enterIdle(now);
  }
}

// ---------- touch ----------

void handleTouch(uint32_t now) {
  int rawX = 0, rawY = 0;
  const bool pressed = touchRead(rawX, rawY);
  const Point p = pressed ? mapTouch(rawX, rawY, save.settings.flipped, TOUCH_CAL) : Point{};
  if (pressed) lastTouchMs = now;
  const PressEvent ev = press.update(pressed, p, now);
  if (ev == PressEvent::Down) {
    downHit = MainHit{MainTarget::None, 0, 0};
    switch (state) {
      case State::Main:
        downHit = hitMain(press.downAt());
        mainDown(downHit);
        break;
      case State::Menu:
        menuDown(hitMenu(press.downAt(), false));
        break;
      case State::Confirm:
        confirmDown(hitMenu(press.downAt(), true));
        break;
      case State::Idle:
        wake();  // this press only wakes: downHit stays None, so its release does nothing
        break;
    }
  }
  const bool bpmHeld = state == State::Main && press.held() &&
                       (downHit.target == MainTarget::BpmDown || downHit.target == MainTarget::BpmUp);
  if (bpmRepeat.update(bpmHeld, now)) changeBpm(downHit.target == MainTarget::BpmUp ? 1 : -1);
  if (ev == PressEvent::Up) {
    if (state == State::Main) mainUp(downHit);
    downHit = MainHit{MainTarget::None, 0, 0};
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  save = storageLoad();
  ledBegin();
  ledEnable(save.settings.led);
  displayBegin(save.settings.flipped);
  displaySplash();
  const uint32_t splashStart = millis();
  touchBegin();
  audioBegin();
  audioSetVolume(save.settings.volume);
  audioSetBeat(beat());
  while (millis() - splashStart < SPLASH_MS) delay(10);
  enterMain();
  lastTouchMs = millis();
  Serial.printf("HyperFlux: beat %d, volume %u, LED %s, %s\n", save.settings.currentSlot + 1, save.settings.volume,
                save.settings.led ? "on" : "off", save.settings.flipped ? "flipped" : "normal");
}

void loop() {
  const uint32_t now = millis();
  handleTouch(now);
  followPlayhead(now);
  updateIdle(now);
  const uint8_t hits = audioTakeHits();
  if (hits) ledFlash(hits, now);
  ledUpdate(now);
  if (saver.due(now)) storageSave(save);
  // millis(), not now: an export in handleTouch() set messageAt after now was read
  if (messageUp && millis() - messageAt >= EXPORT_MSG_MS) closeMessage();
  delay(2);
}
