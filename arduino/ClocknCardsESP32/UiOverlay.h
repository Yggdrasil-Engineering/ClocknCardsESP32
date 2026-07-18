#pragma once

#include <stdint.h>

#include <TFT_eSPI.h>

#include "UiRect.h"

enum class OverlayType : uint8_t {
  None = 0,
  PlayerCountPick,
  DirectionPick,
  ClockoutPrompt,
  RoundResult,
  GameEnd,
  ClockoutResult,
  PauseMenu,
};

struct OverlayState {
  OverlayType type = OverlayType::None;
  int8_t winnerIndex = -1;
  bool tied = false;
  uint8_t clockPos = 0;
  uint8_t bindCoins = 0;
  uint32_t payoutAmount = 0;
  char reason[16] = {};
  char winnerName[12] = {};
};

enum class OverlayResult : uint8_t {
  None = 0,
  PlayerCount2,
  PlayerCount3,
  PlayerCount4,
  DirectionCW,
  DirectionCCW,
  ClockoutYes,
  ClockoutNo,
  Dismiss,
  ResumeGame,
  QuitToMenu,
};

class UiOverlay {
 public:
  explicit UiOverlay(TFT_eSPI& tft) : _tft(tft) {}

  bool isActive() const { return _state.type != OverlayType::None; }
  OverlayType type() const { return _state.type; }

  void showPlayerCountPick();
  void showDirection();
  void showClockout(uint8_t clockPos, uint8_t bindCoins, uint32_t payout);
  void showRoundResult(int8_t winnerIndex, bool tied,
                       const char* winnerName = nullptr);
  void showGameEnd(const char* reason, int8_t winnerIndex, uint32_t wallet,
                   const char* winnerName = nullptr);
  void showClockoutResult(int8_t winnerIndex, uint32_t payout,
                          const char* winnerName = nullptr);

  void setLocalPlayerIndex(uint8_t idx) { _localPlayerIndex = idx; }
  void showPauseMenu();

  void draw() const;
  UiRect boundsRect() const;
  OverlayResult hitTest(int16_t x, int16_t y) const;
  void dismiss();

 private:
  static constexpr int16_t kBoxW = 200;
  static constexpr int16_t kBoxH = 90;

  UiRect boxRect() const;
  UiRect wideBoxRect() const;
  UiRect buttonLeft() const;
  UiRect buttonRight() const;
  UiRect buttonCenter() const;
  UiRect buttonThree(uint8_t index) const;

  void drawBox(const char* title) const;
  void drawTwoButtons(const char* leftLabel, const char* rightLabel,
                      uint16_t leftColor, uint16_t rightColor) const;
  void drawOneButton(const char* label, uint16_t color) const;

  TFT_eSPI& _tft;
  OverlayState _state;
  uint32_t _extraData = 0;
  uint8_t _localPlayerIndex = 0;
};
