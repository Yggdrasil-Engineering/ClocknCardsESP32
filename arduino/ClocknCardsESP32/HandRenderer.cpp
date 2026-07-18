#include "HandRenderer.h"

#include <Arduino.h>

void HandRenderer::setLayout(const Layout& layout) { _layout = layout; }

HandRenderer::Layout HandRenderer::defaultLayout(int16_t screenW,
                                                 int16_t screenH) {
  (void)screenH;

  Layout layout;
  layout.playButton = {(int16_t)(screenW - 62), 170, 54, 52};
  layout.handViewport = {8, 162, (int16_t)(screenW - 76), 68};
  layout.cardY = 170;
  return layout;
}

int16_t HandRenderer::handStartX(const Player& player) const {
  if (player.handSize() == 0) {
    return _layout.handViewport.x;
  }

  const int16_t stride = (int16_t)(_layout.cardW + _layout.cardGap);
  const int16_t contentW =
      (int16_t)(player.handSize() * stride - _layout.cardGap);
  return (int16_t)(_layout.handViewport.x +
                   (_layout.handViewport.w - contentW) / 2);
}

int16_t HandRenderer::cardX(uint8_t handIndex, const Player& player) const {
  const int16_t stride = (int16_t)(_layout.cardW + _layout.cardGap);
  return (int16_t)(handStartX(player) + handIndex * stride);
}

UiRect HandRenderer::cardRect(uint8_t handIndex, const Player& player) const {
  return {cardX(handIndex, player), _layout.cardY, _layout.cardW, _layout.cardH};
}

void HandRenderer::clearSelection() { _selectedDenom = 0; }

bool HandRenderer::onCardTap(uint8_t handIndex, const Player& player) {
  if (handIndex >= player.handSize()) {
    return false;
  }

  const uint8_t denom = player.handCard(handIndex).value();
  if (_selectedDenom == 0) {
    _selectedDenom = denom;
  } else if (_selectedDenom == denom) {
    _selectedDenom = 0;
  } else {
    _selectedDenom = denom;
  }
  return true;
}

bool HandRenderer::getPlaySelection(const Player& player, uint8_t& denomination,
                                    uint8_t& quantity) const {
  if (_selectedDenom == 0) {
    return false;
  }

  const uint8_t count = player.countDenomination(_selectedDenom);
  if (count == 0) {
    return false;
  }

  denomination = _selectedDenom;
  quantity = count;
  return true;
}

bool HandRenderer::canSubmitPlay(const Player& player,
                                 ControllerPhase phase) const {
  if (phase != ControllerPhase::AwaitingPlay) {
    return false;
  }

  uint8_t denom = 0;
  uint8_t qty = 0;
  return getPlaySelection(player, denom, qty);
}

bool HandRenderer::hitTestCard(int16_t x, int16_t y, const Player& player,
                               uint8_t& outHandIndex) const {
  for (uint8_t i = 0; i < player.handSize(); i++) {
    const UiRect rect = cardRect(i, player);
    if (rect.contains(x, y)) {
      outHandIndex = i;
      return true;
    }
  }
  return false;
}

bool HandRenderer::hitTestPlayButton(int16_t x, int16_t y) const {
  return _layout.playButton.contains(x, y);
}

void HandRenderer::drawHandBackground() const {
  _tft.fillRoundRect(_layout.handViewport.x, _layout.handViewport.y,
                     _layout.handViewport.w, _layout.handViewport.h, 6,
                     0x0841);
  _tft.drawRoundRect(_layout.handViewport.x, _layout.handViewport.y,
                     _layout.handViewport.w, _layout.handViewport.h, 6,
                     TFT_DARKGREY);
}

void HandRenderer::drawPlayButton(bool enabled) const {
  const UiRect& btn = _layout.playButton;
  const uint16_t fill = enabled ? 0x0320 : 0x2104;
  const uint16_t border = enabled ? TFT_GREEN : TFT_DARKGREY;
  const uint16_t text = enabled ? TFT_WHITE : TFT_DARKGREY;

  _tft.fillRoundRect(btn.x, btn.y, btn.w, btn.h, 6, fill);
  _tft.drawRoundRect(btn.x, btn.y, btn.w, btn.h, 6, border);

  _tft.setTextDatum(MC_DATUM);
  _tft.setTextColor(text, fill);
  _tft.drawString("PLAY", (int16_t)(btn.x + btn.w / 2),
                  (int16_t)(btn.y + btn.h / 2), 2);
  _tft.setTextDatum(TL_DATUM);
}

void HandRenderer::draw(const Player& player, ControllerPhase phase) {
  drawHandBackground();

  for (uint8_t i = 0; i < player.handSize(); i++) {
    const UiRect rect = cardRect(i, player);
    const Card& card = player.handCard(i);
    const bool selected =
        _selectedDenom != 0 && card.value() == _selectedDenom;
    CardSprite::draw(_tft, rect.x, rect.y, rect.w, rect.h, card, selected);
  }

  drawPlayButton(canSubmitPlay(player, phase));
}

void HandRenderer::drawBankrupt() {
  drawHandBackground();

  const UiRect& vp = _layout.handViewport;
  _tft.setTextDatum(MC_DATUM);
  _tft.setTextColor(TFT_RED, 0x0841);
  _tft.drawString("BANKRUPT", (int16_t)(vp.x + vp.w / 2),
                  (int16_t)(vp.y + vp.h / 2), 4);
  _tft.setTextDatum(TL_DATUM);

  drawPlayButton(false);
}
