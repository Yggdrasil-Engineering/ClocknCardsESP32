#pragma once

#include "DisplayManager.h"
#include "TouchKeyboard.h"
#include "UiRect.h"
#include "UserSettings.h"

enum class SettingsAction : uint8_t {
  None,
  Back,
  NameChanged,
  DifficultyChanged,
};

class SettingsScreen {
 public:
  explicit SettingsScreen(DisplayManager& display)
      : _display(display), _keyboard(display.tft()) {}

  void draw();
  SettingsAction onTap(int16_t x, int16_t y);

  void setPlayerName(const char* name);
  const char* editedName() const { return _playerName; }
  bool isEditingName() const { return _editingName; }

  void setDifficulty(AIDifficulty diff) { _difficulty = diff; }
  AIDifficulty editedDifficulty() const { return _difficulty; }

 private:
  void drawMainView();

  DisplayManager& _display;
  TouchKeyboard _keyboard;

  bool _editingName = false;
  char _playerName[12] = "PLAYER";
  AIDifficulty _difficulty = AIDifficulty::Hard;

  UiRect _nameField;
  UiRect _diffLeftBtn;
  UiRect _diffRightBtn;
  UiRect _diffValueRect;
  UiRect _backButton;
};
