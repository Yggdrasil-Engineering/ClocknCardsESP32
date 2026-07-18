#include "UiOverlay.h"

#include <Arduino.h>
#include <stdio.h>

UiRect UiOverlay::boxRect() const {
  const int16_t cy = (_state.type == OverlayType::DirectionPick) ? 195 : 120;
  return {(int16_t)(160 - kBoxW / 2), (int16_t)(cy - kBoxH / 2), kBoxW, kBoxH};
}

UiRect UiOverlay::wideBoxRect() const {
  return {(int16_t)(160 - kBoxW / 2), (int16_t)(120 - 55), kBoxW, 110};
}

UiRect UiOverlay::buttonLeft() const {
  const UiRect box = boxRect();
  return {(int16_t)(box.x + 10), (int16_t)(box.y + box.h - 32), 85, 24};
}

UiRect UiOverlay::buttonRight() const {
  const UiRect box = boxRect();
  return {(int16_t)(box.x + box.w - 95), (int16_t)(box.y + box.h - 32), 85, 24};
}

UiRect UiOverlay::buttonCenter() const {
  const UiRect box = boxRect();
  return {(int16_t)(box.x + box.w / 2 - 45), (int16_t)(box.y + box.h - 32), 90, 24};
}

UiRect UiOverlay::buttonThree(uint8_t index) const {
  const UiRect box = boxRect();
  const int16_t btnW = 50;
  const int16_t gap = 10;
  const int16_t totalW = (int16_t)(btnW * 3 + gap * 2);
  const int16_t startX = (int16_t)(box.x + (box.w - totalW) / 2);
  return {(int16_t)(startX + index * (btnW + gap)),
          (int16_t)(box.y + box.h - 32), btnW, 24};
}

void UiOverlay::showPlayerCountPick() {
  _state = {};
  _state.type = OverlayType::PlayerCountPick;
}

void UiOverlay::showDirection() {
  _state = {};
  _state.type = OverlayType::DirectionPick;
}

void UiOverlay::showClockout(uint8_t clockPos, uint8_t bindCoins,
                             uint32_t payout) {
  _state = {};
  _state.type = OverlayType::ClockoutPrompt;
  _state.clockPos = clockPos;
  _state.bindCoins = bindCoins;
  _state.payoutAmount = payout;
}

void UiOverlay::showRoundResult(int8_t winnerIndex, bool tied,
                                const char* winnerName) {
  _state = {};
  _state.type = OverlayType::RoundResult;
  _state.winnerIndex = winnerIndex;
  _state.tied = tied;
  if (winnerName) strncpy(_state.winnerName, winnerName,
                          sizeof(_state.winnerName) - 1);
}

void UiOverlay::showGameEnd(const char* reason, int8_t winnerIndex,
                            uint32_t wallet, const char* winnerName) {
  _state = {};
  _state.type = OverlayType::GameEnd;
  _state.winnerIndex = winnerIndex;
  _extraData = wallet;
  if (reason) {
    strncpy(_state.reason, reason, sizeof(_state.reason) - 1);
  }
  if (winnerName) strncpy(_state.winnerName, winnerName,
                          sizeof(_state.winnerName) - 1);
}

void UiOverlay::showClockoutResult(int8_t winnerIndex, uint32_t payout,
                                   const char* winnerName) {
  _state = {};
  _state.type = OverlayType::ClockoutResult;
  _state.winnerIndex = winnerIndex;
  _state.payoutAmount = payout;
  if (winnerName) strncpy(_state.winnerName, winnerName,
                          sizeof(_state.winnerName) - 1);
}

void UiOverlay::showPauseMenu() {
  _state = {};
  _state.type = OverlayType::PauseMenu;
}

void UiOverlay::dismiss() { _state.type = OverlayType::None; }

UiRect UiOverlay::boundsRect() const {
  if (!isActive()) {
    return {};
  }
  const UiRect box = boxRect();
  static constexpr int16_t kPad = 4;
  return {(int16_t)(box.x - kPad), (int16_t)(box.y - kPad),
          (int16_t)(box.w + kPad * 2), (int16_t)(box.h + kPad * 2)};
}

void UiOverlay::drawBox(const char* title) const {
  const UiRect box = boxRect();
  _tft.fillRoundRect(box.x, box.y, box.w, box.h, 8, 0x18E3);
  _tft.drawRoundRect(box.x, box.y, box.w, box.h, 8, TFT_WHITE);
  _tft.drawRoundRect((int16_t)(box.x + 1), (int16_t)(box.y + 1),
                     (int16_t)(box.w - 2), (int16_t)(box.h - 2), 7, TFT_DARKGREY);

  _tft.setTextDatum(TC_DATUM);
  _tft.setTextColor(TFT_WHITE, 0x18E3);
  _tft.drawString(title, (int16_t)(box.x + box.w / 2), (int16_t)(box.y + 8), 2);
}

void UiOverlay::drawTwoButtons(const char* leftLabel, const char* rightLabel,
                               uint16_t leftColor, uint16_t rightColor) const {
  const UiRect lb = buttonLeft();
  const UiRect rb = buttonRight();

  _tft.fillRoundRect(lb.x, lb.y, lb.w, lb.h, 4, leftColor);
  _tft.drawRoundRect(lb.x, lb.y, lb.w, lb.h, 4, TFT_WHITE);
  _tft.setTextDatum(MC_DATUM);
  _tft.setTextColor(TFT_WHITE, leftColor);
  _tft.drawString(leftLabel, (int16_t)(lb.x + lb.w / 2),
                  (int16_t)(lb.y + lb.h / 2), 2);

  _tft.fillRoundRect(rb.x, rb.y, rb.w, rb.h, 4, rightColor);
  _tft.drawRoundRect(rb.x, rb.y, rb.w, rb.h, 4, TFT_WHITE);
  _tft.setTextColor(TFT_WHITE, rightColor);
  _tft.drawString(rightLabel, (int16_t)(rb.x + rb.w / 2),
                  (int16_t)(rb.y + rb.h / 2), 2);

  _tft.setTextDatum(TL_DATUM);
}

void UiOverlay::drawOneButton(const char* label, uint16_t color) const {
  const UiRect cb = buttonCenter();
  _tft.fillRoundRect(cb.x, cb.y, cb.w, cb.h, 4, color);
  _tft.drawRoundRect(cb.x, cb.y, cb.w, cb.h, 4, TFT_WHITE);
  _tft.setTextDatum(MC_DATUM);
  _tft.setTextColor(TFT_WHITE, color);
  _tft.drawString(label, (int16_t)(cb.x + cb.w / 2),
                  (int16_t)(cb.y + cb.h / 2), 2);
  _tft.setTextDatum(TL_DATUM);
}

void UiOverlay::draw() const {
  if (!isActive()) {
    return;
  }

  const UiRect box = boxRect();
  const int16_t cx = (int16_t)(box.x + box.w / 2);
  char line[48];

  switch (_state.type) {
    case OverlayType::PlayerCountPick:
      drawBox("Solo Game");
      _tft.setTextDatum(TC_DATUM);
      _tft.setTextColor(TFT_LIGHTGREY, 0x18E3);
      _tft.drawString("How many players?", cx, (int16_t)(box.y + 30), 2);
      for (uint8_t i = 0; i < 3; i++) {
        const UiRect btn = buttonThree(i);
        _tft.fillRoundRect(btn.x, btn.y, btn.w, btn.h, 4, TFT_BLUE);
        _tft.drawRoundRect(btn.x, btn.y, btn.w, btn.h, 4, TFT_WHITE);
        _tft.setTextDatum(MC_DATUM);
        _tft.setTextColor(TFT_WHITE, TFT_BLUE);
        char label[4];
        snprintf(label, sizeof(label), "%u", i + 2);
        _tft.drawString(label, (int16_t)(btn.x + btn.w / 2),
                        (int16_t)(btn.y + btn.h / 2), 2);
      }
      _tft.setTextDatum(TL_DATUM);
      break;

    case OverlayType::DirectionPick:
      drawBox("Choose Direction");
      _tft.setTextDatum(TC_DATUM);
      _tft.setTextColor(TFT_LIGHTGREY, 0x18E3);
      _tft.drawString("Move the clock hand:", cx, (int16_t)(box.y + 30), 2);
      drawTwoButtons("< CCW", "CW >", 0xA000, 0x0014);
      break;

    case OverlayType::ClockoutPrompt:
      drawBox("Clockout?");
      _tft.setTextDatum(TC_DATUM);
      _tft.setTextColor(TFT_GOLD, 0x18E3);
      snprintf(line, sizeof(line), "%u coins | Win $%lu",
               _state.bindCoins,
               (unsigned long)_state.payoutAmount);
      _tft.drawString(line, cx, (int16_t)(box.y + 30), 2);
      drawTwoButtons("No", "Yes!", 0x8000, 0x0320);
      break;

    case OverlayType::RoundResult:
      if (_state.tied) {
        drawBox("TIE");
        _tft.setTextDatum(TC_DATUM);
        _tft.setTextColor(TFT_ORANGE, 0x18E3);
        _tft.drawString("Clock charged!", cx, (int16_t)(box.y + 30), 2);
      } else if (_state.winnerIndex == (int8_t)_localPlayerIndex) {
        drawBox("You Won!");
        _tft.setTextDatum(TC_DATUM);
        _tft.setTextColor(TFT_GREEN, 0x18E3);
        _tft.drawString("Highest card wins", cx, (int16_t)(box.y + 30), 2);
      } else if (_state.winnerIndex >= 0) {
        snprintf(line, sizeof(line), "%s Wins", _state.winnerName);
        drawBox(line);
        _tft.setTextDatum(TC_DATUM);
        _tft.setTextColor(TFT_RED, 0x18E3);
        snprintf(line, sizeof(line), "%s takes this round", _state.winnerName);
        _tft.drawString(line, cx, (int16_t)(box.y + 30), 2);
      } else {
        drawBox("Round Skipped");
        _tft.setTextDatum(TC_DATUM);
        _tft.setTextColor(TFT_DARKGREY, 0x18E3);
        _tft.drawString("No cards played", cx, (int16_t)(box.y + 30), 2);
      }
      drawOneButton("OK", TFT_NAVY);
      break;

    case OverlayType::GameEnd:
      drawBox("Game Over");
      _tft.setTextDatum(TC_DATUM);
      if (_state.winnerIndex == (int8_t)_localPlayerIndex) {
        _tft.setTextColor(TFT_GREEN, 0x18E3);
        snprintf(line, sizeof(line), "You win! $%lu", (unsigned long)_extraData);
      } else if (_state.winnerIndex >= 0) {
        _tft.setTextColor(TFT_RED, 0x18E3);
        snprintf(line, sizeof(line), "%s wins (%s)", _state.winnerName,
                 _state.reason);
      } else {
        _tft.setTextColor(TFT_ORANGE, 0x18E3);
        snprintf(line, sizeof(line), "All bankrupt!");
      }
      _tft.drawString(line, cx, (int16_t)(box.y + 30), 2);
      drawOneButton("Menu", TFT_NAVY);
      break;

    case OverlayType::ClockoutResult:
      drawBox("Clockout!");
      _tft.setTextDatum(TC_DATUM);
      if (_state.winnerIndex == (int8_t)_localPlayerIndex) {
        _tft.setTextColor(TFT_GREEN, 0x18E3);
        snprintf(line, sizeof(line), "You collect $%lu!",
                 (unsigned long)_state.payoutAmount);
      } else {
        _tft.setTextColor(TFT_GOLD, 0x18E3);
        snprintf(line, sizeof(line), "%s collects $%lu",
                 _state.winnerName,
                 (unsigned long)_state.payoutAmount);
      }
      _tft.drawString(line, cx, (int16_t)(box.y + 30), 2);
      drawOneButton("OK", TFT_NAVY);
      break;

    case OverlayType::PauseMenu:
      drawBox("Paused");
      _tft.setTextDatum(TC_DATUM);
      _tft.setTextColor(TFT_LIGHTGREY, 0x18E3);
      _tft.drawString("Game in progress", cx, (int16_t)(box.y + 30), 2);
      drawTwoButtons("Quit", "Resume", 0x8000, 0x0320);
      break;

    default:
      break;
  }
}

OverlayResult UiOverlay::hitTest(int16_t x, int16_t y) const {
  if (!isActive()) {
    return OverlayResult::None;
  }

  switch (_state.type) {
    case OverlayType::PlayerCountPick:
      if (buttonThree(0).contains(x, y)) {
        return OverlayResult::PlayerCount2;
      }
      if (buttonThree(1).contains(x, y)) {
        return OverlayResult::PlayerCount3;
      }
      if (buttonThree(2).contains(x, y)) {
        return OverlayResult::PlayerCount4;
      }
      break;

    case OverlayType::DirectionPick:
      if (buttonLeft().contains(x, y)) {
        return OverlayResult::DirectionCCW;
      }
      if (buttonRight().contains(x, y)) {
        return OverlayResult::DirectionCW;
      }
      break;

    case OverlayType::ClockoutPrompt:
      if (buttonLeft().contains(x, y)) {
        return OverlayResult::ClockoutNo;
      }
      if (buttonRight().contains(x, y)) {
        return OverlayResult::ClockoutYes;
      }
      break;

    case OverlayType::RoundResult:
      if (buttonCenter().contains(x, y)) {
        return OverlayResult::Dismiss;
      }
      break;

    case OverlayType::GameEnd:
      if (buttonCenter().contains(x, y)) {
        return OverlayResult::Dismiss;
      }
      break;

    case OverlayType::ClockoutResult:
      if (buttonCenter().contains(x, y)) {
        return OverlayResult::Dismiss;
      }
      break;

    case OverlayType::PauseMenu:
      if (buttonLeft().contains(x, y)) {
        return OverlayResult::QuitToMenu;
      }
      if (buttonRight().contains(x, y)) {
        return OverlayResult::ResumeGame;
      }
      break;

    default:
      break;
  }

  return OverlayResult::None;
}
