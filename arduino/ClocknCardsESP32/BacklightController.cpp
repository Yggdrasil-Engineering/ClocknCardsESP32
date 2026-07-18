#include "BacklightController.h"

#include <Arduino.h>
#if __has_include(<esp_idf_version.h>)
#include <esp_idf_version.h>
#endif

static BacklightController s_backlight;

BacklightController& backlight() { return s_backlight; }

void BacklightController::writePwm(uint8_t level) {
  constexpr uint32_t kMaxDuty = (1U << 12) - 1;
  const uint32_t duty = (kMaxDuty * (uint32_t)level) / 255U;
#if defined(ESP_IDF_VERSION_MAJOR) && ESP_IDF_VERSION_MAJOR >= 5
  ledcWrite(_pin, duty);
#else
  ledcWrite(kPwmChannel, duty);
#endif
}

void BacklightController::begin(uint8_t pin, uint8_t initialBrightness) {
  _pin = pin;
  constexpr uint32_t kFreq = 5000;
  constexpr uint8_t kBits = 12;

#if defined(ESP_IDF_VERSION_MAJOR) && ESP_IDF_VERSION_MAJOR >= 5
  ledcAttach(_pin, kFreq, kBits);
#else
  ledcSetup(kPwmChannel, kFreq, kBits);
  ledcAttachPin(_pin, kPwmChannel);
#endif

  setImmediate(initialBrightness);
}

void BacklightController::setImmediate(uint8_t level) {
  _brightness = level;
  _fading = false;
  writePwm(level);
}

void BacklightController::fadeTo(uint8_t target, uint16_t durationMs) {
  _fadeFrom = _brightness;
  _fadeTarget = target;
  _fadeDurationMs = durationMs > 0 ? durationMs : 1;
  _fadeStartMs = millis();
  _fading = true;
}

bool BacklightController::tickFade() {
  if (!_fading) {
    return false;
  }

  const unsigned long elapsed = millis() - _fadeStartMs;
  if (elapsed >= _fadeDurationMs) {
    _brightness = _fadeTarget;
    writePwm(_brightness);
    _fading = false;
    return false;
  }

  const float t = (float)elapsed / (float)_fadeDurationMs;
  const int16_t delta = (int16_t)_fadeTarget - (int16_t)_fadeFrom;
  _brightness = (uint8_t)((int16_t)_fadeFrom + (int16_t)(delta * t));
  writePwm(_brightness);
  return true;
}
