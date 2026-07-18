#include "ShowdownReveal.h"

#include <Arduino.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "CardSprite.h"
#include "GameEngine.h"
#include "config.h"

namespace {

constexpr int16_t kCardW = CardSprite::kDefaultW;
constexpr int16_t kCardH = CardSprite::kDefaultH;
constexpr int16_t kCardGap = 10;
constexpr int16_t kMidY = 88;
constexpr int16_t kTopY = 18;
constexpr int16_t kBottomY = 158;
constexpr int16_t kBannerY = 118;

constexpr int16_t kStageX = 8;
constexpr int16_t kStageY = 8;
constexpr int16_t kStageW = SCREEN_W - 16;
constexpr int16_t kStageH = SCREEN_H - 16;

// Footprint around a card: qty badge above-right, name label below.
constexpr int16_t kErasePadL = 2;
constexpr int16_t kErasePadR = 14;
constexpr int16_t kErasePadT = 3;
constexpr int16_t kErasePadB = 12;

constexpr uint16_t kSlideMs = 520;
constexpr uint16_t kStaggerMs = 90;
constexpr uint16_t kHoldMs = 1100;      // pause after all cards land
constexpr uint16_t kSeparateMs = 520;
constexpr uint16_t kBannerMs = 1100;

constexpr uint16_t kStageBg = 0x10A2;
constexpr uint16_t kStageEdge = 0x3C57;
constexpr uint16_t kBannerFill = 0x2124;
constexpr uint16_t kBannerInk = 0xFEA0;

void clipFillRect(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w, int16_t h,
                  uint16_t color) {
  if (w <= 0 || h <= 0) {
    return;
  }
  int16_t x2 = (int16_t)(x + w);
  int16_t y2 = (int16_t)(y + h);
  if (x < kStageX) {
    x = kStageX;
  }
  if (y < kStageY) {
    y = kStageY;
  }
  if (x2 > (int16_t)(kStageX + kStageW)) {
    x2 = (int16_t)(kStageX + kStageW);
  }
  if (y2 > (int16_t)(kStageY + kStageH)) {
    y2 = (int16_t)(kStageY + kStageH);
  }
  if (x2 <= x || y2 <= y) {
    return;
  }
  tft.fillRect(x, y, (int16_t)(x2 - x), (int16_t)(y2 - y), color);
}

}  // namespace

uint8_t ShowdownReveal::playsFromField(const char* field, const GameState& state,
                                       uint8_t localIndex,
                                       ShowdownRevealPlay* out, uint8_t maxOut) {
  if (!field || !field[0] || !out || maxOut == 0) {
    return 0;
  }

  char buf[48];
  strncpy(buf, field, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';

  uint8_t count = 0;
  char* tok = buf;
  for (uint8_t i = 0; i < GameState::kMaxPlayers && count < maxOut; i++) {
    char* next = strchr(tok, '|');
    if (next) {
      *next = '\0';
    }

    if (strcmp(tok, "BK") != 0) {
      char* semi = strchr(tok, ';');
      if (semi) {
        *semi = '\0';
        const uint8_t qty = (uint8_t)atoi(tok);
        Card card;
        if (qty > 0 && GameEngine::parseCard(semi + 1, card)) {
          ShowdownRevealPlay& play = out[count++];
          play = {};
          play.playerIndex = i;
          play.card = card;
          play.cardCount = qty;
          if (i == localIndex) {
            strncpy(play.label, "You", sizeof(play.label) - 1);
          } else {
            strncpy(play.label, state.player(i).name(), sizeof(play.label) - 1);
          }
        }
      }
    }

    if (!next) {
      break;
    }
    tok = next + 1;
  }
  return count;
}

void ShowdownReveal::begin(TFT_eSPI& tft, const ShowdownRevealPlay* plays,
                           uint8_t playCount, int8_t winnerIndex, bool tied,
                           const Card& winningCard, uint8_t clockPosition,
                           uint8_t localPlayerIndex) {
  cancel();
  if (!plays || playCount == 0) {
    _phase = Phase::Done;
    return;
  }

  _tft = &tft;
  _winnerIndex = winnerIndex;
  _tied = tied;
  _localPlayerIndex = localPlayerIndex;
  _slotCount = 0;
  _bannerDrawn = false;

  HighCardResult hc;
  hc.valid = true;
  hc.tied = tied;
  hc.winnerIndex = winnerIndex;
  hc.winningCard = winningCard;
  _reason = GameEngine::classifyWinReason(hc, clockPosition);

  for (uint8_t i = 0; i < playCount && _slotCount < kMaxSlots; i++) {
    if (plays[i].cardCount == 0 || !plays[i].card.isValid()) {
      continue;
    }
    Slot& slot = _slots[_slotCount++];
    slot = {};
    slot.play = plays[i];
    if (tied) {
      slot.stays = winningCard.isValid() &&
                  plays[i].card.compareValue(winningCard, clockPosition) == 0;
    } else {
      slot.stays = (int8_t)plays[i].playerIndex == winnerIndex;
    }
  }

  if (_slotCount == 0) {
    _phase = Phase::Done;
    return;
  }

  layoutSlots();
  _phase = Phase::SlideIn;
  // Start the clock on first tick so a scene-transition brighten does not
  // eat slide-in time while the loop is blocked on the fade.
  _phaseStartMs = 0;

  // Paint stage once — subsequent frames only dirty-erase card footprints.
  drawBackdrop();
  paintSlots();
}

void ShowdownReveal::layoutSlots() {
  const int16_t totalW =
      (int16_t)(_slotCount * kCardW + (_slotCount - 1) * kCardGap);
  const int16_t startX = (int16_t)((SCREEN_W - totalW) / 2);

  for (uint8_t i = 0; i < _slotCount; i++) {
    Slot& slot = _slots[i];
    slot.midX = (int16_t)(startX + i * (kCardW + kCardGap));
    slot.midY = kMidY;
    slot.endX = slot.midX;
    if (slot.stays) {
      slot.endY = _tied ? kMidY : kTopY;
    } else {
      slot.endY = kBottomY;
    }

    const bool fromLeft = (i % 2) == 0;
    slot.startX = fromLeft ? (int16_t)(-kCardW - 8)
                           : (int16_t)(SCREEN_W + 8);
    slot.startY = (int16_t)(kMidY + 24);
    slot.drawX = slot.startX;
    slot.drawY = slot.startY;
    slot.prevX = slot.drawX;
    slot.prevY = slot.drawY;
    slot.hasPrev = false;
    slot.alpha = 255;
  }
}

int16_t ShowdownReveal::lerp(int16_t a, int16_t b, uint16_t t, uint16_t dur) {
  if (dur == 0 || t >= dur) {
    return b;
  }
  const int32_t d = (int32_t)b - (int32_t)a;
  return (int16_t)(a + (d * (int32_t)t) / (int32_t)dur);
}

uint16_t ShowdownReveal::easeOut(uint16_t t, uint16_t dur) {
  if (t >= dur) {
    return dur;
  }
  const uint32_t u = dur - t;
  const uint32_t eased = (uint32_t)dur * (uint32_t)dur - u * u;
  return (uint16_t)(eased / (uint32_t)dur);
}

bool ShowdownReveal::tick() {
  if (!active() || !_tft) {
    return false;
  }

  const uint32_t now = millis();
  if (_phaseStartMs == 0) {
    _phaseStartMs = now;
  }
  const uint16_t elapsed = (uint16_t)(now - _phaseStartMs);
  bool moved = false;

  switch (_phase) {
    case Phase::SlideIn: {
      for (uint8_t i = 0; i < _slotCount; i++) {
        Slot& slot = _slots[i];
        const uint16_t localStart = (uint16_t)(i * kStaggerMs);
        uint16_t t = 0;
        if (elapsed > localStart) {
          t = (uint16_t)(elapsed - localStart);
        }
        const uint16_t et = easeOut(t, kSlideMs);
        const int16_t nx = lerp(slot.startX, slot.midX, et, kSlideMs);
        const int16_t ny = lerp(slot.startY, slot.midY, et, kSlideMs);
        if (nx != slot.drawX || ny != slot.drawY) {
          slot.drawX = nx;
          slot.drawY = ny;
          moved = true;
        }
      }
      const uint16_t slideEnd =
          (uint16_t)(kSlideMs + (_slotCount > 0 ? (_slotCount - 1) * kStaggerMs
                                                : 0));
      if (elapsed >= slideEnd) {
        for (uint8_t i = 0; i < _slotCount; i++) {
          _slots[i].drawX = _slots[i].midX;
          _slots[i].drawY = _slots[i].midY;
        }
        moved = true;
        paintSlots();
        _phase = Phase::Hold;
        _phaseStartMs = now;
        return true;
      }
      break;
    }

    case Phase::Hold:
      // Cards sit still — no redraw (avoids flash).
      if (elapsed >= kHoldMs) {
        _phase = Phase::Separate;
        _phaseStartMs = now;
      }
      return true;

    case Phase::Separate: {
      const uint16_t et = easeOut(elapsed, kSeparateMs);
      for (uint8_t i = 0; i < _slotCount; i++) {
        Slot& slot = _slots[i];
        const int16_t nx = lerp(slot.midX, slot.endX, et, kSeparateMs);
        const int16_t ny = lerp(slot.midY, slot.endY, et, kSeparateMs);
        uint8_t nextAlpha = 255;
        if (_tied && !slot.stays) {
          nextAlpha = (uint8_t)(255 - (et * 200) / kSeparateMs);
        }
        if (nx != slot.drawX || ny != slot.drawY || nextAlpha != slot.alpha) {
          slot.drawX = nx;
          slot.drawY = ny;
          slot.alpha = nextAlpha;
          moved = true;
        }
      }
      if (elapsed >= kSeparateMs) {
        for (uint8_t i = 0; i < _slotCount; i++) {
          _slots[i].drawX = _slots[i].endX;
          _slots[i].drawY = _slots[i].endY;
          if (_tied && !_slots[i].stays) {
            _slots[i].alpha = 0;
          }
        }
        paintSlots();
        _phase = Phase::Banner;
        _phaseStartMs = now;
        if (!_bannerDrawn) {
          drawBanner();
          _bannerDrawn = true;
        }
        return true;
      }
      break;
    }

    case Phase::Banner:
      if (!_bannerDrawn) {
        drawBanner();
        _bannerDrawn = true;
      }
      if (elapsed >= kBannerMs) {
        _phase = Phase::Done;
        return false;
      }
      return true;

    default:
      return false;
  }

  if (moved) {
    paintSlots();
  }
  return true;
}

void ShowdownReveal::cancel() {
  _phase = Phase::Idle;
  _slotCount = 0;
  _tft = nullptr;
  _bannerDrawn = false;
}

void ShowdownReveal::drawBackdrop() const {
  if (!_tft) {
    return;
  }
  _tft->fillRect(kStageX, kStageY, kStageW, kStageH, kStageBg);
  _tft->drawRect(kStageX, kStageY, kStageW, kStageH, kStageEdge);
  _tft->drawRect((int16_t)(kStageX + 1), (int16_t)(kStageY + 1),
                 (int16_t)(kStageW - 2), (int16_t)(kStageH - 2), kStageEdge);
}

void ShowdownReveal::eraseSlotFootprint(int16_t x, int16_t y) const {
  if (!_tft) {
    return;
  }
  clipFillRect(*_tft, (int16_t)(x - kErasePadL), (int16_t)(y - kErasePadT),
               (int16_t)(kCardW + kErasePadL + kErasePadR),
               (int16_t)(kCardH + kErasePadT + kErasePadB), kStageBg);
}

void ShowdownReveal::paintSlots() {
  if (!_tft) {
    return;
  }

  // Erase previous footprints first (clock-hand style dirty rects).
  for (uint8_t i = 0; i < _slotCount; i++) {
    Slot& slot = _slots[i];
    if (slot.hasPrev) {
      eraseSlotFootprint(slot.prevX, slot.prevY);
    }
  }

  // Draw losers under winners.
  for (uint8_t i = 0; i < _slotCount; i++) {
    if (!_slots[i].stays) {
      drawSlot(_slots[i]);
    }
  }
  for (uint8_t i = 0; i < _slotCount; i++) {
    if (_slots[i].stays) {
      drawSlot(_slots[i]);
    }
  }

  for (uint8_t i = 0; i < _slotCount; i++) {
    Slot& slot = _slots[i];
    slot.prevX = slot.drawX;
    slot.prevY = slot.drawY;
    slot.hasPrev = (slot.alpha > 0);
  }
}

void ShowdownReveal::drawSlot(const Slot& slot) const {
  if (!_tft || slot.alpha == 0) {
    return;
  }

  if (slot.alpha < 80) {
    clipFillRect(*_tft, slot.drawX, slot.drawY, kCardW, kCardH, 0x2104);
    return;
  }

  // Skip drawing when fully off the stage (avoids SPI work + edge glitches).
  if (slot.drawX + kCardW < kStageX ||
      slot.drawX > (int16_t)(kStageX + kStageW) ||
      slot.drawY + kCardH < kStageY ||
      slot.drawY > (int16_t)(kStageY + kStageH)) {
    return;
  }

  CardSprite::draw(*_tft, slot.drawX, slot.drawY, kCardW, kCardH, slot.play.card,
                   slot.stays && !_tied &&
                       (_phase == Phase::Separate || _phase == Phase::Banner));

  if (slot.play.cardCount > 1) {
    char qty[4];
    snprintf(qty, sizeof(qty), "x%u", slot.play.cardCount);
    _tft->setTextDatum(TR_DATUM);
    _tft->setTextColor(TFT_WHITE, kStageBg);
    _tft->drawString(qty, (int16_t)(slot.drawX + kCardW + 1),
                     (int16_t)(slot.drawY - 1), 1);
  }

  if (slot.play.label[0]) {
    _tft->setTextDatum(TC_DATUM);
    const uint16_t ink =
        (slot.play.playerIndex == _localPlayerIndex) ? TFT_CYAN : TFT_SILVER;
    _tft->setTextColor(ink, kStageBg);
    _tft->drawString(slot.play.label, (int16_t)(slot.drawX + kCardW / 2),
                     (int16_t)(slot.drawY + kCardH + 3), 1);
  }
}

const char* ShowdownReveal::bannerText() const {
  switch (_reason) {
    case WinReason::AceHigh:
      return "ACE HIGH!";
    case WinReason::Trump:
      return "TRUMP!";
    case WinReason::Highest:
      return "HIGHEST!";
    case WinReason::Tie:
      return "TIE";
    default:
      return "";
  }
}

void ShowdownReveal::drawBanner() const {
  if (!_tft) {
    return;
  }
  const char* text = bannerText();
  if (!text[0]) {
    return;
  }

  const int16_t bw = 168;
  const int16_t bh = 36;
  const int16_t bx = (int16_t)((SCREEN_W - bw) / 2);
  const int16_t by = (int16_t)(kBannerY - bh / 2);

  _tft->fillRoundRect(bx, by, bw, bh, 6, kBannerFill);
  _tft->drawRoundRect(bx, by, bw, bh, 6, kBannerInk);
  _tft->drawRoundRect((int16_t)(bx + 1), (int16_t)(by + 1), (int16_t)(bw - 2),
                      (int16_t)(bh - 2), 5, kStageEdge);

  _tft->setTextDatum(MC_DATUM);
  _tft->setTextColor(kBannerInk, kBannerFill);
  _tft->drawString(text, (int16_t)(SCREEN_W / 2), kBannerY, 4);
}
