#pragma once

#include "DisplayManager.h"

enum MenuButtonId : uint8_t {
  MENU_SOLO = 0,
  MENU_HOST,
  MENU_JOIN,
  MENU_SETTINGS,
  MENU_BUTTON_COUNT
};

// Main menu — Step 1.2 layout, Step 1.3 touch hit-test.

class MainMenuScreen {
 public:
  explicit MainMenuScreen(DisplayManager& display) : _display(display) {}

  void draw();
  void updateTouch(bool down, int16_t x, int16_t y);
  void drawButton(MenuButtonId id, uint8_t highlight = 0);

  bool hitTest(int16_t x, int16_t y, MenuButtonId& out) const;
  bool hitTestStats(int16_t x, int16_t y) const;

  const UiRect& buttonRect(MenuButtonId id) const {
    return _buttons[id];
  }

  const char* buttonLabel(MenuButtonId id) const;

  static MenuButtonId buttonFromIndex(uint8_t index) {
    return (index < MENU_BUTTON_COUNT) ? static_cast<MenuButtonId>(index)
                                       : MENU_SOLO;
  }

 private:
  void layoutButtons();
  void drawStatsButton() const;
  void drawTitle() const;
  void restoreBehind(const UiRect& rect, int16_t pad) const;

  void animateHighlights(bool down, MenuButtonId hotButton);

  DisplayManager& _display;
  UiRect _buttons[MENU_BUTTON_COUNT];
  UiRect _statsButton;
  uint8_t _highlight[MENU_BUTTON_COUNT] = {};
  unsigned long _lastAnimMs = 0;
  int16_t _footerY = 0;
};
