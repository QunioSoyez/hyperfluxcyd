#include "touch.h"

#include <SPI.h>
#include <XPT2046_Touchscreen.h>

#include "board.h"

namespace {
SPIClass touchSpi(VSPI);  // the display uses HSPI
XPT2046_Touchscreen ts(PIN_TOUCH_CS, PIN_TOUCH_IRQ);
}  // namespace

void touchBegin() {
  touchSpi.begin(PIN_TOUCH_CLK, PIN_TOUCH_MISO, PIN_TOUCH_MOSI, PIN_TOUCH_CS);
  ts.begin(touchSpi);  // library's default rotation: the calibration was measured with it
}

void touchPause() { touchSpi.end(); }

void touchResume() { touchSpi.begin(PIN_TOUCH_CLK, PIN_TOUCH_MISO, PIN_TOUCH_MOSI, PIN_TOUCH_CS); }

bool touchRead(int& rawX, int& rawY) {
  if (!ts.touched()) return false;  // uses the library's pressure threshold
  const TS_Point p = ts.getPoint();
  rawX = p.x;
  rawY = p.y;
  return true;
}
