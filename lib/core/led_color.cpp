#include "led_color.h"

#include "pattern.h"

namespace {
constexpr uint32_t ROW_RGB[ROWS] = {0xD85A30, 0x1D9E75, 0xEF9F27, 0xD4537E};
}

uint32_t rowColorRgb(int row) { return (row >= 0 && row < ROWS) ? ROW_RGB[row] : 0; }

uint16_t rowColor565(int row) {
  const uint32_t c = rowColorRgb(row);
  const uint8_t r = c >> 16, g = c >> 8, b = c;
  return uint16_t(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

uint32_t ledColorFor(uint8_t rowsMask) {
  uint32_t r = 0, g = 0, b = 0, n = 0;
  for (int row = 0; row < ROWS; ++row) {
    if (!((rowsMask >> row) & 1u)) continue;
    const uint32_t c = ROW_RGB[row];
    r += c >> 16;
    g += (c >> 8) & 0xFF;
    b += c & 0xFF;
    ++n;
  }
  if (n == 0) return 0;
  return ((r / n) << 16) | ((g / n) << 8) | (b / n);
}
