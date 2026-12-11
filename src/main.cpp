// TEMPORARY now-playing demo (plan Task 8). Replaced by the real main loop in Task 9.
// Joins Wi-Fi (HyperFlux-Setup portal only if none is saved), then every 8 s shows the next fake
// track, downloading its cover through the art Worker. Every 3rd track flips the screen halfway
// through and redraws from the art kept in RAM (no new download). Prints heap after each draw.
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>

#include "art.h"
#include "art_fetch.h"
#include "display.h"

namespace {

constexpr int LED_PINS[] = {4, 16, 17};  // RGB LED, active LOW: drive HIGH = off
constexpr uint32_t TRACK_MS = 8000, FLIP_AT_MS = 4000;

const char* const COVER_A = "https://lastfm.freetls.fastly.net/i/u/300x300/11dd7e48a1f042c688bf54985f01d088.jpg";
const char* const COVER_B = "https://lastfm.freetls.fastly.net/i/u/300x300/26038d4c12b45c3f1412842ed7a9e703.jpg";
const char* const COVER_C = "https://lastfm.freetls.fastly.net/i/u/300x300/128110c397d24017ac60b29f34491862";
const char* const PLACEHOLDER = "https://lastfm.freetls.fastly.net/i/u/300x300/2a96cbd8b46e442fc41c2b86b821562f.png";
const char* const MISSING = "https://lastfm.freetls.fastly.net/i/u/300x300/00000000000000000000000000000000.jpg";

struct Demo {
  const char* label;
  const char *title, *artist, *album, *image;
};
// Fake tracks (names don't match the covers - it's a layout test).
const Demo DEMOS[] = {
    {"normal", "Midnight City", "M83", "Hurry Up, We're Dreaming", COVER_A},
    {"long title", "This Is a Really Long Song Title That Has to Wrap Onto Two Lines and Then Some More",
     "Some Artist With a Fairly Long Name Too", "An Album Name That Is Also Far Too Long To Fit", COVER_B},
    {"multi-artist + CJK/emoji album", "Collab Track", "Artist A, Artist B & Artist C", "\xE6\x9D\xB1\xE4\xBA\xAC \xF0\x9F\x8E\xA7 Sessions", COVER_C},
    {"accents + dash", "Sigur R\xC3\xB3s \xE2\x80\x93 Hopp\xC3\xADpolla", "Sigur R\xC3\xB3s", "Takk\xE2\x80\xA6", COVER_A},
    {"placeholder art -> no-art", "No Cover Here", "Bedroom Producer", "Demo Tape", PLACEHOLDER},
    {"empty album", "Single Release", "HyperGloss", "", COVER_B},
    {"art download fails -> no-art", "Broken Cover", "Nobody", "Missing Album", MISSING},
};
constexpr size_t DEMO_COUNT = sizeof(DEMOS) / sizeof(DEMOS[0]);

NowPlaying shown;
ArtBuffer art;
size_t nextDemo = 0, count = 0;
bool flipped = false, flipPending = false;
uint32_t trackStart = 0;

void printHeap() {
  Serial.printf("  heap free %u, largest block %u\n", ESP.getFreeHeap(),
                heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}

void showNext() {
  const Demo& d = DEMOS[nextDemo];
  nextDemo = (nextDemo + 1) % DEMO_COUNT;
  Serial.printf("[%u] %s\n", unsigned(count), d.label);

  shown = NowPlaying{true, d.title, d.artist, d.album, d.image};
  art.clear();
  bool haveArt = false;
  if (artUsable(shown.imageUrl)) {
    haveArt = artDownload(shown.imageUrl, art);
    if (!haveArt) Serial.println("  art download failed -> no-art screen");
  } else {
    Serial.println("  art not usable (empty or placeholder) -> no-art screen");
  }
  const uint32_t t0 = millis();
  const bool ok = displayNowPlaying(shown, haveArt ? &art : nullptr);
  Serial.printf("  drawn in %lu ms%s\n", (unsigned long)(millis() - t0), ok ? "" : " (art didn't decode)");
  printHeap();

  flipPending = (count % 3 == 2);
  ++count;
  trackStart = millis();
}

}  // namespace

void setup() {
  Serial.begin(115200);
  for (int pin : LED_PINS) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
  displayBegin(flipped);
  displayShowSetup();

  WiFiManager wm;
  wm.setDebugOutput(false);
  if (!wm.autoConnect("HyperFlux-Setup")) ESP.restart();
  Serial.printf("Wi-Fi: %s, IP %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());

  showNext();
}

void loop() {
  const uint32_t now = millis();
  if (flipPending && now - trackStart >= FLIP_AT_MS) {
    flipPending = false;
    flipped = !flipped;
    displaySetFlipped(flipped);
    const uint32_t t0 = millis();
    displayNowPlaying(shown, art.data ? &art : nullptr);
    Serial.printf("  flipped (%s), redrawn from RAM in %lu ms\n", flipped ? "upside down" : "normal",
                  (unsigned long)(millis() - t0));
  }
  if (now - trackStart >= TRACK_MS) showNext();
}
