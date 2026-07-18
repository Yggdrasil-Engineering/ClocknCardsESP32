#pragma once

#include <TFT_eSPI.h>
#include "UiRect.h"
#include "MenuIcons.h"

class DisplayManager {
 public:
  explicit DisplayManager(TFT_eSPI& tft) : _tft(tft) {}

  void begin(uint8_t rotation = 1) {
    _tft.init();
    _tft.setRotation(rotation);
  }

  TFT_eSPI& tft() { return _tft; }

  int16_t width() const { return _tft.width(); }
  int16_t height() const { return _tft.height(); }

  void fillBackground(uint16_t color = TFT_BLACK) {
    _tft.fillScreen(color);
  }

  void drawHeader(const char* title, const char* subtitle = nullptr);
  void drawFooter(const char* text, int16_t y);
  void drawDivider(int16_t y, uint16_t color = TFT_DARKGREY);

  void drawMenuButton(const UiRect& rect, const char* line1,
                      const char* line2, MenuIconId icon,
                      uint16_t fillColor, uint16_t borderColor,
                      uint16_t textColor, uint8_t font = 2,
                      uint8_t highlight = 0);

 private:
  TFT_eSPI& _tft;
};
