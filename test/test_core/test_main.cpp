#include <unity.h>

#include "art.h"

void setUp() {}
void tearDown() {}

// ---------- art ----------

void test_art_usable() {
  TEST_ASSERT_FALSE(artUsable(""));
  TEST_ASSERT_FALSE(artUsable("https://lastfm.freetls.fastly.net/i/u/300x300/abc.png"));
  TEST_ASSERT_FALSE(artUsable("https://lastfm.freetls.fastly.net/i/u/300x300/abc.PNG"));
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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_art_usable);
  RUN_TEST(test_layout_art);
  RUN_TEST(test_darken565);
  return UNITY_END();
}
