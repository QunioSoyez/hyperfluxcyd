// TEMPORARY album-art test (plan Task 1). Replaced by the real main loop in Task 9.
// Joins Wi-Fi (HyperFlux-Setup portal if none saved), then every 8 s downloads the next
// Last.fm cover through the art-converter Worker over verified HTTPS, decodes it to the screen and prints sizes, timing and heap.
#include <Arduino.h>
#include <HTTPClient.h>
#include <TFT_eSPI.h>
#include <TJpg_Decoder.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WiFiManager.h>

#include <string>

#include "art.h"
#include "lastfm_ca.h"

namespace {

TFT_eSPI tft;

constexpr size_t ART_MAX_BYTES = 100 * 1024;
constexpr int PANEL_TOP = 160;     // rows from here down are darkened (text panel)
constexpr uint16_t PANEL_KEEP = 90;  // of 256
constexpr uint32_t STEP_MS = 8000;

// Public Last.fm cover URLs (no secrets). Same host the API returns.
const char* const URLS[] = {
    "https://lastfm.freetls.fastly.net/i/u/300x300/11dd7e48a1f042c688bf54985f01d088.jpg",  // 300x300
    "https://lastfm.freetls.fastly.net/i/u/500x500/11dd7e48a1f042c688bf54985f01d088.jpg",  // scale 2
    "https://lastfm.freetls.fastly.net/i/u/ar0/11dd7e48a1f042c688bf54985f01d088.jpg",      // original: cap test
    "https://lastfm.freetls.fastly.net/i/u/300x300/26038d4c12b45c3f1412842ed7a9e703.jpg",  // another 300x300
    "https://lastfm.freetls.fastly.net/i/u/300x300/128110c397d24017ac60b29f34491862",      // no extension
    "https://lastfm.freetls.fastly.net/i/u/300x300/2a96cbd8b46e442fc41c2b86b821562f.png",  // placeholder: skip
};
constexpr size_t URL_COUNT = sizeof(URLS) / sizeof(URLS[0]);

// Album-art converter Worker: returns any Last.fm cover as a 300x300 baseline JPEG.
constexpr const char* WORKER_URL = "https://hyperflux-art.michaelbarnes0.workers.dev/";

std::string urlEncode(const char* in) {
  static const char* hex = "0123456789ABCDEF";
  std::string out;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(in); *p; ++p) {
    const unsigned char c = *p;
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      out += static_cast<char>(c);
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 0x0F];
    }
  }
  return out;
}

size_t next = 0;
uint32_t lastStepMs = 0;
bool stepped = false;

void printHeap(const char* when) {
  Serial.printf("  heap %s: free %u, largest block %u\n", when, ESP.getFreeHeap(),
                heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}

// TJpg_Decoder hands us blocks (usually 16x16) in native RGB565; darken panel rows, then draw.
bool onBlock(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bitmap) {
  if (y >= 240 || y + h <= 0) return true;  // fully off screen: skip, keep decoding
  for (int row = 0; row < h; ++row) {
    if (y + row < PANEL_TOP) continue;
    uint16_t* p = bitmap + row * w;
    for (int col = 0; col < w; ++col) p[col] = darken565(p[col], PANEL_KEEP);
  }
  tft.pushImage(x, y, w, h, bitmap);  // TFT_eSPI clips to the screen
  return true;
}

// Downloads url into a new heap buffer. Returns nullptr (and prints why) on any failure.
uint8_t* download(const char* url, size_t& len) {
  WiFiClientSecure client;
  client.setCACert(LASTFM_ROOT_CA);  // verify the certificate (never setInsecure)
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, url)) {
    Serial.println("  begin failed");
    return nullptr;
  }
  const int code = http.GET();
  if (code != 200) {
    char err[100] = "";
    client.lastError(err, sizeof(err));
    Serial.printf("  HTTP %d %s\n", code, err);
    http.end();
    return nullptr;
  }
  const int size = http.getSize();
  if (size <= 0 || size_t(size) > ART_MAX_BYTES) {
    Serial.printf("  size %d bytes - over the %u cap or unknown, skipping\n", size, ART_MAX_BYTES);
    http.end();
    return nullptr;
  }
  uint8_t* buf = static_cast<uint8_t*>(malloc(size));
  if (!buf) {
    Serial.printf("  malloc(%d) failed\n", size);
    http.end();
    return nullptr;
  }
  WiFiClient* stream = http.getStreamPtr();
  size_t got = 0;
  const uint32_t start = millis();
  while (got < size_t(size) && millis() - start < 10000) {
    const size_t n = stream->readBytes(buf + got, size - got);
    got += n;
    if (n == 0 && !http.connected()) break;
  }
  http.end();
  if (got != size_t(size)) {
    Serial.printf("  short read %u of %d\n", got, size);
    free(buf);
    return nullptr;
  }
  len = got;
  Serial.printf("  downloaded %u bytes in %lu ms\n", len, millis() - start);
  return buf;
}

void showNext() {
  const char* url = URLS[next];
  Serial.printf("\n[%u/%u] %s\n", next + 1, URL_COUNT, url);
  next = (next + 1) % URL_COUNT;

  if (!artUsable(url)) {
    Serial.println("  skipped (artUsable = false)");
    return;
  }
  printHeap("before");
  const std::string viaWorker = std::string(WORKER_URL) + "?src=" + urlEncode(url);
  size_t len = 0;
  uint8_t* buf = download(viaWorker.c_str(), len);
  if (!buf) return;
  printHeap("after download");

  // Diagnostics: file signature, JPEG type (SOF0 = baseline, SOF2 = progressive), decoder result.
  bool sof0 = false, sof2 = false;
  for (size_t i = 0; i + 1 < len; ++i) {
    if (buf[i] == 0xFF && buf[i + 1] == 0xC0) sof0 = true;
    if (buf[i] == 0xFF && buf[i + 1] == 0xC2) sof2 = true;
  }
  Serial.printf("  first bytes %02X %02X %02X %02X, SOF0 %d, SOF2 %d\n", buf[0], buf[1], buf[2], buf[3], sof0, sof2);
  uint16_t w = 0, h = 0;
  const JRESULT sr = TJpgDec.getJpgSize(&w, &h, buf, len);
  Serial.printf("  getJpgSize result %d (0 = OK)\n", sr);
  const ArtLayout lay = layoutArt(w, h);
  Serial.printf("  jpeg %ux%u -> scale %u at (%d,%d)%s\n", w, h, lay.scale, lay.x, lay.y,
                lay.ok ? "" : " - too big to fit");
  if (lay.ok) {
    TJpgDec.setJpgScale(lay.scale);
    tft.fillScreen(TFT_BLACK);
    const uint32_t t0 = millis();
    const JRESULT r = TJpgDec.drawJpg(lay.x, lay.y, buf, len);
    Serial.printf("  decode result %d (0 = OK) in %lu ms\n", r, millis() - t0);
  }
  free(buf);
  printHeap("after free");
}

}  // namespace

void setup() {
  Serial.begin(115200);
  tft.init();
  tft.setRotation(1);
  tft.setSwapBytes(true);  // decoder output is native RGB565
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("Art test: joining Wi-Fi...", 160, 120, 2);

  TJpgDec.setSwapBytes(false);
  TJpgDec.setCallback(onBlock);

  WiFi.mode(WIFI_STA);
  WiFiManager wm;
  wm.setDebugOutput(false);
  wm.setAPCallback([](WiFiManager*) {
    tft.fillScreen(TFT_BLACK);
    tft.drawString("Connect to Wi-Fi HyperFlux-Setup", 160, 120, 2);
  });
  if (!wm.autoConnect("HyperFlux-Setup")) ESP.restart();
  Serial.printf("Connected to %s, IP %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
  printHeap("at start");
}

void loop() {
  if (!stepped || millis() - lastStepMs >= STEP_MS) {
    stepped = true;
    lastStepMs = millis();
    showNext();
  }
  delay(20);
}
