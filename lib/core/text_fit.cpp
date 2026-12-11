#include "text_fit.h"

#include <cstdint>

namespace {

const char* const ELLIPSIS = "\xE2\x80\xA6";  // …

bool fontHas(uint32_t cp) {
  if (cp >= 0x20 && cp <= 0x7E) return true;
  if (cp >= 0xA0 && cp <= 0xFF) return true;
  switch (cp) {
    case 0x2013: case 0x2014: case 0x2018: case 0x2019:
    case 0x201C: case 0x201D: case 0x2026:
      return true;
    default:
      return false;
  }
}

// Decodes one UTF-8 character at s[i]. Returns its byte length (>= 1) and sets cp,
// or cp = UINT32_MAX for an invalid sequence (length 1, so the caller skips one byte).
size_t decode(const std::string& s, size_t i, uint32_t& cp) {
  const unsigned char c = s[i];
  size_t len;
  uint32_t min;
  if (c < 0x80) { cp = c; return 1; }
  if ((c & 0xE0) == 0xC0) { len = 2; cp = c & 0x1F; min = 0x80; }
  else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; min = 0x800; }
  else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; min = 0x10000; }
  else { cp = UINT32_MAX; return 1; }
  if (i + len > s.size()) { cp = UINT32_MAX; return 1; }
  for (size_t k = 1; k < len; ++k) {
    const unsigned char cc = s[i + k];
    if ((cc & 0xC0) != 0x80) { cp = UINT32_MAX; return 1; }
    cp = (cp << 6) | (cc & 0x3F);
  }
  if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) { cp = UINT32_MAX; return 1; }
  return len;
}

// Byte length of the UTF-8 character starting at s[i] (input is already sanitized).
size_t charLen(const std::string& s, size_t i) {
  uint32_t cp;
  return decode(s, i, cp);
}

std::string trimRight(std::string s) {
  while (!s.empty() && s.back() == ' ') s.pop_back();
  return s;
}

std::string trimLeft(const std::string& s) {
  size_t i = 0;
  while (i < s.size() && s[i] == ' ') ++i;
  return s.substr(i);
}

// Longest whole-character start of s that fits in maxW (may be empty).
size_t fitBytes(const std::string& s, int maxW, const Measure& m) {
  size_t good = 0;
  for (size_t i = 0; i < s.size();) {
    const size_t next = i + charLen(s, i);
    if (m(s.substr(0, next)) > maxW) break;
    good = i = next;
  }
  return good;
}

}  // namespace

std::string sanitizeForFont(const std::string& utf8) {
  std::string out;
  out.reserve(utf8.size());
  for (size_t i = 0; i < utf8.size();) {
    uint32_t cp;
    const size_t len = decode(utf8, i, cp);
    if (cp != UINT32_MAX && fontHas(cp)) {
      out.append(utf8, i, len);
    } else {
      out += '?';
    }
    i += len;
  }
  return out;
}

std::string ellipsize(const std::string& s, int maxW, const Measure& m) {
  if (s.empty() || m(s) <= maxW) return s;
  std::string best;
  for (size_t i = 0; i < s.size();) {
    i += charLen(s, i);
    const std::string candidate = trimRight(s.substr(0, i)) + ELLIPSIS;
    if (m(candidate) > maxW) break;
    best = candidate;
  }
  return best;
}

std::vector<std::string> wrapTitle(const std::string& s, int maxW, const Measure& m) {
  if (s.empty()) return {};
  if (m(s) <= maxW) return {s};

  // Line 1: as many whole words as fit; if even the first word doesn't, split it.
  std::string line1;
  size_t used = 0;  // bytes of s consumed by line 1
  size_t pos = 0;
  while (pos < s.size()) {
    size_t end = s.find(' ', pos);
    if (end == std::string::npos) end = s.size();
    const std::string candidate = s.substr(0, end);
    if (m(trimRight(candidate)) > maxW) break;
    line1 = trimRight(candidate);
    used = end;
    pos = end + 1;
  }
  if (line1.empty()) {
    used = fitBytes(s, maxW, m);
    if (used == 0) used = charLen(s, 0);  // always make progress
    line1 = s.substr(0, used);
  }

  const std::string rest = trimLeft(s.substr(used));
  if (rest.empty()) return {line1};
  return {line1, ellipsize(rest, maxW, m)};
}
