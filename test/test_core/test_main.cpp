#include <unity.h>

#include <cstring>
#include <vector>

#include "bouncer.h"
#include "gesture.h"
#include "hold_detector.h"
#include "layout.h"
#include "led_color.h"
#include "midi_export.h"
#include "mixer.h"
#include "pattern.h"
#include "presets.h"
#include "save_codec.h"
#include "seq_clock.h"
#include "touch_press.h"

void setUp() {}
void tearDown() {}

// ---------- hold detector (from OnAirCYD) ----------

void test_hold() {
  HoldDetector h;
  TEST_ASSERT_FALSE(h.update(true, 0));
  TEST_ASSERT_FALSE(h.update(true, 4999));
  TEST_ASSERT_TRUE(h.update(true, 5000));
  TEST_ASSERT_FALSE(h.update(true, 9000));  // only once per press
  TEST_ASSERT_FALSE(h.update(false, 9100));
  TEST_ASSERT_FALSE(h.update(true, 9200));
  TEST_ASSERT_FALSE(h.update(false, 12000));  // short press never fires
}

void test_hold_rollover() {
  HoldDetector h;
  h.update(true, 0xFFFFF000u);
  TEST_ASSERT_TRUE(h.update(true, 0xFFFFF000u + 5000));
}

// ---------- touch mapping + gestures ----------

static const TouchCal CAL{200, 3800, 200, 3800, false, false, false};

void test_map_touch() {
  Point p = mapTouch(200, 200, false, CAL);
  TEST_ASSERT_EQUAL(0, p.x); TEST_ASSERT_EQUAL(0, p.y);
  p = mapTouch(3800, 3800, false, CAL);
  TEST_ASSERT_EQUAL(319, p.x); TEST_ASSERT_EQUAL(239, p.y);
  p = mapTouch(100, 5000, false, CAL);  // clamped
  TEST_ASSERT_EQUAL(0, p.x); TEST_ASSERT_EQUAL(239, p.y);
  p = mapTouch(200, 200, true, CAL);    // flipped screen
  TEST_ASSERT_EQUAL(319, p.x); TEST_ASSERT_EQUAL(239, p.y);
}

void test_map_touch_swap_invert() {
  const TouchCal swap{200, 3800, 200, 3800, true, false, false};
  Point p = mapTouch(3800, 200, false, swap);  // raw y drives screen x
  TEST_ASSERT_EQUAL(0, p.x); TEST_ASSERT_EQUAL(239, p.y);
  const TouchCal inv{200, 3800, 200, 3800, false, true, false};
  p = mapTouch(200, 200, false, inv);
  TEST_ASSERT_EQUAL(319, p.x); TEST_ASSERT_EQUAL(0, p.y);
}

static const Point ICON{300, 220};
static const Point MIDDLE{100, 100};

void test_gesture_flip_tap_once() {
  TouchGesture g;
  TEST_ASSERT_TRUE(g.update(true, ICON, 0) == Gesture::FlipTap);
  for (uint32_t t = 20; t <= 10000; t += 20) {  // finger stays on the icon for 10 s
    TEST_ASSERT_TRUE(g.update(true, ICON, t) == Gesture::None);
  }
}

void test_gesture_hold_elsewhere() {
  TouchGesture g;
  TEST_ASSERT_TRUE(g.update(true, MIDDLE, 0) == Gesture::None);
  TEST_ASSERT_TRUE(g.update(true, MIDDLE, 4999) == Gesture::None);
  TEST_ASSERT_TRUE(g.update(true, MIDDLE, 5000) == Gesture::Hold);
  TEST_ASSERT_TRUE(g.update(true, MIDDLE, 6000) == Gesture::None);
}

void test_gesture_slide_onto_icon() {
  TouchGesture g;
  TEST_ASSERT_TRUE(g.update(true, MIDDLE, 0) == Gesture::None);
  TEST_ASSERT_TRUE(g.update(true, ICON, 20) == Gesture::None);
  TEST_ASSERT_TRUE(g.update(true, ICON, 40) == Gesture::None);
}

void test_gesture_bounce_no_double_flip() {
  TouchGesture g;
  TEST_ASSERT_TRUE(g.update(true, ICON, 0) == Gesture::FlipTap);
  TEST_ASSERT_TRUE(g.update(false, ICON, 100) == Gesture::None);
  TEST_ASSERT_TRUE(g.update(true, ICON, 150) == Gesture::None);   // 50 ms gap: same press
  TEST_ASSERT_TRUE(g.update(false, ICON, 200) == Gesture::None);
  TEST_ASSERT_TRUE(g.update(true, ICON, 350) == Gesture::FlipTap);  // 150 ms gap: new press
}

void test_gesture_hold_rollover() {
  TouchGesture g;
  g.update(true, MIDDLE, 0xFFFFFF00u);
  TEST_ASSERT_TRUE(g.update(true, MIDDLE, 0xFFFFFF00u + 5000) == Gesture::Hold);
}

// ---------- bouncer ----------

void test_bounce_corner() {
  Bouncer b(320, 240, 110, 2, 208, 128);
  TEST_ASSERT_TRUE(b.step() == Hit::Corner);
  TEST_ASSERT_EQUAL(210, b.x());
  TEST_ASSERT_EQUAL(130, b.y());
}

void test_bounce_wall() {
  Bouncer b(320, 240, 110, 2, 208, 50);
  TEST_ASSERT_TRUE(b.step() == Hit::Wall);
  TEST_ASSERT_EQUAL(210, b.x());
  TEST_ASSERT_TRUE(b.step() == Hit::None);
  TEST_ASSERT_EQUAL(208, b.x());
}

void test_bounce_stays_inside() {
  Bouncer b(320, 240, 110, 2, 0, 0);
  for (int i = 0; i < 10000; ++i) {
    b.step();
    TEST_ASSERT_TRUE(b.x() >= 0 && b.x() <= 210);
    TEST_ASSERT_TRUE(b.y() >= 0 && b.y() <= 130);
  }
}

// ---------- beat pattern ----------

void test_beat_toggle() {
  Beat b = emptyBeat();
  toggleStep(b, 2, 9);
  TEST_ASSERT_TRUE(stepOn(b, 2, 9));
  TEST_ASSERT_EQUAL_HEX16(1u << 9, b.steps[2]);
  TEST_ASSERT_EQUAL_HEX16(0, b.steps[0]);
  TEST_ASSERT_EQUAL_HEX16(0, b.steps[1]);
  TEST_ASSERT_EQUAL_HEX16(0, b.steps[3]);
  toggleStep(b, 2, 9);
  TEST_ASSERT_FALSE(stepOn(b, 2, 9));
  TEST_ASSERT_EQUAL_HEX16(0, b.steps[2]);
}

void test_beat_mute() {
  Beat b = emptyBeat();
  TEST_ASSERT_FALSE(isMuted(b, 1));
  toggleMute(b, 1);
  TEST_ASSERT_TRUE(isMuted(b, 1));
  TEST_ASSERT_FALSE(isMuted(b, 0));
  TEST_ASSERT_FALSE(isMuted(b, 2));
  toggleMute(b, 1);
  TEST_ASSERT_FALSE(isMuted(b, 1));
}

void test_clear_keeps_settings() {
  Beat b = emptyBeat();
  b.bpm = 140;
  b.swing = Swing::Heavy;
  b.sound[3] = 1;
  toggleMute(b, 0);
  toggleStep(b, 0, 0);
  toggleStep(b, 3, 15);
  TEST_ASSERT_FALSE(isEmpty(b));
  clearSteps(b);
  TEST_ASSERT_TRUE(isEmpty(b));
  TEST_ASSERT_EQUAL_UINT16(140, b.bpm);
  TEST_ASSERT_TRUE(b.swing == Swing::Heavy);
  TEST_ASSERT_EQUAL_UINT8(1, b.sound[3]);
  TEST_ASSERT_TRUE(isMuted(b, 0));
}

void test_empty_beat_defaults() {
  const Beat b = emptyBeat();
  TEST_ASSERT_TRUE(isEmpty(b));
  TEST_ASSERT_EQUAL_UINT16(BPM_DEFAULT, b.bpm);
  TEST_ASSERT_TRUE(b.swing == Swing::Off);
  TEST_ASSERT_EQUAL_UINT8(0, b.mutedMask);
  for (int r = 0; r < ROWS; ++r) TEST_ASSERT_EQUAL_UINT8(0, b.sound[r]);
}

void test_clamp_bpm() {
  TEST_ASSERT_EQUAL_UINT16(60, clampBpm(59));
  TEST_ASSERT_EQUAL_UINT16(180, clampBpm(181));
  TEST_ASSERT_EQUAL_UINT16(120, clampBpm(120));
  TEST_ASSERT_EQUAL_UINT16(60, clampBpm(-5));
  TEST_ASSERT_EQUAL_UINT16(180, clampBpm(100000));
}

void test_page_mapping() {
  TEST_ASSERT_EQUAL_INT(0, stepFor(0, 0));
  TEST_ASSERT_EQUAL_INT(7, stepFor(0, 7));
  TEST_ASSERT_EQUAL_INT(8, stepFor(1, 0));
  TEST_ASSERT_EQUAL_INT(15, stepFor(1, 7));
  TEST_ASSERT_EQUAL_INT(0, pageOf(0));
  TEST_ASSERT_EQUAL_INT(0, pageOf(7));
  TEST_ASSERT_EQUAL_INT(1, pageOf(8));
  TEST_ASSERT_EQUAL_INT(1, pageOf(15));
}

void test_presets_valid() {
  const char* names[] = {"Hip-Hop", "House", "Trap", "Rock"};
  TEST_ASSERT_EQUAL_INT(4, PRESET_COUNT);
  for (int i = 0; i < PRESET_COUNT; ++i) {
    TEST_ASSERT_EQUAL_STRING(names[i], presetName(i));
    const Beat b = presetBeat(i);
    TEST_ASSERT_FALSE(isEmpty(b));
    TEST_ASSERT_TRUE(b.bpm >= BPM_MIN && b.bpm <= BPM_MAX);
    TEST_ASSERT_NOT_EQUAL(0, b.steps[0]);  // kick row
    TEST_ASSERT_EQUAL_UINT8(0, b.mutedMask);
    for (int r = 0; r < ROWS; ++r) TEST_ASSERT_TRUE(b.sound[r] < SOUND_ALTS);
  }
}

// ---------- sequencer clock ----------

// Ticks until a step starts; returns the sample index (0 = first tick) or -1 if none by maxSamples.
static long ticksUntilStep(SeqClock& c, int wantStep, long& sample, long maxSamples) {
  for (; sample < maxSamples; ++sample) {
    if (c.tick() == wantStep) return sample++;
  }
  return -1;
}

void test_clock_first_step_immediate() {
  SeqClock c(22050);
  c.setTempo(120, Swing::Off);
  c.start();
  TEST_ASSERT_TRUE(c.running());
  TEST_ASSERT_EQUAL_INT(0, c.tick());
  TEST_ASSERT_EQUAL_INT(-1, c.tick());
}

void test_clock_off_timing() {
  SeqClock c(22050);
  c.setTempo(120, Swing::Off);
  c.start();
  long s = 0;
  TEST_ASSERT_EQUAL(0, ticksUntilStep(c, 0, s, 10));
  TEST_ASSERT_EQUAL(2757, ticksUntilStep(c, 1, s, 100000));
  TEST_ASSERT_EQUAL(5513, ticksUntilStep(c, 2, s, 100000));
  TEST_ASSERT_EQUAL(44100, ticksUntilStep(c, 0, s, 100000));
}

void test_clock_swing_light() {
  SeqClock c(22050);
  c.setTempo(120, Swing::Light);
  c.start();
  long s = 0;
  ticksUntilStep(c, 0, s, 10);
  TEST_ASSERT_EQUAL(3032, ticksUntilStep(c, 1, s, 100000));
  TEST_ASSERT_EQUAL(5513, ticksUntilStep(c, 2, s, 100000));
}

void test_clock_swing_heavy() {
  SeqClock c(22050);
  c.setTempo(120, Swing::Heavy);
  c.start();
  long s = 0;
  ticksUntilStep(c, 0, s, 10);
  TEST_ASSERT_EQUAL(3418, ticksUntilStep(c, 1, s, 100000));
  TEST_ASSERT_EQUAL(5513, ticksUntilStep(c, 2, s, 100000));
}

void test_clock_no_drift() {
  SeqClock c(22050);
  c.setTempo(120, Swing::Off);
  c.start();
  long s = 0;
  ticksUntilStep(c, 0, s, 10);  // bar 1
  long at = -1;
  for (int bar = 2; bar <= 11; ++bar) at = ticksUntilStep(c, 0, s, 1000000);
  TEST_ASSERT_EQUAL(441000, at);
}

void test_clock_bpm_change_no_skip() {
  SeqClock c(22050);
  c.setTempo(120, Swing::Off);
  c.start();
  int expect = 0, count = 0;
  uint16_t bpm = 60;
  int dir = 7;
  for (long s = 0; s < 200000; ++s) {
    if (s % 1000 == 0) {
      c.setTempo(bpm, (s / 1000) % 3 == 0 ? Swing::Heavy : Swing::Off);
      int next = bpm + dir;
      if (next > 180 || next < 60) dir = -dir;
      bpm = clampBpm(bpm + dir);
    }
    const int step = c.tick();
    if (step >= 0) {
      TEST_ASSERT_EQUAL_INT(expect, step);
      expect = (expect + 1) % STEPS;
      ++count;
    }
  }
  TEST_ASSERT_TRUE(count > 50);
}

void test_clock_tempo_keeps_position() {
  SeqClock c(22050);
  c.setTempo(120, Swing::Off);
  c.start();
  long s = 0;
  TEST_ASSERT_TRUE(ticksUntilStep(c, 5, s, 100000) > 0);
  TEST_ASSERT_EQUAL_INT(5, c.currentStep());
  c.setTempo(90, Swing::Off);
  int next = -1;
  for (int i = 0; i < 100000 && next < 0; ++i) next = c.tick();
  TEST_ASSERT_EQUAL_INT(6, next);
}

void test_clock_stop_resets() {
  SeqClock c(22050);
  c.setTempo(120, Swing::Off);
  c.start();
  long s = 0;
  ticksUntilStep(c, 3, s, 100000);
  c.stop();
  TEST_ASSERT_FALSE(c.running());
  TEST_ASSERT_EQUAL_INT(0, c.currentStep());
  for (int i = 0; i < 10000; ++i) TEST_ASSERT_EQUAL_INT(-1, c.tick());
  c.start();
  TEST_ASSERT_EQUAL_INT(0, c.tick());
}

// ---------- mixer ----------

static const int8_t SHORT3[] = {10, 20, 30};
static const int8_t MAXS[] = {127, 127};
static const int8_t MINS[] = {-128, -128};

void test_mixer_silent() {
  Mixer m;
  m.setVolume(3);
  for (int i = 0; i < 10; ++i) TEST_ASSERT_EQUAL_INT16(0, m.next());
}

void test_mixer_plays_then_stops() {
  Mixer m;
  m.setVolume(3);
  m.trigger(0, Sample{SHORT3, 3});
  TEST_ASSERT_EQUAL_INT16(2560, m.next());
  TEST_ASSERT_EQUAL_INT16(5120, m.next());
  TEST_ASSERT_EQUAL_INT16(7680, m.next());
  TEST_ASSERT_EQUAL_INT16(0, m.next());
  TEST_ASSERT_EQUAL_INT16(0, m.next());
}

void test_mixer_sums_voices() {
  Mixer m;
  m.setVolume(3);
  m.trigger(0, Sample{SHORT3, 3});
  m.trigger(2, Sample{SHORT3, 3});
  TEST_ASSERT_EQUAL_INT16(5120, m.next());
  TEST_ASSERT_EQUAL_INT16(10240, m.next());
}

void test_mixer_clips() {
  Mixer m;
  m.setVolume(3);
  for (int v = 0; v < 4; ++v) m.trigger(v, Sample{MAXS, 2});
  TEST_ASSERT_EQUAL_INT16(32767, m.next());
  for (int v = 0; v < 4; ++v) m.trigger(v, Sample{MINS, 2});
  TEST_ASSERT_EQUAL_INT16(-32768, m.next());
}

void test_mixer_volume_levels() {
  Mixer m;
  m.trigger(0, Sample{SHORT3, 3});
  m.setVolume(0);
  TEST_ASSERT_EQUAL_INT16(0, m.next());  // mute
  m.setVolume(1);
  TEST_ASSERT_EQUAL_INT16(20 * 96, m.next());
  m.setVolume(2);
  TEST_ASSERT_EQUAL_INT16(30 * 160, m.next());
  m.setVolume(9);  // out of range -> clamped to 3
  m.trigger(0, Sample{SHORT3, 3});
  TEST_ASSERT_EQUAL_INT16(2560, m.next());
}

void test_mixer_retrigger_restarts() {
  Mixer m;
  m.setVolume(3);
  m.trigger(1, Sample{SHORT3, 3});
  m.next();
  m.next();
  m.trigger(1, Sample{SHORT3, 3});
  TEST_ASSERT_EQUAL_INT16(2560, m.next());  // back at sample 0, not summed with the old one
  m.trigger(1, Sample{nullptr, 0});         // empty sample = silence
  TEST_ASSERT_EQUAL_INT16(0, m.next());
  m.trigger(7, Sample{SHORT3, 3});          // bad voice index is ignored
  TEST_ASSERT_EQUAL_INT16(0, m.next());
}

// ---------- save codec ----------

void test_save_defaults() {
  const SaveData d = defaultSave();
  const Beat hiphop = presetBeat(0);
  TEST_ASSERT_EQUAL_MEMORY(hiphop.steps, d.slots[0].steps, sizeof(hiphop.steps));
  TEST_ASSERT_EQUAL_UINT16(hiphop.bpm, d.slots[0].bpm);
  TEST_ASSERT_TRUE(isEmpty(d.slots[1]));
  TEST_ASSERT_TRUE(isEmpty(d.slots[2]));
  TEST_ASSERT_EQUAL_UINT8(0, d.settings.currentSlot);
  TEST_ASSERT_EQUAL_UINT8(2, d.settings.volume);
  TEST_ASSERT_TRUE(d.settings.led);
  TEST_ASSERT_FALSE(d.settings.flipped);
}

static SaveData sampleSave() {
  SaveData d = defaultSave();
  d.slots[1] = presetBeat(2);
  toggleMute(d.slots[1], 3);
  d.slots[1].sound[0] = 1;
  d.slots[2] = emptyBeat();
  toggleStep(d.slots[2], 3, 15);
  d.slots[2].bpm = 177;
  d.slots[2].swing = Swing::Heavy;
  d.settings = Settings{2, 3, false, true};
  return d;
}

static void assertBeatEq(const Beat& a, const Beat& b) {
  TEST_ASSERT_EQUAL_MEMORY(a.steps, b.steps, sizeof(a.steps));
  TEST_ASSERT_EQUAL_UINT8(a.mutedMask, b.mutedMask);
  TEST_ASSERT_EQUAL_MEMORY(a.sound, b.sound, sizeof(a.sound));
  TEST_ASSERT_EQUAL_UINT16(a.bpm, b.bpm);
  TEST_ASSERT_TRUE(a.swing == b.swing);
}

void test_save_round_trip() {
  const SaveData in = sampleSave();
  uint8_t buf[SAVE_BYTES];
  TEST_ASSERT_EQUAL(SAVE_BYTES, packSave(in, buf, sizeof(buf)));
  TEST_ASSERT_EQUAL_UINT8(SAVE_VERSION, buf[0]);
  SaveData out{};
  TEST_ASSERT_TRUE(unpackSave(buf, SAVE_BYTES, out));
  for (int i = 0; i < SLOTS; ++i) assertBeatEq(in.slots[i], out.slots[i]);
  TEST_ASSERT_EQUAL_UINT8(2, out.settings.currentSlot);
  TEST_ASSERT_EQUAL_UINT8(3, out.settings.volume);
  TEST_ASSERT_FALSE(out.settings.led);
  TEST_ASSERT_TRUE(out.settings.flipped);
}

void test_pack_cap_too_small() {
  uint8_t buf[SAVE_BYTES];
  TEST_ASSERT_EQUAL(0, packSave(defaultSave(), buf, SAVE_BYTES - 1));
}

void test_unpack_rejects_bad_version() {
  uint8_t buf[SAVE_BYTES];
  packSave(sampleSave(), buf, sizeof(buf));
  buf[0] = SAVE_VERSION + 1;
  SaveData out = defaultSave();
  TEST_ASSERT_FALSE(unpackSave(buf, SAVE_BYTES, out));
  buf[0] = 0;
  TEST_ASSERT_FALSE(unpackSave(buf, SAVE_BYTES, out));
}

void test_unpack_rejects_short() {
  uint8_t buf[SAVE_BYTES];
  packSave(sampleSave(), buf, sizeof(buf));
  SaveData out = defaultSave();
  TEST_ASSERT_FALSE(unpackSave(buf, SAVE_BYTES - 1, out));
  TEST_ASSERT_FALSE(unpackSave(buf, 0, out));
  TEST_ASSERT_FALSE(unpackSave(nullptr, SAVE_BYTES, out));
}

void test_unpack_clamps_values() {
  uint8_t buf[SAVE_BYTES];
  memset(buf, 0xFF, sizeof(buf));  // every field garbage: BPM 65535, swing 255, sound 255, ...
  buf[0] = SAVE_VERSION;
  SaveData out{};
  TEST_ASSERT_TRUE(unpackSave(buf, SAVE_BYTES, out));
  for (int i = 0; i < SLOTS; ++i) {
    TEST_ASSERT_EQUAL_UINT16(180, out.slots[i].bpm);
    TEST_ASSERT_TRUE(out.slots[i].swing == Swing::Off);
    TEST_ASSERT_EQUAL_UINT8(0x0F, out.slots[i].mutedMask);
    for (int r = 0; r < ROWS; ++r) TEST_ASSERT_EQUAL_UINT8(0, out.slots[i].sound[r]);
  }
  TEST_ASSERT_EQUAL_UINT8(0, out.settings.currentSlot);
  TEST_ASSERT_EQUAL_UINT8(2, out.settings.volume);

  // The plan's case: BPM 999, slot 7, volume 9 -> 180, 0, 2. BPM 10 -> 60.
  SaveData d = sampleSave();
  d.slots[0].bpm = 999;
  d.slots[1].bpm = 10;
  d.settings.currentSlot = 7;
  d.settings.volume = 9;
  packSave(d, buf, sizeof(buf));
  TEST_ASSERT_TRUE(unpackSave(buf, SAVE_BYTES, out));
  TEST_ASSERT_EQUAL_UINT16(180, out.slots[0].bpm);
  TEST_ASSERT_EQUAL_UINT16(60, out.slots[1].bpm);
  TEST_ASSERT_EQUAL_UINT8(0, out.settings.currentSlot);
  TEST_ASSERT_EQUAL_UINT8(2, out.settings.volume);
}

void test_debounce_waits_for_last_change() {
  SaveDebouncer d(3000);
  TEST_ASSERT_FALSE(d.due(0));
  d.markDirty(1000);
  TEST_ASSERT_FALSE(d.due(3000));
  d.markDirty(3500);  // another edit pushes the save back
  TEST_ASSERT_FALSE(d.due(4000));
  TEST_ASSERT_FALSE(d.due(6499));
  TEST_ASSERT_TRUE(d.due(6500));
}

void test_debounce_fires_once() {
  SaveDebouncer d(3000);
  d.markDirty(0);
  TEST_ASSERT_TRUE(d.due(3000));
  TEST_ASSERT_FALSE(d.due(3001));
  TEST_ASSERT_FALSE(d.due(100000));
}

void test_debounce_rollover() {
  SaveDebouncer d(3000);
  d.markDirty(0xFFFFFC00u);               // 1024 ms before millis() wraps
  TEST_ASSERT_FALSE(d.due(0xFFFFFFFFu));  // 1023 ms later
  TEST_ASSERT_FALSE(d.due(0x00000700u));  // 2816 ms later (after the wrap)
  TEST_ASSERT_TRUE(d.due(0x00000800u));   // 3072 ms later
}

// ---------- touch presses ----------

static const Point TP{100, 100};

void test_press_down_once() {
  PressTracker t(100);
  TEST_ASSERT_TRUE(t.update(true, TP, 0) == PressEvent::Down);
  TEST_ASSERT_EQUAL_INT(100, t.downAt().x);
  for (uint32_t ms = 5; ms <= 500; ms += 5) TEST_ASSERT_TRUE(t.update(true, Point{110, 90}, ms) == PressEvent::None);
  TEST_ASSERT_TRUE(t.held());
  TEST_ASSERT_EQUAL_INT(100, t.downAt().x);  // where the press started
  TEST_ASSERT_TRUE(t.update(false, TP, 550) == PressEvent::None);
  TEST_ASSERT_TRUE(t.update(false, TP, 600) == PressEvent::Up);
  TEST_ASSERT_FALSE(t.held());
  TEST_ASSERT_TRUE(t.update(false, TP, 700) == PressEvent::None);
}

void test_press_bounce_single_down() {
  PressTracker t(100);
  int downs = 0, ups = 0;
  auto feed = [&](bool pressed, uint32_t ms) {
    const PressEvent e = t.update(pressed, TP, ms);
    if (e == PressEvent::Down) ++downs;
    if (e == PressEvent::Up) ++ups;
  };
  for (uint32_t ms = 0; ms < 50; ms += 5) feed(true, ms);
  for (uint32_t ms = 50; ms < 80; ms += 5) feed(false, ms);  // contact drops 30 ms
  for (uint32_t ms = 80; ms < 150; ms += 5) feed(true, ms);
  TEST_ASSERT_EQUAL_INT(1, downs);
  TEST_ASSERT_EQUAL_INT(0, ups);
  for (uint32_t ms = 150; ms < 245; ms += 5) feed(false, ms);  // last contact 145: 99 ms gap
  TEST_ASSERT_EQUAL_INT(0, ups);
  feed(false, 245);  // 100 ms gap
  TEST_ASSERT_EQUAL_INT(1, ups);
  TEST_ASSERT_EQUAL_INT(1, downs);
}

void test_repeater_timing() {
  Repeater r(400, 80);
  std::vector<uint32_t> fired;
  for (uint32_t ms = 0; ms <= 600; ++ms)
    if (r.update(true, ms)) fired.push_back(ms);
  TEST_ASSERT_EQUAL(4, fired.size());
  TEST_ASSERT_EQUAL_UINT32(0, fired[0]);
  TEST_ASSERT_EQUAL_UINT32(400, fired[1]);
  TEST_ASSERT_EQUAL_UINT32(480, fired[2]);
  TEST_ASSERT_EQUAL_UINT32(560, fired[3]);
  TEST_ASSERT_FALSE(r.update(false, 640));  // released: stops
  TEST_ASSERT_FALSE(r.update(false, 720));
  TEST_ASSERT_TRUE(r.update(true, 800));    // a new press fires at once
  TEST_ASSERT_FALSE(r.update(true, 1199));
  TEST_ASSERT_TRUE(r.update(true, 1200));
}

// ---------- screen layout ----------

static Point center(const Rect& r) { return Point{r.x + r.w / 2, r.y + r.h / 2}; }

void test_hit_cell_centers() {
  for (int row = 0; row < ROWS; ++row)
    for (int col = 0; col < PAGE_STEPS; ++col) {
      const MainHit h = hitMain(center(cellRect(row, col)));
      TEST_ASSERT_TRUE(h.target == MainTarget::Cell);
      TEST_ASSERT_EQUAL_INT(row, h.row);
      TEST_ASSERT_EQUAL_INT(col, h.col);
    }
  for (int row = 0; row < ROWS; ++row) {
    const MainHit h = hitMain(center(rowLabelRect(row)));
    TEST_ASSERT_TRUE(h.target == MainTarget::RowLabel);
    TEST_ASSERT_EQUAL_INT(row, h.row);
  }
}

void test_cells_inside_screen_and_big_enough() {
  for (int row = 0; row < ROWS; ++row)
    for (int col = 0; col < PAGE_STEPS; ++col) {
      const Rect r = cellRect(row, col);
      TEST_ASSERT_TRUE(r.x >= 36 && r.x + r.w <= 320);
      TEST_ASSERT_TRUE(r.y >= 30 && r.y + r.h <= 240);
      TEST_ASSERT_TRUE(r.w >= 30 && r.h >= 30);
    }
}

void test_hit_gap_is_none() {
  const Rect a = cellRect(0, 0), b = cellRect(0, 1), c = cellRect(1, 0), d = cellRect(0, 4), e = cellRect(0, 3);
  TEST_ASSERT_TRUE(hitMain(Point{a.x + a.w, a.y + 10}).target == MainTarget::None);      // between cols 0 and 1
  TEST_ASSERT_TRUE(b.x > a.x + a.w);
  TEST_ASSERT_TRUE(hitMain(Point{a.x + 10, a.y + a.h}).target == MainTarget::None);      // between rows 0 and 1
  TEST_ASSERT_TRUE(c.y > a.y + a.h);
  TEST_ASSERT_TRUE(hitMain(Point{e.x + e.w + 2, e.y + 10}).target == MainTarget::None);  // wider beat gap
  TEST_ASSERT_TRUE(d.x - (e.x + e.w) > b.x - (a.x + a.w));
}

void test_hit_edges() {
  const Point pts[] = {{0, 0}, {319, 0}, {0, 239}, {319, 239}, {-5, -5}, {400, 400}, {160, 31}};
  for (const Point& p : pts) {
    const MainHit h = hitMain(p);
    if (h.target == MainTarget::Cell) {
      TEST_ASSERT_TRUE(h.row >= 0 && h.row < ROWS && h.col >= 0 && h.col < PAGE_STEPS);
    }
  }
  TEST_ASSERT_TRUE(hitMain(Point{-5, -5}).target == MainTarget::None);
  TEST_ASSERT_TRUE(hitMain(Point{400, 400}).target == MainTarget::None);
  // Corner cells reach their outer edge pixels.
  const Rect last = cellRect(ROWS - 1, PAGE_STEPS - 1);
  const MainHit h = hitMain(Point{last.x + last.w - 1, last.y + last.h - 1});
  TEST_ASSERT_TRUE(h.target == MainTarget::Cell);
  TEST_ASSERT_EQUAL_INT(ROWS - 1, h.row);
  TEST_ASSERT_EQUAL_INT(PAGE_STEPS - 1, h.col);
}

void test_hit_buttons() {
  const MainTarget ts[] = {MainTarget::Play,  MainTarget::BpmDown, MainTarget::BpmUp,
                           MainTarget::Page1, MainTarget::Page2,   MainTarget::Menu};
  for (MainTarget t : ts) {
    const Rect r = mainButtonRect(t);
    TEST_ASSERT_TRUE(r.w >= 30 && r.h >= 24);
    TEST_ASSERT_TRUE(hitMain(center(r)).target == t);
  }
}

static void checkMenu(MenuTarget t, int index) {
  const Rect r = menuButtonRect(t, index);
  TEST_ASSERT_TRUE(r.h >= 34);
  TEST_ASSERT_TRUE(r.x >= 0 && r.y >= 0 && r.x + r.w <= 320 && r.y + r.h <= 240);
  const MenuHit h = hitMenu(center(r), false);
  TEST_ASSERT_TRUE(h.target == t);
  TEST_ASSERT_EQUAL_INT(index, h.index);
}

void test_menu_hits() {
  checkMenu(MenuTarget::Back, 0);
  for (int i = 0; i < 4; ++i) checkMenu(MenuTarget::Preset, i);
  for (int i = 0; i < 3; ++i) checkMenu(MenuTarget::Slot, i);
  for (int i = 0; i < 3; ++i) checkMenu(MenuTarget::Swing, i);
  for (int i = 0; i < 4; ++i) checkMenu(MenuTarget::Volume, i);
  checkMenu(MenuTarget::Led, 0);
  checkMenu(MenuTarget::Flip, 0);
  checkMenu(MenuTarget::Clear, 0);
  checkMenu(MenuTarget::Export, 0);
  TEST_ASSERT_TRUE(hitMenu(Point{-1, -1}, false).target == MenuTarget::None);
  // With the confirm dialog open, only Yes / No respond.
  const Rect yes = menuButtonRect(MenuTarget::ConfirmYes, 0), no = menuButtonRect(MenuTarget::ConfirmNo, 0);
  TEST_ASSERT_TRUE(yes.h >= 34 && no.h >= 34);
  TEST_ASSERT_TRUE(hitMenu(center(yes), true).target == MenuTarget::ConfirmYes);
  TEST_ASSERT_TRUE(hitMenu(center(no), true).target == MenuTarget::ConfirmNo);
  TEST_ASSERT_TRUE(hitMenu(center(menuButtonRect(MenuTarget::Back, 0)), true).target == MenuTarget::None);
  TEST_ASSERT_TRUE(hitMenu(center(menuButtonRect(MenuTarget::Clear, 0)), true).target == MenuTarget::None);
  TEST_ASSERT_TRUE(hitMenu(center(menuButtonRect(MenuTarget::Export, 0)), true).target == MenuTarget::None);
  // And without it, Yes / No don't exist.
  TEST_ASSERT_TRUE(hitMenu(center(yes), false).target != MenuTarget::ConfirmYes);
}

// Every menu button on screen, none overlapping; preset buttons wide enough for "Hip-Hop" (60 px at 15 px).
void test_menu_layout_fits() {
  struct Item { MenuTarget t; int n; };
  const Item items[] = {{MenuTarget::Back, 1},   {MenuTarget::Preset, 4}, {MenuTarget::Slot, 3},
                        {MenuTarget::Swing, 3},  {MenuTarget::Volume, 4}, {MenuTarget::Led, 1},
                        {MenuTarget::Flip, 1},   {MenuTarget::Clear, 1},   {MenuTarget::Export, 1}};
  Rect all[20];
  int count = 0;
  for (const Item& it : items)
    for (int i = 0; i < it.n; ++i) {
      const Rect r = menuButtonRect(it.t, i);
      TEST_ASSERT_TRUE(r.x >= 0 && r.y >= 0 && r.x + r.w <= 320 && r.y + r.h <= 240);
      TEST_ASSERT_TRUE(r.h >= 34);
      all[count++] = r;
    }
  for (int a = 0; a < count; ++a)
    for (int b = a + 1; b < count; ++b) {
      const bool apart = all[a].x + all[a].w <= all[b].x || all[b].x + all[b].w <= all[a].x ||
                         all[a].y + all[a].h <= all[b].y || all[b].y + all[b].h <= all[a].y;
      TEST_ASSERT_TRUE_MESSAGE(apart, "menu buttons overlap");
    }
  for (int i = 0; i < 4; ++i) TEST_ASSERT_TRUE(menuButtonRect(MenuTarget::Preset, i).w >= 70);
}

// ---------- LED + row colors ----------

void test_led_none() { TEST_ASSERT_EQUAL_HEX32(0, ledColorFor(0)); }

void test_led_single_row() {
  TEST_ASSERT_EQUAL_HEX32(0xD85A30, ledColorFor(1u << 0));
  TEST_ASSERT_EQUAL_HEX32(0x1D9E75, ledColorFor(1u << 1));
  TEST_ASSERT_EQUAL_HEX32(0xEF9F27, ledColorFor(1u << 2));
  TEST_ASSERT_EQUAL_HEX32(0xD4537E, ledColorFor(1u << 3));
  for (int r = 0; r < ROWS; ++r) TEST_ASSERT_EQUAL_HEX32(rowColorRgb(r), ledColorFor(1u << r));
}

void test_led_mix() {
  // kick + snare: per-channel average of D85A30 and 1D9E75
  const uint32_t want = (((0xD8 + 0x1D) / 2) << 16) | (((0x5A + 0x9E) / 2) << 8) | ((0x30 + 0x75) / 2);
  TEST_ASSERT_EQUAL_HEX32(want, ledColorFor(0b0011));
  TEST_ASSERT_EQUAL_HEX32(ledColorFor(0b1111), ledColorFor(0xFF));  // bits above the 4 rows ignored
}

void test_row_colors_distinct() {
  for (int a = 0; a < ROWS; ++a)
    for (int b = a + 1; b < ROWS; ++b) {
      TEST_ASSERT_NOT_EQUAL(rowColorRgb(a), rowColorRgb(b));
      TEST_ASSERT_NOT_EQUAL(rowColor565(a), rowColor565(b));
    }
  TEST_ASSERT_EQUAL_HEX16(((0xD8 & 0xF8) << 8) | ((0x5A & 0xFC) << 3) | (0x30 >> 3), rowColor565(0));
}

// ---------- MIDI export (Task 17) ----------

struct MidiEv {
  uint32_t tick;
  uint8_t status, d1, d2;  // meta: status 0xFF, d1 = type, d2 = first data byte (or 0)
};

static uint32_t be32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }

static uint32_t readVlq(const uint8_t* b, size_t& i) {
  uint32_t v = 0;
  for (;;) {
    const uint8_t c = b[i++];
    v = (v << 7) | (c & 0x7F);
    if (!(c & 0x80)) return v;
  }
}

// Checks the MThd / MTrk chunks and returns the track's events with absolute ticks. Meta data bytes for
// tempo / time signature are copied into tempo[] / timeSig[] when given.
static std::vector<MidiEv> parseMidi(const uint8_t* b, size_t len, uint8_t* tempo = nullptr, uint8_t* timeSig = nullptr) {
  std::vector<MidiEv> evs;
  TEST_ASSERT_TRUE(len >= 22);
  TEST_ASSERT_EQUAL_MEMORY("MThd", b, 4);
  TEST_ASSERT_EQUAL_MEMORY("MTrk", b + 14, 4);
  TEST_ASSERT_EQUAL_UINT32(len - 22, be32(b + 18));
  size_t i = 22;
  uint32_t tick = 0;
  while (i < len) {
    tick += readVlq(b, i);
    const uint8_t st = b[i++];
    TEST_ASSERT_TRUE_MESSAGE(st & 0x80, "running status not expected");
    if (st == 0xFF) {
      const uint8_t type = b[i++];
      size_t n = readVlq(b, i);
      if (type == 0x51 && tempo) memcpy(tempo, b + i, 3);
      if (type == 0x58 && timeSig) memcpy(timeSig, b + i, 4);
      evs.push_back(MidiEv{tick, 0xFF, type, uint8_t(n ? b[i] : 0)});
      i += n;
    } else {
      evs.push_back(MidiEv{tick, st, b[i], b[i + 1]});
      i += 2;
    }
  }
  TEST_ASSERT_EQUAL_size_t(len, i);
  return evs;
}

static std::vector<MidiEv> notesOf(const std::vector<MidiEv>& evs) {
  std::vector<MidiEv> out;
  for (const MidiEv& e : evs)
    if (e.status != 0xFF) out.push_back(e);
  return out;
}

static void checkEndOfTrack(const std::vector<MidiEv>& evs) {
  TEST_ASSERT_TRUE(!evs.empty());
  const MidiEv& last = evs.back();
  TEST_ASSERT_EQUAL_HEX8(0xFF, last.status);
  TEST_ASSERT_EQUAL_HEX8(0x2F, last.d1);
  TEST_ASSERT_EQUAL_UINT32(1920, last.tick);
}

void test_midi_step_ticks() {
  TEST_ASSERT_EQUAL_UINT32(0, midiStepTick(0, Swing::Off));
  TEST_ASSERT_EQUAL_UINT32(120, midiStepTick(1, Swing::Off));
  TEST_ASSERT_EQUAL_UINT32(132, midiStepTick(1, Swing::Light));
  TEST_ASSERT_EQUAL_UINT32(149, midiStepTick(1, Swing::Heavy));
  TEST_ASSERT_EQUAL_UINT32(240, midiStepTick(2, Swing::Heavy));
  TEST_ASSERT_EQUAL_UINT32(1800, midiStepTick(15, Swing::Off));
  TEST_ASSERT_EQUAL_UINT32(1829, midiStepTick(15, Swing::Heavy));
}

void test_midi_header() {
  Beat b = emptyBeat();
  toggleStep(b, 0, 0);
  uint8_t buf[MIDI_MAX_BYTES];
  const size_t n = buildMidi(b, buf, sizeof(buf));
  TEST_ASSERT_TRUE(n > 22);
  const uint8_t head[14] = {0x4D, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 0, 0, 1, 0x01, 0xE0};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(head, buf, 14);
  TEST_ASSERT_EQUAL_MEMORY("MTrk", buf + 14, 4);
  TEST_ASSERT_EQUAL_UINT32(n - 22, be32(buf + 18));
}

void test_midi_tempo() {
  Beat b = emptyBeat();
  uint8_t buf[MIDI_MAX_BYTES], tempo[3] = {0}, ts[4] = {0};
  std::vector<MidiEv> evs = parseMidi(buf, buildMidi(b, buf, sizeof(buf)), tempo, ts);
  const uint8_t t120[3] = {0x07, 0xA1, 0x20};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(t120, tempo, 3);
  const uint8_t sig[4] = {4, 2, 0x18, 8};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(sig, ts, 4);
  bool sawSig = false;
  for (const MidiEv& e : evs)
    if (e.status == 0xFF && e.d1 == 0x58) sawSig = e.tick == 0;
  TEST_ASSERT_TRUE(sawSig);
  b.bpm = 90;
  parseMidi(buf, buildMidi(b, buf, sizeof(buf)), tempo);
  const uint8_t t90[3] = {0x0A, 0x2C, 0x2B};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(t90, tempo, 3);
}

void test_midi_notes() {
  Beat b = emptyBeat();
  toggleStep(b, 0, 0);  // kick, step 1
  toggleStep(b, 3, 4);  // clap, step 5
  uint8_t buf[MIDI_MAX_BYTES];
  const std::vector<MidiEv> evs = parseMidi(buf, buildMidi(b, buf, sizeof(buf)));
  const std::vector<MidiEv> notes = notesOf(evs);
  const MidiEv want[4] = {{0, 0x99, 36, 100}, {60, 0x89, 36, 0}, {480, 0x99, 39, 100}, {540, 0x89, 39, 0}};
  TEST_ASSERT_EQUAL_size_t(4, notes.size());
  for (int k = 0; k < 4; ++k) {
    TEST_ASSERT_EQUAL_UINT32(want[k].tick, notes[k].tick);
    TEST_ASSERT_EQUAL_HEX8(want[k].status, notes[k].status);
    TEST_ASSERT_EQUAL_UINT8(want[k].d1, notes[k].d1);
    TEST_ASSERT_EQUAL_UINT8(want[k].d2, notes[k].d2);
  }
  checkEndOfTrack(evs);
}

void test_midi_muted_rows_skipped() {
  Beat b = emptyBeat();
  toggleStep(b, 0, 0);
  toggleStep(b, 3, 4);
  toggleMute(b, 0);
  uint8_t buf[MIDI_MAX_BYTES];
  const std::vector<MidiEv> notes = notesOf(parseMidi(buf, buildMidi(b, buf, sizeof(buf))));
  TEST_ASSERT_EQUAL_size_t(2, notes.size());
  for (const MidiEv& e : notes) TEST_ASSERT_TRUE(e.d1 != 36);
}

void test_midi_swing_applied() {
  Beat b = emptyBeat();
  b.swing = Swing::Heavy;
  for (int s = 0; s < 4; ++s) toggleStep(b, 2, s);
  uint8_t buf[MIDI_MAX_BYTES];
  const std::vector<MidiEv> notes = notesOf(parseMidi(buf, buildMidi(b, buf, sizeof(buf))));
  std::vector<uint32_t> ons;
  for (const MidiEv& e : notes)
    if (e.status == 0x99) {
      TEST_ASSERT_EQUAL_UINT8(42, e.d1);
      ons.push_back(e.tick);
    }
  TEST_ASSERT_EQUAL_size_t(4, ons.size());
  TEST_ASSERT_EQUAL_UINT32(0, ons[0]);
  TEST_ASSERT_EQUAL_UINT32(149, ons[1]);
  TEST_ASSERT_EQUAL_UINT32(240, ons[2]);
  TEST_ASSERT_EQUAL_UINT32(389, ons[3]);
}

void test_midi_empty_beat() {
  Beat b = emptyBeat();
  uint8_t buf[MIDI_MAX_BYTES];
  const std::vector<MidiEv> evs = parseMidi(buf, buildMidi(b, buf, sizeof(buf)));
  TEST_ASSERT_EQUAL_size_t(0, notesOf(evs).size());
  checkEndOfTrack(evs);
}

void test_midi_full_pattern_fits() {
  Beat b = emptyBeat();
  b.swing = Swing::Heavy;
  b.bpm = 180;
  for (int r = 0; r < ROWS; ++r) b.steps[r] = 0xFFFF;
  uint8_t buf[MIDI_MAX_BYTES];
  const size_t n = buildMidi(b, buf, sizeof(buf));
  TEST_ASSERT_TRUE(n > 0);
  const std::vector<MidiEv> evs = parseMidi(buf, n);  // VLQ deltas are unsigned: ticks never go backwards
  TEST_ASSERT_EQUAL_size_t(2 * ROWS * STEPS, notesOf(evs).size());
  checkEndOfTrack(evs);
  uint8_t small[20];
  TEST_ASSERT_EQUAL_size_t(0, buildMidi(b, small, sizeof(small)));
}

void test_export_name() {
  char s[32];
  exportName(0, 3, s, sizeof(s));
  TEST_ASSERT_EQUAL_STRING("BEAT1-003.mid", s);
  exportName(2, 12, s, sizeof(s));
  TEST_ASSERT_EQUAL_STRING("BEAT3-012.mid", s);
}

void test_export_parse() {
  TEST_ASSERT_EQUAL_INT(7, parseExportNumber("BEAT1-007.mid", 0));
  TEST_ASSERT_EQUAL_INT(7, parseExportNumber("beat1-007.MID", 0));
  TEST_ASSERT_EQUAL_INT(10, parseExportNumber("/HyperFlux/BEAT1-010.mid", 0));
  TEST_ASSERT_EQUAL_INT(-1, parseExportNumber("BEAT2-007.mid", 0));
  TEST_ASSERT_EQUAL_INT(-1, parseExportNumber("BEAT1-7.mid", 0));
  TEST_ASSERT_EQUAL_INT(-1, parseExportNumber("BEAT1-007.txt", 0));
  TEST_ASSERT_EQUAL_INT(-1, parseExportNumber("notes.txt", 0));
}

void test_export_next_number() {
  TEST_ASSERT_EQUAL_INT(1, nextExportNumber(-1));
  TEST_ASSERT_EQUAL_INT(1, nextExportNumber(0));
  TEST_ASSERT_EQUAL_INT(6, nextExportNumber(5));
  TEST_ASSERT_EQUAL_INT(999, nextExportNumber(998));
  TEST_ASSERT_EQUAL_INT(-1, nextExportNumber(999));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_hold);
  RUN_TEST(test_hold_rollover);
  RUN_TEST(test_map_touch);
  RUN_TEST(test_map_touch_swap_invert);
  RUN_TEST(test_gesture_flip_tap_once);
  RUN_TEST(test_gesture_hold_elsewhere);
  RUN_TEST(test_gesture_slide_onto_icon);
  RUN_TEST(test_gesture_bounce_no_double_flip);
  RUN_TEST(test_gesture_hold_rollover);
  RUN_TEST(test_bounce_corner);
  RUN_TEST(test_bounce_wall);
  RUN_TEST(test_bounce_stays_inside);
  RUN_TEST(test_beat_toggle);
  RUN_TEST(test_beat_mute);
  RUN_TEST(test_clear_keeps_settings);
  RUN_TEST(test_empty_beat_defaults);
  RUN_TEST(test_clamp_bpm);
  RUN_TEST(test_page_mapping);
  RUN_TEST(test_presets_valid);
  RUN_TEST(test_clock_first_step_immediate);
  RUN_TEST(test_clock_off_timing);
  RUN_TEST(test_clock_swing_light);
  RUN_TEST(test_clock_swing_heavy);
  RUN_TEST(test_clock_no_drift);
  RUN_TEST(test_clock_bpm_change_no_skip);
  RUN_TEST(test_clock_tempo_keeps_position);
  RUN_TEST(test_clock_stop_resets);
  RUN_TEST(test_mixer_silent);
  RUN_TEST(test_mixer_plays_then_stops);
  RUN_TEST(test_mixer_sums_voices);
  RUN_TEST(test_mixer_clips);
  RUN_TEST(test_mixer_volume_levels);
  RUN_TEST(test_mixer_retrigger_restarts);
  RUN_TEST(test_save_defaults);
  RUN_TEST(test_save_round_trip);
  RUN_TEST(test_pack_cap_too_small);
  RUN_TEST(test_unpack_rejects_bad_version);
  RUN_TEST(test_unpack_rejects_short);
  RUN_TEST(test_unpack_clamps_values);
  RUN_TEST(test_debounce_waits_for_last_change);
  RUN_TEST(test_debounce_fires_once);
  RUN_TEST(test_debounce_rollover);
  RUN_TEST(test_press_down_once);
  RUN_TEST(test_press_bounce_single_down);
  RUN_TEST(test_repeater_timing);
  RUN_TEST(test_hit_cell_centers);
  RUN_TEST(test_cells_inside_screen_and_big_enough);
  RUN_TEST(test_hit_gap_is_none);
  RUN_TEST(test_hit_edges);
  RUN_TEST(test_hit_buttons);
  RUN_TEST(test_menu_hits);
  RUN_TEST(test_menu_layout_fits);
  RUN_TEST(test_led_none);
  RUN_TEST(test_led_single_row);
  RUN_TEST(test_led_mix);
  RUN_TEST(test_row_colors_distinct);
  RUN_TEST(test_midi_step_ticks);
  RUN_TEST(test_midi_header);
  RUN_TEST(test_midi_tempo);
  RUN_TEST(test_midi_notes);
  RUN_TEST(test_midi_muted_rows_skipped);
  RUN_TEST(test_midi_swing_applied);
  RUN_TEST(test_midi_empty_beat);
  RUN_TEST(test_midi_full_pattern_fits);
  RUN_TEST(test_export_name);
  RUN_TEST(test_export_parse);
  RUN_TEST(test_export_next_number);
  return UNITY_END();
}
