#pragma once

#include <TFT_eSPI.h>

enum MenuIconId : uint8_t {
  ICON_SOLO = 0,
  ICON_HOST,
  ICON_JOIN,
  ICON_SETTINGS,
};

// Simple vector icons (no bitmap assets) for menu buttons.
void drawMenuIcon(TFT_eSPI& tft, MenuIconId icon, int16_t cx, int16_t cy,
                  uint16_t color);
