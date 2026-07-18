#include "SettingsScreen.h"

#include "config.h"

#include <string.h>

void SettingsScreen::setPlayerName(const char* name) {
  if (!name) return;
  strncpy(_playerName, name, sizeof(_playerName) - 1);
  _playerName[sizeof(_playerName) - 1] = '\0';
}

void SettingsScreen::drawMainView() {
  TFT_eSPI& tft = _display.tft();
  const int16_t cx = _display.width() / 2;

  _display.fillBackground(TFT_BLACK);
  _display.drawHeader("SETTINGS", CLOCKN_CARDS_VERSION);

  // "Player Name" label
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.drawString("Player Name:", 20, 48, 2);

  // Tappable name field
  _nameField = {20, 68, 280, 34};
  tft.fillRoundRect(_nameField.x, _nameField.y,
                    _nameField.w, _nameField.h, 6, 0x0841);
  tft.drawRoundRect(_nameField.x, _nameField.y,
                    _nameField.w, _nameField.h, 6, TFT_CYAN);

  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(TFT_WHITE, 0x0841);
  tft.drawString(_playerName, 30,
                 (int16_t)(_nameField.y + _nameField.h / 2), 4);

  tft.setTextDatum(MR_DATUM);
  tft.setTextColor(TFT_CYAN, 0x0841);
  tft.drawString("EDIT", (int16_t)(_nameField.x + _nameField.w - 8),
                 (int16_t)(_nameField.y + _nameField.h / 2), 2);

  // "AI Difficulty" label
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.drawString("AI Difficulty (Solo):", 20, 112, 2);

  // Difficulty selector: [<] VALUE [>]
  const int16_t diffY = 134;
  const int16_t btnW = 36;
  const int16_t valW = 120;
  const int16_t totalW = btnW + valW + btnW;
  const int16_t startX = (int16_t)(cx - totalW / 2);

  _diffLeftBtn = {startX, diffY, btnW, 34};
  tft.fillRoundRect(_diffLeftBtn.x, _diffLeftBtn.y,
                    _diffLeftBtn.w, _diffLeftBtn.h, 6, TFT_NAVY);
  tft.drawRoundRect(_diffLeftBtn.x, _diffLeftBtn.y,
                    _diffLeftBtn.w, _diffLeftBtn.h, 6, TFT_CYAN);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_CYAN, TFT_NAVY);
  tft.drawString("<", (int16_t)(_diffLeftBtn.x + _diffLeftBtn.w / 2),
                 (int16_t)(_diffLeftBtn.y + _diffLeftBtn.h / 2), 4);

  _diffValueRect = {(int16_t)(startX + btnW), diffY, valW, 34};
  tft.fillRoundRect(_diffValueRect.x, _diffValueRect.y,
                    _diffValueRect.w, _diffValueRect.h, 0, 0x0841);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, 0x0841);
  tft.drawString(difficultyName(_difficulty),
                 (int16_t)(_diffValueRect.x + _diffValueRect.w / 2),
                 (int16_t)(_diffValueRect.y + _diffValueRect.h / 2), 4);

  _diffRightBtn = {(int16_t)(startX + btnW + valW), diffY, btnW, 34};
  tft.fillRoundRect(_diffRightBtn.x, _diffRightBtn.y,
                    _diffRightBtn.w, _diffRightBtn.h, 6, TFT_NAVY);
  tft.drawRoundRect(_diffRightBtn.x, _diffRightBtn.y,
                    _diffRightBtn.w, _diffRightBtn.h, 6, TFT_CYAN);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_CYAN, TFT_NAVY);
  tft.drawString(">", (int16_t)(_diffRightBtn.x + _diffRightBtn.w / 2),
                 (int16_t)(_diffRightBtn.y + _diffRightBtn.h / 2), 4);

  // Saved-to-device hint
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.drawString("Saved on device", 20, 176, 1);

  // Back button
  _backButton = {(int16_t)(cx - 50), 210, 100, 32};
  tft.fillRoundRect(_backButton.x, _backButton.y,
                    _backButton.w, _backButton.h, 6, TFT_NAVY);
  tft.drawRoundRect(_backButton.x, _backButton.y,
                    _backButton.w, _backButton.h, 6, TFT_WHITE);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_NAVY);
  tft.drawString("BACK", (int16_t)(_backButton.x + _backButton.w / 2),
                 (int16_t)(_backButton.y + _backButton.h / 2), 2);
  tft.setTextDatum(TL_DATUM);
}

void SettingsScreen::draw() {
  if (_editingName) {
    _keyboard.draw();
  } else {
    drawMainView();
  }
}

SettingsAction SettingsScreen::onTap(int16_t x, int16_t y) {
  if (_editingName) {
    KeyboardResult kr = _keyboard.onTap(x, y);
    if (kr == KeyboardResult::Done) {
      _editingName = false;
      strncpy(_playerName, _keyboard.text(), sizeof(_playerName) - 1);
      _playerName[sizeof(_playerName) - 1] = '\0';
      drawMainView();
      return SettingsAction::NameChanged;
    }
    if (kr == KeyboardResult::Cancel) {
      _editingName = false;
      drawMainView();
    }
    return SettingsAction::None;
  }

  if (_nameField.contains(x, y)) {
    _editingName = true;
    _keyboard.begin(_playerName);
    _keyboard.draw();
    return SettingsAction::None;
  }

  if (_diffLeftBtn.contains(x, y)) {
    if (_difficulty == AIDifficulty::Medium) {
      _difficulty = AIDifficulty::Easy;
    } else if (_difficulty == AIDifficulty::Hard) {
      _difficulty = AIDifficulty::Medium;
    }
    drawMainView();
    return SettingsAction::DifficultyChanged;
  }

  if (_diffRightBtn.contains(x, y)) {
    if (_difficulty == AIDifficulty::Easy) {
      _difficulty = AIDifficulty::Medium;
    } else if (_difficulty == AIDifficulty::Medium) {
      _difficulty = AIDifficulty::Hard;
    }
    drawMainView();
    return SettingsAction::DifficultyChanged;
  }

  if (_backButton.contains(x, y)) {
    return SettingsAction::Back;
  }

  return SettingsAction::None;
}
