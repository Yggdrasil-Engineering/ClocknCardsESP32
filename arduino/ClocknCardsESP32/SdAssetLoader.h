#pragma once

#include <SPI.h>

#include <stddef.h>
#include <stdint.h>

class TFT_eSPI;

// CYD microSD on VSPI (touch uses bitbang SPI — no bus conflict).
class SdAssetLoader {
 public:
  static constexpr const char* kAssetRoot = "/clockncards";

  bool begin();
  void end();
  bool isReady() const { return _ready; }

  // Loads an uncompressed 8-, 16-, or 24-bit BMP into a heap RGB565 buffer.
  // transparentPaletteIndex: for 8-bit BMPs, this palette slot becomes
  // SPRITE_CHROMA_KEY_RGB565 (-1 = map all palette entries literally).
  // Cards and chroma scene layers pass SPRITE_CHROMA_PALETTE_INDEX (51).
  // Caller must free with freeRgb565().
  bool loadBmpRgb565(const char* path, uint16_t*& pixels, int16_t& w, int16_t& h,
                     int16_t transparentPaletteIndex = -1);
  // decimate: 1 = full size, 2 = half (1/4 RAM), etc.
  bool loadBmpRgb565Decimated(const char* path, uint16_t*& pixels, int16_t& w,
                              int16_t& h, uint8_t decimate,
                              int16_t transparentPaletteIndex = -1);

  // Draw BMP directly to the display (row-at-a-time, no full-image RAM buffer).
  bool peekBmpSize(const char* path, int16_t& w, int16_t& h);
  bool blitBmpRgb565(TFT_eSPI& tft, int16_t dstX, int16_t dstY, const char* path,
                     int16_t& w, int16_t& h,
                     int16_t transparentPaletteIndex = -1);
  // Blit a sub-rectangle of a BMP (src* coords are top-left of the image).
  bool blitBmpRegion(TFT_eSPI& tft, const char* path, int16_t srcX, int16_t srcY,
                     int16_t regionW, int16_t regionH, int16_t dstX,
                     int16_t dstY);

  static void freeRgb565(uint16_t* pixels);

 private:
  bool _ready = false;
  SPIClass _sdSpi{VSPI};  // must persist — SD.begin keeps a reference
};

SdAssetLoader& sdAssets();
