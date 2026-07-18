#include "DisplayManager.h"

namespace {

uint16_t dimColor565(uint16_t color, uint8_t num, uint8_t den) {
  const uint8_t r = ((color >> 11) & 0x1F) * num / den;
  const uint8_t g = ((color >> 5) & 0x3F) * num / den;
  const uint8_t b = (color & 0x1F) * num / den;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

uint16_t blendColor565(uint16_t from, uint16_t to, uint8_t amount) {
  if (amount == 0) {
    return from;
  }
  if (amount >= 255) {
    return to;
  }

  const uint8_t fr = (from >> 11) & 0x1F;
  const uint8_t fg = (from >> 5) & 0x3F;
  const uint8_t fb = from & 0x1F;
  const uint8_t tr = (to >> 11) & 0x1F;
  const uint8_t tg = (to >> 5) & 0x3F;
  const uint8_t tb = to & 0x1F;

  const uint8_t r = fr + (uint16_t)(tr - fr) * amount / 255;
  const uint8_t g = fg + (uint16_t)(tg - fg) * amount / 255;
  const uint8_t b = fb + (uint16_t)(tb - fb) * amount / 255;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

void drawGlowOutline(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w, int16_t h,
                     int16_t radius, uint16_t color) {
  tft.drawRoundRect(x - 2, y - 2, w + 4, h + 4, radius + 1,
                    dimColor565(color, 1, 5));
  tft.drawRoundRect(x - 1, y - 1, w + 2, h + 2, radius,
                    dimColor565(color, 1, 3));
  tft.drawRoundRect(x, y, w, h, radius, color);
}

}  // namespace

void DisplayManager::drawHeader(const char* title, const char* subtitle) {
  const int16_t cx = width() / 2;

  _tft.setTextColor(TFT_GOLD, TFT_BLACK);
  _tft.drawCentreString(title, cx, 8, 4);

  if (subtitle && subtitle[0] != '\0') {
    _tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    _tft.drawCentreString(subtitle, cx, 34, 2);
  }

  drawDivider(subtitle ? 50 : 40, TFT_NAVY);
}

void DisplayManager::drawFooter(const char* text, int16_t y) {
  _tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  _tft.drawCentreString(text, width() / 2, y, 2);
}

void DisplayManager::drawDivider(int16_t y, uint16_t color) {
  _tft.drawFastHLine(16, y, width() - 32, color);
}

void DisplayManager::drawMenuButton(const UiRect& rect, const char* line1,
                                    const char* line2, MenuIconId icon,
                                    uint16_t fillColor, uint16_t borderColor,
                                    uint16_t textColor, uint8_t font,
                                    uint8_t highlight) {
  const int16_t radius = 5;

  if (highlight > 0) {
    fillColor = blendColor565(fillColor, 0x2104, highlight);
    borderColor = blendColor565(borderColor, TFT_WHITE, highlight);
  }

  _tft.fillRoundRect(rect.x, rect.y, rect.w, rect.h, radius, fillColor);
  drawGlowOutline(_tft, rect.x, rect.y, rect.w, rect.h, radius, borderColor);

  // Center icon + label as one block on the button's X axis
  const int16_t cx = rect.x + rect.w / 2;
  const int16_t iconX = cx - 22;
  const int16_t textX = cx + 12;
  const int16_t iconY = rect.y + rect.h / 2;
  const int16_t textY = rect.y + rect.h / 2;

  drawMenuIcon(_tft, icon, iconX, iconY, borderColor);

  _tft.setTextColor(textColor);
  _tft.setTextDatum(MC_DATUM);

  if (line2 && line2[0] != '\0') {
    _tft.drawString(line1, textX, textY - 8, font);
    _tft.drawString(line2, textX, textY + 8, font);
  } else {
    _tft.drawString(line1, textX, textY, font);
  }

  _tft.setTextDatum(TL_DATUM);
}
