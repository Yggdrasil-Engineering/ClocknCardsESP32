#include "SpriteDraw.h"

#include <TFT_eSPI.h>
#include <math.h>

#include "config.h"

void SpriteDraw::drawOpaque(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w,
                            int16_t h, const uint16_t* pixels) {
  const bool swap = tft.getSwapBytes();
  tft.setSwapBytes(true);
  tft.pushImage(x, y, w, h, pixels);
  tft.setSwapBytes(swap);
}

void SpriteDraw::drawChromaKey(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w,
                               int16_t h, const uint16_t* pixels,
                               uint16_t chromaKey) {
  const bool swap = tft.getSwapBytes();
  tft.setSwapBytes(true);
  tft.pushImage(x, y, w, h, pixels, chromaKey);
  tft.setSwapBytes(swap);
}

void SpriteDraw::drawChromaKeyRotated(TFT_eSPI& tft, int16_t cx, int16_t cy,
                                      int16_t w, int16_t h,
                                      const uint16_t* pixels, float angleRad,
                                      uint16_t chromaKey) {
  const float sinA = sinf(angleRad);
  const float cosA = cosf(angleRad);
  const int16_t halfW = (int16_t)(w / 2);
  const int16_t halfH = (int16_t)(h / 2);

  for (int16_t sy = 0; sy < h; sy++) {
    const int16_t dy = (int16_t)(sy - halfH);
    const uint16_t* row = pixels + (size_t)sy * (size_t)w;

    for (int16_t sx = 0; sx < w; sx++) {
      const uint16_t color = row[sx];
      if (color == chromaKey) {
        continue;
      }

      const int16_t dx = (int16_t)(sx - halfW);
      const int16_t px =
          (int16_t)lroundf(cx + (dx * sinA) - (dy * cosA));
      const int16_t py =
          (int16_t)lroundf(cy - (dx * cosA) - (dy * sinA));
      tft.drawPixel(px, py, color);
    }
  }
}
