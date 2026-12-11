#include <unity.h>

#include "art.h"
#include "lastfm_parse.h"
#include "play_tracker.h"
#include "hold_detector.h"
#include "gesture.h"
#include "bouncer.h"
#include "text_fit.h"

void setUp() {}
void tearDown() {}

// ---------- art ----------

void test_art_usable() {
  TEST_ASSERT_FALSE(artUsable(""));
  // PNGs are fine now: the art-converter Worker turns them into baseline JPEGs.
  TEST_ASSERT_TRUE(artUsable("https://lastfm.freetls.fastly.net/i/u/300x300/abc.png"));
  TEST_ASSERT_FALSE(artUsable("https://lastfm.freetls.fastly.net/i/u/300x300/2a96cbd8b46e442fc41c2b86b821562f.png"));
  TEST_ASSERT_FALSE(artUsable("https://lastfm.freetls.fastly.net/i/u/300x300/2a96cbd8b46e442fc41c2b86b821562f.jpg"));
  TEST_ASSERT_TRUE(artUsable("https://lastfm.freetls.fastly.net/i/u/300x300/abc.jpg"));
  TEST_ASSERT_TRUE(artUsable("https://lastfm.freetls.fastly.net/i/u/300x300/abc.jpg?x=png"));
}

void test_layout_art() {
  ArtLayout a = layoutArt(300, 300);
  TEST_ASSERT_TRUE(a.ok);
  TEST_ASSERT_EQUAL(1, a.scale);
  TEST_ASSERT_EQUAL(10, a.x);
  TEST_ASSERT_EQUAL(-30, a.y);

  a = layoutArt(174, 174);
  TEST_ASSERT_EQUAL(1, a.scale);
  TEST_ASSERT_EQUAL(73, a.x);
  TEST_ASSERT_EQUAL(33, a.y);

  a = layoutArt(600, 600);
  TEST_ASSERT_EQUAL(2, a.scale);
  TEST_ASSERT_EQUAL(10, a.x);
  TEST_ASSERT_EQUAL(-30, a.y);

  a = layoutArt(2000, 2000);
  TEST_ASSERT_EQUAL(8, a.scale);
  TEST_ASSERT_EQUAL(35, a.x);
  TEST_ASSERT_EQUAL(-5, a.y);

  TEST_ASSERT_FALSE(layoutArt(3000, 3000).ok);
  TEST_ASSERT_FALSE(layoutArt(0, 0).ok);
}

void test_darken565() {
  TEST_ASSERT_EQUAL_HEX16(0x7BEF, darken565(0xFFFF, 128));
  TEST_ASSERT_EQUAL_HEX16(0xF800, darken565(0xF800, 256));
  TEST_ASSERT_EQUAL_HEX16(0x0000, darken565(0x1234, 0));
}

// ---------- Last.fm parsing ----------

static const char* PLAYING_JSON = R"({"recenttracks":{"track":[
  {"artist":{"mbid":"","#text":"Daft Punk"},"streamable":"0",
   "image":[{"size":"medium","#text":"https://x/64s/a.jpg"},{"size":"extralarge","#text":"https://x/300x300/a.jpg"},
            {"size":"small","#text":"https://x/34s/a.jpg"},{"size":"large","#text":"https://x/174s/a.jpg"}],
   "mbid":"","album":{"mbid":"","#text":"Random Access Memories"},"name":"Get Lucky",
   "@attr":{"nowplaying":"true"},"url":"https://www.last.fm/music/x"},
  {"artist":{"#text":"Old"},"image":[],"album":{"#text":"Old Album"},"name":"Old Song","date":{"uts":"1","#text":"x"}}
 ],"@attr":{"user":"m","totalPages":"1","page":"1","perPage":"1","total":"2"}}})";

void test_parse_playing() {
  NowPlaying np;
  TEST_ASSERT_TRUE(parseRecentTracks(PLAYING_JSON, np) == LfmResult::Ok);
  TEST_ASSERT_TRUE(np.playing);
  TEST_ASSERT_EQUAL_STRING("Get Lucky", np.title.c_str());
  TEST_ASSERT_EQUAL_STRING("Daft Punk", np.artist.c_str());
  TEST_ASSERT_EQUAL_STRING("Random Access Memories", np.album.c_str());
  TEST_ASSERT_EQUAL_STRING("https://x/300x300/a.jpg", np.imageUrl.c_str());
}

void test_parse_not_playing() {
  NowPlaying np;
  np.playing = true;
  const char* j = R"({"recenttracks":{"track":[{"artist":{"#text":"A"},"album":{"#text":"B"},"name":"C","date":{"uts":"1"}}],"@attr":{}}})";
  TEST_ASSERT_TRUE(parseRecentTracks(j, np) == LfmResult::Ok);
  TEST_ASSERT_FALSE(np.playing);
}

void test_parse_single_object() {
  NowPlaying np;
  const char* j = R"({"recenttracks":{"track":{"artist":{"#text":"A"},"album":{"#text":"B"},"name":"C","@attr":{"nowplaying":"true"}},"@attr":{}}})";
  TEST_ASSERT_TRUE(parseRecentTracks(j, np) == LfmResult::Ok);
  TEST_ASSERT_TRUE(np.playing);
  TEST_ASSERT_EQUAL_STRING("C", np.title.c_str());
}

void test_parse_error_body() {
  NowPlaying np;
  np.title = "keep";
  TEST_ASSERT_TRUE(parseRecentTracks(R"({"error":6,"message":"User not found"})", np) == LfmResult::ApiError);
  TEST_ASSERT_EQUAL_STRING("keep", np.title.c_str());
}

void test_parse_empty_tracks() {
  NowPlaying np;
  np.playing = true;
  TEST_ASSERT_TRUE(parseRecentTracks(R"({"recenttracks":{"track":[],"@attr":{}}})", np) == LfmResult::Ok);
  TEST_ASSERT_FALSE(np.playing);
}

void test_parse_garbage() {
  NowPlaying np;
  np.title = "keep";
  TEST_ASSERT_TRUE(parseRecentTracks("not json", np) == LfmResult::BadJson);
  TEST_ASSERT_TRUE(parseRecentTracks("{}", np) == LfmResult::BadJson);
  TEST_ASSERT_EQUAL_STRING("keep", np.title.c_str());
}

void test_parse_no_extralarge() {
  NowPlaying np;
  const char* j = R"({"recenttracks":{"track":[{"artist":{"#text":"A"},"album":{"#text":""},"name":"C","image":[{"size":"small","#text":"https://x/s.jpg"}],"@attr":{"nowplaying":"true"}}]}})";
  TEST_ASSERT_TRUE(parseRecentTracks(j, np) == LfmResult::Ok);
  TEST_ASSERT_EQUAL_STRING("", np.imageUrl.c_str());
  TEST_ASSERT_EQUAL_STRING("", np.album.c_str());
}

void test_same_track() {
  NowPlaying a{true, "T", "A", "B", "u1"};
  NowPlaying b{true, "T", "A", "B", "u2"};
  TEST_ASSERT_TRUE(sameTrack(a, b));
  b.album = "Other";
  TEST_ASSERT_FALSE(sameTrack(a, b));
}

// ---------- play tracker ----------

static NowPlaying song(const char* title) { return NowPlaying{true, title, "Artist", "Album", ""}; }
static NowPlaying stopped() { return NowPlaying{}; }

void test_tracker_playing() {
  PlayTracker t;
  TEST_ASSERT_FALSE(t.playing());
  t.onSuccess(song("One"), 0);
  TEST_ASSERT_TRUE(t.playing());
  TEST_ASSERT_EQUAL_STRING("One", t.track().title.c_str());
  TEST_ASSERT_FALSE(t.warning());
}

void test_tracker_idle_after_two() {
  PlayTracker t;
  t.onSuccess(song("One"), 0);
  t.onSuccess(stopped(), 10000);
  TEST_ASSERT_TRUE(t.playing());
  t.onSuccess(stopped(), 20000);
  TEST_ASSERT_FALSE(t.playing());
}

void test_tracker_playing_resets_count() {
  PlayTracker t;
  t.onSuccess(song("One"), 0);
  t.onSuccess(stopped(), 10000);
  t.onSuccess(song("Two"), 20000);
  t.onSuccess(stopped(), 30000);
  TEST_ASSERT_TRUE(t.playing());
  TEST_ASSERT_EQUAL_STRING("Two", t.track().title.c_str());
}

void test_tracker_failure_doesnt_touch_count() {
  PlayTracker t;
  t.onSuccess(song("One"), 0);
  t.onSuccess(stopped(), 10000);
  t.onFailure(20000);
  TEST_ASSERT_TRUE(t.playing());
  t.onSuccess(stopped(), 30000);
  TEST_ASSERT_FALSE(t.playing());
}

void test_tracker_warning() {
  PlayTracker t;
  t.onSuccess(song("One"), 0);
  t.onFailure(10000);
  TEST_ASSERT_TRUE(t.warning());
  TEST_ASSERT_TRUE(t.playing());
  t.onSuccess(song("One"), 20000);
  TEST_ASSERT_FALSE(t.warning());
}

void test_tracker_fail_timeout() {
  PlayTracker t;
  t.onSuccess(song("One"), 0);
  t.onFailure(1000);
  t.onFailure(300999);
  TEST_ASSERT_TRUE(t.playing());
  t.onFailure(301000);
  TEST_ASSERT_FALSE(t.playing());
  TEST_ASSERT_TRUE(t.warning());
}

void test_tracker_fail_timeout_wraps() {
  PlayTracker t;
  t.onSuccess(song("One"), 0xFFFFF000u);
  t.onFailure(0xFFFFF000u);
  t.onFailure(0xFFFFF000u + 299999u);  // wrapped past zero
  TEST_ASSERT_TRUE(t.playing());
  t.onFailure(0xFFFFF000u + 300000u);
  TEST_ASSERT_FALSE(t.playing());
}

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

// ---------- text fitting ----------

// 10 px per character (counts UTF-8 lead bytes, so "é" and "…" are one character each).
static int tenPx(const std::string& s) {
  int n = 0;
  for (unsigned char c : s) if ((c & 0xC0) != 0x80) ++n;
  return n * 10;
}

void test_sanitize() {
  TEST_ASSERT_EQUAL_STRING("Beyoncé", sanitizeForFont("Beyoncé").c_str());
  TEST_ASSERT_EQUAL_STRING("Sigur Rós – Hoppípolla", sanitizeForFont("Sigur Rós – Hoppípolla").c_str());
  TEST_ASSERT_EQUAL_STRING("“Don’t” — ok…", sanitizeForFont("“Don’t” — ok…").c_str());
  TEST_ASSERT_EQUAL_STRING("??", sanitizeForFont("日本").c_str());
  TEST_ASSERT_EQUAL_STRING("a?b", sanitizeForFont("a\xFF" "b").c_str());
  TEST_ASSERT_EQUAL_STRING("? Mix", sanitizeForFont("🎧 Mix").c_str());
  TEST_ASSERT_EQUAL_STRING("a?b", sanitizeForFont("a\nb").c_str());
}

void test_ellipsize() {
  TEST_ASSERT_EQUAL_STRING("Hello", ellipsize("Hello", 50, tenPx).c_str());
  TEST_ASSERT_EQUAL_STRING("Hello…", ellipsize("Hello World", 60, tenPx).c_str());
  TEST_ASSERT_EQUAL_STRING("ééé…", ellipsize("éééééé", 40, tenPx).c_str());
  TEST_ASSERT_EQUAL_STRING("Hi…", ellipsize("Hi there", 40, tenPx).c_str());
  TEST_ASSERT_EQUAL_STRING("", ellipsize("", 40, tenPx).c_str());
}

static void assertLines(std::vector<const char*> want, const std::vector<std::string>& got) {
  TEST_ASSERT_EQUAL(want.size(), got.size());
  for (size_t i = 0; i < want.size(); ++i) TEST_ASSERT_EQUAL_STRING(want[i], got[i].c_str());
}

void test_wrap_title() {
  assertLines({"Short"}, wrapTitle("Short", 100, tenPx));
  assertLines({"one two", "three four"}, wrapTitle("one two three four", 100, tenPx));
  assertLines({"one two", "three fou…"}, wrapTitle("one two three four five", 100, tenPx));
  assertLines({"Supercalif", "ragilistic"}, wrapTitle("Supercalifragilistic", 100, tenPx));
  assertLines({}, wrapTitle("", 100, tenPx));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_art_usable);
  RUN_TEST(test_layout_art);
  RUN_TEST(test_darken565);
  RUN_TEST(test_parse_playing);
  RUN_TEST(test_parse_not_playing);
  RUN_TEST(test_parse_single_object);
  RUN_TEST(test_parse_error_body);
  RUN_TEST(test_parse_empty_tracks);
  RUN_TEST(test_parse_garbage);
  RUN_TEST(test_parse_no_extralarge);
  RUN_TEST(test_same_track);
  RUN_TEST(test_tracker_playing);
  RUN_TEST(test_tracker_idle_after_two);
  RUN_TEST(test_tracker_playing_resets_count);
  RUN_TEST(test_tracker_failure_doesnt_touch_count);
  RUN_TEST(test_tracker_warning);
  RUN_TEST(test_tracker_fail_timeout);
  RUN_TEST(test_tracker_fail_timeout_wraps);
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
  RUN_TEST(test_sanitize);
  RUN_TEST(test_ellipsize);
  RUN_TEST(test_wrap_title);
  return UNITY_END();
}
