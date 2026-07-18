#pragma once

#include <stdint.h>

#include <TFT_eSPI.h>

#include "CardSprite.h"
#include "GameController.h"
#include "Player.h"
#include "UiRect.h"

class HandRenderer {
 public:
  struct Layout {
    UiRect handViewport;
    UiRect playButton;
    int16_t cardW = CardSprite::kDefaultW;
    int16_t cardH = CardSprite::kDefaultH;
    int16_t cardGap = 5;
    int16_t cardY = 170;
  };

  explicit HandRenderer(TFT_eSPI& tft) : _tft(tft) {}

  void setLayout(const Layout& layout);
  static Layout defaultLayout(int16_t screenW, int16_t screenH);

  void draw(const Player& player, ControllerPhase phase);
  void drawBankrupt();
  void clearSelection();

  bool onCardTap(uint8_t handIndex, const Player& player);
  bool getPlaySelection(const Player& player, uint8_t& denomination,
                        uint8_t& quantity) const;
  bool canSubmitPlay(const Player& player, ControllerPhase phase) const;

  bool hitTestCard(int16_t x, int16_t y, const Player& player,
                   uint8_t& outHandIndex) const;
  bool hitTestPlayButton(int16_t x, int16_t y) const;

  uint8_t selectedDenomination() const { return _selectedDenom; }
  const Layout& currentLayout() const { return _layout; }

 private:
  int16_t handStartX(const Player& player) const;
  int16_t cardX(uint8_t handIndex, const Player& player) const;
  UiRect cardRect(uint8_t handIndex, const Player& player) const;
  void drawPlayButton(bool enabled) const;
  void drawHandBackground() const;

  TFT_eSPI& _tft;
  Layout _layout;
  uint8_t _selectedDenom = 0;
};
