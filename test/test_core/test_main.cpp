#include <unity.h>

#include "bouncer.h"
#include "gesture.h"
#include "hold_detector.h"
#include "pattern.h"
#include "presets.h"
#include "seq_clock.h"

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
  return UNITY_END();
}
