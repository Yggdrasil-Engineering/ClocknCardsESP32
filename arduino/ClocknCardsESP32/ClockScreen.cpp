#include "ClockScreen.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "SpriteAssets.h"
#include "SpriteDraw.h"
#include "config.h"

namespace {

void setPanelTextColor(TFT_eSPI& tft, uint16_t fg, bool onBackground) {
  if (onBackground) {
    tft.setTextColor(fg);
  } else {
    tft.setTextColor(fg, TFT_BLACK);
  }
}

void clearPanel(TFT_eSPI& tft, int16_t x, int16_t y, int16_t w, int16_t h) {
  if (sprites().hasBackgroundAsset()) {
    sprites().restoreBackground(tft, x, y, w, h);
  } else {
    tft.fillRect(x, y, w, h, TFT_BLACK);
  }
}

}  // namespace

void ClockScreen::refreshLayout() {
  _clockRenderer.setLayout(
      _clockRenderer.defaultLayout(_display.width(), _display.height()));
  _handRenderer.setLayout(
      HandRenderer::defaultLayout(_display.width(), _display.height()));
}

void ClockScreen::pushLogLine(const char* text) {
  strncpy(_logLines[_logHead], text, kLogLineLen - 1);
  _logLines[_logHead][kLogLineLen - 1] = '\0';
  _logHead = (_logHead + 1) % kMaxLogLines;
  if (_logCount < kMaxLogLines) {
    _logCount++;
  }
}

int16_t ClockScreen::logMaxChars() const {
  const int16_t rightX = (int16_t)(_display.width() - 8);
  const int16_t panelX = hudPanelLeft();
  const int16_t panelW = (int16_t)(rightX - panelX + 1);
  // Built-in font 1 is ~6px wide per glyph.
  int16_t chars = (int16_t)(panelW / 6);
  if (chars < 8) {
    chars = 8;
  }
  if (chars > (int16_t)(kLogLineLen - 1)) {
    chars = (int16_t)(kLogLineLen - 1);
  }
  return chars;
}

void ClockScreen::addLogLine(const char* text) {
  if (!text || !text[0]) {
    return;
  }

  const int16_t maxChars = logMaxChars();
  if ((int16_t)strlen(text) <= maxChars) {
    pushLogLine(text);
    return;
  }

  // Word-wrap into multiple log rows so text never paints past the clear rect.
  const char* cursor = text;
  while (*cursor) {
    while (*cursor == ' ') {
      cursor++;
    }
    if (!*cursor) {
      break;
    }

    const size_t remaining = strlen(cursor);
    if ((int16_t)remaining <= maxChars) {
      pushLogLine(cursor);
      break;
    }

    // Prefer breaking on the last space within the window.
    size_t breakAt = (size_t)maxChars;
    for (size_t i = (size_t)maxChars; i > 0; i--) {
      if (cursor[i - 1] == ' ') {
        breakAt = i - 1;
        break;
      }
    }
    if (breakAt == 0) {
      breakAt = (size_t)maxChars;
    }

    char chunk[kLogLineLen];
    size_t copyLen = breakAt;
    if (copyLen > (size_t)(kLogLineLen - 1)) {
      copyLen = (size_t)(kLogLineLen - 1);
    }
    memcpy(chunk, cursor, copyLen);
    chunk[copyLen] = '\0';
    while (copyLen > 0 && chunk[copyLen - 1] == ' ') {
      chunk[--copyLen] = '\0';
    }
    if (chunk[0]) {
      pushLogLine(chunk);
    }

    cursor += breakAt;
    while (*cursor == ' ') {
      cursor++;
    }
  }
}

void ClockScreen::clearLog() {
  _logCount = 0;
  _logHead = 0;
}

int16_t ClockScreen::hudPanelLeft() const {
  return (int16_t)(_clockRenderer.maxCoinExtentX() + 14);
}

int16_t ClockScreen::logPanelBottom() const {
  // Keep the log clear rect above POOL/CHG badges (playButton.y - 28).
  const HandRenderer::Layout& hl = _handRenderer.currentLayout();
  return (int16_t)(hl.playButton.y - 30);
}

void ClockScreen::drawStatusPanel(const GameState& state) const {
  TFT_eSPI& tft = _display.tft();
  const int16_t rightX = (int16_t)(_display.width() - 8);
  const int16_t panelX = hudPanelLeft();
  const int16_t panelW = (int16_t)(rightX - panelX + 1);
  const bool onBackground = sprites().hasBackgroundAsset();

  clearPanel(tft, panelX, 2, panelW, 36);
  char line[48];
  const Player& player = state.player(_localPlayerIndex);

  tft.setTextDatum(TR_DATUM);

  if (_handRenderer.selectedDenomination() != 0) {
    snprintf(line, sizeof(line), "Sel %u x%u  $%lu",
             _handRenderer.selectedDenomination(),
             player.countDenomination(_handRenderer.selectedDenomination()),
             (unsigned long)player.wallet());
    setPanelTextColor(tft, TFT_GOLD, onBackground);
    tft.drawString(line, rightX, 8, 2);

    setPanelTextColor(tft, TFT_DARKGREY, onBackground);
    tft.drawString("tap again to clear", rightX, 24, 1);
  } else {
    snprintf(line, sizeof(line), "Deck %u  $%lu",
             state.deck().remaining(), (unsigned long)player.wallet());
    setPanelTextColor(tft, TFT_LIGHTGREY, onBackground);
    tft.drawString(line, rightX, 8, 2);

    setPanelTextColor(tft, TFT_DARKGREY, onBackground);
    tft.drawString("tap card to select", rightX, 24, 1);
  }

  tft.setTextDatum(TL_DATUM);
}

void ClockScreen::drawOpponentWallets(const GameState& state) const {
  TFT_eSPI& tft = _display.tft();
  const int16_t rightX = (int16_t)(_display.width() - 8);
  const int16_t panelX = hudPanelLeft();
  const int16_t panelW = (int16_t)(rightX - panelX + 1);
  const int16_t startY = 40;
  const bool onBackground = sprites().hasBackgroundAsset();

  uint8_t drawn = 0;
  char line[32];
  clearPanel(tft, panelX, startY, panelW, 38);
  tft.setTextDatum(TR_DATUM);

  for (uint8_t i = 0; i < state.playerCount(); i++) {
    if (i == _localPlayerIndex) {
      continue;
    }
    const Player& p = state.player(i);
    const bool bankrupt = state.money().isPlayerBankrupt(p);

    if (p.isAI()) {
      if (bankrupt) {
        setPanelTextColor(tft, 0x8410, onBackground);
        snprintf(line, sizeof(line), "AI %s BROKE",
                 archetypeName(p.archetype()));
      } else {
        setPanelTextColor(tft, 0xBDF7, onBackground);
        snprintf(line, sizeof(line), "AI %s $%lu",
                 archetypeName(p.archetype()), (unsigned long)p.wallet());
      }
    } else if (bankrupt) {
      setPanelTextColor(tft, 0x8410, onBackground);
      snprintf(line, sizeof(line), "%s BROKE", p.name());
    } else {
      setPanelTextColor(tft, 0xBDF7, onBackground);
      snprintf(line, sizeof(line), "%s $%lu", p.name(),
               (unsigned long)p.wallet());
    }

    const int16_t y = (int16_t)(startY + drawn * 12);
    tft.drawString(line, rightX, y, 1);
    drawn++;
  }

  tft.setTextDatum(TL_DATUM);
}

void ClockScreen::drawRoundLog() const {
  if (_logCount == 0) {
    return;
  }

  TFT_eSPI& tft = _display.tft();
  const int16_t rightX = (int16_t)(_display.width() - 8);
  const int16_t panelX = hudPanelLeft();
  const int16_t panelW = (int16_t)(rightX - panelX + 1);
  const int16_t startY = 80;
  const int16_t lineH = 10;
  const int16_t bottom = logPanelBottom();
  const int16_t maxBySpace =
      (int16_t)((bottom - startY) / lineH);
  int16_t maxLines = kMaxLogLines;
  if (maxBySpace < maxLines) {
    maxLines = maxBySpace;
  }
  if (maxLines < 1) {
    maxLines = 1;
  }
  const bool onBackground = sprites().hasBackgroundAsset();

  const int16_t clearH = (int16_t)(bottom - startY);
  clearPanel(tft, panelX, startY, panelW, clearH);
  tft.setTextDatum(TR_DATUM);

  uint8_t count = _logCount;
  if (count > maxLines) {
    count = (uint8_t)maxLines;
  }

  // When capped by space, show the newest fitting lines.
  uint8_t startOffset = 0;
  if (_logCount > count) {
    startOffset = (uint8_t)(_logCount - count);
  }

  for (uint8_t i = 0; i < count; i++) {
    uint8_t idx;
    if (_logCount < kMaxLogLines) {
      idx = (uint8_t)(startOffset + i);
    } else {
      idx = (_logHead + startOffset + i) % kMaxLogLines;
    }

    const int16_t y = (int16_t)(startY + i * lineH);
    const bool isLatest = (i == count - 1);

    if (isLatest) {
      setPanelTextColor(tft, TFT_WHITE, onBackground);
    } else {
      setPanelTextColor(tft, 0x7BEF, onBackground);
    }

    tft.drawString(_logLines[idx], rightX, y, 1);
  }

  tft.setTextDatum(TL_DATUM);
}

void ClockScreen::drawPoolChargeBadges(const GameState& state) const {
  const HandRenderer::Layout& hl = _handRenderer.currentLayout();
  const int16_t badgeY = (int16_t)(hl.playButton.y - 28);
  const int16_t chgX = hl.playButton.x;
  const int16_t poolX = (int16_t)(chgX - 65);
  _clockRenderer.drawPoolBadge(state.clock().totalBoardCoins(), poolX, badgeY);
  _clockRenderer.drawChargeBadge(state.clock().chargeCount(), chgX, badgeY);
}

void ClockScreen::drawBackground() const {
  if (sprites().drawBackground(_display.tft(), _display.width(),
                               _display.height())) {
    return;
  }
  _display.fillBackground(TFT_BLACK);
}

void ClockScreen::restoreRegion(int16_t x, int16_t y, int16_t w,
                                int16_t h) const {
  if (w <= 0 || h <= 0) {
    return;
  }
  TFT_eSPI& tft = _display.tft();
  if (sprites().hasBackgroundAsset()) {
    sprites().restoreBackground(tft, x, y, w, h);
  } else {
    tft.fillRect(x, y, w, h, TFT_BLACK);
  }
}

void ClockScreen::drawHudPanels(const GameState& state) const {
  drawStatusPanel(state);
  drawOpponentWallets(state);
  drawRoundLog();
}

void ClockScreen::drawFull(const GameState& state, ControllerPhase phase) {
  drawBackground();
  _firstDraw = false;
  sprites().refreshCardCache(&state, _localPlayerIndex);

  const Player& human = state.player(_localPlayerIndex);
  const uint8_t preview = _handRenderer.selectedDenomination();

  _clockRenderer.drawClockBase(state.clock(), preview);
  drawHudPanels(state);
  _clockRenderer.drawCoinStacksOnly(state.clock());

  if (state.money().isPlayerBankrupt(human)) {
    _handRenderer.drawBankrupt();
  } else {
    _handRenderer.draw(human, phase);
  }

  drawPoolChargeBadges(state);
}

void ClockScreen::drawRoundUpdate(const GameState& state, ControllerPhase phase) {
  sprites().refreshCardCache(&state, _localPlayerIndex);

  const Player& human = state.player(_localPlayerIndex);
  const uint8_t preview = _handRenderer.selectedDenomination();

  _clockRenderer.drawClockBase(state.clock(), preview);
  drawHudPanels(state);
  _clockRenderer.drawCoinStacksOnly(state.clock());

  if (state.money().isPlayerBankrupt(human)) {
    _handRenderer.drawBankrupt();
  } else {
    _handRenderer.draw(human, phase);
  }

  drawPoolChargeBadges(state);
}

void ClockScreen::drawPostAnimationUpdate(const GameState& state,
                                          ControllerPhase phase,
                                          bool refreshCoinColors) {
  sprites().refreshCardCache(&state, _localPlayerIndex);

  _clockRenderer.redrawCoinStacks(state.clock(), refreshCoinColors);
  // Hand must be drawn last so coin/face refreshes never paint over it.
  _clockRenderer.finalizeHand(state.clock());

  const Player& human = state.player(_localPlayerIndex);
  if (state.money().isPlayerBankrupt(human)) {
    _handRenderer.drawBankrupt();
  } else {
    _handRenderer.draw(human, phase);
  }

  drawHudPanels(state);
  drawPoolChargeBadges(state);
}

void ClockScreen::drawHandSelection(const GameState& state,
                                    ControllerPhase phase) {
  sprites().refreshCardCache(&state, _localPlayerIndex);
  _clockRenderer.drawNodePreview(state.clock(),
                               _handRenderer.selectedDenomination());

  const Player& human = state.player(_localPlayerIndex);

  if (state.money().isPlayerBankrupt(human)) {
    _handRenderer.drawBankrupt();
  } else {
    _handRenderer.draw(human, phase);
  }
  drawStatusPanel(state);
  drawRoundLog();
  // Log clear rect used to clip the bottom of POOL/CHG — restore them.
  drawPoolChargeBadges(state);
}

void ClockScreen::draw(const GameState& state, ControllerPhase phase) {
  if (_firstDraw) {
    drawFull(state, phase);
  } else {
    drawRoundUpdate(state, phase);
  }
}

void ClockScreen::requestFullRedraw() { _firstDraw = true; }
