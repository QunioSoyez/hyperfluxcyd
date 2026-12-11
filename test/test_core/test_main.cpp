#include <unity.h>

#include "bouncer.h"
#include "gesture.h"
#include "hold_detector.h"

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
  return UNITY_END();
}
