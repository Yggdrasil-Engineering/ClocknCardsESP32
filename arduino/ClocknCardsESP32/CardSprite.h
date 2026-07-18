#pragma once

#include <stddef.h>
#include <stdint.h>

#include <TFT_eSPI.h>

#include "Card.h"

class CardSprite {
 public:
  static constexpr int16_t kDefaultW = 40;
  static constexpr int16_t kDefaultH = 56;

  static void rankLabel(const Card& card, char* buf, size_t len);
  static uint16_t suitInkColor(Suit suit);
  static uint16_t suitAccentColor(Suit suit);
  static void drawSuitGlyph(TFT_eSPI& tft, int16_t cx, int16_t cy, Suit suit,
                            uint16_t color);

  static void draw(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w, int16_t h,
                   const Card& card, bool selected);

 private:
  static void drawProcedural(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w,
                             int16_t h, const Card& card, bool selected);
  static void drawSelectionFrame(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w,
                                 int16_t h);
};
