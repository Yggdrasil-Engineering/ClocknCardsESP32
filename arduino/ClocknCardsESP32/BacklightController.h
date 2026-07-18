#pragma once

#include <stdint.h>

class BacklightController {
 public:
  static constexpr uint8_t kDefaultPin = 21;
  static constexpr uint8_t kFullBrightness = 255;

  void begin(uint8_t pin = kDefaultPin,
             uint8_t initialBrightness = kFullBrightness);
  void setImmediate(uint8_t brightness);
  void fadeTo(uint8_t target, uint16_t durationMs);
  bool tickFade();
  bool isFading() const { return _fading; }
  uint8_t brightness() const { return _brightness; }

 private:
  void writePwm(uint8_t brightness);

  uint8_t _pin = kDefaultPin;
  uint8_t _brightness = kFullBrightness;
  uint8_t _fadeFrom = kFullBrightness;
  uint8_t _fadeTarget = kFullBrightness;
  unsigned long _fadeStartMs = 0;
  uint16_t _fadeDurationMs = 0;
  bool _fading = false;
#if !defined(ESP_IDF_VERSION_MAJOR) || ESP_IDF_VERSION_MAJOR < 5
  static constexpr uint8_t kPwmChannel = 0;
#endif
};

BacklightController& backlight();
