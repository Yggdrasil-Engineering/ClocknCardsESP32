#pragma once

#include <stdint.h>

class TFT_eSPI;

// Shared RGB565 blit helpers for SD-loaded sprites.
class SpriteDraw {
 public:
  static void drawOpaque(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w,
                         int16_t h, const uint16_t* pixels);

  // Skips pixels matching chromaKey (default SPRITE_CHROMA_KEY_RGB565 / #FF00FF).
  static void drawChromaKey(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w,
                            int16_t h, const uint16_t* pixels,
                            uint16_t chromaKey);

  // Pivot at (cx, cy). Hand art should point up; angleRad matches ClockRenderer
  // positionAngle() — same direction as the procedural drawLine hand.
  static void drawChromaKeyRotated(TFT_eSPI& tft, int16_t cx, int16_t cy,
                                   int16_t w, int16_t h, const uint16_t* pixels,
                                   float angleRad, uint16_t chromaKey);
};
