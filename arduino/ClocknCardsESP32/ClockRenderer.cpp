#include "ClockRenderer.h"

#include <Arduino.h>
#include <math.h>

#include "SpriteAssets.h"
#include "SpriteDraw.h"
#include "config.h"
#include "SerialLog.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace {

constexpr uint16_t kClockFacePadFill =
    (uint16_t)(((20 & 0xF8) << 8) | ((18 & 0xFC) << 3) | (14 >> 3));

// Sentinel: leave existing pixels (background) instead of punching a fill color.
constexpr uint16_t kHolePreserve = 0xFFFF;

uint16_t col565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

void fillRing565(TFT_eSPI& tft, int16_t cx, int16_t cy, int16_t rOuter,
                 int16_t rInner, uint16_t color, uint16_t holeColor) {
  tft.fillCircle(cx, cy, rOuter, color);
  if (rInner <= 0) {
    return;
  }
  if (holeColor == kHolePreserve) {
    if (!sprites().restoreBackgroundCircle(tft, cx, cy, rInner)) {
      tft.fillCircle(cx, cy, rInner, kClockFacePadFill);
    }
  } else {
    tft.fillCircle(cx, cy, rInner, holeColor);
  }
}

void fillQuad565(TFT_eSPI& tft, int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                 int16_t x2, int16_t y2, int16_t x3, int16_t y3,
                 uint16_t color) {
  tft.fillTriangle(x0, y0, x1, y1, x2, y2, color);
  tft.fillTriangle(x0, y0, x2, y2, x3, y3, color);
}

int16_t faceScale(float ref, float scale) {
  return (int16_t)lroundf(ref * scale);
}

}  // namespace

ClockRenderer::ClockRenderer(TFT_eSPI& tft) : _tft(tft), _faceCache(&tft) {}

void ClockRenderer::setLayout(const Layout& layout) {
  if (_layout.cx != layout.cx || _layout.cy != layout.cy ||
      _layout.radius != layout.radius ||
      _layout.nodeRadius != layout.nodeRadius) {
    invalidateFaceCache();
  }
  _layout = layout;
}

void ClockRenderer::invalidateFaceCache() {
  if (_faceCacheReady) {
    _faceCache.deleteSprite();
    _faceCacheReady = false;
    _faceCacheTransparent = false;
    _faceCachePad = 0;
  }
}

int16_t ClockRenderer::clockPadRadius() const {
  return (int16_t)(_layout.radius + coinStackReach() + 4);
}

ClockRenderer::Layout ClockRenderer::defaultLayout(int16_t screenW,
                                                   int16_t screenH) const {
  (void)screenH;

  static constexpr int16_t kHandBandTop = 162;
  static constexpr int16_t kClockHandGap = 8;

  Layout layout;
  layout.nodeRadius = 12;
  layout.radius = 48;

  const int16_t stackStart = layout.nodeRadius + 6;
  const int16_t stackReach = stackStart + (kMaxCoinStack - 1) * kCoinStackStep +
                             kCoinRadius + kCoinStackJitterPad;
  const int16_t outerExtent = layout.radius + stackReach + 4;

  const int16_t margin = 4;
  layout.cx = (int16_t)(margin + outerExtent - 8);
  const int16_t topEdge = stackReach + layout.radius + 4;
  const int16_t botEdge = kHandBandTop - kClockHandGap - outerExtent;
  layout.cy = (int16_t)((topEdge + botEdge) / 2);
  return layout;
}

int16_t ClockRenderer::coinStackReach() const {
  const int16_t stackStart = _layout.nodeRadius + 6;
  return (int16_t)(stackStart + (kMaxCoinStack - 1) * kCoinStackStep +
                   kCoinRadius + kCoinStackJitterPad);
}

uint8_t ClockRenderer::slotIndex(uint8_t clockPosition) const {
  if (clockPosition == 13) {
    return 0;
  }
  return clockPosition;
}

float ClockRenderer::positionAngle(uint8_t clockPosition) const {
  const uint8_t slot = slotIndex(clockPosition);
  return (float)(-M_PI / 2.0 + (2.0 * M_PI / 13.0) * slot);
}

void ClockRenderer::positionXY(uint8_t clockPosition, int16_t& x,
                               int16_t& y) const {
  const float angleRad = positionAngle(clockPosition);
  x = (int16_t)(_layout.cx + cosf(angleRad) * _layout.radius);
  y = (int16_t)(_layout.cy + sinf(angleRad) * _layout.radius);
}

void ClockRenderer::radialUnit(uint8_t clockPosition, float& ux,
                               float& uy) const {
  int16_t x = 0;
  int16_t y = 0;
  positionXY(clockPosition, x, y);

  const float dx = (float)(x - _layout.cx);
  const float dy = (float)(y - _layout.cy);
  const float len = sqrtf(dx * dx + dy * dy);
  if (len < 1.0f) {
    ux = 0.0f;
    uy = -1.0f;
    return;
  }

  ux = dx / len;
  uy = dy / len;
}

void ClockRenderer::drawCoin(int16_t x, int16_t y, bool pending) const {
  if (pending) {
    _tft.fillCircle(x, y, kCoinRadius, 0x9492);
    _tft.drawCircle(x, y, kCoinRadius, 0x528A);
    _tft.fillCircle(x - 1, y - 2, 2, 0xDEFB);
  } else {
    _tft.fillCircle(x, y, kCoinRadius, TFT_GOLD);
    _tft.drawCircle(x, y, kCoinRadius, 0xBC40);
    _tft.fillCircle(x - 1, y - 2, 2, 0xFFE0);
  }
}

int16_t ClockRenderer::coinStackJitter(uint8_t clockPosition, uint8_t coinIndex,
                                       uint8_t channel) {
  uint16_t n = (uint16_t)clockPosition * 37u + (uint16_t)coinIndex * 19u +
               (uint16_t)channel * 11u + 5u;
  n = (uint16_t)((n * 7919u + 104729u) & 0xFFFFu);
  return (int16_t)((n % 7u) - 3u);
}

void ClockRenderer::drawCoinStack(uint8_t clockPosition, uint8_t boundCount,
                                  uint8_t pendingCount) const {
  const uint8_t count = (uint8_t)(boundCount + pendingCount);
  if (count == 0) {
    return;
  }

  int16_t nodeX = 0;
  int16_t nodeY = 0;
  positionXY(clockPosition, nodeX, nodeY);

  float ux = 0.0f;
  float uy = 0.0f;
  radialUnit(clockPosition, ux, uy);

  const float perpX = -uy;
  const float perpY = ux;
  const int16_t startOffset = (int16_t)(_layout.nodeRadius + 6);

  static constexpr int16_t kScreenMinX = kCoinRadius + 1;
  static constexpr int16_t kScreenMinY = kCoinRadius + 1;

  int16_t prevCx = nodeX;
  int16_t prevCy = nodeY;

  for (uint8_t i = 0; i < count; i++) {
    const float radial = (float)(startOffset + i * kCoinStackStep);
    float tanOff = 0.0f;
    float radOff = 0.0f;

    if (i > 0) {
      tanOff = (float)coinStackJitter(clockPosition, i, 0);
      radOff = (float)coinStackJitter(clockPosition, i, 1) * 0.6f;
    }

    int16_t cx =
        (int16_t)(nodeX + ux * (radial + radOff) + perpX * tanOff);
    int16_t cy =
        (int16_t)(nodeY + uy * (radial + radOff) + perpY * tanOff);

    if (cy < kScreenMinY || cx < kScreenMinX) {
      const int16_t nudge = coinStackJitter(clockPosition, i, 2) >= 0 ? 3 : -3;
      cx = (int16_t)(prevCx + nudge);
      cy = (int16_t)(prevCy + 2);
    }

    prevCx = cx;
    prevCy = cy;
    drawCoin(cx, cy, i >= boundCount);
  }
}

void ClockRenderer::drawBadge(const char* label, uint8_t value, int16_t x,
                              int16_t y, int16_t badgeW, int16_t labelOffX,
                              int16_t valueOffX) const {
  if (sprites().hasBackgroundAsset()) {
    sprites().restoreBackground(_tft, x, y, badgeW, 18);
  }

  _tft.fillRoundRect(x, y, badgeW, 18, 4, TFT_NAVY);
  _tft.drawRoundRect(x, y, badgeW, 18, 4, TFT_GOLD);

  _tft.setTextColor(TFT_GOLD, TFT_NAVY);
  _tft.setTextDatum(MC_DATUM);
  _tft.drawString(label, (int16_t)(x + labelOffX), (int16_t)(y + 9), 2);

  _tft.setTextColor(TFT_WHITE, TFT_NAVY);
  char buf[4];
  snprintf(buf, sizeof(buf), "%u", value);
  _tft.drawString(buf, (int16_t)(x + valueOffX), (int16_t)(y + 9), 2);
  _tft.setTextDatum(TL_DATUM);
}

void ClockRenderer::drawChargeBadge(uint8_t chargeCount, int16_t x,
                                   int16_t y) const {
  drawBadge("CHG", chargeCount, x, y, 54, 15, 40);
}

void ClockRenderer::drawPoolBadge(uint8_t totalCoins, int16_t x,
                                  int16_t y) const {
  drawBadge("POOL", totalCoins, x, y, 62, 19, 48);
}

void ClockRenderer::drawNodes(const Clock& clock, uint8_t previewCW,
                              uint8_t previewCCW, bool directionHighlight) {
  constexpr uint16_t kFill = 0x1082;
  constexpr uint16_t kBorder = TFT_DARKGREY;
  constexpr uint16_t kPreviewFill = 0x4208;
  constexpr uint16_t kPreviewBorder = TFT_GOLD;

  constexpr uint16_t kCwFill   = 0x0008;
  constexpr uint16_t kCwBorder = 0x2B5F;
  constexpr uint16_t kCwText   = 0x5D1F;
  constexpr uint16_t kCcwFill   = 0x4000;
  constexpr uint16_t kCcwBorder = 0xD800;
  constexpr uint16_t kCcwText   = 0xFCA8;

  for (uint8_t pos = 1; pos <= Clock::kPositions; pos++) {
    int16_t x = 0;
    int16_t y = 0;
    positionXY(pos, x, y);

    const bool isCW = (previewCW > 0 && pos == previewCW);
    const bool isCCW = (previewCCW > 0 && pos == previewCCW);

    uint16_t fill, border, textColor;

    if (directionHighlight && isCW) {
      fill = kCwFill;
      border = kCwBorder;
      textColor = kCwText;
    } else if (directionHighlight && isCCW) {
      fill = kCcwFill;
      border = kCcwBorder;
      textColor = kCcwText;
    } else if (isCW || isCCW) {
      fill = kPreviewFill;
      border = kPreviewBorder;
      textColor = TFT_GOLD;
    } else {
      fill = kFill;
      border = kBorder;
      textColor = TFT_WHITE;
    }

    _tft.fillCircle(x, y, _layout.nodeRadius, fill);
    _tft.drawCircle(x, y, _layout.nodeRadius, border);

    _tft.setTextDatum(MC_DATUM);
    _tft.setTextColor(textColor, fill);

    char label[4];
    snprintf(label, sizeof(label), "%u", pos);
    _tft.drawString(label, x, y, 2);
  }

  _tft.setTextDatum(TL_DATUM);
}

void ClockRenderer::eraseCoinStackArea(uint8_t clockPosition) const {
  int16_t nodeX = 0;
  int16_t nodeY = 0;
  positionXY(clockPosition, nodeX, nodeY);

  float ux = 0.0f;
  float uy = 0.0f;
  radialUnit(clockPosition, ux, uy);
  const float perpX = -uy;
  const float perpY = ux;
  const int16_t startOffset = (int16_t)(_layout.nodeRadius + 6);

  static constexpr int16_t kScreenMinX = kCoinRadius + 1;
  static constexpr int16_t kScreenMinY = kCoinRadius + 1;

  int16_t minX = nodeX;
  int16_t minY = nodeY;
  int16_t maxX = nodeX;
  int16_t maxY = nodeY;
  int16_t prevCx = nodeX;
  int16_t prevCy = nodeY;

  for (uint8_t i = 0; i < kMaxCoinStack; i++) {
    const float radial = (float)(startOffset + i * kCoinStackStep);
    float tanOff = 0.0f;
    float radOff = 0.0f;
    if (i > 0) {
      tanOff = (float)coinStackJitter(clockPosition, i, 0);
      radOff = (float)coinStackJitter(clockPosition, i, 1) * 0.6f;
    }

    int16_t cx =
        (int16_t)(nodeX + ux * (radial + radOff) + perpX * tanOff);
    int16_t cy =
        (int16_t)(nodeY + uy * (radial + radOff) + perpY * tanOff);

    if (cy < kScreenMinY || cx < kScreenMinX) {
      const int16_t nudge = coinStackJitter(clockPosition, i, 2) >= 0 ? 3 : -3;
      cx = (int16_t)(prevCx + nudge);
      cy = (int16_t)(prevCy + 2);
    }

    prevCx = cx;
    prevCy = cy;

    const int16_t pad = (int16_t)(kCoinRadius + 2);
    if (cx - pad < minX) {
      minX = (int16_t)(cx - pad);
    }
    if (cy - pad < minY) {
      minY = (int16_t)(cy - pad);
    }
    if (cx + pad > maxX) {
      maxX = (int16_t)(cx + pad);
    }
    if (cy + pad > maxY) {
      maxY = (int16_t)(cy + pad);
    }
  }

  const int16_t w = (int16_t)(maxX - minX + 1);
  const int16_t h = (int16_t)(maxY - minY + 1);
  if (w <= 0 || h <= 0) {
    return;
  }

  if (sprites().hasBackgroundAsset()) {
    sprites().restoreBackground(_tft, minX, minY, w, h);
  } else {
    _tft.fillRect(minX, minY, w, h, TFT_BLACK);
  }
}

void ClockRenderer::drawCoinStacksOnly(const Clock& clock) {
  for (uint8_t pos = 1; pos <= Clock::kPositions; pos++) {
    drawCoinStack(pos, clock.boundCoinsAt(pos), clock.pendingCoinsAt(pos));
  }
}

void ClockRenderer::finalizeHand(const Clock& clock) {
  clearHandWell();
  restoreHandWellDecorations();
  drawHand(clock);
}

void ClockRenderer::redrawCoinStacks(const Clock& clock, bool eraseStacks) {
  bool anyErased = false;
  if (eraseStacks) {
    for (uint8_t pos = 1; pos <= Clock::kPositions; pos++) {
      const uint8_t total =
          (uint8_t)(clock.boundCoinsAt(pos) + clock.pendingCoinsAt(pos));
      if (total == 0) {
        continue;
      }
      eraseCoinStackArea(pos);
      anyErased = true;
    }
    if (anyErased) {
      drawClockFaceLayer(false);
      drawNodes(clock);
    }
  }
  drawCoinStacksOnly(clock);
}

void ClockRenderer::drawNodePreview(const Clock& clock, uint8_t previewDenom) {
  drawNodesWithPreview(clock, previewDenom);
}

void ClockRenderer::drawClockBase(const Clock& clock, uint8_t previewDenom) {
  for (uint8_t pos = 1; pos <= Clock::kPositions; pos++) {
    eraseCoinStackArea(pos);
  }
  drawClockFaceLayer(false);
  drawNodesWithPreview(clock, previewDenom);
  drawHand(clock);
}

void ClockRenderer::drawCoinStacks(const Clock& clock, uint8_t previewDenom) {
  drawClockBase(clock, previewDenom);
  drawCoinStacksOnly(clock);
}

void ClockRenderer::restoreClockPad() const {
  const int16_t pad = clockPadRadius();
  sprites().restoreBackground(_tft, (int16_t)(_layout.cx - pad),
                              (int16_t)(_layout.cy - pad), (int16_t)(pad * 2),
                              (int16_t)(pad * 2));
}

void ClockRenderer::clearClockPad() const {
  if (sprites().hasBackgroundAsset()) {
    restoreClockPad();
    return;
  }
  const int16_t pad = clockPadRadius();
  _tft.fillRect(_layout.cx - pad, _layout.cy - pad, pad * 2, pad * 2,
                TFT_BLACK);
}

int16_t ClockRenderer::handWellRadius() const {
  // Node circles sit on layout.radius; stay clear of their inner edge.
  static constexpr int16_t kNodeGap = 3;
  const int16_t maxWell =
      (int16_t)(_layout.radius - _layout.nodeRadius - kNodeGap);

  int16_t handW = 0;
  int16_t handH = 0;
  sprites().scenePixels(SceneSprite::ClockHand, handW, handH);
  int16_t r;
  if (handW > 0 && handH > 0) {
    r = (int16_t)(sqrtf((float)(handW * handW + handH * handH)) * 0.5f + 3);
  } else {
    r = (int16_t)(_layout.radius - _layout.nodeRadius - 4);
  }

  return r < maxWell ? r : maxWell;
}

void ClockRenderer::clearHandWell() const {
  const int16_t r = handWellRadius();
  if (sprites().restoreBackgroundCircle(_tft, _layout.cx, _layout.cy, r)) {
    return;
  }
  if (!sprites().hasBackgroundAsset()) {
    _tft.fillCircle(_layout.cx, _layout.cy, r, TFT_BLACK);
  }
}

void ClockRenderer::drawHandWellOrnamentsProcedural(TFT_eSPI& tgt,
                                                   uint16_t centerFill) const {
  const int16_t cx = _layout.cx;
  const int16_t cy = _layout.cy;
  const float scale = (float)_layout.radius / 395.0f;
  const uint16_t kPetal = col565(220, 145, 0);
  const uint16_t kHubGold = col565(230, 172, 15);

  const int16_t petalR = faceScale(190.0f, scale);
  const int16_t petalDot = faceScale(8.0f, scale);
  for (uint8_t i = 0; i < 13; i++) {
    const float angle = (float)(-M_PI / 2.0 + (2.0 * M_PI / 13.0) * i);
    const int16_t px = (int16_t)lroundf(cx + cosf(angle) * petalR);
    const int16_t py = (int16_t)lroundf(cy + sinf(angle) * petalR);
    tgt.fillCircle(px, py, petalDot, kPetal);
  }

  const int16_t hubOuter = faceScale(56.0f, scale);
  const int16_t hubMid = faceScale(44.0f, scale);
  const int16_t hubInner = faceScale(22.0f, scale);
  if (centerFill == kHolePreserve) {
    fillRing565(tgt, cx, cy, hubMid, hubInner, kHubGold, kHolePreserve);
  } else {
    tgt.fillCircle(cx, cy, hubOuter, centerFill);
    tgt.fillCircle(cx, cy, hubMid, kHubGold);
    tgt.fillCircle(cx, cy, hubInner, centerFill);
  }
}

bool ClockRenderer::drawClockFaceWellFromBmp(int16_t wellR) const {
  int16_t w = 0;
  int16_t h = 0;
  const uint16_t* pixels =
      sprites().scenePixels(SceneSprite::ClockFace, w, h);
  if (!pixels || w <= 0 || h <= 0) {
    return false;
  }

  const int16_t bx = (int16_t)(_layout.cx - w / 2);
  const int16_t by = (int16_t)(_layout.cy - h / 2);
  const int16_t cx = _layout.cx;
  const int16_t cy = _layout.cy;
  const int32_t rSq = (int32_t)wellR * (int32_t)wellR;

  for (int16_t dy = -wellR; dy <= wellR; dy++) {
    const int32_t dxMax = rSq - (int32_t)dy * (int32_t)dy;
    if (dxMax < 0) {
      continue;
    }
    const int16_t halfW = (int16_t)sqrtf((float)dxMax);
    const int16_t y = (int16_t)(cy + dy);
    for (int16_t dx = -halfW; dx <= halfW; dx++) {
      const int16_t x = (int16_t)(cx + dx);
      const int16_t sx = (int16_t)(x - bx);
      const int16_t sy = (int16_t)(y - by);
      if (sx < 0 || sx >= w || sy < 0 || sy >= h) {
        continue;
      }
      const uint16_t color = pixels[(size_t)sy * (size_t)w + (size_t)sx];
      if (color != SPRITE_CHROMA_KEY_RGB565) {
        _tft.drawPixel(x, y, color);
      }
    }
  }
  return true;
}

void ClockRenderer::restoreHandWellDecorations() const {
  const int16_t r = handWellRadius();
  if (drawClockFaceWellFromBmp(r)) {
    return;
  }

  if (sprites().hasBackgroundAsset()) {
    drawHandWellOrnamentsProcedural(_tft, kHolePreserve);
  } else {
    _tft.fillCircle(_layout.cx, _layout.cy, r, col565(38, 40, 42));
    drawHandWellOrnamentsProcedural(_tft, TFT_BLACK);
  }
}

bool ClockRenderer::drawClockFaceBmp() const {
  int16_t w = 0;
  int16_t h = 0;
  const uint16_t* pixels =
      sprites().scenePixels(SceneSprite::ClockFace, w, h);
  if (!pixels || w <= 0 || h <= 0) {
    return false;
  }

  const int16_t x = (int16_t)(_layout.cx - w / 2);
  const int16_t y = (int16_t)(_layout.cy - h / 2);
  SpriteDraw::drawChromaKey(_tft, x, y, w, h, pixels, SPRITE_CHROMA_KEY_RGB565);
  return true;
}

bool ClockRenderer::ensureFaceCache() {
  const bool wantTransparent = sprites().hasBackgroundAsset();
  if (_faceCacheReady && _faceCacheTransparent != wantTransparent) {
    invalidateFaceCache();
  }

  if (_faceCacheReady) {
    return true;
  }

  const int16_t pad = clockPadRadius();
  const int16_t dim = (int16_t)(pad * 2);
  const size_t bytes = (size_t)dim * (size_t)dim * sizeof(uint16_t);

  if (bytes > CLOCK_FACE_CACHE_MAX_BYTES ||
      ESP.getFreeHeap() < SPRITE_MIN_FREE_HEAP + bytes) {
    return false;
  }

  if (!_faceCache.createSprite(dim, dim)) {
    return false;
  }

  _faceCacheTransparent = wantTransparent;
  const uint16_t padFill =
      wantTransparent ? SPRITE_CHROMA_KEY_RGB565 : kClockFacePadFill;
  _faceCache.fillSprite(padFill);
  Layout saved = _layout;
  _layout.cx = pad;
  _layout.cy = pad;
  drawProceduralClockFace(_faceCache, padFill);
  _layout = saved;

  _faceCachePad = pad;
  _faceCacheReady = true;

  CB_SERIAL_PRINT("Clock:  procedural face cached ");
  CB_SERIAL_PRINT(dim);
  CB_SERIAL_PRINT("x");
  CB_SERIAL_PRINT(dim);
  if (wantTransparent) {
    CB_SERIAL_PRINT(", chroma over background");
  }
  CB_SERIAL_PRINT(" (");
  CB_SERIAL_PRINT(bytes);
  CB_SERIAL_PRINTLN(" bytes)");
  return true;
}

void ClockRenderer::drawClockFaceLayer(bool restoreUnderFace) {
  const bool bg = sprites().hasBackgroundAsset();
  if (bg && restoreUnderFace) {
    restoreClockPad();
  }

  if (drawClockFaceBmp()) {
    return;
  }

  if (ensureFaceCache()) {
    const int16_t x = (int16_t)(_layout.cx - _faceCachePad);
    const int16_t y = (int16_t)(_layout.cy - _faceCachePad);
    if (bg && _faceCacheTransparent) {
      _faceCache.pushSprite(x, y, SPRITE_CHROMA_KEY_RGB565);
    } else {
      _faceCache.pushSprite(x, y);
    }
    return;
  }

  if (bg) {
    restoreClockPad();
  } else {
    clearClockPad();
  }
  drawProceduralClockFace(_tft, bg ? kHolePreserve : TFT_BLACK);
}

void ClockRenderer::drawProceduralClockFace(TFT_eSPI& tgt,
                                            uint16_t holeColor) const {
  // Port of sd-card/clockncards/ClockfaceGenerator.py — scaled to layout.radius.
  const int16_t cx = _layout.cx;
  const int16_t cy = _layout.cy;
  const float scale = (float)_layout.radius / 395.0f;

  const int16_t rOuter = faceScale(520.0f, scale);
  const int16_t rMarker = _layout.radius;
  const int16_t rInner = faceScale(310.0f, scale);

  const uint16_t kFaceBg = col565(20, 18, 14);
  const uint16_t kGoldBright = col565(255, 215, 36);
  const uint16_t kGoldDeep = col565(190, 125, 5);
  const uint16_t kFaceFill = col565(38, 40, 42);
  const uint16_t kGoldInner = col565(212, 150, 10);
  const uint16_t kSpoke = col565(90, 70, 15);
  const uint16_t kMarker = col565(255, 206, 22);
  const uint16_t kMarkerShade = col565(156, 95, 0);

  tgt.fillCircle(cx, cy, rOuter, kFaceBg);
  fillRing565(tgt, cx, cy, faceScale(500.0f, scale),
              faceScale(488.0f, scale), kGoldBright, holeColor);
  fillRing565(tgt, cx, cy, faceScale(460.0f, scale),
              faceScale(450.0f, scale), kGoldDeep, holeColor);
  if (holeColor != kHolePreserve) {
    tgt.fillCircle(cx, cy, faceScale(420.0f, scale), kFaceFill);
    tgt.drawCircle(cx, cy, faceScale(420.0f, scale), TFT_BLACK);
    tgt.drawCircle(cx, cy, faceScale(412.0f, scale), TFT_BLACK);
  }
  fillRing565(tgt, cx, cy, rInner,
              (int16_t)max(1, rInner - faceScale(8.0f, scale)), kGoldInner,
              holeColor);

  constexpr uint8_t kPositions = 13;
  for (uint8_t i = 0; i < kPositions; i++) {
    const float angle = (float)(-M_PI / 2.0 + (2.0 * M_PI / 13.0) * i);
    const float cosA = cosf(angle);
    const float sinA = sinf(angle);

    const int16_t x1 =
        (int16_t)lroundf(cx + cosA * (rInner + faceScale(15.0f, scale)));
    const int16_t y1 =
        (int16_t)lroundf(cy + sinA * (rInner + faceScale(15.0f, scale)));
    const int16_t x2 =
        (int16_t)lroundf(cx + cosA * (rMarker + faceScale(60.0f, scale)));
    const int16_t y2 =
        (int16_t)lroundf(cy + sinA * (rMarker + faceScale(60.0f, scale)));
    tgt.drawLine(x1, y1, x2, y2, kSpoke);

    const float mx = cx + cosA * (float)rMarker;
    const float my = cy + sinA * (float)rMarker;
    const float ux = cosA;
    const float uy = sinA;
    const float vx = -sinA;
    const float vy = cosA;

    const float outLen = 38.0f * scale;
    const float inLen = 34.0f * scale;
    const float side = 20.0f * scale;
    const float outPad = 8.0f * scale;
    const float sidePad = 7.0f * scale;

    auto pt = [&](float px, float py, int16_t& ox, int16_t& oy) {
      ox = (int16_t)lroundf(px);
      oy = (int16_t)lroundf(py);
    };

    int16_t ox0, oy0, ox1, oy1, ox2, oy2, ox3, oy3;
    pt(mx + ux * (outLen + outPad), my + uy * (outLen + outPad), ox0, oy0);
    pt(mx + vx * (side + sidePad), my + vy * (side + sidePad), ox1, oy1);
    pt(mx - ux * (inLen + outPad), my - uy * (inLen + outPad), ox2, oy2);
    pt(mx - vx * (side + sidePad), my - vy * (side + sidePad), ox3, oy3);
    fillQuad565(tgt, ox0, oy0, ox1, oy1, ox2, oy2, ox3, oy3, TFT_BLACK);

    pt(mx + ux * outLen, my + uy * outLen, ox0, oy0);
    pt(mx + vx * side, my + vy * side, ox1, oy1);
    pt(mx - ux * inLen, my - uy * inLen, ox2, oy2);
    pt(mx - vx * side, my - vy * side, ox3, oy3);
    fillQuad565(tgt, ox0, oy0, ox1, oy1, ox2, oy2, ox3, oy3, kMarker);

    const float facetOut = 24.0f * scale;
    const float facetIn = 18.0f * scale;
    const float facetSide = 10.0f * scale;
    pt(mx + ux * facetOut, my + uy * facetOut, ox0, oy0);
    pt(mx + vx * facetSide, my + vy * facetSide, ox1, oy1);
    pt(mx - ux * facetIn, my - uy * facetIn, ox2, oy2);
    pt(mx - vx * facetSide, my - vy * facetSide, ox3, oy3);
    fillQuad565(tgt, ox0, oy0, ox1, oy1, ox2, oy2, ox3, oy3, kMarkerShade);

    const int16_t ax =
        (int16_t)lroundf(cx + cosA * (rInner + faceScale(30.0f, scale)));
    const int16_t ay =
        (int16_t)lroundf(cy + sinA * (rInner + faceScale(30.0f, scale)));
    const int16_t dotOuter = faceScale(10.0f, scale);
    const int16_t dotInner = faceScale(6.0f, scale);
    tgt.fillCircle(ax, ay, dotOuter, TFT_BLACK);
    tgt.fillCircle(ax, ay, dotInner, kMarker);
  }

  drawHandWellOrnamentsProcedural(tgt, holeColor);
}

void ClockRenderer::drawHandAtAngle(float angle) {
  int16_t handW = 0;
  int16_t handH = 0;
  const uint16_t* handPixels =
      sprites().scenePixels(SceneSprite::ClockHand, handW, handH);

  if (handPixels && handW > 0 && handH > 0) {
    SpriteDraw::drawChromaKeyRotated(_tft, _layout.cx, _layout.cy, handW, handH,
                                     handPixels, angle,
                                     SPRITE_CHROMA_KEY_RGB565);
    return;
  }

  const int16_t tipX = (int16_t)(_layout.cx + cosf(angle) * _layout.radius);
  const int16_t tipY = (int16_t)(_layout.cy + sinf(angle) * _layout.radius);

  _tft.drawLine(_layout.cx, _layout.cy, tipX, tipY, TFT_WHITE);
  _tft.drawLine(_layout.cx + 1, _layout.cy, tipX + 1, tipY, TFT_WHITE);

  _tft.fillCircle(_layout.cx, _layout.cy, 5, TFT_NAVY);
  _tft.drawCircle(_layout.cx, _layout.cy, 5, TFT_WHITE);
}

void ClockRenderer::drawHand(const Clock& clock) {
  drawHandAtAngle(positionAngle(clock.position()));
}

float ClockRenderer::easeInOut(float t) {
  if (t < 0.5f) {
    return 2.0f * t * t;
  }
  const float r = -2.0f * t + 2.0f;
  return 1.0f - (r * r) * 0.5f;
}

void ClockRenderer::drawClockBody(const Clock& clock) {
  drawClockFaceLayer(false);
  drawNodes(clock);
  for (uint8_t pos = 1; pos <= Clock::kPositions; pos++) {
    drawCoinStack(pos, clock.boundCoinsAt(pos), clock.pendingCoinsAt(pos));
  }
}

void ClockRenderer::startHandAnimation(uint8_t fromPos, uint8_t toPos,
                                       bool clockwise, uint8_t steps) {
  (void)toPos;
  _animFromAngle = positionAngle(fromPos);
  const float stepAngle = (float)(2.0 * M_PI / 13.0);
  _animSweep = (float)steps * stepAngle * (clockwise ? 1.0f : -1.0f);
  _animDurationMs = (uint16_t)(200 + steps * 40);
  _animStartMs = millis();
  _animating = true;
}

void ClockRenderer::startFullCircleAnimation(uint8_t atPos, bool clockwise) {
  startHandAnimation(atPos, atPos, clockwise, Clock::kPositions);
  _animDurationMs = 900;
}

bool ClockRenderer::tickAnimation(const Clock& clock) {
  if (!_animating) {
    return false;
  }

  const unsigned long elapsed = millis() - _animStartMs;
  if (elapsed >= _animDurationMs) {
    _animating = false;
    return false;
  }

  const float t = (float)elapsed / (float)_animDurationMs;
  const float angle = _animFromAngle + _animSweep * easeInOut(t);

  clearHandWell();
  restoreHandWellDecorations();
  drawHandAtAngle(angle);
  return true;
}

int16_t ClockRenderer::maxCoinExtentX() const {
  int16_t maxX = 0;

  static constexpr int16_t kScreenMinX = kCoinRadius + 1;
  static constexpr int16_t kScreenMinY = kCoinRadius + 1;

  for (uint8_t pos = 1; pos <= Clock::kPositions; pos++) {
    int16_t nodeX = 0;
    int16_t nodeY = 0;
    positionXY(pos, nodeX, nodeY);

    float ux = 0.0f;
    float uy = 0.0f;
    radialUnit(pos, ux, uy);
    const float perpX = -uy;
    const int16_t startOffset = (int16_t)(_layout.nodeRadius + 6);

    int16_t prevCx = nodeX;
    int16_t prevCy = nodeY;

    for (uint8_t i = 0; i < kMaxCoinStack; i++) {
      const float radial = (float)(startOffset + i * kCoinStackStep);
      float tanOff = 0.0f;
      float radOff = 0.0f;
      if (i > 0) {
        tanOff = (float)coinStackJitter(pos, i, 0);
        radOff = (float)coinStackJitter(pos, i, 1) * 0.6f;
      }

      int16_t cx =
          (int16_t)(nodeX + ux * (radial + radOff) + perpX * tanOff);
      int16_t cy =
          (int16_t)(nodeY + uy * (radial + radOff) + (-ux) * tanOff);

      if (cy < kScreenMinY || cx < kScreenMinX) {
        const int16_t nudge = coinStackJitter(pos, i, 2) >= 0 ? 3 : -3;
        cx = (int16_t)(prevCx + nudge);
        cy = (int16_t)(prevCy + 2);
      }

      prevCx = cx;
      prevCy = cy;

      const int16_t edge = (int16_t)(cx + kCoinRadius + 2);
      if (edge > maxX) {
        maxX = edge;
      }
    }
  }
  return maxX;
}

void ClockRenderer::drawNodesWithPreview(const Clock& clock,
                                         uint8_t previewDenom) {
  uint8_t cwTarget = 0;
  uint8_t ccwTarget = 0;
  bool directionHighlight = false;

  if (_directionSteps > 0) {
    cwTarget = clock.newPosition(_directionSteps, true);
    ccwTarget = clock.newPosition(_directionSteps, false);
    directionHighlight = true;
  } else if (previewDenom >= 1 && previewDenom <= 13) {
    cwTarget = clock.newPosition(previewDenom, true);
    ccwTarget = clock.newPosition(previewDenom, false);
  }

  drawNodes(clock, cwTarget, ccwTarget, directionHighlight);
}

void ClockRenderer::drawForeground(const Clock& clock, uint8_t previewDenom) {
  drawClockBase(clock, previewDenom);
  drawCoinStacksOnly(clock);
}

void ClockRenderer::draw(const Clock& clock, uint8_t previewDenom) {
  drawClockFaceLayer(true);
  drawForeground(clock, previewDenom);
}

void ClockRenderer::drawOverlay(const Clock& clock, uint8_t previewDenom) {
  drawForeground(clock, previewDenom);
}
