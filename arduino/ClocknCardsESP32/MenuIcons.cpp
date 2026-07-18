#include "MenuIcons.h"
#include <math.h>

void drawMenuIcon(TFT_eSPI& tft, MenuIconId icon, int16_t cx, int16_t cy,
                  uint16_t color) {
  switch (icon) {
    case ICON_SOLO: {
      // Playing card
      tft.drawRoundRect(cx - 7, cy - 9, 14, 18, 2, color);
      tft.fillRect(cx - 5, cy - 7, 3, 3, color);
      tft.drawPixel(cx + 4, cy + 6, color);
      break;
    }
    case ICON_HOST: {
      // WiFi / broadcast arcs
      tft.fillCircle(cx, cy + 4, 2, color);
      tft.drawCircle(cx, cy + 4, 6, color);
      tft.drawCircle(cx, cy + 4, 9, color);
      break;
    }
    case ICON_JOIN: {
      // Two nodes + link
      tft.fillCircle(cx - 7, cy, 3, color);
      tft.fillCircle(cx + 7, cy, 3, color);
      tft.drawFastHLine(cx - 4, cy, 9, color);
      break;
    }
    case ICON_SETTINGS: {
      // Gear
      tft.drawCircle(cx, cy, 4, color);
      for (int i = 0; i < 6; i++) {
        float a = i * 3.14159f / 3.0f;
        int16_t x1 = cx + (int16_t)(cosf(a) * 7);
        int16_t y1 = cy + (int16_t)(sinf(a) * 7);
        int16_t x2 = cx + (int16_t)(cosf(a) * 10);
        int16_t y2 = cy + (int16_t)(sinf(a) * 10);
        tft.drawLine(x1, y1, x2, y2, color);
      }
      break;
    }
  }
}
