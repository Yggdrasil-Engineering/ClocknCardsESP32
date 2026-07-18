#include "CardSprite.h"

#include <stdio.h>

#include "SpriteAssets.h"
#include "SpriteDraw.h"
#include "config.h"

void CardSprite::rankLabel(const Card& card, char* buf, size_t len) {
  if (!buf || len == 0) {
    return;
  }

  if (!card.isValid()) {
    snprintf(buf, len, "--");
    return;
  }

  switch (card.value()) {
    case 1:
      snprintf(buf, len, "A");
      break;
    case 11:
      snprintf(buf, len, "J");
      break;
    case 12:
      snprintf(buf, len, "Q");
      break;
    case 13:
      snprintf(buf, len, "K");
      break;
    default:
      snprintf(buf, len, "%u", card.value());
      break;
  }
}

uint16_t CardSprite::suitInkColor(Suit suit) {
  switch (suit) {
    case Suit::Hearts:
    case Suit::Diamonds:
      return TFT_RED;
    default:
      return TFT_BLACK;
  }
}

uint16_t CardSprite::suitAccentColor(Suit suit) {
  switch (suit) {
    case Suit::Hearts:
    case Suit::Diamonds:
      return 0xC800;
    default:
      return 0x4208;
  }
}

void CardSprite::drawSuitGlyph(TFT_eSPI& tft, int16_t cx, int16_t cy, Suit suit,
                             uint16_t color) {
  switch (suit) {
    case Suit::Hearts:
      tft.fillCircle((int16_t)(cx - 2), (int16_t)(cy - 1), 2, color);
      tft.fillCircle((int16_t)(cx + 2), (int16_t)(cy - 1), 2, color);
      tft.fillTriangle((int16_t)(cx - 4), cy, (int16_t)(cx + 4), cy, cx,
                       (int16_t)(cy + 5), color);
      break;
    case Suit::Diamonds:
      tft.fillTriangle(cx, (int16_t)(cy - 4), (int16_t)(cx - 4), cy, cx,
                       (int16_t)(cy + 4), color);
      tft.fillTriangle(cx, (int16_t)(cy - 4), (int16_t)(cx + 4), cy, cx,
                       (int16_t)(cy + 4), color);
      break;
    case Suit::Clubs:
      tft.fillCircle((int16_t)(cx - 3), (int16_t)(cy + 1), 2, color);
      tft.fillCircle((int16_t)(cx + 3), (int16_t)(cy + 1), 2, color);
      tft.fillCircle(cx, (int16_t)(cy - 2), 2, color);
      tft.fillTriangle((int16_t)(cx - 1), cy, (int16_t)(cx + 1), cy,
                       cx, (int16_t)(cy - 1), color);
      tft.fillTriangle((int16_t)(cx - 1), cy, (int16_t)(cx + 1), cy,
                       cx, (int16_t)(cy + 1), color);
      tft.fillRect((int16_t)(cx - 1), (int16_t)(cy + 1), 2, 4, color);
      break;
    case Suit::Spades:
      tft.fillCircle((int16_t)(cx - 2), (int16_t)(cy - 2), 2, color);
      tft.fillCircle((int16_t)(cx + 2), (int16_t)(cy - 2), 2, color);
      tft.fillCircle(cx, (int16_t)(cy - 5), 2, color);
      tft.fillTriangle((int16_t)(cx - 4), (int16_t)(cy - 1), (int16_t)(cx + 4),
                       (int16_t)(cy - 1), cx, (int16_t)(cy + 4), color);
      tft.fillRect((int16_t)(cx - 1), (int16_t)(cy + 4), 2, 4, color);
      tft.fillRect((int16_t)(cx - 2), (int16_t)(cy + 7), 4, 1, color);
      break;
    default:
      break;
  }
}

void CardSprite::drawSelectionFrame(TFT_eSPI& tft, int16_t x, int16_t y,
                                    int16_t w, int16_t h) {
  const int16_t radius = 4;
  tft.drawRoundRect(x, y, w, h, radius, TFT_GOLD);
  tft.drawRoundRect((int16_t)(x - 1), (int16_t)(y - 1), (int16_t)(w + 2),
                    (int16_t)(h + 2), (int16_t)(radius + 1), TFT_WHITE);
}

void CardSprite::drawProcedural(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w,
                                int16_t h, const Card& card, bool selected) {
  const int16_t lift = selected ? 3 : 0;
  const int16_t drawY = (int16_t)(y - lift);
  const uint16_t face = 0xFFDF;
  const uint16_t border = selected ? TFT_GOLD : 0x8410;
  const int16_t radius = 4;

  tft.fillRoundRect(x, drawY, w, h, radius, face);
  tft.drawRoundRect(x, drawY, w, h, radius, border);
  if (selected) {
    drawSelectionFrame(tft, (int16_t)(x - 1), (int16_t)(drawY - 1),
                       (int16_t)(w + 2), (int16_t)(h + 2));
  }

  char rank[4];
  rankLabel(card, rank, sizeof(rank));
  const uint16_t ink = suitInkColor(card.suit());

  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(suitAccentColor(card.suit()), face);
  tft.drawString(rank, (int16_t)(x + w / 2), (int16_t)(drawY + h / 2 + 4), 4);

  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(ink, face);
  tft.drawString(rank, (int16_t)(x + 2), (int16_t)(drawY + 1), 2);
  drawSuitGlyph(tft, (int16_t)(x + 8), (int16_t)(drawY + 20), card.suit(), ink);
}

void CardSprite::draw(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w, int16_t h,
                      const Card& card, bool selected) {
  const int16_t lift = selected ? 3 : 0;
  const int16_t drawY = (int16_t)(y - lift);

  int16_t spriteW = 0;
  int16_t spriteH = 0;
  const uint16_t* pixels = sprites().cardPixels(card, spriteW, spriteH);

  if (pixels && spriteW > 0 && spriteH > 0) {
    const int16_t drawX = (int16_t)(x + (w - spriteW) / 2);
    const int16_t centeredY = (int16_t)(drawY + (h - spriteH) / 2);

    SpriteDraw::drawChromaKey(tft, drawX, centeredY, spriteW, spriteH, pixels,
                              SPRITE_CHROMA_KEY_RGB565);

    if (selected) {
      drawSelectionFrame(tft, (int16_t)(drawX - 1), (int16_t)(centeredY - 1),
                         (int16_t)(spriteW + 2), (int16_t)(spriteH + 2));
    }
    return;
  }

  drawProcedural(tft, x, y, w, h, card, selected);
}
