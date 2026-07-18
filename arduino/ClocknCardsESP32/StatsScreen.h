#pragma once

#include "DisplayManager.h"
#include "GameStats.h"
#include "UiRect.h"

enum class StatsAction : uint8_t {
  None = 0,
  Back,
};

class StatsScreen {
 public:
  explicit StatsScreen(DisplayManager& display) : _display(display) {}

  void draw();
  StatsAction onTap(int16_t x, int16_t y);

 private:
  enum class Tab : uint8_t {
    Solo = 0,
    Played,
    LostTo,
    Multi,
    Count
  };

  void layout();
  void drawTabs() const;
  void drawContent() const;
  void drawFooterButtons() const;
  void drawSoloTab() const;
  void drawRankTab(const uint32_t* counts, const char* emptyMsg) const;
  void drawMultiTab() const;
  static const char* tabLabel(Tab tab);

  DisplayManager& _display;
  Tab _tab = Tab::Solo;
  bool _resetArmed = false;
  UiRect _tabs[(uint8_t)Tab::Count];
  UiRect _backButton;
  UiRect _resetButton;
  UiRect _content;
};
