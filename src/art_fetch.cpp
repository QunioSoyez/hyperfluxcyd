#include "art_fetch.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include "lastfm_ca.h"

namespace {

constexpr size_t ART_MAX_BYTES = 100 * 1024;
constexpr uint32_t TIMEOUT_MS = 10000;

// Album-art converter Worker (public URL, not a secret): returns any Last.fm cover as a
// 300x300 baseline JPEG. Code in worker/; deploy with `npx wrangler deploy` from worker\.
constexpr const char* WORKER_URL = "https://hyperflux-art.michaelbarnes0.workers.dev/";

std::string urlEncode(const std::string& in) {
  static const char* hex = "0123456789ABCDEF";
  std::string out;
  for (const unsigned char c : in) {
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

}  // namespace

void ArtBuffer::clear() {
  free(data);
  data = nullptr;
  len = 0;
}

bool artDownload(const std::string& lastfmUrl, ArtBuffer& out) {
  out.clear();
  const std::string url = std::string(WORKER_URL) + "?src=" + urlEncode(lastfmUrl);

  WiFiClientSecure client;
  client.setCACert(LASTFM_ROOT_CA);  // verify the certificate (never setInsecure)
  HTTPClient http;
  http.setTimeout(TIMEOUT_MS);
  if (!http.begin(client, url.c_str())) {
    Serial.println("art: begin failed");
    return false;
  }
  const int code = http.GET();
  if (code != 200) {
    char err[100] = "";
    client.lastError(err, sizeof(err));
    Serial.printf("art: HTTP %d %s\n", code, err);
    http.end();
    return false;
  }
  const int size = http.getSize();
  if (size <= 0 || size_t(size) > ART_MAX_BYTES) {
    Serial.printf("art: size %d - unknown or over the %u-byte cap\n", size, unsigned(ART_MAX_BYTES));
    http.end();
    return false;
  }
  uint8_t* buf = static_cast<uint8_t*>(malloc(size));
  if (!buf) {
    Serial.printf("art: malloc(%d) failed\n", size);
    http.end();
    return false;
  }
  WiFiClient* stream = http.getStreamPtr();
  size_t got = 0;
  const uint32_t start = millis();
  while (got < size_t(size) && millis() - start < TIMEOUT_MS) {
    const size_t n = stream->readBytes(buf + got, size - got);
    got += n;
    if (n == 0 && !http.connected()) break;
  }
  http.end();
  if (got != size_t(size)) {
    Serial.printf("art: short read %u of %d\n", unsigned(got), size);
    free(buf);
    return false;
  }
  out.data = buf;
  out.len = got;
  Serial.printf("art: %u bytes in %lu ms\n", unsigned(got), (unsigned long)(millis() - start));
  return true;
}
