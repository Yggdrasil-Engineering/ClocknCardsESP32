#pragma once

#include "Clock.h"
#include "ClockRenderer.h"
#include "DisplayManager.h"
#include "GameController.h"
#include "GameState.h"
#include "HandRenderer.h"
#include "Player.h"

class ClockScreen {
 public:
  static constexpr uint8_t kMaxLogLines = 6;
  static constexpr uint8_t kLogLineLen = 32;

  ClockScreen(DisplayManager& display, ClockRenderer& clockRenderer,
              HandRenderer& handRenderer)
      : _display(display),
        _clockRenderer(clockRenderer),
        _handRenderer(handRenderer) {}

  void refreshLayout();
  void draw(const GameState& state, ControllerPhase phase);
  void drawRoundUpdate(const GameState& state, ControllerPhase phase);
  void drawHandSelection(const GameState& state, ControllerPhase phase);
  void drawPostAnimationUpdate(const GameState& state, ControllerPhase phase,
                               bool refreshCoinColors = false);
  void restoreRegion(int16_t x, int16_t y, int16_t w, int16_t h) const;
  void requestFullRedraw();

  void addLogLine(const char* text);
  void clearLog();

  void setLocalPlayerIndex(uint8_t idx) { _localPlayerIndex = idx; }
  uint8_t localPlayerIndex() const { return _localPlayerIndex; }

  HandRenderer& handRenderer() { return _handRenderer; }

 private:
  void drawFull(const GameState& state, ControllerPhase phase);
  void drawBackground() const;
  int16_t hudPanelLeft() const;
  int16_t logPanelBottom() const;
  int16_t logMaxChars() const;
  void pushLogLine(const char* text);
  void drawHudPanels(const GameState& state) const;
  void drawStatusPanel(const GameState& state) const;
  void drawOpponentWallets(const GameState& state) const;
  void drawRoundLog() const;
  void drawPoolChargeBadges(const GameState& state) const;

  DisplayManager& _display;
  ClockRenderer& _clockRenderer;
  HandRenderer& _handRenderer;
  bool _firstDraw = true;
  uint8_t _localPlayerIndex = 0;

  char _logLines[kMaxLogLines][kLogLineLen];
  uint8_t _logCount = 0;
  uint8_t _logHead = 0;
};
