#include "touch.h"

#include <SPI.h>
#include <XPT2046_Touchscreen.h>

namespace {
// Touch has its own SPI bus on the CYD (the display uses HSPI).
constexpr int T_CLK = 25, T_MISO = 39, T_MOSI = 32, T_CS = 33, T_IRQ = 36;

SPIClass touchSpi(VSPI);
XPT2046_Touchscreen ts(T_CS, T_IRQ);
}  // namespace

void touchBegin() {
  touchSpi.begin(T_CLK, T_MISO, T_MOSI, T_CS);
  ts.begin(touchSpi);  // library's default rotation: the calibration was measured with it
}

bool touchRead(int& rawX, int& rawY) {
  if (!ts.touched()) return false;  // uses the library's pressure threshold
  const TS_Point p = ts.getPoint();
  rawX = p.x;
  rawY = p.y;
  return true;
}
