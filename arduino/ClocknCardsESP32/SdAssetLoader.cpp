#include "SdAssetLoader.h"

#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"

namespace {

SdAssetLoader g_sdAssets;

uint16_t rgb888To565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

bool readExact(File& file, void* buf, size_t len) {
  return file.read((uint8_t*)buf, len) == len;
}

uint32_t readLe32(const uint8_t* bytes) {
  return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) |
         ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

uint16_t readLe16(const uint8_t* bytes) {
  return (uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8);
}

}  // namespace

SdAssetLoader& sdAssets() { return g_sdAssets; }

bool SdAssetLoader::begin() {
  end();

  pinMode(CYD_SD_CS, OUTPUT);
  digitalWrite(CYD_SD_CS, HIGH);

  if (!SD.begin(CYD_SD_CS, _sdSpi, 25000000)) {
    return false;
  }

  if (SD.cardType() == CARD_NONE) {
    SD.end();
    return false;
  }

  _ready = true;
  return true;
}

void SdAssetLoader::end() {
  if (_ready) {
    SD.end();
  }
  _ready = false;
}

void SdAssetLoader::freeRgb565(uint16_t* pixels) {
  if (pixels) {
    free(pixels);
  }
}

bool SdAssetLoader::loadBmpRgb565(const char* path, uint16_t*& pixels,
                                  int16_t& w, int16_t& h,
                                  int16_t transparentPaletteIndex) {
  pixels = nullptr;
  w = 0;
  h = 0;

  if (!_ready || !path) {
    return false;
  }

  File file = SD.open(path, FILE_READ);
  if (!file) {
    return false;
  }

  uint8_t fileHeader[14];
  if (!readExact(file, fileHeader, sizeof(fileHeader))) {
    file.close();
    return false;
  }

  if (fileHeader[0] != 'B' || fileHeader[1] != 'M') {
    file.close();
    return false;
  }

  const uint32_t dataOffset = readLe32(fileHeader + 10);

  uint8_t dibHeader[40];
  if (!readExact(file, dibHeader, sizeof(dibHeader))) {
    file.close();
    return false;
  }

  const int32_t bmpW = (int32_t)readLe32(dibHeader + 4);
  const int32_t bmpH = (int32_t)readLe32(dibHeader + 8);
  const uint16_t bpp = readLe16(dibHeader + 14);
  const uint32_t compression = readLe32(dibHeader + 16);

  if (bmpW <= 0 || bmpH <= 0 || bmpW > 512 || bmpH > 512) {
    file.close();
    return false;
  }

  if (compression != 0) {
    file.close();
    return false;
  }

  if (bpp != 8 && bpp != 16 && bpp != 24) {
    file.close();
    return false;
  }

  uint16_t palette565[256];
  uint16_t paletteCount = 0;

  if (bpp == 8) {
    int32_t numColors = (int32_t)readLe32(dibHeader + 32);
    if (numColors == 0) {
      numColors = 256;
    }
    if (numColors <= 0 || numColors > 256) {
      file.close();
      return false;
    }

    paletteCount = (uint16_t)numColors;
    for (uint16_t i = 0; i < paletteCount; i++) {
      uint8_t entry[4];
      if (!readExact(file, entry, sizeof(entry))) {
        file.close();
        return false;
      }
      palette565[i] = rgb888To565(entry[2], entry[1], entry[0]);
    }
  }

  if (!file.seek(dataOffset)) {
    file.close();
    return false;
  }

  const int16_t outW = (int16_t)bmpW;
  const int16_t outH = (int16_t)bmpH;
  const size_t pixelCount = (size_t)outW * (size_t)outH;
  uint16_t* buffer = (uint16_t*)malloc(pixelCount * sizeof(uint16_t));
  if (!buffer) {
    file.close();
    return false;
  }

  const uint32_t rowStride = (uint32_t)(((bpp * outW + 31) / 32) * 4);
  uint8_t* rowBuf = (uint8_t*)malloc(rowStride);
  if (!rowBuf) {
    free(buffer);
    file.close();
    return false;
  }

  const uint8_t transparentIndex =
      (transparentPaletteIndex >= 0 && transparentPaletteIndex <= 255)
          ? (uint8_t)transparentPaletteIndex
          : 255;
  const bool usePaletteTransparency = transparentPaletteIndex >= 0;

  for (int16_t row = 0; row < outH; row++) {
    const int16_t srcRow = (int16_t)(outH - 1 - row);
    if (!file.seek(dataOffset + (uint32_t)srcRow * rowStride)) {
      free(rowBuf);
      free(buffer);
      file.close();
      return false;
    }
    if (!readExact(file, rowBuf, rowStride)) {
      free(rowBuf);
      free(buffer);
      file.close();
      return false;
    }

    uint16_t* dst = buffer + (size_t)row * (size_t)outW;
    if (bpp == 8) {
      for (int16_t col = 0; col < outW; col++) {
        const uint8_t idx = rowBuf[col];
        if (usePaletteTransparency && idx == transparentIndex) {
          dst[col] = SPRITE_CHROMA_KEY_RGB565;
        } else if (idx < paletteCount) {
          dst[col] = palette565[idx];
        } else {
          dst[col] = 0;
        }
      }
    } else if (bpp == 24) {
      for (int16_t col = 0; col < outW; col++) {
        const size_t i = (size_t)col * 3;
        dst[col] = rgb888To565(rowBuf[i + 2], rowBuf[i + 1], rowBuf[i]);
      }
    } else {
      for (int16_t col = 0; col < outW; col++) {
        const size_t i = (size_t)col * 2;
        dst[col] = (uint16_t)(rowBuf[i] | ((uint16_t)rowBuf[i + 1] << 8));
      }
    }
  }

  free(rowBuf);
  file.close();

  pixels = buffer;
  w = outW;
  h = outH;
  return true;
}

bool SdAssetLoader::loadBmpRgb565Decimated(const char* path, uint16_t*& pixels,
                                           int16_t& w, int16_t& h,
                                           uint8_t decimate,
                                           int16_t transparentPaletteIndex) {
  pixels = nullptr;
  w = 0;
  h = 0;

  if (decimate <= 1) {
    return loadBmpRgb565(path, pixels, w, h, transparentPaletteIndex);
  }

  if (!_ready || !path) {
    return false;
  }

  File file = SD.open(path, FILE_READ);
  if (!file) {
    return false;
  }

  uint8_t fileHeader[14];
  if (!readExact(file, fileHeader, sizeof(fileHeader))) {
    file.close();
    return false;
  }

  if (fileHeader[0] != 'B' || fileHeader[1] != 'M') {
    file.close();
    return false;
  }

  const uint32_t dataOffset = readLe32(fileHeader + 10);

  uint8_t dibHeader[40];
  if (!readExact(file, dibHeader, sizeof(dibHeader))) {
    file.close();
    return false;
  }

  const int32_t bmpW = (int32_t)readLe32(dibHeader + 4);
  const int32_t bmpH = (int32_t)readLe32(dibHeader + 8);
  const uint16_t bpp = readLe16(dibHeader + 14);
  const uint32_t compression = readLe32(dibHeader + 16);

  if (bmpW <= 0 || bmpH <= 0 || bmpW > 512 || bmpH > 512) {
    file.close();
    return false;
  }

  if (compression != 0 || (bpp != 8 && bpp != 16 && bpp != 24)) {
    file.close();
    return false;
  }

  uint16_t palette565[256];
  uint16_t paletteCount = 0;

  if (bpp == 8) {
    int32_t numColors = (int32_t)readLe32(dibHeader + 32);
    if (numColors == 0) {
      numColors = 256;
    }
    if (numColors <= 0 || numColors > 256) {
      file.close();
      return false;
    }

    paletteCount = (uint16_t)numColors;
    for (uint16_t i = 0; i < paletteCount; i++) {
      uint8_t entry[4];
      if (!readExact(file, entry, sizeof(entry))) {
        file.close();
        return false;
      }
      palette565[i] = rgb888To565(entry[2], entry[1], entry[0]);
    }
  }

  if (!file.seek(dataOffset)) {
    file.close();
    return false;
  }

  const int16_t outW = (int16_t)(bmpW / decimate);
  const int16_t outH = (int16_t)(bmpH / decimate);
  if (outW <= 0 || outH <= 0) {
    file.close();
    return false;
  }

  const size_t pixelCount = (size_t)outW * (size_t)outH;
  uint16_t* buffer = (uint16_t*)malloc(pixelCount * sizeof(uint16_t));
  if (!buffer) {
    file.close();
    return false;
  }

  const uint32_t rowStride = (uint32_t)(((bpp * bmpW + 31) / 32) * 4);
  uint8_t* rowBuf = (uint8_t*)malloc(rowStride);
  if (!rowBuf) {
    free(buffer);
    file.close();
    return false;
  }

  const uint8_t transparentIndex =
      (transparentPaletteIndex >= 0 && transparentPaletteIndex <= 255)
          ? (uint8_t)transparentPaletteIndex
          : 255;
  const bool usePaletteTransparency = transparentPaletteIndex >= 0;

  for (int16_t row = 0; row < outH; row++) {
    const int16_t fileRow = (int16_t)(bmpH - 1 - row * decimate);
    if (!file.seek(dataOffset + (uint32_t)fileRow * rowStride) ||
        !readExact(file, rowBuf, rowStride)) {
      free(rowBuf);
      free(buffer);
      file.close();
      return false;
    }

    uint16_t* dst = buffer + (size_t)row * (size_t)outW;
    if (bpp == 8) {
      for (int16_t col = 0; col < outW; col++) {
        const int16_t srcCol = (int16_t)(col * decimate);
        const uint8_t idx = rowBuf[srcCol];
        if (usePaletteTransparency && idx == transparentIndex) {
          dst[col] = SPRITE_CHROMA_KEY_RGB565;
        } else if (idx < paletteCount) {
          dst[col] = palette565[idx];
        } else {
          dst[col] = 0;
        }
      }
    } else if (bpp == 24) {
      for (int16_t col = 0; col < outW; col++) {
        const size_t i = (size_t)(col * decimate) * 3;
        dst[col] = rgb888To565(rowBuf[i + 2], rowBuf[i + 1], rowBuf[i]);
      }
    } else {
      for (int16_t col = 0; col < outW; col++) {
        const size_t i = (size_t)(col * decimate) * 2;
        dst[col] = (uint16_t)(rowBuf[i] | ((uint16_t)rowBuf[i + 1] << 8));
      }
    }
  }

  free(rowBuf);
  file.close();

  pixels = buffer;
  w = outW;
  h = outH;
  return true;
}

bool SdAssetLoader::peekBmpSize(const char* path, int16_t& w, int16_t& h) {
  w = 0;
  h = 0;

  if (!_ready || !path) {
    return false;
  }

  File file = SD.open(path, FILE_READ);
  if (!file) {
    return false;
  }

  uint8_t fileHeader[14];
  if (!readExact(file, fileHeader, sizeof(fileHeader))) {
    file.close();
    return false;
  }

  if (fileHeader[0] != 'B' || fileHeader[1] != 'M') {
    file.close();
    return false;
  }

  uint8_t dibHeader[40];
  if (!readExact(file, dibHeader, sizeof(dibHeader))) {
    file.close();
    return false;
  }

  const int32_t bmpW = (int32_t)readLe32(dibHeader + 4);
  const int32_t bmpH = (int32_t)readLe32(dibHeader + 8);
  const uint32_t compression = readLe32(dibHeader + 16);
  const uint16_t bpp = readLe16(dibHeader + 14);

  file.close();

  if (bmpW <= 0 || bmpH <= 0 || bmpW > 512 || bmpH > 512) {
    return false;
  }
  if (compression != 0 || (bpp != 8 && bpp != 16 && bpp != 24)) {
    return false;
  }

  w = (int16_t)bmpW;
  h = (int16_t)bmpH;
  return true;
}

bool SdAssetLoader::blitBmpRgb565(TFT_eSPI& tft, int16_t dstX, int16_t dstY,
                                  const char* path, int16_t& w, int16_t& h,
                                  int16_t transparentPaletteIndex) {
  w = 0;
  h = 0;

  if (!_ready || !path) {
    return false;
  }

  File file = SD.open(path, FILE_READ);
  if (!file) {
    return false;
  }

  uint8_t fileHeader[14];
  if (!readExact(file, fileHeader, sizeof(fileHeader))) {
    file.close();
    return false;
  }

  if (fileHeader[0] != 'B' || fileHeader[1] != 'M') {
    file.close();
    return false;
  }

  const uint32_t dataOffset = readLe32(fileHeader + 10);

  uint8_t dibHeader[40];
  if (!readExact(file, dibHeader, sizeof(dibHeader))) {
    file.close();
    return false;
  }

  const int32_t bmpW = (int32_t)readLe32(dibHeader + 4);
  const int32_t bmpH = (int32_t)readLe32(dibHeader + 8);
  const uint16_t bpp = readLe16(dibHeader + 14);
  const uint32_t compression = readLe32(dibHeader + 16);

  if (bmpW <= 0 || bmpH <= 0 || bmpW > 512 || bmpH > 512) {
    file.close();
    return false;
  }

  if (compression != 0 || (bpp != 8 && bpp != 16 && bpp != 24)) {
    file.close();
    return false;
  }

  uint16_t palette565[256];
  uint16_t paletteCount = 0;

  if (bpp == 8) {
    int32_t numColors = (int32_t)readLe32(dibHeader + 32);
    if (numColors == 0) {
      numColors = 256;
    }
    if (numColors <= 0 || numColors > 256) {
      file.close();
      return false;
    }

    paletteCount = (uint16_t)numColors;
    for (uint16_t i = 0; i < paletteCount; i++) {
      uint8_t entry[4];
      if (!readExact(file, entry, sizeof(entry))) {
        file.close();
        return false;
      }
      palette565[i] = rgb888To565(entry[2], entry[1], entry[0]);
    }
  }

  if (!file.seek(dataOffset)) {
    file.close();
    return false;
  }

  const int16_t outW = (int16_t)bmpW;
  const int16_t outH = (int16_t)bmpH;
  const uint32_t rowStride = (uint32_t)(((bpp * outW + 31) / 32) * 4);

  uint8_t* rowBuf = (uint8_t*)malloc(rowStride);
  uint16_t* line565 = (uint16_t*)malloc((size_t)outW * sizeof(uint16_t));
  if (!rowBuf || !line565) {
    free(rowBuf);
    free(line565);
    file.close();
    return false;
  }

  const uint8_t transparentIndex =
      (transparentPaletteIndex >= 0 && transparentPaletteIndex <= 255)
          ? (uint8_t)transparentPaletteIndex
          : 255;
  const bool usePaletteTransparency = transparentPaletteIndex >= 0;
  const bool useChromaBlit = transparentPaletteIndex >= 0;

  const bool swap = tft.getSwapBytes();
  tft.setSwapBytes(true);

  for (int16_t row = 0; row < outH; row++) {
    const int16_t srcRow = (int16_t)(outH - 1 - row);
    if (!file.seek(dataOffset + (uint32_t)srcRow * rowStride) ||
        !readExact(file, rowBuf, rowStride)) {
      free(rowBuf);
      free(line565);
      file.close();
      tft.setSwapBytes(swap);
      return false;
    }

    if (bpp == 8) {
      for (int16_t col = 0; col < outW; col++) {
        const uint8_t idx = rowBuf[col];
        if (usePaletteTransparency && idx == transparentIndex) {
          line565[col] = SPRITE_CHROMA_KEY_RGB565;
        } else if (idx < paletteCount) {
          line565[col] = palette565[idx];
        } else {
          line565[col] = 0;
        }
      }
    } else if (bpp == 24) {
      for (int16_t col = 0; col < outW; col++) {
        const size_t i = (size_t)col * 3;
        line565[col] = rgb888To565(rowBuf[i + 2], rowBuf[i + 1], rowBuf[i]);
      }
    } else {
      for (int16_t col = 0; col < outW; col++) {
        const size_t i = (size_t)col * 2;
        line565[col] = (uint16_t)(rowBuf[i] | ((uint16_t)rowBuf[i + 1] << 8));
      }
    }

    if (useChromaBlit) {
      tft.pushImage(dstX, (int16_t)(dstY + row), outW, 1, line565,
                    SPRITE_CHROMA_KEY_RGB565);
    } else {
      tft.pushImage(dstX, (int16_t)(dstY + row), outW, 1, line565);
    }
  }

  tft.setSwapBytes(swap);
  free(rowBuf);
  free(line565);
  file.close();

  w = outW;
  h = outH;
  return true;
}

bool SdAssetLoader::blitBmpRegion(TFT_eSPI& tft, const char* path, int16_t srcX,
                                  int16_t srcY, int16_t regionW,
                                  int16_t regionH, int16_t dstX,
                                  int16_t dstY) {
  if (!_ready || !path || regionW <= 0 || regionH <= 0) {
    return false;
  }

  File file = SD.open(path, FILE_READ);
  if (!file) {
    return false;
  }

  uint8_t fileHeader[14];
  if (!readExact(file, fileHeader, sizeof(fileHeader))) {
    file.close();
    return false;
  }

  if (fileHeader[0] != 'B' || fileHeader[1] != 'M') {
    file.close();
    return false;
  }

  const uint32_t dataOffset = readLe32(fileHeader + 10);

  uint8_t dibHeader[40];
  if (!readExact(file, dibHeader, sizeof(dibHeader))) {
    file.close();
    return false;
  }

  const int32_t bmpW = (int32_t)readLe32(dibHeader + 4);
  const int32_t bmpH = (int32_t)readLe32(dibHeader + 8);
  const uint16_t bpp = readLe16(dibHeader + 14);
  const uint32_t compression = readLe32(dibHeader + 16);

  if (bmpW <= 0 || bmpH <= 0 || bmpW > 512 || bmpH > 512) {
    file.close();
    return false;
  }

  if (compression != 0 || (bpp != 8 && bpp != 16 && bpp != 24)) {
    file.close();
    return false;
  }

  const int16_t outW = (int16_t)bmpW;
  const int16_t outH = (int16_t)bmpH;

  if (srcX < 0 || srcY < 0 || srcX >= outW || srcY >= outH) {
    file.close();
    return false;
  }

  const int16_t clipW = (int16_t)min((int)regionW, (int)(outW - srcX));
  const int16_t clipH = (int16_t)min((int)regionH, (int)(outH - srcY));
  if (clipW <= 0 || clipH <= 0) {
    file.close();
    return false;
  }

  uint16_t palette565[256];
  uint16_t paletteCount = 0;

  if (bpp == 8) {
    int32_t numColors = (int32_t)readLe32(dibHeader + 32);
    if (numColors == 0) {
      numColors = 256;
    }
    if (numColors <= 0 || numColors > 256) {
      file.close();
      return false;
    }

    paletteCount = (uint16_t)numColors;
    for (uint16_t i = 0; i < paletteCount; i++) {
      uint8_t entry[4];
      if (!readExact(file, entry, sizeof(entry))) {
        file.close();
        return false;
      }
      palette565[i] = rgb888To565(entry[2], entry[1], entry[0]);
    }
  }

  if (!file.seek(dataOffset)) {
    file.close();
    return false;
  }

  const uint32_t rowStride = (uint32_t)(((bpp * outW + 31) / 32) * 4);

  uint8_t* rowBuf = (uint8_t*)malloc(rowStride);
  uint16_t* line565 = (uint16_t*)malloc((size_t)clipW * sizeof(uint16_t));
  if (!rowBuf || !line565) {
    free(rowBuf);
    free(line565);
    file.close();
    return false;
  }

  const bool swap = tft.getSwapBytes();
  tft.setSwapBytes(true);

  for (int16_t row = 0; row < clipH; row++) {
    const int16_t srcRow = (int16_t)(srcY + row);
    const int16_t fileRow = (int16_t)(outH - 1 - srcRow);
    if (!file.seek(dataOffset + (uint32_t)fileRow * rowStride) ||
        !readExact(file, rowBuf, rowStride)) {
      free(rowBuf);
      free(line565);
      file.close();
      tft.setSwapBytes(swap);
      return false;
    }

    if (bpp == 8) {
      for (int16_t col = 0; col < clipW; col++) {
        const uint8_t idx = rowBuf[srcX + col];
        line565[col] = (idx < paletteCount) ? palette565[idx] : 0;
      }
    } else if (bpp == 24) {
      for (int16_t col = 0; col < clipW; col++) {
        const size_t i = (size_t)(srcX + col) * 3;
        line565[col] = rgb888To565(rowBuf[i + 2], rowBuf[i + 1], rowBuf[i]);
      }
    } else {
      for (int16_t col = 0; col < clipW; col++) {
        const size_t i = (size_t)(srcX + col) * 2;
        line565[col] = (uint16_t)(rowBuf[i] | ((uint16_t)rowBuf[i + 1] << 8));
      }
    }

    tft.pushImage(dstX, (int16_t)(dstY + row), clipW, 1, line565);
  }

  tft.setSwapBytes(swap);
  free(rowBuf);
  free(line565);
  file.close();
  return true;
}
