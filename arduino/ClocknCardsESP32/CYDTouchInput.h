#pragma once

#include <XPT2046_Bitbang.h>

// CYD2USB XPT2046 over software SPI (bitbang) so HSPI stays free for the
// display and VSPI for microSD. Pin map / bitbang approach informed by
// ESP32-Cheap-Yellow-Display and ESP32-Marauder-Cheap-Yellow-Display.
// Driver: XPT2046_Bitbang_Slim (TheNitek).

#define CYD_TOUCH_IRQ  36
#define CYD_TOUCH_MOSI 32
#define CYD_TOUCH_MISO 39
#define CYD_TOUCH_CLK  25
#define CYD_TOUCH_CS   33

#ifndef CYD_TOUCH_Z_THRESHOLD
#define CYD_TOUCH_Z_THRESHOLD 150
#endif

#ifndef CYD_TOUCH_X_MIN
#define CYD_TOUCH_X_MIN 200
#endif
#ifndef CYD_TOUCH_X_MAX
#define CYD_TOUCH_X_MAX 3700
#endif
#ifndef CYD_TOUCH_Y_MIN
#define CYD_TOUCH_Y_MIN 240
#endif
#ifndef CYD_TOUCH_Y_MAX
#define CYD_TOUCH_Y_MAX 3800
#endif

struct CYDTouchPoint {
  uint16_t x = 0;
  uint16_t y = 0;
  uint16_t xRaw = 0;
  uint16_t yRaw = 0;
  uint16_t zRaw = 0;
  bool valid = false;
};

class CYDTouchInput {
 public:
  CYDTouchInput(uint16_t screenWidth = 320, uint16_t screenHeight = 240)
      : _ts(CYD_TOUCH_MOSI, CYD_TOUCH_MISO, CYD_TOUCH_CLK, CYD_TOUCH_CS,
            screenWidth, screenHeight) {}

  void begin() {
    pinMode(CYD_TOUCH_IRQ, INPUT);
    _ts.begin();
    _ts.setCalibration(CYD_TOUCH_X_MIN, CYD_TOUCH_X_MAX,
                       CYD_TOUCH_Y_MIN, CYD_TOUCH_Y_MAX);
  }

  CYDTouchPoint sampleRaw() {
    CYDTouchPoint out;
    TouchPoint p = _ts.getTouch();
    out.x = p.x;
    out.y = p.y;
    out.xRaw = p.xRaw;
    out.yRaw = p.yRaw;
    out.zRaw = p.zRaw;
    out.valid = (p.zRaw > 0);
    return out;
  }

  bool isPenDown() const {
    return digitalRead(CYD_TOUCH_IRQ) == LOW;
  }

  static bool isIdleNoise(const TouchPoint &p) {
    return (p.xRaw < 30 && p.yRaw > 900 && p.yRaw < 2300 &&
            p.zRaw < 250);
  }

  bool read(CYDTouchPoint &out) {
    out = CYDTouchPoint{};

    TouchPoint p = _ts.getTouch();
    if (p.zRaw < CYD_TOUCH_Z_THRESHOLD) {
      return false;
    }

    if (isIdleNoise(p)) {
      return false;
    }

    out.x = p.x;
    out.y = p.y;
    out.xRaw = p.xRaw;
    out.yRaw = p.yRaw;
    out.zRaw = p.zRaw;
    out.valid = true;
    return true;
  }

 private:
  XPT2046_Bitbang _ts;
};
