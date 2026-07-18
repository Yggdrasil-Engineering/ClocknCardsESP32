#pragma once

#include <TFT_eSPI.h>

#include "Clock.h"

class ClockRenderer {
 public:
  struct Layout {
    int16_t cx = 160;
    int16_t cy = 115;
    int16_t radius = 72;
    int16_t nodeRadius = 13;
  };

  explicit ClockRenderer(TFT_eSPI& tft);

  void setLayout(const Layout& layout);
  const Layout& layout() const { return _layout; }

  Layout defaultLayout(int16_t screenW, int16_t screenH) const;

  void draw(const Clock& clock, uint8_t previewDenom = 0);
  void drawClockBase(const Clock& clock, uint8_t previewDenom = 0);
  void drawForeground(const Clock& clock, uint8_t previewDenom = 0);
  void drawOverlay(const Clock& clock, uint8_t previewDenom = 0);
  void drawCoinStacks(const Clock& clock, uint8_t previewDenom = 0);
  void drawCoinStacksOnly(const Clock& clock);
  void drawNodePreview(const Clock& clock, uint8_t previewDenom = 0);
  void finalizeHand(const Clock& clock);
  void redrawCoinStacks(const Clock& clock, bool eraseStacks = true);
  void drawHand(const Clock& clock);
  int16_t maxCoinExtentX() const;
  void drawChargeBadge(uint8_t chargeCount, int16_t x, int16_t y) const;
  void drawPoolBadge(uint8_t totalCoins, int16_t x, int16_t y) const;

  void positionXY(uint8_t clockPosition, int16_t& x, int16_t& y) const;

  void setDirectionPreview(uint8_t steps) { _directionSteps = steps; }
  void clearDirectionPreview() { _directionSteps = 0; }

  void startHandAnimation(uint8_t fromPos, uint8_t toPos, bool clockwise,
                          uint8_t steps);
  void startFullCircleAnimation(uint8_t atPos, bool clockwise);
  bool isAnimating() const { return _animating; }
  bool tickAnimation(const Clock& clock);

 private:
  static constexpr uint8_t kMaxCoinStack = 4;
  static constexpr int16_t kCoinRadius = 5;
  static constexpr int16_t kCoinStackStep = 4;
  static constexpr int16_t kCoinStackJitterPad = 4;

  uint8_t slotIndex(uint8_t clockPosition) const;
  float positionAngle(uint8_t clockPosition) const;
  int16_t coinStackReach() const;
  int16_t clockPadRadius() const;
  void radialUnit(uint8_t clockPosition, float& ux, float& uy) const;
  void drawCoin(int16_t x, int16_t y, bool pending = false) const;
  static int16_t coinStackJitter(uint8_t clockPosition, uint8_t coinIndex,
                                 uint8_t channel);
  void drawCoinStack(uint8_t clockPosition, uint8_t boundCount,
                     uint8_t pendingCount) const;
  void eraseCoinStackArea(uint8_t clockPosition) const;
  void drawBadge(const char* label, uint8_t value, int16_t x, int16_t y,
                 int16_t badgeW, int16_t labelOffX, int16_t valueOffX) const;
  void drawNodes(const Clock& clock, uint8_t previewCW = 0,
                 uint8_t previewCCW = 0, bool directionHighlight = false);
  void drawNodesWithPreview(const Clock& clock, uint8_t previewDenom);
  void drawHandAtAngle(float angle);
  void drawClockBody(const Clock& clock);
  void drawClockFaceLayer(bool restoreUnderFace = true);
  void restoreClockPad() const;
  void clearClockPad() const;
  int16_t handWellRadius() const;
  void clearHandWell() const;
  void restoreHandWellDecorations() const;
  void drawHandWellOrnamentsProcedural(TFT_eSPI& tgt,
                                       uint16_t centerFill) const;
  bool drawClockFaceWellFromBmp(int16_t wellR) const;
  void drawProceduralClockFace(TFT_eSPI& tgt,
                               uint16_t holeColor = TFT_BLACK) const;
  bool drawClockFaceBmp() const;
  bool ensureFaceCache();
  void invalidateFaceCache();

  static float easeInOut(float t);

  TFT_eSPI& _tft;
  TFT_eSprite _faceCache;
  Layout _layout;
  uint8_t _directionSteps = 0;

  bool _faceCacheReady = false;
  bool _faceCacheTransparent = false;
  int16_t _faceCachePad = 0;

  bool _animating = false;
  unsigned long _animStartMs = 0;
  float _animFromAngle = 0;
  float _animSweep = 0;
  uint16_t _animDurationMs = 0;
};
