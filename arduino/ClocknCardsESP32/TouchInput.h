#pragma once

#include <Arduino.h>
#include "CYDTouchInput.h"

#ifndef TOUCH_DEBOUNCE_MS
#define TOUCH_DEBOUNCE_MS 250
#endif

#ifndef TOUCH_MIN_HOLD_MS
#define TOUCH_MIN_HOLD_MS 40
#endif

// Debounced tap detector — call update() once per frame with the current touch sample.
class TouchInput {
 public:
  bool update(bool down, const CYDTouchPoint& point, CYDTouchPoint& tapOut) {
    tapOut = CYDTouchPoint{};
    const unsigned long now = millis();

    if (down) {
      _lastPoint = point;
      if (!_tracking) {
        _tracking = true;
        _downMs = now;
      }
      return false;
    }

    if (!_tracking) {
      return false;
    }

    _tracking = false;
    const unsigned long hold = now - _downMs;

    if (hold < TOUCH_MIN_HOLD_MS) {
      return false;
    }
    if (now - _lastTapMs < TOUCH_DEBOUNCE_MS) {
      return false;
    }

    _lastTapMs = now;
    tapOut = _lastPoint;
    return true;
  }

  bool isTracking() const { return _tracking; }

 private:
  bool _tracking = false;
  unsigned long _downMs = 0;
  unsigned long _lastTapMs = 0;
  CYDTouchPoint _lastPoint;
};
