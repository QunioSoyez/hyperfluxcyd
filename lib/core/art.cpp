#include "art.h"

#include <cctype>

namespace {

constexpr const char* PLACEHOLDER_HASH = "2a96cbd8b46e442fc41c2b86b821562f";
constexpr int SCREEN_W = 320, SCREEN_H = 240;
constexpr int MAX_SIDE = 320;  // wider than 320 can't fit; taller than 240 is cropped top/bottom

bool endsWithNoCase(const std::string& s, const char* suffix) {
  const std::string suf(suffix);
  if (s.size() < suf.size()) return false;
  for (size_t i = 0; i < suf.size(); ++i) {
    if (std::tolower(static_cast<unsigned char>(s[s.size() - suf.size() + i])) != suf[i]) return false;
  }
  return true;
}

}  // namespace

bool artUsable(const std::string& url) {
  if (url.empty()) return false;
  if (url.find(PLACEHOLDER_HASH) != std::string::npos) return false;
  const std::string path = url.substr(0, url.find('?'));
  return !endsWithNoCase(path, ".png");
}

ArtLayout layoutArt(int jpgW, int jpgH) {
  ArtLayout out;
  if (jpgW <= 0 || jpgH <= 0) return out;
  for (uint8_t scale = 1; scale <= 8; scale *= 2) {
    const int w = jpgW / scale, h = jpgH / scale;
    if (w <= MAX_SIDE && h <= MAX_SIDE) {
      out.scale = scale;
      out.x = (SCREEN_W - w) / 2;
      out.y = (SCREEN_H - h) / 2;
      out.ok = true;
      return out;
    }
  }
  return out;
}

uint16_t darken565(uint16_t c, uint16_t keep256) {
  if (keep256 >= 256) return c;
  const uint32_t r = ((c >> 11) & 0x1F) * keep256 >> 8;
  const uint32_t g = ((c >> 5) & 0x3F) * keep256 >> 8;
  const uint32_t b = (c & 0x1F) * keep256 >> 8;
  return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}
